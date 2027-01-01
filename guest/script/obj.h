// 물건: 속성, 배열, 값 바꾸기, 부르기. 규칙의 번호는 ECMAScript 5.1의 절이다.
typedef struct { V v; Obj *g, *s; u32 fl; } D; // 속성 하나의 설명
static Obj *g_global, *P_object, *P_function, *P_array, *P_string, *P_number, *P_boolean, *P_date, *P_regexp, *P_error, *g_thrower;
static Obj *P_errs[6];
static const char *const ERRS[] = {"EvalError", "RangeError", "ReferenceError", "SyntaxError", "TypeError", "URIError"};
static Str *a_length, *a_prototype, *a_constructor, *a_valueOf, *a_toString, *a_index, *a_input, *a_message, *a_name, *a_lastIndex, *a_get, *a_set, *a_value, *a_writable, *a_enumerable, *a_configurable, *a_callee, *a_toJSON, *a_empty, *a_undefined;
static int g_odd;  // 배열 칸처럼 생긴 이름에 별난 속성을 단 물건이 어딘가 있다. 없으면 배열에 넣을 때 조상을 안 봐도 된다
static Obj *g_new; // new로 불렸으면 그 함수
typedef struct Frame Frame;
struct Frame { Scope *sc, *vars; V self, val; Fn *fn; Str *label; Node *at; Frame *up; Obj *me; };
typedef struct Try { void *jb[5]; struct Try *up; Frame *fr; } Try;
static Try *g_try; static V g_exc; static Frame *g_fr;
static struct { Src *src; u32 pos; int syn; } g_where; // 마지막으로 던진 자리. 아무도 안 받으면 알려 준다

typedef struct { const char *kind, *name; } Doing;
static Doing g_doing; // 지금 일하고 있는 본디 함수의 이름. 범인 찾기가 되감은 순간에 읽는다(core/src/script.rs)
static V host_call(Obj *o, Str *k, V *a, int n), host_get(Obj *o, Str *k), host_prim(Obj *o);
static void host_put(Obj *o, Str *k, V *a, int n);
static int host_odd(Obj *o); // 바이트 묶음처럼 스크립트가 속을 볼 수 없는 것인가
static NOINLINE NORETURN void toss(V v) { g_exc = v; if (!g_try) { fputs("exception outside\n", stderr); exit(9); } g_fr = g_try->fr; __builtin_longjmp(g_try->jb, 1); }
static NOINLINE NORETURN void throw_(V v) {
  g_where.src = g_errsrc; g_where.pos = g_errpos; g_where.syn = g_errsrc != 0; g_errsrc = 0;
  for (Frame *f = g_fr; f && !g_where.src; f = f->up) if (f->at) g_where.src = f->fn->src, g_where.pos = f->at->pos;
  toss(v);
}
static Obj *mk(int cls, Obj *proto) { Obj *o = cell(K_OBJ, sizeof(Obj)); o->h.a = cls; o->proto = proto; o->u.v = UNDEF; return o; }
static void reindex(Obj *o) {
  u32 j = 0;
  for (u32 i = 0; i < o->n; i++) if (!(o->p[i].fl & P_DEAD)) o->p[j++] = o->p[i];
  o->n = o->live = j; free(o->ix); o->ix = 0;
  if (o->n < 8 && o->cap <= 8) return;
  for (o->ixn = 32; o->ixn < o->cap * 2; o->ixn *= 2);
  o->ix = more(o->ixn * 4);
  for (u32 i = 0; i < o->n; i++) { u32 h = o->p[i].k->hash & (o->ixn - 1); while (o->ix[h]) h = (h + 1) & (o->ixn - 1); o->ix[h] = i + 1; }
}
static inline Prop *pfind(Obj *o, Str *k) {
  if (!o->ix) { for (Prop *p = o->p, *e = p + o->n; p < e; p++) if (p->k == k && !(p->fl & P_DEAD)) return p; return 0; }
  for (u32 h = k->hash & (o->ixn - 1); o->ix[h]; h = (h + 1) & (o->ixn - 1)) { Prop *p = &o->p[o->ix[h] - 1]; if (p->k == k && !(p->fl & P_DEAD)) return p; }
  return 0;
}
static Prop *padd(Obj *o, Str *k, V v, u32 fl) {
  if (o->n == o->cap) { if (o->live < o->n / 2) reindex(o); else { o->p = grow(o->p, (o->cap = o->cap ? o->cap * 2 : 4) * sizeof(Prop)); if (o->cap > 8) reindex(o); } }
  Prop *p = &o->p[o->n++]; p->k = k; p->v = v; p->set = 0; p->fl = fl; o->live++;
  if (o->ix) { u32 h = k->hash & (o->ixn - 1); while (o->ix[h]) h = (h + 1) & (o->ixn - 1); o->ix[h] = o->n; }
  if (k->idx != ~0u && ((fl & P_ACC) || !(fl & P_W))) g_odd = 1;
  return p;
}
/// 함수의 length와 prototype은 누가 물을 때 만든다. 만들어만 두고 안 쓰는 함수가 훨씬 많다.
static NOINLINE void ripe(Obj *o) {
  if (o->h.a != C_FUNCTION || o->thin || !o->u.f.f) return;
  o->thin = 1;
  padd(o, a_length, INT(o->u.f.f->np), g_old ? 0 : P_C);
  if (o->ctor) { Obj *p = mk(C_OBJECT, P_object); padd(p, a_constructor, VO(o), P_W | P_C); padd(o, a_prototype, VO(p), P_W); }
}
static V *arg_slot(Obj *o, u32 i) { return o->h.a == C_ARGS && o->u.args.map && i < o->u.args.n && o->u.args.map[i] >= 0 ? &o->u.args.sc->v[o->u.args.map[i]] : 0; }
static int own(Obj *o, Str *k, D *d) {
  d->g = d->s = 0;
  if (o->h.a == C_ARRAY || o->h.a == C_ARGS) {
    if (k->idx != ~0u && o->el) { if (k->idx < o->len && o->el[k->idx] != EMPTY) { V *m = arg_slot(o, k->idx); d->v = m ? *m : o->el[k->idx]; d->fl = P_ALL; return 1; } return 0; }
    if (k == a_length && o->h.a == C_ARRAY) { d->v = NUM(o->len); d->fl = o->lenro ? 0 : P_W; return 1; }
  } else if (o->h.a == C_STRING && is_str(o->u.v)) {
    Str *s = S(o->u.v);
    if (k->idx < s->len && !g_old) { d->v = VS(str16(chars(s) + k->idx, 1)); d->fl = P_E; return 1; }
    if (k == a_length) { d->v = INT(s->len); d->fl = 0; return 1; }
  } else if (o->h.a == C_FUNCTION && !o->thin && (k == a_length || k == a_prototype)) ripe(o);
  Prop *p = pfind(o, k);
  if (!p) return 0;
  d->fl = p->fl;
  if (p->fl & P_ACC) { d->v = UNDEF; d->g = is_obj(p->v) ? O(p->v) : 0; d->s = p->set; }
  else { V *m = k->idx != ~0u ? arg_slot(o, k->idx) : 0; d->v = m ? *m : p->v; }
  return 1;
}
static V call(V f, V self, V *a, int n);
static int find(Obj *o, Str *k, D *d) { for (; o; o = o->proto) if (own(o, k, d)) return 1; return 0; }
static V oget_(Obj *o, Str *k, V self) {
  D d;
  if (o->h.a == C_HOST) return host_get(o, k);
  if (k->idx == ~0u && k != a_length && k != a_prototype) { // 별난 속성이 없는 이름은 표만 보면 된다
    for (; o; o = o->proto) { Prop *p = pfind(o, k); if (p) { if (p->fl & P_ACC) return is_obj(p->v) ? call(p->v, self, 0, 0) : UNDEF; return p->v; } }
    return UNDEF;
  }
   if (!find(o, k, &d)) return UNDEF; if (d.fl & P_ACC) return d.g ? call(VO(d.g), self, 0, 0) : UNDEF; return d.v; }
static inline V oget(Obj *o, Str *k) { return oget_(o, k, VO(o)); }
#define GET(o, name) oget(o, A(name))

static V to_prim(V v, int hint); // 1 수, 2 글자
static Str *to_str(V v);
static double to_num(V v);
static Obj *to_obj(V v);
static const char *name_of(Str *s) { static char b[4][80]; static int i; char *q = b[i = (i + 1) & 3]; u32 n = s->len < 24 ? s->len : 24, j = 0; u16 *c = chars(s); for (u32 k = 0; k < n; k++) { u32 x = c[k]; if (x < 128) q[j++] = x; else if (x < 0x800) q[j++] = 0xc0 | x >> 6, q[j++] = 0x80 | (x & 63); else q[j++] = 0xe0 | x >> 12, q[j++] = 0x80 | (x >> 6 & 63), q[j++] = 0x80 | (x & 63); } q[j] = 0; return q; }
static NORETURN void failf(const char *kind, const char *fmt, Str *s) { char b[200]; snprintf(b, sizeof b, fmt, name_of(s)); fail(kind, b); }

// ---- 수와 글자 ----
/// 소수의 십진 자릿수를 모두 정확히. 반올림은 이 위에서 한다
typedef struct { char d[1100]; int n, e; } Dec; // 0.d1d2… × 10^e
static void dec_of(double x, Dec *o) {
  static u32 w[130]; int n, ex; u64 m = (u64)ldexp(frexp(x, &ex), 53); ex -= 53;
  w[0] = (u32)(m % 1000000000); w[1] = (u32)(m / 1000000000); n = 2; int pt = 0;
  for (; ex > 0; ex--) { u32 c = 0; for (int i = 0; i < n; i++) { u32 t = w[i] * 2 + c; c = t >= 1000000000; w[i] = c ? t - 1000000000 : t; } if (c) w[n++] = c; }
  // 2로 나누는 대신 5를 곱하고 소수점을 옮긴다
  for (; ex < 0; ex++) { u64 c = 0; for (int i = 0; i < n; i++) { u64 t = (u64)w[i] * 5 + c; w[i] = (u32)(t % 1000000000); c = t / 1000000000; } if (c) w[n++] = (u32)c; pt++; }
  while (n > 1 && !w[n - 1]) n--;
  int k = snprintf(o->d, 12, "%u", w[n - 1]);
  for (int i = n - 1; i--;) { u32 t = w[i]; for (int j = 9; j--; t /= 10) o->d[k + j] = '0' + t % 10; k += 9; }
  o->e = k - pt; while (k > 1 && o->d[k - 1] == '0') k--; o->n = k;
}
static void dec_round(Dec *o, int n) { // 앞의 n자리만. 딱 가운데면 올린다
  if (n >= o->n) return;
  int up = n >= 0 && o->d[n < 0 ? 0 : n] >= '5';
  o->n = n < 0 ? 0 : n;
  if (up) { int i = o->n; while (i && o->d[i - 1] == '9') i--; if (!i) { o->d[0] = '1'; o->n = 1; o->e++; } else { o->d[i - 1]++; o->n = i; } }
}
static void shortest(double x, Dec *o) { // 되읽으면 같은 수가 되는 가장 짧은 것
  Dec full; dec_of(x, &full);
  for (int n = x < 1e-290 ? 1 : full.n < 15 ? full.n : 15;; n++) { // 보통은 열다섯 자리까지 다 적어도 되읽힌다. 아주 작은 수는 자릿수가 모자라 하나부터 본다
    *o = full; dec_round(o, n);
    while (o->n > 1 && o->d[o->n - 1] == '0') o->n--;
    if (n >= 17 || n >= full.n) return;
    char b[40]; memcpy(b + 2, o->d, o->n); b[0] = '0'; b[1] = '.'; snprintf(b + 2 + o->n, 10, "e%d", o->e);
    if (strtod(b, 0) == x) return;
  }
}
Str *num_str(double x) {
  char b[40]; int n = 0;
  if (x != x) return str8("NaN");
  if (x == 0) return str8("0");
  if (x == (i32)x) { snprintf(b, sizeof b, "%d", (int)x); return str8(b); }
  if (x < 0) b[n++] = '-', x = -x;
  if (x > 1.7976931348623157e308) { strcpy(b + n, "Infinity"); return str8(b); }
  Dec o; shortest(x, &o);
  if (o.n <= o.e && o.e <= 21) { memcpy(b + n, o.d, o.n); memset(b + n + o.n, '0', o.e - o.n); n += o.e; }
  else if (0 < o.e && o.e <= 21) { memcpy(b + n, o.d, o.e); n += o.e; b[n++] = '.'; memcpy(b + n, o.d + o.e, o.n - o.e); n += o.n - o.e; }
  else if (-6 < o.e && o.e <= 0) { b[n++] = '0'; b[n++] = '.'; memset(b + n, '0', -o.e); n -= o.e; memcpy(b + n, o.d, o.n); n += o.n; }
  else { b[n++] = o.d[0]; if (o.n > 1) { b[n++] = '.'; memcpy(b + n, o.d + 1, o.n - 1); n += o.n - 1; } n += snprintf(b + n, 10, "e%c%d", o.e > 0 ? '+' : '-', abs(o.e - 1)); }
  b[n] = 0; return str8(b);
}
static double str_num(Str *s) {
  const u16 *p = chars(s); u32 n = s->len;
  while (n && is_ws(*p)) p++, n--;
  while (n && is_ws(p[n - 1])) n--;
  if (!n) return 0;
  if (n > 2 && p[0] == '0' && (p[1] | 32) == 'x') { double v = 0; for (u32 i = 2; i < n; i++) { int h = hexv(p[i]); if (h < 0) return NAN; v = v * 16 + h; } return v; }
  u32 i = 0, k; int neg = 0, any = 0;
  if (p[0] == '+' || p[0] == '-') neg = p[i++] == '-';
  if (n - i == 8) { static const char inf[] = "Infinity"; for (k = 0; k < 8 && p[i + k] == (u8)inf[k]; k++); if (k == 8) return neg ? -INFINITY : INFINITY; }
  for (k = i; k < n && p[k] - '0' < 10u; k++) any = 1;
  if (k < n && p[k] == '.') for (k++; k < n && p[k] - '0' < 10u; k++) any = 1;
  if (!any) return NAN;
  if (k < n && (p[k] | 32) == 'e') { k++; if (k < n && (p[k] == '+' || p[k] == '-')) k++; if (k >= n) return NAN; while (k < n && p[k] - '0' < 10u) k++; }
  return k == n ? dec16(p, n) : NAN;
}
static double to_num(V v) { if (is_int(v)) return (i32)v; if (is_dbl(v)) return dbl(v); if (is_str(v)) return str_num(S(v)); if (is_obj(v)) return to_num(to_prim(v, 1)); return v == UNDEF ? NAN : v == TRUE_; }
static i32 d_i32(double d) { if (d > -2147483649.0 && d < 2147483648.0) return (i32)d; if (d != d || d - d != 0) return 0; d = fmod(trunc(d), 4294967296.0); return (i32)(u32)(d < 0 ? d + 4294967296.0 : d); }
static inline i32 to_i32(V v) { return is_int(v) ? (i32)v : d_i32(to_num(v)); }
static double to_int(V v) { if (is_int(v)) return (i32)v; double d = to_num(v); return d != d ? 0 : trunc(d); }
static int truthy(V v) { if (is_int(v)) return (i32)v != 0; if (is_dbl(v)) { double d = dbl(v); return d == d && d != 0; } if (is_str(v)) return S(v)->len != 0; return is_obj(v) || v == TRUE_; }
static Str *to_str(V v) {
  if (is_str(v)) return S(v);
  if (is_int(v)) { char b[12], *p = b + 11; i32 i = (i32)v; u32 u = i < 0 ? 0u - i : i; *p = 0; do *--p = '0' + u % 10; while (u /= 10); if (i < 0) *--p = '-'; return str8(p); }
  if (is_dbl(v)) return num_str(dbl(v));
  if (is_obj(v)) return to_str(to_prim(v, 2));
  return v == UNDEF ? a_undefined : str8(v == NUL ? "null" : v == TRUE_ ? "true" : "false");
}
static Str *key(V v) { return atom(to_str(v)); }
static V to_prim(V v, int hint) {
  if (!is_obj(v)) return v;
  Obj *o = O(v); if (o->h.a == C_HOST) { v = host_prim(o); return is_obj(v) ? to_prim(v, hint) : v; } if (!hint) hint = o->h.a == C_DATE ? 2 : 1;
  for (int i = 0; i < 2; i++) { V f = oget(o, (hint == 2) ^ i ? a_toString : a_valueOf); if (is_obj(f) && O(f)->h.a == C_FUNCTION) { f = call(f, v, 0, 0); if (!is_obj(f)) return f; } }
  fail("TypeError", "Object doesn't support this property or method");
}
static Obj *to_obj(V v) {
  if (is_obj(v)) return O(v);
  if (is_none(v)) fail("TypeError", "Object expected");
  Obj *o = is_str(v) ? mk(C_STRING, P_string) : is_num(v) ? mk(C_NUMBER, P_number) : mk(C_BOOLEAN, P_boolean);
  o->u.v = v; return o;
}
static Obj *proto_of(V v) { return is_str(v) ? P_string : is_num(v) ? P_number : P_boolean; }
static inline int callable(V v) { return is_obj(v) && O(v)->h.a == C_FUNCTION; }

// ---- 속성 바꾸기 ----
/// 빽빽한 배열을 흩어진 배열로. 칸마다 다른 성질을 달거나 번호가 멀리 뛸 때
static Str *idx_str(u32 i) { char b[12]; snprintf(b, sizeof b, "%u", i); return A(b); }
static NOINLINE void spread(Obj *o) { V *el = o->el; u32 n = o->len < o->ecap ? o->len : o->ecap; if (!el) return; o->el = 0; Obj *hold = mk(C_ARRAY, 0); hold->el = el; hold->len = hold->ecap = n; for (u32 i = 0; i < n; i++) if (el[i] != EMPTY) padd(o, idx_str(i), el[i], P_ALL); hold->el = 0; free(el); o->ecap = 0; o->thin = 1; }
static void room(Obj *o, u32 n) { if (n > o->ecap || !o->el) { u32 c = o->ecap ? o->ecap : 4; while (c < n) c = c < 0x40000000 ? c * 2 : n; o->el = grow(o->el, (size_t)c * 8); for (u32 i = o->ecap; i < c; i++) o->el[i] = EMPTY; o->ecap = c; } }
static Obj *arr(u32 n) { Obj *o = mk(C_ARRAY, P_array); room(o, n ? n : 1); o->len = n; return o; }
static inline void push(Obj *o, V v) { room(o, o->len + 1); o->el[o->len++] = v; }
static int reject(int thr, const char *m) { if (thr) fail("TypeError", m); return 0; }
static int del(Obj *o, Str *k, int thr) {
  D d; if (!own(o, k, &d)) return 1;
  if (!(d.fl & P_C)) return reject(thr, "Object doesn't support this action");
  if (k->idx != ~0u && o->h.a == C_ARGS && o->u.args.map && k->idx < o->u.args.n) o->u.args.map[k->idx] = -1;
  if (k->idx != ~0u && o->el) { o->el[k->idx] = EMPTY; return 1; }
  Prop *p = pfind(o, k); p->fl = P_DEAD; p->v = UNDEF; o->live--; return 1;
}
static int set_len(Obj *o, V v, int thr) {
  double d = to_num(v); u32 n = (u32)(d >= 0 && d < 4294967296.0 ? d : 0);
  if (n != d || to_num(v) != d) fail("RangeError", "Array length must be a finite positive integer");
  if (n == o->len) return 1;
  if (o->lenro) return reject(thr, "Object doesn't support this action");
  if (o->el) { if (n > o->len) { if (n > o->ecap && n - o->len > 65536) { spread(o); } else room(o, n); } else for (u32 i = n; i < o->len; i++) o->el[i] = EMPTY; o->len = n; return 1; }
  while (o->len > n) { // 뒤에서부터 지우다가 못 지우는 칸이 나오면 거기서 멈춘다
    u32 top = 0; int any = 0; for (u32 i = 0; i < o->n; i++) if (!(o->p[i].fl & P_DEAD) && o->p[i].k->idx != ~0u && o->p[i].k->idx < o->len && o->p[i].k->idx >= n && (!any || o->p[i].k->idx > top)) top = o->p[i].k->idx, any = 1;
    if (!any) break;
    Str *k = idx_str(top); if (!(pfind(o, k)->fl & P_C)) { o->len = top + 1; return reject(thr, "Object doesn't support this action"); }
    del(o, k, 0); o->len = top;
  }
  o->len = n; return 1;
}
static int same(V a, V b) { if (is_num(a) && is_num(b)) { double x = num_of(a), y = num_of(b); return x != x ? y != y : x == y && signbit(x) == signbit(y); } return is_str(a) && is_str(b) ? str_eq(S(a), S(b)) : a == b; }
enum { H_V = 1, H_W = 2, H_E = 4, H_C = 8, H_G = 16, H_S = 32 }; // 설명에 무엇이 적혀 있었나
/// 8.12.9와 15.4.5.1
static int define(Obj *o, Str *k, D *d, u32 has, int thr) {
  static const char no[] = "Cannot redefine property";
  if (o->h.a == C_ARRAY && k == a_length) {
    if ((has & H_C && d->fl & P_C) || (has & H_E && d->fl & P_E) || has & (H_G | H_S)) return reject(thr, no);
    if (has & H_V) { double x = to_num(d->v); if (o->lenro && x != o->len && x >= 0 && x == (u32)x) return reject(thr, no); int ok = set_len(o, d->v, 0); if (has & H_W && !(d->fl & P_W)) o->lenro = 1; if (!ok) return reject(thr, no); }
    if (has & H_W) { if (d->fl & P_W) { if (o->lenro) return reject(thr, no); } else o->lenro = 1; }
    return 1;
  }
  int cell_ = k->idx != ~0u && (o->h.a == C_ARRAY || o->h.a == C_ARGS);
  if (cell_ && o->h.a == C_ARRAY && k->idx >= o->len && o->lenro) return reject(thr, no);
  D c; u32 fl = d->fl, acc = has & (H_G | H_S);
  if (!own(o, k, &c)) {
    if (o->h.b) return reject(thr, "Object is not extensible");
    if (acc) { Prop *p; if (cell_) spread(o); p = padd(o, k, d->g ? VO(d->g) : UNDEF, P_ACC | (fl & (P_E | P_C))); p->set = d->s; }
    else if (cell_ && o->el && (fl & P_ALL) == P_ALL && (k->idx < o->ecap || k->idx - o->len < 65536)) { room(o, k->idx + 1); o->el[k->idx] = d->v; }
    else { if (cell_) spread(o); padd(o, k, d->v, fl & P_ALL); }
    if (cell_ && k->idx >= o->len && o->h.a == C_ARRAY) o->len = k->idx + 1;
    if (cell_ && o->h.a == C_ARGS && o->el && k->idx >= o->len) o->len = k->idx + 1;
    return 1;
  }
  u32 was = c.fl & P_ACC;
  if (!(c.fl & P_C)) {
    if (has & H_C && fl & P_C) return reject(thr, no);
    if (has & H_E && !(fl & P_E) != !(c.fl & P_E)) return reject(thr, no);
    if (acc ? !was : was && has & (H_V | H_W)) return reject(thr, no);
    if (acc && ((has & H_G && d->g != c.g) || (has & H_S && d->s != c.s))) return reject(thr, no);
    if (!was && !acc && !(c.fl & P_W) && ((has & H_W && fl & P_W) || (has & H_V && !same(d->v, c.v)))) return reject(thr, no);
  }
  u32 nf = c.fl & (P_E | P_C);
  if (has & H_E) nf = (nf & ~P_E) | (fl & P_E);
  if (has & H_C) nf = (nf & ~P_C) | (fl & P_C);
  V *m = k->idx != ~0u ? arg_slot(o, k->idx) : 0;
  if (acc || (was && !(has & (H_V | H_W)))) {
    nf |= P_ACC; if (m) o->u.args.map[k->idx] = -1;
    if (cell_) spread(o);
    if (k->idx != ~0u) g_odd = 1;
    Prop *p = pfind(o, k); Obj *g = has & H_G ? d->g : was ? c.g : 0, *s = has & H_S ? d->s : was ? c.s : 0;
    if (!p) return 1;
    p->fl = nf; p->v = g ? VO(g) : UNDEF; p->set = s; return 1;
  }
  nf |= has & H_W ? fl & P_W : was ? 0 : c.fl & P_W;
  V v = has & H_V ? d->v : was ? UNDEF : c.v;
  if (m) { if (has & H_V) *m = v; if (!(nf & P_W)) o->u.args.map[k->idx] = -1; }
  if (cell_ && o->el) { if (nf == P_ALL) { o->el[k->idx] = v; return 1; } spread(o); }
  Prop *p = pfind(o, k);
  if (!p) return 1; // 글자 물건의 칸. 바뀌는 것이 없어야만 여기까지 온다
  if (k->idx != ~0u && !(nf & P_W)) g_odd = 1;
  p->fl = nf; p->v = v; p->set = 0; return 1;
}
static void def(Obj *o, Str *k, V v, u32 fl) { D d = {v, 0, 0, fl}; define(o, k, &d, H_V | H_W | H_E | H_C, 0); }
/// 8.12.5. self는 감싼 값이면 원래 값
static NOINLINE int oput_(Obj *o, Str *k, V v, V self, int thr) {
  D d;
  if (o->h.a == C_HOST) { host_put(o, k, &v, 1); return 1; }
  if (own(o, k, &d) && !(d.fl & P_ACC)) {
    if (!(d.fl & P_W) || !is_obj(self)) return reject(thr, "Object doesn't support this action");
    if (o->h.a == C_ARRAY && k == a_length) return set_len(o, v, thr);
    V *m = k->idx != ~0u ? arg_slot(o, k->idx) : 0;
    if (m) *m = v;
    if (k->idx != ~0u && o->el) o->el[k->idx] = v; else { Prop *p = pfind(o, k); if (p) p->v = v; }
    return 1;
  }
  if (find(o, k, &d)) {
    if (d.fl & P_ACC) { if (!d.s) return reject(thr, "Object doesn't support this action"); call(VO(d.s), self, &v, 1); return 1; }
    if (!(d.fl & P_W)) return reject(thr, "Object doesn't support this action");
  }
  if (!is_obj(self)) return reject(thr, "Object doesn't support this action");
  D n = {v, 0, 0, P_ALL}; return define(o, k, &n, H_V | H_W | H_E | H_C, thr);
}
static inline void oput(Obj *o, Str *k, V v) { Prop *p; if (o->h.a < C_ARRAY && (p = pfind(o, k)) && (p->fl & (P_W | P_ACC)) == P_W) p->v = v; else oput_(o, k, v, VO(o), 0); }
#define oput_t(o, k, v) oput_(o, k, v, VO(o), 1)

// ---- 배열 칸 ----
static V geti(Obj *o, u32 i) { if (o->el && i < o->len && o->el[i] != EMPTY && !(o->h.a == C_ARGS && o->u.args.map)) return o->el[i]; return oget(o, idx_str(i)); }
static void puti(Obj *o, u32 i, V v) {
  if (o->h.a == C_ARRAY && o->el) {
    if (i < o->len && o->el[i] != EMPTY) { o->el[i] = v; return; }
    if (!g_odd && !o->h.b && !o->lenro && i != ~0u && (i < o->ecap || i - o->len < 65536)) { room(o, i + 1); o->el[i] = v; if (i >= o->len) o->len = i + 1; return; }
  }
  oput(o, idx_str(i), v);
}
static NORETURN void nothing(Str *k);
static NOINLINE V get_idx(V b, V i) {
  if (is_obj(b) && is_int(i) && (i32)i >= 0) return geti(O(b), (u32)i);
  if (is_none(b)) nothing(to_str(i));
  if (is_str(b) && is_int(i) && !g_old) { Str *s = S(b); if ((u32)i < s->len) return VS(str16(chars(s) + (u32)i, 1)); }
  Str *k = key(i);
  if (is_str(b)) { if (k == a_length) return INT(S(b)->len); if (k->idx < S(b)->len && !g_old) return VS(str16(chars(S(b)) + k->idx, 1)); }
  return oget_(is_obj(b) ? O(b) : proto_of(b), k, b);
}
static V get_dot(V b, Str *k) {
  if (is_obj(b)) return oget_(O(b), k, b);
  if (is_str(b) && k == a_length) return INT(S(b)->len);
  if (is_none(b)) nothing(k);
  return oget_(proto_of(b), k, b);
}
static void put_dot(V b, Str *k, V v) { if (is_obj(b)) oput(O(b), k, v); else if (is_none(b)) failf("TypeError", "'%s' is null or not an object", k); else if (!is_str(b) || (k != a_length && k->idx >= S(b)->len)) oput_(proto_of(b), k, v, b, 0); }
static NOINLINE void put_idx(V b, V i, V v) { if (is_obj(b) && is_int(i) && (i32)i >= 0) puti(O(b), (u32)i, v); else { if (is_none(b)) failf("TypeError", "'%s' is null or not an object", to_str(i)); put_dot(b, key(i), v); } }

// ---- 이름 늘어놓기 ----
/// 제 속성의 이름들. 숨은 것까지 셀지는 all
static void names(Obj *o, Obj *to, int all) {
  ripe(o);
  if (o->h.a == C_STRING && !g_old) for (u32 i = 0; i < S(o->u.v)->len; i++) push(to, VS(idx_str(i)));
  if (o->el) for (u32 i = 0; i < o->len; i++) if (o->el[i] != EMPTY) push(to, VS(idx_str(i)));
  if (all && (o->h.a == C_STRING || o->h.a == C_ARRAY)) push(to, VS(a_length));
  for (u32 i = 0; i < o->n; i++) if (!(o->p[i].fl & P_DEAD) && (all || o->p[i].fl & P_E)) push(to, VS(o->p[i].k));
}

// ---- 오류 ----
static int code_of(Str *m);
static Obj *mk_err(const char *kind, Str *msg) {
  Obj *p = P_error; for (int i = 0; i < 6; i++) if (!strcmp(kind, ERRS[i])) p = P_errs[i];
  Obj *e = mk(C_ERROR, p); padd(e, a_message, VS(msg), P_W | P_C);
  if (g_old) { padd(e, A("description"), VS(msg), P_W | P_C); padd(e, A("number"), INT((i32)(0x800a0000u + code_of(msg))), P_W | P_C); }
  return e;
}
static void fail(const char *kind, const char *msg) { throw_(VO(mk_err(kind, str8(msg)))); }

// ---- 부르기 ----
static V run_fn(Obj *o, V self, V *a, int n);
static V call(V f, V self, V *a, int n) {
  char here; if (&here < g_bottom) fail("RangeError", "Out of stack space");
  if (!callable(f)) { if (is_obj(f) && O(f)->h.a == C_HOST) return host_call(O(f), 0, a, n); fail("TypeError", "Function expected"); }
  Obj *o = O(f);
  if (o->u.f.to) { // bind
    u32 k = o->u.f.n - 1; V *b = alloca((k + n) * 8 + 8); memcpy(b, o->u.f.args + 1, k * 8); memcpy(b + k, a, n * 8);
    if (g_new) { g_new = o->u.f.to; return call(VO(g_new), self, b, k + n); }
    return call(VO(o->u.f.to), o->u.f.args[0], b, k + n);
  }
  if (o->u.f.fn) { Doing was = g_doing; g_doing.kind = ""; g_doing.name = o->u.f.nm; V v = o->u.f.fn(self, a, n); g_doing = was; return v; } // 본디 함수는 g_new를 먼저 읽고 지운다
  g_new = 0;
  return run_fn(o, is_obj(self) ? self : is_none(self) ? VO(g_global) : VO(to_obj(self)), a, n);
}
static V construct(V f, V *a, int n) {
  if (!callable(f) || !O(f)->ctor) fail("TypeError", g_old && !callable(f) ? "Object expected" : "Object doesn't support this action");
  Obj *o = O(f); while (o->u.f.to) { u32 k = o->u.f.n - 1; V *b = alloca((k + n) * 8 + 8); memcpy(b, o->u.f.args + 1, k * 8); memcpy(b + k, a, n * 8); a = b; n += k; o = o->u.f.to; }
  if (o->u.f.fn) { g_new = o; V r = o->u.f.fn(UNDEF, a, n); g_new = 0; return r; }
  V p = oget(o, a_prototype); Obj *s = mk(C_OBJECT, is_obj(p) ? O(p) : P_object);
  V r = call(VO(o), VO(s), a, n);
  return is_obj(r) ? r : VO(s);
}
static Obj *native(Native fn, const char *name, int len, int ctor) { Obj *o = mk(C_FUNCTION, P_function); o->u.f.fn = fn; o->u.f.nm = name; o->u.f.f = 0; o->u.f.sc = 0; o->u.f.to = 0; o->u.f.args = 0; o->u.f.n = 0; o->ctor = ctor; padd(o, a_length, INT(len), g_old ? 0 : P_C); if (!g_old) padd(o, A("name"), VS(A(name)), P_C); return o; }
static void method(Obj *o, const char *name, Native fn, int len) { padd(o, A(name), VO(native(fn, name, len, 0)), P_W | P_C); }

// ---- 견주기 ----
static int strict(V a, V b) { if (is_num(a) && is_num(b)) return num_of(a) == num_of(b); return is_str(a) && is_str(b) ? str_eq(S(a), S(b)) : a == b; }
static int loose(V a, V b) {
  for (;;) {
    if ((is_num(a) && is_num(b)) || (is_str(a) && is_str(b)) || (is_obj(a) && is_obj(b)) || (is_bool(a) && is_bool(b))) return strict(a, b);
    if (is_none(a) || is_none(b)) return is_none(a) && is_none(b);
    if (is_obj(a)) a = to_prim(a, 0); else if (is_obj(b)) b = to_prim(b, 0);
    else { a = DBL(to_num(a)); b = DBL(to_num(b)); }
  }
}
/// a < b. 견줄 수 없으면 -1
static int less(V a, V b) { if (is_str(a) && is_str(b)) return str_cmp(S(a), S(b)) < 0; double x = to_num(a), y = to_num(b); return x != x || y != y ? -1 : x < y; }
static int instance(V a, V f) {
  if (!callable(f)) fail("TypeError", "Function expected");
  Obj *c = O(f); while (c->u.f.to) c = c->u.f.to;
  if (!is_obj(a)) return 0;
  V p = oget(c, a_prototype); if (!is_obj(p)) fail("TypeError", "Object expected");
  for (Obj *o = O(a)->proto; o; o = o->proto) if (o == O(p)) return 1;
  return 0;
}
