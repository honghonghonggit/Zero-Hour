// ---- 예외. __try는 _except_handler3/4가, C++의 try는 __CxxFrameHandler가 맡는다 ----

#ifdef _WIN64
#include "crt_eh64.h"
#else
void K RaiseException(u32, u32, u32, const u32 *);
// from ntdll.dll
void K RtlUnwind(void *, void *, Rec *, u32);

// 필터와 정리 함수는 그 함수의 ebp로 불러야 지역 변수를 볼 수 있다.
static NOINLINE u32 call_ebp(void *f, void *ebp) {
  u32 r;
  __asm__ volatile("push %%ebx\n push %%esi\n push %%edi\n push %%ebp\n mov %2,%%ebp\n call *%1\n pop %%ebp\n pop %%edi\n pop %%esi\n pop %%ebx" : "=a"(r) : "a"(f), "d"(ebp) : "ecx", "memory", "cc");
  return r;
}
static void (*translate)(u32, void *);
static void (*term)(void);
X void *_set_se_translator(void *f) { void *o = translate; translate = f; return o; }
typedef struct { int prev; void *filter, *handler; } Scope;
typedef struct Reg3 { struct Reg3 *prev; void *handler; Scope *table; int level; u32 ebp; } Reg3;

static void local_unwind(Reg3 *r, Scope *t, int stop, int end) {
  while (r->level != end && r->level != stop && !(stop != end && r->level < stop)) {
    Scope *s = t + r->level;
    r->level = s->prev;
    if (!s->filter) call_ebp(s->handler, &r->ebp);
  }
}
X void _local_unwind2(Reg3 *r, int stop) { local_unwind(r, r->table, stop, -1); }
X void _global_unwind2(void *f) { RtlUnwind(f, NULL, NULL, 0); }
static void __attribute__((noreturn)) enter(void *h, void *ebp, u32 esp) {
  __asm__ volatile("mov %1,%%ebp\n mov %2,%%esp\n jmp *%0" : : "a"(h), "d"(ebp), "c"(esp));
  __builtin_unreachable();
}
static int seh(Rec *r, Reg3 *f, Context *c, Scope *t, int end) {
  if (r->flags & 6) { local_unwind(f, t, end, end); return 1; }
  Ptrs p = {r, c};
  ((Ptrs **)f)[-1] = &p;
  for (int l = f->level; l != end;) {
    Scope *s = t + l;
    if (s->filter) {
      int v = call_ebp(s->filter, &f->ebp);
      if (v < 0) return 0;
      if (v > 0) {
        RtlUnwind(f, NULL, r, 0);
        local_unwind(f, t, l, end);
        f->level = s->prev;
        enter(s->handler, &f->ebp, ((u32 *)f)[-2]);
      }
    }
    l = s->prev;
  }
  return 1;
}
X int _except_handler3(Rec *r, Reg3 *f, Context *c, void *d) { return seh(r, f, c, f->table, -1); }
X int _except_handler4_common(u32 *cookie, void *check, Rec *r, Reg3 *f, Context *c, void *d) { return seh(r, f, c, (Scope *)(((u32)f->table ^ *cookie) + 16), -2); }
X int _XcptFilter(u32 code, Ptrs *p) { return code == 0xC0000005 || code == 0xC0000094 || code == 0x80000003 ? 0 : 0; }
X int _seh_filter_exe(u32 code, Ptrs *p) { return 0; }
X int _seh_filter_dll(u32 code, Ptrs *p) { return 0; }

// 멀리 뛰기. buf: ebp ebx edi esi esp eip 고리 단계 …
__asm__(
  ".globl __setjmp3\n__setjmp3:\n mov 4(%esp),%edx\n mov %ebp,(%edx)\n mov %ebx,4(%edx)\n mov %edi,8(%edx)\n mov %esi,12(%edx)\n mov %esp,16(%edx)\n"
  " mov (%esp),%eax\n mov %eax,20(%edx)\n movl $0x56433230,32(%edx)\n movl $0,36(%edx)\n mov %fs:0,%eax\n mov %eax,24(%edx)\n movl $-1,28(%edx)\n"
  " cmp $-1,%eax\n je 1f\n cmpl $0,8(%esp)\n je 2f\n mov 12(%esp),%ecx\n mov %ecx,36(%edx)\n cmpl $1,8(%esp)\n jbe 2f\n mov 16(%esp),%ecx\n mov %ecx,28(%edx)\n jmp 1f\n"
  "2: mov 12(%eax),%ecx\n mov %ecx,28(%edx)\n1: xor %eax,%eax\n ret\n"
  ".globl __setjmp\n__setjmp:\n mov 4(%esp),%edx\n mov %ebp,(%edx)\n mov %ebx,4(%edx)\n mov %edi,8(%edx)\n mov %esi,12(%edx)\n mov %esp,16(%edx)\n"
  " mov (%esp),%eax\n mov %eax,20(%edx)\n mov %fs:0,%eax\n mov %eax,24(%edx)\n movl $-1,28(%edx)\n cmp $-1,%eax\n je 1f\n mov 12(%eax),%ecx\n mov %ecx,28(%edx)\n1: xor %eax,%eax\n ret\n"
  ".section .drectve\n .ascii \" -export:_setjmp3 -export:_setjmp\"\n .text\n");
X void longjmp(u32 *b, int v) {
  u32 to = b[6];
  if (to != fs_get(0)) RtlUnwind((void *)to, NULL, NULL, 0);
  if (to != ~0u && b[8] == 0x56433230 && b[9]) ((void(STD *)(u32 *))b[9])(b);
  else if (to != ~0u && (int)b[7] >= -1 && ((Reg3 *)to)->handler == _except_handler3) local_unwind((Reg3 *)to, ((Reg3 *)to)->table, b[7], -1);
  if (!v) v = 1;
  __asm__ volatile("mov (%%edx),%%ebp\n mov 4(%%edx),%%ebx\n mov 8(%%edx),%%edi\n mov 12(%%edx),%%esi\n mov 16(%%edx),%%esp\n add $4,%%esp\n jmp *20(%%edx)" : : "d"(b), "a"(v));
}

// C++
typedef struct { void *vt, *spare; char name[1]; } Type;
typedef struct { u32 props; Type *type; int md, pd, vd; u32 size; void *copy; } CatchType;
typedef struct { u32 n; CatchType *t[1]; } CatchTypes;
typedef struct { u32 attr; void *unwind, *compat; CatchTypes *types; } Throw;
typedef struct { u32 adj; Type *type; int obj; void *code; } Catch;
typedef struct { int lo, hi, end, n; Catch *c; } Try;
typedef struct { u32 magic; int states; struct { int to; void (*f)(void); } *un; int ntry; Try *tr; int nip; void *ip; void *es; int flags; } Func;
typedef struct Node { struct Node *prev; void *h; int state; } Node; // 바로 위가 ebp, 바로 아래가 저장된 esp
#define CXX 0xE06D7363
#define EBP(n) ((void *)((n) + 1))

X void _CxxThrowException(void *o, Throw *t) { u32 a[] = {0x19930520, (u32)o, (u32)t}; RaiseException(CXX, 1, 3, a); }
static void cxx_unwind(Node *n, Func *f, int to) {
  while (n->state != to && n->state >= 0) { int s = n->state; n->state = f->un[s].to; if (f->un[s].f) call_ebp(f->un[s].f, EBP(n)); }
}
static void *adjust(void *p, CatchType *c) { char *q = (char *)p + c->md; if (c->pd >= 0) { q += c->pd; q += *(int *)(*(char **)((char *)p + c->pd) + c->vd) ; } return q; }
static NOINLINE void this_call(void *f, void *self, void *a, int two) {
  if (two) __asm__ volatile("push $1\n push %2\n call *%0" : : "a"(f), "c"(self), "d"(a) : "memory", "cc");
  else __asm__ volatile("push %2\n call *%0" : : "a"(f), "c"(self), "d"(a) : "memory", "cc");
}
static void destroy(Rec *r) { Throw *t = (Throw *)r->info[2]; if (r->code == CXX && t && t->unwind) __asm__ volatile("call *%0" : : "a"(t->unwind), "c"(r->info[1]) : "edx", "memory", "cc"); }
static int __attribute__((used)) cxx_handler(Rec *r, Node *n, Context *c, void *d, Func *f) {
  if ((f->magic & 0x1fffffff) < 0x19930520 || (f->magic & 0x1fffffff) > 0x19930522) return 1;
  if (r->flags & 6) { cxx_unwind(n, f, -1); return 1; }
  Rec own = *r;
  if (r->code == CXX && !r->info[2]) { Rec *cur = ptd()->exc; if (cur) own = *cur; else return 1; } // throw; 로 다시 던짐
  Throw *t = own.code == CXX ? (Throw *)own.info[2] : NULL;
  void *obj = (void *)own.info[1];
  // 메모리 오류 같은 것을 C++ 예외로 바꿔 던지는 함수를 프로그램이 정해 두었으면 부른다
  if (!t && translate && f->ntry) { void *both[2] = {r, c}; translate(r->code, both); }
  for (int i = 0; i < f->ntry; i++) {
    Try *y = f->tr + i;
    if (n->state < y->lo || n->state > y->hi) continue;
    for (int j = 0; j < y->n; j++) {
      Catch *h = y->c + j; CatchType *hit = NULL;
      int any = !h->type || !h->type->name[0];
      if (!any) {
        if (!t) continue;
        for (u32 k = 0; k < t->types->n && !hit; k++) {
          CatchType *q = t->types->t[k];
          if (q->type != h->type && strcmp(q->type->name, h->type->name)) continue;
          if (q->props & 2 && !(h->adj & 8) || t->attr & 1 && !(h->adj & 1) || t->attr & 2 && !(h->adj & 2)) continue;
          hit = q;
        }
        if (!hit) continue;
      } else if (!t && f->magic >= 0x19930522 && f->flags & 1) continue; // /EHs는 C++ 예외만 잡는다
      if (hit && h->obj) {
        void *to = (char *)EBP(n) + h->obj;
        if (h->adj & 8) *(void **)to = adjust(obj, hit);
        else if (hit->props & 1) { memmove(to, obj, hit->size); if (hit->size == 4 && *(void **)to) *(void **)to = adjust(*(void **)to, hit); }
        else if (hit->copy) this_call(hit->copy, to, adjust(obj, hit), hit->props & 4);
        else memmove(to, adjust(obj, hit), hit->size);
      }
      RtlUnwind(n, NULL, r, 0);
      cxx_unwind(n, f, y->lo);
      n->state = y->hi + 1;
      Rec *save = ptd()->exc;
      ptd()->exc = &own;
      void *go = (void *)call_ebp(h->code, EBP(n));
      ptd()->exc = save;
      destroy(&own);
      u32 esp = ((u32 *)n)[-1];
      enter(go, EBP(n), esp);
    }
  }
  return 1;
}
__asm__(
  ".globl ___CxxFrameHandler\n.globl ___CxxFrameHandler2\n.globl ___CxxFrameHandler3\n___CxxFrameHandler:\n___CxxFrameHandler2:\n___CxxFrameHandler3:\n"
  " push %eax\n pushl 20(%esp)\n pushl 20(%esp)\n pushl 20(%esp)\n pushl 20(%esp)\n call _cxx_handler\n add $20,%esp\n ret\n"
  // 비주얼 C++ 6이 예외를 다루는 함수의 머리에서 부른다. 처리기 주소는 eax로 받는다
  ".globl __EH_prolog\n__EH_prolog:\n push $-1\n push %eax\n mov %fs:0,%eax\n push %eax\n mov 12(%esp),%eax\n mov %esp,%fs:0\n mov %ebp,12(%esp)\n lea 12(%esp),%ebp\n push %eax\n ret\n"
  ".section .drectve\n .ascii \" -export:_EH_prolog -export:__CxxFrameHandler -export:__CxxFrameHandler2 -export:__CxxFrameHandler3\"\n .text\n");
#define REF(T, base, at) ((T *)(at))
static uptr image(const void *p) { return 0; }
#endif
X void *set_terminate(void *f) { void *o = term; term = f; return o; }
X void terminate(void) { if (term) term(); abort(); }
X int __uncaught_exception(void) { return 0; }
X void *__current_exception(void) { return &ptd()->exc; }
X void *__current_exception_context(void) { static void *n; return &n; }
X int *__processing_throw(void) { static int n; return &n; }
X int __std_terminate(void) { terminate(); return 0; }
