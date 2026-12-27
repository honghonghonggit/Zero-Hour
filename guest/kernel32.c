// kernel32 가운데 프로그램을 되부르거나 메모리 안에서만 끝나는 일. 파일과 스레드처럼 바깥 상태가 있는 것은 본체(core/src/win)에 있다.
// 이 DLL에 없는 이름은 본체의 표에서 찾는다.
#include "win.h"

void *K HeapAlloc(void *, u32, u32);
void *K HeapReAlloc(void *, u32, void *, u32);
int K HeapFree(void *, u32, void *);
uptr K HeapSize(void *, u32, void *);
u32 K ZhLoad(const void *, int, u32, u32 *);
int K ZhFind(u32, u32 *);
int K ZhDrop(u32);
u32 K GetLastError(void);
void K SetLastError(u32);
void *K GetModuleHandleW(const wch *);
u32 K GetTickCount(void);
void K GetSystemTimeAsFileTime(u64 *);
void K GetLocalTime(void *);
int K FileTimeToSystemTime(const u64 *, void *);
void K ZhRaise(Rec *);
void K ZhCrash(Rec *);
void *K ZhFilter(void *);
void *K RtlAddVectoredExceptionHandler(u32, void *);
u32 K RtlRemoveVectoredExceptionHandler(void *);
u32 K ZhSleepEx(u32);
u32 K ZhWaitEx(u32, const uptr *, int, u32);
int K ZhTakeApc(uptr *);
int K ZhQueueApc(uptr, void *, uptr, uptr, uptr);
u32 K WaitForSingleObject(void *, u32);
void *K CreateThread(void *, u32, void *, void *, u32, u32 *);
void *K CreateEventW(void *, int, int, const wch *);
int K SetEvent(void *);
int K CloseHandle(void *);
void K Sleep(u32);
void K ExitThread(u32);
int K FreeLibrary(void *);
int K InitOnceBeginInitialize(void *, u32, int *, void **);
int K InitOnceComplete(void *, u32, void *);
u32 K GetFileAttributesW(const wch *);
void *K CreateFileW(const wch *, u32, u32, void *, u32, u32, void *);
u32 K GetEnvironmentVariableW(const wch *, wch *, u32);
u32 K GetCurrentThreadId(void);
int K GetVersionExW(void *);
u32 K GetTempPathW(u32, wch *);
u32 K GetModuleFileNameW(void *, wch *, u32);
u32 K GetCurrentDirectoryW(u32, wch *);

static u32 lenw(const wch *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 lena(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static void *alloc(u32 n) { return HeapAlloc(NULL, 8, n); }
static void release(void *p) { if (p) HeapFree(NULL, 0, p); }
static wch *widen(const char *s, int n) {
  if (!s) return NULL;
  if (n < 0) n = lena(s) + 1;
  wch *w = HeapAlloc(NULL, 0, 2 * n + 2);
  for (int i = 0; i < n; i++) w[i] = from_ansi(s[i]);
  w[n] = 0;
  return w;
}
static void narrow(char *d, const wch *s, u32 n) { for (u32 i = 0; i < n; i++) d[i] = to_ansi(s[i]); }

// ---- DLL 불러오기. 본체가 메모리에 올려 주면 시작 함수는 여기서 부른다 ----

static void *load(const void *name, int wide, u32 flags) {
  u32 list[2 * 64 + 1];
  if (!name) { SetLastError(87); return NULL; }
  u32 base = ZhLoad(name, wide, flags, list);
  for (u32 i = 0; i < list[0]; i++) {
    int ok = ((int (STD *)(u32, u32, void *))list[2 * i + 1])(list[2 * i + 2], 1, NULL);
    // 맨 끝은 부른 DLL 자신이다. "준비하지 못했다"고 하면 올리지 못한 것으로 친다. TLS 준비 함수는 답이 없으니 자기 시작 함수일 때만 본다
    if (!ok && i == list[0] - 1 && list[2 * i + 2] == base) { ZhDrop(base); return NULL; }
  }
  if (base) SetLastError(0);
  return (void *)base;
}
void *API LoadLibraryA(const char *n) { return load(n, 0, 0); }
void *API LoadLibraryW(const wch *n) { return load(n, 1, 0); }
void *API LoadLibraryExA(const char *n, void *h, u32 f) { return load(n, 0, f); }
void *API LoadLibraryExW(const wch *n, void *h, u32 f) { return load(n, 1, f); }
/** 끝내기 전에 DLL들에게 알린다. 제 버퍼에 남은 출력을 이때 내보내는 DLL이 있다 */
void K ZhExit(u32) __attribute__((noreturn));
u32 K ZhLeave(u32 *);
void API ExitProcess(u32 code) { u32 f, base; while ((f = ZhLeave(&base))) ((int (STD *)(u32, u32, void *))f)(base, 0, (void *)1); ZhExit(code); }
void API FreeLibraryAndExitThread(void *m, u32 c) { ExitThread(c); }

// ---- 예외 ----

void API RaiseException(u32 code, u32 flags, u32 n, const uptr *args) {
  Rec r = {code, flags & 1, NULL, RaiseException, n > 15 ? 15 : n};
  if (args) for (u32 i = 0; i < r.n; i++) r.info[i] = args[i]; else r.n = 0;
  ZhRaise(&r);
}
void *API SetUnhandledExceptionFilter(void *f) { return ZhFilter(f); }
void *API AddVectoredExceptionHandler(u32 first, void *f) { return RtlAddVectoredExceptionHandler(first, f); }
u32 API RemoveVectoredExceptionHandler(void *h) { return RtlRemoveVectoredExceptionHandler(h); }
void *API AddVectoredContinueHandler(u32 first, void *f) { return (void *)1; }
u32 API RemoveVectoredContinueHandler(void *h) { return 1; }
int API UnhandledExceptionFilter(Ptrs *p) { ZhCrash(p->rec); return 1; }

// ---- 맡긴 일(APC)과 타이머 큐 ----

static void run_apc(void) { uptr a[4]; while (ZhTakeApc(a)) ((void (STD *)(uptr, uptr, uptr))a[0])(a[1], a[2], a[3]); }
u32 API SleepEx(u32 t, int alert) { if (!alert) { Sleep(t); return 0; } u32 r = ZhSleepEx(t); if (r == 0xC0) run_apc(); return r; }
u32 API WaitForMultipleObjectsEx(u32 n, const uptr *h, int all, u32 t, int alert) {
  extern u32 K WaitForMultipleObjects(u32, const uptr *, int, u32);
  if (!alert) return WaitForMultipleObjects(n, h, all, t);
  u32 r = ZhWaitEx(n, h, all, t);
  if (r == 0xC0) run_apc();
  return r;
}
u32 API WaitForSingleObjectEx(uptr h, u32 t, int alert) { return WaitForMultipleObjectsEx(1, &h, 0, t, alert); }
u32 API SignalObjectAndWait(void *s, uptr h, u32 t, int alert) { SetEvent(s); return WaitForSingleObjectEx(h, t, alert); }
static void STD user_apc(uptr f, uptr v, uptr z) { ((void (STD *)(uptr))f)(v); }
u32 API QueueUserAPC(void *f, uptr h, uptr v) { return ZhQueueApc(h, user_apc, (uptr)f, v, 0); }
static void STD call_apc(uptr f, uptr a, uptr b) { ((void (*)(uptr, uptr))f)(a, b); }

typedef struct Timer { struct Timer *next; void (STD *f)(void *, int); void *arg; u32 due, every; int dead; } Timer;
typedef struct { Timer *list; void *wake, *thread; } Queue;
static Queue main_queue;
static u32 STD timer_loop(Queue *q) {
  for (;;) {
    u32 now = GetTickCount(), best = ~0u;
    for (Timer *t = q->list, *n; t; t = n) {
      n = t->next;
      if (t->dead) continue;
      if ((int)(t->due - now) <= 0) { t->due = now + t->every; if (!t->every) t->dead = 1; t->f(t->arg, 1); now = GetTickCount(); if (t->dead) continue; }
      if (t->due - now < best) best = t->due - now;
    }
    WaitForSingleObject(q->wake, best);
  }
}
void *API CreateTimerQueue(void) { return alloc(sizeof(Queue)); }
int API CreateTimerQueueTimer(Timer **out, Queue *q, void *f, void *arg, u32 due, u32 every, u32 flags) {
  if (!q) q = &main_queue;
  Timer *t = alloc(sizeof *t);
  t->f = f; t->arg = arg; t->due = GetTickCount() + due; t->every = every;
  t->next = q->list; q->list = t;
  if (!q->thread) { q->wake = CreateEventW(NULL, 0, 0, NULL); q->thread = CreateThread(NULL, 0, timer_loop, q, 0, NULL); }
  else SetEvent(q->wake);
  *out = t;
  return 1;
}
int API ChangeTimerQueueTimer(Queue *q, Timer *t, u32 due, u32 every) { t->due = GetTickCount() + due; t->every = every; t->dead = 0; SetEvent((q ? q : &main_queue)->wake); return 1; }
int API DeleteTimerQueueTimer(Queue *q, Timer *t, void *ev) { t->dead = 1; if ((int)ev > 0) SetEvent(ev); return 1; }
int API DeleteTimerQueueEx(Queue *q, void *ev) { for (Timer *t = q->list; t; t = t->next) t->dead = 1; return 1; }
int API DeleteTimerQueue(Queue *q) { return DeleteTimerQueueEx(q, NULL); }

typedef struct { u32 (STD *f)(void *); void *arg; } Work;
static u32 STD work(Work *w) { Work v = *w; release(w); return v.f(v.arg); }
int API QueueUserWorkItem(void *f, void *arg, u32 flags) {
  Work *w = alloc(sizeof *w); w->f = f; w->arg = arg;
  void *h = CreateThread(NULL, 0, work, w, 0, NULL);
  if (h) CloseHandle(h);
  return h != NULL;
}
typedef struct { void *h, *thread; void (STD *f)(void *, int); void *arg; u32 t, flags; int dead; } Reg;
static u32 STD reg_wait(Reg *r) {
  do { u32 v = WaitForSingleObject(r->h, r->t); if (r->dead) break; r->f(r->arg, v == 0x102); } while (!(r->flags & 8));
  return 0;
}
int API RegisterWaitForSingleObject(void **out, void *h, void *f, void *arg, u32 t, u32 flags) {
  Reg *r = alloc(sizeof *r); r->h = h; r->f = f; r->arg = arg; r->t = t; r->flags = flags;
  r->thread = CreateThread(NULL, 0, reg_wait, r, 0, NULL);
  *out = r;
  return 1;
}
int API UnregisterWaitEx(Reg *r, void *ev) { if (r) r->dead = 1; return 1; }
int API UnregisterWait(Reg *r) { return UnregisterWaitEx(r, NULL); }
int API InitOnceExecuteOnce(void *once, int (STD *f)(void *, void *, void **), void *arg, void **ctx) {
  int pending; void *c = NULL;
  if (!InitOnceBeginInitialize(once, 0, &pending, &c)) return 0;
  if (pending) { int ok = f(once, arg, &c); InitOnceComplete(once, ok ? 0 : 4, c); if (!ok) return 0; }
  if (ctx) *ctx = c;
  return 1;
}

// ---- 한 줄 목록(SList). 한 명령처럼 다뤄야 하지만, 함수가 짧고 차례가 바뀌는 곳을 cmpxchg8b로 막는다 ----

typedef struct Entry { struct Entry *next; } Entry;
#ifdef _WIN64 // 머리가 16바이트다: 개수와 번호 한 칸, 첫 자리 한 칸. 한꺼번에 바꾸려고 cmpxchg16b를 쓴다
typedef union __attribute__((aligned(16))) { u64 q[2]; struct { u16 depth, seq; u32 more; Entry *first; }; } SList;
static int swap(SList *h, const SList *a, const SList *b) {
  u64 lo = a->q[0], hi = a->q[1]; u8 ok;
  __asm__ volatile("lock cmpxchg16b %0\n sete %1" : "+m"(*h), "=q"(ok), "+a"(lo), "+d"(hi) : "b"(b->q[0]), "c"(b->q[1]) : "cc");
  return ok;
}
static SList look(SList *h) { SList a; a.q[0] = h->q[0]; a.q[1] = h->q[1]; return a; }
#else
typedef union { u64 v; struct { Entry *first; u16 depth, seq; }; } SList;
static int swap(SList *h, const SList *a, const SList *b) { return __sync_bool_compare_and_swap(&h->v, a->v, b->v); }
static SList look(SList *h) { SList a; a.v = h->v; return a; }
#endif
void API InitializeSListHead(SList *h) { memset(h, 0, sizeof *h); }
Entry *API InterlockedPushEntrySList(SList *h, Entry *e) {
  SList a, b = {0};
  do { a = look(h); e->next = a.first; b.first = e; b.depth = a.depth + 1; b.seq = a.seq + 1; } while (!swap(h, &a, &b));
  return a.first;
}
Entry *API InterlockedPopEntrySList(SList *h) {
  SList a, b = {0};
  do { a = look(h); if (!a.first) return NULL; b.first = a.first->next; b.depth = a.depth - 1; b.seq = a.seq + 1; } while (!swap(h, &a, &b));
  return a.first;
}
Entry *API InterlockedFlushSList(SList *h) {
  SList a, b = {0};
  do { a = look(h); } while (!swap(h, &a, &b));
  return a.first;
}
u16 API QueryDepthSList(SList *h) { return h->depth; }
i64 API InterlockedCompareExchange64(i64 *p, i64 n, i64 c) { return __sync_val_compare_and_swap(p, c, n); }

// ---- 리소스. 실행 파일 안에 든 그림, 글자, 대화 상자 ----

typedef struct { u32 a, t; u16 v, w, named, ids; struct { u32 name, off; } e[]; } Dir;
static Dir *res_root(u32 base) {
  if (base >> 24 == 0x7b || *(u16 *)base != 0x5A4D) return NULL; // 0x7b……은 본체가 대신하는 DLL이라 파일이 없다
  u32 pe = base + *(u32 *)(base + 60), rva = *(u32 *)(pe + 24 + PICK(96, 112) + 16);
  return rva && *(u32 *)(pe + 24 + PICK(92, 108)) > 2 ? (Dir *)(base + rva) : NULL;
}
static int same_name(const wch *a, const wch *s) {
  u32 n = *s++;
  for (u32 i = 0; i < n; i++) {
    wch x = a[i], y = s[i];
    if (x >= 'a' && x <= 'z') x -= 32;
    if (y >= 'a' && y <= 'z') y -= 32;
    if (x != y) return 0;
  }
  return !a[n];
}
static u32 res_find(Dir *root, Dir *d, const wch *name) {
  if ((u32)name > 0xffff && *name == '#') { u32 v = 0; while (*++name) v = v * 10 + *name - '0'; name = (void *)v; }
  for (u32 i = 0; i < d->named + d->ids; i++) {
    u32 n = d->e[i].name;
    if ((u32)name > 0xffff ? n >> 31 && same_name(name, (wch *)((u32)root + (n & 0x7fffffff))) : n == (u32)name) return d->e[i].off;
  }
  return 0;
}
void *API FindResourceExW(void *m, const wch *type, const wch *name, u16 lang) {
  if (!m) m = GetModuleHandleW(NULL);
  Dir *r = res_root((u32)m & ~3);
  u32 o = r ? res_find(r, r, type) : 0;
  if (o) o = res_find(r, (Dir *)((u32)r + (o & 0x7fffffff)), name);
  if (!o) { SetLastError(1814); return NULL; }
  Dir *l = (Dir *)((u32)r + (o & 0x7fffffff));
  // 영어를 먼저 찾고, 없으면 첫 번째 말
  u32 pick = l->e[0].off;
  for (u32 i = 0; i < l->named + l->ids; i++) if (l->e[i].name == (lang ? lang : 0x409)) pick = l->e[i].off;
  return (void *)((u32)r + pick);
}
void *API FindResourceW(void *m, const wch *name, const wch *type) { return FindResourceExW(m, type, name, 0); }
static const wch *wname(const char *s) { return (u32)s > 0xffff ? widen(s, -1) : (const wch *)s; }
void *API FindResourceExA(void *m, const char *type, const char *name, u16 lang) {
  const wch *t = wname(type), *n = wname(name);
  void *r = FindResourceExW(m, t, n, lang);
  if ((u32)t > 0xffff) release((void *)t);
  if ((u32)n > 0xffff) release((void *)n);
  return r;
}
void *API FindResourceA(void *m, const char *name, const char *type) { return FindResourceExA(m, type, name, 0); }
u32 API SizeofResource(void *m, u32 *r) { return r ? r[1] : 0; }
void *API LoadResource(void *m, u32 *r) { if (!m) m = GetModuleHandleW(NULL); return r ? (void *)(((u32)m & ~3) + r[0]) : NULL; }
void *API LockResource(void *p) { return p; }
int API FreeResource(void *p) { return 0; }
int API EnumResourceNamesW(void *m, const wch *type, int (STD *f)(void *, const wch *, wch *, uptr), uptr arg) {
  if (!m) m = GetModuleHandleW(NULL);
  Dir *r = res_root((u32)m & ~3);
  u32 o = r ? res_find(r, r, type) : 0;
  if (!o) { SetLastError(1813); return 0; }
  Dir *d = (Dir *)((u32)r + (o & 0x7fffffff));
  for (u32 i = 0; i < d->named + d->ids; i++) {
    u32 n = d->e[i].name;
    wch buf[128], *p = (void *)n;
    if (n >> 31) { wch *s = (wch *)((u32)r + (n & 0x7fffffff)); u32 k = *s < 127 ? *s : 127; memcpy(buf, s + 1, 2 * k); buf[k] = 0; p = buf; }
    if (!f(m, type, p, arg)) return 0;
  }
  return 1;
}
// 글자 묶음에서 id번째 글자의 자리. user32의 LoadString과 FormatMessage가 함께 쓴다.
const wch *API ZhString(void *m, u32 id, u32 *n) {
  u32 *r = FindResourceW(m, (wch *)((id >> 4) + 1), (wch *)6);
  *n = 0;
  if (!r) return NULL;
  wch *p = LoadResource(m, r);
  for (u32 i = id & 15; i; i--) p += *p + 1;
  *n = *p;
  return p + 1;
}

// ---- 오류 설명과 서식 ----

#include "krn_err.h"
typedef struct { wch *b; u32 n, cap; } Buf;
static void add(Buf *b, wch c) {
  if (b->n + 1 >= b->cap) { b->cap = b->cap * 2 + 64; b->b = b->b ? HeapReAlloc(NULL, 0, b->b, 2 * b->cap) : HeapAlloc(NULL, 0, 2 * b->cap); }
  b->b[b->n++] = c;
}
int API ZhPrintf(wch *out, u32 cap, const void *fmt, int wide, va_list ap);
static wch *format(const wch *src, u32 flags, uptr *args, int wide, u32 *len) {
  Buf b = {0};
  for (u32 i = 0; src[i]; i++) {
    wch c = src[i];
    if (c == '\r') continue;
    if (c == '\n') { add(&b, '\r'); add(&b, '\n'); continue; }
    if (c != '%' || flags & 0x200 && src[i + 1] >= '1' && src[i + 1] <= '9') { add(&b, c); continue; }
    c = src[++i];
    if (c >= '1' && c <= '9') {
      u32 k = c - '0';
      if (src[i + 1] >= '0' && src[i + 1] <= '9') k = k * 10 + src[++i] - '0';
      wch f[32]; u32 n = 1;
      f[0] = '%';
      if (src[i + 1] == '!') { i += 2; while (src[i] && src[i] != '!' && n < 30) f[n++] = src[i++]; } else f[n++] = 's';
      f[n] = 0;
      wch t[1024];
      uptr *a = args ? (flags & 0x2000 ? args : *(uptr **)args) + k - 1 : NULL;
      // %s의 폭은 부른 함수(A 또는 W)를 따른다
      if (!wide && f[n - 1] == 's') f[n - 1] = 'S';
      int m = a ? ZhPrintf(t, 1024, f, 1, (va_list)a) : 0;
      for (int j = 0; j < m; j++) add(&b, t[j]);
    } else if (c == '0') break;
    else if (c == 'n') { add(&b, '\r'); add(&b, '\n'); }
    else if (c == 'r') add(&b, '\r');
    else if (c == 't') add(&b, '\t');
    else if (!c) break;
    else add(&b, c);
  }
  add(&b, 0);
  *len = b.n - 1;
  return b.b;
}
static u32 message(u32 flags, const void *src, u32 id, void *out, u32 cap, uptr *args, int wide) {
  const wch *s = NULL;
  wch *own = NULL;
  if (flags & 0x100) *(void **)out = NULL; // 실패해도 받을 자리는 비워 둔다. 결과만 보고 판단하는 프로그램(파이썬)이 있다
  if (flags & 0x400) s = wide ? src : (own = widen(src, -1));
  else {
    if (flags & 0x800) {
      void *m = src ? (void *)src : GetModuleHandleW(NULL);
      u32 *r = FindResourceW(m, (wch *)1, (wch *)11);
      if (r) {
        u32 *t = LoadResource(m, r);
        for (u32 i = 0; i < *t; i++) {
          u32 *e = t + 1 + 3 * i;
          if (id < e[0] || id > e[1]) continue;
          u16 *p = (u16 *)((u32)t + e[2]);
          for (u32 k = id - e[0]; k; k--) p = (u16 *)((u32)p + *p);
          s = p[1] ? (wch *)(p + 2) : (own = widen((char *)(p + 2), -1));
        }
      }
    }
    if (!s && flags & 0x1000)
      for (u32 i = 0; i < countof(ERR); i++)
        if (ERR[i].n == id || id >> 16 == 0x8007 && ERR[i].n == (id & 0xffff)) { own = widen(ERR[i].s, lena(ERR[i].s) + 2); u32 n = lena(ERR[i].s); own[n] = '\r'; own[n + 1] = '\n'; own[n + 2] = 0; s = own; }
    if (!s) { SetLastError(317); return 0; }
  }
  u32 n;
  wch *t = format(s, flags, args, wide, &n);
  release(own);
  if (flags & 255) while (n && (t[n - 1] == '\r' || t[n - 1] == '\n')) t[--n] = 0;
  if (flags & 0x100) {
    void *p = alloc((n + 1 > cap ? n + 1 : cap) * (wide ? 2 : 1));
    *(void **)out = p;
    out = p;
  } else if (n + 1 > cap) { release(t); SetLastError(122); return 0; }
  if (wide) memcpy(out, t, 2 * n + 2); else narrow(out, t, n + 1);
  release(t);
  return n;
}
u32 API FormatMessageW(u32 f, const void *src, u32 id, u32 lang, wch *out, u32 cap, uptr *args) { return message(f, src, id, out, cap, args, 1); }
u32 API FormatMessageA(u32 f, const void *src, u32 id, u32 lang, char *out, u32 cap, uptr *args) { return message(f, src, id, out, cap, args, 0); }

// ---- 글자 종류와 대소문자 ----

static wch up(wch c) {
  if (c < 128) return c >= 'a' && c <= 'z' ? c - 32 : c;
  if (c >= 0xe0 && c <= 0xfe && c != 0xf7) return c - 32;
  if (c == 0xff) return 0x178;
  if (c >= 0x100 && c < 0x138 || c >= 0x14a && c < 0x178) return c & ~1;
  if (c >= 0x3b1 && c <= 0x3c9 && c != 0x3c2) return c - 32;
  if (c >= 0x430 && c <= 0x44f) return c - 32;
  if (c >= 0x450 && c <= 0x45f) return c - 80;
  return c;
}
static wch down(wch c) {
  if (c < 128) return c >= 'A' && c <= 'Z' ? c + 32 : c;
  if (c >= 0xc0 && c <= 0xde && c != 0xd7) return c + 32;
  if (c >= 0x100 && c < 0x138 || c >= 0x14a && c < 0x178) return c | 1;
  if (c >= 0x391 && c <= 0x3a9) return c + 32;
  if (c >= 0x410 && c <= 0x42f) return c + 32;
  if (c >= 0x400 && c <= 0x40f) return c + 80;
  return c;
}
// 대문자 1, 소문자 2, 숫자 4, 빈칸 8, 구두점 16, 제어 32, 공백 64, 십육진 128, 글자 256
static u16 ctype1(wch c) {
  u16 t = 0;
  if (c < 128) {
    if (c >= 'A' && c <= 'Z') t = 0x101; else if (c >= 'a' && c <= 'z') t = 0x102; else if (c >= '0' && c <= '9') t = 4;
    else if (c == ' ') t = 0x48; else if (c == '\t') t = 0x68; else if (c >= 10 && c <= 13) t = 0x28; else if (c < 32 || c == 127) t = 0x20; else t = 0x10;
    if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')) t |= 0x80;
    return t | 0x200;
  }
  if (c < 0xa0) return c == 0x85 ? 0x228 : 0x220;
  if (c == 0xa0) return 0x248;
  if (c < 0xc0) return c == 0xaa || c == 0xba || c == 0xb5 ? 0x302 : c == 0xb2 || c == 0xb3 || c == 0xb9 ? 0x214 : 0x210;
  if (c == 0xd7 || c == 0xf7) return 0x210;
  if (up(c) != c || c == 0xdf) return 0x302;
  if (down(c) != c) return 0x301;
  return c >= 0x2000 && c < 0x2070 || c >= 0x3000 && c < 0x3040 ? 0x210 : 0x300;
}
int API GetStringTypeW(u32 kind, const wch *s, int n, u16 *out) {
  if (n < 0) n = lenw(s) + 1;
  for (int i = 0; i < n; i++) {
    u16 t = ctype1(s[i]);
    out[i] = kind == 1 ? t : kind == 2 ? (t & 0x100 ? 1 : t & 4 ? 3 : t & 0x48 ? 10 : 11) : (t & 0x100 ? 0x8000 : t & 0x10 ? 8 : 0) | (s[i] >= 0xac00 && s[i] < 0xd7a4 ? 0x100 : 0);
  }
  return 1;
}
int API GetStringTypeExW(u32 loc, u32 kind, const wch *s, int n, u16 *out) { return GetStringTypeW(kind, s, n, out); }
int API GetStringTypeA(u32 loc, u32 kind, const char *s, int n, u16 *out) {
  if (n < 0) n = lena(s) + 1;
  wch *w = widen(s, n);
  GetStringTypeW(kind, w, n, out);
  release(w);
  return 1;
}
int API GetStringTypeExA(u32 loc, u32 kind, const char *s, int n, u16 *out) { return GetStringTypeA(loc, kind, s, n, out); }

// 사전 순서의 무게. 기호 < 숫자 < 글자이고, 대소문자는 글자가 모두 같을 때만 따진다.
static u32 weight(wch c) {
  u16 t = ctype1(c);
  if (c == '\'' || c == '-') return 0; // 있어도 없는 것처럼 센다
  static const char order[] = "\t\n\v\f\r _,;:!?.\"()[]{}@*/\\&#%`^+<=>|~$";
  if (t & 0x100) return 0x4000 + down(c) * 4;
  if (t & 4) return 0x3000 + c;
  for (u32 i = 0; order[i]; i++) if (order[i] == c) return 0x1000 + i;
  return c < 32 || c == 127 ? 0 : 0x2000 + c;
}
static const char plain[] = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
static wch strip(wch c) { return c >= 0xc0 && c < 0x100 && c != 0xd7 && c != 0xf7 ? plain[c - 0xc0] : c; }
static int compare(u32 flags, const wch *a, int n, const wch *b, int m) {
  if (n < 0) n = lenw(a);
  if (m < 0) m = lenw(b);
  int i = 0, j = 0, late = 0;
  for (;;) {
    while (i < n && !(flags & 0x20000000 ? 1 : weight(a[i])) ) { if (!late) late = 1; i++; }
    while (j < m && !(flags & 0x20000000 ? 1 : weight(b[j])) ) { if (late == 1) late = 0; else if (!late) late = -1; j++; }
    if (i >= n || j >= m) break;
    wch x = a[i++], y = b[j++];
    if (x == y) continue;
    u32 p = flags & 0x20000000 && !weight(x) ? 0x1080 + x : weight(strip(x)), q = flags & 0x20000000 && !weight(y) ? 0x1080 + y : weight(strip(y));
    if (p != q) return p < q ? 1 : 3;
    if (late) continue;
    int accent = strip(x) != x || strip(y) != y;
    if (accent && down(x) != down(y)) { if (!(flags & 2)) late = down(x) < down(y) ? -2 : 2; }
    else if (!(flags & 1)) late = down(x) == x ? -2 : 2; // 소문자가 앞
  }
  if (i < n) return 3;
  if (j < m) return 1;
  return late < 0 ? 1 : late > 0 ? 3 : 2;
}
int API CompareStringW(u32 loc, u32 f, const wch *a, int n, const wch *b, int m) { return compare(f, a, n, b, m); }
int API CompareStringEx(const wch *loc, u32 f, const wch *a, int n, const wch *b, int m, void *v, void *r, u32 l) { return compare(f, a, n, b, m); }
int API CompareStringA(u32 loc, u32 f, const char *a, int n, const char *b, int m) {
  wch *x = widen(a, n), *y = widen(b, m);
  int r = compare(f, x, n, y, m);
  release(x); release(y);
  return r;
}
int API CompareStringOrdinal(const wch *a, int n, const wch *b, int m, int icase) {
  if (n < 0) n = lenw(a);
  if (m < 0) m = lenw(b);
  for (int i = 0; i < n && i < m; i++) {
    wch x = icase ? up(a[i]) : a[i], y = icase ? up(b[i]) : b[i];
    if (x != y) return x < y ? 1 : 3;
  }
  return n < m ? 1 : n > m ? 3 : 2;
}
int API lstrcmpW(const wch *a, const wch *b) { return a == b ? 0 : !a ? -1 : !b ? 1 : compare(0, a, -1, b, -1) - 2; }
int API lstrcmpiW(const wch *a, const wch *b) { return a == b ? 0 : !a ? -1 : !b ? 1 : compare(1, a, -1, b, -1) - 2; }
int API lstrcmpA(const char *a, const char *b) { return CompareStringA(0, 0, a, -1, b, -1) - 2; }
int API lstrcmpiA(const char *a, const char *b) { return CompareStringA(0, 1, a, -1, b, -1) - 2; }
int API LCMapStringW(u32 loc, u32 f, const wch *s, int n, wch *d, int cap) {
  if (n < 0) n = lenw(s) + 1;
  if (f & 0x400) { // 정렬용 열쇠
    u8 *o = (u8 *)d; int k = 0;
    for (int i = 0; i < n && s[i]; i++) { u32 w = weight(s[i]); if (cap) { if (k + 2 > cap) return 0; o[k] = w >> 8; o[k + 1] = w; } k += 2; }
    if (cap) o[k] = 0;
    return k + 1;
  }
  if (!cap) return n;
  if (n > cap) { SetLastError(122); return 0; }
  for (int i = 0; i < n; i++) d[i] = f & 0x200 ? up(s[i]) : f & 0x100 ? down(s[i]) : s[i];
  return n;
}
int API LCMapStringEx(const wch *loc, u32 f, const wch *s, int n, wch *d, int cap, void *v, void *r, u32 l) { return LCMapStringW(0, f, s, n, d, cap); }
int API LCMapStringA(u32 loc, u32 f, const char *s, int n, char *d, int cap) {
  if (n < 0) n = lena(s) + 1;
  if (!cap) return n;
  if (n > cap) { SetLastError(122); return 0; }
  for (int i = 0; i < n; i++) { wch c = (u8)s[i]; c = f & 0x200 ? up(c) : f & 0x100 ? down(c) : c; d[i] = c < 256 ? c : s[i]; }
  return n;
}
int API FoldStringW(u32 f, const wch *s, int n, wch *d, int cap) { return LCMapStringW(0, 0, s, n, d, cap); }

// ---- 지역 설정: 미국 영어 ----

static const char *const MON[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
static const char *const DAY[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const struct { u16 id; const char *s; } LOC[] = {
  {1, "0409"}, {2, "English (United States)"}, {3, "ENU"}, {4, "English"}, {5, "1"}, {6, "United States"}, {7, "USA"}, {8, "United States"}, {9, "0409"}, {0xb, "437"}, {0xc, ","}, {0xd, "1"}, {0xe, "."}, {0xf, ","}, {0x10, "3;0"}, {0x11, "2"}, {0x12, "1"}, {0x13, "0123456789"}, {0x14, "$"}, {0x15, "USD"}, {0x16, "."}, {0x17, ","}, {0x18, "3;0"}, {0x19, "2"}, {0x1a, "2"}, {0x1b, "0"}, {0x1c, "0"}, {0x1d, "/"}, {0x1e, ":"}, {0x1f, "M/d/yyyy"}, {0x20, "dddd, MMMM d, yyyy"}, {0x21, "0"}, {0x22, "1"}, {0x23, "0"}, {0x24, "1"}, {0x25, "0"}, {0x26, "0"}, {0x27, "0"}, {0x28, "AM"}, {0x29, "PM"}, {0x50, ""}, {0x51, "-"}, {0x58, ""}, {0x59, "en"}, {0x5a, "US"}, {0x5c, "en-US"}, {0x1001, "English"}, {0x1002, "United States"}, {0x1003, "h:mm:ss tt"}, {0x1004, "1252"}, {0x1009, "1"}, {0x100a, "0"}, {0x100b, "0"}, {0x100c, "6"}, {0x100d, "0"}, {0x1010, "1"}, {0x1011, "10000"}, {0x79, "h:mm tt"}};
static int locale(u32 t, wch *out) {
  u32 id = t & 0xffff;
  const char *s = NULL;
  int cut = 99;
  if (id >= 0x2a && id <= 0x30) s = DAY[(id - 0x29) % 7];
  else if (id >= 0x31 && id <= 0x37) s = DAY[(id - 0x30) % 7], cut = 3;
  else if (id >= 0x38 && id <= 0x43) s = MON[id - 0x38];
  else if (id >= 0x44 && id <= 0x4f) s = MON[id - 0x44], cut = 3;
  else for (u32 i = 0; i < countof(LOC); i++) if (LOC[i].id == id) s = LOC[i].s;
  if (!s) return -1;
  int n = 0;
  while (s[n] && n < cut) out[n] = s[n], n++;
  out[n] = 0;
  return n + 1;
}
int API GetLocaleInfoW(u32 loc, u32 t, wch *out, int cap) {
  wch b[64];
  int n = locale(t, b);
  if (n < 0) { SetLastError(1004); return 0; }
  if (t & 0x20000000) { // 숫자로 달라
    u32 v = 0;
    for (int i = 0; b[i]; i++) v = v * ((t & 0xffff) == 1 || (t & 0xffff) == 9 ? 16 : 10) + b[i] - '0';
    if (cap >= 2) *(u32 *)out = v;
    return 2;
  }
  if (!cap) return n;
  if (n > cap) { SetLastError(122); return 0; }
  memcpy(out, b, 2 * n);
  return n;
}
int API GetLocaleInfoEx(const wch *loc, u32 t, wch *out, int cap) { return GetLocaleInfoW(0, t, out, cap); }
int API GetLocaleInfoA(u32 loc, u32 t, char *out, int cap) {
  wch b[64];
  if (t & 0x20000000) return GetLocaleInfoW(loc, t, (wch *)out, cap / 2) * 2;
  int n = GetLocaleInfoW(loc, t, b, 64);
  if (!cap) return n;
  if (n > cap) { SetLastError(122); return 0; }
  narrow(out, b, n);
  return n;
}
int API SetLocaleInfoW(u32 loc, u32 t, const wch *s) { return 1; }
u32 API GetThreadLocale(void) { return 0x409; }
int API SetThreadLocale(u32 l) { return 1; }
u32 API GetUserDefaultLCID(void) { return 0x409; }
u32 API GetSystemDefaultLCID(void) { return 0x409; }
u16 API GetUserDefaultLangID(void) { return 0x409; }
u16 API GetSystemDefaultLangID(void) { return 0x409; }
u16 API GetUserDefaultUILanguage(void) { return 0x409; }
u16 API GetSystemDefaultUILanguage(void) { return 0x409; }
int API GetUserDefaultLocaleName(wch *b, int n) { static const wch s[] = {'e', 'n', '-', 'U', 'S', 0}; if (n < 6) return 0; memcpy(b, s, 12); return 6; }
int API IsValidLocale(u32 l, u32 f) { return l == 0x409 || l == 0x400 || l == 0x800 || l == 0x7f || !l; }
int API IsValidLocaleName(const wch *n) { return 1; }
u32 API LocaleNameToLCID(const wch *n, u32 f) { return 0x409; }
int API LCIDToLocaleName(u32 l, wch *b, int n, u32 f) { return n ? GetUserDefaultLocaleName(b, n) : 6; }
u32 API ConvertDefaultLocale(u32 l) { return l; }
int API EnumSystemLocalesW(int (STD *f)(wch *), u32 fl) { wch s[] = {'0', '0', '0', '0', '0', '4', '0', '9', 0}; f(s); return 1; }
int API EnumSystemLocalesA(int (STD *f)(char *), u32 fl) { char s[] = "00000409"; f(s); return 1; }
int API GetNumberFormatW(u32 loc, u32 fl, const wch *v, const u32 *fmt, wch *out, int cap) {
  wch b[128]; int n = 0, dot = 0, len = lenw(v);
  u32 digits = fmt ? fmt[0] : 2, group = fmt ? fmt[2] : 3;
  while (dot < len && v[dot] != '.') dot++;
  int neg = *v == '-';
  for (int i = 0; i < dot; i++) { b[n++] = v[i]; int left = dot - i - 1; if (group && left && left % group == 0 && i >= neg) b[n++] = ','; }
  if (digits) { b[n++] = '.'; for (u32 i = 0; i < digits; i++) b[n++] = dot + 1 + i < len ? v[dot + 1 + i] : '0'; }
  b[n++] = 0;
  if (!cap) return n;
  if (n > cap) { SetLastError(122); return 0; }
  memcpy(out, b, 2 * n);
  return n;
}

// ---- 날짜 ----

typedef struct { u16 y, m, wd, d, h, mi, s, ms; } Sys;
static u32 days(u32 y, u32 m, u32 d) { // 1601-01-01부터 센 날
  if (m < 3) y--, m += 12;
  return 365 * y + y / 4 - y / 100 + y / 400 + (153 * m - 457) / 5 + d - 584694 - 1 + 306 + 81 - 80;
}
int API SystemTimeToFileTime(const Sys *s, u64 *f) {
  static const u8 len[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (s->m < 1 || s->m > 12 || s->d < 1 || s->d > len[s->m - 1] || s->h > 23 || s->mi > 59 || s->s > 59 || s->y < 1601) { SetLastError(87); return 0; }
  u64 base = days(s->y, s->m, s->d) - days(1601, 1, 1);
  *f = (((base * 24 + s->h) * 60 + s->mi) * 60 + s->s) * 10000000ull + s->ms * 10000u;
  return 1;
}
#define KST (9 * 36000000000ull)
int API LocalFileTimeToFileTime(const u64 *a, u64 *b) { *b = *a - KST; return 1; }
int API SystemTimeToTzSpecificLocalTime(void *tz, const Sys *a, Sys *b) { u64 t; if (!SystemTimeToFileTime(a, &t)) return 0; t += KST; return FileTimeToSystemTime(&t, b); }
int API TzSpecificLocalTimeToSystemTime(void *tz, const Sys *a, Sys *b) { u64 t; if (!SystemTimeToFileTime(a, &t)) return 0; t -= KST; return FileTimeToSystemTime(&t, b); }
int API CompareFileTime(const u64 *a, const u64 *b) { return *a < *b ? -1 : *a > *b; }
int API FileTimeToDosDateTime(const u64 *f, u16 *d, u16 *t) {
  Sys s; FileTimeToSystemTime(f, &s);
  if (s.y < 1980) return 0;
  *d = (s.y - 1980) << 9 | s.m << 5 | s.d; *t = s.h << 11 | s.mi << 5 | s.s / 2;
  return 1;
}
int API DosDateTimeToFileTime(u32 d, u32 t, u64 *f) { Sys s = {(d >> 9 & 127) + 1980, d >> 5 & 15, 0, d & 31, t >> 11 & 31, t >> 5 & 63, (t & 31) * 2}; return SystemTimeToFileTime(&s, f); }
u32 API GetTimeZoneInformation(u32 *p) {
  memset(p, 0, 172);
  p[0] = -540;
  const char *n = "Korea Standard Time";
  for (u32 i = 0; n[i]; i++) ((wch *)(p + 1))[i] = ((wch *)((u32)p + 88))[i] = n[i];
  return 0;
}
static void num(Buf *b, u32 v, u32 w) { wch t[12]; u32 n = 0; do t[n++] = '0' + v % 10; while (v /= 10); while (n < w) t[n++] = '0'; while (n) add(b, t[--n]); }
static void str(Buf *b, const char *s, u32 n) { for (u32 i = 0; s[i] && i < n; i++) add(b, s[i]); }
static int stamp(const Sys *t, const wch *f, wch *out, int cap, u32 flags, int date) {
  Sys now;
  if (!t) { GetLocalTime(&now); t = &now; }
  else if (date) { u64 v; if (!SystemTimeToFileTime(t, &v)) return 0; FileTimeToSystemTime(&v, &now); t = &now; }
  wch own[64];
  if (!f) { locale(date ? (flags & 2 ? 0x20 : 0x1f) : flags & 2 ? 0x79 : 0x1003, own); f = own; }
  Buf b = {0};
  for (u32 i = 0; f[i];) {
    wch c = f[i];
    u32 n = 1;
    if (c == '\'') { for (i++; f[i]; i++) { if (f[i] == '\'') { if (f[i + 1] != '\'') break; i++; } add(&b, f[i]); } if (f[i]) i++; continue; }
    while (f[i + n] == c) n++;
    i += n;
    u32 h12 = t->h % 12 ? t->h % 12 : 12;
    if (date && c == 'd') n > 2 ? str(&b, DAY[t->wd], n == 3 ? 3 : 99) : num(&b, t->d, n);
    else if (date && c == 'M') n > 2 ? str(&b, MON[t->m - 1], n == 3 ? 3 : 99) : num(&b, t->m, n);
    else if (date && c == 'y') n > 2 ? num(&b, t->y, 4) : num(&b, t->y % 100, n);
    else if (date && c == 'g') ;
    else if (!date && c == 'h') num(&b, h12, n > 2 ? 2 : n);
    else if (!date && c == 'H') num(&b, t->h, n > 2 ? 2 : n);
    else if (!date && c == 'm') num(&b, t->mi, n > 2 ? 2 : n);
    else if (!date && c == 's') num(&b, t->s, n > 2 ? 2 : n);
    else if (!date && c == 't') str(&b, t->h < 12 ? "AM" : "PM", n);
    else while (n--) add(&b, c);
  }
  add(&b, 0);
  int n = b.n;
  if (cap) { if (n > cap) { SetLastError(122); n = 0; } else memcpy(out, b.b, 2 * n); }
  release(b.b);
  return n;
}
int API GetDateFormatW(u32 l, u32 f, const Sys *t, const wch *m, wch *o, int cap) { return stamp(t, m, o, cap, f, 1); }
int API GetTimeFormatW(u32 l, u32 f, const Sys *t, const wch *m, wch *o, int cap) { return stamp(t, m, o, cap, f, 0); }
int API GetDateFormatEx(const wch *l, u32 f, const Sys *t, const wch *m, wch *o, int cap, void *c) { return stamp(t, m, o, cap, f, 1); }
int API GetTimeFormatEx(const wch *l, u32 f, const Sys *t, const wch *m, wch *o, int cap) { return stamp(t, m, o, cap, f, 0); }
static int stamp_a(const Sys *t, const char *m, char *o, int cap, u32 f, int date) {
  wch b[256], *w = widen(m, -1);
  int n = stamp(t, w, b, 256, f, date);
  release(w);
  if (!cap) return n;
  if (n > cap) { SetLastError(122); return 0; }
  narrow(o, b, n);
  return n;
}
int API GetDateFormatA(u32 l, u32 f, const Sys *t, const char *m, char *o, int cap) { return stamp_a(t, m, o, cap, f, 1); }
int API GetTimeFormatA(u32 l, u32 f, const Sys *t, const char *m, char *o, int cap) { return stamp_a(t, m, o, cap, f, 0); }

// ---- 이름표(atom). user32의 창 종류 이름도 여기 든다 ----

static wch *atoms[1024];
static u16 atom(const wch *s, int make) {
  if ((u32)s < 0xc000) return (u32)s;
  if (*s == '#') { u32 v = 0; for (const wch *p = s + 1; *p; p++) { if (*p < '0' || *p > '9') { v = 0; break; } v = v * 10 + *p - '0'; } if (v && v < 0xc000) return v; }
  int hole = -1;
  for (int i = 0; i < countof(atoms); i++) {
    if (!atoms[i]) { if (hole < 0) hole = i; continue; }
    if (CompareStringOrdinal(atoms[i], -1, s, -1, 1) == 2) return 0xc000 + i;
  }
  if (!make || hole < 0) { SetLastError(2); return 0; }
  u32 n = lenw(s);
  atoms[hole] = alloc(2 * n + 2);
  memcpy(atoms[hole], s, 2 * n);
  return 0xc000 + hole;
}
static u16 atom_a(const char *s, int make) { if ((u32)s < 0xc000) return (u32)s; wch *w = widen(s, -1); u16 a = atom(w, make); release(w); return a; }
u16 API AddAtomW(const wch *s) { return atom(s, 1); }
u16 API AddAtomA(const char *s) { return atom_a(s, 1); }
u16 API FindAtomW(const wch *s) { return atom(s, 0); }
u16 API FindAtomA(const char *s) { return atom_a(s, 0); }
u16 API GlobalAddAtomW(const wch *s) { return atom(s, 1); }
u16 API GlobalAddAtomA(const char *s) { return atom_a(s, 1); }
u16 API GlobalFindAtomW(const wch *s) { return atom(s, 0); }
u16 API GlobalFindAtomA(const char *s) { return atom_a(s, 0); }
u16 API DeleteAtom(u16 a) { return 0; }
u16 API GlobalDeleteAtom(u16 a) { return 0; }
static u32 atom_name(u32 a, wch *b, u32 cap) {
  wch t[8]; const wch *s = t; u32 n = 0;
  if (a >= 0xc000) { if (!(s = atoms[(a - 0xc000) & 1023])) { SetLastError(6); return 0; } n = lenw(s); }
  else { u32 v = a, k = 1; t[0] = '#'; for (u32 p = 10000; p; p /= 10) if (v / p || k > 1 || p == 1) t[k++] = '0' + v / p % 10; n = k; }
  if (!cap) return 0;
  if (n >= cap) n = cap - 1;
  memcpy(b, s, 2 * n); b[n] = 0;
  return n;
}
u32 API GetAtomNameW(u16 a, wch *b, int n) { return atom_name(a, b, n); }
u32 API GlobalGetAtomNameW(u16 a, wch *b, int n) { return atom_name(a, b, n); }
u32 API GetAtomNameA(u16 a, char *b, int n) { wch t[256]; u32 k = atom_name(a, t, n < 256 ? n : 256); narrow(b, t, k + 1); return k; }
u32 API GlobalGetAtomNameA(u16 a, char *b, int n) { return GetAtomNameA(a, b, n); }

// ---- 그 밖의 셈 ----

int API MulDiv(int a, int b, int c) {
  if (!c) return -1;
  i64 p = (i64)a * b;
  if (c < 0) c = -c, p = -p;
  p = p < 0 ? -((-p + c / 2) / c) : (p + c / 2) / c;
  return p > 0x7fffffff || p < -0x7fffffffll ? -1 : p;
}
// 메모리를 만져도 되는지 물어보는 옛 함수들. 본체에 쪽의 권한을 묻는다.
uptr K VirtualQuery(const void *, Region *, u32);
static int bad(const void *p, u32 n, u32 ok) {
  if (!n) return 0;
  if (!p) return 1;
  for (u32 a = (u32)p, e = a + n - 1;;) {
    Region m;
    if (!VirtualQuery((void *)a, &m, sizeof m) || m.state != 0x1000 || !(m.prot & ok)) return 1;
    a = (u32)m.at + m.size;
    if (a > e || !a) return 0;
  }
}
int API IsBadReadPtr(const void *p, u32 n) { return bad(p, n, 0xee); }
int API IsBadWritePtr(void *p, u32 n) { return bad(p, n, 0xcc); }
int API IsBadCodePtr(void *p) { return bad(p, 1, 0xee); }
int API IsBadStringPtrA(const char *p, u32 n) { return bad(p, 1, 0xee); }
int API IsBadStringPtrW(const wch *p, u32 n) { return bad(p, 2, 0xee); }
u64 API VerSetConditionMask(u64 m, u32 t, u8 c) { for (u32 i = 0; i < 8; i++) if (t >> i & 1) m |= (u64)(c & 7) << (3 * i); return m; }
int API VerifyVersionInfoW(const u32 *want, u32 t, u64 m) {
  u32 me[71] = {284};
  GetVersionExW(me);
  // 큰 판, 작은 판, 고친 판 순서로 비교한다. 앞이 다르면 거기서 정해진다.
  static const struct { u8 bit, idx; } f[] = {{1, 1}, {0, 2}, {2, 3}};
  int c = 0; u32 op = 0;
  for (u32 i = 0; i < 3; i++) if (t >> f[i].bit & 1) { if (!op) op = m >> (3 * f[i].bit) & 7; if (!c) c = me[f[i].idx] < want[f[i].idx] ? -1 : me[f[i].idx] > want[f[i].idx]; if (c) break; }
  int ok = !op || (op == 1 ? !c : op == 2 ? c > 0 : op == 3 ? c >= 0 : op == 4 ? c < 0 : c <= 0);
  if (t & 0x20) ok &= want[69] >> 16 == 0;
  if (!ok) SetLastError(1150);
  return ok;
}
int API VerifyVersionInfoA(const u32 *want, u32 t, u64 m) { return VerifyVersionInfoW(want, t, m); }
int API SetProcessShutdownParameters(u32 a, u32 b) { return 1; }

// 환경 변수 풀기: %이름%
u32 API ExpandEnvironmentStringsW(const wch *s, wch *d, u32 cap) {
  Buf b = {0};
  for (; *s; s++) {
    const wch *e = s + 1;
    if (*s == '%') {
      while (*e && *e != '%') e++;
      if (*e && e - s < 128) {
        wch k[128], v[1024];
        memcpy(k, s + 1, 2 * (e - s - 1)); k[e - s - 1] = 0;
        u32 n = GetEnvironmentVariableW(k, v, 1024);
        if (n && n < 1024) { for (u32 i = 0; i < n; i++) add(&b, v[i]); s = e; continue; }
      }
    }
    add(&b, *s);
  }
  add(&b, 0);
  if (d && b.n <= cap) memcpy(d, b.b, 2 * b.n);
  release(b.b);
  return b.n;
}
u32 API ExpandEnvironmentStringsA(const char *s, char *d, u32 cap) {
  wch *w = widen(s, -1), b[2048];
  u32 n = ExpandEnvironmentStringsW(w, b, 2048);
  release(w);
  if (d && n <= cap) narrow(d, b, n);
  return n;
}
static u32 temp_seed;
u32 API GetTempFileNameW(const wch *dir, const wch *pre, u32 uniq, wch *out) {
  u32 n = lenw(dir);
  memcpy(out, dir, 2 * n);
  if (n && out[n - 1] != '\\') out[n++] = '\\';
  for (u32 i = 0; pre && pre[i] && i < 3; i++) out[n++] = pre[i];
  u32 v = uniq & 0xffff;
  if (!uniq && !temp_seed) temp_seed = GetTickCount() & 0xffff;
  for (;; ) {
    if (!uniq) v = ++temp_seed & 0xffff;
    u32 k = n;
    for (int s = 12, on = 0; s >= 0; s -= 4) { u32 d = v >> s & 15; if (d || on || !s) on = 1, out[k++] = d < 10 ? '0' + d : 'a' + d - 10; }
    memcpy(out + k, L".tmp", 10);
    if (uniq) return v;
    void *h = CreateFileW(out, 0x40000000, 0, NULL, 1, 0x80, NULL);
    if (h != (void *)-1) { CloseHandle(h); return v; }
    if (GetLastError() != 80 && GetLastError() != 183) return 0;
  }
}
u32 API GetTempFileNameA(const char *dir, const char *pre, u32 uniq, char *out) {
  wch *d = widen(dir, -1), *p = widen(pre, -1), b[300];
  u32 r = GetTempFileNameW(d, p, uniq, b);
  release(d); release(p);
  if (r) narrow(out, b, lenw(b) + 1);
  return r;
}
int K CreateProcessA(const char *, char *, void *, void *, int, u32, void *, const char *, u32 *, Made *);
/** 옛날식으로 켜기. 32 이상이면 성공 */
u32 API WinExec(const char *line, u32 show) {
  u32 si[26] = {PICK(68, 104)}; Made pi; si[PICK(11, 15)] = 1; si[PICK(12, 16)] = show;
  u32 n = 0; while (line[n]) n++;
  char *c = alloc(n + 1); for (u32 i = 0; i <= n; i++) c[i] = line[i];
  int ok = CreateProcessA(NULL, c, NULL, NULL, 0, 0, NULL, NULL, si, &pi); u32 e = GetLastError(); release(c);
  if (!ok) return e == 2 || e == 3 ? e : e == 193 ? 11 : 0;
  CloseHandle((void *)pi.thread); CloseHandle((void *)pi.proc); return 33;
}
u32 K GetFullPathNameW(const wch *, u32, wch *, wch **);
u32 API SearchPathW(const wch *path, const wch *file, const wch *ext, u32 cap, wch *out, wch **last) {
  wch b[1024], env[1024]; Buf all = {0};
  if (!path) {
    // 실행 파일 폴더, 지금 폴더, 윈도우 폴더, PATH 순서
    GetModuleFileNameW(NULL, b, 1024);
    u32 n = lenw(b); while (n && b[n - 1] != '\\') n--;
    for (u32 i = 0; i + 1 < n; i++) add(&all, b[i]);
    add(&all, ';'); GetCurrentDirectoryW(1024, b); for (u32 i = 0; b[i]; i++) add(&all, b[i]);
    add(&all, ';'); GetEnvironmentVariableW(L"Path", env, 1024); for (u32 i = 0; env[i]; i++) add(&all, env[i]);
    add(&all, 0);
    path = all.b;
  }
  int dot = 0, abs = file[0] && file[1] == ':';
  for (const wch *p = file; *p; p++) dot = *p == '.' ? 1 : *p == '\\' || *p == '/' ? 0 : dot;
  u32 r = 0;
  for (const wch *p = path;; p++) {
    u32 n = 0;
    if (!abs) { while (*p && *p != ';') { if (n < 700) b[n++] = *p; p++; } if (n && b[n - 1] != '\\') b[n++] = '\\'; }
    memcpy(b + n, file, 2 * lenw(file) + 2);
    n = lenw(b);
    if (!dot && ext) memcpy(b + n, ext, 2 * lenw(ext) + 2);
    u32 a = GetFileAttributesW(b);
    if (a != ~0u && !(a & 16)) { r = GetFullPathNameW(b, cap, out, last); break; }
    if (abs || !*p) break;
  }
  if (all.b) release(all.b);
  if (!r) SetLastError(2);
  return r;
}
u32 API SearchPathA(const char *path, const char *file, const char *ext, u32 cap, char *out, char **last) {
  wch *p = widen(path, -1), *f = widen(file, -1), *e = widen(ext, -1), b[1024], *l;
  u32 n = SearchPathW(p, f, e, 1024, b, &l);
  release(p); release(f); release(e);
  if (!n) return 0;
  if (n >= cap) return n + 1;
  narrow(out, b, n + 1);
  if (last) *last = out + (l - b);
  return n;
}

// ---- 옛 설정 파일(ini) ----

u32 K ReadFile(void *, void *, u32, u32 *, void *);
int K WriteFile(void *, const void *, u32, u32 *, void *);
u32 K GetFileSize(void *, u32 *);
static wch *ini_path(const wch *f, wch *b) {
  if (!f) f = L"win.ini";
  for (const wch *p = f; *p; p++) if (*p == '\\' || *p == '/') return (wch *)f;
  memcpy(b, L"C:\\Windows\\", 22);
  memcpy(b + 11, f, 2 * lenw(f) + 2);
  return b;
}
static wch *ini_read(const wch *f) {
  wch p[300];
  void *h = CreateFileW(ini_path(f, p), 0x80000000, 3, NULL, 3, 0, NULL);
  if (h == (void *)-1) return NULL;
  u32 n = GetFileSize(h, NULL), got;
  u8 *b = alloc(n + 4);
  ReadFile(h, b, n, &got, NULL);
  CloseHandle(h);
  wch *w = *(u16 *)b == 0xfeff ? (memmove(b, b + 2, n + 2), (wch *)b) : widen((char *)b, n + 1);
  if ((void *)w != b) release(b);
  return w;
}
static int same_i(const wch *a, u32 n, const wch *b) { return lenw(b) == n && CompareStringOrdinal(a, n, b, n, 1) == 2; }
// 줄을 훑으며 구역과 이름이 맞는 자리를 찾는다. *line은 그 줄, *val은 값.
static int ini_find(wch *t, const wch *sec, const wch *key, wch **line, wch **val, wch **tail) {
  int in = 0;
  *tail = NULL;
  for (wch *p = t; *p;) {
    wch *e = p; while (*e && *e != '\n') e++;
    wch *z = e; while (z > p && (z[-1] == '\r' || z[-1] == ' ')) z--;
    wch *q = p; while (*q == ' ' || *q == '\t') q++;
    if (*q == '[') { wch *c = q + 1; while (c < z && *c != ']') c++; in = same_i(q + 1, c - q - 1, sec); }
    else if (in && key) {
      wch *c = q; while (c < z && *c != '=') c++;
      wch *k = c; while (k > q && k[-1] == ' ') k--;
      if (c < z && same_i(q, k - q, key)) { *line = p; c++; while (*c == ' ') c++; *val = c; *tail = z; return 1; }
    }
    p = *e ? e + 1 : e;
    if (in && z > q) *tail = p;
  }
  return 0;
}
u32 API GetPrivateProfileStringW(const wch *sec, const wch *key, const wch *def, wch *out, u32 cap, const wch *file) {
  wch *t = ini_read(file), *l, *v, *z; u32 n = 0;
  if (!cap) return 0;
  if (t && sec && key && ini_find(t, sec, key, &l, &v, &z)) {
    if (z - v >= 2 && (*v == '"' || *v == '\'') && z[-1] == *v) v++, z--;
    while (v < z && n + 1 < cap) out[n++] = *v++;
  } else if (t && sec && !key) {
    int in = 0;
    for (wch *p = t; *p;) {
      wch *e = p; while (*e && *e != '\n') e++;
      if (*p == '[') { wch *c = p + 1; while (c < e && *c != ']') c++; in = same_i(p + 1, c - p - 1, sec); }
      else if (in) { wch *c = p; while (c < e && *c != '=') c++; if (c < e) { for (; p < c && n + 2 < cap; p++) out[n++] = *p; out[n++] = 0; } }
      p = *e ? e + 1 : e;
    }
  } else for (; def && def[n] && n + 1 < cap; n++) out[n] = def[n];
  out[n] = 0;
  release(t);
  return n;
}
/* 구역 이름만, 또는 한 구역의 "이름=값" 줄만 0으로 나눠 준다. 빈 줄과 설명(;)은 뺀다. */
static u32 ini_list(const wch *sec, wch *out, u32 cap, const wch *file) {
  wch *t = ini_read(file); u32 n = 0; int in = 0;
  if (cap) *out = 0;
  if (cap < 2) { release(t); return 0; }
  for (wch *p = t; p && *p;) {
    wch *e = p; while (*e && *e != '\n') e++;
    wch *a = p, *z = e; while (a < z && *a <= ' ') a++;
    while (z > a && z[-1] <= ' ') z--;
    int put = 0;
    if (a < z && *a == '[') { wch *c = ++a; while (c < z && *c != ']') c++; z = c; in = sec && same_i(a, z - a, sec); put = !sec; }
    else put = in && a < z && *a != ';';
    if (put) { while (a < z && n + 2 < cap) out[n++] = *a++; out[n++] = 0; if (n + 1 >= cap) { n = cap - 1; break; } }
    p = *e ? e + 1 : e;
  }
  if (!n) out[1] = 0;
  out[n] = 0;
  release(t);
  return n && n < cap - 1 ? n : n ? cap - 2 : 0;
}
u32 API GetPrivateProfileSectionNamesW(wch *out, u32 cap, const wch *file) { return ini_list(NULL, out, cap, file); }
u32 API GetPrivateProfileSectionW(const wch *sec, wch *out, u32 cap, const wch *file) { return sec ? ini_list(sec, out, cap, file) : 0; }
int API WritePrivateProfileStringW(const wch *sec, const wch *key, const wch *val, const wch *file) {
  if (!sec) return 1;
  wch *t = ini_read(file), *l, *v, *z, p[300]; Buf b = {0};
  if (!t) t = alloc(2);
  int hit = key && ini_find(t, sec, key, &l, &v, &z);
  if (!key) ini_find(t, sec, NULL, &l, &v, &z);
  wch *at = hit ? l : z;
  for (wch *q = t; q != at && *q; q++) add(&b, *q);
  if (!at) { if (b.n && b.b[b.n - 1] != '\n') add(&b, '\r'), add(&b, '\n'); add(&b, '['); for (const wch *q = sec; *q; q++) add(&b, *q); add(&b, ']'); add(&b, '\r'); add(&b, '\n'); }
  else if (b.n && b.b[b.n - 1] != '\n') add(&b, '\r'), add(&b, '\n');
  if (val && key) { for (const wch *q = key; *q; q++) add(&b, *q); add(&b, '='); for (const wch *q = val; *q; q++) add(&b, *q); add(&b, '\r'); add(&b, '\n'); }
  if (at) { if (hit) { at = z; while (*at == '\r' || *at == '\n' || *at == ' ') { if (*at++ == '\n') break; } } for (; *at; at++) add(&b, *at); }
  void *h = CreateFileW(ini_path(file, p), 0x40000000, 0, NULL, 2, 0x80, NULL);
  int ok = h != (void *)-1;
  if (ok) { char *a = alloc(b.n + 1); narrow(a, b.b, b.n); u32 w; WriteFile(h, a, b.n, &w, NULL); release(a); CloseHandle(h); }
  if (b.b) release(b.b);
  release(t);
  return ok;
}
/** 묶음 하나를 통째로 갈아 끼운다. 줄마다 0으로 끝나고 마지막에 0이 하나 더 있다 */
int API WritePrivateProfileSectionW(const wch *sec, const wch *lines, const wch *file) {
  if (!sec) { SetLastError(2); return 0; }
  int ok = WritePrivateProfileStringW(sec, NULL, NULL, file);
  for (; ok && lines && *lines; lines += lenw(lines) + 1) {
    int n = lenw(lines); wch *k = alloc(2 * n + 2), *v; memcpy(k, lines, 2 * n);
    for (v = k; *v && *v != '='; v++);
    if (*v) *v++ = 0;
    ok = WritePrivateProfileStringW(sec, k, v, file); release(k);
  }
  return ok;
}
int API WritePrivateProfileSectionA(const char *sec, const char *lines, const char *file) {
  u32 n = 0; while (lines && (lines[n] || lines[n + 1])) n++;
  wch *s = widen(sec, -1), *f = widen(file, -1), *l = NULL;
  if (lines) { l = alloc(2 * n + 6); for (u32 i = 0; i < n; i++) l[i] = (u8)lines[i]; }
  int r = WritePrivateProfileSectionW(s, l, f);
  release(s); release(f); if (l) release(l);
  return r;
}
u32 API GetPrivateProfileIntW(const wch *sec, const wch *key, int def, const wch *file) {
  wch b[32]; if (!GetPrivateProfileStringW(sec, key, L"", b, 32, file)) return def;
  int v = 0, neg = b[0] == '-'; for (wch *p = b + neg; *p >= '0' && *p <= '9'; p++) v = v * 10 + *p - '0'; return neg ? -v : v;
}
u32 API GetPrivateProfileStringA(const char *sec, const char *key, const char *def, char *out, u32 cap, const char *file) {
  wch *s = widen(sec, -1), *k = widen(key, -1), *d = widen(def, -1), *f = widen(file, -1), *b = alloc(2 * cap + 2);
  u32 n = GetPrivateProfileStringW(s, k, d, b, cap, f);
  if (cap) narrow(out, b, n + 1);
  release(s); release(k); release(d); release(f); release(b);
  return n;
}
int API WritePrivateProfileStringA(const char *sec, const char *key, const char *val, const char *file) {
  wch *s = widen(sec, -1), *k = widen(key, -1), *v = widen(val, -1), *f = widen(file, -1);
  int r = WritePrivateProfileStringW(s, k, v, f);
  release(s); release(k); release(v); release(f);
  return r;
}
u32 API GetPrivateProfileSectionA(const char *sec, char *out, u32 cap, const char *file) {
  wch *s = widen(sec, -1), *f = widen(file, -1), *b = alloc(2 * cap + 2);
  u32 n = sec ? GetPrivateProfileSectionW(s, b, cap, f) : GetPrivateProfileSectionNamesW(b, cap, f);
  if (cap) narrow(out, b, n + 2 < cap ? n + 2 : cap);
  release(s); release(f); release(b);
  return n;
}
u32 API GetPrivateProfileSectionNamesA(char *out, u32 cap, const char *file) { return GetPrivateProfileSectionA(NULL, out, cap, file); }
u32 API GetPrivateProfileIntA(const char *sec, const char *key, int def, const char *file) {
  wch *s = widen(sec, -1), *k = widen(key, -1), *f = widen(file, -1);
  u32 r = GetPrivateProfileIntW(s, k, def, f);
  release(s); release(k); release(f);
  return r;
}
u32 API GetProfileIntW(const wch *s, const wch *k, int d) { return GetPrivateProfileIntW(s, k, d, NULL); }
u32 API GetProfileIntA(const char *s, const char *k, int d) { return GetPrivateProfileIntA(s, k, d, NULL); }
u32 API GetProfileStringW(const wch *s, const wch *k, const wch *d, wch *o, u32 n) { return GetPrivateProfileStringW(s, k, d, o, n, NULL); }
u32 API GetProfileStringA(const char *s, const char *k, const char *d, char *o, u32 n) { return GetPrivateProfileStringA(s, k, d, o, n, NULL); }
int API WriteProfileStringW(const wch *s, const wch *k, const wch *v) { return WritePrivateProfileStringW(s, k, v, NULL); }
int API WriteProfileStringA(const char *s, const char *k, const char *v) { return WritePrivateProfileStringA(s, k, v, NULL); }

/** 진짜처럼 ntdll의 것으로 그대로 넘긴다. 쌓인 값을 건드리지 않고 뛰어야 해서 어셈블리로 쓴다. */
#ifdef _WIN64
// 예외 표를 읽는 함수들은 ntdll에 있지만 프로그램은 kernel32에서 찾는다. 이름만 이쪽에도 내놓는다
#define PASS(n) " .ascii \" -export:" #n "=ntdll." #n "\"\n"
__asm__(".section .drectve\n" PASS(RtlUnwind) PASS(RtlUnwindEx) PASS(RtlLookupFunctionEntry) PASS(RtlVirtualUnwind) PASS(RtlRestoreContext) PASS(RtlAddFunctionTable) PASS(RtlDeleteFunctionTable)
  PASS(RtlInstallFunctionTableCallback) PASS(RtlPcToFileHeader) PASS(RtlRaiseException) PASS(RtlCaptureContext) PASS(RtlCaptureStackBackTrace) PASS(__chkstk) PASS(__C_specific_handler) " .text\n");
#else
__asm__(".globl _KUnwind\n_KUnwind:\n jmp *__imp__RtlUnwind@16\n .section .drectve\n .ascii \" -export:RtlUnwind=KUnwind\"\n .text\n");
#endif

int API DllMain(void *h, u32 why, void *r) { return 1; }

#define SHARED
#include "print.h"
int API ZhPrintf(wch *out, u32 cap, const void *fmt, int wide, va_list ap) {
  Out o = {.w = out, .cap = cap ? cap - 1 : 0};
  format_text(&o, fmt, wide, ap);
  if (cap) out[o.n < cap - 1 ? o.n : cap - 1] = 0;
  return o.n;
}
#include "krn_more.h"
#include "krn_pool.h"
#include "krn_sys.h"
#include "krn_ten.h"
#include "krn_path.h"
