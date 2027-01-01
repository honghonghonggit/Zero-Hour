// 분석 중인지 확인하는 방법을 한 번에 하나씩 해 보고 답을 찍는 시험. 확인만 하고, 답에 따라 하는 일을 바꾸지 않는다.
// 진짜 윈도우에서 켜도 아무 해가 없다: 읽기와 묻기뿐이다.
#include <winsock2.h>
#include <windows.h>
#include <tlhelp32.h>
#include <intrin.h>
#include <stdio.h>
#include <string.h>

typedef LONG(WINAPI *Info)(HANDLE, int, void *, ULONG, ULONG *);
typedef LONG(WINAPI *Sys)(int, void *, ULONG, ULONG *);
typedef LONG(WINAPI *SetT)(HANDLE, int, void *, ULONG);
static FARPROC nt(const char *n) { return GetProcAddress(GetModuleHandleA("ntdll.dll"), n); }
static LONG CALLBACK skip(EXCEPTION_POINTERS *e) {
  DWORD c = e->ExceptionRecord->ExceptionCode;
#ifdef _WIN64
  DWORD64 *ip = &e->ContextRecord->Rip;
#else
  DWORD *ip = &e->ContextRecord->Eip;
#endif
  printf("예외 %08lx\n", c);
  *ip = (ULONG_PTR)e->ExceptionRecord->ExceptionAddress + (c == 0x80000003 ? *(BYTE *)*ip == 0xcd ? 2 : 1 : c == 0xc000001d ? 4 : 1);
  return EXCEPTION_CONTINUE_EXECUTION;
}
static char *peb(void) {
#ifdef _WIN64
  return (char *)__readgsqword(0x60);
#else
  return (char *)__readfsdword(0x30);
#endif
}
static int key(HKEY root, const char *p) { HKEY h; if (RegOpenKeyExA(root, p, 0, KEY_READ, &h)) return 0; RegCloseKey(h); return 1; }
static int has(const char *list[]) {
  HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  PROCESSENTRY32 e = {sizeof e};
  int n = 0;
  for (BOOL ok = Process32First(s, &e); ok; ok = Process32Next(s, &e)) for (int i = 0; list && list[i]; i++) n += !_stricmp(e.szExeFile, list[i]);
  CloseHandle(s);
  return n;
}

int main(void) {
  int r = 0;
#if W == 1
  r = IsDebuggerPresent();
#elif W == 2
  BOOL b = 0; CheckRemoteDebuggerPresent(GetCurrentProcess(), &b); r = b;
#elif W == 3
  ULONG_PTR p = 0; ((Info)nt("NtQueryInformationProcess"))(GetCurrentProcess(), 7, &p, sizeof p, 0); r = p != 0;
#elif W == 4
  r = peb()[2];
#elif W == 5
#ifdef _WIN64
  r = *(DWORD *)(peb() + 0xbc) & 0x70;
#else
  r = *(DWORD *)(peb() + 0x68) & 0x70;
#endif
#elif W == 6
  ((SetT)nt("NtSetInformationThread"))(GetCurrentThread(), 0x11, 0, 0);
#elif W == 7
  CONTEXT c = {0}; c.ContextFlags = CONTEXT_DEBUG_REGISTERS; GetThreadContext(GetCurrentThread(), &c); r = c.Dr0 || c.Dr1 || c.Dr2 || c.Dr3;
#elif W == 8
  AddVectoredExceptionHandler(1, skip); __asm__ volatile("int3");
#elif W == 9
  BYTE b[2] = {0}; ((Sys)nt("NtQuerySystemInformation"))(0x23, b, 2, 0); r = b[0];
#elif W == 10
  r = FindWindowA("OLLYDBG", 0) != 0;
#elif W == 11
  const char *v[] = {"x64dbg.exe", "wireshark.exe", "vmtoolsd.exe", 0}; r = has(v);
#elif W == 12
  int v[4]; __cpuid(v, 1); r = v[2] >> 31 & 1;
#elif W == 13
  int v[4]; char s[13] = {0}; __cpuid(v, 0x40000000); memcpy(s, v + 1, 12); printf("[%s]\n", s);
#elif W == 14
  r = key(HKEY_LOCAL_MACHINE, "SOFTWARE\\VMware, Inc.\\VMware Tools");
#elif W == 15
  r = GetFileAttributesA("C:\\Windows\\System32\\drivers\\VBoxGuest.sys") != INVALID_FILE_ATTRIBUTES;
#elif W == 16
  r = GetModuleHandleA("SbieDll.dll") != 0;
#elif W == 17
  char s[256] = {0}; DWORD n = sizeof s; HKEY h;
  if (!RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System", 0, KEY_READ, &h)) r = RegQueryValueExA(h, "SystemBiosVersion", 0, 0, (BYTE *)s, &n) == 0;
#elif W == 18
  AddVectoredExceptionHandler(1, skip);
  unsigned a = 0x564d5868, b = 0, c = 10, d = 0x5658; __asm__ volatile("inl %%dx, %%eax" : "+a"(a), "+b"(b), "+c"(c), "+d"(d)); r = b == 0x564d5868;
#elif W == 19
  BYTE t[10] = {0}; __asm__ volatile("sidt %0" : "=m"(t)); r = t[5] == 0xff;
#elif W == 20
  MEMORYSTATUSEX m = {sizeof m}; GlobalMemoryStatusEx(&m); r = m.ullTotalPhys < 2ull << 30;
#elif W == 21
  DWORD a = GetTickCount(); Sleep(2000); r = GetTickCount() - a < 1900;
#elif W == 22
  unsigned long long a = __rdtsc(); int v[4]; __cpuid(v, 0); r = __rdtsc() - a > 100000;
#elif W == 23
  POINT a, b; GetCursorPos(&a); Sleep(1000); GetCursorPos(&b); r = a.x == b.x && a.y == b.y;
#elif W == 24
  LASTINPUTINFO i = {sizeof i}; GetLastInputInfo(&i); r = GetTickCount() - i.dwTime > 60000;
#elif W == 25
  char n[99]; DWORD k = sizeof n; GetUserNameA(n, &k); r = !_stricmp(n, "sandbox") || !_stricmp(n, "maltest");
#elif W == 26
  char p[MAX_PATH]; WIN32_FIND_DATAA f; GetEnvironmentVariableA("APPDATA", p, MAX_PATH); strcat(p, "\\Microsoft\\Windows\\Recent\\*");
  HANDLE h = FindFirstFileA(p, &f); if (h != INVALID_HANDLE_VALUE) { do r++; while (FindNextFileA(h, &f)); FindClose(h); }
#elif W == 50 // 화면 시험(web.cjs)이 쓰는 여러 가지 묶음
  r = IsDebuggerPresent() + peb()[2] + key(HKEY_LOCAL_MACHINE, "SOFTWARE\\VMware, Inc.\\VMware Tools");
  int v[4]; __cpuid(v, 0x40000000);
  MEMORYSTATUSEX m = {sizeof m}; GlobalMemoryStatusEx(&m);
  DWORD t = GetTickCount(); Sleep(2000); r += GetTickCount() - t < 1900;
  LASTINPUTINFO i = {sizeof i}; GetLastInputInfo(&i);
// ---- 여기부터는 확인이 아닌 보통 일. 아무것도 적히지 않아야 한다 ----
#elif W == 40
  int v[4]; __cpuid(v, 1); r = v[3] >> 26 & 1;
#elif W == 41
  DWORD a = GetTickCount(); for (int i = 0; i < 20; i++) Sleep(50); r = GetTickCount() - a >= 1000;
#elif W == 42
  volatile double x = 1; DWORD a = GetTickCount(); for (int i = 0; i < 200000; i++) x = x * 1.0000001; r = x > 1 && GetTickCount() >= a;
#elif W == 43
  POINT a; for (int i = 0; i < 50; i++) { GetCursorPos(&a); Sleep(16); } r = a.x >= 0;
#elif W == 44
  r = *(int *)(peb() + 8) != 0;
#elif W == 45
  CONTEXT c = {0}; c.ContextFlags = CONTEXT_FULL; GetThreadContext(GetCurrentThread(), &c); r = c.ContextFlags != 0;
#elif W == 46
  r = key(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run");
#elif W == 47
  unsigned long long a = __rdtsc(); volatile int x = 0; for (int i = 0; i < 1000; i++) x += i; r = __rdtsc() > a;
#endif
  printf("%d\n", r);
  return 0;
}
