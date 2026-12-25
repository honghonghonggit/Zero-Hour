// 프로그램을 켜고 잠시 뒤 창 구성을 적은 다음 끝낸다. Wine에서 돌려 가짜 PC의 답과 맞춰 본다.
// tree.exe 결과파일 기다릴밀리초 프로그램 [인자]
#include <windows.h>
#include <stdio.h>
#include <string.h>
static FILE *f;
static DWORD pid;
static void one(HWND h, int depth) {
  WCHAR c[128] = {0}, t[256] = {0};
  char b[1200];
  DWORD_PTR r;
  RECT q;
  GetClassNameW(h, c, 128);
  SendMessageTimeoutW(h, WM_GETTEXT, 256, (LPARAM)t, SMTO_ABORTIFHUNG, 1000, &r);
  GetWindowRect(h, &q);
  for (WCHAR *p = t; *p; p++) if (*p < 32) *p = ' ';
  fprintf(f, "%d\t", depth);
  WideCharToMultiByte(CP_UTF8, 0, c, -1, b, sizeof b, 0, 0); fprintf(f, "%s\t", b);
  WideCharToMultiByte(CP_UTF8, 0, t, -1, b, sizeof b, 0, 0);
  fprintf(f, "%s\t%d\t%d\t%d\t%ld\t%ld\n", b, !!(GetWindowLongW(h, GWL_STYLE) & WS_VISIBLE), !!IsWindowEnabled(h), depth ? GetDlgCtrlID(h) : 0, q.right - q.left, q.bottom - q.top);
  for (HWND k = GetWindow(h, GW_CHILD); k; k = GetWindow(k, GW_HWNDNEXT)) one(k, depth + 1);
}
static BOOL CALLBACK top(HWND h, LPARAM l) {
  DWORD p;
  GetWindowThreadProcessId(h, &p);
  if (p == pid && IsWindowVisible(h)) one(h, 0);
  return TRUE;
}
int main(int n, char **a) {
  char line[1000] = "";
  STARTUPINFOA s = {sizeof s};
  PROCESS_INFORMATION p;
  for (int i = 3; i < n; i++) { strcat(line, i > 3 ? " \"" : "\""); strcat(line, a[i]); strcat(line, "\""); }
  if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &s, &p)) return 2;
  Sleep(atoi(a[2]));
  pid = p.dwProcessId;
  f = fopen(a[1], "wb");
  EnumWindows(top, 0);
  DWORD code;
  if (GetExitCodeProcess(p.hProcess, &code) && code != STILL_ACTIVE) fprintf(f, "exit %ld\n", code);
  fclose(f);
  TerminateProcess(p.hProcess, 0);
  return 0;
}
