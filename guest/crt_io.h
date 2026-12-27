// ---- 파일. 진짜 msvcrt와 같은 모양의 FILE을 쓴다. 프로그램에 박힌 getc와 putc가 이 칸들을 직접 만지기 때문이다 ----

typedef struct { char *ptr; int cnt; char *base; int flag, file, charbuf, bufsiz; char *tmp; } FILE;
#define F_READ 1
#define F_WRITE 2
#define F_NOBUF 4
#define F_MYBUF 8
#define F_EOF 16
#define F_ERR 32
#define F_RW 128
typedef struct { void *h; u8 flag, pipech; u8 pad[2]; int init; Crit cs; } Fd; // 36바이트(64비트는 56)
#define D_OPEN 1
#define D_EOF 2
#define D_PIPE 8
#define D_APPEND 32
#define D_DEV 64
#define D_TEXT 128
X Fd *__pioinfo[64]; // 32개씩 묶은 덩어리. 파이썬 2.7처럼 _msize로 한 덩어리의 크기를 재는 프로그램이 있어서 힙에 하나씩 받는다
#define FD(i) (__pioinfo[(i) >> 5][(i) & 31])
X Fd __badioinfo;
X FILE _iob[20] = {{.flag = F_READ, .file = 0}, {.flag = F_WRITE, .file = 1}, {.flag = F_WRITE | F_NOBUF, .file = 2}};
static FILE *more[236];
X int _nstream = 512;
X int _umaskval;
X i64 _ftelli64(FILE *f);
X int fclose(FILE *f);
X FILE *__iob_func(void) { return _iob; }
X FILE *__p__iob(void) { return _iob; }
X FILE *__acrt_iob_func(int i) { return _iob + i; }

// 윈도우 오류 번호를 C의 errno로
static int fail(void) {
  u32 e = GetLastError();
  *_errno() = e == 2 || e == 3 || e == 15 || e == 123 || e == 126 || e == 161 || e == 267 || e == 18 || e == 53 ? 2 : e == 5 || e == 19 || e == 32 || e == 33 || e == 108 ? 13 : e == 80 || e == 183 ? 17 : e == 6 ? 9 : e == 8 ? 12 : e == 109 ? 32 : e == 112 ? 28 : e == 145 ? 41 : e == 4 ? 24 : e >= 19 && e <= 36 ? 13 : 22;
  *__doserrno() = e;
  return -1;
}
static Fd *fd_of(int fd) { if ((u32)fd >= 256 || !(FD(fd).flag & D_OPEN)) { *_errno() = 9; return NULL; } return &FD(fd); }
static int fd_new(void *h, u32 fl) {
  u32 t = GetFileType(h) & 0x7fff;
  for (int i = 0; i < 256; i++)
    if (!(FD(i).flag & D_OPEN)) { FD(i).h = h; FD(i).pipech = 10; FD(i).flag = D_OPEN | fl | (t == 2 ? D_DEV : t == 3 ? D_PIPE : 0); return i; }
  *_errno() = 24;
  return -1;
}
X int _open_osfhandle(void *h, int fl) { return fd_new(h, (fl & 8 ? D_APPEND : 0) | (fl & 0x4000 ? D_TEXT : 0)); }
X void *_get_osfhandle(int fd) { Fd *f = fd_of(fd); return f ? f->h : (void *)-1; }
static int open_fd(void *path, int wide, int m, int share, int pm) {
  static const u32 acc[] = {0x80000000u, 0x40000000u, 0xC0000000u, 0};
  u32 how = m & 0x100 ? (m & 0x400 ? 1 : m & 0x200 ? 2 : 4) : m & 0x200 ? 5 : 3;
  u32 sh = share == 0x10 ? 0 : share == 0x20 ? 1 : share == 0x30 ? 2 : 3;
  u32 at = m & 0x100 && !(pm & 0x80 & ~_umaskval) ? 1 : 0x80;
  u32 fl = 0;
  if (m & 0x40) { fl |= 0x04000000; sh |= 4; }
  u32 a = acc[m & 3] | (m & 0x40 ? 0x10000 : 0);
  void *h = wide ? CreateFileW(path, a, sh, NULL, how, at | fl, NULL) : CreateFileA(path, a, sh, NULL, how, at | fl, NULL);
  if (h == (void *)-1) return fail();
  int text = m & 0x8000 ? 0 : m & 0x4000 ? 1 : _fmode != 0x8000;
  int fd = fd_new(h, (m & 8 ? D_APPEND : 0) | (text ? D_TEXT : 0));
  if (fd < 0) CloseHandle(h);
  else if (text && (m & 3) == 2 && !(FD(fd).flag & (D_DEV | D_PIPE))) {
    // 글자 방식으로 읽고 쓰려 열면 끝의 Ctrl+Z를 지운다
    char c; u32 n;
    if (SetFilePointer(h, -1, NULL, 2) != ~0u && ReadFile(h, &c, 1, &n, NULL) && n && c == 26) { SetFilePointer(h, -1, NULL, 2); SetEndOfFile(h); }
    SetFilePointer(h, 0, NULL, 0);
  }
  return fd;
}
X int _open(const char *p, int m, ...) { va_list a; va_start(a, m); return open_fd((void *)p, 0, m, 0x40, va_arg(a, int)); }
X int _wopen(const wch *p, int m, ...) { va_list a; va_start(a, m); return open_fd((void *)p, 1, m, 0x40, va_arg(a, int)); }
X int _sopen(const char *p, int m, int sh, ...) { va_list a; va_start(a, sh); return open_fd((void *)p, 0, m, sh, va_arg(a, int)); }
X int _wsopen(const wch *p, int m, int sh, ...) { va_list a; va_start(a, sh); return open_fd((void *)p, 1, m, sh, va_arg(a, int)); }
X int _sopen_s(int *fd, const char *p, int m, int sh, int pm) { *fd = open_fd((void *)p, 0, m, sh, pm); return *fd < 0 ? *_errno() : 0; }
X int _wsopen_s(int *fd, const wch *p, int m, int sh, int pm) { *fd = open_fd((void *)p, 1, m, sh, pm); return *fd < 0 ? *_errno() : 0; }
X int _creat(const char *p, int pm) { return open_fd((void *)p, 0, 0x302, 0x40, pm); }
X int _wcreat(const wch *p, int pm) { return open_fd((void *)p, 1, 0x302, 0x40, pm); }
X int _close(int fd) {
  Fd *f = fd_of(fd);
  if (!f) return -1;
  int shared = 0;
  for (int i = 0; i < 256; i++) shared |= i != fd && FD(i).flag & D_OPEN && FD(i).h == f->h;
  f->flag = 0;
  return shared || CloseHandle(f->h) ? 0 : fail();
}
X int _dup(int fd) {
  Fd *f = fd_of(fd); void *h;
  if (!f) return -1;
  if (!DuplicateHandle((void *)-1, f->h, (void *)-1, &h, 0, 1, 2)) return fail();
  return fd_new(h, f->flag & (D_TEXT | D_APPEND));
}
X int _dup2(int a, int b) {
  Fd *f = fd_of(a); void *h;
  if (!f) return -1;
  if (a == b) return 0;
  if ((u32)b < 256 && FD(b).flag & D_OPEN) _close(b);
  if (!DuplicateHandle((void *)-1, f->h, (void *)-1, &h, 0, 1, 2)) return fail();
  FD(b) = *f; FD(b).h = h;
  if (b < 3) SetStdHandle(-10 - b, h);
  return 0;
}
X int _isatty(int fd) { Fd *f = fd_of(fd); return f ? f->flag & D_DEV : 0; }
X int _setmode(int fd, int m) { Fd *f = fd_of(fd); if (!f) return -1; int o = f->flag & D_TEXT ? 0x4000 : 0x8000; f->flag = f->flag & ~D_TEXT | (m & 0x8000 ? 0 : D_TEXT); return o; }
X i64 _lseeki64(int fd, i64 o, int how) {
  Fd *f = fd_of(fd);
  if (!f) return -1;
  int hi = o >> 32;
  SetLastError(0);
  u32 lo = SetFilePointer(f->h, o, &hi, how);
  if (lo == ~0u && GetLastError()) return fail();
  f->flag &= ~D_EOF;
  return (i64)hi << 32 | lo;
}
X int _lseek(int fd, int o, int how) { return _lseeki64(fd, o, how); }
X i64 _telli64(int fd) { return _lseeki64(fd, 0, 1); }
X int _tell(int fd) { return _lseeki64(fd, 0, 1); }
X int _read(int fd, char *p, u32 n) {
  Fd *f = fd_of(fd);
  if (!f) return -1;
  if (!n || f->flag & D_EOF) return 0;
  u32 got = 0, k = 0;
  if (f->flag & (D_PIPE | D_DEV) && f->pipech != 10) { p[k++] = f->pipech; f->pipech = 10; n--; }
  if (n && !ReadFile(f->h, p + k, n, &got, NULL)) { if (GetLastError() == 109) return k; if (GetLastError() == 5) { *_errno() = 9; return -1; } return fail(); }
  got += k;
  if (!(f->flag & D_TEXT)) return got;
  u32 o = 0;
  for (u32 i = 0; i < got; i++) {
    char c = p[i];
    if (c == 26) { if (!(f->flag & D_DEV)) f->flag |= D_EOF; break; }
    if (c != '\r') { p[o++] = c; continue; }
    if (i + 1 < got) { if (p[i + 1] == '\n') p[o++] = '\n', i++; else p[o++] = '\r'; continue; }
    // 마지막이 \r이면 한 글자 더 보고 정한다
    char d; u32 m = 0;
    if (!ReadFile(f->h, &d, 1, &m, NULL) || !m) p[o++] = '\r';
    else if (f->flag & (D_PIPE | D_DEV)) { if (d == '\n') p[o++] = '\n'; else p[o++] = '\r', f->pipech = d; }
    else if (!o && d == '\n') p[o++] = '\n';
    else { SetFilePointer(f->h, -1, NULL, 1); if (d != '\n') p[o++] = '\r'; }
  }
  if (!o && got && !(f->flag & D_EOF)) return _read(fd, p, n);
  return o;
}
X int _write(int fd, const char *p, u32 n) {
  Fd *f = fd_of(fd);
  if (!f) return -1;
  if (f->flag & D_APPEND) SetFilePointer(f->h, 0, NULL, 2);
  if (!n) return 0;
  u32 w = 0;
  if (!(f->flag & D_TEXT)) return WriteFile(f->h, p, n, &w, NULL) ? w : (GetLastError() == 5 ? (*_errno() = 9, -1) : fail());
  char b[1026];
  for (u32 i = 0; i < n;) {
    u32 k = 0;
    while (i < n && k < 1024) { if (p[i] == '\n') b[k++] = '\r'; b[k++] = p[i++]; }
    if (!WriteFile(f->h, b, k, &w, NULL)) { if (GetLastError() == 5) { *_errno() = 9; return -1; } return fail(); }
  }
  return n;
}
X int _commit(int fd) { return fd_of(fd) ? 0 : -1; }
X int _eof(int fd) { i64 a = _lseeki64(fd, 0, 1), e = _lseeki64(fd, 0, 2); if (a < 0) return -1; if (a != e) _lseeki64(fd, a, 0); return a == e; }
X i64 _filelengthi64(int fd) { Fd *f = fd_of(fd); u32 hi, lo; if (!f) return -1; lo = GetFileSize(f->h, &hi); if (lo == ~0u) return fail(); return (u64)hi << 32 | lo; }
X int _filelength(int fd) { return _filelengthi64(fd); }
X int _chsize_s(int fd, i64 n) {
  Fd *f = fd_of(fd);
  if (!f) return 9;
  i64 a = _lseeki64(fd, 0, 1), e = _filelengthi64(fd);
  _lseeki64(fd, n, 0);
  if (!SetEndOfFile(f->h)) return fail(), *_errno();
  _lseeki64(fd, a, 0);
  return 0;
}
X int _chsize(int fd, int n) { int e = _chsize_s(fd, n); if (e) *_errno() = e; return e ? -1 : 0; }
X int _locking(int fd, int m, int n) { return 0; }
X int _pipe(int *fd, u32 n, int m) {
  void *a, *b;
  if (!CreatePipe(&a, &b, NULL, n)) return fail();
  fd[0] = _open_osfhandle(a, m); fd[1] = _open_osfhandle(b, m);
  return 0;
}

// 스트림
static FILE *f_new(void) {
  for (int i = 3; i < 20; i++) if (!_iob[i].flag) return _iob + i;
  for (int i = 0; i < 236; i++) { if (!more[i]) more[i] = calloc(1, sizeof(FILE)); if (!more[i]->flag) return more[i]; }
  *_errno() = 24;
  return NULL;
}
static FILE *each_file(int i) { return i < 20 ? _iob + i : i < 256 ? more[i - 20] : NULL; }
static void f_buf(FILE *f) {
  if (f->base || f->flag & F_NOBUF) return;
  f->base = f->ptr = malloc(4096); f->bufsiz = 4096; f->flag |= F_MYBUF; f->cnt = 0;
}
X int fflush(FILE *f) {
  if (!f) { int r = 0; for (int i = 0; i < 256; i++) { FILE *g = each_file(i); if (g && g->flag & F_WRITE) r |= fflush(g); } return r; }
  int r = 0;
  if ((f->flag & (F_READ | F_WRITE)) == F_WRITE && f->base) {
    int n = f->ptr - f->base;
    if (n > 0) { if (_write(f->file, f->base, n) == n) { if (f->flag & F_RW) f->flag &= ~F_WRITE; } else f->flag |= F_ERR, r = -1; }
  }
  f->ptr = f->base; f->cnt = 0;
  return r;
}
X int _flushall(void) { fflush(NULL); return 3; }
X int _flsbuf(int c, FILE *f) {
  if (!(f->flag & (F_WRITE | F_RW))) { *_errno() = 9; f->flag |= F_ERR; return -1; }
  if (f->flag & F_READ) { f->cnt = 0; if (!(f->flag & F_EOF)) { f->flag |= F_ERR; return -1; } f->ptr = f->base; f->flag &= ~F_READ; }
  f->flag = (f->flag | F_WRITE) & ~F_EOF; f->cnt = 0;
  f_buf(f);
  char b = c; int n, w;
  if (f->base) {
    n = f->ptr - f->base;
    f->ptr = f->base + 1; f->cnt = f->bufsiz - 1;
    w = n > 0 ? _write(f->file, f->base, n) : 0;
    if (n < 0) n = 0;
    *f->base = c;
  } else n = 1, w = _write(f->file, &b, 1);
  if (w != n) { f->flag |= F_ERR; return -1; }
  return (u8)c;
}
X int _filbuf(FILE *f) {
  if (!(f->flag & (F_READ | F_WRITE | F_RW)) || f->flag & 64) return -1;
  if (f->flag & F_WRITE) { f->flag |= F_ERR; return -1; }
  f->flag |= F_READ;
  if (f->flag & F_NOBUF && !f->base) { f->base = (char *)&f->charbuf; f->bufsiz = 1; }
  f_buf(f);
  if (f == _iob && FD(f->file).flag & D_DEV) fflush(_iob + 1);
  f->ptr = f->base;
  int n = _read(f->file, f->base, f->bufsiz);
  if (n <= 0) { f->flag |= n ? F_ERR : F_EOF; f->cnt = 0; return -1; }
  f->cnt = n - 1;
  return (u8)*f->ptr++;
}
#define GET(f) (--(f)->cnt >= 0 ? (u8)*(f)->ptr++ : _filbuf(f))
#define PUT(c, f) (--(f)->cnt >= 0 ? (u8)(*(f)->ptr++ = (c)) : _flsbuf(c, f))
X int fgetc(FILE *f) { return GET(f); }
X int getc(FILE *f) { return GET(f); }
X int getchar(void) { return GET(_iob); }
X int _fgetchar(void) { return GET(_iob); }
X int fputc(int c, FILE *f) { return PUT(c, f); }
X int putc(int c, FILE *f) { return PUT(c, f); }
X int putchar(int c) { return PUT(c, _iob + 1); }
X int ungetc(int c, FILE *f) {
  if (c < 0 || !(f->flag & F_READ || f->flag & F_RW && !(f->flag & F_WRITE))) return -1;
  f_buf(f);
  if (!f->base) { f->base = (char *)&f->charbuf; f->bufsiz = 1; f->ptr = f->base; }
  if (f->ptr == f->base) { if (f->cnt) return -1; f->ptr++; }
  *--f->ptr = c; f->cnt++;
  f->flag = f->flag & ~F_EOF | F_READ;
  return (u8)c;
}
X u32 fread(void *p, u32 s, u32 n, FILE *f) {
  u32 want = s * n, got = 0;
  if (!want) return 0;
  while (got < want) {
    if (f->cnt > 0) { u32 k = want - got < f->cnt ? want - got : f->cnt; memcpy((char *)p + got, f->ptr, k); f->ptr += k; f->cnt -= k; got += k; }
    else if (f->base && want - got >= f->bufsiz && f->flag & F_READ && f->bufsiz > 1) {
      int k = _read(f->file, (char *)p + got, (want - got) / f->bufsiz * f->bufsiz);
      if (k <= 0) { f->flag |= k ? F_ERR : F_EOF; f->cnt = 0; break; }
      got += k;
    } else { int c = _filbuf(f); if (c < 0) break; ((char *)p)[got++] = c; }
  }
  return got / s;
}
X u32 fwrite(const void *p, u32 s, u32 n, FILE *f) {
  u32 want = s * n, done = 0;
  if (!want) return 0;
  while (done < want) {
    if (f->flag & F_WRITE && f->base && f->cnt > 0) { u32 k = want - done < f->cnt ? want - done : f->cnt; memcpy(f->ptr, (char *)p + done, k); f->ptr += k; f->cnt -= k; done += k; }
    else if (want - done >= (f->base ? f->bufsiz : 1) && f->flag & F_WRITE && (f->base || f->flag & F_NOBUF)) {
      if (f->base && fflush(f)) break;
      if (f->flag & F_RW) f->flag |= F_WRITE;
      u32 k = f->base ? (want - done) / f->bufsiz * f->bufsiz : want - done;
      int w = _write(f->file, (char *)p + done, k);
      if (w != k) { f->flag |= F_ERR; break; }
      done += k;
    } else { if (_flsbuf(((char *)p)[done], f) < 0) break; done++; }
  }
  return done / s;
}
X char *fgets(char *s, int n, FILE *f) {
  int i = 0, c = 0;
  if (n < 1) return NULL;
  while (i < n - 1 && (c = GET(f)) >= 0) { s[i++] = c; if (c == '\n') break; }
  if (!i && n > 1) return NULL;
  s[i] = 0;
  return s;
}
X char *gets(char *s) { int i = 0, c; while ((c = GET(_iob)) >= 0 && c != '\n') s[i++] = c; if (c < 0 && !i) return NULL; s[i] = 0; return s; }
// 버퍼 없는 stderr도 한 번의 출력은 한 덩어리로 나간다.
static int st_begin(FILE *f, char *b) { if (f->base || !(f->flag & F_NOBUF)) return 0; f->base = f->ptr = b; f->cnt = f->bufsiz = 1024; f->flag |= F_WRITE; return 1; }
static void st_end(FILE *f, int on) { if (on) { fflush(f); f->base = f->ptr = NULL; f->cnt = f->bufsiz = 0; f->flag |= F_WRITE; } }
X int fputs(const char *s, FILE *f) { char b[1024]; int t = st_begin(f, b); u32 n = strlen(s); int ok = fwrite(s, 1, n, f) == n; st_end(f, t); return ok ? 0 : -1; }
X int puts(const char *s) { fputs(s, _iob + 1); return PUT('\n', _iob + 1) < 0 ? -1 : 0; }
X int feof(FILE *f) { return f->flag & F_EOF; }
X int ferror(FILE *f) { return f->flag & F_ERR; }
X void clearerr(FILE *f) { f->flag &= ~(F_EOF | F_ERR); FD(f->file).flag &= ~D_EOF; }
X int _fileno(FILE *f) { return f->file; }
X int setvbuf(FILE *f, char *b, int m, u32 n) {
  fflush(f);
  if (f->flag & F_MYBUF) free(f->base);
  f->flag &= ~(F_MYBUF | F_NOBUF); f->base = f->ptr = NULL; f->cnt = 0;
  if (m == 4) f->flag |= F_NOBUF;
  else { if (n < 2) n = 4096; f->base = f->ptr = b ? b : malloc(n); f->bufsiz = n & ~1; if (!b) f->flag |= F_MYBUF; }
  return 0;
}
X void setbuf(FILE *f, char *b) { setvbuf(f, b, b ? 0 : 4, 512); }
static int modes(const char *m, int *st) {
  int o = *m == 'r' ? 0 : *m == 'w' ? 0x301 : *m == 'a' ? 0x109 : -1;
  if (o < 0) { *_errno() = 22; return -1; }
  *st = *m == 'r' ? F_READ : F_WRITE;
  for (m++; *m && *m != ','; m++)
    if (*m == '+') { o = o & ~3 | 2; *st = F_RW; } else if (*m == 'b') o |= 0x8000; else if (*m == 't') o |= 0x4000; else if (*m == 'D') o |= 0x40; else if (*m == 'x') o |= 0x400;
  return o;
}
static FILE *f_attach(FILE *f, int fd, int st) { if (fd < 0 || !f) return NULL; memset(f, 0, sizeof *f); f->file = fd; f->flag = st; return f; }
static FILE *open_f(FILE *f, void *p, int wide, const char *m, int sh) {
  int st, o = modes(m, &st);
  if (o < 0 || !(f = f ? f : f_new())) return NULL;
  return f_attach(f, open_fd(p, wide, o, sh, 0x180), st);
}
static const char *mode_a(const wch *m, char *b) { int i = 0; for (; m[i] && i < 15; i++) b[i] = m[i]; b[i] = 0; return b; }
X FILE *fopen(const char *p, const char *m) { return open_f(NULL, (void *)p, 0, m, 0x40); }
X FILE *_fsopen(const char *p, const char *m, int sh) { return open_f(NULL, (void *)p, 0, m, sh); }
X FILE *_wfopen(const wch *p, const wch *m) { char b[16]; return open_f(NULL, (void *)p, 1, mode_a(m, b), 0x40); }
X FILE *_wfsopen(const wch *p, const wch *m, int sh) { char b[16]; return open_f(NULL, (void *)p, 1, mode_a(m, b), sh); }
X int fopen_s(FILE **f, const char *p, const char *m) { *f = fopen(p, m); return *f ? 0 : *_errno(); }
X int _wfopen_s(FILE **f, const wch *p, const wch *m) { *f = _wfopen(p, m); return *f ? 0 : *_errno(); }
X FILE *_fdopen(int fd, const char *m) { int st; if (!fd_of(fd) || modes(m, &st) < 0) return NULL; return f_attach(f_new(), fd, st); }
X FILE *_wfdopen(int fd, const wch *m) { char b[16]; return _fdopen(fd, mode_a(m, b)); }
X int fclose(FILE *f) {
  if (!(f->flag & (F_READ | F_WRITE | F_RW))) { f->flag = 0; return -1; }
  int r = fflush(f);
  if (f->flag & F_MYBUF) free(f->base);
  if (_close(f->file) < 0) r = -1;
  if (f->tmp) { DeleteFileA(f->tmp); free(f->tmp); }
  memset(f, 0, sizeof *f);
  return r;
}
X int _fcloseall(void) { int n = 0; for (int i = 3; i < 256; i++) { FILE *f = each_file(i); if (f && f->flag) fclose(f), n++; } return n; }
X FILE *freopen(const char *p, const char *m, FILE *f) { fclose(f); int fd = f - _iob; FILE *g = open_f(f, (void *)p, 0, m, 0x40); if (g && fd < 3 && g->file != fd) { _dup2(g->file, fd); _close(g->file); g->file = fd; } return g; }
X int _fseeki64(FILE *f, i64 o, int how) {
  if (how == 1) { i64 t = _ftelli64(f); if (t < 0) return -1; o += t; how = 0; }
  f->flag &= ~F_EOF;
  fflush(f);
  if (f->flag & F_RW) f->flag &= ~(F_READ | F_WRITE);
  return _lseeki64(f->file, o, how) < 0 ? -1 : 0;
}
X int fseek(FILE *f, int o, int how) { return _fseeki64(f, o, how); }
X i64 _ftelli64(FILE *f) {
  if (f->cnt < 0) f->cnt = 0;
  i64 at = _lseeki64(f->file, 0, 1);
  if (at < 0 || !f->base) return at;
  int text = FD(f->file).flag & D_TEXT;
  if (f->flag & F_WRITE) { int n = f->ptr - f->base; if (text) for (char *p = f->base; p < f->ptr; p++) n += *p == '\n'; return at + n; }
  if (!(f->flag & F_READ) || !f->cnt) return at;
  if (!text) return at - f->cnt;
  // 글자 방식: 남은 바이트를 진짜 파일에서 다시 세어 본다
  u32 back = 0;
  for (int i = 0; i < f->cnt; i++) back += f->ptr[i] == '\n' ? 2 : 1;
  char *raw = malloc(back); u32 got;
  SetFilePointer(FD(f->file).h, at - back, NULL, 0);
  ReadFile(FD(f->file).h, raw, back, &got, NULL);
  SetFilePointer(FD(f->file).h, at, NULL, 0);
  // 맨 뒤부터 남은 글자 수만큼 거슬러 간다
  int k = got;
  for (int i = f->cnt; i > 0 && k > 0; i--) { k--; if (raw[k] == '\n' && k > 0 && raw[k - 1] == '\r') k--; }
  free(raw);
  return at - (got - k);
}
X int ftell(FILE *f) { return _ftelli64(f); }
X void rewind(FILE *f) { fflush(f); f->flag &= ~(F_ERR | F_EOF); FD(f->file).flag &= ~D_EOF; if (f->flag & F_RW) f->flag &= ~(F_READ | F_WRITE); _lseeki64(f->file, 0, 0); }
X int fgetpos(FILE *f, i64 *p) { *p = _ftelli64(f); return *p < 0 ? -1 : 0; }
X int fsetpos(FILE *f, const i64 *p) { return _fseeki64(f, *p, 0); }
X int _getw(FILE *f) { int v; return fread(&v, 4, 1, f) ? v : -1; }
X int _putw(int v, FILE *f) { return fwrite(&v, 4, 1, f) ? v : -1; }
// 넓은 글자. 글자 방식이면 지금 언어의 바이트로 바꿔 쓰고 읽는다.
static int mb_one(wch *, const char *, u32);
static u32 mb_len(u8);
static wch half_out, half_in;
static u16 put_as_lang(u16 c, FILE *f) {
  char b[5]; int n = 0; wch high = half_out; half_out = 0;
  if (c >> 10 == 0x36) { half_out = c; return c; } // 이모지처럼 두 칸짜리 글자는 뒤 칸을 기다린다
  if (high) n = wc_one(b, high, c); else n = wc_one(b, c, 0);
  if (n < 0) *b = '?', n = 1;
  for (int i = 0; i < n; i++) if (PUT(b[i], f) < 0) return 0xffff;
  return c;
}
X u16 fputwc(u16 c, FILE *f) { if (!(FD(f->file).flag & D_TEXT)) return fwrite(&c, 2, 1, f) ? c : 0xffff; return put_as_lang(c, f); }
X u16 putwc(u16 c, FILE *f) { return fputwc(c, f); }
X u16 putwchar(u16 c) { return fputwc(c, _iob + 1); }
X u16 _fputwchar(u16 c) { return fputwc(c, _iob + 1); }
static u16 get_as_lang(FILE *f) {
  char b[4]; wch w[2]; int c;
  if (half_in) { w[0] = half_in; half_in = 0; return *w; }
  if ((c = GET(f)) < 0) return 0xffff;
  *b = c; u32 n = 1, k = mb_len(c);
  while (n < k && (c = GET(f)) >= 0) b[n++] = c;
  if (mb_one(w, b, n) < 0) { *_errno() = 42; return 0xffff; }
  half_in = w[1];
  return *w;
}
X u16 fgetwc(FILE *f) { if (!(FD(f->file).flag & D_TEXT)) { u16 c; return fread(&c, 2, 1, f) ? c : 0xffff; } return get_as_lang(f); }
X u16 getwc(FILE *f) { return fgetwc(f); }
X u16 getwchar(void) { return fgetwc(_iob); }
X u16 ungetwc(u16 c, FILE *f) { if (!(FD(f->file).flag & D_TEXT)) { if (ungetc(c >> 8, f) < 0) return 0xffff; } return ungetc(c & 255, f) < 0 ? 0xffff : c; }
X int fputws(const wch *s, FILE *f) { char b[1024]; int t = st_begin(f, b), r = 0; for (; *s; s++) if (fputwc(*s, f) == 0xffff) r = -1; st_end(f, t); return r; }
X int _putws(const wch *s) { fputws(s, _iob + 1); return fputwc('\n', _iob + 1) == 0xffff ? -1 : 0; }
X wch *fgetws(wch *s, int n, FILE *f) { int i = 0; u16 c; while (i < n - 1 && (c = fgetwc(f)) != 0xffff) { s[i++] = c; if (c == '\n') break; } if (!i) return NULL; s[i] = 0; return s; }

// ---- 파일 이름을 다루는 것 ----

X int remove(const char *p) { return DeleteFileA(p) ? 0 : fail(); }
X int _unlink(const char *p) { return remove(p); }
X int _wremove(const wch *p) { return DeleteFileW(p) ? 0 : fail(); }
X int _wunlink(const wch *p) { return _wremove(p); }
X int rename(const char *a, const char *b) { return MoveFileA(a, b) ? 0 : fail(); }
X int _wrename(const wch *a, const wch *b) { return MoveFileW(a, b) ? 0 : fail(); }
X int _mkdir(const char *p) { return CreateDirectoryA(p, NULL) ? 0 : fail(); }
X int _wmkdir(const wch *p) { return CreateDirectoryW(p, NULL) ? 0 : fail(); }
X int _rmdir(const char *p) { return RemoveDirectoryA(p) ? 0 : fail(); }
X int _wrmdir(const wch *p) { return RemoveDirectoryW(p) ? 0 : fail(); }
X int _chdir(const char *p) { return SetCurrentDirectoryA(p) ? 0 : fail(); }
X int _wchdir(const wch *p) { return SetCurrentDirectoryW(p) ? 0 : fail(); }
X char *_getcwd(char *b, int n) { char t[300]; u32 k = GetCurrentDirectoryA(300, t); if (!b) b = malloc(k + 1 > n ? k + 1 : n); else if (k >= n) { *_errno() = 34; return NULL; } return strcpy(b, t); }
X wch *_wgetcwd(wch *b, int n) { wch t[300]; u32 k = GetCurrentDirectoryW(300, t); if (!b) b = malloc(2 * (k + 1 > n ? k + 1 : n)); else if (k >= n) { *_errno() = 34; return NULL; } return wcscpy(b, t); }
X char *_getdcwd(int d, char *b, int n) { return _getcwd(b, n); }
X int _getdrive(void) { char b[300]; GetCurrentDirectoryA(300, b); return toupper(b[0]) - 'A' + 1; }
X int _chdrive(int d) { if (d == 3) return 0; *_errno() = 13; return -1; }
X u32 _getdrives(void) { return 4; }
static int access(u32 a, int m) { if (a == ~0u) return fail(); if (m & 2 && a & 1 && !(a & 16)) { *_errno() = 13; return -1; } return 0; }
X int _access(const char *p, int m) { return access(GetFileAttributesA(p), m); }
X int _waccess(const wch *p, int m) { return access(GetFileAttributesW(p), m); }
X int _access_s(const char *p, int m) { return _access(p, m) ? *_errno() : 0; }
X int _waccess_s(const wch *p, int m) { return _waccess(p, m) ? *_errno() : 0; }
X int _chmod(const char *p, int m) { u32 a = GetFileAttributesA(p); if (a == ~0u) return fail(); return SetFileAttributesA(p, m & 0x80 ? a & ~1 : a | 1) ? 0 : fail(); }
X int _wchmod(const wch *p, int m) { u32 a = GetFileAttributesW(p); if (a == ~0u) return fail(); return SetFileAttributesW(p, m & 0x80 ? a & ~1 : a | 1) ? 0 : fail(); }
X int _umask(int m) { int o = _umaskval; _umaskval = m & 0x180; return o; }
X int _umask_s(int m, int *o) { *o = _umask(m); return 0; }
X char *_fullpath(char *b, const char *p, u32 n) { char t[600]; u32 k = p && *p ? GetFullPathNameA(p, 600, t, NULL) : GetCurrentDirectoryA(600, t); if (!k) return NULL; if (!b) b = malloc(k + 1 > n ? k + 1 : n); else if (k >= n) { *_errno() = 34; return NULL; } return strcpy(b, t); }
X wch *_wfullpath(wch *b, const wch *p, u32 n) { wch t[600]; u32 k = p && *p ? GetFullPathNameW(p, 600, t, NULL) : GetCurrentDirectoryW(600, t); if (!k) return NULL; if (!b) b = malloc(2 * (k + 1 > n ? k + 1 : n)); else if (k >= n) { *_errno() = 34; return NULL; } return wcscpy(b, t); }
#define PATHS(T, L, split, make, len, cpy)                                                                \
  X void split(const T *p, T *d, T *dir, T *f, T *e) {                                                      \
    const T *s, *dot = NULL, *q = p;                                                                        \
    if (*p && p[1] == ':') { if (d) d[0] = p[0], d[1] = ':', d[2] = 0; p += 2; } else if (d) *d = 0;        \
    for (s = q = p; *q; q++) if (*q == '/' || *q == '\\') s = q + 1, dot = NULL; else if (*q == '.') dot = q; \
    if (!dot) dot = q;                                                                                      \
    if (dir) { while (p < s) *dir++ = *p++; *dir = 0; }                                                     \
    if (f) { while (s < dot) *f++ = *s++; *f = 0; }                                                         \
    if (e) cpy(e, dot); }                                                                                   \
  X void make(T *p, const T *d, const T *dir, const T *f, const T *e) {                                     \
    if (d && *d) *p++ = *d, *p++ = ':';                                                                     \
    if (dir && *dir) { cpy(p, dir); p += len(p); if (p[-1] != '/' && p[-1] != '\\') *p++ = '\\'; }          \
    if (f) { cpy(p, f); p += len(p); }                                                                      \
    if (e && *e) { if (*e != '.') *p++ = '.'; cpy(p, e); p += len(p); }                                     \
    *p = 0; }
PATHS(char, , _splitpath, _makepath, strlen, strcpy)
PATHS(wch, L, _wsplitpath, _wmakepath, wcslen, wcscpy)
X char *_mktemp(char *t) {
  static int turn;
  u32 n = strlen(t);
  if (n < 6 || memcmp(t + n - 6, "XXXXXX", 6)) return NULL;
  u32 v = GetCurrentProcessId();
  for (int i = 1; i <= 5; i++, v /= 10) t[n - i] = '0' + v % 10;
  for (t[n - 6] = 'a'; t[n - 6] <= 'z'; t[n - 6]++) if (GetFileAttributesA(t) == ~0u) return t;
  return NULL;
}
static int tmp_n;
X char *_tempnam(const char *dir, const char *pre) {
  char *t = getenv("TMP"), b[400];
  if (!t) t = getenv("TEMP");
  if (!t) t = (char *)dir;
  if (!t) t = ".";
  do _snprintf(b, 400, "%s\\%s%d", t, pre ? pre : "", ++tmp_n + 1); while (GetFileAttributesA(b) != ~0u);
  return _strdup(b);
}
X char *tmpnam(char *b) { static char own[32]; if (!b) b = own; do sprintf(b, "\\s%x.%x", GetCurrentProcessId(), ++tmp_n); while (GetFileAttributesA(b) != ~0u); return b; }
X FILE *tmpfile(void) { char b[320]; u32 n = GetTempPathA(280, b); sprintf(b + n, "t%x.%x", GetCurrentProcessId(), ++tmp_n); FILE *f = fopen(b, "w+b"); if (f) f->tmp = _strdup(b); return f; }

// 찾기와 정보. 크기와 시각의 폭이 다른 여러 판이 있어서 한 번에 찍어 낸다.
typedef struct { u32 attr; u64 ct, at, wt; u32 hi, lo, r0, r1; char name[260]; char alt[14]; } __attribute__((packed)) FindA;
typedef struct { u32 attr; u64 ct, at, wt; u32 hi, lo, r0, r1; wch name[260]; wch alt[14]; } __attribute__((packed)) FindW;
static i64 unix_time(u64 t) { return t ? (i64)(t / 10000000) - 11644473600ll : 0; }
#define FIND(D, T, NAME, ST, SZ, first, next, FF, FN2, cpy)                                                  \
  typedef struct { u32 attr; ST ct, at, wt; SZ size; T name[260]; } NAME;                                   \
  static void fill_##NAME(D *d, NAME *o) { o->attr = d->attr == 0x80 ? 0 : d->attr; o->ct = unix_time(d->ct); o->at = unix_time(d->at); o->wt = unix_time(d->wt); o->size = (u64)d->hi << 32 | d->lo; cpy(o->name, d->name); } \
  X iptr first(const T *p, NAME *o) { D d; void *h = FF(p, &d); if (h == (void *)-1) return fail(); fill_##NAME(&d, o); return (iptr)h; } \
  X int next(iptr h, NAME *o) { D d; if (!FN2((void *)h, &d)) return fail(); fill_##NAME(&d, o); return 0; }
FIND(FindA, char, Fa, Time, u32, _findfirst, _findnext, FindFirstFileA, FindNextFileA, strcpy)
FIND(FindA, char, Fai64, Time, i64, _findfirsti64, _findnexti64, FindFirstFileA, FindNextFileA, strcpy)
FIND(FindA, char, Fa64, i64, i64, _findfirst64, _findnext64, FindFirstFileA, FindNextFileA, strcpy)
FIND(FindA, char, Fa6432, i64, u32, _findfirst64i32, _findnext64i32, FindFirstFileA, FindNextFileA, strcpy)
FIND(FindW, wch, Fw, Time, u32, _wfindfirst, _wfindnext, FindFirstFileW, FindNextFileW, wcscpy)
FIND(FindW, wch, Fwi64, Time, i64, _wfindfirsti64, _wfindnexti64, FindFirstFileW, FindNextFileW, wcscpy)
FIND(FindW, wch, Fw64, i64, i64, _wfindfirst64, _wfindnext64, FindFirstFileW, FindNextFileW, wcscpy)
FIND(FindW, wch, Fw6432, i64, u32, _wfindfirst64i32, _wfindnext64i32, FindFirstFileW, FindNextFileW, wcscpy)
X int _findclose(iptr h) { return FindClose((void *)h) ? 0 : fail(); }

typedef struct { u16 mode; i16 nlink; u32 dev; i64 size, at, mt, ct; } St;
static int exec_name(const char *p) { u32 n = strlen(p); return n > 4 && (!_stricmp(p + n - 4, ".exe") || !_stricmp(p + n - 4, ".com") || !_stricmp(p + n - 4, ".bat") || !_stricmp(p + n - 4, ".cmd")); }
static int stat_path(const char *p, St *s) {
  struct { u32 attr; u64 ct, at, wt; u32 hi, lo; } __attribute__((packed)) d;
  u32 n = strlen(p);
  if (n > 1 && (p[n - 1] == '\\' || p[n - 1] == '/') && !(n == 3 && p[1] == ':')) { *_errno() = 2; return -1; }
  if (strpbrk(p, "*?") || !GetFileAttributesExA(p, 0, &d)) { *_errno() = 2; return -1; }
  int dir = d.attr & 16;
  s->mode = (dir ? 0x4000 | 0x49 : 0x8000) | 0x124 | (d.attr & 1 ? 0 : 0x92) | (exec_name(p) ? 0x49 : 0);
  s->nlink = 1;
  s->dev = p[1] == ':' ? low(p[0]) - 'a' : _getdrive() - 1;
  s->size = dir ? 0 : (u64)d.hi << 32 | d.lo;
  s->at = unix_time(d.at); s->mt = unix_time(d.wt); s->ct = unix_time(d.ct);
  return 0;
}
static int stat_fd(int fd, St *s) {
  Fd *f = fd_of(fd);
  if (!f) return -1;
  memset(s, 0, sizeof *s);
  s->nlink = 1; s->dev = fd;
  if (f->flag & (D_PIPE | D_DEV)) { s->mode = f->flag & D_PIPE ? 0x1000 : 0x2000; u32 n; if (f->flag & D_PIPE && PeekNamedPipe(f->h, NULL, 0, NULL, &n, NULL)) s->size = n; return 0; }
  struct { u32 attr; u64 ct, at, wt; u32 vol, hi, lo, links, ih, il; } __attribute__((packed)) d;
  if (!GetFileInformationByHandle(f->h, &d)) return fail();
  s->mode = 0x8000 | 0x124 | (d.attr & 1 ? 0 : 0x92);
  s->dev = 0;
  s->size = (u64)d.hi << 32 | d.lo;
  s->at = unix_time(d.at); s->mt = unix_time(d.wt); s->ct = unix_time(d.ct);
  return 0;
}
#define STATS(SZ, TT, fs, ps, ws)                                                                            \
  typedef struct { u32 dev; u16 ino, mode; i16 nlink, uid, gid; u32 rdev; SZ size; TT at, mt, ct; } T_##ps;   \
  static int cp_##ps(int r, St *s, T_##ps *o) { if (r) return r; memset(o, 0, sizeof *o); o->dev = o->rdev = s->dev; o->mode = s->mode; o->nlink = s->nlink; o->size = s->size; o->at = s->at; o->mt = s->mt; o->ct = s->ct; return 0; } \
  X int ps(const char *p, T_##ps *o) { St s; return cp_##ps(stat_path(p, &s), &s, o); }                       \
  X int fs(int fd, T_##ps *o) { St s; return cp_##ps(stat_fd(fd, &s), &s, o); }                               \
  X int ws(const wch *p, T_##ps *o) { St s; char b[600]; _snprintf(b, 600, "%S", p); return cp_##ps(stat_path(b, &s), &s, o); }
STATS(u32, Time, _fstat, _stat, _wstat)
STATS(i64, Time, _fstati64, _stati64, _wstati64)
STATS(i64, i64, _fstat64, _stat64, _wstat64)
STATS(u32, int, _fstat32, _stat32, _wstat32)
STATS(i64, int, _fstat32i64, _stat32i64, _wstat32i64)
STATS(u32, i64, _fstat64i32, _stat64i32, _wstat64i32)
static int touch(void *h, const i64 *t) {
  if (h == (void *)-1) return fail();
  u64 a, m;
  if (t) a = (t[0] + 11644473600ll) * 10000000, m = (t[1] + 11644473600ll) * 10000000; else GetSystemTimeAsFileTime(&a), m = a;
  int ok = SetFileTime(h, NULL, &a, &m);
  return ok ? 0 : fail();
}
X int _utime(const char *p, const Time *t) { i64 v[2]; if (t) v[0] = t[0], v[1] = t[1]; void *h = CreateFileA(p, 0x40000000, 3, NULL, 3, 0x02000000, NULL); int r = touch(h, t ? v : NULL); if (h != (void *)-1) CloseHandle(h); return r; }
X int _utime32(const char *p, const int *t) { Time v[2]; if (t) v[0] = t[0], v[1] = t[1]; return _utime(p, t ? v : NULL); }
X int _utime64(const char *p, const i64 *t) { void *h = CreateFileA(p, 0x40000000, 3, NULL, 3, 0x02000000, NULL); int r = touch(h, t); if (h != (void *)-1) CloseHandle(h); return r; }
X int _futime(int fd, const Time *t) { i64 v[2]; if (t) v[0] = t[0], v[1] = t[1]; return touch(_get_osfhandle(fd), t ? v : NULL); }
X int _futime64(int fd, const i64 *t) { return touch(_get_osfhandle(fd), t); }

// 콘솔은 없다. 늘 눌린 글쇠가 없다고 답한다.
X int _kbhit(void) { return 0; }
X int _getch(void) { u8 c; u32 n = 0; ReadFile(GetStdHandle(-10), &c, 1, &n, NULL); return n ? c : -1; }
X int _getche(void) { return _getch(); }
X int _putch(int c) { char b = c; u32 w; WriteFile(GetStdHandle(-11), &b, 1, &w, NULL); return c; }
X int _cputs(const char *s) { u32 w; WriteFile(GetStdHandle(-11), s, strlen(s), &w, NULL); return 0; }

static void io_init(void) {
  for (int i = 0; i < 8; i++) __pioinfo[i] = HeapAlloc(GetProcessHeap(), 8, 32 * sizeof(Fd));
  for (int i = 0; i < 3; i++) {
    void *h = GetStdHandle(-10 - i);
    u32 t = h && h != (void *)-1 ? GetFileType(h) : 0;
    FD(i).pipech = 10;
    FD(i).h = h ? h : (void *)-2; // 표준 입출력이 없는 창 프로그램. 진짜 C 라이브러리도 이때 -2를 넣고 _fileno도 -2를 답한다
    if (!h) _iob[i].file = -2;
    FD(i).flag = D_OPEN | D_TEXT | (t == 3 ? D_PIPE : t == 1 ? 0 : D_DEV);
  }
}
