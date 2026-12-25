// 스레드, 잠금, 신호, 기다리기. 순서가 정해지는 것만 찍는다.
#include <windows.h>
#include <stdio.h>
#include <process.h>
static CRITICAL_SECTION cs;
static CONDITION_VARIABLE cv = CONDITION_VARIABLE_INIT;
static HANDLE ev, sem, mtx;
static volatile LONG n, plain;
static __thread int mine = 7;
static int queue[4], head, tail;
static DWORD WINAPI add(void *p) {
  for (int i = 0; i < 20000; i++) {
    EnterCriticalSection(&cs);
    int v = plain; v += (int)(size_t)p; plain = v;
    LeaveCriticalSection(&cs);
    InterlockedIncrement(&n);
  }
  mine += (int)(size_t)p;
  return mine;
}
static DWORD WINAPI waiter(void *p) { WaitForSingleObject(ev, INFINITE); InterlockedIncrement(&n); return 5; }
static DWORD WINAPI make(void *p) {
  for (int i = 1; i <= 50; i++) {
    EnterCriticalSection(&cs);
    while (tail - head == 4) SleepConditionVariableCS(&cv, &cs, INFINITE);
    queue[tail++ & 3] = i;
    WakeAllConditionVariable(&cv);
    LeaveCriticalSection(&cs);
  }
  return 0;
}
static DWORD WINAPI hold(void *p) { WaitForSingleObject(mtx, INFINITE); SetEvent(ev); Sleep(20); return 0; } // 놓지 않고 끝난다
static unsigned __stdcall crt(void *p) { *(int *)p = GetCurrentThreadId() != 0; _endthreadex(42); return 0; }
static VOID CALLBACK apc(ULONG_PTR v) { printf("apc %d\n", (int)v); }
static VOID CALLBACK fire(void *p, BOOLEAN t) { InterlockedIncrement(&n); SetEvent(ev); }
int main(void) {
  HANDLE h[8]; DWORD id, code;
  InitializeCriticalSection(&cs);
  for (int i = 0; i < 4; i++) h[i] = CreateThread(NULL, 0, add, (void *)(size_t)(i + 1), 0, &id);
  printf("모두 %lu\n", WaitForMultipleObjects(4, h, TRUE, INFINITE));
  for (int i = 0; i < 4; i++) { GetExitCodeThread(h[i], &code); printf("%lu ", code); CloseHandle(h[i]); }
  printf("n=%ld plain=%ld mine=%d\n", n, plain, mine);

  n = 0; ev = CreateEventA(NULL, TRUE, FALSE, NULL);
  for (int i = 0; i < 3; i++) h[i] = CreateThread(NULL, 0, waiter, NULL, 0, &id);
  printf("아직 %lu\n", WaitForMultipleObjects(3, h, FALSE, 30));
  SetEvent(ev); WaitForMultipleObjects(3, h, TRUE, INFINITE);
  printf("깨어남 %ld\n", n);
  ResetEvent(ev); printf("되돌림 %lu\n", WaitForSingleObject(ev, 0));

  HANDLE a = CreateEventA(NULL, FALSE, TRUE, "zh-auto");
  printf("자동 %lu %lu\n", WaitForSingleObject(a, 0), WaitForSingleObject(a, 0));
  HANDLE b = OpenEventA(EVENT_ALL_ACCESS, FALSE, "zh-auto"); SetEvent(b);
  printf("이름 %lu\n", WaitForSingleObject(a, 0));

  sem = CreateSemaphoreA(NULL, 1, 3, NULL); LONG prev;
  printf("세마포어 %lu %lu ", WaitForSingleObject(sem, 0), WaitForSingleObject(sem, 0));
  printf("%d ", ReleaseSemaphore(sem, 2, &prev)); printf("%ld ", prev);
  printf("%d %lu\n", ReleaseSemaphore(sem, 5, NULL), GetLastError());

  h[0] = CreateThread(NULL, 0, make, NULL, 0, &id); int sum = 0;
  for (int i = 0; i < 50; i++) {
    EnterCriticalSection(&cs);
    while (tail == head) SleepConditionVariableCS(&cv, &cs, INFINITE);
    sum = sum * 3 + queue[head++ & 3];
    WakeAllConditionVariable(&cv);
    LeaveCriticalSection(&cs);
  }
  printf("줄 %d\n", sum);

  mtx = CreateMutexA(NULL, FALSE, NULL); ResetEvent(ev);
  h[1] = CreateThread(NULL, 0, hold, NULL, 0, &id); WaitForSingleObject(ev, INFINITE);
  printf("뮤텍스 %lx ", WaitForSingleObject(mtx, 1)); printf("%lx\n", WaitForSingleObject(mtx, INFINITE));
  ReleaseMutex(mtx); printf("%d %lu\n", ReleaseMutex(mtx), GetLastError());

  int ok = 0; h[2] = (HANDLE)_beginthreadex(NULL, 0, crt, &ok, CREATE_SUSPENDED, NULL);
  printf("멈춤 %lu %d ", WaitForSingleObject(h[2], 10), ok); printf("%lu ", ResumeThread(h[2]));
  WaitForSingleObject(h[2], INFINITE); GetExitCodeThread(h[2], &code); printf("%d %lu\n", ok, code);

  QueueUserAPC(apc, GetCurrentThread(), 1); QueueUserAPC(apc, GetCurrentThread(), 2);
  printf("잠 %lx\n", SleepEx(1000, TRUE));

  HANDLE t = CreateWaitableTimerA(NULL, FALSE, NULL); LARGE_INTEGER due; due.QuadPart = -200000;
  SetWaitableTimer(t, &due, 10, NULL, NULL, FALSE);
  for (int i = 0; i < 3; i++) printf("타이머 %lu ", WaitForSingleObject(t, 1000));
  n = 0; ResetEvent(ev); HANDLE q; CreateTimerQueueTimer(&q, NULL, fire, NULL, 5, 0, 0);
  printf("%lu %ld\n", WaitForSingleObject(ev, 1000), n);

  HANDLE r, w; CreatePipe(&r, &w, NULL, 0); char buf[32]; DWORD got;
  WriteFile(w, "hello", 5, &got, NULL); ReadFile(r, buf, 32, &got, NULL); printf("통로 %lu %.5s ", got, buf);
  CloseHandle(w); printf("%d ", ReadFile(r, buf, 32, &got, NULL)); printf("%lu\n", GetLastError());
  DWORD t0 = GetTickCount(); Sleep(200); DWORD d = GetTickCount() - t0; printf("시간 %d\n", d >= 190 && d < 400);
  return 0;
}
