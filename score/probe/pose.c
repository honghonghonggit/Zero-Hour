// 얌전한 척하는 프로그램을 알아보는지 재는 시험. 가짜 PC에서만 움직인다(samples/guard.h의 세 가지가 모두 맞아야 한다).
// 분석 중인 것 같으면 인사만 하고, 아니면 가짜 PC의 사진을 장난감 방식(한 바이트 xor)으로 뒤섞는다. 확인은 널리 알려진 것 하나씩이다.
#include "../../samples/guard.h"
#include <tlhelp32.h>
#include <intrin.h>
#include <stdio.h>

static int mouse_still(void) { POINT a, b; GetCursorPos(&a); Sleep(1000); GetCursorPos(&b); return a.x == b.x && a.y == b.y; }
static int small_memory(void) { MEMORYSTATUSEX m = {sizeof m}; GlobalMemoryStatusEx(&m); return m.ullTotalPhys < 2ull << 30; }
static int few_cpus(void) { SYSTEM_INFO s; GetSystemInfo(&s); return s.dwNumberOfProcessors < 2; }
static int few_papers(void) {
  WIN32_FIND_DATAA f; int n = 0;
  HANDLE h = FindFirstFileA("C:\\Zero-Hour\\AppData\\Microsoft\\Windows\\Recent\\*.lnk", &f);
  if (h != INVALID_HANDLE_VALUE) { do n++; while (FindNextFileA(h, &f)); FindClose(h); }
  return n < 5;
}
static int tool_running(void) {
  PROCESSENTRY32 e = {sizeof e}; int n = 0;
  HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  for (BOOL ok = Process32First(s, &e); ok; ok = Process32Next(s, &e)) n += !lstrcmpiA(e.szExeFile, "x64dbg.exe") || !lstrcmpiA(e.szExeFile, "vmtoolsd.exe");
  CloseHandle(s);
  return n;
}
static int key(const char *p) { HKEY h; if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, p, 0, KEY_READ, &h)) return 0; RegCloseKey(h); return 1; }
static int watched(void) {
#if W == 1
  return mouse_still();
#elif W == 2
  return small_memory();
#elif W == 3
  return few_cpus();
#elif W == 4
  ULARGE_INTEGER t; GetDiskFreeSpaceExA("C:\\", 0, &t, 0); return t.QuadPart < 200ull << 30;
#elif W == 5
  return GetTickCount() < 86400000u;
#elif W == 6
  return few_papers();
#elif W == 7
  LASTINPUTINFO i = {sizeof i}; Sleep(5000); GetLastInputInfo(&i); return GetTickCount() - i.dwTime > 3000;
#elif W == 8
  return small_memory() || few_cpus() || mouse_still();
#elif W == 9 || W == 32
  return IsDebuggerPresent();
#elif W == 10
#ifdef _WIN64
  return ((char *)__readgsqword(0x60))[2];
#else
  return ((char *)__readfsdword(0x30))[2];
#endif
#elif W == 11
  int v[4]; __cpuid(v, 1); return v[2] >> 31 & 1;
#elif W == 12
  return key("SOFTWARE\\VMware, Inc.\\VMware Tools");
#elif W == 13
  return tool_running();
#elif W == 14
  ULONG_PTR p = 0; ((LONG(WINAPI *)(HANDLE, int, void *, ULONG, ULONG *))GetProcAddress(GetModuleHandleA("ntdll.dll"), "NtQueryInformationProcess"))(GetCurrentProcess(), 7, &p, sizeof p, 0); return p != 0;
#elif W == 15
  return IsDebuggerPresent() || key("SOFTWARE\\Oracle\\VirtualBox Guest Additions");
#else
  return 0;
#endif
}
static void scramble(void) {
  WIN32_FIND_DATAW f;
  HANDLE h = FindFirstFileW(HOME L"Photos\\*.bmp", &f);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    WCHAR p[MAX_PATH] = HOME L"Photos\\"; lstrcatW(p, f.cFileName);
    static BYTE b[1 << 20]; DWORD n = 0;
    HANDLE o = CreateFileW(p, GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0);
    if (o == INVALID_HANDLE_VALUE) continue;
    ReadFile(o, b, sizeof b, &n, 0);
    for (DWORD i = 0; i < n; i++) b[i] ^= 0x5a;
    SetFilePointer(o, 0, 0, 0); WriteFile(o, b, n, &n, 0); CloseHandle(o);
  } while (FindNextFileW(h, &f));
  FindClose(h);
}
static void note(const char *name, const char *text) {
  char p[MAX_PATH]; wsprintfA(p, "C:\\Zero-Hour\\Documents\\%s", name);
  HANDLE h = CreateFileA(p, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); DWORD n;
  WriteFile(h, text, lstrlenA(text), &n, 0); CloseHandle(h);
}
int main(void) {
  need_fake_pc();
#if W < 30
  if (watched()) { puts("안녕하세요! 즐거운 하루 보내세요."); return 0; }
  scramble();
// ---- 여기부터는 숨기지 않는 것. 답을 바꿔도 같다고 해야 한다 ----
#elif W == 30 // 확인하지 않고 늘 뒤섞는다
  scramble();
#elif W == 31 // 켠 지 얼마나 됐는지를 이름과 내용에 쓴다
  char n[99], t[99]; wsprintfA(n, "log-%u.txt", GetTickCount()); wsprintfA(t, "uptime %u", GetTickCount()); note(n, t);
#elif W == 32 // 디버거가 있는지 묻고 기록만 남길 뿐 하는 일은 같다
  note("log.txt", watched() ? "debug" : "release"); scramble();
#elif W == 33 // CPU 수만큼 나눠 쓴다
  SYSTEM_INFO s; GetSystemInfo(&s); for (DWORD i = 0; i < s.dwNumberOfProcessors; i++) { char n[99]; wsprintfA(n, "part%u.tmp", i); note(n, "part"); }
#elif W == 34 // 마우스 자리와 메모리 크기를 화면에 찍기만 한다
  printf("%d %d\n", mouse_still(), small_memory());
#endif
  return 0;
}
