// 오토메이션이 쓰는 값들: 길이가 앞에 붙은 글자(BSTR), 무엇이든 담는 값(VARIANT), 값의 배열(SAFEARRAY), 날짜, 그림.
// 값의 모양을 바꾸는 규칙은 "숫자로 읽고, 받는 쪽 범위를 확인하고, 적는다" 하나로 모았다.
#include "com.h"
#include "guigdi.h"
#include "print.h"
// from kernel32.dll
int K SystemTimeToFileTime(const void *, u64 *);
int K FileTimeToSystemTime(const u64 *, void *);
// from oleaut32.dll
u32 K ZhNumber(const wch *, double *); // 글자 앞쪽의 숫자를 읽고, 읽은 글자 수를 돌려준다
// from gdi32.dll
u32 K ZhPicture(const u8 *, u32, u32 *); // 그림 파일을 풀어 점들을 새 메모리에 담는다

enum { EMPTY, NUL, I2, I4, R4, R8, CY, DATE, BSTR, DISP, ERR, BOOL, VARI, UNK, DEC, I1 = 16, UI1, UI2, UI4, I8_, UI8, INT, UINT, ARRAY = 0x2000, BYREF = 0x4000 };
enum { OVERFLOW_ = 0x8002000a, MISMATCH = 0x80020005, BAD_INDEX = 0x8002000b, BAD_TYPE = 0x80020008, LOCKED = 0x8002000d };
typedef struct { u16 vt, r[3]; union { u32 w; i16 i2; i8 i1; float r4; double r8; i64 i8; u64 u8_; wch *s; void *p; struct { u32 lo, hi; }; struct { void *rec, *info; }; }; } Var; // 끝의 둘 때문에 64비트에서는 16이 아니라 24바이트다

// ---- BSTR ----

wch *API SysAllocStringByteLen(const char *s, u32 n) {
  u32 *p = alloc(n + 6);
  if (!p) return NULL;
  *p = n;
  if (s) memcpy(p + 1, s, n);
  return (wch *)(p + 1);
}
wch *API SysAllocStringLen(const wch *s, u32 n) { return SysAllocStringByteLen((void *)s, 2 * n); }
wch *API SysAllocString(const wch *s) { return s ? SysAllocStringLen(s, lenw(s)) : NULL; }
void API SysFreeString(wch *s) { if (s) release((u32 *)s - 1); }
u32 API SysStringByteLen(const wch *s) { return s ? ((u32 *)s)[-1] : 0; }
u32 API SysStringLen(const wch *s) { return SysStringByteLen(s) / 2; }
int API SysReAllocStringLen(wch **d, const wch *s, u32 n) { wch *o = *d; *d = SysAllocStringLen(s, n); SysFreeString(o); return 1; }
int API SysReAllocString(wch **d, const wch *s) { return SysReAllocStringLen(d, s, lenw(s)); }
u32 API VarBstrCat(const wch *a, const wch *b, wch **o) {
  u32 n = SysStringByteLen(a), k = SysStringByteLen(b);
  *o = SysAllocStringByteLen(NULL, n + k);
  if (n) memcpy(*o, a, n);
  if (k) memcpy((u8 *)*o + n, b, k);
  return 0;
}
/** 1 작다, 2 같다, 3 크다 */
u32 API VarBstrCmp(const wch *a, const wch *b, u32 lang, u32 flags) { u32 n = SysStringLen(a), k = SysStringLen(b); return n && k ? CompareStringW(lang, flags, a, n, b, k) - 1 : n ? 2 : k ? 0 : 1; }

// ---- 날짜: 1899-12-30부터 센 날수 ----

typedef struct { u16 year, month, wday, day, hour, min, sec, ms; } Sys;
#define DAY 864000000000ull
static i64 near(double v) { i64 r; __asm__ volatile("fldl %1\nfistpll %0" : "=m"(r) : "m"(v) : "st"); return r; }
int API SystemTimeToVariantTime(const Sys *s, double *o) {
  u64 t; Sys c = *s; c.ms = 0;
  if (!SystemTimeToFileTime(&c, &t)) return 0;
  i64 day = (i64)(t / DAY) - 109205; double part = (double)(u32)(t % DAY / 10000000) / 86400;
  *o = day < 0 ? day - part : day + part; // 0보다 앞선 날도 시각은 뒤로 센다
  return 1;
}
int API VariantTimeToSystemTime(double v, Sys *s) {
  i64 day = (i64)v; double part = v - day;
  if (part < 0) part = -part;
  if (day < -109205 || day > 2958465) return 0;
  u64 t = (u64)(day + 109205) * DAY + (u64)near(part * 86400) * 10000000;
  return FileTimeToSystemTime(&t, s);
}
int API DosDateTimeToVariantTime(u16 d, u16 t, double *o) { Sys s = {1980 + (d >> 9), d >> 5 & 15, 0, d & 31, t >> 11, t >> 5 & 63, 2 * (t & 31)}; return SystemTimeToVariantTime(&s, o); }
int API VariantTimeToDosDateTime(double v, u16 *d, u16 *t) { Sys s; if (!VariantTimeToSystemTime(v, &s) || s.year < 1980 || s.year > 2107) return 0; *d = (s.year - 1980) << 9 | s.month << 5 | s.day; *t = s.hour << 11 | s.min << 5 | s.sec / 2; return 1; }
typedef struct { Sys s; u16 yday; } Udate;
u32 API VarUdateFromDate(double v, u32 f, Udate *u) { if (!VariantTimeToSystemTime(v, &u->s)) return BAD_ARG; Sys a = {u->s.year, 1, 0, 1}; double z; SystemTimeToVariantTime(&a, &z); u->yday = (i64)v - (i64)z + 1; return 0; }
u32 API VarDateFromUdate(Udate *u, u32 f, double *o) { return SystemTimeToVariantTime(&u->s, o) ? 0 : BAD_ARG; }
/** 숫자 셋이 날짜, 쌍점으로 이은 것이 시각. 연도가 앞이면 연-월-일, 아니면 월/일/연 */
static u32 date_from(const wch *s, double *o) {
  int d[3], t[3] = {0}, nd = 0, nt = 0, pm = -1;
  while (*s) {
    if (*s >= '0' && *s <= '9') {
      int v = 0;
      while (*s >= '0' && *s <= '9' && v < 100000) v = v * 10 + *s++ - '0';
      if (*s == ':' || nt) { if (nt == 3) return MISMATCH; t[nt++] = v; } else { if (nd == 3) return MISMATCH; d[nd++] = v; }
    } else if ((*s | 32) == 'p' || (*s | 32) == 'a') { pm = (*s | 32) == 'p'; s++; if ((*s | 32) == 'm') s++; }
    else if (*s == ' ' || *s == '/' || *s == '-' || *s == ':' || *s == '.' || *s == ',' || *s == 'T') s++;
    else return MISMATCH;
  }
  if ((nd != 0 && nd != 3) || (!nd && !nt)) return MISMATCH;
  if (pm == 1 && t[0] < 12) t[0] += 12;
  if (pm == 0 && t[0] == 12) t[0] = 0;
  Sys c = {1899, 12, 0, 30, t[0], t[1], t[2]};
  if (nd) { int y = d[0] > 31; c.year = y ? d[0] : d[2] < 30 ? d[2] + 2000 : d[2] < 100 ? d[2] + 1900 : d[2]; c.month = d[y]; c.day = d[y + 1]; }
  return SystemTimeToVariantTime(&c, o) ? 0 : MISMATCH;
}

// ---- 값의 모양 바꾸기 ----

static u32 say(wch *b, const char *f, ...) { va_list ap; va_start(ap, f); Out o = {.w = b, .cap = 128}; format_text(&o, f, 0, ap); va_end(ap); b[o.n < 127 ? o.n : 127] = 0; return o.n; }
/** 어떤 값이든 숫자로. whole은 소수점 없이 딱 맞는 정수일 때만 1 */
static u32 number(const Var *v, double *f, i64 *n, int *whole) {
  *whole = 1;
  switch (v->vt) {
    case EMPTY: *n = 0; break;
    case I2: *n = v->i2; break;
    case BOOL: *n = v->i2 ? -1 : 0; break;
    case I4: case INT: case ERR: *n = (int)v->w; break;
    case UI4: case UINT: *n = v->w; break;
    case I1: *n = v->i1; break;
    case UI1: *n = (u8)v->w; break;
    case UI2: *n = (u16)v->w; break;
    case I8_: *n = v->i8; break;
    case UI8: *n = v->i8; if (v->i8 < 0) { *whole = 0; *f = (double)v->u8_; return 0; } break;
    case R4: *whole = 0; *f = v->r4; return 0;
    case R8: case DATE: *whole = 0; *f = v->r8; return 0;
    case CY: *whole = v->i8 % 10000 == 0; *n = v->i8 / 10000; *f = (double)v->i8 / 10000; return 0;
    case BSTR: {
      const wch *s = v->s ? v->s : L""; double r; u32 k;
      while (*s == ' ') s++;
      k = ZhNumber(s, &r);
      if (!k) return MISMATCH;
      for (s += k; *s; s++) if (*s != ' ') return MISMATCH;
      *whole = 0; *f = r;
      return 0;
    }
    default: return MISMATCH;
  }
  *f = (double)*n;
  return 0;
}
static u32 text_of(const Var *v, wch **o) {
  wch b[128]; double f; i64 n; int whole; Sys s;
  if (v->vt == BSTR) { *o = SysAllocStringLen(v->s, SysStringLen(v->s)); return 0; }
  if (v->vt == DATE) {
    if (!VariantTimeToSystemTime(v->r8, &s)) return BAD_ARG;
    int day = (i64)v->r8 != 0, time = !day |  s.hour | s.min | s.sec, k = 0;
    if (day || !time) k = say(b, "%d/%d/%d", s.month, s.day, s.year);
    if (time) say(b + k, k ? " %d:%02d:%02d %s" : "%d:%02d:%02d %s", s.hour % 12 ? s.hour % 12 : 12, s.min, s.sec, s.hour < 12 ? "AM" : "PM");
  } else if (v->vt == BOOL) say(b, v->i2 ? "True" : "False");
  else {
    u32 e = number(v, &f, &n, &whole);
    if (e) return e;
    if (v->vt == UI8) say(b, "%I64u", v->u8_); else if (whole) say(b, "%I64d", n); else say(b, v->vt == R4 ? "%.7g" : "%.15g", f);
  }
  *o = SysAllocString(b);
  return 0;
}
static u32 store(u32 vt, const Var *v, void *to) {
  static const struct { u8 vt, size; i64 lo, hi; } R[] = {{I1, 1, -128, 127}, {UI1, 1, 0, 255}, {I2, 2, -32768, 32767}, {UI2, 2, 0, 65535}, {I4, 4, -2147483648ll, 2147483647}, {INT, 4, -2147483648ll, 2147483647}, {UI4, 4, 0, 4294967295ll}, {UINT, 4, 0, 4294967295ll}, {ERR, 4, -2147483648ll, 4294967295ll}, {I8_, 8, 1ll << 63, ~(1ull << 63)}};
  double f; i64 n; int whole;
  if (vt == BSTR) return text_of(v, to);
  if (vt == BOOL && v->vt == BSTR && v->s && (same(v->s, L"true") || same(v->s, L"false"))) { *(i16 *)to = same(v->s, L"true") ? -1 : 0; return 0; }
  if (vt == DATE && v->vt == BSTR && v->s) return date_from(v->s, to);
  if (vt == DISP || vt == UNK) { if (v->vt != DISP && v->vt != UNK) return MISMATCH; *(void **)to = v->p; if (v->p) CALL_(v->p, 1); return 0; }
  u32 e = number(v, &f, &n, &whole);
  if (e) return e;
  switch (vt) {
    case R4: if (f > 3.402823466e38 || f < -3.402823466e38) return OVERFLOW_; *(float *)to = f; return 0;
    case R8: case DATE: *(double *)to = f; return 0;
    case CY: if (f > 9.2e14 || f < -9.2e14) return OVERFLOW_; *(i64 *)to = v->vt == CY ? v->i8 : whole ? n * 10000 : near(f * 10000); return 0;
    case BOOL: *(i16 *)to = whole ? -(n != 0) : -(f != 0); return 0;
    case UI8: if (v->vt == UI8) n = v->i8; else if (!whole) { if (f < -0.5 || f >= 18446744073709551616.0) return OVERFLOW_; n = f >= 9.2e18 ? (i64)(u64)f : near(f); } else if (n < 0) return OVERFLOW_; *(i64 *)to = n; return 0;
  }
  for (u32 i = 0; i < countof(R); i++) if (R[i].vt == vt) {
    if (!whole) { if (f < -9.3e18 || f > 9.2e18) return OVERFLOW_; n = near(f); }
    if (n < R[i].lo || n > R[i].hi) return OVERFLOW_;
    memcpy(to, &n, R[i].size);
    return 0;
  }
  return MISMATCH;
}
static u32 size_of(u32 vt) {
  switch (vt) { case I1: case UI1: return 1; case I2: case UI2: case BOOL: return 2; case R8: case DATE: case CY: case I8_: case UI8: return 8; case DEC: return 16; case VARI: return sizeof(Var); case EMPTY: case NUL: return 0; case BSTR: case DISP: case UNK: return sizeof(void *); }
  return 4;
}

void API VariantInit(Var *v) { v->vt = EMPTY; }
u32 API SafeArrayDestroy(void *);
u32 API SafeArrayCopy(void *, void **);
u32 API VariantClear(Var *v) {
  if (v->vt & BYREF); else if (v->vt & ARRAY) { u32 e = SafeArrayDestroy(v->p); if (e) return e; }
  else if (v->vt == BSTR) SysFreeString(v->s); else if (v->vt == DISP || v->vt == UNK) com_drop(v->p);
  v->vt = EMPTY; v->i8 = 0;
  return 0;
}
u32 API VariantCopy(Var *d, const Var *s) {
  if (d == s) return 0;
  Var v = *s; u32 e = 0;
  if (v.vt & BYREF); else if (v.vt & ARRAY) e = SafeArrayCopy(s->p, &v.p);
  else if (v.vt == BSTR) v.s = s->s ? SysAllocStringByteLen((void *)s->s, SysStringByteLen(s->s)) : NULL; else if ((v.vt == DISP || v.vt == UNK) && v.p) CALL_(v.p, 1);
  if (e) return e;
  VariantClear(d); *d = v;
  return 0;
}
/** 다른 자리를 가리키는 값이면 그 자리의 값으로 바꾼다 */
static Var seen(const Var *s) {
  Var v = *s;
  if (!(s->vt & BYREF)) return v;
  if (s->vt == (BYREF | VARI)) return seen(s->p);
  v.vt &= ~BYREF; v.i8 = 0;
  if (v.vt & ARRAY) v.p = *(void **)s->p; else if (v.vt == DEC) { memcpy(&v, s->p, 16); v.vt = DEC; } else memcpy(&v.w, s->p, size_of(v.vt));
  return v;
}
u32 API VariantCopyInd(Var *d, const Var *s) { Var v = seen(s), c = {0}; u32 e = VariantCopy(&c, &v); if (e) return e; VariantClear(d); *d = c; return 0; }
static int whole_type(u32 vt) { return vt == I1 || vt == UI1 || vt == I2 || vt == UI2 || vt == I4 || vt == UI4 || vt == INT || vt == UINT; }
u32 API VariantChangeTypeEx(Var *d, const Var *s, u32 lang, u16 flags, u16 vt) {
  Var v = seen(s), o = {vt}; u32 e = 0;
  // 참은 -1이고, 크기가 같은 정수끼리는 부호만 다르게 읽는다
  if (v.vt == BOOL && vt == BSTR && !(flags & 0x12)) { v.vt = I2; v.w = v.i2 ? -1 : 0; }
  if ((vt == UI1 || vt == UI2 || vt == UI4 || vt == UINT) && v.vt == BOOL || size_of(vt) == size_of(v.vt) && whole_type(vt) && whole_type(v.vt)) { o.w = v.vt == BOOL ? (v.i2 ? -1 : 0) : v.w; o.w &= size_of(vt) == 1 ? 255 : size_of(vt) == 2 ? 65535 : ~0u; }
  else if (v.vt == vt) e = VariantCopy(&o, &v); else if (vt == EMPTY || vt == NUL); else if (vt & (ARRAY | BYREF)) return MISMATCH; else e = store(vt, &v, &o.w);
  if (e) return e;
  o.vt = vt;
  VariantClear(d); *d = o;
  return 0;
}
u32 API VariantChangeType(Var *d, const Var *s, u16 flags, u16 vt) { return VariantChangeTypeEx(d, s, 0x409, flags, vt); }

// Var○○From△△: 같은 일을 형마다 다른 이름으로. 받는 값의 크기(글자, 실수, 8바이트)만 다르다.
#define ONE(D, dvt, S, svt, T, fld) u32 API Var##D##From##S(T a, void *o) { Var v = {svt}; v.fld = a; return store(dvt, &v, o); }
#define STR(D, dvt) u32 API Var##D##FromStr(wch *a, u32 lang, u32 f, void *o) { Var v = {BSTR}; v.s = a; return a ? store(dvt, &v, o) : MISMATCH; }
#define INTS(D, dvt) ONE(D, dvt, UI1, UI1, u8, w) ONE(D, dvt, I2, I2, i16, w) ONE(D, dvt, I4, I4, int, w) ONE(D, dvt, R4, R4, float, r4) ONE(D, dvt, R8, R8, double, r8) ONE(D, dvt, Cy, CY, i64, i8) ONE(D, dvt, Bool, BOOL, i16, w) \
  ONE(D, dvt, I1, I1, i8, w) ONE(D, dvt, UI2, UI2, u16, w) ONE(D, dvt, UI4, UI4, u32, w) ONE(D, dvt, I8, I8_, i64, i8) ONE(D, dvt, UI8, UI8, i64, i8) ONE(D, dvt, Date, DATE, double, r8)
INTS(I2, I2) INTS(I4, I4) INTS(R4, R4) INTS(R8, R8) INTS(Cy, CY) INTS(Bool, BOOL) INTS(UI1, UI1) INTS(I1, I1) INTS(UI2, UI2) INTS(UI4, UI4) INTS(I8, I8_) INTS(UI8, UI8) INTS(Date, DATE)
STR(I2, I2) STR(I4, I4) STR(R4, R4) STR(R8, R8) STR(Cy, CY) STR(Bool, BOOL) STR(UI1, UI1) STR(I1, I1) STR(UI2, UI2) STR(UI4, UI4) STR(I8, I8_) STR(UI8, UI8) STR(Date, DATE)
#define TXT(S, svt, T, fld) u32 API VarBstrFrom##S(T a, u32 lang, u32 f, wch **o) { Var v = {svt}; v.fld = a; return text_of(&v, o); }
TXT(UI1, UI1, u8, w) TXT(I2, I2, i16, w) TXT(I4, I4, int, w) TXT(R4, R4, float, r4) TXT(R8, R8, double, r8) TXT(Cy, CY, i64, i8) TXT(Date, DATE, double, r8) TXT(Bool, BOOL, i16, w) TXT(I1, I1, i8, w) TXT(UI2, UI2, u16, w) TXT(UI4, UI4, u32, w) TXT(I8, I8_, i64, i8) TXT(UI8, UI8, i64, i8)

/** 0 작다, 1 같다, 2 크다, 3 빈 값 */
u32 API VarCmp(const Var *a, const Var *b, u32 lang, u32 flags) {
  Var x = seen(a), y = seen(b); double f, g; i64 n, m; int p, q;
  if (x.vt == NUL || y.vt == NUL) return 3;
  if (x.vt == BSTR && y.vt == BSTR) return VarBstrCmp(x.s, y.s, lang, flags);
  if (number(&x, &f, &n, &p)) return x.vt == BSTR ? 2 : MISMATCH;
  if (number(&y, &g, &m, &q)) return y.vt == BSTR ? 0 : MISMATCH;
  return p && q ? (n > m) - (n < m) + 1 : (f > g) - (f < g) + 1;
}
static u32 math(const Var *a, const Var *b, Var *o, int op) {
  Var x = seen(a), y = seen(b), r = {R8}; double f, g; i64 n, m; int p, q; u32 e;
  if (x.vt == NUL || y.vt == NUL) { o->vt = NUL; return 0; }
  if (op == '+' && x.vt == BSTR && y.vt == BSTR) { o->vt = BSTR; return VarBstrCat(x.s, y.s, &o->s); }
  if ((e = number(&x, &f, &n, &p)) || (e = number(&y, &g, &m, &q))) return e;
  if (op == '/' && !g) return 0x80020012; // 0으로 나눔
  r.r8 = op == '+' ? f + g : op == '-' ? f - g : op == '*' ? f * g : f / g;
  if (p && q && op != '/' && r.r8 >= -2147483648.0 && r.r8 <= 2147483647.0) { r.vt = I4; r.w = (int)r.r8; if (x.vt != I4 && y.vt != I4 && (i16)r.w == (int)r.w) { r.vt = I2; } }
  else if (x.vt == DATE || y.vt == DATE) r.vt = DATE;
  *o = r;
  return 0;
}
u32 API VarAdd(const Var *a, const Var *b, Var *o) { return math(a, b, o, '+'); }
u32 API VarSub(const Var *a, const Var *b, Var *o) { return math(a, b, o, '-'); }
u32 API VarMul(const Var *a, const Var *b, Var *o) { return math(a, b, o, '*'); }
u32 API VarDiv(const Var *a, const Var *b, Var *o) { return math(a, b, o, '/'); }
u32 API VarNeg(const Var *a, Var *o) { Var z = {I2}; return math(&z, a, o, '-'); }
u32 API VarCat(const Var *a, const Var *b, Var *o) { Var x = {0}, y = {0}; u32 e = VariantChangeType(&x, a, 0, BSTR); if (!e) e = VariantChangeType(&y, b, 0, BSTR); if (!e) { wch *s; VarBstrCat(x.s, y.s, &s); o->vt = BSTR; o->s = s; } VariantClear(&x); VariantClear(&y); return e; }

// ---- 값의 배열 ----
// 진짜와 같이 몸통 앞 16바이트에 원소의 형을 적어 둔다. 범위는 마지막 차원부터 거꾸로 놓인다.

typedef struct { u32 n; int lo; } Bound;
typedef struct { u16 dims, flags; u32 size, locks; u8 *data; Bound b[1]; } Arr;
enum { FIXED = 0x10, HAS_RECORD = 0x20, HAS_IID = 0x40, HAS_TYPE = 0x80 };
static u32 kind(const Arr *a) { return a->flags & 0x100 ? BSTR : a->flags & 0x200 ? UNK : a->flags & 0x400 ? DISP : a->flags & 0x800 ? VARI : a->flags & HAS_TYPE ? ((u32 *)a)[-1] : 0; }
static u32 cells(const Arr *a) { u32 n = 1; for (u32 i = 0; i < a->dims; i++) n *= a->b[i].n; return a->dims ? n : 0; }
static u32 cell_copy(u32 k, u32 size, void *d, const void *s) {
  if (k == BSTR) *(wch **)d = *(wch **)s ? SysAllocStringByteLen(*(char **)s, SysStringByteLen(*(wch **)s)) : NULL;
  else if (k == VARI) { ((Var *)d)->vt = 0; return VariantCopy(d, s); }
  else { memcpy(d, s, size); if ((k == UNK || k == DISP) && *(void **)s) CALL_(*(void **)s, 1); }
  return 0;
}
static void cell_clear(u32 k, void *p) { if (k == BSTR) SysFreeString(*(wch **)p); else if (k == VARI) VariantClear(p); else if (k == UNK || k == DISP) com_drop(*(void **)p); }
u32 API SafeArrayAllocDescriptor(u32 dims, Arr **o) { if (!dims || dims > 65535) return BAD_ARG; u8 *p = alloc(16 + sizeof(Arr) + 8 * dims); *o = (Arr *)(p + 16); (*o)->dims = dims; return 0; }
u32 API SafeArrayAllocDescriptorEx(u16 vt, u32 dims, Arr **o) {
  u32 e = SafeArrayAllocDescriptor(dims, o);
  if (e) return e;
  Arr *a = *o;
  a->size = size_of(vt); a->flags = vt == BSTR ? 0x180 : vt == UNK ? 0x240 : vt == DISP ? 0x440 : vt == VARI ? 0x880 : HAS_TYPE;
  ((u32 *)a)[-1] = vt;
  return 0;
}
u32 API SafeArrayAllocData(Arr *a) { a->data = alloc(cells(a) * a->size + 1); return a->data ? 0 : NO_MEMORY; }
Arr *API SafeArrayCreate(u16 vt, u32 dims, const Bound *b) {
  Arr *a;
  if (!size_of(vt) || SafeArrayAllocDescriptorEx(vt, dims, &a)) return NULL;
  for (u32 i = 0; i < dims; i++) a->b[i] = b[dims - 1 - i];
  SafeArrayAllocData(a);
  return a;
}
Arr *API SafeArrayCreateEx(u16 vt, u32 dims, const Bound *b, void *x) { return SafeArrayCreate(vt, dims, b); }
Arr *API SafeArrayCreateVector(u16 vt, int lo, u32 n) { Bound b = {n, lo}; Arr *a = SafeArrayCreate(vt, 1, &b); if (a) a->flags |= 0x2000; return a; }
Arr *API SafeArrayCreateVectorEx(u16 vt, int lo, u32 n, void *x) { return SafeArrayCreateVector(vt, lo, n); }
u32 API SafeArrayDestroyDescriptor(Arr *a) { if (!a) return 0; if (a->locks) return LOCKED; release((u8 *)a - 16); return 0; }
u32 API SafeArrayDestroyData(Arr *a) {
  if (!a) return BAD_ARG;
  if (a->locks) return LOCKED;
  if (!a->data) return 0;
  for (u32 k = kind(a), n = cells(a), i = 0; i < n; i++) cell_clear(k, a->data + i * a->size);
  if (a->flags & (FIXED | 3)) memset(a->data, 0, cells(a) * a->size); else { release(a->data); a->data = NULL; }
  return 0;
}
u32 API SafeArrayDestroy(void *p) { if (!p) return 0; u32 e = SafeArrayDestroyData(p); return e ? e : SafeArrayDestroyDescriptor(p); }
u32 API SafeArrayGetDim(Arr *a) { return a ? a->dims : 0; }
u32 API SafeArrayGetElemsize(Arr *a) { return a ? a->size : 0; }
u32 API SafeArrayGetLBound(Arr *a, u32 d, int *o) { if (!a) return BAD_ARG; if (!d || d > a->dims) return BAD_INDEX; *o = a->b[a->dims - d].lo; return 0; }
u32 API SafeArrayGetUBound(Arr *a, u32 d, int *o) { if (!a) return BAD_ARG; if (!d || d > a->dims) return BAD_INDEX; Bound *b = &a->b[a->dims - d]; *o = b->lo + (int)b->n - 1; return 0; }
u32 API SafeArrayGetVartype(Arr *a, u16 *o) { if (!a) return BAD_ARG; *o = kind(a); return *o ? 0 : BAD_ARG; }
u32 API SafeArrayLock(Arr *a) { if (!a) return BAD_ARG; a->locks++; return 0; }
u32 API SafeArrayUnlock(Arr *a) { if (!a) return BAD_ARG; if (!a->locks) return 0x8000ffff; a->locks--; return 0; }
u32 API SafeArrayAccessData(Arr *a, void **o) { u32 e = SafeArrayLock(a); *o = e ? NULL : a->data; return e; }
u32 API SafeArrayUnaccessData(Arr *a) { return SafeArrayUnlock(a); }
u32 API SafeArrayPtrOfIndex(Arr *a, const int *at, void **o) {
  if (!a || !at) return BAD_ARG;
  u32 n = 0, k = 1;
  for (u32 i = 0; i < a->dims; i++) { // 첫 차원이 가장 촘촘하다
    Bound *b = &a->b[a->dims - 1 - i]; u32 j = at[i] - b->lo;
    if (at[i] < b->lo || j >= b->n) return BAD_INDEX;
    n += j * k; k *= b->n;
  }
  *o = a->data + n * a->size;
  return 0;
}
u32 API SafeArrayGetElement(Arr *a, const int *at, void *o) { void *p; u32 e = SafeArrayPtrOfIndex(a, at, &p); return e ? e : cell_copy(kind(a), a->size, o, p); }
u32 API SafeArrayPutElement(Arr *a, const int *at, void *v) {
  void *p; u32 k, e = SafeArrayPtrOfIndex(a, at, &p);
  if (e) return e;
  k = kind(a); cell_clear(k, p);
  return cell_copy(k, a->size, p, k == BSTR || k == UNK || k == DISP ? (void *)&v : v); // 글자와 물건은 값 자체가 넘어온다
}
u32 API SafeArrayCopyData(Arr *s, Arr *d) { u32 n = cells(s), k = kind(s); if (n != cells(d) || s->size != d->size) return BAD_ARG; for (u32 i = 0; i < n; i++) { cell_clear(k, d->data + i * d->size); cell_copy(k, s->size, d->data + i * d->size, s->data + i * s->size); } return 0; }
u32 API SafeArrayCopy(void *p, void **o) {
  Arr *s = p, *d;
  *o = NULL;
  if (!s) return 0;
  SafeArrayAllocDescriptor(s->dims, &d);
  memcpy((u8 *)d - 16, (u8 *)s - 16, 16 + sizeof(Arr) + 8 * (s->dims - 1));
  d->locks = 0; d->flags &= ~(FIXED | 3); d->data = NULL;
  SafeArrayAllocData(d); *o = d;
  return SafeArrayCopyData(s, d);
}
/** 마지막 차원의 크기만 바꿀 수 있다 */
u32 API SafeArrayRedim(Arr *a, const Bound *b) {
  if (!a || !b) return BAD_ARG;
  if (a->locks) return LOCKED;
  u32 k = kind(a), was = cells(a), keep, now; u8 *old = a->data;
  a->b[0] = *b; now = cells(a); keep = was < now ? was : now;
  for (u32 i = keep; i < was; i++) cell_clear(k, old + i * a->size);
  SafeArrayAllocData(a); memcpy(a->data, old, keep * a->size); release(old);
  return 0;
}
u32 API VectorFromBstr(const wch *s, Arr **o) { u32 n = SysStringByteLen(s); *o = SafeArrayCreateVector(UI1, 0, n); if (n) memcpy((*o)->data, s, n); return 0; }
u32 API BstrFromVector(Arr *a, wch **o) { *o = SysAllocStringByteLen((void *)a->data, cells(a)); return 0; }

// ---- 형 설명서와 오류 설명 ----

static u32 none(void **o) { if (o) *o = NULL; return 0; }
u32 API GetErrorInfo(u32 r, void **o);
#include "ole_type.h"
u32 API DispGetIDsOfNames(void *t, wch **n, u32 k, int *id) { return t ? CALL_(t, 10, n, k, id) : BAD_ARG; }
u32 API DispInvoke(void *me, void *t, int id, u16 f, void *p, void *r, void *x, u32 *e) { return t ? CALL_(t, 11, me, id, f, p, r, x, e) : BAD_ARG; }
u32 API RegisterActiveObject(void *u, const void *g, u32 f, u32 *id) { *id = 1; return 0; }
u32 API RevokeActiveObject(u32 id, void *r) { return 0; }
u32 API GetActiveObject(const void *g, void *r, void **o) { none(o); return 0x800401e3; }
static void *error_info;
u32 API GetErrorInfo(u32 r, void **o) { *o = error_info; error_info = NULL; return *o ? 0 : S_FALSE; }
u32 API SetErrorInfo(u32 r, void *e) { if (e) CALL_(e, 1); com_drop(error_info); error_info = e; return 0; }

// 오류 설명 하나. 쓰는 얼굴(ICreateErrorInfo)과 읽는 얼굴(IErrorInfo)이 따로 있어 표를 두 개 갖는다.
typedef struct { Obj make; void *read; Guid who; wch *text[3]; u32 ctx; } Trouble; // text: 낸 곳, 설명, 도움말 파일
static const Guid MAKE_ERR = {0x22f03340, 0x547d, 0x101b, {0x8e, 0x65, 8, 0, 0x2b, 0x2b, 0xd1, 0x19}}, READ_ERR = {0x1cf2b120, 0x547d, 0x101b, {0x8e, 0x65, 8, 0, 0x2b, 0x2b, 0xd1, 0x19}};
#define WHOLE(p) ((Trouble *)((u8 *)(p) - __builtin_offsetof(Trouble, read)))
static u32 STD er_ask(Trouble *t, const Guid *g, void **o) { *o = guid_eq(g, &OLE_GUID(0)) || guid_eq(g, &MAKE_ERR) ? (void *)t : guid_eq(g, &READ_ERR) ? &t->read : NULL; if (!*o) return NO_FACE; t->make.refs++; return 0; }
static u32 STD er_free(Trouble *t) { if (--t->make.refs) return t->make.refs; for (int i = 0; i < 3; i++) SysFreeString(t->text[i]); release(t); return 0; }
static u32 STD er_who(Trouble *t, const Guid *g) { t->who = *g; return 0; }
static u32 er_put(Trouble *t, int i, const wch *s) { SysFreeString(t->text[i]); t->text[i] = SysAllocString(s); return 0; }
static u32 STD er_src(Trouble *t, const wch *s) { return er_put(t, 0, s); }
static u32 STD er_say(Trouble *t, const wch *s) { return er_put(t, 1, s); }
static u32 STD er_file(Trouble *t, const wch *s) { return er_put(t, 2, s); }
static u32 STD er_ctx(Trouble *t, u32 c) { t->ctx = c; return 0; }
static u32 STD rd_ask(void *p, const Guid *g, void **o) { return er_ask(WHOLE(p), g, o); }
static u32 STD rd_add(void *p) { return ++WHOLE(p)->make.refs; }
static u32 STD rd_free(void *p) { return er_free(WHOLE(p)); }
static u32 STD rd_who(void *p, Guid *g) { *g = WHOLE(p)->who; return 0; }
static u32 STD rd_src(void *p, wch **s) { *s = SysAllocString(WHOLE(p)->text[0]); return 0; }
static u32 STD rd_say(void *p, wch **s) { *s = SysAllocString(WHOLE(p)->text[1]); return 0; }
static u32 STD rd_file(void *p, wch **s) { *s = SysAllocString(WHOLE(p)->text[2]); return 0; }
static u32 STD rd_ctx(void *p, u32 *c) { *c = WHOLE(p)->ctx; return 0; }
static void *MAKE_VT[] = {er_ask, com_add, er_free, er_who, er_src, er_say, er_file, er_ctx}, *READ_VT[] = {rd_ask, rd_add, rd_free, rd_who, rd_src, rd_say, rd_file, rd_ctx};
u32 API CreateErrorInfo(void **o) { if (!o) return BAD_ARG; Trouble *t = alloc(sizeof *t); t->make = (Obj){MAKE_VT, 1}; t->read = READ_VT; *o = t; return 0; }

// ---- 그림(IPicture) ----

typedef struct { Obj o; u32 bmp, mem; int w, h, own, type; void *src; u32 icon; } Pic;
static u32 STD pic_ask(Pic *p, const Guid *g, void **o) {
  static const Guid PIC = {0x7bf80980, 0xbf32, 0x101a, {0x8b, 0xbb, 0, 0xaa, 0, 0x30, 0x0c, 0xab}}, PIC2 = {0x7bf80981, 0xbf32, 0x101a, {0x8b, 0xbb, 0, 0xaa, 0, 0x30, 0x0c, 0xab}};
  *o = NULL;
  if (!guid_eq(g, &OLE_GUID(0)) && !guid_eq(g, &PIC) && !guid_eq(g, &PIC2)) return NO_FACE;
  *o = p; p->o.refs++;
  return 0;
}
static u32 STD pic_free(Pic *p) { if (--p->o.refs) return p->o.refs; if (p->own && p->bmp) DeleteObject(p->bmp); release(p); return 0; }
static u32 STD pic_handle(Pic *p, u32 *o) { *o = p->type == 3 ? p->icon : p->bmp; return 0; }
static u32 STD pic_pal(Pic *p, u32 *o) { *o = 0; return 0; }
static u32 STD pic_type(Pic *p, i16 *o) { *o = p->type; return 0; }
static u32 STD pic_w(Pic *p, int *o) { *o = MulDiv(p->w, 2540, 96); return 0; }
static u32 STD pic_h(Pic *p, int *o) { *o = MulDiv(p->h, 2540, 96); return 0; }
static u32 STD pic_draw(Pic *p, u32 dc, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const void *wmf) {
  // 원본 쪽 단위는 0.01밀리미터이고 아래에서 위로 잰다
  u32 m = CreateCompatibleDC(dc), old = SelectObject(m, p->bmp);
  int l = MulDiv(sx, 96, 2540), b = MulDiv(sy, 96, 2540), cw = MulDiv(sw, 96, 2540), ch = MulDiv(sh, 96, 2540);
  GdiAlphaBlend(dc, x, y, w, h, m, l, ch < 0 ? p->h - b : b, cw, ch < 0 ? -ch : ch, 0x01ff0000);
  SelectObject(m, old); DeleteDC(m);
  return 0;
}
static u32 STD pic_setpal(Pic *p, u32 v) { return 0; }
static u32 STD pic_dc(Pic *p, u32 *o) { *o = 0; return 0; }
static u32 STD pic_select(Pic *p, u32 dc, u32 *old, u32 *bm) { if (old) *old = 0; if (bm) *bm = p->bmp; return NOT_IMPL; }
static u32 STD pic_keep(Pic *p, int *o) { *o = 1; return 0; }
static u32 STD pic_setkeep(Pic *p, int v) { return 0; }
static u32 STD pic_changed(Pic *p) { return 0; }
static u32 STD pic_save(Pic *p, void *s, int m, int *n) { if (n) *n = 0; return NOT_IMPL; }
static u32 STD pic_attr(Pic *p, u32 *o) { *o = 2; return 0; }
static void *PIC_VT[] = {pic_ask, com_add, pic_free, pic_handle, pic_pal, pic_type, pic_w, pic_h, pic_draw, pic_setpal, pic_dc, pic_select, pic_keep, pic_setkeep, pic_changed, pic_save, pic_attr};
static u32 picture(const u8 *b, u32 n, const Guid *g, void **o) {
  u32 size[3], *px = (u32 *)ZhPicture(b, n, size), *bits;
  *o = NULL;
  if (!px) return 0x800a01e1; // 알 수 없는 그림
  int info[10] = {40, size[0], -(int)size[1], 1 | 32 << 16};
  Pic *p = alloc(sizeof *p);
  p->o = (Obj){PIC_VT, 1}; p->w = size[0]; p->h = size[1]; p->type = 1; p->own = 1;
  p->bmp = CreateDIBSection(0, info, 0, (void **)&bits, NULL, 0);
  for (u32 i = 0; i < size[0] * size[1]; i++) { u32 c = px[i], a = c >> 24; bits[i] = a == 255 ? c : a << 24 | (c >> 16 & 255) * a / 255 << 16 | (c >> 8 & 255) * a / 255 << 8 | (c & 255) * a / 255; }
  release(px);
  u32 e = pic_ask(p, g, o);
  pic_free(p);
  return e;
}
u32 API OleLoadPicture(void *s, int size, int run, const Guid *g, void **o) { u32 n; u8 *b = stream_all(s, &n); if (size > 0 && n > size) n = size; u32 e = picture(b, n, g, o); release(b); return e; }
u32 API OleLoadPictureEx(void *s, int size, int run, const Guid *g, u32 x, u32 y, u32 f, void **o) { return OleLoadPicture(s, size, run, g, o); }
u32 API OleLoadPicturePath(const wch *path, void *outer, u32 r, u32 c, const Guid *g, void **o) {
  *o = NULL;
  u32 h = CreateFileW(path, 0x80000000, 1, NULL, 3, 0, 0), got = 0, n;
  if (h == ~0u) return 0x800a0035;
  n = GetFileSize(h, NULL); u8 *b = alloc(n + 1);
  ReadFile(h, b, n, &got, NULL); CloseHandle(h);
  n = picture(b, got, g, o); release(b);
  return n;
}
/** 이미 있는 비트맵을 그림으로 감싼다 */
u32 API OleCreatePictureIndirect(const struct { u32 size, type; uptr bmp; } *d, const Guid *g, int own, void **o) {
  *o = NULL;
  if (d && d->type != 1) return NOT_IMPL;
  Pic *p = alloc(sizeof *p); int bm[6] = {0};
  p->o = (Obj){PIC_VT, 1}; p->type = d ? 1 : 0; p->own = own;
  if (d) { p->bmp = d->bmp; u8 b[sizeof bm + sizeof(void *)]; GetObjectW(p->bmp, sizeof b, b); memcpy(bm, b, 24); p->w = bm[1]; p->h = bm[2]; }
  u32 e = pic_ask(p, g, o);
  pic_free(p);
  return e;
}
u32 API OleCreateFontIndirect(void *d, const void *g, void **o) { none(o); return NOT_IMPL; }
// from user32.dll
u32 K GetSysColor(int);
u32 API OleTranslateColor(u32 c, u32 pal, u32 *o) { u32 v = c >> 31 ? GetSysColor(c & 255) : c & 0xffffff; if (o) *o = v; return 0; }
u32 API OaBuildVersion(void) { return 0x0a0011d8; }
int API DllMain(u32 h, u32 why, void *r) { if (why == 1) self_ = h; return 1; }
