// 윈도우 프로그램이 흔히 쓰는 부품: 그림 모음, 도구 모음, 상태 줄, 탭, 목록, 트리 들.
// 모양은 user32.c와 같은 결로 직접 그린다. 바깥에서는 메시지로만 다루므로 메시지의 뜻과 구조체 모양을 진짜와 맞춘다.
#include "guikern.h"
#include "guigdi.h"
#include "gui.h"
#include "shape.h"
#include "draw.h"
enum { CHILD = 0x40000000, VISIBLE = 0x10000000, OFF = 0x08000000, TABSTOP = 0x10000, BORDER = 0x800000 };

static u32 self;
static u32 face;     // 기본 글꼴
static u32 bold;
static wch *const CALL = (wch *)(uptr)~0u; // 글자를 그때그때 물어보라는 표시

/** 모든 부품의 앞부분 */
typedef struct { u32 h, parent, font; int uni, quiet; } Base;
static void *me(u32 h) { return (void *)GetWindowLongW(h, 0); }
static u32 style(u32 h) { return GetWindowLongW(h, -16); }
static void *begin(u32 h, u32 b, u32 size) {
  Base *p = alloc(size); Create *c = (Create *)b;
  p->h = h; p->parent = GetParent(h) ? GetParent(h) : c->parent; p->font = face;
  p->uni = p->parent ? SendMessageW(p->parent, 0x55, h, 3) == 2 : 1;
  SetWindowLongW(h, 0, (u32)p);
  return p;
}
static void dirty(u32 h) { InvalidateRect(h, NULL, 0); }
#ifdef _WIN64
#include "cc_wide.h"
#else
#define DOOR(f) f
#define NOTE_AS(s)
#define say SendMessageW // 우리 부품의 메시지를 구조체와 함께 보낼 때
#define KEEP(to, p)
#define FULL(g) (g)->raw
#define RAW struct {} // 자리를 차지하지 않는다
#define note(to, id, n, bare) SendMessageW(to, 0x4e, id, (u32)(n))
#endif
static u32 tell(void *p, int code, void *n) { Base *b = p; u32 *t = n, own[3]; if (!t) t = own; t[0] = b->h; t[1] = GetWindowLongW(b->h, -12); t[2] = code; return note(b->parent, t[1], t, !n); }
/** 바뀐 글자나 A 글자를 언제나 새로 만든 W 글자로 */
static wch *take_text(const void *p, int uni) { return !p ? NULL : p == CALL ? CALL : uni ? copy_of(p) : wide(p); }
static void drop(wch *s) { if (s != CALL) release(s); }
static int give_text(void *d, const wch *s, int cap, int uni) { if (!s) s = L""; if (cap > 0 && d) { if (uni) put_text(d, s, cap); else { char *a = narrow(s); int i = 0; for (; a[i] && i < cap - 1; i++) ((char *)d)[i] = a[i]; ((char *)d)[i] = 0; release(a); } } return lenw(s); }
static int text_w(u32 font, const wch *s) { u32 dc = GetDC(0), o = SelectObject(dc, font); Pt z = {0}; GetTextExtentPoint32W(dc, s, lenw(s), &z); SelectObject(dc, o); ReleaseDC(0, dc); return z.x; }
static int font_h(u32 font) { u32 dc = GetDC(0), o = SelectObject(dc, font); int tm[15]; GetTextMetricsW(dc, tm); SelectObject(dc, o); ReleaseDC(0, dc); return tm[0]; }
static u32 key_mods(void) { return (GetKeyState(16) < 0 ? 4 : 0) | (GetKeyState(17) < 0 ? 8 : 0); }
/** 깜빡이지 않게 딴 데 그렸다가 한 번에 옮긴다 */
typedef struct { u32 to, dc, bmp, old; Rect r, rc; Paint ps; int real; } Buf;
static u32 buf_begin(Buf *b, u32 h, u32 a) {
  b->real = !a; b->to = a ? a : BeginPaint(h, &b->ps); GetClientRect(h, &b->r);
  if (a) b->rc = b->r; else b->rc = b->ps.rc;
  int w = MAX(1, b->rc.r - b->rc.l), hh = MAX(1, b->rc.b - b->rc.t);
  b->dc = CreateCompatibleDC(b->to); b->bmp = CreateCompatibleBitmap(b->to, w, hh); b->old = SelectObject(b->dc, b->bmp); SetViewportOrgEx(b->dc, -b->rc.l, -b->rc.t, NULL);
  return b->dc;
}
static void buf_end(Buf *b, u32 h) { SetViewportOrgEx(b->dc, 0, 0, NULL); BitBlt(b->to, b->rc.l, b->rc.t, b->rc.r - b->rc.l, b->rc.b - b->rc.t, b->dc, 0, 0, 0xcc0020); SelectObject(b->dc, b->old); DeleteDC(b->dc); DeleteObject(b->bmp); if (b->real) EndPaint(h, &b->ps); }
static u32 parent_fill(Base *p, u32 dc, Rect r) { u32 b = SendMessageW(p->parent, 0x138, dc, p->h); if (GetObjectType(b) != 2) b = GetSysColorBrush(15); FillRect(dc, &r, b); return b; }
static void reg(const wch *n, void *proc, u32 st, int cur) { ClassW c = {sizeof c, st | 0x4008, proc, 0, 16, self, 0, LoadCursorW(0, (wch *)cur), 0, NULL, n, 0}; RegisterClassExW(&c); }

typedef uptr (STD *SubFn)(u32, u32, uptr, uptr, uptr, uptr);
uptr API DefSubclassProc(u32 h, u32 m, uptr a, uptr b);
int API SetWindowSubclass(u32 h, void *f, u32 id, uptr data);
int API RemoveWindowSubclass(u32 h, void *f, u32 id);
#include "cc_image.h"
#include "cc_bars.h"
#include "cc_list.h"
#include "cc_tree.h"
#include "cc_misc.h"

int API InitCommonControlsEx(const u32 *p) { return 1; }
void API InitCommonControls(void) {}
int API DllMain(u32 h, u32 why, void *r) {
  if (why != 1) return 1;
  self = h;
  struct { int h, w, e, o, wt; u8 b[8]; wch f[32]; } lf = {-12, 0, 0, 0, 400, {0}, L"Tahoma"};
  face = CreateFontIndirectW(&lf); lf.wt = 700; bold = CreateFontIndirectW(&lf);
  reg(L"ToolbarWindow32", DOOR(bar_proc), 0, 32512); reg(L"msctls_statusbar32", status_proc, 3, 32512); reg(L"SysTabControl32", DOOR(tab_proc), 3, 32512);
  reg(L"SysHeader32", DOOR(head_proc), 0, 32512); reg(L"msctls_updown32", updown_proc, 3, 32512); reg(L"msctls_progress32", progress_proc, 3, 32512);
  reg(L"msctls_trackbar32", track_proc, 3, 32512); reg(L"tooltips_class32", DOOR(tip_proc), 0x800, 32512); reg(L"ReBarWindow32", DOOR(rebar_proc), 0, 32512);
  reg(L"SysListView32", DOOR(lv_proc), 0, 32512); reg(L"SysTreeView32", DOOR(tv_proc), 0, 32512);
  reg(L"ComboBoxEx32", DOOR(comboex_proc), 0, 32512); reg(L"SysPager", pager_proc, 0, 32512); reg(L"SysLink", link_proc, 3, 32649); reg(L"SysAnimate32", plain_proc, 3, 32512);
  reg(L"msctls_hotkey32", hotkey_proc, 3, 32512); reg(L"SysIPAddress32", ip_proc, 3, 32513); reg(L"SysDateTimePick32", date_proc, 3, 32512); reg(L"SysMonthCal32", month_proc, 3, 32512); reg(L"NativeFontCtl", plain_proc, 3, 32512);
  return 1;
}
