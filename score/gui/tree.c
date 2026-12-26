// 프로그램을 켜고 잠시 뒤 창 구성을 적은 다음 끝낸다. Wine에서 돌려 가짜 PC의 답과 맞춰 본다.
// tree.exe 결과파일 기다릴밀리초 프로그램 [인자]
#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <string.h>
static FILE *f;
static DWORD pid[64]; // 켠 프로그램과, 그것이 다시 켠 것들(설치 프로그램은 진짜 일을 하는 쪽을 따로 켠다)
static int pids;
static int ours(DWORD p) { for (int i = 0; i < pids; i++) if (pid[i] == p) return 1; return 0; }
static void family(DWORD root) {
  PROCESSENTRY32 e = {sizeof e};
  HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  pids = 0;
  pid[pids++] = root;
  for (int more = 1; more;) {
    more = 0;
    for (BOOL k = Process32First(s, &e); k; k = Process32Next(s, &e))
      if (pids < 64 && ours(e.th32ParentProcessID) && !ours(e.th32ProcessID)) pid[pids++] = e.th32ProcessID, more = 1;
  }
  CloseHandle(s);
}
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
  if (ours(p) && IsWindowVisible(h)) one(h, 0);
  return TRUE;
}
static int shown;
static BOOL CALLBACK any(HWND h, LPARAM l) {
  DWORD p;
  GetWindowThreadProcessId(h, &p);
  if (ours(p) && IsWindowVisible(h)) shown++;
  return TRUE;
}
int main(int n, char **a) {
  char line[1000] = "";
  STARTUPINFOA s = {sizeof s};
  PROCESS_INFORMATION p;
  for (int i = 3; i < n; i++) { strcat(line, i > 3 ? " \"" : "\""); strcat(line, a[i]); strcat(line, "\""); }
  if (!CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, &s, &p)) return 2;
  Sleep(atoi(a[2]));
  // 처음 켤 때 설정을 만들고 자기를 다시 켜는 프로그램은 오래 걸린다. 창이 없으면 30초까지 더 기다려 본다
  for (int i = 0; i < 7; i++) {
    family(p.dwProcessId);
    EnumWindows(any, 0);
    if (shown || i == 6) break;
    Sleep(5000);
  }
  if (shown) Sleep(1000), family(p.dwProcessId);
  f = fopen(a[1], "wb");
  EnumWindows(top, 0);
  DWORD code;
  if (GetExitCodeProcess(p.hProcess, &code) && code != STILL_ACTIVE) fprintf(f, "exit %ld\n", code);
  fclose(f);
  for (int i = pids; i--;) TerminateProcess(OpenProcess(PROCESS_TERMINATE, 0, pid[i]), 0);
  return 0;
}
