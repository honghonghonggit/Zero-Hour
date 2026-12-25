// 가짜 PC 안에서 도는 C 라이브러리. x86 DLL로 컴파일해 진짜 msvcrt.dll 자리에 넣는다.
// 표준 헤더를 쓰지 않고 kernel32만 부른다. qsort나 atexit처럼 프로그램을 되부르는 일이 특별한 처리 없이 된다.
#define NO_MEM
#include "win.h"

int K WriteFile(void *, const void *, u32, u32 *, void *);
int K ReadFile(void *, void *, u32, u32 *, void *);
void *K CreateFileA(const char *, u32, u32, void *, u32, u32, void *);
void *K CreateFileW(const wch *, u32, u32, void *, u32, u32, void *);
int K CloseHandle(void *);
u32 K SetFilePointer(void *, int, int *, u32);
int K SetEndOfFile(void *);
u32 K GetFileType(void *);
u32 K GetFileSize(void *, u32 *);
int K DuplicateHandle(void *, void *, void *, void **, u32, int, u32);
int K SetStdHandle(int, void *);
int K CreatePipe(void **, void **, void *, u32);
int K PeekNamedPipe(void *, void *, u32, u32 *, u32 *, u32 *);
int K GetFileInformationByHandle(void *, void *);
int K SetFileTime(void *, const u64 *, const u64 *, const u64 *);
int K DeleteFileA(const char *);
int K DeleteFileW(const wch *);
int K MoveFileA(const char *, const char *);
int K MoveFileW(const wch *, const wch *);
int K CreateDirectoryA(const char *, void *);
int K CreateDirectoryW(const wch *, void *);
int K RemoveDirectoryA(const char *);
int K RemoveDirectoryW(const wch *);
int K SetCurrentDirectoryA(const char *);
int K SetCurrentDirectoryW(const wch *);
u32 K GetCurrentDirectoryA(u32, char *);
u32 K GetCurrentDirectoryW(u32, wch *);
u32 K GetFullPathNameA(const char *, u32, char *, char **);
u32 K GetFullPathNameW(const wch *, u32, wch *, wch **);
u32 K GetTempPathA(u32, char *);
u32 K GetFileAttributesA(const char *);
u32 K GetFileAttributesW(const wch *);
int K SetFileAttributesA(const char *, u32);
int K SetFileAttributesW(const wch *, u32);
int K GetFileAttributesExA(const char *, u32, void *);
void *K FindFirstFileA(const char *, void *);
int K FindNextFileA(void *, void *);
void *K FindFirstFileW(const wch *, void *);
int K FindNextFileW(void *, void *);
int K FindClose(void *);
void K ExitProcess(u32) __attribute__((noreturn));
void K ExitThread(u32) __attribute__((noreturn));
void *K CreateThread(void *, u32, void *, void *, u32, u32 *);
u32 K GetCurrentProcessId(void);
void *K HeapAlloc(void *, u32, u32);
void *K HeapReAlloc(void *, u32, void *, u32);
int K HeapFree(void *, u32, void *);
u32 K HeapSize(void *, u32, void *);
void *K GetStdHandle(int);
char *K GetCommandLineA(void);
wch *K GetCommandLineW(void);
char *K GetEnvironmentStringsA(void);
wch *K GetEnvironmentStringsW(void);
int K SetEnvironmentVariableA(const char *, const char *);
int K SetEnvironmentVariableW(const wch *, const wch *);
void K GetSystemTimeAsFileTime(u64 *);
u32 K GetTickCount(void);
u32 K GetLastError(void);
void K SetLastError(u32);
void K Sleep(u32);
u32 K TlsAlloc(void);
void *K TlsGetValue(u32);
int K TlsSetValue(u32, void *);
int K Beep(u32, u32);
void *K SetUnhandledExceptionFilter(void *);
u32 K GetProcessHeap(void);
int K CreateProcessA(const char *, char *, void *, void *, int, u32, void *, const char *, void *, void *);
int K CreateProcessW(const wch *, wch *, void *, void *, int, u32, void *, const wch *, void *, void *);
void K InitializeCriticalSection(void *);
void K EnterCriticalSection(void *);
void K LeaveCriticalSection(void *);
void K DeleteCriticalSection(void *);
void *K LoadLibraryA(const char *);
void *K GetProcAddress(void *, const char *);

// ---- 스레드마다 따로 가지는 것 ----

typedef struct Ptd { int err, dos; u32 seed; char *tok; wch *wtok; int tm[9]; char asc[32]; Rec *exc; char msg[128]; void (*sig[32])(int); char cvt[400]; } Ptd;
static u32 slot;
static u32 start_tick;
static Ptd *ptd(void) {
  u32 e = GetLastError(); // TlsGetValue가 지우므로 되돌린다
  Ptd *p = TlsGetValue(slot);
  if (!p) { p = HeapAlloc(NULL, 8, sizeof *p); p->seed = 1; TlsSetValue(slot, p); }
  SetLastError(e);
  return p;
}
X int *_errno(void) { return &ptd()->err; }
X int *__doserrno(void) { return &ptd()->dos; }
X int _set_errno(int v) { *_errno() = v; return 0; }
X int _get_errno(int *v) { *v = *_errno(); return 0; }
X int _set_doserrno(int v) { *__doserrno() = v; return 0; }

// ---- 메모리와 글자 ----

X void *memcpy(void *d, const void *s, u32 n) {
  void *r = d;
  __asm__ volatile("mov %%ecx,%%eax\n shr $2,%%ecx\n rep movsl\n mov %%eax,%%ecx\n and $3,%%ecx\n rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "eax", "memory");
  return r;
}
X void *memmove(void *d, const void *s, u32 n) {
  if ((u32)d - (u32)s >= n) return memcpy(d, s, n);
  for (u8 *a = d; n--;) a[n] = ((const u8 *)s)[n];
  return d;
}
X void *memset(void *d, int v, u32 n) {
  void *r = d;
  __asm__ volatile("rep stosb" : "+D"(d), "+c"(n) : "a"(v) : "memory");
  return r;
}
X int memcmp(const void *a, const void *b, u32 n) {
  const u8 *p = a, *q = b;
  for (; n--; p++, q++)
    if (*p != *q) return *p < *q ? -1 : 1;
  return 0;
}
X void *memchr(const void *a, int c, u32 n) {
  for (const u8 *p = a; n--; p++)
    if (*p == (u8)c) return (void *)p;
  return NULL;
}
#define STR(T, U, len, cpy, ncpy, cat, cmp, ncmp, icmp, nicmp, chr, rchr, str)                         \
  X u32 len(const T *s) { u32 n = 0; while (s[n]) n++; return n; }                                      \
  X T *cpy(T *d, const T *s) { T *r = d; while ((*d++ = *s++)); return r; }                             \
  X T *ncpy(T *d, const T *s, u32 n) { T *r = d; while (n && (*d = *s)) d++, s++, n--; while (n--) *d++ = 0; return r; } \
  X T *cat(T *d, const T *s) { cpy(d + len(d), s); return d; }                                          \
  X int ncmp(const T *a, const T *b, u32 n) {                                                           \
    for (; n; a++, b++, n--) { if (*a != *b) return (U)*a < (U)*b ? -1 : 1; if (!*a) break; } return 0; } \
  X int cmp(const T *a, const T *b) { return ncmp(a, b, ~0u); }                                         \
  X int nicmp(const T *a, const T *b, u32 n) {                                                          \
    for (; n; a++, b++, n--) { int x = low((U)*a), y = low((U)*b); if (x != y) return x < y ? -1 : 1; if (!x) break; } return 0; } \
  X int icmp(const T *a, const T *b) { return nicmp(a, b, ~0u); }                                       \
  X T *chr(const T *s, int c) { for (;; s++) { if (*s == (T)c) return (T *)s; if (!*s) return NULL; } } \
  X T *rchr(const T *s, int c) { const T *r = NULL; for (;; s++) { if (*s == (T)c) r = s; if (!*s) return (T *)r; } } \
  X T *str(const T *a, const T *b) { u32 n = len(b); for (;; a++) { if (!ncmp(a, b, n)) return (T *)a; if (!*a) return NULL; } }
X void *malloc(u32);
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
STR(char, u8, strlen, strcpy, strncpy, strcat, strcmp, strncmp, _stricmp, _strnicmp, strchr, strrchr, strstr)
STR(wch, wch, wcslen, wcscpy, wcsncpy, wcscat, wcscmp, wcsncmp, _wcsicmp, _wcsnicmp, wcschr, wcsrchr, wcsstr)

// 글자 종류 표. 프로그램에 박힌 isalpha 따위가 이 표를 직접 읽는다.
#define UP 1
#define LO 2
#define DG 4
#define SP 8
#define PU 16
#define CT 32
#define BL 64
#define HX 128
X u16 _ctype[257];
X u16 *_pctype = _ctype + 1, *_pwctype = _ctype + 1;
X u16 **__p__pctype(void) { return &_pctype; }
X u16 *__pctype_func(void) { return _pctype; }
X u16 **__p__pwctype(void) { return &_pwctype; }
X u16 *__pwctype_func(void) { return _pwctype; }
static void ctype_init(void) {
  for (int c = 0; c < 128; c++) {
    u16 t = c >= 'A' && c <= 'Z' ? UP | 256 : c >= 'a' && c <= 'z' ? LO | 256 : c >= '0' && c <= '9' ? DG : c == ' ' ? SP | BL : c >= 9 && c <= 13 ? SP | CT : c < 32 || c == 127 ? CT : PU;
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) t |= HX;
    if (c == 9) t |= BL;
    _ctype[c + 1] = t;
  }
}
#define IS(c, m) ((u32)((c) + 1) < 257 ? _ctype[(c) + 1] & (m) : 0)
X int _isctype(int c, int m) { return IS(c, m); }
#define CT1(n, w, m) X int n(int c) { return IS(c, m); } X int w(int c) { return IS((u16)c, m); }
CT1(isdigit, iswdigit, DG) CT1(isupper, iswupper, UP) CT1(islower, iswlower, LO) CT1(isalpha, iswalpha, 259) CT1(isalnum, iswalnum, 263)
CT1(isspace, iswspace, SP) CT1(isxdigit, iswxdigit, HX) CT1(ispunct, iswpunct, PU) CT1(iscntrl, iswcntrl, CT) CT1(isgraph, iswgraph, 263 | PU)
X int isprint(int c) { return IS(c, 263 | PU | BL) && c != 9; }
X int iswprint(int c) { return IS((u16)c, 263 | PU | BL) && c != 9; }
X int isblank(int c) { return c == ' ' || c == 9; }
X int iswblank(int c) { return c == ' ' || c == 9; }
X int iswascii(int c) { return (u16)c < 128; }
X int iswctype(u16 c, u16 m) { return c == 0xffff ? 0 : IS(c, m); }
X int is_wctype(u16 c, u16 m) { return iswctype(c, m); }
X u16 wctype(const char *n) {
  static const struct { char n[8]; u16 m; } t[] = {{"alnum", 263}, {"alpha", 259}, {"cntrl", CT}, {"digit", DG}, {"graph", 263 | PU}, {"lower", LO}, {"print", 263 | PU | BL}, {"punct", PU}, {"space", SP}, {"upper", UP}, {"xdigit", HX}};
  for (u32 i = 0; i < countof(t); i++) if (!strcmp(t[i].n, n)) return t[i].m;
  return 0;
}
X int __isascii(int c) { return (u32)c < 128; }
X int __toascii(int c) { return c & 127; }
X int __iscsym(int c) { return IS(c, 263) || c == '_'; }
X int __iscsymf(int c) { return IS(c, 259) || c == '_'; }
X int toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
X int tolower(int c) { return low(c); }
X int _toupper(int c) { return c - 32; }
X int _tolower(int c) { return c + 32; }
X u16 towupper(u16 c) { return c >= 'a' && c <= 'z' || c >= 0xe0 && c < 0xff && c != 0xf7 || c >= 0x3b1 && c <= 0x3c9 && c != 0x3c2 || c >= 0x430 && c <= 0x44f ? c - 32 : c; }
X u16 towlower(u16 c) { return c >= 'A' && c <= 'Z' || c >= 0xc0 && c < 0xdf && c != 0xd7 || c >= 0x391 && c <= 0x3a9 || c >= 0x410 && c <= 0x42f ? c + 32 : c; }

static int word_order; // setlocale로 영어를 고르면 사전 순서로 비교한다
int K CompareStringA(u32, u32, const char *, int, const char *, int);
int K CompareStringW(u32, u32, const wch *, int, const wch *, int);
#define STR2(T, U, len, cpy, ncat, dup, lwr, upr, lowf, upf, spn, cspn, pbrk, tok, tokf, rev, set, nset, nlen, chr, strcoll, stricoll, strnicoll, cmp, icmp, nicmp, sxfrm, S_cpy, S_cat, S_ncpy, S_ncat, tok_s, sep)     \
  X T *ncat(T *d, const T *s, u32 n) { T *e = d + len(d); while (n-- && *s) *e++ = *s++; *e = 0; return d; } \
  X T *dup(const T *s) { if (!s) return NULL; T *p = malloc((len(s) + 1) * sizeof(T)); return p ? cpy(p, s) : p; } \
  X T *lwr(T *s) { for (T *p = s; *p; p++) *p = lowf(*p); return s; }                                     \
  X T *upr(T *s) { for (T *p = s; *p; p++) *p = upf(*p); return s; }                                      \
  X u32 spn(const T *s, const T *k) { u32 n = 0; while (s[n] && chr(k, s[n])) n++; return n; }            \
  X u32 cspn(const T *s, const T *k) { u32 n = 0; while (s[n] && !chr(k, s[n])) n++; return n; }          \
  X T *pbrk(const T *s, const T *k) { s += cspn(s, k); return *s ? (T *)s : NULL; }                       \
  X T *tok_s(T *s, const T *k, T **at) {                                                                  \
    if (!s) s = *at;                                                                                      \
    if (!s) return NULL;                                                                                  \
    s += spn(s, k);                                                                                       \
    if (!*s) return *at = NULL;                                                                           \
    T *e = s + cspn(s, k);                                                                                \
    *at = *e ? (*e = 0, e + 1) : NULL;                                                                    \
    return s; }                                                                                           \
  X T *tok(T *s, const T *k) { return tok_s(s, k, &ptd()->tokf); }                                        \
  X T *rev(T *s) { for (T *a = s, *b = s + len(s); a < --b; a++) { T t = *a; *a = *b; *b = t; } return s; } \
  X T *set(T *s, int c) { for (T *p = s; *p; p++) *p = c; return s; }                                     \
  X T *nset(T *s, int c, u32 n) { for (T *p = s; *p && n--; p++) *p = c; return s; }                      \
  X u32 nlen(const T *s, u32 n) { u32 i = 0; while (i < n && s[i]) i++; return i; }                       \
  X int strcoll(const T *a, const T *b) { return word_order ? (sizeof(T) == 1 ? CompareStringA(0, 0, (void *)a, -1, (void *)b, -1) : CompareStringW(0, 0, (void *)a, -1, (void *)b, -1)) - 2 : cmp(a, b); }                                             \
  X int stricoll(const T *a, const T *b) { return icmp(a, b); }                                           \
  X int strnicoll(const T *a, const T *b, u32 n) { return nicmp(a, b, n); }                               \
  X u32 sxfrm(T *d, const T *s, u32 n) { u32 k = len(s); if (n > k) cpy(d, s); return k; }                \
  X int S_cpy(T *d, u32 n, const T *s) { if (!d || !n) return 22; if (!s) { *d = 0; return 22; } if (len(s) >= n) { *d = 0; return 34; } cpy(d, s); return 0; } \
  X int S_cat(T *d, u32 n, const T *s) { u32 k = nlen(d, n); if (k == n) return 22; return S_cpy(d + k, n - k, s); } \
  X int S_ncpy(T *d, u32 n, const T *s, u32 m) { u32 k = nlen(s, m); int r = 0; if (k >= n) { if (m != ~0u) { *d = 0; return 34; } k = n - 1; r = 80; } memcpy(d, s, k * sizeof(T)); d[k] = 0; return r; } \
  X int S_ncat(T *d, u32 n, const T *s, u32 m) { u32 k = nlen(d, n); if (k == n) return 22; return S_ncpy(d + k, n - k, s, m); }
STR2(char, u8, strlen, strcpy, strncat, _strdup, _strlwr, _strupr, tolower, toupper, strspn, strcspn, strpbrk, strtok, tok, _strrev, _strset, _strnset, strnlen, strchr, strcoll, _stricoll, _strnicoll, strcmp, _stricmp, _strnicmp, strxfrm, strcpy_s, strcat_s, strncpy_s, strncat_s, strtok_s, 0)
STR2(wch, wch, wcslen, wcscpy, wcsncat, _wcsdup, _wcslwr, _wcsupr, towlower, towupper, wcsspn, wcscspn, wcspbrk, wcstok_, wtok, _wcsrev, _wcsset, _wcsnset, wcsnlen, wcschr, wcscoll, _wcsicoll, _wcsnicoll, wcscmp, _wcsicmp, _wcsnicmp, wcsxfrm, wcscpy_s, wcscat_s, wcsncpy_s, wcsncat_s, wcstok_s, 0)
X wch *wcstok(wch *s, const wch *k) { return wcstok_(s, k); }
X int _strcmpi(const char *a, const char *b) { return _stricmp(a, b); }
X int _strncoll(const char *a, const char *b, u32 n) { return strncmp(a, b, n); }
X int _memicmp(const void *a, const void *b, u32 n) { const u8 *p = a, *q = b; for (; n--; p++, q++) if (low(*p) != low(*q)) return low(*p) < low(*q) ? -1 : 1; return 0; }
X void *_memccpy(void *d, const void *s, int c, u32 n) { u8 *a = d; const u8 *b = s; while (n--) if ((*a++ = *b++) == (u8)c) return a; return NULL; }
X int memcpy_s(void *d, u32 n, const void *s, u32 k) { if (k > n) { memset(d, 0, n); return 34; } memcpy(d, s, k); return 0; }
X int memmove_s(void *d, u32 n, const void *s, u32 k) { if (k > n) return 34; memmove(d, s, k); return 0; }
X wch *wmemcpy(wch *d, const wch *s, u32 n) { return memcpy(d, s, 2 * n); }
X int _swab(char *a, char *b, int n) { for (; n > 1; n -= 2, a += 2, b += 2) { char t = a[0]; b[0] = a[1]; b[1] = t; } return 0; }

// 두 바이트 글자와의 변환. "C" 지역 설정이라 한 바이트가 그대로 한 글자다.
X int mbtowc(wch *d, const char *s, u32 n) { if (!s || !n) return 0; if (d) *d = (u8)*s; return *s != 0; }
X int mblen(const char *s, u32 n) { return s && n && *s; }
X int wctomb(char *d, wch c) { if (!d) return 0; if (c > 255) { *_errno() = 42; return -1; } *d = c; return 1; }
X int wctomb_s(int *r, char *d, u32 n, wch c) { int v = wctomb(d, c); if (r) *r = v; return v < 0 ? 42 : 0; }
X u32 mbrtowc(wch *d, const char *s, u32 n, int *st) { return mbtowc(d, s, n); }
X u32 mbrlen(const char *s, u32 n, int *st) { return mblen(s, n); }
X u32 wcrtomb(char *d, wch c, int *st) { return d ? wctomb(d, c) : 1; }
X u16 btowc(int c) { return c < 0 || c > 255 ? 0xffff : c; }
X int wctob(u16 c) { return c < 256 ? c : -1; }
X int mbsinit(void *s) { return 1; }
X u32 mbstowcs(wch *d, const char *s, u32 n) { u32 i = 0; if (!d) return strlen(s); for (; i < n; i++) if (!(d[i] = (u8)s[i])) break; return i; }
X u32 wcstombs(char *d, const wch *s, u32 n) { u32 i = 0; if (!d) n = ~0u; for (; i < n; i++) { if (s[i] > 255) { *_errno() = 42; return ~0u; } if (d) d[i] = s[i]; if (!s[i]) break; } return i; }
X u32 mbsrtowcs(wch *d, const char **s, u32 n, void *st) { u32 r = mbstowcs(d, *s, n); if (d) *s = r < n ? NULL : *s + r; return r; }
X u32 wcsrtombs(char *d, const wch **s, u32 n, void *st) { u32 r = wcstombs(d, *s, n); if (d) *s = r < n ? NULL : *s + r; return r; }
X int mbstowcs_s(u32 *r, wch *d, u32 n, const char *s, u32 m) { u32 k = strnlen(s, m); if (r) *r = k + 1; if (!d) return 0; if (k >= n) { if (m != ~0u) { *d = 0; return 34; } k = n - 1; } for (u32 i = 0; i < k; i++) d[i] = (u8)s[i]; d[k] = 0; return 0; }
X int wcstombs_s(u32 *r, char *d, u32 n, const wch *s, u32 m) { u32 k = wcsnlen(s, m); if (r) *r = k + 1; if (!d) return 0; if (k >= n) { if (m != ~0u) { *d = 0; return 34; } k = n - 1; } for (u32 i = 0; i < k; i++) d[i] = s[i] < 256 ? s[i] : '?'; d[k] = 0; return 0; }
X int _ismbblead(u32 c) { return 0; }
X int _ismbbtrail(u32 c) { return 0; }
X int _ismbblead_l(u32 c, void *l) { return 0; }
X int _ismbtrail(const u8 *s, const u8 *p) { return 0; }
X int _ismbslead(const u8 *s, const u8 *p) { return 0; }
X u8 _mbctype[257];
X u8 *__p__mbctype(void) { return _mbctype; }
X int _mbcasemap[257];
X int __mbcodepage = 0;
X int _setmbcp(int c) { return 0; }
X int _getmbcp(void) { return 0; }
X char *_mbsrchr(const char *s, u32 c) { return strrchr(s, c); }
X char *_mbschr(const char *s, u32 c) { return strchr(s, c); }
X char *_mbsinc(const char *s) { return (char *)s + 1; }
X char *_mbsdec(const char *b, const char *s) { return s > b ? (char *)s - 1 : NULL; }
X u32 _mbslen(const char *s) { return strlen(s); }
X int _mbscmp(const char *a, const char *b) { return strcmp(a, b); }
X int _mbsicmp(const char *a, const char *b) { return _stricmp(a, b); }
X int _mbsnbcmp(const char *a, const char *b, u32 n) { return strncmp(a, b, n); }
X int _mbsnbicmp(const char *a, const char *b, u32 n) { return _strnicmp(a, b, n); }
X char *_mbsnbcpy(char *d, const char *s, u32 n) { return strncpy(d, s, n); }
X char *_mbsstr(const char *a, const char *b) { return strstr(a, b); }
X char *_mbspbrk(const char *a, const char *b) { return strpbrk(a, b); }
X char *_mbstok(char *a, const char *b) { return strtok(a, b); }
X char *_mbslwr(char *a) { return _strlwr(a); }
X char *_mbsupr(char *a) { return _strupr(a); }
X u32 _mbsspn(const char *a, const char *b) { return strspn(a, b); }
X u32 _mbscspn(const char *a, const char *b) { return strcspn(a, b); }
X u32 _mbsnextc(const u8 *a) { return *a; }

// ---- 힙 ----

static int (*new_handler)(u32);
static int new_mode;
X void *malloc(u32 n) { for (;;) { void *p = HeapAlloc(NULL, 0, n); if (p) return p; if (!new_mode || !new_handler || !new_handler(n)) break; } *_errno() = 12; return NULL; }
X void free(void *p) { if (p) HeapFree(NULL, 0, p); }
X void *calloc(u32 a, u32 b) { u64 n = (u64)a * b; void *p = n >> 32 ? NULL : HeapAlloc(NULL, 8, (u32)n); if (!p) *_errno() = 12; return p; }
X void *realloc(void *p, u32 n) { if (!p) return malloc(n); if (!n) { free(p); return NULL; } p = HeapReAlloc(NULL, 0, p, n); if (!p) *_errno() = 12; return p; }
X void *_recalloc(void *p, u32 a, u32 b) { u32 o = p ? HeapSize(NULL, 0, p) : 0, n = a * b; p = realloc(p, n); if (p && n > o) memset((char *)p + o, 0, n - o); return p; }
X u32 _msize(void *p) { return HeapSize(NULL, 0, p); }
X void *_expand(void *p, u32 n) { return n <= HeapSize(NULL, 0, p) ? p : NULL; }
X int _heapmin(void) { return 0; }
X int _heapchk(void) { return -2; }
X void *_aligned_malloc(u32 n, u32 a) { char *p = malloc(n + a + 4); if (!p) return p; u32 q = ((u32)p + 4 + a - 1) & -a; ((void **)q)[-1] = p; return (void *)q; }
X void *_aligned_realloc(void *p, u32 n, u32 a) { void *q = n ? _aligned_malloc(n, a) : NULL; if (p && q) { u32 have = _msize(((void **)p)[-1]) - ((u8 *)p - ((u8 **)p)[-1]); memcpy(q, p, have < n ? have : n); } if (p && (q || !n)) free(((void **)p)[-1]); return q; }
X void _aligned_free(void *p) { if (p) free(((void **)p)[-1]); }
X int _set_new_mode(int m) { int o = new_mode; new_mode = m; return o; }
X int _query_new_mode(void) { return new_mode; }
X int _callnewh(u32 n) { return new_handler && new_handler(n); }
X void *cxx_set_new(void *f) { void *o = new_handler; new_handler = f; return o; }

X int _fmode, _commode, __argc, __mb_cur_max = 1, _adjust_fdiv, _app_type;
X u32 __lc_codepage = 0, __lc_handle[6], __lc_collate_cp = 0, _osver = 0x1db1, _winver = 0x601, _winmajor = 6, _winminor = 1, _osplatform = 2;
X char *getenv(const char *k);
X int _snprintf(char *b, u32 cap, const char *m, ...);
X int sprintf(char *b, const char *m, ...);
X int atoi(const char *s);
X void abort(void) __attribute__((noreturn));
#include "print.h"
#include "crt_io.h"

// ---- printf 가족 ----

static void to_file(void *f, int c) { PUT(c < 256 ? c : '?', (FILE *)f); }
static void to_wfile(void *f, int c) { fputwc(c, f); }
static int vf(FILE *f, const void *m, int wide, va_list a, int ucrt) {
  char b[1024];
  int t = st_begin(f, b);
  Out o = {.put = wide ? to_wfile : to_file, .arg = f, .exp2 = ucrt};
  format_text(&o, m, wide, a);
  st_end(f, t);
  return f->flag & F_ERR ? -1 : (int)o.n;
}
#define VA(call) va_list a; va_start(a, m); return call
X int vfprintf(FILE *f, const char *m, va_list a) { return vf(f, m, 0, a, 0); }
X int fprintf(FILE *f, const char *m, ...) { VA(vf(f, m, 0, a, 0)); }
X int printf(const char *m, ...) { VA(vf(_iob + 1, m, 0, a, 0)); }
X int vprintf(const char *m, va_list a) { return vf(_iob + 1, m, 0, a, 0); }
X int vfwprintf(FILE *f, const wch *m, va_list a) { return vf(f, m, 1, a, 0); }
X int fwprintf(FILE *f, const wch *m, ...) { VA(vf(f, m, 1, a, 0)); }
X int wprintf(const wch *m, ...) { VA(vf(_iob + 1, m, 1, a, 0)); }
X int vwprintf(const wch *m, va_list a) { return vf(_iob + 1, m, 1, a, 0); }
X int _cprintf(const char *m, ...) { VA(vf(_iob + 1, m, 0, a, 0)); }
X int fprintf_s(FILE *f, const char *m, ...) { VA(vf(f, m, 0, a, 0)); }
X int printf_s(const char *m, ...) { VA(vf(_iob + 1, m, 0, a, 0)); }
X int fwprintf_s(FILE *f, const wch *m, ...) { VA(vf(f, m, 1, a, 0)); }
X int wprintf_s(const wch *m, ...) { VA(vf(_iob + 1, m, 1, a, 0)); }
static int vs(void *b, u32 cap, const void *m, int wide, va_list a, int ucrt) {
  Out o = {.b = wide ? NULL : b, .w = wide ? b : NULL, .cap = b ? cap : 0, .exp2 = ucrt};
  format_text(&o, m, wide, a);
  if (o.n < o.cap) { if (wide) ((wch *)b)[o.n] = 0; else ((char *)b)[o.n] = 0; }
  return o.n;
}
#define CUT(cap) (n > (int)(cap) ? -1 : n)
X int _vsnprintf(char *b, u32 cap, const char *m, va_list a) { int n = vs(b, cap, m, 0, a, 0); return b && cap < 0x7fffffff ? CUT(cap) : n; }
X int _snprintf(char *b, u32 cap, const char *m, ...) { VA(_vsnprintf(b, cap, m, a)); }
X int vsprintf(char *b, const char *m, va_list a) { return vs(b, 0x7fffffff, m, 0, a, 0); }
X int sprintf(char *b, const char *m, ...) { VA(vs(b, 0x7fffffff, m, 0, a, 0)); }
X int _vscprintf(const char *m, va_list a) { return vs(NULL, 0, m, 0, a, 0); }
X int _scprintf(const char *m, ...) { VA(vs(NULL, 0, m, 0, a, 0)); }
X int _vsnwprintf(wch *b, u32 cap, const wch *m, va_list a) { int n = vs(b, cap, m, 1, a, 0); return b && cap < 0x7fffffff ? CUT(cap) : n; }
X int _snwprintf(wch *b, u32 cap, const wch *m, ...) { VA(_vsnwprintf(b, cap, m, a)); }
X int vswprintf(wch *b, const wch *m, va_list a) { return vs(b, 0x7fffffff, m, 1, a, 0); }
X int swprintf(wch *b, const wch *m, ...) { VA(vs(b, 0x7fffffff, m, 1, a, 0)); }
X int _swprintf(wch *b, const wch *m, ...) { VA(vs(b, 0x7fffffff, m, 1, a, 0)); }
X int _vscwprintf(const wch *m, va_list a) { return vs(NULL, 0, m, 1, a, 0); }
X int _scwprintf(const wch *m, ...) { VA(vs(NULL, 0, m, 1, a, 0)); }
static int vs_s(void *b, u32 cap, const void *m, int wide, va_list a, int ucrt, u32 max) {
  int n = vs(b, cap, m, wide, a, ucrt);
  if (n < cap && (u32)n <= max) return n;
  u32 at = max < cap ? max : cap - 1;
  if (max >= cap && max != ~0u) at = 0;
  if (cap) { if (wide) ((wch *)b)[at] = 0; else ((char *)b)[at] = 0; }
  return -1;
}
X int vsprintf_s(char *b, u32 cap, const char *m, va_list a) { return vs_s(b, cap, m, 0, a, 0, cap); }
X int sprintf_s(char *b, u32 cap, const char *m, ...) { VA(vs_s(b, cap, m, 0, a, 0, cap)); }
X int vswprintf_s(wch *b, u32 cap, const wch *m, va_list a) { return vs_s(b, cap, m, 1, a, 0, cap); }
X int swprintf_s(wch *b, u32 cap, const wch *m, ...) { VA(vs_s(b, cap, m, 1, a, 0, cap)); }
X int _vsnprintf_s(char *b, u32 cap, u32 max, const char *m, va_list a) { return vs_s(b, cap, m, 0, a, 0, max); }
X int _snprintf_s(char *b, u32 cap, u32 max, const char *m, ...) { VA(vs_s(b, cap, m, 0, a, 0, max)); }
X int _vsnwprintf_s(wch *b, u32 cap, u32 max, const wch *m, va_list a) { return vs_s(b, cap, m, 1, a, 0, max); }
X int _snwprintf_s(wch *b, u32 cap, u32 max, const wch *m, ...) { VA(vs_s(b, cap, m, 1, a, 0, max)); }
// 새 C 라이브러리(ucrt)가 쓰는 이름들
X int __stdio_common_vfprintf(u64 op, FILE *f, const char *m, void *l, va_list a) { return vf(f, m, 0, a, 1); }
X int __stdio_common_vfprintf_s(u64 op, FILE *f, const char *m, void *l, va_list a) { return vf(f, m, 0, a, 1); }
X int __stdio_common_vfwprintf(u64 op, FILE *f, const wch *m, void *l, va_list a) { return vf(f, m, 1, a, 1); }
static int ucrt_s(u64 op, void *b, u32 cap, const void *m, int wide, va_list a) {
  int n = vs(b, cap, m, wide, a, 1);
  if (!b || (u32)n < cap) return n;
  if (op & 1) return n == cap ? n : -1;                       // 옛 방식: 끝을 안 닫는다
  if (cap) { if (wide) ((wch *)b)[cap - 1] = 0; else ((char *)b)[cap - 1] = 0; }
  return op & 2 ? n : -1;                                     // C99 방식: 필요한 길이
}
X int __stdio_common_vsprintf(u64 op, char *b, u32 cap, const char *m, void *l, va_list a) { return ucrt_s(op, b, cap, m, 0, a); }
X int __stdio_common_vswprintf(u64 op, wch *b, u32 cap, const wch *m, void *l, va_list a) { return ucrt_s(op, b, cap, m, 1, a); }
X int __stdio_common_vsprintf_s(u64 op, char *b, u32 cap, const char *m, void *l, va_list a) { return vs_s(b, cap, m, 0, a, 1, cap); }
X int __stdio_common_vswprintf_s(u64 op, wch *b, u32 cap, const wch *m, void *l, va_list a) { return vs_s(b, cap, m, 1, a, 1, cap); }
X int __stdio_common_vsnprintf_s(u64 op, char *b, u32 cap, u32 max, const char *m, void *l, va_list a) { return vs_s(b, cap, m, 0, a, 1, max); }
X int __stdio_common_vsnwprintf_s(u64 op, wch *b, u32 cap, u32 max, const wch *m, void *l, va_list a) { return vs_s(b, cap, m, 1, a, 1, max); }

// ---- 글자를 숫자로 ----

// 넓은 글자도 같은 셈을 쓰려고 한 글자씩 꺼내는 자리를 둔다.
#define CH(i) (wide ? ((const wch *)s)[i] : ((const u8 *)s)[i])
static u32 scan_int(const void *s, int wide, int base, u64 *out, int *neg, int *over, u64 max) {
  u32 i = 0;
  while (isspace(CH(i))) i++;
  *neg = CH(i) == '-';
  if (CH(i) == '-' || CH(i) == '+') i++;
  if ((!base || base == 16) && CH(i) == '0' && low(CH(i + 1)) == 'x' && isxdigit(CH(i + 2))) i += 2, base = 16;
  if (!base) base = CH(i) == '0' ? 8 : 10;
  u64 v = 0; int any = 0;
  *over = 0;
  for (;; i++, any = 1) {
    int c = CH(i), d = c >= '0' && c <= '9' ? c - '0' : low(c) >= 'a' && low(c) <= 'z' ? low(c) - 'a' + 10 : 99;
    if (d >= base) break;
    if (v > (max - d) / base) *over = 1;
    v = v * base + d;
  }
  *out = v;
  return any ? i : 0;
}
#define INTS(T, wide, ul, l, ull, ll, ul_l, l_l)                                                              \
  X u32 ul(const T *s, T **e, int b) { u64 v; int n, o; u32 k = scan_int(s, wide, b, &v, &n, &o, 0xffffffffu); if (e) *e = (T *)s + k; if (o) { *_errno() = 34; return ~0u; } return n ? -v : v; } \
  X int l(const T *s, T **e, int b) { u64 v; int n, o; u32 k = scan_int(s, wide, b, &v, &n, &o, 0xffffffffu); if (e) *e = (T *)s + k; if (o || v > 0x7fffffffu + n) { *_errno() = 34; return n ? 0x80000000 : 0x7fffffff; } return n ? -v : v; } \
  X u64 ull(const T *s, T **e, int b) { u64 v; int n, o; u32 k = scan_int(s, wide, b, &v, &n, &o, ~0ull); if (e) *e = (T *)s + k; if (o) { *_errno() = 34; return ~0ull; } return n ? -v : v; } \
  X i64 ll(const T *s, T **e, int b) { u64 v; int n, o; u32 k = scan_int(s, wide, b, &v, &n, &o, ~0ull); if (e) *e = (T *)s + k; if (o || v > 0x7fffffffffffffffull + n) { *_errno() = 34; return n ? 1ull << 63 : ~0ull >> 1; } return n ? -v : v; }
INTS(char, 0, strtoul, strtol, _strtoui64, _strtoi64, , )
INTS(wch, 1, wcstoul, wcstol, _wcstoui64, _wcstoi64, , )
X u64 strtoull(const char *s, char **e, int b) { return _strtoui64(s, e, b); }
X i64 strtoll(const char *s, char **e, int b) { return _strtoi64(s, e, b); }
X int atoi(const char *s) { return strtol(s, NULL, 10); }
X int atol(const char *s) { return strtol(s, NULL, 10); }
X i64 _atoi64(const char *s) { return _strtoi64(s, NULL, 10); }
X int _wtoi(const wch *s) { return wcstol(s, NULL, 10); }
X int _wtol(const wch *s) { return wcstol(s, NULL, 10); }
X i64 _wtoi64(const wch *s) { return _wcstoi64(s, NULL, 10); }

// 십진 글자를 가장 가까운 double로. 큰 수 두 개를 비교해 가며 정확히 반올림한다.
typedef struct { u32 n, w[80]; } Num;
static void n_mul(Num *a, u32 m, u32 add) { u64 c = add; for (u32 i = 0; i < a->n; i++) { c += (u64)a->w[i] * m; a->w[i] = c; c >>= 32; } if (c && a->n < 80) a->w[a->n++] = c; }
static void n_shl(Num *a, u32 k) {
  u32 q = k / 32, r = k % 32;
  if (!a->n) return;
  if (r) n_mul(a, 1u << r, 0);
  if (q) { for (int i = a->n - 1; i >= 0; i--) if (i + q < 80) a->w[i + q] = a->w[i]; for (u32 i = 0; i < q && i < 80; i++) a->w[i] = 0; a->n = a->n + q < 80 ? a->n + q : 80; }
}
static int n_cmp(const Num *a, const Num *b) { if (a->n != b->n) return a->n < b->n ? -1 : 1; for (int i = a->n - 1; i >= 0; i--) if (a->w[i] != b->w[i]) return a->w[i] < b->w[i] ? -1 : 1; return 0; }
static u32 scan_float(const void *s, int wide, double *out) {
  u32 i = 0, at = 0;
  while (isspace(CH(i))) i++;
  int neg = CH(i) == '-', any = 0, e = 0, nd = 0, cut = 0;
  if (CH(i) == '-' || CH(i) == '+') i++;
  char d[400];
  for (int dot = 0;; i++) {
    int c = CH(i);
    if (c == '.' && !dot) { dot = 1; continue; }
    if (c < '0' || c > '9') break;
    any = 1; at = i + 1;
    if (dot) e--;
    if (!nd && c == '0') continue;
    if (nd < 399) d[nd++] = c - '0'; else { e++; if (c != '0') cut = 1; }
  }
  if (!any) { *out = 0; return 0; }
  if (CH(i) == '.' ) at = i + 1; else if (i > at) at = i;
  i = at;
  if (low(CH(i)) == 'e' || low(CH(i)) == 'd') {
    u32 j = i + 1; int n = CH(j) == '-', x = 0;
    if (CH(j) == '-' || CH(j) == '+') j++;
    if (CH(j) >= '0' && CH(j) <= '9') { while (CH(j) >= '0' && CH(j) <= '9') { if (x < 20000) x = x * 10 + CH(j) - '0'; j++; } e += n ? -x : x; at = j; }
  }
  while (nd && !d[nd - 1]) nd--, e++;
  if (cut && nd < 400) d[nd++] = 1, e--;
  u64 bits = 0;
  if (nd && nd + e > 309) bits = 0x7ffull << 52, *_errno() = 34;
  else if (nd && nd + e > -326) {
    if (nd <= 15 && e >= -22 && e <= 22) { // 한 번의 곱셈이나 나눗셈으로 정확한 경우
      double v = 0, k = 1;
      for (int j = 0; j < nd; j++) v = v * 10 + d[j];
      for (int j = e < 0 ? -e : e; j; j--) k *= 10;
      double r = e < 0 ? v / k : v * k;
      bits = *(u64 *)&r;
    } else {
      // 답의 비트를 위에서부터 하나씩 정한다: 53비트 수 m과 지수 x로 m * 2^x <= 값 인 가장 큰 것
      Num A = {0}, B = {1, {1}};
      for (int j = 0; j < nd; j++) { if (!A.n) { A.n = 1; A.w[0] = d[j]; } else n_mul(&A, 10, d[j]); }
      for (int j = 0; j < (e < 0 ? -e : e); j++) n_mul(e < 0 ? &B : &A, 10, 0);
      // A/B를 [2^52, 2^53)으로 맞춘다
      int la = A.n * 32 - __builtin_clz(A.w[A.n - 1]), lb = B.n * 32 - __builtin_clz(B.w[B.n - 1]), x = la - lb - 53;
      if (x < -1074) x = -1074;
      if (x < 0) n_shl(&A, -x); else n_shl(&B, x);
      Num T = B; n_shl(&T, 53);
      if (n_cmp(&A, &T) >= 0) { n_shl(&B, 1); x++; }
      u64 m = 0;
      for (int b = 53; b >= 0; b--) {
        T = B; n_shl(&T, b);
        if (n_cmp(&A, &T) >= 0) { u64 c = 0; for (u32 j = 0; j < A.n; j++) { u64 y = (u64)A.w[j] - (j < T.n ? T.w[j] : 0) - c; A.w[j] = y; c = y >> 63; } while (A.n && !A.w[A.n - 1]) A.n--; m |= 1ull << b; }
      }
      n_shl(&A, 1);
      int c = n_cmp(&A, &B);
      if (c > 0 || !c && m & 1) m++;
      if (m >> 53) m >>= 1, x++;
      bits = m >> 52 ? (u64)(x + 1075) << 52 | m & ((1ull << 52) - 1) : m;
      if (x + 1075 >= 0x7ff && m >> 52) bits = 0x7ffull << 52, *_errno() = 34;
      if (!bits) *_errno() = 34;
    }
  }
  bits |= (u64)neg << 63;
  *out = *(double *)&bits;
  return at;
}
X double strtod(const char *s, char **e) { double v; u32 k = scan_float(s, 0, &v); if (e) *e = (char *)s + k; return v; }
X double wcstod(const wch *s, wch **e) { double v; u32 k = scan_float(s, 1, &v); if (e) *e = (wch *)s + k; return v; }
X double atof(const char *s) { return strtod(s, NULL); }
X double _wtof(const wch *s) { return wcstod(s, NULL); }
X float strtof(const char *s, char **e) { return strtod(s, e); }
static u32 put_int(char *t, u64 v, int neg, u32 base) { char q[70]; u32 n = 0, k = 0; do q[n++] = "0123456789abcdefghijklmnopqrstuvwxyz"[v % base]; while (v /= base); if (neg) t[k++] = '-'; while (n) t[k++] = q[--n]; t[k] = 0; return k; }
#define ITOA(T, i, l, ul, i6, u6, i_s, l_s, ul_s, i6_s, u6_s)                                                 \
  static T *i##w(u64 v, int neg, T *b, int base) { char t[72]; u32 n = put_int(t, neg ? -v : v, neg, base); for (u32 k = 0; k <= n; k++) b[k] = t[k]; return b; } \
  X T *i(int v, T *b, int base) { int g = base == 10 && v < 0; return i##w(g ? (u64)(i64)v : (u32)v, g, b, base); }           \
  X T *l(int v, T *b, int base) { return i(v, b, base); }                                                    \
  X T *ul(u32 v, T *b, int base) { return i##w(v, 0, b, base); }                                             \
  X T *i6(i64 v, T *b, int base) { return i##w(v, base == 10 && v < 0, b, base); }                           \
  X T *u6(u64 v, T *b, int base) { return i##w(v, 0, b, base); }                                             \
  X int i_s(int v, T *b, u32 n, int base) { i(v, b, base); return 0; }                                       \
  X int l_s(int v, T *b, u32 n, int base) { i(v, b, base); return 0; }                                       \
  X int ul_s(u32 v, T *b, u32 n, int base) { ul(v, b, base); return 0; }                                     \
  X int i6_s(i64 v, T *b, u32 n, int base) { i6(v, b, base); return 0; }                                     \
  X int u6_s(u64 v, T *b, u32 n, int base) { u6(v, b, base); return 0; }
ITOA(char, _itoa, _ltoa, _ultoa, _i64toa, _ui64toa, _itoa_s, _ltoa_s, _ultoa_s, _i64toa_s, _ui64toa_s)
ITOA(wch, _itow, _ltow, _ultow, _i64tow, _ui64tow, _itow_s, _ltow_s, _ultow_s, _i64tow_s, _ui64tow_s)
X char *_gcvt(double v, int n, char *b) { sprintf(b, "%.*g", n, v); return b; }
static char *cvt(double v, int n, int *dec, int *sign, int fixed) {
  char *b = ptd()->cvt, d[1100]; int k;
  *sign = *(u64 *)&v >> 63;
  int e = digits(v, d, &k), keep = fixed ? e + n : n;
  if (keep > 390) keep = 390;
  e += round_at(d, &k, keep);
  if (fixed) keep = e + n > 390 ? 390 : e + n;
  if (!k) e = 0;
  int i = 0;
  for (; i < keep; i++) b[i] = '0' + (i < k ? d[i] : 0);
  b[i] = 0;
  *dec = e;
  return b;
}
X char *_ecvt(double v, int n, int *dec, int *sign) { return cvt(v, n, dec, sign, 0); }
X char *_fcvt(double v, int n, int *dec, int *sign) { return cvt(v, n, dec, sign, 1); }

// scanf. 글자를 하나씩 받고 하나까지 되돌린다.
typedef struct { const u8 *s; const wch *w; FILE *f; int n, wide; } In;
static int in_get(In *i) { int c = i->f ? (i->wide ? (c = fgetwc(i->f), c == 0xffff ? -1 : c) : GET(i->f)) : i->w ? (*i->w ? *i->w++ : -1) : *i->s ? *i->s++ : -1; if (c >= 0) i->n++; return c; }
static void in_back(In *i, int c) { if (c < 0) return; i->n--; if (i->f) { if (i->wide) ungetwc(c, i->f); else ungetc(c, i->f); } else if (i->w) i->w--; else i->s--; }
static int scan(In *in, const void *m, int wide, va_list a, int safe) {
#define MC(i) (wide ? ((const wch *)m)[i] : ((const u8 *)m)[i])
  int got = 0, c;
  for (u32 i = 0; MC(i); i++) {
    int f = MC(i);
    if (isspace(f)) { while (isspace(c = in_get(in))) ; in_back(in, c); continue; }
    if (f != '%') { c = in_get(in); if (c != f) { in_back(in, c); return c < 0 && !got ? -1 : got; } continue; }
    int skip = 0, w = 0, sz = 4, sw = wide;
    f = MC(++i);
    if (f == '*') skip = 1, f = MC(++i);
    while (f >= '0' && f <= '9') w = w * 10 + f - '0', f = MC(++i);
    for (;; f = MC(++i)) {
      if (f == 'l') sz = sz == 5 ? 8 : 5, sw = 1; else if (f == 'h') sz = sz == 2 ? 1 : 2, sw = 0; else if (f == 'L' || f == 'q') sz = 8; else if (f == 'w') sw = 1;
      else if (f == 'I' && MC(i + 1) == '6') sz = 8, i += 2; else if (f == 'z' || f == 'j' || f == 't') ; else break;
    }
    if (f == 'n') { if (!skip) *va_arg(a, int *) = in->n; continue; }
    if (f == 'S' || f == 'C') sw = !wide, f = low(f);
    if (f != 'c' && f != '[') { while (isspace(c = in_get(in))) ; in_back(in, c); }
    if (f == '%') { c = in_get(in); if (c != '%') { in_back(in, c); return got; } continue; }
    if (f == 'c' || f == 's' || f == '[') {
      u8 set[32]; int inv = 0;
      if (f == '[') {
        memset(set, 0, 32);
        f = MC(++i);
        if (f == '^') inv = 1, f = MC(++i);
        int first = 1;
        for (; f && (f != ']' || first); f = MC(++i), first = 0) {
          int z = f;
          if (MC(i + 1) == '-' && MC(i + 2) && MC(i + 2) != ']') z = MC(i + 2), i += 2;
          for (int q = f; q <= z && q < 256; q++) set[q >> 3] |= 1 << (q & 7);
        }
        f = '[';
      }
      char *d = skip ? NULL : va_arg(a, char *);
      u32 cap = safe && !skip ? va_arg(a, u32) : ~0u, k = 0;
      if (!w) w = f == 'c' ? 1 : 0x7fffffff;
      int need = w;
      for (; w; w--) {
        c = in_get(in);
        if (c < 0) break;
        if (f == 's' && isspace(c) || f == '[' && (c < 256 ? set[c >> 3] >> (c & 7) & 1 : 0) == inv) { in_back(in, c); break; }
        if (d && k < cap) { if (sw) ((wch *)d)[k] = c; else d[k] = c; }
        k++;
      }
      if (!k) return c < 0 && !got ? -1 : got;
      if (f == 'c' && w) return got ? got : -1;
      if (d && f != 'c' && k < cap) { if (sw) ((wch *)d)[k] = 0; else d[k] = 0; }
      got += !skip;
      continue;
    }
    // 숫자: 될 만한 글자를 모은 뒤 바꾼다
    char t[350]; int n = 0, isf = f == 'f' || low(f) == 'g' || low(f) == 'e';
    int base = f == 'd' || f == 'u' ? 10 : low(f) == 'x' || f == 'p' ? 16 : f == 'o' ? 8 : 0;
    if (!w || w > 349) w = 349;
    int hex = base == 16, seen = 0, dot = 0, exp = 0;
    while (n < w) {
      c = in_get(in);
      int ok;
      if (c < 0) break;
      if (c == '-' || c == '+') ok = !n || isf && exp && low(t[n - 1]) == 'e';
      else if (isf) ok = c >= '0' && c <= '9' ? seen = 1 : c == '.' ? !dot && !exp && (dot = 1) : low(c) == 'e' ? seen && !exp && (exp = 1) : 0;
      else if (low(c) == 'x') ok = (hex || !base) && n && t[n - 1] == '0' && (n == 1 || n == 2 && !isdigit(t[0])) && (hex = 1);
      else ok = hex ? isxdigit(c) : base == 8 ? c >= '0' && c < '8' : isdigit(c);
      if (!ok) { in_back(in, c); break; }
      t[n++] = c;
    }
    t[n] = 0;
    if (!n) return c < 0 && !got ? -1 : got;
    char *e;
    if (isf) { double v = strtod(t, &e); if (e == t) return got; if (!skip) { if (sz == 5 || sz == 8) *va_arg(a, double *) = v; else *va_arg(a, float *) = v; } }
    else {
      u64 v; int g, o;
      if (!scan_int(t, 0, base, &v, &g, &o, ~0ull)) return got;
      if (g) v = -v;
      if (!skip) { void *d = va_arg(a, void *); if (sz == 8) *(u64 *)d = v; else if (sz == 2) *(u16 *)d = v; else if (sz == 1) *(u8 *)d = v; else *(u32 *)d = v; }
    }
    got += !skip;
  }
  return got;
}
X int sscanf(const char *s, const char *m, ...) { In i = {.s = (u8 *)s}; VA(scan(&i, m, 0, a, 0)); }
X int sscanf_s(const char *s, const char *m, ...) { In i = {.s = (u8 *)s}; VA(scan(&i, m, 0, a, 1)); }
X int vsscanf(const char *s, const char *m, va_list a) { In i = {.s = (u8 *)s}; return scan(&i, m, 0, a, 0); }
X int swscanf(const wch *s, const wch *m, ...) { In i = {.w = s}; VA(scan(&i, m, 1, a, 0)); }
X int swscanf_s(const wch *s, const wch *m, ...) { In i = {.w = s}; VA(scan(&i, m, 1, a, 1)); }
X int fscanf(FILE *f, const char *m, ...) { In i = {.f = f}; VA(scan(&i, m, 0, a, 0)); }
X int fscanf_s(FILE *f, const char *m, ...) { In i = {.f = f}; VA(scan(&i, m, 0, a, 1)); }
X int fwscanf(FILE *f, const wch *m, ...) { In i = {.f = f, .wide = 1}; VA(scan(&i, m, 1, a, 0)); }
X int scanf(const char *m, ...) { In i = {.f = _iob}; VA(scan(&i, m, 0, a, 0)); }
X int wscanf(const wch *m, ...) { In i = {.f = _iob, .wide = 1}; VA(scan(&i, m, 1, a, 0)); }
X int __stdio_common_vsscanf(u64 op, const char *s, u32 n, const char *m, void *l, va_list a) { In i = {.s = (u8 *)s}; return scan(&i, m, 0, a, op & 1); }
X int __stdio_common_vfscanf(u64 op, FILE *f, const char *m, void *l, va_list a) { In i = {.f = f}; return scan(&i, m, 0, a, op & 1); }

// ---- 정렬, 난수, 시간, 수학 ----

X void qsort(void *b, u32 n, u32 s, int (*f)(const void *, const void *)) {
  // 힙 정렬. 같은 값의 순서는 진짜 msvcrt와 다를 수 있다.
  u8 *p = b;
#define SW(i, j) for (u32 z = 0; z < s; z++) { u8 t = p[(i) * s + z]; p[(i) * s + z] = p[(j) * s + z]; p[(j) * s + z] = t; }
  for (u32 e = n, k = n / 2; e > 1;) {
    u32 r;
    if (k) r = --k; else { e--; SW(0, e) r = 0; }
    for (u32 c; (c = 2 * r + 1) < e; r = c) {
      if (c + 1 < e && f(p + c * s, p + (c + 1) * s) < 0) c++;
      if (f(p + r * s, p + c * s) >= 0) break;
      SW(r, c)
    }
  }
}
X void *bsearch(const void *k, const void *b, u32 n, u32 s, int (*f)(const void *, const void *)) {
  for (u32 lo = 0, hi = n; lo < hi;) {
    u32 m = (lo + hi) / 2;
    int c = f(k, (u8 *)b + m * s);
    if (!c) return (u8 *)b + m * s;
    if (c < 0) hi = m; else lo = m + 1;
  }
  return NULL;
}
X void srand(u32 s) { ptd()->seed = s; }
X int rand(void) { u32 *s = &ptd()->seed; return (*s = *s * 214013 + 2531011) >> 16 & 0x7fff; } // 진짜 msvcrt와 같은 식
X int abs(int v) { return v < 0 ? -v : v; }
X int labs(int v) { return abs(v); }
X void _sleep(u32 ms) { Sleep(ms); }
#define F1(name, code) X double name(double x) { __asm__ volatile("fldl %0\n" code "\nfstpl %0" : "+m"(x) : : "st", "st(1)", "st(2)", "eax"); return x; }
F1(sqrt, "fsqrt") F1(fabs, "fabs") F1(sin, "fsin") F1(cos, "fcos") F1(tan, "fptan\nfstp %%st(0)") F1(atan, "fld1\nfpatan")
F1(log, "fldln2\nfxch\nfyl2x") F1(log10, "fldlg2\nfxch\nfyl2x")
static double rnd(double x, int m) {
  wch a, b;
  __asm__ volatile("fnstcw %0" : "=m"(a));
  b = (a & ~0xc00) | m;
  __asm__ volatile("fldcw %1\nfldl %0\nfrndint\nfstpl %0\nfldcw %2" : "+m"(x) : "m"(b), "m"(a) : "st");
  return x;
}
X double floor(double x) { return rnd(x, 0x400); }
X double ceil(double x) { return rnd(x, 0x800); }
static double pow2(double y) { // 2^y
  __asm__ volatile("fldl %0\nfld %%st(0)\nfrndint\nfsub %%st(0),%%st(1)\nfxch\nf2xm1\nfld1\nfaddp\nfscale\nfstp %%st(1)\nfstpl %0" : "+m"(y) : : "st", "st(1)", "st(2)");
  return y;
}
X double exp(double x) { __asm__ volatile("fldl %0\nfldl2e\nfmulp\nfstpl %0" : "+m"(x) : : "st", "st(1)"); return pow2(x); }
X double pow(double x, double y) {
  if (y == 0) return 1;
  if (y == (int)y && y > -65 && y < 65) { // 작은 정수 지수는 곱해서 정확하게
    double r = 1; int n = y < 0 ? -(int)y : (int)y;
    for (double b = x; n; n >>= 1, b *= b) if (n & 1) r *= b;
    return y < 0 ? 1 / r : r;
  }
  if (x == 0) return 0;
  double l = x < 0 ? -x : x;
  __asm__ volatile("fldl %1\nfldl %0\nfyl2x\nfstpl %0" : "+m"(l) : "m"(y) : "st", "st(1)");
  l = pow2(l);
  return x < 0 && floor(y / 2) * 2 != y ? -l : l;
}
X double fmod(double x, double y) {
  __asm__ volatile("fldl %1\nfldl %0\n1:fprem\nfnstsw %%ax\ntest $4,%%ah\njnz 1b\nfstpl %0\nfstp %%st(0)" : "+m"(x) : "m"(y) : "eax", "st", "st(1)");
  return x;
}
X double atan2(double y, double x) { __asm__ volatile("fldl %0\nfldl %1\nfpatan\nfstpl %0" : "+m"(y) : "m"(x) : "st", "st(1)"); return y; }


X double sinh(double x) { double e = exp(x < 0 ? -x : x), r = (x < 0 ? -x : x) < 1e-5 ? (x < 0 ? -x : x) : (e - 1 / e) / 2; return x < 0 ? -r : r; }
X double cosh(double x) { double e = exp(x < 0 ? -x : x); return (e + 1 / e) / 2; }
X double tanh(double x) { double y = x < 0 ? -x : x; if (y > 22) return x < 0 ? -1 : 1; if (y < 1e-5) return x; double e = exp(2 * y); y = 1 - 2 / (e + 1); return x < 0 ? -y : y; }
X double asin(double x) { if (x < -1 || x > 1) { *_errno() = 33; return 0.0 / 0.0; } return atan2(x, sqrt((1 - x) * (1 + x))); }
X double acos(double x) { if (x < -1 || x > 1) { *_errno() = 33; return 0.0 / 0.0; } return atan2(sqrt((1 - x) * (1 + x)), x); }
X double modf(double x, double *i) { *i = rnd(x, 0xc00); double r = x - *i; if ((*(u64 *)&x << 1) == 0x7ffull << 53) r = 0; return *(u64 *)&x >> 63 && r == 0 ? -0.0 : r; }
X double trunc(double x) { return rnd(x, 0xc00); }
X double round(double x) { double t = trunc(x), d = x - t; return d >= 0.5 ? t + 1 : d <= -0.5 ? t - 1 : t; }
X double rint(double x) { return rnd(x, 0); }
X int lround(double x) { return (int)round(x); }
X double ldexp(double x, int e) { double k = e; __asm__ volatile("fldl %1\nfldl %0\nfscale\nfstpl %0\nfstp %%st(0)" : "+m"(x) : "m"(k) : "st", "st(1)"); return x; }
X double scalbn(double x, int e) { return ldexp(x, e); }
X double frexp(double x, int *e) { u64 b = *(u64 *)&x; int k = b >> 52 & 0x7ff; *e = 0; if (!(b << 1) || k == 0x7ff) return x; if (!k) { x = ldexp(x, 64); b = *(u64 *)&x; k = (b >> 52 & 0x7ff) - 64; } *e = k - 1022; b = b & ~(0x7ffull << 52) | 1022ull << 52; return *(double *)&b; }
X double _hypot(double a, double b) { __asm__ volatile("fldl %0\nfmul %%st(0)\nfldl %1\nfmul %%st(0)\nfaddp\nfsqrt\nfstpl %0" : "+m"(a) : "m"(b) : "st", "st(1)"); return a; }
X double hypot(double a, double b) { return _hypot(a, b); }
X double log2(double x) { __asm__ volatile("fld1\nfldl %0\nfyl2x\nfstpl %0" : "+m"(x) : : "st", "st(1)"); return x; }
X double cbrt(double x) { return x < 0 ? -pow(-x, 1.0 / 3) : pow(x, 1.0 / 3); }
X double _copysign(double a, double b) { u64 x = *(u64 *)&a << 1 >> 1 | *(u64 *)&b >> 63 << 63; return *(double *)&x; }
X double _chgsign(double a) { return -a; }
X int _isnan(double x) { return (*(u64 *)&x << 1) > 0x7ffull << 53; }
X int _finite(double x) { return (*(u64 *)&x >> 52 & 0x7ff) != 0x7ff; }
X int _fpclass(double x) { u64 b = *(u64 *)&x; int n = b >> 63, e = b >> 52 & 0x7ff; u64 m = b << 12; return e == 0x7ff ? m ? (m >> 63 ? 2 : 1) : n ? 4 : 0x200 : !e ? m ? n ? 0x10 : 0x80 : n ? 0x20 : 0x40 : n ? 8 : 0x100; }
X double _nextafter(double a, double b) { if (a == b || _isnan(a) || _isnan(b)) return b; i64 v = *(i64 *)&a; if (a == 0) { v = 1 | (b < 0 ? 1ull << 63 : 0); return *(double *)&v; } v += (a < b) == (a > 0) ? 1 : -1; return *(double *)&v; }
X double _logb(double x) { int e; frexp(x, &e); return e - 1; }
X double _cabs(double a, double b) { return _hypot(a, b); }
// 베셀 함수: 잘 알려진 유리식 근사와 점화식
static double bes(double x, int one, int y) {
  static const double z[4][6] = {{57568490574.0, -13362590354.0, 651619640.7, -11214424.18, 77392.33017, -184.9052456}, {57568490411.0, 1029532985.0, 9494680.718, 59272.64853, 267.8532712, 1}, {72362614232.0, -7895059235.0, 242396853.1, -2972611.439, 15704.48260, -30.16036606}, {144725228442.0, 2300535178.0, 18583304.74, 99447.43394, 376.9991397, 1}};
  double a = x < 0 ? -x : x, p = 0, q = 0;
  if (a < 8 && !y) { double t = x * x; for (int i = 5; i >= 0; i--) p = p * t + z[2 * one][i], q = q * t + z[2 * one + 1][i]; return one ? x * p / q : p / q; }
  // 나머지는 적분을 직접 셈한다
  double s = 0, pi = 3.14159265358979323846; int n = 2000;
  for (int i = 0; i < n; i++) { double t = (i + 0.5) * pi / n; s += y ? sin(a * sin(t) - one * t) : cos(one * t - a * sin(t)); }
  s /= n;
  if (y) { double h = 0; for (int i = 0; i < 20000; i++) { double t = (i + 0.5) * 10 / 20000; h += (exp(one * t) + (one ? -1 : 1) * exp(-one * t)) * exp(-a * sinh(t)); } s -= h * 10 / 20000 / pi; return s; }
  return one && x < 0 ? -s : s;
}
X double _j0(double x) { return bes(x, 0, 0); }
X double _j1(double x) { return bes(x, 1, 0); }
X double _y0(double x) { return bes(x, 0, 1); }
X double _y1(double x) { return bes(x, 1, 1); }
X double _jn(int n, double x) { double a = _j0(x), b = _j1(x); if (!n) return a; if (n < 0) return (n & 1 ? -1 : 1) * _jn(-n, x); if (x == 0) return 0; if (n < (x < 0 ? -x : x)) { for (int i = 1; i < n; i++) { double t = 2 * i / x * b - a; a = b; b = t; } return b; } double k = 0, p = 1, s = 0, r = 0; for (int i = 2 * ((n + 40) / 2); i > 0; i--) { double t = 2 * i / x * p - k; k = p; p = t; if (i - 1 == n) r = p; if (!((i - 1) & 1)) s += (i - 1 ? 2 : 1) * p; if (p > 1e10 || p < -1e10) p *= 1e-10, k *= 1e-10, r *= 1e-10, s *= 1e-10; } return r / s; }
X double _yn(int n, double x) { double a = _y0(x), b = _y1(x); if (!n) return a; for (int i = 1; i < n; i++) { double t = 2 * i / x * b - a; a = b; b = t; } return b; }
X int _matherr(void *e) { return 0; }
#define FL(n) X float n##f(float x) { return n(x); }
FL(sqrt) FL(sin) FL(cos) FL(tan) FL(atan) FL(asin) FL(acos) FL(exp) FL(log) FL(log10) FL(floor) FL(ceil) FL(fabs) FL(sinh) FL(cosh) FL(tanh) FL(trunc) FL(round) FL(log2)
X float powf(float a, float b) { return pow(a, b); }
X float fmodf(float a, float b) { return fmod(a, b); }
X float atan2f(float a, float b) { return atan2(a, b); }
X double fmax(double a, double b) { return a > b || _isnan(b) ? a : b; }
X double fmin(double a, double b) { return a < b || _isnan(b) ? a : b; }
typedef struct { int q, r; } Div;
X i64 div(int a, int b) { Div d = {a / b, a % b}; return *(i64 *)&d; }
X i64 ldiv(int a, int b) { return div(a, b); }
X i64 _abs64(i64 v) { return v < 0 ? -v : v; }
X u32 _rotl(u32 v, int n) { n &= 31; return n ? v << n | v >> (32 - n) : v; }
X u32 _rotr(u32 v, int n) { n &= 31; return n ? v >> n | v << (32 - n) : v; }
X u32 _lrotl(u32 v, int n) { return _rotl(v, n); }
X u32 _lrotr(u32 v, int n) { return _rotr(v, n); }
X u16 _byteswap_ushort(u16 v) { return v << 8 | v >> 8; }
X u32 _byteswap_ulong(u32 v) { return __builtin_bswap32(v); }
X int rand_s(u32 *v) { *v = (u32)rand() << 30 ^ (u32)rand() << 15 ^ rand(); return 0; }
X void *_lfind(const void *k, const void *b, u32 *n, u32 s, int (*f)(const void *, const void *)) { for (u32 i = 0; i < *n; i++) if (!f(k, (char *)b + i * s)) return (char *)b + i * s; return NULL; }
X void *_lsearch(const void *k, void *b, u32 *n, u32 s, int (*f)(const void *, const void *)) { void *r = _lfind(k, b, n, s, f); if (r) return r; return memcpy((char *)b + (*n)++ * s, k, s); }
// 컴파일러가 직접 부르는 이름: 인자는 부동소수점 스택에, 답도 거기에
__asm__(
  ".globl __ftol\n.globl __ftol2\n.globl __ftol2_sse\n__ftol:\n__ftol2:\n__ftol2_sse:\n sub $12,%esp\n fnstcw 8(%esp)\n movzwl 8(%esp),%eax\n or $0xc00,%eax\n mov %ax,10(%esp)\n fldcw 10(%esp)\n fistpll (%esp)\n fldcw 8(%esp)\n pop %eax\n pop %edx\n add $4,%esp\n ret\n"
#define CI1(n) ".globl __CI" #n "\n__CI" #n ":\n sub $8,%esp\n fstpl (%esp)\n call _" #n "\n add $8,%esp\n ret\n"
#define CI2(n) ".globl __CI" #n "\n__CI" #n ":\n sub $16,%esp\n fstpl 8(%esp)\n fstpl (%esp)\n call _" #n "\n add $16,%esp\n ret\n"
  CI1(sin) CI1(cos) CI1(tan) CI1(atan) CI1(asin) CI1(acos) CI1(exp) CI1(log) CI1(log10) CI1(sqrt) CI1(sinh) CI1(cosh) CI1(tanh) CI2(pow) CI2(fmod) CI2(atan2)
  ".section .drectve\n .ascii \" -export:_ftol -export:_ftol2 -export:_ftol2_sse -export:_CIsin -export:_CIcos -export:_CItan -export:_CIatan -export:_CIasin -export:_CIacos -export:_CIexp -export:_CIlog -export:_CIlog10 -export:_CIsqrt -export:_CIsinh -export:_CIcosh -export:_CItanh -export:_CIpow -export:_CIfmod -export:_CIatan2\"\n .text\n");
#include "crt_time.h"

// ---- 시작과 끝 ----

X char *_acmdln;
X wch *_wcmdln;
X char **__argv, **_environ, **__initenv;
X wch **__wargv, **_wenviron, **__winitenv;
X char *_pgmptr;
X wch *_wpgmptr;
X int *__p__fmode(void) { return &_fmode; }
X int *__p__commode(void) { return &_commode; }
X char **__p__acmdln(void) { return &_acmdln; }
X wch **__p__wcmdln(void) { return &_wcmdln; }
X char ***__p__environ(void) { return &_environ; }
X wch ***__p__wenviron(void) { return &_wenviron; }
X char ***__p___initenv(void) { return &__initenv; }
X wch ***__p___winitenv(void) { return &__winitenv; }
X int *__p___argc(void) { return &__argc; }
X char ***__p___argv(void) { return &__argv; }
X wch ***__p___wargv(void) { return &__wargv; }
X char **__p__pgmptr(void) { return &_pgmptr; }
X int *__p___mb_cur_max(void) { return &__mb_cur_max; }
X u32 *__p__osver(void) { return &_osver; }
X u32 *__p__winver(void) { return &_winver; }
X u32 *__p__winmajor(void) { return &_winmajor; }
X u32 *__p__winminor(void) { return &_winminor; }
X int _get_osplatform(u32 *v) { *v = 2; return 0; }
X int _get_pgmptr(char **v) { *v = _pgmptr; return 0; }
X int _set_fmode(int m) { _fmode = m; return 0; }
X int _get_fmode(int *m) { *m = _fmode; return 0; }
X int ___mb_cur_max_func(void) { return 1; }
X u32 ___lc_codepage_func(void) { return 0; }
X void *___lc_handle_func(void) { return __lc_handle; }
X void __set_app_type(int t) { _app_type = t; }
X void _set_app_type(int t) { _app_type = t; }
X void __setusermatherr(void *f) {}
X void __lconv_init(void) {}
static char dot[] = ".", none[] = "";
static struct { char *s[10]; char c[8]; } lc = {{dot, none, none, none, none, none, none, none, none, none}, {127, 127, 127, 127, 127, 127, 127, 127}};
X void *localeconv(void) { return &lc; }
X void **__p___lconv(void) { static void *p = &lc; return &p; }
X char *setlocale(int c, const char *s) {
  static u8 on[6];
  if (c < 0 || c > 5) return NULL;
  if (s) {
    int v = !strcmp(s, "C") || !strcmp(s, "POSIX") ? 0 : !*s || !_strnicmp(s, "English", 7) || !_strnicmp(s, "LC_", 3) ? 1 : 2;
    if (v == 2) return NULL;
    for (int i = c ? c : 1; i <= (c ? c : 5); i++) on[i] = v;
    word_order = on[1];
  }
  return on[c ? c : 1] ? "English_United States.1252" : "C";
}
X wch *_wsetlocale(int c, const wch *s) { char b[64]; if (s) _snprintf(b, 64, "%S", s); return setlocale(c, s ? b : NULL)[0] == 'C' ? L"C" : L"English_United States.1252"; }
X void *_create_locale(int c, const char *n) { return &lc; }
X void _free_locale(void *l) {}
X void *_get_current_locale(void) { return &lc; }
static u32 fpcw = 0x9001f;
X u32 _controlfp(u32 v, u32 m) { m &= ~0x80000; fpcw = fpcw & ~m | v & m; wch c = 0x240 | (fpcw & 1 ? 32 : 0) | (fpcw & 2 ? 16 : 0) | (fpcw & 4 ? 8 : 0) | (fpcw & 8 ? 4 : 0) | (fpcw & 16 ? 1 : 0) | 2 | (fpcw & 0x100 ? 0x400 : 0) | (fpcw & 0x200 ? 0x800 : 0); c = c & ~0x300 | ((fpcw & 0x30000) == 0x10000 ? 0x200 : fpcw & 0x20000 ? 0 : 0x300); __asm__ volatile("fldcw %0" : : "m"(c)); return fpcw; }
X u32 _control87(u32 v, u32 m) { return _controlfp(v, m); }
X int _controlfp_s(u32 *o, u32 v, u32 m) { u32 r = _controlfp(v, m); if (o) *o = r; return 0; }
X u32 _clearfp(void) { wch s; __asm__ volatile("fnstsw %0\n fnclex" : "=m"(s)); return s & 1 ? 16 : 0; }
X u32 _statusfp(void) { return 0; }
X void _fpreset(void) { __asm__ volatile("fninit\n push $0x27f\n fldcw (%%esp)\n pop %%eax" : : : "eax"); }
X int *__fpecode(void) { static int n; return &n; }
X int _configthreadlocale(int t) { return 2; }
static u32 locks[48][6];
X void _lock(int n) { EnterCriticalSection(locks[n]); }
X void _unlock(int n) { LeaveCriticalSection(locks[n]); }
X void _lock_file(FILE *f) {}
X void _unlock_file(FILE *f) {}
// 환경 변수는 kernel32의 것과 짝을 맞춘다
X char *getenv(const char *k) {
  u32 n = strlen(k);
  for (char **e = _environ; e && *e; e++) if (!_strnicmp(*e, k, n) && (*e)[n] == '=') return *e + n + 1;
  return NULL;
}
X wch *_wgetenv(const wch *k) { u32 n = wcslen(k); for (wch **e = _wenviron; e && *e; e++) if (!_wcsnicmp(*e, k, n) && (*e)[n] == '=') return *e + n + 1; return NULL; }
X int getenv_s(u32 *r, char *b, u32 n, const char *k) { char *v = getenv(k); *r = v ? strlen(v) + 1 : 0; if (b && n) *b = 0; if (!v) return 0; if (*r > n) return n ? 34 : 0; strcpy(b, v); return 0; }
X int _dupenv_s(char **b, u32 *n, const char *k) { char *v = getenv(k); *b = v ? _strdup(v) : NULL; if (n) *n = v ? strlen(v) + 1 : 0; return 0; }
static void env_load(void) {
  char *e = GetEnvironmentStringsA(); wch *w = GetEnvironmentStringsW();
  int n = 0;
  for (char *p = e; *p; p += strlen(p) + 1) n++;
  _environ = calloc(n + 1, 4); _wenviron = calloc(n + 1, 4);
  n = 0;
  for (char *p = e; *p; p += strlen(p) + 1) if (*p != '=') _environ[n++] = _strdup(p);
  n = 0;
  for (wch *p = w; *p; p += wcslen(p) + 1) if (*p != '=') _wenviron[n++] = _wcsdup(p);
}
X int _putenv(const char *s) {
  char *b = _strdup(s), *q = strchr(b, '=');
  if (!q || q == b) { free(b); *_errno() = 22; return -1; }
  *q = 0;
  SetEnvironmentVariableA(b, q[1] ? q + 1 : NULL);
  free(b);
  env_load();
  return 0;
}
X int _putenv_s(const char *k, const char *v) { SetEnvironmentVariableA(k, *v ? v : NULL); env_load(); return 0; }
X int _wputenv(const wch *s) { wch *b = _wcsdup(s), *q = wcschr(b, '='); if (!q) return -1; *q = 0; SetEnvironmentVariableW(b, q[1] ? q + 1 : NULL); free(b); env_load(); return 0; }
#define errs _sys_errlist
X char *const _sys_errlist[] = {"No error", "Operation not permitted", "No such file or directory", "No such process", "Interrupted function call", "Input/output error", "No such device or address", "Arg list too long", "Exec format error", "Bad file descriptor", "No child processes", "Resource temporarily unavailable", "Not enough space", "Permission denied", "Bad address", "Unknown error", "Resource device", "File exists", "Improper link", "No such device", "Not a directory", "Is a directory", "Invalid argument", "Too many open files in system", "Too many open files", "Inappropriate I/O control operation", "Unknown error", "File too large", "No space left on device", "Invalid seek", "Read-only file system", "Too many links", "Broken pipe", "Domain error", "Result too large", "Unknown error", "Resource deadlock avoided", "Unknown error", "Filename too long", "No locks available", "Function not implemented", "Directory not empty", "Illegal byte sequence", "Unknown error"};
X int _sys_nerr = 43;
X int *__sys_nerr(void) { return &_sys_nerr; }
X char *const *__sys_errlist(void) { return errs; }
X char *strerror(int e) { return errs[(u32)e < 43 ? e : 43]; }
X int strerror_s(char *b, u32 n, int e) { return strcpy_s(b, n, strerror(e)); }
X wch *_wcserror(int e) { static wch b[64]; mbstowcs(b, strerror(e), 64); return b; }
X char *_strerror(const char *s) { char *b = ptd()->msg; if (s) sprintf(b, "%.80s: %s\n", s, strerror(*_errno())); else sprintf(b, "%s\n", strerror(*_errno())); return b; }
X void perror(const char *s) { int e = *_errno(); if (s && *s) fprintf(_iob + 2, "%s: %s\n", s, strerror(e)); else fprintf(_iob + 2, "%s\n", strerror(e)); }
X void _wperror(const wch *s) { int e = *_errno(); if (s && *s) fprintf(_iob + 2, "%S: %s\n", s, strerror(e)); else fprintf(_iob + 2, "%s\n", strerror(e)); }

typedef struct { void (**first)(void), (**last)(void), (**end)(void); } Exits;
static Exits at_all;
X int _initialize_onexit_table(Exits *t) { if (t->first != t->end) return 0; t->first = t->last = t->end = NULL; return 0; }
X int _register_onexit_function(Exits *t, void *f) {
  if (t->last == t->end) { u32 n = t->last - t->first, m = n ? n * 2 : 32; t->first = realloc(t->first, m * 4); t->last = t->first + n; t->end = t->first + m; }
  *t->last++ = f;
  return 0;
}
X int _execute_onexit_table(Exits *t) { while (t->last > t->first) (*--t->last)(); free(t->first); t->first = t->last = t->end = NULL; return 0; }
X int atexit(void (*f)(void)) { return _register_onexit_function(&at_all, f); }
X int _crt_atexit(void *f) { return atexit(f); }
X int _crt_at_quick_exit(void *f) { return 0; }
X void *_onexit(void *f) { return atexit(f) ? NULL : f; }
X void *__dllonexit(void *f, void ***a, void ***b) {
  u32 n = *b - *a;
  void **p = realloc(*a, 4 * n + 4);
  if (!p) return NULL;
  p[n] = f; *a = p; *b = p + n + 1;
  return f;
}
X void _cexit(void) { _execute_onexit_table(&at_all); fflush(NULL); for (int i = 3; i < 256; i++) { FILE *f = each_file(i); if (f && f->tmp) fclose(f); } }
X void _c_exit(void) {}
X void _exit(int c) { ExitProcess(c); }
X void _Exit(int c) { ExitProcess(c); }
X void quick_exit(int c) { ExitProcess(c); }
X void exit(int c) { _cexit(); ExitProcess(c); }
X int _set_abort_behavior(u32 f, u32 m) { return 0; }
X int *_set_error_mode(int m) { return NULL; }
X void *_set_invalid_parameter_handler(void *f) { return NULL; }
X void *_set_thread_local_invalid_parameter_handler(void *f) { return NULL; }
X void _invalid_parameter_noinfo(void) {}
X void _invalid_parameter_noinfo_noreturn(void) { ExitProcess(0xC0000417); }
X void _invoke_watson(void) { ExitProcess(0xC0000417); }
X int _register_thread_local_exe_atexit_callback(void *f) { return 0; }
X int _configure_narrow_argv(int m) { return 0; }
X int _configure_wide_argv(int m) { return 0; }
X int _initialize_narrow_environment(void) { return 0; }
X int _initialize_wide_environment(void) { return 0; }
X char **_get_initial_narrow_environment(void) { return _environ; }
X wch **_get_initial_wide_environment(void) { return _wenviron; }
X char *_get_narrow_winmain_command_line(void) { char *p = _acmdln; int q = 0; while (*p && (q || *p != ' ' && *p != 9)) { if (*p == '"') q = !q; p++; } while (*p == ' ' || *p == 9) p++; return p; }
X wch *_get_wide_winmain_command_line(void) { wch *p = _wcmdln; int q = 0; while (*p && (q || *p != ' ' && *p != 9)) { if (*p == '"') q = !q; p++; } while (*p == ' ' || *p == 9) p++; return p; }

#define SIG(n) (&ptd()->sig[(n) & 31])
X void *signal(int s, void *f) { if (s != 2 && s != 4 && s != 8 && s != 11 && s != 15 && s != 21 && s != 22) { *_errno() = 22; return (void *)-1; } void **p = (void **)SIG(s), *o = *p; *p = f; return o; }
X int raise(int s) { void (**p)(int) = SIG(s), (*f)(int) = *p; if ((u32)f == 1) return 0; if (!f) { if (s == 22) return 0; ExitProcess(3); } *p = NULL; f(s); return 0; }
X void abort(void) { raise(22); fputs("\nThis application has requested the Runtime to terminate it in an unusual way.\nPlease contact the application's support team for more information.\n", _iob + 2); ExitProcess(3); }
X void _amsg_exit(int n) { fprintf(_iob + 2, "\nruntime error R60%d\n", n); ExitProcess(255); }
X void _assert(const char *e, const char *f, int l) { fprintf(_iob + 2, "Assertion failed: %s, file %s, line %d\n", e, f, l); abort(); }
X void _wassert(const wch *e, const wch *f, int l) { fprintf(_iob + 2, "Assertion failed: %S, file %S, line %d\n", e, f, l); abort(); }
X void _initterm(void (**a)(void), void (**b)(void)) { for (; a < b; a++) if (*a) (*a)(); }
X int _initterm_e(int (**a)(void), int (**b)(void)) { for (int r; a < b; a++) if (*a && (r = (*a)())) return r; return 0; }
X void _purecall(void) { abort(); }
X int _getpid(void) { return GetCurrentProcessId(); }
X void _beep(u32 a, u32 b) { Beep(a, b); }
X void _seterrormode(int m) {}

typedef struct { u32 (*f)(void *); void *arg; int std; } Begin;
static u32 STD begin(Begin *b) { Begin v = *b; free(b); u32 r = v.std ? ((u32(STD *)(void *))v.f)(v.arg) : (v.f(v.arg), 0); return r; }
X u32 _beginthreadex(void *s, u32 stack, void *f, void *arg, u32 fl, u32 *id) { Begin *b = malloc(sizeof *b); b->f = f; b->arg = arg; b->std = 1; return (u32)CreateThread(s, stack, begin, b, fl, id); }
X u32 _beginthread(void *f, u32 stack, void *arg) { Begin *b = malloc(sizeof *b); b->f = f; b->arg = arg; b->std = 0; void *h = CreateThread(NULL, stack, begin, b, 0, NULL); if (!h) return ~0u; return (u32)h; }
X void _endthreadex(u32 c) { ExitThread(c); }
X void _endthread(void) { ExitThread(0); }

// 다른 프로그램 실행. 이 가짜 PC는 한 번에 한 프로그램만 돌리므로, 시도를 기록에 남기고 실패로 답한다.
static int spawn(const char *p) { u32 si[17] = {68}, pi[4]; CreateProcessA(NULL, (char *)p, NULL, NULL, 0, 0, NULL, NULL, si, pi); return fail(); }
static int spawn_w(const wch *p) { u32 si[17] = {68}, pi[4]; CreateProcessW(NULL, (wch *)p, NULL, NULL, 0, 0, NULL, NULL, si, pi); return fail(); }
X int system(const char *c) { if (!c) return 0; return spawn(c); }
X int _wsystem(const wch *c) { if (!c) return 0; return spawn_w(c); }
X FILE *_popen(const char *c, const char *m) { spawn(c); return NULL; }
X FILE *_wpopen(const wch *c, const wch *m) { spawn_w(c); return NULL; }
X int _pclose(FILE *f) { return -1; }
#define SPAWN(n) X int n(int m, const char *p, ...) { return spawn(p); }
#define EXEC(n) X int n(const char *p, ...) { return spawn(p); }
SPAWN(_spawnl) SPAWN(_spawnlp) SPAWN(_spawnle) SPAWN(_spawnlpe) SPAWN(_spawnv) SPAWN(_spawnvp) SPAWN(_spawnve) SPAWN(_spawnvpe)
EXEC(_execl) EXEC(_execlp) EXEC(_execle) EXEC(_execlpe) EXEC(_execv) EXEC(_execvp) EXEC(_execve) EXEC(_execvpe)
X int _wspawnv(int m, const wch *p, void *a) { return spawn_w(p); }
X int _wspawnvp(int m, const wch *p, void *a) { return spawn_w(p); }
X int _wspawnl(int m, const wch *p, ...) { return spawn_w(p); }
X int _wspawnlp(int m, const wch *p, ...) { return spawn_w(p); }
X int _cwait(int *st, int h, int a) { *_errno() = 10; return -1; }
// 명령줄을 나눈다. 따옴표와 역슬래시 규칙은 윈도우의 것. 첫 칸(프로그램 이름)에서는 역슬래시가 특별하지 않다.
// globs에는 따옴표 없이 *나 ?가 든 칸을 표시한다.
static int split_w(const wch *s, wch **v, wch *b, u8 *globs) {
  int n = 0;
  v[n++] = b;
  if (*s == '"') { for (s++; *s && *s != '"'; ) *b++ = *s++; if (*s) s++; } else while (*s && *s != ' ' && *s != '\t') *b++ = *s++;
  *b++ = 0;
  for (;;) {
    while (*s == ' ' || *s == '\t') s++;
    if (!*s) break;
    v[n] = b; globs[n] = 0;
    for (int q = 0; *s && (q || (*s != ' ' && *s != '\t'));) {
      int k = 0;
      while (*s == '\\') s++, k++;
      if (*s == '"') { for (int i = 0; i < k / 2; i++) *b++ = '\\'; if (k & 1) *b++ = '"', s++; else if (q && s[1] == '"') *b++ = '"', s += 2; else q = !q, s++; }
      else { while (k--) *b++ = '\\'; if (*s && (q || (*s != ' ' && *s != '\t'))) { if (!q && (*s == '*' || *s == '?')) globs[n] = 1; *b++ = *s++; } }
    }
    *b++ = 0;
    n++;
  }
  return n;
}
static wch **glob(wch **v, int *n, u8 *g) {
  wch **o = calloc(*n + 1, 4); int k = 0, cap = *n;
  for (int i = 0; i < *n; i++) {
    int from = k;
    if (g[i]) {
      FindW d; void *h = FindFirstFileW(v[i], &d);
      wch *cut = v[i] + wcslen(v[i]); while (cut > v[i] && cut[-1] != '\\' && cut[-1] != '/' && cut[-1] != ':') cut--;
      if (h != (void *)-1) {
        do {
          if (d.name[0] == '.' && (!d.name[1] || d.name[1] == '.' && !d.name[2])) continue;
          if (k + *n - i >= cap) { cap = cap * 2 + 16; o = realloc(o, 4 * cap + 4); }
          u32 m = cut - v[i]; o[k] = malloc(2 * (m + wcslen(d.name) + 1)); memcpy(o[k], v[i], 2 * m); wcscpy(o[k++] + m, d.name);
        } while (FindNextFileW(h, &d));
        FindClose(h);
      }
    }
    if (k == from) { if (k + *n - i >= cap) { cap = cap * 2 + 16; o = realloc(o, 4 * cap + 4); } o[k++] = v[i]; }
  }
  o[k] = NULL; *n = k;
  return o;
}
static wch **raw_v; static int raw_n; static u8 *raw_g;
static void args(int expand) {
  int n = raw_n;
  __wargv = expand ? glob(raw_v, &n, raw_g) : raw_v;
  __argc = n;
  __argv = calloc(n + 1, 4);
  for (int i = 0; i < n; i++) { u32 k = wcslen(__wargv[i]); __argv[i] = malloc(k + 1); for (u32 j = 0; j <= k; j++) __argv[i][j] = __wargv[i][j] < 256 ? __wargv[i][j] : '?'; }
}
X int __getmainargs(int *c, char ***v, char ***e, int g, int *si) { args(g); *c = __argc; *v = __argv; *e = _environ; if (si) new_mode = *si; return 0; }
X int __wgetmainargs(int *c, wch ***v, wch ***e, int g, int *si) { args(g); *c = __argc; *v = __wargv; *e = _wenviron; if (si) new_mode = *si; return 0; }

// ---- C++ 표준 예외와 type_info. 이름은 msvcrt.def에서 붙인다 ----

typedef struct { void **vt; char *what; int own; } Exc;
#define THIS __attribute__((thiscall))
static const char *THIS exc_what(Exc *e) { return e->what ? e->what : "Unknown exception"; }
void THIS exc_dtor(Exc *e) { if (e->own) free(e->what); }
static void *THIS exc_del(Exc *e, int f) { exc_dtor(e); if (f & 1) free(e); return e; }
void *exc_vt[] = {exc_del, exc_what};
Exc *THIS exc_ctor0(Exc *e) { e->vt = exc_vt; e->what = NULL; e->own = 0; return e; }
Exc *THIS exc_ctor1(Exc *e, char *const *s) { e->vt = exc_vt; e->what = *s ? _strdup(*s) : NULL; e->own = *s != NULL; return e; }
Exc *THIS exc_ctor2(Exc *e, char *const *s, int n) { e->vt = exc_vt; e->what = *s; e->own = 0; return e; }
Exc *THIS exc_copy(Exc *e, const Exc *o) { e->vt = exc_vt; e->what = o->own && o->what ? _strdup(o->what) : o->what; e->own = o->own; return e; }
Exc *THIS exc_set(Exc *e, const Exc *o) { if (e != o) { exc_dtor(e); exc_copy(e, o); } return e; }
const char *THIS exc_what_x(Exc *e) { return exc_what(e); }
X void __std_exception_copy(const struct { char *what; u8 own; } *a, struct { char *what; u8 own; } *b) { b->what = a->own && a->what ? _strdup(a->what) : a->what; b->own = a->own; }
X void __std_exception_destroy(struct { char *what; u8 own; } *a) { if (a->own) free(a->what); a->what = NULL; a->own = 0; }
X int __std_type_info_compare(const char *a, const char *b) { return a == b ? 0 : strcmp(a + 5, b + 5); }
X u32 __std_type_info_hash(const char *a) { u32 h = 2166136261u; for (a += 5; *a; a++) h = (h ^ (u8)*a) * 16777619u; return h; }
X void __std_type_info_destroy_list(void *l) {}
typedef struct { void *vt; char *name; char raw[1]; } TypeInfo;
void THIS ti_dtor(TypeInfo *t) {}
static void *THIS ti_del(TypeInfo *t, int f) { return t; }
void *ti_vt[] = {ti_del};
int THIS ti_eq(TypeInfo *a, TypeInfo *b) { return !strcmp(a->raw + 1, b->raw + 1); }
int THIS ti_ne(TypeInfo *a, TypeInfo *b) { return !ti_eq(a, b); }
const char *THIS ti_raw(TypeInfo *a) { return a->raw; }
void *cxx_new(u32 n) { for (;;) { void *p = HeapAlloc(NULL, 0, n); if (p || !_callnewh(n)) return p; } }
void cxx_delete(void *p) { free(p); }
// dynamic_cast와 typeid. 컴파일러가 클래스마다 심어 둔 족보를 따라간다.
typedef struct { TypeInfo *type; u32 n; int md, pd, vd; u32 attr; } Base;
typedef struct { u32 sig, attr, n; Base **list; } Tree;
typedef struct { u32 sig, off, cd; TypeInfo *type; Tree *tree; } Loc;
static Loc *loc_of(void *o) { return (*(Loc ***)o)[-1]; }
X void *__RTtypeid(void *o) { return o ? loc_of(o)->type : NULL; }
X void *__RTCastToVoid(void *o) { return o ? (char *)o - loc_of(o)->off : NULL; }
X void *__RTDynamicCast(void *o, int off, TypeInfo *from, TypeInfo *to, int ref) {
  if (!o) return NULL;
  Loc *l = loc_of(o);
  char *whole = (char *)o - l->off - (l->cd ? *(int *)((char *)o - l->cd) : 0);
  for (u32 i = 0; i < l->tree->n; i++) {
    Base *b = l->tree->list[i];
    if (!strcmp(b->type->raw, to->raw) && !(b->attr & 1)) { char *q = whole; if (b->pd >= 0) { q += b->pd; q += *(int *)(*(char **)q + b->vd); } return q + b->md; }
  }
  return NULL;
}
#include "crt_eh.h"
#include "crt_more.h"
#include "crt_loc.h"

int STD DllMain(void *h, u32 why, void *r) {
  if (why != 1) return 1;
  start_tick = GetTickCount();
  slot = TlsAlloc();
  for (int i = 0; i < 48; i++) InitializeCriticalSection(locks[i]);
  ctype_init();
  io_init();
  _acmdln = GetCommandLineA();
  _wcmdln = GetCommandLineW();
  u32 n = wcslen(_wcmdln);
  raw_v = calloc(n / 2 + 3, 4); raw_g = calloc(n / 2 + 3, 1);
  raw_n = split_w(_wcmdln, raw_v, malloc(4 * n + 8), raw_g);
  args(0);
  _pgmptr = __argv[0]; _wpgmptr = __wargv[0];
  env_load();
  __initenv = _environ; __winitenv = _wenviron;
  return 1;
}
