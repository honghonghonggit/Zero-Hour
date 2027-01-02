// 자바스크립트 실행기의 바닥: 값, 쓰레기 수집, 글자, 이름표.
// 윈도우의 JScript 자리에 들어갈 것이다. C로 써서 가짜 PC 안에서 보통 프로그램처럼 돈다. 그래서 되감기와 파일 기록이 따로 손대지 않아도 된다.
// 같은 소스를 리눅스에서도 컴파일해 공개 언어 시험을 빨리 돌린다(score/js.py).
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t i32;
typedef uint64_t u64;
#define NOINLINE __attribute__((noinline))
#define NORETURN __attribute__((noreturn))

// ---- 값 ----
// 여덟 바이트 하나에 담는다. 보통은 소수 그대로고, 소수로는 나올 수 없는 윗자리를 꼬리표로 쓴다. 정수는 따로 둬야 비트 계산이 빠르다.
typedef u64 V;
enum { T_MISC = 0xfff9, T_INT = 0xfffa, T_STR = 0xfffb, T_OBJ = 0xfffc };
#define TAG(v) ((u32)((v) >> 48))
#define MK(t, x) ((V)(t) << 48 | (u64)(x))
#define UNDEF MK(T_MISC, 0)
#define NUL MK(T_MISC, 1)
#define FALSE_ MK(T_MISC, 2)
#define TRUE_ MK(T_MISC, 3)
#define EMPTY MK(T_MISC, 4) // 배열의 빈 칸이나 "없음". 프로그램에는 보이지 않는다
#define BOOL(b) ((b) ? TRUE_ : FALSE_)
#define INT(i) MK(T_INT, (u32)(i))
#define is_int(v) (TAG(v) == T_INT)
#define is_str(v) (TAG(v) == T_STR)
#define is_obj(v) (TAG(v) == T_OBJ)
#define is_dbl(v) (TAG(v) < T_MISC)
#define is_num(v) (is_dbl(v) || is_int(v))
#define is_bool(v) ((v) == TRUE_ || (v) == FALSE_)
#define is_none(v) ((v) == UNDEF || (v) == NUL)
#define PTR(v) ((void *)(uintptr_t)((v) & 0xffffffffffffull))
#define S(v) ((Str *)PTR(v))
#define O(v) ((Obj *)PTR(v))
#define VS(s) MK(T_STR, (uintptr_t)(s))
#define VO(o) MK(T_OBJ, (uintptr_t)(o))
static inline V DBL(double d) { union { double d; V v; } u = {d}; return d != d ? 0x7ff8000000000000ull : u.v; }
static inline double dbl(V v) { union { V v; double d; } u = {v}; return u.d; }
/// 정수로 나타낼 수 있으면 정수로. -0은 소수로 남는다
static inline V NUM(double d) { i32 i = (i32)(d > -2147483649.0 && d < 2147483648.0 ? d : 0); return i == d && (i || !signbit(d)) ? INT(i) : DBL(d); }
#define num_of(v) (is_int(v) ? (double)(i32)(v) : dbl(v))

// ---- 쓰레기 수집 ----
// 칸은 옮기지 않는다. C 스택에서 칸의 주소처럼 보이는 것은 모두 살아 있다고 본다. 그래서 C 함수가 쥔 값을 따로 적어 둘 필요가 없다.
// 길이가 변하는 것(긴 글자, 속성 표, 배열)은 malloc에 두고 칸이 갖는다.
enum { K_FREE, K_STR, K_OBJ, K_SCOPE };
typedef struct { u8 kind, mark, a, b; } Head;
typedef struct Str Str;
typedef struct Obj Obj;
typedef struct Scope Scope;
typedef struct Fn Fn;
typedef struct Node Node;
struct Str {
  Head h; // a: 이름표에 올랐나, b: 지우지 않는다(소스에 적힌 이름)
  u32 len, hash, idx; // idx: 배열의 칸 번호로 읽히면 그 번호, 아니면 ~0. 이름표에 오를 때 채운다
  u16 *s;             // 이어 붙이기만 하고 아직 펴지 않았으면 0
  Str *l, *r, *next;
  u16 in[];
};
typedef struct { Str *k; V v; Obj *set; u32 fl; } Prop;
enum { P_W = 1, P_E = 2, P_C = 4, P_ACC = 8, P_DEAD = 16, P_ALL = 7 };
typedef V (*Native)(V self, V *a, int n);
enum { C_OBJECT, C_FUNCTION, C_ARRAY, C_STRING, C_NUMBER, C_BOOLEAN, C_DATE, C_REGEXP, C_ERROR, C_ARGS, C_MATH, C_JSON, C_GLOBAL, C_HOST, C_BOX, C_INST, C_COLL, C_VARR, C_REC }; // C_BOX부터는 매크로 실행기(macro/)가 쓴다
struct Obj {
  Head h; // a: 종류(C_…), b: 더 넣을 수 없나
  Obj *proto;
  Prop *p;
  u32 n, cap, live, *ix, ixn; // ix: 속성이 많으면 만드는 찾기 표
  V *el;                      // 빽빽한 배열. 흩어진 배열이 되면 0이고 칸도 속성으로 간다
  u32 ecap, len;
  u8 thin, lenro, ctor;       // 흩어진 배열인가, length를 못 바꾸나, new로 부를 수 있나
  union {
    V v;                      // 감싼 값, 날짜
    struct { Native fn; const char *nm; Fn *f; Scope *sc; Obj *to; V *args; u32 n; } f; // to, args, n은 bind
    struct { Str *src; struct Re *re; u8 g, i, m; } re;
    struct { Scope *sc; i32 *map; u32 n; } args;
    struct { const struct Kind *k; void *p; V v; } host; // 윈도우의 물건(host.h). p: C 쪽 자료, v: 함께 살아야 할 값
  } u;
};
enum { S_FN, S_WITH, S_CATCH, S_NAME, S_GLOBAL };
struct Scope {
  Head h; // a: 종류, b: 안의 함수가 붙들 수 있나
  Scope *up;
  Fn *f;
  Obj *o;    // with의 물건, 바깥, 또는 eval이 더 넣은 변수들
  Str *name; // catch의 이름, 함수식의 제 이름
  u32 n;
  V *v, in[4];
};

#define SEG 65536
enum { CLASSES = 17 }; // 16바이트 간격, 256바이트까지
typedef struct Seg { struct Seg *next; u32 size, count; u8 *first; } Seg;
typedef struct Free { Head h; struct Free *next; } Free;
static Free *g_free[CLASSES];
static Seg *g_segs;
static uintptr_t g_low = ~(uintptr_t)0, g_high;
static Seg **g_map; // 주소에서 조각을 찾는 표
static u32 g_mapn;
#ifndef GC_ROOM
#define GC_ROOM (24 << 20) // 이만큼 새로 쓰면 쓸어 낸다. 시험할 때는 아주 작게 잡아 자주 쓸게 한다
#endif
static size_t g_since, g_limit = GC_ROOM, g_live;
static char *g_base, *g_bottom; // C 스택의 시작과 더 내려가면 안 되는 곳

static void *more(size_t n) { void *p = calloc(1, n ? n : 1); if (!p) { fputs("Out of memory\n", stderr); exit(7); } g_since += n; return p; }
static void *grow(void *p, size_t n) { p = realloc(p, n); if (!p) { fputs("Out of memory\n", stderr); exit(7); } g_since += n; return p; }
static void gc(void);
static Seg *seg_of(uintptr_t a) {
  a &= ~(uintptr_t)(SEG - 1);
  if (a < g_low || a >= g_high) return 0;
  for (u32 i = (u32)(a >> 16) * 2654435761u & (g_mapn - 1); g_map[i]; i = (i + 1) & (g_mapn - 1)) if ((uintptr_t)g_map[i] == a) return g_map[i];
  return 0;
}
static void map_add(Seg *s) { u32 i = (u32)((uintptr_t)s >> 16) * 2654435761u & (g_mapn - 1); while (g_map[i]) i = (i + 1) & (g_mapn - 1); g_map[i] = s; }
static u32 g_segn;
static NOINLINE void new_seg(int c) {
  static u8 *pool; static u32 left;
  if (!left) { pool = more(SEG * 17); pool = (u8 *)(((uintptr_t)pool + SEG - 1) & ~(uintptr_t)(SEG - 1)); left = 16; }
  Seg *s = (Seg *)pool; pool += SEG; left--;
  s->size = c * 16; s->first = (u8 *)s + 64; s->count = (SEG - 64) / s->size; s->next = g_segs; g_segs = s;
  if (++g_segn * 2 > g_mapn) { free(g_map); g_mapn = g_mapn ? g_mapn * 2 : 64; g_map = calloc(g_mapn, sizeof *g_map); for (Seg *t = g_segs; t; t = t->next) map_add(t); } else map_add(s);
  if ((uintptr_t)s < g_low) g_low = (uintptr_t)s;
  if ((uintptr_t)s + SEG > g_high) g_high = (uintptr_t)s + SEG;
  for (u32 i = s->count; i--;) { Free *f = (Free *)(s->first + i * s->size); f->next = g_free[c]; g_free[c] = f; }
}
/// 칸의 크기를 갈림길로 고른다. 그냥 셈으로 고르면 "글의 길이 → 칸 → 그 뒤에 얻은 모든 칸의 주소"가 이어져서,
/// 범인 찾기가 읽기만 한 파일의 내용이 상관없는 곳까지 흘렀다고 본다(넓게 보기는 주소까지 좇는다).
static inline int pick_class(size_t n) {
  int c = 0;
#define C_(k) case k: c = k; __asm__ volatile("" : "+r"(c)); break;
  switch ((n + 15) / 16) { C_(1) C_(2) C_(3) C_(4) C_(5) C_(6) C_(7) C_(8) C_(9) C_(10) C_(11) C_(12) C_(13) C_(14) C_(15) C_(16) }
  return c;
}
static void *cell(int kind, size_t n) {
  int c = pick_class(n);
  if (g_since > g_limit) gc();
  if (!g_free[c]) new_seg(c);
  Free *f = g_free[c];
  g_free[c] = f->next;
  for (u64 *p = (u64 *)f, *e = p + c * 2; p < e; p++) *p = 0; // 작은 칸이라 memset을 부르는 것보다 싸다
  f->h.kind = kind;
  g_since += c * 16;
  return f;
}

// ---- 글자 ----
static Str **g_atoms; static u32 g_atomn, g_atomc;
#define INLINE_CH ((256 - sizeof(Str)) / 2)
static Str *str_new(u32 len) { // 내용은 부른 쪽이 채운다
  if (len <= INLINE_CH) { Str *s = cell(K_STR, sizeof(Str) + len * 2); s->len = len; s->s = s->in; return s; }
  Str *s = cell(K_STR, sizeof(Str)); s->s = more((size_t)len * 2); s->len = len; return s;
}
static Str *str16(const u16 *p, u32 n) { Str *s = str_new(n); memcpy(s->s, p, n * 2); return s; }
static Str *str8(const char *p) { u32 n = (u32)strlen(p); Str *s = str_new(n); for (u32 i = 0; i < n; i++) s->s[i] = (u8)p[i]; return s; }
/// 이어 붙인 것을 편다. 왼쪽으로 깊게 매달리는 일이 많아서 오른쪽부터 채우며 왼쪽으로 내려간다.
static NOINLINE void flatten(Str *s) {
  u16 *to = more((size_t)s->len * 2), *e = to + s->len;
  Str **st = 0, *x = s; u32 n = 0, cap = 0;
  for (;;) {
    while (!x->s) { if (n == cap) st = grow(st, (cap = cap ? cap * 2 : 64) * sizeof *st); st[n++] = x->l; x = x->r; }
    e -= x->len; memcpy(e, x->s, x->len * 2);
    if (!n) break;
    x = st[--n];
  }
  free(st);
  s->s = to; s->l = s->r = 0;
}
static inline u16 *chars(Str *s) { if (!s->s) flatten(s); return s->s; }
static void fail(const char *kind, const char *msg) NORETURN;
static Str *cat(Str *a, Str *b) {
  if (!a->len) return b;
  if (!b->len) return a;
  u64 n = (u64)a->len + b->len;
  if (n > 0x1fffffff) fail("Error", "Out of memory");
  if (n <= 40) { Str *s = str_new((u32)n); memcpy(s->s, chars(a), a->len * 2); memcpy(s->s + a->len, chars(b), b->len * 2); return s; }
  Str *s = cell(K_STR, sizeof(Str)); s->len = (u32)n; s->l = a; s->r = b; return s;
}
static u32 hash16(const u16 *p, u32 n) { u32 h = 2166136261u; for (u32 i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h ^ h >> 15; }
static u32 index_of(const u16 *p, u32 n) { // "0", "17"처럼 적힌 것만. "01"은 칸 번호가 아니다
  if (!n || n > 10 || (p[0] == '0' && n > 1)) return ~0u;
  u64 v = 0;
  for (u32 i = 0; i < n; i++) { if (p[i] < '0' || p[i] > '9') return ~0u; v = v * 10 + p[i] - '0'; }
  return v < 0xffffffffu ? (u32)v : ~0u;
}
/// 같은 글자는 하나만 둔다. 속성 이름은 모두 이름표에 올려 주소만 견준다.
static Str *atom16(const u16 *p, u32 n, Str *own) {
  if (own && own->h.a) return own;
  u32 h = own && own->hash ? own->hash : hash16(p, n);
  if (g_atomn * 2 >= g_atomc) {
    u32 c = g_atomc ? g_atomc * 2 : 1024; Str **t = calloc(c, sizeof *t);
    for (u32 i = 0; i < g_atomc; i++) for (Str *s = g_atoms[i], *x; s; s = x) { x = s->next; s->next = t[s->hash & (c - 1)]; t[s->hash & (c - 1)] = s; }
    free(g_atoms); g_atoms = t; g_atomc = c;
  }
  for (Str *s = g_atoms[h & (g_atomc - 1)]; s; s = s->next) if (s->hash == h && s->len == n && !memcmp(s->s, p, n * 2)) return s;
  Str *s = own ? own : str16(p, n);
  s->h.a = 1; s->hash = h; s->idx = index_of(p, n);
  s->next = g_atoms[h & (g_atomc - 1)]; g_atoms[h & (g_atomc - 1)] = s; g_atomn++;
  return s;
}
static inline Str *atom(Str *s) { return s->h.a ? s : atom16(chars(s), s->len, s); }
static Str *A(const char *p) { u16 b[64]; u32 n = 0; while (p[n]) { b[n] = (u8)p[n]; n++; } return atom16(b, n, 0); }
static int str_eq(Str *a, Str *b) { return a == b || (a->len == b->len && !(a->h.a && b->h.a) && !memcmp(chars(a), chars(b), a->len * 2)); }
static int str_cmp(Str *a, Str *b) { u16 *p = chars(a), *q = chars(b); for (u32 i = 0; i < a->len && i < b->len; i++) if (p[i] != q[i]) return p[i] < q[i] ? -1 : 1; return a->len < b->len ? -1 : a->len > b->len; }
static int str_is(Str *s, const char *p) { u16 *q = chars(s); u32 i = 0; for (; i < s->len; i++) if (!p[i] || q[i] != (u8)p[i]) return 0; return !p[i]; }
/// 길어지는 글자를 모으는 그릇
typedef struct { u16 *s; u32 n, cap; } Buf;
static inline void put(Buf *b, u32 c) { if (b->n == b->cap) b->s = grow(b->s, (b->cap = b->cap ? b->cap * 2 : 64) * 2); b->s[b->n++] = c; }
static void puts8(Buf *b, const char *p) { while (*p) put(b, (u8)*p++); }
static void puts16(Buf *b, const u16 *p, u32 n) { if (b->n + n > b->cap) b->s = grow(b->s, (size_t)(b->cap = (b->n + n) * 2) * 2); memcpy(b->s + b->n, p, n * 2); b->n += n; }
static void putstr(Buf *b, Str *s) { puts16(b, chars(s), s->len); }
static Str *done(Buf *b) { Str *s = str16(b->s, b->n); free(b->s); b->s = 0; b->n = b->cap = 0; return s; }

// ---- 표시하고 쓸기 ----
static void **g_gray; static u32 g_grayn, g_grayc;
static inline void mark(void *p) {
  Head *h = p;
  if (!h || h->mark || h->kind == K_FREE) return;
  h->mark = 1;
  if (g_grayn == g_grayc) g_gray = realloc(g_gray, (g_grayc = g_grayc ? g_grayc * 2 : 4096) * sizeof *g_gray);
  g_gray[g_grayn++] = p;
}
static inline void mark_v(V v) { if (TAG(v) >= T_STR) mark(PTR(v)); }
static void re_free(struct Re *);
static void mark_roots(void);
static void trace(void *p) {
  Head *h = p;
  if (h->kind == K_STR) { Str *s = p; if (!s->s) { mark(s->l); mark(s->r); } }
  else if (h->kind == K_SCOPE) { Scope *s = p; mark(s->up); mark(s->o); mark(s->name); for (u32 i = 0; i < s->n; i++) mark_v(s->v[i]); }
  else {
    Obj *o = p;
    mark(o->proto);
    for (u32 i = 0; i < o->n; i++) if (!(o->p[i].fl & P_DEAD)) { mark(o->p[i].k); mark_v(o->p[i].v); mark(o->p[i].set); }
    if (o->el) for (u32 i = 0; i < o->len && i < o->ecap; i++) mark_v(o->el[i]);
    if (h->a == C_FUNCTION) { mark(o->u.f.sc); mark(o->u.f.to); for (u32 i = 0; i < o->u.f.n; i++) mark_v(o->u.f.args[i]); }
    else if (h->a == C_REGEXP) mark(o->u.re.src);
    else if (h->a == C_ARGS) mark(o->u.args.sc);
    else if (h->a == C_HOST) mark_v(o->u.host.v);
#ifdef VBA
    else if (h->a == C_BOX) return; // 여덟 바이트를 그대로 담고 있어 값으로 읽으면 안 된다
    else if (h->a > C_BOX) mark_v(o->u.host.v);
#endif
    else mark_v(o->u.v);
  }
}
static void host_drop(Obj *o);
static void drop(Head *h) {
  if (h->kind == K_STR) { Str *s = (Str *)h; if (s->s && s->s != s->in) free(s->s); }
  else if (h->kind == K_SCOPE) { Scope *s = (Scope *)h; if (s->v != s->in) free(s->v); }
  else { Obj *o = (Obj *)h; free(o->p); free(o->ix); free(o->el); if (h->a == C_FUNCTION) free(o->u.f.args); else if (h->a == C_REGEXP) re_free(o->u.re.re); else if (h->a == C_ARGS) free(o->u.args.map); else if (h->a == C_HOST) host_drop(o); else if (h->a == C_VARR) free(o->u.host.p); }
}
__attribute__((no_sanitize_address)) static NOINLINE void scan(char *from) {
  for (uintptr_t *p = (uintptr_t *)((uintptr_t)from & ~(uintptr_t)(sizeof p - 1)); (char *)p < g_base; p++) {
    uintptr_t a = sizeof a == 8 ? *p & 0xffffffffffffull : *p;
    Seg *s = seg_of(a);
    if (!s || a < (uintptr_t)s->first) continue;
    u32 i = (u32)(a - (uintptr_t)s->first) / s->size;
    if (i < s->count) mark(s->first + i * s->size);
  }
}
static NOINLINE void gc(void) {
  __builtin_unwind_init(); // 레지스터에만 있는 값도 스택에 내려놓는다
  char here; scan(&here);
  mark_roots();
  while (g_grayn) trace(g_gray[--g_grayn]);
  for (u32 i = 0; i < g_atomc; i++) for (Str **p = &g_atoms[i]; *p;) { Str *s = *p; if (s->h.mark || s->h.b) { s->h.mark = 1; p = &s->next; } else { *p = s->next; g_atomn--; } }
  memset(g_free, 0, sizeof g_free);
  size_t live = 0;
  for (Seg *s = g_segs; s; s = s->next) for (u32 i = s->count; i--;) {
    Head *h = (Head *)(s->first + i * s->size);
    if (h->mark) { h->mark = 0; live += s->size; if (h->kind == K_STR && ((Str *)h)->s != ((Str *)h)->in) live += ((Str *)h)->len * 2; if (h->kind == K_OBJ) live += ((Obj *)h)->cap * sizeof(Prop) + ((Obj *)h)->ecap * 8; continue; }
    if (h->kind != K_FREE) { drop(h); h->kind = K_FREE; }
    Free *f = (Free *)h; f->next = g_free[s->size / 16]; g_free[s->size / 16] = f;
  }
  g_since = 0; g_live = live; g_limit = live > GC_ROOM ? live : GC_ROOM;
}
