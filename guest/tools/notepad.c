// 메모장. 프로그램이 남긴 쪽지(.txt)를 열어 보여 준다.
#include "tools.h"
static HWND edit; static wchar_t file[MAX_PATH]; static HFONT font;

static wchar_t *load(const wchar_t *p) {
  HANDLE h = CreateFileW(p, GENERIC_READ, 3, NULL, 3, 0, NULL); if (h == INVALID_HANDLE_VALUE) return NULL;
  DWORD n = GetFileSize(h, NULL), k; if (n > 4 << 20) n = 4 << 20; unsigned char *b = calloc(1, n + 2); ReadFile(h, b, n, &k, NULL); CloseHandle(h); wchar_t *w = malloc(2 * n + 2);
  if (n > 1 && b[0] == 0xff && b[1] == 0xfe) { memcpy(w, b + 2, n - 2); w[n / 2 - 1] = 0; return w; }
  int skip = n > 2 && b[0] == 0xef && b[1] == 0xbb ? 3 : 0, c = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (char *)b + skip, n - skip, w, n); // 표시가 없으면 UTF-8로 읽어 보고, 안 맞으면 옛 한글 표로 읽는다
  if (!c) c = MultiByteToWideChar(949, MB_ERR_INVALID_CHARS, (char *)b + skip, n - skip, w, n); // 한글 윈도우의 옛 글
  if (!c) c = MultiByteToWideChar(CP_ACP, 0, (char *)b + skip, n - skip, w, n); w[c] = 0; free(b); return w;
}
static wchar_t *lines(wchar_t *s) { int n = 0; for (wchar_t *p = s; *p; p++) n += *p == '\n'; wchar_t *o = malloc(2 * (wcslen(s) + n + 1)), *q = o; for (wchar_t *p = s; *p; p++) { if (*p == '\n' && (p == s || p[-1] != '\r')) *q++ = '\r'; *q++ = *p; } *q = 0; return o; }
static void save(void) { int n = GetWindowTextLengthW(edit); wchar_t *w = malloc(2 * n + 2); GetWindowTextW(edit, w, n + 1); char *b = malloc(3 * n + 4); int k = WideCharToMultiByte(CP_UTF8, 0, w, n, b, 3 * n + 3, NULL, NULL); HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, NULL, 2, 0, NULL); DWORD d; if (h != INVALID_HANDLE_VALUE) { WriteFile(h, b, k, &d, NULL); CloseHandle(h); } }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
    case WM_CREATE: edit = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL, 0, 0, 0, 0, h, (HMENU)1, NULL, NULL); font = CreateFontW(-14, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"Malgun Gothic"); SendMessageW(edit, WM_SETFONT, (WPARAM)font, 0); SendMessageW(edit, EM_LIMITTEXT, 0, 0); return 0;
    case WM_SIZE: MoveWindow(edit, 6, 4, LOWORD(l) - 6, HIWORD(l) - 4, 1); return 0;
    case WM_SETFOCUS: SetFocus(edit); return 0;
    case WM_COMMAND: if (LOWORD(w) == 2 && *file) save(); if (LOWORD(w) == 3) DestroyWindow(h); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
int WINAPI WinMain(HINSTANCE i, HINSTANCE x, LPSTR a, int s) {
  wchar_t *l = GetCommandLineW(), t[400]; int q = 0; while (*l && (q || *l != ' ')) if (*l++ == '"') q = !q; while (*l == ' ') l++; if (*l == '"') { l++; wchar_t *e = wcschr(l, '"'); if (e) *e = 0; } lstrcpynW(file, l, MAX_PATH);
  WNDCLASSW c = {0, proc, 0, 0, i, LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION), LoadCursorW(NULL, (LPCWSTR)IDC_ARROW), (HBRUSH)(COLOR_WINDOW + 1), NULL, L"Notepad"}; RegisterClassW(&c);
  wchar_t *b = *file ? load(file) : NULL; if (*file && !b && !wcschr(file, '.')) { wcscat(file, L".txt"); b = load(file); } const wchar_t *n = wcsrchr(file, '\\'); wsprintfW(t, L"%ls - 메모장", *file ? n ? n + 1 : file : L"제목 없음");
  HMENU bar = CreateMenu(), m = CreatePopupMenu(); AppendMenuW(m, 0, 2, L"저장(&S)"); AppendMenuW(m, MF_SEPARATOR, 0, NULL); AppendMenuW(m, 0, 3, L"끝내기(&X)"); AppendMenuW(bar, MF_POPUP, (UINT_PTR)m, L"파일(&F)");
  HWND h = CreateWindowW(L"Notepad", t, WS_OVERLAPPEDWINDOW, 140, 90, 560, 420, NULL, bar, i, NULL); if (b) SetWindowTextW(edit, lines(b)); ShowWindow(h, s ? s : 1); UpdateWindow(h); SetFocus(edit); SendMessageW(edit, EM_SETSEL, 0, 0);
  MSG g; while (GetMessageW(&g, NULL, 0, 0) > 0) { TranslateMessage(&g); DispatchMessageW(&g); } return 0;
}
