// 비주얼 C++ 2005 이후의 C 라이브러리(msvcr80~120)에만 있는 이름들. 대부분 예전 함수의 다른 이름이거나 안전판이다.

X void *_malloc_crt(u32 n) { return malloc(n); }
X void *_calloc_crt(u32 a, u32 b) { return calloc(a, b); }
X void *_realloc_crt(void *p, u32 n) { return realloc(p, n); }
X void *_recalloc_crt(void *p, u32 a, u32 b) { return _recalloc(p, a, b); }
X void *_encode_pointer(void *p) { return (void *)((uptr)p ^ 0x5a4d1996); } // 진짜도 프로그램마다 정한 수를 섞을 뿐이다
X void *_decode_pointer(void *p) { return (void *)((uptr)p ^ 0x5a4d1996); }
X void *_encoded_null(void) { return _encode_pointer(NULL); }
X void _crt_debugger_hook(int k) { }
X void __crtUnhandledException(void *p) { }
X void *__crtSetUnhandledExceptionFilter(void *f) { return SetUnhandledExceptionFilter(f); }
X void __crtTerminateProcess(u32 code) { ExitProcess(code); }
X int __crtGetShowWindowMode(void) { return 10; }
X int __crtIsPackagedApp(void) { return 0; }
X void __crtSetThreadStackGuarantee(void) { }
X void __report_gsfailure(void) { ExitProcess(0xc0000409); }
X void __clean_type_info_names_internal(void *p) { }
X void _invalid_parameter(const wch *a, const wch *b, const wch *c, u32 l, u32 r) { ExitProcess(0xc000000d); }
X void *_get_invalid_parameter_handler(void) { return NULL; }
X void *_set_purecall_handler(void *f) { return NULL; }
X void *_get_purecall_handler(void) { return NULL; }
X u32 _get_heap_handle(void) { return GetProcessHeap(); }
X int _set_SSE2_enable(int k) { return 1; }
X int _getmaxstdio(void) { return 512; }
X int _setmaxstdio(int n) { return n; }
X int _resetstkoflw(void) { return 1; }
X u32 _get_doserrno(u32 *o) { *o = GetLastError(); return 0; }
X int _get_winmajor(u32 *o) { *o = _winmajor; return 0; }
X int _get_winminor(u32 *o) { *o = _winminor; return 0; }
X int _get_osver(u32 *o) { *o = _osver; return 0; }
X u32 _set_controlfp(u32 v, u32 m) { return _controlfp(v, m); }
X u64 _rotl64(u64 v, int n) { n &= 63; return n ? v << n | v >> 64 - n : v; }
X u64 _rotr64(u64 v, int n) { n &= 63; return n ? v >> n | v << 64 - n : v; }
X u64 _byteswap_uint64(u64 v) { return (u64)_byteswap_ulong((u32)v) << 32 | _byteswap_ulong(v >> 32); }
X i64 atoll(const char *s) { return _atoi64(s); }
X i64 _wtoll(const wch *s) { return _wtoi64(s); }
X i64 llabs(i64 v) { return v < 0 ? -v : v; }
X i64 imaxabs(i64 v) { return v < 0 ? -v : v; }
X i64 wcstoll(const wch *s, wch **e, int b) { return _wcstoi64(s, e, b); }
X u64 wcstoull(const wch *s, wch **e, int b) { return _wcstoui64(s, e, b); }
X double strtold(const char *s, char **e) { return strtod(s, e); }
X double wcstold(const wch *s, wch **e) { return wcstod(s, e); }
X float wcstof(const wch *s, wch **e) { return (float)wcstod(s, e); }
X u32 _aligned_msize(void *p, u32 a, u32 off) { return _msize(((void **)p)[-1]) - ((u8 *)p - ((u8 **)p)[-1]); }
X int _get_printf_count_output(void) { return 0; }
X int _set_printf_count_output(int k) { return 0; }

#define CASE_S(T, name, f, len) X int name(T *s, u32 n) { if (!s || !n) return 22; u32 i = 0; while (i < n && s[i]) i++; if (i == n) { *s = 0; return 22; } f(s); return 0; }
CASE_S(char, _strlwr_s, _strlwr, strlen) CASE_S(char, _strupr_s, _strupr, strlen) CASE_S(wch, _wcslwr_s, _wcslwr, wcslen) CASE_S(wch, _wcsupr_s, _wcsupr, wcslen)
X int _wgetenv_s(uptr *n, wch *b, u32 cap, const wch *k) { wch *v = _wgetenv(k); *n = v ? wcslen(v) + 1 : 0; if (b && cap) *b = 0; if (v && *n > cap) return b ? 34 : 0; if (v && b) wcscpy(b, v); return 0; }
X int _wdupenv_s(wch **b, uptr *n, const wch *k) { wch *v = _wgetenv(k); *b = v ? _wcsdup(v) : NULL; if (n) *n = v ? wcslen(v) + 1 : 0; return 0; }
/** 경로를 네 조각으로. 조각마다 자리의 크기를 받는다 */
#define SPLIT_S(T, name, split, make, make_s, len, cpy) \
  X int name(const T *p, T *d, u32 nd, T *r, u32 nr, T *f, u32 nf, T *e, u32 ne) { \
    T a[300], b[300], c[300], g[300]; if (!p || len(p) > 299) return 22; split(p, a, b, c, g); \
    if ((d && len(a) >= nd) || (r && len(b) >= nr) || (f && len(c) >= nf) || (e && len(g) >= ne)) { if (d && nd) *d = 0; if (r && nr) *r = 0; if (f && nf) *f = 0; if (e && ne) *e = 0; return 34; } \
    if (d) cpy(d, a); if (r) cpy(r, b); if (f) cpy(f, c); if (e) cpy(e, g); return 0; } \
  X int make_s(T *o, u32 n, const T *d, const T *r, const T *f, const T *e) { T t[1200]; make(t, d, r, f, e); if (len(t) >= n) { if (n) *o = 0; return 34; } cpy(o, t); return 0; }
SPLIT_S(char, _splitpath_s, _splitpath, _makepath, _makepath_s, strlen, strcpy)
SPLIT_S(wch, _wsplitpath_s, _wsplitpath, _wmakepath, _wmakepath_s, wcslen, wcscpy)
X int _wputenv_s(const wch *k, const wch *v) { wch *t = malloc(2 * (wcslen(k) + wcslen(v) + 2)); wcscpy(t, k); wcscat(t, L"="); wcscat(t, v); int r = _wputenv(t); free(t); return r ? 22 : 0; }

X int _dclass(double x) { u64 b = *(u64 *)&x; int e = b >> 52 & 0x7ff; return e == 0x7ff ? b << 12 ? 2 : 1 : e ? -1 : b << 1 ? -2 : 0; }
X int _fdclass(float x) { u32 b = *(u32 *)&x, e = b >> 23 & 255; return e == 255 ? b << 9 ? 2 : 1 : e ? -1 : b << 1 ? -2 : 0; }
X int _dsign(double x) { return (*(u64 *)&x >> 63) << 15; }
X int _fdsign(float x) { return (*(u32 *)&x >> 31) << 15; }
