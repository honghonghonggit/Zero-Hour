// WIC(Windows Imaging Component). 요즘 프로그램이 그림을 읽고 바꾸는 길이다. 공장에서 "읽는 이", "바꾸는 이", "줄이는 이"를
// 하나씩 꺼내 줄줄이 잇고, 끝에서 CopyPixels로 점을 받아 간다. 진짜는 받아 갈 때 비로소 계산하지만 여기서는 이을 때 바로
// 계산해 둔다. 그림은 스스로 바뀌지 않으니 받는 쪽에서는 구별되지 않는다. 그림 파일을 푸는 일은 gdi32(ZhPicture)에 맡긴다.
#include "com.h"
#include "gui.h"
// from gdi32.dll
u32 K ZhPicture(const u8 *, u32, u32 *);
// from gdiplus.dll
u32 K GdipCreateBitmapFromScan0(int, int, int, u32, void *, uptr *);
u32 K GdipSaveImageToStream(uptr, void *, const void *, const void *);
u32 K GdipDisposeImage(uptr);
// from kernel32.dll
void *K MapViewOfFile(u32, u32, u32, u32, u32);
int K UnmapViewOfFile(const void *);
u32 K SetFilePointer(u32, int, int *, u32);

enum {
  NOT_READY = 0x88982f0c, NO_DECODER = 0x88982f50, BAD_IMAGE = 0x88982f60, NO_THUMB = 0x88982f44, NO_PALETTE = 0x88982f45,
  BAD_FORMAT = 0x88982f80, NOT_SUPPORTED = 0x88982f81, SMALL_BUFFER = 0x88982f8c, WRONG_STATE = 0x88982f04, NO_FRAME = 0x88982f62,
};
#define G(a, b, c, ...) {a, b, c, {__VA_ARGS__}}
#define W(n) G(n, 0xa8f2, 0x4877, 0xba, 0x0a, 0xfd, 0x2b, 0x66, 0x45, 0xfb, 0x94)
static const Guid UNKNOWN = OLE_GUID(0), FACTORY = OLE_GUID(1), STREAM = OLE_GUID(12), SEQUENTIAL = G(0x0c733a30, 0x2a1c, 0x11ce, 0xad, 0xe5, 0, 0xaa, 0, 0x44, 0x77, 0x3d), SOURCE = W(0x120);
// 물건의 갈래. 얼굴의 이름표가 이 차례로 놓인다
enum { PLAIN, FRAME, CONVERT, SCALE, CLIP, FLIP, COLOR, LOCK, PALETTE, DECODER, ENCODER, PAGE, MAKER, FLOW, CONTEXT, LIST };
static const Guid FACE[] = {
  W(0x121), G(0x3b16811b, 0x6a43, 0x4ec9, 0xa8, 0x13, 0x3d, 0x93, 0x0c, 0x13, 0xb9, 0x40), W(0x301), W(0x302),
  G(0xe4fbcf03, 0x223d, 0x4e81, 0x93, 0x33, 0xd6, 0x35, 0x55, 0x6d, 0xd1, 0xb5), G(0x5009834f, 0x2d6a, 0x41ce, 0x9e, 0x1b, 0x17, 0xc5, 0xaf, 0xf7, 0xa7, 0x82),
  G(0xb66f034f, 0xd0e2, 0x40ab, 0xb4, 0x36, 0x6d, 0xe3, 0x9e, 0x32, 0x1a, 0x94), W(0x123), W(0x40), G(0x9edde9e7, 0x8dee, 0x47ea, 0x99, 0xdf, 0xe6, 0xfa, 0xf2, 0xed, 0x44, 0xbf),
  W(0x103), W(0x105), G(0xec5ec8a9, 0xc395, 0x4314, 0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70), G(0x135ff860, 0x22b7, 0x4ddf, 0xb0, 0xf6, 0x21, 0x8f, 0x4f, 0x29, 0x9a, 0x43),
  G(0x3c613a02, 0x34b2, 0x44ea, 0x9a, 0x7c, 0x45, 0xae, 0xa9, 0xc6, 0xfd, 0x6d), OLE_GUID(0x100),
};
static const Guid MAKER2 = G(0x7b816b45, 0x1996, 0x4476, 0xb1, 0x32, 0xde, 0x9e, 0x24, 0x7c, 0x8a, 0xf0), CLASS1 = G(0xcacaf262, 0x9370, 0x4615, 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a), CLASS2 = G(0x317d06e8, 0x5f24, 0x433d, 0xbd, 0xf7, 0x79, 0xce, 0x68, 0xd8, 0xab, 0xc2);

// ---- 점의 모양 ----

enum { INDEX, GRAY, BW, RGB555, RGB565, BGR, RGB, BGRX, BGRA, PBGRA, RGBA, PRGBA };
#define F(n) G(0x6fddc324, 0x4e03, 0x4bfe, 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, n)
static const struct { Guid g; u8 bits, how; } SHAPES[] = {
  {F(1), 1, INDEX}, {F(2), 2, INDEX}, {F(3), 4, INDEX}, {F(4), 8, INDEX}, {F(5), 1, BW}, {F(6), 2, GRAY}, {F(7), 4, GRAY}, {F(8), 8, GRAY},
  {F(9), 16, RGB555}, {F(10), 16, RGB565}, {F(12), 24, BGR}, {F(13), 24, RGB}, {F(14), 32, BGRX}, {F(15), 32, BGRA}, {F(16), 32, PBGRA},
  {G(0xf5c7ad2d, 0x6a8d, 0x43dd, 0xa7, 0xa8, 0xa2, 0x99, 0x35, 0x26, 0x1a, 0xe9), 32, RGBA}, {G(0x3cc4a650, 0xa527, 0x4d37, 0xa9, 0x16, 0x31, 0x42, 0xc7, 0xeb, 0xed, 0xba), 32, PRGBA},
};
enum { SHAPE_BGR = 10, SHAPE_BGRX = 12, SHAPE_BGRA = 13, SHAPE_PBGRA = 14 };
static int shape_of(const Guid *g) { for (int i = 0; i < sizeof SHAPES / sizeof *SHAPES; i++) if (guid_eq(g, &SHAPES[i].g)) return i; return -1; }
static u32 row_of(int s, u32 w) { return (w * SHAPES[s].bits + 7) / 8; }

typedef struct Pal { Obj o; int kind, n; u32 c[256]; } Pal;
// 그림을 내주는 것은 갈래가 무엇이든 모두 이 모양이다. px가 없으면 아직 이어지지 않은 것
typedef struct { Obj o; int kind; u32 w, h, stride; int shape; double dx, dy; u8 *px; u32 *pal; int npal; } Pic;

static u32 fade(u32 c) { u32 a = c >> 24, o = a << 24; for (int i = 0; i < 24; i += 8) o |= ((c >> i & 255) * a + 127) / 255 << i; return o; }
static u32 unfade(u32 c) { u32 a = c >> 24; if (!a) return 0; u32 o = a << 24; for (int i = 0; i < 24; i += 8) o |= MIN(255, ((c >> i & 255) * 255 + a / 2) / a) << i; return o; }
static u32 swap(u32 c) { return c & 0xff00ff00 | (c & 255) << 16 | c >> 16 & 255; }
static int gray(u32 c) { return ((c >> 16 & 255) * 299 + (c >> 8 & 255) * 587 + (c & 255) * 114 + 500) / 1000; }
/** 한 점을 투명도가 곱해지지 않은 ARGB로 읽는다. */
static u32 get(const u8 *row, u32 x, int s, const u32 *pal, int npal) {
  int b = SHAPES[s].bits, how = SHAPES[s].how;
  if (b <= 8) { u32 v = row[x * b / 8] >> 8 - b - x * b % 8 & (1 << b) - 1; if (how == INDEX) return v < npal ? pal[v] : 0xff000000; v = v * 255 / ((1 << b) - 1); return 0xff000000 | v * 0x10101; }
  if (b == 16) { u32 v = ((u16 *)row)[x], r = how == RGB555 ? v >> 10 & 31 : v >> 11, g = how == RGB555 ? (v >> 5 & 31) * 255 / 31 : (v >> 5 & 63) * 255 / 63; return 0xff000000 | r * 255 / 31 << 16 | g << 8 | (v & 31) * 255 / 31; }
  if (b == 24) { const u8 *p = row + x * 3; u32 c = 0xff000000 | p[2] << 16 | p[1] << 8 | p[0]; return how == RGB ? swap(c) : c; }
  u32 c = ((u32 *)row)[x];
  return how == BGRX ? c | 0xff000000 : how == BGRA ? c : how == PBGRA ? unfade(c) : how == RGBA ? swap(c) : swap(unfade(c));
}
static int nearest(u32 c, const u32 *pal, int n) {
  int best = 0; u32 far = ~0u;
  for (int i = 0; i < n && far; i++) { u32 d = 0; for (int k = 0; k < 32; k += 8) { int e = (int)(c >> k & 255) - (int)(pal[i] >> k & 255); d += e * e; } if (d < far) far = d, best = i; }
  return best;
}
static void put(u8 *row, u32 x, int s, u32 c, const u32 *pal, int npal) {
  int b = SHAPES[s].bits, how = SHAPES[s].how;
  if (b <= 8) {
    u32 v = how == INDEX ? nearest(c, pal, npal) : how == BW ? gray(c) >= 128 : gray(c) >> 8 - b, up = 8 - b - x * b % 8;
    u8 *p = row + x * b / 8; *p = *p & ~((1 << b) - 1 << up) | v << up;
  } else if (b == 16) ((u16 *)row)[x] = how == RGB555 ? (c >> 19 & 31) << 10 | (c >> 11 & 31) << 5 | c >> 3 & 31 : (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | c >> 3 & 31;
  else if (b == 24) { if (how == RGB) c = swap(c); row += x * 3; row[0] = c; row[1] = c >> 8; row[2] = c >> 16; }
  else ((u32 *)row)[x] = how == BGRX || how == BGRA ? c : how == PBGRA ? fade(c) : how == RGBA ? swap(c) : swap(fade(c));
}

// ---- 모든 물건이 같이 쓰는 앞 세 칸 ----

static u32 STD ask(Pic *o, const Guid *g, void **p) {
  if (!p || !g) return BAD_ARG;
  int k = o->kind;
  if (guid_eq(g, &UNKNOWN) || guid_eq(g, &FACE[k]) || k <= COLOR && guid_eq(g, &SOURCE) || k == MAKER && guid_eq(g, &MAKER2) || k == FLOW && (guid_eq(g, &STREAM) || guid_eq(g, &SEQUENTIAL))) { o->o.refs++; *p = o; return 0; }
  *p = NULL; return NO_FACE;
}
static u32 STD none1(void *o, void **p) { if (p) *p = NULL; return NOT_SUPPORTED; }
static u32 STD none2(void *o, void *a, void **p) { return NOT_SUPPORTED; }
static u32 STD none3(void *o, void *a, void *b, void **p) { if (p) *p = NULL; return NOT_SUPPORTED; }
static u32 STD fine1(void *o, void *a) { return 0; }
static u32 STD fine2(void *o, u32 n, void *a) { return 0; }
static u32 STD no_contexts(void *o, u32 n, void **v, u32 *got) { if (got) *got = 0; return got ? 0 : BAD_ARG; }
static u32 STD no_thumb(void *o, void **p) { if (p) *p = NULL; return NO_THUMB; }

// ---- 색 판 ----

static u32 STD pal_drop(Pal *p) { if (--p->o.refs) return p->o.refs; release(p); return 0; }
static void pal_fill(Pal *p, int kind, int clear) {
  int n = 0; p->kind = kind;
  if (kind == 2) { p->c[n++] = 0xff000000; p->c[n++] = 0xffffffff; }
  else if (kind >= 10) { int k = kind == 10 ? 4 : kind == 11 ? 16 : 256; for (; n < k; n++) p->c[n] = 0xff000000 | n * 255 / (k - 1) * 0x10101; }
  else { // 세 색을 몇 칸씩 나누는가, 그리고 뒤에 붙는 윈도우의 기본 색 수
    static const u8 STEP[][4] = {{2, 2, 2, 8}, {3, 3, 3, 1}, {4, 4, 4, 8}, {5, 5, 5, 1}, {6, 6, 6, 8}, {6, 7, 6, 0}, {8, 8, 4, 0}};
    static const u32 BASE[] = {0xc0c0c0, 0x808080, 0x800000, 0x008000, 0x000080, 0x808000, 0x800080, 0x008080};
    const u8 *k = STEP[kind - 3];
#define AT(i, m) (((i) * 255 + ((m) - 1) / 2) / ((m) - 1))
    for (int r = 0; r < k[0]; r++) for (int g = 0; g < k[1]; g++) for (int b = 0; b < k[2]; b++) p->c[n++] = 0xff000000 | AT(r, k[0]) << 16 | AT(g, k[1]) << 8 | AT(b, k[2]);
    for (int i = 0; i < k[3]; i++) p->c[n++] = 0xff000000 | BASE[i];
    if (clear && n == 256) n--;
  }
  if (clear && kind >= 3 && kind < 10) p->c[n++] = 0;
  p->n = n;
}
static u32 STD pal_ready(Pal *p, u32 kind, int clear) { if (kind < 2 || kind > 12) return BAD_ARG; pal_fill(p, kind, clear); return 0; }
static u32 STD pal_set(Pal *p, const u32 *c, u32 n) { if (!n || n > 256 || !c) return BAD_ARG; memcpy(p->c, c, n * 4); p->n = n; p->kind = 0; return 0; }
static u32 STD pal_same(Pal *p, void *from) { u32 got = 0; if (!from) return BAD_ARG; u32 e = CALL_(from, 9, 256, p->c, &got); if (!e) p->n = got, p->kind = 0; return e; }
static u32 STD pal_kind(Pal *p, u32 *o) { if (!o) return BAD_ARG; *o = p->kind; return 0; }
static u32 STD pal_count(Pal *p, u32 *o) { if (!o) return BAD_ARG; *o = p->n; return 0; }
static u32 STD pal_colors(Pal *p, u32 n, u32 *c, u32 *got) { if (!c || !got) return BAD_ARG; if (!p->n) return NOT_READY; *got = MIN(n, p->n); memcpy(c, p->c, *got * 4); return 0; }
static u32 STD pal_bw(Pal *p, int *o) { if (!o) return BAD_ARG; *o = p->kind == 2; return 0; }
static u32 STD pal_gray(Pal *p, int *o) { if (!o) return BAD_ARG; *o = p->kind >= 10; return 0; }
static u32 STD pal_clear(Pal *p, int *o) { if (!o) return BAD_ARG; *o = 0; for (int i = 0; i < p->n; i++) if (p->c[i] >> 24 != 255) *o = 1; return 0; }
static u32 STD pal_ask(Obj *o, const Guid *g, void **p) { if (guid_eq(g, &UNKNOWN) || guid_eq(g, &FACE[PALETTE])) { o->refs++; *p = o; return 0; } *p = NULL; return NO_FACE; }
static u32 STD pal_from(Pal *p, void *src, u32 n, int clear);
static void *PAL_VT[] = {pal_ask, com_add, pal_drop, pal_ready, pal_set, pal_from, pal_same, pal_kind, pal_count, pal_colors, pal_bw, pal_gray, pal_clear};
static Pal *pal_new(void) { Pal *p = alloc(sizeof *p); p->o = (Obj){PAL_VT, 1}; return p; }

// ---- 그림 ----

static void wipe(Pic *p) { release(p->px); release(p->pal); p->px = NULL; p->pal = NULL; }
static u32 STD pic_drop(Pic *p) { if (--p->o.refs) return p->o.refs; wipe(p); release(p); return 0; }
static u32 STD pic_size(Pic *p, u32 *w, u32 *h) { if (!w || !h) return BAD_ARG; if (!p->px) return NOT_READY; *w = p->w; *h = p->h; return 0; }
static u32 STD pic_shape(Pic *p, Guid *g) { if (!g) return BAD_ARG; if (!p->px) return NOT_READY; *g = SHAPES[p->shape].g; return 0; }
static u32 STD pic_dpi(Pic *p, double *x, double *y) { if (!x || !y) return BAD_ARG; if (!p->px) return NOT_READY; *x = p->dx; *y = p->dy; return 0; }
static u32 STD pic_pal(Pic *p, void *o) { if (!o) return BAD_ARG; if (!p->px) return NOT_READY; return p->pal ? CALL_(o, 4, p->pal, p->npal) : NO_PALETTE; }
static u32 STD pic_copy(Pic *p, const int *r, u32 stride, u32 size, u8 *to) {
  if (!to) return BAD_ARG;
  if (!p->px) return NOT_READY;
  int all[] = {0, 0, p->w, p->h}; if (!r) r = all;
  if (r[0] < 0 || r[1] < 0 || r[2] < 0 || r[3] < 0 || r[0] + r[2] > p->w || r[1] + r[3] > p->h) return BAD_ARG;
  u32 b = SHAPES[p->shape].bits, need = row_of(p->shape, r[2]);
  if (stride < need) return BAD_ARG;
  if (!r[2] || !r[3]) return 0;
  if (size < need || (size - need) / stride < r[3] - 1) return BAD_ARG;
  for (int y = 0; y < r[3]; y++, to += stride) {
    const u8 *s = p->px + (r[1] + y) * p->stride;
    if (r[0] * b % 8 == 0) memcpy(to, s + r[0] * b / 8, need);
    else for (int x = 0; x < r[2]; x++) { u32 i = (r[0] + x) * b, v = s[i / 8] >> 8 - b - i % 8 & (1 << b) - 1, up = 8 - b - x * b % 8; u8 *d = to + x * b / 8; *d = *d & ~((1 << b) - 1 << up) | v << up; }
  }
  return 0;
}
/** 다른 물건에서 점을 받아 온다. 프로그램이 직접 만든 물건일 수도 있으니 언제나 함수 표로 묻는다. */
static u32 pull(void *src, Pic *o) {
  Guid g; u32 e; memset(o, 0, sizeof *o);
  if (!src) return BAD_ARG;
  if ((e = CALL_(src, 3, &o->w, &o->h)) || (e = CALL_(src, 4, &g))) return e;
  if ((o->shape = shape_of(&g)) < 0) return BAD_FORMAT;
  CALL_(src, 5, &o->dx, &o->dy);
  o->stride = (row_of(o->shape, o->w) + 3) & ~3; o->px = alloc(o->stride * o->h + 4);
  if (!o->px) return NO_MEMORY;
  if (SHAPES[o->shape].how == INDEX) { Pal *p = pal_new(); if (!CALL_(src, 6, p)) { o->pal = alloc(1024); memcpy(o->pal, p->c, 1024); o->npal = p->n; } pal_drop(p); }
  if ((e = CALL_(src, 7, NULL, o->stride, o->stride * o->h, o->px))) wipe(o);
  return e;
}
static void adopt(Pic *p, Pic *n) { wipe(p); n->o = p->o; n->kind = p->kind; *p = *n; }
static u32 blank(Pic *o, u32 w, u32 h, int shape) { o->w = w; o->h = h; o->shape = shape; o->stride = (row_of(shape, w) + 3) & ~3; if (!w || !h || (u64)o->stride * h > 0x20000000) return BAD_ARG; o->px = alloc(o->stride * h + 4); return o->px ? 0 : NO_MEMORY; }
static u32 *flat(const Pic *p) { u32 *o = alloc(p->w * p->h * 4 + 4); for (u32 y = 0; o && y < p->h; y++) for (u32 x = 0; x < p->w; x++) o[y * p->w + x] = get(p->px + y * p->stride, x, p->shape, p->pal, p->npal); return o; }
static void paint(Pic *p, const u32 *c) { for (u32 y = 0; y < p->h; y++) for (u32 x = 0; x < p->w; x++) put(p->px + y * p->stride, x, p->shape, c[y * p->w + x], p->pal, p->npal); }
static u32 convert(Pic *p, void *src, int shape, void *pal) {
  Pic was, now; memset(&now, 0, sizeof now); u32 e = pull(src, &was); if (e) return e;
  if (was.shape == shape && !pal) { adopt(p, &was); return 0; }
  if (SHAPES[shape].how == INDEX) {
    now.pal = alloc(1024); u32 got = 0;
    if (pal) CALL_(pal, 9, 256, now.pal, &got); else { Pal *t = pal_new(); pal_fill(t, SHAPES[shape].bits == 1 ? 2 : SHAPES[shape].bits == 4 ? 3 : 7, 0); memcpy(now.pal, t->c, 1024); got = t->n; pal_drop(t); }
    now.npal = MIN(got, 1 << SHAPES[shape].bits);
  }
  now.dx = was.dx; now.dy = was.dy;
  u32 *c = flat(&was);
  if (c && !(e = blank(&now, was.w, was.h, shape))) paint(&now, c);
  release(c); wipe(&was);
  if (e) { wipe(&now); return e; }
  adopt(p, &now); return 0;
}
static u32 STD conv_do(Pic *p, void *src, const Guid *g, u32 dither, void *pal, double cut, u32 how) { int s; if (!src || !g) return BAD_ARG; if (p->px) return WRONG_STATE; return (s = shape_of(g)) < 0 ? BAD_FORMAT : convert(p, src, s, pal); }
static u32 STD conv_can(Pic *p, const Guid *a, const Guid *b, int *o) { if (!o) return BAD_ARG; *o = shape_of(a) >= 0 && shape_of(b) >= 0; return 0; }

/** 새 칸 하나가 옛 칸 어디부터 몇 개를 얼마씩 섞는가. 줄일 때는 덮는 만큼 고르게, 늘릴 때는 이웃 둘을 거리대로 섞는다. */
typedef struct { int at, n; float w[2]; float first, last; } Mix;
static Mix *mixes(u32 from, u32 to, int hard) {
  Mix *v = alloc(to * sizeof *v); float k = (float)from / to;
  for (u32 i = 0; i < to; i++) {
    Mix *m = v + i;
    if (hard) { m->at = MIN((u64)i * from / to, from - 1); m->n = 1; m->first = m->last = 1; continue; }
    if (k <= 1) { float c = (i + 0.5f) * k - 0.5f; int a = c < 0 ? 0 : (int)c; float t = c < 0 ? 0 : c - a; if (a >= from - 1) a = from - 1, t = 0; m->at = a; m->n = t > 0 ? 2 : 1; m->first = 1 - t; m->last = t > 0 ? t : 1 - t; continue; }
    float a = i * k, b = a + k; int s = (int)a, e = (int)b; if (e >= from) e = from - 1, b = from; if (e > s && b - e < 0.0001f) e--, b = e + 1;
    m->at = s; m->n = e - s + 1; m->first = m->n == 1 ? 1 : (s + 1 - a) / k; m->last = m->n == 1 ? 1 : (b - e) / k; m->w[0] = 1 / k;
  }
  return v;
}
#define PART(m, i) ((i) == 0 ? (m)->first : (i) == (m)->n - 1 ? (m)->last : (m)->w[0])
static u32 STD scale_do(Pic *p, void *src, u32 w, u32 h, u32 mode) {
  if (!src || !w || !h) return BAD_ARG;
  if (p->px) return WRONG_STATE;
  Pic was, now; memset(&now, 0, sizeof now); u32 e = pull(src, &was); if (e) return e;
  int s = SHAPES[was.shape].how == INDEX || SHAPES[was.shape].how == BW ? SHAPE_BGRA : was.shape;
  now.dx = was.dx; now.dy = was.dy;
  if ((e = blank(&now, w, h, s))) { wipe(&was); return e; }
  u32 *c = flat(&was), *d = alloc(w * h * 4); float *t = alloc(w * was.h * 16); Mix *mx = mixes(was.w, w, !mode), *my = mixes(was.h, h, !mode);
  for (u32 y = 0; y < was.h; y++) for (u32 x = 0; x < w; x++) for (int i = 0; i < mx[x].n; i++) { u32 v = fade(c[y * was.w + mx[x].at + i]); float k = PART(mx + x, i), *o = t + (y * w + x) * 4; for (int b = 0; b < 4; b++) o[b] += (v >> b * 8 & 255) * k; }
  for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) {
    float o[4] = {0.5f, 0.5f, 0.5f, 0.5f}; for (int i = 0; i < my[y].n; i++) { float k = PART(my + y, i), *v = t + ((my[y].at + i) * w + x) * 4; for (int b = 0; b < 4; b++) o[b] += v[b] * k; }
    u32 v = 0; for (int b = 0; b < 4; b++) v |= (u32)MIN(255, (int)o[b]) << b * 8; d[y * w + x] = unfade(v); // 투명한 점의 색이 번지지 않게 투명도를 곱한 채로 섞는다
  }
  paint(&now, d); release(c); release(d); release(t); release(mx); release(my); wipe(&was); adopt(p, &now); return 0;
}
static u32 cut(Pic *p, void *src, const int *r) {
  Pic was, now; memset(&now, 0, sizeof now); u32 e = pull(src, &was); if (e) return e;
  int all[] = {0, 0, was.w, was.h}; if (!r) r = all;
  if (r[0] < 0 || r[1] < 0 || r[2] <= 0 || r[3] <= 0 || r[0] + r[2] > was.w || r[1] + r[3] > was.h) { wipe(&was); return BAD_ARG; }
  if (!(e = blank(&now, r[2], r[3], was.shape))) { e = pic_copy(&was, r, now.stride, now.stride * now.h, now.px); now.pal = was.pal; now.npal = was.npal; now.dx = was.dx; now.dy = was.dy; was.pal = NULL; }
  wipe(&was); if (e) wipe(&now); else adopt(p, &now); return e;
}
static u32 STD clip_do(Pic *p, void *src, const int *r) { if (!src || !r) return BAD_ARG; if (p->px) return WRONG_STATE; return cut(p, src, r); }
/** 아래 두 비트는 시계 방향으로 90도씩 몇 번 돌리는가, 8은 좌우로 뒤집기, 16은 위아래로 뒤집기. 돌린 다음에 뒤집는다. */
static u32 STD flip_do(Pic *p, void *src, u32 f) {
  if (!src) return BAD_ARG; if (p->px) return WRONG_STATE;
  Pic was, now; memset(&now, 0, sizeof now); u32 e = pull(src, &was); if (e) return e;
  int turn = f & 3, w = turn & 1 ? was.h : was.w, h = turn & 1 ? was.w : was.h;
  if (!(e = blank(&now, w, h, was.shape))) {
    u32 *c = flat(&was), *d = alloc(w * h * 4); now.pal = was.pal; now.npal = was.npal; was.pal = NULL; now.dx = was.dx; now.dy = was.dy;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int a = f & 8 ? w - 1 - x : x, b = f & 16 ? h - 1 - y : y, sx = turn == 0 ? a : turn == 1 ? b : turn == 2 ? w - 1 - a : h - 1 - b, sy = turn == 0 ? b : turn == 1 ? was.h - 1 - a : turn == 2 ? h - 1 - b : a; d[y * w + x] = c[sy * was.w + sx]; }
    paint(&now, d); release(c); release(d); adopt(p, &now);
  }
  wipe(&was); return e;
}
static u32 STD color_do(Pic *p, void *src, void *a, void *b, const Guid *g) { int s; if (!src || !g) return BAD_ARG; return (s = shape_of(g)) < 0 ? BAD_FORMAT : convert(p, src, s, NULL); } // 색 설명서는 모두 sRGB로 본다
static u32 STD pal_from(Pal *p, void *src, u32 n, int clear) { // 그림에 많이 쓰인 색부터 고른다. 색을 32×32×32칸으로 묶어 센다
  Pic was; if (!n || n > 256) return BAD_ARG; u32 e = pull(src, &was); if (e) return e;
  u32 *c = flat(&was), *many = alloc(32768 * 4); for (u32 i = 0; i < was.w * was.h; i++) if (c[i] >> 24) many[(c[i] >> 19 & 31) << 10 | (c[i] >> 11 & 31) << 5 | c[i] >> 3 & 31]++;
  p->n = 0; p->kind = 1; if (clear) n--;
  while (p->n < n) { int best = -1; u32 top = 0; for (int i = 0; i < 32768; i++) if (many[i] > top) top = many[i], best = i; if (best < 0) break; many[best] = 0; p->c[p->n++] = 0xff000000 | (best >> 10) * 255 / 31 << 16 | (best >> 5 & 31) * 255 / 31 << 8 | (best & 31) * 255 / 31; }
  if (clear) p->c[p->n++] = 0;
  release(c); release(many); wipe(&was); return 0;
}

typedef struct { Obj o; int kind; Pic *p; int r[4]; } Lock_;
static u32 STD lock_drop(Lock_ *l) { if (--l->o.refs) return l->o.refs; pic_drop(l->p); release(l); return 0; }
static u32 STD lock_size(Lock_ *l, u32 *w, u32 *h) { if (!w || !h) return BAD_ARG; *w = l->r[2]; *h = l->r[3]; return 0; }
static u32 STD lock_row(Lock_ *l, u32 *n) { if (!n) return BAD_ARG; *n = l->p->stride; return 0; }
static u32 STD lock_data(Lock_ *l, u32 *n, uptr *p) { if (!n || !p) return BAD_ARG; *n = l->p->stride * (l->r[3] - 1) + row_of(l->p->shape, l->r[2]); *p = (uptr)(l->p->px + l->r[1] * l->p->stride + l->r[0] * SHAPES[l->p->shape].bits / 8); return 0; }
static u32 STD lock_shape(Lock_ *l, Guid *g) { return pic_shape(l->p, g); }
static void *LOCK_VT[] = {ask, com_add, lock_drop, lock_size, lock_row, lock_data, lock_shape};
static u32 STD bmp_lock(Pic *p, const int *r, u32 f, void **o) {
  if (!o) return BAD_ARG; *o = NULL;
  int all[] = {0, 0, p->w, p->h}; if (!r) r = all;
  if (r[0] < 0 || r[1] < 0 || r[2] <= 0 || r[3] <= 0 || r[0] + r[2] > p->w || r[1] + r[3] > p->h) return BAD_ARG;
  Lock_ *l = alloc(sizeof *l); l->o = (Obj){LOCK_VT, 1}; l->kind = LOCK; l->p = p; p->o.refs++; memcpy(l->r, r, 16); *o = l; return 0;
}
static u32 STD bmp_pal(Pic *p, void *pal) { u32 got = 0; if (!pal) return BAD_ARG; if (!p->pal) p->pal = alloc(1024); u32 e = CALL_(pal, 9, 256, p->pal, &got); p->npal = got; return e; }
static u32 STD bmp_dpi(Pic *p, double x, double y) { p->dx = x; p->dy = y; return 0; }
#define COMMON ask, com_add, pic_drop, pic_size, pic_shape, pic_dpi, pic_pal, pic_copy
static void *PIC_VT[][11] = {
  [PLAIN] = {COMMON, bmp_lock, bmp_pal, bmp_dpi}, [FRAME] = {COMMON, none1, no_contexts, no_thumb}, [CONVERT] = {COMMON, conv_do, conv_can},
  [SCALE] = {COMMON, scale_do}, [CLIP] = {COMMON, clip_do}, [FLIP] = {COMMON, flip_do}, [COLOR] = {COMMON, color_do},
};
static Pic *pic_new(int kind) { Pic *p = alloc(sizeof *p); p->o = (Obj){PIC_VT[kind], 1}; p->kind = kind; return p; } // 새로 만든 그림의 해상도는 0이다
/** 다 만든 그림이면 건네고, 아니면 치운다. */
static u32 hand(Pic *p, u32 e, void **o) { if (e) pic_drop(p), p = NULL; *o = p; return e; }

// ---- 파일을 읽는 이 ----

typedef struct { Obj o; int kind; u8 *b; u32 n; int type, frames; } Dec; // type은 GIF, PNG, JPEG, BMP, ICO 차례
static const Guid BOXES[] = {
  G(0x1f8a5601, 0x7d4d, 0x4cbd, 0x9c, 0x82, 0x1b, 0xc8, 0xd4, 0xee, 0xb9, 0xa5), G(0x1b7cfaf4, 0x713f, 0x473c, 0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf), G(0x19e4a5aa, 0x5662, 0x4fc5, 0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57),
  G(0x0af1d87e, 0xfcfe, 0x4188, 0xbd, 0xeb, 0xa7, 0x90, 0x64, 0x71, 0xcb, 0xe3), G(0xa3a860c4, 0x338f, 0x4c17, 0x91, 0x9a, 0xfb, 0xa4, 0xb5, 0x62, 0x8f, 0x21),
};
/** 앞머리만 보고 무슨 파일인지 가린다. 모르면 -1 */
static int sniff(const u8 *b, u32 n) {
  if (n < 8) return -1;
  if (!memcmp(b, "GIF8", 4)) return 0;
  if (!memcmp(b, "\x89PNG", 4)) return 1;
  if (b[0] == 0xff && b[1] == 0xd8) return 2;
  if (b[0] == 'B' && b[1] == 'M') return 3;
  return !b[0] && !b[1] && b[2] == 1 && !b[3] && b[4] ? 4 : -1;
}
static u32 STD dec_drop(Dec *d) { if (--d->o.refs) return d->o.refs; release(d->b); release(d); return 0; }
static u32 dec_open(Dec *d, void *s) { release(d->b); stream_seek(s, 0, 0); d->b = stream_all(s, &d->n); d->type = sniff(d->b, d->n); d->frames = d->type == 4 ? d->b[4] : 1; return d->type < 0 ? NO_DECODER : 0; }
static u32 STD dec_able(Dec *d, void *s, u32 *o) { if (!s || !o) return BAD_ARG; u32 e = dec_open(d, s); *o = e ? 0 : 0xb; return e; }
static u32 STD dec_init(Dec *d, void *s, u32 opt) { return s ? dec_open(d, s) : BAD_ARG; }
static u32 STD dec_box(Dec *d, Guid *g) { if (!g) return BAD_ARG; if (d->type < 0) return NOT_READY; *g = BOXES[d->type]; return 0; }
static u32 STD dec_pal(Dec *d, void *p) { return NO_PALETTE; }
static u32 STD dec_count(Dec *d, u32 *n) { if (!n) return BAD_ARG; *n = d->b ? d->frames : 0; return 0; }
static u32 STD dec_frame(Dec *d, u32 i, void **o) {
  if (!o) return BAD_ARG; *o = NULL;
  if (!d->b) return NOT_READY;
  if (i >= d->frames) return NO_FRAME;
  u8 *one = d->b; u32 n = d->n, size[3], *px;
  if (d->type == 4 && d->frames > 1) { // 아이콘 파일은 크기별 그림이 여러 장이다. 한 장만 든 파일을 새로 지어 푼다
    const u8 *e = d->b + 6 + i * 16; u32 at, len; if (6 + d->frames * 16 > d->n) return BAD_IMAGE; memcpy(&len, e + 8, 4); memcpy(&at, e + 12, 4);
    if (at > d->n || len > d->n - at) return BAD_IMAGE;
    n = 22 + len; one = alloc(n); one[2] = one[4] = 1; memcpy(one + 6, e, 16); *(u32 *)(one + 18) = 22; memcpy(one + 22, d->b + at, len);
  }
  px = (u32 *)ZhPicture(one, n, size); if (one != d->b) release(one);
  if (!px) return BAD_IMAGE;
  Pic *p = pic_new(FRAME); u32 e = blank(p, size[0], size[1], size[2] >> 8 || d->type == 4 ? SHAPE_BGRA : SHAPE_BGR);
  if (!e) paint(p, px); p->dx = p->dy = 96;
  release(px); return hand(p, e, o);
}
static void *DEC_VT[] = {ask, com_add, dec_drop, dec_able, dec_init, dec_box, none1, dec_pal, none1, none1, no_contexts, no_thumb, dec_count, dec_frame};
static Dec *dec_new(void) { Dec *d = alloc(sizeof *d); d->o = (Obj){DEC_VT, 1}; d->kind = DECODER; d->type = -1; return d; }

// ---- 파일로 쓰는 이. PNG와 BMP만 쓸 줄 안다 ----

typedef struct { Obj o; int kind, type; void *s; struct Page *page; int done; } Enc;
typedef struct Page { Obj o; int kind; Enc *e; Pic *p; u32 at; int ready; } Page;
static u32 STD page_drop(Page *f) { if (--f->o.refs) return f->o.refs; pic_drop(f->p); release(f); return 0; }
static u32 STD page_init(Page *f, void *bag) { f->ready = 1; return 0; }
static u32 STD page_size(Page *f, u32 w, u32 h) { if (f->p->px) return WRONG_STATE; f->p->w = w; f->p->h = h; return 0; }
static u32 STD page_dpi(Page *f, double x, double y) { return bmp_dpi(f->p, x, y); }
static u32 STD page_shape(Page *f, Guid *g) { if (!g) return BAD_ARG; int s = shape_of(g); f->p->shape = s < 0 || SHAPES[s].bits < 32 && s != SHAPE_BGR ? SHAPE_BGR : s == SHAPE_BGRX ? SHAPE_BGR : SHAPES[s].bits == 32 ? SHAPE_BGRA : s; *g = SHAPES[f->p->shape].g; return 0; } // 못 쓰는 모양이면 쓸 수 있는 것으로 바꿔 알려 준다
static u32 STD page_pal(Page *f, void *p) { return 0; }
static u32 STD page_rows(Page *f, u32 n, u32 stride, u32 size, const u8 *px) { Pic *p = f->p; u32 e; if (!px) return BAD_ARG; if (!p->px && (e = blank(p, p->w, p->h, p->shape))) return e; if (f->at + n > p->h) return BAD_ARG; if (n && size < (n - 1) * stride + row_of(p->shape, p->w)) return SMALL_BUFFER; for (; n--; px += stride) memcpy(p->px + f->at++ * p->stride, px, row_of(p->shape, p->w)); return 0; }
static u32 STD page_from(Page *f, void *src, const int *r) {
  Pic *c = pic_new(PLAIN), *t = pic_new(PLAIN); u32 e = cut(t, src, r);
  if (!e) e = convert(c, t, f->p->shape, NULL);
  if (!e) { if (!f->p->w) f->p->w = c->w, f->p->h = c->h; e = c->w != f->p->w ? BAD_ARG : page_rows(f, MIN(c->h, f->p->h - f->at), c->stride, c->stride * c->h, c->px); }
  pic_drop(c); pic_drop(t); return e;
}
static u32 STD page_done(Page *f) { return f->p->px && f->at == f->p->h ? 0 : WRONG_STATE; }
static void *PAGE_VT[] = {ask, com_add, page_drop, page_init, page_size, page_dpi, page_shape, fine2, page_pal, fine1, page_rows, page_from, page_done, none1};
static u32 STD enc_drop(Enc *e) { if (--e->o.refs) return e->o.refs; com_drop(e->s); if (e->page) page_drop(e->page); release(e); return 0; }
static u32 STD enc_init(Enc *e, void *s, u32 cache) { if (!s) return BAD_ARG; if (e->s) return WRONG_STATE; e->s = s; CALL_(s, 1); return 0; }
static u32 STD enc_box(Enc *e, Guid *g) { if (!g) return BAD_ARG; *g = BOXES[e->type]; return 0; }
static u32 STD enc_page(Enc *e, void **f, void **bag) { if (!f) return BAD_ARG; if (bag) *bag = NULL; *f = NULL; if (!e->s) return NOT_READY; if (e->page) return NOT_SUPPORTED; Page *p = alloc(sizeof *p); p->o = (Obj){PAGE_VT, 2}; p->kind = PAGE; p->p = pic_new(PLAIN); p->p->shape = SHAPE_BGRA; e->page = p; *f = p; return 0; }
static u32 STD enc_done(Enc *e) {
  if (!e->page || page_done(e->page) || e->done) return WRONG_STATE;
  Pic *p = e->page->p; uptr img; Guid how = G(0x557cf400 + (e->type == 1 ? 6 : 0), 0x1a04, 0x11d3, 0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e);
  if (GdipCreateBitmapFromScan0(p->w, p->h, p->stride, p->shape == SHAPE_BGR ? 0x21808 : 0x26200a, p->px, &img)) return FAILED_;
  u32 bad = GdipSaveImageToStream(img, e->s, &how, NULL); GdipDisposeImage(img); e->done = 1; return bad ? FAILED_ : 0;
}
static void *ENC_VT[] = {ask, com_add, enc_drop, enc_init, enc_box, none1, fine2, fine1, fine1, fine1, enc_page, enc_done, none1};

// ---- 흐름: 다른 흐름을 감싸거나, 파일이나 메모리를 흐름처럼 읽는다 ----

typedef struct { Obj o; int kind; void *s; u8 *mem; u32 file; u64 base, size, at; int part; } Flow;
static u32 STD flow_drop(Flow *f) { if (--f->o.refs) return f->o.refs; com_drop(f->s); if (f->file) CloseHandle(f->file); release(f); return 0; }
static u32 STD flow_read(Flow *f, void *to, u32 n, u32 *got) {
  u32 k = 0; if (f->s && !f->part) return CALL_(f->s, 3, to, n, got);
  if (!f->s && !f->mem && !f->file) return NOT_READY;
  if (!f->file) n = f->at >= f->size ? 0 : MIN(n, f->size - f->at);
  if (f->s) { stream_seek(f->s, f->base + f->at, 0); k = stream_read(f->s, to, n); } else if (f->file) ReadFile(f->file, to, n, &k, NULL); else memcpy(to, f->mem + f->at, k = n);
  f->at += k; if (got) *got = k; return k < n ? S_FALSE : 0;
}
static u32 STD flow_write(Flow *f, const void *b, u32 n, u32 *put) {
  u32 k = 0; if (f->s && !f->part) return CALL_(f->s, 4, b, n, put);
  if (f->file) { if (!WriteFile(f->file, b, n, &k, NULL)) return 0x80030005; } else if (f->mem) { if (f->at + n > f->size) return 0x80030070; memcpy(f->mem + f->at, b, k = n); } else return NOT_READY;
  f->at += k; if (put) *put = k; return 0;
}
static u32 STD flow_seek(Flow *f, i64 to, u32 from, u64 *o) {
  if (f->s && !f->part) return ((u32 (STD *)(void *, i64, u32, u64 *))(*(void ***)f->s)[5])(f->s, to, from, o);
  if (!f->s && !f->mem && !f->file) return NOT_READY;
  if (f->file) f->size = GetFileSize(f->file, NULL);
  i64 at = to + (from == 1 ? f->at : from == 2 ? f->size : 0); if (at < 0 || from > 2 || !f->file && at > f->size) return BAD_ARG;
  f->at = at; if (f->file) SetFilePointer(f->file, at, NULL, 0); if (o) *o = at; return 0;
}
static u32 STD flow_grow(Flow *f, u64 n) { return f->s && !f->part ? ((u32 (STD *)(void *, u64))(*(void ***)f->s)[6])(f->s, n) : f->file ? 0 : NOT_IMPL; }
static u32 STD flow_pour(Flow *f, void *to, u64 n, u64 *in, u64 *out) { u8 *b = alloc(65536); u64 all = 0; for (u32 k; all < n; all += k) { k = 0; flow_read(f, b, MIN(n - all, 65536), &k); if (!k) break; CALL_(to, 4, b, k, NULL); } release(b); if (in) *in = all; if (out) *out = all; return 0; }
static u32 STD flow_keep(Flow *f, u32 how) { return 0; }
static u32 STD flow_undo(Flow *f) { return NOT_IMPL; }
static u32 STD flow_hold(Flow *f, u64 a, u64 n, u32 k) { return NOT_IMPL; }
static u32 STD flow_stat(Flow *f, u32 *o, u32 how) { if (f->s && !f->part) return CALL_(f->s, 12, o, how); if (!o) return BAD_ARG; memset(o, 0, PICK(72, 80)); if (f->file) f->size = GetFileSize(f->file, NULL); o[PICK(1, 2)] = 2; *(u64 *)(o + PICK(2, 4)) = f->size; return 0; }
static u32 STD flow_twin(Flow *f, void **o) { if (o) *o = NULL; return NOT_IMPL; }
static int used(Flow *f) { return f->s || f->mem || f->file; }
static u32 STD flow_over(Flow *f, void *s) { if (!s) return BAD_ARG; if (used(f)) return WRONG_STATE; f->s = s; CALL_(s, 1); return 0; }
static u32 file_open(const wch *name, u32 acc, u32 *h) { *h = CreateFileW(name, acc, 1, NULL, acc & 0x40000000 ? 2 : 3, 0, 0); if (*h != ~0u) return 0; *h = 0; return 0x80070000 | GetLastError(); }
static u32 STD flow_file(Flow *f, const wch *name, u32 acc) { if (!name) return BAD_ARG; return used(f) ? WRONG_STATE : file_open(name, acc, &f->file); }
static u32 STD flow_mem(Flow *f, u8 *b, u32 n) { if (!b) return BAD_ARG; if (used(f)) return WRONG_STATE; f->mem = b; f->size = n; return 0; }
static u32 STD flow_part(Flow *f, void *s, u64 at, u64 n) { u32 e = flow_over(f, s); if (e) return e; u64 all = stream_seek(s, 0, 2); f->part = 1; f->base = at; f->size = at > all ? 0 : MIN(n, all - at); return 0; }
static void *FLOW_VT[] = {ask, com_add, flow_drop, flow_read, flow_write, flow_seek, flow_grow, flow_pour, flow_keep, flow_undo, flow_hold, flow_hold, flow_stat, flow_twin, flow_over, flow_file, flow_mem, flow_part};
static Flow *flow_new(void) { Flow *f = alloc(sizeof *f); f->o = (Obj){FLOW_VT, 1}; f->kind = FLOW; return f; }

// ---- 색 설명서. 받은 것을 그대로 갖고 있기만 한다 ----

typedef struct { Obj o; int kind, type; u8 *b; u32 n, exif; } Ctx;
static u32 STD ctx_drop(Ctx *c) { if (--c->o.refs) return c->o.refs; release(c->b); release(c); return 0; }
static u32 STD ctx_mem(Ctx *c, const u8 *b, u32 n) { if (!b) return BAD_ARG; if (c->type) return WRONG_STATE; c->b = alloc(n + 1); memcpy(c->b, b, c->n = n); c->type = 1; return 0; }
static u32 STD ctx_file(Ctx *c, const wch *name) { u32 h, got = 0, e = file_open(name, 0x80000000, &h); if (e) return e; u32 n = GetFileSize(h, NULL); u8 *b = alloc(n + 1); ReadFile(h, b, n, &got, NULL); CloseHandle(h); e = ctx_mem(c, b, got); release(b); return e; }
static u32 STD ctx_exif(Ctx *c, u32 v) { if (c->type == 1) return WRONG_STATE; c->type = 2; c->exif = v; return 0; }
static u32 STD ctx_type(Ctx *c, u32 *o) { if (!o) return BAD_ARG; *o = c->type; return 0; }
static u32 STD ctx_bytes(Ctx *c, u32 n, u8 *b, u32 *got) { if (!got) return BAD_ARG; if (c->type != 1) return NOT_READY; *got = c->n; if (b) { if (n < c->n) return SMALL_BUFFER; memcpy(b, c->b, c->n); } return 0; }
static u32 STD ctx_what(Ctx *c, u32 *o) { if (!o) return BAD_ARG; if (c->type != 2) return NOT_READY; *o = c->exif; return 0; }
static void *CTX_VT[] = {ask, com_add, ctx_drop, ctx_file, ctx_mem, ctx_exif, ctx_type, ctx_bytes, ctx_what};

// ---- 따로 깔린 부품의 목록은 비어 있다 ----

static u32 STD list_drop(Pic *o) { if (--o->o.refs) return o->o.refs; release(o); return 0; }
static u32 STD list_next(Pic *o, u32 n, void **v, u32 *got) { if (got) *got = 0; return n ? S_FALSE : 0; }
static u32 STD list_skip(Pic *o, u32 n) { return n ? S_FALSE : 0; }
static u32 STD list_back(Pic *o) { return 0; }
static void *LIST_VT[] = {ask, com_add, list_drop, list_next, list_skip, list_back, none1};

// ---- 공장 ----

static u32 STD mk_stream(void *m, void **o) { if (!o) return BAD_ARG; *o = flow_new(); return 0; }
static u32 open_with(void *s, void **o) { Dec *d = dec_new(); u32 e = dec_open(d, s); if (e) dec_drop(d), d = NULL; *o = d; return e; }
static u32 STD mk_dec_name(void *m, const wch *name, const Guid *who, u32 acc, u32 opt, void **o) { if (!o || !name) return BAD_ARG; *o = NULL; Flow *f = flow_new(); u32 e = flow_file(f, name, acc & ~0x40000000); if (!e) e = open_with(f, o); flow_drop(f); return e; }
static u32 STD mk_dec_flow(void *m, void *s, const Guid *who, u32 opt, void **o) { if (!o || !s) return BAD_ARG; return open_with(s, o); }
static u32 STD mk_dec_file(void *m, uptr h, const Guid *who, u32 opt, void **o) { if (!o || !h) return BAD_ARG; Flow *f = flow_new(); f->file = h; u32 e = open_with(f, o); f->file = 0; flow_drop(f); return e; }
static u32 STD mk_info(void *m, const Guid *g, void **o) { if (o) *o = NULL; return NO_DECODER; }
static int box_of(const Guid *g) { for (int i = 0; g && i < 5; i++) if (guid_eq(g, &BOXES[i])) return i; return -1; }
static u32 STD mk_dec(void *m, const Guid *g, const Guid *who, void **o) { if (!o || !g) return BAD_ARG; *o = NULL; if (box_of(g) < 0) return NO_DECODER; *o = dec_new(); return 0; }
static u32 STD mk_enc(void *m, const Guid *g, const Guid *who, void **o) { if (!o || !g) return BAD_ARG; *o = NULL; int k = box_of(g); if (k != 1 && k != 3) return NO_DECODER; Enc *e = alloc(sizeof *e); e->o = (Obj){ENC_VT, 1}; e->kind = ENCODER; e->type = k; *o = e; return 0; }
static u32 STD mk_pal(void *m, void **o) { if (!o) return BAD_ARG; *o = pal_new(); return 0; }
static u32 STD mk_conv(void *m, void **o) { if (!o) return BAD_ARG; *o = pic_new(CONVERT); return 0; }
static u32 STD mk_scale(void *m, void **o) { if (!o) return BAD_ARG; *o = pic_new(SCALE); return 0; }
static u32 STD mk_clip(void *m, void **o) { if (!o) return BAD_ARG; *o = pic_new(CLIP); return 0; }
static u32 STD mk_flip(void *m, void **o) { if (!o) return BAD_ARG; *o = pic_new(FLIP); return 0; }
static u32 STD mk_color(void *m, void **o) { if (!o) return BAD_ARG; *o = pic_new(COLOR); return 0; }
static u32 STD mk_ctx(void *m, void **o) { if (!o) return BAD_ARG; Ctx *c = alloc(sizeof *c); c->o = (Obj){CTX_VT, 1}; c->kind = CONTEXT; *o = c; return 0; }
static u32 STD mk_bmp(void *m, u32 w, u32 h, const Guid *g, u32 opt, void **o) { if (!o || !g) return BAD_ARG; *o = NULL; int s = shape_of(g); if (s < 0) return BAD_FORMAT; Pic *p = pic_new(PLAIN); return hand(p, blank(p, w, h, s), o); }
static u32 STD mk_copy(void *m, void *src, u32 opt, void **o) { if (!o) return BAD_ARG; Pic *p = pic_new(PLAIN); return hand(p, cut(p, src, NULL), o); }
static u32 STD mk_part(void *m, void *src, u32 x, u32 y, u32 w, u32 h, void **o) { if (!o) return BAD_ARG; int r[] = {x, y, w, h}; Pic *p = pic_new(PLAIN); return hand(p, cut(p, src, r), o); }
static u32 STD mk_mem(void *m, u32 w, u32 h, const Guid *g, u32 stride, u32 size, const u8 *b, void **o) {
  if (!o || !g || !b || !stride) return BAD_ARG; *o = NULL; int s = shape_of(g); if (s < 0) return BAD_FORMAT;
  if (stride < row_of(s, w) || (u64)stride * (h - 1) + row_of(s, w) > size) return SMALL_BUFFER;
  Pic *p = pic_new(PLAIN); u32 e = blank(p, w, h, s); if (!e) for (u32 y = 0; y < h; y++) memcpy(p->px + y * p->stride, b + y * stride, row_of(s, w)); return hand(p, e, o);
}
static u32 *bits_of(u32 bmp, int *w, int *h, int *deep) {
  int o[PICK(6, 8)]; if (!GetObjectW(bmp, sizeof o, o)) return NULL; *w = o[1]; *h = o[2]; *deep = (u32)o[4] >> 16;
  int info[10] = {40, *w, -*h, 1 | 32 << 16}; u32 *px = alloc(*w * *h * 4), dc = GetDC(0); GetDIBits(dc, bmp, 0, *h, px, info, 0); ReleaseDC(0, dc); return px;
}
static u32 STD mk_hbmp(void *m, uptr bmp, uptr pal, u32 alpha, void **o) {
  if (!o) return BAD_ARG; *o = NULL; int w, h, deep; u32 *px = bits_of(bmp, &w, &h, &deep); if (!px) return BAD_ARG;
  Pic *p = pic_new(PLAIN); u32 e = blank(p, w, h, deep == 32 ? alpha == 0 ? SHAPE_BGRA : alpha == 1 ? SHAPE_PBGRA : SHAPE_BGRX : SHAPE_BGR);
  if (!e) { if (deep == 32) memcpy(p->px, px, w * h * 4); else paint(p, px); } release(px); return hand(p, e, o);
}
static u32 STD mk_icon(void *m, uptr icon, void **o) {
  if (!o) return BAD_ARG; *o = NULL; IconInfo i; if (!GetIconInfo(icon, &i)) return BAD_ARG;
  int w, h, deep, mw, mh, any = 0; u32 *px = i.color ? bits_of(i.color, &w, &h, &deep) : NULL, *mask = bits_of(i.mask, &mw, &mh, &deep);
  if (!px) { w = mw; h = mh / 2; px = alloc(w * h * 4); memcpy(px, mask + w * h, w * h * 4); } // 흑백 아이콘은 가리개 아래에 그림이 붙어 있다
  for (int k = 0; k < w * h; k++) any |= px[k] >> 24;
  if (!any || !i.color) for (int k = 0; k < w * h; k++) px[k] = mask && mask[k] & 0xffffff ? 0 : px[k] | 0xff000000;
  if (i.color) DeleteObject(i.color); DeleteObject(i.mask); release(mask);
  Pic *p = pic_new(PLAIN); u32 e = blank(p, w, h, SHAPE_BGRA); if (!e) memcpy(p->px, px, w * h * 4); release(px); return hand(p, e, o);
}
static u32 STD mk_list(void *m, u32 types, u32 opt, void **o) { if (!o) return BAD_ARG; Pic *l = alloc(sizeof *l); l->o = (Obj){LIST_VT, 1}; l->kind = LIST; *o = l; return 0; }
static u32 STD stay(Obj *o) { return 1; } // 공장은 하나뿐이고 없어지지 않는다
static void *MAKER_VT[] = {
  ask, stay, stay, mk_dec_name, mk_dec_flow, mk_dec_file, mk_info, mk_dec, mk_enc, mk_pal, mk_conv, mk_scale, mk_clip, mk_flip, mk_stream, mk_ctx, mk_color,
  mk_bmp, mk_copy, mk_part, mk_mem, mk_hbmp, mk_icon, mk_list, none2, none2, none3, none3, none2,
};
static Pic maker = {{MAKER_VT, 1}, MAKER};
static u32 STD c_ask(Obj *c, const Guid *g, void **o) { if (guid_eq(g, &UNKNOWN) || guid_eq(g, &FACTORY)) { *o = c; return 0; } *o = NULL; return NO_FACE; }
static u32 STD c_make(Obj *c, void *outer, const Guid *g, void **o) { return ask(&maker, g, o); }
static u32 STD c_hold(Obj *c, int on) { return 0; }
static void *CLASS_VT[] = {c_ask, stay, stay, c_make, c_hold};
static Obj class_ = {CLASS_VT, 1};
u32 API DllGetClassObject(const Guid *cls, const Guid *g, void **o) { if (!guid_eq(cls, &CLASS1) && !guid_eq(cls, &CLASS2)) { *o = NULL; return 0x80040111; } return c_ask(&class_, g, o); }
u32 API DllCanUnloadNow(void) { return S_FALSE; }
u32 API WICCreateImagingFactory_Proxy(u32 version, void **o) { if (!o) return BAD_ARG; *o = &maker; return 0; }
u32 API WICConvertBitmapSource(const Guid *g, void *src, void **o) { if (!o || !g) return BAD_ARG; *o = NULL; int s = shape_of(g); if (s < 0) return BAD_FORMAT; Pic *p = pic_new(CONVERT); return hand(p, convert(p, src, s, NULL), o); }
u32 API WICCreateBitmapFromSection(u32 w, u32 h, const Guid *g, uptr map, u32 stride, u32 off, void **o) { if (!o) return BAD_ARG; *o = NULL; u8 *b = MapViewOfFile(map, 4, 0, 0, 0); if (!b) return FAILED_; u32 e = mk_mem(NULL, w, h, g, stride, stride * h, b + off, o); UnmapViewOfFile(b); return e; }
int API DllMain(void *h, u32 why, void *r) { return 1; }
