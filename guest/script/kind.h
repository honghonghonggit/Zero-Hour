// 윈도우 물건의 틀: 이름으로 부르고, 읽고, 넣기. 자바스크립트 실행기의 물건(host.h)과 매크로 실행기의 물건(macro/app.h)이 함께 쓴다.
// 이름은 대소문자를 가리지 않는다. 속성에 인자를 붙이거나(env("PATH")) 부른 결과에 값을 넣는 것(dict("a") = 1)도 된다.
enum { CALL_ = 1, R = 2, W = 4, X = 8, DEF = 16 }; // 부르기, 읽기, 쓰기, 읽을 때 인자를 받음, 이름 없이 부르면 이것
typedef V (*Member)(Obj *o, V *a, int n, int set); // put이면 마지막 인자가 넣을 값
typedef struct { const char *name; Member fn; u8 fl, min; } Mem;
typedef struct Kind { const char *name; const Mem *t; int n; void (*drop)(void *); } Kind;
#define KIND(id, name, drop, ...) static const Mem m_##id[] = {__VA_ARGS__}; static const Kind K_##id = {name, m_##id, LEN(m_##id), drop}
#define ME(id) static V id(Obj *o, V *a, int n, int set)
#define DATA(o) ((o)->u.host.p)
#define SLOT(o, i) (O((o)->u.host.v)->el[i])

static NORETURN void fail_hr(u32 hr, Str *msg) {
  Obj *e = mk(C_ERROR, P_error); padd(e, a_message, VS(msg), P_W | P_C); padd(e, A("description"), VS(msg), P_W | P_C); padd(e, A("number"), INT(hr), P_W | P_C); throw_(VO(e));
}
#define FAIL(hr, msg) fail_hr(hr, str8(msg))
static NORETURN void no_member(void) { FAIL(0x800a01b6, "Object doesn't support this property or method"); }
static NORETURN void bad_arg(void) { FAIL(0x800a0005, "Invalid procedure call or argument"); }
static Obj *host(const Kind *k, void *p, int slots) { Obj *o = mk(C_HOST, 0); o->u.host.k = k; o->u.host.p = p; o->u.host.v = slots ? VO(arr(slots)) : UNDEF; for (int i = 0; i < slots; i++) SLOT(o, i) = UNDEF; return o; }
static int like(Str *k, const char *s) { u16 *c = chars(k); u32 i = 0; for (; i < k->len && s[i]; i++) if (c[i] != (u8)s[i] && ((c[i] | 32) != (s[i] | 32) || (c[i] | 32) - 'a' > 25u)) return 0; return i == k->len && !s[i]; }
static const Mem *member(Obj *o, Str *k) { const Kind *t = o->u.host.k; for (int i = 0; i < t->n; i++) if (k ? like(k, t->t[i].name) : t->t[i].fl & DEF) return &t->t[i]; return 0; }
static V enter(Obj *o, const Mem *m, V *a, int n, int set) {
  Doing was = g_doing; g_doing.kind = o->u.host.k->name; g_doing.name = m->name;
  if (n - set < m->min) FAIL(0x800a01c2, "Wrong number of arguments or invalid property assignment");
  V v = m->fn(o, a, n, set); g_doing = was; return v;
}
/// k가 0이면 이름 없이 부른 것
static V host_call(Obj *o, Str *k, V *a, int n) {
  const Mem *m = member(o, k); if (!m) no_member();
  if (m->fl & (CALL_ | X) || !n) { if (!(m->fl & (CALL_ | R))) no_member(); return enter(o, m, a, n, 0); }
  V v = enter(o, m, 0, 0, 0); if (!is_obj(v) || O(v)->h.a != C_HOST) no_member(); return host_call(O(v), 0, a, n); // WScript.Arguments(0)
}
static V host_get(Obj *o, Str *k) { const Mem *m = member(o, k); if (!m || !(m->fl & R) || m->min) no_member(); return enter(o, m, 0, 0, 0); }
static void host_put(Obj *o, Str *k, V *a, int n) {
  const Mem *m = member(o, k); if (!m) no_member();
  if (n > 1 && !(m->fl & X)) { V v = enter(o, m, 0, 0, 0); if (!is_obj(v) || O(v)->h.a != C_HOST) no_member(); host_put(O(v), 0, a, n); return; }
  if (!(m->fl & W)) no_member(); enter(o, m, a, n, 1);
}
static int host_odd(Obj *o) { return !o->u.host.k->t->name; }
static V host_prim(Obj *o) { const Mem *m = member(o, 0); if (!m || m->min || !(m->fl & R)) no_member(); return enter(o, m, 0, 0, 0); }

