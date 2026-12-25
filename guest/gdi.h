// user32와 gdi32가 함께 쓰는 정의
#pragma once
#include "win.h"
typedef struct { int l, t, r, b; } Rect;
typedef struct { int x, y; } Pt;
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
enum { PEN = 1, BRUSH, DC, META, PAL, FONT, BITMAP, REGION, META_DC, MEM_DC, EXT_PEN, ENH_DC, ENH_META };
typedef struct Rgn { int type, stock, n, cap; Rect *r; Rect box; } Rgn;
/** 화면 크기는 가짜 PC를 켤 때 정해진다 */
// from gdi32.dll
u32 K ZhScreenSize(void);
#define SCREEN_W ((int)(ZhScreenSize() & 0xffff))
#define SCREEN_H ((int)(ZhScreenSize() >> 16))

static inline int empty(const Rect *r) { return r->l >= r->r || r->t >= r->b; }
static inline int cross(Rect *d, const Rect *a, const Rect *b) {
  Rect r = {MAX(a->l, b->l), MAX(a->t, b->t), MIN(a->r, b->r), MIN(a->b, b->b)};
  if (empty(&r)) { *d = (Rect){0}; return 0; }
  *d = r;
  return 1;
}
static inline void shift(Rect *r, int x, int y) { r->l += x; r->r += x; r->t += y; r->b += y; }
