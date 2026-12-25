// C++ 라이브러리(msvcp)가 C 라이브러리에 따로 묻는 것들: 날짜 이름, 언어, 여러 바이트 글자. 언어는 언제나 "C" 하나다.

X void _lock_locales(void) {}
X void _unlock_locales(void) {}
X u32 ___lc_collate_cp_func(void) { return 0; }
static wch *no_names[6];
X wch **___lc_locale_name_func(void) { return no_names; }

/** ":Sun:Sunday:Mon:Monday…"처럼 짧은 이름과 긴 이름을 번갈아 잇는다. 받은 쪽이 free한다 */
static char *names(const char *brief, const char *const *full, int n) {
  char *b = malloc(256), *o = b;
  for (int i = 0; i < n; i++) o += sprintf(o, ":%.3s:%s", brief + 3 * i, full[i]);
  return b;
}
static wch *names_w(char *a) { u32 n = strlen(a) + 1; wch *b = malloc(2 * n); for (u32 i = 0; i < n; i++) b[i] = a[i]; free(a); return b; }
X char *_Getdays(void) { return names(DAYS, DAYL, 7); }
X char *_Getmonths(void) { return names(MONS, MONL, 12); }
X wch *_W_Getdays(void) { return names_w(_Getdays()); }
X wch *_W_Getmonths(void) { return names_w(_Getmonths()); }
X void *_Gettnames(void) { return calloc(1, 512); } // 속을 보지 않고 _Strftime에 도로 넘기기만 한다
X void *_W_Gettnames(void) { return calloc(1, 512); }
X u32 _Strftime(char *o, u32 n, const char *f, const Tm *t, void *names) { return strftime(o, n, f, t); }
X u32 _Wcsftime(wch *o, u32 n, const wch *f, const Tm *t, void *names) { return wcsftime(o, n, f, t); }

X int _ismbcspace(u32 c) { return c < 256 && isspace(c); }
X int _mbscoll(const char *a, const char *b) { return strcmp(a, b); }
X int _mbsicoll(const char *a, const char *b) { return _stricmp(a, b); }
X char *_mbsrev(char *s) { return _strrev(s); }
X int _mbslwr_s(char *s, u32 n) { return _strlwr_s(s, n); }
X int _mbsupr_s(char *s, u32 n) { return _strupr_s(s, n); }
X u32 __strncnt(const char *s, u32 n) { u32 i = 0; while (i < n && s[i]) i++; return i; }
X int wmemcpy_s(wch *to, u32 cap, const wch *from, u32 n) { if (!n) return 0; if (!to) return 22; if (!from || n > cap) { memset(to, 0, 2 * cap); return from ? 34 : 22; } memcpy(to, from, 2 * n); return 0; }
X void *_set_new_handler(void *f) { return NULL; } // 메모리가 모자라는 일은 가짜 PC에서 일어나지 않는다
X int clearerr_s(FILE *f) { if (!f) return 22; clearerr(f); return 0; }
X int __stdio_common_vswscanf(u64 op, const wch *s, u32 n, const wch *m, void *l, va_list a) { In i = {.w = s}; return scan(&i, m, 1, a, op & 1); }
X int _get_stream_buffer_pointers(FILE *f, char ***base, char ***ptr, int **cnt) { if (base) *base = &f->base; if (ptr) *ptr = &f->ptr; if (cnt) *cnt = &f->cnt; return 0; }
X int __CppXcptFilter(u32 code, Ptrs *p) { return code == 0xe06d7363 ? _XcptFilter(code, p) : 0; }
X double _HUGE = __builtin_huge_val();
X int __fpe_flt_rounds(void) { return 1; } // 가장 가까운 쪽으로 반올림
X int *__timezone(void) { return &_timezone; }
X int *__daylight(void) { return &_daylight; }
