// wininet.dll과 winhttp.dll이 함께 쓰는 웹 심부름꾼. 주소를 뜯고, 요청을 써서 ws2_32.dll로 보내고, 답을 받아 둔다.
// 프로그램이 준 버퍼를 그대로 send에 넘긴다. 그래야 어느 파일의 내용이 나갔는지 본체가 알아본다.
// https도 여기서는 잠그지 않는다. 잠그는 일은 윈도우가 하는 것이라, 프로그램이 무엇을 보냈는지는 잠그기 전 모습이 맞다.
#include "win.h"
// from kernel32.dll
void *K HeapAlloc(void *, u32, u32);
void *K HeapReAlloc(void *, u32, void *, u32);
int K HeapFree(void *, u32, void *);
void K SetLastError(u32);
u32 K GetLastError(void);
int K MultiByteToWideChar(u32, u32, const char *, int, wch *, int);
int K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, void *, void *);
// from ws2_32.dll
int K WSAStartup(u16, void *);
u32 K socket(int, int, int);
int K connect(u32, const void *, int);
int K send(u32, const void *, int, int);
int K recv(u32, void *, int, int);
int K closesocket(u32);
u32 K inet_addr(const char *);
void *K gethostbyname(const char *);

static void *alloc(u32 n) { return HeapAlloc(NULL, 8, n); }
static void release(void *p) { if (p) HeapFree(NULL, 0, p); }
static void *resize(void *p, u32 n) { return p ? HeapReAlloc(NULL, 8, p, n) : alloc(n); }
static int fail(u32 e) { SetLastError(e); return 0; }
static u32 len(const char *s) { u32 n = 0; if (s) while (s[n]) n++; return n; }
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int starts(const char *s, const char *p) { for (; *p; s++, p++) if (low(*s) != low(*p)) return 0; return 1; }
/** 한 글자 체계(A)든 두 글자 체계(W)든 한 글자 체계의 복사본으로. n이 -1이면 끝 표시까지 */
static char *copy(const void *s, int n, int wide) {
  if (!s) return NULL;
  if (!wide) { if (n < 0) n = len(s); char *r = alloc(n + 1); memcpy(r, s, n); return r; }
  if (n < 0) { n = 0; while (((wch *)s)[n]) n++; }
  u32 k = n * 3 + 1; char *r = alloc(k); WideCharToMultiByte(0, 0, s, n, r, k, NULL, NULL); return r;
}

typedef struct { char *p; u32 n, cap; } Text;
static void add(Text *t, const void *s, u32 n) { if (t->n + n + 1 > t->cap) t->p = resize(t->p, t->cap = (t->n + n) * 2 + 64); memcpy(t->p + t->n, s, n); t->n += n; t->p[t->n] = 0; }
static void puts(Text *t, const char *s) { add(t, s, len(s)); }
static void putn(Text *t, u32 v) { char b[12]; int n = 12; do b[--n] = '0' + v % 10; while (v /= 10); add(t, b + n, 12 - n); }

// ---- 손잡이. 뿌리(1) → 서버(2) → 요청(3) ----
typedef struct {
  u32 kind, up; char *agent, *host, *user, *pass, *verb, *path, *heads, *url; u16 port; u8 secure, service, chunk;
  u32 sock; int sent, got; Text head, body; u32 at; // 답의 머리글과 본문, 어디까지 읽어 갔는가
  void *back; uptr ctx; u32 mask, async; } Web;
static Web *webs[1024];
static Web *web(u32 h, u32 kind) { u32 i = (h - 0xcc0000) / 4 - 1; Web *w = h > 0xcc0000 && !(h & 3) && i < 1024 ? webs[i] : NULL; return w && (!kind || w->kind == kind) ? w : NULL; }
static u32 hand(Web w) { for (u32 i = 0; i < 1024; i++) if (!webs[i]) { *(webs[i] = alloc(sizeof w)) = w; return 0xcc0004 + 4 * i; } return fail(8); }
static int shut(u32 h) {
  Web *w = web(h, 0); if (!w) return 0;
  webs[(h - 0xcc0000) / 4 - 1] = NULL;
  for (u32 i = 0; i < 1024; i++) if (webs[i] && webs[i]->up == h) shut(0xcc0004 + 4 * i);
  if (w->sock) closesocket(w->sock);
  release(w->agent); release(w->host); release(w->user); release(w->pass); release(w->verb); release(w->path); release(w->heads); release(w->url); release(w->head.p); release(w->body.p); release(w);
  return 1;
}

// ---- 주소 뜯기 ----
typedef struct { u32 size; void *scheme; u32 nscheme, kind; void *host; u32 nhost; u32 port; void *user; u32 nuser; void *pass; u32 npass; void *path; u32 npath; void *extra; u32 nextra; } Url;
/** 조각을 돌려준다. 자리를 준 칸에는 베끼고, 길이만 준 칸에는 원래 주소 속 자리를 가리킨다. ftp는 1, http는 first부터 */
static int crack(const void *s, u32 n, Url *u, int wide, int first, u32 bad) {
#define AT(i) ((i) < n ? wide ? ((const wch *)s)[i] : ((const u8 *)s)[i] : 0)
  if (!s || !u || u->size < 60) return fail(87);
  if (!n) while (wide ? ((const wch *)s)[n] : ((const char *)s)[n]) n++;
  u32 c = 0; while (AT(c) && AT(c) != ':') c++;
  if (AT(c) != ':') return fail(bad == 12006 ? 12006 : 12006);
  char name[12] = {0}; for (u32 i = 0; i < c && i < 11; i++) name[i] = low(AT(i));
  int https = starts(name, "https") && c == 5, http = starts(name, "http") && c == 4, ftp = starts(name, "ftp") && c == 3 && first == 3;
  if (AT(c + 1) != '/' || AT(c + 2) != '/' || first == 1 && !http && !https) return fail(bad);
  u32 a = c + 3, e = a, at = 0, port = 0, i; while (AT(e) && AT(e) != '/' && AT(e) != '?' && AT(e) != '#') { if (AT(e) == '@') at = e; e++; }
  u32 h = at ? at + 1 : a, he = h; while (he < e && AT(he) != ':') he++;
  for (i = he + 1; i < e; i++) port = port * 10 + AT(i) - '0';
  u32 mid = at; if (at) for (mid = a; mid < at && AT(mid) != ':';) mid++;
  u32 x = e; while (AT(x) && AT(x) != '?' && AT(x) != '#') x++;
  u32 all = x; while (AT(all)) all++;
  if (!u->extra && !u->nextra) x = all; // 따로 달라고 하지 않으면 ?뒤도 길에 붙인다
  u32 from[6] = {0, h, a, mid + 1, e, x}, size[6] = {c, he - h, at ? mid - a : 0, at && mid < at ? at - mid - 1 : 0, x - e, all - x};
  void **to[6] = {&u->scheme, &u->host, &u->user, &u->pass, &u->path, &u->extra};
  int short_ = 0;
  for (i = 0; i < 6; i++) {
    u32 *k = (u32 *)(to[i] + 1); const u8 *p = (const u8 *)s + (from[i] << wide);
    if (*to[i]) { if (*k <= size[i]) { *k = size[i] + 1; short_ = 1; continue; } memcpy(*to[i], p, size[i] << wide); memset((u8 *)*to[i] + (size[i] << wide), 0, 1 << wide); *k = size[i]; }
    else if (*k) *to[i] = size[i] || i != 2 && i != 3 ? (void *)p : NULL, *k = size[i];
  }
  u->kind = https ? first + 1 : http ? first : ftp ? 1 : -1;
  *(u16 *)&u->port = port ? port : https ? 443 : http ? 80 : ftp ? 21 : 0;
  return short_ ? fail(122) : 1;
}

// ---- 보내고 받기 ----
static u32 reach(const char *name, u16 port, u32 *err) {
  static int on; u8 room[400]; if (!on) on = 1, WSAStartup(0x202, room);
  struct { u16 f, port; u32 ip, r[2]; } a = {2, port << 8 | port >> 8, inet_addr(name)};
  if (a.ip == -1) { struct { char *n, **al; short t, k; char **list; } *h = gethostbyname(name); if (!h) { *err = 12007; return 0; } a.ip = *(u32 *)h->list[0]; }
  u32 s = socket(2, 1, 6); if (connect(s, &a, 16)) { closesocket(s); *err = GetLastError() == 10060 ? 12002 : 12029; return 0; }
  return s;
}
static void line(Text *t, const char *name, const char *v) { puts(t, name); puts(t, ": "); puts(t, v); puts(t, "\r\n"); }
/** 머리글 뭉치에 그 이름의 줄이 있으면 값의 자리 */
static const char *find(const char *h, const char *name) { u32 n = len(name); for (; h && *h;) { if (starts(h, name) && h[n] == ':') { h += n + 1; while (*h == ' ') h++; return h; } while (*h && *h != '\n') h++; if (*h) h++; } return NULL; }
static void heads(Web *w, const char *s, int n) {
  Text t = {0}; if (w->heads) puts(&t, w->heads); if (n < 0) n = len(s); while (n && (s[n - 1] == '\r' || s[n - 1] == '\n' || !s[n - 1])) n--;
  if (n) add(&t, s, n), puts(&t, "\r\n"); release(w->heads); w->heads = t.p;
}
/** 요청을 보낸다. total은 뒤이어 더 쓸 것까지 합친 본문 길이 */
static int ask(Web *w, const void *body, u32 n, u32 total) {
  Web *c = web(w->up, 2), *r = c ? web(c->up, 1) : NULL; u32 e = 0; if (!c) return fail(6);
  if (!w->sock && !(w->sock = reach(c->host, c->port, &e))) return fail(e);
  Text t = {0}; puts(&t, w->verb); puts(&t, " "); puts(&t, w->path); puts(&t, " HTTP/1.1\r\n");
  if (!find(w->heads, "Host")) { Text h = {0}; puts(&h, c->host); if (c->port != (w->secure ? 443 : 80)) puts(&h, ":"), putn(&h, c->port); line(&t, "Host", h.p); release(h.p); }
  if (r && r->agent && *r->agent && !find(w->heads, "User-Agent")) line(&t, "User-Agent", r->agent);
  if (w->heads) puts(&t, w->heads);
  if ((total || !starts(w->verb, "GET") && !starts(w->verb, "HEAD")) && !find(w->heads, "Content-Length") && !find(w->heads, "Transfer-Encoding")) puts(&t, "Content-Length: "), putn(&t, total), puts(&t, "\r\n");
  if (!find(w->heads, "Connection")) puts(&t, "Connection: Keep-Alive\r\n"); puts(&t, "\r\n");
  int ok = send(w->sock, t.p, t.n, 0) >= 0; release(t.p);
  if (ok && n) ok = send(w->sock, body, n, 0) >= 0;
  w->sent = 1; w->got = 0; w->at = 0; w->head.n = w->body.n = 0; return ok ? 1 : fail(12030);
}
/** 답을 끝까지 받아 둔다 */
static int answer(Web *w) {
  if (w->got) return 1; if (!w->sent || !w->sock) return fail(12019);
  char b[2048]; int n, end = -1; u32 want = -1;
  while (end < 0 || w->body.n < want) {
    if ((n = recv(w->sock, b, sizeof b, 0)) <= 0) break;
    if (end >= 0) { add(&w->body, b, n); continue; }
    add(&w->head, b, n);
    for (u32 i = 0; i + 3 < w->head.n; i++) if (!memcmp(w->head.p + i, "\r\n\r\n", 4)) {
      end = i + 4; if (starts(w->head.p, "HTTP/1.1 100")) { memmove(w->head.p, w->head.p + end, w->head.n - end + 1); w->head.n -= end; end = -1; i = -1; continue; }
      const char *l = find(w->head.p, "Content-Length"); if (l) for (want = 0; *l >= '0' && *l <= '9'; l++) want = want * 10 + *l - '0';
      if (starts(w->verb, "HEAD")) want = 0;
      // 본문의 첫 토막은 머리글과 함께 왔다
      add(&w->body, w->head.p + end, w->head.n - end); w->head.n = end; w->head.p[end] = 0; break;
    }
  }
  if (end < 0) return fail(n < 0 ? 12031 : 12152);
  const char *c = find(w->head.p, "Connection"); if (want == -1 || c && starts(c, "close")) closesocket(w->sock), w->sock = 0;
  w->got = 1; return 1;
}
static u32 take(Web *w, void *to, u32 n) { u32 k = w->body.n - w->at; if (k > n) k = n; memcpy(to, w->body.p + w->at, k); w->at += k; return k; }
/** 답에서 묻는 것 하나. 결과의 길이, 없으면 -1 */
static int query(Web *w, u32 what, const char *name, char **out) {
  static const struct { u8 id; const char *name; } F[] = {{1, "Content-Type"}, {5, "Content-Length"}, {9, "Date"}, {10, "Expires"}, {11, "Last-Modified"}, {23, "Connection"}, {27, "ETag"}, {29, "Content-Encoding"}, {33, "Location"}, {37, "Server"}, {43, "Set-Cookie"}, {47, "Content-Disposition"}};
  const char *h = w->head.p, *p = NULL; u32 n = 0; Text t = {0};
  if (!w->got) return -1;
  switch (what) {
    case 18: p = h; while (p[n] != ' ') n++; break;
    case 19: p = h + 9; n = 3; break;
    case 20: p = h + 13; while (p[n] != '\r') n++; break;
    case 22: p = h; n = w->head.n; break;
    case 21: p = h; n = w->head.n; for (u32 i = 0; i < n; i++) if (p[i] == '\n') ; else { char c = p[i] == '\r' ? 0 : p[i]; add(&t, &c, 1); } *out = t.p; return t.n;
    case 45: p = w->verb; n = len(p); break;
    default:
      if (what != 65535) { name = NULL; for (u32 i = 0; i < countof(F); i++) if (F[i].id == what) name = F[i].name; }
      if (!name || !(p = find(h, name))) return -1;
      while (p[n] && p[n] != '\r') n++;
  }
  add(&t, p, n); *out = t.p; return n;
}
/** 묻는 것의 답을 부른 쪽 버퍼에. 숫자로 달라면(0x20000000) 숫자로 */
static int info(Web *w, u32 what, const void *name, void *to, u32 *cap, int wide, u32 none) {
  char *v = NULL, *nm = (what & 0xffff) == 65535 ? copy(name, -1, wide) : NULL; int n = query(w, what & 0xffff, nm, &v); release(nm);
  if (n < 0) return fail(none);
  int ok = 1;
  if (what & 0x20000000) { u32 x = 0; if (*cap < 4 || !to) *cap = 4, ok = fail(122); else { for (char *c = v; *c >= '0' && *c <= '9'; c++) x = x * 10 + *c - '0'; *(u32 *)to = x; *cap = 4; } }
  else { u32 need = n + 1 << wide; if (!to || *cap < need) *cap = need, ok = fail(122); else { if (wide) { for (int i = 0; i <= n; i++) ((wch *)to)[i] = (u8)v[i]; } else memcpy(to, v, n + 1); *cap = n << wide; } }
  release(v); return ok;
}
