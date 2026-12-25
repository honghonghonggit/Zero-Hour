// 가짜 PC 안에서 도는 C 라이브러리. x86 DLL로 컴파일해 진짜 msvcrt.dll 자리에 넣는다.
// 표준 헤더를 쓰지 않고 kernel32만 부른다. qsort나 atexit처럼 프로그램을 되부르는 일이 특별한 처리 없이 된다.
typedef unsigned char u8;
typedef unsigned short wch;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long i64;
typedef __builtin_va_list va_list;
#define va_arg __builtin_va_arg
#define va_start __builtin_va_start
#define va_end __builtin_va_end
#define K __declspec(dllimport) __stdcall
#define X __declspec(dllexport)
#define NULL ((void *)0)

int K WriteFile(void *, const void *, u32, u32 *, void *);
int K ReadFile(void *, void *, u32, u32 *, void *);
void *K CreateFileA(const char *, u32, u32, void *, u32, u32, void *);
void *K CreateFileW(const wch *, u32, u32, void *, u32, u32, void *);
int K CloseHandle(void *);
u32 K SetFilePointer(void *, int, int *, u32);
int K DeleteFileA(const char *);
int K MoveFileA(const char *, const char *);
void K ExitProcess(u32) __attribute__((noreturn));
void *K HeapAlloc(void *, u32, u32);
void *K HeapReAlloc(void *, u32, void *, u32);
int K HeapFree(void *, u32, void *);
u32 K HeapSize(void *, u32, void *);
void *K GetStdHandle(int);
char *K GetCommandLineA(void);
wch *K GetCommandLineW(void);
char *K GetEnvironmentStringsA(void);
void K GetSystemTimeAsFileTime(u64 *);
u32 K GetTickCount(void);
u32 K GetLastError(void);
void K Sleep(u32);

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
static int low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
STR(char, u8, strlen, strcpy, strncpy, strcat, strcmp, strncmp, _stricmp, _strnicmp, strchr, strrchr, strstr)
STR(wch, wch, wcslen, wcscpy, wcsncpy, wcscat, wcscmp, wcsncmp, _wcsicmp, _wcsnicmp, wcschr, wcsrchr, wcsstr)
X char *strncat(char *d, const char *s, u32 n) { char *e = d + strlen(d); while (n-- && *s) *e++ = *s++; *e = 0; return d; }
X int toupper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
X int tolower(int c) { return low(c); }
X int isdigit(int c) { return c >= '0' && c <= '9'; }
X int isupper(int c) { return c >= 'A' && c <= 'Z'; }
X int islower(int c) { return c >= 'a' && c <= 'z'; }
X int isalpha(int c) { return isupper(c) || islower(c); }
X int isalnum(int c) { return isalpha(c) || isdigit(c); }
X int isspace(int c) { return c == ' ' || (c >= 9 && c <= 13); }
X int isxdigit(int c) { return isdigit(c) || (low(c) >= 'a' && low(c) <= 'f'); }
X int isprint(int c) { return c >= 32 && c < 127; }
X int ispunct(int c) { return isprint(c) && c != ' ' && !isalnum(c); }
X int iscntrl(int c) { return (c >= 0 && c < 32) || c == 127; }
X char *_strlwr(char *s) { for (char *p = s; *p; p++) *p = low(*p); return s; }
X char *_strupr(char *s) { for (char *p = s; *p; p++) *p = toupper(*p); return s; }
X u32 strspn(const char *s, const char *k) { u32 n = 0; while (s[n] && strchr(k, s[n])) n++; return n; }
X u32 strcspn(const char *s, const char *k) { u32 n = 0; while (s[n] && !strchr(k, s[n])) n++; return n; }
X char *strpbrk(const char *s, const char *k) { s += strcspn(s, k); return *s ? (char *)s : NULL; }
static char *tok_at;
X char *strtok(char *s, const char *k) {
  if (!s) s = tok_at;
  if (!s) return NULL;
  s += strspn(s, k);
  if (!*s) return tok_at = NULL;
  char *e = s + strcspn(s, k);
  tok_at = *e ? (*e = 0, e + 1) : NULL;
  return s;
}

// ---- 힙 ----

static int err_no;
X int *_errno(void) { return &err_no; }
X void *malloc(u32 n) { void *p = HeapAlloc(NULL, 0, n); if (!p) err_no = 12; return p; }
X void free(void *p) { if (p) HeapFree(NULL, 0, p); }
X void *calloc(u32 a, u32 b) {
  u64 n = (u64)a * b;
  if (n >> 32) return NULL;
  return HeapAlloc(NULL, 8, (u32)n);
}
X void *realloc(void *p, u32 n) {
  if (!p) return malloc(n);
  if (!n) { free(p); return NULL; }
  return HeapReAlloc(NULL, 0, p, n);
}
X u32 _msize(void *p) { return HeapSize(NULL, 0, p); }
X char *_strdup(const char *s) { char *p = malloc(strlen(s) + 1); return p ? strcpy(p, s) : p; }
X wch *_wcsdup(const wch *s) { wch *p = malloc(2 * wcslen(s) + 2); return p ? wcscpy(p, s) : p; }

// ---- 파일. 모아 쓰지 않고 바로 kernel32로 넘긴다 ----

typedef struct { void *h; int kind, eof, err, back, text, pad[2]; } FILE; // 진짜와 같은 32바이트
X FILE _iob[20] = {{(void *)-10, 1, 0, 0, -1, 1}, {(void *)-11, 1, 0, 0, -1, 1}, {(void *)-12, 1, 0, 0, -1, 1}};
X FILE *__iob_func(void) { return _iob; }
static void *hof(FILE *f) { return f->kind == 1 ? GetStdHandle((int)f->h) : f->h; }
static u32 raw_write(FILE *f, const char *p, u32 n) {
  u32 w = 0;
  if (!WriteFile(hof(f), p, n, &w, NULL)) f->err = 1;
  return w;
}
static void put(FILE *f, const char *p, u32 n) {
  if (!f->text) { raw_write(f, p, n); return; }
  // 글자 방식에서는 줄바꿈이 두 글자가 된다.
  u32 a = 0;
  for (u32 i = 0; i < n; i++)
    if (p[i] == '\n') { if (i > a) raw_write(f, p + a, i - a); raw_write(f, "\r\n", 2); a = i + 1; }
  if (n > a) raw_write(f, p + a, n - a);
}
X u32 fwrite(const void *p, u32 s, u32 n, FILE *f) { if (!s || !n) return 0; put(f, p, s * n); return f->err ? 0 : n; }
static FILE *open_with(void *h, u32 append, u32 text) {
  if (h == (void *)-1) { err_no = GetLastError() == 5 ? 13 : 2; return NULL; }
  FILE *f = calloc(1, sizeof *f);
  f->h = h; f->kind = 2; f->back = -1; f->text = text;
  if (append) SetFilePointer(h, 0, NULL, 2);
  return f;
}
static u32 mode(char m, int plus, u32 *how) {
  *how = m == 'r' ? 3 : m == 'w' ? 2 : 4;
  return plus ? 0xC0000000u : m == 'r' ? 0x80000000u : 0x40000000u;
}
X FILE *fopen(const char *p, const char *m) {
  u32 how, acc = mode(*m, strchr(m, '+') != NULL, &how);
  return open_with(CreateFileA(p, acc, 3, NULL, how, 0x80, NULL), *m == 'a', !strchr(m, 'b'));
}
X FILE *_wfopen(const wch *p, const wch *m) {
  u32 how, acc = mode((char)*m, wcschr(m, '+') != NULL, &how);
  return open_with(CreateFileW(p, acc, 3, NULL, how, 0x80, NULL), *m == 'a', !wcschr(m, 'b'));
}
X int fflush(FILE *f) { return 0; }
X int fclose(FILE *f) { if (f->kind == 2) { CloseHandle(f->h); free(f); } return 0; }
X int feof(FILE *f) { return f->eof; }
X int ferror(FILE *f) { return f->err; }
X void clearerr(FILE *f) { f->eof = f->err = 0; }
X int _fileno(FILE *f) { return f->kind == 1 ? f - _iob : 3; }
X int _isatty(int f) { return 0; }
X int setvbuf(FILE *f, char *b, int m, u32 n) { return 0; }
X void setbuf(FILE *f, char *b) {}
X int _setmode(int fd, int m) { int o = _iob[fd].text ? 0x4000 : 0x8000; if (fd < 3) _iob[fd].text = m != 0x8000; return o; }
static int raw_get(FILE *f) { u8 c; u32 n = 0; if (!ReadFile(hof(f), &c, 1, &n, NULL)) f->err = 1; return n ? c : -1; }
X int fgetc(FILE *f) {
  int c = f->back;
  if (c >= 0) { f->back = -1; return c; }
  c = raw_get(f);
  if (f->text && c == '\r') { int d = raw_get(f); if (d == '\n') return d; f->back = d; }
  if (c < 0 || (f->text && c == 26)) { f->eof = 1; return -1; }
  return c;
}
X int getc(FILE *f) { return fgetc(f); }
X int getchar(void) { return fgetc(_iob); }
X int ungetc(int c, FILE *f) { if (c < 0) return c; f->back = (u8)c; f->eof = 0; return c; }
X u32 fread(void *p, u32 s, u32 n, FILE *f) {
  u32 want = s * n, got = 0;
  if (!want) return 0;
  if (f->text) {
    for (int c; got < want && (c = fgetc(f)) >= 0;) ((u8 *)p)[got++] = c;
  } else {
    if (f->back >= 0) { *(u8 *)p = f->back; f->back = -1; got = 1; }
    u32 r = 0;
    if (!ReadFile(hof(f), (u8 *)p + got, want - got, &r, NULL)) f->err = 1;
    got += r;
    if (got < want) f->eof = 1;
  }
  return got / s;
}
X char *fgets(char *s, int n, FILE *f) {
  int i = 0, c;
  while (i < n - 1 && (c = fgetc(f)) >= 0) { s[i++] = c; if (c == '\n') break; }
  if (!i) return NULL;
  s[i] = 0;
  return s;
}
X int fseek(FILE *f, int o, int how) {
  f->back = -1; f->eof = 0;
  return SetFilePointer(f->h, o, NULL, how) == ~0u && GetLastError() ? -1 : 0;
}
X int ftell(FILE *f) { return SetFilePointer(f->h, 0, NULL, 1) - (f->back >= 0); }
X void rewind(FILE *f) { fseek(f, 0, 0); f->err = 0; }
X int fputc(int c, FILE *f) { char b = c; put(f, &b, 1); return (u8)c; }
X int putc(int c, FILE *f) { return fputc(c, f); }
X int putchar(int c) { return fputc(c, _iob + 1); }
X int fputs(const char *s, FILE *f) { put(f, s, strlen(s)); return 0; }
X int puts(const char *s) { fputs(s, _iob + 1); return fputc('\n', _iob + 1), 0; }
X int remove(const char *p) { if (DeleteFileA(p)) return 0; err_no = 2; return -1; }
X int rename(const char *a, const char *b) { if (MoveFileA(a, b)) return 0; err_no = 2; return -1; }

// ---- 숫자를 글자로 ----

typedef struct { char *b; u32 cap, n; FILE *f; char q[128]; u32 qn; } Out;
static void flush(Out *o) { if (o->f && o->qn) put(o->f, o->q, o->qn); o->qn = 0; }
static void out(Out *o, char c) {
  if (o->f) { o->q[o->qn++] = c; if (o->qn == sizeof o->q) flush(o); }
  else if (o->n < o->cap) o->b[o->n] = c;
  o->n++;
}
// 실수를 십진수로. 큰 정수 계산으로 한 자리도 틀리지 않게 한다. d에 자릿수를, 지수를 돌려준다(값 = 0.d1d2… × 10^지수).
static u32 big[120];
static int digits(double v, char *d, int *count) {
  u64 b = *(u64 *)&v, m = b & ((1ull << 52) - 1);
  int e = b >> 52 & 0x7ff;
  if (e) m |= 1ull << 52; else e = 1;
  e -= 1075;
  if (!m) { d[0] = 0; *count = 0; return 0; }
  int n = 0, point = 0;
  for (u64 t = m; t; t /= 1000000000) big[n++] = t % 1000000000;
  for (int i = 0; i < e; i++) {
    u32 c = 0;
    for (int j = 0; j < n; j++) { u32 x = big[j] * 2 + c; c = x >= 1000000000; big[j] = c ? x - 1000000000 : x; }
    if (c) big[n++] = c;
  }
  // 2로 나누는 대신 5를 곱하고 소수점을 한 자리씩 옮긴다.
  for (int i = 0; i < -e; i++) {
    u32 c = 0;
    for (int j = 0; j < n; j++) { u64 x = (u64)big[j] * 5 + c; c = x / 1000000000; big[j] = x % 1000000000; }
    if (c) big[n++] = c;
    point++;
  }
  int k = 0;
  for (int i = n - 1; i >= 0; i--) {
    char t[9];
    u32 x = big[i];
    for (int j = 8; j >= 0; j--) t[j] = x % 10, x /= 10;
    for (int j = 0; j < 9; j++) if (k || t[j]) d[k++] = t[j];
  }
  *count = k;
  return k - point;
}
// 앞의 keep자리만 남기고 반올림한다. 자리가 하나 늘면 1을 돌려준다.
static int round_at(char *d, int *n, int keep) {
  if (keep >= *n) return 0;
  if (keep < 0) { *n = 0; return 0; }
  int up = d[keep] >= 5;
  *n = keep;
  if (!up) return 0;
  int i = keep - 1;
  while (i >= 0 && d[i] == 9) d[i--] = 0;
  if (i >= 0) { d[i]++; return 0; }
  for (i = keep; i > 0; i--) d[i] = d[i - 1];
  d[0] = 1;
  *n = keep + 1;
  return 1;
}
static char dbuf[1100];
static int fmt_float(char *s, double v, int prec, char c, int alt) {
  u64 b = *(u64 *)&v;
  char *p = s;
  int n, lc = low(c);
  if ((b >> 52 & 0x7ff) == 0x7ff) {
    const char *t = b << 12 ? (b >> 63 && !(b << 13) ? "1.#IND" : "1.#QNAN") : "1.#INF";
    u32 k = 0;
    while (t[k]) *p++ = t[k++];
    return p - s;
  }
  if (prec < 0) prec = 6;
  int e = digits(v, dbuf, &n);
  if (lc == 'g') {
    if (!prec) prec = 1;
    int e2 = e;
    if (n) e2 += round_at(dbuf, &n, prec);
    else e2 = 1;
    int sci = e2 - 1 < -4 || e2 - 1 >= prec;
    if (!alt) while (n && !dbuf[n - 1]) n--;
    if (sci) {
      lc = 'e'; prec = alt ? prec - 1 : n ? n - 1 : 0;
    } else {
      lc = 'f'; prec = alt ? prec - e2 : n > e2 ? n - e2 : 0;
    }
    e = e2;
    if (!n) e = 1;
  }
  if (lc == 'e') {
    e += round_at(dbuf, &n, prec + 1);
    *p++ = '0' + (n ? dbuf[0] : 0);
    if (prec || alt) *p++ = '.';
    for (int i = 1; i <= prec; i++) *p++ = '0' + (i < n ? dbuf[i] : 0);
    int x = n ? e - 1 : 0;
    *p++ = c == 'g' || c == 'e' ? 'e' : 'E';
    *p++ = x < 0 ? '-' : '+';
    if (x < 0) x = -x;
    *p++ = '0' + x / 100; *p++ = '0' + x / 10 % 10; *p++ = '0' + x % 10; // 옛 msvcrt는 지수를 세 자리로 쓴다
    return p - s;
  }
  e += round_at(dbuf, &n, e + prec);
  if (e <= 0) *p++ = '0';
  for (int i = 0; i < e; i++) *p++ = '0' + (i < n ? dbuf[i] : 0);
  if (prec || alt) *p++ = '.';
  for (int i = e; i < e + prec; i++) *p++ = '0' + (i >= 0 && i < n ? dbuf[i] : 0);
  return p - s;
}
static char fbuf[1500];
// wide: 서식 글자가 두 바이트인가. %s의 뜻도 함께 바뀐다.
static void format(Out *o, const void *fmt, int wide, va_list ap) {
#define AT(i) (wide ? ((const wch *)fmt)[i] : ((const u8 *)fmt)[i])
  for (u32 i = 0; AT(i); i++) {
    int c = AT(i);
    if (c != '%') { out(o, c); continue; }
    int left = 0, plus = 0, space = 0, alt = 0, zero = 0, w = 0, prec = -1, sz = 4;
    for (;; ) {
      c = AT(++i);
      if (c == '-') left = 1; else if (c == '+') plus = 1; else if (c == ' ') space = 1; else if (c == '#') alt = 1; else if (c == '0') zero = 1; else break;
    }
    if (c == '*') { w = va_arg(ap, int); if (w < 0) left = 1, w = -w; c = AT(++i); }
    else while (isdigit(c)) w = w * 10 + c - '0', c = AT(++i);
    if (c == '.') {
      prec = 0; c = AT(++i);
      if (c == '*') { prec = va_arg(ap, int); c = AT(++i); }
      else while (isdigit(c)) prec = prec * 10 + c - '0', c = AT(++i);
    }
    int str_wide = wide;
    for (;; c = AT(++i)) {
      if (c == 'h') sz = sz == 2 ? 1 : 2, str_wide = 0;
      else if (c == 'l') sz = sz == 5 ? 8 : 5, str_wide = 1;
      else if (c == 'w') str_wide = 1;
      else if (c == 'I' && AT(i + 1) == '6' && AT(i + 2) == '4') sz = 8, i += 2;
      else if (c == 'I' && AT(i + 1) == '3' && AT(i + 2) == '2') i += 2;
      else if (c == 'z' || c == 't' || c == 'j' || c == 'L' || c == 'q') sz = c == 'q' ? 8 : sz;
      else break;
    }
    if (!c) break;
    if (sz == 5) sz = 4;
    char sign = 0;
    const void *s = NULL;
    int n = 0, zeros = 0, sw = 0;
    const char *pre = "";
    u64 v = 0;
    switch (c) {
    case '%': out(o, '%'); continue;
    case 'n': *va_arg(ap, int *) = o->n; continue;
    case 'c': case 'C': fbuf[0] = va_arg(ap, int); s = fbuf; n = 1; zero = 0; break;
    case 'S': str_wide = !wide; // 아래로 이어짐
    case 's':
      s = va_arg(ap, void *); sw = str_wide;
      if (!s) s = "(null)", sw = 0;
      while ((prec < 0 || n < prec) && (sw ? ((wch *)s)[n] : ((char *)s)[n])) n++;
      break;
    case 'd': case 'i': {
      i64 x = sz == 8 ? va_arg(ap, i64) : va_arg(ap, int);
      if (sz == 2) x = (short)x; if (sz == 1) x = (signed char)x;
      sign = x < 0 ? '-' : plus ? '+' : space ? ' ' : 0;
      v = x < 0 ? -(u64)x : x;
      goto num; }
    case 'p': prec = 8; c = 'X'; v = va_arg(ap, u32); goto num;
    case 'u': case 'x': case 'X': case 'o':
      v = sz == 8 ? va_arg(ap, u64) : va_arg(ap, u32);
      if (sz == 2) v = (wch)v; if (sz == 1) v = (u8)v;
      if (alt && v && low(c) == 'x') pre = c == 'x' ? "0x" : "0X";
      if (alt && c == 'o') pre = "0";
    num: {
      u32 base = c == 'o' ? 8 : low(c) == 'x' ? 16 : 10;
      char *e = fbuf + 80, *p = e;
      do { u32 d = v % base; *--p = d < 10 ? '0' + d : (c == 'x' ? 'a' : 'A') + d - 10; v /= base; } while (v);
      n = e - p; s = p;
      if (!prec && n == 1 && *p == '0') n = 0;
      if (prec > n) zeros = prec - n;
      if (prec >= 0) zero = 0;
      break; }
    case 'f': case 'e': case 'E': case 'g': case 'G': {
      double x = va_arg(ap, double);
      sign = *(u64 *)&x >> 63 ? '-' : plus ? '+' : space ? ' ' : 0;
      if (prec > 1000) prec = 1000;
      n = fmt_float(fbuf, x, prec, c, alt); s = fbuf;
      break; }
    default: out(o, c); continue;
    }
    int pl = strlen(pre), pad = w - n - zeros - pl - !!sign;
    if (zero && !left && pad > 0) zeros += pad, pad = 0;
    if (!left) while (pad-- > 0) out(o, ' ');
    if (sign) out(o, sign);
    for (int j = 0; j < pl; j++) out(o, pre[j]);
    while (zeros--) out(o, '0');
    for (int j = 0; j < n; j++) out(o, sw ? ((wch *)s)[j] : ((char *)s)[j]);
    if (left) while (pad-- > 0) out(o, ' ');
  }
}
X int vfprintf(FILE *f, const char *m, va_list a) { Out o = {.f = f}; format(&o, m, 0, a); flush(&o); return o.n; }
X int fprintf(FILE *f, const char *m, ...) { va_list a; va_start(a, m); return vfprintf(f, m, a); }
X int printf(const char *m, ...) { va_list a; va_start(a, m); return vfprintf(_iob + 1, m, a); }
X int vprintf(const char *m, va_list a) { return vfprintf(_iob + 1, m, a); }
X int _vsnprintf(char *b, u32 cap, const char *m, va_list a) { Out o = {b, cap}; format(&o, m, 0, a); if (o.n < cap) b[o.n] = 0; return o.n > cap ? -1 : (int)o.n; }
X int _snprintf(char *b, u32 cap, const char *m, ...) { va_list a; va_start(a, m); return _vsnprintf(b, cap, m, a); }
X int vsprintf(char *b, const char *m, va_list a) { return _vsnprintf(b, 0x7fffffff, m, a); }
X int sprintf(char *b, const char *m, ...) { va_list a; va_start(a, m); return vsprintf(b, m, a); }
X int fwprintf(FILE *f, const wch *m, ...) { va_list a; va_start(a, m); Out o = {.f = f}; format(&o, m, 1, a); flush(&o); return o.n; }
X int wprintf(const wch *m, ...) { va_list a; va_start(a, m); Out o = {.f = _iob + 1}; format(&o, m, 1, a); flush(&o); return o.n; }

// ---- 글자를 숫자로 ----

X u32 strtoul(const char *s, char **end, int base) {
  const char *p = s;
  while (isspace((u8)*p)) p++;
  int neg = *p == '-', any = 0, over = 0;
  if (*p == '-' || *p == '+') p++;
  if ((!base || base == 16) && *p == '0' && low(p[1]) == 'x' && isxdigit((u8)p[2])) p += 2, base = 16;
  if (!base) base = *p == '0' ? 8 : 10;
  u32 v = 0;
  for (;; p++, any = 1) {
    int d = isdigit((u8)*p) ? *p - '0' : isalpha((u8)*p) ? low(*p) - 'a' + 10 : 99;
    if (d >= base) break;
    u64 x = (u64)v * base + d;
    if (x >> 32) over = 1;
    v = x;
  }
  if (end) *end = (char *)(any ? p : s);
  if (over) { err_no = 34; return ~0u; }
  return neg ? -v : v;
}
X int strtol(const char *s, char **end, int base) {
  const char *p = s;
  while (isspace((u8)*p)) p++;
  int neg = *p == '-';
  u32 v = strtoul(s, end, base);
  if (neg && (int)v > 0) { err_no = 34; return 0x80000000; }
  if (!neg && (int)v < 0) { err_no = 34; return 0x7fffffff; }
  return v;
}
X int atoi(const char *s) { return strtol(s, NULL, 10); }
X int atol(const char *s) { return strtol(s, NULL, 10); }
X double strtod(const char *s, char **end) {
  const char *p = s;
  while (isspace((u8)*p)) p++;
  int neg = *p == '-', any = 0, e = 0;
  if (*p == '-' || *p == '+') p++;
  long double v = 0, k = 1;
  for (; isdigit((u8)*p); p++, any = 1) v = v * 10 + (*p - '0');
  if (*p == '.') for (p++; isdigit((u8)*p); p++, any = 1) v = v * 10 + (*p - '0'), e--;
  if (any && low(*p) == 'e') { char *q; int x = strtol(p + 1, &q, 10); if (q != p + 1) e += x, p = q; }
  for (int n = e < 0 ? -e : e; n > 0 && k < 1e308L; n--) k *= 10;
  v = e < 0 ? v / k : v * k;
  if (end) *end = (char *)(any ? p : s);
  return neg ? -v : v;
}
X double atof(const char *s) { return strtod(s, NULL); }
X char *_itoa(int v, char *b, int base) {
  char t[40], *p = t + 39, *r = b;
  u32 x = base == 10 && v < 0 ? -v : v;
  *p = 0;
  do *--p = "0123456789abcdefghijklmnopqrstuvwxyz"[x % base]; while (x /= base);
  if (base == 10 && v < 0) *b++ = '-';
  strcpy(b, p);
  return r;
}
static int scan(const char *s, const char *m, va_list a) {
  const char *s0 = s;
  int got = 0;
  for (; *m; m++) {
    if (isspace((u8)*m)) { while (isspace((u8)*s)) s++; continue; }
    if (*m != '%') { if (*s != *m) return got; s++; continue; }
    int skip = 0, w = 0, l = 0, h = 0;
    if (*++m == '*') skip = 1, m++;
    while (isdigit((u8)*m)) w = w * 10 + *m++ - '0';
    while (*m == 'l' || *m == 'h') *m == 'l' ? l++ : h++, m++;
    if (*m == 'n') { *va_arg(a, int *) = s - s0; continue; }
    if (*m == '%') { if (*s++ != '%') return got; continue; }
    if (*m != 'c' && *m != '[') while (isspace((u8)*s)) s++;
    if (!*s) return got ? got : -1;
    if (*m == 'c') { char *d = skip ? NULL : va_arg(a, char *); if (!w) w = 1; while (w-- && *s) { if (d) *d++ = *s; s++; } got += !skip; continue; }
    if (*m == 's') { char *d = skip ? NULL : va_arg(a, char *); if (!w) w = ~0u >> 1; while (w-- && *s && !isspace((u8)*s)) { if (d) *d++ = *s; s++; } if (d) *d = 0; got += !skip; continue; }
    char t[64], *e;
    int n = 0;
    if (!w || w > 63) w = 63;
    while (n < w && s[n]) { t[n] = s[n]; n++; }
    t[n] = 0;
    if (*m == 'f' || *m == 'g' || *m == 'e') {
      double v = strtod(t, &e);
      if (e == t) return got;
      if (!skip) { if (l) *va_arg(a, double *) = v; else *va_arg(a, float *) = v; }
    } else {
      u32 v = *m == 'd' ? strtol(t, &e, 10) : strtoul(t, &e, *m == 'x' || *m == 'X' ? 16 : *m == 'i' ? 0 : *m == 'o' ? 8 : 10);
      if (e == t) return got;
      if (!skip) { void *d = va_arg(a, void *); if (h == 1) *(wch *)d = v; else if (h) *(u8 *)d = v; else if (l > 1) *(u64 *)d = *m == 'd' ? (i64)(int)v : v; else *(u32 *)d = v; }
    }
    s += e - t;
    got += !skip;
  }
  return got;
}
X int sscanf(const char *s, const char *m, ...) { va_list a; va_start(a, m); return scan(s, m, a); }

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
static u32 seed = 1;
X void srand(u32 s) { seed = s; }
X int rand(void) { return (seed = seed * 214013 + 2531011) >> 16 & 0x7fff; } // 진짜 msvcrt와 같은 식
X int abs(int v) { return v < 0 ? -v : v; }
X int labs(int v) { return abs(v); }
X int _time32(int *p) { u64 t; GetSystemTimeAsFileTime(&t); int v = t / 10000000 - 11644473600ull; if (p) *p = v; return v; }
X int time(int *p) { return _time32(p); }
X i64 _time64(i64 *p) { i64 v = _time32(NULL); if (p) *p = v; return v; }
X int clock(void) { return GetTickCount() - 3600000; }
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

// ---- 시작과 끝 ----

X char *_acmdln;
X wch *_wcmdln;
X int _fmode, _commode, __argc, __mb_cur_max = 1, _adjust_fdiv;
X char **__argv, **_environ, **__initenv;
X wch **__winitenv;
X int *__p__fmode(void) { return &_fmode; }
X int *__p__commode(void) { return &_commode; }
X char **__p__acmdln(void) { return &_acmdln; }
X char ***__p__environ(void) { return &_environ; }
X int *__p___argc(void) { return &__argc; }
X char ***__p___argv(void) { return &__argv; }
X int ___mb_cur_max_func(void) { return 1; }
X u32 ___lc_codepage_func(void) { return 1252; }
X void __set_app_type(int t) {}
X void __setusermatherr(void *f) {}
X void __lconv_init(void) {}
static char dot[] = ".", none[] = "";
static struct { char *s[10]; char c[8]; } lc = {{dot, none, none, none, none, none, none, none, none, none}, {127, 127, 127, 127, 127, 127, 127, 127}};
X void *localeconv(void) { return &lc; }
X char *setlocale(int c, const char *s) { return "C"; }
X u32 _controlfp(u32 a, u32 b) { return 0x9001f; }
X void _fpreset(void) { __asm__ volatile("fninit\n push $0x27f\n fldcw (%%esp)\n pop %%eax" : : : "eax"); }
X int _configthreadlocale(int t) { return 2; }
X int _set_new_mode(int m) { return 0; }
X void _lock(int n) {}
X void _unlock(int n) {}
X char *getenv(const char *k) {
  u32 n = strlen(k);
  for (char **e = _environ; *e; e++) if (!_strnicmp(*e, k, n) && (*e)[n] == '=') return *e + n + 1;
  return NULL;
}
X char *strerror(int e) { return e == 2 ? "No such file or directory" : e == 13 ? "Permission denied" : e == 12 ? "Not enough space" : e ? "Unknown error" : "No error"; }
X void perror(const char *s) { fprintf(_iob + 2, "%s: %s\n", s, strerror(err_no)); }
static void (*at[64])(void);
static int atn;
X int atexit(void (*f)(void)) { if (atn == 64) return -1; at[atn++] = f; return 0; }
X void *_onexit(void *f) { return atexit(f) ? NULL : f; }
X void *__dllonexit(void *f, void *a, void *b) { return _onexit(f); }
X void _cexit(void) { while (atn) at[--atn](); }
X void _c_exit(void) {}
X void _exit(int c) { ExitProcess(c); }
X void exit(int c) { _cexit(); ExitProcess(c); }
X void abort(void) { fputs("\nabnormal program termination\n", _iob + 2); ExitProcess(3); }
X void _amsg_exit(int n) { fprintf(_iob + 2, "runtime error %d\n", n); ExitProcess(255); }
X void _assert(const char *e, const char *f, int l) { fprintf(_iob + 2, "Assertion failed: %s, file %s, line %d\n", e, f, l); abort(); }
X void _initterm(void (**a)(void), void (**b)(void)) { for (; a < b; a++) if (*a) (*a)(); }
X int _initterm_e(int (**a)(void), int (**b)(void)) { for (int r; a < b; a++) if (*a && (r = (*a)())) return r; return 0; }
X void *signal(int s, void *f) { return NULL; }
X int _callnewh(u32 n) { return 0; }
X void _purecall(void) { abort(); }
// 명령줄을 나눈다. 따옴표와 역슬래시 규칙은 윈도우의 것.
static int split(const char *s, char **v, char *b) {
  int n = 0;
  while (*s) {
    while (*s == ' ' || *s == '\t') s++;
    if (!*s) break;
    if (v) v[n] = b;
    n++;
    for (int q = 0; *s && (q || (*s != ' ' && *s != '\t'));) {
      int k = 0;
      while (*s == '\\') s++, k++;
      if (*s == '"') { for (int i = 0; i < k / 2; i++) *b++ = '\\'; if (k & 1) *b++ = '"'; else q = !q; s++; }
      else { while (k--) *b++ = '\\'; if (*s && (q || (*s != ' ' && *s != '\t'))) *b++ = *s++; }
    }
    *b++ = 0;
  }
  return n;
}
X int __getmainargs(int *c, char ***v, char ***e, int g, void *si) { *c = __argc; *v = __argv; *e = _environ; return 0; }

int __stdcall DllMain(void *h, u32 why, void *r) {
  if (why != 1) return 1;
  _acmdln = GetCommandLineA();
  _wcmdln = GetCommandLineW();
  char *b = malloc(strlen(_acmdln) * 2 + 4);
  __argv = calloc(strlen(_acmdln) / 2 + 3, 4);
  __argc = split(_acmdln, __argv, b);
  char *e = GetEnvironmentStringsA();
  int n = 0;
  for (char *p = e; *p; p += strlen(p) + 1) n++;
  _environ = __initenv = calloc(n + 1, 4);
  n = 0;
  for (char *p = e; *p; p += strlen(p) + 1) _environ[n++] = p;
  return 1;
}
// 두 바이트 글자를 쓰지 않는 코드 페이지(1252)라서 늘 아니라고 답한다.
X int _ismbblead(u32 c) { return 0; }
X int _ismbtrail(const u8 *s, const u8 *p) { return 0; }
X u8 *_mbsrchr(const u8 *s, u32 c) { return (u8 *)strrchr((const char *)s, c); }
X u8 *_mbschr(const u8 *s, u32 c) { return (u8 *)strchr((const char *)s, c); }
