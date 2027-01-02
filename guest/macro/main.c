// 엑셀 자리에 들어가는 프로그램. 엑셀 파일을 열어 매크로를 꺼내고, 열 때 저절로 도는 매크로를 돌린다. 칸과 화면은 아직 없다(15번).
//   EXCEL.EXE a.xlsm              가짜 PC
//   vba [-en] [-run 이름] a.bas…  리눅스. 글로 된 모듈을 돌린다(score/vba.py)
//   vba -d a.xls   꺼낸 글을 적는다      vba -p a.xls   모듈마다 읽히는지 본다
#define _GNU_SOURCE
#define VBA
#include "../script/js.h"
#include "../script/chartab.h"
#include "../script/parse.h"
#include "../script/obj.h"
#include "../script/regex.h"
#include "../script/run.h"
#include "../script/lib.h"
#include "../script/date.h"
#include "../script/setup.h"
#ifdef _WIN32
enum { g_gui = 1 };
#define make make_
#include "../script/host.h"
#undef make
#define make vb_make
#include <stddef.h>
#else
#include "../script/kind.h"
static void host_drop(Obj *o) {}
#endif
#include "names.h"
#include "parse.h"
#include "val.h"
#include "run.h"
#include "vlib.h"
#include "pack.h"
#include "app.h"
#include "file.h"
#include "sys.h"
#include "decl.h"
#ifdef _WIN32
static double now_ms(void) { FILETIME f; GetSystemTimeAsFileTime(&f); u64 t = (u64)f.dwHighDateTime << 32 | f.dwLowDateTime; return floor((double)((int64_t)(t / 10000) - 11644473600000ll)); }
static Obj *make(Str *s) { if (like(s, "VBScript.RegExp")) return rx_new(); return make_(s); }
#else
static Obj *make(Str *s) { if (like(s, "VBScript.RegExp")) return rx_new(); return 0; }
#endif
static void vb_roots(void) { mark(g_kept); mark(g_sinks); mark(g_err.desc); mark(g_err.src); mark(g_tdesc); mark(g_tsrc); mark(g_clip.s ? g_clip.s->obj : 0); mark(g_find.what); sheet_roots(); }
static Mod *add_mod(Str *name, u16 *s, u32 n, int cls) { Mod *m = &g_mods[g_modn++]; memset(m, 0, sizeof *m); m->raw = name; keep(VS(name)); m->name = lower(chars(name), name->len); m->src.s = s; m->src.n = n; m->src.name = name; m->cls = cls; return m; }
static NOINLINE int read_mod(Mod *m) { // 못 읽으면 까닭을 적어 둔다
  Try t; t.up = g_try; t.fr = g_fr; g_try = &t; if (!__builtin_setjmp(t.jb)) { P p = {0}; p.m = m; module(&p); g_try = t.up; return 1; } g_try = t.up; caught(); m->err = g_tdesc; keep(VS(m->err)); m->np = m->nv = m->nr = 0; return 0;
}
static u32 line_of(Src *s, u32 pos) { u32 n = 1; for (u32 i = 0; i < pos && i < s->n; i++) n += s->s[i] == 10; return n; }
static void tell(void) { // 아무도 받지 않은 오류. 진짜 엑셀처럼 창을 띄운다
  if (g_end) return; caught(); Buf b = {0}; char z[80];
  #ifdef _WIN32
  if (!g_test) { if (g_thrown == -1) putstr(&b, g_tdesc); else { static const u16 w[] = u"런타임 오류 '"; puts16(&b, w, LEN(w) - 1); snprintf(z, 80, "%d':\n\n", g_thrown); puts8(&b, z); putstr(&b, g_tdesc); } MessageBoxW(0, wide(done(&b)), L"Microsoft Visual Basic", MB_ICONEXCLAMATION); return; }
  #endif
  if (g_thrown == -1) putstr(&b, g_tdesc); else { snprintf(z, 80, "Run-time error '%d': ", g_thrown); puts8(&b, z); putstr(&b, g_tdesc); } put(&b, 10); say(done(&b));
}
static NOINLINE int safely(Proc *p, Obj *inst, V *a, int n, V *out) { Try t; t.up = 0; t.fr = 0; g_fr = 0; g_try = &t; if (!__builtin_setjmp(t.jb)) { V v = call_v(p, inst, a, n); if (out) *out = v; g_try = 0; return 1; } g_fr = 0; g_try = &t; if (!__builtin_setjmp(t.jb)) tell(); g_try = 0; return 0; }
static Proc *find_sub(Str *s, Mod **mo) { // "모듈.이름", "책!이름", "이름"
  s = lower(chars(s), s->len); u16 *c = chars(s); u32 i = s->len; while (i && c[i - 1] != '!') i--; c += i; u32 n = s->len - i; if (n && c[0] == '\'') c++, n--; u32 d = 0; while (d < n && c[d] != '.') d++; Mod *only = 0; if (d < n) { only = mod_of(atom16(c, d, 0)); c += d + 1; n -= d + 1; } Str *k = atom16(c, n, 0);
  for (u32 q = 0; q < g_modn; q++) if ((!only || only == &g_mods[q]) && (only || !g_mods[q].cls)) { Proc *p = proc_of(&g_mods[q], k, 3); if (p) { *mo = &g_mods[q]; return p; } } return 0;
}
static V x_run(Str *what, V *a, int n) { Mod *m; Proc *p = find_sub(what, &m); if (!p) verr_f(1004, "Cannot run the macro '%s'. The macro may not be available in this workbook or all macros may be disabled.", what); V *b = alloca(n * 8 + 8); for (int i = 0; i < n; i++) b[i] = from_h(a[i]); return to_h(call_v(p, home(m), b, n)); }
static void run_named(const char *s, int docs) { Str *k = A(s); for (u32 i = 0; i < g_modn && !g_end; i++) if (docs ? g_mods[i].cls == 2 : !g_mods[i].cls) { Proc *p = proc_of(&g_mods[i], k, 1); if (p && p->npar == 0) { safely(p, home(&g_mods[i]), 0, 0, 0); if (!docs) return; } } }
static void later(void) { // OnTime으로 미룬 것을 시각 차례로
  for (int k = 0; k < 1000 && !g_end; k++) { Obj *best = 0; for (u32 i = 0; i < g_later->len; i++) { Obj *q = O(g_later->el[i]); if (is_str(q->el[1]) && (!best || dbl(q->el[0]) < dbl(best->el[0]))) best = q; } if (!best) return; double t = dbl(best->el[0]), ms = (t < 1 ? t - (wall() - floor(wall())) : t - wall()) * DAY; if (ms > 0) nap(ms); Str *s = S(best->el[1]); best->el[1] = UNDEF; Mod *m; Proc *p = find_sub(s, &m); if (p) safely(p, home(m), 0, 0, 0); }
}
static void run_plain(const char *s) { Str *k = A(s); for (u32 i = 0; i < g_modn; i++) if (!g_mods[i].cls) { Proc *p = proc_of(&g_mods[i], k, 1); if (p && !p->npar) { call_v(p, home(&g_mods[i]), 0, 0); return; } } }
/// 책을 열면 도는 매크로들. 안전 설정에서 콘텐츠 사용을 누른 뒤에 돈다
static void opening(void) { run_named("workbook_open", 1); run_named("document_open", 1); run_named("auto_open", 0); run_named("autoopen", 0); later(); }
#ifdef _WIN32
#include "view.h"
#endif
static void start(void) { g_kept = arr(0); g_sinks = arr(0); app_open(); }
static void use(Project *pr) { g_mods = more((pr->n + 1) * sizeof *g_mods); for (u32 i = 0; i < pr->n; i++) add_mod(pr->m[i].name, pr->m[i].s, pr->m[i].n, pr->m[i].cls); for (u32 i = 0; i < g_modn; i++) read_mod(&g_mods[i]); }
/// 코드 이름이 적히지 않은 시트는 문서 모듈의 차례로 짝짓는다
static void name_docs(void) { i32 k = 0; for (u32 i = 0; i < g_modn && k < g_this->n; i++) { if (g_mods[i].cls != 2 || like(g_mods[i].raw, "ThisWorkbook") || !text_cmp(g_mods[i].raw, g_this->code, 1)) continue; if (!g_this->s[k]->code->len) g_this->s[k]->code = g_mods[i].raw; k++; } }
#ifdef _WIN32
/// 범인 찾기가 되감은 순간에 "어느 함수의 몇째 줄인가"를 읽는 이정표. 자바스크립트 실행기의 것과 같은 차례다(core/src/script.rs)
__declspec(dllexport) const void *const ZhScript[] = {&g_fr, &g_doing, (void *)offsetof(Frame, fn), (void *)offsetof(Frame, at), (void *)offsetof(Frame, up), (void *)offsetof(Fn, name), (void *)offsetof(Fn, hint), (void *)offsetof(Fn, kind), (void *)offsetof(Fn, src), (void *)offsetof(Fn, from),
  (void *)offsetof(N, t), (void *)offsetof(N, op), (void *)offsetof(N, pos), (void *)offsetof(Str, s), (void *)offsetof(Str, len), (void *)E_BIN, (void *)99};
static Blob slurp(const wchar_t *p) { HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return (Blob){0}; DWORD n = GetFileSize(h, 0), k = 0; u8 *b = more(n + 2); ReadFile(h, b, n, &k, 0); CloseHandle(h); return (Blob){b, k}; }
#define C_(s) wcscmp(av[i], L##s)
int wmain(int ac, wchar_t **av) {
#else
#include <sys/resource.h>
static Blob slurp(const char *p) { FILE *f = fopen(p, "rb"); u8 *b = 0; u32 n = 0, k; if (!f) return (Blob){0}; do { b = grow(b, n + 65536); k = (u32)fread(b + n, 1, 65536, f); n += k; } while (k); fclose(f); return (Blob){b, n}; }
static void jtext(const u16 *s, u32 n) { putchar('"'); for (u32 i = 0; i < n; i++) printf("\\u%04x", s[i]); putchar('"'); }
static void jcell(V v) { if (v == EMPTY) printf("null"); else if (is_str(v)) jtext(chars(S(v)), S(v)->len); else if (vt(v) == VT_BOOL) printf(v == TRUE_ ? "true" : "false"); else if (is_xerr(v)) { Str *e = err_name(v); printf("{\"e\":"); jtext(chars(e), e->len); printf("}"); } else printf("%.17g", numv(v)); }
static int dump_cells(int again) { // 시험용: 칸마다 [시트, 줄, 열, 값, 식, 보이는 글, (다시 셈한 값)]
  printf("["); int c = 0; for (i32 i = 0; i < g_this->n; i++) { Sheet *s = g_this->s[i]; for (i32 r = 0; r < s->nr; r++) for (i32 k = 0; k < s->rows[r].n; k++) { Cell *x = &s->rows[r].x[k]; if (x->v == EMPTY && !x->f) continue; i32 cc = s->rows[r].c[k], rr = s->rows[r].r; V v = x->v; if (again && !x->f) continue; printf(c++ ? ",\n[%d,%d,%d," : "[%d,%d,%d,", i, rr, cc); jcell(v); printf(","); if (x->f) jtext(chars(x->f->s), x->f->s->len); else printf("null"); printf(","); Str *t = cell_fmt(v, g_sty[x->st].fmt, 0); jtext(chars(t), t->len); if (again) { u32 old = x->f->tick; x->f->tick = g_tick - 1; calc_cell(s, rr, cc, x); x = at_rc(s, rr, cc); printf(","); if (x->f->bad) printf("\"(bad)\""); else jcell(x->v); x->v = v; x->f->tick = old; } printf("]"); } } printf("]\n"); return 0; }
#define C_(s) strcmp(av[i], s)
int main(int ac, char **av) {
#endif
  char here; g_base = &here + 256; g_old = 1; int i = 1, way = 0, texts = 0; Str *run = 0;
#ifdef _WIN32
  g_bottom = &here - 7 * 1024 * 1024 - 524288; TIME_ZONE_INFORMATION z; GetTimeZoneInformation(&z); g_tz = -(double)(z.Bias + z.StandardBias); GetModuleFileNameW(0, g_exe, 1024);
#else
  struct rlimit rl; if (getrlimit(RLIMIT_STACK, &rl)) return 9; if (!getenv("JS_STACK")) { rl.rlim_cur = 64 << 20; setrlimit(RLIMIT_STACK, &rl); setenv("JS_STACK", "1", 1); execv("/proc/self/exe", av); } g_bottom = &here - 15 * 1024 * 1024; g_seed = 88172645463325252ull;
#endif
  setup(); start();
  for (; i < ac && av[i][0] == '-'; i++) { if (!C_("-en")) g_ko = 0; else if (!C_("-d")) way = 1; else if (!C_("-p")) way = 2; else if (!C_("-cells")) way = 3; else if (!C_("-again")) way = 4; else if (!C_("-write")) way = 5; else if (!C_("-run")) { char b[80]; int k = 0; for (i++; av[i][k] && k < 79; k++) b[k] = (char)av[i][k]; b[k] = 0; run = str8(b); keep(VS(run)); texts = 1; }
#ifndef _WIN32
    else if (!C_("-miss")) g_miss = 1;
#endif
  }
#ifdef _WIN32
  g_test = texts;
#else
  if (way && way < 3) { Project pr; Blob f = slurp(av[i]); int ok = load_project(f, &pr); if (way == 1) { printf("["); for (u32 k = 0; ok && k < pr.n; k++) { printf(k ? ",[" : "["); jtext(chars(pr.m[k].name), pr.m[k].name->len); printf(",%d,", pr.m[k].cls); jtext(pr.m[k].s, pr.m[k].n); printf("]"); } printf("]\n"); return 0; }
    if (!ok) { printf("no macros\n"); return 1; } use(&pr); for (u32 k = 0; k < g_modn; k++) printf("%s\t%d\t%u\t%s\n", path8(g_mods[k].raw), g_mods[k].cls, g_mods[k].np, g_mods[k].err ? path8(g_mods[k].err) : "ok"); return 0; }
#endif
  if (texts) { // 글로 된 모듈
    g_mods = more((ac - i + 1) * sizeof *g_mods); for (; i < ac; i++) { Blob f = slurp(av[i]); u32 n; if (f.n > 3 && f.p[0] == 0xef) f.p += 3, f.n -= 3; u16 *s = to16(f, 65001, &n); Buf nm = {0}; int k = 0, d = 0; for (; av[i][k]; k++) if (av[i][k] == '/' || av[i][k] == '\\') d = k + 1; for (; av[i][d] && av[i][d] != '.'; d++) put(&nm, av[i][d]); int cls = 0; while (av[i][d]) d++; cls = d > 4 && av[i][d - 1] == 's' && av[i][d - 2] == 'l'; add_mod(done(&nm), s, n, cls); }
    int bad = 0; for (u32 k = 0; k < g_modn; k++) if (!read_mod(&g_mods[k])) { Buf b = {0}; putstr(&b, g_mods[k].raw); puts8(&b, ": "); putstr(&b, g_mods[k].err); put(&b, 10); say(done(&b)); bad = 1; } if (bad) return 4;
    if (!g_this) g_this = g_cur = blank_book(); Mod *m; Proc *p = find_sub(run, &m); if (!p) { say(str8("no such macro\n")); return 5; } V out = UNDEF; int ok = safely(p, home(m), 0, 0, &out); if (ok && out != UNDEF) { Try t; t.up = 0; t.fr = 0; g_try = &t; if (!__builtin_setjmp(t.jb)) say(cat(cs(out), str8("\n"))); g_try = 0; } later(); fflush(stdout); return ok ? 0 : 3;
  }
  if (i >= ac) return 1; Blob f = slurp(av[i]); Project pr;
#ifdef _WIN32
  static wchar_t full[1024]; GetFullPathNameW(av[i], 1024, full, 0); Str *nm = WIDE(full);
#else
  Str *nm = str8(av[i]);
#endif
  if (!f.p) return 1; g_this = load_book(f); if (!g_this) g_this = f.n && g32(f, 0) != 0x04034b50 && g32(f, 0) != 0xe011cfd0 ? csv_read(f) : blank_book(); g_cur = g_this; name_book(g_this, nm); int has = load_project(f, &pr); if (has) use(&pr), name_docs();
#ifndef _WIN32
  if (way == 3) return dump_cells(0); if (way == 4) return dump_cells(1); if (way == 5) { u32 n; u8 *d = x_write(g_this, &n, 1); fwrite(d, 1, n, stdout); return 0; }
#endif
#ifdef _WIN32
  view_open(has); view_loop(opening); return 0;
#endif
  if (has) opening(); fflush(stdout); return 0;
}
