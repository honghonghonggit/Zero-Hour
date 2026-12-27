// ntdll로 바로 다루는 메모리, 지도, 스레드, 레지스트리, 파일
#include <windows.h>
#include <stdio.h>
typedef struct { USHORT len, cap; void *p; } Str;
typedef struct { ULONG size; HANDLE root; Str *name; ULONG attr; void *sd, *qos; } Attr;
typedef struct { LONG st; ULONG_PTR info; } Io;
typedef struct { HANDLE pid, tid; } Cid;
static HMODULE nt;
#define F(ret, name, ...) ret (WINAPI *name)(__VA_ARGS__) = (void *)GetProcAddress(nt, #name)
static Str S[8]; static Attr T[8]; static int turn;
static Attr *N(const WCHAR *s, HANDLE root) { int i = turn++ & 7; S[i].len = 2 * lstrlenW(s); S[i].cap = S[i].len + 2; S[i].p = (void *)s; T[i] = (Attr){sizeof(Attr), root, &S[i], 0x40}; return &T[i]; }
static Str *V(const WCHAR *s) { return N(s, 0)->name; }
#define SELF ((HANDLE)-1)
static LONG (WINAPI *NtClose)(HANDLE);

static void memory(void) {
  F(LONG, NtAllocateVirtualMemory, HANDLE, void **, ULONG, SIZE_T *, ULONG, ULONG); F(LONG, NtFreeVirtualMemory, HANDLE, void **, SIZE_T *, ULONG); F(LONG, NtProtectVirtualMemory, HANDLE, void **, SIZE_T *, ULONG, ULONG *);
  F(LONG, NtWriteVirtualMemory, HANDLE, void *, const void *, SIZE_T, SIZE_T *); F(LONG, NtReadVirtualMemory, HANDLE, void *, void *, SIZE_T, SIZE_T *); F(LONG, NtQueryVirtualMemory, HANDLE, void *, int, void *, SIZE_T, SIZE_T *);
  char *p = 0; void *q; SIZE_T n = 5000, g; ULONG old; char b[8] = {0}; MEMORY_BASIC_INFORMATION m;
  long r = NtAllocateVirtualMemory(SELF, (void **)&p, 0, &n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); printf("alloc %lx %lu %d\n", r, n, p != 0);
  r = NtWriteVirtualMemory(SELF, p + 10, "abcdef", 7, &g); printf("write %lx %lu", r, g); r = NtReadVirtualMemory(SELF, p + 10, b, 7, &g); printf(" read %lx %lu %s\n", r, g, b);
  q = p + 100; n = 10; r = NtProtectVirtualMemory(SELF, &q, &n, PAGE_EXECUTE_READ, &old); printf("protect %lx %lu %lx %d\n", r, n, old, q == p);
  r = NtQueryVirtualMemory(SELF, p + 5000, 0, &m, sizeof m, &g); printf("query %lx %lu %lx %lx %lx %d\n", r, m.RegionSize, m.State, m.Protect, g, m.AllocationBase == p);
  q = p; n = 0; r = NtFreeVirtualMemory(SELF, &q, &n, MEM_RELEASE); printf("free %lx %lu\n", r, n); r = NtFreeVirtualMemory(SELF, &q, &n, MEM_RELEASE); printf("again %lx\n", r);
  r = NtReadVirtualMemory(SELF, (void *)16, b, 4, &g); printf("bad %d %lu\n", r < 0, g);
  n = 0; r = NtAllocateVirtualMemory(SELF, &q, 0, &n, MEM_COMMIT, PAGE_READWRITE); printf("zero %lx\n", r);
}
static void sections(void) {
  F(LONG, NtCreateSection, HANDLE *, ULONG, Attr *, LARGE_INTEGER *, ULONG, ULONG, HANDLE); F(LONG, NtMapViewOfSection, HANDLE, HANDLE, void **, ULONG, SIZE_T, LARGE_INTEGER *, SIZE_T *, int, ULONG, ULONG); F(LONG, NtUnmapViewOfSection, HANDLE, void *); F(LONG, NtOpenSection, HANDLE *, ULONG, Attr *);
  HANDLE h, k; LARGE_INTEGER z = {.QuadPart = 6000}; char *a = 0, *b = 0; SIZE_T n = 0;
  long r = NtCreateSection(&h, SECTION_ALL_ACCESS, 0, &z, PAGE_READWRITE, SEC_COMMIT, 0); printf("section %lx", r);
  r = NtMapViewOfSection(h, SELF, (void **)&a, 0, 0, 0, &n, 2, 0, PAGE_READWRITE); printf(" map %lx %lu", r, n); n = 0; r = NtMapViewOfSection(h, SELF, (void **)&b, 0, 0, 0, &n, 2, 0, PAGE_READWRITE); strcpy(a, "same"); printf(" %lx %s\n", r, b);
  printf("unmap %lx", NtUnmapViewOfSection(SELF, a)); if (b != a) NtUnmapViewOfSection(SELF, b); else NtUnmapViewOfSection(SELF, b); printf(" %lx\n", NtUnmapViewOfSection(SELF, (void *)0x10000)); NtClose(h);
  r = NtCreateSection(&h, SECTION_ALL_ACCESS, 0, 0, PAGE_READWRITE, SEC_COMMIT, 0); printf("none %lx\n", r);
  WCHAR me[300]; GetModuleFileNameW(0, me, 300); HANDLE f = CreateFileW(me, GENERIC_READ | GENERIC_EXECUTE, 1, 0, 3, 0, 0);
  r = NtCreateSection(&h, SECTION_ALL_ACCESS, 0, 0, PAGE_EXECUTE_READ, SEC_IMAGE, f); a = 0; n = 0; printf("image %lx", r); r = NtMapViewOfSection(h, SELF, (void **)&a, 0, 0, 0, &n, 2, 0, PAGE_READONLY);
  IMAGE_NT_HEADERS *nh = (void *)(a + ((IMAGE_DOS_HEADER *)a)->e_lfanew); printf(" %lx %.2s %d", r, a, n == nh->OptionalHeader.SizeOfImage); // 두 번째 사본도 구역이 제자리에
  char *me2 = (char *)GetModuleHandleW(0); IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nh); printf(" %.5s %d\n", s->Name, !memcmp(me2 + s[1].VirtualAddress + 16, a + s[1].VirtualAddress + 16, 4));
  printf("unmap %lx\n", NtUnmapViewOfSection(SELF, a)); NtClose(h); CloseHandle(f);
}
static volatile LONG hits; static HANDLE ev;
static DWORD WINAPI work(void *p) { InterlockedAdd(&hits, (int)p); return 77; }
static DWORD WINAPI nap(void *p) { SleepEx(INFINITE, 1); InterlockedAdd(&hits, 1000); return 5; }
static void WINAPI apc(void *a, void *b, void *c) { InterlockedAdd(&hits, (int)a + (int)b + (int)c); }
static void threads(void) {
  F(LONG, NtCreateThreadEx, HANDLE *, ULONG, Attr *, HANDLE, void *, void *, ULONG, SIZE_T, SIZE_T, SIZE_T, void *); F(LONG, NtResumeThread, HANDLE, ULONG *); F(LONG, NtSuspendThread, HANDLE, ULONG *); F(LONG, NtWaitForSingleObject, HANDLE, BOOLEAN, LARGE_INTEGER *); F(LONG, NtQueueApcThread, HANDLE, void *, void *, void *, void *); F(LONG, NtOpenThread, HANDLE *, ULONG, Attr *, Cid *); F(LONG, NtOpenProcess, HANDLE *, ULONG, Attr *, Cid *);
  F(LONG, NtQueryInformationThread, HANDLE, int, void *, ULONG, ULONG *); F(LONG, NtWaitForMultipleObjects, ULONG, HANDLE *, int, BOOLEAN, LARGE_INTEGER *); F(LONG, NtGetContextThread, HANDLE, CONTEXT *); F(LONG, NtDuplicateObject, HANDLE, HANDLE, HANDLE, HANDLE *, ULONG, ULONG, ULONG); F(LONG, NtQueryObject, HANDLE, int, void *, ULONG, ULONG *); F(LONG, NtYieldExecution);
  HANDLE h, k, p; ULONG was, g; struct { LONG exit; void *teb; Cid id; ULONG_PTR aff; LONG pr, base; } bi; Attr a = {sizeof a}; Cid me = {(HANDLE)GetCurrentProcessId(), 0}, no = {(HANDLE)0xfffff0, 0};
  long r = NtCreateThreadEx(&h, THREAD_ALL_ACCESS, 0, SELF, work, (void *)3, 1, 0, 0, 0, 0); printf("thread %lx %ld", r, hits); r = NtQueryInformationThread(h, 0, &bi, sizeof bi, &g); printf(" info %lx %lx %lu %d %d", r, bi.exit, g, bi.id.tid == (HANDLE)GetThreadId(h), bi.id.pid == me.pid);
  r = NtSuspendThread(h, &was); printf(" sus %lx %lu", r, was); NtResumeThread(h, &was); printf(" %lu", was); r = NtResumeThread(h, &was); printf(" res %lx %lu", r, was); printf(" wait %lx %ld", NtWaitForSingleObject(h, 0, 0), hits); NtQueryInformationThread(h, 0, &bi, sizeof bi, &g); printf(" exit %ld\n", bi.exit);
  NtClose(h);
  h = CreateThread(0, 0, nap, 0, 0, 0); Sleep(20); LARGE_INTEGER t = {.QuadPart = -100000}; printf("time %lx", NtWaitForSingleObject(h, 0, &t)); r = NtQueueApcThread(h, apc, (void *)100, (void *)20, (void *)7); printf(" apc %lx", r); NtWaitForSingleObject(h, 0, 0); printf(" %ld\n", hits);
  HANDLE two[2] = {h, ev = CreateEventA(0, 1, 0, 0)}; printf("any %lx all %lx\n", NtWaitForMultipleObjects(2, two, 1, 0, 0), NtWaitForMultipleObjects(2, two, 0, 0, &t));
  r = NtOpenProcess(&p, PROCESS_ALL_ACCESS, &a, &me); printf("open %lx", r); r = NtOpenProcess(&k, PROCESS_ALL_ACCESS, &a, &no); printf(" %lx", r); r = NtDuplicateObject(SELF, ev, p, &k, 0, 0, DUPLICATE_SAME_ACCESS); SetEvent(k); printf(" dup %lx %lx\n", r, WaitForSingleObject(ev, 0));
  WCHAR buf[200]; HANDLE ks[] = {ev, h, p}; for (int i = 0; i < 3; i++) { r = NtQueryObject(ks[i], 2, buf, sizeof buf, &g); printf("type %lx %ls; ", r, (WCHAR *)((Str *)buf)->p); } printf("%lx\n", NtQueryObject((HANDLE)0xeee0, 2, buf, sizeof buf, &g));
}
static void registry(void) {
  F(LONG, NtCreateKey, HANDLE *, ULONG, Attr *, ULONG, Str *, ULONG, ULONG *); F(LONG, NtOpenKey, HANDLE *, ULONG, Attr *); F(LONG, NtSetValueKey, HANDLE, Str *, ULONG, ULONG, const void *, ULONG); F(LONG, NtQueryValueKey, HANDLE, Str *, int, void *, ULONG, ULONG *); F(LONG, NtEnumerateValueKey, HANDLE, ULONG, int, void *, ULONG, ULONG *); F(LONG, NtEnumerateKey, HANDLE, ULONG, int, void *, ULONG, ULONG *); F(LONG, NtDeleteKey, HANDLE); F(LONG, NtDeleteValueKey, HANDLE, Str *); F(LONG, NtQueryKey, HANDLE, int, void *, ULONG, ULONG *); F(LONG, RtlOpenCurrentUser, ULONG, HANDLE *);
  HANDLE u, h, k; ULONG how, g, b[100]; long r = RtlOpenCurrentUser(KEY_ALL_ACCESS, &u); printf("user %lx", r);
  r = NtCreateKey(&h, KEY_ALL_ACCESS, N(L"Software\\ZhNtTest", u), 0, 0, 0, &how); printf(" make %lx %lu", r, how); r = NtCreateKey(&k, KEY_ALL_ACCESS, N(L"Sub", h), 0, 0, 0, &how); printf(" %lx %lu", r, how); NtClose(k); r = NtCreateKey(&k, KEY_ALL_ACCESS, N(L"Sub", h), 0, 0, 0, &how); printf(" %lx %lu\n", r, how);
  DWORD d = 0x11223344; r = NtSetValueKey(h, V(L"num"), 0, REG_DWORD, &d, 4); printf("set %lx %lx\n", r, NtSetValueKey(h, V(L"txt"), 0, REG_SZ, L"hey", 8));
  for (int i = 0; i < 3; i++) { memset(b, 0, sizeof b); r = NtQueryValueKey(h, V(L"txt"), i, b, sizeof b, &g); printf("q%d %lx %lu:", i, r, i == 1 ? 0 : g); for (int j = 0; j < (i == 1 ? 0 : 7); j++) printf(" %lx", b[j]); if (i == 1) printf(" %lx %lx %lx %.3ls %.3ls", b[1], b[3], b[4], (WCHAR *)(b + 5), (WCHAR *)((char *)b + b[2])); puts(""); }
  r = NtQueryValueKey(h, V(L"num"), 2, b, 8, &g); printf("small %lx %lu", r, g); r = NtQueryValueKey(h, V(L"num"), 2, b, 14, &g); printf(" %lx %lu", r, g); printf(" none %lx\n", NtQueryValueKey(h, V(L"zip"), 2, b, 400, &g));
  for (int i = 0; i < 3; i++) { memset(b, 0, sizeof b); r = NtEnumerateValueKey(h, i, 0, b, sizeof b, &g); printf("v%d %lx", i, r); if (!r) printf(" %ls %lu", (WCHAR *)(b + 3), b[1]); } puts("");
  memset(b, 0, sizeof b); r = NtEnumerateKey(h, 0, 0, b, sizeof b, &g); printf("k %lx %ls %lu", r, (WCHAR *)(b + 4), g); r = NtEnumerateKey(h, 1, 0, b, sizeof b, &g); printf(" %lx", r);
  memset(b, 0, sizeof b); r = NtQueryKey(h, 2, b, sizeof b, &g); printf(" full %lx %lu sub %lu %lu val %lu %lu %lu\n", r, g, b[5], b[6], b[8], b[9], b[10]);
  memset(b, 0, sizeof b); r = NtQueryKey(h, 0, b, sizeof b, &g); printf("name %lx %ls", r, (WCHAR *)(b + 4)); memset(b, 0, sizeof b); r = NtQueryKey(k, 3, b, sizeof b, &g); WCHAR *w = (WCHAR *)(b + 1); printf(" %lx %.10ls %ls\n", r, w, wcsstr(w, L"\\Software") ? wcsstr(w, L"\\Software") : L"?");
  r = NtDeleteValueKey(h, V(L"num")); printf("del %lx %lx", r, NtDeleteValueKey(h, V(L"num"))); r = NtDeleteKey(k); printf(" %lx", r); r = NtDeleteKey(h); printf(" %lx", r); r = NtOpenKey(&k, KEY_READ, N(L"Software\\ZhNtTest", u)); printf(" gone %lx\n", r);
  r = NtOpenKey(&k, KEY_READ, N(L"\\Registry\\Machine\\Software\\Microsoft\\Windows NT\\CurrentVersion", 0)); printf("hklm %lx", r); r = NtOpenKey(&k, KEY_READ, N(L"\\Registry\\Nowhere\\x", 0)); printf(" %lx %lx\n", r, NtOpenKey(&k, KEY_READ, N(L"Software", 0)));
}
static void files(void) {
  F(LONG, NtCreateFile, HANDLE *, ULONG, Attr *, Io *, LARGE_INTEGER *, ULONG, ULONG, ULONG, ULONG, void *, ULONG); F(LONG, NtWriteFile, HANDLE, HANDLE, void *, void *, Io *, const void *, ULONG, LARGE_INTEGER *, ULONG *); F(LONG, NtSetInformationFile, HANDLE, Io *, void *, ULONG, int); F(LONG, NtQueryDirectoryFile, HANDLE, HANDLE, void *, void *, Io *, void *, ULONG, int, BOOLEAN, Str *, BOOLEAN); F(LONG, NtQueryAttributesFile, Attr *, void *); F(LONG, NtQueryFullAttributesFile, Attr *, void *); F(LONG, NtQueryInformationFile, HANDLE, Io *, void *, ULONG, int);
  F(BOOLEAN, RtlDosPathNameToNtPathName_U, const WCHAR *, Str *, WCHAR **, void *);
  CreateDirectoryA("ntdir", 0); Str full; RtlDosPathNameToNtPathName_U(L"ntdir", &full, 0, 0); Attr a = {sizeof(Attr), 0, &full, 0x40}; Io io; HANDLE d, f;
  long r = NtCreateFile(&d, FILE_LIST_DIRECTORY | SYNCHRONIZE, &a, &io, 0, 0, 7, 1, 0x21, 0, 0); printf("dir %lx %lu", r, io.info);
  r = NtCreateFile(&f, GENERIC_WRITE | GENERIC_READ | DELETE | SYNCHRONIZE, N(L"one.txt", d), &io, 0, 0x80, 7, 2, 0x60, 0, 0); printf(" new %lx %lu", r, io.info); HANDLE x; r = NtCreateFile(&x, GENERIC_READ | SYNCHRONIZE, N(L"one.txt", d), &io, 0, 0x80, 7, 2, 0x60, 0, 0); printf(" twice %lx", r); r = NtCreateFile(&x, GENERIC_READ | SYNCHRONIZE, N(L"nope", d), &io, 0, 0x80, 7, 1, 0x60, 0, 0); printf(" nope %lx\n", r);
  r = NtWriteFile(f, 0, 0, 0, &io, "0123456789", 10, 0, 0); printf("write %lx %lu", r, io.info); LARGE_INTEGER at = {.QuadPart = 4}; r = NtSetInformationFile(f, &io, &at, 8, 14); r |= NtSetInformationFile(f, &io, &at, 8, 20); printf(" cut %lx %lu\n", r, GetFileSize(f, 0));
  ULONG q[20]; Str fs; RtlDosPathNameToNtPathName_U(L"ntdir\\one.txt", &fs, 0, 0); Attr fq = {sizeof(Attr), 0, &fs, 0x40}; r = NtQueryFullAttributesFile(&fq, q); printf("full %lx %lu %lx", r, q[10], q[12] & ~0x2000); r = NtQueryAttributesFile(N(L"zip", d), q); printf(" %lx\n", r);
  CloseHandle(CreateFileA("ntdir\\two.log", GENERIC_WRITE, 0, 0, 2, 0, 0)); CreateDirectoryA("ntdir\\sub", 0);
  BYTE b[2000]; int c = 0; for (int again = 1;; again = 0) { r = NtQueryDirectoryFile(d, 0, 0, 0, &io, b, sizeof b, 3, 1, V(L"*"), again); if (r) break; WCHAR n[100] = {0}; memcpy(n, b + 94, *(ULONG *)(b + 60)); if (n[0] != '.') printf("[%ls %lu %d] ", n, *(ULONG *)(b + 40), *(ULONG *)(b + 56) >> 4 & 1), c++; } printf("%lx %d\n", r, c);
  r = NtQueryDirectoryFile(d, 0, 0, 0, &io, b, sizeof b, 1, 0, V(L"*.txt"), 1); printf("mask %lx %lu %.7ls", r, io.info, (WCHAR *)(b + 64)); r = NtQueryDirectoryFile(d, 0, 0, 0, &io, b, sizeof b, 1, 0, 0, 0); printf(" %lx\n", r);
  struct { ULONG over; HANDLE root; ULONG n; WCHAR s[300]; } rn = {0}; RtlDosPathNameToNtPathName_U(L"ntdir\\new.txt", &fs, 0, 0); memcpy(rn.s, fs.p, rn.n = fs.len); r = NtSetInformationFile(f, &io, &rn, sizeof rn, 10); printf("rename %lx %d %d", r, GetFileAttributesA("ntdir\\new.txt") != -1, GetFileAttributesA("ntdir\\one.txt") != -1); RtlDosPathNameToNtPathName_U(L"ntdir\\two.log", &fs, 0, 0); memcpy(rn.s, fs.p, rn.n = fs.len); r = NtSetInformationFile(f, &io, &rn, sizeof rn, 10); printf(" %lx", r);
  BOOLEAN on = 1; r = NtSetInformationFile(f, &io, &on, 1, 13); printf(" del %lx", r); CloseHandle(f); printf(" %d\n", GetFileAttributesA("ntdir\\new.txt") != -1);
  DeleteFileA("ntdir\\two.log"); RemoveDirectoryA("ntdir\\sub"); CloseHandle(d); RemoveDirectoryA("ntdir");
}
static void names(void) {
  F(LONG, NtOpenDirectoryObject, HANDLE *, ULONG, Attr *); F(LONG, NtOpenSymbolicLinkObject, HANDLE *, ULONG, Attr *); F(LONG, NtQuerySymbolicLinkObject, HANDLE, Str *, ULONG *); F(LONG, NtCreateEvent, HANDLE *, ULONG, Attr *, int, BOOLEAN); F(LONG, NtOpenEvent, HANDLE *, ULONG, Attr *); F(LONG, NtQueryEvent, HANDLE, int, void *, ULONG, ULONG *); F(LONG, NtCreateMutant, HANDLE *, ULONG, Attr *, BOOLEAN); F(LONG, NtOpenMutant, HANDLE *, ULONG, Attr *);
  HANDLE d, h, k; ULONG q[2]; long r = NtOpenDirectoryObject(&d, 3, N(L"\\BaseNamedObjects", 0)); printf("dir %lx %lx\n", r, NtOpenDirectoryObject(&h, 3, N(L"\\Zip", 0)));
  h = CreateEventA(0, 1, 1, "ZhEv"); r = NtOpenEvent(&k, EVENT_ALL_ACCESS, N(L"ZhNo", d)); printf("ev %lx", r); r = NtCreateEvent(&k, EVENT_ALL_ACCESS, 0, 1, 0); NtQueryEvent(k, 0, q, 8, 0); printf(" %lx %lu %lu", r, q[0], q[1]); SetEvent(k); NtQueryEvent(k, 0, q, 8, 0); printf(" %lu\n", q[1]);
}
int main(void) { nt = GetModuleHandleA("ntdll.dll"); NtClose = (void *)GetProcAddress(nt, "NtClose"); memory(); sections(); threads(); registry(); files(); names(); }
