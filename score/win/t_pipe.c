// 이름 있는 통로: 묻고 답하기, 덩어리째 읽기, 나중에 끝나는 일, 다른 프로그램과 말하기
#include <windows.h>
#include <stdio.h>
#define NAME "\\\\.\\pipe\\zh-test"
static DWORD n; static char b[200];
static int rd(HANDLE h, int cap) { memset(b, 0, sizeof b); n = 0; SetLastError(0); int ok = ReadFile(h, b, cap, &n, 0); printf("  read %d %lu [%s] %lu\n", ok, n, b, ok ? 0 : GetLastError()); return ok; }
static int wr(HANDLE h, const char *s) { n = 0; SetLastError(0); int ok = WriteFile(h, s, strlen(s), &n, 0); printf("  write %d %lu %lu\n", ok, n, ok ? 0 : GetLastError()); return ok; }
static HANDLE sv(int open, int mode, int max) { HANDLE h = CreateNamedPipeA(NAME, open, mode, max, 4096, 4096, 0, 0); return h; }
static HANDLE cl(DWORD acc, DWORD fl) { SetLastError(0); HANDLE h = CreateFileA(NAME, acc, 0, 0, OPEN_EXISTING, fl, 0); if (h == INVALID_HANDLE_VALUE) printf("  no %lu\n", GetLastError()); return h; }
static DWORD WINAPI echo(void *p) { // 서버 스레드: 손님을 기다려 대문자로 답한다
  HANDLE h = p; char x[100]; DWORD k, w; int ok = ConnectNamedPipe(h, 0); (void)ok;
  while (ReadFile(h, x, 100, &k, 0) && k) { for (DWORD i = 0; i < k; i++) if (x[i] >= 'a' && x[i] <= 'z') x[i] -= 32; WriteFile(h, x, k, &w, 0); }
  k = GetLastError(); FlushFileBuffers(h); DisconnectNamedPipe(h); CloseHandle(h); return k;
}
int main(int argc, char **argv) {
  if (argc > 1) { HANDLE h = cl(GENERIC_READ | GENERIC_WRITE, 0); char x[50] = {0}; WriteFile(h, "from child", 10, &n, 0); ReadFile(h, x, 50, &n, 0); return n == 4 && !strcmp(x, "okay") ? 42 : 1; }
  setvbuf(stdout, 0, _IONBF, 0);
  puts("none"); cl(GENERIC_READ, 0); printf("  wait %d %lu\n", WaitNamedPipeA(NAME, 10), GetLastError());
  puts("byte"); HANDLE s = sv(PIPE_ACCESS_DUPLEX, 0, 1), c; printf("  second %d %lu\n", sv(PIPE_ACCESS_DUPLEX, 0, 1) != INVALID_HANDLE_VALUE, GetLastError()); printf("  type %lu\n", GetFileType(s));
  rd(s, 10); wr(s, "x"); c = cl(GENERIC_READ | GENERIC_WRITE, 0); cl(GENERIC_READ, 0); printf("  wait %d %lu\n", WaitNamedPipeA(NAME, 10), GetLastError()); printf("  connect %d %lu\n", ConnectNamedPipe(s, 0), GetLastError());
  wr(c, "hello"); wr(c, " there"); rd(s, 3); rd(s, 100); wr(s, "answer"); DWORD av = 0, left = 0; char pk[20] = {0}; PeekNamedPipe(c, pk, 3, &n, &av, &left); printf("  peek %lu %lu %s\n", n, av, pk); rd(c, 100);
  DWORD fl, o, i, mx; GetNamedPipeInfo(s, &fl, &o, &i, &mx); printf("  info %lx %lu;", fl, mx); GetNamedPipeInfo(c, &fl, &o, &i, &mx); printf(" %lx %lu\n", fl, mx);
  wr(c, "last"); CloseHandle(c); rd(s, 100); rd(s, 100); wr(s, "gone"); printf("  connect %d %lu\n", ConnectNamedPipe(s, 0), GetLastError());
  printf("  cut %d", DisconnectNamedPipe(s)); printf(" %d %lu\n", DisconnectNamedPipe(s), GetLastError()); rd(s, 5); c = cl(GENERIC_READ, 0); CloseHandle(s);
  puts("message"); s = sv(PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 2); c = cl(GENERIC_READ | GENERIC_WRITE, 0); wr(c, "first"); wr(c, "second"); rd(s, 3); rd(s, 100); rd(s, 100);
  wr(s, "aa"); wr(s, "bbb"); rd(c, 100); DWORD m = PIPE_READMODE_MESSAGE; printf("  mode %d", SetNamedPipeHandleState(c, &m, 0, 0)); GetNamedPipeHandleStateA(c, &m, &i, 0, 0, 0, 0); printf(" %lx %lu\n", m, i); wr(s, "aa"); wr(s, "bbb"); PeekNamedPipe(c, 0, 0, 0, &av, &left); printf("  peek %lu %lu\n", av, left); rd(c, 100); rd(c, 100);
  CloseHandle(s); rd(c, 10); wr(c, "x"); CloseHandle(c);
  puts("one way"); s = sv(PIPE_ACCESS_INBOUND, 0, 1); cl(GENERIC_READ, 0); c = cl(GENERIC_WRITE, 0); wr(c, "in"); rd(s, 9); CloseHandle(c); CloseHandle(s);
  puts("thread"); s = sv(PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 3); HANDLE t = CreateThread(0, 0, echo, s, 0, 0); c = cl(GENERIC_READ | GENERIC_WRITE, 0); wr(c, "shout"); rd(c, 100); m = PIPE_READMODE_MESSAGE; SetNamedPipeHandleState(c, &m, 0, 0);
  memset(b, 0, 200); i = TransactNamedPipe(c, "both", 4, b, 100, &n, 0); printf("  transact %ld %lu %s\n", i, n, b); CloseHandle(c); WaitForSingleObject(t, INFINITE); GetExitCodeThread(t, &n); printf("  end %lu\n", n);
  s = sv(PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE, 3); t = CreateThread(0, 0, echo, s, 0, 0); memset(b, 0, 200); i = CallNamedPipeA(NAME, "call", 4, b, 100, &n, 1000); printf("  call %ld %lu %s\n", i, n, b); WaitForSingleObject(t, INFINITE);
  puts("overlapped"); s = sv(PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED, 0, 1); OVERLAPPED ov = {0}; ov.hEvent = CreateEventA(0, 1, 0, 0); i = ConnectNamedPipe(s, &ov); printf("  connect %ld %lu ev %lx", i, GetLastError(), WaitForSingleObject(ov.hEvent, 0)); c = cl(GENERIC_READ | GENERIC_WRITE, 0); printf(" then %lx %d\n", WaitForSingleObject(ov.hEvent, 1000), GetOverlappedResult(s, &ov, &n, 0));
  memset(b, 0, 200); i = ReadFile(s, b, 100, 0, &ov); printf("  read %ld %lu", i, GetLastError()); i = GetOverlappedResult(s, &ov, &n, 0); printf(" result %ld %lu\n", i, GetLastError()); wr(c, "late"); i = GetOverlappedResult(s, &ov, &n, 1); printf("  result %ld %lu %s\n", i, n, b);
  i = ReadFile(s, b, 100, 0, &ov); printf("  read %ld", i); CancelIo(s); i = GetOverlappedResult(s, &ov, &n, 1); printf(" cancel %ld %lu\n", i, GetLastError()); i = ReadFile(s, b, 100, 0, &ov); printf("  read %ld", i); CloseHandle(c); i = GetOverlappedResult(s, &ov, &n, 1); printf(" closed %ld %lu\n", i, GetLastError()); CloseHandle(s);
  puts("process"); s = sv(PIPE_ACCESS_DUPLEX, 0, 1); char me[400]; me[0] = '"'; GetModuleFileNameA(0, me + 1, 300); strcat(me, "\" child"); STARTUPINFOA si = {sizeof si}; PROCESS_INFORMATION pi; CreateProcessA(0, me, 0, 0, 0, 0, 0, 0, &si, &pi); i = ConnectNamedPipe(s, 0); printf("  %d\n", i || GetLastError() == 535); rd(s, 100); n = 0; GetNamedPipeClientProcessId(s, &n); printf("  who %d\n", n == pi.dwProcessId); wr(s, "okay"); WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &n); printf("  exit %lu\n", n); rd(s, 10);
}
