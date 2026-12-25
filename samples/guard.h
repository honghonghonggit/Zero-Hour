// 견본이 가짜 PC 밖에서는 아무 일도 하지 않게 막는 장치. 세 가지가 모두 맞아야 움직인다.
//  1. 컴퓨터 이름이 ZERO-HOUR
//  2. C:\Zero-Hour\FAKE-PC.txt 에 정해진 글이 들어 있음
//  3. 다루는 파일은 언제나 C:\Zero-Hour\ 아래 (경로가 코드에 박혀 있음)
#ifndef GUARD_H
#define GUARD_H
#include <windows.h>
#define HOME L"C:\\Zero-Hour\\"
static const char MARK[] = "This is the Zero-Hour fake PC. Nothing here is real.";

static int in_fake_pc(void) {
  WCHAR name[64];
  DWORD n = 64;
  if (!GetComputerNameW(name, &n) || lstrcmpW(name, L"ZERO-HOUR")) return 0;
  HANDLE h = CreateFileW(HOME L"FAKE-PC.txt", GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
  if (h == INVALID_HANDLE_VALUE) return 0;
  char b[sizeof MARK] = {0};
  DWORD got = 0;
  ReadFile(h, b, sizeof MARK - 1, &got, 0);
  CloseHandle(h);
  return got == sizeof MARK - 1 && !lstrcmpA(b, MARK);
}
static void need_fake_pc(void) {
  if (in_fake_pc()) return;
  MessageBoxW(0, L"이 프로그램은 Zero-Hour의 가짜 PC에서만 움직이는 연습용 견본입니다.\n아무 일도 하지 않고 끝냅니다.", L"Zero-Hour", 0);
  ExitProcess(1);
}
#endif
