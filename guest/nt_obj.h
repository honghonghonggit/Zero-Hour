// 커널 물건의 이름 나무, 손잡이에 묻기, 시계, 여럿 기다리기, 권한
#pragma once
int K ZhHandle(u32, wch *, wch *, u32 *);
int K DuplicateHandle(u32, u32, u32, uptr *, u32, int, u32);
u32 K WaitForMultipleObjectsEx(u32, const uptr *, int, u32, int);
u32 K SignalObjectAndWait(u32, u32, u32, int);
u32 K CreateWaitableTimerW(void *, int, const wch *);
int K SetWaitableTimer(u32, const i64 *, u32, void *, void *, int);
int K CancelWaitableTimer(u32);
u32 K OpenSemaphoreW(u32, int, const wch *);
u32 K OpenMutexW(u32, int, const wch *);
u32 K CreateIoCompletionPort(u32, u32, uptr, u32);
int K PostQueuedCompletionStatus(u32, u32, uptr, void *);
int K GetQueuedCompletionStatus(u32, u32 *, uptr *, void **, u32);
u32 K GetTickCount(void);
u32 K GetUserDefaultLCID(void);
u32 K GetCurrentProcessId(void);
static void *far(const wch *dll, const char *name) { u32 m = LoadLibraryExW(dll, 0, 0); return m ? (void *)GetProcAddress(m, name) : NULL; }

// ---- 손잡이에 묻기 ----

static u32 put_str(Str *o, const wch *s, u32 cap, u32 *got) { // {길이, 주소} 뒤에 글자를 붙인다
  u32 n = 2 * lenw(s), need = sizeof *o + (n ? n + 2 : 0);
  if (got) *got = need;
  if (cap < need) return cap < sizeof *o ? 0xC0000004 : 0x80000005;
  o->len = n; o->cap = n ? n + 2 : 0; o->p = n ? o + 1 : NULL;
  if (n) memcpy(o + 1, s, n + 2);
  return 0;
}
u32 API NtQueryObject(u32 h, u32 kind, u32 *o, u32 cap, u32 *got) {
  wch ty[32], name[600]; u32 n;
  if (kind == 3) return 0xC0000003;
  if (!ZhHandle(h, ty, name, &n)) return BAD_HANDLE;
  if (kind == 0) {
    if (cap < 56) { if (got) *got = 56; return 0xC0000004; }
    memset(o, 0, 56); o[1] = 0x1f0003; o[2] = n; o[3] = n + 1; o[7] = name[0] ? 2 * lenw(name) + 10 : 0; o[8] = 2 * lenw(ty) + 98;
    if (got) *got = 56;
    return 0;
  }
  if (kind == 1) return put_str((Str *)o, name, cap, got);
  if (kind == 2) { // 종류 이름 뒤에 통계 88바이트가 있다
    enum { ALL = sizeof(Str) + 88 }; Str *t = (Str *)o;
    u32 z = 2 * lenw(ty) + 2, need = ALL + (z + 3 & ~3);
    if (got) *got = need;
    if (cap < need) return 0xC0000004;
    memset(o, 0, ALL); t->len = z - 2; t->cap = z; t->p = (u8 *)o + ALL; memcpy(t->p, ty, z);
    return 0;
  }
  if (kind == 4) { if (cap < 2) return 0xC0000004; *(u16 *)o = 0; if (got) *got = 2; return 0; }
  return 0xC0000003;
}
u32 API NtSetInformationObject(u32 h, u32 kind, void *p, u32 n) { return 0; }
u32 API NtMakeTemporaryObject(u32 h) { return 0; }
u32 API NtMakePermanentObject(u32 h) { return 0xC0000061; }
u32 API NtDuplicateObject(u32 sp, u32 h, u32 dp, uptr *o, u32 acc, u32 attr, u32 opt) { uptr n = 0; int ok = DuplicateHandle(sp, h, dp ? dp : ~0u, &n, acc, attr & 2 ? 1 : 0, opt & 3); if (o) *o = n; return ok ? 0 : BAD_HANDLE; }
u32 API NtCompareObjects(u32 a, u32 b) { return a == b ? 0 : 0xC00001AC; }

// ---- 이름 나무. 폴더와 바로가기 몇 개만 있는 것으로 답한다 ----

typedef struct { u32 h; const wch *to; } Link;
static Link links[16];
static int same(const Str *s, const wch *t) { const wch *p = s->p; u32 n = s->len / 2; while (n && p[n - 1] == '\\' && n > 1) n--; if (n != lenw(t)) return 0; for (u32 i = 0; i < n; i++) if (up(p[i]) != up(t[i])) return 0; return 1; }
u32 API NtOpenDirectoryObject(uptr *h, u32 acc, const Attr *a) {
  static const wch *const DIRS[] = {L"\\", L"\\??", L"\\GLOBAL??", L"\\Device", L"\\Driver", L"\\KnownDlls", L"\\BaseNamedObjects", L"\\Sessions\\1\\BaseNamedObjects", L"\\ObjectTypes", L"\\RPC Control"};
  if (!a || !a->name) return BAD_PARAM;
  for (u32 i = 0; i < countof(DIRS); i++) if (same(a->name, DIRS[i])) return (*h = CreateEventW(NULL, 1, 0, NULL)) ? 0 : fail();
  return 0xC0000034;
}
// 새 폴더는 이름만 받아 두고 손잡이를 준다. 그 안의 물건은 마지막 이름으로 찾으므로 폴더가 없어도 찾아진다
u32 API NtCreateDirectoryObject(uptr *h, u32 acc, const Attr *a) { return (*h = CreateEventW(NULL, 1, 0, NULL)) ? 0 : fail(); }
u32 API NtQueryDirectoryObject(u32 h, u32 *o, u32 cap, u8 one, u8 again, u32 *at, u32 *got) { if (got) *got = 0; return 0x8000001A; }
u32 API NtOpenSymbolicLinkObject(uptr *h, u32 acc, const Attr *a) {
  static const wch *const L[][2] = {{L"\\??\\C:", L"\\Device\\HarddiskVolume1"}, {L"\\GLOBAL??\\C:", L"\\Device\\HarddiskVolume1"}, {L"\\DosDevices\\C:", L"\\Device\\HarddiskVolume1"}, {L"C:", L"\\Device\\HarddiskVolume1"}, {L"\\KnownDlls\\KnownDllPath", L"C:\\Windows\\system32"}, {L"KnownDllPath", L"C:\\Windows\\system32"}, {L"\\SystemRoot", L"\\Device\\HarddiskVolume1\\Windows"}, {L"\\DosDevices", L"\\??"}};
  if (!a || !a->name) return BAD_PARAM;
  for (u32 i = 0; i < countof(L); i++) if (same(a->name, L[i][0])) {
    static u32 next; Link *l = links + next++ % countof(links);
    if (!(*h = CreateEventW(NULL, 1, 0, NULL))) return fail();
    l->h = *h; l->to = L[i][1];
    return 0;
  }
  return 0xC0000034;
}
u32 API NtQuerySymbolicLinkObject(u32 h, Str *o, u32 *n) {
  for (u32 i = countof(links); i--;) if (links[i].to && links[i].h == h) {
    u32 z = 2 * lenw(links[i].to);
    if (n) *n = z + 2;
    if (o->cap < z) return TOO_SMALL;
    memcpy(o->p, links[i].to, z); o->len = z; if (o->cap > z + 1) ((wch *)o->p)[z / 2] = 0;
    return 0;
  }
  return BAD_HANDLE;
}
u32 API NtCreateSymbolicLinkObject(uptr *h, u32 acc, const Attr *a, const Str *to) { return 0xC0000022; }

// ---- 신호, 시계, 완료 창구 ----

u32 API NtOpenMutant(uptr *h, u32 acc, const Attr *a) { wch b[300]; *h = OpenMutexW(acc, 0, base_name(a, b, 300)); return *h ? 0 : 0xC0000034; }
u32 API NtOpenSemaphore(uptr *h, u32 acc, const Attr *a) { wch b[300]; *h = OpenSemaphoreW(acc, 0, base_name(a, b, 300)); return *h ? 0 : 0xC0000034; }
u32 API NtPulseEvent(u32 h, int *was) { if (!SetEvent(h)) return fail(); ResetEvent(h); return 0; }
int K ZhPeek(u32, u32 *);
static u32 peek(u32 h, u32 kind, u32 *o, u32 cap, u32 *got) { if (kind || cap < 8) return kind ? 0xC0000003 : 0xC0000004; if (!ZhPeek(h, o)) return BAD_HANDLE; if (got) *got = 8; return 0; }
u32 API NtQueryEvent(u32 h, u32 kind, u32 *o, u32 cap, u32 *got) { return peek(h, kind, o, cap, got); } // {자동으로 꺼지나, 켜져 있나}
u32 API NtQuerySemaphore(u32 h, u32 kind, u32 *o, u32 cap, u32 *got) { return peek(h, kind, o, cap, got); } // {남은 수, 최대}
u32 API NtQueryMutant(u32 h, u32 kind, u32 *o, u32 cap, u32 *got) { return peek(h, kind, o, cap, got); } // {남은 수, 내 것인가}
u32 API NtCreateTimer(uptr *h, u32 acc, const Attr *a, u32 kind) { wch b[300]; *h = CreateWaitableTimerW(NULL, !kind, base_name(a, b, 300)); return *h ? 0 : fail(); }
u32 API NtSetTimer(u32 h, const i64 *due, void *apc, void *arg, u8 wake, u32 every, u8 *was) { if (was) *was = 0; return SetWaitableTimer(h, due, every, apc, arg, wake) ? 0 : fail(); }
u32 API NtCancelTimer(u32 h, u8 *was) { if (was) *was = 0; return CancelWaitableTimer(h) ? 0 : fail(); }
u32 API NtWaitForMultipleObjects(u32 n, const uptr *h, u32 any, u8 alert, const i64 *t) { u32 r = WaitForMultipleObjectsEx(n, h, !any, span(t), alert); return r == ~0u ? fail() : r; }
u32 API NtSignalAndWaitForSingleObject(u32 a, u32 b, u8 alert, const i64 *t) { u32 r = SignalObjectAndWait(a, b, span(t), alert); return r == ~0u ? fail() : r; }
u32 API NtCreateIoCompletion(uptr *h, u32 acc, const Attr *a, u32 n) { *h = CreateIoCompletionPort(~0u, 0, 0, n); return *h ? 0 : fail(); }
u32 API NtSetIoCompletion(u32 h, uptr key, void *val, u32 status, uptr n) { return PostQueuedCompletionStatus(h, n, key, val) ? 0 : fail(); }
u32 API NtRemoveIoCompletion(u32 h, uptr *key, void **val, Io *io, const i64 *t) { u32 n; if (!GetQueuedCompletionStatus(h, &n, key, val, span(t))) return GetLastError() == 258 ? 0x102 : fail(); io->status = 0; io->info = n; return 0; }

// ---- 권한. 관리자가 아니므로 큰 권한은 받지 못한다 ----

u32 API NtAdjustPrivilegesToken(u32 t, u8 off, u32 *want, u32 cap, u32 *was, u32 *got) {
  int (STD *f)(u32, int, void *, u32, void *, u32 *) = far(L"advapi32.dll", "AdjustTokenPrivileges");
  if (!f(t, off, want, cap, was, got)) return fail();
  return GetLastError() == 1300 ? 0x106 : 0;
}
u32 API NtDuplicateToken(u32 t, u32 acc, const Attr *a, u8 only, u32 kind, uptr *o) { int (STD *f)(u32, u32, void *, u32, u32, uptr *) = far(L"advapi32.dll", "DuplicateTokenEx"); return f(t, acc, NULL, 2, kind, o) ? 0 : fail(); }
u32 API NtSetSecurityObject(u32 h, u32 what, void *sd) { return 0; } // 누가 만질 수 있나를 바꾸기. 가짜 PC는 사용자가 하나뿐이라 달라질 것이 없다
u32 API NtQuerySecurityObject(u32 h, u32 what, u8 *o, u32 cap, u32 *need) { u32 (STD *f)(u32, u32, void *, u32, u32 *) = far(L"advapi32.dll", "GetKernelObjectSecurity"); return f(h, what, o, cap, need) ? 0 : fail(); }
u32 API NtPrivilegeCheck(u32 t, void *set, u8 *yes) { *yes = 0; return 0; }
u32 API NtImpersonateAnonymousToken(u32 t) { return 0xC0000022; }
u32 API NtLoadDriver(const Str *s) { return 0xC0000061; }
u32 API NtUnloadDriver(const Str *s) { return 0xC0000061; }
u32 API NtSetSystemInformation(u32 k, void *p, u32 n) { return 0xC0000061; }
u32 API NtSystemDebugControl(u32 c, void *a, u32 b, void *d, u32 e, u32 *f) { return 0xC0000354; }
u32 API NtSetDebugFilterState(u32 a, u32 b, u32 c) { return 0xC0000022; }
// 오류 창을 띄우는 커널의 길. 파란 화면을 부르는 데도 쓰이지만 그 권한은 없다
u32 API NtRaiseHardError(u32 st, u32 n, u32 mask, uptr *arg, u32 how, u32 *answer) {
  if (how == 6) return 0xC0000061;
  int (STD *box)(u32, const wch *, const wch *, u32) = far(L"user32.dll", "MessageBoxW");
  wch text[600] = L"", cap[200] = L""; u32 style = 0x10, r = 0;
  if (st == 0x50000018 && n >= 3) { plain((Str *)arg[0], text, 600); plain((Str *)arg[1], cap, 200); style = arg[2]; }
  else { static const wch H[] = L"0123456789ABCDEF"; wch *q = text; *q++ = '0'; *q++ = 'x'; for (int i = 28; i >= 0; i -= 4) *q++ = H[st >> i & 15]; *q = 0; }
  if (box) r = box(0, text, cap, style);
  static const u8 SAY[] = {0, 6, 3, 2, 7, 5, 4, 8}; // MessageBox의 답을 커널의 답 번호로
  if (answer) *answer = r < 8 ? SAY[r] : 0;
  return 0;
}

// ---- 시각과 언어 ----

u32 API NtGetTickCount(void) { return GetTickCount(); }
u32 API NtQueryTimerResolution(u32 *slow, u32 *fast, u32 *now) { *slow = 156250; *fast = 5000; *now = 156250; return 0; }
u32 API NtSetTimerResolution(u32 want, u8 set, u32 *now) { *now = 156250; return set ? 0 : 0xC0000245; }
u32 API NtQueryDefaultLocale(u8 user, u32 *o) { *o = GetUserDefaultLCID(); return 0; }
u32 API NtQueryDefaultUILanguage(u16 *o) { *o = GetUserDefaultLCID(); return 0; }
u32 API NtQueryInstallUILanguage(u16 *o) { *o = GetUserDefaultLCID(); return 0; }
u32 API NtSetSystemTime(const i64 *t, i64 *old) { return 0xC0000061; }
u32 API NtAllocateLocallyUniqueId(u64 *o) { static u64 n = 0x10000; *o = ++n; return 0; }
u32 API NtGetCurrentProcessorNumber(void) { return 0; }
u32 API NtDebugActiveProcess(u32 p, u32 d) { return 0xC0000022; }
u32 API NtRemoveProcessDebug(u32 p, u32 d) { return 0xC0000353; }
u32 API NtIsProcessInJob(u32 p, u32 j) { return 0x123; }
