// 셸이 띄우는 창. 나머지 셸 함수는 Rust 쪽(win/misc.rs)에 있고, 여기 없는 이름은 저절로 그쪽으로 간다.
#include "guikern.h"
#include "guigdi.h"
#include "gui.h"
#include "draw.h"
#include "dlg.h"
#include "print.h"
// from shell32.dll
int K SHCreateDirectoryExW(u32, const wch *, void *);
// from kernel32.dll

typedef struct { const wch *head, *name, *more; u32 icon; } About;
static int STD about_proc(u32 h, u32 m, u32 a, u32 b) {
  static u32 big;
  About *t = (About *)GetWindowLongW(h, DLG_USER);
  switch (m) {
    case 0x110: t = (About *)b; SetWindowLongW(h, DLG_USER, b); { u32 f[23] = {-26, 0, 0, 0, 700}; put_text((wch *)(f + 7), L"Tahoma", 32); big = CreateFontIndirectW(f); } return 1;
    case 0xf: {
      Paint p; u32 dc = BeginPaint(h, &p), f = SendMessageW(h, 0x31, 0, 0); Rect c; GetClientRect(h, &c); Rect top = {0, 0, c.r, 76}; fill(dc, top, 0x14233f); Rect r = {24, 0, c.r, 76}; text(dc, big, 0xffffff, L"Zero-Hour PC", r, 0x24); r = (Rect){0, 0, c.r - 24, 76}; text(dc, f, 0x9fb4dd, L"가짜 윈도우", r, 0x26);
      if (t->icon) DrawIconEx(dc, 24, 96, t->icon, 32, 32, 0, 0, 3);
      r = (Rect){72, 94, c.r - 20, 112}; text(dc, f, C_INK, t->name, r, 0x8020); r = (Rect){72, 114, c.r - 20, 132}; text(dc, f, C_DIM, L"Windows 5.1 (Build 2600), 512 MB", r, 0x8020); r = (Rect){72, 140, c.r - 20, c.b - 50}; text(dc, f, C_INK, t->more, r, 0x10);
      EndPaint(h, &p); return 1; }
    case 0x111: if (LO(a) == 1 || LO(a) == 2) { DeleteObject(big); EndDialog(h, 1); } return 1;
  }
  return 0;
}
int API ShellAboutW(u32 owner, const wch *app, const wch *more, u32 icon) {
  wch title[300], *name = copy_of(app ? app : L"Windows"); wch *cut = name; while (*cut && *cut != '#') cut++; const wch *line = name; if (*cut) { *cut = 0; line = cut + 1; }
  put_text(title, L"About ", 7); put_text(title + 6, name, 290); About t = {title, line, more ? more : L"", icon ? icon : LoadIconW(0, (wch *)32512)};
  It v[] = {{BTN, L"OK", 0x10001, 172, 120, 50, 14, 1}}; dlg_run(title, 230, 140, v, 1, owner, about_proc, (u32)&t); release(name); return 1;
}
int API ShellAboutA(u32 owner, const char *app, const char *more, u32 icon) { wch *a = app ? wide(app) : NULL, *b = more ? wide(more) : NULL; int r = ShellAboutW(owner, a, b, icon); release(a); release(b); return r; }
int API SHCreateDirectory(u32 h, const wch *p) { return SHCreateDirectoryExW(h, p, NULL); }
u32 API DllGetVersion(u32 *p) { p[1] = 6; p[2] = 0; if (p[0] >= 20) { p[3] = 2900; p[4] = 2; } return 0; }
#include "shell_ns.h"
#include "shell_co.h"
#include "shell_run.h"
int API DllMain(u32 h, u32 why, void *r) { return 1; }
