// user32의 약속. user32는 K를 빈 것으로 바꿔 자기 선언으로 쓰고, 나머지는 가져오기로 쓴다.
#pragma once
#include "guigdi.h"
#define DLG_USER PICK(8, 16) // DWLP_USER. 대화상자가 자기 값을 넣어 두는 칸
typedef struct { uptr h; u32 m; uptr w, l; u32 time; Pt pt; } Msg;
typedef struct { uptr h, after; int x, y, cx, cy; u32 flags; } Pos;
typedef struct { uptr param, inst, menu, parent; int cy, cx, y, x; u32 style; const void *name, *cls; u32 ex; } Create;
typedef struct { uptr hdc; int erase; Rect rc; int restore, inc; u8 res[32]; } Paint;
typedef struct { u32 size, mask; int min, max; u32 page; int pos, track; } Scroll;
typedef struct { u32 size, style; void *proc; int cx, wx; uptr inst, icon, cursor, brush; const wch *menu, *name; uptr small; } ClassW;
typedef struct { u32 type, id, item, action, state; uptr h, hdc; Rect rc; uptr data; } DrawItem;
typedef struct { u32 type, id, item; int w, h; uptr data; } Measure;
typedef struct { u32 size, mask, type, state, id; uptr sub, on, off, data; wch *text; u32 cch; uptr bmp; } Item;
typedef struct { u32 size, flags; uptr h; u32 wait; } Track; // TRACKMOUSEEVENT
typedef struct { uptr from, id; int code; } Notify;
typedef uptr (STD *Proc)(u32, u32, uptr, uptr);
#define LO(v) ((int)(short)(v))
#define HI(v) ((int)(short)((u32)(v) >> 16))
#define PACK(a, b) ((u32)(u16)(a) | (u32)(b) << 16)
#define TOPMOST ((u32)-1)
// from user32.dll
uptr K DefWindowProcW(u32, u32, uptr, uptr);
uptr K DefWindowProcA(u32, u32, uptr, uptr);
uptr K SendMessageW(u32, u32, uptr, uptr);
uptr K SendMessageA(u32, u32, uptr, uptr);
int K PostMessageW(u32, u32, uptr, uptr);
int K GetMessageW(Msg *, u32, u32, u32);
int K PeekMessageW(Msg *, u32, u32, u32, u32);
int K TranslateMessage(const Msg *);
uptr K DispatchMessageW(const Msg *);
void K PostQuitMessage(int);
u16 K RegisterClassExW(const ClassW *);
u32 K CreateWindowExW(u32, const wch *, const wch *, u32, int, int, int, int, u32, u32, u32, void *);
int K DestroyWindow(u32);
int K ShowWindow(u32, int);
int K SetWindowPos(u32, u32, int, int, int, int, u32);
int K MoveWindow(u32, int, int, int, int, int);
int K GetClientRect(u32, Rect *);
int K GetWindowRect(u32, Rect *);
int K ClientToScreen(u32, Pt *);
int K ScreenToClient(u32, Pt *);
int K MapWindowPoints(u32, u32, Pt *, u32);
u32 K GetDC(u32);
u32 K GetWindowDC(u32);
u32 K GetDCEx(u32, u32, u32);
int K ReleaseDC(u32, u32);
u32 K BeginPaint(u32, Paint *);
int K EndPaint(u32, const Paint *);
int K InvalidateRect(u32, const Rect *, int);
int K ValidateRect(u32, const Rect *);
int K RedrawWindow(u32, const Rect *, u32, u32);
int K UpdateWindow(u32);
u32 K SetWindowLongW(u32, int, u32);
u32 K GetWindowLongW(u32, int);
u32 K GetClassLongW(u32, int);
int K GetClassNameW(u32, wch *, int);
u32 K GetParent(u32);
u32 K SetParent(u32, u32);
u32 K GetWindow(u32, u32);
u32 K GetAncestor(u32, u32);
u32 K SetFocus(u32);
u32 K GetFocus(void);
u32 K SetCapture(u32);
u32 K GetCapture(void);
int K ReleaseCapture(void);
int K EnableWindow(u32, int);
int K IsWindow(u32);
int K IsWindowVisible(u32);
int K IsWindowEnabled(u32);
int K IsChild(u32, u32);
int K SetWindowTextW(u32, const wch *);
int K GetWindowTextW(u32, wch *, int);
int K GetWindowTextLengthW(u32);
u32 K SetTimer(u32, u32, u32, void *);
int K KillTimer(u32, u32);
int K GetCursorPos(Pt *);
u32 K SetCursor(u32);
u32 K LoadCursorW(u32, const wch *);
u32 K LoadIconW(u32, const wch *);
u32 K LoadImageW(u32, const wch *, u32, int, int, u32);
u32 K LoadBitmapW(u32, const wch *);
int K LoadStringW(u32, u32, wch *, int);
int K DrawIconEx(u32, int, int, u32, int, int, u32, u32, u32);
int K DestroyIcon(u32);
u32 K CopyImage(u32, u32, int, int, u32);
typedef struct { u32 icon, x, y; uptr mask, color; } IconInfo; // ICONINFO: 아이콘인가, 찌르는 점, 가리개, 색
int K GetIconInfo(u32, IconInfo *);
u32 K CreateIconIndirect(const IconInfo *);
int K DrawTextW(u32, const wch *, int, Rect *, u32);
int K DrawEdge(u32, Rect *, u32, u32);
int K DrawFocusRect(u32, const Rect *);
int K DrawFrameControl(u32, Rect *, u32, u32);
int K FillRect(u32, const Rect *, u32);
int K FrameRect(u32, const Rect *, u32);
int K InvertRect(u32, const Rect *);
u32 K GetSysColor(int);
u32 K GetSysColorBrush(int);
int K GetSystemMetrics(int);
int K SystemParametersInfoW(u32, u32, void *, u32);
i16 K GetKeyState(int);
i16 K GetAsyncKeyState(int);
int K SetScrollInfo(u32, int, const Scroll *, int);
int K GetScrollInfo(u32, int, Scroll *);
int K SetScrollPos(u32, int, int, int);
int K GetScrollPos(u32, int);
int K SetScrollRange(u32, int, int, int, int);
int K ShowScrollBar(u32, int, int);
int K ScrollWindowEx(u32, int, int, const Rect *, const Rect *, u32, Rect *, u32);
int K CreateCaret(u32, u32, int, int);
int K DestroyCaret(void);
int K SetCaretPos(int, int);
int K ShowCaret(u32);
int K HideCaret(u32);
u32 K GetDlgItem(u32, int);
int K GetDlgCtrlID(u32);
int K SetDlgItemTextW(u32, int, const wch *);
u32 K GetDlgItemTextW(u32, int, wch *, int);
int K SetDlgItemInt(u32, int, u32, int);
u32 K GetDlgItemInt(u32, int, int *, int);
uptr K SendDlgItemMessageW(u32, int, u32, uptr, uptr);
u32 K GetNextDlgTabItem(u32, u32, int);
u32 K CreateDialogParamW(u32, const wch *, u32, void *, u32);
u32 K CreateDialogIndirectParamW(u32, const void *, u32, void *, u32);
iptr K DialogBoxParamW(u32, const wch *, u32, void *, u32);
iptr K DialogBoxIndirectParamW(u32, const void *, u32, void *, u32);
int K EndDialog(u32, int);
int K IsDialogMessageW(u32, Msg *);
int K MapDialogRect(u32, Rect *);
u32 K CreatePopupMenu(void);
int K AppendMenuW(u32, u32, u32, const wch *);
int K DestroyMenu(u32);
int K TrackPopupMenu(u32, u32, int, int, int, u32, const Rect *);
u32 K GetSubMenu(u32, int);
int K GetMenuItemCount(u32);
int K GetMenuItemInfoW(u32, u32, int, Item *);
u32 K GetMenu(u32);
u32 K RegisterWindowMessageW(const wch *);
int K SetPropW(u32, const wch *, u32);
u32 K GetPropW(u32, const wch *);
u32 K RemovePropW(u32, const wch *);
int K OpenClipboard(u32);
int K CloseClipboard(void);
int K EmptyClipboard(void);
u32 K SetClipboardData(u32, u32);
u32 K GetClipboardData(u32);
int K IsClipboardFormatAvailable(u32);
int K TrackMouseEvent(Track *);
uptr K CallWindowProcW(u32, u32, u32, uptr, uptr);
int K MessageBeep(u32);
int K MessageBoxW(u32, const wch *, const wch *, u32);
u32 K GetDesktopWindow(void);
u32 K GetForegroundWindow(void);
int K SetForegroundWindow(u32);
u32 K GetActiveWindow(void);
u32 K SetActiveWindow(u32);
u32 K WindowFromPoint(Pt);
int K AdjustWindowRectEx(Rect *, u32, int, u32);
int K EnumChildWindows(u32, void *, u32);
int K AdjustWindowRect(Rect *, u32, int);
int K LockWindowUpdate(u32);
uptr K DefDlgProcW(u32, u32, uptr, uptr);

// 돌려주는 값은 한 칸(64비트에서 8바이트)이지만 우리 소스는 모두 u32로 견준다. 부를 때는 아래 이름이 앞 4바이트만 준다.
#define DefWindowProcW(...) ((u32)DefWindowProcW(__VA_ARGS__))
#define DefWindowProcA(...) ((u32)DefWindowProcA(__VA_ARGS__))
#define SendMessageW(...) ((u32)SendMessageW(__VA_ARGS__))
#define SendMessageA(...) ((u32)SendMessageA(__VA_ARGS__))
#define DispatchMessageW(...) ((u32)DispatchMessageW(__VA_ARGS__))
#define SendDlgItemMessageW(...) ((u32)SendDlgItemMessageW(__VA_ARGS__))
#define CallWindowProcW(...) ((u32)CallWindowProcW(__VA_ARGS__))
#define DefDlgProcW(...) ((u32)DefDlgProcW(__VA_ARGS__))
