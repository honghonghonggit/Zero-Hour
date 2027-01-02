// 이 컴퓨터가 해 주는 일: 글자 바꾸기, 창, 프로그램 켜기, 폴더. 가짜 PC에서는 윈도우 함수를 부르고, 리눅스는 언어 시험용이라 흉내만 낸다.
#ifdef _WIN32
#define ANSI_ 949 // 한국어 윈도우. 가짜 PC의 옛 프로그램 쪽은 1252라 GetACP를 따르지 않고 못박는다
/// 진짜 엑셀은 아무도 안 쓰는 물건을 그 자리에서 놓아 준다(열어 둔 글 파일이 닫힌다). 여기서는 모아서 치우므로, 파일을 다루기 바로 앞에서 한 번 치운다
static void let_go(void) { if (g_tsopen) gc(); }
static Str *ansi_w(const u8 *p, u32 n) { int k = n ? MultiByteToWideChar(ANSI_, 0, (const char *)p, n, 0, 0) : 0; Str *s = str_new(k); if (k) MultiByteToWideChar(ANSI_, 0, (const char *)p, n, s->s, k); return s; }
static u8 *w_ansi(Str *s, u32 *n) { u16 *c = chars(s); int k = s->len ? WideCharToMultiByte(ANSI_, 0, c, s->len, 0, 0, 0, 0) : 0; u8 *b = more(k + 1); if (k) WideCharToMultiByte(ANSI_, 0, c, s->len, (char *)b, k, 0, 0); *n = k; return b; }
static u16 *to16(Blob b, int cp, u32 *n) { int k = b.n ? MultiByteToWideChar(cp, 0, (const char *)b.p, b.n, 0, 0) : 0; u16 *o = more(k * 2 + 2); if (k) MultiByteToWideChar(cp, 0, (const char *)b.p, b.n, o, k); *n = k; return o; }
static FILE *fo(Str *s, const char *m) { wchar_t w[8]; int i = 0; for (; m[i]; i++) w[i] = m[i]; w[i] = 0; let_go(); return _wfopen(wide(s), w); }
static int is_dir(Str *s) { DWORD a = GetFileAttributesW(wide(s)); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY; }
static int has_dir(Str *s) { Str *p = parent_of(wide(s)); return !p->len || is_dir(p); }
static NORETURN void sys_err(void) { DWORD e = GetLastError(); verr(e == ERROR_FILE_NOT_FOUND ? 53 : e == ERROR_PATH_NOT_FOUND ? 76 : e == ERROR_ACCESS_DENIED || e == ERROR_SHARING_VIOLATION ? 70 : e == ERROR_FILE_EXISTS || e == ERROR_ALREADY_EXISTS ? 58 : 75); }
void move_(Str *x, Str *y) { let_go(); if (GetFileAttributesW(wide(y)) != INVALID_FILE_ATTRIBUTES) verr(58); if (!MoveFileW(wide(x), wide(y))) sys_err(); }
static void nap(double ms); static void idle(void); static void view_sync(int must); static HWND g_win; static Str *ask_box(Str *text, Str *head, Str *first); // view.h
static void missing_(Str *s) { static void (WINAPI *miss)(const wchar_t *); if (!miss) miss = (void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "ZhNoObject"); if (miss) miss(wide(s)); }
static Str *ext_user(void) { wchar_t b[260]; DWORD n = 260; return GetUserNameW(b, &n) ? WIDE(b) : a_empty; }
static int g_test; // 언어 시험으로 켰나. 그때만 창 대신 글로 낸다
static void say(Str *s) { HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE); DWORD k; u16 *p = chars(s); int n = WideCharToMultiByte(CP_UTF8, 0, p, s->len, 0, 0, 0, 0); char *b = more(n + 1); WideCharToMultiByte(CP_UTF8, 0, p, s->len, b, n, 0, 0); WriteFile(h, b, n, &k, 0); free(b); }
static void dbg(Str *s) { if (g_test) say(s); } // 진짜 엑셀에서는 편집기의 직접 실행 창에만 보인다
B_(f_msgbox) { if (!GIVEN(0)) verr(449); i32 b = GIVEN(1) ? cl(a[1]) : 0; Str *m = is_null(a[0]) ? (verr(94), a_empty) : cs(a[0]), *t = GIVEN(2) ? cs(a[2]) : str8("Microsoft Excel"); if (g_test) { Buf q = {0}; puts8(&q, "[msg] "); putstr(&q, m); put(&q, 10); say(done(&q)); return INT(1); } view_sync(1); return INT(MessageBoxW(g_win, wide(m), wide(t), b)); }
B_(f_inputbox) { Str *d = GIVEN(2) ? cs(a[2]) : a_empty; if (g_test) return VS(d); d = ask_box(GIVEN(0) ? cs(a[0]) : a_empty, GIVEN(1) ? cs(a[1]) : str8("Microsoft Excel"), d); return VS(d ? d : a_empty); }
B_(f_shell) {
  let_go();
  Str *s = cs(a[0]); i32 show = GIVEN(1) ? cl(a[1]) : 2; STARTUPINFOW si = {sizeof si}; PROCESS_INFORMATION pi; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = show; wchar_t *c = fresh(wide(s)); BOOL ok = CreateProcessW(0, c, 0, 0, 0, 0, 0, 0, &si, &pi); free(c); if (!ok) { DWORD e = GetLastError(); verr(e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? 53 : 5); } CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return DBL(pi.dwProcessId);
}
B_(f_environ) { if (is_str(a[0])) { static wchar_t b[32768]; if (!GetEnvironmentVariableW(wide(S(a[0])), b, 32768)) return VS(a_empty); return VS(WIDE(b)); } i32 k = cl(a[0]); if (k < 1) verr(5); wchar_t *e = GetEnvironmentStringsW(), *p = e; for (; *p && (--k || *p == '='); p += wcslen(p) + 1); Str *s = *p ? WIDE(p) : a_empty; FreeEnvironmentStringsW(e); return VS(s); }
B_(f_doevents) { view_sync(1); MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } return I2(0); }
B_(f_command) { return VS(a_empty); } B_(f_appactivate) { missing_(str8("AppActivate")); return UNDEF; } B_(f_sendkeys) { missing_(str8("SendKeys")); return UNDEF; } B_(f_beep) { MessageBeep(0); return UNDEF; }
#define REG_(k) cat(cat(cat(str8("Software\\VB and VBA Program Settings\\"), cs(a[0])), str8("\\")), cs(a[1]))
B_(f_getsetting) { HKEY h; wchar_t b[4096]; DWORD z = sizeof b; Str *d = GIVEN(3) ? cs(a[3]) : a_empty; if (RegOpenKeyExW(HKEY_CURRENT_USER, wide(REG_()), 0, KEY_READ, &h)) return VS(d); LONG r = RegQueryValueExW(h, wide(cs(a[2])), 0, 0, (BYTE *)b, &z); RegCloseKey(h); return VS(r ? d : str16((u16 *)b, z / 2 ? z / 2 - 1 : 0)); }
B_(f_savesetting) { HKEY h; if (RegCreateKeyExW(HKEY_CURRENT_USER, wide(REG_()), 0, 0, 0, KEY_WRITE, 0, &h, 0)) verr(5); wchar_t *v = wide(cs(a[3])); RegSetValueExW(h, wide(cs(a[2])), 0, REG_SZ, (BYTE *)v, (DWORD)wcslen(v) * 2 + 2); RegCloseKey(h); return UNDEF; }
B_(f_delsetting) { if (n < 3) verr(5); HKEY h; if (RegOpenKeyExW(HKEY_CURRENT_USER, wide(REG_()), 0, KEY_WRITE, &h)) verr(5); LONG r = RegDeleteValueW(h, wide(cs(a[2]))); RegCloseKey(h); if (r) verr(5); return UNDEF; }
// Dir은 마지막에 찾던 자리를 기억한다
static HANDLE g_dirh; static int g_dira; static WIN32_FIND_DATAW g_dird;
B_(f_dir) {
  int more_ = 1; if (GIVEN(0)) { Str *s = cs(a[0]); g_dira = GIVEN(1) ? cl(a[1]) : 0; if (g_dirh) FindClose(g_dirh), g_dirh = 0; wchar_t *p = wide(s->len ? s : str8("*")); u32 k = (u32)wcslen(p); if (k && (p[k - 1] == '\\' || p[k - 1] == ':')) p = wide(cat(s, str8("*.*"))); g_dirh = FindFirstFileW(p, &g_dird); if (g_dirh == INVALID_HANDLE_VALUE) { g_dirh = 0; return VS(a_empty); } } else { if (!g_dirh) verr(5); more_ = FindNextFileW(g_dirh, &g_dird); }
  for (; more_; more_ = FindNextFileW(g_dirh, &g_dird)) { DWORD t = g_dird.dwFileAttributes; if (t & 16 && !(g_dira & 16)) continue; if (t & 2 && !(g_dira & 2)) continue; if (t & 4 && !(g_dira & 4)) continue; return VS(WIDE(g_dird.cFileName)); } FindClose(g_dirh); g_dirh = 0; return VS(a_empty);
}
B_(f_curdir) { wchar_t b[1024]; GetCurrentDirectoryW(1024, b); return VS(WIDE(b)); } B_(f_chdir) { if (!SetCurrentDirectoryW(wide(cs(a[0])))) verr(76); return UNDEF; } B_(f_chdrive) { return UNDEF; }
B_(f_mkdir) { if (!CreateDirectoryW(wide(cs(a[0])), 0)) { if (GetLastError() == ERROR_ALREADY_EXISTS) verr(75); sys_err(); } return UNDEF; } B_(f_rmdir) { let_go(); if (!RemoveDirectoryW(wide(cs(a[0])))) { DWORD e = GetLastError(); verr(e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? 76 : 75); } return UNDEF; }
B_(f_kill) { let_go(); Str *s = cs(a[0]); WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(wide(s), &d); if (h == INVALID_HANDLE_VALUE) verr(53); Str *dir = parent_of(wide(s)); int any = 0; do { if (d.dwFileAttributes & 16) continue; any = 1; Str *f = dir->len ? cat(chars(dir)[dir->len - 1] == '\\' ? dir : cat(dir, str8("\\")), WIDE(d.cFileName)) : WIDE(d.cFileName); if (!DeleteFileW(wide(f))) { FindClose(h); verr(70); } } while (FindNextFileW(h, &d)); FindClose(h); if (!any) verr(53); return UNDEF; }
B_(f_filecopy) { let_go(); if (!CopyFileW(wide(cs(a[0])), wide(cs(a[1])), 0)) sys_err(); return UNDEF; }
static WIN32_FILE_ATTRIBUTE_DATA info_(V v) { WIN32_FILE_ATTRIBUTE_DATA d; if (!GetFileAttributesExW(wide(cs(v)), 0, &d)) verr(53); return d; }
B_(f_filelen) { WIN32_FILE_ATTRIBUTE_DATA d = info_(a[0]); return INT(d.nFileSizeLow); } B_(f_getattr) { return INT(info_(a[0]).dwFileAttributes & 0x3f); } B_(f_setattr) { info_(a[0]); if (!SetFileAttributesW(wide(cs(a[0])), cl(a[1]))) verr(70); return UNDEF; }
B_(f_filedate) { WIN32_FILE_ATTRIBUTE_DATA d = info_(a[0]); FILETIME l; SYSTEMTIME s; FileTimeToLocalFileTime(&d.ftLastWriteTime, &l); FileTimeToSystemTime(&l, &s); return mk_date(join_day(s.wYear, s.wMonth, s.wDay) + (s.wHour * 3600 + s.wMinute * 60 + s.wSecond) / 86400.0); }
B_(f_getobject) { Obj *o = n > 1 ? make(cs(a[1])) : 0; if (!o) { missing_(GIVEN(0) ? cs(a[0]) : str8("GetObject")); verr(429); } return VO(o); }
static V host_each(V v) { Obj *o = O(v); if (o->u.host.k == &K_list || o->u.host.k == &K_subs) return SLOT(o, 0); V w = items_xl(o); if (w) return w; Obj *i = items_of(o), *l = arr(0); for (u32 k = 0; k < i->len; k++) push(l, from_h(i->el[k])); return VO(l); }
static int keeps(Obj *o) { return o->u.host.k == &K_dict; }
static Blob slurp(const wchar_t *p);
static Blob read_all(Str *p) { let_go(); return slurp(wide(p)); } static Str *whole_path(Str *p) { return full_path(wide(p)); }
static int write_all(Str *p, u8 *b, u32 n) { let_go(); HANDLE h = CreateFileW(wide(p), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return 0; DWORD k; int ok = WriteFile(h, b, n, &k, 0) && k == n; CloseHandle(h); return ok; }
#else
static void let_go(void) {}
#include <iconv.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>
static char *conv_(const char *from, const char *to, const void *p, size_t n, size_t *out) { iconv_t c = iconv_open(to, from); if (c == (iconv_t)-1) c = iconv_open(to, "LATIN1"); size_t cap = n * 4 + 16; char *o = more(cap), *q = o, *i = (char *)p; size_t l = cap, k = n; while (k) { if (iconv(c, &i, &k, &q, &l) != (size_t)-1) break; if (!k) break; int w = !strncmp(from, "UTF-16", 6) ? 2 : 1; if (w == 2) { *q++ = '?'; l--; } else { *q++ = 0xfd; *q++ = 0xff; l -= 2; } i += w; k = k > (size_t)w ? k - w : 0; } iconv_close(c); *out = q - o; return o; }
static int g_acp = 1252; static const char *cpn(int cp) { static char b[20]; if (cp == 65001) return "UTF-8"; if (cp == 10000) return "MACINTOSH"; snprintf(b, 20, "CP%d", cp); return b; }
static u16 *to16(Blob b, int cp, u32 *n) { size_t k; char *o = conv_(cpn(cp), "UTF-16LE", b.p, b.n, &k); *n = (u32)k / 2; return (u16 *)o; }
static Str *ansi_w(const u8 *p, u32 n) { u32 k; u16 *o = to16((Blob){p, n}, g_acp, &k); Str *s = str16(o, k); free(o); return s; }
static u8 *w_ansi(Str *s, u32 *n) { size_t k; char *o = conv_("UTF-16LE", cpn(g_acp), chars(s), s->len * 2, &k); *n = (u32)k; return (u8 *)o; }
static char *path8(Str *s) { static char *r[8]; static int i; i = (i + 1) & 7; free(r[i]); size_t k; char *o = conv_("UTF-16LE", "UTF-8", chars(s), s->len * 2, &k); o[k] = 0; return r[i] = o; }
static FILE *fo(Str *s, const char *m) { return fopen(path8(s), m); } static int is_dir(Str *s) { struct stat t; return !stat(path8(s), &t) && S_ISDIR(t.st_mode); } static int has_dir(Str *s) { char *p = path8(s), *d = strrchr(p, '/'); if (!d) return 1; *d = 0; struct stat t; return !stat(p, &t); }
void move_(Str *x, Str *y) { if (access(path8(x), 0)) verr(53); if (!access(path8(y), 0)) verr(58); rename(path8(x), path8(y)); }
static void nap(double ms) { } static void idle(void) { } static int g_miss; static void missing_(Str *s) { if (g_miss) fprintf(stderr, "missing: %s\n", path8(s)); } static Str *ext_user(void) { return str8("user"); }
static void say(Str *s) { fputs(path8(s), stdout); } static void dbg(Str *s) { say(s); }
B_(f_msgbox) { if (!GIVEN(0)) verr(449); if (is_null(a[0])) verr(94); Str *m = cs(a[0]); say(cat(cat(str8("[msg] "), m), str8("\n"))); return INT(1); }
#define NO_(f) B_(f) { return VS(a_empty); }
NO_(f_inputbox) NO_(f_environ) NO_(f_command) NO_(f_getsetting) NO_(f_dir) NO_(f_curdir) B_(f_shell) { verr(53); } B_(f_doevents) { return I2(0); } B_(f_appactivate) { verr(5); } B_(f_sendkeys) { return UNDEF; } B_(f_beep) { return UNDEF; } B_(f_savesetting) { return UNDEF; } B_(f_delsetting) { return UNDEF; } B_(f_chdir) { return UNDEF; } B_(f_chdrive) { return UNDEF; }
B_(f_mkdir) { if (mkdir(path8(cs(a[0])), 0777)) verr(75); return UNDEF; } B_(f_rmdir) { if (rmdir(path8(cs(a[0])))) verr(76); return UNDEF; } B_(f_kill) { if (unlink(path8(cs(a[0])))) verr(53); return UNDEF; } B_(f_filecopy) { verr(53); }
B_(f_filelen) { struct stat t; if (stat(path8(cs(a[0])), &t)) verr(53); return INT(t.st_size); } B_(f_filedate) { verr(53); } B_(f_getattr) { struct stat t; if (stat(path8(cs(a[0])), &t)) verr(53); return INT(S_ISDIR(t.st_mode) ? 16 : 32); } B_(f_setattr) { return UNDEF; } B_(f_getobject) { verr(429); }
static V host_each(V v) { Obj *o = O(v); if (o->u.host.k == &K_list || o->u.host.k == &K_subs) return SLOT(o, 0); V w = items_xl(o); if (w) return w; verr(438); } static int keeps(Obj *o) { return 0; }
static Blob slurp(const char *p);
static Blob read_all(Str *p) { return slurp(path8(p)); } static Str *whole_path(Str *p) { return p; } static int write_all(Str *p, u8 *b, u32 n) { FILE *f = fopen(path8(p), "wb"); if (!f) return 0; fwrite(b, 1, n, f); fclose(f); return 1; }
static int text_w(Str *s, Style *t) { int w = 0; for (u32 i = 0; i < s->len; i++) w += chars(s)[i] > 255 ? 14 : 8; return w; }
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return floor(t.tv_sec * 1000.0 + t.tv_nsec / 1e6); }
#endif
