// urlmon.dll 가운데 주소 하나를 파일로 내려받기. 나머지는 본체(win/absent.rs)가 "없다"고 답한다.
#include "win.h"
// from kernel32.dll
u32 K CreateFileW(const wch *, u32, u32, void *, u32, u32, u32);
int K WriteFile(u32, const void *, u32, u32 *, void *);
int K CloseHandle(u32);
u32 K GetTempPathW(u32, wch *);
u32 K GetTempFileNameW(const wch *, const wch *, u32, wch *);
int K MultiByteToWideChar(u32, u32, const char *, int, wch *, int);
int K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, void *, void *);
// from wininet.dll
u32 K InternetOpenW(const wch *, u32, const wch *, const wch *, u32);
u32 K InternetOpenUrlW(u32, const wch *, const wch *, int, u32, u32);
int K InternetReadFile(u32, void *, u32, u32 *);
int K InternetCloseHandle(u32);
int K HttpQueryInfoW(u32, u32, void *, u32 *, u32 *);

static const wch AGENT[] = {'M', 'o', 'z', 'i', 'l', 'l', 'a', '/', '4', '.', '0', 0};
static u32 fetch(const wch *url, const wch *to) {
  u32 r = 0x800c0005, n, code = 0, k = 4, web = InternetOpenW(AGENT, 0, NULL, NULL, 0), h = InternetOpenUrlW(web, url, NULL, 0, 0, 0);
  if (h && (!HttpQueryInfoW(h, 0x20000013, &code, &k, NULL) || code < 400)) {
    u32 f = CreateFileW(to, 0x40000000, 0, NULL, 2, 0x80, 0); u8 b[4096]; r = 0x800c000b;
    if (f != -1) { while (InternetReadFile(h, b, sizeof b, &n) && n) WriteFile(f, b, n, &k, NULL); CloseHandle(f); r = 0; }
  }
  if (h) InternetCloseHandle(h); InternetCloseHandle(web); return r;
}
u32 API URLDownloadToFileW(void *o, const wch *url, const wch *to, u32 r, void *cb) { return fetch(url, to); }
u32 API URLDownloadToFileA(void *o, const char *url, const char *to, u32 r, void *cb) { wch u[2084], t[260]; MultiByteToWideChar(0, 0, url, -1, u, 2084); MultiByteToWideChar(0, 0, to, -1, t, 260); return fetch(u, t); }
u32 API URLDownloadToCacheFileW(void *o, const wch *url, wch *to, u32 n, u32 r, void *cb) { wch d[260], t[260]; GetTempPathW(260, d); GetTempFileNameW(d, (wch[]){'u', 'r', 'l', 0}, 0, t); u32 k = fetch(url, t), i = 0; while (i < n && (to[i] = t[i])) i++; return k; }
u32 API URLDownloadToCacheFileA(void *o, const char *url, char *to, u32 n, u32 r, void *cb) { wch u[2084], t[260]; MultiByteToWideChar(0, 0, url, -1, u, 2084); r = URLDownloadToCacheFileW(o, u, t, 260, 0, cb); WideCharToMultiByte(0, 0, t, -1, to, n, NULL, NULL); return r; }
int API DllMain(u32 h, u32 why, void *r) { return 1; }
