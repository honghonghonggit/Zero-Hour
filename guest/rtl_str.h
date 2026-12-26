// 길이로 끝나는 글자(UNICODE_STRING, ANSI_STRING) 다루기, 숫자와 주소를 글자로 바꾸기
#pragma once
static wch down(wch c) { return c >= 'A' && c <= 'Z' || c >= 0xc0 && c <= 0xde && c != 0xd7 ? c + 32 : c; }
static u8 up1(u8 c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
enum { OVERFLOW = 0x80000005, NO_MEMORY = 0xC0000017 };

u32 API RtlInitUnicodeStringEx(Str *d, const wch *s) { if (s && lenw(s) > 32766) return 0xC0000106; RtlInitUnicodeString(d, s); return 0; }
void API RtlInitString(Str *d, const char *s) { RtlInitAnsiString(d, s); }
u32 API RtlInitAnsiStringEx(Str *d, const char *s) { if (s && lena(s) > 65534) return 0xC0000106; RtlInitAnsiString(d, s); return 0; }
void API RtlFreeOemString(Str *d) { RtlFreeUnicodeString(d); }
void API RtlEraseUnicodeString(Str *d) { if (d->p) memset(d->p, 0, d->cap); d->len = 0; }
void API RtlCopyUnicodeString(Str *d, const Str *s) { u32 n = s ? s->len : 0; if (n > d->cap) n = d->cap; if (n) memcpy(d->p, s->p, n); d->len = n; if (n + 2 <= d->cap) ((wch *)d->p)[n / 2] = 0; }
void API RtlCopyString(Str *d, const Str *s) { u32 n = s ? s->len : 0; if (n > d->cap) n = d->cap; if (n) memcpy(d->p, s->p, n); d->len = n; }
int API RtlCreateUnicodeString(Str *d, const wch *s) { u32 n = 2 * lenw(s) + 2; if (!(d->p = HeapAlloc(NULL, 0, n))) return 0; memcpy(d->p, s, n); d->len = n - 2; d->cap = n; return 1; }
int API RtlCreateUnicodeStringFromAsciiz(Str *d, const char *s) { Str a; RtlInitAnsiString(&a, s); return !RtlAnsiStringToUnicodeString(d, &a, 1); }
u32 API RtlDuplicateUnicodeString(u32 how, const Str *s, Str *d) {
  if (!s || !d || s->len > s->cap || how > 3 || how == 2) return BAD_PARAM;
  if (!s->len && !(how & 2)) { d->len = d->cap = 0; d->p = NULL; return 0; }
  u32 n = s->len + (how & 1 ? 2 : 0);
  if (!(d->p = HeapAlloc(NULL, 8, n + 2))) return NO_MEMORY;
  memcpy(d->p, s->p, s->len); d->len = s->len; d->cap = n;
  return 0;
}
static u32 tail(Str *d, const void *s, u32 n, u32 end) {
  if (d->len + n > d->cap) return TOO_SMALL;
  memmove((u8 *)d->p + d->len, s, n); d->len += n;
  if (end && d->len + end <= d->cap) memset((u8 *)d->p + d->len, 0, end);
  return 0;
}
u32 API RtlAppendUnicodeToString(Str *d, const wch *s) { return s ? tail(d, s, 2 * lenw(s), 2) : 0; }
u32 API RtlAppendUnicodeStringToString(Str *d, const Str *s) { return s->len ? tail(d, s->p, s->len, 2) : 0; }
u32 API RtlAppendStringToString(Str *d, const Str *s) { return s->len ? tail(d, s->p, s->len, 0) : 0; }
u32 API RtlAppendAsciizToString(Str *d, const char *s) { return s ? tail(d, s, lena(s), 0) : 0; }
int API RtlEqualString(const Str *a, const Str *b, u8 loose) { const u8 *p = a->p, *q = b->p; if (a->len != b->len) return 0; for (u32 i = 0; i < a->len; i++) if (p[i] != q[i] && !(loose && up1(p[i]) == up1(q[i]))) return 0; return 1; }
int API RtlCompareString(const Str *a, const Str *b, u8 loose) { const u8 *p = a->p, *q = b->p; for (u32 i = 0; i < a->len && i < b->len; i++) { int d = loose ? up1(p[i]) - up1(q[i]) : p[i] - q[i]; if (d) return d; } return a->len - b->len; }
int API RtlPrefixString(const Str *a, const Str *b, u8 loose) { Str c = *b; if (a->len > b->len) return 0; c.len = a->len; return RtlEqualString(a, &c, loose); }
int API RtlCompareUnicodeStrings(const wch *a, u32 n, const wch *b, u32 m, u8 loose) { for (u32 i = 0; i < n && i < m; i++) { int d = loose ? up(a[i]) - up(b[i]) : a[i] - b[i]; if (d) return d; } return n - m; }
wch API RtlDowncaseUnicodeChar(wch c) { return down(c); }
char API RtlUpperChar(char c) { return up1(c); }
void API RtlUpperString(Str *d, const Str *s) { u32 n = s->len < d->cap ? s->len : d->cap; for (u32 i = 0; i < n; i++) ((u8 *)d->p)[i] = up1(((u8 *)s->p)[i]); d->len = n; }
static u32 turn(Str *d, const Str *s, u8 make, wch (*f)(wch)) {
  if (make) { d->cap = s->len; if (!(d->p = HeapAlloc(NULL, 0, s->len + 2))) return NO_MEMORY; } else if (d->cap < s->len) return OVERFLOW;
  for (u32 i = 0; i < s->len / 2; i++) ((wch *)d->p)[i] = f(((wch *)s->p)[i]);
  d->len = s->len;
  return 0;
}
u32 API RtlUpcaseUnicodeString(Str *d, const Str *s, u8 make) { return turn(d, s, make, up); }
u32 API RtlDowncaseUnicodeString(Str *d, const Str *s, u8 make) { return turn(d, s, make, down); }
u32 API RtlOemStringToUnicodeString(Str *d, const Str *s, u8 make) { return RtlAnsiStringToUnicodeString(d, s, make); }
u32 API RtlUnicodeStringToOemString(Str *d, const Str *s, u8 make) { return RtlUnicodeStringToAnsiString(d, s, make); }
u32 API RtlUpcaseUnicodeStringToAnsiString(Str *d, const Str *s, u8 make) { u32 e = RtlUnicodeStringToAnsiString(d, s, make); if (!e) RtlUpperString(d, d); return e; }
u32 API RtlUpcaseUnicodeStringToOemString(Str *d, const Str *s, u8 make) { return RtlUpcaseUnicodeStringToAnsiString(d, s, make); }
u32 API RtlUnicodeStringToAnsiSize(const Str *s) { return s->len / 2 + 1; }
u32 API RtlUnicodeStringToOemSize(const Str *s) { return s->len / 2 + 1; }
u32 API RtlAnsiStringToUnicodeSize(const Str *s) { return 2 * s->len + 2; }
u32 API RtlOemStringToUnicodeSize(const Str *s) { return 2 * s->len + 2; }
u32 API RtlUpcaseUnicodeToMultiByteN(u8 *d, u32 cap, u32 *got, const wch *s, u32 n) { u32 g; RtlUnicodeToMultiByteN(d, cap, &g, s, n); for (u32 i = 0; i < g; i++) d[i] = up1(d[i]); if (got) *got = g; return 0; }
u32 API RtlUnicodeToOemN(u8 *d, u32 cap, u32 *got, const wch *s, u32 n) { return RtlUnicodeToMultiByteN(d, cap, got, s, n); }
u32 API RtlOemToUnicodeN(wch *d, u32 cap, u32 *got, const u8 *s, u32 n) { return RtlMultiByteToUnicodeN(d, cap, got, s, n); }
wch API RtlAnsiCharToUnicodeChar(u8 **s) { return *(*s)++; }
u32 API RtlHashUnicodeString(const Str *s, u8 loose, u32 how, u32 *o) { if (!s || !o) return BAD_PARAM; if (how > 1) return BAD_PARAM; *o = 0; for (u32 i = 0; i < s->len / 2; i++) *o = *o * 65599 + (loose ? up(((wch *)s->p)[i]) : ((wch *)s->p)[i]); return 0; }
u32 API RtlFindCharInUnicodeString(u32 how, const Str *s, const Str *set, u16 *at) {
  const wch *p = s->p, *q = set->p; int n = s->len / 2, m = set->len / 2, back = how & 1, want = !(how & 2);
  *at = 0;
  for (int k = 0; k < n; k++) { int i = back ? n - 1 - k : k, in = 0; for (int j = 0; j < m; j++) if (p[i] == q[j] || how & 4 && up(p[i]) == up(q[j])) in = 1; if (in == want) { *at = 2 * i + (back ? 0 : 2); return 0; } }
  return 0xC0000225;
}

// ---- UTF-8 ----

u32 API RtlUnicodeToUTF8N(u8 *d, u32 cap, u32 *got, const wch *s, u32 n) {
  u32 w = 0, e = 0; n /= 2;
  for (u32 i = 0; i < n; i++) {
    u32 c = s[i], k; u8 b[4];
    if (c >= 0xd800 && c < 0xe000) { if (c < 0xdc00 && i + 1 < n && s[i + 1] >> 10 == 0x37) c = 0x10000 + (c - 0xd800 << 10) + s[++i] - 0xdc00; else c = 0xfffd, e = 0x107; }
    k = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    if (k == 1) b[0] = c; else { for (u32 j = k; --j; c >>= 6) b[j] = c & 63 | 128; b[0] = c | (0xf00 >> k & 0xff); }
    if (d) { if (w + k > cap) { if (got) *got = w; return TOO_SMALL; } memcpy(d + w, b, k); }
    w += k;
  }
  if (got) *got = w;
  return e;
}
u32 API RtlUTF8ToUnicodeN(wch *d, u32 cap, u32 *got, const u8 *s, u32 n) {
  u32 w = 0, e = 0;
  for (u32 i = 0; i < n;) {
    u32 c = s[i++], k = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 : c >> 4 == 14 ? 2 : c >= 0xf0 && c < 0xf5 ? 3 : 9, j = 0;
    if (k == 9) c = 0xfffd, e = 0x107;
    else if (k) {
      u32 v = c & (0x3f >> k);
      for (; j < k && i + j < n && s[i + j] >> 6 == 2; j++) { u8 t = s[i + j]; if (!j && (c == 0xe0 && t < 0xa0 || c == 0xed && t > 0x9f || c == 0xf0 && t < 0x90 || c == 0xf4 && t > 0x8f)) break; v = v << 6 | t & 63; }
      i += j; if (j < k) c = 0xfffd, e = 0x107; else c = v;
    }
    u32 z = c > 0xffff ? 2 : 1;
    if (d) { if (2 * (w + z) > cap) { if (got) *got = 2 * w; return TOO_SMALL; } if (z == 2) { d[w] = 0xd800 + (c - 0x10000 >> 10); d[w + 1] = 0xdc00 + (c & 1023); } else d[w] = c; }
    w += z;
  }
  if (got) *got = 2 * w;
  return e;
}

// ---- 숫자 ----

static u32 digits(u64 v, u32 base, char *b) { u32 n = 0; char t[66]; do t[n++] = "0123456789ABCDEF"[v % base]; while (v /= base); for (u32 i = 0; i < n; i++) b[i] = t[n - 1 - i]; b[n] = 0; return n; }
static int base_ok(u32 *b) { if (!*b) *b = 10; return *b == 2 || *b == 8 || *b == 10 || *b == 16; }
u32 API RtlIntegerToChar(u32 v, u32 base, u32 cap, char *o) { char b[70]; if (!base_ok(&base)) return BAD_PARAM; u32 n = digits(v, base, b); if (n > cap) return OVERFLOW; if (!o) return 0xC0000005; memcpy(o, b, n + (n < cap)); return 0; }
u32 API RtlLargeIntegerToChar(const u64 *v, u32 base, u32 cap, char *o) { char b[70]; if (!base_ok(&base)) return BAD_PARAM; u32 n = digits(*v, base, b); if (n > cap) return OVERFLOW; if (!o) return 0xC0000005; memcpy(o, b, n + (n < cap)); return 0; }
static u32 num_str(u64 v, u32 base, Str *o) { char b[70]; if (!base_ok(&base)) return BAD_PARAM; u32 n = digits(v, base, b); o->len = 2 * n; if (2 * n + 2 > o->cap) return OVERFLOW; for (u32 i = 0; i <= n; i++) ((wch *)o->p)[i] = b[i]; return 0; }
u32 API RtlIntegerToUnicodeString(u32 v, u32 base, Str *o) { return num_str(v, base, o); }
u32 API RtlInt64ToUnicodeString(u64 v, u32 base, Str *o) { return num_str(v, base, o); }
static u32 number(const void *p, u32 wide, u32 n, u32 base, u32 *o) { // 앞의 빈칸, 부호, 0x 0o 0b 머리를 알아본다
  u32 i = 0, v = 0, minus = 0;
#define AT(i) ((i) < n ? wide ? ((const wch *)p)[i] : ((const u8 *)p)[i] : 0)
  while (AT(i) && AT(i) <= ' ') i++;
  if (AT(i) == '+' || AT(i) == '-') minus = AT(i) == '-', i++;
  if (!base) { base = 10; if (AT(i) == '0') { u32 c = AT(i + 1); if (c == 'x') base = 16; else if (c == 'o') base = 8; else if (c == 'b') base = 2; if (base != 10) i += 2; } }
  else if (base != 2 && base != 8 && base != 10 && base != 16) return BAD_PARAM;
  if (!o) return 0xC0000005;
  for (;; i++) { u32 c = AT(i), d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 99; if (d >= base) break; v = v * base + d; }
#undef AT
  *o = minus ? -v : v;
  return 0;
}
u32 API RtlCharToInteger(const char *s, u32 base, u32 *o) { return number(s, 0, lena(s), base, o); }
u32 API RtlUnicodeStringToInteger(const Str *s, u32 base, u32 *o) { return number(s->p, 1, s->len / 2, base, o); }

// ---- 고유 번호와 보안 번호를 글자로 ----

u32 API RtlStringFromGUID(const u8 *g, Str *o) {
  static const u8 ORDER[] = {3, 2, 1, 0, 255, 5, 4, 255, 7, 6, 255, 8, 9, 255, 10, 11, 12, 13, 14, 15};
  if (!(o->p = HeapAlloc(NULL, 0, 78))) return NO_MEMORY;
  wch *w = o->p; o->len = 76; o->cap = 78; *w++ = '{';
  for (u32 i = 0; i < countof(ORDER); i++) if (ORDER[i] == 255) *w++ = '-'; else { *w++ = "0123456789ABCDEF"[g[ORDER[i]] >> 4]; *w++ = "0123456789ABCDEF"[g[ORDER[i]] & 15]; }
  *w++ = '}'; *w = 0;
  return 0;
}
u32 API RtlGUIDFromString(const Str *s, u8 *g) {
  static const u8 ORDER[] = {3, 2, 1, 0, 255, 5, 4, 255, 7, 6, 255, 8, 9, 255, 10, 11, 12, 13, 14, 15};
  const wch *p = s->p; if (s->len < 76 || *p++ != '{') return BAD_PARAM;
  for (u32 i = 0; i < countof(ORDER); i++) {
    if (ORDER[i] == 255) { if (*p++ != '-') return BAD_PARAM; continue; }
    u32 v = 0; for (int k = 0; k < 2; k++, p++) { u32 c = *p | 32, d = *p >= '0' && *p <= '9' ? *p - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99; if (d > 15) return BAD_PARAM; v = v << 4 | d; }
    g[ORDER[i]] = v;
  }
  return *p == '}' ? 0 : BAD_PARAM;
}
u32 API RtlConvertSidToUnicodeString(Str *o, const u8 *s, u8 make) {
  char b[200] = "S-1-", *w = b + 4; u32 hi = s[2] << 8 | s[3], lo = s[4] << 24 | s[5] << 16 | s[6] << 8 | s[7];
  if (!RtlValidSid(s)) return 0xC0000078;
  if (hi) { *w++ = '0'; *w++ = 'x'; w += digits((u64)hi << 32 | lo, 16, w); } else w += digits(lo, 10, w);
  for (u32 i = 0; i < s[1]; i++) { *w++ = '-'; w += digits(((u32 *)(s + 8))[i], 10, w); }
  u32 n = w - b;
  if (make) { if (!(o->p = HeapAlloc(NULL, 0, 2 * n + 2))) return NO_MEMORY; o->cap = 2 * n + 2; } else if (o->cap < 2 * n) return OVERFLOW;
  o->len = 2 * n;
  for (u32 i = 0; i <= n; i++) if (2 * i < o->cap) ((wch *)o->p)[i] = b[i];
  return 0;
}

// ---- 인터넷 주소와 글자 ----

static u32 swap16(u32 v) { return (v & 255) << 8 | v >> 8 & 255; }
static u32 dots(const u8 *a, char *o) { char *w = o; for (int i = 0; i < 4; i++) { if (i) *w++ = '.'; w += digits(a[i], 10, w); } return w - o; }
static u32 colons(const u16 *a, char *o) { // 가장 긴 0의 줄을 ::로 줄인다
  int at = -1, len = 1; char *w = o; int four = !a[0] && !a[1] && !a[2] && !a[3] && (!a[4] && (!a[5] && a[6] || a[5] == 0xffff) || a[4] == 0xffff && !a[5]), n = four ? 6 : 8;
  if (!four && (a[4] & 0xfffd) == 0 && a[5] == 0xfe5e) four = 1, n = 6; // ISATAP
  for (int i = 0; i < n; i++) { int k = 0; while (i + k < n && !a[i + k]) k++; if (k > len) at = i, len = k; }
  for (int i = 0; i < n; i++) {
    if (i == at) { *w++ = ':'; if (!i || 1) *w++ = ':'; i += len - 1; continue; }
    if (i && w[-1] != ':') *w++ = ':';
    u32 k = digits(swap16(a[i]), 16, w); for (; k--; w++) *w = *w >= 'A' ? *w + 32 : *w;
  }
  if (four) { if (w[-1] != ':') *w++ = ':'; w += dots((u8 *)(a + 6), w); }
  *w = 0;
  return w - o;
}
char *API RtlIpv4AddressToStringA(const u8 *a, char *o) { return o + dots(a, o); }
wch *API RtlIpv4AddressToStringW(const u8 *a, wch *o) { char b[20]; u32 n = dots(a, b); for (u32 i = 0; i <= n; i++) o[i] = b[i]; return o + n; }
char *API RtlIpv6AddressToStringA(const u16 *a, char *o) { return o + colons(a, o); }
wch *API RtlIpv6AddressToStringW(const u16 *a, wch *o) { char b[60]; u32 n = colons(a, b); for (u32 i = 0; i <= n; i++) o[i] = b[i]; return o + n; }
static u32 with_port(const void *a, int six, u32 scope, u32 port, char *b) {
  u32 n = 0; if (six && port) b[n++] = '[';
  n += six ? colons(a, b + n) : dots(a, b + n);
  if (scope) { b[n++] = '%'; n += digits(scope, 10, b + n); }
  if (port) { if (six) b[n++] = ']'; b[n++] = ':'; n += digits(swap16(port), 10, b + n); }
  b[n] = 0;
  return n + 1;
}
#define EX(name, ch, args, call) u32 API name(args, ch *o, u32 *cap) { char b[90]; u32 n = call; if (!a || !cap || !o && *cap) return BAD_PARAM; if (*cap < n) { *cap = n; return BAD_PARAM; } *cap = n; for (u32 i = 0; i < n; i++) o[i] = b[i]; return 0; }
#define FOUR const void *a, u32 port
#define SIX const void *a, u32 scope, u32 port
EX(RtlIpv4AddressToStringExA, char, FOUR, with_port(a, 0, 0, port & 0xffff, b))
EX(RtlIpv4AddressToStringExW, wch, FOUR, with_port(a, 0, 0, port & 0xffff, b))
EX(RtlIpv6AddressToStringExA, char, SIX, with_port(a, 1, scope, port & 0xffff, b))
EX(RtlIpv6AddressToStringExW, wch, SIX, with_port(a, 1, scope, port & 0xffff, b))
// 점으로 나눈 수 1~4개. 느슨하면 8진수(0..)와 16진수(0x..)도 받는다
static u32 undots(const char *s, int strict, const char **end, u8 *o) {
  u32 v[4], n = 0; *end = s;
  for (;;) {
    u32 base = 10; u64 t = 0; const char *at;
    if (!strict && *s == '0') { if ((s[1] | 32) == 'x') base = 16, s += 2; else if (s[1] >= '0' && s[1] <= '9') base = 8, s++; } else if (strict && *s == '0' && s[1] >= '0' && s[1] <= '9') { *end = s; return BAD_PARAM; }
    for (at = s;; s++) { u32 c = *s | 32, d = *s >= '0' && *s <= '9' ? *s - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99; if (d >= base) break; t = t * base + d; if (t >> 32) { *end = s; return BAD_PARAM; } }
    if (s == at) { *end = s; return BAD_PARAM; }
    v[n++] = t; *end = s;
    if (*s == '.' && n == 4) return BAD_PARAM;
    if (*s != '.') break;
    s++;
  }
  if (strict && n != 4) return BAD_PARAM;
  u32 r = 0; for (u32 i = 0; i + 1 < n; i++) { if (v[i] > 255) return BAD_PARAM; r |= v[i] << 24 - 8 * i; }
  if (n > 1 && v[n - 1] >> 8 * (5 - n)) return BAD_PARAM;
  r |= v[n - 1];
  for (int i = 0; i < 4; i++) o[i] = r >> 24 - 8 * i;
  return 0;
}
static u32 uncolons(const char *s, const char **end, u8 *o) {
  u8 b[16] = {0}; int n = 0, gap = -1;
  if (*s == ':') { if (s[1] != ':') { *end = s; return BAD_PARAM; } s += 2; gap = 0; }
  while (n < 8) {
    u32 v = 0, k = 0; const char *at = s;
    for (; k < 4; k++, s++) { u32 c = *s | 32, d = *s >= '0' && *s <= '9' ? *s - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99; if (d > 15) break; v = v << 4 | d; }
    if (*s == '.' && n <= 6 && k) { u8 four[4]; if (undots(at, 1, end, four)) return BAD_PARAM; memcpy(b + 2 * n, four, 4); n += 2; s = *end; break; }
    if (!k) break;
    b[2 * n] = v >> 8; b[2 * n + 1] = v; n++;
    if (*s != ':') break;
    if (s[1] == ':') { if (gap >= 0) break; gap = n; s += 2; } else if (n < 8 && s[1]) s++; else break;
  }
  *end = s;
  if (n < 8 && gap < 0 || n == 8 && gap >= 0) return BAD_PARAM;
  if (gap >= 0) { u32 k = 2 * (n - gap); memmove(b + 16 - k, b + 2 * gap, k); memset(b + 2 * gap, 0, 16 - k - 2 * gap); }
  memcpy(o, b, 16);
  return 0;
}
static char *thin(const wch *s, char *b, u32 cap) { u32 i = 0; for (; s[i] && i < cap - 1; i++) b[i] = s[i] < 128 ? s[i] : '?'; b[i] = 0; return b; }
u32 API RtlIpv4StringToAddressA(const char *s, u8 strict, const char **end, u8 *o) { return undots(s, strict, end, o); }
u32 API RtlIpv4StringToAddressW(const wch *s, u8 strict, const wch **end, u8 *o) { char b[80]; const char *e; u32 r = undots(thin(s, b, 80), strict, &e, o); *end = s + (e - b); return r; }
u32 API RtlIpv6StringToAddressA(const char *s, const char **end, u8 *o) { return uncolons(s, end, o); }
u32 API RtlIpv6StringToAddressW(const wch *s, const wch **end, u8 *o) { char b[80]; const char *e; u32 r = uncolons(thin(s, b, 80), &e, o); *end = s + (e - b); return r; }
static u32 port_of(const char *s, u16 *port) { u32 v = 0, n = 0, base = 10; if (*s == '0' && (s[1] | 32) == 'x') base = 16, s += 2; for (; *s; s++, n++) { u32 c = *s | 32, d = *s >= '0' && *s <= '9' ? *s - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 99; if (d >= base) return BAD_PARAM; v = v * base + d; if (v > 65535) return BAD_PARAM; } *port = swap16(v); return n ? 0 : BAD_PARAM; }
u32 API RtlIpv4StringToAddressExA(const char *s, u8 strict, u8 *o, u16 *port) { const char *e; if (!s || !o || !port || undots(s, strict, &e, o)) return BAD_PARAM; *port = 0; return *e == ':' ? port_of(e + 1, port) : *e ? BAD_PARAM : 0; }
u32 API RtlIpv4StringToAddressExW(const wch *s, u8 strict, u8 *o, u16 *port) { char b[80]; return s ? RtlIpv4StringToAddressExA(thin(s, b, 80), strict, o, port) : BAD_PARAM; }
u32 API RtlIpv6StringToAddressExA(const char *s, u8 *o, u32 *scope, u16 *port) {
  const char *e; int in = s && *s == '['; if (!s || !o || !scope || !port || uncolons(s + in, &e, o)) return BAD_PARAM;
  *scope = 0; *port = 0;
  if (*e == '%') for (e++; *e >= '0' && *e <= '9'; e++) *scope = *scope * 10 + *e - '0';
  if (in) { if (*e++ != ']') return BAD_PARAM; if (*e == ':') return port_of(e + 1, port); }
  return *e ? BAD_PARAM : 0;
}
u32 API RtlIpv6StringToAddressExW(const wch *s, u8 *o, u32 *scope, u16 *port) { char b[80]; return s ? RtlIpv6StringToAddressExA(thin(s, b, 80), o, scope, port) : BAD_PARAM; }
