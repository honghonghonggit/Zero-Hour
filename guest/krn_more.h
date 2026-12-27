// kernel32의 나머지: 말과 달력, 리소스 훑기, 섬유(fiber), 가짜 PC에 없는 것들
#pragma once
int K DeleteFileW(const wch *);
int K MoveFileExW(const wch *, const wch *, u32);
int K CopyFileW(const wch *, const wch *, int);
void *K VirtualAlloc(void *, u32, u32, u32);
int K VirtualFree(void *, u32, u32);

// ---- 화면에 쓸 말: 언제나 영어(미국) 하나 ----

static int langs(u32 flags, u32 *n, wch *b, u32 *cap) {
  const wch *s = flags & 4 ? L"0409\0" : L"en-US\0"; u32 need = lenw(s) + 2;
  if (n) *n = 1;
  if (b && *cap < need) { *cap = need; SetLastError(122); return 0; }
  if (b) memcpy(b, s, 2 * need);
  *cap = need;
  return 1;
}
int API GetThreadPreferredUILanguages(u32 f, u32 *n, wch *b, u32 *cap) { return langs(f, n, b, cap); }
int API GetUserPreferredUILanguages(u32 f, u32 *n, wch *b, u32 *cap) { return langs(f, n, b, cap); }
int API GetSystemPreferredUILanguages(u32 f, u32 *n, wch *b, u32 *cap) { return langs(f, n, b, cap); }
int API GetProcessPreferredUILanguages(u32 f, u32 *n, wch *b, u32 *cap) { return langs(f, n, b, cap); }
int API SetThreadPreferredUILanguages(u32 f, const wch *s, u32 *n) { if (n) *n = s && *s ? 1 : 0; return 1; }
int API SetProcessPreferredUILanguages(u32 f, const wch *s, u32 *n) { if (n) *n = s && *s ? 1 : 0; return 1; }

// ---- 달력은 그레고리력 하나 ----

static const wch *cal(u32 t) { return t == 1 ? L"1" : t == 2 ? L"Gregorian Calendar" : t == 3 ? L"0" : t == 4 ? L"A.D." : t == 5 ? L"M/d/yyyy" : t == 6 ? L"dddd, MMMM d, yyyy" : NULL; }
int API EnumCalendarInfoW(int (STD *f)(wch *), u32 lang, u32 id, u32 t) { const wch *s = cal(t); if (!s) { SetLastError(1004); return 0; } f((wch *)s); return 1; }
int API EnumCalendarInfoA(int (STD *f)(char *), u32 lang, u32 id, u32 t) { const wch *s = cal(t); char b[64]; if (!s) { SetLastError(1004); return 0; } narrow(b, s, lenw(s) + 1); f(b); return 1; }
int API EnumCalendarInfoExW(int (STD *f)(wch *, u32), u32 lang, u32 id, u32 t) { const wch *s = cal(t); if (!s) { SetLastError(1004); return 0; } f((wch *)s, 1); return 1; }
int API GetCurrencyFormatW(u32 lang, u32 flags, const wch *v, const void *fmt, wch *o, int cap) {
  wch b[80]; int neg = *v == '-', n = GetNumberFormatW(lang, 0, v + neg, NULL, b, 76) - 1, all = n + 1 + 2 * neg + 1;
  if (n < 0) return 0;
  if (!cap) return all;
  if (cap < all) { SetLastError(122); return 0; }
  if (neg) *o++ = '(';
  *o++ = '$'; memcpy(o, b, 2 * n); o += n;
  if (neg) *o++ = ')';
  *o = 0;
  return all;
}

// ---- 리소스 훑기 ----

typedef int (STD *Each3)(void *, const void *, uptr);
static const void *entry_name(Dir *r, u32 n, wch *b) { if (!(n >> 31)) return (void *)n; wch *s = (wch *)((u32)r + (n & 0x7fffffff)); u32 k = *s < 127 ? *s : 127; memcpy(b, s + 1, 2 * k); b[k] = 0; return b; }
static int types(void *m, Each3 f, uptr arg, int wide) {
  if (!m) m = GetModuleHandleW(NULL);
  Dir *r = res_root((u32)m & ~3); wch b[128];
  if (!r) { SetLastError(1812); return 0; }
  for (u32 i = 0; i < r->named + r->ids; i++) { const void *p = entry_name(r, r->e[i].name, b); if (!wide && p == b) narrow((char *)b, b, lenw(b) + 1); if (!f(m, p, arg)) return 0; }
  return 1;
}
int API EnumResourceTypesW(void *m, Each3 f, uptr arg) { return types(m, f, arg, 1); }
int API EnumResourceTypesA(void *m, Each3 f, uptr arg) { return types(m, f, arg, 0); }
typedef int (STD *Each4)(void *, const void *, void *, uptr);
typedef struct { Each4 f; const void *type; uptr arg; } NameA;
static int STD name_a(void *m, const wch *t, wch *n, uptr p) { NameA *a = (NameA *)p; char b[128]; if ((u32)n >> 16) { narrow(b, n, lenw(n) + 1); n = (wch *)b; } return a->f(m, a->type, n, a->arg); }
int API EnumResourceNamesA(void *m, const char *type, Each4 f, uptr arg) { NameA a = {f, type, arg}; wch *t = (u32)type >> 16 ? widen(type, -1) : (wch *)type; int r = EnumResourceNamesW(m, t, name_a, (uptr)&a); if ((u32)type >> 16) release(t); return r; }
typedef int (STD *Each5)(void *, const void *, const void *, u16, uptr);
static int languages(void *m, const wch *type, const wch *name, const void *t, const void *n, Each5 f, uptr arg) {
  if (!m) m = GetModuleHandleW(NULL);
  Dir *r = res_root((u32)m & ~3); u32 o = r ? res_find(r, r, type) : 0;
  if (o) o = res_find(r, (Dir *)((u32)r + (o & 0x7fffffff)), name);
  if (!o) { SetLastError(1814); return 0; }
  Dir *d = (Dir *)((u32)r + (o & 0x7fffffff));
  for (u32 i = 0; i < d->named + d->ids; i++) if (!f(m, t, n, d->e[i].name, arg)) return 0;
  return 1;
}
int API EnumResourceLanguagesW(void *m, const wch *t, const wch *n, Each5 f, uptr arg) { return languages(m, t, n, t, n, f, arg); }
int API EnumResourceLanguagesA(void *m, const char *t, const char *n, Each5 f, uptr arg) {
  wch *a = (u32)t >> 16 ? widen(t, -1) : (wch *)t, *b = (u32)n >> 16 ? widen(n, -1) : (wch *)n; int r = languages(m, a, b, t, n, f, arg);
  if ((u32)t >> 16) release(a);
  if ((u32)n >> 16) release(b);
  return r;
}

// ---- 섬유: 프로그램이 스스로 차례를 넘기는 실행 줄기. 스택과 예외 고리를 바꿔 끼운다 ----

typedef struct { void *arg; uptr esp; u32 seh, top, low; void *stack; void (STD *f)(void *); } Fiber;
#define FIB PICK(0x10, 0x20)
void fiber_swap(uptr *save, uptr to);
#ifdef _WIN64
#define SWAPX(op) op(6, 0x00) op(7, 0x10) op(8, 0x20) op(9, 0x30) op(10, 0x40) op(11, 0x50) op(12, 0x60) op(13, 0x70) op(14, 0x80) op(15, 0x90)
#define PUTX(r, o) " movaps %xmm" #r "," #o "(%rsp)\n"
#define GETX(r, o) " movaps " #o "(%rsp),%xmm" #r "\n"
__asm__(".globl fiber_swap\nfiber_swap:\n push %rbp\n push %rbx\n push %rsi\n push %rdi\n push %r12\n push %r13\n push %r14\n push %r15\n sub $0xa8,%rsp\n" SWAPX(PUTX)
  " mov %rsp,(%rcx)\n mov %rdx,%rsp\n" SWAPX(GETX) " add $0xa8,%rsp\n pop %r15\n pop %r14\n pop %r13\n pop %r12\n pop %rdi\n pop %rsi\n pop %rbx\n pop %rbp\n ret\n");
#else
__asm__(".globl _fiber_swap\n_fiber_swap:\n push %ebp\n push %ebx\n push %esi\n push %edi\n mov 20(%esp),%eax\n mov 24(%esp),%ecx\n mov %esp,(%eax)\n mov %ecx,%esp\n pop %edi\n pop %esi\n pop %ebx\n pop %ebp\n ret\n");
#endif
static void fiber_run(void) { Fiber *f = (Fiber *)fs_get(FIB); f->f(f->arg); ExitThread(1); }
void *API ConvertThreadToFiber(void *arg) { Fiber *f = alloc(sizeof *f); f->arg = arg; fs_set(FIB, (u32)f); return f; }
void *API ConvertThreadToFiberEx(void *arg, u32 flags) { return ConvertThreadToFiber(arg); }
int API ConvertFiberToThread(void) { release((void *)fs_get(FIB)); fs_set(FIB, 0); return 1; }
void *API CreateFiber(u32 size, void (STD *run)(void *), void *arg) {
  Fiber *f = alloc(sizeof *f); if (size < 0x10000) size = 0x100000; size = size + 0xffff & ~0xffff;
  f->stack = VirtualAlloc(NULL, size, 0x3000, 4);
  if (!f->stack) { release(f); return NULL; }
  f->arg = arg; f->f = run; f->low = (u32)f->stack; f->top = f->low + size; f->seh = ~0u;
  uptr *s = (uptr *)(uptr)(f->top - PICK(64, 0x208)); s[PICK(4, 29)] = (uptr)fiber_run; f->esp = (uptr)s; // 바꿔 끼울 때 꺼낼 레지스터 다음 칸이 돌아갈 자리다
  return f;
}
void *API CreateFiberEx(u32 commit, u32 size, u32 flags, void *run, void *arg) { return CreateFiber(size, run, arg); }
void API SwitchToFiber(Fiber *t) {
  Fiber *me = (Fiber *)fs_get(FIB);
  if (t == me) return;
  me->seh = fs_get(0); me->top = fs_get(TOP); me->low = fs_get(LOW);
  fs_set(0, t->seh); fs_set(TOP, t->top); fs_set(LOW, t->low); fs_set(FIB, (u32)t);
  fiber_swap(&me->esp, t->esp);
}
void API DeleteFiber(Fiber *f) { if (f == (Fiber *)fs_get(FIB)) ExitThread(1); if (f->stack) VirtualFree(f->stack, 0, 0x8000); release(f); }
int API IsThreadAFiber(void) { return fs_get(FIB) >> 16 != 0; }

// ---- 그 밖 ----

int API ReplaceFileW(const wch *to, const wch *from, const wch *keep, u32 f, void *a, void *b) { if (GetFileAttributesW(to) == ~0u || GetFileAttributesW(from) == ~0u) { SetLastError(2); return 0; } if (keep && !MoveFileExW(to, keep, 1)) return 0; return MoveFileExW(from, to, 1); }
int API ReplaceFileA(const char *to, const char *from, const char *keep, u32 f, void *a, void *b) { wch *x = widen(to, -1), *y = widen(from, -1), *z = widen(keep, -1); int r = ReplaceFileW(x, y, z, f, a, b); release(x); release(y); release(z); return r; }
void API DebugBreak(void) { __asm__("int3"); }
int API GetSystemPowerStatus(u8 *s) { s[0] = 1; s[1] = 128; s[2] = 255; s[3] = 0; ((u32 *)s)[1] = ((u32 *)s)[2] = ~0u; return 1; } // 벽 전원에 꽂혀 있고 배터리는 없다
int API GetProcessWorkingSetSize(void *p, uptr *lo, uptr *hi) { *lo = 204800; *hi = 1413120; return 1; }
int API GetSystemTimeAdjustment(u32 *a, u32 *b, int *off) { *a = *b = 156250; *off = 1; return 1; }
u32 API GetSystemWow64DirectoryW(wch *b, u32 n) { SetLastError(120); return 0; } // 32비트 윈도우에는 없는 폴더
u32 API GetSystemWow64DirectoryA(char *b, u32 n) { SetLastError(120); return 0; }
int API SetSystemTime(const void *t) { SetLastError(1314); return 0; } // 관리자가 아니면 시계를 못 고친다
int API SetLocalTime(const void *t) { SetLastError(1314); return 0; }
int API GetNumaNodeProcessorMaskEx(u16 n, u16 *a) { memset(a, 0, PICK(12, 16)); if (n) { SetLastError(87); return 0; } *(u32 *)a = 1; return 1; }
/** 어느 처리기에서 돌지: 묶음 0의 처리기 하나뿐이다 */
int API GetThreadGroupAffinity(void *t, u32 *o) { memset(o, 0, PICK(12, 16)); o[0] = 1; return 1; }
int API GetLogicalProcessorInformationEx(u32 kind, u8 *o, u32 *cap) {
  // 핵심, 메모리 묶음, 칩은 44바이트(64비트는 48)이고 처리기 묶음은 76바이트(80). 캐시(2)는 모른다고 하지 않고 목록에서 뺀다
  static const u8 KIND[] = {0, 1, 3, 4}; u32 n = 0;
  for (int i = 0; i < 4; i++) if (kind == 0xffff || kind == KIND[i]) n += KIND[i] == 4 ? PICK(76, 80) : PICK(44, 48);
  if (*cap < n || !o) { *cap = n; SetLastError(122); return 0; }
  *cap = n; memset(o, 0, n);
  for (int i = 0; i < 4; i++) if (kind == 0xffff || kind == KIND[i]) {
    u32 z = KIND[i] == 4 ? PICK(76, 80) : PICK(44, 48); *(u32 *)o = KIND[i]; ((u32 *)o)[1] = z;
    if (KIND[i] == 4) { *(u16 *)(o + 8) = *(u16 *)(o + 10) = 1; o[32] = o[33] = 1; *(u32 *)(o + 72) = 1; }
    else { if (KIND[i] != 1) *(u16 *)(o + 30) = 1; *(u32 *)(o + 32) = 1; }
    o += z;
  }
  return 1;
}
void API GetCurrentProcessorNumberEx(u32 *o) { *o = 0; }
u16 API GetActiveProcessorGroupCount(void) { return 1; }
u16 API GetMaximumProcessorGroupCount(void) { return 1; }
u32 API GetActiveProcessorCount(u16 g) { return 1; }
u32 API GetMaximumProcessorCount(u16 g) { return 1; }
int API SetThreadGroupAffinity(void *t, const void *a, void *old) { return 1; }

// ---- 이름 있는 통로로 한 번에 묻고 답 듣기 ----

int K SetNamedPipeHandleState(void *, u32 *, u32 *, u32 *);
int K WaitNamedPipeW(const wch *, u32);
int API TransactNamedPipe(void *h, const void *in, u32 n, void *out, u32 cap, u32 *got, void *o) { u32 w; return WriteFile(h, in, n, &w, NULL) && ReadFile(h, out, cap, got, o); }
int API CallNamedPipeW(const wch *name, const void *in, u32 n, void *out, u32 cap, u32 *got, u32 ms) {
  u32 mode = 2; void *h = CreateFileW(name, 0xC0000000, 0, NULL, 3, 0, NULL);
  if (h == (void *)-1) { if (GetLastError() != 231 || !WaitNamedPipeW(name, ms)) return 0; if ((h = CreateFileW(name, 0xC0000000, 0, NULL, 3, 0, NULL)) == (void *)-1) return 0; }
  int ok = SetNamedPipeHandleState(h, &mode, NULL, NULL) && TransactNamedPipe(h, in, n, out, cap, got, NULL); u32 e = GetLastError();
  CloseHandle(h); if (!ok) SetLastError(e);
  return ok;
}
int API CallNamedPipeA(const char *name, const void *in, u32 n, void *out, u32 cap, u32 *got, u32 ms) { wch *w = widen(name, -1); int ok = CallNamedPipeW(w, in, n, out, cap, got, ms); release(w); return ok; }
