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
#ifdef _WIN64
typedef unsigned long long uptr; // 주소나 손잡이 한 칸
#define PICK(a, b) (b) // 32비트와 64비트에서 자리가 다른 칸
#else
typedef unsigned int uptr;
#define PICK(a, b) (a)
#endif
typedef __PTRDIFF_TYPE__ iptr;
#define WIDE(v) ((uptr)(iptr)(int)(v)) // 부호를 살려 한 칸으로 넓힌다. 64비트에서 -1을 돌려줄 때 윗자리까지 채워야 한다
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

typedef struct { u32 code, flags; void *next; void *addr; u32 n; uptr info[15]; } Rec;
#ifdef _WIN64
typedef struct __attribute__((aligned(16))) {
  u64 home[6];
  u32 flags, mxcsr;
  u16 cs, ds, es, fs, gs, ss;
  u32 efl;
  u64 dr[6];
  union { u64 r[16]; struct { u64 rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8, r9, r10, r11, r12, r13, r14, r15; }; };
  u64 rip;
  struct { u16 cw, sw; u8 tag, r1; u16 op; u32 io; u16 is, r2; u32 dofs; u16 dsel, r3; u32 mxcsr, mask; u8 st[128], x[16][16], r4[96]; } fpu;
  u8 vec[416];
  u64 vc, dbg[5];
} Context;
#else
typedef struct {
  u32 flags, dr[6];
  struct { u32 cw, sw, tag, eo, es, dofs, ds; u8 regs[80]; u32 cr0; } fpu;
  u32 gs, fs, es, ds, edi, esi, ebx, edx, ecx, eax, ebp, eip, cs, efl, esp, ss;
  u8 ext[512];
} Context;
#endif
typedef struct Frame { struct Frame *prev; int (*handler)(Rec *, struct Frame *, Context *, void *); } Frame;
typedef struct { Rec *rec; Context *ctx; } Ptrs;

// 구조체 모양이 두 쪽에서 다른 것들. 칸의 형만 맞게 적으면 컴파일러가 자리를 잡아 준다.
typedef struct { void *at, *base; u32 was; uptr size; u32 state, prot, type; } Region; // MEMORY_BASIC_INFORMATION
typedef struct { void *dbg; int lock, deep; uptr owner, sem, spin; } Crit;             // CRITICAL_SECTION
typedef struct { uptr proc, thread; u32 pid, tid; } Made;                              // PROCESS_INFORMATION
typedef struct { uptr status, n; u32 lo, hi; uptr ev; } Over;                          // OVERLAPPED
#define SD(i) (sizeof(void *) * ((i) + 1)) // 보안 설명서의 칸: 주인 0, 무리 1, 감시 목록 2, 접근 목록 3
#define SD_SIZE PICK(20, 40)

// 스레드 정보(TEB)의 칸. 32비트는 fs가, 64비트는 gs가 가리킨다.
#ifdef _WIN64
static inline u32 fs_get(u64 o) { u32 v; __asm__("movl %%gs:(%1),%0" : "=r"(v) : "r"(o)); return v; }
static inline void fs_set(u64 o, u32 v) { __asm__ volatile("movl %1,%%gs:(%0)" : : "r"(o), "r"(v) : "memory"); }
#else
static inline u32 fs_get(u32 o) { u32 v; __asm__("movl %%fs:(%1),%0" : "=r"(v) : "r"(o)); return v; }
static inline void fs_set(u32 o, u32 v) { __asm__ volatile("movl %1,%%fs:(%0)" : : "r"(o), "r"(v) : "memory"); }
#endif
#define TOP PICK(4, 8)
#define LOW PICK(8, 16)
#define PID PICK(0x20, 0x40)
#define TID PICK(0x24, 0x48)
#define PEB_AT PICK(0x30, 0x60)
#define LAST PICK(0x34, 0x68)

// 컴파일러가 구조체를 옮기고 지울 때 부르는 함수. DLL마다 자기 것을 가진다. C 라이브러리는 MEM을 X로 정해 밖에 내놓는다.
#ifndef MEM
#define MEM
#endif
#ifndef NO_MEM
#ifdef _WIN64
typedef u64 len_t;
MEM void *memcpy(void *d, const void *s, len_t n) {
  void *r = d;
  __asm__ volatile("mov %%rcx,%%rax\n shr $3,%%rcx\n rep movsq\n mov %%eax,%%ecx\n and $7,%%ecx\n rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "rax", "memory");
  return r;
}
MEM void *memset(void *d, int v, len_t n) {
  void *r = d;
  u64 w = (u8)v * 0x0101010101010101ull, k = n & 7;
  n >>= 3;
  __asm__ volatile("rep stosq\n mov %2,%%rcx\n rep stosb" : "+D"(d), "+c"(n) : "r"(k), "a"(w) : "memory");
  return r;
}
#else
typedef u32 len_t;
MEM void *memcpy(void *d, const void *s, u32 n) {
  void *r = d;
  __asm__ volatile("mov %%ecx,%%eax\n shr $2,%%ecx\n rep movsl\n mov %%eax,%%ecx\n and $3,%%ecx\n rep movsb" : "+D"(d), "+S"(s), "+c"(n) : : "eax", "memory");
  return r;
}
MEM void *memset(void *d, int v, u32 n) {
  void *r = d;
  u32 w = (u8)v * 0x01010101u, k = n & 3;
  n >>= 2;
  __asm__ volatile("rep stosl\n mov %2,%%ecx\n rep stosb" : "+D"(d), "+c"(n) : "r"(k), "a"(w) : "memory");
  return r;
}
#endif
MEM void *memmove(void *d, const void *s, len_t n) {
  if ((uptr)d - (uptr)s >= n) return memcpy(d, s, n);
  for (u8 *a = d; n--;) a[n] = ((const u8 *)s)[n];
  return d;
}
MEM int memcmp(const void *a, const void *b, len_t n) {
  const u8 *p = a, *q = b;
  for (; n--; p++, q++) if (*p != *q) return *p < *q ? -1 : 1;
  return 0;
}
#include "ansi.h"
#endif
