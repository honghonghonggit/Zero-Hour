// 함수 없이 시각과 버전을 보는 자리(KUSER_SHARED_DATA)
#include <windows.h>
#include <stdio.h>
#define W(t, o) (*(volatile t *)(0x7ffe0000 + (o)))
int main(void) {
  ULONGLONG a = W(ULONGLONG, 0x14), f; DWORD t = GetTickCount(), n = W(DWORD, 0x320); GetSystemTimeAsFileTime((FILETIME *)&f);
  printf("time %d", f - a < 1000000); long d = (long)((ULONGLONG)W(DWORD, 0x320) * W(DWORD, 4) >> 24) - (long)t; printf(" tick %d", d > -100 && d < 100);
  while (W(DWORD, 0x320) == n); puts(" spin"); // 함수를 부르지 않고 시계만 보며 기다리기
  DWORD k; SetLastError(0); printf("write %d", WriteProcessMemory(GetCurrentProcess(), (void *)0x7ffe0000, &k, 4, 0)); MEMORY_BASIC_INFORMATION m; VirtualQuery((void *)0x7ffe0000, &m, sizeof m); printf(" %lx %lx\n", m.State, m.Protect);
  printf("%d %d\n", W(DWORD, 0x264), IsProcessorFeaturePresent(10) == W(BYTE, 0x274 + 10));
}
