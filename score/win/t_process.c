// 프로그램이 프로그램을 켜고, 기다리고, 통로와 공유 메모리로 주고받기. 자기 자신을 다시 켜서 시험한다.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <process.h>
#include <io.h>
#include <fcntl.h>
#include <tlhelp32.h>
#include <shellapi.h>
static char me[MAX_PATH];
static HANDLE start(const char *args, DWORD fl, HANDLE in, HANDLE out, PROCESS_INFORMATION *pi) {
  char line[600]; STARTUPINFOA si = {sizeof si}; sprintf(line, "\"%s\" %s", me, args);
  if (in || out) { si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = in ? in : GetStdHandle(-10); si.hStdOutput = out ? out : GetStdHandle(-11); si.hStdError = GetStdHandle(-12); }
  if (!CreateProcessA(NULL, line, NULL, NULL, TRUE, fl, NULL, NULL, &si, pi)) { printf("못 켬 %lu\n", GetLastError()); return NULL; }
  return pi->hProcess;
}
static DWORD wait(PROCESS_INFORMATION *pi) { DWORD c; fflush(stdout); WaitForSingleObject(pi->hProcess, INFINITE); GetExitCodeProcess(pi->hProcess, &c); CloseHandle(pi->hThread); CloseHandle(pi->hProcess); return c; }
static int child(int n, char **v) {
  if (!strcmp(v[1], "echo")) { for (int i = 1; i < n; i++) printf("[%s]", v[i]); printf("\n"); return 7; }
  if (!strcmp(v[1], "upper")) { int c; _setmode(0, _O_BINARY); while ((c = getchar()) != EOF) putchar(c >= 'a' && c <= 'z' ? c - 32 : c); return 0; }
  if (!strcmp(v[1], "env")) { char b[99] = "(없음)"; GetEnvironmentVariableA("ZH_ONE", b, 99); printf("env %s\n", b); return 0; }
  if (!strcmp(v[1], "crash")) { SetErrorMode(3); *(volatile int *)4 = 1; return 0; }
  if (!strcmp(v[1], "forever")) { for (;;) Sleep(10); }
  if (!strcmp(v[1], "share")) {
    HANDLE m = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, "zh-map"), go = OpenEventA(EVENT_ALL_ACCESS, FALSE, "zh-go"), ok = OpenEventA(EVENT_ALL_ACCESS, FALSE, "zh-ok"), mx = OpenMutexA(MUTEX_ALL_ACCESS, FALSE, "zh-mx");
    int *p = MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, 0); WaitForSingleObject(go, INFINITE); printf("받은 값 %d\n", p[0]); fflush(stdout); p[1] = p[0] * 2;
    for (int i = 0; i < 2000; i++) { WaitForSingleObject(mx, INFINITE); p[2]++; ReleaseMutex(mx); } SetEvent(ok); return 0;
  }
  if (!strcmp(v[1], "inherit")) { HANDLE h = (HANDLE)strtoul(v[2], 0, 0); DWORD k; printf("쓰기 %d\n", WriteFile(h, "from child\r\n", 12, &k, NULL)); return 0; }
  if (!strcmp(v[1], "tree")) { PROCESS_INFORMATION pi; int d = atoi(v[2]); if (d) { char a[30]; sprintf(a, "tree %d", d - 1); start(a, 0, 0, 0, &pi); DWORD c = wait(&pi); printf("깊이 %d 안쪽 %lu\n", d, c); return c + d; } return 100; }
  return 1;
}
int main(int n, char **v) {
  GetModuleFileNameA(NULL, me, MAX_PATH);
  if (n > 1) return child(n, v);
  PROCESS_INFORMATION pi; DWORD c, k; SECURITY_ATTRIBUTES sa = {12, NULL, TRUE};
  start("echo \"두 낱말\" a\\\"b \"c\\\\\" d", 0, 0, 0, &pi); printf("끝 %lu\n", wait(&pi));
  // 멈춘 채로 켜기
  start("echo late", CREATE_SUSPENDED, 0, 0, &pi); fflush(stdout); printf("아직 %lx\n", WaitForSingleObject(pi.hProcess, 50)); GetExitCodeProcess(pi.hProcess, &c); printf("코드 %lu\n", c); fflush(stdout); printf("풀기 %lu\n", ResumeThread(pi.hThread)); wait(&pi);
  // 통로 두 개
  HANDLE ir, iw, or, ow; CreatePipe(&ir, &iw, &sa, 0); CreatePipe(&or, &ow, &sa, 0); SetHandleInformation(iw, 1, 0); SetHandleInformation(or, 1, 0);
  start("upper", 0, ir, ow, &pi); CloseHandle(ir); CloseHandle(ow); WriteFile(iw, "hello pipe", 10, &k, NULL); CloseHandle(iw);
  char b[256]; int got = 0; while (ReadFile(or, b + got, 100, &k, NULL) && k) got += k; b[got] = 0; printf("통로 %s, 끝난 까닭 %lu\n", b, GetLastError()); CloseHandle(or); printf("끝 %lu\n", wait(&pi));
  // 환경
  SetEnvironmentVariableA("ZH_ONE", "하나"); start("env", 0, 0, 0, &pi); wait(&pi); { char block[] = "SystemRoot=C:\\windows\0ZH_ONE=other\0"; char l[400]; STARTUPINFOA si = {sizeof si}; sprintf(l, "\"%s\" env", me); CreateProcessA(me, l, 0, 0, 0, 0, block, 0, &si, &pi); wait(&pi); }
  // 잘못 끝나기, 강제로 끝내기
  start("crash", 0, 0, 0, &pi); printf("오류 %lx\n", wait(&pi)); start("forever", 0, 0, 0, &pi); Sleep(30); printf("끄기 %d\n", TerminateProcess(pi.hProcess, 33)); printf("끝 %lu\n", wait(&pi));
  // 이름 있는 물건들로 주고받기
  HANDLE m = CreateFileMappingA((HANDLE)-1, NULL, PAGE_READWRITE, 0, 4096, "zh-map"), go = CreateEventA(0, 0, 0, "zh-go"), ok = CreateEventA(0, 0, 0, "zh-ok"), mx = CreateMutexA(0, 0, "zh-mx"); int *p = MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, 0);
  p[0] = 21; fflush(stdout); start("share", 0, 0, 0, &pi); SetEvent(go); for (int i = 0; i < 2000; i++) { WaitForSingleObject(mx, INFINITE); p[2]++; ReleaseMutex(mx); } WaitForSingleObject(ok, INFINITE); wait(&pi); printf("공유 %d %d\n", p[1], p[2]);
  // 손잡이 물려주기
  HANDLE f = CreateFileA("inh.txt", GENERIC_READ | GENERIC_WRITE, 3, &sa, CREATE_ALWAYS, 0, NULL); WriteFile(f, "from parent\r\n", 13, &k, NULL); sprintf(b, "inherit %lu", (DWORD)f); start(b, 0, 0, 0, &pi); wait(&pi); SetFilePointer(f, 0, 0, 0); ReadFile(f, b, 200, &k, 0); b[k] = 0; printf("%s", b); CloseHandle(f);
  // 남의 메모리
  start("forever", CREATE_SUSPENDED, 0, 0, &pi); char *far_ = VirtualAllocEx(pi.hProcess, NULL, 4096, MEM_COMMIT, PAGE_READWRITE); SIZE_T z; printf("쓰기 %d", WriteProcessMemory(pi.hProcess, far_, "reach", 6, &z)); printf(" %lu", (DWORD)z); char r[8] = ""; ReadProcessMemory(pi.hProcess, far_, r, 6, &z); printf(" %s", r); MEMORY_BASIC_INFORMATION mi; VirtualQueryEx(pi.hProcess, far_, &mi, sizeof mi); printf(" %lx %lx\n", mi.State, mi.Protect); TerminateProcess(pi.hProcess, 0); wait(&pi);
  start("tree 3", 0, 0, 0, &pi); printf("나무 %lu\n", wait(&pi));
  // 목록에서 자식 찾기
  start("forever", 0, 0, 0, &pi); HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32 e = {sizeof e}; int seen = 0; for (int o = Process32First(s, &e); o; o = Process32Next(s, &e)) if (e.th32ProcessID == pi.dwProcessId) seen = e.th32ParentProcessID == GetCurrentProcessId(); CloseHandle(s); HANDLE o = OpenProcess(PROCESS_ALL_ACCESS, 0, pi.dwProcessId); printf("목록 %d 열기 %d\n", seen, o != 0); TerminateProcess(o, 5); CloseHandle(o); printf("끝 %lu\n", wait(&pi));
  // C 라이브러리의 켜기
  fflush(stdout); printf("spawn %d\n", (int)_spawnl(_P_WAIT, me, "t", "echo", "x y", NULL)); fflush(stdout); int id = _spawnl(_P_NOWAIT, me, "t", "echo", "nowait", NULL), st; _cwait(&st, id, 0); printf("cwait %d\n", st); printf("없는 것 %d\n", (int)_spawnl(_P_WAIT, "nothing-here.exe", "t", NULL)); 
  sprintf(b, "\"%s\" echo popen 2>&1", me); { char q[600]; sprintf(q, "\"%s\"", b); FILE *g = _popen(q, "r"); char l[200]; while (fgets(l, 200, g)) printf("popen: %s", l); printf("pclose %d\n", _pclose(g)); }
  { STARTUPINFOA si = {sizeof si}; char l[] = "no-such-program.exe a"; printf("없음 %d", CreateProcessA(0, l, 0, 0, 0, 0, 0, 0, &si, &pi)); printf(" %lu\n", GetLastError()); }
  { SHELLEXECUTEINFOA x = {sizeof x, SEE_MASK_NOCLOSEPROCESS, 0, "open", me, "tree 0", 0, 0}; printf("셸 %d", ShellExecuteExA(&x)); WaitForSingleObject(x.hProcess, INFINITE); GetExitCodeProcess(x.hProcess, &c); printf(" %lu\n", c); }
  return 0;
}
