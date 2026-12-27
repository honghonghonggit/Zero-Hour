// 덜 쓰이는 C 라이브러리 함수들. 오래된 C++ 라이브러리(msvcp60)와 비주얼 C++ 2005 이후의 프로그램이 부른다.
// 여러 바이트 글자(_mbs…)는 가짜 PC의 글자판이 영어(한 글자가 한 바이트)라서 보통 글자 함수와 같다.
int K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, char *, int *);
int K CompareStringW(u32, u32, const wch *, int, const wch *, int);
int K CompareStringA(u32, u32, const char *, int, const char *, int);
int K LCMapStringW(u32, u32, const wch *, int, wch *, int);
int K LCMapStringA(u32, u32, const char *, int, char *, int);
int K GetLocaleInfoW(u32, u32, wch *, int);
int K GetStringTypeW(u32, const wch *, int, u16 *);
u32 K SearchPathA(const char *, const char *, const char *, u32, char *, char **);
u32 K SearchPathW(const wch *, const wch *, const wch *, u32, wch *, wch **);
void *K GetModuleHandleA(const char *);
int K FreeLibrary(void *);
int K GetDiskFreeSpaceA(const char *, u32 *, u32 *, u32 *, u32 *);
void K GetLocalTime(void *);
int K SetLocalTime(const void *);
u32 K FlsAlloc(void *);
int K FlsFree(u32);
void *K FlsGetValue(u32);
int K FlsSetValue(u32, void *);
int K InitializeCriticalSectionAndSpinCount(void *, u32);
void *K CreateEventW(void *, int, int, const wch *);
void *K CreateSemaphoreW(void *, int, int, const wch *);
int K GetUserDefaultLocaleName(wch *, int);

#define TOO_SMALL 34
#define WRONG 22

// ---- 언어. 언제나 "C" 하나다 ----
X int __unguarded_readlc_active = 0, __setlc_active = 0, __lc_clike = 1;
X int *___unguarded_readlc_active_add_func(void) { return &__unguarded_readlc_active; }
X int ___setlc_active_func(void) { return 0; }
X int ___mb_cur_max_l_func(void *l) { return __mb_cur_max; }
static struct { void *info, *mb; } one_locale;
X void *_wcreate_locale(int k, const wch *n) { return &one_locale; }
X void *__create_locale(int k, const char *n) { return &one_locale; }
X void *__get_current_locale(void) { return &one_locale; }
X void __free_locale(void *l) {}
X int __crtCompareStringA(void *l, u32 lc, u32 f, const char *a, int n, const char *b, int m, int cp) { return CompareStringA(lc, f, a, n, b, m); }
X int __crtCompareStringW(void *l, u32 lc, u32 f, const wch *a, int n, const wch *b, int m) { return CompareStringW(lc, f, a, n, b, m); }
X int __crtLCMapStringA(void *l, u32 lc, u32 f, const char *a, int n, char *b, int m, int cp, int err) { return LCMapStringA(lc, f, a, n, b, m); }
X int __crtLCMapStringW(u32 lc, u32 f, const wch *a, int n, wch *b, int m) { return LCMapStringW(lc, f, a, n, b, m); }
X int __crtGetLocaleInfoW(u32 lc, u32 t, wch *b, int n) { return GetLocaleInfoW(lc, t, b, n); }
X int __crtGetStringTypeW(void *l, u32 t, const wch *s, int n, u16 *o) { return GetStringTypeW(t, s, n, o); }
X int __crtCompareStringEx(const wch *lc, u32 f, const wch *a, int n, const wch *b, int m) { return CompareStringW(0x400, f, a, n, b, m); }
X int __crtLCMapStringEx(const wch *lc, u32 f, const wch *a, int n, wch *b, int m) { return LCMapStringW(0x400, f, a, n, b, m); }
X int __crtGetLocaleInfoEx(const wch *lc, u32 t, wch *b, int n) { return GetLocaleInfoW(0x400, t, b, n); }
X int __crtGetUserDefaultLocaleName(wch *b, int n) { return GetUserDefaultLocaleName(b, n); }
X int __crtIsValidLocaleName(const wch *n) { return n != NULL; }
X u64 __crtGetTickCount64(void) { return GetTickCount(); }
X void __crtSleep(u32 ms) { Sleep(ms); }
X u32 __crtFlsAlloc(void *f) { return FlsAlloc(f); }
X int __crtFlsFree(u32 i) { return FlsFree(i); }
X void *__crtFlsGetValue(u32 i) { return FlsGetValue(i); }
X int __crtFlsSetValue(u32 i, void *v) { return FlsSetValue(i, v); }
X int __crtInitializeCriticalSectionEx(void *c, u32 spin, u32 f) { return InitializeCriticalSectionAndSpinCount(c, spin); }
X void *__crtCreateEventExW(void *sa, const wch *n, u32 f, u32 acc) { return CreateEventW(sa, f & 1, f >> 1 & 1, n); }
X void *__crtCreateSemaphoreExW(void *sa, int a, int b, const wch *n, u32 f, u32 acc) { return CreateSemaphoreW(sa, a, b, n); }

// ---- 여러 바이트 글자 ----
X int _ismbbalnum(u32 c) { return isalnum(c); }
X int _ismbbalpha(u32 c) { return isalpha(c); }
X int _ismbbgraph(u32 c) { return isgraph(c); }
X int _ismbbprint(u32 c) { return isprint(c); }
X int _ismbbpunct(u32 c) { return ispunct(c); }
X int _ismbbblank(u32 c) { return c == ' ' || c == '\t'; }
X int _ismbcalnum(u32 c) { return c < 256 && isalnum(c); }
X int _ismbcalpha(u32 c) { return c < 256 && isalpha(c); }
X int _ismbcdigit(u32 c) { return c < 256 && isdigit(c); }
X int _ismbcgraph(u32 c) { return c < 256 && isgraph(c); }
X int _ismbclower(u32 c) { return c < 256 && islower(c); }
X int _ismbcupper(u32 c) { return c < 256 && isupper(c); }
X int _ismbcprint(u32 c) { return c < 256 && isprint(c); }
X int _ismbcpunct(u32 c) { return c < 256 && ispunct(c); }
X int _ismbcblank(u32 c) { return c == ' ' || c == '\t'; }
#define NEVER(n) X int n(u32 c) { return 0; } // 일본어 글자판에서만 참인 것들
NEVER(_ismbbkalnum) NEVER(_ismbbkana) NEVER(_ismbbkprint) NEVER(_ismbbkpunct) NEVER(_ismbchira) NEVER(_ismbckata) NEVER(_ismbcl0) NEVER(_ismbcl1) NEVER(_ismbcl2) NEVER(_ismbclegal) NEVER(_ismbcsymbol)
X int _ismbstrail(const u8 *s, const u8 *p) { return 0; }
#define SAME(n) X u32 n(u32 c) { return c; }
SAME(_mbbtombc) SAME(_mbcjistojms) SAME(_mbcjmstojis) SAME(_mbctohira) SAME(_mbctokata) SAME(_mbctombb)
X u32 _mbctolower(u32 c) { return c < 256 ? tolower(c) : c; }
X u32 _mbctoupper(u32 c) { return c < 256 ? toupper(c) : c; }
X int _mbbtype(u8 c, int k) { return 0; }
X int _mbsbtype(const u8 *s, u32 n) { for (u32 i = 0; i <= n; i++) if (!s[i]) return i == n ? 0 : -1; return 0; }
X u32 _mbclen(const u8 *s) { return 1; }
X void _mbccpy(u8 *d, const u8 *s) { *d = *s; }
X int _mbccpy_s(u8 *d, u32 n, int *k, const u8 *s) { if (!d || !n) return WRONG; if (k) *k = 1; *d = s ? *s : 0; return s ? 0 : WRONG; }
X char *_mbscpy(char *d, const char *s) { return strcpy(d, s); }
X char *_mbscat(char *d, const char *s) { return strcat(d, s); }
X char *_mbsdup(const char *s) { return _strdup(s); }
X char *_mbsncpy(char *d, const char *s, u32 n) { return strncpy(d, s, n); }
X char *_mbsncat(char *d, const char *s, u32 n) { return strncat(d, s, n); }
X char *_mbsnbcat(char *d, const char *s, u32 n) { return strncat(d, s, n); }
X int _mbsncmp(const char *a, const char *b, u32 n) { return strncmp(a, b, n); }
X int _mbsnicmp(const char *a, const char *b, u32 n) { return _strnicmp(a, b, n); }
X int _mbsncoll(const char *a, const char *b, u32 n) { return strncmp(a, b, n); }
X int _mbsnbcoll(const char *a, const char *b, u32 n) { return strncmp(a, b, n); }
X int _mbsnicoll(const char *a, const char *b, u32 n) { return _strnicmp(a, b, n); }
X int _mbsnbicoll(const char *a, const char *b, u32 n) { return _strnicmp(a, b, n); }
X char *_mbsninc(const char *s, u32 n) { u32 k = strnlen(s, n); return (char *)s + k; }
X u32 _mbsnlen(const char *s, u32 n) { return strnlen(s, n); }
X u32 _mbsnccnt(const char *s, u32 n) { return strnlen(s, n); }
X u32 _mbsnbcnt(const char *s, u32 n) { return strnlen(s, n); }
X u32 _mbstrlen(const char *s) { return strlen(s); }
X u32 _mbstrnlen(const char *s, u32 n) { return strnlen(s, n); }
X char *_mbsset(char *s, u32 c) { return _strset(s, c); }
X char *_mbsnset(char *s, u32 c, u32 n) { return _strnset(s, c, n); }
X char *_mbsnbset(char *s, u32 c, u32 n) { return _strnset(s, c, n); }
X char *_mbsspnp(const char *a, const char *b) { a += strspn(a, b); return *a ? (char *)a : NULL; }
X int _mbscpy_s(char *d, u32 n, const char *s) { return strcpy_s(d, n, s); }
X int _mbscat_s(char *d, u32 n, const char *s) { return strcat_s(d, n, s); }
X int _mbsncpy_s(char *d, u32 n, const char *s, u32 m) { return strncpy_s(d, n, s, m); }
X int _mbsnbcpy_s(char *d, u32 n, const char *s, u32 m) { return strncpy_s(d, n, s, m); }
X int _mbsncat_s(char *d, u32 n, const char *s, u32 m) { return strncat_s(d, n, s, m); }
X int _mbsnbcat_s(char *d, u32 n, const char *s, u32 m) { return strncat_s(d, n, s, m); }
X char *_mbstok_s(char *s, const char *d, char **c) { return strtok_s(s, d, c); }

// ---- 글자 채우기, 정렬, 찾기의 안전판 ----
#define SET_S(T, name, C) X int name(T *s, u32 n, C c) { u32 i = 0; if (!s || !n) return WRONG; while (i < n && s[i]) i++; if (i == n) { *s = 0; return WRONG; } while (i) s[--i] = c; return 0; }
SET_S(char, _strset_s, int) SET_S(wch, _wcsset_s, wch) SET_S(char, _mbsset_s, u32)
#define NSET_S(T, name, C) X int name(T *s, u32 n, C c, u32 k) { u32 i = 0; if (!s || !n) return WRONG; while (i < n && s[i]) i++; if (i == n) { *s = 0; return WRONG; } for (u32 j = 0; j < i && j < k; j++) s[j] = c; return 0; }
NSET_S(char, _strnset_s, int) NSET_S(wch, _wcsnset_s, wch) NSET_S(char, _mbsnset_s, u32) NSET_S(char, _mbsnbset_s, u32)
X u32 __wcsncnt(const wch *s, u32 n) { u32 i = 0; while (i < n && s[i]) i++; return i; }
X int _wcsncoll(const wch *a, const wch *b, u32 n) { return wcsncmp(a, b, n); }
typedef int (*CmpS)(void *, const void *, const void *);
X void *bsearch_s(const void *k, const void *base, u32 n, u32 w, CmpS f, void *x) {
  u32 lo = 0, hi = n;
  while (lo < hi) { u32 m = (lo + hi) / 2; void *p = (char *)base + m * w; int r = f(x, k, p); if (!r) return p; if (r < 0) hi = m; else lo = m + 1; }
  return NULL;
}
X void qsort_s(void *base, u32 n, u32 w, CmpS f, void *x) { // 힙 정렬: 자리를 더 쓰지 않고, 비교 함수가 이상해도 끝난다
  char *a = base;
#define SWAP(i, j) for (u32 q_ = 0; q_ < w; q_++) { char t_ = a[(i) * w + q_]; a[(i) * w + q_] = a[(j) * w + q_]; a[(j) * w + q_] = t_; }
  for (u32 s = n / 2, e = n; e > 1;) {
    if (s) s--; else { e--; SWAP(0, e) }
    for (u32 i = s, c; (c = 2 * i + 1) < e; i = c) {
      if (c + 1 < e && f(x, a + c * w, a + (c + 1) * w) < 0) c++;
      if (f(x, a + i * w, a + c * w) >= 0) break;
      SWAP(i, c)
    }
  }
}
X void *_lfind_s(const void *k, const void *b, u32 *n, u32 w, CmpS f, void *x) { for (u32 i = 0; i < *n; i++) if (!f(x, k, (char *)b + i * w)) return (char *)b + i * w; return NULL; }
X void *_lsearch_s(const void *k, void *b, u32 *n, u32 w, CmpS f, void *x) { void *p = _lfind_s(k, b, n, w, f, x); return p ? p : memcpy((char *)b + (*n)++ * w, k, w); }
X int wmemmove_s(wch *d, u32 cap, const wch *s, u32 n) { if (!n) return 0; if (!d || !s) return WRONG; if (n > cap) return TOO_SMALL; memmove(d, s, 2 * n); return 0; }

// ---- 메모리 ----
X void *_aligned_offset_malloc(u32 n, u32 a, u32 off) { char *p = malloc(n + a + sizeof p); if (!p) return p; u32 q = (((u32)p + sizeof p + off + a - 1) & -a) - off; if (q < (u32)p + sizeof p) q += a; ((void **)q)[-1] = p; return (void *)q; }
X void *_aligned_offset_realloc(void *p, u32 n, u32 a, u32 off) { void *q = n ? _aligned_offset_malloc(n, a, off) : NULL; if (p && q) { u32 have = _msize(((void **)p)[-1]) - ((u8 *)p - ((u8 **)p)[-1]); memcpy(q, p, have < n ? have : n); } if (p && (q || !n)) _aligned_free(p); return q; }
X void *_aligned_offset_recalloc(void *p, u32 c, u32 s, u32 a, u32 off) { u32 n = c * s, have = p ? _msize(((void **)p)[-1]) - ((u8 *)p - ((u8 **)p)[-1]) : 0; char *q = _aligned_offset_realloc(p, n, a, off); if (q && n > have) memset(q + have, 0, n - have); return q; }
X void *_aligned_recalloc(void *p, u32 c, u32 s, u32 a) { return _aligned_offset_recalloc(p, c, s, a, 0); }
X void *_malloc_base(uptr n) { return malloc(n); }
X void *_calloc_base(uptr a, uptr b) { return calloc(a, b); }
X void *_realloc_base(void *p, uptr n) { return realloc(p, n); }
X void _free_base(void *p) { free(p); }
X void _freea(void *p) { u32 *h = (u32 *)p - PICK(2, 4); if (p && *h == 0xdddd) free(h); } // 힙에서 얻은 것에만 표가 붙어 있다
X void _freea_s(void *p) { _freea(p); }
X int _heapset(u32 c) { return -2; }
X int _heapwalk(void *e) { return -5; } // 더 볼 것이 없다
X int _heapused(uptr *a, uptr *b) { return 0; }
X u32 _set_malloc_crt_max_wait(u32 v) { return 0; }
X u32 _get_sbh_threshold(void) { return 0; }
X int _set_sbh_threshold(u32 v) { return 0; }
X u32 _get_amblksiz(u32 *v) { *v = 16; return 0; }
X u32 _set_amblksiz(u32 v) { return 0; }

// ---- 서식: 콘솔로, 차례를 바꿔서(%2$s), 안전판 ----
X int _putwch(int c) { return _putch(c < 256 ? c : '?') == -1 ? 0xffff : c; }
X int _cputws(const wch *s) { while (*s) _putwch(*s++); return 0; }
static int con(const void *m, int wide, va_list a) { int r = vf(_iob + 1, m, wide, a, 0); fflush(_iob + 1); return r; }
#define VCON(v, d, T, w) X int v(const T *m, va_list a) { return con(m, w, a); } X int d(const T *m, ...) { VA(con(m, w, a)); }
VCON(_vcprintf, _cprintf_x, char, 0) VCON(_vcprintf_s, _cprintf_s, char, 0) VCON(_vcwprintf, _cwprintf, wch, 1) VCON(_vcwprintf_s, _cwprintf_s, wch, 1)
X int __conio_common_vcprintf(u64 op, const char *m, void *l, va_list a) { return con(m, 0, a); }
X int __conio_common_vcprintf_s(u64 op, const char *m, void *l, va_list a) { return con(m, 0, a); }
X int __conio_common_vcwprintf(u64 op, const wch *m, void *l, va_list a) { return con(m, 1, a); }
X int __conio_common_vcwprintf_s(u64 op, const wch *m, void *l, va_list a) { return con(m, 1, a); }
X int vprintf_s(const char *m, va_list a) { return vf(_iob + 1, m, 0, a, 0); }
X int vwprintf_s(const wch *m, va_list a) { return vf(_iob + 1, m, 1, a, 0); }
X int vfprintf_s(FILE *f, const char *m, va_list a) { return vf(f, m, 0, a, 0); }
X int vfwprintf_s(FILE *f, const wch *m, va_list a) { return vf(f, m, 1, a, 0); }
X int __stdio_common_vfwprintf_s(u64 op, FILE *f, const wch *m, void *l, va_list a) { return vf(f, m, 1, a, 1); }
static int cut_c(int n, void *b, u32 cap, int wide) { if ((u32)n < cap) return n; if (b && cap) { if (wide) ((wch *)b)[cap - 1] = 0; else ((char *)b)[cap - 1] = 0; } return -1; }
X int _vsnprintf_c(char *b, u32 cap, const char *m, va_list a) { return cut_c(vs(b, cap, m, 0, a, 0), b, cap, 0); }
X int _snprintf_c(char *b, u32 cap, const char *m, ...) { VA(_vsnprintf_c(b, cap, m, a)); }
X int _vswprintf_c(wch *b, u32 cap, const wch *m, va_list a) { return cut_c(vs(b, cap, m, 1, a, 0), b, cap, 1); }
X int _swprintf_c(wch *b, u32 cap, const wch *m, ...) { VA(_vswprintf_c(b, cap, m, a)); }
X int _vswprintf(wch *b, const wch *m, va_list a) { return vs(b, 0x7fffffff, m, 1, a, 0); }
X int vsnprintf(char *b, u32 cap, const char *m, va_list a) { int n = vs(b, cap, m, 0, a, 1); if (b && cap && (u32)n >= cap) b[cap - 1] = 0; return n; }
/** "%2$s %1$d"의 인자를 적힌 차례대로 늘어놓고 번호를 지운 서식을 만든다. 번호가 없으면 0 */
static int in_order(const void *m, int wide, uptr *a, wch *f, uptr *v) {
#define FC(i) (wide ? ((const wch *)m)[i] : ((const u8 *)m)[i])
  u32 at[20] = {0}, big[20] = {0}; int found = 0, n = 0, k = 0;
  for (int pass = 0; pass < 2; pass++) {
    for (u32 i = n = k = 0; FC(i) && n < 1000; i++) {
      if (FC(i) != '%') { f[n++] = FC(i); continue; }
      f[n++] = '%'; i++;
      if (FC(i) == '%') { f[n++] = '%'; continue; }
      int no = 0; u32 j = i;
      while (p_digit(FC(j))) no = no * 10 + FC(j++) - '0';
      if (FC(j) != '$' || no < 1 || no > 19) return 0;
      found = 1; int wide64 = 0, c;
      for (i = j + 1; (c = FC(i)) && !(p_low(c) >= 'a' && p_low(c) <= 'z' && c != 'l' && c != 'h' && c != 'w' && c != 'I'); i++) {
        if (c == '*') { int s = 0; for (i++; p_digit(FC(i)); i++) s = s * 10 + FC(i) - '0'; if (s < 1 || s > 19) return 0; if (pass && k < 40) v[k++] = a[at[s]]; f[n++] = '*'; continue; }
        if (c == 'I' && FC(i + 1) == '6' || c == 'l' && FC(i + 1) == 'l') wide64 = 1;
        f[n++] = c;
      }
      if (!c) return 0;
      f[n++] = c; c = p_low(c);
      if (c == 'f' || c == 'e' || c == 'g') wide64 = 1;
      if (!pass) big[no] = wide64 && sizeof *a == 4; else if (k < 40) { v[k++] = a[at[no]]; if (big[no]) v[k++] = a[at[no] + 1]; }
    }
    if (!pass) for (int i = 1, o = 0; i < 20; i++) { at[i] = o; o += 1 + big[i]; }
  }
  f[n] = 0; return found;
}
/** 넓은 서식으로 바꿔 부르므로 %s의 뜻이 뒤집히지 않게 %S로 고쳐 준다 */
static int vs_p(void *b, u32 cap, const void *m, int wide, va_list a) {
  wch f[1100]; uptr v[48];
  if (!in_order(m, wide, (uptr *)a, f, v)) return vs(b, cap, m, wide, a, 0);
  if (wide) return vs(b, cap, f, 1, (va_list)v, 0);
  char g[1100]; int i = 0; do g[i] = f[i]; while (f[i++]);
  return vs(b, cap, g, 0, (va_list)v, 0);
}
static int vf_p(FILE *f, const void *m, int wide, va_list a) {
  int n = vs_p(NULL, 0, m, wide, a); void *t = malloc(2 * n + 2); vs_p(t, n + 1, m, wide, a);
  if (wide) fputws(t, f); else fwrite(t, 1, n, f); free(t); return n;
}
#define POS(T, w, sp, vsp, sc, vsc, fp, vfp, pp, vpp) \
  X int vsp(T *b, u32 cap, const T *m, va_list a) { return cut_c(vs_p(b, cap, m, w, a), b, cap, w); } X int sp(T *b, u32 cap, const T *m, ...) { VA(vsp(b, cap, m, a)); } \
  X int vsc(const T *m, va_list a) { return vs_p(NULL, 0, m, w, a); } X int sc(const T *m, ...) { VA(vsc(m, a)); } \
  X int vfp(FILE *f, const T *m, va_list a) { return vf_p(f, m, w, a); } X int fp(FILE *f, const T *m, ...) { VA(vfp(f, m, a)); } \
  X int vpp(const T *m, va_list a) { return vf_p(_iob + 1, m, w, a); } X int pp(const T *m, ...) { VA(vpp(m, a)); }
POS(char, 0, _sprintf_p, _vsprintf_p, _scprintf_p, _vscprintf_p, _fprintf_p, _vfprintf_p, _printf_p, _vprintf_p)
POS(wch, 1, _swprintf_p, _vswprintf_p, _scwprintf_p, _vscwprintf_p, _fwprintf_p, _vfwprintf_p, _wprintf_p, _vwprintf_p)
X int __stdio_common_vsprintf_p(u64 op, char *b, u32 cap, const char *m, void *l, va_list a) { return _vsprintf_p(b, cap, m, a); }
X int __stdio_common_vswprintf_p(u64 op, wch *b, u32 cap, const wch *m, void *l, va_list a) { return _vswprintf_p(b, cap, m, a); }
X int __stdio_common_vfprintf_p(u64 op, FILE *f, const char *m, void *l, va_list a) { return vf_p(f, m, 0, a); }
X int __stdio_common_vfwprintf_p(u64 op, FILE *f, const wch *m, void *l, va_list a) { return vf_p(f, m, 1, a); }

// 언어를 함께 건네는 판(_l). 언어는 하나뿐이라 버린다.
#define PL(name, T, body) X int name(const T *m, void *l, ...) { va_list a; va_start(a, l); return body; }
#define SL(name, T, body) X int name(T *b, const T *m, void *l, ...) { va_list a; va_start(a, l); return body; }
#define NL(name, T, body) X int name(T *b, u32 cap, const T *m, void *l, ...) { va_list a; va_start(a, l); return body; }
#define ML(name, T, body) X int name(T *b, u32 cap, u32 max, const T *m, void *l, ...) { va_list a; va_start(a, l); return body; }
#define FLP(name, T, body) X int name(FILE *f, const T *m, void *l, ...) { va_list a; va_start(a, l); return body; }
PL(_printf_l, char, vf(_iob + 1, m, 0, a, 0)) PL(_printf_s_l, char, vf(_iob + 1, m, 0, a, 0)) PL(_wprintf_l, wch, vf(_iob + 1, m, 1, a, 0)) PL(_wprintf_s_l, wch, vf(_iob + 1, m, 1, a, 0))
PL(_cprintf_l, char, con(m, 0, a)) PL(_cwprintf_l, wch, con(m, 1, a)) PL(_scprintf_l, char, vs(NULL, 0, m, 0, a, 0)) PL(_scwprintf_l, wch, vs(NULL, 0, m, 1, a, 0))
SL(_sprintf_l, char, vs(b, 0x7fffffff, m, 0, a, 0)) SL(__swprintf_l, wch, vs(b, 0x7fffffff, m, 1, a, 0))
NL(_snprintf_l, char, _vsnprintf(b, cap, m, a)) NL(_snwprintf_l, wch, _vsnwprintf(b, cap, m, a)) NL(_sprintf_s_l, char, vs_s(b, cap, m, 0, a, 0, cap)) NL(_swprintf_s_l, wch, vs_s(b, cap, m, 1, a, 0, cap)) NL(_swprintf_c_l, wch, _vswprintf_c(b, cap, m, a)) NL(_snprintf_c_l, char, _vsnprintf_c(b, cap, m, a))
ML(_snprintf_s_l, char, vs_s(b, cap, m, 0, a, 0, max)) ML(_snwprintf_s_l, wch, vs_s(b, cap, m, 1, a, 0, max))
FLP(_fprintf_l, char, vf(f, m, 0, a, 0)) FLP(_fprintf_s_l, char, vf(f, m, 0, a, 0)) FLP(_fwprintf_l, wch, vf(f, m, 1, a, 0)) FLP(_fwprintf_s_l, wch, vf(f, m, 1, a, 0))
X int _vprintf_l(const char *m, void *l, va_list a) { return vf(_iob + 1, m, 0, a, 0); }
X int _vwprintf_l(const wch *m, void *l, va_list a) { return vf(_iob + 1, m, 1, a, 0); }
X int _vfprintf_l(FILE *f, const char *m, void *l, va_list a) { return vf(f, m, 0, a, 0); }
X int _vfwprintf_l(FILE *f, const wch *m, void *l, va_list a) { return vf(f, m, 1, a, 0); }
X int _vsprintf_l(char *b, const char *m, void *l, va_list a) { return vs(b, 0x7fffffff, m, 0, a, 0); }
X int __vswprintf_l(wch *b, const wch *m, void *l, va_list a) { return vs(b, 0x7fffffff, m, 1, a, 0); }
X int _vsnprintf_l(char *b, u32 cap, const char *m, void *l, va_list a) { return _vsnprintf(b, cap, m, a); }
X int _vsnwprintf_l(wch *b, u32 cap, const wch *m, void *l, va_list a) { return _vsnwprintf(b, cap, m, a); }
X int _vsprintf_s_l(char *b, u32 cap, const char *m, void *l, va_list a) { return vs_s(b, cap, m, 0, a, 0, cap); }
X int _vswprintf_s_l(wch *b, u32 cap, const wch *m, void *l, va_list a) { return vs_s(b, cap, m, 1, a, 0, cap); }
X int _vswprintf_c_l(wch *b, u32 cap, const wch *m, void *l, va_list a) { return _vswprintf_c(b, cap, m, a); }
X int _vsnprintf_s_l(char *b, u32 cap, u32 max, const char *m, void *l, va_list a) { return vs_s(b, cap, m, 0, a, 0, max); }
X int _vsnwprintf_s_l(wch *b, u32 cap, u32 max, const wch *m, void *l, va_list a) { return vs_s(b, cap, m, 1, a, 0, max); }
X int _vscprintf_l(const char *m, void *l, va_list a) { return vs(NULL, 0, m, 0, a, 0); }
X int _vscwprintf_l(const wch *m, void *l, va_list a) { return vs(NULL, 0, m, 1, a, 0); }

// ---- 읽기(scanf) ----
#define INS(...) In i = {__VA_ARGS__}
X int fwscanf_s(FILE *f, const wch *m, ...) { INS(.f = f, .wide = 1); VA(scan(&i, m, 1, a, 1)); }
X int scanf_s(const char *m, ...) { INS(.f = _iob); VA(scan(&i, m, 0, a, 1)); }
X int wscanf_s(const wch *m, ...) { INS(.f = _iob, .wide = 1); VA(scan(&i, m, 1, a, 1)); }
X int vscanf(const char *m, va_list a) { INS(.f = _iob); return scan(&i, m, 0, a, 0); }
X int vscanf_s(const char *m, va_list a) { INS(.f = _iob); return scan(&i, m, 0, a, 1); }
X int vwscanf(const wch *m, va_list a) { INS(.f = _iob, .wide = 1); return scan(&i, m, 1, a, 0); }
X int vwscanf_s(const wch *m, va_list a) { INS(.f = _iob, .wide = 1); return scan(&i, m, 1, a, 1); }
X int vfscanf(FILE *f, const char *m, va_list a) { INS(.f = f); return scan(&i, m, 0, a, 0); }
X int vfscanf_s(FILE *f, const char *m, va_list a) { INS(.f = f); return scan(&i, m, 0, a, 1); }
X int vfwscanf(FILE *f, const wch *m, va_list a) { INS(.f = f, .wide = 1); return scan(&i, m, 1, a, 0); }
X int vfwscanf_s(FILE *f, const wch *m, va_list a) { INS(.f = f, .wide = 1); return scan(&i, m, 1, a, 1); }
X int vsscanf_s(const char *s, const char *m, va_list a) { INS(.s = (u8 *)s); return scan(&i, m, 0, a, 1); }
X int vswscanf(const wch *s, const wch *m, va_list a) { INS(.w = s); return scan(&i, m, 1, a, 0); }
X int vswscanf_s(const wch *s, const wch *m, va_list a) { INS(.w = s); return scan(&i, m, 1, a, 1); }
X int __stdio_common_vfwscanf(u64 op, FILE *f, const wch *m, void *l, va_list a) { INS(.f = f, .wide = 1); return scan(&i, m, 1, a, op & 1); }
X int _sscanf_l(const char *s, const char *m, void *l, ...) { INS(.s = (u8 *)s); va_list a; va_start(a, l); return scan(&i, m, 0, a, 0); }
X int _sscanf_s_l(const char *s, const char *m, void *l, ...) { INS(.s = (u8 *)s); va_list a; va_start(a, l); return scan(&i, m, 0, a, 1); }
X int _swscanf_l(const wch *s, const wch *m, void *l, ...) { INS(.w = s); va_list a; va_start(a, l); return scan(&i, m, 1, a, 0); }
X int _swscanf_s_l(const wch *s, const wch *m, void *l, ...) { INS(.w = s); va_list a; va_start(a, l); return scan(&i, m, 1, a, 1); }
/** 글자 수를 정해 읽기: 그만큼만 베껴서 끝을 닫고 읽는다 */
static int scan_n(const void *s, u32 n, const void *m, int wide, va_list a, int safe) {
  u32 k = wide ? wcsnlen(s, n) : strnlen(s, n), w = 1 + wide; char *t = calloc(k + 1, w); memcpy(t, s, k * w);
  In i = {.s = wide ? NULL : (u8 *)t, .w = wide ? (wch *)t : NULL}; int r = scan(&i, m, wide, a, safe); free(t); return r;
}
X int _snscanf(const char *s, u32 n, const char *m, ...) { VA(scan_n(s, n, m, 0, a, 0)); }
X int _snscanf_s(const char *s, u32 n, const char *m, ...) { VA(scan_n(s, n, m, 0, a, 1)); }
X int _snwscanf(const wch *s, u32 n, const wch *m, ...) { VA(scan_n(s, n, m, 1, a, 0)); }
X int _snwscanf_s(const wch *s, u32 n, const wch *m, ...) { VA(scan_n(s, n, m, 1, a, 1)); }
X int _cscanf(const char *m, ...) { INS(.f = _iob); VA(scan(&i, m, 0, a, 0)); }
X int _cscanf_s(const char *m, ...) { INS(.f = _iob); VA(scan(&i, m, 0, a, 1)); }
X int _cwscanf(const wch *m, ...) { INS(.f = _iob, .wide = 1); VA(scan(&i, m, 1, a, 0)); }

// ---- 파일과 콘솔 ----
static int back_c = -1; // _ungetch로 되돌린 글자 하나
X int _ungetch(int c) { if (c == -1 || back_c != -1) return -1; return back_c = c; }
X int _ungetwch(int c) { return _ungetch(c); }
static int key(void) { if (back_c != -1) { int c = back_c; back_c = -1; return c; } return _getch(); }
X int _getwch(void) { return key() & 0xffff; }
X int _getwche(void) { return key() & 0xffff; }
X int _cgets_s(char *b, u32 cap, uptr *got) { u32 n = 0; int c; while (n + 1 < cap && (c = key()) != -1 && c != '\r' && c != '\n') b[n++] = c; if (cap) b[n] = 0; if (got) *got = n; return 0; }
X char *_cgets(char *b) { u32 n; _cgets_s(b + 2, (u8)*b, &n); b[1] = n; return b + 2; }
X int _cgetws_s(wch *b, u32 cap, uptr *got) { u32 n = 0; int c; while (n + 1 < cap && (c = key()) != -1 && c != '\r' && c != '\n') b[n++] = c; if (cap) b[n] = 0; if (got) *got = n; return 0; }
X int _fputchar(int c) { return fputc(c, _iob + 1); }
X int _fgetwchar(void) { return fgetwc(_iob); }
X wch *_getws(wch *b) { int n = 0, c; while ((c = fgetwc(_iob)) != 0xffff && c != '\n') b[n++] = c; if (c == 0xffff && !n) return NULL; b[n] = 0; return b; }
X wch *_getws_s(wch *b, u32 cap) { u32 n = 0; int c; while ((c = fgetwc(_iob)) != 0xffff && c != '\n') if (n + 1 < cap) b[n++] = c; if (c == 0xffff && !n || !cap) return NULL; b[n] = 0; return b; }
X char *gets_s(char *b, u32 cap) { u32 n = 0; int c; while ((c = fgetc(_iob)) != -1 && c != '\n') if (n + 1 < cap) b[n++] = c; if (c == -1 && !n || !cap) return NULL; b[n] = 0; return b; }
X u32 fread_s(void *b, u32 cap, u32 w, u32 n, FILE *f) { if (!w || !n) return 0; if (cap / w < n) n = cap / w; return fread(b, w, n, f); }
X FILE *_wfreopen(const wch *p, const wch *m, FILE *f) { char q[600], b[16]; WideCharToMultiByte(0, 0, p, -1, q, 600, NULL, NULL); return freopen(q, mode_a(m, b), f); }
X int freopen_s(FILE **o, const char *p, const char *m, FILE *f) { *o = freopen(p, m, f); return *o ? 0 : *_errno(); }
X int _wfreopen_s(FILE **o, const wch *p, const wch *m, FILE *f) { *o = _wfreopen(p, m, f); return *o ? 0 : *_errno(); }
X int tmpfile_s(FILE **f) { *f = tmpfile(); return *f ? 0 : *_errno(); }
X int _rmtmp(void) { int n = 0; for (int i = 3; i < 256; i++) { FILE *f = each_file(i); if (f && f->tmp) fclose(f), n++; } return n; }
X int tmpnam_s(char *b, u32 cap) { char t[40]; tmpnam(t); return strcpy_s(b, cap, t); }
X wch *_wtmpnam(wch *b) { static wch own[32]; char t[40]; tmpnam(t); if (!b) b = own; for (int i = 0; (b[i] = t[i]); i++); return b; }
X int _wtmpnam_s(wch *b, u32 cap) { wch t[40]; _wtmpnam(t); return wcscpy_s(b, cap, t); }
X wch *_wtempnam(const wch *dir, const wch *pre) { char d[300], p[100]; if (dir) WideCharToMultiByte(0, 0, dir, -1, d, 300, NULL, NULL); if (pre) WideCharToMultiByte(0, 0, pre, -1, p, 100, NULL, NULL); char *t = _tempnam(dir ? d : NULL, pre ? p : NULL); if (!t) return NULL; u32 n = strlen(t) + 1; wch *w = malloc(2 * n); for (u32 i = 0; i < n; i++) w[i] = (u8)t[i]; free(t); return w; }
X int _mktemp_s(char *t, u32 n) { return _mktemp(t) ? 0 : WRONG; }
X wch *_wmktemp(wch *t) { char b[400]; u32 n = WideCharToMultiByte(0, 0, t, -1, b, 400, NULL, NULL); if (!_mktemp(b)) return NULL; for (u32 i = 0; i < 7 && i < n; i++) t[n - 1 - i] = b[n - 1 - i]; return t; }
X int _wmktemp_s(wch *t, u32 n) { return _wmktemp(t) ? 0 : WRONG; }
X int _wutime(const wch *p, const Time *t) { i64 v[2]; if (t) v[0] = t[0], v[1] = t[1]; void *h = CreateFileW(p, 0x40000000, 3, NULL, 3, 0x02000000, NULL); int r = touch(h, t ? v : NULL); if (h != (void *)-1) CloseHandle(h); return r; }
X int _wutime32(const wch *p, const int *t) { Time v[2]; if (t) v[0] = t[0], v[1] = t[1]; return _wutime(p, t ? v : NULL); }
X int _wutime64(const wch *p, const i64 *t) { void *h = CreateFileW(p, 0x40000000, 3, NULL, 3, 0x02000000, NULL); int r = touch(h, t); if (h != (void *)-1) CloseHandle(h); return r; }
X int _futime32(int fd, const int *t) { Time v[2]; if (t) v[0] = t[0], v[1] = t[1]; return _futime(fd, t ? v : NULL); }
X wch *_wgetdcwd(int d, wch *b, int n) { if (!d || d == _getdrive()) return _wgetcwd(b, n); char t[300]; if (!_getdcwd(d, t, 300)) return NULL; u32 k = strlen(t) + 1; if (!b) b = malloc(2 * (k > n ? k : n)); else if (k > n) { *_errno() = 34; return NULL; } for (u32 i = 0; i < k; i++) b[i] = (u8)t[i]; return b; }
X u32 _getdiskfree(u32 d, u32 *o) { char r[4] = "A:\\"; r[0] += d - 1; u32 sec, by, fr, tot; if (!GetDiskFreeSpaceA(d ? r : NULL, &sec, &by, &fr, &tot)) return GetLastError(); o[0] = tot; o[1] = fr; o[2] = sec; o[3] = by; return 0; }
#define SEARCH(T, env, s, s_s, find, get, set, len) \
  X int s_s(const T *f, const T *e, T *o, u32 n) { T *v = get(e), *w; if (!n) return WRONG; *o = 0; if (find(L_##T, f, NULL, n, o, &w) || v && find(v, f, NULL, n, o, &w)) return 0; *o = 0; *_errno() = 2; return 2; } \
  X void s(const T *f, const T *e, T *o) { s_s(f, e, o, 260); }
#define L_char "."
#define L_wch L"."
SEARCH(char, , _searchenv, _searchenv_s, SearchPathA, getenv, , ) SEARCH(wch, , _wsearchenv, _wsearchenv_s, SearchPathW, _wgetenv, , )
FIND(FindA, char, Fa32, int, u32, _findfirst32, _findnext32, FindFirstFileA, FindNextFileA, strcpy)
FIND(FindA, char, Fa32i64, int, i64, _findfirst32i64, _findnext32i64, FindFirstFileA, FindNextFileA, strcpy)
FIND(FindW, wch, Fw32, int, u32, _wfindfirst32, _wfindnext32, FindFirstFileW, FindNextFileW, wcscpy)
FIND(FindW, wch, Fw32i64, int, i64, _wfindfirst32i64, _wfindnext32i64, FindFirstFileW, FindNextFileW, wcscpy)

// ---- 날짜 ----
static wch *wide_of(const char *s) { static wch b[2][64]; static int k; wch *w = b[k ^= 1]; int i = 0; do w[i] = (u8)s[i]; while (s[i++] && i < 64); return w; }
X int asctime_s(char *b, u32 n, const Tm *t) { if (!b || n < 26 || !t) return WRONG; strcpy(b, asctime(t)); return 0; }
X wch *_wasctime(const Tm *t) { return wide_of(asctime(t)); }
X int _wasctime_s(wch *b, u32 n, const Tm *t) { if (!b || n < 26 || !t) return WRONG; wcscpy(b, wide_of(asctime(t))); return 0; }
X int _ctime32_s(char *b, u32 n, const int *t) { if (!b || n < 26 || !t || *t < 0) return WRONG; strcpy(b, _ctime32(t)); return 0; }
X int _ctime64_s(char *b, u32 n, const i64 *t) { char *s; if (!b || n < 26 || !t || !(s = _ctime64(t))) return WRONG; strcpy(b, s); return 0; }
X wch *_wctime(const Time *t) { char *s = ctime(t); return s ? wide_of(s) : NULL; }
X wch *_wctime32(const int *t) { Time v = *t; return _wctime(&v); }
X wch *_wctime64(const i64 *t) { char *s = _ctime64(t); return s ? wide_of(s) : NULL; }
X int _wctime32_s(wch *b, u32 n, const int *t) { if (!b || n < 26 || !t || *t < 0) return WRONG; wcscpy(b, _wctime32(t)); return 0; }
X int _wctime64_s(wch *b, u32 n, const i64 *t) { wch *s; if (!b || n < 26 || !t || !(s = _wctime64(t))) return WRONG; wcscpy(b, s); return 0; }
X int _strdate_s(char *b, u32 n) { if (!b || !n) return WRONG; if (n < 9) { *b = 0; return TOO_SMALL; } _strdate(b); return 0; }
X int _strtime_s(char *b, u32 n) { if (!b || !n) return WRONG; if (n < 9) { *b = 0; return TOO_SMALL; } _strtime(b); return 0; }
X wch *_wstrdate(wch *b) { char t[12]; return wcscpy(b, wide_of(_strdate(t))); }
X wch *_wstrtime(wch *b) { char t[12]; return wcscpy(b, wide_of(_strtime(t))); }
X int _wstrdate_s(wch *b, u32 n) { if (!b || !n) return WRONG; if (n < 9) { *b = 0; return TOO_SMALL; } _wstrdate(b); return 0; }
X int _wstrtime_s(wch *b, u32 n) { if (!b || !n) return WRONG; if (n < 9) { *b = 0; return TOO_SMALL; } _wstrtime(b); return 0; }
X int _ftime32_s(void *o) { if (!o) return WRONG; _ftime32(o); return 0; }
X int _ftime64_s(void *o) { if (!o) return WRONG; _ftime64(o); return 0; }
X int _timespec64_get(struct { i64 s; int ns; } *o, int base) { u64 t; if (!o || base != 1) return 0; GetSystemTimeAsFileTime(&t); o->s = t / 10000000 - 11644473600ull; o->ns = t % 10000000 * 100; return 1; }
X int _timespec32_get(struct { int s, ns; } *o, int base) { u64 t; if (!o || base != 1) return 0; GetSystemTimeAsFileTime(&t); o->s = t / 10000000 - 11644473600ull; o->ns = t % 10000000 * 100; return 1; }
X void _getsystime(Tm *o) { Time t = time(NULL); *o = *localtime(&t); }
X u32 _setsystime(Tm *t, u32 ms) { return 0; }
X int *__p__dstbias(void) { return &_dstbias; }
X int *__dstbias(void) { return &_dstbias; }
X int _get_dstbias(int *o) { *o = _dstbias; return 0; }
X char **__tzname(void) { return _tzname; }
X int _get_tzname(uptr *n, char *b, u32 cap, int i) { u32 k = strlen(_tzname[i & 1]) + 1; *n = k; if (!b) return 0; return strcpy_s(b, cap, _tzname[i & 1]); }

// ---- 오류 글 ----
X int _strerror_s(char *b, u32 n, const char *s) { if (!b || !n) return WRONG; char *t = _strerror(s); u32 i = 0; for (; t[i] && i + 1 < n; i++) b[i] = t[i]; b[i] = 0; return 0; }
X wch *__wcserror(const wch *s) { static wch b[200]; char *e = strerror(*_errno()); _snwprintf(b, 199, s ? L"%.90s: %S\n" : L"%.0s%S\n", s ? s : L"", e); return b; }
X int _wcserror_s(wch *b, u32 n, int e) { if (!b || !n) return WRONG; char *t = strerror(e); u32 i = 0; for (; t[i] && i + 1 < n; i++) b[i] = t[i]; b[i] = 0; return 0; }
X int __wcserror_s(wch *b, u32 n, const wch *s) { if (!b || !n) return WRONG; wch *t = __wcserror(s); u32 i = 0; for (; t[i] && i + 1 < n; i++) b[i] = t[i]; b[i] = 0; return 0; }
X void _dosmaperr(u32 e) { SetLastError(e); fail(); }

// ---- 글자와 숫자 ----
X int isleadbyte(int c) { return 0; }
X int __iswcsym(u32 c) { return iswalnum(c) || c == '_'; }
X int __iswcsymf(u32 c) { return iswalpha(c) || c == '_'; }
X int wctrans(const char *n) { return !strcmp(n, "tolower") ? 2 : !strcmp(n, "toupper") ? 1 : 0; }
X u32 towctrans(u32 c, int t) { return t == 1 ? towupper(c) : towlower(c); }
X i64 strtoimax(const char *s, char **e, int b) { return _strtoi64(s, e, b); }
X u64 strtoumax(const char *s, char **e, int b) { return _strtoui64(s, e, b); }
X i64 wcstoimax(const wch *s, wch **e, int b) { return _wcstoi64(s, e, b); }
X u64 wcstoumax(const wch *s, wch **e, int b) { return _wcstoui64(s, e, b); }
typedef struct { i64 q, r; } Div64;
X Div64 lldiv(i64 a, i64 b) { return (Div64){a / b, a % b}; }
X Div64 imaxdiv(i64 a, i64 b) { return (Div64){a / b, a % b}; }
X int _atodbl(double *o, char *s) { *o = strtod(s, NULL); return _finite(*o) ? 0 : 3; }
X int _atoflt(float *o, const char *s) { double v = strtod(s, NULL); *o = v; return _finite(*o) ? 0 : 3; }
/** 80비트 실수(열 바이트)로 */
X int _atoldbl(void *o, char *s) { L v = strtod(s, NULL); memcpy(o, &v, 10); return 0; }
X int _ecvt_s(char *b, u32 cap, double v, int n, int *pt, int *neg) { char *s = _ecvt(v, n, pt, neg); return strcpy_s(b, cap, s); }
X int _fcvt_s(char *b, u32 cap, double v, int n, int *pt, int *neg) { char *s = _fcvt(v, n, pt, neg); return strcpy_s(b, cap, s); }
X int _gcvt_s(char *b, u32 cap, double v, int n) { char t[100]; _gcvt(v, n > 60 ? 60 : n, t); return strcpy_s(b, cap, t); }
X int mbsrtowcs_s(uptr *r, wch *d, u32 cap, const char **s, u32 n, void *st) { int e = mbstowcs_s(r, d, cap, *s, n); if (!e && d) *s = NULL; return e; }
X int wcsrtombs_s(uptr *r, char *d, u32 cap, const wch **s, u32 n, void *st) { int e = wcstombs_s(r, d, cap, *s, n); if (!e && d) *s = NULL; return e; }
/** UTF-8에서 한 글자. 두 칸짜리 글자의 뒤 반쪽은 st에 남겨 둔다 */
static int utf8(u32 *c, const u8 *s, u32 n) {
  if (!n) return -2; u32 k = *s < 0x80 ? 1 : *s >> 5 == 6 ? 2 : *s >> 4 == 14 ? 3 : *s >> 3 == 30 ? 4 : 0; if (!k) { *_errno() = 42; return -1; }
  *c = k == 1 ? *s : *s & 0x7f >> k; for (u32 i = 1; i < k; i++) { if (i >= n) return -2; if (s[i] >> 6 != 2) { *_errno() = 42; return -1; } *c = *c << 6 | s[i] & 63; } return *c ? k : 0;
}
X iptr mbrtoc32(u32 *o, const char *s, u32 n, u32 *st) { u32 c = 0; if (!s) return 0; int k = utf8(&c, (u8 *)s, n); if (k >= 0 && o) *o = c; return k; }
X iptr mbrtoc16(wch *o, const char *s, u32 n, u32 *st) { static u32 own; if (!st) st = &own; if (*st) { if (o) *o = *st; *st = 0; return -3; } u32 c = 0; if (!s) return 0; int k = utf8(&c, (u8 *)s, n); if (k < 0) return k; if (c > 0xffff) { *st = 0xdc00 | c & 0x3ff; c = 0xd800 + (c - 0x10000 >> 10); } if (o) *o = c; return k; }
X u32 c32rtomb(char *d, u32 c, void *st) { if (!d) return 1; if (c < 0x80) { d[0] = c; return 1; } int n = c < 0x800 ? 2 : c < 0x10000 ? 3 : 4; for (int i = n - 1; i; i--) d[i] = 0x80 | c & 63, c >>= 6; d[0] = (0xf00 >> n & 0xf0) | (n == 2 ? 0xc0 : n == 3 ? 0xe0 : 0xf0) | c; return n; }
X u32 c16rtomb(char *d, wch c, u32 *st) { static u32 own; if (!st) st = &own; if (c >> 10 == 0x36) { *st = c; return 0; } if (c >> 10 == 0x37) { u32 v = 0x10000 + ((*st & 0x3ff) << 10) + (c & 0x3ff); *st = 0; return c32rtomb(d, v, NULL); } return c32rtomb(d, c, NULL); }

// ---- 실수 상태 ----
X int fegetround(void) { wch c; __asm__ volatile("fnstcw %0" : "=m"(c)); return sizeof(uptr) == 8 ? _controlfp(0, 0) & 0x300 : c >> 2 & 0x300; }
X int fesetround(int r) { if (r & ~0x300) return 1; _controlfp(r, 0x300); return 0; }
X int fegetenv(u32 *e) { e[0] = _controlfp(0, 0); e[1] = _statusfp(); return 0; }
X int fesetenv(const u32 *e) { _controlfp(e[0], ~0u); return 0; }
X int feholdexcept(u32 *e) { fegetenv(e); _controlfp(0x8001f, 0x8001f); _clearfp(); return 0; }
X int feupdateenv(const u32 *e) { return fesetenv(e); }
X int fetestexcept(int m) { return _statusfp() & m & 31; }
X int feclearexcept(int m) { _clearfp(); return 0; }
X int feraiseexcept(int m) { return 0; }
X int fegetexceptflag(u32 *f, int m) { *f = fetestexcept(m); return 0; }
X int fesetexceptflag(const u32 *f, int m) { return 0; }
X void _statusfp2(u32 *a, u32 *b) { if (a) *a = _statusfp(); if (b) *b = 0; }
X int __control87_2(u32 v, u32 m, u32 *a, u32 *b) { u32 r = _controlfp(v, m); if (a) *a = r; if (b) *b = r; return 1; }
X int _ldclass(double x) { return _dclass(x); }
X int _ldsign(double x) { return _dsign(x); }
X int _dtest(const double *x) { return _dclass(*x); }
X int _ldtest(const double *x) { return _dclass(*x); }
X int _fdtest(const float *x) { return _fdclass(*x); }
/** 작으면 1, 같으면 2, 크면 4 */
X int _dpcomp(double a, double b) { return _isnan(a) || _isnan(b) ? 0 : a < b ? 1 : a == b ? 2 : 4; }
X int _ldpcomp(double a, double b) { return _dpcomp(a, b); }
X int _fdpcomp(float a, float b) { return _dpcomp(a, b); }
X u32 _get_output_format(void) { return 0; }
X u32 _set_output_format(u32 f) { return 0; } // 1이면 지수를 두 자리로 쓴다. 아직 따르지 않는다

// ---- 프로그램과 스레드 ----
X int *__threadid(void) { return (int *)(uptr)(fs_get(PICK(0x18, 0x30)) + TID); }
X iptr __threadhandle(void) { return -2; }
X void *_getptd(void) { return ptd(); }
X int _initptd(void *p, void *l) { return 0; }
X u32 __get_flsindex(void) { return slot; }
X u32 __get_tlsindex(void) { return slot; }
X int __set_flsgetvalue(void) { return 1; }
X void _freefls(void *p) {}
X int __get_app_type(void) { return _app_type; }
X int _query_app_type(void) { return _app_type; }
X void *_query_new_handler(void) { return new_handler; }
X int _loaddll(const char *n) { return (int)LoadLibraryA(n); }
X int _unloaddll(int h) { return FreeLibrary((void *)h) ? 0 : GetLastError(); }
X void *_getdllprocaddr(int h, const char *n, int ord) { return GetProcAddress((void *)h, n ? n : (char *)(ord & 0xffff)); }
X int _get_wpgmptr(wch **o) { *o = _wpgmptr; return 0; }
X wch **__p__wpgmptr(void) { return &_wpgmptr; }
X int *__p__mbcasemap(void) { return _mbcasemap; }
static u32 amblk = 16, no_info;
X u32 *__p__amblksiz(void) { return &amblk; }
X u32 *__p__fileinfo(void) { return &no_info; }
X int _get_environ(char ***o) { *o = _environ; return 0; }
X int _get_wenviron(wch ***o) { *o = _wenviron; return 0; }
X wch **__dcrt_initial_narrow_environment;
X void *_get_terminate(void) { return term; }
X void *_get_unexpected(void) { return NULL; }
void *set_unexpected(void *f) { return NULL; }
void unexpected(void) { terminate(); }
X void *_set_security_error_handler(void *f) { return NULL; }
X void __security_error_handler(int c, void *d) { ExitProcess(0xc0000409); }
X void __buffer_overrun(void) { ExitProcess(0xc0000409); }
X void *__set_buffer_overrun_handler(void *f) { return NULL; }
X void *_get_thread_local_invalid_parameter_handler(void) { return NULL; }
X void *_CRT_RTC_INIT(void *a, void **b, int c, int d, int e) { return NULL; }
X void *_CRT_RTC_INITW(void *a, void **b, int c, int d, int e) { return NULL; }
X void _vacopy(va_list *d, va_list s) { *d = s; }
X int _is_exception_typeof(const TypeInfo *t, void *p) { return 0; }
#ifndef _WIN64
/** 시험판(디버그)이 스택이 어긋났는지 보는 자리: ZF가 꺼져 있으면 어긋난 것 */
__asm__(".globl __chkesp\n__chkesp:\n jne 1f\n ret\n1: int3\n ret\n"
  ".globl __inp\n__inp:\n mov $0xff,%eax\n ret\n .globl __outp\n__outp:\n mov 8(%esp),%eax\n ret\n"
  // 펜티엄의 나눗셈 결함을 비켜 가려고 컴파일러가 넣던 함수들. 이 CPU에는 결함이 없으니 그대로 나눈다.
  ".globl __adj_fdiv_m32\n__adj_fdiv_m32:\n fdivs 4(%esp)\n ret $4\n .globl __adj_fdiv_m64\n__adj_fdiv_m64:\n fdivl 4(%esp)\n ret $8\n"
  ".globl __adj_fdiv_m16i\n__adj_fdiv_m16i:\n fidivs 4(%esp)\n ret $4\n .globl __adj_fdiv_m32i\n__adj_fdiv_m32i:\n fidivl 4(%esp)\n ret $4\n"
  ".globl __adj_fdivr_m32\n__adj_fdivr_m32:\n fdivrs 4(%esp)\n ret $4\n .globl __adj_fdivr_m64\n__adj_fdivr_m64:\n fdivrl 4(%esp)\n ret $8\n"
  ".globl __adj_fdivr_m16i\n__adj_fdivr_m16i:\n fidivrs 4(%esp)\n ret $4\n .globl __adj_fdivr_m32i\n__adj_fdivr_m32i:\n fidivrl 4(%esp)\n ret $4\n"
  ".globl __adj_fpatan\n__adj_fpatan:\n fpatan\n ret\n .globl __adj_fprem\n__adj_fprem:\n fprem\n ret\n .globl __adj_fprem1\n__adj_fprem1:\n fprem1\n ret\n .globl __adj_fptan\n__adj_fptan:\n fptan\n ret\n"
  ".globl __safe_fdiv\n__safe_fdiv:\n fdivrp\n ret\n .globl __safe_fdivr\n__safe_fdivr:\n fdivp\n ret\n .globl __safe_fprem\n__safe_fprem:\n fprem\n ret\n .globl __safe_fprem1\n__safe_fprem1:\n fprem1\n ret\n"
  ".section .drectve\n .ascii \" -export:_chkesp -export:_inp -export:_inpw=_inp -export:_inpd=_inp -export:_outp -export:_outpw=_outp -export:_outpd=_outp"
  " -export:_adj_fdiv_m32 -export:_adj_fdiv_m64 -export:_adj_fdiv_m16i -export:_adj_fdiv_m32i -export:_adj_fdivr_m32 -export:_adj_fdivr_m64 -export:_adj_fdivr_m16i -export:_adj_fdivr_m32i"
  " -export:_adj_fpatan -export:_adj_fprem -export:_adj_fprem1 -export:_adj_fptan -export:_safe_fdiv -export:_safe_fdivr -export:_safe_fprem -export:_safe_fprem1\"\n .text\n");
#endif

// ---- C++ 이름 풀기. type_info::name()이 쓴다 ----

typedef struct { const char *s; char *o, *end; char keep[10][64]; int n; } Dem;
static void d_put(Dem *d, const char *s) { while (*s && d->o < d->end) *d->o++ = *s++; *d->o = 0; }
static void d_type(Dem *d);
static int d_num(Dem *d) { // 작은 수는 한 글자(0이 1), 큰 수는 A~P로 적은 십육진수
  int neg = 0, v = 0; if (*d->s == '?') neg = 1, d->s++;
  if (*d->s >= '0' && *d->s <= '9') v = *d->s++ - '0' + 1; else { while (*d->s >= 'A' && *d->s <= 'P') v = v * 16 + *d->s++ - 'A'; if (*d->s == '@') d->s++; }
  return neg ? -v : v;
}
/** 이름 한 조각. 틀(template)이면 안쪽 인자까지 */
static void d_piece(Dem *d, char *b, u32 cap) {
  *b = 0;
  if (*d->s >= '0' && *d->s <= '9') { int i = *d->s++ - '0'; if (i < d->n) strcpy(b, d->keep[i]); return; }
  if (d->s[0] == '?' && d->s[1] == '$') {
    Dem *in = malloc(sizeof *in); char *t = malloc(1000); // 틀 안에서는 되부르는 번호를 새로 센다
    in->s = d->s + 2; in->n = 0; in->o = t; in->end = t + 990; *t = 0;
    char head[64]; d_piece(in, head, 64); d_put(in, head); d_put(in, "<");
    for (int first = 1; *in->s && *in->s != '@'; first = 0) {
      if (!first) d_put(in, ",");
      if (in->s[0] == '$' && in->s[1] == '0') { char k[16]; in->s += 2; sprintf(k, "%d", d_num(in)); d_put(in, k); } else d_type(in);
    }
    if (*in->s) in->s++;
    d_put(in, in->o[-1] == '>' ? " >" : ">"); d->s = in->s; _snprintf(b, cap, "%s", t); b[cap - 1] = 0; free(t); free(in);
  } else if (d->s[0] == '?' && d->s[1] == 'A') { while (*d->s && *d->s != '@') d->s++; if (*d->s) d->s++; strcpy(b, "`anonymous namespace'"); return; }
  else { u32 n = 0; while (*d->s && *d->s != '@') { if (n + 1 < cap) b[n++] = *d->s; d->s++; } b[n] = 0; if (*d->s) d->s++; }
  if (d->n < 10) { _snprintf(d->keep[d->n], 64, "%s", b); d->keep[d->n++][63] = 0; }
}
static void d_name(Dem *d) { // 안쪽부터 적혀 있으므로 거꾸로 잇는다
  char (*p)[300] = malloc(12 * 300); int n = 0;
  while (*d->s && *d->s != '@' && n < 12) d_piece(d, p[n++], 300);
  if (*d->s) d->s++;
  while (n--) { d_put(d, p[n]); if (n) d_put(d, "::"); }
  free(p);
}
static void d_type(Dem *d) {
  static const char *const basic[] = {['C'] = "signed char", ['D'] = "char", ['E'] = "unsigned char", ['F'] = "short", ['G'] = "unsigned short", ['H'] = "int", ['I'] = "unsigned int", ['J'] = "long", ['K'] = "unsigned long", ['M'] = "float", ['N'] = "double", ['O'] = "long double", ['X'] = "void", ['Z'] = "..."};
  static const char *const under[] = {['J'] = "__int64", ['K'] = "unsigned __int64", ['N'] = "bool", ['W'] = "wchar_t", ['S'] = "char16_t", ['U'] = "char32_t"};
  char c = *d->s; if (!c) return; d->s++;
  if (c == '?') { char m = *d->s++; d_type(d); if (m == 'B') d_put(d, " const"); return; }
  if (c == '_') { c = *d->s++; if (c < sizeof under / 4 && c > 0 && under[c]) d_put(d, under[c]); return; }
  if (c == 'V' || c == 'U' || c == 'T') { d_put(d, c == 'V' ? "class " : c == 'U' ? "struct " : "union "); d_name(d); return; }
  if (c == 'W') { d->s++; d_put(d, "enum "); d_name(d); return; }
  if (c == 'P' || c == 'A' || c == 'Q') { char m = *d->s++; if (m >= 'A' && m <= 'D') { d_type(d); if (m & 1 ^ 1) d_put(d, " const"); } d_put(d, c == 'A' ? " &" : " *"); if (c == 'Q') d_put(d, " const"); return; }
  if (c > 0 && c < sizeof basic / 4 && basic[c]) d_put(d, basic[c]);
}
static char *undecorate(const char *s) { Dem *d = malloc(sizeof *d); char *b = malloc(2000); d->s = s; d->n = 0; d->o = b; d->end = b + 1990; *b = 0; d_type(d); free(d); return b; }
const char *THIS ti_name(TypeInfo *t) { if (!t->name) t->name = undecorate(t->raw + 1); return t->name; }
const char *THIS ti_name2(TypeInfo *t, void *list) { return ti_name(t); }
int THIS ti_before(TypeInfo *a, TypeInfo *b) { return strcmp(a->raw + 1, b->raw + 1) < 0; }
X const char *__std_type_info_name(struct { char *name; char raw[1]; } *t, void *list) { if (!t->name) t->name = undecorate(t->raw + 1); return t->name; }
/** 이름을 풀어 준다. 종류만 적힌 것(.?AV…)은 풀고, 함수 이름은 그대로 돌려준다 */
X char *__unDName(char *b, const char *s, int n, void *(*get)(u32), void (*put)(void *), u16 fl) { char *t = s[0] == '.' ? undecorate(s + 1) : _strdup(s); if (b) { strncpy(b, t, n); if (n) b[n - 1] = 0; } else if ((b = get(strlen(t) + 1))) strcpy(b, t); free(t); return b; }
X char *__unDNameEx(char *b, const char *s, int n, void *(*get)(u32), void (*put)(void *), void *p, u32 fl) { return __unDName(b, s, n, get, put, fl); }

// 나머지 표준 예외들: 모양은 exception과 같고 이름표만 다르다
Exc *THIS exc_from(Exc *e, char *s) { return exc_ctor1(e, &s); }

// 스레드를 건너 예외를 나르는 것(std::exception_ptr). 던진 물건을 힙에 베껴 두고 몇 군데서 쓰는지 센다.
typedef struct { int ref; Rec r; char obj[1]; } Held;
typedef struct { Held *h, *spare; } Eptr;
X void __ExceptionPtrCreate(Eptr *e) { e->h = e->spare = NULL; }
X void __ExceptionPtrCopy(Eptr *e, const Eptr *o) { *e = *o; if (e->h) e->h->ref++; }
X void __ExceptionPtrDestroy(Eptr *e) { if (e->h && !--e->h->ref) { destroy(&e->h->r); free(e->h); } e->h = NULL; }
X void __ExceptionPtrAssign(Eptr *e, const Eptr *o) { if (o->h) o->h->ref++; __ExceptionPtrDestroy(e); *e = *o; }
X void __ExceptionPtrSwap(Eptr *a, Eptr *b) { Eptr t = *a; *a = *b; *b = t; }
X u8 __ExceptionPtrToBool(const Eptr *e) { return e->h != NULL; }
X u8 __ExceptionPtrCompare(const Eptr *a, const Eptr *b) { return a->h == b->h; }
static void hold(Eptr *e, const void *obj, Throw *t) {
  uptr base = image(t); CatchType *c = REF(CatchType, base, REF(CatchTypes, base, t->types)->t[0]);
  Held *h = calloc(1, sizeof *h + c->size); h->ref = 1;
  h->r.code = CXX; h->r.flags = 1; h->r.n = PICK(3, 4); h->r.info[0] = 0x19930520; h->r.info[1] = (uptr)h->obj; h->r.info[2] = (uptr)t; if (base) h->r.info[3] = base;
  if (c->copy && !(c->props & 1)) this_call(REF(void, base, c->copy), h->obj, (void *)obj, c->props & 4); else memmove(h->obj, obj, c->size);
  e->h = h;
}
X void __ExceptionPtrCurrentException(Eptr *e) { Rec *r = ptd()->exc; e->h = NULL; if (r && r->code == CXX && r->info[2]) hold(e, (void *)r->info[1], (Throw *)r->info[2]); }
X void __ExceptionPtrCopyException(Eptr *e, const void *obj, const void *t) { e->h = NULL; hold(e, obj, (Throw *)t); }
X void __ExceptionPtrRethrow(const Eptr *e) { if (!e->h) terminate(); RaiseException(CXX, 1, e->h->r.n, e->h->r.info); }
