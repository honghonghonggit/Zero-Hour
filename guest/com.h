// COM 물건을 만드는 도우미. oleaut32, ole32, gdiplus가 함께 쓴다.
// 물건의 첫 칸은 함수 표를 가리키고, 표의 앞 셋은 언제나 QueryInterface, AddRef, Release다.
#pragma once
#include "guikern.h"
typedef struct { u32 a; u16 b, c; u8 d[8]; } Guid;
enum { S_FALSE = 1, NOT_IMPL = 0x80004001, NO_FACE = 0x80004002, BAD_POINTER = 0x80004003, FAILED_ = 0x80004005, NO_MEMORY = 0x8007000e, BAD_ARG = 0x80070057 };
#define OLE_GUID(n) ((Guid){n, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}) /* 이름이 {n-0000-0000-C000-000000000046} 꼴인 것 */
typedef struct Obj { void **vt; u32 refs; } Obj;
#define CALL_(p, i, ...) ((u32 (STD *)())(*(void ***)(p))[i])(p, ##__VA_ARGS__)
static int guid_eq(const void *a, const Guid *b) { return !memcmp(a, b, 16); }
static u32 STD com_add(Obj *o) { return ++o->refs; }
static void com_drop(void *p) { if (p) CALL_(p, 2); }

/** 바이트 흐름(IStream). 상대가 프로그램이 만든 것일 수도 있어서 언제나 함수 표로 부른다. */
static u32 stream_read(void *s, void *to, u32 n) { u32 got = 0; CALL_(s, 3, to, n, &got); return got; }
static u32 stream_seek(void *s, i64 to, u32 from) { u64 at = 0; ((u32 (STD *)(void *, i64, u32, u64 *))(*(void ***)s)[5])(s, to, from, &at); return at; }
/** 지금 자리부터 끝까지 읽는다. 다 쓰면 release한다. */
static u8 *stream_all(void *s, u32 *size) {
  u32 n = 0, cap = 65536; u8 *b = alloc(cap);
  for (;;) {
    u32 got = stream_read(s, b + n, cap - n);
    n += got;
    if (!got) break;
    if (n == cap) b = resize(b, cap *= 2);
  }
  *size = n;
  return b;
}
