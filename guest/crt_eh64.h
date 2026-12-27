// ---- 64비트의 예외와 멀리 뛰기 ----
// __try는 ntdll의 __C_specific_handler가 맡고, 여기에는 C++의 try/catch가 있다. 컴파일러가 남긴 표의 주소는 모두 "실행 파일 머리에서 몇 번째"(RVA)다.

typedef struct { u32 begin, end, info; } Fn;
typedef struct { uptr pc, base; Fn *fn; uptr frame, target; Context *ctx; void *handler; u32 *data; void *hist; u32 scope, fill; } Disp;
void K RaiseException(u32, u32, u32, const uptr *);
// from ntdll.dll
void K RtlUnwindEx(uptr, uptr, Rec *, uptr, Context *, void *);
void K RtlCaptureContext(Context *);
void K RtlRestoreContext(Context *, Rec *);
void *K RtlPcToFileHeader(const void *, void **);

static void (*translate)(u32, void *);
static void (*term)(void);
X void *_set_se_translator(void *f) { void *o = translate; translate = f; return o; }
X int _XcptFilter(u32 code, Ptrs *p) { return 0; }
X int _seh_filter_exe(u32 code, Ptrs *p) { return 0; }
X int _seh_filter_dll(u32 code, Ptrs *p) { return 0; }
X void _local_unwind(uptr frame, uptr target) { Context c; RtlUnwindEx(frame, target, NULL, 0, &c, NULL); }

// 멀리 뛰기. buf: 틀 rbx rsp rbp rsi rdi r12~r15 rip mxcsr·cw, 그 뒤로 xmm6~15. 틀은 컴파일러가 rdx로 넘긴다
#define JX(op) op(6, 0x60) op(7, 0x70) op(8, 0x80) op(9, 0x90) op(10, 0xa0) op(11, 0xb0) op(12, 0xc0) op(13, 0xd0) op(14, 0xe0) op(15, 0xf0)
#define JPUT(r, o) " movdqa %xmm" #r "," #o "(%rcx)\n"
__asm__(
  ".globl _setjmp\n.globl _setjmpex\n.globl __intrinsic_setjmp\n.globl __intrinsic_setjmpex\n__intrinsic_setjmp:\n__intrinsic_setjmpex:\n_setjmp:\n_setjmpex:\n mov %rdx,(%rcx)\n mov %rbx,8(%rcx)\n lea 8(%rsp),%rax\n mov %rax,0x10(%rcx)\n mov %rbp,0x18(%rcx)\n mov %rsi,0x20(%rcx)\n mov %rdi,0x28(%rcx)\n"
  " mov %r12,0x30(%rcx)\n mov %r13,0x38(%rcx)\n mov %r14,0x40(%rcx)\n mov %r15,0x48(%rcx)\n mov (%rsp),%rax\n mov %rax,0x50(%rcx)\n stmxcsr 0x58(%rcx)\n fnstcw 0x5c(%rcx)\n" JX(JPUT) " xor %eax,%eax\n ret\n"
  ".section .drectve\n .ascii \" -export:_setjmp -export:_setjmpex -export:__intrinsic_setjmp -export:__intrinsic_setjmpex -export:__C_specific_handler=ntdll.__C_specific_handler -export:__chkstk=ntdll.__chkstk\"\n .text\n");
X void longjmp(u64 *b, int v) {
  Rec r = {0x80000026, 0, NULL, NULL, 1, {(uptr)b}}; Context c;
  if (!v) v = 1;
  if (b[0]) RtlUnwindEx(b[0], b[10], &r, v, &c, NULL); // 지나치는 함수들이 정리할 기회를 준다
  RtlCaptureContext(&c); c.rax = v; RtlRestoreContext(&c, &r);
}

// C++의 표
typedef struct { void *vt, *spare; char name[1]; } Type;
typedef struct { u32 props, type; int md, pd, vd; u32 size, copy; } CatchType;
typedef struct { u32 n, t[1]; } CatchTypes;
typedef struct { u32 attr, unwind, compat, types; } Throw;
typedef struct { u32 adj, type; int obj; u32 code; int up; } Catch; // up: catch 함수의 스택에서 부모의 틀을 적어 둔 자리
typedef struct { int lo, hi, end, n; u32 c; } Try;
typedef struct { u32 magic; int states; u32 un; int ntry; u32 tr; int nip; u32 ip; int help; u32 es; int flags; } Func;
typedef struct { u32 at; int state; } IpState;
typedef struct { int to; u32 f; } Undo;
#define CXX 0xE06D7363
#define REF(T, base, rva) ((T *)((uptr)(base) + (u32)(rva)))
static uptr image(const void *p) { void *b = NULL; RtlPcToFileHeader(p, &b); return (uptr)b; }

// 지금 돌고 있는 catch들. 그 안에서 또 예외가 나면 부모 함수는 이미 try를 벗어난 것으로 봐야 한다.
// 스택에 놓이므로, 던진 자리보다 낮은 주소에 있는 것은 이미 버려진 것이다.
typedef struct Live { struct Live *prev; uptr frame; int state; Rec *rec; } Live;

static void destroy(Rec *r) { Throw *t = (Throw *)r->info[2]; if (r->code == CXX && t && t->unwind) ((void (*)(void *))REF(void, r->info[3], t->unwind))((void *)r->info[1]); }
/** sp보다 낮은 자리의 버려진 catch를 걷어 낸다. 다시 던진 물건(keep)이 아니면 잡았던 물건도 없앤다. 멀리 뛰어 버려진 것(~0)은 손대지 않는다 */
static Live *living(uptr sp, uptr keep) {
  Ptd *p = ptd();
  while (p->live && (uptr)p->live < sp) {
    Live *l = p->live;
    p->live = l->prev;
    if (keep != ~0ull && l->rec->info[1] != keep) destroy(l->rec);
  }
  p->exc = p->live ? ((Live *)p->live)->rec : NULL;
  return p->live;
}
X void _CxxThrowException(void *o, Throw *t) { uptr a[] = {0x19930520, (uptr)o, (uptr)t, t ? image(t) : 0}; RaiseException(CXX, 1, 4, a); }
static int state_at(uptr base, Func *f, u32 pc) { IpState *s = REF(IpState, base, f->ip); for (int i = f->nip; i--;) if (s[i].at <= pc) return s[i].state; return -1; }
static void cxx_unwind(uptr base, Func *f, uptr frame, int from, int to) {
  Undo *u = REF(Undo, base, f->un);
  while (from != to && from >= 0 && from < f->states) { int s = from; from = u[s].to; if (u[s].f) ((void (*)(int, uptr))REF(void, base, u[s].f))(0, frame); }
}
static void *adjust(void *p, CatchType *c) { char *q = (char *)p + c->md; if (c->pd >= 0) { q += c->pd; q += *(int *)(*(char **)((char *)p + c->pd) + c->vd); } return q; }
static void this_call(void *f, void *self, void *a, int two) { ((void (*)(void *, void *, int))f)(self, a, 1); }
static CatchType *caught(Rec *r, Catch *h, uptr base) {
  Throw *t = (Throw *)r->info[2]; uptr from = r->info[3];
  Type *want = REF(Type, base, h->type);
  CatchTypes *all = REF(CatchTypes, from, t->types);
  for (u32 k = 0; k < all->n; k++) {
    CatchType *q = REF(CatchType, from, all->t[k]); Type *have = REF(Type, from, q->type);
    if (have != want && strcmp(have->name, want->name)) continue;
    if (q->props & 2 && !(h->adj & 8) || t->attr & 1 && !(h->adj & 1) || t->attr & 2 && !(h->adj & 2)) continue;
    return q;
  }
  return NULL;
}
static void hand_over(Rec *r, Catch *h, CatchType *hit, uptr frame) {
  if (!hit || !h->obj) return;
  void *to = (void *)(frame + h->obj), *obj = (void *)r->info[1];
  if (h->adj & 8) *(void **)to = adjust(obj, hit);
  else if (hit->props & 1) { memmove(to, obj, hit->size); if (hit->size == 8 && *(void **)to) *(void **)to = adjust(*(void **)to, hit); }
  else if (hit->copy) this_call(REF(void, r->info[3], hit->copy), to, adjust(obj, hit), hit->props & 4);
  else memmove(to, adjust(obj, hit), hit->size);
}
/** 스택을 다 푼 뒤 ntdll이 부른다. catch 블록은 따로 떨어진 함수고, 이어서 갈 자리를 돌려준다 */
static uptr run_block(Rec *c) {
  Rec own = *(Rec *)c->info[4]; Ptd *p = ptd();
  Live me = {p->live, c->info[2], (int)c->info[6], &own};
  p->live = &me; p->exc = &own;
  uptr go = ((uptr(*)(u64, uptr))c->info[5])(0, c->info[1]);
  p->live = me.prev; p->exc = me.prev ? me.prev->rec : NULL;
  if (!me.prev || me.prev->rec->info[1] != own.info[1]) destroy(&own);
  return go;
}
X int __CxxFrameHandler3(Rec *r, uptr frame, Context *ctx, Disp *d) {
  uptr base = d->base, up = frame; Func *f = REF(Func, base, *d->data);
  u32 magic = f->magic & 0x1fffffff;
  if (magic < 0x19930520 || magic > 0x19930522) return 1;
  Try *tr = REF(Try, base, f->tr); int state = state_at(base, f, d->pc - base), stop = -1;
  // catch 블록에서 난 일인가? 그러면 지역 변수는 부모의 틀에 있고, 그 catch 안의 일만 맡는다
  Try *in = NULL;
  for (int i = 0; i < f->ntry; i++) { Catch *c = REF(Catch, base, tr[i].c); for (int j = 0; j < tr[i].n; j++) if (c[j].code == d->fn->begin) { in = tr + i; up = *(u64 *)(frame + c[j].up); } }
  if (in) stop = REF(Undo, base, f->un)[in->lo].to;
  if (r->flags & 6) {
    for (Live *l = ptd()->live; l; l = l->prev) if (l->frame == frame) { state = l->state; break; }
    int mine = r->code == 0x80000029 && r->info[0] == (uptr)run_block;
    if (r->flags & 32 && mine) stop = r->info[3];
    living(frame, mine ? ((Rec *)r->info[4])->info[1] : 0);
    cxx_unwind(base, f, up, state, stop);
    return 1;
  }
  if (magic >= 0x19930522 && f->flags & 1 && r->code != CXX) return 1; // /EHs는 C++ 예외만 잡는다
  Rec own = *r;
  if (r->code == CXX && !r->info[2]) { Rec *cur = ptd()->exc; if (!cur) return 1; own = *cur; } // throw; 로 다시 던짐
  for (Live *l = living(ctx->rsp, ~0ull); l; l = l->prev) if (l->frame == frame) { state = l->state; break; }
  int cxx = own.code == CXX;
  if (!cxx && translate && f->ntry) { void *both[2] = {r, ctx}; translate(r->code, both); }
  for (int i = 0; i < f->ntry; i++) {
    Try *y = tr + i;
    if (state < y->lo || state > y->hi || in && (y->lo <= in->hi || y->hi > in->end)) continue;
    Catch *c = REF(Catch, base, y->c);
    for (int j = 0; j < y->n; j++) {
      Catch *h = c + j; CatchType *hit = NULL;
      if (h->type && REF(Type, base, h->type)->name[0] && (!cxx || !(hit = caught(&own, h, base)))) continue;
      hand_over(&own, h, hit, up);
      int out = REF(Undo, base, f->un)[y->lo].to; Context c2;
      Rec go = {0x80000029, 1, NULL, NULL, 7, {(uptr)run_block, up, frame, out, (uptr)&own, base + h->code, out}};
      RtlUnwindEx(frame, d->pc, &go, 0, &c2, NULL);
    }
  }
  return 1;
}
X int __CxxFrameHandler(Rec *r, uptr f, Context *c, Disp *d) { return __CxxFrameHandler3(r, f, c, d); }
X int __CxxFrameHandler2(Rec *r, uptr f, Context *c, Disp *d) { return __CxxFrameHandler3(r, f, c, d); }
