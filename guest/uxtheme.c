// 창 꾸밈(테마)은 꺼져 있다. 프로그램은 이 답을 듣고 스스로 옛 모양으로 그린다.
#include "guikern.h"
#include "guigdi.h"
#include "gui.h"
#define NO_THEME 0x80070006 /* 테마 손잡이가 아니라는 답 */
#define NONE(name, ...) u32 API name(__VA_ARGS__) { return NO_THEME; }
u32 API OpenThemeData(u32 h, const wch *c) { SetLastError(1168); return 0; }
u32 API OpenThemeDataEx(u32 h, const wch *c, u32 f) { SetLastError(1168); return 0; }
u32 API CloseThemeData(u32 t) { return t ? NO_THEME : 0; }
int API IsThemeActive(void) { return 0; }
int API IsAppThemed(void) { return 0; }
int API IsCompositionActive(void) { return 0; }
u32 API GetThemeAppProperties(void) { return 3; }
void API SetThemeAppProperties(u32 f) {}
u32 API SetWindowTheme(u32 h, const wch *a, const wch *b) { return 0; }
u32 API GetWindowTheme(u32 h) { return 0; }
u32 API EnableThemeDialogTexture(u32 h, u32 f) { return 0; }
int API IsThemeDialogTextureEnabled(u32 h) { return 0; }
u32 API SetWindowThemeAttribute(u32 h, u32 k, void *p, u32 n) { return 0; }
/** 투명한 부품이 바탕을 부모에게 그려 달라고 한다. 테마와 상관없이 되는 일이다. */
u32 API DrawThemeParentBackground(u32 h, u32 dc, const Rect *r) {
  u32 p = GetParent(h), s; Pt o = {0, 0}, old;
  if (!p) return 0;
  MapWindowPoints(h, p, &o, 1); s = SaveDC(dc); OffsetViewportOrgEx(dc, -o.x, -o.y, &old);
  SendMessageW(p, 0x14, dc, 0); SendMessageW(p, 0x318, dc, 4);
  RestoreDC(dc, s);
  return 0;
}
u32 API DrawThemeParentBackgroundEx(u32 h, u32 dc, u32 f, const Rect *r) { return DrawThemeParentBackground(h, dc, r); }
u32 API GetThemeSysColor(u32 t, int i) { return GetSysColor(i); }
u32 API GetThemeSysColorBrush(u32 t, int i) { return CreateSolidBrush(GetSysColor(i)); }
int API GetThemeSysSize(u32 t, int i) { return GetSystemMetrics(i); }
int API GetThemeSysBool(u32 t, int i) { return 0; }
int API IsThemePartDefined(u32 t, int p, int s) { return 0; }
int API IsThemeBackgroundPartiallyTransparent(u32 t, int p, int s) { return 0; }
NONE(DrawThemeBackground, u32 t, u32 dc, int p, int s, const Rect *r, const Rect *c) NONE(DrawThemeBackgroundEx, u32 t, u32 dc, int p, int s, const Rect *r, const void *o)
NONE(DrawThemeText, u32 t, u32 dc, int p, int s, const wch *w, int n, u32 f, u32 g, const Rect *r) NONE(DrawThemeTextEx, u32 t, u32 dc, int p, int s, const wch *w, int n, u32 f, Rect *r, const void *o)
NONE(DrawThemeEdge, u32 t, u32 dc, int p, int s, const Rect *r, u32 e, u32 f, Rect *c) NONE(DrawThemeIcon, u32 t, u32 dc, int p, int s, const Rect *r, u32 l, int i)
NONE(GetThemeBackgroundContentRect, u32 t, u32 dc, int p, int s, const Rect *r, Rect *o) NONE(GetThemeBackgroundExtent, u32 t, u32 dc, int p, int s, const Rect *r, Rect *o) NONE(GetThemeBackgroundRegion, u32 t, u32 dc, int p, int s, const Rect *r, u32 *o)
NONE(GetThemePartSize, u32 t, u32 dc, int p, int s, const Rect *r, int k, Pt *o) NONE(GetThemeTextExtent, u32 t, u32 dc, int p, int s, const wch *w, int n, u32 f, const Rect *r, Rect *o) NONE(GetThemeTextMetrics, u32 t, u32 dc, int p, int s, void *o)
NONE(GetThemeInt, u32 t, int p, int s, int k, int *o) NONE(GetThemeBool, u32 t, int p, int s, int k, int *o) NONE(GetThemeColor, u32 t, int p, int s, int k, u32 *o) NONE(GetThemeMetric, u32 t, u32 dc, int p, int s, int k, int *o) NONE(GetThemeEnumValue, u32 t, int p, int s, int k, int *o)
NONE(GetThemeFont, u32 t, u32 dc, int p, int s, int k, void *o) NONE(GetThemeMargins, u32 t, u32 dc, int p, int s, int k, const Rect *r, void *o) NONE(GetThemePosition, u32 t, int p, int s, int k, Pt *o) NONE(GetThemeRect, u32 t, int p, int s, int k, Rect *o) NONE(GetThemeString, u32 t, int p, int s, int k, wch *o, int n)
NONE(GetThemeSysFont, u32 t, int i, void *o) NONE(GetThemeSysInt, u32 t, int i, int *o) NONE(GetThemeSysString, u32 t, int i, wch *o, int n) NONE(GetThemeTransitionDuration, u32 t, int p, int a, int b, int k, u32 *o) NONE(GetThemeBitmap, u32 t, int p, int s, int k, u32 f, u32 *o)
NONE(HitTestThemeBackground, u32 t, u32 dc, int p, int s, u32 o, const Rect *r, u32 g, Pt at, u16 *c)
u32 API GetCurrentThemeName(wch *f, int n, wch *c, int cn, wch *s, int sn) { return 0x80070490; }
u32 API GetThemeDocumentationProperty(const wch *f, const wch *k, wch *o, int n) { return 0x80070490; }
// 미리 그려 두었다가 한 번에 옮기는 그리기. 뒷그림을 하나 만들어 준다.
typedef struct { u32 dc, mem, bmp, old, *bits; Rect r; } Buf;
u32 API BufferedPaintInit(void) { return 0; }
u32 API BufferedPaintUnInit(void) { return 0; }
Buf *API BeginBufferedPaint(u32 dc, const Rect *r, u32 k, const void *p, uptr *o) {
  int w = r->r - r->l, h = r->b - r->t, info[10] = {40, w, -h, 1 | 32 << 16}; Buf *b = alloc(sizeof *b);
  *o = 0;
  if (w <= 0 || h <= 0) { release(b); return NULL; }
  b->dc = dc; b->r = *r; b->mem = CreateCompatibleDC(dc); b->bmp = CreateDIBSection(0, info, 0, (void **)&b->bits, NULL, 0); b->old = SelectObject(b->mem, b->bmp);
  SetViewportOrgEx(b->mem, -r->l, -r->t, NULL); *o = b->mem;
  return b;
}
u32 API EndBufferedPaint(Buf *b, int show) { if (!b) return 0x80070057; if (show) BitBlt(b->dc, b->r.l, b->r.t, b->r.r - b->r.l, b->r.b - b->r.t, b->mem, b->r.l, b->r.t, 0xcc0020); SelectObject(b->mem, b->old); DeleteObject(b->bmp); DeleteDC(b->mem); release(b); return 0; }
u32 API GetBufferedPaintBits(Buf *b, u32 **o, int *row) { *o = b->bits; *row = b->r.r - b->r.l; return 0; }
u32 API GetBufferedPaintDC(Buf *b) { return b ? b->mem : 0; }
u32 API GetBufferedPaintTargetDC(Buf *b) { return b ? b->dc : 0; }
u32 API GetBufferedPaintTargetRect(Buf *b, Rect *r) { *r = b->r; return 0; }
u32 API BufferedPaintSetAlpha(Buf *b, const Rect *r, u8 a) { Rect all = b->r, c = r ? *r : all; if (cross(&c, &c, &all)) for (int y = c.t; y < c.b; y++) for (int x = c.l; x < c.r; x++) { u32 *p = &b->bits[(y - all.t) * (all.r - all.l) + x - all.l]; *p = *p & 0xffffff | a << 24; } return 0; }
u32 API BufferedPaintClear(Buf *b, const Rect *r) { Rect all = b->r, c = r ? *r : all; if (cross(&c, &c, &all)) for (int y = c.t; y < c.b; y++) memset(&b->bits[(y - all.t) * (all.r - all.l) + c.l - all.l], 0, 4 * (c.r - c.l)); return 0; }
int API BufferedPaintRenderAnimation(u32 h, u32 dc) { return 0; }
u32 API BufferedPaintStopAllAnimations(u32 h) { return 0; }
// ---- 번호로만 부르는 어두운 화면 함수 (uxtheme.def) ----
// 밝은 화면으로 고른 윈도우처럼 답한다.
u32 API OpenNcThemeData(u32 h, const wch *c) { return 0; }
void API RefreshImmersiveColorPolicyState(void) {}
int API GetIsImmersiveColorUsingHighContrast(u32 k) { return 0; }
int API ShouldAppsUseDarkMode(void) { return 0; }
int API ShouldSystemUseDarkMode(void) { return 0; }
int API AllowDarkModeForWindow(u32 h, int on) { return 0; }
int API IsDarkModeAllowedForWindow(u32 h) { return 0; }
static u32 dark_mode;
u32 API SetPreferredAppMode(u32 k) { u32 was = dark_mode; dark_mode = k; return was; }
int API IsDarkModeAllowedForApp(void) { return dark_mode == 1 || dark_mode == 2; }
void API FlushMenuThemes(void) {}
int API DllMain(void *h, u32 why, void *r) { return 1; }
