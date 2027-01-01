// 창 관리. 창의 모습은 모두 메모리 속 그림에 그리고, 바깥 화면은 그 그림을 보여 주기만 한다.
#include "guikern.h"
#include "guigdi.h"
#include "print.h"
#undef K
#define K __stdcall
#include "gui.h"
#undef K
#define K __declspec(dllimport) __stdcall
#include "draw.h"
// from user32.dll
int K ZhInput(void *, u32, int);
void K ZhPoke(u32);
u32 K ZhMs(void);
// 분석 중인지 확인한 것을 본체에 알린다(win/probe.rs)
u32 K ZhAsked(u32 what, void *from, const wch *name);
void K ZhDesk(void *);
void K ZhFront(int); // 이 프로그램이 맨 앞으로 나온다(1), 물러난다(0)
void K ZhShown(const wch *);
int K ZhWallpaper(const wch *);

#define CAPTION 28
#define MENU_H 22
#define BAR 16
enum { S_CHILD = 0x40000000, S_POPUP = 0x80000000, S_MIN = 0x20000000, S_VIS = 0x10000000, S_OFF = 0x08000000, S_SIBS = 0x04000000, S_KIDS = 0x02000000, S_MAX = 0x01000000,
  S_CAP = 0xc00000, S_BORDER = 0x800000, S_DLG = 0x400000, S_V = 0x200000, S_H = 0x100000, S_SYS = 0x80000, S_THICK = 0x40000, S_GROUP = 0x20000, S_TAB = 0x10000, S_MINBOX = 0x20000, S_MAXBOX = 0x10000 };
enum { E_DLG = 1, E_NONOTIFY = 4, E_TOP = 8, E_FILES = 16, E_CLEAR = 32, E_MDI = 64, E_TOOL = 128, E_CLIENT = 0x200, E_HELP = 0x400, E_CONTROL = 0x10000, E_STATIC = 0x20000 };

typedef struct Class { struct Class *next; wch name[80]; u16 atom; u8 uni, own; u32 style; u32 proc; int cx, wx; u32 inst, icon, small, cursor, brush; wch *menu; u32 extra[]; } Class;
typedef struct Prop { struct Prop *next; wch *name; u32 v; } Prop;
typedef struct Wnd {
  u32 h, tid, pid;
  Class *cls;
  struct Wnd *parent, *owner, *child, *next; // child: 맨 위에 있는 자식부터
  u32 style, ex, id, menu, inst, proc; uptr user; u8 uni, dead, ncdirty, erase, made, shown, isdlg, ncactive;
  Rect win, cli, normal; // 모두 화면 좌표
  u8 wasmax;
  Rgn *upd; u32 updh;
  u32 bmp; int bw, bh; // 맨 위 창만 가지는 그림
  u32 dc; // CS_OWNDC
  u32 rgn, icon, small, font;
  wch *text;
  Scroll bar[2]; u8 baroff[2];
  Prop *props;
  u32 lastpop, sysmenu;
  int barsel, hot;
  Rect *items; // 메뉴 막대 칸
  u8 told; // 일지에 적은 창
  u8 extra[];
} Wnd;
typedef struct Sent { struct Sent *next; Msg m; int ansi; u32 from; volatile int done; uptr result; int notify; void *back; uptr data; } Sent;
typedef struct Raw { u32 m, w, l; } Raw;
typedef struct Queue {
  u32 tid; struct Queue *next;
  Msg *post; int np, cap;
  Raw raw[64]; int nr;
  Msg ready; int has;     // 창과 자리를 정한 마우스·글쇠
  Sent *sent, *now;
  int quit, code;
  u32 focus, active, capture, track; int hover; u32 hoverat;
  Msg last;
  u32 hooks[16]; int hookn;
  int cursor_count;
} Queue;
typedef struct Timer { struct Timer *next; u32 h, id, ms, due, proc, tid; int sys; } Timer;
typedef struct Hook { struct Hook *next; int kind; u32 proc, tid, h; } Hook;

static Wnd *wnds[4096], *desk, *hidden;
/// 탐색기가 띄운 바탕 화면과 작업 표시줄. 이름으로 찾는 프로그램이 있어서 찾으면 나오지만, 그려지지는 않고 말을 걸어도 답하지 않는다
static Wnd *shell[2];
#define EXPLORER 1100
static Class *classes;
static Queue *queues;
static Timer *timers;
static Hook *hooks;
static Crit lock[1];
static Pt mouse = {512, 384};
static u8 keys[256];  // 0x80: 눌림, 1: 켜짐
static u32 last_front, last_focus; // 다른 프로그램에 자리를 내줄 때의 앞 창과 초점
static u32 front;     // 맨 앞 창
static Wnd *last_click; static u32 click_time, click_msg; static Pt click_at;
static u32 cursor_now;
static u32 self;      // 이 DLL
static u32 ui_font, ui_bold;
#define ENTER EnterCriticalSection(lock)
#define LEAVE LeaveCriticalSection(lock)

static Wnd *W(u32 h) {
  if (h == TOPMOST) return NULL;
  Wnd *w = wnds[(h & 0xffff) >> 1 & 4095];
  return w && !((w->h ^ h) & 0xffff) ? w : NULL;
}
static Wnd *WE(u32 h) { Wnd *w = W(h); if (!w) SetLastError(1400); return w; }
#define WND(w, h, bad) Wnd *w = WE(h); if (!w) return bad;
static u32 HW(Wnd *w) { return w ? w->h : 0; }
static int is_child(const Wnd *w) { return (w->style & (S_CHILD | S_POPUP)) == S_CHILD; }
static Wnd *top_of(Wnd *w) { while (w->parent && w->parent != desk && w->parent != hidden) w = w->parent; return w; }
static int seen(Wnd *w) { for (; w && w != desk; w = w->parent) if (!(w->style & S_VIS) || w == hidden) return 0; return w != NULL; }
static Queue *queue_of(u32 tid) {
  for (Queue *q = queues; q; q = q->next) if (q->tid == tid) return q;
  Queue *q = alloc(sizeof *q);
  q->tid = tid;
  ENTER; q->next = queues; queues = q; LEAVE;
  return q;
}
static Queue *mine(void) { return queue_of(fs_get(TID)); }

static u32 ncpaint(Wnd *w);
static void change_pos(Wnd *w, Pos *p);
static uptr call_wnd(Wnd *w, u32 m, uptr a, uptr b, int ansi);
static int run_sent(Queue *q);
static void set_active(Wnd *w, int click);
static u32 call_hooks(int kind, int code, uptr a, uptr b);
static void end_menu(void);
static void menu_free(u32 h);
static int menu_layout(Wnd *w, int width, Rect *out);
static void menu_draw_bar(Wnd *w, u32 dc, Rect r);
static u32 menu_track_bar(Wnd *w, int x, int y, int key);
static u32 track_scroll(Wnd *w, int bar, Pt p);
static void draw_bar(u32 dc, Rect r, int vert, int min, int max, u32 page, int pos, int off, int hot);
static void caret_gone(Wnd *w);
static void present(void);

// ---- 바깥 화면에 보여 줄 창 목록 ----

typedef struct { u32 h, bits; int x, y, w, h_; u32 flags; u32 text; int bw; } Show; // flags 1: 틀 있는 창, 2: 지금 쓰는 창
static struct { u32 n, cursor, gen; Show v[64]; Wnd *all; } board; // all: 창 나무의 뿌리. core/src/gui.rs가 Wnd의 앞부분을 이 순서대로 읽는다
static void present(void) {
  int n = 0;
  for (Wnd *w = desk->child; w && n < 64; w = w->next)
    if ((w->style & (S_VIS | S_MIN)) == S_VIS && w->bmp) {
      if (!w->told && (w->style & S_CAP) == S_CAP) w->told = 1, ZhShown(w->text);
      board.v[n++] = (Show){w->h, (u32)ZhBits(w->bmp), w->win.l, w->win.t, w->win.r - w->win.l, w->win.b - w->win.t, ((w->style & S_CAP) == S_CAP ? 1 : 0) | (w->h == front ? 2 : 0), (u32)w->text, w->bw};
    }
  board.n = n;
  board.gen++;
}

#include "usr_paint.h"
#include "usr_wnd.h"
#include "usr_msg.h"
#include "usr_def.h"
#include "usr_draw.h"
#include "usr_res.h"
#include "usr_menu.h"
#include "usr_dlg.h"
#include "usr_ctl.h"
#include "usr_edit.h"
#include "usr_list.h"
#include "usr_misc.h"
#include "usr_more.h"

static void builtin(const wch *n, void *proc, u32 style, int wx, u32 brush) {
  ClassW c = {sizeof c, style | 0x4000, proc, 0, wx, self, 0, LoadCursorW(0, (wch *)(same(n, L"Edit") ? 32513 : 32512)), brush, NULL, n, 0};
  RegisterClassExW(&c);
}
int API SetWindowCompositionAttribute(u32 h, void *p) { return 1; } // 창 바탕을 흐리게 비치게 하는 이름 없는 기능. 화면에는 아무 일도 없다
int API DllMain(u32 h, u32 why, void *r) {
  if (why == 3) { caret_gone(NULL); return 1; }
  if (why != 1) return 1;
  self = h;
  InitializeCriticalSection(lock);
  desk = alloc(sizeof *desk + 64); desk->h = 0x10010; desk->style = S_VIS | S_POPUP; desk->win = desk->cli = (Rect){0, 0, SCREEN_W, SCREEN_H}; wnds[8] = desk;
  hidden = alloc(sizeof *desk + 64); hidden->h = 0x10012; hidden->style = S_POPUP; wnds[9] = hidden;
  static Class dc = {.name = L"#32769"}, hc = {.name = L"Message"};
  desk->cls = &dc; hidden->cls = &hc; desk->proc = hidden->proc = (u32)(DefWindowProcW); desk->uni = hidden->uni = 1;
  static Class tc = {.name = L"Shell_TrayWnd"}, pc = {.name = L"Progman"};
  for (int i = 0; i < 2; i++) {
    Wnd *w = shell[i] = alloc(sizeof *w + 64);
    w->h = 0x10014 + 2 * i; w->style = S_VIS | S_POPUP; w->pid = EXPLORER; w->parent = desk; w->uni = 1; w->proc = (u32)(DefWindowProcW);
    w->cls = i ? &pc : &tc; w->win = w->cli = w->normal = i ? desk->win : (Rect){0, SCREEN_H, SCREEN_W, SCREEN_H + 30};
    w->text = i ? copy_of(L"Program Manager") : copy_of(L""); w->ex = 0x80;
    wnds[10 + i] = w;
  }
  shell[0]->next = shell[1];
  struct { int h, w, e, o, wt; u8 b[8]; wch f[32]; } lf = {-12, 0, 0, 0, 400, {0}, L"Tahoma"};
  ui_font = CreateFontIndirectW(&lf); lf.wt = 700; ui_bold = CreateFontIndirectW(&lf);
  board.all = desk; ZhDesk(&board);
  ZhScreen(desk, compose);
  builtin(L"Button", button_proc, 0x8b, 32, 0);
  builtin(L"Static", static_proc, 0x88, 16, 0);
  builtin(L"Edit", edit_proc, 0x8b, 16, 0);
  builtin(L"ListBox", list_proc, 0x8b, 16, 0);
  builtin(L"ComboLBox", list_proc, 0x80b, 16, 0);
  builtin(L"ComboBox", combo_proc, 0x8b, 16, 0);
  builtin(L"ScrollBar", scroll_proc, 0x8b, 16, 0);
  builtin(L"#32770", (DefDlgProcW), 0x808, PICK(30, 48), 0);
  builtin(L"#32768", popup_proc, 0x808, 4, 5);
  builtin(L"MDIClient", mdi_proc, 0, 16, 13);
  return 1;
}
