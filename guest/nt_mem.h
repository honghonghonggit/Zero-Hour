// 메모리, 지도(section), 프로그램, 스레드를 커널에 바로 부탁하는 함수들.
// 남의 프로그램에 끼어드는 악성코드가 kernel32 대신 이 길로 자주 다닌다. 하는 일은 같으므로 kernel32에 넘긴다.
#pragma once
void *K VirtualAllocEx(u32, void *, u32, u32, u32);
int K VirtualFreeEx(u32, void *, u32, u32);
int K VirtualProtectEx(u32, void *, u32, u32, u32 *);
u32 K VirtualQueryEx(u32, const void *, Region *, u32);
int K ReadProcessMemory(u32, const void *, void *, u32, uptr *);
int K WriteProcessMemory(u32, void *, const void *, u32, uptr *);
u32 K CreateFileMappingW(u32, void *, u32, u32, u32, const wch *);
u32 K OpenFileMappingW(u32, int, const wch *);
void *K MapViewOfFile(u32, u32, u32, u32, u32);
int K UnmapViewOfFile(const void *);
void *K ZhMapInto(u32, u32, u32, u32, u32, void *);
int K ZhUnmapFrom(u32, void *);
u32 K ZhMapSize(u32);
int K ZhThread(u32, uptr *);
int K ZhFreeze(u32, int);
u32 K ZhQueueApc(u32, void *, uptr, uptr, uptr);
u32 K OpenProcess(u32, int, u32);
u32 K OpenThread(u32, int, u32);
u32 K CreateRemoteThread(u32, void *, u32, void *, void *, u32, u32 *);
u32 K SuspendThread(u32);
u32 K ResumeThread(u32);
int K GetThreadContext(u32, Context *);
int K SetThreadContext(u32, const Context *);
int K GetThreadTimes(u32, u64 *, u64 *, u64 *, u64 *);
int K GetThreadPriority(u32);
int K SetThreadPriority(u32, int);
u32 K GetProcessId(u32);
int K SwitchToThread(void);
int K CreateProcessW(const wch *, wch *, void *, void *, int, u32, void *, const wch *, void *, Made *);

// ---- 메모리 ----

u32 API NtAllocateVirtualMemory(u32 p, void **at, uptr zero, uptr *size, u32 kind, u32 prot) {
  if (!at || !size || !*size) return BAD_PARAM;
  if (!(kind & 0x3000) && !(kind & 0x80000)) return BAD_PARAM;
  u32 off = (u32)*at & 4095;
  void *a = VirtualAllocEx(p, *at, *size, kind, prot);
  if (!a) return fail();
  *size = *size + off + 4095 & ~4095; *at = a; // 실제로 잡힌 만큼을 알려 준다
  return 0;
}
u32 API NtFreeVirtualMemory(u32 p, void **at, uptr *size, u32 kind) {
  Region m;
  if (kind != 0x4000 && kind != 0x8000) return BAD_PARAM;
  if (!VirtualQueryEx(p, *at, &m, sizeof m) || m.state == 0x10000) return 0xC00000A0;
  u32 n = kind == 0x4000 && *size ? *size + 4095 & ~4095 : 0;
  if (!n) for (void *a = m.base, *own = a; VirtualQueryEx(p, a, &m, sizeof m) && m.base == own && m.state != 0x10000 && m.size; a = (u8 *)a + m.size) n += m.size;
  if (!VirtualFreeEx(p, *at, kind == 0x8000 ? 0 : *size, kind)) return fail();
  *at = (void *)((u32)*at & ~4095); *size = n;
  return 0;
}
u32 API NtProtectVirtualMemory(u32 p, void **at, uptr *size, u32 prot, u32 *old) {
  u32 was;
  if (!VirtualProtectEx(p, *at, *size, prot, &was)) return fail();
  if (old) *old = was;
  *size = *size + ((u32)*at & 4095) + 4095 & ~4095; *at = (void *)((u32)*at & ~4095);
  return 0;
}
u32 API NtReadVirtualMemory(u32 p, const void *a, void *o, uptr n, uptr *got) { uptr g = 0; int ok = ReadProcessMemory(p, a, o, n, &g); if (got) *got = g; return ok ? 0 : g ? 0x8000000D : fail(); }
u32 API NtWriteVirtualMemory(u32 p, void *a, const void *o, uptr n, uptr *got) { uptr g = 0; int ok = WriteProcessMemory(p, a, o, n, &g); if (got) *got = g; return ok ? 0 : g ? 0x8000000D : fail(); }
u32 K K32GetMappedFileNameW(u32, const void *, wch *, u32);
u32 API NtQueryVirtualMemory(u32 p, const void *a, u32 kind, void *o, uptr cap, uptr *got) {
  if (kind == 0) {
    if (cap < sizeof(Region)) return 0xC0000004;
    if (!VirtualQueryEx(p, a, o, sizeof(Region))) return BAD_PARAM;
    if (got) *got = sizeof(Region);
    return 0;
  }
  if (kind == 2) { // 그 자리에 펼친 파일의 이름: {길이, 주소} 뒤에 글자
    wch b[300]; u32 n = 2 * K32GetMappedFileNameW(p, a, b, 300);
    if (!n) return 0xC0000098;
    Str *s = o;
    if (got) *got = n + sizeof *s + 2;
    if (cap < n + sizeof *s + 2) return 0x80000005;
    s->len = n; s->cap = n + 2; s->p = s + 1; memcpy(s + 1, b, n + 2);
    return 0;
  }
  return 0xC0000003;
}
u32 API NtFlushInstructionCache(u32 p, const void *a, uptr n) { return 0; }
u32 API NtFlushVirtualMemory(u32 p, void **a, uptr *n, Io *io) { io->status = io->info = 0; return 0; }
u32 API NtLockVirtualMemory(u32 p, void **a, uptr *n, u32 k) { return 0; }
u32 API NtUnlockVirtualMemory(u32 p, void **a, uptr *n, u32 k) { return 0; }

// ---- 지도: 메모리 덩어리나 파일에 손잡이를 붙이고 여러 프로그램에 펼친다 ----

// 실행 파일 모양대로 펼치라고 만든 지도(SEC_IMAGE). 구역마다 제자리에 놓아야 해서 따로 기억한다.
static struct { u32 h, used; } images[32];
static int is_image(u32 h) { for (u32 i = 0; i < 32; i++) if (images[i].used && images[i].h == h) return 1; return 0; }
static u32 pe_of(const u8 *b, u32 n) { u32 e; return n < 0x40 || *(u16 *)b != 0x5a4d || (e = *(u32 *)(b + 0x3c)) + 0x100 > n || *(u32 *)(b + e) != 0x4550 ? 0 : e; }

u32 API NtCreateSection(uptr *h, u32 acc, const Attr *a, const i64 *max, u32 prot, u32 kind, u32 file) {
  wch b[300]; i64 n = max ? *max : 0;
  if (!file && !n) return BAD_PARAM;
  u32 m = CreateFileMappingW(file ? file : ~0u, NULL, kind & 0x1000000 ? 2 : prot, n >> 32, n, base_name(a, b, 300)), e = GetLastError();
  if (!m) return e == 1006 ? 0xC000011E : fail();
  if (kind & 0x1000000) {
    u8 *v = MapViewOfFile(m, 4, 0, 0, 0); int ok = v && pe_of(v, ZhMapSize(m));
    if (v) UnmapViewOfFile(v);
    if (!ok) { CloseHandle(m); return 0xC000012F; }
    for (u32 i = 0; i < 32; i++) if (!images[i].used || images[i].h == m) { images[i].h = m; images[i].used = 1; break; }
  }
  *h = m;
  return e == 183 ? 0x40000000 : 0;
}
u32 API NtOpenSection(uptr *h, u32 acc, const Attr *a) {
  static const wch KNOWN[] = L"\\KnownDlls\\";
  wch b[300], *n = base_name(a, b, 300);
  if (!n) return BAD_PARAM;
  if (!memcmp(b, KNOWN, sizeof KNOWN - 2)) { // 시스템 DLL의 깨끗한 사본을 여기서 찾는 코드가 있다
    wch p[300] = L"C:\\Windows\\System32\\"; u32 i = 0;
    do p[20 + i] = n[i]; while (n[i++] && i < 270);
    u32 f = CreateFileW(p, 0x80000000, 7, NULL, 3, 0x80, 0), e;
    if (f == ~0u) return 0xC0000034;
    e = NtCreateSection(h, acc, NULL, NULL, 2, 0x1000000, f); CloseHandle(f);
    return e;
  }
  *h = OpenFileMappingW(acc, 0, n);
  return *h ? 0 : 0xC0000034;
}
// 64비트 실행 파일(PE32+)은 바라는 주소가 8바이트라 그 뒤의 칸이 16바이트 밀린다
#define PE64(nt) (*(u16 *)((nt) + 24) == 0x20b)
// 실행 파일을 구역대로 펼치고, 바라던 주소가 아니면 주소들을 고친다
static u32 lay_image(u32 sec, u32 p, void **at, uptr *size) {
  u8 *v = MapViewOfFile(sec, 4, 0, 0, 0); u32 n = ZhMapSize(sec), e = v ? pe_of(v, n) : 0, r = 0;
  if (!e) return 0xC000007B;
  u32 all = *(u32 *)(v + e + 0x50), want = *(u32 *)(v + e + (PE64(v + e) ? 0x30 : 0x34)), head = *(u32 *)(v + e + 0x54), was; uptr put;
  u8 *a = VirtualAllocEx(p, *at ? *at : (void *)want, all, 0x3000, 0x40);
  if (!a && !*at) { a = VirtualAllocEx(p, NULL, all, 0x3000, 0x40); r = 0x40000003; } // 바라던 자리가 차 있었다
  if (!a) { UnmapViewOfFile(v); return 0xC0000018; }
  u8 *b = HeapAlloc(NULL, 8, all); u32 to = (u32)a;
  memcpy(b, v, head < n ? head : n);
  const u8 *s = v + e + 24 + *(u16 *)(v + e + 20);
  for (u32 i = 0; i < *(u16 *)(v + e + 6) && s + 40 <= v + n; i++, s += 40) {
    u32 va = *(u32 *)(s + 12), len = *(u32 *)(s + 16), from = *(u32 *)(s + 20);
    if (va < all && from < n) { if (len > n - from) len = n - from; if (len > all - va) len = all - va; memcpy(b + va, v + from, len); }
  }
  const u8 *dir = v + e + (PE64(v + e) ? 0xb0 : 0xa0);
  u32 fix = *(u32 *)dir, end = fix + *(u32 *)(dir + 4), d = to - want;
  if (d && fix) while (fix + 8 < end && end <= all && *(u32 *)(b + fix + 4) >= 8) {
    u32 page = *(u32 *)(b + fix), k = *(u32 *)(b + fix + 4);
    for (u32 i = 8; i + 2 <= k; i += 2) { u16 w = *(u16 *)(b + fix + i); if ((w >> 12 == 3 || w >> 12 == 10) && page + (w & 4095) + 4 <= all) *(u32 *)(b + page + (w & 4095)) += d; }
    fix += k;
  }
  WriteProcessMemory(p, a, b, all, &put);
  // 구역마다 정해진 쓰임(읽기, 쓰기, 실행)으로 잠근다
  s = b + e + 24 + *(u16 *)(b + e + 20);
  VirtualProtectEx(p, a, head, 2, &was);
  for (u32 i = 0; i < *(u16 *)(b + e + 6); i++, s += 40) {
    static const u8 HOW[] = {2, 32, 4, 64}; u32 f = *(u32 *)(s + 36), len = *(u32 *)(s + 8);
    if (len) VirtualProtectEx(p, a + *(u32 *)(s + 12), len, HOW[(f >> 29 & 1) | (f >> 31) << 1], &was);
  }
  HeapFree(NULL, 0, b); UnmapViewOfFile(v);
  *at = a; *size = all + 4095 & ~4095;
  return r;
}
u32 API NtMapViewOfSection(u32 sec, u32 p, void **at, uptr zero, uptr commit, i64 *off, uptr *size, u32 share, u32 kind, u32 prot) {
  if (is_image(sec)) return lay_image(sec, p, at, size);
  u32 whole = ZhMapSize(sec), from = off ? *off : 0, acc = 4 | (prot & 0x44 ? 2 : 0) | (prot & 0x88 ? 1 : 0) | (prot & 0xf0 ? 0x20 : 0);
  if (!whole) return BAD_HANDLE;
  if (from & 0xffff) return 0xC0000220;
  if (from >= whole || *size > whole - from + 4095) return 0xC000001F;
  void *a = ZhMapInto(sec, p, acc, from, *size > whole - from ? 0 : *size, *at);
  if (!a) return fail();
  *at = a; *size = (*size ? *size : whole - from) + 4095 & ~4095;
  return 0;
}
u32 API NtUnmapViewOfSection(u32 p, void *a) {
  Region m;
  if (ZhUnmapFrom(p, a)) return 0;
  if (VirtualQueryEx(p, a, &m, sizeof m) && m.base == a && VirtualFreeEx(p, a, 0, 0x8000)) return 0; // lay_image로 놓은 것
  return 0xC0000019;
}
u32 API NtQuerySection(u32 h, u32 kind, void *to, uptr cap, uptr *got) {
  struct { void *base; u32 attr; u64 size; } *o = to;
  if (kind) return 0xC0000003;
  if (cap < sizeof *o) return 0xC0000004;
  o->base = NULL; o->attr = is_image(h) ? 0x1800000 : 0x8000000; o->size = ZhMapSize(h) + 4095 & ~4095;
  if (got) *got = sizeof *o;
  return 0;
}
u32 API NtExtendSection(u32 h, i64 *n) { return 0xC0000040; }

// ---- 프로그램과 스레드 ----

typedef struct { uptr pid, tid; } Who;
u32 API NtOpenProcess(uptr *h, u32 acc, const Attr *a, const Who *w) { if (!w) return BAD_PARAM; *h = OpenProcess(acc, 0, w->pid); return *h ? 0 : GetLastError() == 87 ? 0xC000000B : fail(); }
u32 API NtOpenThread(uptr *h, u32 acc, const Attr *a, const Who *w) { if (!w) return BAD_PARAM; *h = OpenThread(acc, 0, w->tid); return *h ? 0 : GetLastError() == 87 ? 0xC000000B : fail(); }
u32 API NtSuspendProcess(u32 p) { return ZhFreeze(p, 1) ? 0 : BAD_HANDLE; }
u32 API NtResumeProcess(u32 p) { return ZhFreeze(p, 0) ? 0 : BAD_HANDLE; }
u32 API NtSuspendThread(u32 t, u32 *was) { u32 n = SuspendThread(t); if (n == ~0u) return BAD_HANDLE; if (was) *was = n; return 0; }
u32 API NtResumeThread(u32 t, u32 *was) { u32 n = ResumeThread(t); if (n == ~0u) return BAD_HANDLE; if (was) *was = n; return 0; }
u32 API NtAlertResumeThread(u32 t, u32 *was) { return NtResumeThread(t, was); }
u32 API NtAlertThread(u32 t) { uptr o[6]; return ZhThread(t, o) ? 0 : BAD_HANDLE; }
u32 API NtTestAlert(void) { WaitForSingleObjectEx((u32)-1, 0, 1); return 0; } // 맡겨 둔 일이 있으면 지금 한다
u32 API NtGetContextThread(u32 t, Context *c) { return GetThreadContext(t, c) ? 0 : fail(); }
u32 API NtSetContextThread(u32 t, const Context *c) { return SetThreadContext(t, c) ? 0 : fail(); }
u32 API NtYieldExecution(void) { return SwitchToThread() ? 0 : 0x40000024; }
u32 API NtQueueApcThread(u32 t, void *f, uptr a, uptr b, uptr c) { return ZhQueueApc(t, f, a, b, c) ? 0 : fail(); }
u32 API NtQueueApcThreadEx(u32 t, u32 r, void *f, uptr a, uptr b, uptr c) { return NtQueueApcThread(t, f, a, b, c); }
u32 API NtCreateThreadEx(uptr *h, u32 acc, const Attr *a, u32 p, void *f, void *arg, u32 flags, uptr zero, uptr stack, uptr most, uptr *more) {
  u32 id, t = CreateRemoteThread(p, NULL, stack, f, arg, flags & 1 ? 4 : 0, &id); uptr o[6];
  if (!t) return fail();
  *h = t;
  // 뒤따르는 부탁 목록: 번호(0x10003)와 TEB 주소(0x10004)를 돌려 달라고 할 수 있다
  if (more && ZhThread(t, o)) for (u32 i = 1; i + 4 <= more[0] / sizeof *more; i += 4) {
    if (more[i] == 0x10003 && more[i + 2]) *(Who *)more[i + 2] = (Who){o[0], o[1]};
    if (more[i] == 0x10004 && more[i + 2]) *(uptr *)more[i + 2] = o[2];
  }
  return 0;
}
u32 API NtQueryInformationThread(u32 t, u32 kind, u32 *o, u32 cap, u32 *got) {
  uptr v[6]; u32 n;
  if (!ZhThread(t, v)) return BAD_HANDLE;
  if (kind == 0) { // 끝난 값, TEB, 번호 둘, 돌 수 있는 CPU, 우선순위 둘
    struct { u32 code; uptr teb, pid, tid, cpus; int now, base; } *b = (void *)o;
    if (cap < sizeof *b) return 0xC0000004;
    int pr = GetThreadPriority(t);
    b->code = v[3] == 259 ? 0x103 : v[3]; b->teb = v[2]; b->pid = v[0]; b->tid = v[1]; b->cpus = 1; b->now = 8 + pr; b->base = pr; n = sizeof *b;
  } else if (kind == 1) { if (cap < 32) return 0xC0000004; GetThreadTimes(t, (u64 *)o, (u64 *)o + 1, (u64 *)o + 2, (u64 *)o + 3); n = 32; }
  else if (kind == 9) { if (cap < sizeof(uptr)) return 0xC0000004; *(uptr *)o = v[4]; n = sizeof(uptr); } // 시작 함수
  else if (kind == 12) { if (cap < 4) return 0xC0000004; o[0] = v[0] == fs_get(PID); n = 4; } // 마지막 스레드인가
  else if (kind == 17) { if (cap != 1) return 0xC0000004; *(u8 *)o = 0; n = 1; } // 디버거에게 숨었는가
  else if (kind == 20) { if (cap < 4) return 0xC0000004; o[0] = v[3] != 259; n = 4; }
  else return 0xC0000003;
  if (got) *got = n;
  return 0;
}

// 새 프로그램에 건네는 봉투(RTL_USER_PROCESS_PARAMETERS)
typedef struct { u32 max, len, flags, debug; uptr con; u32 conf; uptr in, out, err; Str dir; uptr dirh; Str dlls, image, line; void *env; u32 win[9]; u32 wflags, show; Str title, desktop, shell, run; } Params;
u32 API RtlCreateProcessParametersEx(Params **o, const Str *image, const Str *dlls, const Str *dir, const Str *line, void *env, const Str *title, const Str *desk, const Str *shell, const Str *run, u32 flags) {
  const Str *from[] = {image, dlls, dir, line, title, desk, shell, run}; u32 n = sizeof(Params);
  for (u32 i = 0; i < 8; i++) n += from[i] ? (from[i]->len + 5 & ~3) : 4;
  Params *p = HeapAlloc(NULL, 8, n); if (!p) return 0xC0000017;
  u8 *at = (u8 *)(p + 1); Str *to[] = {&p->image, &p->dlls, &p->dir, &p->line, &p->title, &p->desktop, &p->shell, &p->run};
  p->max = p->len = n; p->flags = 1; p->env = env;
  for (u32 i = 0; i < 8; i++) { u32 k = from[i] ? from[i]->len : 0; to[i]->p = at; to[i]->len = k; to[i]->cap = k + 2; if (k) memcpy(at, from[i]->p, k); at += k + 5 & ~3; }
  *o = p;
  return 0;
}
u32 API RtlCreateProcessParameters(Params **o, const Str *a, const Str *b, const Str *c, const Str *d, void *e, const Str *f, const Str *g, const Str *h, const Str *i) { return RtlCreateProcessParametersEx(o, a, b, c, d, e, f, g, h, i, 0); }
u32 API RtlDestroyProcessParameters(Params *p) { HeapFree(NULL, 0, p); return 0; }
Params *API RtlNormalizeProcessParams(Params *p) { return p; }
Params *API RtlDeNormalizeProcessParams(Params *p) { return p; }
static wch *cut(const Str *s) { wch *b = HeapAlloc(NULL, 8, s->len + 2); if (s->p) memcpy(b, s->p, s->len); return b; }
/** 봉투를 뜯어 kernel32로 켠다. */
static u32 start(const Str *image, Params *p, u32 asleep, Made *o) {
  wch *i = cut(image), *l = cut(&p->line), *d = cut(&p->dir), t[600]; uptr si[17] = {PICK(68, 104)};
  Str s = {image->len, image->cap, i};
  int ok = CreateProcessW(plain(&s, t, 600), *l ? l : NULL, NULL, NULL, 0, asleep ? 4 : 0, NULL, *d ? d : NULL, si, o);
  HeapFree(NULL, 0, i); HeapFree(NULL, 0, l); HeapFree(NULL, 0, d);
  return ok ? 0 : lost();
}
u32 API NtCreateUserProcess(uptr *p, uptr *t, u32 pa, u32 ta, void *a, void *b, u32 pf, u32 tf, Params *env, u32 *info, uptr *more) {
  Str image = env->image; Who *who = NULL;
  for (u32 i = 1; more && i + 4 <= more[0] / sizeof *more; i += 4) {
    if (more[i] == 0x20005) { image.p = (void *)more[i + 2]; image.len = image.cap = more[i + 1]; }
    if (more[i] == 0x10003) who = (Who *)more[i + 2];
  }
  Made o; u32 e = start(&image, env, tf & 1, &o);
  if (e) return e;
  *p = o.proc; *t = o.thread;
  if (who) *who = (Who){o.pid, o.tid};
  if (info) info[PICK(1, 2)] = 6; // 잘 끝났다
  return 0;
}
u32 API RtlCreateUserProcess(const Str *image, u32 attr, Params *env, void *a, void *b, u32 parent, u8 inherit, u32 debug, u32 ex, u32 *info) {
  Made o; struct { u32 size; uptr proc, thread, pid, tid; u8 image[PICK(48, 64)]; } *i = (void *)info;
  u32 e = start(image, env, 1, &o); // 이 함수로 켠 프로그램은 언제나 잠든 채로 시작한다
  if (e) return e;
  memset(i, 0, sizeof *i); i->size = sizeof *i; i->proc = o.proc; i->thread = o.thread; i->pid = o.pid; i->tid = o.tid;
  return 0;
}
