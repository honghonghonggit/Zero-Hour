// 글자 함수, 정렬, 큰 수 계산
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <wchar.h>
static int cmp(const void *a, const void *b) { return *(int *)a - *(int *)b; }
static int cs(const void *a, const void *b) { return strcmp(*(char **)a, *(char **)b); }
int main(int argc, char **argv) {
  char b[200] = "hello";
  strcat(b, ", world"); puts(b); printf("%d %s %s %s\n", (int)strlen(b), strchr(b, 'w'), strrchr(b, 'o'), strstr(b, "lo"));
  printf("%d %d %d %d\n", strcmp("a", "b") < 0, strcmp("b", "a") > 0, _stricmp("ABC", "abc"), strncmp("abcd", "abxx", 2));
  for (char *t = strtok(strcpy(b, "a,b;;c d"), ",; "); t; t = strtok(0, ",; ")) printf("<%s>", t); puts("");
  int v[200]; unsigned s = 1; for (int i = 0; i < 200; i++) v[i] = (s = s * 1103515245 + 12345) >> 16 & 1023;
  qsort(v, 200, 4, cmp); for (int i = 0; i < 200; i += 13) printf("%d ", v[i]); puts("");
  char *w[] = {"pear", "apple", "fig", "date", "kiwi"}; qsort(w, 5, sizeof *w, cs); for (int i = 0; i < 5; i++) printf("%s ", w[i]); puts("");
  int k = v[50], *f = bsearch(&k, v, 200, 4, cmp); printf("%d\n", f && *f == k);
  char *p = 0; for (int i = 1; i < 3000; i *= 3) { p = realloc(p, i + 1); memset(p + i / 3, 'a' + i % 26, i - i / 3); p[i] = 0; } unsigned h = 0; for (char *q = p; *q; q++) h = h * 31 + *q; printf("%u %d\n", h, (int)strlen(p)); free(p);
  int *z = calloc(1000, 4), t = 0; for (int i = 0; i < 1000; i++) t |= z[i]; printf("%d\n", t); free(z);
  unsigned long long a = 1; for (int i = 2; i <= 20; i++) a *= i; printf("%I64u %I64u %d %I64d\n", a, a / 97, (int)(a % 97), (long long)-a / 1000007);
  printf("%d %d %c%c %d\n", !!isalpha('x'), !!isdigit('x'), toupper('q'), tolower('Q'), !!isspace('\t'));
  wchar_t u[40] = L"wide "; wcscat(u, L"text"); printf("%d %ls\n", (int)wcslen(u), u);
  memmove(b + 2, b, 6); printf("%d\n", memcmp("abc", "abd", 3)); printf("%d\n", argc);
  float x = 1.0f; double y = 0; for (int i = 1; i < 50; i++) { x = x * 1.1f - 0.05f; y += x / i; } printf("%.4f %.4f %d %d\n", x, y, (int)y, (int)(unsigned)(y * 1000));
  return 0;
}
