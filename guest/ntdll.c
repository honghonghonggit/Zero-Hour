// 예외 처리의 심장. CPU 오류가 나면 가짜 PC가 여기 KiUserExceptionDispatcher로 뛰어들고,
// 프로그램이 걸어 둔 처리기를 안쪽부터 하나씩 물어본다. 진짜 ntdll과 같은 순서다.
#include "win.h"
#define CONTINUE_EXECUTION 0
#define CONTINUE_SEARCH 1
#define NESTED 2
#define COLLIDED 3
#define UNWINDING 2
#define EXIT_UNWIND 4

int K NtContinue(Context *, int);
int K ZhRaise(Rec *);
void K ZhCrash(Rec *);
void K RtlCaptureContext(Context *);
void K ExitThread(u32);
void *K HeapAlloc(void *, u32, u32);
int K HeapFree(void *, u32, void *);

// 처리기를 부른다. 그 처리기 안에서 또 오류가 나면 알아챌 수 있게 고리를 하나 끼운다.
int call_handler(Rec *, void *frame, Context *, void **disp, void *h);
int nested(Rec *r, u32 *frame, Context *c, void **disp) {
  if (r->flags & (UNWINDING | EXIT_UNWIND)) return CONTINUE_SEARCH;
  *disp = (void *)frame[2];
  return NESTED;
}
__asm__(
  ".globl _call_handler\n_call_handler:\n"
  " push %ebp\n mov %esp,%ebp\n push %ebx\n push %esi\n push %edi\n"
  " pushl 12(%ebp)\n push $_nested\n pushl %fs:0\n mov %esp,%fs:0\n"
  " pushl 20(%ebp)\n pushl 16(%ebp)\n pushl 12(%ebp)\n pushl 8(%ebp)\n call *24(%ebp)\n"
  " mov %fs:0,%esp\n popl %fs:0\n add $8,%esp\n pop %edi\n pop %esi\n pop %ebx\n pop %ebp\n ret\n");

typedef struct Vec { struct Vec *next; int (STD *f)(Ptrs *); } Vec;
static Vec *vectored;
int (STD *ZhTopFilter)(Ptrs *) __asm__("_ZhTopFilter");
int (STD *ZhTopFilter)(Ptrs *);
void *API ZhFilter(void *f) { void *o = ZhTopFilter; ZhTopFilter = f; return o; }

static int walk(Rec *r, Context *c) {
  for (Vec *v = vectored; v; v = v->next) {
    Ptrs p = {r, c};
    if (v->f(&p) == -1) return 1;
  }
  u32 lo = fs_get(8), hi = fs_get(4);
  Frame *skip = NULL;
  for (Frame *f = (Frame *)fs_get(0); f != (Frame *)-1; f = f->prev) {
    if ((u32)f < lo || (u32)f + 8 > hi || (u32)f & 3) { r->flags |= 8; break; } // 고리가 망가졌다
    void *disp = NULL;
    int a = call_handler(r, f, c, &disp, f->handler);
    if (f == skip) { r->flags &= ~16; skip = NULL; }
    if (a == CONTINUE_EXECUTION) return 1;
    if (a == NESTED) { r->flags |= 16; if ((u32)disp > (u32)skip) skip = disp; }
  }
  if (ZhTopFilter) {
    Ptrs p = {r, c};
    int a = ZhTopFilter(&p);
    if (a == -1) return 1;
  }
  return 0;
}
void API KiUserExceptionDispatcher(Rec *r, Context *c) {
  if (walk(r, c)) NtContinue(c, 0);
  ZhCrash(r);
}
X u32 STD RtlDispatchException(Rec *r, Context *c) { return walk(r, c); }
void API RtlRaiseException(Rec *r) { r->addr = __builtin_return_address(0); ZhRaise(r); }
void *API RtlAddVectoredExceptionHandler(u32 first, void *f) {
  Vec *v = HeapAlloc(NULL, 0, sizeof *v), **p = &vectored;
  v->f = f;
  if (!first) while (*p) p = &(*p)->next;
  v->next = *p;
  return *p = v;
}
u32 API RtlRemoveVectoredExceptionHandler(Vec *h) {
  for (Vec **p = &vectored; *p; p = &(*p)->next)
    if (*p == h) { *p = h->next; HeapFree(NULL, 0, h); return 1; }
  return 0;
}

// 목표 고리까지 거슬러 올라가며 "정리할 것 있으면 해라"라고 알린다.
void do_unwind(Frame *to, Rec *r) {
  Rec own = {0xC0000027};
  Context c;
  RtlCaptureContext(&c);
  if (!r) { own.addr = __builtin_return_address(0); r = &own; }
  r->flags |= UNWINDING | (to ? 0 : EXIT_UNWIND);
  for (Frame *f = (Frame *)fs_get(0); f != (Frame *)-1 && f != to;) {
    void *disp = NULL;
    if (call_handler(r, f, &c, &disp, f->handler) == COLLIDED) f = disp;
    f = f->prev;
    fs_set(0, (u32)f);
  }
}
__asm__(
  ".globl _RtlUnwind@16\n_RtlUnwind@16:\n push %ebx\n push %esi\n push %edi\n push %ebp\n"
  " pushl 28(%esp)\n pushl 24(%esp)\n call _do_unwind\n add $8,%esp\n"
  " pop %ebp\n pop %edi\n pop %esi\n pop %ebx\n mov 16(%esp),%eax\n ret $16\n"
  ".section .drectve\n .ascii \" -export:RtlUnwind@16\"\n .text\n");

void API ZhThreadStart(u32 (STD *f)(void *), void *arg) { ExitThread(f(arg)); }

// ---- 자주 쓰는 도우미 ----
typedef struct { u16 len, cap; void *p; } Str;
static u32 lenw(const wch *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 lena(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
void API RtlInitUnicodeString(Str *d, const wch *s) { u32 n = s ? 2 * lenw(s) : 0; d->len = n; d->cap = s ? n + 2 : 0; d->p = (void *)s; }
void API RtlInitAnsiString(Str *d, const char *s) { u32 n = s ? lena(s) : 0; d->len = n; d->cap = s ? n + 1 : 0; d->p = (void *)s; }
void API RtlFreeUnicodeString(Str *d) { if (d->p) HeapFree(NULL, 0, d->p); d->p = NULL; }
u32 API RtlNtStatusToDosError(u32 s) {
  static const u32 t[][2] = {{0, 0}, {0xC0000008, 6}, {0xC000000D, 87}, {0xC0000011, 38}, {0xC0000022, 5}, {0xC0000034, 2}, {0xC0000035, 183}, {0xC000003A, 3}, {0xC0000043, 32}, {0xC0000023, 122}, {0xC0000017, 8}, {0xC0000005, 998}};
  for (u32 i = 0; i < countof(t); i++) if (t[i][0] == s) return t[i][1];
  return 317;
}
void API RtlMoveMemory(void *d, const void *s, u32 n) { memmove(d, s, n); }
void API RtlZeroMemory(void *d, u32 n) { memset(d, 0, n); }
void API RtlFillMemory(void *d, u32 n, u8 v) { memset(d, v, n); }
int API DllMain(void *h, u32 why, void *r) { return 1; }
