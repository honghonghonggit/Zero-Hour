// 남은 도우미: 실행 파일 들여다보기, DLL 목록, 잠금, 비트맵, 스레드 풀, 신분증 번호, 기록 남기기
#pragma once
u32 K FindResourceExW(u32, const wch *, const wch *, u32);
void K AcquireSRWLockExclusive(void *);
void K AcquireSRWLockShared(void *);
void K ReleaseSRWLockExclusive(void *);
void K ReleaseSRWLockShared(void *);
int K TryAcquireSRWLockExclusive(void *);
int K TryAcquireSRWLockShared(void *);
int K SleepConditionVariableCS(void *, void *, u32);
int K SleepConditionVariableSRW(void *, void *, u32, u32);
void K WakeConditionVariable(void *);
void K WakeAllConditionVariable(void *);
int K InitOnceExecuteOnce(void *, void *, void *, void **);
void *K CreateTimerQueue(void);
int K CreateTimerQueueTimer(void **, void *, void *, void *, u32, u32, u32);
int K DeleteTimerQueueTimer(void *, void *, void *);
int K DeleteTimerQueueEx(void *, void *);
int K QueueUserWorkItem(void *, void *, u32);
int K RegisterWaitForSingleObject(void **, u32, void *, void *, u32, u32);
int K UnregisterWaitEx(void *, void *);
u32 K GetCurrentDirectoryW(u32, wch *);
int K SetCurrentDirectoryW(const wch *);
u32 K SearchPathW(const wch *, const wch *, const wch *, u32, wch *, wch **);
u32 K ExpandEnvironmentStringsW(const wch *, wch *, u32);
void K ExitProcess(u32);
u64 K VerSetConditionMask(u64, u32, u8);
int K VerifyVersionInfoW(void *, u32, u64);
int K DisableThreadLibraryCalls(u32);

// ---- 실행 파일 들여다보기 ----

u8 *API RtlImageNtHeader(u8 *b) { u32 e; return !b || b == (u8 *)-1 || *(u16 *)b != 0x5a4d || (e = *(u32 *)(b + 0x3c)) >= 0x10000000 || *(u32 *)(b + e) != 0x4550 ? NULL : b + e; }
u32 API RtlImageNtHeaderEx(u32 f, u8 *b, u64 n, u8 **o) { if (!o || !b) return BAD_PARAM; *o = RtlImageNtHeader(b); return *o ? 0 : 0xC000007B; }
u8 *API RtlImageRvaToSection(const u8 *nt, u32 m, u32 rva) { u8 *s = (u8 *)nt + 24 + *(u16 *)(nt + 20); for (u32 i = 0; i < *(u16 *)(nt + 6); i++, s += 40) { u32 va = *(u32 *)(s + 12), n = *(u32 *)(s + 16); if (rva >= va && rva < va + n) return s; } return NULL; }
u8 *API RtlImageRvaToVa(const u8 *nt, u8 *b, u32 rva, u8 **last) { u8 *s = RtlImageRvaToSection(nt, 0, rva); if (last && s) *last = s; return s ? b + rva - *(u32 *)(s + 12) + *(u32 *)(s + 20) : NULL; }
u8 *API RtlImageDirectoryEntryToData(uptr m, u8 mapped, u16 i, u32 *n) {
  u8 *b = (u8 *)(m & ~3), *nt = RtlImageNtHeader(b); if (m & 1) mapped = 0; // 주소 끝이 1이면 파일 그대로 읽어 둔 것
  if (!nt) return NULL;
  u8 *dir = nt + (PE64(nt) ? 0x88 : 0x78); if (i >= *(u32 *)(dir - 4)) return NULL;
  u32 a = *(u32 *)(dir + 8 * i); if (!a) return NULL;
  *n = *(u32 *)(dir + 4 + 8 * i);
  return mapped || a < *(u32 *)(nt + 0x54) ? b + a : RtlImageRvaToVa(nt, b, a, NULL);
}
uptr API RtlPcToFileHeader(uptr pc, uptr *b) { Region m; *b = 0; if (VirtualQueryEx(~0u, (void *)pc, &m, sizeof m) && m.type == 0x1000000) *b = (uptr)m.base; return *b; }
void *API RtlFindExportedRoutineByName(u32 m, const char *n) { return (void *)GetProcAddress(m, n); }

// ---- DLL 목록. PEB에 매달린 고리를 그대로 훑는다 ----

typedef struct Near { struct Near *next, *prev; } Near;
static u32 peb(void) { return fs_get(PEB_AT); }
u32 API RtlGetCurrentPeb(void) { return peb(); }
static Near *mods(void) { u32 l = *(u32 *)(peb() + PICK(12, 24)); return l ? (Near *)(l + PICK(12, 16)) : NULL; }
u32 API LdrFindEntryForAddress(uptr at, void **o) { u32 a = at; Near *h = mods(); for (Near *e = h ? h->next : NULL; e && e != h; e = e->next) { u32 b = ((uptr *)e)[6], n = ((uptr *)e)[8]; if (a >= b && a < b + n) { *o = e; return 0; } } return 0xC0000225; }
u32 API LdrEnumerateLoadedModules(void *r, void (STD *f)(void *, void *, u8 *), void *ctx) { Near *h = mods(); u8 stop = 0; for (Near *e = h ? h->next : NULL; e && e != h && !stop; e = e->next) f(e, ctx, &stop); return 0; }
u32 API LdrGetDllHandleEx(u32 f, const wch *p, u32 *c, const Str *n, uptr *m) { return LdrGetDllHandle(p, c, n, m); }
u32 API LdrGetDllHandleByName(const Str *n, const Str *full, uptr *m) { return LdrGetDllHandle(NULL, NULL, full && full->len ? full : n, m); }
u32 API LdrAddRefDll(u32 f, u32 m) { return 0; }
u32 API LdrGetDllFullName(u32 m, Str *o) { void *e; u32 r; if (!m) m = *(u32 *)(peb() + PICK(8, 16)); if ((r = LdrFindEntryForAddress(m, &e))) return 0xC0000135; Str *s = (Str *)((uptr *)e + 9); RtlCopyUnicodeString(o, s); return o->cap < s->len + 2 ? TOO_SMALL : 0; }
u32 API LdrDisableThreadCalloutsForDll(u32 m) { return DisableThreadLibraryCalls(m) ? 0 : 0xC0000135; }
u32 API LdrGetProcedureAddressEx(u32 m, const Str *n, u32 ord, void **o, u32 f) { return LdrGetProcedureAddress(m, n, ord, o); }
u32 API LdrLockLoaderLock(u32 f, u32 *how, uptr *cookie) { if (how) *how = 1; if (cookie) *cookie = 1; return 0; }
u32 API LdrUnlockLoaderLock(u32 f, u32 cookie) { return 0; }
u32 API LdrRegisterDllNotification(u32 f, void *g, void *ctx, uptr *cookie) { static u32 n; *cookie = ++n; return 0; }
u32 API LdrUnregisterDllNotification(u32 cookie) { return 0; }
u32 API LdrSetDllManifestProber(void *f) { return 0; }
u32 API LdrFindResource_U(u32 m, const uptr *info, u32 depth, uptr *o) {
  u32 r = depth >= 2 ? FindResourceExW(m, (wch *)info[0], (wch *)info[1], depth > 2 ? info[2] : 0) : 0, e = GetLastError();
  *o = r;
  return r ? 0 : e == 1812 ? 0xC0000089 : e == 1813 ? 0xC000008A : 0xC000008B;
}
u32 API LdrAccessResource(u8 *m, const u32 *e, void **p, u32 *n) { if (p) *p = m + e[0]; if (n) *n = e[1]; return 0; }
u32 API LdrQueryImageFileExecutionOptions(const Str *k, const wch *v, u32 ty, void *o, u32 n, u32 *got) { return 0xC0000034; }

// ---- 잠금과 기다림 ----

void API RtlInitializeSRWLock(uptr *l) { *l = 0; }
void API RtlAcquireSRWLockExclusive(void *l) { AcquireSRWLockExclusive(l); }
void API RtlAcquireSRWLockShared(void *l) { AcquireSRWLockShared(l); }
void API RtlReleaseSRWLockExclusive(void *l) { ReleaseSRWLockExclusive(l); }
void API RtlReleaseSRWLockShared(void *l) { ReleaseSRWLockShared(l); }
u8 API RtlTryAcquireSRWLockExclusive(void *l) { return TryAcquireSRWLockExclusive(l); }
u8 API RtlTryAcquireSRWLockShared(void *l) { return TryAcquireSRWLockShared(l); }
void API RtlInitializeConditionVariable(uptr *c) { *c = 0; }
void API RtlWakeConditionVariable(void *c) { WakeConditionVariable(c); }
void API RtlWakeAllConditionVariable(void *c) { WakeAllConditionVariable(c); }
u32 API RtlSleepConditionVariableCS(void *c, void *l, const i64 *t) { return SleepConditionVariableCS(c, l, span(t)) ? 0 : 0x102; }
u32 API RtlSleepConditionVariableSRW(void *c, void *l, const i64 *t, u32 f) { return SleepConditionVariableSRW(c, l, span(t), f) ? 0 : 0x102; }
void API RtlRunOnceInitialize(uptr *o) { *o = 0; }
u32 API RtlRunOnceExecuteOnce(void *o, void *f, void *arg, void **ctx) { return InitOnceExecuteOnce(o, f, arg, ctx) ? 0 : 0xC0000001; }
u32 API RtlInitializeCriticalSectionAndSpinCount(void *c, u32 n) { InitializeCriticalSection(c); return 0; }
u32 API RtlInitializeCriticalSectionEx(void *c, u32 n, u32 f) { InitializeCriticalSection(c); return 0; }
u32 API RtlSetCriticalSectionSpinCount(Crit *c, u32 n) { u32 o = c->spin; c->spin = n; return o; }
int API RtlIsCriticalSectionLocked(const Crit *c) { return c->deep != 0; }
int API RtlIsCriticalSectionLockedByThread(const Crit *c) { return c->owner == fs_get(TID) && c->deep; }
static Crit peb_lock;
/** PEB에 그 잠금의 자리를 적어 둔다. 거기서 직접 찾아 쓰는 프로그램이 있다 */
static void peb_ready(void) { InitializeCriticalSection(&peb_lock); *(Crit **)(peb() + PICK(0x1c, 0x38)) = &peb_lock; }
void API RtlAcquirePebLock(void) { EnterCriticalSection(&peb_lock); }
void API RtlReleasePebLock(void) { LeaveCriticalSection(&peb_lock); }
// 읽기 쓰기 잠금의 옛 모양. 첫 칸에 요즘 잠금을 두고, 셋째 칸에 혼자 쓰는 스레드를 적는다
void API RtlInitializeResource(u32 *r) { memset(r, 0, 56); }
void API RtlDeleteResource(u32 *r) {}
u8 API RtlAcquireResourceExclusive(u32 *r, u8 wait) { if (r[2] == fs_get(TID)) { r[3]++; return 1; } if (wait) AcquireSRWLockExclusive(r); else if (!TryAcquireSRWLockExclusive(r)) return 0; r[2] = fs_get(TID); r[3] = 1; return 1; }
u8 API RtlAcquireResourceShared(u32 *r, u8 wait) { if (r[2] == fs_get(TID)) { r[3]++; return 1; } if (wait) AcquireSRWLockShared(r); else if (!TryAcquireSRWLockShared(r)) return 0; return 1; }
void API RtlReleaseResource(u32 *r) { if (r[2] == fs_get(TID)) { if (!--r[3]) { r[2] = 0; ReleaseSRWLockExclusive(r); } } else ReleaseSRWLockShared(r); }

// ---- 시계 줄, 맡겨 두는 일, 스레드 풀. 모두 kernel32의 것과 같은 물건이다 ----

u32 API RtlCreateTimerQueue(void **q) { return (*q = CreateTimerQueue()) ? 0 : NO_MEMORY; }
u32 API RtlCreateTimer(void *q, void **t, void *f, void *arg, u32 due, u32 every, u32 flags) { return CreateTimerQueueTimer(t, q, f, arg, due, every, flags) ? 0 : fail(); }
u32 API RtlDeleteTimer(void *q, void *t, void *ev) { return DeleteTimerQueueTimer(q, t, ev) ? 0 : fail(); }
u32 API RtlDeleteTimerQueueEx(void *q, void *ev) { return DeleteTimerQueueEx(q, ev) ? 0 : fail(); }
u32 API RtlDeleteTimerQueue(void *q) { return RtlDeleteTimerQueueEx(q, NULL); }
typedef struct { void (STD *f)(void *); void *arg; } Job;
static u32 STD do_job(Job *j) { Job k = *j; HeapFree(NULL, 0, j); k.f(k.arg); return 0; } // 여기 함수는 값을 돌려주지 않는다
u32 API RtlQueueWorkItem(void *f, void *arg, u32 flags) { Job *j = HeapAlloc(NULL, 0, sizeof *j); if (!j) return NO_MEMORY; j->f = f; j->arg = arg; return QueueUserWorkItem(do_job, j, flags) ? 0 : fail(); }
u32 API RtlRegisterWait(void **o, u32 h, void *f, void *arg, u32 ms, u32 flags) { return RegisterWaitForSingleObject(o, h, f, arg, ms, flags) ? 0 : fail(); }
u32 API RtlDeregisterWaitEx(void *w, void *ev) { return UnregisterWaitEx(w, ev) ? 0 : fail(); }
u32 API RtlDeregisterWait(void *w) { return RtlDeregisterWaitEx(w, NULL); }
void *K CreateThreadpoolWork(void *, void *, void *);
void K SubmitThreadpoolWork(void *);
void K WaitForThreadpoolWorkCallbacks(void *, int);
void K CloseThreadpoolWork(void *);
void *K CreateThreadpoolTimer(void *, void *, void *);
void K SetThreadpoolTimer(void *, const i64 *, u32, u32);
void K WaitForThreadpoolTimerCallbacks(void *, int);
void K CloseThreadpoolTimer(void *);
void *K CreateThreadpoolWait(void *, void *, void *);
void K SetThreadpoolWait(void *, void *, const i64 *);
void K WaitForThreadpoolWaitCallbacks(void *, int);
void K CloseThreadpoolWait(void *);
u32 API TpAllocWork(void **o, void *f, void *arg, void *env) { return (*o = CreateThreadpoolWork(f, arg, env)) ? 0 : NO_MEMORY; }
void API TpPostWork(void *w) { SubmitThreadpoolWork(w); }
void API TpWaitForWork(void *w, int drop) { WaitForThreadpoolWorkCallbacks(w, drop); }
void API TpReleaseWork(void *w) { CloseThreadpoolWork(w); }
u32 API TpAllocTimer(void **o, void *f, void *arg, void *env) { return (*o = CreateThreadpoolTimer(f, arg, env)) ? 0 : NO_MEMORY; }
void API TpSetTimer(void *t, const i64 *due, u32 every, u32 slack) { SetThreadpoolTimer(t, due, every, slack); }
void API TpWaitForTimer(void *t, int drop) { WaitForThreadpoolTimerCallbacks(t, drop); }
void API TpReleaseTimer(void *t) { CloseThreadpoolTimer(t); }
u32 API TpAllocWait(void **o, void *f, void *arg, void *env) { return (*o = CreateThreadpoolWait(f, arg, env)) ? 0 : NO_MEMORY; }
void API TpSetWait(void *w, void *h, const i64 *t) { SetThreadpoolWait(w, h, t); }
void API TpWaitForWait(void *w, int drop) { WaitForThreadpoolWaitCallbacks(w, drop); }
void API TpReleaseWait(void *w) { CloseThreadpoolWait(w); }
static void STD simple_shot(void *in, void **a, void *w) { void (STD *f)(void *, void *) = a[0]; void *arg = a[1]; HeapFree(NULL, 0, a); f(in, arg); }
u32 API TpSimpleTryPost(void *f, void *arg, void *env) { void **a = HeapAlloc(NULL, 0, 2 * sizeof *a), *w; if (!a) return NO_MEMORY; a[0] = f; a[1] = arg; w = CreateThreadpoolWork(simple_shot, a, env); if (!w) return NO_MEMORY; SubmitThreadpoolWork(w); return 0; }

// ---- 비트맵: {칸 수, 칸들} ----

typedef struct { u32 n, *b; } Bits;
#define BIT(m, i) ((m)->b[(i) >> 5] >> ((i) & 31) & 1)
void API RtlInitializeBitMap(Bits *m, u32 *b, u32 n) { m->n = n; m->b = b; }
void API RtlSetAllBits(Bits *m) { memset(m->b, 255, (m->n + 31) / 32 * 4); }
void API RtlClearAllBits(Bits *m) { memset(m->b, 0, (m->n + 31) / 32 * 4); }
void API RtlSetBits(Bits *m, u32 at, u32 n) { for (; n-- && at < m->n; at++) m->b[at >> 5] |= 1u << (at & 31); }
void API RtlClearBits(Bits *m, u32 at, u32 n) { for (; n-- && at < m->n; at++) m->b[at >> 5] &= ~(1u << (at & 31)); }
void API RtlSetBit(Bits *m, u32 at) { RtlSetBits(m, at, 1); }
void API RtlClearBit(Bits *m, u32 at) { RtlClearBits(m, at, 1); }
u8 API RtlTestBit(const Bits *m, u32 at) { return at < m->n && BIT(m, at); }
static int all(const Bits *m, u32 at, u32 n, u32 v) { if (!n || at >= m->n || n > m->n - at) return 0; for (; n--; at++) if (BIT(m, at) != v) return 0; return 1; }
int API RtlAreBitsSet(const Bits *m, u32 at, u32 n) { return all(m, at, n, 1); }
int API RtlAreBitsClear(const Bits *m, u32 at, u32 n) { return all(m, at, n, 0); }
u32 API RtlNumberOfSetBits(const Bits *m) { u32 c = 0; for (u32 i = 0; i < m->n; i++) c += BIT(m, i); return c; }
u32 API RtlNumberOfClearBits(const Bits *m) { return m->n - RtlNumberOfSetBits(m); }
static u32 seek(const Bits *m, u32 n, u32 hint, u32 v) { // 힌트에서 끝까지, 없으면 처음부터
  if (!n) return hint < m->n ? hint & ~7 : 0;
  if (n > m->n) return ~0u;
  if (hint >= m->n) hint = 0;
  for (int turn = 0; turn < 2; turn++, hint = 0) for (u32 i = hint, c = 0; i < m->n; i++) { c = BIT(m, i) == v ? c + 1 : 0; if (c == n) return i + 1 - n; }
  return ~0u;
}
u32 API RtlFindSetBits(const Bits *m, u32 n, u32 hint) { return seek(m, n, hint, 1); }
u32 API RtlFindClearBits(const Bits *m, u32 n, u32 hint) { return seek(m, n, hint, 0); }
u32 API RtlFindSetBitsAndClear(Bits *m, u32 n, u32 hint) { u32 i = seek(m, n, hint, 1); if (i != ~0u) RtlClearBits(m, i, n); return i; }
u32 API RtlFindClearBitsAndSet(Bits *m, u32 n, u32 hint) { u32 i = seek(m, n, hint, 0); if (i != ~0u) RtlSetBits(m, i, n); return i; }

// ---- 메모리와 힙 ----

u32 API RtlCompareMemory(const u8 *a, const u8 *b, u32 n) { u32 i = 0; while (i < n && a[i] == b[i]) i++; return i; }
u32 API RtlCompareMemoryUlong(const u32 *a, u32 n, u32 v) { u32 i = 0; if ((u32)a & 3) return 0; for (n /= 4; i < n && a[i] == v; i++); return 4 * i; }
void API RtlFillMemoryUlong(u32 *a, u32 n, u32 v) { for (n /= 4; n--;) *a++ = v; }
void API RtlCopyMemory(void *d, const void *s, u32 n) { memcpy(d, s, n); }
u8 API RtlValidateHeap(void *h, u32 f, void *p) { return 1; }
u8 API RtlLockHeap(void *h) { return 1; }
u8 API RtlUnlockHeap(void *h) { return 1; }
u32 API RtlCompactHeap(void *h, u32 f) { return 0x10000; }
u32 API RtlWalkHeap(void *h, void *e) { return 0x8000001A; }
u32 API RtlGetProcessHeaps(u32 n, uptr *o) { if (n) o[0] = *(u32 *)(peb() + PICK(0x18, 0x30)); return 1; }
u32 API RtlQueryHeapInformation(void *h, u32 k, u32 *o, uptr n, uptr *got) { if (k) return 0xC0000003; if (got) *got = 4; if (n < 4) return TOO_SMALL; *o = 2; return 0; }

// ---- 자리와 환경 ----

#ifdef _WIN64
u32 API RtlGetCurrentDirectory_U(u32 cap, wch *o) { return 2 * GetCurrentDirectoryW(cap / 2, o); }
#else
u32 STD cur_dir(u32 cap, wch *o) { return 2 * GetCurrentDirectoryW(cap / 2, o); }
// 유닉스에서 옮겨 온 프로그램의 바탕(cygwin1.dll)은 이 함수의 첫 32바이트에서 call 명령을 찾아 숨은 자료의 자리를 짐작한다.
// 여기에는 그런 자료가 없으므로 call 없이 건너뛰기만 두어 "못 찾았다"로 끝나게 한다. 그러면 보통의 길로 간다.
__asm__(".globl _RtlGetCurrentDirectory_U@8\n_RtlGetCurrentDirectory_U@8:\n jmp _cur_dir@8\n .fill 40,1,0x90\n"
  ".section .drectve\n .ascii \" -export:RtlGetCurrentDirectory_U@8\"\n .text\n");
#endif
u32 API RtlSetCurrentDirectory_U(const Str *s) { wch b[600]; return SetCurrentDirectoryW(plain(s, b, 600)) ? 0 : lost(); }
u32 API RtlDosSearchPath_U(const wch *p, const wch *n, const wch *ext, u32 cap, wch *o, wch **f) { return 2 * SearchPathW(p, n, ext, cap / 2, o, f); }
int API RtlDosPathNameToRelativeNtPathName_U(const wch *s, Str *o, wch **f, u32 *r) { if (r) r[0] = r[1] = r[2] = r[3] = 0; return RtlDosPathNameToNtPathName_U(s, o, f, NULL); }
u32 API RtlDosPathNameToNtPathName_U_WithStatus(const wch *s, Str *o, wch **f, u32 *r) { return RtlDosPathNameToNtPathName_U(s, o, f, r) ? 0 : 0xC0000033; }
void API RtlReleaseRelativeName(void *r) {}
u32 API RtlGetLongestNtPathLength(void) { return 269; }
u32 API RtlExpandEnvironmentStrings_U(void *env, const Str *s, Str *d, u32 *need) { wch a[1024], b[2048]; if (env) return BAD_PARAM; u32 n = 2 * ExpandEnvironmentStringsW(plain(s, a, 1024), b, 2048); if (need) *need = n; if (n > d->cap) return TOO_SMALL; memcpy(d->p, b, n); d->len = n - 2; return 0; }
u32 API RtlQueryEnvironmentVariable(void *env, const wch *n, u32 k, wch *o, u32 cap, u32 *got) { wch b[300]; Str a = {2 * k, 2 * k, (void *)n}; if (env) return BAD_PARAM; u32 z = GetEnvironmentVariableW(plain(&a, b, 300), o, cap); if (!z) return 0xC0000100; *got = z; return z >= cap ? TOO_SMALL : 0; }
u32 API RtlIsDosDeviceName_U(const wch *s) { // CON, PRN, AUX, NUL, COM1.., LPT1..: {자리, 길이}
  static const char N[] = "CONPRNAUXNULCOMLPT"; u32 n = lenw(s), at = n; while (at && s[at - 1] != '\\' && s[at - 1] != '/') at--;
  u32 k = 0; while (s[at + k] && s[at + k] != '.' && s[at + k] != ':' && s[at + k] != ' ') k++;
  if (k < 3 || k > 4) return 0;
  for (u32 i = 0; i < 6; i++) if (up(s[at]) == N[3 * i] && up(s[at + 1]) == N[3 * i + 1] && up(s[at + 2]) == N[3 * i + 2] && (i < 4 ? k == 3 : k == 4 && s[at + 3] >= '1' && s[at + 3] <= '9')) return 2 * at << 16 | 2 * k;
  return 0;
}
u32 API RtlLocalTimeToSystemTime(const u64 *a, u64 *b) { u64 l; FileTimeToLocalFileTime(a, &l); *b = *a - (l - *a); return 0; }
void API RtlTimeToElapsedTimeFields(const u64 *t, u16 *o) { u64 v = *t / 10000; memset(o, 0, 16); o[6] = v % 1000; v /= 1000; o[5] = v % 60; v /= 60; o[4] = v % 60; v /= 60; o[3] = v % 24; o[2] = v / 24; }
void API RtlGetNtVersionNumbers(u32 *a, u32 *b, u32 *c) { u32 p = peb(); if (a) *a = *(u32 *)(p + PICK(0xa4, 0x118)); if (b) *b = *(u32 *)(p + PICK(0xa8, 0x11c)); if (c) *c = 0xF0000000 | *(u16 *)(p + PICK(0xac, 0x120)); }
u32 API RtlVerifyVersionInfo(void *v, u32 m, u64 c) { return VerifyVersionInfoW(v, m, c) ? 0 : 0xC0000059; }
u32 API RtlGetProductType(u32 *o) { *o = 1; return 1; }
int API RtlGetProductInfo(u32 a, u32 b, u32 c, u32 d, u32 *o) { *o = 1; return 1; }
int API RtlIsProcessorFeaturePresent(u32 f) { return f < 64 && *(u8 *)(0x7ffe0274 + f); }
u32 API RtlGetCurrentProcessorNumber(void) { return 0; }
u32 API RtlGetNtGlobalFlags(void) { return *(u32 *)(peb() + PICK(0x68, 0xbc)); }
u32 API RtlGetLastWin32Error(void) { return fs_get(LAST); }
void API RtlSetLastWin32Error(u32 e) { fs_set(LAST, e); }
void API RtlRestoreLastWin32Error(u32 e) { fs_set(LAST, e); }
u32 API RtlGetLastNtStatus(void) { return fs_get(PICK(0xbf4, 0x1250)); }
void API RtlSetLastWin32ErrorAndNtStatusFromNtStatus(u32 s) { fs_set(PICK(0xbf4, 0x1250), s); fs_set(LAST, RtlNtStatusToDosError(s)); }
u32 API RtlNtStatusToDosErrorNoTeb(u32 s) { return RtlNtStatusToDosError(s); }
u32 API RtlGetThreadErrorMode(void) { return 0; }
u32 API RtlSetThreadErrorMode(u32 m, u32 *o) { if (o) *o = 0; return 0; }
u32 API RtlWow64EnableFsRedirection(u8 on) { return 0xC0000002; }
u32 API RtlWow64EnableFsRedirectionEx(u32 off, u32 *o) { return 0xC0000002; }
u32 API RtlSetThreadIsCritical(u8 on, u8 *was, u8 check) { return 0xC0000061; }
u32 API RtlSetProcessIsCritical(u8 on, u8 *was, u8 check) { return 0xC0000061; } // 끄면 파란 화면이 뜨게 하는 수법. 권한이 없다
void API RtlExitUserThread(u32 c) { ExitThread(c); }
void API RtlExitUserProcess(u32 c) { ExitProcess(c); }
void API LdrShutdownProcess(void) {}
void API LdrShutdownThread(void) {}
void API DbgBreakPoint(void) { __asm__("int3"); }
void API DbgUserBreakPoint(void) { __asm__("int3"); }
void API DbgUiRemoteBreakin(void *arg) { __asm__("int3"); ExitThread(0); } // 붙은 디버거를 깨우는 자리
u32 API DbgUiConnectToDbg(void) { return 0xC0000022; }
u32 API RtlUnhandledExceptionFilter(Ptrs *p) { return ZhTopFilter ? ZhTopFilter(p) : 0; }
void *API RtlSetUnhandledExceptionFilter(void *f) { return ZhFilter(f); }
void *API RtlAddVectoredContinueHandler(u32 first, void *f) { return HeapAlloc(NULL, 8, 8); } // 이어 가기로 한 뒤에 부르는 것. 부를 일이 없다
u32 API RtlRemoveVectoredContinueHandler(void *h) { return HeapFree(NULL, 0, h); }
void *API RtlEncodePointer(uptr p) { return (void *)(p ^ 0x5a827999); }
void *API RtlDecodePointer(uptr p) { return (void *)(p ^ 0x5a827999); }
void *API RtlEncodeSystemPointer(uptr p) { return RtlEncodePointer(p); }
void *API RtlDecodeSystemPointer(uptr p) { return RtlDecodePointer(p); }

// ---- 신분 번호와 권한 목록 ----

u8 *API RtlSubAuthorityCountSid(u8 *s) { return s + 1; }
u8 *API RtlIdentifierAuthoritySid(u8 *s) { return s + 2; }
u32 API RtlAllocateAndInitializeSid(const u8 *who, u8 n, u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h, u8 **o) { u32 v[] = {a, b, c, d, e, f, g, h}; if (n > 8) return 0xC0000078; if (!(*o = HeapAlloc(NULL, 8, 8 + 4 * n))) return NO_MEMORY; RtlInitializeSid(*o, who, n); memcpy(*o + 8, v, 4 * n); return 0; }
void *API RtlFreeSid(u8 *s) { HeapFree(NULL, 0, s); return NULL; }
int API RtlEqualPrefixSid(const u8 *a, const u8 *b) { return a[1] == b[1] && !memcmp(a, b, 8 + (a[1] ? 4 * a[1] - 4 : 0)); }
u8 API RtlValidAcl(const u8 *a) { if (!a || a[0] < 2 || a[0] > 4) return 0; u32 at = 8, n = *(u16 *)(a + 2); for (u32 i = 0; i < *(u16 *)(a + 4); i++) { if (at + 4 > n) return 0; at += *(u16 *)(a + at + 2); } return at <= n; }
u32 API RtlGetAce(u8 *a, u32 i, u8 **o) { u32 at = 8; if (i >= *(u16 *)(a + 4)) return BAD_PARAM; while (i--) at += *(u16 *)(a + at + 2); *o = a + at; return 0; }
u32 API RtlAddAccessAllowedAceEx(u8 *a, u32 v, u32 flags, u32 mask, const u8 *sid) { u32 e = RtlAddAccessAllowedAce(a, v, mask, sid); u8 *p; if (!e && !RtlGetAce(a, *(u16 *)(a + 4) - 1, &p)) p[1] = flags; return e; }
u8 API RtlValidSecurityDescriptor(const u8 *d) { return d && d[0] == 1; }
u32 API RtlLengthSecurityDescriptor(const u8 *d) { u32 rel = *(u16 *)(d + 2) >> 15, n = rel ? 20 : SD_SIZE; for (int i = 0; i < 4; i++) { u32 v = *(u32 *)(d + (rel ? 4 + 4 * i : SD(i))); if (!v) continue; const u8 *p = rel ? d + v : (u8 *)v; n += (i < 2 ? RtlLengthSid(p) : *(u16 *)(p + 2)) + 3 & ~3; } return n; }
u32 API RtlSetOwnerSecurityDescriptor(u8 *d, void *s, u8 def) { *(void **)(d + SD(0)) = s; return 0; }
u32 API RtlSetGroupSecurityDescriptor(u8 *d, void *s, u8 def) { *(void **)(d + SD(1)) = s; return 0; }
u32 API RtlSetSaclSecurityDescriptor(u8 *d, u8 has, void *acl, u8 def) { *(u16 *)(d + 2) |= has ? 16 : 0; *(void **)(d + SD(2)) = acl; return 0; }
u32 API RtlGetDaclSecurityDescriptor(u8 *d, u8 *has, u8 **acl, u8 *def) { u16 c = *(u16 *)(d + 2); u32 v = *(u32 *)(d + (c >> 15 ? 16 : SD(3))); *has = c >> 2 & 1; if (*has) { *acl = v && c >> 15 ? d + v : (u8 *)v; *def = c >> 3 & 1; } return 0; }
u32 API RtlGetOwnerSecurityDescriptor(u8 *d, u8 **o, u8 *def) { u32 v = *(u32 *)(d + (*(u16 *)(d + 2) >> 15 ? 4 : SD(0))); *o = v && *(u16 *)(d + 2) >> 15 ? d + v : (u8 *)v; *def = *(u16 *)(d + 2) & 1; return 0; }
u32 API RtlImpersonateSelf(u32 level) { return 0; }

// ---- 기록 남기기(ETW)와 사용 통계. 받아 적는 사람이 없어도 실패는 아니다 ----

u32 API EtwEventRegister(const void *id, void *f, void *ctx, u64 *h) { static u64 n; *h = ++n; return 0; }
u32 API EtwEventUnregister(u64 h) { return 0; }
u8 API EtwEventEnabled(u64 h, const void *d) { return 0; }
u8 API EtwEventProviderEnabled(u64 h, u8 level, u64 key) { return 0; }
u32 API EtwEventWrite(u64 h, const void *d, u32 n, const void *v) { return 0; }
u32 API EtwEventWriteTransfer(u64 h, const void *d, const void *a, const void *b, u32 n, const void *v) { return 0; }
u32 API EtwEventWriteString(u64 h, u8 level, u64 key, const wch *s) { return 0; }
u32 API EtwEventSetInformation(u64 h, u32 k, const void *p, u32 n) { return 0; }
u32 API EtwEventActivityIdControl(u32 c, void *id) { return 0; }
u32 API EtwRegisterTraceGuidsW(void *f, void *ctx, const void *id, u32 n, void *t, const wch *a, const wch *b, u64 *h) { return EtwEventRegister(id, f, ctx, h); }
u32 API EtwRegisterTraceGuidsA(void *f, void *ctx, const void *id, u32 n, void *t, const char *a, const char *b, u64 *h) { return EtwEventRegister(id, f, ctx, h); }
u32 API EtwUnregisterTraceGuids(u64 h) { return 0; }
u32 API EtwGetTraceEnableFlags(u64 h) { return 0; }
u8 API EtwGetTraceEnableLevel(u64 h) { return 0; }
u64 API EtwGetTraceLoggerHandle(void *b) { return ~0ull; }
int API WinSqmIsOptedIn(void) { return 0; }
int API WinSqmIsOptedInEx(u32 f) { return 0; }
u32 API WinSqmStartSession(void *a, u32 b, u32 c) { return 0; }
u32 API WinSqmEndSession(u32 h) { return 0; }

u32 API RtlFirstFreeAce(u8 *a, u8 **o) { u32 at = 8, n = *(u16 *)(a + 2); *o = NULL; for (u32 i = 0; i < *(u16 *)(a + 4); i++) { if (at + 4 > n) return 0; at += *(u16 *)(a + at + 2); } if (at < n) *o = a + at; return 1; }
u32 API RtlAddAccessDeniedAceEx(u8 *a, u32 v, u32 flags, u32 mask, const u8 *sid) { u32 e = RtlAddAccessAllowedAceEx(a, v, flags, mask, sid); u8 *p; if (!e && !RtlGetAce(a, *(u16 *)(a + 4) - 1, &p)) p[0] = 1; return e; }
u32 API RtlAddAccessDeniedAce(u8 *a, u32 v, u32 mask, const u8 *sid) { return RtlAddAccessDeniedAceEx(a, v, 0, mask, sid); }
u32 API RtlAddAce(u8 *a, u32 v, u32 at, const u8 *list, u32 n) { u8 *end; u32 c = 0, p = 0; if (!RtlFirstFreeAce(a, &end) || !end || end + n > a + *(u16 *)(a + 2)) return TOO_SMALL; for (; p + 4 <= n; p += *(u16 *)(list + p + 2)) c++; u8 *to = end; if (at < *(u16 *)(a + 4)) RtlGetAce(a, at, &to); memmove(to + n, to, end - to); memcpy(to, list, n); *(u16 *)(a + 4) += c; return 0; }
u32 API RtlDeleteAce(u8 *a, u32 i) { u8 *p, *end; if (RtlGetAce(a, i, &p)) return BAD_PARAM; RtlFirstFreeAce(a, &end); if (!end) end = a + *(u16 *)(a + 2); u32 n = *(u16 *)(p + 2); memmove(p, p + n, end - p - n); --*(u16 *)(a + 4); return 0; }
u32 API RtlGetControlSecurityDescriptor(const u8 *d, u16 *c, u32 *v) { *v = d[0]; if (d[0] != 1) return 0xC0000058; *c = *(u16 *)(d + 2); return 0; }
u32 API RtlSetControlSecurityDescriptor(u8 *d, u16 which, u16 v) { if ((which | v) & ~0x3f00) return BAD_PARAM; *(u16 *)(d + 2) = *(u16 *)(d + 2) & ~which | v; return 0; }
u32 API RtlGetGroupSecurityDescriptor(u8 *d, u8 **o, u8 *def) { u32 v = *(u32 *)(d + 8); *o = v && *(u16 *)(d + 2) >> 15 ? d + v : (u8 *)v; *def = *(u16 *)(d + 2) >> 1 & 1; return 0; }
u32 API RtlGetSaclSecurityDescriptor(u8 *d, u8 *has, u8 **acl, u8 *def) { u16 c = *(u16 *)(d + 2); u32 v = *(u32 *)(d + 12); *has = c >> 4 & 1; if (*has) { *acl = v && c >> 15 ? d + v : (u8 *)v; *def = c >> 5 & 1; } return 0; }
/** 흩어진 조각(주인, 무리, 목록 둘)을 한 덩어리로 모은다 */
u32 API RtlAbsoluteToSelfRelativeSD(const u8 *d, u8 *o, u32 *n) {
  u32 need = RtlLengthSecurityDescriptor(d), at = 20; static const u8 ORDER[] = {12, 16, 4, 8};
  if (*(u16 *)(d + 2) >> 15) return 0xC00000E7;
  if (*n < need) { *n = need; return TOO_SMALL; }
  memset(o, 0, need); memcpy(o, d, 4); *(u16 *)(o + 2) |= 0x8000;
  for (int i = 0; i < 4; i++) { const u8 *p = *(u8 **)(d + ORDER[i]); if (!p) continue; u32 z = i < 2 ? *(u16 *)(p + 2) : RtlLengthSid(p); memcpy(o + at, p, z); *(u32 *)(o + ORDER[i]) = at; at += z + 3 & ~3; }
  *n = need;
  return 0;
}
u32 API RtlMakeSelfRelativeSD(const u8 *d, u8 *o, u32 *n) { u32 need = RtlLengthSecurityDescriptor(d); if (!(*(u16 *)(d + 2) >> 15)) return RtlAbsoluteToSelfRelativeSD(d, o, n); if (*n < need) { *n = need; return TOO_SMALL; } memcpy(o, d, need); *n = need; return 0; }
// 다른 프로그램의 힙과 DLL을 떠서 보는 디버거용 창구. 담을 그릇만 준다
void *API RtlCreateQueryDebugBuffer(u32 n, u8 ev) { return HeapAlloc(NULL, 8, 0x10000); }
u32 API RtlDestroyQueryDebugBuffer(void *b) { HeapFree(NULL, 0, b); return 0; }
u32 API RtlQueryProcessDebugInformation(u32 pid, u32 what, void *b) { return 0xC0000022; }
u32 API NtAccessCheck(void *sd, u32 t, u32 want, void *map, void *set, u32 *n, u32 *got, u32 *st) { *got = want & 0x2000000 ? 0x1f01ff : want; *st = 0; return 0; }
u32 API NtCreateToken(uptr *h, u32 a, void *b, u32 c, void *d, void *e, void *f, void *g, void *i, void *j, void *k, void *l, void *m) { return 0xC0000061; }
u32 API NtQueryTimer(u32 h, u32 kind, u32 *o, u32 cap, u32 *got) { if (kind || cap < 16) return kind ? 0xC0000003 : 0xC0000004; u32 r = WaitForSingleObjectEx(h, 0, 0); if (r == ~0u) return BAD_HANDLE; o[0] = o[1] = 0; o[2] = !r; if (got) *got = 16; return 0; }
// 파일에 덧붙이는 이름표(EA)와 사용자별 할당량은 이 디스크에 없다
u32 API NtQueryEaFile(u32 h, Io *io, void *o, u32 n, u8 one, void *l, u32 ln, u32 *i, u8 again) { io->info = 0; return io->status = 0xC0000052; }
u32 API NtSetEaFile(u32 h, Io *io, void *p, u32 n) { io->info = 0; return io->status = 0xC000004F; }
u32 API NtQueryQuotaInformationFile(u32 h, Io *io, void *o, u32 n, u8 one, void *l, u32 ln, void *s, u8 again) { io->info = 0; return io->status = 0xC0000010; }
u32 API NtSetQuotaInformationFile(u32 h, Io *io, void *o, u32 n) { io->info = 0; return io->status = 0xC0000010; }
u32 API NtSetVolumeInformationFile(u32 h, Io *io, void *o, u32 n, u32 k) { io->info = 0; return io->status = 0xC0000022; }
