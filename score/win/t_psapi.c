// 켜진 프로그램과 올라온 DLL 묻기, 탐색기의 창 찾기
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
static int seen, order;
static BOOL CALLBACK each(HWND h, LPARAM p) { char c[64] = ""; GetClassNameA(h, c, 64); if (!strcmp(c, "Progman")) seen |= 1; if (!strcmp(c, "Shell_TrayWnd")) seen |= 2; return TRUE; }
int main(void) {
  char a[300], b[300]; WCHAR w[300]; HMODULE m[200]; DWORD n = 0, k = 0;
  HANDLE me = GetCurrentProcess();
  SetLastError(0); printf("bad %lu", GetProcessImageFileNameW(0, w, 300)); printf(" %lu\n", GetLastError());
  n = GetProcessImageFileNameA(me, a, 300); printf("image %d %d\n", n == strlen(a), !strncmp(a, "\\Device\\", 8));
  SetLastError(0); printf("small %lu", GetProcessImageFileNameA(me, a, 5)); printf(" %lu\n", GetLastError());
  SetLastError(0); printf("bad mods %d", EnumProcessModules(0, m, sizeof m, &n)); printf(" %lu\n", GetLastError());
  printf("mods %d first %d many %d\n", EnumProcessModules(me, m, sizeof m, &n), m[0] == GetModuleHandle(0), n >= 12);
  printf("mods0 %d", EnumProcessModules(me, m, 4, &k)); printf(" same need %d\n", k == n);
  HMODULE u = GetModuleHandleA("kernel32.dll");
  n = GetModuleBaseNameA(me, u, a, 300); printf("base %lu %s\n", n, a);
  n = GetModuleFileNameExA(me, u, a, 300); GetModuleFileNameA(u, b, 300); printf("full %d %d\n", n == strlen(a), !lstrcmpiA(a, b));
  SetLastError(0); printf("nomod %lu", GetModuleBaseNameA(me, (HMODULE)0x12340000, a, 300)); printf(" %lu\n", GetLastError());
  MODULEINFO i = {0}; printf("info %d %d %d\n", GetModuleInformation(me, u, &i, sizeof i), i.lpBaseOfDll == u, i.SizeOfImage > 0x1000);
  n = GetMappedFileNameA(me, (char *)u + 0x1000, a, 300); printf("mapped %d %s\n", n == strlen(a), strrchr(a, '\\'));
  SetLastError(0); n = GetMappedFileNameA(me, &n, a, 300); printf("mapped stack %lu\n", n);
  PROCESS_MEMORY_COUNTERS c = {0}; printf("mem %d cb %lu use %d\n", GetProcessMemoryInfo(me, &c, sizeof c), c.cb, c.WorkingSetSize > 0);
  SetLastError(0); printf("mem small %d", GetProcessMemoryInfo(me, &c, 8)); printf(" %lu\n", GetLastError());
  PERFORMANCE_INFORMATION p = {0}; printf("perf %d page %lu procs %d threads %d\n", GetPerformanceInfo(&p, sizeof p), (long)p.PageSize, p.ProcessCount > 1, p.ThreadCount > 1);
  SetLastError(0); printf("perf small %d", GetPerformanceInfo(&p, 10)); printf(" %lu\n", GetLastError());
  DWORD ids[500]; EnumProcesses(ids, sizeof ids, &n); int found = 0; for (k = 0; k < n / 4; k++) found |= ids[k] == GetCurrentProcessId(); printf("procs me %d\n", found);
  void *d[300]; printf("drivers %d\n", EnumDeviceDrivers(d, sizeof d, &n));
  printf("empty %d\n", EmptyWorkingSet(me));
  return 0;
}
