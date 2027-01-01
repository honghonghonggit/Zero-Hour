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
void *K HeapReAlloc(void *, u32, void *, u32);
uptr K HeapSize(void *, u32, void *);
u32 K GetProcAddress(u32, const char *);
int K CloseHandle(u32);
u32 K CreateEventW(void *, int, int, const wch *);
u32 K CreateSemaphoreW(void *, int, int, const wch *);
int K SetEvent(u32);
int K ResetEvent(u32);
int K ReleaseSemaphore(u32, int, int *);
u32 K WaitForSingleObjectEx(u32, u32, int);
u32 K GetLastError(void);
void K EnterCriticalSection(void *);
void K LeaveCriticalSection(void *);
int K TryEnterCriticalSection(void *);
void K InitializeCriticalSection(void *);
void K DeleteCriticalSection(void *);
void K Sleep(u32);
int K QueryPerformanceCounter(u64 *);
u32 K GetEnvironmentVariableW(const wch *, wch *, u32);
u32 K GetFullPathNameW(const wch *, u32, wch *, wch **);
u32 K GetFileAttributesW(const wch *);
void *K InterlockedPushEntrySList(void *, void *);
void *K InterlockedPopEntrySList(void *);
void *K InterlockedFlushSList(void *);

#ifdef _WIN64
#include "seh64.h"
#else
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
#endif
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

void API ZhThreadStart(u32 (STD *f)(void *), void *arg) { ExitThread(f(arg)); }

// ---- 자주 쓰는 도우미 ----
typedef struct { u16 len, cap; void *p; } Str;
static u32 lenw(const wch *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 lena(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
void API RtlInitUnicodeString(Str *d, const wch *s) { u32 n = s ? 2 * lenw(s) : 0; d->len = n; d->cap = s ? n + 2 : 0; d->p = (void *)s; }
void API RtlInitAnsiString(Str *d, const char *s) { u32 n = s ? lena(s) : 0; d->len = n; d->cap = s ? n + 1 : 0; d->p = (void *)s; }
void API RtlFreeUnicodeString(Str *d) { if (d->p) HeapFree(NULL, 0, d->p); d->p = NULL; }
u32 API RtlNtStatusToDosError(u32 s) {
  static const u32 t[][2] = {
    {0, 0}, {0x102, 258}, {0x103, 997}, {0x105, 234}, {0x40000000, 183}, {0x80000005, 234}, {0x80000006, 18}, {0x8000001A, 259}, {0x80000010, 1392}, {0xC0000001, 31},
    {0xC0000002, 1}, {0xC0000003, 87}, {0xC0000004, 24}, {0xC0000005, 998}, {0xC0000008, 6}, {0xC000000D, 87}, {0xC000000E, 2}, {0xC000000F, 2}, {0xC0000010, 1}, {0xC0000011, 38},
    {0xC0000013, 21}, {0xC0000016, 234}, {0xC0000017, 8}, {0xC0000018, 487}, {0xC000001C, 1}, {0xC0000022, 5}, {0xC0000023, 122}, {0xC0000024, 6}, {0xC0000033, 123}, {0xC0000034, 2},
    {0xC0000035, 183}, {0xC0000037, 6}, {0xC0000039, 161}, {0xC000003A, 3}, {0xC000003B, 161}, {0xC0000040, 8}, {0xC0000041, 5}, {0xC0000043, 32}, {0xC0000044, 1816}, {0xC0000045, 87},
    {0xC0000046, 288}, {0xC0000047, 298}, {0xC0000054, 33}, {0xC0000055, 33}, {0xC0000056, 5}, {0xC000005E, 1311}, {0xC0000061, 1314}, {0xC0000064, 1317}, {0xC000006A, 86}, {0xC000006D, 1326},
    {0xC000006E, 1327}, {0xC0000073, 1332}, {0xC000007A, 127}, {0xC000007B, 193}, {0xC000007C, 1008}, {0xC000007F, 112}, {0xC0000098, 1006}, {0xC000009A, 1450}, {0xC00000A1, 1453}, {0xC00000A2, 19},
    {0xC00000A3, 21}, {0xC00000AB, 231}, {0xC00000AC, 231}, {0xC00000AD, 230}, {0xC00000AE, 231}, {0xC00000AF, 1}, {0xC00000B0, 233}, {0xC00000B1, 232}, {0xC00000B3, 536}, {0xC00000B5, 121},
    {0xC00000BA, 5}, {0xC00000BB, 50}, {0xC00000CC, 67}, {0xC00000D4, 17}, {0xC00000DA, 1312}, {0xC00000E5, 1359}, {0xC00000FB, 3}, {0xC0000101, 145}, {0xC0000102, 1392}, {0xC0000103, 267},
    {0xC000010A, 5}, {0xC0000120, 995}, {0xC0000121, 5}, {0xC0000123, 5}, {0xC0000135, 126}, {0xC0000138, 182}, {0xC0000139, 127}, {0xC000014B, 109}, {0xC0000185, 1117}, {0xC0000188, 1502},
    {0xC0000194, 1131}, {0xC00001A3, 1314}, {0xC0000201, 2}, {0xC0000202, 2}, {0xC0000225, 1168}, {0xC000022D, 1237}, {0xC0000236, 1225}, {0xC0000240, 1235},
  };
  for (u32 i = 0; i < countof(t); i++) if (t[i][0] == s) return t[i][1];
  return 317;
}
void API RtlMoveMemory(void *d, const void *s, u32 n) { memmove(d, s, n); }
void API RtlZeroMemory(void *d, u32 n) { memset(d, 0, n); }
void API RtlFillMemory(void *d, u32 n, u8 v) { memset(d, v, n); }

// ---- 힙, 잠금, 한 줄 목록: kernel32의 것과 같은 것이다 ----
enum { BAD_HANDLE = 0xC0000008, BAD_PARAM = 0xC000000D, TOO_SMALL = 0xC0000023, NOT_THERE = 0xC0000034, NO_POINT = 0xC0000139 };
void *API RtlCreateHeap(u32 f, void *base, u32 res, u32 com, void *lock, void *p) { return (void *)0x300000; }
void *API RtlDestroyHeap(void *h) { return NULL; }
int API RtlSetHeapInformation(void *h, u32 k, void *p, u32 n) { return 0; }
void *API RtlAllocateHeap(void *h, u32 f, u32 n) { return HeapAlloc(h, f, n); }
void *API RtlReAllocateHeap(void *h, u32 f, void *p, u32 n) { return p ? HeapReAlloc(h, f, p, n) : NULL; }
int API RtlFreeHeap(void *h, u32 f, void *p) { return p ? HeapFree(h, f, p) : 1; }
uptr API RtlSizeHeap(void *h, u32 f, void *p) { return HeapSize(h, f, p); }
u32 API RtlEnterCriticalSection(void *c) { EnterCriticalSection(c); return 0; }
u32 API RtlLeaveCriticalSection(void *c) { LeaveCriticalSection(c); return 0; }
int API RtlTryEnterCriticalSection(void *c) { return TryEnterCriticalSection(c); }
u32 API RtlInitializeCriticalSection(void *c) { InitializeCriticalSection(c); return 0; }
u32 API RtlDeleteCriticalSection(void *c) { DeleteCriticalSection(c); return 0; }
void API RtlInitializeSListHead(u64 *h) { memset(h, 0, 2 * sizeof(void *)); }
void *API RtlFirstEntrySList(uptr *h) { return (void *)PICK(h[0], h[1] & ~15); }
void *API RtlInterlockedPushEntrySList(void *h, void *e) { return InterlockedPushEntrySList(h, e); }
void *API RtlInterlockedPopEntrySList(void *h) { return InterlockedPopEntrySList(h); }
void *API RtlInterlockedFlushSList(void *h) { return InterlockedFlushSList(h); }

// ---- 글자 ----
static wch up(wch c) { return c >= 'a' && c <= 'z' || c >= 0xe0 && c <= 0xfe && c != 0xf7 ? c - 32 : c; }
wch API RtlUpcaseUnicodeChar(wch c) { return up(c); }
int API RtlEqualUnicodeString(const Str *a, const Str *b, u8 loose) { const wch *p = a->p, *q = b->p; if (a->len != b->len) return 0; for (u32 i = 0; i < a->len / 2; i++) if (p[i] != q[i] && !(loose && up(p[i]) == up(q[i]))) return 0; return 1; }
int API RtlCompareUnicodeString(const Str *a, const Str *b, u8 loose) { const wch *p = a->p, *q = b->p; for (u32 i = 0; i < a->len / 2 && i < b->len / 2; i++) { int d = loose ? up(p[i]) - up(q[i]) : p[i] - q[i]; if (d) return d; } return a->len - b->len; }
int API RtlPrefixUnicodeString(const Str *a, const Str *b, u8 loose) { Str c = *b; if (a->len > b->len) return 0; c.len = a->len; return RtlEqualUnicodeString(a, &c, loose); }
u32 API RtlMultiByteToUnicodeN(wch *d, u32 cap, u32 *got, const u8 *s, u32 n) { if (n > cap / 2) n = cap / 2; for (u32 i = 0; i < n; i++) d[i] = from_ansi(s[i]); if (got) *got = 2 * n; return 0; }
u32 API RtlMultiByteToUnicodeSize(u32 *o, const u8 *s, u32 n) { *o = 2 * n; return 0; }
u32 API RtlUnicodeToMultiByteN(u8 *d, u32 cap, u32 *got, const wch *s, u32 n) { n /= 2; if (n > cap) n = cap; for (u32 i = 0; i < n; i++) d[i] = to_ansi(s[i]); if (got) *got = n; return 0; }
u32 API RtlUnicodeToMultiByteSize(u32 *o, const wch *s, u32 n) { *o = n / 2; return 0; }
u32 API RtlAnsiStringToUnicodeString(Str *d, const Str *s, u8 make) { u32 n = 2 * s->len + 2; if (make) { d->p = HeapAlloc(NULL, 8, n); d->cap = n; } else if (d->cap < n) return 0x80000005; d->len = n - 2; for (u32 i = 0; i < s->len; i++) ((wch *)d->p)[i] = from_ansi(((u8 *)s->p)[i]); ((wch *)d->p)[s->len] = 0; return 0; }
u32 API RtlUnicodeStringToAnsiString(Str *d, const Str *s, u8 make) { u32 n = s->len / 2; if (make) { d->p = HeapAlloc(NULL, 8, n + 1); d->cap = n + 1; } else if (d->cap < n + 1) return 0x80000005; d->len = n; for (u32 i = 0; i < n; i++) ((u8 *)d->p)[i] = to_ansi(((wch *)s->p)[i]); ((u8 *)d->p)[n] = 0; return 0; }
void API RtlFreeAnsiString(Str *d) { RtlFreeUnicodeString(d); }
u32 API RtlQueryEnvironmentVariable_U(void *env, const Str *n, Str *v) { wch b[260]; u32 k = n->len / 2 < 259 ? n->len / 2 : 259; memcpy(b, n->p, 2 * k); b[k] = 0; k = GetEnvironmentVariableW(b, v->p, v->cap / 2); if (!k) return 0xC0000100; v->len = 2 * k; return k * 2 >= v->cap ? TOO_SMALL : 0; }
u32 API RtlGetFullPathName_U(const wch *s, u32 cap, wch *o, wch **f) { return 2 * GetFullPathNameW(s, cap / 2, o, f); }
int API RtlDoesFileExists_U(const wch *s) { return GetFileAttributesW(s) != ~0u; }
int API RtlDetermineDosPathNameType_U(const wch *s) { int a = *s == '\\' || *s == '/', b = a && (s[1] == '\\' || s[1] == '/'); return b ? (s[2] == '.' || s[2] == '?' ? 6 : 1) : a ? 4 : *s && s[1] == ':' ? (s[2] == '\\' || s[2] == '/' ? 2 : 3) : 5; }
int API RtlDosPathNameToNtPathName_U(const wch *s, Str *o, wch **f, void *r) { wch *p = HeapAlloc(NULL, 8, 1100); memcpy(p, L"\\??\\", 8); u32 n = GetFullPathNameW(s, 520, p + 4, f); if (!n) return 0; o->p = p; o->len = 2 * n + 8; o->cap = 1100; return 1; }

// ---- 시각과 우연 ----
void API RtlSecondsSince1970ToTime(u32 s, u64 *t) { *t = (s + 11644473600ull) * 10000000; }
void API RtlSecondsSince1980ToTime(u32 s, u64 *t) { *t = (s + 11960006400ull) * 10000000; }
int API RtlTimeToSecondsSince1970(const u64 *t, u32 *s) { u64 v = *t / 10000000 - 11644473600ull; if (v >> 32) return 0; *s = v; return 1; }
int API RtlTimeToSecondsSince1980(const u64 *t, u32 *s) { u64 v = *t / 10000000 - 11960006400ull; if (v >> 32) return 0; *s = v; return 1; }
u32 API RtlRandomEx(u32 *seed) { return *seed = ((u64)*seed * 0x7fffffed + 0x7fffffc3) % 0x7fffffff; }
u32 API RtlUniform(u32 *seed) { return RtlRandomEx(seed); }

// ---- 물건: 손잡이는 kernel32의 것과 같다 ----
static u32 fail(void) { switch (GetLastError()) { case 5: return 0xC0000022; case 6: return BAD_HANDLE; case 87: return BAD_PARAM; case 298: return 0xC0000047; case 8: return 0xC0000017; case 487: return 0xC0000018; case 2: return NOT_THERE; case 183: return 0xC0000035; case 299: return 0x8000000D; case 998: return 0xC0000005; case 122: return TOO_SMALL; } return 0xC0000001; }
static wch *obj_name(const void *a, wch *b); // nt_more.h
u32 API NtCreateEvent(uptr *h, u32 acc, void *a, u32 kind, u8 on) { wch b[300]; *h = CreateEventW(NULL, !kind, on, obj_name(a, b)); return *h ? GetLastError() == 183 ? 0x40000000 : 0 : fail(); }
u32 API NtSetEvent(u32 h, int *was) { return SetEvent(h) ? 0 : fail(); }
u32 API NtResetEvent(u32 h, int *was) { return ResetEvent(h) ? 0 : fail(); }
u32 API NtClearEvent(u32 h) { return ResetEvent(h) ? 0 : fail(); }
u32 API NtCreateSemaphore(uptr *h, u32 acc, void *a, int n, int most) { wch b[300]; *h = CreateSemaphoreW(NULL, n, most, obj_name(a, b)); return *h ? GetLastError() == 183 ? 0x40000000 : 0 : fail(); }
u32 API NtReleaseSemaphore(u32 h, int n, int *was) { return ReleaseSemaphore(h, n, was) ? 0 : fail(); }
static u32 span(const i64 *t) { return !t ? ~0u : *t >= 0 ? 0 : (u32)(-*t / 10000); } // 음수는 지금부터 100나노초 단위
u32 API NtWaitForSingleObject(u32 h, u8 alert, const i64 *t) { u32 r = WaitForSingleObjectEx(h, span(t), alert); return r == ~0u ? fail() : r; }
u32 API NtDelayExecution(u8 alert, const i64 *t) { Sleep(span(t)); return 0; }
u32 API NtQueryPerformanceCounter(u64 *c, u64 *f) { QueryPerformanceCounter(c); if (f) *f = 10000000; return 0; }
u32 API LdrGetProcedureAddress(u32 m, const Str *n, u32 ord, void **o) { *o = (void *)GetProcAddress(m, n ? n->p : (char *)ord); return *o ? 0 : NO_POINT; }
u32 K ZhAsked(u32 what, void *from, const wch *name);
u32 API NtSetInformationThread(u32 h, u32 k, void *p, u32 n) { if (k == 0x11) ZhAsked(4, __builtin_return_address(0), 0); return 0; }
void API RtlRaiseStatus(u32 s) { Rec r = {s, 1}; r.addr = __builtin_return_address(0); ZhRaise(&r); }

// ---- 보안 번호(SID) ----
int API RtlValidSid(const u8 *s) { return s && s[0] == 1 && s[1] <= 15; }
u32 API RtlLengthSid(const u8 *s) { return 8 + 4 * s[1]; }
u32 API RtlLengthRequiredSid(u32 n) { return 8 + 4 * n; }
int API RtlEqualSid(const u8 *a, const u8 *b) { return a[1] == b[1] && !memcmp(a, b, RtlLengthSid(a)); }
u32 API RtlInitializeSid(u8 *s, const u8 *who, u8 n) { s[0] = 1; s[1] = n; memcpy(s + 2, who, 6); return 0; }
u32 *API RtlSubAuthoritySid(u8 *s, u32 i) { return (u32 *)(s + 8) + i; }
u32 API RtlCopySid(u32 cap, void *d, const u8 *s) { u32 n = RtlLengthSid(s); if (cap < n) return TOO_SMALL; memcpy(d, s, n); return 0; }
u32 API RtlCreateSecurityDescriptor(u8 *d, u32 v) { memset(d, 0, SD_SIZE); d[0] = 1; return 0; }
u32 API RtlSetDaclSecurityDescriptor(u8 *d, u8 has, void *acl, u8 def) { *(u16 *)(d + 2) |= has ? 4 : 0; *(void **)(d + SD(3)) = acl; return 0; }
u32 API RtlCreateAcl(u8 *a, u32 n, u32 v) { memset(a, 0, 8); a[0] = v; *(u16 *)(a + 2) = n; return 0; }
u32 API RtlAddAccessAllowedAce(u8 *a, u32 v, u32 mask, const u8 *sid) { u32 at = 8, n = 8 + RtlLengthSid(sid); for (u32 i = 0; i < *(u16 *)(a + 4); i++) at += *(u16 *)(a + at + 2); if (at + n > *(u16 *)(a + 2)) return 0xC0000099; *(u32 *)(a + at) = n << 16; *(u32 *)(a + at + 4) = mask; memcpy(a + at + 8, sid, n - 8); ++*(u16 *)(a + 4); return 0; }

#include "nt_more.h"
#include "nt_mem.h"
#include "nt_obj.h"
#include "nt_reg.h"
#include "nt_file.h"
#include "rtl_str.h"
#include "rtl_misc.h"
#include "rtl_zip.h"

int API DllMain(void *h, u32 why, void *r) { if (why == 1) peb_ready(); return 1; }
