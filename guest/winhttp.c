// winhttp.dll: 서비스와 새 프로그램이 쓰는 웹 함수. 다 끝나면 부르기로 한 함수(callback)도 부른다.
#include "http.h"
void *K GlobalAlloc(u32, u32);

typedef void (STD *Back)(u32 h, uptr ctx, u32 what, void *info, u32 n);
/** 비동기로 연 프로그램은 이 소식을 받아야 다음으로 간다. 바로 끝났어도 끝났다고 알려 준다 */
static int tell(u32 h, int ok, u32 what, void *i, u32 n) {
  Web *w = web(h, 0); if (!w || !w->back || !w->async) return ok;
  struct { uptr which; u32 e; } e = {what == 0x400000 || what == 0x100000 ? 5 : what == 0x20000 ? 1 : what == 0x40000 ? 2 : 3, GetLastError()};
  if (!ok) what = 0x200000, i = &e, n = sizeof e;
  if (w->mask & what) ((Back)w->back)(h, w->ctx, what, i, n);
  return 1;
}
static u32 child(u32 up, Web w) { Web *p = web(up, 0); w.up = up; w.back = p->back; w.mask = p->mask; w.async = p->async; w.ctx = p->ctx; return hand(w); }
u32 API WinHttpOpen(const wch *a, u32 t, const wch *p, const wch *b, u32 f) { return hand((Web){1, 0, copy(a, -1, 1), .async = f >> 28 & 1}); }
u32 API WinHttpConnect(u32 h, const wch *s, u32 port, u32 r) { if (!web(h, 1)) return fail(6); if (!s) return fail(87); if (!*s) return fail(12005); port = (u16)port; return child(h, (Web){2, .host = copy(s, -1, 1), .port = port}); }
u32 API WinHttpOpenRequest(u32 h, const wch *v, const wch *p, const wch *ver, const wch *ref, void *t, u32 f) {
  Web *c = web(h, 2); if (!c) return fail(6);
  char *path = copy(p, -1, 1); if (!path || *path != '/') { Text x = {0}; puts(&x, "/"); if (path) puts(&x, path); release(path); path = x.p; }
  if (!c->port) c->port = f & 0x800000 ? 443 : 80;
  Text u = {0}; puts(&u, f & 0x800000 ? "https://" : "http://"); puts(&u, c->host); if (c->port != (f & 0x800000 ? 443 : 80)) puts(&u, ":"), putn(&u, c->port); puts(&u, path);
  u32 r = child(h, (Web){3, .verb = v && *v ? copy(v, -1, 1) : copy("GET", -1, 0), .path = path, .url = u.p, .secure = f >> 23 & 1});
  if (ref) { char *s = copy(ref, -1, 1); Text x = {0}; line(&x, "Referer", s); heads(web(r, 3), x.p, x.n); release(x.p); release(s); } return r;
}
int API WinHttpAddRequestHeaders(u32 h, const wch *s, int n, u32 f) { Web *w = web(h, 3); if (!w) return fail(6); char *t = copy(s, n, 1); heads(w, t, -1); release(t); return 1; }
int API WinHttpSendRequest(u32 h, const wch *s, int n, const void *b, u32 k, u32 total, uptr ctx) {
  Web *w = web(h, 3); if (!w) return fail(6); if (s) WinHttpAddRequestHeaders(h, s, n ? n : -1, 0);
  if (ctx) w->ctx = ctx; return tell(h, ask(w, b, k, total > k ? total : k), 0x400000, NULL, 0);
}
int API WinHttpWriteData(u32 h, const void *b, u32 n, u32 *done) { Web *w = web(h, 3); if (!w || !w->sock) return fail(6); int k = send(w->sock, b, n, 0); u32 v = k < 0 ? 0 : k; if (done) *done = v; return tell(h, k < 0 ? fail(12030) : 1, 0x100000, &v, 4); }
int API WinHttpReceiveResponse(u32 h, void *r) { Web *w = web(h, 3); if (!w) return fail(6); return tell(h, answer(w), 0x20000, NULL, 0); }
int API WinHttpQueryDataAvailable(u32 h, u32 *n) { Web *w = web(h, 3); if (!w || !w->got) return fail(w ? 12019 : 6); u32 k = w->body.n - w->at; if (n) *n = k; return tell(h, 1, 0x40000, &k, 4); }
int API WinHttpReadData(u32 h, void *to, u32 n, u32 *got) { Web *w = web(h, 3); if (!w || !w->got) return fail(w ? 12019 : 6); u32 k = take(w, to, n); if (got) *got = k; return tell(h, 1, 0x80000, to, k); }
int API WinHttpQueryHeaders(u32 h, u32 what, const wch *name, void *to, u32 *n, u32 *i) { Web *w = web(h, 3); if (!w) return fail(6); if (!w->got) return fail(12019); return info(w, what, name, to, n, 1, 12150); }
int API WinHttpCloseHandle(u32 h) { Web *w = web(h, 0); if (!w) return fail(6); Back b = w->mask & 0x800 ? w->back : NULL; u32 c = w->ctx; shut(h); if (b) b(h, c, 0x800, &h, 4); return 1; }
void *API WinHttpSetStatusCallback(u32 h, void *f, u32 mask, u32 r) { Web *w = web(h, 0); if (!w) { SetLastError(6); return (void *)-1; } void *o = w->back; w->back = f; w->mask = mask; return o; }
int API WinHttpCrackUrl(const wch *s, u32 n, u32 f, Url *u) { return crack(s, n, u, 1, 1, 12006); }
int API WinHttpSetOption(u32 h, u32 o, const void *b, u32 n) { Web *w = web(h, 0); if (w && o == 45 && n == sizeof(uptr)) w->ctx = *(uptr *)b; return 1; }
int API WinHttpQueryOption(u32 h, u32 o, void *to, u32 *n) {
  Web *w = web(h, 0); if (!w) return fail(6);
  if (o == 34 && w->url) { u32 k = len(w->url) + 1; if (*n < k * 2) { *n = k * 2; return fail(122); } for (u32 i = 0; i < k; i++) ((wch *)to)[i] = w->url[i]; *n = k * 2 - 2; return 1; }
  u32 v; switch (o) { case 9: v = w->kind; break; case 21: v = w->up; break; case 31: v = w->secure ? 2 : 0; break; case 45: v = w->ctx; break; case 3: case 5: case 6: v = 30000; break; default: return fail(12009); }
  if (o == 21 || o == 45) { if (*n < sizeof(uptr)) { *n = sizeof(uptr); return fail(122); } *(uptr *)to = o == 45 ? w->ctx : v; *n = sizeof(uptr); return 1; }
  if (*n < 4) { *n = 4; return fail(122); } *(u32 *)to = v; *n = 4; return 1;
}
int API WinHttpQueryAuthSchemes(u32 h, u32 *a, u32 *b, u32 *c) { return fail(12018); }
int API WinHttpSetCredentials(u32 h, u32 t, u32 s, const wch *u, const wch *p, void *r) { return web(h, 3) ? 1 : fail(6); }
int API WinHttpSetTimeouts(u32 h, int a, int b, int c, int d) { return web(h, 0) ? 1 : fail(6); }
int API WinHttpGetProxyForUrl(u32 h, const wch *u, void *o, void *i) { return fail(12180); }
int API WinHttpGetDefaultProxyConfiguration(uptr *p) { p[0] = 1; p[1] = p[2] = 0; return 1; }
int API WinHttpSetDefaultProxyConfiguration(u32 *p) { return fail(5); }
int API WinHttpGetIEProxyConfigForCurrentUser(uptr *p) { p[0] = p[1] = p[2] = p[3] = 0; return 1; }
int API WinHttpDetectAutoProxyConfigUrl(u32 f, wch **u) { *u = NULL; return fail(12180); }
int API WinHttpCheckPlatform(void) { return 1; }
int API DllMain(u32 h, u32 why, void *r) { return 1; }
