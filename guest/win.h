// 가짜 PC 안에서 도는 DLL들이 함께 쓰는 정의. 윈도우 헤더 대신 필요한 것만 적는다.
#pragma once
typedef unsigned char u8;
typedef signed char i8;
typedef unsigned short wch;
typedef unsigned short u16;
typedef short i16;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long i64;
typedef __builtin_va_list va_list;
#define va_arg __builtin_va_arg
#define va_start __builtin_va_start
#define va_end __builtin_va_end
#define STD __stdcall
#define K __declspec(dllimport) __stdcall
#define X __declspec(dllexport)
#define API __declspec(dllexport) __stdcall
#ifndef NULL
#define NULL ((void *)0)
#endif
#define countof(a) (sizeof(a) / sizeof *(a))
#define NOINLINE __attribute__((noinline))

typedef struct { u32 code, flags; void *next; void *addr; u32 n; u32 info[15]; } Rec;
typedef struct {
  u32 flags, dr[6];
  struct { u32 cw, sw, tag, eo, es, dofs, ds; u8 regs[80]; u32 cr0; } fpu;
  u32 gs, fs, es, ds, edi, esi, ebx, edx, ecx, eax, ebp, eip, cs, efl, esp, ss;
  u8 ext[512];
} Context;
typedef struct Frame { struct Frame *prev; int (*handler)(Rec *, struct Frame *, Context *, void *); } Frame;
typedef struct { Rec *rec; Context *ctx; } Ptrs;

static inline u32 fs_get(u32 o) { u32 v; __asm__("movl %%fs:(%1),%0" : "=r"(v) : "r"(o)); return v; }
static inline void fs_set(u32 o, u32 v) { __asm__ volatile("movl %1,%%fs:(%0)" : : "r"(o), "r"(v) : "memory"); }

// 컴파일러가 구조체를 옮기고 지울 때 부르는 함수. DLL마다 자기 것을 가진다.
#ifndef NO_MEM
void *memcpy(void *d, const void *s, u32 n) {
  void *r = d;
  __asm__ volatile("mov %%ecx,%%eax\n shr $2,%%ecx\n rep movsl\n mov %%eax,%%ecx\n and $3,%%ecx\n rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "eax", "memory");
  return r;
}
void *memset(void *d, int v, u32 n) {
  void *r = d;
  u32 w = (u8)v * 0x01010101u, k = n & 3;
  n >>= 2;
  __asm__ volatile("rep stosl\n mov %2,%%ecx\n rep stosb" : "+D"(d), "+c"(n) : "r"(k), "a"(w) : "memory");
  return r;
}
void *memmove(void *d, const void *s, u32 n) {
  if ((u32)d - (u32)s >= n) return memcpy(d, s, n);
  for (u8 *a = d; n--;) a[n] = ((const u8 *)s)[n];
  return d;
}
int memcmp(const void *a, const void *b, u32 n) {
  const u8 *p = a, *q = b;
  for (; n--; p++, q++) if (*p != *q) return *p < *q ? -1 : 1;
  return 0;
}
#include "ansi.h"
#endif
