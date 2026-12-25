// 채점용: 오래 도는 프로그램. 메모리 8MB를 여기저기 고치며 파일도 가끔 쓴다.
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  unsigned *p = malloc(8 << 20), s = 1, h = 0;
  for (int r = 0; r < 40; r++) {
    for (int i = 0; i < 400000; i++) s = s * 1664525 + 1013904223, p[s >> 11] += s ^ i, h = h * 31 + p[s >> 13];
    FILE *f = fopen("log.txt", "a");
    fprintf(f, "%d %u %.3f\n", r, h, h / 1000.0);
    fclose(f);
  }
  printf("%u\n", h);
  return 0;
}
