// 드물게 쓰이는 것들: 속성 훑기의 A판, MDI 자식, 프로그램끼리의 옛 대화(DDE)

typedef int (STD *PropA)(u32, char *, u32); typedef int (STD *PropExA)(u32, char *, u32, u32);
typedef struct { PropA f; PropExA g; u32 v; } PropBy;
static int STD prop_a(u32 h, wch *n, u32 v, u32 by) { PropBy *b = (PropBy *)by; char *s = narrow(n); int r = b->f ? b->f(h, s, v) : b->g(h, s, v, b->v); release(s); return r; }
int API EnumPropsA(u32 h, PropA f) { PropBy b = {f}; return EnumPropsExW(h, prop_a, (u32)&b); }
int API EnumPropsExA(u32 h, PropExA f, u32 v) { PropBy b = {NULL, f, v}; return EnumPropsExW(h, prop_a, (u32)&b); }
int API GetKeyNameTextA(int l, char *p, int n) { wch t[40]; if (n <= 0) return 0; GetKeyNameTextW(l, t, MIN(n, 40)); int r = WideCharToMultiByte(0, 0, t, -1, p, n, NULL, NULL); return r ? r - 1 : 0; }
u32 API CreateMDIWindowA(const char *c, const char *n, u32 st, int x, int y, int w, int h, u32 up, u32 inst, u32 v) { return CreateWindowExA(0x40, c, n, st, x, y, w, h, up, 0, inst, (void *)v); }
// from kernel32.dll
u32 K GetModuleFileNameW(u32, wch *, u32);
u32 K GetModuleFileNameA(u32, char *, u32);
// from user32.dll
u32 API GetWindowModuleFileNameW(u32 h, wch *p, u32 n) { return GetModuleFileNameW(GetWindowLongW(h, -6), p, n); }
u32 API GetWindowModuleFileNameA(u32 h, char *p, u32 n) { return GetModuleFileNameA(GetWindowLongW(h, -6), p, n); }
int API EnumDesktopsW(u32 s, int (STD *f)(const wch *, u32), u32 v) { return f(L"Default", v); }
int API EnumDesktopsA(u32 s, int (STD *f)(const char *, u32), u32 v) { return f("Default", v); }
int API EnumWindowStationsW(int (STD *f)(const wch *, u32), u32 v) { return f(L"WinSta0", v); }
int API EnumWindowStationsA(int (STD *f)(const char *, u32), u32 v) { return f("WinSta0", v); }
u32 API GetRawInputDeviceInfoA(u32 d, u32 k, void *p, u32 *n) { return ~0u; }
u32 API GetRawInputDeviceInfoW(u32 d, u32 k, void *p, u32 *n) { return ~0u; }

// 큰 값 둘을 메시지 하나에 실어 보내는 약속. 확인(0x3e4)과 자료(0x3e5), 알림(0x3e2), 실행(0x3e8)만 상자에 담는다
static int boxed(u32 m) { return m == 0x3e2 || m == 0x3e4 || m == 0x3e5 || m == 0x3e7; }
u32 API PackDDElParam(u32 m, u32 lo, u32 hi) { if (m == 0x3e8) return hi; if (!boxed(m)) return hi << 16 | LO(lo); u32 *p = GlobalAlloc(2, 8); p[0] = lo; p[1] = hi; return (u32)p; }
int API UnpackDDElParam(u32 m, u32 v, uptr *lo, uptr *hi) { u32 a = LO(v), b = v >> 16; if (m == 0x3e8) { a = 0; b = v; } else if (boxed(m)) { if (!v) return 0; a = ((u32 *)v)[0]; b = ((u32 *)v)[1]; } if (lo) *lo = a; if (hi) *hi = b; return 1; }
int API FreeDDElParam(u32 m, u32 v) { if (boxed(m)) GlobalFree((void *)v); return 1; }
u32 API ReuseDDElParam(u32 v, u32 from, u32 to, u32 lo, u32 hi) { FreeDDElParam(from, v); return PackDDElParam(to, lo, hi); }

// 대화할 상대 프로그램이 없는 PC. 준비는 되지만 이어지지는 않는다
u32 API DdeInitializeW(u32 *id, void *f, u32 k, u32 r) { if (!*id) *id = 1; return 0; }
u32 API DdeInitializeA(u32 *id, void *f, u32 k, u32 r) { return DdeInitializeW(id, f, k, r); }
int API DdeUninitialize(u32 id) { return 1; }
u32 API DdeGetLastError(u32 id) { return 0x400a; } // 상대가 없음
u32 API DdeCreateStringHandleW(u32 id, const wch *s, int cp) { return GlobalAddAtomW(s); }
u32 API DdeCreateStringHandleA(u32 id, const char *s, int cp) { wch *w = wide(s); u32 a = GlobalAddAtomW(w); release(w); return a; }
int API DdeFreeStringHandle(u32 id, u32 s) { return 1; }
int API DdeKeepStringHandle(u32 id, u32 s) { return 1; }
int API DdeCmpStringHandles(u32 a, u32 b) { return a < b ? -1 : a > b; }
u32 API DdeQueryStringW(u32 id, u32 s, wch *p, u32 n, int cp) { wch t[256]; u32 r = GlobalGetAtomNameW(s, t, 256); if (p) put_text(p, t, n); return r; }
u32 API DdeQueryStringA(u32 id, u32 s, char *p, u32 n, int cp) { wch t[256]; u32 r = GlobalGetAtomNameW(s, t, 256); if (p) WideCharToMultiByte(0, 0, t, -1, p, n, NULL, NULL); return r; }
u32 API DdeNameService(u32 id, u32 a, u32 b, u32 k) { return 1; }
u32 API DdeConnect(u32 id, u32 service, u32 topic, void *c) { return 0; }
u32 API DdeConnectList(u32 id, u32 service, u32 topic, u32 l, void *c) { return 0; }
int API DdeDisconnect(u32 c) { return 0; }
int API DdePostAdvise(u32 id, u32 a, u32 b) { return 1; }
u32 API DdeClientTransaction(void *d, u32 n, u32 c, u32 i, u32 f, u32 t, u32 wait, u32 *r) { return 0; }
u32 API DdeCreateDataHandle(u32 id, const void *p, u32 n, u32 off, u32 i, u32 f, u32 k) { u8 *b = GlobalAlloc(0x40, n + off); if (b && p) memcpy(b + off, p, n); return (u32)b; }
u32 API DdeGetData(u32 h, void *p, u32 n, u32 off) { u32 all = GlobalSize((void *)h); if (off >= all) return 0; n = p ? MIN(n, all - off) : all - off; if (p) memcpy(p, (u8 *)h + off, n); return n; }
u8 *API DdeAccessData(u32 h, u32 *n) { if (n) *n = GlobalSize((void *)h); return (u8 *)h; }
int API DdeUnaccessData(u32 h) { return 1; }
int API DdeFreeDataHandle(u32 h) { GlobalFree((void *)h); return 1; }
u32 API DdeQueryConvInfo(u32 c, u32 id, void *p) { return 0; }
int API DdeSetUserHandle(u32 c, u32 id, u32 v) { return 0; }
int API DdeAbandonTransaction(u32 id, u32 c, u32 t) { return 1; }
int API DdeEnableCallback(u32 id, u32 c, u32 k) { return 0; }
