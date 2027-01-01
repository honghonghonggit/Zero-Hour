// 자바스크립트 파일을 실행하는 프로그램. 가짜 PC에서는 윈도우의 cscript.exe 자리에 들어가고, 리눅스에서는 공개 언어 시험을 돌리는 데 쓴다.
//   cscript a.js           가짜 PC. 옛 JScript처럼
//   js [-old] a.js b.js …  리눅스. 차례로 같은 바깥에서 돌린다
#define _GNU_SOURCE
#include "js.h"
#include "chartab.h"
#include "parse.h"
#include "obj.h"
#include "regex.h"
#include "run.h"
#include "lib.h"
#include "date.h"
#include "setup.h"

static u16 *utf8(const u8 *p, u32 n, u32 *out) {
  u16 *o = more((size_t)n * 2 + 2); u32 k = 0;
  for (u32 i = 0; i < n;) { u32 c = p[i++]; int m = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; if (m) c &= 0x3f >> m; while (m-- && i < n) c = c << 6 | (p[i++] & 63); if (c > 0xffff) c -= 0x10000, o[k++] = 0xd800 | c >> 10, o[k++] = 0xdc00 | (c & 0x3ff); else o[k++] = c; }
  *out = k; return o;
}
#ifdef _WIN32
#include <windows.h>
static double now_ms(void) { FILETIME f; GetSystemTimeAsFileTime(&f); u64 t = (u64)f.dwHighDateTime << 32 | f.dwLowDateTime; return floor((double)((int64_t)(t / 10000) - 11644473600000ll)); }
static void say(Str *s) {
  HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE); DWORD k; u16 *p = chars(s);
  int cp = GetFileType(h) == FILE_TYPE_DISK ? 949 : CP_UTF8; // 파일로 돌려놓았으면 한국어 윈도우처럼 949로, 화면이면 가짜 PC의 콘솔이 읽는 UTF-8로
  int n = WideCharToMultiByte(cp, 0, p, s->len, 0, 0, 0, 0); char *b = more(n + 1); WideCharToMultiByte(cp, 0, p, s->len, b, n, 0, 0); WriteFile(h, b, n, &k, 0); free(b);
}
static Src *load(const wchar_t *path) {
  HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return 0;
  DWORD n = GetFileSize(h, 0), k = 0; u8 *b = more(n + 2); ReadFile(h, b, n, &k, 0); CloseHandle(h); Src *s = more(sizeof *s);
  if (n >= 2 && b[0] == 0xff && b[1] == 0xfe) s->s = (u16 *)(b + 2), s->n = (n - 2) / 2; else if (n >= 3 && b[0] == 0xef && b[1] == 0xbb && b[2] == 0xbf) s->s = utf8(b + 3, n - 3, &s->n);
  else { // 진짜 wscript는 윈도우의 코드 쪽으로 읽는다. 여기서는 UTF-8로 맞으면 그렇게, 아니면 한국어 윈도우의 949로 읽는다
    int cp = CP_UTF8, fl = MB_ERR_INVALID_CHARS, k = MultiByteToWideChar(cp, fl, (char *)b, n, 0, 0); if (!k) cp = 949, fl = 0, k = MultiByteToWideChar(cp, fl, (char *)b, n, 0, 0);
    s->s = more(k * 2 + 2); s->n = MultiByteToWideChar(cp, fl, (char *)b, n, s->s, k); free(b);
  }
  s->name = str16(path, (u32)wcslen(path)); pin(s->name); return s;
}
#else
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return floor(t.tv_sec * 1000.0 + t.tv_nsec / 1e6); }
static void say(Str *s) { u16 *p = chars(s); for (u32 i = 0; i < s->len; i++) { u32 c = p[i]; if ((c & 0xfc00) == 0xd800 && i + 1 < s->len && (p[i + 1] & 0xfc00) == 0xdc00) c = 0x10000 + ((c & 0x3ff) << 10) + (p[++i] & 0x3ff); if (c < 0x80) putchar(c); else if (c < 0x800) putchar(0xc0 | c >> 6), putchar(0x80 | (c & 63)); else if (c < 0x10000) putchar(0xe0 | c >> 12), putchar(0x80 | (c >> 6 & 63)), putchar(0x80 | (c & 63)); else putchar(0xf0 | c >> 18), putchar(0x80 | (c >> 12 & 63)), putchar(0x80 | (c >> 6 & 63)), putchar(0x80 | (c & 63)); } }
static Src *load(const char *path) { FILE *f = fopen(path, "rb"); if (!f) return 0; u8 *b = 0; u32 n = 0, k; do { b = grow(b, n + 65536); k = (u32)fread(b + n, 1, 65536, f); n += k; } while (k); fclose(f); Src *s = more(sizeof *s); u32 bom = n >= 3 && b[0] == 0xef && b[1] == 0xbb ? 3 : 0; s->s = utf8(b + bom, n - bom, &s->n); free(b); s->name = str8(path); pin(s->name); return s; }
#endif
FN(echo) { Buf b = {0}; for (int i = 0; i < n; i++) { if (i) put(&b, ' '); putstr(&b, to_str(a[i])); } if (g_old) put(&b, 13); put(&b, 10); say(done(&b)); return UNDEF; }
static int g_quit = -1;
FN(quit) { g_quit = n ? to_i32(a[0]) : 0; fflush(stdout); exit(g_quit); }
/// 아무도 받지 않은 오류를 윈도우처럼 알린다: 파일(줄, 칸) Microsoft JScript runtime error: 까닭
static void tell(V e) {
  Str *m, *kind = 0; int syn = 0; char b[80];
  Src *src = g_where.src; u32 pos = g_where.pos;
  if (is_obj(e) && O(e)->h.a == C_ERROR) { Obj *o = O(e); m = to_str(oget(o, a_message)); kind = to_str(oget(o, a_name)); syn = g_where.syn; } else m = g_old ? str8("Exception thrown and not caught") : to_str(e);
  Buf o = {0};
  if (src) { u32 ln = 1, col = 1; for (u32 i = 0; i < pos && i < src->n; i++) if (src->s[i] == 10 || (src->s[i] == 13 && !(i + 1 < src->n && src->s[i + 1] == 10))) ln++, col = 1; else col++; putstr(&o, src->name); snprintf(b, 80, "(%u, %u) ", ln, col); puts8(&o, b); }
  if (g_old) puts8(&o, syn ? "Microsoft JScript compilation error: " : "Microsoft JScript runtime error: "); else if (kind) putstr(&o, kind), puts8(&o, ": ");
  putstr(&o, m); if (g_old) put(&o, 13); put(&o, 10); say(done(&o));
}
static NOINLINE int play(Src *s) {
  Try t; t.up = 0; t.fr = 0; g_try = &t; g_errsrc = 0;
  if (!__builtin_setjmp(t.jb)) { Fn *f = parse(s, 1); run_code(f, g_top, g_top, VO(g_global), 0); g_try = 0; return 0; }
  g_fr = 0; g_try = &t;
  if (!__builtin_setjmp(t.jb)) tell(g_exc);
  g_try = 0; g_fr = 0; return 3;
}
#ifdef _WIN32
int wmain(int ac, wchar_t **av) {
#else
int main(int ac, char **av) {
#endif
  char here; g_base = &here + 256; int i = 1, r = 0;
#ifdef _WIN32
  g_old = 1; g_bottom = &here - 7 * 1024 * 1024 - 524288; TIME_ZONE_INFORMATION z; GetTimeZoneInformation(&z); g_tz = -(double)(z.Bias + z.StandardBias); g_seed = GetTickCount() * 2654435761ull + 88172645463325252ull;
  if (ac > 1 && !wcscmp(av[1], L"-es5")) g_old = 0, i++; // 공개 언어 시험을 가짜 PC에서도 돌려 견줄 때만 쓴다
#else
  struct rlimit rl; if (getrlimit(RLIMIT_STACK, &rl)) return 9; if (!getenv("JS_STACK")) { rl.rlim_cur = 64 << 20; setrlimit(RLIMIT_STACK, &rl); setenv("JS_STACK", "1", 1); execv("/proc/self/exe", av); }
  g_bottom = &here - 15 * 1024 * 1024; g_seed = 88172645463325252ull; if (ac > 1 && !strcmp(av[1], "-old")) g_old = 1, i++;
#endif
  setup();
  method(g_global, "print", echo, 1); method(g_global, "quit", quit, 1);
  if (g_old) { Obj *w = mk(C_OBJECT, P_object); method(w, "Echo", echo, 1); method(w, "Quit", quit, 1); def(g_global, A("WScript"), VO(w), 0); }
  for (; i < ac && !r; i++) { Src *s = load(av[i]); if (!s) { fprintf(stderr, "cannot read\n"); return 2; } r = play(s); }
  fflush(stdout); return r;
}
