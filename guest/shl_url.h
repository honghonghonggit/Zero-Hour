// 인터넷 주소 다루기(Url*). 주소를 이름, 서버, 길, 물음, 자리로 나눠서 합치고 다듬는다.
#pragma once
static const struct { const wch *name; int id; } SCHEMES[] = {{L"ftp", 1}, {L"http", 2}, {L"gopher", 3}, {L"mailto", 4}, {L"news", 5}, {L"nntp", 6}, {L"telnet", 7}, {L"wais", 8}, {L"file", 9}, {L"mk", 10}, {L"https", 11}, {L"shell", 12}, {L"snews", 13}, {L"local", 14}, {L"javascript", 15}, {L"vbscript", 16}, {L"about", 17}, {L"res", 18}};
static int letter(wch c) { return low(c) >= 'a' && low(c) <= 'z'; }
static int scheme_len(const wch *u) { int n = 0; while (letter(u[n]) || n && (dig(u[n]) || u[n] == '+' || u[n] == '-' || u[n] == '.')) n++; return n > 1 && u[n] == ':' ? n : 0; }
static int scheme_id(const wch *u, int n) { for (int i = 0; i < (int)countof(SCHEMES); i++) if (n == (int)lenw(SCHEMES[i].name) && !cmpn(u, SCHEMES[i].name, n, 1)) return SCHEMES[i].id; return 0; }
static int opaque(int id) { return id == 4 || id == 5 || id == 12 || id == 15 || id == 16 || id == 17; } // 길이 없는 주소
typedef struct { u32 size; const void *head; u32 nhead; const void *rest; u32 nrest, id; } Cut; // PARSEDURL
u32 API ParseURLW(const wch *u, Cut *p) { if (p->size != sizeof *p) return 0x80070057; int n = scheme_len(u); if (!n) return 0x80041001; p->head = u; p->nhead = n; p->rest = u + n + 1; p->nrest = lenw(u + n + 1); int id = scheme_id(u, n); p->id = id ? id : ~0u; return 0; }
u32 API ParseURLA(const char *u, Cut *p) { if (p->size != sizeof *p) return 0x80070057; wch *w = wide(u); u32 r = ParseURLW(w, p); release(w); if (r) return r; p->head = u; p->rest = u + p->nhead + 1; return 0; }

typedef struct { wch *d; int n, room; } Buf;
static void add(Buf *b, wch c) { if (b->n + 2 > b->room) b->d = resize(b->d, 2 * (b->room = b->room * 2 + 256)); b->d[b->n++] = c; b->d[b->n] = 0; }
static void add_n(Buf *b, const wch *s, int n) { while (n-- > 0) add(b, *s++); }
static u32 give(Buf *b, wch *d, u32 *n) { // 자리가 모자라면 필요한 크기를 알려 준다
  if (!b->d) add(b, 0), b->n = 0; u32 r = 0; if ((u32)b->n + 1 > *n) { *n = b->n + 1; r = 0x80004003; } else { memcpy(d, b->d, 2 * b->n + 2); *n = b->n; } release(b->d); return r;
}
static int hexed(wch c) { return dig(c) ? c - '0' : low(c) >= 'a' && low(c) <= 'f' ? low(c) - 'a' + 10 : -1; }
static void esc(Buf *b, wch c) { static const wch H[] = L"0123456789ABCDEF"; add(b, '%'); add(b, H[c >> 4 & 15]); add(b, H[c & 15]); }
static int unsafe(wch c, u32 f) { return c <= 32 && !(f & 0x04000000 && c > 32) || c > 126 && c < 256 || c == '"' || c == '<' || c == '>' || c == '\\' || c == '^' || c == '`' || c == '{' || c == '|' || c == '}' || f & 0x1000 && c == '%'; }
u32 API UrlUnescapeW(wch *u, wch *d, u32 *n, u32 f) {
  Buf b = {0}; int stop = 0; for (int i = 0; u[i]; i++) { if (f & 0x02000000 && (u[i] == '#' || u[i] == '?')) stop = 1; if (!stop && u[i] == '%' && hexed(u[i + 1]) >= 0 && hexed(u[i + 2]) >= 0) { add(&b, hexed(u[i + 1]) << 4 | hexed(u[i + 2])); i += 2; } else add(&b, u[i]); }
  if (f & 0x00100000) { put_text(u, b.d ? b.d : L"", lenw(u) + 1); release(b.d); return 0; } return d && n && *n ? give(&b, d, n) : (release(b.d), 0x80070057);
}
u32 API UrlEscapeW(const wch *u, wch *d, u32 *n, u32 f) {
  if (!u || !d || !n || !*n) return 0x80070057; Buf b = {0}; int s = scheme_len(u), id = scheme_id(u, s), stop = 0, whole = f & 0x2000; if (id == 4 || opaque(id)) { add_n(&b, u, lenw(u)); return give(&b, d, n); }
  for (int i = 0; u[i]; i++) {
    wch c = u[i]; if (!whole && (c == '#' || c == '?')) stop = 1; // 물음과 자리는 건드리지 않는다
    if (stop) { if (c == ' ' && f & 0x04000000) esc(&b, c); else add(&b, c); continue; }
    if (f & 0x04000000 && !(f & 0x3000)) { if (c == ' ') esc(&b, c); else add(&b, c); continue; }
    if (c == '\\' && !whole && (id == 2 || id == 11 || id == 1 || id == 9)) { add(&b, '/'); continue; }
    if (whole && (c == '#' || c == '?' || c == '/' || c == ':' || c == ';' || c == '&' || c == '=' || c == '+' || c == '$' || c == ',' || c == '@' || c == '%' && f & 0x1000)) { esc(&b, c); continue; }
    if (c > 255) { if (f & 0x40000) { char m[4]; int k = WideCharToMultiByte(65001, 0, &c, 1, m, 4, NULL, NULL); for (int j = 0; j < k; j++) esc(&b, (u8)m[j]); } else if (whole) { char m[2]; int k = WideCharToMultiByte(0, 0, &c, 1, m, 2, NULL, NULL); for (int j = 0; j < k; j++) esc(&b, (u8)m[j]); } else add(&b, c); continue; }
    if (unsafe(c, f)) esc(&b, c); else add(&b, c);
  }
  return give(&b, d, n);
}
/** 길에서 "."과 ".."을 없앤다. 맨 앞의 /는 남긴다 */
static void walk_path(Buf *b, const wch *p, int n, int back) {
  int base = b->n; for (int i = 0; i < n;) {
    int k = i; while (k < n && p[k] != '/' && !(back && p[k] == '\\')) k++; int len = k - i, last = k >= n;
    if (len == 1 && p[i] == '.') { i = k + 1; continue; }
    if (len == 2 && p[i] == '.' && p[i + 1] == '.') { int e = b->n; if (e > base && b->d[e - 1] == '/') e--; while (e > base && b->d[e - 1] != '/') e--; if (e > base || !e) b->n = e; else if (b->n > base + 1) b->n = base + 1; if (b->d) b->d[b->n] = 0; i = k + 1; continue; }
    add_n(b, p + i, len); if (!last) add(b, '/'); i = k + 1;
  }
}
typedef struct { int scheme, id; const wch *host, *path, *extra; int host_n, path_n, extra_n; } Parts;
static Parts part(const wch *u) {
  Parts p = {scheme_len(u)}; p.id = scheme_id(u, p.scheme); const wch *q = u + (p.scheme ? p.scheme + 1 : 0); p.host = q;
  if (!opaque(p.id) && (q[0] == '/' || q[0] == '\\') && (q[1] == '/' || q[1] == '\\')) { q += 2; p.host = q; while (*q && *q != '/' && *q != '\\' && *q != '?' && *q != '#') q++; p.host_n = q - p.host + 1; } // 0이면 서버 자리가 아예 없다
  p.path = q; if (opaque(p.id)) while (*q) q++; else while (*q && *q != '?' && *q != '#') q++; p.path_n = q - p.path; p.extra = q; p.extra_n = lenw(q); return p;
}
static u32 last_step(Buf *b, wch *d, u32 *n, u32 f) { // 풀거나 감추는 일은 마지막에
  if (f & 0x10000000) { u32 r = 0; if (b->d) UrlUnescapeW(b->d, NULL, NULL, 0x00100000 | f & 0x02000000), b->n = lenw(b->d); }
  if (f & 0x24000000 && b->d) { Buf e = {0}; int stop = 0; for (int i = 0; i < b->n; i++) { wch c = b->d[i]; if (c == '#' || c == '?') stop = 1; if (f & 0x20000000 ? !stop && unsafe(c, f) && c < 256 : c == ' ') esc(&e, c); else add(&e, c); } release(b->d); *b = e; }
  return give(b, d, n);
}
u32 API UrlCanonicalizeW(const wch *u, wch *d, u32 *n, u32 f) {
  if (!u || !d || !n || !*n) return 0x80070057; Buf b = {0}, t = {0}; while (*u && *u <= 32) u++; int l = lenw(u); while (l && u[l - 1] <= 32) l--; for (int i = 0; i < l; i++) if (u[i] >= 32 || u[i] != 9 && u[i] != 10 && u[i] != 13) add(&t, u[i]); if (!t.d) { *d = 0; *n = 0; return 0; }
  const wch *s = t.d; if (drive(s)) { static const wch F[] = L"file:///"; add_n(&b, F, 8); for (; *s; s++) add(&b, *s == '\\' ? '/' : *s); release(t.d); return last_step(&b, d, n, f | 0x20000000); }
  Parts p = part(s); if (!p.scheme) { for (; *s; s++) add(&b, *s); release(t.d); return last_step(&b, d, n, f); }
  for (int i = 0; i <= p.scheme; i++) add(&b, low(s[i])); int back = p.id == 1 || p.id == 2 || p.id == 9 || p.id == 11;
  if (p.host_n) { add(&b, '/'); add(&b, '/'); for (int i = 0; i < p.host_n - 1; i++) add(&b, low(p.host[i])); static const wch *const PORT[12] = {0, L":21", L":80", 0, 0, 0, 0, 0, 0, 0, 0, L":443"}; const wch *q = p.id < 12 ? PORT[p.id] : NULL; int k = q ? lenw(q) : 0; if (k && p.host_n - 1 > k && !cmpn(b.d + b.n - k, q, k, 1)) b.n -= k, b.d[b.n] = 0; }
  if (opaque(p.id)) add_n(&b, p.path, p.path_n); else { int at = b.n; if (f & 0x08000000 && 0) add_n(&b, p.path, p.path_n); else walk_path(&b, p.path, p.path_n, back); if (b.n == at && p.host_n && (p.id == 1 || p.id == 2 || p.id == 11)) add(&b, '/'); }
  add_n(&b, p.extra, p.extra_n); release(t.d); return last_step(&b, d, n, f);
}
u32 API UrlCombineW(const wch *base, const wch *rel, wch *d, u32 *n, u32 f) {
  if (!base || !rel || !n || !d && *n) return 0x80070057; Parts r = part(rel), p = part(base); Buf b = {0}; u32 w;
  #define DONE do { u32 cap = b.n * 3 + 300, k; wch *t = alloc(2 * cap); k = cap; w = UrlCanonicalizeW(b.d ? b.d : L"", t, &k, f); release(b.d); b = (Buf){0}; add_n(&b, t, lenw(t)); release(t); return d ? give(&b, d, n) : (*n = b.n + 1, release(b.d), 0x80004003); } while (0)
  if (r.scheme && !(r.scheme == p.scheme && !cmpn(rel, base, r.scheme, 1) && !r.host_n && !opaque(r.id)) || !p.scheme) { add_n(&b, rel, lenw(rel)); DONE; }
  add_n(&b, base, p.scheme + 1); if (r.host_n) { add_n(&b, rel + (r.scheme ? r.scheme + 1 : 0), lenw(rel)); DONE; } if (p.host_n) add(&b, '/'), add(&b, '/'), add_n(&b, p.host, p.host_n - 1);
  if (!r.path_n) { int k = p.path_n; if (r.extra_n && *r.extra == '?') while (k && p.path[k - 1] != '/') k--; add_n(&b, p.path, k); if (!r.extra_n || *r.extra == '#') { int k = 0; while (k < p.extra_n && p.extra[k] != '#') k++; add_n(&b, p.extra, k); } add_n(&b, r.extra, r.extra_n); DONE; }
  if (*r.path != '/' && *r.path != '\\') { int k = p.path_n; while (k && p.path[k - 1] != '/' && p.path[k - 1] != '\\') k--; if (k) add_n(&b, p.path, k); else add(&b, '/'); } add_n(&b, r.path, r.path_n); add_n(&b, r.extra, r.extra_n); DONE;
}
u32 API UrlGetPartW(const wch *u, wch *d, u32 *n, u32 what, u32 f) {
  if (!u || !d || !n || !*n || what > 6) return 0x80070057; Parts p = part(u); if (!p.scheme) return 0x80070057; const wch *s = p.host, *e = s + (p.host_n ? p.host_n - 1 : 0), *at = NULL, *colon = NULL; for (const wch *q = s; q < e; q++) if (*q == '@') at = q; if (opaque(p.id) && what != 1) return what == 6 ? *d = 0, *n = 0, 1 : 0x80004005;
  for (const wch *q = at ? at + 1 : s; q < e; q++) if (*q == ':') colon = q; Buf b = {0}; const wch *a = NULL; int k = 0;
  switch (what) {
    case 1: a = u; k = p.scheme; break; case 2: a = at ? at + 1 : s; k = (colon ? colon : e) - a; break; case 5: if (colon) a = colon + 1, k = e - a; break;
    case 3: case 4: if (at) { const wch *c = s; while (c < at && *c != ':') c++; if (what == 3) a = s, k = c - s; else if (c < at) a = c + 1, k = at - a; } break; case 6: if (*p.extra == '?') { a = p.extra + 1; k = lenw(a); } break;
  }
  if (!a || !k && what != 6) { *d = 0; *n = 0; return what == 6 || what == 2 && a ? 1 : 0x80070057; } if (f & 1 && what != 1) add_n(&b, u, p.scheme), add(&b, ':'); add_n(&b, a, k); return give(&b, d, n);
}
int API UrlCompareW(const wch *a, const wch *b, int slash) { u32 n = 2084, m = 2084; wch *x = alloc(4200), *y = alloc(4200); UrlCanonicalizeW(a, x, &n, 0); UrlCanonicalizeW(b, y, &m, 0); if (slash) { if (n && x[n - 1] == '/') x[n - 1] = 0; if (m && y[m - 1] == '/') y[m - 1] = 0; } int r = StrCmpW(x, y); release(x); release(y); return r; }
u32 API UrlApplySchemeW(const wch *u, wch *d, u32 *n, u32 f) {
  if (!u || !d || !n) return 0x80070057; Buf b = {0}; int s = scheme_len(u); if (s && !(f & 8)) return 1; if (f & 4 && (drive(u) || u[0] == '\\' && u[1] == '\\')) { wch t[2084]; u32 k = 2084; UrlCreateFromPathW(u, t, &k, 0); add_n(&b, t, lenw(t)); return give(&b, d, n); }
  if (f & 2) { static const struct { const wch *h; int n; const wch *u; } G[] = {{L"www.", 4, L"http://"}, {L"ftp.", 4, L"ftp://"}, {L"home.", 5, L"http://"}, {L"gopher.", 7, L"gopher://"}}; for (int i = 0; i < 4; i++) if (!cmpn(u, G[i].h, G[i].n, 1)) { add_n(&b, G[i].u, lenw(G[i].u)); add_n(&b, u, lenw(u)); return give(&b, d, n); } }
  if (f & 1) { add_n(&b, L"http://", 7); add_n(&b, u, lenw(u)); return give(&b, d, n); } return 1;
}
const wch *API UrlGetLocationW(const wch *u) { Parts p = part(u); if (opaque(p.id)) return NULL; for (; *u; u++) if (*u == '#') return u; return NULL; }
const char *API UrlGetLocationA(const char *u) { wch *w = wide(u); const wch *r = UrlGetLocationW(w); int i = r ? r - w : -1; release(w); return i < 0 ? NULL : u + i; }
int API UrlIsW(const wch *u, int k) { Parts p = part(u); switch (k) { case 0: return PathIsURLW(u); case 1: return opaque(p.id); case 2: return 0; case 3: return p.id == 9; case 4: return 0; case 5: return *p.extra != '?' && p.path_n && (p.path[p.path_n - 1] == '/' || p.path[p.path_n - 1] == '\\'); case 6: for (; *u; u++) if (*u == '?') return 1; return 0; } return 0; }
int API UrlIsA(const char *u, int k) { wch *w = wide(u); int r = UrlIsW(w, k); release(w); return r; }
int API UrlIsOpaqueW(const wch *u) { return UrlIsW(u, 1); }
int API UrlIsNoHistoryW(const wch *u) { return 0; }
ASK(int, UrlIsOpaque)
ASK(int, UrlIsNoHistory)
u32 API UrlHashW(const wch *u, u8 *d, u32 n) { char t[2084]; int k = WideCharToMultiByte(0, 0, u, -1, t, 2084, NULL, NULL); return HashData((u8 *)t, k ? k - 1 : 0, d, n); }
u32 API UrlHashA(const char *u, u8 *d, u32 n) { return HashData((const u8 *)u, lena(u), d, n); }
u32 API UrlFixupW(const wch *u, wch *d, u32 n) { put_text(d, u, n); return 0; }
/** 글자를 넘겨받아 (자리, 크기)로 답하는 함수의 A판 */
static u32 back_a(u32 r, wch *w, u32 k, char *d, u32 *n) { if (!r) { int m = WideCharToMultiByte(0, 0, w, -1, NULL, 0, NULL, NULL); if ((u32)m > *n) { *n = m; r = 0x80004003; } else { WideCharToMultiByte(0, 0, w, -1, d, *n, NULL, NULL); *n = m - 1; } } else if (r == 0x80004003) *n = k; release(w); return r; }
#define URLA(name) u32 API name##A(const char *u, char *d, u32 *n, u32 f) { if (!u || !d || !n) return 0x80070057; wch *w = wide(u), *t = alloc(8400); u32 k = 4200, r = name##W(w, t, &k, f); release(w); return back_a(r, t, k, d, n); }
URLA(UrlCanonicalize) URLA(UrlEscape) URLA(UrlApplyScheme) URLA(UrlCreateFromPath) URLA(PathCreateFromUrl)
u32 API UrlUnescapeA(char *u, char *d, u32 *n, u32 f) { if (f & 0x00100000) { wch *w = wide(u); UrlUnescapeW(w, NULL, NULL, f); WideCharToMultiByte(0, 0, w, -1, u, lena(u) + 1, NULL, NULL); release(w); return 0; } if (!u || !d || !n) return 0x80070057; wch *w = wide(u), *t = alloc(8400); u32 k = 4200, r = UrlUnescapeW(w, t, &k, f); release(w); return back_a(r, t, k, d, n); }
u32 API UrlCombineA(const char *a, const char *b, char *d, u32 *n, u32 f) { if (!a || !b || !n) return 0x80070057; wch *x = wide(a), *y = wide(b), *t = alloc(8400); u32 k = 4200, r = UrlCombineW(x, y, t, &k, f); release(x); release(y); if (!d && !r) { release(t); *n = k + 1; return 0x80004003; } return back_a(r, t, k, d, n); }
u32 API UrlGetPartA(const char *u, char *d, u32 *n, u32 what, u32 f) { if (!u || !d || !n || !*n) return 0x80070057; wch *w = wide(u), *t = alloc(8400); u32 k = 4200, r = UrlGetPartW(w, t, &k, what, f); release(w); if (r == 1) { *d = 0; *n = 0; release(t); return 1; } return back_a(r, t, k, d, n); }
int API UrlCompareA(const char *a, const char *b, int s) { wch *x = wide(a), *y = wide(b); int r = UrlCompareW(x, y, s); release(x); release(y); return r; }
u32 API PathCreateFromUrlAlloc(const wch *u, wch **d, u32 f) { wch t[2084]; u32 n = 2084, r = PathCreateFromUrlW(u, t, &n, f); if (!r) { *d = LocalAlloc(0x40, 2 * n + 2); memcpy(*d, t, 2 * n + 2); } return r; }
