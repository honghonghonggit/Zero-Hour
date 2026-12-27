// C 라이브러리의 수학 함수. 컴파일러가 제 것을 끼워 넣지 못하게 이름으로 찾아서 부른다.
#include <stdio.h>
#include <windows.h>
typedef double (*F1)(double); typedef double (*F2)(double, double); typedef float (*G1)(float); typedef double (*F3)(double, int *);
static const double V[] = {0, -0.0, 1, -1, 0.5, -0.5, 2, 3, 10, 0.1, 1e-3, 1e-10, 1e-300, 1.5, 2.5, -2.5, 3.14159265358979, 1.5707963267949, 22, 100.25, -100.25, 700, 709.7, 710, 800, -745, -760, 12345.678, 1e6, 1e15, 1e22, 1e300, -1e300, 0.99999999, 1.00000001, 7.25, 24.5, 30.1, -8, 1023.5, 4.94065645841247e-324};
#define N (sizeof V / 8)
static void show(const char *n, int i, double r) { // 마지막 두 자리는 라이브러리마다 다를 수 있어서 14자리까지 본다
  if (r == 0) printf("%s[%d] 0\n", n, i); else if (r != r) printf("%s[%d] nan\n", n, i); else printf("%s[%d] %.13g\n", n, i, r);
}
int main() {
  HMODULE h = LoadLibraryA("msvcrt.dll"), h12 = LoadLibraryA("msvcr120.dll");
  static const char *a[] = {"sin", "cos", "tan", "asin", "acos", "atan", "exp", "log", "log10", "sqrt", "sinh", "cosh", "tanh", "floor", "ceil", "fabs", "_j0", "_j1", "_y0", "_y1", "_logb", "_chgsign"};
  static const char *b[] = {"pow", "fmod", "atan2", "_hypot", "_copysign", "_nextafter"};
  static const char *m[] = {"expm1", "log1p", "log2", "asinh", "acosh", "atanh", "cbrt", "erf", "erfc", "lgamma", "tgamma", "rint", "round", "trunc"};
  int *(*err)(void) = (void *)GetProcAddress(h, "_errno");
  for (int k = 0; k < sizeof a / sizeof *a; k++) { F1 p = (F1)GetProcAddress(h, a[k]); if (!p) { printf("%s 없음\n", a[k]); continue; } int big = a[k][0] == '_' && (a[k][1] == 'j' || a[k][1] == 'y');
    for (int i = 0; i < N; i++) { double x = V[i]; if ((big || strstr("sin cos tan", a[k])) && (x > 1e9 || x < -1e9)) continue; *err() = 0; double r = p(x); if (big && r == r && r < 1e15 && r > -1e15) printf("%s[%d] %.6f\n", a[k], i, r); else show(a[k], i, r); if (!big && !strstr("sinh cosh", a[k]) && *err()) printf("  errno %d\n", *err()); } }
  for (int k = 0; k < sizeof b / sizeof *b; k++) { F2 p = (F2)GetProcAddress(h, b[k]); for (int i = 0; i < N; i++) for (int j = 0; j < N; j += 1 + (k > 2) * 3) { double r = p(V[i], V[j]); char t[40]; sprintf(t, "%s %d", b[k], i); show(t, j, r); } }
  for (int k = 0; h12 && k < sizeof m / sizeof *m; k++) { F1 p = (F1)GetProcAddress(h12, m[k]); if (!p) { printf("%s 없음\n", m[k]); continue; } for (int i = 0; i < N; i++) show(m[k], i, p(V[i])); }
  F3 fr = (F3)GetProcAddress(h, "frexp"); double (*ld)(double, int) = (void *)GetProcAddress(h, "ldexp"), (*mo)(double, double *) = (void *)GetProcAddress(h, "modf");
  for (int i = 0; i < N; i++) { int e; double w, r = fr(V[i], &e); printf("%.15g %d %.15g ", r, e, ld(V[i], i * 7 - 90)); r = mo(V[i], &w); printf("%.15g %.15g\n", r, w); }
  // 십의 거듭제곱은 딱 떨어져야 한다
  F2 pw = (F2)GetProcAddress(h, "pow"); for (int i = -20; i <= 22; i++) printf("%.17g ", pw(10, i)); puts("");
  for (int i = 0; i < 60; i++) printf("%.14g %.14g ", pw(1.0 + i / 7.0, i / 3.0), pw(2, i / 12.0)); puts("");
  return 0;
}
