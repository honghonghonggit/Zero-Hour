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
#define L_(s) u##s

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
#ifdef _WIN32
static int g_gui;
/// wscript는 콘솔이 없어 창으로 보여 준다
static void box(Str *s, int bad) { wchar_t *p = more(s->len * 2 + 2); memcpy(p, chars(s), s->len * 2); MessageBoxW(0, p, L"Windows Script Host", bad ? MB_ICONERROR : 0); free(p); }
#else
enum { g_gui };
static void box(Str *s, int bad) {}
#endif
FN(echo) { Buf b = {0}; for (int i = 0; i < n; i++) { if (i) put(&b, ' '); putstr(&b, to_str(a[i])); } if (g_gui) { box(done(&b), 0); return UNDEF; } if (g_old) put(&b, 13); put(&b, 10); say(done(&b)); return UNDEF; }
static int g_quit = -1;
FN(quit) { g_quit = n ? to_i32(a[0]) : 0; fflush(stdout); exit(g_quit); }
/// 아무도 받지 않은 오류를 윈도우처럼 알린다: 파일(줄, 칸) Microsoft JScript runtime error: 까닭
static void tell(V e) {
  Str *m, *kind = 0; int syn = 0; char b[80];
  Src *src = g_where.src; u32 pos = g_where.pos;
  if (is_obj(e) && O(e)->h.a == C_ERROR) { Obj *o = O(e); m = to_str(oget(o, a_message)); kind = to_str(oget(o, a_name)); syn = g_where.syn; } else m = g_old ? str8("Exception thrown and not caught") : to_str(e);
  Buf o = {0}; u32 ln = 1, col = 1;
  if (src) { for (u32 i = 0; i < pos && i < src->n; i++) if (src->s[i] == 10 || (src->s[i] == 13 && !(i + 1 < src->n && src->s[i + 1] == 10))) ln++, col = 1; else col++; if (!g_gui) { putstr(&o, src->name); snprintf(b, 80, "(%u, %u) ", ln, col); puts8(&o, b); } }
  if (g_gui) { // 한국어 윈도우의 wscript가 띄우는 창과 같은 차례로
    static const u16 w[] = L_("스크립트:\t\n줄:\t\n문자:\t\n오류:\t\n코드:\t"); int part = 0; V num = is_obj(e) && O(e)->h.a == C_ERROR ? oget(O(e), A("number")) : UNDEF;
    for (const u16 *q = w;; q++) {
      if (*q != 10 && *q) { put(&o, *q); continue; }
      if (part == 0 && src) putstr(&o, src->name); else if (part == 1 || part == 2) { snprintf(b, 80, "%u", part == 1 ? ln : col); puts8(&o, b); } else if (part == 3) putstr(&o, m); else if (part == 4) { snprintf(b, 80, "%08X", is_num(num) ? to_i32(num) : 0x800a139e); puts8(&o, b); }
      put(&o, 10); part++; if (!*q) break;
    }
    static const u16 w2[] = L_("원본:\tMicrosoft JScript "); puts16(&o, w2, LEN(w2) - 1); puts8(&o, syn ? "compilation error" : "runtime error"); box(done(&o), 1); return;
  }
  if (g_old) puts8(&o, syn ? "Microsoft JScript compilation error: " : "Microsoft JScript runtime error: "); else if (kind) putstr(&o, kind), puts8(&o, ": ");
  putstr(&o, m); if (g_old) put(&o, 13); put(&o, 10); say(done(&o));
}
#ifdef _WIN32
#include "host.h"
#include <stddef.h>
/// 범인 찾기가 되감은 순간의 메모리에서 "지금 어느 함수의 몇째 줄인가"를 읽는 데 쓰는 이정표. 자리를 모두 여기 적어 두어 구조체가 바뀌어도 맞는다(core/src/script.rs)
__declspec(dllexport) const void *const ZhScript[] = {&g_fr, &g_doing, (void *)offsetof(Frame, fn), (void *)offsetof(Frame, at), (void *)offsetof(Frame, up), (void *)offsetof(Fn, name), (void *)offsetof(Fn, hint), (void *)offsetof(Fn, kind), (void *)offsetof(Fn, src), (void *)offsetof(Fn, from),
  (void *)offsetof(Node, t), (void *)offsetof(Node, op), (void *)offsetof(Node, pos), (void *)offsetof(Str, s), (void *)offsetof(Str, len), (void *)N_BIN, (void *)N_ASGOP};
#else
static void host_drop(Obj *o) {} static V host_call(Obj *o, Str *k, V *a, int n) { return UNDEF; } static V host_get(Obj *o, Str *k) { return UNDEF; } static V host_prim(Obj *o) { return UNDEF; } static void host_put(Obj *o, Str *k, V *a, int n) {} static int host_odd(Obj *o) { return 0; }
#endif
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
  g_old = 1; g_bottom = &here - 7 * 1024 * 1024 - 524288; TIME_ZONE_INFORMATION z; GetTimeZoneInformation(&z); g_tz = -(double)(z.Bias + z.StandardBias); 
  if (ac > 1 && !wcscmp(av[1], L"-es5")) g_old = 0, i++; // 공개 언어 시험을 가짜 PC에서도 돌려 견줄 때만 쓴다
#else
  struct rlimit rl; if (getrlimit(RLIMIT_STACK, &rl)) return 9; if (!getenv("JS_STACK")) { rl.rlim_cur = 64 << 20; setrlimit(RLIMIT_STACK, &rl); setenv("JS_STACK", "1", 1); execv("/proc/self/exe", av); }
  g_bottom = &here - 15 * 1024 * 1024; g_seed = 88172645463325252ull; if (ac > 1 && !strcmp(av[1], "-old")) g_old = 1, i++;
#endif
  setup();
  method(g_global, "print", echo, 1); method(g_global, "quit", quit, 1);
#ifdef _WIN32
  GetModuleFileNameW(0, g_exe, 1024); g_gui = ends(g_exe, L"wscript.exe"); if (g_old) host_setup();
  for (; i < ac && av[i][0] == '/' && av[i][1] == '/'; i++); // //B //Nologo //E:jscript 따위
  if (i < ac) { int j = i; for (int k = i + 1; k < ac; k++) if (wcsncmp(av[k], L"//", 2)) av[++j] = av[k]; g_args = av + i + 1; g_argn = j - i; ac = j + 1; GetFullPathNameW(av[i], 1024, g_script, 0); av[i] = g_script; if (g_old) ac = i + 1; }
#else // 견주는 쪽은 말만 시험한다
  if (g_old) { Obj *w = mk(C_OBJECT, P_object); method(w, "Echo", echo, 1); method(w, "Quit", quit, 1); def(g_global, A("WScript"), VO(w), 0); }
#endif
  for (; i < ac && !r; i++) { Src *s = load(av[i]); if (!s) { fprintf(stderr, "cannot read\n"); return 2; } r = play(s); }
  fflush(stdout); return r;
}
