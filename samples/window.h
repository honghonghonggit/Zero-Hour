// locker.c에 -DWINDOW를 주면 쓰는 창. 단추를 누르면 다른 스레드가 일을 하고, 창에는 진행률이 나온다.
#include <commctrl.h>
static HWND g_text, g_name, g_bar, g_go;
static int g_done;

static HWND put(HWND w, const WCHAR *cls, const WCHAR *text, DWORD style, int x, int y, int cx, int cy, int id) {
  HWND h = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, cx, cy, w, (HMENU)(INT_PTR)id, 0, 0);
  SendMessageW(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0);
  return h;
}
static void tell(const WCHAR *name) {
  WCHAR s[MAX_PATH + 32];
  wsprintfW(s, L"정리하는 중: %s", name);
  SetWindowTextW(g_name, s);
  SendMessageW(g_bar, PBM_SETPOS, ++g_done, 0);
}
static DWORD WINAPI job(void *w) {
  work();
  PostMessageW(w, WM_APP, 0, 0);
  return 0;
}
static LRESULT CALLBACK on(HWND w, UINT m, WPARAM a, LPARAM b) {
  switch (m) {
    case WM_CREATE:
      g_text = put(w, L"STATIC", L"흩어진 사진과 문서를 보기 좋게 정리해 드려요.\n[정리 시작]을 누르면 바로 시작합니다.", 0, 24, 22, 350, 44, 1);
      g_name = put(w, L"STATIC", L"", SS_ENDELLIPSIS, 24, 82, 350, 20, 2);
      g_bar = put(w, PROGRESS_CLASSW, 0, WS_BORDER, 24, 106, 350, 18, 3);
      g_go = put(w, L"BUTTON", L"정리 시작", BS_DEFPUSHBUTTON | WS_TABSTOP, 270, 142, 104, 30, 4);
      SendMessageW(g_bar, PBM_SETRANGE, 0, MAKELPARAM(0, 11));
      return 0;
    case WM_COMMAND:
      if (LOWORD(a) == 4 && !g_done) {
        EnableWindow(g_go, FALSE);
        CloseHandle(CreateThread(0, 0, job, w, 0, 0));
      }
      return 0;
    case WM_CTLCOLORSTATIC: return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_APP:
      SetWindowTextW(g_text, L"당신의 사진과 문서를 모두 잠갔습니다.\n(연습용 견본입니다. 시간을 되감아 범인을 찾아보세요.)");
      SetWindowTextW(g_name, L"");
      SetWindowTextW(g_go, L"끝");
      return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
  }
  return DefWindowProcW(w, m, a, b);
}
int WINAPI WinMain(HINSTANCE a, HINSTANCE b, LPSTR c, int d) {
  need_fake_pc();
  InitCommonControls();
  WNDCLASSW k = {0, on, 0, 0, a, LoadIconW(0, MAKEINTRESOURCEW(32512)), LoadCursorW(0, MAKEINTRESOURCEW(32512)), GetStockObject(WHITE_BRUSH), 0, L"PhotoHelper"};
  RegisterClassW(&k);
  HWND w = CreateWindowExW(0, L"PhotoHelper", L"사진 정리 도우미", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, GetSystemMetrics(SM_CXSCREEN) - 440, GetSystemMetrics(SM_CYSCREEN) - 256, 414, 230, 0, 0, a, 0);
  ShowWindow(w, SW_SHOW);
  MSG m;
  while (GetMessageW(&m, 0, 0, 0) > 0) if (!IsDialogMessageW(w, &m)) TranslateMessage(&m), DispatchMessageW(&m);
  return 0;
}
