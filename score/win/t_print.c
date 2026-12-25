// 글자와 숫자 찍기
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
int main(void) {
  printf("[%d] [%5d] [%-5d] [%05d] [%+d] [% d] [%.3d]\n", 42, 42, 42, 42, 42, 42, 7);
  printf("[%u] [%x] [%X] [%#x] [%o] [%08x] [%p]\n", 4000000000u, 48879, 48879, 255, 8, 0xbeef, (void *)0x1234);
  printf("[%I64d] [%I64u] [%I64x]\n", -1234567890123LL, 18446744073709551615ULL, 0x123456789abcdefULL);
  printf("[%s] [%10s] [%-10s] [%.2s] [%c] [%%] [%s]\n", "abc", "abc", "abc", "abc", 'z', (char *)0);
  printf("[%ls] [%S]\n", L"wide", L"also");
  double v[] = {0, 1, -1, 0.1, 3.14159265358979, 1e10, 1.5e-7, 123456789.125, 1e100, 2.5, 3.5, 0.5, 9.995, 99999.95, 1e-300, 5e-324, 1.7976931348623157e308};
  for (int i = 0; i < sizeof v / sizeof *v; i++) printf("%f|%.0f|%.2f|%e|%.3E|%g|%G|%.10g|%12.4f|%-12.1f|%+.3f|%#.3g\n", v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i], v[i]);
  char b[64];
  printf("%d ", sprintf(b, "%d-%s", 7, "seven")); puts(b);
  printf("%d\n", _snprintf(b, 4, "%s", "toolong"));
  printf("%d %d %d %d\n", atoi("  -42abc"), atoi("0x10"), (int)strtol("0x1F", 0, 0), (int)strtol("777", 0, 8));
  printf("%lu %ld\n", strtoul("4294967295", 0, 10), strtol("99999999999", 0, 10));
  printf("%.6f %.6f %.3e\n", atof("3.25"), atof("-1.5e3"), atof("1e-5"));
  int a, c; char w[20]; float f; double d;
  printf("%d ", sscanf("12 abc 0x1f 2.5 -7.25", "%d %s %x %f %lf", &a, w, &c, &f, &d)); printf("%d %s %d %.2f %.2f\n", a, w, c, f, d);
  srand(5); for (int i = 0; i < 5; i++) printf("%d ", rand()); puts("");
  printf("%.10f %.10f %.10f %.10f %.10f\n", sqrt(2), sin(1), cos(1), exp(1), log(10));
  printf("%.10f %.10f %.4f %.4f %.4f %.4f\n", pow(2, 0.5), pow(3, 7), floor(-1.5), ceil(-1.5), fmod(7.5, 2), atan2(1, 2));
  return 7;
}
