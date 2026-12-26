// UUID를 만들고 글자로 바꾸는 함수들. 많은 프로그램이 겹치지 않는 이름이 필요할 때 부른다.
// 다른 컴퓨터와 이야기하는 부분(RPC)은 만들지 않았다. 부르면 "안 된다"고 답하고 기록이 남는다(본체의 known.rs).
#include "guikern.h"
#include "gui.h"
// from rpcrt4.dll
u32 K UuidCreate(u8 *); // 본체가 맡는다. 난수의 출처를 기록해야 열쇠를 따라갈 수 있다
// from kernel32.dll
void K GetSystemTimeAsFileTime(u64 *);

#define BAD_STRING 1705   // RPC_S_INVALID_STRING_UUID
#define NO_MEMORY 14      // RPC_S_OUT_OF_MEMORY
#define ONLY_HERE 1824    // RPC_S_UUID_LOCAL_ONLY
#define BAD_BINDING 1700  // RPC_S_INVALID_STRING_BINDING

typedef struct { u32 a; u16 b, c; u8 d[8]; } Uuid;
static const Uuid nil;

int __stdcall DllMain(void *h, u32 why, void *r) { return 1; }

// ---- 만들기와 견주기 ----

u32 API UuidCreateNil(Uuid *u) { *u = nil; return 0; }
/** 시각과 랜카드 주소로 만드는 옛 방식. 랜카드 주소 대신 난수를 쓰므로 "이 컴퓨터 안에서만 겹치지 않는다"고 답한다 */
u32 API UuidCreateSequential(Uuid *u) {
  static u64 last;
  u64 t;
  GetSystemTimeAsFileTime(&t);
  t += 0x01B21DD213814000ull; // 1601년이 아니라 1582년부터 센다
  if (t <= last) t = last + 1;
  last = t;
  u32 r = UuidCreate((u8 *)u);
  if (r) return r;
  u->a = (u32)t;
  u->b = (u16)(t >> 32);
  u->c = (u16)(t >> 48) & 0xfff | 0x1000;
  u->d[2] |= 1; // 진짜 랜카드 주소가 아니라는 표시
  return ONLY_HERE;
}
int API UuidCompare(const Uuid *a, const Uuid *b, u32 *status) {
  *status = 0;
  if (!a) a = &nil;
  if (!b) b = &nil;
  if (a->a != b->a) return a->a < b->a ? -1 : 1;
  if (a->b != b->b) return a->b < b->b ? -1 : 1;
  if (a->c != b->c) return a->c < b->c ? -1 : 1;
  for (int i = 0; i < 8; i++) if (a->d[i] != b->d[i]) return a->d[i] < b->d[i] ? -1 : 1;
  return 0;
}
int API UuidEqual(const Uuid *a, const Uuid *b, u32 *status) { return !UuidCompare(a, b, status); }
int API UuidIsNil(const Uuid *a, u32 *status) { return !UuidCompare(a, NULL, status); }
u16 API UuidHash(const Uuid *a, u32 *status) {
  const u8 *p = (const u8 *)(a ? a : &nil);
  short x = 0, y = 0;
  *status = 0;
  for (int i = 0; i < 16; i++) { x += p[i]; y += x; }
  int lo = -y % 255, hi = (y - x) % 255;
  if (lo < 0) lo += 255;
  if (hi < 0) hi += 255;
  return hi * 256 + lo;
}

// ---- 글자로, 글자에서 ----

static void spell(const Uuid *u, wch *out) {
  static const char hex[] = "0123456789abcdef";
  u8 v[16] = {u->a >> 24, u->a >> 16, u->a >> 8, u->a, u->b >> 8, u->b, u->c >> 8, u->c};
  memcpy(v + 8, u->d, 8);
  for (int i = 0; i < 16; i++) {
    if (i == 4 || i == 6 || i == 8 || i == 10) *out++ = '-';
    *out++ = hex[v[i] >> 4];
    *out++ = hex[v[i] & 15];
  }
  *out = 0;
}
u32 API UuidToStringW(const Uuid *u, wch **out) {
  if (!(*out = HeapAlloc(NULL, 0, 74))) return NO_MEMORY;
  spell(u ? u : &nil, *out);
  return 0;
}
u32 API UuidToStringA(const Uuid *u, char **out) {
  wch t[37];
  if (!(*out = HeapAlloc(NULL, 0, 37))) return NO_MEMORY;
  spell(u ? u : &nil, t);
  for (int i = 0; i < 37; i++) (*out)[i] = t[i];
  return 0;
}
static int digit(wch c) { return c >= '0' && c <= '9' ? c - '0' : low(c) >= 'a' && low(c) <= 'f' ? low(c) - 'a' + 10 : -1; }
u32 API UuidFromStringW(const wch *s, Uuid *u) {
  if (!s) return UuidCreateNil(u);
  u8 v[16];
  for (int i = 0; i < 16; i++) {
    if ((i == 4 || i == 6 || i == 8 || i == 10) && *s++ != '-') return BAD_STRING;
    int a = digit(s[0]), b = a < 0 ? -1 : digit(s[1]);
    if (b < 0) return BAD_STRING;
    v[i] = a << 4 | b;
    s += 2;
  }
  if (*s) return BAD_STRING;
  u->a = v[0] << 24 | v[1] << 16 | v[2] << 8 | v[3];
  u->b = v[4] << 8 | v[5];
  u->c = v[6] << 8 | v[7];
  memcpy(u->d, v + 8, 8);
  return 0;
}
u32 API UuidFromStringA(const char *s, Uuid *u) {
  if (!s) return UuidCreateNil(u);
  wch *w = wide(s);
  u32 r = UuidFromStringW(w, u);
  release(w);
  return r;
}
u32 API RpcStringFreeW(wch **s) { if (*s) HeapFree(NULL, 0, *s); *s = NULL; return 0; }
u32 API RpcStringFreeA(char **s) { return RpcStringFreeW((wch **)s); }

// ---- 상대를 가리키는 글자. "물건@방식:컴퓨터[자리]" ----

u32 API RpcStringBindingComposeW(const wch *obj, const wch *seq, const wch *net, const wch *end, const wch *opt, wch **out) {
  if (!out) return 0;
  const wch *part[] = {obj, L"@", seq, L":", net, L"[", end, L",", opt, L"]"};
  int inside = end && *end || opt && *opt;
  if (!obj || !*obj) part[0] = part[1] = NULL;
  if (!inside) part[5] = part[9] = NULL;
  if (!opt || !*opt) part[7] = NULL;
  u32 n = 1;
  for (int i = 0; i < 10; i++) if (part[i]) n += lenw(part[i]);
  wch *p = *out = HeapAlloc(NULL, 0, 2 * n);
  if (!p) return NO_MEMORY;
  for (int i = 0; i < 10; i++) for (const wch *s = part[i]; s && *s;) *p++ = *s++;
  *p = 0;
  return 0;
}
static wch *cut(const wch *a, const wch *b) {
  wch *p = HeapAlloc(NULL, 0, 2 * (b - a) + 2);
  memcpy(p, a, 2 * (b - a));
  p[b - a] = 0;
  return p;
}
static const wch *seek(const wch *s, wch c) { while (*s && *s != c) s++; return s; }
u32 API RpcStringBindingParseW(const wch *s, wch **obj, wch **seq, wch **net, wch **end, wch **opt) {
  wch **out[] = {obj, seq, net, end, opt};
  for (int i = 0; i < 5; i++) if (out[i]) *out[i] = NULL;
  const wch *at = seek(s, '@'), *a = s, *b = s;
  if (*at) { a = s; b = at; s = at + 1; Uuid u; wch *t = cut(a, b); u32 r = UuidFromStringW(t, &u); release(t); if (r) return r; }
  const wch *colon = seek(s, ':');
  if (!*colon) return BAD_BINDING;
  const wch *open = seek(colon, '['), *close = open, *comma = open;
  if (*open) {
    close = seek(open, ']');
    if (!*close || close[1]) return BAD_BINDING;
    comma = seek(open, ',');
    if (!*comma) comma = close;
  }
  if (obj && a < b) *obj = cut(a, b);
  if (seq) *seq = cut(s, colon);
  if (net) *net = cut(colon + 1, open);
  if (end && *open) *end = cut(open + 1, comma);
  if (opt && comma < close) *opt = cut(comma + 1, close);
  return 0;
}
u32 API RpcStringBindingComposeA(const char *obj, const char *seq, const char *net, const char *end, const char *opt, char **out) {
  const char *in[] = {obj, seq, net, end, opt};
  wch *w[5], *r = NULL;
  for (int i = 0; i < 5; i++) w[i] = in[i] ? wide(in[i]) : NULL;
  u32 e = RpcStringBindingComposeW(w[0], w[1], w[2], w[3], w[4], out ? &r : NULL);
  if (r) { *out = narrow(r); release(r); }
  for (int i = 0; i < 5; i++) if (w[i]) release(w[i]);
  return e;
}
u32 API RpcStringBindingParseA(const char *s, char **obj, char **seq, char **net, char **end, char **opt) {
  char **out[] = {obj, seq, net, end, opt};
  wch *w = wide(s), *v[5];
  u32 e = RpcStringBindingParseW(w, &v[0], &v[1], &v[2], &v[3], &v[4]);
  release(w);
  for (int i = 0; i < 5; i++) { if (out[i]) *out[i] = v[i] ? narrow(v[i]) : NULL; if (v[i]) release(v[i]); }
  return e;
}
