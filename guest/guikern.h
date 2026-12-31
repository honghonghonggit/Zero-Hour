// kernel32에서 가져다 쓰는 것과 작은 도우미
#pragma once
#include "win.h"
// from kernel32.dll
void *K HeapAlloc(void *, u32, u32);
void *K HeapReAlloc(void *, u32, void *, u32);
int K HeapFree(void *, u32, void *);
void K SetLastError(u32);
u32 K GetLastError(void);
u32 K GetCurrentThreadId(void);
u32 K GetCurrentProcessId(void);
void K EnterCriticalSection(void *);
void K LeaveCriticalSection(void *);
void K InitializeCriticalSection(void *);
void *K FindResourceW(u32, const wch *, const wch *);
void *K FindResourceA(u32, const char *, const char *);
void *K FindResourceExW(u32, const wch *, const wch *, u16);
void *K LoadResource(u32, void *);
u32 K SizeofResource(u32, void *);
u32 K GetModuleHandleW(const wch *);
u32 K GetProcAddress(u32, const char *);
u32 K LoadLibraryA(const char *);
u32 K LoadLibraryW(const wch *);
int K FreeLibrary(u32);
int K MultiByteToWideChar(u32, u32, const char *, int, wch *, int);
int K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, void *, void *);
u16 K GlobalAddAtomW(const wch *);
u32 K GlobalGetAtomNameW(u16, wch *, int);
u32 K WaitForMultipleObjects(u32, const uptr *, int, u32);
void *K GlobalAlloc(u32, u32);
void *K GlobalLock(void *);
int K GlobalUnlock(void *);
void *K GlobalFree(void *);
u32 K GlobalSize(void *);
int K MulDiv(int, int, int);
int K lstrcmpA(const char *, const char *);
int K lstrcmpiW(const wch *, const wch *);
int K lstrcmpW(const wch *, const wch *);
int K CompareStringW(u32, u32, const wch *, int, const wch *, int);
int K GetStringTypeW(u32, const wch *, int, u16 *);
int K LCMapStringW(u32, u32, const wch *, int, wch *, int);
u32 K CreateFileW(const wch *, u32, u32, void *, u32, u32, u32);
int K ReadFile(u32, void *, u32, u32 *, void *);
int K WriteFile(u32, const void *, u32, u32 *, void *);
int K CloseHandle(u32);
u32 K GetFileSize(u32, u32 *);
u32 K GetFileAttributesW(const wch *);
u32 K FindFirstFileW(const wch *, void *);
int K FindNextFileW(u32, void *);
int K FindClose(u32);
u32 K GetFullPathNameW(const wch *, u32, wch *, wch **);
u32 K GetCurrentDirectoryW(u32, wch *);
int K SetCurrentDirectoryW(const wch *);
void K Sleep(u32);
u32 K GetTickCount(void);
void K GetLocalTime(u16 *);
int K GetDateFormatW(u32, u32, const void *, const wch *, wch *, int); int K GetTimeFormatW(u32, u32, const void *, const wch *, wch *, int);

static void *alloc(u32 n) { return HeapAlloc(NULL, 8, n); }
static void release(void *p) { if (p) HeapFree(NULL, 0, p); }
static void *resize(void *p, u32 n) { return p ? HeapReAlloc(NULL, 8, p, n) : alloc(n); }
static u32 lenw(const wch *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 lena(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static wch low(wch c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int same(const wch *a, const wch *b) { while (*a && low(*a) == low(*b)) a++, b++; return low(*a) == low(*b); }
static wch *copy_of(const wch *s) { u32 n = lenw(s) + 1; wch *p = alloc(2 * n); memcpy(p, s, 2 * n); return p; }
static void put_text(wch *d, const wch *s, int cap) { int i = 0; if (cap <= 0) return; for (; s && s[i] && i < cap - 1; i++) d[i] = s[i]; d[i] = 0; }
static wch *wide(const char *s) { if (!s) return NULL; int n = MultiByteToWideChar(0, 0, s, -1, NULL, 0); wch *w = alloc(2 * n + 2); MultiByteToWideChar(0, 0, s, -1, w, n); return w; }
static char *narrow(const wch *s) { if (!s) return NULL; int n = WideCharToMultiByte(0, 0, s, -1, NULL, 0, NULL, NULL); char *w = alloc(n + 2); WideCharToMultiByte(0, 0, s, -1, w, n, NULL, NULL); return w; }
#define IS_ID(p) (!((u32)(p) >> 16))
/** 이름일 수도 번호일 수도 있는 것 */
static wch *wide_id(const char *s) { return IS_ID(s) ? (wch *)s : wide(s); }
static void free_id(void *p) { if (!IS_ID(p)) release(p); }
