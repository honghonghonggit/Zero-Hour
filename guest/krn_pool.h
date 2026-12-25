// kernel32의 일꾼들: 스레드풀(윈도우 7에서도 되는 것들)과 완료 포트
#pragma once
int K ReleaseSemaphore(void *, int, int *);
void *K CreateSemaphoreW(void *, int, int, const wch *);
int K VirtualProtect(void *, u32, u32, u32 *);

// ---- 스레드풀. 일 하나마다 스레드 하나를 쓴다. 프로그램이 볼 수 있는 차이는 스레드 번호뿐이다 ----

typedef struct Pool { void *f, *arg; volatile int busy; Timer *timer; void *wait, *h; } Pool;
static Pool *pool(void *f, void *arg) { Pool *p = alloc(sizeof *p); p->f = f; p->arg = arg; return p; }
static void settle(Pool *p) { while (p->busy) Sleep(1); }
static u32 STD pool_work(Pool *p) { ((void (STD *)(void *, void *, void *))p->f)(p, p->arg, p); __sync_fetch_and_sub(&p->busy, 1); return 0; }
void *API CreateThreadpoolWork(void *f, void *arg, void *env) { return pool(f, arg); }
void API SubmitThreadpoolWork(Pool *p) { __sync_fetch_and_add(&p->busy, 1); void *h = CreateThread(NULL, 0, pool_work, p, 0, NULL); if (h) CloseHandle(h); }
void API WaitForThreadpoolWorkCallbacks(Pool *p, int cancel) { settle(p); }
void API CloseThreadpoolWork(Pool *p) { settle(p); release(p); }
static u32 STD pool_once(Pool *p) { ((void (STD *)(void *, void *))p->f)(p, p->arg); release(p); return 0; }
int API TrySubmitThreadpoolCallback(void *f, void *arg, void *env) { void *h = CreateThread(NULL, 0, pool_once, pool(f, arg), 0, NULL); if (h) CloseHandle(h); return h != NULL; }

/** 때를 기다릴 시간(ms). 음수는 지금부터, 양수는 1601년부터 센 시각이고 단위는 100나노초다 */
static u32 until(const i64 *t) { i64 v = *t; if (v > 0) { u64 now; GetSystemTimeAsFileTime(&now); v = (i64)now - v; } return v < 0 ? (u32)((-v + 9999) / 10000) : 0; }
static void STD pool_tick(Pool *p, u8 late) { __sync_fetch_and_add(&p->busy, 1); pool_work(p); }
void *API CreateThreadpoolTimer(void *f, void *arg, void *env) { return pool(f, arg); }
void API SetThreadpoolTimer(Pool *p, const i64 *due, u32 every, u32 slack) {
  if (p->timer) { DeleteTimerQueueTimer(NULL, p->timer, NULL); p->timer = NULL; }
  if (due) CreateTimerQueueTimer(&p->timer, NULL, pool_tick, p, until(due), every, 0);
}
int API IsThreadpoolTimerSet(Pool *p) { return p->timer != NULL; }
void API WaitForThreadpoolTimerCallbacks(Pool *p, int cancel) { settle(p); }
void API CloseThreadpoolTimer(Pool *p) { SetThreadpoolTimer(p, NULL, 0, 0); settle(p); release(p); }

static void STD pool_seen(Pool *p, u8 late) { p->busy++; ((void (STD *)(void *, void *, void *, u32))p->f)(p, p->arg, p, late ? 0x102 : 0); p->busy--; }
void *API CreateThreadpoolWait(void *f, void *arg, void *env) { return pool(f, arg); }
void API SetThreadpoolWait(Pool *p, void *h, const i64 *t) {
  if (p->wait) { UnregisterWait(p->wait); p->wait = NULL; }
  if (h) RegisterWaitForSingleObject(&p->wait, h, pool_seen, p, t ? until(t) : ~0u, 8);
}
void API WaitForThreadpoolWaitCallbacks(Pool *p, int cancel) { settle(p); }
void API CloseThreadpoolWait(Pool *p) { SetThreadpoolWait(p, NULL, NULL); settle(p); release(p); }
void API FreeLibraryWhenCallbackReturns(void *p, void *m) {}

// ---- 완료 포트: 손으로 넣은 소식(Post)을 여러 스레드가 나눠 꺼내는 줄 ----
// 손잡이는 소식의 수를 세는 세마포어다. 파일을 묶는 것은 받아 주지 않는다. 받아 놓고 소식을 안 보내면 프로그램이 영영 기다린다.

typedef struct Note { struct Note *next; void *port; u32 n, key; void *over; } Note;
static Note *notes;
void *API CreateIoCompletionPort(void *file, void *port, u32 key, u32 threads) {
  if (file != (void *)-1) { SetLastError(50); return NULL; }
  return CreateSemaphoreW(NULL, 0, 0x7fffffff, NULL);
}
int API PostQueuedCompletionStatus(void *port, u32 n, u32 key, void *over) {
  Note *t = alloc(sizeof *t), **q = &notes; t->port = port; t->n = n; t->key = key; t->over = over;
  while (*q) q = &(*q)->next;
  *q = t;
  return ReleaseSemaphore(port, 1, NULL);
}
int API GetQueuedCompletionStatus(void *port, u32 *n, u32 *key, void **over, u32 ms) {
  u32 r = WaitForSingleObject(port, ms);
  *over = NULL;
  if (r) { if (r == 0x102) SetLastError(0x102); return 0; }
  for (Note **q = &notes; *q; q = &(*q)->next) if ((*q)->port == port) { Note *t = *q; *n = t->n; *key = t->key; *over = t->over; *q = t->next; release(t); return 1; }
  return 0;
}

// ---- 그 밖 ----

int API VirtualProtectEx(void *p, void *a, u32 n, u32 k, u32 *old) { if (p != (void *)-1) { SetLastError(5); return 0; } return VirtualProtect(a, n, k, old); }
void API GetSystemTimePreciseAsFileTime(u64 *t) { GetSystemTimeAsFileTime(t); }
int API GetTimeZoneInformationForYear(u16 y, void *in, u32 *o) { GetTimeZoneInformation(o); return 1; }
