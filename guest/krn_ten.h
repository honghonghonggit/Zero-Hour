// kernel32의 윈도우 8, 10 무렵에 생긴 함수들과 작업 묶음(job). 대부분 옛 함수에 새 옷을 입힌 것이다.
#pragma once
void *K FindFirstFileW(const wch *, u8 *);
int K CopyFileExW(const wch *, const wch *, void *, void *, int *, u32);
int K CreateDirectoryW(const wch *, void *);
int K SetWaitableTimer(void *, const i64 *, u32, void *, void *, int);
u32 K GetFinalPathNameByHandleW(void *, wch *, u32, u32);
int K FindClose(void *);
int K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, const char *, int *);

typedef struct { u32 size, attr, flags, qos; void *sec, *like; } More2; // CREATEFILE2_EXTENDED_PARAMETERS
void *API CreateFile2(const wch *p, u32 want, u32 share, u32 how, const More2 *m) { return CreateFileW(p, want, share, m ? m->sec : NULL, how, m ? m->attr | m->flags : 0, m ? m->like : NULL); }
typedef struct { u32 size, flags; int *stop; void *tell, *arg; } Copy2; // COPYFILE2_EXTENDED_PARAMETERS. 알림 함수의 모양이 옛것과 달라 부르지 않는다
u32 API CopyFile2(const wch *a, const wch *b, const Copy2 *m) { return CopyFileExW(a, b, NULL, NULL, m ? m->stop : NULL, m ? m->flags : 0) ? 0 : 0x80070000 | GetLastError(); }
int API CreateDirectoryExW(const wch *like, const wch *p, void *sec) { return CreateDirectoryW(p, sec); }
u32 API GetFinalPathNameByHandleA(void *h, char *o, u32 cap, u32 how) {
  wch w[1024]; u32 n = GetFinalPathNameByHandleW(h, w, 1024, how);
  if (!n || n >= 1024) return 0;
  int need = WideCharToMultiByte(0, 0, w, n, NULL, 0, NULL, NULL);
  if ((u32)need >= cap) return need + 1;
  WideCharToMultiByte(0, 0, w, n, o, cap, NULL, NULL); o[need] = 0;
  return need;
}
// 파일의 속 갈래(stream). 가짜 PC의 파일에는 본문 하나뿐이다. 찾기 손잡이는 파일 찾기의 것을 빌린다
void *API FindFirstStreamW(const wch *p, u32 level, struct { i64 size; wch name[296]; } *o, u32 flags) {
  u32 d[148]; void *h = FindFirstFileW(p, (u8 *)d);
  if (h == (void *)-1) return h;
  if (*d & 16) { FindClose(h); SetLastError(38); return (void *)-1; } // 폴더에는 본문이 없다
  o->size = (u64)d[7] << 32 | d[8];
  memcpy(o->name, L"::$DATA", 16);
  return h;
}
int API FindNextStreamW(void *h, void *o) { SetLastError(38); return 0; }

static u32 err_mode;
u32 API SetErrorMode(u32 m) { u32 o = err_mode; err_mode = m; return o; }
u32 API GetErrorMode(void) { return err_mode; }
static u32 thread_mode;
int API SetThreadErrorMode(u32 m, u32 *was) { if (was) *was = thread_mode; thread_mode = m; return 1; }
u32 API GetThreadErrorMode(void) { return thread_mode; }
u32 API WerSetFlags(u32 f) { return 0; }
u32 API WerGetFlags(void *p, u32 *f) { *f = 0; return 0; }
void API GetCurrentThreadStackLimits(uptr *low, uptr *high) { *low = fs_get(LOW); *high = fs_get(TOP); }
u32 API GetDynamicTimeZoneInformation(u8 *o) {
  memset(o, 0, 432);
  u32 r = GetTimeZoneInformation((u32 *)o);
  memcpy(o + 172, o + 4, 64);
  return r;
}
int API SetSystemTimeAdjustment(u32 step, int off) { SetLastError(1314); return 0; }
int API SetWaitableTimerEx(void *h, const i64 *due, u32 every, void *f, void *arg, void *why, u32 slack) { return SetWaitableTimer(h, due, every, f, arg, 0); }
int API NeedCurrentDirectoryForExePathW(const wch *p) { wch b[2]; for (; *p; p++) if (*p == '\\') return 1; return !GetEnvironmentVariableW(L"NoDefaultCurrentDirectoryInExePath", b, 2) && GetLastError() == 203; }
int API NeedCurrentDirectoryForExePathA(const char *p) { wch *w = widen(p, -1); int r = NeedCurrentDirectoryForExePathW(w); release(w); return r; }
int API CompareObjectHandles(void *a, void *b) { return a == b; }
u32 API PssCaptureSnapshot(void *p, u32 what, u32 ctx, void **o) { return 50; }
u32 API PssQuerySnapshot(void *s, u32 what, void *o, u32 n) { return 6; }
u32 API PssFreeSnapshot(void *p, void *s) { return 6; }

// ---- 작업 묶음: 여러 프로세스를 한데 묶어 한꺼번에 끝낸다. 손잡이는 이벤트의 것을 빌린다 ----

typedef struct Job { struct Job *next; void *job; u32 pid; } Job;
static Job *jobs;
u32 K GetProcessId(void *);
void *K OpenProcess(u32, int, u32);
void *API CreateJobObjectW(void *sec, const wch *name) { return CreateEventW(NULL, 1, 0, name); }
void *API CreateJobObjectA(void *sec, const char *name) { wch *w = name ? widen(name, -1) : NULL; void *h = CreateJobObjectW(sec, w); if (w) release(w); return h; }
int API AssignProcessToJobObject(void *job, void *p) { Job *j = alloc(sizeof *j); j->job = job; j->pid = GetProcessId(p); j->next = jobs; jobs = j; return 1; }
int API TerminateJobObject(void *job, u32 code) {
  for (Job *j = jobs; j; j = j->next) if (j->job == job) { void *p = OpenProcess(1, 0, j->pid); if (p) { TerminateProcess(p, code); CloseHandle(p); } }
  return 1;
}
int API SetInformationJobObject(void *job, u32 kind, void *p, u32 n) { return 1; }
int API QueryInformationJobObject(void *job, u32 kind, void *o, u32 cap, u32 *got) {
  if (!job) { SetLastError(5); return 0; } // 묶이지 않은 프로그램이 제 묶음을 물었다
  memset(o, 0, cap);
  if (kind == 1) for (Job *j = jobs; j; j = j->next) if (j->job == job) ((u32 *)o)[9]++, ((u32 *)o)[10]++; // 모두 몇 개, 지금 몇 개
  if (got) *got = cap;
  return 1;
}

// 완료 포트에서 소식을 여러 개 한꺼번에 꺼내기
typedef struct { uptr key; Over *over; uptr status; u32 n; } News;
int API GetQueuedCompletionStatusEx(void *port, News *e, u32 cap, u32 *got, u32 ms, int alert) {
  *got = 0;
  u32 r = WaitForSingleObjectEx((uptr)port, ms, alert);
  if (r) { if (r == 0x102 || r == 0xc0) SetLastError(r); return 0; }
  do {
    Note **q = &notes, *t;
    while (*q && (*q)->port != port) q = &(*q)->next;
    if (!(t = *q)) break;
    *q = t->next; *e++ = (News){t->key, t->over, 0, t->n}; release(t);
  } while (++*got < cap && !WaitForSingleObject(port, 0));
  return *got != 0;
}
