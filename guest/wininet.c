// wininet.dll: 옛 인터넷 익스플로러의 통신 함수. 웹(http, https)과 파일 올리기(ftp)가 된다.
#include "http.h"
// from kernel32.dll
u32 K CreateFileW(const wch *, u32, u32, void *, u32, u32, u32);
u32 K CreateFileA(const char *, u32, u32, void *, u32, u32, u32);
int K ReadFile(u32, void *, u32, u32 *, void *);
int K CloseHandle(u32);
u32 K ZhNetOn(void);

typedef void (STD *Back)(u32 h, uptr ctx, u32 what, void *info, u32 n);
static u32 told(u32 h) { Web *w = web(h, 0), *u = w ? web(w->up, 0) : NULL; if (w && u && !w->back) w->back = u->back; if (w && w->back) { struct { uptr h; u32 e; } r = {h}; ((Back)w->back)(h, w->ctx, 60, &r, sizeof r); } return h; }

u32 API InternetAttemptConnect(u32 r) { return ZhNetOn() ? 0 : 12029; }
int API InternetGetConnectedState(u32 *f, u32 r) { if (f) *f = ZhNetOn() ? 0x12 : 0x20; return ZhNetOn(); }
int API InternetGetConnectedStateExA(u32 *f, char *n, u32 k, u32 r) { if (f) *f = ZhNetOn() ? 0x12 : 0x20; if (n && k) *n = 0; return ZhNetOn(); }
int API InternetGetConnectedStateExW(u32 *f, wch *n, u32 k, u32 r) { if (f) *f = ZhNetOn() ? 0x12 : 0x20; if (n && k) *n = 0; return ZhNetOn(); }
int API InternetCheckConnectionA(const char *u, u32 f, u32 r) { return ZhNetOn() || fail(12029); }
int API InternetCheckConnectionW(const wch *u, u32 f, u32 r) { return ZhNetOn() || fail(12029); }
static u32 open(const void *agent, u32 f, int wide) { return hand((Web){1, 0, copy(agent, -1, wide), .async = f >> 28 & 1}); }
u32 API InternetOpenA(const char *a, u32 t, const char *p, const char *b, u32 f) { return open(a, f, 0); }
u32 API InternetOpenW(const wch *a, u32 t, const wch *p, const wch *b, u32 f) { return open(a, f, 1); }
static u32 link(u32 h, const void *host, u16 port, const void *user, const void *pass, u32 service, uptr ctx, int wide) {
  if (!web(h, 1)) return fail(6); if (!host) return fail(87); if (!(wide ? *(wch *)host : *(char *)host)) return fail(12005);
  if (!port) port = service == 1 ? 21 : 80;
  Web w = {2, h, .host = copy(host, -1, wide), .user = copy(user, -1, wide), .pass = copy(pass, -1, wide), .port = port, .service = service, .ctx = ctx};
  return hand(w);
}
// ---- 파일 올리고 내리기(ftp) ----
/** 명령 한 줄을 보내고 답의 번호를 받는다 */
static int say(Web *w, const char *cmd, const char *arg, char *back) {
  Text t = {0}; char b[512]; int n = 0, k;
  if (cmd) { puts(&t, cmd); if (arg) puts(&t, " "), puts(&t, arg); puts(&t, "\r\n"); k = send(w->sock, t.p, t.n, 0); release(t.p); if (k < 0) return 0; }
  while (n < 511 && recv(w->sock, b + n, 1, 0) == 1) if (b[n++] == '\n') { if (n > 4 && b[3] == ' ') { b[n] = 0; if (back) memcpy(back, b, n + 1); return (b[0] - '0') * 100 + (b[1] - '0') * 10 + b[2] - '0'; } n = 0; }
  return 0;
}
static int ftp_in(Web *w) {
  u32 e; if (!(w->sock = reach(w->host, w->port, &e))) return fail(e);
  say(w, NULL, NULL, NULL); if (say(w, "USER", w->user && *w->user ? w->user : "anonymous", NULL) == 331 && say(w, "PASS", w->pass ? w->pass : "", NULL) != 230) return fail(12014);
  return 1;
}
/** 자료가 오갈 두 번째 연결을 연다 */
static u32 ftp_data(Web *w, const char *cmd, const char *name) {
  char b[512]; u32 v[6] = {0}, i = 0, e; say(w, "TYPE", "I", NULL); if (say(w, "PASV", NULL, b) != 227) return fail(12003);
  char *p = b; while (*p && *p != '(') p++; for (p++; *p && i < 6; p++) if (*p >= '0' && *p <= '9') v[i] = v[i] * 10 + *p - '0'; else i++;
  Text h = {0}; for (i = 0; i < 4; i++) { putn(&h, v[i]); if (i < 3) puts(&h, "."); }
  u32 s = reach(h.p, v[4] << 8 | v[5], &e); release(h.p); if (!s) return fail(e);
  if (say(w, cmd, name, NULL) >= 400) { closesocket(s); return fail(12003); }
  return s;
}
static int put(u32 h, u32 f, char *to) {
  Web *w = web(h, 2); if (!w || w->service != 1 || f == -1) { if (f != -1) CloseHandle(f), SetLastError(6); release(to); return 0; }
  u32 s = ftp_data(w, "STOR", to); release(to); if (!s) { CloseHandle(f); return 0; }
  u8 *b = alloc(65536); u32 n; while (ReadFile(f, b, 65536, &n, NULL) && n) send(s, b, n, 0);
  release(b); closesocket(s); CloseHandle(f); say(w, NULL, NULL, NULL); return 1;
}
int API FtpPutFileA(u32 h, const char *f, const char *to, u32 fl, uptr c) { return put(h, CreateFileA(f, 0x80000000, 1, NULL, 3, 0, 0), copy(to, -1, 0)); }
int API FtpPutFileW(u32 h, const wch *f, const wch *to, u32 fl, uptr c) { return put(h, CreateFileW(f, 0x80000000, 1, NULL, 3, 0, 0), copy(to, -1, 1)); }
static u32 ftp_open(u32 h, char *name, u32 acc, uptr ctx) { Web *w = web(h, 2); u32 s; if (!w || w->service != 1) { release(name); return fail(6); } s = ftp_data(w, acc & 0x40000000 ? "STOR" : "RETR", name); release(name); return s ? hand((Web){4, h, .sock = s, .ctx = ctx}) : 0; }
u32 API FtpOpenFileA(u32 h, const char *f, u32 a, u32 fl, uptr c) { return ftp_open(h, copy(f, -1, 0), a, c); }
u32 API FtpOpenFileW(u32 h, const wch *f, u32 a, u32 fl, uptr c) { return ftp_open(h, copy(f, -1, 1), a, c); }
static int ftp_do(u32 h, const char *cmd, char *arg) { Web *w = web(h, 2); int r = w && w->service == 1 ? say(w, cmd, arg, NULL) : 0; release(arg); return r && r < 400 ? 1 : fail(r ? 12003 : 6); }
int API FtpSetCurrentDirectoryA(u32 h, const char *d) { return ftp_do(h, "CWD", copy(d, -1, 0)); }
int API FtpSetCurrentDirectoryW(u32 h, const wch *d) { return ftp_do(h, "CWD", copy(d, -1, 1)); }
int API FtpCreateDirectoryA(u32 h, const char *d) { return ftp_do(h, "MKD", copy(d, -1, 0)); }
int API FtpCreateDirectoryW(u32 h, const wch *d) { return ftp_do(h, "MKD", copy(d, -1, 1)); }
int API FtpDeleteFileA(u32 h, const char *d) { return ftp_do(h, "DELE", copy(d, -1, 0)); }
int API FtpDeleteFileW(u32 h, const wch *d) { return ftp_do(h, "DELE", copy(d, -1, 1)); }
int API FtpGetFileA(u32 h, const char *f, const char *to, int no, u32 a, u32 fl, uptr c) { return ftp_do(h, "SIZE", copy(f, -1, 0)); }
int API FtpGetFileW(u32 h, const wch *f, const wch *to, int no, u32 a, u32 fl, uptr c) { return ftp_do(h, "SIZE", copy(f, -1, 1)); }
u32 API FtpGetFileSize(u32 h, u32 *hi) { SetLastError(web(h, 4) ? 12003 : 6); return -1; }
u32 API FtpFindFirstFileA(u32 h, const char *f, void *d, u32 fl, uptr c) { return fail(18); }
u32 API FtpFindFirstFileW(u32 h, const wch *f, void *d, u32 fl, uptr c) { return fail(18); }

static u32 enter(u32 h) { Web *w = web(h, 2); if (w && w->service == 1 && !ftp_in(w)) { u32 e = GetLastError(); shut(h); return fail(e); } return h ? told(h) : 0; }
u32 API InternetConnectA(u32 h, const char *s, u16 p, const char *u, const char *pw, u32 v, u32 f, uptr c) { return enter(link(h, s, p, u, pw, v, c, 0)); }
u32 API InternetConnectW(u32 h, const wch *s, u16 p, const wch *u, const wch *pw, u32 v, u32 f, uptr c) { return enter(link(h, s, p, u, pw, v, c, 1)); }

// ---- 웹 ----
static u32 request(u32 h, char *verb, char *path, char *ref, u32 fl, uptr ctx) {
  Web *c = web(h, 2); if (!c) return fail(6);
  if (!verb || !*verb) release(verb), verb = copy("GET", -1, 0);
  if (!path || *path != '/') { Text t = {0}; puts(&t, "/"); if (path) puts(&t, path); release(path); path = t.p; }
  Text u = {0}; puts(&u, fl & 0x800000 ? "https://" : "http://"); puts(&u, c->host); if (c->port != 80 && c->port != 443) puts(&u, ":"), putn(&u, c->port); puts(&u, path);
  if (fl & 0x800000 && c->port == 80) c->port = 443;
  u32 r = hand((Web){3, h, .verb = verb, .path = path, .url = u.p, .secure = fl >> 23 & 1, .ctx = ctx});
  if (r && ref) { Text t = {0}; line(&t, "Referer", ref); heads(web(r, 3), t.p, t.n); release(t.p); } release(ref);
  return told(r);
}
u32 API HttpOpenRequestA(u32 h, const char *v, const char *p, const char *ver, const char *ref, void *t, u32 f, uptr c) { return request(h, copy(v, -1, 0), copy(p, -1, 0), copy(ref, -1, 0), f, c); }
u32 API HttpOpenRequestW(u32 h, const wch *v, const wch *p, const wch *ver, const wch *ref, void *t, u32 f, uptr c) { return request(h, copy(v, -1, 1), copy(p, -1, 1), copy(ref, -1, 1), f, c); }
static int more(u32 h, const void *s, int n, int wide) { Web *w = web(h, 3); if (!w) return fail(6); if (!s || !n) return 1; char *t = copy(s, n, wide); heads(w, t, -1); release(t); return 1; }
int API HttpAddRequestHeadersA(u32 h, const char *s, int n, u32 f) { return more(h, s, n, 0); }
int API HttpAddRequestHeadersW(u32 h, const wch *s, int n, u32 f) { return more(h, s, n, 1); }
int API HttpSendRequestA(u32 h, const char *s, int n, const void *b, u32 k) { if (!more(h, s, n, 0)) return 0; Web *w = web(h, 3); return ask(w, b, k, k) && answer(w); }
int API HttpSendRequestW(u32 h, const wch *s, int n, const void *b, u32 k) { if (!more(h, s, n, 1)) return 0; Web *w = web(h, 3); return ask(w, b, k, k) && answer(w); }
typedef struct { u32 size; void *next; const void *heads; u32 nheads, totheads; const void *buf; u32 n, total, lo, hi; } Bufs;
int API HttpSendRequestExA(u32 h, Bufs *b, void *o, u32 f, uptr c) { if (b && !more(h, b->heads, b->nheads, 0)) return 0; Web *w = web(h, 3); return w ? ask(w, b ? b->buf : NULL, b ? b->n : 0, b ? b->total > b->n ? b->total : b->n : 0) : fail(6); }
int API HttpSendRequestExW(u32 h, Bufs *b, void *o, u32 f, uptr c) { if (b && !more(h, b->heads, b->nheads, 1)) return 0; Web *w = web(h, 3); return w ? ask(w, b ? b->buf : NULL, b ? b->n : 0, b ? b->total > b->n ? b->total : b->n : 0) : fail(6); }
int API HttpEndRequestA(u32 h, void *b, u32 f, uptr c) { Web *w = web(h, 3); return w ? answer(w) : fail(6); }
int API HttpEndRequestW(u32 h, void *b, u32 f, uptr c) { return HttpEndRequestA(h, b, f, c); }
int API InternetWriteFile(u32 h, const void *b, u32 n, u32 *done) { Web *w = web(h, 0); *done = 0; if (!w || w->kind < 3 || !w->sock) return fail(6); int k = send(w->sock, b, n, 0); if (k < 0) return fail(12030); *done = k; return 1; }
int API HttpQueryInfoA(u32 h, u32 what, void *to, u32 *n, u32 *i) { Web *w = web(h, 3); if (!w) return fail(web(h, 0) ? 12018 : 6); return info(w, what, to, to, n, 0, 12150); }
int API HttpQueryInfoW(u32 h, u32 what, void *to, u32 *n, u32 *i) { Web *w = web(h, 3); if (!w) return fail(web(h, 0) ? 12018 : 6); return info(w, what, to, to, n, 1, 12150); }
static u32 visit(u32 h, const void *url, const void *hd, int n, u32 fl, uptr ctx, int wide) {
  if (!web(h, 1)) return fail(6);
  Url u = {60, .nhost = 1, .nuser = 1, .npass = 1, .npath = 1}; if (!crack(url, 0, &u, wide, 3, 12006)) return 0;
  if (u.kind == -1) return fail(12006);
  char *host = copy(u.host, u.nhost, wide), *user = u.nuser ? copy(u.user, u.nuser, wide) : NULL, *pass = u.npass ? copy(u.pass, u.npass, wide) : NULL; char *path = u.npath ? copy(u.path, u.npath, wide) : NULL;
  if (path) for (char *p = path; *p; p++) if (*p == '#') { *p = 0; break; } // #뒤는 서버에 보내지 않는다
  u32 c = enter(link(h, host, u.port, user, pass, u.kind == 1 ? 1 : 3, ctx, 0)); release(host); release(user); release(pass);
  if (!c) { release(path); return 0; }
  if (u.kind == 1) { u32 r = ftp_open(c, path, 0x80000000, ctx); if (!r) shut(c); return r; }
  u32 r = request(c, NULL, path, NULL, u.kind == 4 ? fl | 0x800000 : fl & ~0x800000, ctx);
  if (r && more(r, hd, n, wide) && ask(web(r, 3), NULL, 0, 0) && answer(web(r, 3))) return r;
  u32 e = GetLastError(); shut(c); return fail(e);
}
u32 API InternetOpenUrlA(u32 h, const char *u, const char *hd, int n, u32 f, uptr c) { return visit(h, u, hd, n, f, c, 0); }
u32 API InternetOpenUrlW(u32 h, const wch *u, const wch *hd, int n, u32 f, uptr c) { return visit(h, u, hd, n, f, c, 1); }
int API InternetReadFile(u32 h, void *to, u32 n, u32 *got) {
  Web *w = web(h, 0); *got = 0; if (!w || w->kind < 3) return fail(6);
  if (w->kind == 4) { int k = recv(w->sock, to, n, 0); *got = k > 0 ? k : 0; return 1; }
  if (!answer(w)) return 0; *got = take(w, to, n); return 1;
}
int API InternetReadFileExA(u32 h, Bufs *b, u32 f, uptr c) { return InternetReadFile(h, (void *)b->buf, b->n, &b->n); }
int API InternetReadFileExW(u32 h, Bufs *b, u32 f, uptr c) { return InternetReadFile(h, (void *)b->buf, b->n, &b->n); }
int API InternetQueryDataAvailable(u32 h, u32 *n, u32 f, uptr c) { Web *w = web(h, 3); if (n) *n = 0; if (!w) return fail(6); if (!answer(w)) return 0; if (n) *n = w->body.n - w->at; return 1; }
u32 API InternetSetFilePointer(u32 h, int d, void *r, u32 how, uptr c) { Web *w = web(h, 3); if (!w || !w->got) { SetLastError(6); return -1; } w->at = d + (how == 1 ? w->at : how == 2 ? w->body.n : 0); if (w->at > w->body.n) w->at = w->body.n; return w->at; }
int API InternetCloseHandle(u32 h) { Web *w = web(h, 0); if (!w) return fail(6); Back b = w->back; uptr c = w->ctx; u32 up = w->kind == 3 ? w->up : 0; if (w->kind == 4) { Web *p = web(w->up, 2); if (w->sock) closesocket(w->sock), w->sock = 0; if (p) say(p, NULL, NULL, NULL); } shut(h); if (b) b(h, c, 70, &h, 4); return 1; }

// ---- 나머지 ----
int API InternetCrackUrlA(const char *s, u32 n, u32 f, Url *u) { return crack(s, n, u, 0, 3, 12006); }
int API InternetCrackUrlW(const wch *s, u32 n, u32 f, Url *u) { return crack(s, n, u, 1, 3, 12006); }
static void *watch(u32 h, void *f) { Web *w = web(h, 0); if (!w) { SetLastError(6); return (void *)-1; } void *o = w->back; w->back = f; return o; }
void *API InternetSetStatusCallbackA(u32 h, void *f) { return watch(h, f); }
void *API InternetSetStatusCallbackW(u32 h, void *f) { return watch(h, f); }
void *API InternetSetStatusCallback(u32 h, void *f) { return watch(h, f); }
static int option(u32 h, u32 what, void *to, u32 *n, int wide) {
  Web *w = web(h, 0); u32 v;
  if (what == 34 && w && w->url) { u32 k = len(w->url) + 1; if (*n < k << wide) { *n = k << wide; return fail(122); } for (u32 i = 0; i < k; i++) if (wide) ((wch *)to)[i] = w->url[i]; else ((char *)to)[i] = w->url[i]; *n = k - 1 << wide; return 1; }
  switch (what) { case 2: case 5: case 6: v = what == 2 ? 60000 : 30000; break; case 3: v = 5; break; case 9: v = w ? w->kind : 0; if (v == 3) v = 4; break; case 21: v = w ? w->up : 0; break; case 31: v = w && w->secure ? 0x80000002 : 0; break; case 45: v = w ? w->ctx : 0; break; case 50: v = 1; break; default: return fail(12009); }
  if (what == 21 || what == 45) { if (*n < sizeof(uptr) || !to) { *n = sizeof(uptr); return fail(122); } *(uptr *)to = what == 45 && w ? w->ctx : v; *n = sizeof(uptr); return 1; } // 손잡이와 주소
  if (*n < 4 || !to) { *n = 4; return fail(122); } *(u32 *)to = v; *n = 4; return 1;
}
int API InternetQueryOptionA(u32 h, u32 o, void *to, u32 *n) { return option(h, o, to, n, 0); }
int API InternetQueryOptionW(u32 h, u32 o, void *to, u32 *n) { return option(h, o, to, n, 1); }
static int set(u32 h, u32 o, const void *b) { Web *w = web(h, 0); if (w && o == 45) w->ctx = *(uptr *)b; return 1; }
int API InternetSetOptionA(u32 h, u32 o, const void *b, u32 n) { return set(h, o, b); }
int API InternetSetOptionW(u32 h, u32 o, const void *b, u32 n) { return set(h, o, b); }
int API InternetGetLastResponseInfoA(u32 *e, char *b, u32 *n) { *e = 0; if (b && *n) *b = 0; *n = 0; return 1; }
int API InternetGetLastResponseInfoW(u32 *e, wch *b, u32 *n) { *e = 0; if (b && *n) *b = 0; *n = 0; return 1; }
u32 API InternetErrorDlg(u32 h, u32 r, u32 e, u32 f, void *d) { return e; }
int API InternetLockRequestFile(u32 h, uptr *l) { *l = h; return 1; }
int API InternetUnlockRequestFile(u32 l) { return 1; }
int API DeleteUrlCacheEntryA(const char *u) { return fail(2); }
int API DeleteUrlCacheEntryW(const wch *u) { return fail(2); }
int API GetUrlCacheEntryInfoA(const char *u, void *b, u32 *n) { return fail(2); }
int API GetUrlCacheEntryInfoW(const wch *u, void *b, u32 *n) { return fail(2); }
u32 API FindFirstUrlCacheEntryA(const char *u, void *b, u32 *n) { return fail(259); }
u32 API FindFirstUrlCacheEntryW(const wch *u, void *b, u32 *n) { return fail(259); }
int API InternetGetCookieA(const char *u, const char *n, char *b, u32 *k) { return fail(259); }
int API InternetGetCookieW(const wch *u, const wch *n, wch *b, u32 *k) { return fail(259); }
int API InternetSetCookieA(const char *u, const char *n, const char *v) { return 1; }
int API InternetSetCookieW(const wch *u, const wch *n, const wch *v) { return 1; }
int API DllMain(u32 h, u32 why, void *r) { return 1; }
