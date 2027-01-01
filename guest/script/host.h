// 스크립트가 쓰는 윈도우의 물건들: WScript, 파일(FileSystemObject), 셸, 통신(XMLHTTP), 바이너리(ADODB.Stream) 따위.
// 진짜 윈도우에서는 저마다 COM DLL에 들어 있다. 여기서는 실행기 안에 두고, 실제 일은 보통 프로그램처럼 윈도우 함수를 불러서 한다.
// 그래서 파일 기록, 통신 기록, 되감기, 범인 찾기가 exe와 똑같이 된다.
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winhttp.h>

// ---- 물건의 틀 ----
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
static NORETURN void sysfail(u32 e) {
  if (e == ERROR_FILE_NOT_FOUND) FAIL(0x800a0035, "File not found"); if (e == ERROR_PATH_NOT_FOUND) FAIL(0x800a004c, "Path not found");
  if (e == ERROR_ACCESS_DENIED || e == ERROR_SHARING_VIOLATION || e == ERROR_DIR_NOT_EMPTY) FAIL(0x800a0046, "Permission denied"); if (e == ERROR_FILE_EXISTS || e == ERROR_ALREADY_EXISTS) FAIL(0x800a003a, "File already exists"); bad_arg();
}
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

/// 윈도우 함수에 넘길 글자. 가까운 몇십 번만 쓰고 돌려 쓴다
static wchar_t *wide(Str *s) { static wchar_t *ring[32]; static int i; i = (i + 1) & 31; free(ring[i]); wchar_t *p = ring[i] = more(s->len * 2 + 2); memcpy(p, chars(s), s->len * 2); p[s->len] = 0; return p; }
#define TXT(i) wide(to_str(a[i]))
#define WIDE(s) str16((const u16 *)(s), (u32)wcslen(s))
#define TEXT_(s) VS(WIDE(s))
#define NUMARG(i, d) (n - set > (i) && a[i] != UNDEF ? to_i32(a[i]) : (d))
#define BOOLARG(i, d) (n - set > (i) && a[i] != UNDEF ? truthy(a[i]) : (d))
static wchar_t *fresh(const wchar_t *s) { wchar_t *p = more(wcslen(s) * 2 + 2); wcscpy(p, s); return p; }
static int ends(const wchar_t *s, const wchar_t *e) { size_t n = wcslen(s), k = wcslen(e); return n >= k && !_wcsicmp(s + n - k, e); }

// ---- 글자와 바이트 ----
typedef struct { u32 n; u8 d[]; } Bytes;
KIND(bytes, "Bytes", free, {0});
static V bytes(const u8 *p, u32 n) { Bytes *b = more(sizeof *b + n); b->n = n; memcpy(b->d, p, n); return VO(host(&K_bytes, b, 0)); }
static Bytes *is_bytes(V v) { return is_obj(v) && O(v)->h.a == C_HOST && O(v)->u.host.k == &K_bytes ? DATA(O(v)) : 0; }
static Bytes *need_bytes(V v) { Bytes *b = is_bytes(v); if (!b) FAIL(0x800a0bb9, "Arguments are of the wrong type, are out of acceptable range, or are in conflict with one another."); return b; }
enum { CS_UTF16 = -1, CS_USER = -2, CS_LATIN = -3, CS_ASCII = -4 };
static int charset(Str *s) {
  static const struct { const char *n; int cp; } t[] = {{"unicode", CS_UTF16}, {"utf-16", CS_UTF16}, {"utf-16le", CS_UTF16}, {"utf-8", CP_UTF8}, {"x-user-defined", CS_USER}, {"iso-8859-1", CS_LATIN}, {"latin1", CS_LATIN}, {"us-ascii", CS_ASCII}, {"ascii", CS_ASCII},
    {"windows-1252", 1252}, {"ks_c_5601-1987", 949}, {"euc-kr", 949}, {"korean", 949}, {"437", 437}, {"cp437", 437}, {"ibm437", 437}, {"shift_jis", 932}, {"gb2312", 936}, {"big5", 950}, {"windows-1251", 1251}, {"ibm850", 850}, {"cp866", 866}};
  for (int i = 0; i < LEN(t); i++) if (like(s, t[i].n)) return t[i].cp; bad_arg();
}
static Str *from_bytes(const u8 *p, u32 n, int cs) {
  if (cs == CS_UTF16) return str16((const u16 *)p, n / 2);
  if (cs < 0) { Str *s = str_new(n); u16 *o = s->s; for (u32 i = 0; i < n; i++) o[i] = cs == CS_USER && p[i] > 127 ? 0xf700 | p[i] : cs == CS_ASCII ? p[i] & 127 : p[i]; return s; }
  int k = n ? MultiByteToWideChar(cs, 0, (const char *)p, n, 0, 0) : 0; if (n && !k) bad_arg(); Str *s = str_new(k); MultiByteToWideChar(cs, 0, (const char *)p, n, s->s, k); return s;
}
static u8 *to_bytes(Str *s, int cs, u32 *n) { // free는 부른 쪽이
  u16 *c = chars(s); u8 *b;
  if (cs == CS_UTF16) { b = more(s->len * 2); memcpy(b, c, *n = s->len * 2); return b; }
  if (cs < 0) { b = more(s->len); *n = s->len; for (u32 i = 0; i < s->len; i++) b[i] = c[i] < (cs == CS_LATIN ? 256 : 128) ? c[i] : cs == CS_USER && c[i] >= 0xf780 && c[i] < 0xf800 ? c[i] : '?'; return b; }
  int k = s->len ? WideCharToMultiByte(cs, 0, c, s->len, 0, 0, 0, 0) : 0; b = more(k + 1); WideCharToMultiByte(cs, 0, c, s->len, (char *)b, k, 0, 0); *n = k; return b;
}
static int is_utf8(const u8 *p, u32 n) { return !n || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (const char *)p, n, 0, 0) > 0; }

// ---- 묶음과 차례로 꺼내기 ----
static V safe(Obj *v);
typedef struct { u32 i; } Walk;
static Obj *items_of(Obj *o);
ME(en_atEnd) { return BOOL(((Walk *)DATA(o))->i >= O(SLOT(o, 0))->len); }
ME(en_next) { ((Walk *)DATA(o))->i++; return UNDEF; }
ME(en_first) { ((Walk *)DATA(o))->i = 0; return UNDEF; }
ME(en_item) { u32 i = ((Walk *)DATA(o))->i; Obj *v = O(SLOT(o, 0)); return i < v->len ? v->el[i] : UNDEF; }
KIND(walk, "Enumerator", free, {"atEnd", en_atEnd, CALL_}, {"moveNext", en_next, CALL_}, {"moveFirst", en_first, CALL_}, {"item", en_item, CALL_});
FN(new_enumerator) { g_new = 0; if (!n) return VO(host(&K_walk, more(sizeof(Walk)), 1)); if (!is_obj(a[0]) || O(a[0])->h.a != C_HOST) fail_hr(0x800a01c3, str8("Object not a collection")); Obj *w = host(&K_walk, more(sizeof(Walk)), 1); SLOT(w, 0) = VO(items_of(O(a[0]))); return VO(w); }
// 윈도우 쪽의 배열(SAFEARRAY)은 VBArray로 감싸야 읽을 수 있다
KIND(safe, "SafeArray", 0, {0});
static V safe(Obj *v) { Obj *o = host(&K_safe, 0, 1); SLOT(o, 0) = VO(v); return VO(o); }
ME(vb_toArray) { Obj *v = O(SLOT(o, 0)), *r = arr(0); for (u32 i = 0; i < v->len; i++) push(r, v->el[i]); return VO(r); }
ME(vb_get) { Obj *v = O(SLOT(o, 0)); i32 i = to_i32(a[0]); if (i < 0 || (u32)i >= v->len) FAIL(0x800a0009, "Subscript out of range"); return v->el[i]; }
ME(vb_ubound) { return INT((i32)O(SLOT(o, 0))->len - 1); }
ME(vb_lbound) { return INT(0); }
ME(vb_dims) { return INT(1); }
KIND(vbarray, "VBArray", 0, {"toArray", vb_toArray, CALL_}, {"getItem", vb_get, CALL_, 1}, {"ubound", vb_ubound, CALL_}, {"lbound", vb_lbound, CALL_}, {"dimensions", vb_dims, CALL_});
FN(new_vbarray) {
  g_new = 0; Bytes *b = n ? is_bytes(a[0]) : 0; Obj *o = host(&K_vbarray, 0, 1);
  if (b) { Obj *v = arr(0); for (u32 i = 0; i < b->n; i++) push(v, INT(b->d[i])); SLOT(o, 0) = VO(v); return VO(o); }
  if (!n || !is_obj(a[0]) || O(a[0])->h.a != C_HOST || O(a[0])->u.host.k != &K_safe) FAIL(0x800a1395, "VBArray expected"); SLOT(o, 0) = SLOT(O(a[0]), 0); return VO(o);
}
/// 값만 담은 묶음. 번호나 이름으로 꺼낸다
ME(list_item) { Obj *v = O(SLOT(o, 0)); i32 i = to_i32(a[0]); if (i < 0 || (u32)i >= v->len) FAIL(0x800a0009, "Subscript out of range"); return v->el[i]; }
ME(list_count) { return INT(O(SLOT(o, 0))->len); }
static V list(const Kind *k, Obj *v) { Obj *o = host(k, 0, 1); SLOT(o, 0) = VO(v); return VO(o); }

// ---- Scripting.Dictionary ----
// 열쇠마다 [열쇠, 값] 한 쌍을 속성으로 단다. 넣은 차례가 그대로 남는다
static Str *dkey(Obj *o, V k) { Buf b = {0}; int fold = DATA(o) != 0; put(&b, is_str(k) ? 's' : is_num(k) ? 'n' : is_obj(k) ? 'o' : 'x'); if (is_obj(k)) { char t[20]; snprintf(t, 20, "%x", (u32)k); puts8(&b, t); } else { Str *s = to_str(k); u16 *c = chars(s); for (u32 i = 0; i < s->len; i++) put(&b, fold && is_str(k) ? towlower(c[i]) : c[i]); } return atom(done(&b)); }
#define MAP(o) O(SLOT(o, 0))
static Prop *dfind(Obj *o, V k) { return pfind(MAP(o), dkey(o, k)); }
static void dput(Obj *o, V k, V v) { Prop *p = dfind(o, k); if (p) { O(p->v)->el[1] = v; return; } Obj *e = arr(2); e->el[0] = k; e->el[1] = v; padd(MAP(o), dkey(o, k), VO(e), P_ALL); }
static Obj *dall(Obj *o, int which) { Obj *m = MAP(o), *r = arr(0); for (u32 i = 0; i < m->n; i++) if (!(m->p[i].fl & P_DEAD)) push(r, O(m->p[i].v)->el[which]); return r; }
ME(d_add) { if (dfind(o, a[0])) FAIL(0x800a01c9, "This key is already associated with an element of this collection"); dput(o, a[0], a[1]); return UNDEF; }
ME(d_exists) { return BOOL(dfind(o, a[0]) != 0); }
ME(d_item) { if (set) { dput(o, a[0], a[n - 1]); return UNDEF; } Prop *p = dfind(o, a[0]); if (!p) { dput(o, a[0], UNDEF); return UNDEF; } return O(p->v)->el[1]; } // 없는 것을 읽으면 생긴다. 진짜도 그렇다
ME(d_remove) { Str *k = dkey(o, a[0]); if (!pfind(MAP(o), k)) FAIL(0x800a802b, "Element not found"); del(MAP(o), k, 0); return UNDEF; }
ME(d_clear) { SLOT(o, 0) = VO(mk(C_OBJECT, 0)); return UNDEF; }
ME(d_keys) { return safe(dall(o, 0)); }
ME(d_items) { return safe(dall(o, 1)); }
ME(d_count) { return INT(MAP(o)->live); }
ME(d_mode) { if (!set) return INT(DATA(o) != 0); if (MAP(o)->live) bad_arg(); DATA(o) = (void *)(uintptr_t)(to_i32(a[0]) == 1); return UNDEF; }
ME(d_key) { if (!set || n < 2) bad_arg(); Prop *p = dfind(o, a[0]); if (!p) FAIL(0x800a802b, "Element not found"); if (dfind(o, a[1])) FAIL(0x800a01c9, "This key is already associated with an element of this collection"); O(p->v)->el[0] = a[1]; Obj *e = O(p->v), *m = MAP(o), *r = mk(C_OBJECT, 0); for (u32 i = 0; i < m->n; i++) if (!(m->p[i].fl & P_DEAD)) padd(r, O(m->p[i].v) == e ? dkey(o, a[1]) : m->p[i].k, m->p[i].v, P_ALL); SLOT(o, 0) = VO(r); return UNDEF; }
KIND(dict, "Scripting.Dictionary", 0, {"Item", d_item, R | W | X | DEF, 1}, {"Add", d_add, CALL_, 2}, {"Exists", d_exists, CALL_, 1}, {"Remove", d_remove, CALL_, 1}, {"RemoveAll", d_clear, CALL_}, {"Keys", d_keys, CALL_}, {"Items", d_items, CALL_}, {"Count", d_count, R}, {"CompareMode", d_mode, R | W}, {"Key", d_key, W | X, 1});

// ---- 글 읽고 쓰기(TextStream) ----
typedef struct { HANDLE h; u8 write, uni, pipe, eof, std; u16 *b; u32 n, at, line, col; u8 *raw; u32 rawn; } Ts;
static void ts_drop(void *p) { Ts *t = p; if (t->h && !t->std) CloseHandle(t->h); free(t->b); free(t->raw); free(t); }
/// 한 토막 더 읽는다. 글자 가운데에서 잘린 바이트는 다음 토막에 붙인다
static int ts_fill(Ts *t) {
  if (t->eof) return 0;
  DWORD k = 0, want = t->pipe ? 4096 : GetFileSize(t->h, 0); if (want < 4096 || want == ~0u) want = 4096;
  t->raw = grow(t->raw, t->rawn + want); if (!ReadFile(t->h, t->raw + t->rawn, want, &k, 0) || !k) t->eof = 1;
  u32 n = t->rawn + k, use = n;
  if (t->uni) use &= ~1u;
  else if (!t->eof) { // 949: 앞 바이트만 온 글자가 있나. 파이프는 줄 끝까지만 푼다(UTF-8일 수도 있다)
    if (t->pipe) { while (use && t->raw[use - 1] != 10) use--; if (!use && n < 4096) { t->rawn = n; return 1; } if (!use) use = n; } else { u32 i = 0; while (i < n) i += t->raw[i] > 128 ? 2 : 1; if (i > n) use = n - 1; }
  }
  Str *s = from_bytes(t->raw, use, t->uni ? CS_UTF16 : t->pipe && is_utf8(t->raw, use) ? CP_UTF8 : 949);
  if (t->at) { memmove(t->b, t->b + t->at, (t->n - t->at) * 2); t->n -= t->at; t->at = 0; }
  t->b = grow(t->b, (size_t)(t->n + s->len) * 2 + 2); memcpy(t->b + t->n, chars(s), s->len * 2); t->n += s->len;
  memmove(t->raw, t->raw + use, n - use); t->rawn = n - use; return 1;
}
static int ts_more(Ts *t) { while (t->at >= t->n) if (!ts_fill(t)) return 0; return 1; }
static Ts *ts(Obj *o, int write) { Ts *t = DATA(o); if (!t || !t->h) FAIL(0x800a005b, "Object variable not set"); if (write >= 0 && write != t->write) FAIL(0x800a0036, "Bad file mode"); return t; }
static Str *ts_take(Ts *t, u32 n) { Str *s = str16(t->b + t->at, n); for (u32 i = 0; i < n; i++) if (t->b[t->at + i] == 10) t->line++, t->col = 1; else t->col++; t->at += n; return s; }
ME(ts_read) { Ts *t = ts(o, 0); i32 k = to_i32(a[0]); if (k < 0) bad_arg(); if (!ts_more(t)) FAIL(0x800a003e, "Input past end of file"); while (t->n - t->at < (u32)k && ts_fill(t)); u32 h = t->n - t->at; return VS(ts_take(t, h < (u32)k ? h : k)); }
ME(ts_all) { Ts *t = ts(o, 0); if (!ts_more(t)) FAIL(0x800a003e, "Input past end of file"); while (ts_fill(t)); return VS(ts_take(t, t->n - t->at)); }
static V one_line(Ts *t) { if (!ts_more(t)) FAIL(0x800a003e, "Input past end of file"); u32 i = 0; for (;;) { while (t->at + i < t->n && t->b[t->at + i] != 10) i++; if (t->at + i < t->n || !ts_fill(t)) break; } int nl = t->at + i < t->n; Str *s = ts_take(t, i + nl); u32 k = s->len - nl; if (nl && k && chars(s)[k - 1] == 13) k--; return VS(str16(chars(s), k)); }
ME(ts_line) { return one_line(ts(o, 0)); }
ME(ts_skip) { ts_read(o, a, n, 0); return UNDEF; }
ME(ts_skipLine) { one_line(ts(o, 0)); return UNDEF; }
ME(ts_eof) { Ts *t = ts(o, 0); return BOOL(!ts_more(t)); }
ME(ts_eol) { Ts *t = ts(o, 0); return BOOL(!ts_more(t) || t->b[t->at] == 13 || t->b[t->at] == 10); }
ME(ts_lineno) { return INT(ts(o, -1)->line); }
ME(ts_col) { return INT(ts(o, -1)->col); }
static void ts_out(Ts *t, Str *s) { u32 k; u8 *b = to_bytes(s, t->uni ? CS_UTF16 : t->pipe ? CP_UTF8 : 949, &k); DWORD w; if (k) WriteFile(t->h, b, k, &w, 0); free(b); for (u32 i = 0; i < s->len; i++) if (chars(s)[i] == 10) t->line++, t->col = 1; else t->col++; }
ME(ts_write) { ts_out(ts(o, 1), to_str(a[0])); return UNDEF; }
ME(ts_writeLine) { Buf b = {0}; if (n) putstr(&b, to_str(a[0])); put(&b, 13); put(&b, 10); ts_out(ts(o, 1), done(&b)); return UNDEF; }
ME(ts_blank) { Buf b = {0}; for (i32 i = to_i32(a[0]); i-- > 0;) put(&b, 13), put(&b, 10); ts_out(ts(o, 1), done(&b)); return UNDEF; }
ME(ts_close) { Ts *t = DATA(o); if (t->h && !t->std) CloseHandle(t->h); t->h = 0; return UNDEF; }
KIND(text, "TextStream", ts_drop, {"Read", ts_read, CALL_, 1}, {"ReadAll", ts_all, CALL_}, {"ReadLine", ts_line, CALL_}, {"Skip", ts_skip, CALL_, 1}, {"SkipLine", ts_skipLine, CALL_}, {"Write", ts_write, CALL_, 1}, {"WriteLine", ts_writeLine, CALL_}, {"WriteBlankLines", ts_blank, CALL_, 1}, {"Close", ts_close, CALL_},
  {"AtEndOfStream", ts_eof, R}, {"AtEndOfLine", ts_eol, R}, {"Line", ts_lineno, R}, {"Column", ts_col, R});
static V stream_of(HANDLE h, int write, int pipe, int std) { Ts *t = more(sizeof *t); t->h = h; t->write = write; t->pipe = pipe; t->std = std; t->line = t->col = 1; return VO(host(&K_text, t, 0)); }
static V text_open(const wchar_t *p, int mode, int make, int over, int uni) { // mode: 1 읽기, 2 쓰기, 8 덧붙이기. uni: 0 아니오, -1 예, -2 알아서
  if (mode != 1 && mode != 2 && mode != 8) bad_arg();
  HANDLE h = CreateFileW(p, mode == 1 ? GENERIC_READ : GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, mode == 1 ? OPEN_EXISTING : mode == 2 ? (!make ? TRUNCATE_EXISTING : over ? CREATE_ALWAYS : CREATE_NEW) : make ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
  if (h == INVALID_HANDLE_VALUE) sysfail(GetLastError());
  V v = stream_of(h, mode != 1, 0, 0); Ts *t = DATA(O(v)); t->uni = uni == -1; DWORD k; u8 b[2] = {0};
  if (mode == 1) { if (uni) { ReadFile(h, b, 2, &k, 0); int bom = k == 2 && b[0] == 0xff && b[1] == 0xfe; if (bom) t->uni = 1; else SetFilePointer(h, 0, 0, FILE_BEGIN); } }
  else if (SetFilePointer(h, 0, 0, FILE_END) == 0 && t->uni) WriteFile(h, "\xff\xfe", 2, &k, 0);
  return v;
}

// ---- 파일과 폴더 ----
static Str *full_path(const wchar_t *p) { wchar_t b[1024]; DWORD k = GetFullPathNameW(p, 1024, b, 0); if (!k || k >= 1024) bad_arg(); return str16(b, k); }
static const wchar_t *tail(const wchar_t *p) { const wchar_t *r = p; for (; *p; p++) if ((*p == '\\' || *p == '/' || *p == ':') && p[1]) r = p + 1; return r; }
static int attr(const wchar_t *p) { return (int)GetFileAttributesW(p); }
static int is_dir(const wchar_t *p) { int k = attr(p); return k != -1 && k & 16; }
static int is_file(const wchar_t *p) { int k = attr(p); return k != -1 && !(k & 16); }
static Str *parent_of(const wchar_t *p) { int n = (int)wcslen(p); while (n > 1 && (p[n - 1] == '\\' || p[n - 1] == '/')) n--; while (n && p[n - 1] != '\\' && p[n - 1] != '/') n--; if (!n) return a_empty; if (n > 1 && p[n - 2] != ':') n--; if (n == (int)wcslen(p)) return a_empty; return str16(p, n); }
static const Kind K_file, K_folder, K_drive;
static V thing(const Kind *k, const wchar_t *p) { Str *s = full_path(p); u32 n = s->len; if (n > 3 && chars(s)[n - 1] == '\\') n--; return VO(host(k, fresh(wide(str16(chars(s), n))), 0)); }
static V file_of(const wchar_t *p) { if (!is_file(p)) sysfail(2); return thing(&K_file, p); }
static V folder_of(const wchar_t *p) { if (!is_dir(p)) sysfail(3); return thing(&K_folder, p); }
#define PATH(o) ((wchar_t *)DATA(o))
typedef void (*Each)(const wchar_t *from, void *x, int dir);
/// 폴더 속을 하나씩. 도는 사이에 바뀌어도 되게 먼저 이름을 모은다
static void each(const wchar_t *dir, const wchar_t *pat, Each f, void *x) {
  wchar_t b[1100]; WIN32_FIND_DATAW d; _snwprintf(b, 1100, L"%ls%ls%ls", dir, *dir && !ends(dir, L"\\") ? L"\\" : L"", pat); HANDLE h = FindFirstFileW(b, &d); if (h == INVALID_HANDLE_VALUE) return;
  wchar_t **v = 0; u8 *fl = 0; int n = 0; do if (wcscmp(d.cFileName, L".") && wcscmp(d.cFileName, L"..")) { v = grow(v, (n + 1) * sizeof *v); fl = grow(fl, n + 1); _snwprintf(b, 1100, L"%ls%ls%ls", dir, *dir && !ends(dir, L"\\") ? L"\\" : L"", d.cFileName); fl[n] = d.dwFileAttributes & 16; v[n++] = fresh(b); } while (FindNextFileW(h, &d));
  FindClose(h); for (int i = 0; i < n; i++) { f(v[i], x, fl[i]); free(v[i]); } free(v); free(fl);
}
static void rm_tree(const wchar_t *p, void *x, int dir) { if (dir) { each(p, L"*", rm_tree, x); if (!RemoveDirectoryW(p)) *(int *)x = GetLastError(); } else { if (attr(p) & 1 && !((int *)x)[1]) { *(int *)x = 5; return; } SetFileAttributesW(p, 128); if (!DeleteFileW(p)) *(int *)x = GetLastError(); } }
typedef struct { const wchar_t *to; int over, err, hit, what; } Job; // what: 0 베끼기, 1 옮기기, 2 지우기
static void cp_tree(const wchar_t *p, void *x, int dir) {
  Job *j = x; wchar_t b[1100]; _snwprintf(b, 1100, L"%ls\\%ls", j->to, tail(p));
  if (!dir) { if (!CopyFileW(p, b, !j->over)) j->err = GetLastError(); return; }
  Job k = {b, j->over}; if (!is_dir(b) && !CreateDirectoryW(b, 0)) { j->err = GetLastError(); return; } each(p, L"*", cp_tree, &k); if (k.err) j->err = k.err;
}
static void do_copy(const wchar_t *from, const wchar_t *to, int over, int dir, int mv) { // to가 \로 끝나면 그 안으로
  wchar_t b[1100]; wcsncpy(b, to, 1099); b[1099] = 0; if (ends(b, L"\\")) { b[wcslen(b) - (wcslen(b) > 3)] = 0; if (!is_dir(b)) sysfail(3); if (!ends(b, L"\\")) wcscat(b, L"\\"); wcsncat(b, tail(from), 1099 - wcslen(b)); }
  if (dir ? !is_dir(from) : !is_file(from)) sysfail(dir ? 3 : 2);
  if (mv) { if (attr(b) != -1) sysfail(ERROR_ALREADY_EXISTS); if (!MoveFileW(from, b)) sysfail(GetLastError()); return; }
  if (!dir) { if (is_dir(b)) sysfail(5); if (!CopyFileW(from, b, !over)) sysfail(GetLastError()); return; }
  if (!is_dir(b)) { if (!CreateDirectoryW(b, 0)) sysfail(GetLastError()); } else if (!over) sysfail(183); Job j = {b, over}; each(from, L"*", cp_tree, &j); if (j.err) sysfail(j.err);
}
static void wild_one(const wchar_t *p, void *x, int dir) {
  Job *j = x; int wantdir = j->hit >> 8; if (!dir != !wantdir || j->err) return; j->hit |= 1;
  if (j->what == 2) { int e[2] = {0, j->over}; rm_tree(p, e, dir); j->err = e[0]; return; }
  wchar_t b[1100]; _snwprintf(b, 1100, L"%ls%ls", j->to, ends(j->to, L"\\") ? L"" : L"\\"); do_copy(p, b, j->over, dir, j->what);
}
/// 이름에 *나 ?가 있으면 맞는 것 모두
static void spread_over(const wchar_t *from, const wchar_t *to, int over, int dir, int what) {
  if (!wcspbrk(tail(from), L"*?")) { if (what < 2) { do_copy(from, to, over, dir, what); return; } if (dir ? !is_dir(from) : !is_file(from)) sysfail(dir ? 3 : 2); int e[2] = {0, over}; rm_tree(from, e, dir); if (e[0]) sysfail(e[0]); return; }
  Str *up = parent_of(from); Job j = {to, over, 0, dir << 8, what}; each(wide(up), tail(from), wild_one, &j); if (j.err) sysfail(j.err); if (!(j.hit & 1)) sysfail(dir ? 3 : 2);
}
ME(f_path) { return TEXT_(PATH(o)); }
ME(f_name) {
  if (!set) return TEXT_(tail(PATH(o))); Str *s = cat(cat(parent_of(PATH(o)), str8("\\")), to_str(a[0])); if (!MoveFileW(PATH(o), wide(s))) sysfail(GetLastError()); free(DATA(o)); DATA(o) = fresh(wide(s)); return UNDEF;
}
ME(f_short) { wchar_t b[1024]; if (!GetShortPathNameW(PATH(o), b, 1024)) sysfail(GetLastError()); return TEXT_(b); }
ME(f_shortName) { wchar_t b[1024]; if (!GetShortPathNameW(PATH(o), b, 1024)) sysfail(GetLastError()); return TEXT_(tail(b)); }
ME(f_attr) { if (set) { if (!SetFileAttributesW(PATH(o), to_i32(a[0]) & 0x27)) sysfail(GetLastError()); return UNDEF; } int k = attr(PATH(o)); if (k == -1) sysfail(2); return INT(k & 128 ? 0 : k & 0x1837); }
static void size_up(const wchar_t *p, void *x, int dir) { if (dir) { each(p, L"*", size_up, x); return; } WIN32_FILE_ATTRIBUTE_DATA d; if (GetFileAttributesExW(p, 0, &d)) *(double *)x += d.nFileSizeHigh * 4294967296.0 + d.nFileSizeLow; }
ME(f_size) { double s = 0; if (attr(PATH(o)) == -1) sysfail(2); size_up(PATH(o), &s, is_dir(PATH(o))); return NUM(s); }
static V when(Obj *o, int i) { WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExW(PATH(o), 0, &d)) sysfail(2); FILETIME *f = i == 0 ? &d.ftCreationTime : i == 1 ? &d.ftLastAccessTime : &d.ftLastWriteTime; u64 t = (u64)f->dwHighDateTime << 32 | f->dwLowDateTime; Obj *r = mk(C_DATE, P_date); r->u.v = DBL(floor((double)((int64_t)(t / 10000000) - 11644473600ll)) * 1000); return VO(r); }
ME(f_made) { return when(o, 0); } ME(f_seen) { return when(o, 1); } ME(f_wrote) { return when(o, 2); }
ME(f_type) { if (is_dir(PATH(o))) return VS(str8("File folder")); const wchar_t *e = wcsrchr(tail(PATH(o)), '.'); if (e && !_wcsicmp(e, L".txt")) return VS(str8("Text Document")); if (!e) return VS(str8("File")); Buf b = {0}; for (e++; *e; e++) put(&b, towupper(*e)); puts8(&b, " File"); return VS(done(&b)); }
ME(f_up) { Str *s = parent_of(PATH(o)); if (!s->len) return NUL; return folder_of(wide(s)); }
ME(f_drive) { wchar_t b[4] = {PATH(o)[0], ':', 0}; return VO(host(&K_drive, fresh(b), 0)); }
ME(f_delete) { spread_over(PATH(o), 0, BOOLARG(0, 0), o->u.host.k == &K_folder, 2); return UNDEF; }
ME(f_copy) { do_copy(PATH(o), TXT(0), BOOLARG(1, 1), o->u.host.k == &K_folder, 0); return UNDEF; }
ME(f_move) { wchar_t *to = TXT(0); do_copy(PATH(o), to, 0, o->u.host.k == &K_folder, 1); Str *s = full_path(to); if (ends(wide(s), L"\\")) s = cat(s, WIDE(tail(PATH(o)))); free(DATA(o)); DATA(o) = fresh(wide(s)); return UNDEF; }
ME(f_open) { return text_open(PATH(o), NUMARG(0, 1), 0, 1, NUMARG(1, 0)); }
#define COMMON {"Path", f_path, R | DEF}, {"Name", f_name, R | W}, {"ShortPath", f_short, R}, {"ShortName", f_shortName, R}, {"Attributes", f_attr, R | W}, {"Size", f_size, R}, {"DateCreated", f_made, R}, {"DateLastAccessed", f_seen, R}, {"DateLastModified", f_wrote, R}, \
  {"Type", f_type, R}, {"ParentFolder", f_up, R}, {"Drive", f_drive, R}, {"Delete", f_delete, CALL_}, {"Copy", f_copy, CALL_, 1}, {"Move", f_move, CALL_, 1}
static const Mem m_file[] = {COMMON, {"OpenAsTextStream", f_open, CALL_}}; static const Kind K_file = {"File", m_file, LEN(m_file), free};
static void gather(const wchar_t *p, void *x, int dir) { Obj **v = x; if (!dir == (v[1] != 0)) return; push(v[0], VO(host(dir ? &K_folder : &K_file, fresh(p), 0))); }
static Obj *inside(const wchar_t *p, int dirs) { Obj *v[2] = {arr(0), dirs ? g_global : 0}; if (!is_dir(p)) sysfail(3); each(p, L"*", gather, v); return v[0]; }
ME(c_count) { return INT(inside(PATH(o), o->u.host.k->name[0] == 'F' && o->u.host.k->name[1] == 'o')->len); }
ME(c_item) { Str *s = cat(cat(WIDE(PATH(o)), str8("\\")), to_str(a[0])); return o->u.host.k->name[1] == 'o' ? folder_of(wide(s)) : file_of(wide(s)); }
ME(c_add) { Str *s = cat(cat(WIDE(PATH(o)), str8("\\")), to_str(a[0])); if (!CreateDirectoryW(wide(s), 0)) sysfail(GetLastError()); return folder_of(wide(s)); }
KIND(files, "Files", free, {"Item", c_item, R | X | DEF, 1}, {"Count", c_count, R});
KIND(folders, "Folders", free, {"Item", c_item, R | X | DEF, 1}, {"Count", c_count, R}, {"Add", c_add, CALL_, 1});
ME(f_files) { return VO(host(&K_files, fresh(PATH(o)), 0)); }
ME(f_subs) { return VO(host(&K_folders, fresh(PATH(o)), 0)); }
ME(f_root) { return BOOL(wcslen(PATH(o)) <= 3); }
static V create_text(const wchar_t *p, int over, int uni) { return text_open(p, 2, 1, over, uni ? -1 : 0); }
ME(f_create) { Str *s = cat(cat(WIDE(PATH(o)), str8("\\")), to_str(a[0])); return create_text(wide(s), BOOLARG(1, 1), BOOLARG(2, 0)); }
static const Mem m_folder[] = {COMMON, {"Files", f_files, R}, {"SubFolders", f_subs, R}, {"IsRootFolder", f_root, R}, {"CreateTextFile", f_create, CALL_, 1}}; static const Kind K_folder = {"Folder", m_folder, LEN(m_folder), free};
static wchar_t *root_of(Obj *o) { Str *s = cat(WIDE(PATH(o)), str8("\\")); return wide(s); }
ME(v_letter) { return VS(str16(PATH(o), 1)); } ME(v_type) { int k = GetDriveTypeW(root_of(o)); return INT(k == 2 ? 1 : k == 3 ? 2 : k == 4 ? 3 : k == 5 ? 4 : k == 6 ? 5 : 0); }
ME(v_ready) { return BOOL(attr(root_of(o)) != -1); } ME(v_root) { return folder_of(root_of(o)); }
static V room_of(Obj *o, int which) { ULARGE_INTEGER v[3]; if (!GetDiskFreeSpaceExW(root_of(o), &v[0], &v[1], &v[2])) FAIL(0x800a0047, "Disk not ready"); return NUM((double)v[which].QuadPart); }
ME(v_free) { return room_of(o, 0); } ME(v_total) { return room_of(o, 1); }
static V volume(Obj *o, int which) { wchar_t name[300] = {0}, fs[64] = {0}; DWORD serial = 0; if (!GetVolumeInformationW(root_of(o), name, 300, &serial, 0, 0, fs, 64)) FAIL(0x800a0047, "Disk not ready"); return which == 0 ? TEXT_(name) : which == 1 ? TEXT_(fs) : INT(serial); }
ME(v_name) { return volume(o, 0); } ME(v_fs) { return volume(o, 1); } ME(v_serial) { return volume(o, 2); }
static const Mem m_drive[] = {{"Path", f_path, R | DEF}, {"DriveLetter", v_letter, R}, {"DriveType", v_type, R}, {"IsReady", v_ready, R}, {"RootFolder", v_root, R}, {"FreeSpace", v_free, R}, {"AvailableSpace", v_free, R}, {"TotalSize", v_total, R}, {"VolumeName", v_name, R}, {"FileSystem", v_fs, R}, {"SerialNumber", v_serial, R}}; static const Kind K_drive = {"Drive", m_drive, LEN(m_drive), free};
static Obj *all_drives(void) { Obj *v = arr(0); DWORD k = GetLogicalDrives(); for (int i = 0; i < 26; i++) if (k >> i & 1) { wchar_t b[4] = {'A' + i, ':', 0}; push(v, VO(host(&K_drive, fresh(b), 0))); } return v; }
ME(vs_item) { u16 c = chars(to_str(a[0]))[0]; wchar_t b[4] = {towupper(c), ':', 0}; if (!(GetLogicalDrives() >> (b[0] - 'A') & 1)) FAIL(0x800a0044, "Device unavailable"); return VO(host(&K_drive, fresh(b), 0)); }
KIND(drives, "Drives", 0, {"Item", vs_item, R | X | DEF, 1}, {"Count", list_count, R});

ME(fs_build) { Str *p = to_str(a[0]), *q = to_str(a[1]); u32 k = p->len; if (!k) return VS(q); u16 c = chars(p)[k - 1]; return VS(c == '\\' || c == '/' || c == ':' || (q->len && chars(q)[0] == '\\') ? cat(p, q) : cat(cat(p, str8("\\")), q)); }
ME(fs_copyFile) { spread_over(TXT(0), TXT(1), BOOLARG(2, 1), 0, 0); return UNDEF; } ME(fs_copyFolder) { spread_over(TXT(0), TXT(1), BOOLARG(2, 1), 1, 0); return UNDEF; }
ME(fs_moveFile) { spread_over(TXT(0), TXT(1), 0, 0, 1); return UNDEF; } ME(fs_moveFolder) { spread_over(TXT(0), TXT(1), 0, 1, 1); return UNDEF; }
ME(fs_delFile) { spread_over(TXT(0), 0, BOOLARG(1, 0), 0, 2); return UNDEF; } ME(fs_delFolder) { spread_over(TXT(0), 0, BOOLARG(1, 0), 1, 2); return UNDEF; }
ME(fs_mkdir) { wchar_t *p = TXT(0); if (!CreateDirectoryW(p, 0)) sysfail(GetLastError()); return folder_of(p); }
ME(fs_create) { return create_text(TXT(0), BOOLARG(1, 1), BOOLARG(2, 0)); }
ME(fs_open) { int mode = NUMARG(1, 1); return text_open(TXT(0), mode, BOOLARG(2, 0), 1, NUMARG(3, 0)); }
ME(fs_hasFile) { return BOOL(is_file(TXT(0))); } ME(fs_hasFolder) { return BOOL(is_dir(TXT(0))); }
ME(fs_hasDrive) { Str *s = to_str(a[0]); if (!s->len) return FALSE_; int c = towupper(chars(s)[0]) - 'A'; return BOOL(c >= 0 && c < 26 && GetLogicalDrives() >> c & 1); }
ME(fs_file) { return file_of(TXT(0)); } ME(fs_folder) { return folder_of(TXT(0)); } ME(fs_drive) { return vs_item(o, a, n, 0); }
ME(fs_drives) { return list(&K_drives, all_drives()); }
ME(fs_full) { return VS(full_path(n && to_str(a[0])->len ? TXT(0) : L".")); }
ME(fs_name) { wchar_t *p = TXT(0); int k = (int)wcslen(p); while (k && (p[k - 1] == '\\' || p[k - 1] == '/')) p[--k] = 0; if (k == 2 && p[1] == ':') return VS(a_empty); return TEXT_(tail(p)); }
ME(fs_base) { wchar_t *p = wide(S(fs_name(o, a, n, 0))), *d = wcsrchr(p, '.'); if (d) *d = 0; return TEXT_(p); }
ME(fs_ext) { wchar_t *p = wide(S(fs_name(o, a, n, 0))), *d = wcsrchr(p, '.'); return d ? TEXT_(d + 1) : VS(a_empty); }
ME(fs_parent) { return VS(parent_of(TXT(0))); }
ME(fs_driveName) { wchar_t *p = TXT(0); return *p && p[1] == ':' ? VS(str16(p, 2)) : VS(a_empty); }
ME(fs_special) { wchar_t b[300]; int k = to_i32(a[0]); if (k == 0) GetWindowsDirectoryW(b, 300); else if (k == 1) GetSystemDirectoryW(b, 300); else if (k == 2) GetTempPathW(300, b); else bad_arg(); return folder_of(b); }
ME(fs_temp) { char b[20]; snprintf(b, 20, "rad%05X.tmp", (u32)(num_of(math_random(UNDEF, 0, 0)) * 1048576)); return VS(str8(b)); }
ME(fs_version) { return VS(a_empty); }
KIND(fso, "Scripting.FileSystemObject", 0, {"BuildPath", fs_build, CALL_, 2}, {"CopyFile", fs_copyFile, CALL_, 2}, {"CopyFolder", fs_copyFolder, CALL_, 2}, {"MoveFile", fs_moveFile, CALL_, 2}, {"MoveFolder", fs_moveFolder, CALL_, 2}, {"DeleteFile", fs_delFile, CALL_, 1}, {"DeleteFolder", fs_delFolder, CALL_, 1},
  {"CreateFolder", fs_mkdir, CALL_, 1}, {"CreateTextFile", fs_create, CALL_, 1}, {"OpenTextFile", fs_open, CALL_, 1}, {"FileExists", fs_hasFile, CALL_, 1}, {"FolderExists", fs_hasFolder, CALL_, 1}, {"DriveExists", fs_hasDrive, CALL_, 1}, {"GetFile", fs_file, CALL_, 1}, {"GetFolder", fs_folder, CALL_, 1}, {"GetDrive", fs_drive, CALL_, 1}, {"Drives", fs_drives, R},
  {"GetAbsolutePathName", fs_full, CALL_}, {"GetFileName", fs_name, CALL_, 1}, {"GetBaseName", fs_base, CALL_, 1}, {"GetExtensionName", fs_ext, CALL_, 1}, {"GetParentFolderName", fs_parent, CALL_, 1}, {"GetDriveName", fs_driveName, CALL_, 1}, {"GetSpecialFolder", fs_special, CALL_, 1}, {"GetTempName", fs_temp, CALL_}, {"GetFileVersion", fs_version, CALL_, 1});

// ---- ADODB.Stream ----
// 스크립트는 바이트를 직접 다루지 못해서, 내려받은 파일이나 사진은 이것을 거쳐 읽고 쓴다
typedef struct { u8 *d; u32 n, cap, at; int type, cs, open, mode, sep; } St;
static void st_drop(void *p) { free(((St *)p)->d); free(p); }
static St *st(Obj *o) { St *s = DATA(o); if (!s->open) FAIL(0x800a0e78, "Operation is not allowed when the object is closed."); return s; }
static void st_kind(St *s, int type) { if (s->type != type) FAIL(0x800a0c93, "Operation is not allowed in this context."); }
static void st_put(St *s, const u8 *p, u32 n) { if (s->at + n > s->cap) s->d = grow(s->d, s->cap = (s->at + n) * 2 + 64); memcpy(s->d + s->at, p, n); s->at += n; if (s->at > s->n) s->n = s->at; }
ME(st_open) { St *s = DATA(o); if (s->open) FAIL(0x800a0e79, "Operation is not allowed when the object is open."); s->open = 1; s->n = s->at = 0; return UNDEF; }
ME(st_close) { st(o)->open = 0; return UNDEF; }
ME(st_read) { St *s = st(o); st_kind(s, 1); i32 k = NUMARG(0, -1); u32 h = s->n - s->at; if (k >= 0 && (u32)k < h) h = k; if (!h) return NUL; V v = bytes(s->d + s->at, h); s->at += h; return v; }
ME(st_write) { St *s = st(o); st_kind(s, 1); Bytes *b = need_bytes(a[0]); st_put(s, b->d, b->n); return UNDEF; }
static u32 st_bom(St *s) { return s->at ? 0 : s->cs == CS_UTF16 && s->n > 1 && s->d[0] == 0xff && s->d[1] == 0xfe ? 2 : s->cs == CP_UTF8 && s->n > 2 && s->d[0] == 0xef && s->d[1] == 0xbb && s->d[2] == 0xbf ? 3 : 0; }
/// 앞에서 n글자가 몇 바이트인가
static u32 st_span(St *s, u32 k) { u32 i = s->at; while (k-- && i < s->n) { u8 c = s->d[i]; i += s->cs == CS_UTF16 ? 2 : s->cs < 0 ? 1 : s->cs == CP_UTF8 ? (c >= 0xf0 ? 4 : c >= 0xe0 ? 3 : c >= 0xc0 ? 2 : 1) : s->cs >= 932 && s->cs <= 950 && c > 128 ? 2 : 1; } return i < s->n ? i : s->n; }
static Str *st_line(St *s) { u32 w = s->cs == CS_UTF16 ? 2 : 1, i = s->at; while (i + w <= s->n && !(s->d[i] == (s->sep == 13 ? 13 : 10) && (w == 1 || !s->d[i + 1]))) i += w; int hit = i + w <= s->n; Str *r = from_bytes(s->d + s->at, i - s->at, s->cs); s->at = hit ? i + w : s->n; if (hit && s->sep == -1 && r->len && chars(r)[r->len - 1] == 13) r = str16(chars(r), r->len - 1); return r; }
ME(st_readText) { St *s = st(o); st_kind(s, 2); i32 k = NUMARG(0, -1); s->at += st_bom(s); if (k == -2) return VS(st_line(s)); u32 to = k < 0 ? s->n : st_span(s, k); Str *r = from_bytes(s->d + s->at, to - s->at, s->cs); s->at = to; return VS(r); }
ME(st_writeText) { St *s = st(o); st_kind(s, 2); if (!s->at && !s->n) { if (s->cs == CS_UTF16) st_put(s, (u8 *)"\xff\xfe", 2); if (s->cs == CP_UTF8) st_put(s, (u8 *)"\xef\xbb\xbf", 3); } Str *t = to_str(a[0]); if (NUMARG(1, 0) == 1) t = cat(t, str8(s->sep == 13 ? "\r" : s->sep == 10 ? "\n" : "\r\n")); u32 k; u8 *b = to_bytes(t, s->cs, &k); st_put(s, b, k); free(b); return UNDEF; }
ME(st_load) {
  St *s = st(o); HANDLE h = CreateFileW(TXT(0), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) FAIL(0x800a0bba, "File could not be opened.");
  DWORD k = GetFileSize(h, 0), got = 0; free(s->d); s->d = more(k + 64); s->cap = k + 64; ReadFile(h, s->d, k, &got, 0); CloseHandle(h); s->n = got; s->at = 0; return UNDEF;
}
ME(st_save) {
  St *s = st(o); int over = NUMARG(1, 1) & 2; HANDLE h = CreateFileW(TXT(0), GENERIC_WRITE, 0, 0, over ? CREATE_ALWAYS : CREATE_NEW, FILE_ATTRIBUTE_NORMAL, 0); if (h == INVALID_HANDLE_VALUE) FAIL(0x800a0bbc, "Write to file failed.");
  DWORD k; for (u32 i = 0; i < s->n; i += 65536) WriteFile(h, s->d + i, s->n - i < 65536 ? s->n - i : 65536, &k, 0); CloseHandle(h); s->at = 0; return UNDEF;
}
ME(st_copyTo) { St *s = st(o); if (!is_obj(a[0]) || O(a[0])->h.a != C_HOST || O(a[0])->u.host.k != o->u.host.k) bad_arg(); St *t = st(O(a[0])); i32 k = NUMARG(1, -1); u32 h = s->n - s->at; if (k >= 0 && (u32)k < h) h = k; if (t == s) bad_arg(); st_put(t, s->d + s->at, h); s->at += h; return UNDEF; }
ME(st_eosSet) { St *s = st(o); s->n = s->at; return UNDEF; } ME(st_flush) { st(o); return UNDEF; } ME(st_skip) { st_line(st(o)); return UNDEF; }
ME(st_type) { St *s = DATA(o); if (!set) return INT(s->type); int k = to_i32(a[0]); if (k != 1 && k != 2) bad_arg(); if (s->open && s->at) FAIL(0x800a0c93, "Operation is not allowed in this context."); s->type = k; return UNDEF; }
ME(st_mode) { St *s = DATA(o); if (!set) return INT(s->mode); s->mode = to_i32(a[0]); return UNDEF; }
ME(st_pos) { St *s = st(o); if (!set) return INT(s->at); i32 k = to_i32(a[0]); if (k < 0) bad_arg(); if ((u32)k > s->n) { s->d = grow(s->d, s->cap = k + 64); memset(s->d + s->n, 0, k - s->n); s->n = k; } s->at = k; return UNDEF; }
ME(st_size) { return INT(st(o)->n); } ME(st_eos) { St *s = st(o); return BOOL(s->at >= s->n); } ME(st_state) { return INT(((St *)DATA(o))->open); }
ME(st_cs) { St *s = DATA(o); if (!set) return SLOT(o, 0); if (s->open && s->at) FAIL(0x800a0c93, "Operation is not allowed in this context."); Str *t = to_str(a[0]); s->cs = charset(t); SLOT(o, 0) = VS(t); return UNDEF; }
ME(st_sep) { St *s = DATA(o); if (!set) return INT(s->sep); s->sep = to_i32(a[0]); return UNDEF; }
KIND(stream, "ADODB.Stream", st_drop, {"Open", st_open, CALL_}, {"Close", st_close, CALL_}, {"Read", st_read, CALL_}, {"Write", st_write, CALL_, 1}, {"ReadText", st_readText, CALL_}, {"WriteText", st_writeText, CALL_, 1}, {"LoadFromFile", st_load, CALL_, 1}, {"SaveToFile", st_save, CALL_, 1}, {"CopyTo", st_copyTo, CALL_, 1}, {"SetEOS", st_eosSet, CALL_}, {"Flush", st_flush, CALL_}, {"SkipLine", st_skip, CALL_},
  {"Type", st_type, R | W}, {"Mode", st_mode, R | W}, {"Position", st_pos, R | W}, {"Size", st_size, R}, {"EOS", st_eos, R}, {"State", st_state, R}, {"Charset", st_cs, R | W}, {"LineSeparator", st_sep, R | W});

// ---- 통신: MSXML2.XMLHTTP, WinHttp.WinHttpRequest ----
// 기다리지 말라고 해도(async) 여기서는 send 안에서 답까지 받고 onreadystatechange를 부른다
enum { H_READY, H_BODY, H_TEXT, H_METHOD, H_URL, H_HEADS, H_N };
typedef struct { HINTERNET s, c, r; int state, status, wait[4]; } Web;
static void web_shut(Web *w) { if (w->r) WinHttpCloseHandle(w->r); if (w->c) WinHttpCloseHandle(w->c); if (w->s) WinHttpCloseHandle(w->s); w->r = w->c = w->s = 0; }
static void web_drop(void *p) { web_shut(p); free(p); }
static void web_step(Obj *o, int k) { ((Web *)DATA(o))->state = k; V f = SLOT(o, H_READY); if (callable(f)) call(f, VO(o), 0, 0); }
ME(h_open) { Web *w = DATA(o); web_shut(w); SLOT(o, H_METHOD) = VS(to_str(a[0])); SLOT(o, H_URL) = VS(to_str(a[1])); SLOT(o, H_HEADS) = VS(a_empty); SLOT(o, H_BODY) = SLOT(o, H_TEXT) = UNDEF; w->status = 0; web_step(o, 1); return UNDEF; }
ME(h_header) { Web *w = DATA(o); if (w->state != 1) FAIL(0x80004005, "Unspecified error"); SLOT(o, H_HEADS) = VS(cat(cat(cat(S(SLOT(o, H_HEADS)), to_str(a[0])), str8(": ")), cat(to_str(a[1]), str8("\r\n")))); return UNDEF; }
static NORETURN void no_web(Web *w) { DWORD e = GetLastError(); web_shut(w); w->state = 4; if (e == ERROR_WINHTTP_NAME_NOT_RESOLVED) FAIL(0x800c0005, "The system cannot locate the resource specified."); if (e == ERROR_WINHTTP_TIMEOUT) FAIL(0x80072ee2, "The operation timed out"); FAIL(0x800c0008, "The download of the specified resource has failed."); }
ME(h_send) {
  Web *w = DATA(o); if (w->state != 1) FAIL(0x80004005, "Unspecified error"); Str *url = S(SLOT(o, H_URL)), *me = S(SLOT(o, H_METHOD)), *hs = S(SLOT(o, H_HEADS));
  URL_COMPONENTS u = {sizeof u}; wchar_t h[300], p[2100]; u.lpszHostName = h; u.dwHostNameLength = 300; u.lpszUrlPath = p; u.dwUrlPathLength = 2100; wchar_t *q = wide(url); if (!WinHttpCrackUrl(q, 0, 0, &u)) FAIL(0x80070057, "The parameter is incorrect.");
  Str *path = WIDE(p); if (u.dwUrlPathLength + 1 < 2100 && u.lpszExtraInfo && *u.lpszExtraInfo && u.lpszUrlPath == p && !wcschr(p, '?')) path = cat(path, WIDE(u.lpszExtraInfo)); if (!path->len) path = str8("/");
  u8 *body = 0, *own = 0; u32 k = 0; if (n && !is_none(a[0])) { Bytes *b = is_bytes(a[0]); if (b) body = b->d, k = b->n; else body = own = to_bytes(to_str(a[0]), CP_UTF8, &k); }
  w->s = WinHttpOpen(L"Mozilla/4.0 (compatible; Win32; WinHttp.WinHttpRequest.5)", 0, 0, 0, 0); if (w->wait[0]) WinHttpSetTimeouts(w->s, w->wait[0], w->wait[1], w->wait[2], w->wait[3]);
  w->c = WinHttpConnect(w->s, h, u.nPort, 0); w->r = w->c ? WinHttpOpenRequest(w->c, wide(me), wide(path), 0, 0, 0, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : 0;
  int ok = w->r && WinHttpSendRequest(w->r, hs->len ? wide(hs) : 0, hs->len, body, k, k, 0) && WinHttpReceiveResponse(w->r, 0); free(own); if (!ok) no_web(w);
  DWORD st = 0, z = 4; WinHttpQueryHeaders(w->r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &st, &z, 0); w->status = st; web_step(o, 2); web_step(o, 3);
  u8 *d = 0; u32 len = 0; DWORD got = 0; do { d = grow(d, len + 8192); got = 0; if (!WinHttpReadData(w->r, d + len, 8192, &got)) break; len += got; } while (got); SLOT(o, H_BODY) = bytes(d, len); free(d); web_step(o, 4); return UNDEF;
}
static Web *web_done(Obj *o) { Web *w = DATA(o); if (w->state < 4) FAIL(0x8000000a, "The data necessary to complete this operation is not yet available."); return w; }
ME(h_ready) { return INT(((Web *)DATA(o))->state); } ME(h_status) { return INT(web_done(o)->status); }
static V head_of(Web *w, int what, const wchar_t *name) { wchar_t b[4096]; DWORD z = sizeof b; if (!w->r || !WinHttpQueryHeaders(w->r, what, name, b, &z, 0)) return name ? VS(a_empty) : VS(a_empty); return TEXT_(b); }
ME(h_statusText) { return head_of(web_done(o), WINHTTP_QUERY_STATUS_TEXT, 0); }
ME(h_getHeader) { Str *s = to_str(a[0]); return head_of(web_done(o), WINHTTP_QUERY_CUSTOM, wide(s)); }
ME(h_allHeaders) { return head_of(web_done(o), WINHTTP_QUERY_RAW_HEADERS_CRLF, 0); }
ME(h_body) { web_done(o); return SLOT(o, H_BODY); }
ME(h_text) {
  Web *w = DATA(o); if (w->state < 4) return VS(a_empty); if (SLOT(o, H_TEXT) != UNDEF) return SLOT(o, H_TEXT); Bytes *b = is_bytes(SLOT(o, H_BODY)); if (!b) return VS(a_empty);
  Str *t; if (b->n > 1 && b->d[0] == 0xff && b->d[1] == 0xfe) t = from_bytes(b->d + 2, b->n - 2, CS_UTF16); else { int bom = b->n > 2 && b->d[0] == 0xef && b->d[1] == 0xbb && b->d[2] == 0xbf ? 3 : 0; t = from_bytes(b->d + bom, b->n - bom, is_utf8(b->d, b->n) ? CP_UTF8 : 949); } return SLOT(o, H_TEXT) = VS(t);
}
ME(h_on) { if (set) { SLOT(o, H_READY) = a[0]; return UNDEF; } return SLOT(o, H_READY); }
ME(h_abort) { Web *w = DATA(o); web_shut(w); w->state = 0; return UNDEF; } ME(h_times) { Web *w = DATA(o); for (int i = 0; i < 4; i++) w->wait[i] = to_i32(a[i]); return UNDEF; } ME(h_wait) { return TRUE_; } ME(h_none) { return UNDEF; }
KIND(web, "MSXML2.XMLHTTP", web_drop, {"open", h_open, CALL_, 2}, {"send", h_send, CALL_}, {"setRequestHeader", h_header, CALL_, 2}, {"abort", h_abort, CALL_}, {"getResponseHeader", h_getHeader, CALL_, 1}, {"getAllResponseHeaders", h_allHeaders, CALL_}, {"setTimeouts", h_times, CALL_, 4}, {"waitForResponse", h_wait, CALL_}, {"setProxy", h_none, CALL_}, {"setOption", h_none, CALL_}, {"Option", h_none, R | W | X},
  {"readyState", h_ready, R}, {"status", h_status, R}, {"statusText", h_statusText, R}, {"responseText", h_text, R}, {"responseBody", h_body, R}, {"onreadystatechange", h_on, R | W});

// ---- MSXML2.DOMDocument에서 base64와 16진수를 푸는 칸만 ----
// 스크립트가 글자를 바이트로 바꿀 때 거의 이 길을 쓴다. XML을 읽는 기능은 없다
enum { E_TYPE, E_TEXT, E_N };
static int b64(u32 c) { return c - 'A' < 26u ? (int)c - 'A' : c - 'a' < 26u ? (int)c - 'a' + 26 : c - '0' < 10u ? (int)c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; }
ME(e_type) { if (set) { SLOT(o, E_TYPE) = VS(to_str(a[0])); return UNDEF; } return SLOT(o, E_TYPE) == UNDEF ? NUL : SLOT(o, E_TYPE); }
ME(e_text) { if (set) { SLOT(o, E_TEXT) = VS(to_str(a[0])); return UNDEF; } return SLOT(o, E_TEXT); }
ME(e_value) {
  Str *t = SLOT(o, E_TYPE) == UNDEF ? a_empty : S(SLOT(o, E_TYPE)); int sixty = like(t, "bin.base64"), hex = like(t, "bin.hex");
  if (set) {
    if (!sixty && !hex) { SLOT(o, E_TEXT) = VS(to_str(a[0])); return UNDEF; }
    Bytes *b = need_bytes(a[0]); Buf r = {0}; static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (hex) for (u32 i = 0; i < b->n; i++) put(&r, "0123456789abcdef"[b->d[i] >> 4]), put(&r, "0123456789abcdef"[b->d[i] & 15]);
    else for (u32 i = 0; i < b->n; i += 3) { u32 k = b->n - i, v = b->d[i] << 16 | (k > 1 ? b->d[i + 1] << 8 : 0) | (k > 2 ? b->d[i + 2] : 0); if (i && i % 54 == 0) put(&r, 10); put(&r, T[v >> 18]); put(&r, T[v >> 12 & 63]); put(&r, k > 1 ? T[v >> 6 & 63] : '='); put(&r, k > 2 ? T[v & 63] : '='); }
    SLOT(o, E_TEXT) = VS(done(&r)); return UNDEF;
  }
  Str *s = S(SLOT(o, E_TEXT)); u16 *c = chars(s); if (!sixty && !hex) return VS(s);
  u8 *d = more(s->len + 4); u32 k = 0, v = 0; int have = 0;
  for (u32 i = 0; i < s->len; i++) { int x = hex ? hexv(c[i]) : b64(c[i]); if (x < 0) { if (c[i] == '=') break; if (is_ws(c[i])) continue; free(d); FAIL(0x80004005, "Error parsing as bin.base64 datatype."); } v = v << (hex ? 4 : 6) | x; have += hex ? 4 : 6; if (have >= 8) have -= 8, d[k++] = v >> have; }
  V r = bytes(d, k); free(d); return r;
}
ME(e_name) { return SLOT(o, E_N); }
KIND(elem, "XMLElement", 0, {"dataType", e_type, R | W}, {"text", e_text, R | W}, {"nodeTypedValue", e_value, R | W}, {"nodeName", e_name, R}, {"tagName", e_name, R});
ME(x_create) { Obj *e = host(&K_elem, 0, E_N + 1); SLOT(e, E_TEXT) = VS(a_empty); SLOT(e, E_N) = VS(to_str(a[0])); return VO(e); }
ME(x_async) { return set ? UNDEF : TRUE_; }
KIND(dom, "MSXML2.DOMDocument", 0, {"createElement", x_create, CALL_, 1}, {"async", x_async, R | W});

// ---- WScript.Shell ----
static Str *fill_env(Str *s) { wchar_t *p = wide(s); DWORD k = ExpandEnvironmentStringsW(p, 0, 0); wchar_t *b = more(k * 2 + 2); ExpandEnvironmentStringsW(p, b, k); Str *r = WIDE(b); free(b); return r; }
static void cant_find(void) { FAIL(0x80070002, "The system cannot find the file specified."); }
ME(s_run) {
  wchar_t *p = wide(fill_env(to_str(a[0]))); while (*p == ' ') p++; wchar_t *file = p, *rest; int show = NUMARG(1, 1), wait = BOOLARG(2, 0);
  if (*p == '"') { file = p + 1; rest = wcschr(file, '"'); if (rest) *rest++ = 0; else rest = L""; } else { rest = wcschr(p, ' '); if (rest) *rest++ = 0; else rest = L""; } while (*rest == ' ') rest++;
  SHELLEXECUTEINFOW x = {sizeof x}; x.fMask = 0x440; x.lpFile = file; x.lpParameters = rest; x.nShow = show; if (!ShellExecuteExW(&x)) cant_find();
  DWORD c = 0; if (x.hProcess) { if (wait) { WaitForSingleObject(x.hProcess, INFINITE); GetExitCodeProcess(x.hProcess, &c); } CloseHandle(x.hProcess); } return INT(c);
}
typedef struct { HANDLE p; DWORD id; } Kid;
static void kid_drop(void *p) { CloseHandle(((Kid *)p)->p); free(p); }
ME(k_status) { return INT(WaitForSingleObject(((Kid *)DATA(o))->p, 0) == WAIT_OBJECT_0); }
ME(k_code) { DWORD c = 0; GetExitCodeProcess(((Kid *)DATA(o))->p, &c); return INT(c == STILL_ACTIVE ? 0 : c); }
ME(k_id) { return INT(((Kid *)DATA(o))->id); } ME(k_in) { return SLOT(o, 0); } ME(k_out) { return SLOT(o, 1); } ME(k_err) { return SLOT(o, 2); } ME(k_kill) { TerminateProcess(((Kid *)DATA(o))->p, 1); return UNDEF; }
KIND(kid, "WshScriptExec", kid_drop, {"Status", k_status, R}, {"ExitCode", k_code, R}, {"ProcessID", k_id, R}, {"StdIn", k_in, R}, {"StdOut", k_out, R}, {"StdErr", k_err, R}, {"Terminate", k_kill, CALL_});
ME(s_exec) {
  wchar_t *cmd = wide(fill_env(to_str(a[0]))); HANDLE p[3][2]; SECURITY_ATTRIBUTES sa = {sizeof sa, 0, 1}; for (int i = 0; i < 3; i++) { CreatePipe(&p[i][0], &p[i][1], &sa, 65536); SetHandleInformation(p[i][i == 0], HANDLE_FLAG_INHERIT, 0); }
  STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = p[0][0]; si.hStdOutput = p[1][1]; si.hStdError = p[2][1];
  int ok = CreateProcessW(0, cmd, 0, 0, 1, 0, 0, 0, &si, &pi); CloseHandle(p[0][0]); CloseHandle(p[1][1]); CloseHandle(p[2][1]); if (!ok) { CloseHandle(p[0][1]); CloseHandle(p[1][0]); CloseHandle(p[2][0]); cant_find(); }
  CloseHandle(pi.hThread); Kid *k = more(sizeof *k); k->p = pi.hProcess; k->id = pi.dwProcessId; Obj *r = host(&K_kid, k, 3); SLOT(r, 0) = stream_of(p[0][1], 1, 1, 0); SLOT(r, 1) = stream_of(p[1][0], 0, 1, 0); SLOT(r, 2) = stream_of(p[2][0], 0, 1, 0); return VO(r);
}
ME(s_popup) { Str *t = n > 2 && a[2] != UNDEF ? to_str(a[2]) : str8("Windows Script Host"); wchar_t *m = TXT(0); return INT(MessageBoxW(0, m, wide(t), NUMARG(3, 0))); }
/// HKCU\a\b → 뿌리와 나머지. 마지막 마디가 값의 이름이고, \로 끝나면 열쇠 자체(기본값)
static HKEY reg_split(Str *s, wchar_t **key, wchar_t **name) {
  static const struct { const wchar_t *n; HKEY h; } t[] = {{L"HKCU", HKEY_CURRENT_USER}, {L"HKLM", HKEY_LOCAL_MACHINE}, {L"HKCR", HKEY_CLASSES_ROOT}, {L"HKEY_CURRENT_USER", HKEY_CURRENT_USER}, {L"HKEY_LOCAL_MACHINE", HKEY_LOCAL_MACHINE}, {L"HKEY_CLASSES_ROOT", HKEY_CLASSES_ROOT}, {L"HKEY_USERS", HKEY_USERS}, {L"HKEY_CURRENT_CONFIG", HKEY_CURRENT_CONFIG}};
  wchar_t *p = wide(s), *q = wcschr(p, '\\'); if (q) { *q++ = 0; for (int i = 0; i < LEN(t); i++) if (!_wcsicmp(p, t[i].n)) { wchar_t *e = wcsrchr(q, '\\'); *key = e ? q : L""; *name = e ? e + 1 : q; if (e) *e = 0; return t[i].h; } }
  fail_hr(0x80070002, cat(cat(str8("Invalid root in registry key \""), s), str8("\".")));
}
static NORETURN void reg_fail(Str *s, const char *m, const char *e) { fail_hr(0x80070002, cat(cat(str8(m), s), str8(e))); }
ME(s_regRead) {
  Str *s = to_str(a[0]); wchar_t *k, *v; HKEY r = reg_split(s, &k, &v), h; if (RegOpenKeyExW(r, k, 0, KEY_READ, &h)) reg_fail(s, "Unable to open registry key \"", "\" for reading.");
  DWORD t = 0, z = 0; LONG e = RegQueryValueExW(h, *v ? v : 0, 0, &t, 0, &z); u8 *b = more(z + 4); if (!e) e = RegQueryValueExW(h, *v ? v : 0, 0, &t, b, &z); RegCloseKey(h); if (e) { free(b); reg_fail(s, "Unable to open registry key \"", "\" for reading."); }
  V x; if (t == REG_DWORD) x = INT(*(i32 *)b); else if (t == REG_SZ) x = TEXT_((wchar_t *)b); else if (t == REG_EXPAND_SZ) x = VS(fill_env(WIDE((wchar_t *)b))); else { Obj *l = arr(0); if (t == REG_MULTI_SZ) for (wchar_t *q = (wchar_t *)b; *q; q += wcslen(q) + 1) push(l, TEXT_(q)); else for (DWORD i = 0; i < z; i++) push(l, INT(b[i])); x = safe(l); }
  free(b); return x;
}
ME(s_regWrite) {
  Str *s = to_str(a[0]), *ty = n > 2 ? to_str(a[2]) : str8("REG_SZ"); wchar_t *k, *v; HKEY r = reg_split(s, &k, &v), h; int num = like(ty, "REG_DWORD") || like(ty, "REG_BINARY"); i32 d = num ? to_i32(a[1]) : 0; wchar_t *t = num ? L"" : TXT(1); if (RegCreateKeyExW(r, k, 0, 0, 0, KEY_WRITE, 0, &h, 0)) reg_fail(s, "Unable to open registry key \"", "\" for writing.");
  LONG e = RegSetValueExW(h, *v ? v : 0, 0, like(ty, "REG_DWORD") ? REG_DWORD : num ? REG_BINARY : like(ty, "REG_EXPAND_SZ") ? REG_EXPAND_SZ : REG_SZ, num ? (u8 *)&d : (u8 *)t, num ? 4 : (DWORD)wcslen(t) * 2 + 2); RegCloseKey(h); if (e) reg_fail(s, "Unable to write to registry key \"", "\"."); return UNDEF;
}
ME(s_regDelete) { Str *s = to_str(a[0]); wchar_t *k, *v; HKEY r = reg_split(s, &k, &v), h; LONG e; if (!*v) e = RegDeleteKeyW(r, k); else if (!(e = RegOpenKeyExW(r, k, 0, KEY_WRITE, &h))) { e = RegDeleteValueW(h, v); RegCloseKey(h); } if (e) reg_fail(s, "Unable to remove registry key \"", "\"."); return UNDEF; }
ME(s_expand) { return VS(fill_env(to_str(a[0]))); }
ME(s_cwd) { if (set) { if (!SetCurrentDirectoryW(TXT(0))) cant_find(); return UNDEF; } wchar_t b[1024]; GetCurrentDirectoryW(1024, b); return TEXT_(b); }
ME(ev_item) { wchar_t *k = TXT(0); if (set) { SetEnvironmentVariableW(k, TXT(n - 1)); if (DATA(o)) { HKEY h; if (!RegCreateKeyExW(HKEY_CURRENT_USER, L"Environment", 0, 0, 0, KEY_WRITE, 0, &h, 0)) { wchar_t *v = TXT(n - 1); RegSetValueExW(h, k, 0, REG_SZ, (u8 *)v, (DWORD)wcslen(v) * 2 + 2); RegCloseKey(h); } } return UNDEF; } DWORD z = GetEnvironmentVariableW(k, 0, 0); if (!z) return VS(a_empty); wchar_t *b = more(z * 2 + 2); GetEnvironmentVariableW(k, b, z); V v = TEXT_(b); free(b); return v; }
static Obj *env_all(void) { Obj *v = arr(0); wchar_t *p = GetEnvironmentStringsW(); for (wchar_t *q = p; *q; q += wcslen(q) + 1) if (*q != '=') push(v, TEXT_(q)); FreeEnvironmentStringsW(p); return v; }
ME(ev_count) { return INT(env_all()->len); } ME(ev_remove) { SetEnvironmentVariableW(TXT(0), 0); return UNDEF; }
KIND(env, "WshEnvironment", 0, {"Item", ev_item, R | W | X | DEF, 1}, {"Count", ev_count, CALL_ | R}, {"length", ev_count, R}, {"Remove", ev_remove, CALL_, 1});
ME(s_env) { Obj *e = host(&K_env, 0, 0); if (n && like(to_str(a[0]), "user")) DATA(e) = (void *)1; return VO(e); }
static const struct { const char *n; int id; } SPECIAL[] = {{"AllUsersDesktop", 0x19}, {"AllUsersStartMenu", 0x16}, {"AllUsersPrograms", 0x17}, {"AllUsersStartup", 0x18}, {"Desktop", 0x10}, {"AppData", 0x1a}, {"PrintHood", 0x1b}, {"Templates", 0x15}, {"Fonts", 0x14}, {"NetHood", 0x13}, {"StartMenu", 0xb}, {"SendTo", 9}, {"Recent", 8}, {"Startup", 7}, {"Favorites", 6}, {"MyDocuments", 5}, {"Programs", 2}};
static V special(int id) { wchar_t b[MAX_PATH] = {0}; SHGetSpecialFolderPathW(0, b, id, 0); return TEXT_(b); }
ME(sp_item) { if (is_num(a[0])) { u32 i = to_i32(a[0]); return i < LEN(SPECIAL) ? special(SPECIAL[i].id) : VS(a_empty); } Str *s = to_str(a[0]); for (int i = 0; i < LEN(SPECIAL); i++) if (like(s, SPECIAL[i].n)) return special(SPECIAL[i].id); return VS(a_empty); }
ME(sp_count) { return INT(LEN(SPECIAL)); }
KIND(special, "WshSpecialFolders", 0, {"Item", sp_item, R | X | DEF, 1}, {"Count", sp_count, CALL_ | R}, {"length", sp_count, R});
ME(s_special) { return VO(host(&K_special, 0, 0)); }
// 바로 가기. 시작 프로그램 폴더에 넣어 두는 스크립트가 많다. 파일은 진짜 .lnk의 머리와 글자 묶음만 적는다
enum { L_TARGET, L_ARGS, L_DESC, L_DIR, L_ICON, L_HOT, L_STYLE, L_FULL, L_N };
static V lnk(Obj *o, int i, V *a, int set) { if (set) { SLOT(o, i) = i == L_STYLE ? INT(to_i32(a[0])) : VS(to_str(a[0])); return UNDEF; } return SLOT(o, i); }
ME(l_target) { return lnk(o, L_TARGET, a, set); } ME(l_args) { return lnk(o, L_ARGS, a, set); } ME(l_desc) { return lnk(o, L_DESC, a, set); } ME(l_dir) { return lnk(o, L_DIR, a, set); } ME(l_icon) { return lnk(o, L_ICON, a, set); } ME(l_hot) { return lnk(o, L_HOT, a, set); } ME(l_style) { return lnk(o, L_STYLE, a, set); } ME(l_full) { return SLOT(o, L_FULL); }
ME(l_save) {
  Buf b = {0}; Str *v[] = {S(SLOT(o, L_DESC)), S(SLOT(o, L_TARGET)), S(SLOT(o, L_DIR)), S(SLOT(o, L_ARGS)), S(SLOT(o, L_ICON))}; HANDLE h = CreateFileW(wide(S(SLOT(o, L_FULL))), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) fail_hr(0x80070005, cat(cat(str8("Unable to save shortcut \""), S(SLOT(o, L_FULL))), str8("\"."))); DWORD k;
  if (ends(wide(S(SLOT(o, L_FULL))), L".url")) { Str *s = cat(cat(str8("[InternetShortcut]\r\nURL="), v[1]), str8("\r\n")); u32 z; u8 *d = to_bytes(s, 949, &z); WriteFile(h, d, z, &k, 0); free(d); CloseHandle(h); return UNDEF; }
  u32 head[19] = {0x4c, 0x21401, 0, 0xc0, 0x46000000, 0x80}; for (int i = 0; i < 5; i++) if (v[i]->len) head[5] |= 4 << i; head[15] = to_i32(SLOT(o, L_STYLE)); for (int i = 0; i < 5; i++) if (v[i]->len) put(&b, v[i]->len), putstr(&b, v[i]);
  WriteFile(h, head, 76, &k, 0); WriteFile(h, b.s, b.n * 2, &k, 0); free(b.s); CloseHandle(h); return UNDEF;
}
KIND(link, "WshShortcut", 0, {"TargetPath", l_target, R | W}, {"Arguments", l_args, R | W}, {"Description", l_desc, R | W}, {"WorkingDirectory", l_dir, R | W}, {"IconLocation", l_icon, R | W}, {"Hotkey", l_hot, R | W}, {"WindowStyle", l_style, R | W}, {"FullName", l_full, R | DEF}, {"Save", l_save, CALL_});
ME(s_link) { Str *s = to_str(a[0]); wchar_t *p = wide(s); if (!ends(p, L".lnk") && !ends(p, L".url")) FAIL(0x80020009, "The shortcut pathname must end with .lnk or .url."); Obj *l = host(&K_link, 0, L_N); for (int i = 0; i < L_N; i++) SLOT(l, i) = VS(a_empty); SLOT(l, L_STYLE) = INT(1); SLOT(l, L_FULL) = VS(full_path(p)); return VO(l); }
ME(s_false) { return FALSE_; } ME(s_true) { return TRUE_; } ME(s_none) { return UNDEF; }
KIND(shell, "WScript.Shell", 0, {"Run", s_run, CALL_, 1}, {"Exec", s_exec, CALL_, 1}, {"Popup", s_popup, CALL_, 1}, {"RegRead", s_regRead, CALL_, 1}, {"RegWrite", s_regWrite, CALL_, 2}, {"RegDelete", s_regDelete, CALL_, 1}, {"ExpandEnvironmentStrings", s_expand, CALL_, 1}, {"Environment", s_env, R | X}, {"SpecialFolders", s_special, R}, {"CurrentDirectory", s_cwd, R | W}, {"CreateShortcut", s_link, CALL_, 1}, {"SendKeys", s_none, CALL_}, {"AppActivate", s_false, CALL_}, {"LogEvent", s_true, CALL_});
ME(a_exec) { wchar_t *f = TXT(0), *g = n > 1 && !is_none(a[1]) ? TXT(1) : 0, *d = n > 2 && !is_none(a[2]) ? TXT(2) : 0, *v = n > 3 && !is_none(a[3]) ? TXT(3) : 0; ShellExecuteW(0, v && *v ? v : 0, f, g, d && *d ? d : 0, NUMARG(4, 1)); return UNDEF; }
KIND(app, "Shell.Application", 0, {"ShellExecute", a_exec, CALL_, 1}, {"Open", a_exec, CALL_, 1}, {"MinimizeAll", s_none, CALL_});
static V who(int what) { wchar_t b[300]; DWORD k = 300; if (what ? !GetUserNameW(b, &k) : !GetComputerNameW(b, &k)) *b = 0; return TEXT_(b); }
ME(n_pc) { return who(0); } ME(n_user) { return who(1); }
KIND(network, "WScript.Network", 0, {"ComputerName", n_pc, R}, {"UserName", n_user, R}, {"UserDomain", n_pc, R});
ME(t_guid) { char b[48]; u32 v[4]; for (int i = 0; i < 4; i++) v[i] = (u32)(num_of(math_random(UNDEF, 0, 0)) * 4294967296.0); snprintf(b, 48, "{%08X-%04X-4%03X-%04X-%04X%08X}", v[0], v[1] >> 16, v[1] & 0xfff, 0x8000 | (v[2] >> 16 & 0x3fff), v[2] & 0xffff, v[3]); return VS(str8(b)); }
KIND(typelib, "Scriptlet.TypeLib", 0, {"GUID", t_guid, R});

// ---- 물건 만들기 ----
static Obj *make(Str *name) {
  static const struct { const char *n; const Kind *k; int slots, size; } t[] = {{"Scripting.FileSystemObject", &K_fso}, {"Scripting.Dictionary", &K_dict, 1}, {"WScript.Shell", &K_shell}, {"WScript.Network", &K_network}, {"Shell.Application", &K_app}, {"ADODB.Stream", &K_stream, 1, sizeof(St)},
    {"MSXML2.XMLHTTP", &K_web, H_N, sizeof(Web)}, {"Microsoft.XMLHTTP", &K_web, H_N, sizeof(Web)}, {"MSXML2.ServerXMLHTTP", &K_web, H_N, sizeof(Web)}, {"WinHttp.WinHttpRequest", &K_web, H_N, sizeof(Web)}, {"MSXML2.DOMDocument", &K_dom}, {"Microsoft.XMLDOM", &K_dom}, {"MSXML2.FreeThreadedDOMDocument", &K_dom}, {"Scriptlet.TypeLib", &K_typelib}};
  u16 *c = chars(name); u32 k = name->len; while (k && (c[k - 1] == '.' || c[k - 1] - '0' < 10u)) k--; Str *s = k == name->len ? name : str16(c, k); // 끝의 판 번호(.6.0)는 가리지 않는다
  for (int i = 0; i < LEN(t); i++) if (like(s, t[i].n)) { Obj *o = host(t[i].k, t[i].size ? more(t[i].size) : 0, t[i].slots); if (t[i].k == &K_dict) SLOT(o, 0) = VO(mk(C_OBJECT, 0)); if (t[i].k == &K_stream) { St *x = DATA(o); x->type = 2; x->cs = CS_UTF16; x->sep = -1; SLOT(o, 0) = VS(str8("Unicode")); } return o; }
  void (WINAPI *miss)(const wchar_t *) = (void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "ZhNoObject"); if (miss) miss(wide(name)); // 가짜 PC에 없는 것을 찾았다고 적어 둔다
  return 0;
}
FN(new_activex) { g_new = 0; if (!n) FAIL(0x800a01ad, "Automation server can't create object"); Obj *o = make(to_str(a[0])); if (!o) FAIL(0x800a01ad, "Automation server can't create object"); return VO(o); }
FN(get_object) { Obj *o = n > 1 ? make(to_str(a[1])) : n ? make(to_str(a[0])) : 0; if (!o) FAIL(0x800a01ad, "Automation server can't create object"); return VO(o); }

// ---- WScript ----
static wchar_t g_script[1024], g_exe[1024]; static wchar_t **g_args; static int g_argn;
static int named(const wchar_t *s) { return *s == '/'; }
static Obj *args_of(int which) { Obj *v = arr(0); for (int i = 0; i < g_argn; i++) if (!which || (which == 2) == named(g_args[i])) push(v, TEXT_(g_args[i])); return v; }
static const Kind K_args;
ME(na_item) { Str *k = to_str(a[0]); for (int i = 0; i < g_argn; i++) if (named(g_args[i])) { wchar_t *c = wcschr(g_args[i], ':'); int l = c ? (int)(c - g_args[i]) - 1 : (int)wcslen(g_args[i]) - 1; if (l == (int)k->len && !_wcsnicmp(g_args[i] + 1, chars(k), l)) return c ? TEXT_(c + 1) : UNDEF; } return UNDEF; }
ME(na_exists) { Str *k = to_str(a[0]); for (int i = 0; i < g_argn; i++) if (named(g_args[i])) { wchar_t *c = wcschr(g_args[i], ':'); int l = c ? (int)(c - g_args[i]) - 1 : (int)wcslen(g_args[i]) - 1; if (l == (int)k->len && !_wcsnicmp(g_args[i] + 1, chars(k), l)) return TRUE_; } return FALSE_; }
KIND(named, "WshNamed", 0, {"Item", na_item, R | X | DEF, 1}, {"Exists", na_exists, CALL_, 1}, {"Count", list_count, CALL_ | R}, {"length", list_count, R});
ME(ar_named) { return list(&K_named, args_of(2)); } ME(ar_unnamed) { return list(&K_args, args_of(1)); }
static const Mem m_args[] = {{"Item", list_item, R | X | DEF, 1}, {"Count", list_count, CALL_ | R}, {"length", list_count, R}, {"Named", ar_named, R}, {"Unnamed", ar_unnamed, R}, {"ShowUsage", s_none, CALL_}}; static const Kind K_args = {"WshArguments", m_args, LEN(m_args), 0};
static V std_of(DWORD id, int write) { HANDLE h = g_gui ? 0 : GetStdHandle(id); if (!h || h == INVALID_HANDLE_VALUE) FAIL(0x80070006, "The handle is invalid."); return stream_of(h, write, GetFileType(h) != FILE_TYPE_DISK, 1); }
enum { G_IN, G_OUT, G_ERR, G_N };
static V std_slot(Obj *o, int i) { if (SLOT(o, i) == UNDEF) SLOT(o, i) = std_of(i == G_IN ? STD_INPUT_HANDLE : i == G_OUT ? STD_OUTPUT_HANDLE : STD_ERROR_HANDLE, i != G_IN); return SLOT(o, i); }
ME(w_in) { return std_slot(o, G_IN); } ME(w_out) { return std_slot(o, G_OUT); } ME(w_err) { return std_slot(o, G_ERR); }
ME(w_echo) { return echo(UNDEF, a, n); } ME(w_quit) { return quit(UNDEF, a, n); } ME(w_sleep) { i32 k = to_i32(a[0]); if (k < 0) bad_arg(); Sleep(k); return UNDEF; }
ME(w_create) { Str *s = to_str(a[0]); Obj *r = make(s); if (!r) fail_hr(0x80020009, cat(cat(str8("Could not locate automation class named \""), s), str8("\"."))); return VO(r); }
ME(w_get) { return get_object(UNDEF, a, n); }
ME(w_args) { return list(&K_args, args_of(0)); } ME(w_name) { return TEXT_(tail(g_script)); } ME(w_full) { return TEXT_(g_script); } ME(w_exe) { return TEXT_(g_exe); } ME(w_path) { return VS(parent_of(g_exe)); }
ME(w_title) { return VS(str8("Windows Script Host")); } ME(w_ver) { return VS(str8("5.812")); } ME(w_build) { return INT(16384); } ME(w_self) { return VO(o); }
ME(w_inter) { static int on = 1; if (set) { on = truthy(a[0]); return UNDEF; } return BOOL(on); } ME(w_time) { static i32 t; if (set) { t = to_i32(a[0]); return UNDEF; } return INT(t); }
KIND(wsh, "WScript", 0, {"Echo", w_echo, CALL_}, {"Quit", w_quit, CALL_}, {"Sleep", w_sleep, CALL_, 1}, {"CreateObject", w_create, CALL_, 1}, {"GetObject", w_get, CALL_, 1}, {"ConnectObject", s_none, CALL_}, {"DisconnectObject", s_none, CALL_}, {"Arguments", w_args, R}, {"ScriptName", w_name, R}, {"ScriptFullName", w_full, R}, {"FullName", w_exe, R}, {"Path", w_path, R}, {"Name", w_title, R | DEF}, {"Version", w_ver, R}, {"BuildVersion", w_build, R},
  {"Interactive", w_inter, R | W}, {"Timeout", w_time, R | W}, {"Application", w_self, R}, {"StdIn", w_in, R}, {"StdOut", w_out, R}, {"StdErr", w_err, R});

static Obj *items_of(Obj *o) {
  const Kind *k = o->u.host.k;
  if (k == &K_files) return inside(PATH(o), 0); if (k == &K_folders) return inside(PATH(o), 1); if (k == &K_dict) return dall(o, 0); if (k == &K_env) return env_all(); if (k == &K_args || k == &K_named || k == &K_drives || k == &K_safe) return O(SLOT(o, 0));
  if (k == &K_special) { Obj *v = arr(0); for (int i = 0; i < LEN(SPECIAL); i++) push(v, special(SPECIAL[i].id)); return v; }
  FAIL(0x800a01c3, "Object not a collection");
}
static void host_drop(Obj *o) { if (o->u.host.p && o->u.host.k->drop) o->u.host.k->drop(o->u.host.p); }
static void host_setup(void) {
  Obj *w = host(&K_wsh, 0, G_N); def(g_global, A("WScript"), VO(w), 0); def(g_global, A("WSH"), VO(w), 0); g_keep[g_keepn++] = w;
  def(g_global, A("ActiveXObject"), VO(native(new_activex, "ActiveXObject", 1, 1)), P_W | P_C); def(g_global, A("Enumerator"), VO(native(new_enumerator, "Enumerator", 1, 1)), P_W | P_C); def(g_global, A("VBArray"), VO(native(new_vbarray, "VBArray", 1, 1)), P_W | P_C); method(g_global, "GetObject", get_object, 1);
}
