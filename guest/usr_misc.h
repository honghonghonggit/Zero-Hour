// 커서 깜빡이, MDI, 글자 바꾸기, 나머지

static struct { u32 h, bmp; int w, hh, x, y, on, hide; } caret;
static void caret_flip(void) { Wnd *w = W(caret.h); if (!w || !seen(w)) return; u32 dc = get_dc(w, 0, 2 | 0x10); PatBlt(dc, caret.x, caret.y, caret.w, caret.hh, 0x550009); release_dc(dc); caret.on = !caret.on; }
/** 그 창에 그리기 전에 깜빡이를 잠시 지운다. NULL이면 다시 켤 준비를 한다 */
static void caret_gone(Wnd *w) { if (w && w->h == caret.h && caret.on) caret_flip(); }
static void STD caret_tick(u32 h, u32 m, u32 id, u32 t) { if (caret.h == h && caret.hide <= 0) caret_flip(); }
int API DestroyCaret(void) { if (!caret.h) return 0; if (caret.on) caret_flip(); kill(caret.h, 0xfffc, 1); caret.h = 0; return 1; }
int API CreateCaret(u32 h, u32 b, int w, int hh) { DestroyCaret(); if (b > 1) { int iw, ih; bmp_size(b, &iw, &ih); w = iw; hh = ih; } caret.h = h; caret.w = w ? w : 1; caret.hh = hh ? hh : 1; caret.x = caret.y = 0; caret.hide = 1; caret.on = 0; add_timer(h, 0xfffc, 530, (u32)caret_tick, 1); return 1; }
int API SetCaretPos(int x, int y) { if (!caret.h) return 0; if (x == caret.x && y == caret.y) return 1; int on = caret.on; if (on) caret_flip(); caret.x = x; caret.y = y; if (caret.hide <= 0) { if (!caret.on) caret_flip(); add_timer(caret.h, 0xfffc, 530, (u32)caret_tick, 1); } return 1; }
int API GetCaretPos(Pt *p) { *p = (Pt){caret.x, caret.y}; return 1; }
int API ShowCaret(u32 h) { if (!caret.h || h && h != caret.h) return 0; if (--caret.hide <= 0) { caret.hide = 0; if (!caret.on) caret_flip(); } return 1; }
int API HideCaret(u32 h) { if (!caret.h || h && h != caret.h) return 0; if (caret.on) caret_flip(); caret.hide++; return 1; }
u32 API GetCaretBlinkTime(void) { return 530; }
int API SetCaretBlinkTime(u32 t) { return 1; }

// ---- MDI: 큰 창 안의 작은 창들 ----

typedef struct { u32 active, winmenu, first; int count, next; } Mdi;
#define MD(w) (*(Mdi **)(w)->extra)
typedef struct { uptr cls, name, inst; int x, y, cx, cy; u32 style; uptr more; } MdiNew; // MDICREATESTRUCT
static void mdi_activate(Wnd *w, u32 to) { Mdi *d = MD(w); u32 o = d->active; if (o == to) return; d->active = to; if (o && W(o)) { SendMessageW(o, 0x86, 0, 0); SendMessageW(o, 0x222, o, to); } if (to && W(to)) { SetWindowPos(to, 0, 0, 0, 0, 0, 0x13); SendMessageW(to, 0x86, 1, 0); SendMessageW(to, 0x222, o, to); if (o && W(o) && W(o)->style & S_MAX && !(W(to)->style & S_MAX)) ShowWindow(to, 3); SetFocus(w->h); } }
static u32 STD mdi_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0; Mdi *d = MD(w); if (!d && m != 0x81) return DefWindowProcW(h, m, a, b);
  switch (m) {
    case 0x81: d = MD(w) = alloc(sizeof *d); return DefWindowProcW(h, m, a, b);
    case 1: { struct { uptr menu; u32 first; } *cc = (void *)((Create *)b)->param; if (cc) { d->winmenu = cc->menu; d->first = cc->first; } d->next = d->first; w->style |= S_KIDS; return 0; }
    case 0x82: release(d); MD(w) = NULL; break;
    case 7: if (d->active) SetFocus(d->active); return 0;
    case 0x220: { MdiNew *c = (MdiNew *)b; int k = d->count++ % 8, cw = w->cli.r - w->cli.l, ch = w->cli.b - w->cli.t; int x = c->x, y = c->y, cx = c->cx, cy = c->cy; if (x == (int)0x80000000) { x = k * 24; y = k * 24; } if (cx == (int)0x80000000 || !cx) cx = cw * 3 / 4; if (cy == (int)0x80000000 || !cy) cy = ch * 3 / 4; int big = d->active && W(d->active) && W(d->active)->style & S_MAX || c->style & S_MAX;
      u32 n = CreateWindowExW(E_MDI, (wch *)c->cls, (wch *)c->name, (c->style | S_CHILD | S_CAP | S_SYS | S_THICK | S_MINBOX | S_MAXBOX | S_SIBS) & ~(S_MAX | S_VIS), x, y, cx, cy, h, d->next++, c->inst, (void *)b); if (n) { ShowWindow(n, big ? 3 : 5); mdi_activate(w, n); } return n; }
    case 0x221: if (W(a)) { u32 n = 0; for (Wnd *c = w->child; c; c = c->next) if (c->h != a && c->style & S_VIS) { n = c->h; break; } if (d->active == a) mdi_activate(w, n); DestroyWindow(a); } return 0;
    case 0x222: mdi_activate(w, a); return 0;
    case 0x223: ShowWindow(a, 9); return 0; case 0x225: ShowWindow(a, 3); return 0;
    case 0x224: { Wnd *c = w->child; int back = b; if (c) { Wnd *n = c; while (n->next) n = n->next; if (!back && c != n) { u32 f = c->h; SetWindowPos(f, 1, 0, 0, 0, 0, 0x13); mdi_activate(w, w->child->h); } else mdi_activate(w, n->h); } return 0; }
    case 0x226: case 0x227: { int n = 0, i = 0, cw = w->cli.r - w->cli.l, ch = w->cli.b - w->cli.t; u32 v[64]; for (Wnd *c = w->child; c && n < 64; c = c->next) if ((c->style & (S_VIS | S_MIN)) == S_VIS) v[n++] = c->h; if (!n) return 1; if (m == 0x227) for (i = n - 1; i >= 0; i--) { int k = n - 1 - i; ShowWindow(v[i], 9); SetWindowPos(v[i], 0, k * 24, k * 24, cw * 3 / 4, ch * 3 / 4, 0x14); } else { int co = 1; while (co * co < n) co++; int ro = (n + co - 1) / co; if (a & 1) { int t = co; co = ro; ro = t; } for (i = 0; i < n; i++) { ShowWindow(v[i], 9); SetWindowPos(v[i], 0, i % co * cw / co, i / co * ch / ro, cw / co, ch / ro, 0x14); } } return 1; }
    case 0x229: if (b) *(int *)b = d->active && W(d->active) && W(d->active)->style & S_MAX ? 1 : 0; return d->active;
    case 0x230: { u32 f = HW(w->parent), o = W(f)->menu; if (a) SetMenu(f, a); if (b) d->winmenu = b; return o; } case 0x234: return 0;
    case 5: for (Wnd *c = w->child; c; c = c->next) if (c->style & S_MAX) { int v[10]; min_max(c, v); SetWindowPos(c->h, 0, v[4], v[5], v[2], v[3], 0x14); } return 0;
  }
  return DefWindowProcW(h, m, a, b);
}
static u32 mdi_child(Wnd *w, u32 m, u32 a, u32 b) {
  Wnd *c = w->parent;
  switch (m) { case 0x10: SendMessageW(c->h, 0x221, w->h, 0); return 0; case 0x21: case 7: if (MD(c)) mdi_activate(c, w->h); break; case 0x112: if ((a & 0xfff0) == 0xf060) { SendMessageW(w->h, 0x10, 0, 0); return 0; } break; case 0x24: { int *v = (int *)b; int f = frame(w->style, w->ex); v[2] = c->cli.r - c->cli.l + 2 * f; v[3] = c->cli.b - c->cli.t + 2 * f; v[4] = v[5] = -f; return 0; } }
  return def_proc(w, m, a, b);
}
uptr API DefMDIChildProcW(u32 h, u32 m, uptr a, uptr b) { Wnd *w = W(h); return w ? WIDE(mdi_child(w, m, a, b)) : 0; }
static u32 STD mdi_w(u32 h, u32 m, u32 a, u32 b) { Wnd *w = W(h); return w ? mdi_child(w, m, a, b) : 0; }
uptr API DefMDIChildProcA(u32 h, u32 m, uptr a, uptr b) { Wnd *w = W(h); return w ? convert_call(w, (u32)mdi_w, 0, 1, h, m, a, b) : 0; }
uptr API DefFrameProcW(u32 h, u32 cl, u32 m, uptr a, uptr b) {
  Wnd *w = W(h), *c = cl ? W(cl) : NULL; if (!w) return 0;
  if (c) switch (m) { case 5: { u32 r = def_proc(w, m, a, b); MoveWindow(cl, 0, 0, LO(b), HI(b), 1); return r; } case 7: SetFocus(cl); return 0; case 0x86: if (MD(c)->active) SendMessageW(MD(c)->active, 0x86, a, 0); break; case 0x111: { int id = LO(a); if (id >= (int)MD(c)->first && !b) for (Wnd *k = c->child; k; k = k->next) if (k->id == (u32)id) { mdi_activate(c, k->h); return 0; } break; } }
  return def_proc(w, m, a, b);
}
uptr API DefFrameProcA(u32 h, u32 cl, u32 m, uptr a, uptr b) { return m == 0xc ? SetWindowTextA(h, (char *)b) : m == 0x81 ? DefWindowProcA(h, m, a, b) : DefFrameProcW(h, cl, m, a, b); }
u32 API CreateMDIWindowW(const wch *c, const wch *n, u32 st, int x, int y, int cx, int cy, u32 cl, u32 inst, u32 p) { MdiNew v = {(u32)c, (u32)n, inst, x, y, cx, cy, st, p}; return SendMessageW(cl, 0x220, 0, (u32)&v); }
int API TranslateMDISysAccel(u32 cl, Msg *m) { if (!W(cl) || m->m != 0x100 || !(keys[17] & 0x80)) return 0; if (m->w == 9 || m->w == 0x75) { SendMessageW(cl, 0x224, 0, keys[16] >> 7); return 1; } if (m->w == 0x73 && MD(W(cl))->active) { SendMessageW(MD(W(cl))->active, 0x112, 0xf060, 0); return 1; } return 0; }
u16 API TileWindows(u32 h, u32 how, const Rect *r, u32 n, const u32 *k) { return 0; }
u16 API CascadeWindows(u32 h, u32 how, const Rect *r, u32 n, const u32 *k) { return 0; }
u32 API ArrangeIconicWindows(u32 h) { return 0; }

// ---- 글자 ----

static void map(wch *s, int n, int up) { LCMapStringW(0x409, up ? 0x200 : 0x100, s, n, s, n); }
wch *API CharUpperW(wch *s) { if (IS_ID(s)) { wch c = (u32)s; map(&c, 1, 1); return (wch *)(u32)c; } map(s, lenw(s), 1); return s; }
wch *API CharLowerW(wch *s) { if (IS_ID(s)) { wch c = (u32)s; map(&c, 1, 0); return (wch *)(u32)c; } map(s, lenw(s), 0); return s; }
u32 API CharUpperBuffW(wch *s, u32 n) { map(s, n, 1); return n; }
u32 API CharLowerBuffW(wch *s, u32 n) { map(s, n, 0); return n; }
static u8 map_a(u8 c, int up) { if (up ? c >= 'a' && c <= 'z' || c >= 0xe0 && c != 0xf7 && c != 0xff : 0) return c - 32; if (!up && (c >= 'A' && c <= 'Z' || c >= 0xc0 && c < 0xdf && c != 0xd7)) return c + 32; return c; }
char *API CharUpperA(char *s) { if (IS_ID(s)) return (char *)(u32)map_a((u32)s, 1); for (u8 *p = (u8 *)s; *p; p++) *p = map_a(*p, 1); return s; }
char *API CharLowerA(char *s) { if (IS_ID(s)) return (char *)(u32)map_a((u32)s, 0); for (u8 *p = (u8 *)s; *p; p++) *p = map_a(*p, 0); return s; }
u32 API CharUpperBuffA(u8 *s, u32 n) { for (u32 i = 0; i < n; i++) s[i] = map_a(s[i], 1); return n; }
u32 API CharLowerBuffA(u8 *s, u32 n) { for (u32 i = 0; i < n; i++) s[i] = map_a(s[i], 0); return n; }
wch *API CharNextW(const wch *s) { return (wch *)(*s ? s + 1 : s); }
wch *API CharPrevW(const wch *a, const wch *s) { return (wch *)(s > a ? s - 1 : a); }
char *API CharNextA(const char *s) { return (char *)(*s ? s + 1 : s); }
char *API CharPrevA(const char *a, const char *s) { return (char *)(s > a ? s - 1 : a); }
char *API CharNextExA(u16 cp, const char *s, u32 f) { return CharNextA(s); }
char *API CharPrevExA(u16 cp, const char *a, const char *s, u32 f) { return CharPrevA(a, s); }
static u16 ctype(wch c) { u16 t = 0; GetStringTypeW(1, &c, 1, &t); return t; }
int API IsCharAlphaW(wch c) { return !!(ctype(c) & 0x100); }
int API IsCharAlphaNumericW(wch c) { return !!(ctype(c) & 0x104); }
int API IsCharUpperW(wch c) { return !!(ctype(c) & 1); }
int API IsCharLowerW(wch c) { return !!(ctype(c) & 2); }
int API IsCharAlphaA(u8 c) { return IsCharAlphaW(c); }
int API IsCharAlphaNumericA(u8 c) { return IsCharAlphaNumericW(c); }
int API IsCharUpperA(u8 c) { return IsCharUpperW(c); }
int API IsCharLowerA(u8 c) { return IsCharLowerW(c); }
int API CharToOemA(const char *s, char *d) { while ((*d++ = *s++)); return 1; }
int API OemToCharA(const char *s, char *d) { while ((*d++ = *s++)); return 1; }
int API CharToOemBuffA(const char *s, char *d, u32 n) { memmove(d, s, n); return 1; }
int API OemToCharBuffA(const char *s, char *d, u32 n) { memmove(d, s, n); return 1; }
int API CharToOemW(const wch *s, char *d) { WideCharToMultiByte(1, 0, s, -1, d, 2 * lenw(s) + 2, NULL, NULL); return 1; }
int API OemToCharW(const char *s, wch *d) { MultiByteToWideChar(1, 0, s, -1, d, lena(s) + 1); return 1; }
int API CharToOemBuffW(const wch *s, char *d, u32 n) { WideCharToMultiByte(1, 0, s, n, d, 2 * n, NULL, NULL); return 1; }
int API OemToCharBuffW(const char *s, wch *d, u32 n) { MultiByteToWideChar(1, 0, s, n, d, n); return 1; }
u32 API OemKeyScan(u16 c) { return -1; }
int API wvsprintfW(wch *d, const wch *f, va_list v) { Out o = {.w = d, .cap = 1023}; format_text(&o, f, 1, v); int n = MIN(o.n, 1023); d[n] = 0; return n; }
int API wvsprintfA(char *d, const char *f, va_list v) { Out o = {.b = d, .cap = 1023}; format_text(&o, f, 0, v); int n = MIN(o.n, 1023); d[n] = 0; return n; }
int X wsprintfW(wch *d, const wch *f, ...) { va_list v; va_start(v, f); int n = wvsprintfW(d, f, v); va_end(v); return n; }
int X wsprintfA(char *d, const char *f, ...) { va_list v; va_start(v, f); int n = wvsprintfA(d, f, v); va_end(v); return n; }

// ---- 나머지 ----

// MSGBOXPARAMS는 모든 칸이 한 칸(uptr)씩 차지해서 두 비트 수의 순서가 같다
int API MessageBoxIndirectW(const uptr *p) { wch t[512], c[128]; if (IS_ID((u32)p[3])) LoadStringW(p[2], p[3], t, 512); if (p[4] && IS_ID((u32)p[4])) LoadStringW(p[2], p[4], c, 128); return MessageBoxW(p[1], IS_ID((u32)p[3]) ? t : (wch *)(u32)p[3], !p[4] ? L"Error" : IS_ID((u32)p[4]) ? c : (wch *)(u32)p[4], p[5]); }
int API MessageBoxIndirectA(const uptr *p) { wch t[512], c[128], *x = t, *y = c; if (IS_ID((u32)p[3])) LoadStringW(p[2], p[3], t, 512); else x = wide((char *)(u32)p[3]); if (!p[4]) y = L"Error"; else if (IS_ID((u32)p[4])) LoadStringW(p[2], p[4], c, 128); else y = wide((char *)(u32)p[4]); return MessageBoxW(p[1], x, y, p[5]); }
u32 API GetProcessWindowStation(void) { return 0x3c; }
u32 API GetThreadDesktop(u32 t) { return 0x40; }
u32 API OpenInputDesktop(u32 f, int i, u32 a) { return 0x40; }
u32 API OpenDesktopW(const wch *n, u32 f, int i, u32 a) { return 0x40; }
u32 API OpenWindowStationW(const wch *n, int i, u32 a) { return 0x3c; }
int API CloseDesktop(u32 h) { return 1; }
int API CloseWindowStation(u32 h) { return 1; }
int API SetProcessWindowStation(u32 h) { return 1; }
int API SetThreadDesktop(u32 h) { return 1; }
int API SwitchDesktop(u32 h) { return 1; }
int API GetUserObjectInformationW(u32 h, int i, void *p, u32 n, u32 *need) { if (i == 2) { const wch *s = h == 0x40 ? L"Default" : L"WinSta0"; u32 k = 2 * lenw(s) + 2; if (need) *need = k; if (n < k) { SetLastError(122); return 0; } memcpy(p, s, k); return 1; } if (i == 1 && n >= 12) { u32 *f = p; f[0] = 0; f[1] = 0; f[2] = 1; if (need) *need = 12; return 1; } return 0; }
int API GetUserObjectInformationA(u32 h, int i, void *p, u32 n, u32 *need) { if (i == 1) return GetUserObjectInformationW(h, i, p, n, need); const char *s = h == 0x40 ? "Default" : "WinSta0"; if (need) *need = 8; if (n < 8) return 0; memcpy(p, s, 8); return 1; }
u32 API GetGuiResources(u32 p, u32 f) { return 20; }
int API ExitWindowsEx(u32 f, u32 r) { SetLastError(1314); return 0; }
int API LockWorkStation(void) { return 0; }
int API EndTask(u32 h, int a, int f) { return 0; }
int API WinHelpW(u32 h, const wch *n, u32 c, u32 d) { return 1; }
int API WinHelpA(u32 h, const char *n, u32 c, u32 d) { return 1; }
int API SetWindowContextHelpId(u32 h, u32 i) { return 1; }
u32 API GetWindowContextHelpId(u32 h) { return 0; }
int API AnimateWindow(u32 h, u32 t, u32 f) { ShowWindow(h, f & 0x10000 ? 0 : 5); return 1; }
int API SetLayeredWindowAttributes(u32 h, u32 c, u8 a, u32 f) { return 1; }
int API GetLayeredWindowAttributes(u32 h, u32 *c, u8 *a, u32 *f) { return 0; }
int API UpdateLayeredWindow(u32 h, u32 dc, Pt *p, Pt *s, u32 sdc, Pt *sp, u32 c, void *b, u32 f) { if (sdc && s) { WND(w, h, 0); Pt o = p ? *p : (Pt){w->win.l, w->win.t}; SetWindowPos(h, 0, o.x, o.y, s->x, s->y, 0x14); u32 d = GetWindowDC(h); BitBlt(d, 0, 0, s->x, s->y, sdc, sp ? sp->x : 0, sp ? sp->y : 0, 0xcc0020); ReleaseDC(h, d); } return 1; }
int API PrintWindow(u32 h, u32 dc, u32 f) { WND(w, h, 0); u32 s = GetWindowDC(h); BitBlt(dc, 0, 0, w->win.r - w->win.l, w->win.b - w->win.t, s, 0, 0, 0xcc0020); ReleaseDC(h, s); return 1; }
int API PaintDesktop(u32 dc) { return 1; }
u32 API GetLastActivePopup(u32 h) { WND(w, h, h); for (Wnd *o = desk->child; o; o = o->next) if (o->owner == w && o->style & S_VIS) return o->h; return h; }
int API RegisterShellHookWindow(u32 h) { return 1; }
int API DeregisterShellHookWindow(u32 h) { return 1; }
u32 API RegisterDeviceNotificationW(u32 h, void *p, u32 f) { return 0x100; }
int API UnregisterDeviceNotification(u32 h) { return 1; }
int API RegisterRawInputDevices(const void *p, u32 n, u32 s) { return 1; }
u32 API GetRawInputData(u32 h, u32 c, void *p, u32 *n, u32 s) { return -1; }
u32 API GetRawInputDeviceList(void *p, u32 *n, u32 s) { *n = 0; return 0; }
int API IsGUIThread(int c) { return 1; }
int API UserHandleGrantAccess(u32 h, u32 j, int g) { return 1; }
int API DisableProcessWindowsGhosting(void) { return 1; }
int API ChangeWindowMessageFilter(u32 m, u32 f) { return 1; }
int API ChangeWindowMessageFilterEx(u32 h, u32 m, u32 a, void *p) { return 1; }
int API RegisterTouchWindow(u32 h, u32 f) { return 0; }
int API ShutdownBlockReasonCreate(u32 h, const wch *s) { return 1; }
int API ShutdownBlockReasonDestroy(u32 h) { return 1; }
u32 API GetDpiForWindow(u32 h) { return 96; }
u32 API GetDpiForSystem(void) { return 96; }
u32 API PrivateExtractIconsW(const wch *f, int i, int cx, int cy, u32 *h, u32 *id, u32 n, u32 fl) { return 0; }

// ---- 화면 배율(DPI). 가짜 PC의 화면은 언제나 96이다. ----
// 배율을 넘겨받는 함수들. 창 그림의 치수는 배율에 비례한다.
int API GetSystemMetrics(int);
int API AdjustWindowRectEx(Rect *, u32, int, u32);
int API SystemParametersInfoW(u32, u32, void *, u32);
u32 API GetSystemDpiForProcess(uptr p) { return 96; }
int API GetSystemMetricsForDpi(int i, u32 dpi) {
  // 화면의 크기나 단추 수처럼 배율과 상관없는 것은 그대로 둔다
  static const u8 SCALED[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 21, 30, 31, 32, 33, 34, 35, 38, 39, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 57, 58, 71, 72, 92};
  int v = GetSystemMetrics(i);
  for (u32 k = 0; k < sizeof SCALED; k++) if (SCALED[k] == i) return MulDiv(v, dpi, 96);
  return v;
}
int API AdjustWindowRectExForDpi(Rect *r, u32 st, int menu, u32 ex, u32 dpi) {
  Rect e = {0};
  if (!AdjustWindowRectEx(&e, st, menu, ex)) return 0;
  r->l += MulDiv(e.l, dpi, 96); r->t += MulDiv(e.t, dpi, 96); r->r += MulDiv(e.r, dpi, 96); r->b += MulDiv(e.b, dpi, 96);
  return 1;
}
int API SystemParametersInfoForDpi(u32 a, u32 u, void *p, u32 f, u32 dpi) {
  // 창과 글꼴의 치수(29), 아이콘(2d), 아이콘 글꼴(1f)만 된다
  if (a != 0x29 && a != 0x2d && a != 0x1f) { SetLastError(87); return 0; }
  if (!SystemParametersInfoW(a, u, p, 0)) return 0;
  if (dpi == 96 || a != 0x29) return 1;
  int *v = p; // 숫자 다섯, 글꼴, 숫자 둘, 글꼴, 숫자 둘, 글꼴 셋. 글꼴은 높이만 바꾼다
  static const u8 AT[] = {1, 2, 3, 4, 5, 6, 29, 30, 31, 54, 55, 56, 79, 102};
  for (u32 i = 0; i < sizeof AT; i++) v[AT[i]] = MulDiv(v[AT[i]], dpi, 96);
  return 1;
}
// 배율을 얼마나 아는 프로그램인지. -1 모름, -2 시스템, -3과 -4 화면마다, -5 모르지만 글자만 또렷하게
static int aware = 1;
static int level_of(uptr c) { int v = (int)c; return v <= -1 && v >= -5 ? (int[]){0, 1, 2, 2, 0}[-1 - v] : v >= 0x10 && v <= 0x12 ? v - 0x10 : -1; }
uptr API GetThreadDpiAwarenessContext(void) { return 0x10 + aware; }
uptr API GetWindowDpiAwarenessContext(u32 h) { return IsWindow(h) ? 0x10 + aware : 0; }
uptr API SetThreadDpiAwarenessContext(uptr c) { int l = level_of(c), was = aware; if (l < 0) { SetLastError(87); return 0; } aware = l; return 0x10 + was; }
int API SetProcessDpiAwarenessContext(uptr c) { int l = level_of(c); if (l < 0) { SetLastError(87); return 0; } aware = l; return 1; }
int API IsValidDpiAwarenessContext(uptr c) { return level_of(c) >= 0; }
int API GetAwarenessFromDpiAwarenessContext(uptr c) { return level_of(c); }
int API AreDpiAwarenessContextsEqual(uptr a, uptr b) { return level_of(a) >= 0 && level_of(a) == level_of(b); }
u32 API GetDpiFromDpiAwarenessContext(uptr c) { int l = level_of(c); return l < 0 || l == 2 ? 0 : 96; }
int API EnableNonClientDpiScaling(u32 h) { return 1; }
int API LogicalToPhysicalPointForPerMonitorDPI(u32 h, Pt *p) { return 1; }
int API PhysicalToLogicalPointForPerMonitorDPI(u32 h, Pt *p) { return 1; }
int API InheritWindowMonitor(u32 h, u32 from) { return 1; }
