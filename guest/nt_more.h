// ntdll의 나머지: DLL 올리기, 시각, 파일. 모두 kernel32가 하는 일을 다른 말투로 부르는 것이다.
#pragma once
u32 K LoadLibraryExW(const wch *, u32, u32);
u32 K GetModuleHandleW(const wch *);
int K FreeLibrary(u32);
u32 K CreateMutexW(void *, int, const wch *);
int K ReleaseMutex(u32);
u32 K OpenEventW(u32, int, const wch *);
void K GetSystemTimeAsFileTime(u64 *);
int K FileTimeToSystemTime(const u64 *, u16 *);
int K SystemTimeToFileTime(const u16 *, u64 *);
int K FileTimeToLocalFileTime(const u64 *, u64 *);
u32 K CreateFileW(const wch *, u32, u32, void *, u32, u32, u32);
int K DeleteFileW(const wch *);
int K FlushFileBuffers(u32);
u32 K GetFileSize(u32, u32 *);
int K SetFilePointerEx(u32, i64, i64 *, u32);
int K GetFileInformationByHandle(u32, u32 *);
int K TerminateProcess(u32, u32);
int K TerminateThread(u32, u32);
int K SetEnvironmentVariableW(const wch *, const wch *);
u32 K CreateThread(void *, u32, void *, void *, u32, u32 *);

typedef struct { u32 size; uptr root; Str *name; u32 attr; void *sd, *qos; } Attr;
typedef struct { u32 status; uptr info; } Io;
/** 길이로 끝나는 글자를 0으로 끝나는 글자로 옮긴다. "\??\C:\a"처럼 커널이 쓰는 머리말은 뗀다 */
static wch *plain(const Str *s, wch *b, u32 cap) {
  const wch *p = s->p; u32 n = s->len / 2;
  if (n > 4 && p[0] == '\\' && p[1] == '?' && p[2] == '?' && p[3] == '\\') p += 4, n -= 4;
  if (n >= cap) n = cap - 1;
  memcpy(b, p, 2 * n); b[n] = 0;
  return b;
}
/** 파일 이름. 커널이 쓰는 여러 머리말을 보통의 경로로 바꾸고, 기준 폴더가 있으면 그 아래로 본다 */
u32 K GetFinalPathNameByHandleW(u32, wch *, u32, u32);
static int heads(const wch *s, const char *h) { u32 n = 0; for (; h[n]; n++) if (up(s[n]) != up(h[n])) return 0; return n; }
static wch *file_name(const Attr *a, wch *b, u32 cap) {
  static const char *const H[][2] = {{"\\Device\\HarddiskVolume1\\", "C:\\"}, {"\\SystemRoot\\", "C:\\Windows\\"}, {"\\DosDevices\\", ""}, {"\\GLOBAL\?\?\\", ""}, {"\\Device\\NamedPipe\\", "\\\\.\\pipe\\"}, {"pipe\\", "\\\\.\\pipe\\"}};
  wch t[600]; u32 n = 0; plain(a->name, t, 600);
  const wch *s = t;
  if (a->root) { n = GetFinalPathNameByHandleW(a->root, b, cap, 0); if (n >= cap) n = 0; if (n > 4 && b[2] == '?') { for (u32 i = 4; i <= n; i++) b[i - 4] = b[i]; n -= 4; } if (n && *s && b[n - 1] != '\\') b[n++] = '\\'; }
  else for (u32 i = 0; i < countof(H); i++) { int k = heads(t, H[i][0]); if (k) { s += k; for (const char *q = H[i][1]; *q; q++) b[n++] = *q; break; } }
  while (*s && n < cap - 1) b[n++] = *s++;
  b[n] = 0;
  return b;
}
static wch *base_name(const Attr *a, wch *b, u32 cap) { if (!a || !a->name) return NULL; wch *p = plain(a->name, b, cap), *t = p; for (; *p; p++) if (*p == '\\') t = p + 1; return t; }
static wch *obj_name(const void *a, wch *b) { return base_name(a, b, 300); }

u32 API LdrLoadDll(const wch *path, u32 *flags, const Str *n, uptr *m) { wch b[300]; *m = LoadLibraryExW(plain(n, b, 300), 0, 0); return *m ? 0 : 0xC0000135; }
u32 API LdrUnloadDll(u32 m) { return FreeLibrary(m) ? 0 : 0xC0000135; }
u32 API LdrGetDllHandle(const wch *path, u32 *flags, const Str *n, uptr *m) { wch b[300]; *m = GetModuleHandleW(plain(n, b, 300)); return *m ? 0 : 0xC0000135; }

u32 API NtQuerySystemTime(u64 *t) { GetSystemTimeAsFileTime(t); return 0; }
u32 API RtlSystemTimeToLocalTime(const u64 *a, u64 *b) { FileTimeToLocalFileTime(a, b); return 0; }
// 두 쪽의 날짜 칸은 순서가 다르다: 년 월 일 시 분 초 ms 요일 ↔ 년 월 요일 일 시 분 초 ms
void API RtlTimeToTimeFields(const u64 *t, u16 *o) { u16 s[8]; FileTimeToSystemTime(t, s); o[0] = s[0]; o[1] = s[1]; for (int i = 2; i < 7; i++) o[i] = s[i + 1]; o[7] = s[2]; }
int API RtlTimeFieldsToTime(const u16 *f, u64 *t) { u16 s[8] = {f[0], f[1], 0, f[2], f[3], f[4], f[5], f[6]}; return SystemTimeToFileTime(s, t); }

u32 API NtCreateMutant(uptr *h, u32 acc, const Attr *a, u8 own) { wch b[300]; *h = CreateMutexW(NULL, own, base_name(a, b, 300)); return !*h ? fail() : GetLastError() == 183 ? 0x40000000 : 0; }
u32 API NtReleaseMutant(u32 h, int *was) { if (was) *was = 0; return ReleaseMutex(h) ? 0 : fail(); }
u32 API NtOpenEvent(uptr *h, u32 acc, const Attr *a) { wch b[300]; *h = OpenEventW(acc, 0, base_name(a, b, 300)); return *h ? 0 : 0xC0000034; }
u32 API NtTerminateProcess(u32 h, u32 code) { return TerminateProcess(h ? h : ~0u, code) ? 0 : fail(); }
u32 API NtTerminateThread(u32 h, u32 code) { if (!h || h == (u32)-2) ExitThread(code); return TerminateThread(h, code) ? 0 : fail(); }
u32 API NtSetInformationProcess(u32 h, u32 k, void *p, u32 n) { return 0; }
u32 API RtlAdjustPrivilege(u32 k, u8 on, u8 thread, u8 *was) { if (was) *was = 0; return 0xC0000061; } // 관리자 권한은 없다
u32 API RtlSetEnvironmentVariable(void **env, const Str *n, const Str *v) { wch a[300], b[1024]; if (env) return BAD_PARAM; return SetEnvironmentVariableW(plain(n, a, 300), v ? plain(v, b, 1024) : NULL) ? 0 : fail(); }
u32 API RtlCreateUserThread(u32 p, void *sd, u8 wait, uptr z, uptr *top, uptr *low, void *f, void *arg, uptr *h, uptr *id) { u32 i, t; if (p != ~0u) return 0xC0000022; t = CreateThread(NULL, 0, f, arg, wait ? 4 : 0, &i); if (!t) return fail(); if (h) *h = t; else CloseHandle(t); if (id) { id[0] = 0; id[1] = i; } return 0; }

// ---- 파일 ----

static u32 lost(void) { switch (GetLastError()) { case 2: return 0xC0000034; case 3: return 0xC000003A; case 80: case 183: return 0xC0000035; case 32: return 0xC0000043; } return fail(); }
u32 API NtCreateFile(uptr *h, u32 acc, const Attr *a, Io *io, u64 *size, u32 attr, u32 share, u32 how, u32 opt, void *ea, u32 en) {
  static const u8 HOW[] = {2, 3, 1, 4, 5, 2}; // 덮어쓰기, 열기, 새로, 열거나 새로, 비우기, 덮거나 새로
  wch b[600]; if (how > 5 || !a || !a->name) return BAD_PARAM;
  if (!(acc & 0xf0000000)) acc |= (acc & 1 ? 0x80000000 : 0) | (acc & 6 ? 0x40000000 : 0);
  u32 f = CreateFileW(file_name(a, b, 600), acc, share, NULL, HOW[how], (attr ? attr : 0x80) | (opt & 1 || opt & 0x4000 ? 0x2000000 : 0), 0);
  u32 e = f == ~0u ? lost() : 0;
  if (!e) *h = f;
  if (io) { io->status = e; io->info = e ? 0 : how == 2 || (how == 3 && GetLastError() != 183) ? 2 : 1; }
  return e;
}
u32 API NtOpenFile(uptr *h, u32 acc, const Attr *a, Io *io, u32 share, u32 opt) { return NtCreateFile(h, acc, a, io, NULL, 0, share, 1, opt, NULL, 0); }
u32 API NtDeleteFile(const Attr *a) { wch b[600]; return DeleteFileW(file_name(a, b, 600)) ? 0 : lost(); }
u32 API NtFlushBuffersFile(u32 h, Io *io) { FlushFileBuffers(h); io->status = io->info = 0; return 0; }
u32 API NtCancelIoFile(u32 h, Io *io) { io->status = io->info = 0; return 0; }
// 디스크를 직접 다루는 명령은 받지 않는다(STATUS_INVALID_DEVICE_REQUEST)
u32 API NtDeviceIoControlFile(u32 h, u32 ev, void *apc, void *arg, Io *io, u32 code, void *in, u32 n, void *out, u32 cap) { io->info = 0; return io->status = 0xC0000010; }
u32 API NtFsControlFile(u32 h, u32 ev, void *apc, void *arg, Io *io, u32 code, void *in, u32 n, void *out, u32 cap) { io->info = 0; return io->status = 0xC0000010; }
u32 API NtQueryInformationFile(u32 h, Io *io, u32 *o, u32 cap, u32 kind) {
  u32 b[13], n = 0; i64 at = 0;
  if (!GetFileInformationByHandle(h, b)) return BAD_HANDLE;
  if (kind == 4 && cap >= 40) { memcpy(o, b + 1, 24); memcpy(o + 6, b + 5, 8); o[8] = b[0]; o[9] = 0; n = 40; } // 시각 넷과 속성
  else if (kind == 5 && cap >= 24) { o[0] = b[9] + 4095 & ~4095; o[1] = b[8]; o[2] = b[9]; o[3] = b[8]; o[4] = 1; o[5] = b[0] >> 4 & 1 ? 0x100 : 0; n = 24; } // 크기
  else if (kind == 14 && cap >= 8) { SetFilePointerEx(h, 0, &at, 1); *(i64 *)o = at; n = 8; } // 읽는 자리
  else if (kind == 6 && cap >= 8) { o[0] = b[12]; o[1] = b[11]; n = 8; }
  if (io) { io->status = n ? 0 : 0xC0000003; io->info = n; }
  return n ? 0 : 0xC0000003;
}
u32 API NtQueryVolumeInformationFile(u32 h, Io *io, u32 *o, u32 cap, u32 kind) {
  u32 n = 0;
  if (kind == 4 && cap >= 8) { o[0] = 7; o[1] = 0x20; n = 8; } // 하드디스크
  if (io) { io->status = n ? 0 : 0xC0000003; io->info = n; }
  return n ? 0 : 0xC0000003;
}
u32 API NtDisplayString(const Str *s) { return 0xC0000061; } // 부팅 중의 파란 화면에 쓰는 것
u32 API RtlFindMessage(u32 m, u32 kind, u32 lang, u32 id, void **o) { return 0xC0000109; } // 그 번호의 글이 없다

#ifndef _WIN64
// ---- 컴파일러가 64비트 셈을 맡기는 함수들 ----

i64 API _allmul(i64 a, i64 b) { return a * b; }
i64 API _alldiv(i64 a, i64 b) { return a / b; }
i64 API _allrem(i64 a, i64 b) { return a % b; }
u64 API _aulldiv(u64 a, u64 b) { return a / b; }
u64 API _aullrem(u64 a, u64 b) { return a % b; }
// 아래 둘은 몫을 edx:eax, 나머지를 ebx:ecx로 돌려준다. C로는 적을 수 없는 약속이다
u64 STD dv_u(u64 a, u64 b, u64 *r) { *r = a % b; return a / b; }
i64 STD dv_i(i64 a, i64 b, i64 *r) { *r = a % b; return a / b; }
#define DVRM(name, f) __asm__(".globl _" name "\n_" name ":\n sub $8,%esp\n mov %esp,%eax\n push %eax\n pushl 28(%esp)\n pushl 28(%esp)\n pushl 28(%esp)\n pushl 28(%esp)\n call _" f "@20\n pop %ecx\n pop %ebx\n ret $16\n"); __asm__(".section .drectve\n .ascii \" -export:" name "\"\n .text\n");
DVRM("_aulldvrm", "dv_u")
DVRM("_alldvrm", "dv_i")
#endif

// ---- 열쇠가 달린 이벤트 ----
// 기다리는 쪽과 깨우는 쪽이 같은 열쇠로 만나야 둘 다 지나간다. 먼저 온 쪽이 줄에 서고, 나중에 온 쪽이 그를 깨운다.
typedef struct Meet { struct Meet *next; u32 h, wake, side; uptr key; } Meet;
static Meet *meets;
static u32 meets_lock;
static u32 meet(u32 h, uptr key, u32 side, const i64 *t) {
  // 이 자물쇠를 쥔 동안에는 기다리는 일이 없어 잠깐 돌며 기다려도 된다
  while (__sync_lock_test_and_set(&meets_lock, 1)) Sleep(0);
  for (Meet **p = &meets; *p; p = &(*p)->next) if ((*p)->h == h && (*p)->key == key && (*p)->side != side) { Meet *m = *p; *p = m->next; m->h = 0; SetEvent(m->wake); __sync_lock_release(&meets_lock); return 0; }
  Meet me = {NULL, h, CreateEventW(NULL, 0, 0, NULL), side, key}, **p = &meets;
  while (*p) p = &(*p)->next;
  *p = &me;
  __sync_lock_release(&meets_lock);
  u32 r = NtWaitForSingleObject(me.wake, 0, t);
  while (__sync_lock_test_and_set(&meets_lock, 1)) Sleep(0);
  // 시간이 다 된 사이에 만났으면 만난 것이다
  if (!me.h) r = 0; else for (p = &meets; *p; p = &(*p)->next) if (*p == &me) { *p = me.next; break; }
  __sync_lock_release(&meets_lock);
  CloseHandle(me.wake);
  return r;
}
u32 API NtCreateKeyedEvent(uptr *h, u32 acc, const Attr *a, u32 flags) { wch b[300]; if (flags) return 0xc00000f3; *h = CreateEventW(NULL, 1, 0, base_name(a, b, 300)); return *h ? 0 : fail(); }
u32 API NtOpenKeyedEvent(uptr *h, u32 acc, const Attr *a) { return NtCreateKeyedEvent(h, acc, a, 0); }
u32 API NtWaitForKeyedEvent(u32 h, uptr key, u8 alert, const i64 *t) { return key & 1 ? 0xc00000f0 : meet(h, key, 0, t); }
u32 API NtReleaseKeyedEvent(u32 h, uptr key, u8 alert, const i64 *t) { return key & 1 ? 0xc00000f0 : meet(h, key, 1, t); }

// from kernel32.dll
int K GetLogicalProcessorInformationEx(u32, void *, u32 *);
u16 K GlobalAddAtomW(const wch *);
u32 API NtQuerySystemInformationEx(u32 what, const u32 *in, u32 size, void *to, u32 cap, u32 *need) {
  if (!in || size < 4) return 0xc000000d;
  if (what != 0x6b) return 0xc0000003;
  u32 n = cap;
  int ok = GetLogicalProcessorInformationEx(*in, to, &n);
  if (need) *need = n;
  return ok ? 0 : 0xc0000004;
}
u32 API NtAddAtom(const wch *s, u32 size, u16 *out) {
  wch t[256]; u32 n = size / 2;
  if (n > 255) return 0xc000000d;
  memcpy(t, s, 2 * n); t[n] = 0;
  u16 a = GlobalAddAtomW(t);
  if (out) *out = a;
  return a ? 0 : 0xc0000017;
}
// from kernel32.dll
int K QueryPerformanceFrequency(u64 *);
int API RtlQueryPerformanceFrequency(u64 *n) { return QueryPerformanceFrequency(n); }
int API RtlQueryPerformanceCounter(u64 *n) { return QueryPerformanceCounter(n); }
/** 길이는 모두 바이트로 센다. 모자라면 필요한 바이트 수를 알려 준다. */
u32 API RtlGetFullPathName_UEx(const wch *s, u32 cap, wch *to, wch **file, u32 *n) {
  u32 k = RtlGetFullPathName_U(s, cap, to, file);
  if (n) *n = k;
  return k ? 0 : 0xc0000033;
}
