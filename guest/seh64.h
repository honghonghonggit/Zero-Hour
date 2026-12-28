// 64비트의 예외 처리. 32비트처럼 스택에 처리기 고리를 걸지 않는다. 컴파일러가 함수마다 "들어올 때 스택을 어떻게 썼는지"를
// 표(.pdata, .xdata)로 남기고, 여기서는 그 표를 거꾸로 따라가며 부른 쪽을 하나씩 찾아 처리기를 물어본다.
#pragma once
#define TARGET 32 // 이번 함수가 멈출 곳이다(EXCEPTION_TARGET_UNWIND)
#define CONSOLIDATE 0x80000029
#define LONGJUMP 0x80000026

typedef struct { u32 begin, end, info; } Fn; // 함수의 시작, 끝, 스택 쓴 내력
typedef struct { uptr pc, base; Fn *fn; uptr frame, target; Context *ctx; void *handler, *data, *hist; u32 scope, fill; } Disp;
typedef int (*Handler)(Rec *, uptr, Context *, Disp *);
// 실행 중에 만든 코드(JIT)의 표를 프로그램이 직접 알려 줄 때
typedef struct Table { struct Table *next; Fn *fn; uptr base, lo, hi, id; u32 n; Fn *(*ask)(uptr, void *); void *arg; } Table;
static Table *tables;
u32 API LdrFindEntryForAddress(uptr a, void **o);

Fn *API RtlLookupFunctionEntry(uptr pc, uptr *base, void *hist) {
  void *e; Fn *f = NULL; u32 n = 0; uptr b = 0;
  if (!LdrFindEntryForAddress(pc, &e)) {
    b = ((uptr *)e)[6];
    u8 *nt = (u8 *)b + *(u32 *)(b + 60);
    if (*(u32 *)(nt + 0x84) > 3 && *(u32 *)(nt + 0xa0)) f = (Fn *)(b + *(u32 *)(nt + 0xa0)), n = *(u32 *)(nt + 0xa4) / sizeof *f;
  } else for (Table *t = tables; t; t = t->next) if (pc >= t->lo && pc < t->hi) {
    b = t->base;
    if (t->ask) { *base = b; return t->ask(pc, t->arg); }
    f = t->fn; n = t->n;
    break;
  }
  if (!f) return NULL;
  *base = b;
  for (u32 lo = 0, hi = n, at = pc - b; lo < hi;) {
    u32 mid = (lo + hi) / 2;
    if (at < f[mid].begin) hi = mid;
    else if (at >= f[mid].end) lo = mid + 1;
    else return f[mid].info & 1 ? (Fn *)(b + (f[mid].info & ~1u)) : f + mid; // 끝자리가 1이면 다른 칸을 가리킨다
  }
  return NULL;
}
static Table *table(void) { Table *t = HeapAlloc(NULL, 8, sizeof *t); t->next = tables; return t; }
u8 API RtlAddFunctionTable(Fn *f, u32 n, uptr base) {
  if (!n) return 0;
  Table *t = table(); t->fn = f; t->n = n; t->base = base; t->lo = base + f[0].begin; t->hi = base + f[n - 1].end;
  tables = t;
  return 1;
}
u8 API RtlInstallFunctionTableCallback(uptr id, uptr base, u32 len, void *f, void *arg, const wch *dll) {
  if ((id & 3) != 3) return 0;
  Table *t = table(); t->id = id; t->base = t->lo = base; t->hi = base + len; t->ask = f; t->arg = arg;
  tables = t;
  return 1;
}
u8 API RtlDeleteFunctionTable(Fn *f) {
  for (Table **p = &tables; *p; p = &(*p)->next) if ((*p)->fn == f || (*p)->id && (*p)->id == (uptr)f) { Table *t = *p; *p = t->next; HeapFree(NULL, 0, t); return 1; }
  return 0;
}
u32 API RtlAddGrowableFunctionTable(void **o, Fn *f, u32 n, u32 most, uptr lo, uptr hi) { Table *t = table(); t->fn = f; t->n = n; t->base = t->lo = lo; t->hi = hi; tables = t; *o = t; return 0; }
void API RtlGrowFunctionTable(Table *t, u32 n) { t->n = n; }
void API RtlDeleteGrowableFunctionTable(Table *t) { for (Table **p = &tables; *p; p = &(*p)->next) if (*p == t) { *p = t->next; HeapFree(NULL, 0, t); return; } }

/** 함수의 끝(스택을 되돌리고 돌아가는 몇 명령) 안에서 멈췄으면, 남은 명령을 흉내 내 부른 쪽을 찾는다. 이때는 표가 맞지 않는다 */
static int leaving(const u8 *p, uptr base, const Fn *f, Context *c) {
  u64 sp = c->rsp; const u8 *q = p;
  if ((q[0] & 0xf8) == 0x48 && q[1] == 0x83 && q[2] == 0xc4) { sp += (i8)q[3]; q += 4; }
  else if ((q[0] & 0xf8) == 0x48 && q[1] == 0x81 && q[2] == 0xc4) { sp += *(int *)(q + 3); q += 7; }
  else if ((q[0] & 0xfe) == 0x48 && q[1] == 0x8d && ((q[2] & 0x38) == 0x20) && (q[2] & 7) != 4) {
    u64 r = c->r[(q[2] & 7) | (q[0] & 1) << 3];
    if (q[2] >> 6 == 1) { sp = r + (i8)q[3]; q += 4; } else if (q[2] >> 6 == 2) { sp = r + *(int *)(q + 3); q += 7; } else return 0;
  }
  Context n = *c;
  for (;;) {
    u32 b = 0; const u8 *s = q;
    if ((*s & 0xf0) == 0x40) b = (*s++ & 1) << 3;
    if ((*s & 0xf8) != 0x58) break;
    n.r[b | *s & 7] = *(u64 *)sp; sp += 8; q = s + 1;
  }
  if (*q == 0xf3) q++;
  if (*q == 0xc3 || *q == 0xc2) { n.rip = *(u64 *)sp; n.rsp = sp + 8 + (*q == 0xc2 ? *(u16 *)(q + 1) : 0); *c = n; return 1; }
  // 꼬리 부름: 다른 함수로 바로 뛰어간다. 함수 안으로 뛰는 보통의 뜀과 헷갈리지 않게 본다
  if (*q == 0xeb || *q == 0xe9) {
    uptr to = (uptr)q + (*q == 0xeb ? 2 + (i8)q[1] : 5 + *(int *)(q + 1)) - base;
    if (to >= f->begin && to < f->end) return 0;
  } else if (!(q[0] == 0xff && q[1] == 0x25 || (q[0] & 0xf8) == 0x48 && q[1] == 0xff && (q[2] == 0x25 || (q[2] & 0xf8) == 0xe0))) return 0;
  n.rip = *(u64 *)sp; n.rsp = sp + 8; *c = n;
  return 1;
}
/** 함수 하나를 거슬러 올라가 부른 쪽의 레지스터를 구한다. 그 함수가 걸어 둔 처리기를 돌려준다 */
void *API RtlVirtualUnwind(u32 want, uptr base, uptr pc, Fn *f, Context *c, void **data, uptr *frame, void **where) {
  static const u8 SIZE[] = {1, 2, 1, 1, 2, 3, 2, 3, 2, 3, 1};
  u32 off = pc - base - f->begin, trap = 0, first = 1;
  uptr at = c->rsp;
  u8 *i = (u8 *)(base + f->info); u16 *code; u32 n, body = off >= i[1];
  if (body && !(i[0] >> 3 & 4) && leaving((u8 *)pc, base, f, c)) { *frame = at; return NULL; }
  for (;; first = 0) {
    n = i[2]; code = (u16 *)(i + 4);
    // 틀을 잡는 레지스터를 정한 함수는, 그 명령을 지난 뒤부터 그 레지스터가 기준이다
    if (i[3] & 15) {
      u32 set = !first || body;
      for (u32 k = 0; k < n && !set; k += (code[k] >> 8 & 15) == 1 && code[k] >> 12 ? 3 : SIZE[code[k] >> 8 & 15]) if ((code[k] >> 8 & 15) == 3 && (code[k] & 255) <= off) set = 1;
      if (set) at = c->r[i[3] & 15] - (i[3] >> 4) * 16;
    }
    if (first) *frame = at;
    for (u32 k = 0; k < n;) {
      u32 op = code[k] >> 8 & 15, r = code[k] >> 12, size = op == 1 && r ? 3 : op < 11 ? SIZE[op] : 1;
      if (first && !body && (code[k] & 255) > off) { k += size; continue; } // 아직 하지 않은 일
      u32 a = code[k + 1], b = size == 3 ? *(u32 *)(code + k + 1) : 0;
      switch (op) {
        case 0: c->r[r] = *(u64 *)c->rsp; if (where) where[16 + r] = (void *)c->rsp; c->rsp += 8; break;
        case 1: c->rsp += r ? b : 8 * a; break;
        case 2: c->rsp += 8 * r + 8; break;
        case 3: c->rsp = at; break;
        case 4: case 5: { u64 *p = (u64 *)(at + (op == 4 ? 8 * a : b)); c->r[r] = *p; if (where) where[16 + r] = p; break; }
        case 8: case 9: { u8 *p = (u8 *)(at + (op == 8 ? 16 * a : b)); memcpy(c->fpu.x[r], p, 16); if (where) where[r] = p; break; }
        case 10: c->rsp += 8 * r; c->rip = *(u64 *)c->rsp; c->rsp = ((u64 *)c->rsp)[3]; trap = 1; break; // CPU 오류로 멈춘 자리
      }
      k += size;
    }
    if (!(i[0] >> 3 & 4)) break;
    f = (Fn *)(code + (n + 1 & ~1)); // 이어지는 표
    i = (u8 *)(base + f->info);
  }
  if (!trap) { c->rip = *(u64 *)c->rsp; c->rsp += 8; }
  if (!(i[0] >> 3 & want) || !body) return NULL;
  u32 *h = (u32 *)(code + (n + 1 & ~1));
  *data = h + 1;
  return (void *)(base + *h);
}
/** 한 걸음 올라간다. 표가 없는 함수는 스택을 쓰지 않는 함수다 */
static void *step(u32 want, Context *c, Disp *d) {
  d->pc = c->rip; d->scope = 0; d->data = NULL; d->hist = NULL; d->fn = RtlLookupFunctionEntry(c->rip, &d->base, NULL);
  if (!d->fn) { d->frame = c->rsp; d->base = 0; c->rip = *(u64 *)c->rsp; c->rsp += 8; return d->handler = NULL; }
  return d->handler = RtlVirtualUnwind(want, d->base, d->pc, d->fn, c, &d->data, &d->frame, NULL);
}
static int on_stack(uptr a) { return a >= fs_get(LOW) && a < fs_get(TOP) && !(a & 7); }

typedef struct Vec { struct Vec *next; int (STD *f)(Ptrs *); } Vec;
static Vec *vectored;
int (STD *ZhTopFilter)(Ptrs *);
void *API ZhFilter(void *f) { void *o = ZhTopFilter; ZhTopFilter = f; return o; }

static int walk(Rec *r, Context *ctx) {
  for (Vec *v = vectored; v; v = v->next) {
    Ptrs p = {r, ctx};
    if (v->f(&p) == -1) return 1;
  }
  Context c = *ctx; Disp d;
  while (on_stack(c.rsp) && c.rip) {
    void *h = step(1, &c, &d);
    if (!on_stack(d.frame)) { r->flags |= 8; break; } // 스택이 망가졌다
    if (!h) continue;
    d.ctx = &c;
    int a = ((Handler)h)(r, d.frame, ctx, &d);
    if (a == CONTINUE_EXECUTION) return 1;
    r->flags &= ~16;
  }
  if (ZhTopFilter) {
    Ptrs p = {r, ctx};
    if (ZhTopFilter(&p) == -1) return 1;
  }
  return 0;
}
void ZhException(Rec *r, Context *c) {
  if (walk(r, c)) NtContinue(c, 0);
  ZhCrash(r);
}
// 스택에 놓인 레지스터 묶음(Context)과 멈춘 자리(다섯 칸)를 "이 함수가 저장한 것"으로 적은 표.
// 그래서 예외를 처리하는 중에 또 예외가 나도, 거슬러 올라가다 보면 처음 멈춘 자리를 지나 계속 올라간다.
#define SAVED "\n .seh_pushframe\n .seh_stackalloc 0x570\n sub $0x20,%rsp\n .seh_stackalloc 0x20\n" \
  " .seh_savereg %rbx,0xb0\n .seh_savereg %rbp,0xc0\n .seh_savereg %rsi,0xc8\n .seh_savereg %rdi,0xd0\n" \
  " .seh_savereg %r12,0xf8\n .seh_savereg %r13,0x100\n .seh_savereg %r14,0x108\n .seh_savereg %r15,0x110\n" \
  " .seh_savexmm %xmm6,0x220\n .seh_savexmm %xmm7,0x230\n .seh_savexmm %xmm8,0x240\n .seh_savexmm %xmm9,0x250\n .seh_savexmm %xmm10,0x260\n" \
  " .seh_savexmm %xmm11,0x270\n .seh_savexmm %xmm12,0x280\n .seh_savexmm %xmm13,0x290\n .seh_savexmm %xmm14,0x2a0\n .seh_savexmm %xmm15,0x2b0\n .seh_endprologue\n"
__asm__(
  ".globl KiUserExceptionDispatcher\n .def KiUserExceptionDispatcher\n .scl 2\n .type 32\n .endef\n .seh_proc KiUserExceptionDispatcher\nKiUserExceptionDispatcher:" SAVED
  " call ZhException\n nop\n .seh_endproc\n"
  // 풀기를 마친 자리에서 catch 블록을 부르고, 그 블록이 알려 준 곳으로 간다. rcx는 기록, r8은 부를 함수
  ".globl run_catch\n .def run_catch\n .scl 2\n .type 32\n .endef\n .seh_proc run_catch\nrun_catch:" SAVED
  " call *%r8\n lea 0x20(%rsp),%rcx\n mov %rax,0xf8(%rcx)\n xor %edx,%edx\n call *__imp_NtContinue(%rip)\n nop\n .seh_endproc\n"
  ".globl __chkstk\n__chkstk:\n push %rcx\n push %rax\n lea 24(%rsp),%rcx\n1: cmp $0x1000,%rax\n jb 2f\n sub $0x1000,%rcx\n testb $0,(%rcx)\n sub $0x1000,%rax\n jmp 1b\n2: sub %rax,%rcx\n testb $0,(%rcx)\n pop %rax\n pop %rcx\n ret\n"
  ".section .drectve\n .ascii \" -export:KiUserExceptionDispatcher -export:__chkstk\"\n .text\n");

X u8 STD RtlDispatchException(Rec *r, Context *c) { return walk(r, c); }
void API RtlRaiseException(Rec *r) { r->addr = __builtin_return_address(0); ZhRaise(r); }
void API RtlRestoreContext(Context *c, Rec *r) {
  if (r && r->code == LONGJUMP && r->n >= 1) { // 멀리 뛰기: 적어 둔 묶음(setjmp)에서 레지스터를 가져온다
    u64 *b = (u64 *)r->info[0];
    c->rbx = b[1]; c->rsp = b[2]; c->rbp = b[3]; c->rsi = b[4]; c->rdi = b[5];
    for (int i = 0; i < 4; i++) c->r[12 + i] = b[6 + i];
    c->rip = b[10]; c->mxcsr = b[11];
    memcpy(c->fpu.x[6], b + 12, 160);
  } else if (r && r->code == CONSOLIDATE && r->n >= 1) {
    struct { Context c; u8 rec[0xa0]; u64 stop[6]; } __attribute__((aligned(16))) at;
    at.c = *c; at.stop[0] = c->rip; at.stop[1] = 0x33; at.stop[2] = c->efl; at.stop[3] = c->rsp; at.stop[4] = 0x2b;
    register void *f __asm__("r8") = (void *)r->info[0];
    __asm__ volatile("mov %0,%%rsp\n jmp run_catch" : : "a"(&at), "c"(r), "r"(f), "m"(at));
  }
  NtContinue(c, 0);
}
/** 목표 함수까지 거슬러 올라가며 "정리할 것 있으면 해라"라고 알리고, 목표의 target 자리에서 이어 간다 */
void API RtlUnwindEx(uptr to, uptr target, Rec *r, uptr ret, Context *c, void *hist) {
  Rec own = {0xC0000027}; Context next; Disp d;
  RtlCaptureContext(c);
  next = *c;
  if (!r) { own.addr = (void *)c->rip; r = &own; }
  r->flags |= UNWINDING | (to ? 0 : EXIT_UNWIND);
  while (on_stack(c->rsp) && c->rip) {
    void *h = step(2, &next, &d);
    if (to && d.frame > to) break;
    if (d.frame == to) r->flags |= TARGET;
    if (h) {
      d.target = target; d.ctx = c;
      if (d.frame == to) c->rax = ret;
      ((Handler)h)(r, d.frame, c, &d);
    }
    if (d.frame == to) break;
    memcpy(c, &next, 0x300); // 실제 윈도우도 xmm까지만 적는다. 프리 파스칼은 그 뒤가 짧은 묶음을 건넨다
  }
  c->rax = ret; c->rip = target;
  RtlRestoreContext(c, r);
}
void API RtlUnwind(uptr to, uptr target, Rec *r, uptr ret) { Context c; RtlUnwindEx(to, target, r, ret, &c, NULL); }
/** C의 __try. 표 한 줄은 {시작, 끝, 거르는 함수나 마무리 함수, except 자리} */
X int __C_specific_handler(Rec *r, uptr frame, Context *c, Disp *d) {
  struct { u32 n; struct { u32 lo, hi, f, jump; } s[]; } *t = d->data;
  u32 at = d->pc - d->base, to = d->target - d->base;
  for (u32 i = d->scope; i < t->n; i++) {
    if (at < t->s[i].lo || at >= t->s[i].hi) continue;
    if (r->flags & (UNWINDING | EXIT_UNWIND)) {
      // 가려는 자리가 이 구역 안이거나 바로 이 구역의 except면 정리할 것이 끝났다
      if (r->flags & TARGET && (to >= t->s[i].lo && to < t->s[i].hi || t->s[i].jump && to == t->s[i].jump)) break;
      if (!t->s[i].jump) { d->scope = i + 1; ((void (*)(u8, uptr))(d->base + t->s[i].f))(1, frame); }
      continue;
    }
    if (!t->s[i].jump) continue;
    if (t->s[i].f != 1) {
      Ptrs p = {r, c};
      int v = ((int (*)(Ptrs *, uptr))(d->base + t->s[i].f))(&p, frame);
      if (v < 0) return CONTINUE_EXECUTION;
      if (!v) continue;
    }
    RtlUnwindEx(frame, d->base + t->s[i].jump, r, r->code, d->ctx, NULL);
  }
  return CONTINUE_SEARCH;
}

/** 지금 스택을 거슬러 올라가며 돌아갈 주소들을 적는다 */
u16 API RtlCaptureStackBackTrace(u32 skip, u32 cap, uptr *out, u32 *hash) {
  Context c; u32 n = 0, sum = 0;
  RtlCaptureContext(&c);
  for (u32 i = 0; n < cap && c.rip; i++) {
    uptr base, frame; void *data; Fn *f = RtlLookupFunctionEntry(c.rip, &base, NULL);
    if (f) RtlVirtualUnwind(0, base, c.rip, f, &c, &data, &frame, NULL);
    else { if (c.rsp < fs_get(LOW) || c.rsp >= fs_get(TOP)) break; c.rip = *(uptr *)c.rsp; c.rsp += 8; }
    if (i >= skip && c.rip) sum += out[n++] = c.rip;
  }
  if (hash) *hash = sum;
  return n;
}
