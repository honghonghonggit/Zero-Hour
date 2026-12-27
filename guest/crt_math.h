// 수학 함수. 80비트로 셈한 뒤 마지막에 한 번만 64비트로 반올림해서, 진짜 C 라이브러리와 끝자리까지 거의 같다.
// 프로그램은 계산기(FPU)를 53비트로 맞춰 두고 도므로 들어올 때 64비트로 바꾸고 나갈 때 되돌린다.
// 셈하는 함수에 noipa를 붙인 것은 컴파일러가 셈을 이 전환 바깥으로 옮기지 못하게 하려는 것이다.
typedef long double L;
#define KERNEL static __attribute__((noipa)) L
static __attribute__((noipa)) wch wide_on(void) { wch o, n; __asm__ volatile("fnstcw %0" : "=m"(o)); n = 0x37f; __asm__ volatile("fldcw %0" : : "m"(n)); return o; }
static __attribute__((noipa)) void wide_off(wch o) { __asm__ volatile("fnclex\nfldcw %0" : : "m"(o)); }
#define WIDE(T, e) wch cw_ = wide_on(); volatile T r_ = (e); wide_off(cw_); return r_

#define BITS(x) (*(u64 *)&(x))
#define NEG0(x) (BITS(x) >> 63)
#define EXPO(x) ((u32)(BITS(x) >> 52) & 0x7ff)
static const u64 qnan_bits = 0xfff8000000000000ull, inf_bits = 0x7ff0000000000000ull;
#define NAN_ (*(double *)&qnan_bits)
#define INF_ (*(double *)&inf_bits)
X int _isnan(double x) { return (BITS(x) << 1) > 0x7ffull << 53; }
X int _finite(double x) { return EXPO(x) != 0x7ff; }
static double domain(void) { *_errno() = 33; return NAN_; }
static double range(double v) { *_errno() = 34; return v; }

static double rnd(double x, int m) {
  wch a, b;
  __asm__ volatile("fnstcw %0" : "=m"(a));
  b = (a & ~0xc00) | m;
  __asm__ volatile("fldcw %1\nfldl %0\nfrndint\nfstpl %0\nfldcw %2" : "+m"(x) : "m"(b), "m"(a) : "st");
  return x;
}
X double floor(double x) { return rnd(x, 0x400); }
X double ceil(double x) { return rnd(x, 0x800); }
X double trunc(double x) { return rnd(x, 0xc00); }
X double rint(double x) { return rnd(x, 0); }
X double nearbyint(double x) { return rnd(x, 0); }
X double round(double x) { double t = trunc(x), d = x - t; return d >= 0.5 ? t + 1 : d <= -0.5 ? t - 1 : t; }
X double fabs(double x) { u64 b = BITS(x) << 1 >> 1; return *(double *)&b; }

KERNEL k_int(L x) { __asm__("frndint" : "+t"(x)); return x; }
/** x * 2^n */
KERNEL k_scale(L x, L n) { L r; __asm__("fscale" : "=t"(r) : "0"(x), "u"(n)); return r; }
/** 2^v - 1. |v| <= 1일 때만 */
KERNEL k_2m1(L v) { __asm__("f2xm1" : "+t"(v)); return v; }
KERNEL k_2(L v) { L n = k_int(v); return k_scale(k_2m1(v - n) + 1, n); }
/** y * log2(x) */
KERNEL k_ylog2(L y, L x) { L r; __asm__("fyl2x" : "=t"(r) : "0"(x), "u"(y) : "st(1)"); return r; }
KERNEL k_ylog2p1(L y, L x) { L r; __asm__("fyl2xp1" : "=t"(r) : "0"(x), "u"(y) : "st(1)"); return r; }
#define LN2 0.693147180559945309417232121458176568L
#define LOG10_2 0.301029995663981195213738894724493027L
#define LOG2E 1.44269504088896340735992468100189214L
#define PI_ 3.14159265358979323846264338327950288L
KERNEL k_exp(L x) { return k_2(x * LOG2E); }
KERNEL k_expm1(L x) { L v = x * LOG2E; return v > -0.5L && v < 0.5L ? k_2m1(v) : k_2(v) - 1; }
KERNEL k_log(L x) { return k_ylog2(LN2, x); }
KERNEL k_log1p(L x) { return x > -0.29L && x < 0.29L ? k_ylog2p1(LN2, x) : k_ylog2(LN2, 1 + x); }
KERNEL k_sqrt(L x) { __asm__("fsqrt" : "+t"(x)); return x; }
KERNEL k_atan2(L y, L x) { L r; __asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)"); return r; }
KERNEL k_mod(L x, L y) { L r; __asm__("1: fprem\nfnstsw %%ax\ntestb $4,%%ah\njnz 1b" : "=t"(r) : "0"(x), "u"(y) : "ax", "cc"); return r; }
/** 가장 가까운 배수를 뺀 나머지. q에 몫의 아래 세 자리 */
KERNEL k_rem(L x, L y, int *q) {
  L r; wch s;
  __asm__("1: fprem1\nfnstsw %%ax\ntestb $4,%%ah\njnz 1b" : "=t"(r), "=a"(s) : "0"(x), "u"(y) : "cc");
  if (q) *q = (s >> 8 & 1) << 2 | (s >> 14 & 1) << 1 | s >> 9 & 1;
  return r;
}
/** 각도를 -45도에서 45도 사이로 줄인다. 원주율의 절반을 셋으로 나눠 빼서 큰 각도에서도 자릿수를 잃지 않는다 */
KERNEL k_reduce(double x, int *quad) {
  if (x > -0.7853 && x < 0.7853) { *quad = 0; return x; }
  L a = x, n;
  if (x > 1073741824.0 || x < -1073741824.0) { int q; a = k_rem(x, PI_ / 2, &q); *quad = x < 0 ? -q & 3 : q; return a; }
  n = k_int(a * (2 / PI_)); *quad = (int)n & 3;
  // 앞의 세 조각은 아래 스무 자리가 0인 배정도 값이라 n을 곱해도 딱 떨어진다. L을 붙이면 다른 값이 된다
  return ((a - n * (L)1.57079632673412561417e+00) - n * (L)6.07710050630396597660e-11) - n * (L)2.02226624879595063154e-21;
}
KERNEL k_trig(double x, int shift) { // shift 1이면 코사인
  int q; L r = k_reduce(x, &q);
  q += shift;
  if (q & 1) __asm__("fcos" : "+t"(r)); else __asm__("fsin" : "+t"(r));
  return q & 2 ? -r : r;
}
KERNEL k_tan(double x) { int q; L r = k_reduce(x, &q), s = r, c = r; __asm__("fsin" : "+t"(s)); __asm__("fcos" : "+t"(c)); return q & 1 ? -c / s : s / c; }
/** 정수 지수는 곱하기로. 10의 거듭제곱 같은 값이 딱 떨어져야 한다 */
KERNEL k_powi(L x, u32 n) { L r = 1; for (;; x *= x) { if (n & 1) r *= x; if (!(n >>= 1)) return r; } }
KERNEL k_pow(L a, double y) { return k_2(k_ylog2(y, a)); }
KERNEL k_inv(L x) { return 1 / x; }

#ifdef _WIN64
X double sqrt(double x) { if (_isnan(x)) return x; if (x < 0) return domain(); __asm__("sqrtsd %0,%0" : "+x"(x)); return x; }
#else
X double sqrt(double x) { if (_isnan(x)) return x; if (x < 0) return domain(); WIDE(double, k_sqrt(x)); }
#endif
X double sin(double x) { if (!_finite(x)) return _isnan(x) ? x : domain(); if (!x) return x; WIDE(double, k_trig(x, 0)); }
X double cos(double x) { if (!_finite(x)) return _isnan(x) ? x : domain(); WIDE(double, k_trig(x, 1)); }
X double tan(double x) { if (!_finite(x)) return _isnan(x) ? x : domain(); if (!x) return x; WIDE(double, k_tan(x)); }
X double atan(double x) { if (_isnan(x)) return x; WIDE(double, k_atan2(x, 1)); }
X double atan2(double y, double x) { if (_isnan(x)) return x; if (_isnan(y)) return y; WIDE(double, k_atan2(y, x)); }
KERNEL k_asin(L x) { return k_atan2(x, k_sqrt((1 - x) * (1 + x))); }
KERNEL k_acos(L x) { return k_atan2(k_sqrt((1 - x) * (1 + x)), x); }
X double asin(double x) { if (_isnan(x)) return x; if (x < -1 || x > 1) return domain(); WIDE(double, k_asin(x)); }
X double acos(double x) { if (_isnan(x)) return x; if (x < -1 || x > 1) return domain(); WIDE(double, k_acos(x)); }
static double log_with(double x, L unit) {
  if (_isnan(x)) return x;
  if (x < 0) return domain();
  if (!x) return range(-INF_);
  if (!_finite(x)) return x;
  WIDE(double, k_ylog2(unit, x));
}
X double log(double x) { return log_with(x, LN2); }
X double log10(double x) { return log_with(x, LOG10_2); }
X double log2(double x) { return log_with(x, 1); }
static double exp_wide(double x) { WIDE(double, k_exp(x)); }
X double exp(double x) {
  if (_isnan(x)) return x;
  if (!_finite(x)) return x < 0 ? 0 : x;
  if (x > 709.782712893384) return range(INF_);
  if (x < -745.1332191019412) return 0;
  return exp_wide(x);
}
static double exp2_wide(double x) { WIDE(double, k_2(x)); }
X double exp2(double x) { if (_isnan(x)) return x; if (!_finite(x)) return x < 0 ? 0 : x; if (x >= 1024) return range(INF_); if (x < -1075) return range(0); return exp2_wide(x); }
static double expm1_wide(double x) { WIDE(double, k_expm1(x)); }
X double expm1(double x) { if (_isnan(x) || !x) return x; if (!_finite(x)) return x < 0 ? -1 : x; if (x > 709.782712893384) return range(INF_); return expm1_wide(x); }
static double log1p_wide(double x) { WIDE(double, k_log1p(x)); }
X double log1p(double x) { if (_isnan(x) || !x) return x; if (x < -1) return domain(); if (x == -1) return range(-INF_); if (!_finite(x)) return x; return log1p_wide(x); }

static double powi_wide(double x, int n) { WIDE(double, n < 0 ? k_inv(k_powi(x, -n)) : k_powi(x, n)); }
static double pow_wide(double x, double y) { WIDE(double, k_pow(x, y)); }
X double pow(double x, double y) {
  if (!y || x == 1) return 1;
  if (_isnan(x)) return x;
  if (_isnan(y)) return y;
  double a = fabs(x);
  int whole = !_finite(y) || floor(y) == y, odd = _finite(y) && fabs(y) < 9007199254740992.0 && whole && floor(y / 2) * 2 != y, neg = NEG0(x) && odd;
  if (!_finite(y)) return a == 1 ? 1 : (a > 1) == (y > 0) ? INF_ : 0;
  if (!x) { if (y > 0) return neg ? -0.0 : 0; return range(neg ? -INF_ : INF_); }
  if (!_finite(x)) { double r = y > 0 ? INF_ : 0; return neg ? -r : r; }
  if (x < 0 && !whole) return domain();
  double r = whole && fabs(y) <= 1024 ? powi_wide(a, (int)y) : pow_wide(a, y);
  if (!_finite(r) || !r) range(0);
  return neg ? -r : r;
}
X double fmod(double x, double y) { if (_isnan(x)) return x; if (_isnan(y)) return y; if (!y || !_finite(x)) return domain(); if (!_finite(y)) return x; WIDE(double, k_mod(x, y)); }
X double remainder(double x, double y) { if (_isnan(x)) return x; if (_isnan(y)) return y; if (!y || !_finite(x)) return domain(); if (!_finite(y)) return x; WIDE(double, k_rem(x, y, NULL)); }
X double remquo(double x, double y, int *q) {
  *q = 0; if (_isnan(x)) return x; if (_isnan(y)) return y; if (!y || !_finite(x)) return domain(); if (!_finite(y)) return x;
  int k; wch o = wide_on(); volatile double r = k_rem(x, y, &k); wide_off(o); *q = NEG0(x) != NEG0(y) ? -k : k; return r;
}
KERNEL k_sinh(L a) { L t = k_expm1(a); return (t + t / (t + 1)) / 2; }
KERNEL k_cosh(L a) { L e = k_exp(a); return (e + 1 / e) / 2; }
KERNEL k_tanh(L a) { L t = k_expm1(2 * a); return t / (t + 2); }
static double sinh_wide(double a) { WIDE(double, k_sinh(a)); }
X double sinh(double x) { if (!_finite(x) || !x) return x; double a = fabs(x), r = a > 710.4758600739439 ? range(INF_) : sinh_wide(a); return x < 0 ? -r : r; }
static double cosh_wide(double a) { WIDE(double, k_cosh(a)); }
X double cosh(double x) { if (!_finite(x)) return _isnan(x) ? x : INF_; double a = fabs(x); return a > 710.4758600739439 ? range(INF_) : cosh_wide(a); }
static double tanh_wide(double a) { WIDE(double, k_tanh(a)); }
X double tanh(double x) { if (_isnan(x) || !x) return x; double a = fabs(x), r = a > 22 ? 1 : tanh_wide(a); return x < 0 ? -r : r; }
KERNEL k_asinh(L a) { return k_log1p(a + a * a / (1 + k_sqrt(a * a + 1))); }
static double asinh_wide(double a) { WIDE(double, k_asinh(a)); }
X double asinh(double x) { if (!_finite(x) || !x) return x; double r = asinh_wide(fabs(x)); return x < 0 ? -r : r; }
KERNEL k_acosh(L x) { L t = x - 1; return k_log1p(t + k_sqrt(t * t + 2 * t)); }
X double acosh(double x) { if (_isnan(x)) return x; if (x < 1) return domain(); if (!_finite(x)) return x; WIDE(double, k_acosh(x)); }
KERNEL k_atanh(L a) { return k_log1p(2 * a / (1 - a)) / 2; }
static double atanh_wide(double a) { WIDE(double, k_atanh(a)); }
X double atanh(double x) { if (_isnan(x) || !x) return x; double a = fabs(x); if (a > 1) return domain(); double r = a == 1 ? range(INF_) : atanh_wide(a); return x < 0 ? -r : r; }

X double modf(double x, double *i) { *i = trunc(x); double r = x - *i; if (!_finite(x) && !_isnan(x)) r = 0; return NEG0(x) && r == 0 ? -0.0 : r; }
static double ldexp_wide(double x, int e) { WIDE(double, k_scale(x, e)); }
X double ldexp(double x, int e) { if (!_finite(x) || !x) return x; if (e > 5000) e = 5000; if (e < -5000) e = -5000; double r = ldexp_wide(x, e); if (!_finite(r) || !r) range(0); return r; }
X double scalbn(double x, int e) { return ldexp(x, e); }
X double scalbln(double x, int e) { return ldexp(x, e); }
X double _scalb(double x, int e) { return ldexp(x, e); }
X float _scalbf(float x, int e) { return ldexp(x, e); }
X double frexp(double x, int *e) {
  u64 b = BITS(x); int k = b >> 52 & 0x7ff;
  *e = 0; if (!(b << 1) || k == 0x7ff) return x;
  if (!k) { x = ldexp(x, 64); b = BITS(x); k = (b >> 52 & 0x7ff) - 64; } // 아주 작은 수
  *e = k - 1022; b = b & ~(0x7ffull << 52) | 1022ull << 52; return *(double *)&b;
}
KERNEL k_hypot(L a, L b) { return k_sqrt(a * a + b * b); }
X double _hypot(double a, double b) { if (!_finite(a) || !_finite(b)) return _isnan(a) && !(_finite(b) || _isnan(b)) || !(_finite(a) || _isnan(a)) || !(_finite(b) || _isnan(b)) ? INF_ : NAN_; WIDE(double, k_hypot(a, b)); }
X double hypot(double a, double b) { return _hypot(a, b); }
X double _cabs(double a, double b) { return _hypot(a, b); }
KERNEL k_cbrt(L a) { return k_2(k_ylog2(1 / 3.0L, a)); }
static double cbrt_wide(double a) { WIDE(double, k_cbrt(a)); }
X double cbrt(double x) { if (!_finite(x) || !x) return x; double r = cbrt_wide(fabs(x)); return x < 0 ? -r : r; }
KERNEL k_fma(L a, L b, L c) { return a * b + c; }
X double fma(double a, double b, double c) { WIDE(double, k_fma(a, b, c)); }
X double _copysign(double a, double b) { u64 x = BITS(a) << 1 >> 1 | BITS(b) >> 63 << 63; return *(double *)&x; }
X double copysign(double a, double b) { return _copysign(a, b); }
X double _chgsign(double a) { return -a; }
X double chgsign(double a) { return -a; }
X int _fpclass(double x) { u64 b = BITS(x); int n = b >> 63, e = EXPO(x); u64 m = b << 12; return e == 0x7ff ? m ? (m >> 63 ? 2 : 1) : n ? 4 : 0x200 : !e ? m ? n ? 0x10 : 0x80 : n ? 0x20 : 0x40 : n ? 8 : 0x100; }
X double _nextafter(double a, double b) { if (a == b || _isnan(a) || _isnan(b)) return _isnan(a) ? a : b; i64 v = *(i64 *)&a; if (a == 0) { v = 1 | (b < 0 ? 1ull << 63 : 0); return *(double *)&v; } v += (a < b) == (a > 0) ? 1 : -1; return *(double *)&v; }
X double nextafter(double a, double b) { return _nextafter(a, b); }
X double nexttoward(double a, double b) { return _nextafter(a, b); }
X double _logb(double x) { if (_isnan(x)) return x; if (!_finite(x)) return INF_; if (!x) return range(-INF_); int e; frexp(x, &e); return e - 1; }
X double logb(double x) { return _logb(x); }
X int ilogb(double x) { if (_isnan(x) || !_finite(x)) return 0x7fffffff; if (!x) return -0x7fffffff - 1; int e; frexp(x, &e); return e - 1; }
X double fdim(double a, double b) { return _isnan(a) ? a : _isnan(b) ? b : a > b ? a - b : 0; }
X double fmax(double a, double b) { return a > b || _isnan(b) ? a : b; }
X double fmin(double a, double b) { return a < b || _isnan(b) ? a : b; }
X double nan(const char *s) { u64 v = 0x7ff8000000000000ull; return *(double *)&v; }
X int lround(double x) { return (int)round(x); }
X i64 llround(double x) { return (i64)round(x); }
X int lrint(double x) { return (int)rint(x); }
X i64 llrint(double x) { return (i64)rint(x); }

// 감마와 오차 함수. 잘 알려진 급수와 연분수를 80비트로 더한다.
static const L zeta_k[] = {3.224670334241132182441e-1L, 6.735230105319809513439e-2L, 2.058080842778454787913e-2L, 7.385551028673985266286e-3L, 2.890510330741523285754e-3L, 1.192753911703260977114e-3L, 5.096695247430424223357e-4L, 2.231547584535793797614e-4L, 9.945751278180853371460e-5L, 4.492623673813314170021e-5L, 2.050721277567069155317e-5L, 9.439488275268395903987e-6L, 4.374866789907487804182e-6L, 2.039215753801366236782e-6L, 9.551412130407419832857e-7L, 4.492469198764566043294e-7L, 2.120718480555466586923e-7L, 1.004322482396809960872e-7L, 4.769810169363980565760e-8L, 2.271109460894316491032e-8L, 1.083865921489695409107e-8L, 5.183475041970046655121e-9L, 2.483674543802478317185e-9L, 1.192140140586091207443e-9L, 5.731367241678862013330e-10L, 2.759522885124233145178e-10L, 1.330476437424448948150e-10L, 6.422964563838100022082e-11L, 3.104424774732227276239e-11L, 1.502138408075414217093e-11L}; // (제타(k) - 1) / k, k = 2부터
KERNEL k_lgamma(L x) { // x > 0. 스털링 급수가 잘 맞는 곳까지 x를 밀어 올린 다음 곱한 만큼을 뺀다
  // 1과 2에서 답이 0이 되므로 그 언저리는 급수로 셈해야 자릿수를 잃지 않는다
  L d = x - (x < 1.5L ? 1 : 2);
  if (d > -0.3L && d < 0.3L) { L s = 0; for (int k = 29; k >= 0; k--) s = -d * (s + zeta_k[k]); s = -d * s + d * 0.422784335098467139393487909917597569L; return x < 1.5L ? s - k_log1p(d) : s; }
  L p = 1; while (x < 20) p *= x, x += 1;
  L z = 1 / (x * x), s = ((((((-691 / 360360.0L * z + 1 / 1188.0L) * z - 1 / 1680.0L) * z + 1 / 1260.0L) * z - 1 / 360.0L) * z + 1 / 12.0L)) / x;
  return (x - 0.5L) * k_log(x) - x + 0.918938533204672741780329736405617639L + s - k_log(p);
}
KERNEL k_lgamma_neg(double x) { L s = k_trig((double)(x - floor(x)) * 3.14159265358979323846, 0); return k_log(PI_ / (s < 0 ? -s : s)) - k_lgamma(1 - (L)x); }
X double lgamma(double x) { if (_isnan(x)) return x; if (!_finite(x)) return INF_; if (x <= 0 && floor(x) == x) return range(INF_); if (x == 1 || x == 2) return 0; WIDE(double, x < 0 ? k_lgamma_neg(x) : k_lgamma(x)); }
KERNEL k_gamma(L x) { if (x < 25 && k_int(x) == x) { L r = 1; for (int i = 2; i < (int)x; i++) r *= i; return r; } return k_exp(k_lgamma(x)); }
KERNEL k_gamma_neg(double x) { L f = (L)x - floor(x); int odd = floor(floor(x) / 2) * 2 != floor(x); L s = k_trig((double)(f * PI_), 0); s = PI_ / (s * k_gamma(1 - (L)x)); return odd ? -s : s; }
X double tgamma(double x) { if (_isnan(x)) return x; if (!_finite(x)) return x > 0 ? x : domain(); if (!x) return range(NEG0(x) ? -INF_ : INF_); if (x < 0 && floor(x) == x) return domain(); if (x > 171.624376956302) return range(INF_); WIDE(double, x < 0 ? k_gamma_neg(x) : k_gamma(x)); }
KERNEL k_erf_small(L x) { L t = x, s = x; for (int n = 1; n < 200; n++) { t *= -x * x / n; L d = t / (2 * n + 1); s += d; if (d < 1e-22L && d > -1e-22L) break; } return s * 1.12837916709551257389615890312154517L; }
KERNEL k_erfc_big(L x) { L f = 0; for (int n = 120; n > 0; n--) f = n / 2.0L / (x + f); return k_exp(-x * x) / (x + f) / 1.77245385090551602729816748334114518L; }
static double erf_wide(double a) { WIDE(double, a < 2 ? k_erf_small(a) : 1 - k_erfc_big(a)); }
static double erfc_wide(double a) { WIDE(double, a < 2 ? 1 - k_erf_small(a) : k_erfc_big(a)); }
X double erf(double x) { if (_isnan(x) || !x) return x; double a = fabs(x), r = a > 6 ? 1 : erf_wide(a); return x < 0 ? -r : r; }
X double erfc(double x) { if (_isnan(x)) return x; double a = fabs(x), r = a > 27.3 ? 0 : erfc_wide(a); return x < 0 ? 2 - r : r; }

// 베셀 함수: 작은 값은 급수, 큰 값은 점근 전개로. 둘 다 80비트로 더한다.
KERNEL k_j_series(int n, L x) { L h = x / 2, t = 1, s; for (int i = 1; i <= n; i++) t *= h / i; s = t; for (int k = 1; k < 80; k++) { t *= -h * h / k / (k + n); s += t; } return s; }
KERNEL k_y_series(int n, L x) { // n은 0이나 1
  L h = x / 2, g = 0.577215664901532860606512090082402431L, t, s, a = 0, b = 0;
  if (!n) { t = 1; s = 0; for (int k = 1; k < 80; k++) { t *= -h * h / k / k; a += 1.0L / k; s -= t * a; } return 2 / PI_ * ((k_log(h) + g) * k_j_series(0, x) + s); }
  t = h; b = 1; s = t * (a + b); for (int k = 1; k < 80; k++) { t *= -h * h / k / (k + 1); a += 1.0L / k; b += 1.0L / (k + 1); s += t * (a + b); }
  return 2 / PI_ * (k_log(h) + g) * k_j_series(1, x) - 2 / (PI_ * x) - s / PI_;
}
KERNEL k_bessel_far(int n, double x, int y) {
  L m = 4 * n * n, t = 1, p = 1, q = 0, last = 1e30L;
  for (int k = 1; k < 60; k++) { t *= (m - (2 * k - 1) * (2 * k - 1)) / (k * 8.0L * x); L a = t < 0 ? -t : t; if (a > last || a < 1e-21L) break; last = a; if (k & 1) q += k & 2 ? -t : t; else p += k & 2 ? -t : t; }
  // cos(x - n·90도 - 45도)를 풀어 쓴 것
  L s = k_trig(x, 0), c = k_trig(x, 1), r = 0.707106781186547524400844362104849039L, C = n ? (s - c) * r : (c + s) * r, S = n ? -(c + s) * r : (s - c) * r;
  return k_sqrt(2 / (PI_ * x)) * (y ? S * p + C * q : C * p - S * q);
}
static double bes(double x, int n, int y) {
  double a = fabs(x);
  if (y) { if (x < 0) return domain(); if (!x) return range(-INF_); }
  if (!_finite(x)) return _isnan(x) ? x : 0;
  WIDE(double, (y ? a < 25 ? k_y_series(n, a) : k_bessel_far(n, a, 1) : a < 25 ? k_j_series(n, a) : k_bessel_far(n, a, 0)) * (n && x < 0 && !y ? -1 : 1));
}
X double _j0(double x) { return bes(x, 0, 0); }
X double _j1(double x) { return x ? bes(x, 1, 0) : x; }
X double _y0(double x) { return bes(x, 0, 1); }
X double _y1(double x) { return bes(x, 1, 1); }
X double _jn(int n, double x) {
  if (n < 0) return (n & 1 ? -1 : 1) * _jn(-n, x);
  double a = _j0(x), b = _j1(x);
  if (!n) return a;
  if (!x) return 0;
  if (n < fabs(x)) { for (int i = 1; i < n; i++) { double t = 2 * i / x * b - a; a = b; b = t; } return b; }
  double k = 0, p = 1, s = 0, r = 0; // 큰 차수는 거꾸로 내려오며 셈해야 오차가 커지지 않는다
  for (int i = 2 * ((n + 40) / 2); i > 0; i--) {
    double t = 2 * i / x * p - k; k = p; p = t;
    if (i - 1 == n) r = p;
    if (!((i - 1) & 1)) s += (i - 1 ? 2 : 1) * p;
    if (p > 1e10 || p < -1e10) p *= 1e-10, k *= 1e-10, r *= 1e-10, s *= 1e-10;
  }
  return r / s;
}
X double _yn(int n, double x) { double a = _y0(x), b = _y1(x); if (n < 0) return (n & 1 ? -1 : 1) * _yn(-n, x); if (!n) return a; for (int i = 1; i < n; i++) { double t = 2 * i / x * b - a; a = b; b = t; } return b; }
X double j0(double x) { return _j0(x); }
X double j1(double x) { return _j1(x); }
X double jn(int n, double x) { return _jn(n, x); }
X double y0(double x) { return _y0(x); }
X double y1(double x) { return _y1(x); }
X double yn(int n, double x) { return _yn(n, x); }
X int _matherr(void *e) { return 0; }

// 32비트 실수판과 long double판. 비주얼 C++의 long double은 double과 같다.
#define FL1(n) X float n##f(float x) { return n(x); } X double n##l(double x) { return n(x); }
#define FL2(n) X float n##f(float x, float y) { return n(x, y); } X double n##l(double x, double y) { return n(x, y); }
#define FLI(n) X float n##f(float x, int y) { return n(x, y); } X double n##l(double x, int y) { return n(x, y); }
FL1(sqrt) FL1(sin) FL1(cos) FL1(tan) FL1(atan) FL1(asin) FL1(acos) FL1(exp) FL1(log) FL1(log10) FL1(floor) FL1(ceil) FL1(fabs) FL1(sinh) FL1(cosh) FL1(tanh) FL1(trunc) FL1(round) FL1(log2)
FL1(rint) FL1(nearbyint) FL1(exp2) FL1(expm1) FL1(log1p) FL1(asinh) FL1(acosh) FL1(atanh) FL1(cbrt) FL1(erf) FL1(erfc) FL1(lgamma) FL1(tgamma) FL1(logb)
FL2(pow) FL2(fmod) FL2(atan2) FL2(remainder) FL2(hypot) FL2(copysign) FL2(fdim) FL2(fmax) FL2(fmin) FLI(ldexp) FLI(scalbn) FLI(scalbln)
#define FI1(n, T) X T n##f(float x) { return n(x); } X T n##l(double x) { return n(x); }
FI1(lround, int) FI1(llround, i64) FI1(lrint, int) FI1(llrint, i64) FI1(ilogb, int)
X float _copysignf(float a, float b) { return _copysign(a, b); }
X float _chgsignf(float a) { return -a; }
X float _hypotf(float a, float b) { return _hypot(a, b); }
X float _logbf(float x) { return _logb(x); }
X int _isnanf(float x) { return _isnan(x); }
X int _finitef(float x) { return _finite(x); }
X int _fpclassf(float x) { u32 b = *(u32 *)&x, e = b >> 23 & 255; return e == 0 && b << 1 ? b >> 31 ? 0x10 : 0x80 : _fpclass(x); }
X float nextafterf(float a, float b) { if (a == b || a != a || b != b) return a != a ? a : b; int v = *(int *)&a; if (a == 0) v = 1 | (b < 0 ? 1u << 31 : 0); else v += (a < b) == (a > 0) ? 1 : -1; return *(float *)&v; }
X float _nextafterf(float a, float b) { return nextafterf(a, b); }
X float nexttowardf(float a, double b) { return nextafterf(a, b); }
X double nexttowardl(double a, double b) { return _nextafter(a, b); }
X double nextafterl(double a, double b) { return _nextafter(a, b); }
X float fmaf(float a, float b, float c) { return fma(a, b, c); }
X double fmal(double a, double b, double c) { return fma(a, b, c); }
X float nanf(const char *s) { return nan(s); }
X double nanl(const char *s) { return nan(s); }
X float modff(float x, float *i) { double k, r = modf(x, &k); *i = k; return r; }
X double modfl(double x, double *i) { return modf(x, i); }
X float frexpf(float x, int *e) { return frexp(x, e); }
X double frexpl(double x, int *e) { return frexp(x, e); }
X float remquof(float x, float y, int *q) { return remquo(x, y, q); }
X double remquol(double x, double y, int *q) { return remquo(x, y, q); }

// 복소수. 두 칸짜리 구조체를 그대로 주고받는다.
typedef struct { double re, im; } Cx;
X double cabs(Cx a) { return _hypot(a.re, a.im); }
X double carg(Cx a) { return atan2(a.im, a.re); }
X double creal(Cx a) { return a.re; }
X double cimag(Cx a) { return a.im; }
X double norm(Cx a) { return a.re * a.re + a.im * a.im; }
X Cx conj(Cx a) { a.im = -a.im; return a; }
X Cx cexp(Cx a) { double e = exp(a.re); return (Cx){e * cos(a.im), e * sin(a.im)}; }
X Cx clog(Cx a) { return (Cx){log(cabs(a)), carg(a)}; }
X Cx csqrt(Cx a) { double r = cabs(a), u = sqrt((r + fabs(a.re)) / 2), v = u ? a.im / (2 * u) : 0; return a.re >= 0 ? (Cx){u, v} : (Cx){fabs(v), a.im < 0 ? -u : u}; }
static Cx c_mul(Cx a, Cx b) { return (Cx){a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
X Cx cpow(Cx a, Cx b) { return a.re || a.im ? cexp(c_mul(b, clog(a))) : (Cx){0, 0}; }
X Cx csin(Cx a) { return (Cx){sin(a.re) * cosh(a.im), cos(a.re) * sinh(a.im)}; }
X Cx ccos(Cx a) { return (Cx){cos(a.re) * cosh(a.im), -sin(a.re) * sinh(a.im)}; }
X Cx csinh(Cx a) { return (Cx){sinh(a.re) * cos(a.im), cosh(a.re) * sin(a.im)}; }
X Cx ccosh(Cx a) { return (Cx){cosh(a.re) * cos(a.im), sinh(a.re) * sin(a.im)}; }

#ifndef _WIN64
// 비주얼 C++ 2012부터의 32비트 프로그램이 SSE2로 부르는 이름. 인자와 답이 xmm0에 있다.
#define SSE1(n) ".globl __libm_sse2_" #n "_precise\n.globl __libm_sse2_" #n "\n__libm_sse2_" #n "_precise:\n__libm_sse2_" #n ":\n sub $8,%esp\n movsd %xmm0,(%esp)\n call _" #n "\n fstpl (%esp)\n movsd (%esp),%xmm0\n add $8,%esp\n ret\n"
#define SSE2(n) ".globl __libm_sse2_" #n "_precise\n.globl __libm_sse2_" #n "\n__libm_sse2_" #n "_precise:\n__libm_sse2_" #n ":\n sub $16,%esp\n movsd %xmm0,(%esp)\n movsd %xmm1,8(%esp)\n call _" #n "\n fstpl (%esp)\n movsd (%esp),%xmm0\n add $16,%esp\n ret\n"
#define SSEF(n) ".globl __libm_sse2_" #n "f\n__libm_sse2_" #n "f:\n sub $4,%esp\n movss %xmm0,(%esp)\n call _" #n "f\n fstps (%esp)\n movss (%esp),%xmm0\n add $4,%esp\n ret\n"
__asm__(SSE1(sin) SSE1(cos) SSE1(tan) SSE1(asin) SSE1(acos) SSE1(atan) SSE1(exp) SSE1(log) SSE1(log10) SSE1(sqrt) SSE2(pow) SSE2(atan2)
  SSEF(sin) SSEF(cos) SSEF(tan) SSEF(asin) SSEF(acos) SSEF(atan) SSEF(exp) SSEF(log) SSEF(log10)
  ".globl __libm_sse2_powf\n__libm_sse2_powf:\n sub $8,%esp\n movss %xmm0,(%esp)\n movss %xmm1,4(%esp)\n call _powf\n fstps (%esp)\n movss (%esp),%xmm0\n add $8,%esp\n ret\n"
  ".section .drectve\n"
#define E1(n) " .ascii \" -export:_libm_sse2_" #n "_precise -export:__libm_sse2_" #n "=_libm_sse2_" #n "\"\n"
#define EF(n) " .ascii \" -export:__libm_sse2_" #n "f=_libm_sse2_" #n "f\"\n"
  E1(sin) E1(cos) E1(tan) E1(asin) E1(acos) E1(atan) E1(exp) E1(log) E1(log10) " .ascii \" -export:_libm_sse2_sqrt_precise\"\n" E1(pow) " .ascii \" -export:__libm_sse2_atan2=_libm_sse2_atan2\"\n"
  EF(sin) EF(cos) EF(tan) EF(asin) EF(acos) EF(atan) EF(exp) EF(log) EF(log10) EF(pow) ".text\n");
#endif
