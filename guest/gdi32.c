// 그림 그리기. 모든 그림은 결국 비트맵의 점을 바꾸는 일이고, 창도 메모리 속 비트맵이다.
#include "gdi.h"
#include "print.h"

void *K HeapAlloc(void *, u32, u32);
void *K HeapReAlloc(void *, u32, void *, u32);
int K HeapFree(void *, u32, void *);
void *K VirtualAlloc(void *, u32, u32, u32);
int K VirtualFree(void *, u32, u32);
void *K MapViewOfFile(void *, u32, u32, u32, u32);
int K UnmapViewOfFile(void *);
int K MulDiv(int, int, int);
void K SetLastError(u32);
// from gdi32.dll
int K ZhGlyph(int, int, int, int, void *, int);
// from kernel32.dll

static void *alloc(u32 n) { return HeapAlloc(NULL, 8, n); }
static void release(void *p) { if (p) HeapFree(NULL, 0, p); }
static u32 lenw(const wch *s) { u32 n = 0; while (s[n]) n++; return n; }
static u32 lena(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static wch low(wch c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static u32 swap_rb(u32 c) { return (c & 0xff) << 16 | (c & 0xff00) | (c >> 16 & 0xff); }

typedef struct { int type, stock; } Obj;
typedef struct { int type, stock; int style, width; u32 color; } Pen;
typedef struct Bitmap { int type, stock; int w, h, bpp, stride, up; u8 *bits; u32 *pal; int colors; int own; void *view; u32 mask[3]; int section; int dc; } Bitmap;
typedef struct { int type, stock; int style; u32 color, hatch; Bitmap *pat; } Brush;
typedef struct { int adv; short left, top, w, h; u8 cover[]; } Glyph;
typedef struct { int type, stock; struct { int h, w, esc, orient, weight; u8 it, ul, st, cs, op, cp, q, pf; wch face[32]; } lf; int em, asc, desc, face, cell, sx; Glyph *ascii[256]; struct { wch c; Glyph *g; } *more; int nmore; } Font;
typedef struct Dc {
  int type, stock;
  Bitmap *bm;
  u32 pen, brush, font, bitmap, pal;
  int ox, oy;      // 그림 안에서 이 DC의 (0,0)이 있는 자리
  Rgn *vis, *clip; // 보이는 곳(그림 기준), 프로그램이 정한 곳(DC 기준)
  Rgn *eff; int stale;
  u32 text, back, dcpen, dcbrush;
  int bk, rop, align, map, fill, stretch, extra, just, justn, layout, gm, arc;
  int cx, cy, wx, wy, vx, vy, wex, wey, vex, vey, bx, by;
  struct Dc *saved; int depth;
  void *wnd;
  Pt *path; u8 *ptype; int npath, pathing, fresh; // 길의 점과 종류(6 시작, 2 선, |1 닫힘). fresh면 다음 점부터 새 도형
} Dc;

// ---- 번호와 물건 ----

static Obj *tab[65536];
static u32 last_id = 0x40;
static u32 handle(void *o) {
  for (u32 k = 0; k < 65000; k++) {
    if (++last_id >= 65500) last_id = 0x40;
    if (!tab[last_id]) { tab[last_id] = o; return ((Obj *)o)->type << 16 | last_id; }
  }
  return 0;
}
static void *obj(u32 h, int type) {
  Obj *o = tab[h & 0xffff];
  if (!o || (h >> 16 && (int)(h >> 16 & 0x1f) != o->type)) return NULL;
  return !type || o->type == type || (type == DC && o->type == MEM_DC) ? o : NULL;
}
#define GET(v, T, h, t, bad) T *v = obj((u32)(h), t); if (!v) { SetLastError(6); return bad; }

// ---- 영역: 겹치지 않는 네모들의 모음 ----

static Rgn *rgn_new(void) { Rgn *g = alloc(sizeof *g); g->type = REGION; return g; }
static void rgn_free(Rgn *g) { if (g) { release(g->r); release(g); } }
static void rgn_add(Rgn *g, const Rect *r) {
  if (empty(r)) return;
  // 바로 앞 네모와 이어지면 합친다
  if (g->n) {
    Rect *p = &g->r[g->n - 1];
    if (p->t == r->t && p->b == r->b && p->r == r->l) { p->r = r->r; goto box; }
    if (p->l == r->l && p->r == r->r && p->b == r->t) { p->b = r->b; goto box; }
  }
  if (g->n == g->cap) {
    g->cap = g->cap ? g->cap * 2 : 4;
    g->r = g->r ? HeapReAlloc(NULL, 0, g->r, g->cap * sizeof(Rect)) : alloc(g->cap * sizeof(Rect));
  }
  g->r[g->n++] = *r;
box:
  if (g->n == 1 && empty(&g->box)) g->box = *r;
  else { g->box.l = MIN(g->box.l, r->l); g->box.t = MIN(g->box.t, r->t); g->box.r = MAX(g->box.r, r->r); g->box.b = MAX(g->box.b, r->b); }
}
static void rgn_clear(Rgn *g) { g->n = 0; g->box = (Rect){0}; }
static void rgn_copy(Rgn *d, const Rgn *s) { if (d == s) return; rgn_clear(d); for (int i = 0; i < s->n; i++) rgn_add(d, &s->r[i]); }
static void rgn_shift(Rgn *g, int x, int y) { for (int i = 0; i < g->n; i++) shift(&g->r[i], x, y); if (g->n) shift(&g->box, x, y); }
/** a에서 네모 하나를 뺀다 */
static void cut(Rgn *out, const Rect *a, const Rect *c) {
  Rect x;
  if (!cross(&x, a, c)) { rgn_add(out, a); return; }
  rgn_add(out, &(Rect){a->l, a->t, a->r, x.t});
  rgn_add(out, &(Rect){a->l, x.t, x.l, x.b});
  rgn_add(out, &(Rect){x.r, x.t, a->r, x.b});
  rgn_add(out, &(Rect){a->l, x.b, a->r, a->b});
}
static void rgn_sub(Rgn *g, const Rgn *c) {
  Rect x;
  if (!cross(&x, &g->box, &c->box)) return;
  for (int i = 0; i < c->n; i++) {
    if (!cross(&x, &g->box, &c->r[i])) continue;
    Rgn t = {0};
    for (int j = 0; j < g->n; j++) cut(&t, &g->r[j], &c->r[i]);
    release(g->r);
    g->r = t.r; g->n = t.n; g->cap = t.cap; g->box = t.box;
  }
}
static void rgn_and(Rgn *g, const Rgn *c) {
  Rgn t = {0};
  Rect x;
  if (cross(&x, &g->box, &c->box))
    for (int i = 0; i < g->n; i++) if (cross(&x, &g->r[i], &c->box))
      for (int j = 0; j < c->n; j++) if (cross(&x, &g->r[i], &c->r[j])) rgn_add(&t, &x);
  release(g->r);
  g->r = t.r; g->n = t.n; g->cap = t.cap; g->box = t.box;
}
static void rgn_or(Rgn *g, const Rgn *c) {
  Rgn t = {0};
  rgn_copy(&t, c);
  rgn_sub(&t, g);
  for (int i = 0; i < t.n; i++) rgn_add(g, &t.r[i]);
  release(t.r);
}
static int rgn_kind(const Rgn *g) { return !g->n ? 1 : g->n == 1 ? 2 : 3; }
static u32 rgn_make(const Rect *r) {
  Rgn *g = rgn_new();
  Rect n = {MIN(r->l, r->r), MIN(r->t, r->b), MAX(r->l, r->r), MAX(r->t, r->b)};
  rgn_add(g, &n);
  return handle(g);
}
u32 API CreateRectRgn(int l, int t, int r, int b) { return rgn_make(&(Rect){l, t, r, b}); }
u32 API CreateRectRgnIndirect(const Rect *r) { return rgn_make(r); }
int API SetRectRgn(u32 h, int l, int t, int r, int b) { GET(g, Rgn, h, REGION, 0); rgn_clear(g); rgn_add(g, &(Rect){MIN(l, r), MIN(t, b), MAX(l, r), MAX(t, b)}); return 1; }
int API CombineRgn(u32 d, u32 a, u32 b, int how) {
  GET(g, Rgn, d, REGION, 0); GET(x, Rgn, a, REGION, 0);
  Rgn t = {0};
  rgn_copy(&t, x);
  if (how != 5) {
    GET(y, Rgn, b, REGION, 0);
    if (how == 1) rgn_and(&t, y);
    else if (how == 2) rgn_or(&t, y);
    else if (how == 4) rgn_sub(&t, y);
    else { Rgn u = {0}; rgn_copy(&u, y); rgn_sub(&u, x); rgn_sub(&t, y); for (int i = 0; i < u.n; i++) rgn_add(&t, &u.r[i]); release(u.r); }
  }
  rgn_copy(g, &t);
  release(t.r);
  return rgn_kind(g);
}
int API GetRgnBox(u32 h, Rect *r) { GET(g, Rgn, h, REGION, 0); *r = g->box; return rgn_kind(g); }
int API OffsetRgn(u32 h, int x, int y) { GET(g, Rgn, h, REGION, 0); rgn_shift(g, x, y); return rgn_kind(g); }
int API PtInRegion(u32 h, int x, int y) { GET(g, Rgn, h, REGION, 0); for (int i = 0; i < g->n; i++) if (x >= g->r[i].l && x < g->r[i].r && y >= g->r[i].t && y < g->r[i].b) return 1; return 0; }
int API RectInRegion(u32 h, const Rect *r) { GET(g, Rgn, h, REGION, 0); Rect x; for (int i = 0; i < g->n; i++) if (cross(&x, &g->r[i], r)) return 1; return 0; }
int API EqualRgn(u32 a, u32 b) {
  GET(x, Rgn, a, REGION, 0); GET(y, Rgn, b, REGION, 0);
  Rgn t = {0}; rgn_copy(&t, x); rgn_sub(&t, y); int d = t.n;
  rgn_copy(&t, y); rgn_sub(&t, x); d |= t.n; release(t.r);
  return !d;
}
u32 API GetRegionData(u32 h, u32 n, u32 *p) {
  GET(g, Rgn, h, REGION, 0);
  u32 k = 32 + 16 * g->n;
  if (!p) return k;
  if (n < k) return 0;
  p[0] = 32; p[1] = 1; p[2] = g->n; p[3] = 16 * g->n; memcpy(p + 4, &g->box, 16); memcpy(p + 8, g->r, 16 * g->n);
  return k;
}
u32 API ExtCreateRegion(const void *xf, u32 n, const u32 *p) { Rgn *g = rgn_new(); for (u32 i = 0; i < p[2]; i++) { Rgn t = {0}; rgn_add(&t, (Rect *)(p + 8) + i); rgn_or(g, &t); release(t.r); } return handle(g); }

// ---- 비트맵의 점 ----

static const u32 DEF1[2] = {0, 0xffffff};
static const u32 VGA[16] = {0, 0x800000, 0x8000, 0x808000, 0x80, 0x800080, 0x8080, 0xc0c0c0, 0x808080, 0xff0000, 0xff00, 0xffff00, 0xff, 0xff00ff, 0xffff, 0xffffff};
static inline u8 *row(const Bitmap *b, int y) { return b->bits + (b->up ? b->h - 1 - y : y) * b->stride; }
static u32 grow(u32 v, u32 m) { // 색 자리 하나를 8비트로
  if (!m) return 0;
  int s = __builtin_ctz(m), n = __builtin_popcount(m);
  v = (v & m) >> s;
  return n >= 8 ? v >> (n - 8) : n == 5 ? v << 3 | v >> 2 : n == 6 ? v << 2 | v >> 4 : v * 255 / ((1 << n) - 1);
}
static u32 rd(const Bitmap *b, int x, int y) {
  if ((u32)x >= (u32)b->w || (u32)y >= (u32)b->h) return 0;
  const u8 *p = row(b, y);
  switch (b->bpp) {
    case 32: return b->mask[0] ? grow(((u32 *)p)[x], b->mask[0]) << 16 | grow(((u32 *)p)[x], b->mask[1]) << 8 | grow(((u32 *)p)[x], b->mask[2]) : ((u32 *)p)[x] & 0xffffff;
    case 24: p += 3 * x; return p[0] | p[1] << 8 | p[2] << 16;
    case 16: { u32 v = ((u16 *)p)[x]; const u32 *m = b->mask; return m[0] ? grow(v, m[0]) << 16 | grow(v, m[1]) << 8 | grow(v, m[2]) : grow(v, 0x7c00) << 16 | grow(v, 0x3e0) << 8 | grow(v, 31); }
    case 8: return b->pal[p[x]] & 0xffffff;
    case 4: return b->pal[x & 1 ? p[x / 2] & 15 : p[x / 2] >> 4] & 0xffffff;
    default: return b->pal[p[x / 8] >> (7 - (x & 7)) & 1] & 0xffffff;
  }
}
/** 한 줄을 한꺼번에 읽는다. 점마다 rd를 부르는 것보다 열 배쯤 싸다 */
static void rd_row(const Bitmap *b, int x, int y, int n, u32 *o) {
  if ((u32)y < (u32)b->h && x >= 0 && x + n <= b->w && !b->mask[0]) {
    const u8 *p = row(b, y); const u32 *c = b->pal;
    if (b->bpp == 32) { for (p += 4 * x; n > 0; n--, p += 4) *o++ = *(u32 *)p & 0xffffff; return; }
    if (b->bpp == 24) { for (p += 3 * x; n > 1; n--, p += 3) *o++ = *(u32 *)p & 0xffffff; if (n) *o = p[0] | p[1] << 8 | p[2] << 16; return; }
    if (b->bpp == 8) { for (p += x; n > 0; n--) *o++ = c[*p++] & 0xffffff; return; }
  }
  for (int i = 0; i < n; i++) o[i] = rd(b, x + i, y);
}
static int near(const Bitmap *b, u32 c) { // 색표에서 가장 가까운 색
  static const Bitmap *who; static u32 what; static int ans, sum;
  int n = 1 << b->bpp;
  if (b->colors && b->colors < n) n = b->colors;
  if (who == b && what == c && (b->pal[ans] & 0xffffff) == (u32)sum) return ans;
  int best = 0x7fffffff, k = 0;
  for (int i = 0; i < n; i++) {
    int r = (int)(b->pal[i] >> 16 & 255) - (int)(c >> 16 & 255), g = (int)(b->pal[i] >> 8 & 255) - (int)(c >> 8 & 255), u = (int)(b->pal[i] & 255) - (int)(c & 255);
    int d = r * r + g * g + u * u;
    if (d < best) { best = d; k = i; if (!d) break; }
  }
  who = b; what = c; ans = k; sum = b->pal[k] & 0xffffff;
  return k;
}
static u32 fit(u32 v, u32 m) { int s = __builtin_ctz(m), n = __builtin_popcount(m); return (n >= 8 ? v << (n - 8) : v >> (8 - n)) << s; }
static void wr(Bitmap *b, int x, int y, u32 c) {
  u8 *p = row(b, y);
  switch (b->bpp) {
    case 32: ((u32 *)p)[x] = b->mask[0] ? fit(c >> 16 & 255, b->mask[0]) | fit(c >> 8 & 255, b->mask[1]) | fit(c & 255, b->mask[2]) : c; break;
    case 24: p += 3 * x; p[0] = c; p[1] = c >> 8; p[2] = c >> 16; break;
    case 16: { u32 m0 = b->mask[0] ? b->mask[0] : 0x7c00, m1 = b->mask[0] ? b->mask[1] : 0x3e0, m2 = b->mask[0] ? b->mask[2] : 31; ((u16 *)p)[x] = fit(c >> 16 & 255, m0) | fit(c >> 8 & 255, m1) | fit(c & 255, m2); break; }
    case 8: p[x] = near(b, c & 0xffffff); break;
    case 4: { int v = near(b, c & 0xffffff); p[x / 2] = x & 1 ? (p[x / 2] & 0xf0) | v : (p[x / 2] & 15) | v << 4; break; }
    default: { int v = near(b, c & 0xffffff), s = 7 - (x & 7); p[x / 8] = (p[x / 8] & ~(1 << s)) | v << s; }
  }
}
static int stride_of(int w, int bpp) { return (w * bpp + 31) / 32 * 4; }
static Bitmap *bmp_new(int w, int h, int bpp) {
  Bitmap *b = alloc(sizeof *b);
  b->type = BITMAP; b->w = w; b->h = h; b->bpp = bpp; b->stride = stride_of(w, bpp);
  u32 n = b->stride * h;
  b->bits = n > 0x8000 ? VirtualAlloc(NULL, n, 0x3000, 4) : alloc(n + 4);
  b->own = n > 0x8000 ? 2 : 1;
  if (!b->bits) { release(b); return NULL; }
  if (bpp <= 8) {
    b->pal = alloc(4 << bpp);
    b->colors = 1 << bpp;
    if (bpp == 1) memcpy(b->pal, DEF1, 8);
    else for (int i = 0; i < 1 << bpp; i++) b->pal[i] = i < 16 ? VGA[i] : i * 0x010101;
  }
  return b;
}
static void bmp_free(Bitmap *b) {
  if (b->own == 2) VirtualFree(b->bits, 0, 0x8000);
  else if (b->own == 1) release(b->bits);
  else if (b->own == 3) UnmapViewOfFile(b->view);
  release(b->pal);
  release(b);
}

// ---- 미리 있는 물건 ----

static u32 stock[32], default_bitmap;
static u32 make_pen(int s, int w, u32 c) { Pen *p = alloc(sizeof *p); p->type = PEN; p->style = s; p->width = w; p->color = swap_rb(c); return handle(p); }
static u32 make_brush(int s, u32 c, u32 hatch) { Brush *b = alloc(sizeof *b); b->type = BRUSH; b->style = s; b->color = swap_rb(c); b->hatch = hatch; return handle(b); }
u32 API CreateFontIndirectW(const void *lf);
static u32 make_font(int h, const wch *face) {
  struct { int h, w, esc, orient, weight; u8 b[8]; wch face[32]; } lf = {h, 0, 0, 0, 400};
  for (int i = 0; face[i]; i++) lf.face[i] = face[i];
  lf.b[7] = lenw(face) > 6 && face[0] == 'F' ? 0x31 : 0x22;
  return CreateFontIndirectW(&lf);
}
static void start(void) {
  static const u32 gray[] = {0xffffff, 0xc0c0c0, 0x808080, 0x404040, 0};
  for (int i = 0; i < 5; i++) stock[i] = make_brush(0, gray[i], 0);
  stock[5] = make_brush(1, 0, 0);
  stock[6] = make_pen(0, 0, 0xffffff); stock[7] = make_pen(0, 0, 0); stock[8] = make_pen(5, 0, 0);
  stock[10] = stock[11] = stock[16] = make_font(-12, L"Fixedsys");
  stock[12] = stock[13] = stock[14] = make_font(-13, L"System");
  stock[17] = make_font(-11, L"MS Shell Dlg");
  Obj *p = alloc(256); p->type = PAL; stock[15] = handle(p);
  stock[18] = make_brush(0, 0xffffff, 0); stock[19] = make_pen(0, 0, 0);
  for (int i = 0; i < 20; i++) if (stock[i]) tab[stock[i] & 0xffff]->stock = 1;
  Bitmap *b = bmp_new(1, 1, 1); b->stock = 1; default_bitmap = handle(b);
}
u32 API GetStockObject(int i) { return (u32)i < 20 ? stock[i] : 0; }
int API DllMain(void *h, u32 why, void *r) { if (why == 1) start(); return 1; }

u32 API CreatePen(int s, int w, u32 c) { return make_pen(s, w < 0 ? -w : w, c); }
u32 API CreatePenIndirect(const u32 *p) { return make_pen(p[0], p[1], p[3]); }
u32 API ExtCreatePen(u32 s, u32 w, const u32 *lb, u32 n, const u32 *v) { return make_pen(lb[0] == 1 ? 5 : s & 15, s >> 16 & 1 ? w : 1, lb[1]); }
u32 API CreateSolidBrush(u32 c) { return make_brush(0, c, 0); }
u32 API CreateHatchBrush(int h, u32 c) { return make_brush(2, c, h); }
static Bitmap *bmp_copy(const Bitmap *s) {
  Bitmap *b = bmp_new(s->w, s->h, s->bpp);
  for (int y = 0; y < s->h; y++) memcpy(row(b, y), row(s, y), s->stride);
  if (s->pal) { memcpy(b->pal, s->pal, 4 * MIN(s->colors, 1 << b->bpp)); b->colors = s->colors; }
  memcpy(b->mask, s->mask, 12);
  return b;
}
u32 API CreatePatternBrush(u32 h) { GET(b, Bitmap, h, BITMAP, 0); u32 r = make_brush(3, 0, 0); ((Brush *)obj(r, BRUSH))->pat = bmp_copy(b); return r; }
u32 API CreateDIBitmap(u32, const int *, u32, const void *, const void *, u32);
u32 API CreateDIBPatternBrushPt(const u32 *p, u32 use) {
  int colors = p[8] ? p[8] : (u16)(p[3] >> 16) <= 8 ? 1 << (p[3] >> 16) : 0;
  u32 h = CreateDIBitmap(0, NULL, 4, (u8 *)p + p[0] + 4 * colors, p, use), r = CreatePatternBrush(h);
  extern int API DeleteObject(u32);
  DeleteObject(h);
  return r;
}
u32 API CreateBrushIndirect(const u32 *p) { return p[0] == 3 ? CreatePatternBrush(p[2]) : make_brush(p[0], p[1], p[2]); }

u32 API CreateBitmap(int w, int h, u32 planes, u32 bpp, const u8 *bits) {
  if (w <= 0 || h <= 0) return w == 0 || h == 0 ? default_bitmap : 0;
  if (w > 32000 || h > 32000) return 0;
  bpp *= planes;
  Bitmap *b = bmp_new(w, h, bpp == 1 ? 1 : 32);
  if (!b) return 0;
  if (bits) {
    int from = (w * bpp + 15) / 16 * 2;
    if ((int)bpp == b->bpp) for (int y = 0; y < h; y++) memcpy(row(b, y), bits + y * from, MIN(from, b->stride));
    else {
      Bitmap s = {.w = w, .h = h, .bpp = bpp, .stride = from, .bits = (u8 *)bits, .pal = (u32 *)VGA, .mask = {0xf800, 0x7e0, 31}};
      if (bpp <= 32 && bpp != 8) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) wr(b, x, y, rd(&s, x, y));
    }
  }
  return handle(b);
}
u32 API CreateBitmapIndirect(const int *p) { return CreateBitmap(p[1], p[2], (u16)p[4], (u32)p[4] >> 16, (u8 *)p[5]); }
u32 API CreateCompatibleBitmap(u32 dc, int w, int h) { GET(d, Dc, dc, DC, 0); return CreateBitmap(w, h, 1, d->bm && d->type == MEM_DC && d->bm->bpp == 1 ? 1 : 32, NULL); }
u32 API CreateDiscardableBitmap(u32 dc, int w, int h) { return CreateCompatibleBitmap(dc, w, h); }

/** BITMAPINFO를 읽는다. 옛 형식(12바이트)도 있다 */
static int info(const u32 *p, Bitmap *b, u32 use) {
  memset(b, 0, sizeof *b);
  b->type = BITMAP;
  const u8 *pal; int step = 4, colors = 0;
  if (p[0] == 12) { b->w = (u16)p[1]; b->h = p[1] >> 16; b->up = 1; b->bpp = p[2] >> 16; pal = (u8 *)p + 12; step = 3; }
  else {
    b->w = p[1]; b->h = p[2]; b->up = b->h > 0; if (b->h < 0) b->h = -b->h;
    b->bpp = p[3] >> 16; colors = p[8]; pal = (u8 *)p + p[0];
    if (p[4] == 3) { memcpy(b->mask, p[0] >= 52 ? p + 10 : (u32 *)pal, 12); if (p[0] < 52) pal += 12; if (b->bpp == 32 && b->mask[0] == 0xff0000 && b->mask[2] == 0xff) b->mask[0] = 0; }
    else if (p[4]) b->section = p[4]; // RLE
  }
  b->stride = stride_of(b->w, b->bpp);
  if (b->bpp <= 8) {
    b->colors = 1 << b->bpp;
    b->pal = alloc(1024);
    if (!colors || colors > b->colors) colors = b->colors;
    for (int i = 0; i < colors; i++) b->pal[i] = use == 1 ? VGA[((u16 *)pal)[i] & 15] : step == 4 ? ((u32 *)pal)[i] & 0xffffff : pal[3 * i] | pal[3 * i + 1] << 8 | pal[3 * i + 2] << 16;
  }
  return b->w > 0 && b->h > 0;
}
/** 길이로 줄여 적은 그림(RLE4, RLE8)을 푼다 */
static void unpack(Bitmap *b, const u8 *p) {
  int four = b->section == 2, x = 0, y = 0;
  Bitmap o = *b;
  o.bits = alloc(b->stride * b->h);
  for (;;) {
    int n = *p++, c = *p++;
    if (n) { for (int i = 0; i < n; i++, x++) if (x < o.w && y < o.h) { u8 *q = o.bits + y * o.stride; if (!four) q[x] = c; else { int v = i & 1 ? c & 15 : c >> 4; q[x / 2] = x & 1 ? (q[x / 2] & 0xf0) | v : (q[x / 2] & 15) | v << 4; } } }
    else if (c == 0) { x = 0; y++; }
    else if (c == 1) break;
    else if (c == 2) { x += *p++; y += *p++; }
    else {
      for (int i = 0; i < c; i++, x++) if (x < o.w && y < o.h) { u8 *q = o.bits + y * o.stride; if (!four) q[x] = p[i]; else { int v = i & 1 ? p[i / 2] & 15 : p[i / 2] >> 4; q[x / 2] = x & 1 ? (q[x / 2] & 0xf0) | v : (q[x / 2] & 15) | v << 4; } }
      p += ((four ? (c + 1) / 2 : c) + 1) & ~1;
    }
    if (y >= o.h) break;
  }
  b->bits = o.bits; b->own = 1;
}
u32 API CreateDIBSection(u32 dc, const u32 *p, u32 use, void **bits, void *sec, u32 off) {
  Bitmap t;
  if (!info(p, &t, use)) return 0;
  Bitmap *b = alloc(sizeof *b);
  *b = t; b->section = 1;
  u32 n = b->stride * b->h;
  if (sec) { b->view = MapViewOfFile(sec, 0xf001f, 0, 0, 0); b->bits = (u8 *)b->view + off; b->own = 3; }
  else { b->bits = VirtualAlloc(NULL, n, 0x3000, 4); b->own = 2; }
  if (!b->bits) { release(b->pal); release(b); return 0; }
  if (bits) *bits = b->bits;
  return handle(b);
}

// ---- DC ----

static void dc_reset(Dc *d) {
  d->pen = stock[7]; d->brush = stock[0]; d->font = stock[13]; d->pal = stock[15];
  d->text = 0; d->back = 0xffffff; d->bk = 2; d->rop = 13; d->map = 1; d->fill = 1; d->stretch = 1; d->gm = 1; d->arc = 1; d->dcbrush = 0xffffff;
  d->wex = d->wey = d->vex = d->vey = 1; d->stale = 1;
}
static Dc *dc_new(int type) { Dc *d = alloc(sizeof *d); d->type = type; dc_reset(d); return d; }
u32 API CreateCompatibleDC(u32 h) {
  Dc *d = dc_new(MEM_DC);
  d->bitmap = default_bitmap; d->bm = obj(default_bitmap, BITMAP);
  return handle(d);
}
/** user32가 창에 그릴 DC를 만들 때 쓴다. vis는 그림 기준의 보이는 영역. vis가 없으면 빌려준 DC의 그림만 새것으로 바꾼다 */
u32 API ZhWindowDC(u32 old, u32 bitmap, int ox, int oy, Rgn *vis, void *wnd) {
  Dc *d = old ? obj(old, DC) : dc_new(DC);
  if (!d) return 0;
  d->bitmap = bitmap; d->bm = obj(bitmap, BITMAP);
  if (!vis) return old;
  d->ox = ox; d->oy = oy; d->wnd = wnd;
  rgn_free(d->vis);
  d->vis = rgn_new(); rgn_copy(d->vis, vis); d->stale = 1;
  return old ? old : handle(d);
}
void *API ZhDcWindow(u32 h) { Dc *d = obj(h, DC); return d ? d->wnd : NULL; }
void API ZhResetDC(u32 h) { Dc *d = obj(h, DC); if (d) { rgn_free(d->clip); d->clip = NULL; d->cx = d->cy = d->wx = d->wy = d->vx = d->vy = d->bx = d->by = d->align = d->extra = d->just = 0; dc_reset(d); } }
u32 *API ZhBits(u32 h) { Bitmap *b = obj(h, BITMAP); return b ? (u32 *)b->bits : NULL; }
Rgn *API ZhRgn(u32 h) { return obj(h, REGION); }
static u32 named_dc(void) { extern u32 K GetDC(u32); return CreateCompatibleDC(0); }
u32 API CreateDCW(const wch *a, const wch *b, const wch *c, const void *d) { return a && low(a[0]) == 'd' ? named_dc() : 0; }
u32 API CreateDCA(const char *a, const char *b, const char *c, const void *d) { return a && low(a[0]) == 'd' ? named_dc() : 0; }
u32 API CreateICW(const wch *a, const wch *b, const wch *c, const void *d) { return CreateDCW(a, b, c, d); }
u32 API CreateICA(const char *a, const char *b, const char *c, const void *d) { return CreateDCA(a, b, c, d); }
u32 API ResetDCW(u32 h, const void *d) { return h; }
static void dc_free(Dc *d) { while (d) { Dc *n = d->saved; rgn_free(d->vis); rgn_free(d->clip); rgn_free(d->eff); release(d->path); release(d->ptype); release(d); d = n; } }
int API DeleteDC(u32 h) { GET(d, Dc, h, DC, 0); if (d->type == MEM_DC && d->bm) d->bm->dc = 0; tab[h & 0xffff] = NULL; dc_free(d); return 1; }
int API SaveDC(u32 h) {
  GET(d, Dc, h, DC, 0);
  Dc *s = alloc(sizeof *s);
  *s = *d;
  s->vis = s->eff = NULL; s->path = NULL; s->ptype = NULL;
  if (d->clip) { s->clip = rgn_new(); rgn_copy(s->clip, d->clip); }
  d->saved = s;
  return ++d->depth;
}
int API RestoreDC(u32 h, int n) {
  GET(d, Dc, h, DC, 0);
  if (n < 0) n = d->depth + n + 1;
  if (n < 1 || n > d->depth) return 0;
  while (d->depth >= n) {
    Dc *s = d->saved;
    Rgn *vis = d->vis, *eff = d->eff; Bitmap *bm = d->bm; u32 hb = d->bitmap; int ox = d->ox, oy = d->oy; Pt *path = d->path; u8 *ptype = d->ptype; int npath = d->npath;
    rgn_free(d->clip);
    *d = *s;
    d->vis = vis; d->eff = eff; d->stale = 1; d->path = path; d->ptype = ptype; d->npath = npath; d->ox = ox; d->oy = oy;
    if (d->type != MEM_DC) { d->bm = bm; d->bitmap = hb; }
    release(s);
  }
  return 1;
}
u32 API SelectObject(u32 h, u32 o) {
  GET(d, Dc, h, DC, 0); GET(x, Obj, o, 0, 0);
  u32 old;
  switch (x->type) {
    case PEN: old = d->pen; d->pen = o; return old;
    case BRUSH: old = d->brush; d->brush = o; return old;
    case FONT: old = d->font; d->font = o; return old;
    case BITMAP:
      if (d->type != MEM_DC) return 0;
      if (!x->stock && ((Bitmap *)x)->dc && ((Bitmap *)x)->dc != (int)h) return 0;
      old = d->bitmap; d->bm->dc = 0; d->bitmap = o; d->bm = (Bitmap *)x; if (!x->stock) d->bm->dc = h; d->stale = 1;
      return old;
    case REGION: { extern int API SelectClipRgn(u32, u32); return SelectClipRgn(h, o); }
  }
  return 0;
}
u32 API GetCurrentObject(u32 h, u32 t) { GET(d, Dc, h, DC, 0); return t == PEN ? d->pen : t == BRUSH ? d->brush : t == FONT ? d->font : t == BITMAP ? d->bitmap : t == PAL ? d->pal : 0; }
u32 API GetObjectType(u32 h) { Obj *o = obj(h, 0); return o ? o->type : 0; }
int API DeleteObject(u32 h) {
  GET(o, Obj, h, 0, 0);
  if (o->stock) return 1;
  if (o->type == DC || o->type == MEM_DC) return DeleteDC(h);
  if (o->type == BITMAP && ((Bitmap *)o)->dc) return 0;
  tab[h & 0xffff] = NULL;
  if (o->type == BITMAP) bmp_free((Bitmap *)o);
  else if (o->type == REGION) rgn_free((Rgn *)o);
  else if (o->type == FONT) { Font *f = (Font *)o; for (int i = 0; i < 256; i++) release(f->ascii[i]); for (int i = 0; i < f->nmore; i++) release(f->more[i].g); release(f->more); release(f); }
  else { if (o->type == BRUSH && ((Brush *)o)->pat) bmp_free(((Brush *)o)->pat); release(o); }
  return 1;
}
static int get_object(u32 h, int n, void *p, int wide) {
  GET(o, Obj, h, 0, 0);
  u32 v[32]; int k = 0;
  if (o->type == BITMAP) {
    Bitmap *b = (Bitmap *)o;
    int s = b->section ? b->stride : (b->w * b->bpp + 15) / 16 * 2;
    u32 t[] = {0, b->w, b->h, s, 1 | b->bpp << 16, b->section ? (u32)b->bits : 0};
    memcpy(v, t, 24); k = 24;
    if (b->section && n >= 84) { u32 e[] = {40, b->w, b->up ? b->h : -b->h, 1 | b->bpp << 16, b->mask[0] ? 3 : 0, b->stride * b->h, 0, 0, b->colors, 0, b->mask[0], b->mask[1], b->mask[2], 0, 0}; memcpy(v + 6, e, 60); k = 84; }
  } else if (o->type == PEN) { Pen *e = (Pen *)o; v[0] = e->style; v[1] = e->width; v[2] = 0; v[3] = swap_rb(e->color); k = 16; }
  else if (o->type == BRUSH) { Brush *b = (Brush *)o; v[0] = b->style; v[1] = swap_rb(b->color); v[2] = b->hatch; k = 12; }
  else if (o->type == PAL) { v[0] = 256; k = 2; }
  else if (o->type == FONT) {
    Font *f = (Font *)o;
    k = wide ? 92 : 60;
    if (!p) return k;
    u8 t[92]; memcpy(t, &f->lf, 92);
    if (!wide) for (int i = 0; i < 32; i++) t[28 + i] = f->lf.face[i];
    if (n < k) k = n;
    memcpy(p, t, k);
    return k;
  }
  if (!p) return k;
  if (n < k) { if (o->type == BITMAP) return 0; k = n; }
  memcpy(p, v, k);
  return k;
}
int API GetObjectW(u32 h, int n, void *p) { return get_object(h, n, p, 1); }
int API GetObjectA(u32 h, int n, void *p) { return get_object(h, n, p, 0); }
int API UnrealizeObject(u32 h) { return 1; }
int API GdiFlush(void) { return 1; }
u32 API GdiSetBatchLimit(u32 n) { return 20; }
int API GetDeviceCaps(u32 h, int i) {
  switch (i) {
    case 0: return 0x4000; case 2: return 1; case 4: return 270; case 6: return 203; case 8: return SCREEN_W; case 10: return SCREEN_H; case 12: return 32; case 14: return 1;
    case 16: return -1; case 18: return -1; case 24: return -1; case 26: return 0; case 28: return 511; case 30: return 254; case 32: return 255; case 34: return 0x7807; case 36: return 1;
    case 38: return 0x7e99; case 40: case 42: return 36; case 44: return 51; case 88: case 90: return 96; case 104: return 0; case 106: return 20; case 108: return 24; case 116: return 60;
    case 117: return SCREEN_H; case 118: return SCREEN_W; case 120: return 0; case 121: return 2;
  }
  return 0;
}

#define ATTR(name, set, field, T) \
  T API Get##name(u32 h) { GET(d, Dc, h, DC, 0); return d->field; } \
  T API Set##name(u32 h, T v) { GET(d, Dc, h, DC, 0); T o = d->field; d->field = v; return o; }
ATTR(BkMode, , bk, int) ATTR(ROP2, , rop, int) ATTR(TextAlign, , align, u32) ATTR(PolyFillMode, , fill, int) ATTR(StretchBltMode, , stretch, int)
ATTR(TextCharacterExtra, , extra, int) ATTR(GraphicsMode, , gm, int) ATTR(ArcDirection, , arc, int) ATTR(Layout, , layout, u32)
#define COLOR(name, field) \
  u32 API Get##name(u32 h) { GET(d, Dc, h, DC, 0xffffffff); return swap_rb(d->field); } \
  u32 API Set##name(u32 h, u32 v) { GET(d, Dc, h, DC, 0xffffffff); u32 o = swap_rb(d->field); if (v >> 24 == 1) v = swap_rb(VGA[v & 15]); d->field = swap_rb(v); return o; }
COLOR(TextColor, text) COLOR(BkColor, back) COLOR(DCPenColor, dcpen) COLOR(DCBrushColor, dcbrush)
int API SetTextJustification(u32 h, int e, int n) { GET(d, Dc, h, DC, 0); d->just = e; d->justn = n; return 1; }
u32 API SetMapperFlags(u32 h, u32 f) { return 0; }
int API SetBrushOrgEx(u32 h, int x, int y, Pt *o) { GET(d, Dc, h, DC, 0); if (o) *o = (Pt){d->bx, d->by}; d->bx = x; d->by = y; return 1; }
int API GetBrushOrgEx(u32 h, Pt *o) { GET(d, Dc, h, DC, 0); *o = (Pt){d->bx, d->by}; return 1; }

// ---- 자리 바꾸기: 논리 좌표 → DC 좌표 → 그림 좌표 ----

static int plain(const Dc *d) { return d->map == 1 || (d->wex == d->vex && d->wey == d->vey); }
static int X_(const Dc *d, int x) { x -= d->wx; if (!plain(d)) x = MulDiv(x, d->vex, d->wex); return x + d->vx; }
static int Y_(const Dc *d, int y) { y -= d->wy; if (!plain(d)) y = MulDiv(y, d->vey, d->wey); return y + d->vy; }
static int W_(const Dc *d, int w) { return plain(d) ? w : MulDiv(w, d->vex, d->wex); }
static int H_(const Dc *d, int h) { return plain(d) ? h : MulDiv(h, d->vey, d->wey); }
int API LPtoDP(u32 h, Pt *p, int n) { GET(d, Dc, h, DC, 0); for (int i = 0; i < n; i++) p[i] = (Pt){X_(d, p[i].x), Y_(d, p[i].y)}; return 1; }
int API DPtoLP(u32 h, Pt *p, int n) {
  GET(d, Dc, h, DC, 0);
  for (int i = 0; i < n; i++) { int x = p[i].x - d->vx, y = p[i].y - d->vy; if (!plain(d)) x = MulDiv(x, d->wex, d->vex), y = MulDiv(y, d->wey, d->vey); p[i] = (Pt){x + d->wx, y + d->wy}; }
  return 1;
}
int API GetMapMode(u32 h) { GET(d, Dc, h, DC, 0); return d->map; }
int API SetMapMode(u32 h, int m) {
  GET(d, Dc, h, DC, 0);
  int o = d->map;
  static const int per[] = {0, 0, 254, 2540, 100, 1000, 1440}; // 1인치에 몇 칸인가
  d->map = m;
  if (m == 1) d->wex = d->wey = d->vex = d->vey = 1;
  else if (m <= 6) { d->wex = per[m]; d->vex = 96; d->wey = per[m]; d->vey = -96; }
  else if (m == 7) { d->wex = d->wey = 254 * 270 / 254; d->vex = d->vey = 1020; }
  return o;
}
#define ORG(name, a, b) \
  int API Set##name(u32 h, int x, int y, Pt *o) { GET(d, Dc, h, DC, 0); if (o) *o = (Pt){d->a, d->b}; d->a = x; d->b = y; return 1; } \
  int API Get##name(u32 h, Pt *o) { GET(d, Dc, h, DC, 0); *o = (Pt){d->a, d->b}; return 1; } \
  int API Offset##name(u32 h, int x, int y, Pt *o) { GET(d, Dc, h, DC, 0); if (o) *o = (Pt){d->a, d->b}; d->a += x; d->b += y; return 1; }
ORG(WindowOrgEx, wx, wy) ORG(ViewportOrgEx, vx, vy)
static void even(Dc *d) { // 가로세로 비율을 지키는 방식(ISOTROPIC)
  if (d->map != 7) return;
  int ax = d->vex < 0 ? -d->vex : d->vex, ay = d->vey < 0 ? -d->vey : d->vey, wx = d->wex < 0 ? -d->wex : d->wex, wy = d->wey < 0 ? -d->wey : d->wey;
  if (!wx || !wy) return;
  if ((i64)ax * wy > (i64)ay * wx) { ax = MulDiv(ay, wx, wy); d->vex = d->vex < 0 ? -ax : ax; } else { ay = MulDiv(ax, wy, wx); d->vey = d->vey < 0 ? -ay : ay; }
  if (!d->vex) d->vex = 1;
  if (!d->vey) d->vey = 1;
}
int API SetWindowExtEx(u32 h, int x, int y, Pt *o) { GET(d, Dc, h, DC, 0); if (o) *o = (Pt){d->wex, d->wey}; if (d->map < 7 || !x || !y) return d->map < 7; d->wex = x; d->wey = y; even(d); return 1; }
int API SetViewportExtEx(u32 h, int x, int y, Pt *o) { GET(d, Dc, h, DC, 0); if (o) *o = (Pt){d->vex, d->vey}; if (d->map < 7 || !x || !y) return d->map < 7; d->vex = x; d->vey = y; even(d); return 1; }
int API GetWindowExtEx(u32 h, Pt *o) { GET(d, Dc, h, DC, 0); *o = (Pt){d->wex, d->wey}; return 1; }
int API GetViewportExtEx(u32 h, Pt *o) { GET(d, Dc, h, DC, 0); *o = (Pt){d->vex, d->vey}; return 1; }
int API GetDCOrgEx(u32 h, Pt *o) { GET(d, Dc, h, DC, 0); *o = (Pt){d->ox, d->oy}; return 1; }
int API SetWorldTransform(u32 h, const void *x) { return 1; }
int API ModifyWorldTransform(u32 h, const void *x, u32 m) { return 1; }
int API GetWorldTransform(u32 h, float *x) { static const float one[6] = {1, 0, 0, 1, 0, 0}; memcpy(x, one, 24); return 1; }

// ---- 잘라 내기 ----

static Rgn *eff(Dc *d) {
  if (!d->stale) return d->eff;
  if (!d->eff) d->eff = rgn_new();
  rgn_clear(d->eff);
  if (d->bm) {
    Rect all = {0, 0, d->bm->w, d->bm->h};
    rgn_add(d->eff, &all);
    if (d->vis) rgn_and(d->eff, d->vis);
    if (d->clip) { rgn_shift(d->clip, d->ox, d->oy); rgn_and(d->eff, d->clip); rgn_shift(d->clip, -d->ox, -d->oy); }
  }
  d->stale = 0;
  return d->eff;
}
int API ExtSelectClipRgn(u32 h, u32 r, int how) {
  GET(d, Dc, h, DC, 0);
  d->stale = 1;
  if (!r) { if (how != 5) return 0; rgn_free(d->clip); d->clip = NULL; return 2; }
  GET(g, Rgn, r, REGION, 0);
  if (!d->clip) {
    d->clip = rgn_new();
    if (how != 5) rgn_add(d->clip, &(Rect){-32768, -32768, 32767, 32767});
  }
  if (how == 5) rgn_copy(d->clip, g);
  else if (how == 1) rgn_and(d->clip, g);
  else if (how == 2) rgn_or(d->clip, g);
  else if (how == 4) rgn_sub(d->clip, g);
  else { Rgn a = {0}; rgn_copy(&a, g); rgn_sub(&a, d->clip); rgn_sub(d->clip, g); rgn_or(d->clip, &a); release(a.r); }
  return rgn_kind(d->clip);
}
int API SelectClipRgn(u32 h, u32 r) { return ExtSelectClipRgn(h, r, 5); }
static int clip_rect(u32 h, int l, int t, int r, int b, int how) {
  GET(d, Dc, h, DC, 0);
  u32 g = CreateRectRgn(X_(d, l), Y_(d, t), X_(d, r), Y_(d, b));
  int k = ExtSelectClipRgn(h, g, how);
  DeleteObject(g);
  return k;
}
int API IntersectClipRect(u32 h, int l, int t, int r, int b) { return clip_rect(h, l, t, r, b, 1); }
int API ExcludeClipRect(u32 h, int l, int t, int r, int b) { return clip_rect(h, l, t, r, b, 4); }
int API OffsetClipRgn(u32 h, int x, int y) { GET(d, Dc, h, DC, 0); if (d->clip) rgn_shift(d->clip, x, y); d->stale = 1; return d->clip ? rgn_kind(d->clip) : 2; }
int API GetClipRgn(u32 h, u32 r) { GET(d, Dc, h, DC, -1); GET(g, Rgn, r, REGION, -1); if (!d->clip) return 0; rgn_copy(g, d->clip); return 1; }
int API GetRandomRgn(u32 h, u32 r, int i) { GET(d, Dc, h, DC, -1); GET(g, Rgn, r, REGION, -1); if (i != 4) return GetClipRgn(h, r); rgn_copy(g, d->vis ? d->vis : eff(d)); return 1; }
int API GetClipBox(u32 h, Rect *r) {
  GET(d, Dc, h, DC, 0);
  Rgn *g = eff(d);
  *r = g->box;
  shift(r, -d->ox, -d->oy);
  DPtoLP(h, (Pt *)r, 2);
  return rgn_kind(g);
}
int API RectVisible(u32 h, const Rect *q) { GET(d, Dc, h, DC, 0); Rect r = {X_(d, q->l) + d->ox, Y_(d, q->t) + d->oy, X_(d, q->r) + d->ox, Y_(d, q->b) + d->oy}, x; Rgn *g = eff(d); for (int i = 0; i < g->n; i++) if (cross(&x, &g->r[i], &r)) return 1; return 0; }
int API PtVisible(u32 h, int x, int y) { return RectVisible(h, &(Rect){x, y, x + 1, y + 1}); }

// ---- 칠하기. 좌표는 그림 기준 ----

static u32 rop3(u32 code, u32 p, u32 s, u32 d) {
  switch (code) { case 0xcc: return s; case 0xf0: return p; case 0x55: return ~d; case 0x88: return s & d; case 0xee: return s | d; case 0x66: return s ^ d; case 0x5a: return p ^ d; case 0: return 0; case 0xff: return ~0u; case 0xaa: return d; }
  u32 r = 0;
  if (code & 1) r |= ~p & ~s & ~d;
  if (code & 2) r |= ~p & ~s & d;
  if (code & 4) r |= ~p & s & ~d;
  if (code & 8) r |= ~p & s & d;
  if (code & 16) r |= p & ~s & ~d;
  if (code & 32) r |= p & ~s & d;
  if (code & 64) r |= p & s & ~d;
  if (code & 128) r |= p & s & d;
  return r;
}
/** 펜과 붓의 섞는 방식(ROP2)을 ROP3 번호로 */
static u32 rop2(int r) { static const u8 t[] = {0xf0, 0, 5, 0x0a, 0x0f, 0x50, 0x55, 0x5a, 0x5f, 0xa0, 0xa5, 0xaa, 0xaf, 0xf0, 0xf5, 0xfa, 0xff}; return (u32)r <= 16 ? (r == 13 ? 0xf0 : t[r]) : 0xf0; }

typedef struct { int kind; u32 color; Bitmap *pat; u32 hatch, back; int clear, bx, by; } Paint;
static int brush_of(Dc *d, u32 h, Paint *p) {
  Brush *b = obj(h, BRUSH);
  memset(p, 0, sizeof *p);
  if (!b || b->style == 1) return 0;
  p->color = h == stock[18] ? d->dcbrush : b->color;
  p->bx = d->bx + d->ox; p->by = d->by + d->oy;
  p->back = d->back; p->clear = d->bk == 1;
  if (b->style == 2) { p->kind = 2; p->hatch = b->hatch; }
  if (b->style == 3) { p->kind = 1; p->pat = b->pat; if (b->pat->bpp == 1) { p->kind = 3; p->color = d->text; } }
  return 1;
}
static inline int wrap(int a, int n) { a %= n; return a < 0 ? a + n : a; }
static int paint_at(const Paint *p, int x, int y, u32 *c) {
  x -= p->bx; y -= p->by;
  if (p->kind == 0) { *c = p->color; return 1; }
  if (p->kind == 1) { *c = rd(p->pat, wrap(x, p->pat->w), wrap(y, p->pat->h)); return 1; }
  if (p->kind == 3) { *c = rd(p->pat, wrap(x, p->pat->w), wrap(y, p->pat->h)) ? p->back : p->color; return 1; }
  x &= 7; y &= 7;
  int on = 0;
  switch (p->hatch) { case 0: on = y == 3; break; case 1: on = x == 3; break; case 2: on = x == y; break; case 3: on = x + y == 7; break; case 4: on = x == 3 || y == 3; break; case 5: on = x == y || x + y == 7; }
  if (!on && p->clear) return 0;
  *c = on ? p->color : p->back;
  return 1;
}
static void fill_clip(Bitmap *b, const Rect *r, const Paint *p, u32 code) {
  if (b->bpp == 32 && !b->mask[0] && p->kind == 0 && code == 0xf0) {
    for (int y = r->t; y < r->b; y++) {
      u32 *q = (u32 *)row(b, y) + r->l, n = r->r - r->l;
      __asm__ volatile("rep stosl" : "+D"(q), "+c"(n) : "a"(p->color) : "memory");
    }
    return;
  }
  if (b->bpp >= 8 && p->kind == 0 && code == 0xf0 && r->t < r->b) { // 첫 줄만 칠하고 나머지 줄은 베낀다
    int n = b->bpp / 8;
    for (int x = r->l; x < r->r; x++) wr(b, x, r->t, p->color);
    for (int y = r->t + 1; y < r->b; y++) memcpy(row(b, y) + n * r->l, row(b, r->t) + n * r->l, n * (r->r - r->l));
    return;
  }
  for (int y = r->t; y < r->b; y++) for (int x = r->l; x < r->r; x++) {
    u32 c;
    if (!paint_at(p, x, y, &c)) continue;
    wr(b, x, y, code == 0xf0 ? c : rop3(code, c, 0, rd(b, x, y)) & 0xffffff);
  }
}
static void fill(Dc *d, Rect r, const Paint *p, u32 code) {
  Rgn *g = eff(d);
  Rect x;
  if (!cross(&x, &r, &g->box)) return;
  for (int i = 0; i < g->n; i++) if (cross(&x, &r, &g->r[i])) fill_clip(d->bm, &x, p, code);
}
static int in_clip(Dc *d, int x, int y) { Rgn *g = eff(d); for (int i = 0; i < g->n; i++) if (x >= g->r[i].l && x < g->r[i].r && y >= g->r[i].t && y < g->r[i].b) return 1; return 0; }
static void dot(Dc *d, int x, int y, u32 c, u32 code) { if (in_clip(d, x, y)) wr(d->bm, x, y, code == 0xf0 ? c : rop3(code, c, 0, rd(d->bm, x, y)) & 0xffffff); }

u32 API GetPixel(u32 h, int x, int y) { GET(d, Dc, h, DC, ~0u); x = X_(d, x) + d->ox; y = Y_(d, y) + d->oy; return in_clip(d, x, y) ? swap_rb(rd(d->bm, x, y)) : ~0u; }
static int set_pixel(u32 h, int x, int y, u32 *c) {
  GET(d, Dc, h, DC, 0);
  x = X_(d, x) + d->ox; y = Y_(d, y) + d->oy;
  if (!in_clip(d, x, y)) return 0;
  wr(d->bm, x, y, swap_rb(*c));
  *c = swap_rb(rd(d->bm, x, y));
  return 1;
}
u32 API SetPixel(u32 h, int x, int y, u32 c) { return set_pixel(h, x, y, &c) ? c : ~0u; }
int API SetPixelV(u32 h, int x, int y, u32 c) { return set_pixel(h, x, y, &c); }
u32 API GetNearestColor(u32 h, u32 c) { return c & 0xffffff; }

static Rect box_of(Dc *d, int x, int y, int w, int h) {
  int l = X_(d, x) + d->ox, t = Y_(d, y) + d->oy, r = X_(d, x + w) + d->ox, b = Y_(d, y + h) + d->oy;
  return (Rect){MIN(l, r), MIN(t, b), MAX(l, r), MAX(t, b)};
}
int API PatBlt(u32 h, int x, int y, int w, int hh, u32 rop) {
  GET(d, Dc, h, DC, 0);
  Paint p;
  u32 code = rop >> 16 & 255;
  if (!brush_of(d, d->brush, &p) && code != 0 && code != 0xff && code != 0x55) return 1;
  fill(d, box_of(d, x, y, w, hh), &p, code);
  return 1;
}
int API ZhFill(u32 h, const Rect *r, u32 brush, u32 rop) { GET(d, Dc, h, DC, 0); Paint p; if (brush_of(d, brush, &p)) fill(d, box_of(d, r->l, r->t, r->r - r->l, r->b - r->t), &p, rop); return 1; }
/** 색 하나로 채운다(붓을 만들지 않고) */
void API ZhFillColor(u32 h, const Rect *r, u32 c) { Dc *d = obj(h, DC); if (d) { Paint p = {.color = swap_rb(c)}; fill(d, box_of(d, r->l, r->t, r->r - r->l, r->b - r->t), &p, 0xf0); } }
static int fill_rgn(u32 h, u32 r, u32 brush, u32 code) {
  GET(d, Dc, h, DC, 0); GET(g, Rgn, r, REGION, 0);
  Paint p;
  if (brush_of(d, brush, &p)) for (int i = 0; i < g->n; i++) { Rect *q = &g->r[i]; fill(d, box_of(d, q->l, q->t, q->r - q->l, q->b - q->t), &p, code); }
  return 1;
}
int API FillRgn(u32 h, u32 r, u32 b) { return fill_rgn(h, r, b, 0xf0); }
int API PaintRgn(u32 h, u32 r) { GET(d, Dc, h, DC, 0); return fill_rgn(h, r, d->brush, rop2(d->rop)); }
int API InvertRgn(u32 h, u32 r) { return fill_rgn(h, r, stock[0], 0x55); }
int API FrameRgn(u32 h, u32 r, u32 b, int w, int hh) {
  GET(g, Rgn, r, REGION, 0);
  Rgn in = {0}, t = {0}, *f = rgn_new();
  rgn_copy(&in, g);
  static const i8 way[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (int i = 0; i < 4; i++) { rgn_copy(&t, g); rgn_shift(&t, way[i][0] * w, way[i][1] * hh); rgn_and(&in, &t); }
  rgn_copy(f, g); rgn_sub(f, &in); release(in.r); release(t.r);
  u32 k = handle(f); int ok = FillRgn(h, k, b); DeleteObject(k);
  return ok;
}

// ---- 화면 전체 ----

static void *screen_wnd; static void (STD *screen_sync)(void);
/** 화면을 읽으려 할 때 창들을 모아 줄 함수 */
void API ZhScreen(void *w, void *f) { screen_wnd = w; screen_sync = f; }

// ---- 옮기기 ----

typedef struct { Bitmap *b; u32 text, back; int mono, tomono; u32 key; } From;
static inline u32 color_from(const From *f, int x, int y) {
  u32 c = rd(f->b, x, y);
  if (f->mono) return c ? f->back : f->text;      // 흑백 → 색: 받는 쪽의 글자색과 바탕색
  if (f->tomono) return c == f->key ? 0xffffff : 0; // 색 → 흑백: 바탕색이면 흰색
  return c;
}
static void copy(Dc *d, Rect to, Bitmap *src, Rect from, int flipx, int flipy, u32 code, const Paint *p, From *f, u32 trans, int alpha) {
  Rgn *g = eff(d);
  Rect x;
  int w = to.r - to.l, h = to.b - to.t, sw = from.r - from.l, sh = from.b - from.t, same = sw == w && sh == h && !flipx && !flipy;
  if (w <= 0 || h <= 0 || !cross(&x, &to, &g->box)) return;
  Bitmap *b = d->bm, *tmp = NULL;
  if (src == b) { // 같은 그림 안에서 겹치면 먼저 떠 둔다
    Rect o;
    if (cross(&o, &to, &from)) {
      tmp = bmp_new(sw, sh, 32);
      for (int y = 0; y < sh; y++) for (int i = 0; i < sw; i++) if ((u32)(from.l + i) < (u32)src->w && (u32)(from.t + y) < (u32)src->h) ((u32 *)row(tmp, y))[i] = rd(src, from.l + i, from.t + y);
      f->b = src = tmp; from = (Rect){0, 0, sw, sh};
    }
  }
  int fast = same && code == 0xcc && b->bpp == 32 && src->bpp == 32 && !b->mask[0] && !src->mask[0] && !f->mono && !f->tomono && trans == ~0u && alpha < 0;
  int rows = same && code == 0xcc && b->bpp == 32 && !b->mask[0] && !f->mono && !f->tomono && trans == ~0u && alpha < 0;
  for (int i = 0; i < g->n; i++) {
    if (!cross(&x, &to, &g->r[i])) continue;
    for (int y = x.t; y < x.b; y++) {
      int v = y - to.t;
      if (flipy) v = h - 1 - v;
      int sy = from.t + (same ? v : (int)((i64)v * sh / h));
      if (fast) {
        int l = x.l, r = x.r, off = from.l - to.l;
        if (sy < 0 || sy >= src->h) { continue; }
        if (l + off < 0) l = -off;
        if (r + off > src->w) r = src->w - off;
        if (l < r) memcpy((u32 *)row(b, y) + l, (u32 *)row(src, sy) + l + off, 4 * (r - l));
        continue;
      }
      if (rows) { rd_row(src, from.l + x.l - to.l, sy, x.r - x.l, (u32 *)row(b, y) + x.l); continue; }
      for (int c = x.l; c < x.r; c++) {
        int u = c - to.l;
        if (flipx) u = w - 1 - u;
        int sx = from.l + (same ? u : (int)((i64)u * sw / w));
        u32 s = color_from(f, sx, sy), q = 0;
        if (trans != ~0u && s == trans) continue;
        if (alpha >= 0) {
          u32 o = rd(b, c, y), a = alpha & 255;
          if (alpha & 256) { // 점마다 투명도(이미 곱해져 있다)
            u32 raw = (u32)sx < (u32)src->w && (u32)sy < (u32)src->h ? ((u32 *)row(src, sy))[sx] : 0, k = (raw >> 24) * a / 255, z = 0;
            for (int j = 0; j < 24; j += 8) { u32 t = (raw >> j & 255) * a / 255 + (o >> j & 255) * (255 - k) / 255; z |= MIN(t, 255) << j; }
            wr(b, c, y, z);
          } else { u32 z = 0; for (int j = 0; j < 24; j += 8) z |= (((s >> j & 255) * a + (o >> j & 255) * (255 - a)) / 255) << j; wr(b, c, y, z); }
          continue;
        }
        if (code == 0xcc) { wr(b, c, y, s); continue; }
        if (p) paint_at(p, c, y, &q);
        wr(b, c, y, rop3(code, q, s, rd(b, c, y)) & 0xffffff);
      }
    }
  }
  if (tmp) bmp_free(tmp);
}
static int stretch(u32 h, int x, int y, int w, int hh, u32 sh, int sx, int sy, int sw, int shh, u32 rop, u32 trans, int alpha) {
  GET(d, Dc, h, DC, 0);
  u32 code = rop >> 16 & 255;
  Paint p; int has = brush_of(d, d->brush, &p);
  if (((code >> 2 ^ code) & 0x33) == 0) { if (has || code == 0 || code == 0xff || code == 0x55) fill(d, box_of(d, x, y, w, hh), &p, code); return 1; }
  GET(s, Dc, sh, DC, 0);
  if (!d->bm || !s->bm) return 0;
  if (screen_sync && s->wnd == screen_wnd) screen_sync();
  int l = X_(d, x) + d->ox, t = Y_(d, y) + d->oy, r = X_(d, x + w) + d->ox, b = Y_(d, y + hh) + d->oy;
  int a = X_(s, sx) + s->ox, c = Y_(s, sy) + s->oy, e = X_(s, sx + sw) + s->ox, f = Y_(s, sy + shh) + s->oy;
  From fr = {s->bm, d->text, d->back, s->bm->bpp == 1 && d->bm->bpp != 1 && !s->bm->section, d->bm->bpp == 1 && s->bm->bpp != 1 && !d->bm->section, s->back};
  copy(d, (Rect){MIN(l, r), MIN(t, b), MAX(l, r), MAX(t, b)}, s->bm, (Rect){MIN(a, e), MIN(c, f), MAX(a, e), MAX(c, f)}, (l > r) != (a > e), (t > b) != (c > f), code, has ? &p : NULL, &fr, trans, alpha);
  return 1;
}
int API BitBlt(u32 d, int x, int y, int w, int h, u32 s, int sx, int sy, u32 rop) {
  Dc *a = obj(d, DC), *b = obj(s, DC);
  if (a && b && !plain(a)) { // 크기가 바뀌는 자리 체계에서는 받는 쪽 크기만큼 그대로 옮긴다
    Pt q[2] = {{x, y}, {x + w, y + h}};
    LPtoDP(d, q, 2); DPtoLP(s, q, 2);
    return stretch(d, x, y, w, h, s, sx, sy, q[1].x - q[0].x, q[1].y - q[0].y, rop, ~0u, -1);
  }
  return stretch(d, x, y, w, h, s, sx, sy, w, h, rop, ~0u, -1);
}
int API StretchBlt(u32 d, int x, int y, int w, int h, u32 s, int sx, int sy, int sw, int sh, u32 rop) { return stretch(d, x, y, w, h, s, sx, sy, sw, sh, rop, ~0u, -1); }
int API GdiTransparentBlt(u32 d, int x, int y, int w, int h, u32 s, int sx, int sy, int sw, int sh, u32 c) { return stretch(d, x, y, w, h, s, sx, sy, sw, sh, 0xcc0020, swap_rb(c) & 0xffffff, -1); }
int API GdiAlphaBlend(u32 d, int x, int y, int w, int h, u32 s, int sx, int sy, int sw, int sh, u32 f) { return stretch(d, x, y, w, h, s, sx, sy, sw, sh, 0xcc0020, ~0u, (f >> 16 & 255) | (f >> 24 & 1) << 8); }
int API MaskBlt(u32 d, int x, int y, int w, int h, u32 s, int sx, int sy, u32 m, int mx, int my, u32 rop) {
  if (!m) return BitBlt(d, x, y, w, h, s, sx, sy, rop);
  GET(k, Bitmap, m, BITMAP, 0);
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) BitBlt(d, x + i, y + j, 1, 1, s, sx + i, sy + j, rd(k, mx + i, my + j) ? rop : (rop >> 8 & 0xff0000));
  return 1;
}

int API StretchDIBits(u32 h, int x, int y, int w, int hh, int sx, int sy, int sw, int sh, const void *bits, const u32 *bi, u32 use, u32 rop) {
  GET(d, Dc, h, DC, 0);
  Bitmap b;
  if (!info(bi, &b, use) || !bits) { release(b.pal); return 0; }
  b.bits = (u8 *)bits;
  if (b.section) unpack(&b, bits);
  if (b.up) sy = b.h - sy - sh; // 아래에서 위로 적힌 그림은 자리도 아래에서 센다
  From f = {&b};
  Paint p; int has = brush_of(d, d->brush, &p);
  int l = X_(d, x) + d->ox, t = Y_(d, y) + d->oy, r = X_(d, x + w) + d->ox, e = Y_(d, y + hh) + d->oy;
  copy(d, (Rect){MIN(l, r), MIN(t, e), MAX(l, r), MAX(t, e)}, &b, (Rect){MIN(sx, sx + sw), MIN(sy, sy + sh), MAX(sx, sx + sw), MAX(sy, sy + sh)}, (l > r) != (sw < 0), (t > e) != (sh < 0), rop >> 16 & 255, has ? &p : NULL, &f, ~0u, -1);
  if (b.own) release(b.bits);
  release(b.pal);
  return b.h;
}
int API SetDIBitsToDevice(u32 h, int x, int y, u32 w, u32 hh, int sx, int sy, u32 first, u32 lines, const void *bits, const u32 *bi, u32 use) {
  GET(d, Dc, h, DC, 0);
  Bitmap b;
  if (!info(bi, &b, use)) return 0;
  b.bits = (u8 *)bits;
  if (b.section) unpack(&b, bits);
  int top = b.up ? b.h - sy - (int)hh : sy; // 가져올 네모의 위쪽 줄
  if (first || (int)lines < b.h) { // 일부 줄만 준 경우
    int full = b.h;
    b.h = lines;
    top -= b.up ? full - (int)(first + lines) : (int)first;
  }
  From f = {&b};
  int l = X_(d, x) + d->ox, t = Y_(d, y) + d->oy, skip = MAX(0, -top), rest = MIN((int)hh, b.h - top);
  if (rest > skip) copy(d, (Rect){l, t + skip, l + w, t + rest}, &b, (Rect){sx, top + skip, sx + w, top + rest}, 0, 0, 0xcc, NULL, &f, ~0u, -1);
  if (b.own) release(b.bits);
  release(b.pal);
  return lines;
}
int API SetDIBits(u32 dc, u32 h, u32 first, u32 lines, const void *bits, const u32 *bi, u32 use) {
  GET(d, Bitmap, h, BITMAP, 0);
  Bitmap b;
  if (!info(bi, &b, use)) return 0;
  b.bits = (u8 *)bits;
  if (b.section) unpack(&b, bits);
  int full = b.h; b.h = lines;
  for (u32 i = 0; i < lines; i++) {
    int y = b.up ? full - 1 - (int)(first + i) : (int)(first + i);
    if (y < 0 || y >= d->h) continue;
    int from = b.up ? (int)lines - 1 - (int)i : (int)i;
    if (d->bpp == 32 && !d->mask[0]) rd_row(&b, 0, from, MIN(b.w, d->w), (u32 *)row(d, y));
    else for (int x = 0; x < MIN(b.w, d->w); x++) wr(d, x, y, rd(&b, x, from));
  }
  if (b.own) release(b.bits);
  release(b.pal);
  return lines;
}
u32 API CreateDIBitmap(u32 dc, const int *hd, u32 init, const void *bits, const void *bi, u32 use) {
  Bitmap t;
  const u32 *p = hd ? (u32 *)hd : bi;
  if (!info(bi && (init & 4) ? bi : p, &t, use)) return 0;
  release(t.pal);
  u32 h = CreateBitmap(t.w, t.h, 1, t.bpp == 1 ? 1 : 32, NULL);
  if (h && (init & 4) && bits) SetDIBits(dc, h, 0, t.h, bits, bi, use);
  return h;
}
int API GetDIBits(u32 dc, u32 h, u32 first, u32 lines, u8 *bits, u32 *bi, u32 use) {
  GET(s, Bitmap, h, BITMAP, 0);
  if (!(bi[3] >> 16)) { // 크기만 묻는 경우
    bi[1] = s->w; bi[2] = s->h; bi[3] = 1 | s->bpp << 16;
    if (bi[0] >= 40) { bi[4] = 0; bi[5] = s->stride * s->h; bi[6] = bi[7] = bi[8] = bi[9] = 0; }
    return s->h;
  }
  int bpp = bi[0] == 12 ? bi[2] >> 16 : bi[3] >> 16, h2 = bi[0] == 12 ? (int)(bi[1] >> 16) : (int)bi[2], w = bi[0] == 12 ? (u16)bi[1] : (int)bi[1];
  if (bi[0] >= 40) { bi[5] = stride_of(w, bpp) * (h2 < 0 ? -h2 : h2); if (bi[4] != 3) bi[4] = 0; bi[8] = 0; }
  if (bpp <= 8 && bi[0] != 12) { // 색표를 먼저 채운다
    u32 *pal = (u32 *)((u8 *)bi + bi[0]);
    if (use == 1) for (int i = 0; i < 1 << bpp; i++) ((u16 *)pal)[i] = i;
    else if (s->bpp == bpp && s->pal) memcpy(pal, s->pal, 4 << bpp);
    else if (bpp == 1) memcpy(pal, DEF1, 8);
    else for (int i = 0; i < 1 << bpp; i++) pal[i] = bpp == 4 ? VGA[i] : i < 16 ? VGA[i] : (i >> 5) * 36 << 16 | (i >> 2 & 7) * 36 << 8 | (i & 3) * 85;
  }
  if (!bits) return s->h;
  Bitmap b;
  if (!info(bi, &b, use)) return 0;
  b.bits = bits;
  int full = b.h, done = 0; b.h = lines;
  for (u32 i = 0; i < lines; i++) {
    int y = b.up ? s->h - 1 - (int)(first + i) : (int)(first + i);
    if (y < 0 || y >= s->h) continue;
    int to = b.up ? (int)lines - 1 - (int)i : (int)i;
    if (b.bpp == 32 && !b.mask[0]) rd_row(s, 0, y, MIN(b.w, s->w), (u32 *)row(&b, to));
    else for (int x = 0; x < MIN(b.w, s->w); x++) wr(&b, x, to, rd(s, x, y));
    done++;
  }
  (void)full;
  release(b.pal);
  return done;
}
int API GetBitmapBits(u32 h, int n, u8 *p) { GET(b, Bitmap, h, BITMAP, 0); int s = (b->w * b->bpp + 15) / 16 * 2, k = MIN(n, s * b->h); if (!p) return s * b->h; for (int y = 0, at = 0; at < k; y++, at += s) memcpy(p + at, row(b, y), MIN(s, k - at)); return k; }
int API SetBitmapBits(u32 h, u32 n, const u8 *p) { GET(b, Bitmap, h, BITMAP, 0); int s = (b->w * b->bpp + 15) / 16 * 2, k = MIN((int)n, s * b->h); for (int y = 0, at = 0; at < k; y++, at += s) memcpy(row(b, y), p + at, MIN(s, k - at)); return k; }
u32 API GetDIBColorTable(u32 h, u32 a, u32 n, u32 *p) { GET(d, Dc, h, DC, 0); if (!d->bm || !d->bm->pal) return 0; for (u32 i = 0; i < n; i++) p[i] = (int)(a + i) < 1 << d->bm->bpp ? d->bm->pal[a + i] : 0; return n; }
u32 API SetDIBColorTable(u32 h, u32 a, u32 n, const u32 *p) { GET(d, Dc, h, DC, 0); if (!d->bm || !d->bm->pal) return 0; for (u32 i = 0; i < n && (int)(a + i) < 1 << d->bm->bpp; i++) d->bm->pal[a + i] = p[i] & 0xffffff; return n; }
int API GetBitmapDimensionEx(u32 h, Pt *p) { *p = (Pt){0, 0}; return 1; }
int API SetBitmapDimensionEx(u32 h, int x, int y, Pt *p) { if (p) *p = (Pt){0, 0}; return 1; }

// ---- 선과 모양 ----

static void line(Dc *d, int x0, int y0, int x1, int y1, const Pen *p, u32 color, u32 code) {
  int w = W_(d, p->width); if (w < 0) w = -w;
  int solid = p->style == 0 || p->style == 6 || w > 1;
  Paint pt = {.color = color};
  if (solid && w <= 1 && (y0 == y1 || x0 == x1)) { // 곧은 선은 네모로 칠한다. 끝점은 그리지 않는다
    if (y0 == y1) fill(d, x1 > x0 ? (Rect){x0, y0, x1, y0 + 1} : (Rect){x1 + 1, y0, x0 + 1, y0 + 1}, &pt, code);
    else fill(d, y1 > y0 ? (Rect){x0, y0, x0 + 1, y1} : (Rect){x0, y1 + 1, x0 + 1, y0 + 1}, &pt, code);
    return;
  }
  if (w > 1 && (y0 == y1 || x0 == x1)) {
    int a = w / 2, b = w - a;
    fill(d, (Rect){MIN(x0, x1) - a, MIN(y0, y1) - a, MAX(x0, x1) + b, MAX(y0, y1) + b}, &pt, code);
    return;
  }
  static const u32 dash[] = {~0u, 0x3ffff, 0x070707, 0x1c1ff, 0x71c1ff}; // 24칸마다 되풀이
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1, sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy, n = 0;
  u32 bits = p->style >= 1 && p->style <= 4 ? dash[p->style] : ~0u;
  for (;; n++) {
    if (x0 == x1 && y0 == y1 && w <= 1) break;
    if (w > 1) { int a = w / 2; Paint q = pt; for (int i = -a; i < w - a; i++) { int s = 0; while ((s + 1) * (s + 1) + i * i <= a * a + a) s++; fill(d, (Rect){x0 - s, y0 + i, x0 + s + (w & 1), y0 + i + 1}, &q, code); } }
    else if (solid || bits >> n % 24 & 1) dot(d, x0, y0, color, code);
    else if (d->bk == 2) dot(d, x0, y0, d->back, code);
    if (x0 == x1 && y0 == y1) break;
    int k = 2 * e;
    if (k > -dy) { e -= dy; x0 += sx; }
    if (k < dx) { e += dx; y0 += sy; }
  }
}
static Pen *pen_of(Dc *d, u32 *c) { Pen *p = obj(d->pen, PEN); if (!p || p->style == 5) return NULL; *c = d->pen == stock[19] ? d->dcpen : p->color; return p; }
static double sine(double x) { double r; __asm__("fsin" : "=t"(r) : "0"(x)); return r; }
static double cosine(double x) { double r; __asm__("fcos" : "=t"(r) : "0"(x)); return r; }
static double angle(double y, double x) { double r; __asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)"); return r; }
static int near_int(double v) { return (int)(v < 0 ? v - 0.5 : v + 0.5); }
static void path_put(Dc *d, int x, int y, int t) {
  if (!(d->npath & 63)) { d->path = d->path ? HeapReAlloc(NULL, 0, d->path, (d->npath + 64) * 8) : alloc(512); d->ptype = d->ptype ? HeapReAlloc(NULL, 0, d->ptype, d->npath + 64) : alloc(64); }
  d->path[d->npath] = (Pt){x, y}; d->ptype[d->npath++] = t;
}
static void path_line(Dc *d, int x, int y) { if (d->fresh || !d->npath) path_put(d, d->cx, d->cy, 6); d->fresh = 0; path_put(d, x, y, 2); }
static void path_poly(Dc *d, const Pt *v, int n, int closed) { for (int i = 0; i < n; i++) path_put(d, v[i].x, v[i].y, i ? 2 | (closed && i == n - 1) : 6); d->fresh = 1; }
int API MoveToEx(u32 h, int x, int y, Pt *o) { GET(d, Dc, h, DC, 0); if (o) *o = (Pt){d->cx, d->cy}; d->cx = x; d->cy = y; d->fresh = 1; return 1; }
int API GetCurrentPositionEx(u32 h, Pt *o) { GET(d, Dc, h, DC, 0); *o = (Pt){d->cx, d->cy}; return 1; }
int API LineTo(u32 h, int x, int y) {
  GET(d, Dc, h, DC, 0);
  u32 c; Pen *p = pen_of(d, &c);
  if (d->pathing) path_line(d, x, y);
  else if (p) line(d, X_(d, d->cx) + d->ox, Y_(d, d->cy) + d->oy, X_(d, x) + d->ox, Y_(d, y) + d->oy, p, c, rop2(d->rop));
  d->cx = x; d->cy = y;
  return 1;
}
int API Polyline(u32 h, const Pt *v, int n) {
  GET(d, Dc, h, DC, 0);
  if (d->pathing) { path_poly(d, v, n, 0); return 1; }
  u32 c; Pen *p = pen_of(d, &c);
  for (int i = 1; p && i < n; i++) line(d, X_(d, v[i - 1].x) + d->ox, Y_(d, v[i - 1].y) + d->oy, X_(d, v[i].x) + d->ox, Y_(d, v[i].y) + d->oy, p, c, rop2(d->rop));
  return 1;
}
int API PolylineTo(u32 h, const Pt *v, int n) { for (int i = 0; i < n; i++) LineTo(h, v[i].x, v[i].y); return 1; }
int API PolyPolyline(u32 h, const Pt *v, const u32 *n, u32 k) { while (k--) { Polyline(h, v, *n); v += *n++; } return 1; }
/** 여러 다각형 안쪽을 가로줄로 채운다. 점은 그림 좌표 */
static void poly_fill(Dc *d, const Pt *v, const int *n, int k, int winding, const Paint *p, u32 code) {
  int top = 0x7fffffff, bot = -0x7fffffff, total = 0;
  for (int i = 0; i < k; i++) for (int j = 0; j < n[i]; j++, total++) { top = MIN(top, v[total].y); bot = MAX(bot, v[total].y); }
  Rgn *g = eff(d);
  top = MAX(top, g->box.t); bot = MIN(bot, g->box.b);
  struct { int x, dir; } *hit = alloc(8 * (total + 1));
  for (int y = top; y < bot; y++) {
    int m = 0; const Pt *q = v;
    for (int i = 0; i < k; q += n[i++]) for (int j = 0; j < n[i]; j++) {
      Pt a = q[j], b = q[j + 1 < n[i] ? j + 1 : 0];
      int dir = 1;
      if (a.y == b.y) continue;
      if (a.y > b.y) { Pt t = a; a = b; b = t; dir = -1; }
      if (y < a.y || y >= b.y) continue;
      // 줄의 가운데(y+0.5)에서 만나는 자리
      i64 num = (i64)(b.x - a.x) * (2 * (y - a.y) + 1), den = 2 * (b.y - a.y);
      int x = a.x + (int)(num >= 0 ? (num + den / 2) / den : -((-num + den / 2) / den)), z = m++;
      while (z && hit[z - 1].x > x) { hit[z] = hit[z - 1]; z--; }
      hit[z].x = x; hit[z].dir = dir;
    }
    int w = 0;
    for (int i = 0; i + 1 < m; i++) { w += winding ? hit[i].dir : 1; if (winding ? w : w & 1) fill(d, (Rect){hit[i].x, y, hit[i + 1].x, y + 1}, p, code); }
  }
  release(hit);
}
static int polygons(u32 h, const Pt *v, const int *n, int k) {
  GET(d, Dc, h, DC, 0);
  if (d->pathing) { for (int i = 0; i < k; v += n[i++]) path_poly(d, v, n[i], 1); return 1; }
  int total = 0; for (int i = 0; i < k; i++) total += n[i];
  Pt *q = alloc(8 * total + 8);
  for (int i = 0; i < total; i++) q[i] = (Pt){X_(d, v[i].x) + d->ox, Y_(d, v[i].y) + d->oy};
  Paint p;
  if (brush_of(d, d->brush, &p)) poly_fill(d, q, n, k, d->fill == 2, &p, rop2(d->rop));
  u32 c; Pen *e = pen_of(d, &c);
  if (e) { Pt *s = q; for (int i = 0; i < k; s += n[i++]) for (int j = 0; j < n[i]; j++) { Pt a = s[j], b = s[j + 1 < n[i] ? j + 1 : 0]; line(d, a.x, a.y, b.x, b.y, e, c, rop2(d->rop)); } }
  release(q);
  return 1;
}
int API Polygon(u32 h, const Pt *v, int n) { return n < 2 ? 0 : polygons(h, v, &n, 1); }
int API PolyPolygon(u32 h, const Pt *v, const int *n, int k) { return polygons(h, v, n, k); }
int API Rectangle(u32 h, int l, int t, int r, int b) {
  GET(d, Dc, h, DC, 0);
  if (d->pathing) { Pt v[] = {{r - 1, t}, {l, t}, {l, b - 1}, {r - 1, b - 1}}; path_poly(d, v, 4, 1); return 1; }
  Rect q = box_of(d, l, t, r - l, b - t);
  if (empty(&q)) return 1;
  Paint p; u32 c, code = rop2(d->rop); Pen *e = pen_of(d, &c);
  int w = e ? MAX(1, W_(d, e->width)) : 0;
  if (w < 0) w = -w;
  Rect in = e ? (Rect){q.l + 1, q.t + 1, q.r - 1, q.b - 1} : (Rect){q.l, q.t, q.r - 1, q.b - 1};
  if (brush_of(d, d->brush, &p) && !empty(&in)) fill(d, in, &p, code);
  if (e) { Pt v[] = {{q.l, q.t}, {q.r - 1, q.t}, {q.r - 1, q.b - 1}, {q.l, q.b - 1}}; for (int i = 0; i < 4; i++) line(d, v[i].x, v[i].y, v[(i + 1) & 3].x, v[(i + 1) & 3].y, e, c, code); }
  return 1;
}
static int root(int v) { int r = 0; for (int b = 1 << 15; b; b >>= 1) if ((r | b) <= 46340 && (r | b) * (r | b) <= v) r |= b; return r; }
/** 네모에 딱 맞는 타원의 y번째 줄이 시작하는 자리(왼쪽에서 몇 칸) */
static int inset(int w, int h, int y) {
  // ((2y+1-h)/h)^2 + ((2x+1-w)/w)^2 = 1
  i64 v = 2 * y + 1 - h;
  int k = root((int)(0x3fffffff - v * v * 0x3fffffff / ((i64)h * h))); // 0..32767
  return MAX(0, (w * 32767 - w * k + 32767) / 65534);
}
static void round_shape(Dc *d, Rect q, int ew, int eh, const Paint *p, u32 c, int pen, int pw, u32 code) {
  int w = q.r - q.l, h = q.b - q.t;
  ew = MIN(ew, w); eh = MIN(eh, h);
  if (ew < 1 || eh < 1) return;
  Paint pc = {.color = c};
  for (int y = 0; y < h; y++) {
    int k = y < eh / 2 ? y : y >= h - (eh - eh / 2) ? y - (h - eh) : -1, in = k < 0 ? 0 : inset(ew, eh, k);
    int l = q.l + in, r = q.r - in, yy = q.t + y;
    if (!pen) { fill(d, (Rect){l, yy, r, yy + 1}, p, code); continue; }
    // 안쪽 모양을 빼면 테두리다
    int iw = ew - 2 * pw, ih = eh - 2 * pw, yi = y - pw, ki = yi < 0 || yi >= h - 2 * pw ? -2 : yi < ih / 2 ? yi : yi >= h - 2 * pw - (ih - ih / 2) ? yi - (h - 2 * pw - ih) : -1;
    int il = ki == -2 || (ki >= 0 && iw < 1) ? r : q.l + pw + (ki < 0 ? 0 : inset(iw, ih, ki)), ir = il == r ? r : q.r - (il - q.l);
    // 끊어져 보이지 않게 바로 위아래 줄의 시작까지 잇는다
    int ky = y < h / 2 ? y + 1 : y - 1, kk = ky < eh / 2 ? ky : ky >= h - (eh - eh / 2) ? ky - (h - eh) : -1;
    (void)kk;
    if (il >= ir) { fill(d, (Rect){l, yy, r, yy + 1}, &pc, code); continue; }
    if (il <= l) il = l + 1;
    if (ir >= r) ir = r - 1;
    fill(d, (Rect){l, yy, il, yy + 1}, &pc, code); fill(d, (Rect){ir, yy, r, yy + 1}, &pc, code);
    if (p) fill(d, (Rect){il, yy, ir, yy + 1}, p, code);
  }
}
static int arc(u32 h, int l, int t, int r, int b, int x0, int y0, int x1, int y1, int how);
int API RoundRect(u32 h, int l, int t, int r, int b, int ew, int eh) {
  GET(d, Dc, h, DC, 0);
  if (d->pathing) { // 네 모서리를 1/4 타원으로
    int w = r - l - 1, hh = b - t - 1; Pt v[68]; int k = 0; ew = MIN(ew, w); eh = MIN(eh, hh);
    for (int i = 0; i < 68; i++) { double z = 1.5707963267948966 * (i / 17 + (i % 17) / 16.0), c = cosine(z), s = sine(z); int right = i < 17 || i >= 51, top = i < 34; v[k++] = (Pt){near_int((right ? r - 1 - ew / 2.0 : l + ew / 2.0) + ew / 2.0 * c), near_int((top ? t + eh / 2.0 : b - 1 - eh / 2.0) - eh / 2.0 * s)}; }
    path_poly(d, v, k, 1); return 1;
  }
  Rect q = box_of(d, l, t, r - l, b - t);
  Paint p; u32 c = 0; Pen *e = pen_of(d, &c); int has = brush_of(d, d->brush, &p);
  int pw = e ? MAX(1, W_(d, e->width)) : 0;
  if (!e) { q.r--; q.b--; }
  if (e || has) round_shape(d, q, W_(d, ew), H_(d, eh), has ? &p : NULL, c, e != NULL, pw, rop2(d->rop));
  return 1;
}
int API Ellipse(u32 h, int l, int t, int r, int b) { return RoundRect(h, l, t, r, b, r > l ? r - l : l - r, b > t ? b - t : t - b); }
u32 API CreateRoundRectRgn(int l, int t, int r, int b, int ew, int eh) {
  Rgn *g = rgn_new(); int w = r - l, h = b - t; ew = MIN(ew, w); eh = MIN(eh, h);
  for (int y = 0; y < h; y++) { int k = y < eh / 2 ? y : y >= h - (eh - eh / 2) ? y - (h - eh) : -1, in = k < 0 || ew < 1 ? 0 : inset(ew, eh, k); rgn_add(g, &(Rect){l + in, t + y, r - in, t + y + 1}); }
  return handle(g);
}
u32 API CreateEllipticRgn(int l, int t, int r, int b) { return CreateRoundRectRgn(l, t, r, b, r - l, b - t); }
u32 API CreateEllipticRgnIndirect(const Rect *r) { return CreateEllipticRgn(r->l, r->t, r->r, r->b); }
/** 다각형 영역은 빈 비트맵에 그려 보고 칠해진 줄을 모은다 */
u32 API CreatePolyPolygonRgn(const Pt *v, const int *n, int k, int mode) {
  Rgn *g = rgn_new();
  int total = 0; Rect b = {0x7fffffff, 0x7fffffff, -0x7fffffff, -0x7fffffff};
  for (int i = 0; i < k; i++) total += n[i];
  for (int i = 0; i < total; i++) { b.l = MIN(b.l, v[i].x); b.r = MAX(b.r, v[i].x); b.t = MIN(b.t, v[i].y); b.b = MAX(b.b, v[i].y); }
  if (empty(&b) || b.r - b.l > 4096 || b.b - b.t > 4096) return handle(g);
  Dc *d = dc_new(MEM_DC); d->bm = bmp_new(b.r - b.l, b.b - b.t, 32);
  Pt *q = alloc(8 * total);
  for (int i = 0; i < total; i++) q[i] = (Pt){v[i].x - b.l, v[i].y - b.t};
  Paint p = {.color = 1};
  poly_fill(d, q, n, k, mode == 2, &p, 0xf0);
  for (int y = 0; y < d->bm->h; y++) { u32 *r = (u32 *)row(d->bm, y); for (int x = 0; x < d->bm->w; x++) if (r[x]) { int e = x; while (e < d->bm->w && r[e]) e++; rgn_add(g, &(Rect){b.l + x, b.t + y, b.l + e, b.t + y + 1}); x = e; } }
  release(q); bmp_free(d->bm); dc_free(d);
  return handle(g);
}
u32 API CreatePolygonRgn(const Pt *v, int n, int mode) { return CreatePolyPolygonRgn(v, &n, 1, mode); }

static int arc(u32 h, int l, int t, int r, int b, int x0, int y0, int x1, int y1, int how) {
  GET(d, Dc, h, DC, 0);
  double cx = (l + r) / 2.0, cy = (t + b) / 2.0, rx = (r - l) / 2.0, ry = (b - t) / 2.0;
  if (!rx || !ry) return 1;
  double a = angle(-(y0 - cy) / ry, (x0 - cx) / rx), e = angle(-(y1 - cy) / ry, (x1 - cx) / rx);
  if (d->arc == 2) { double s = a; a = e; e = s; }
  while (e <= a) e += 6.283185307179586;
  int n = (int)((e - a) * (rx + ry) / 4) + 8; if (n > 720) n = 720;
  Pt *v = alloc(8 * (n + 3)); int k = 0;
  for (int i = 0; i <= n; i++) { double z = a + (e - a) * i / n; v[k++] = (Pt){near_int(cx + rx * cosine(z) - (rx > 0 ? 0.5 : -0.5)), near_int(cy - ry * sine(z) - (ry > 0 ? 0.5 : -0.5))}; }
  if (how == 0) Polyline(h, v, k);
  else { if (how == 2) v[k++] = (Pt){(int)cx, (int)cy}; Polygon(h, v, k); }
  if (how == 3) { d->cx = v[k - 1].x; d->cy = v[k - 1].y; }
  release(v);
  return 1;
}
int API Arc(u32 h, int l, int t, int r, int b, int x0, int y0, int x1, int y1) { return arc(h, l, t, r, b, x0, y0, x1, y1, 0); }
int API ArcTo(u32 h, int l, int t, int r, int b, int x0, int y0, int x1, int y1) { return arc(h, l, t, r, b, x0, y0, x1, y1, 0); }
int API Chord(u32 h, int l, int t, int r, int b, int x0, int y0, int x1, int y1) { return arc(h, l, t, r, b, x0, y0, x1, y1, 1); }
int API Pie(u32 h, int l, int t, int r, int b, int x0, int y0, int x1, int y1) { return arc(h, l, t, r, b, x0, y0, x1, y1, 2); }
static int beziers(u32 h, const Pt *v, u32 n, int go) {
  GET(d, Dc, h, DC, 0);
  for (u32 i = 0; i + 3 < n; i += 3) {
    Pt q[33];
    for (int k = 0; k <= 32; k++) { double t = k / 32.0, s = 1 - t, a = s * s * s, b = 3 * s * s * t, c = 3 * s * t * t, e = t * t * t; q[k] = (Pt){near_int(a * v[i].x + b * v[i + 1].x + c * v[i + 2].x + e * v[i + 3].x), near_int(a * v[i].y + b * v[i + 1].y + c * v[i + 2].y + e * v[i + 3].y)}; }
    if (d->pathing) { if (!i && !go) path_put(d, q[0].x, q[0].y, 6); d->fresh = 0; for (int k = 1; k < 33; k++) path_put(d, q[k].x, q[k].y, 2); }
    else Polyline(h, q, 33);
  }
  return 1;
}
int API PolyBezier(u32 h, const Pt *v, u32 n) { int r = beziers(h, v, n, 0); GET(d, Dc, h, DC, 0); d->fresh = 1; return r; }
int API PolyBezierTo(u32 h, const Pt *v, u32 n) { GET(d, Dc, h, DC, 0); Pt *q = alloc(8 * (n + 1)); q[0] = (Pt){d->cx, d->cy}; memcpy(q + 1, v, 8 * n); beziers(h, q, n + 1, d->npath && !d->fresh); d->cx = v[n - 1].x; d->cy = v[n - 1].y; release(q); return 1; }
int API ExtFloodFill(u32 h, int x, int y, u32 color, u32 how) {
  GET(d, Dc, h, DC, 0);
  x = X_(d, x) + d->ox; y = Y_(d, y) + d->oy; color = swap_rb(color) & 0xffffff;
  Paint p;
  if (!in_clip(d, x, y) || !brush_of(d, d->brush, &p)) return 0;
  Bitmap *b = d->bm;
  #define INSIDE(x, y) ((rd(b, x, y) == color) == (how == 1))
  if (!INSIDE(x, y)) return 0;
  Rect box = eff(d)->box; int w = box.r - box.l, hh = box.b - box.t;
  u8 *seen = alloc(w * hh); int cap = 1024, n = 0; Pt *st = alloc(8 * cap);
  st[n++] = (Pt){x, y};
  while (n) {
    Pt q = st[--n];
    if (seen[(q.y - box.t) * w + q.x - box.l]) continue;
    int l = q.x, r = q.x;
    while (l > box.l && INSIDE(l - 1, q.y) && in_clip(d, l - 1, q.y)) l--;
    while (r + 1 < box.r && INSIDE(r + 1, q.y) && in_clip(d, r + 1, q.y)) r++;
    for (int i = l; i <= r; i++) seen[(q.y - box.t) * w + i - box.l] = 1;
    for (int s = -1; s <= 1; s += 2) {
      int yy = q.y + s, on = 0;
      if (yy < box.t || yy >= box.b) continue;
      for (int i = l; i <= r; i++) {
        int k = !seen[(yy - box.t) * w + i - box.l] && INSIDE(i, yy) && in_clip(d, i, yy);
        if (k && !on) { if (n == cap) st = HeapReAlloc(NULL, 0, st, 8 * (cap *= 2)); st[n++] = (Pt){i, yy}; }
        on = k;
      }
    }
  }
  for (int j = 0; j < hh; j++) for (int i = 0; i < w; i++) if (seen[j * w + i]) { int e = i; while (e < w && seen[j * w + e]) e++; Rect r = {box.l + i, box.t + j, box.l + e, box.t + j + 1}; fill_clip(b, &r, &p, 0xf0); i = e; }
  release(seen); release(st);
  return 1;
}
int API FloodFill(u32 h, int x, int y, u32 c) { return ExtFloodFill(h, x, y, c, 0); }
int API BeginPath(u32 h) { GET(d, Dc, h, DC, 0); d->pathing = d->fresh = 1; d->npath = 0; return 1; }
int API EndPath(u32 h) { GET(d, Dc, h, DC, 0); if (!d->pathing) return 0; d->pathing = 0; return 1; }
int API AbortPath(u32 h) { GET(d, Dc, h, DC, 0); d->pathing = d->npath = 0; return 1; }
int API CloseFigure(u32 h) { GET(d, Dc, h, DC, 0); if (!d->pathing) return 0; if (d->npath) d->ptype[d->npath - 1] |= 1; d->fresh = 1; return 1; }
/** 길을 도형별 점의 수로 나눈다. 다 쓰면 release */
static int *figures(Dc *d, int *k) { int *n = alloc(4 * d->npath + 4); *k = 0; for (int i = 0; i < d->npath; i++) { if (d->ptype[i] == 6) ++*k; n[*k - 1]++; } return n; }
static int path_ink(u32 h, int how) { // 1 선, 2 안쪽. 그리고 나면 길은 없어진다
  GET(d, Dc, h, DC, 0); int k, all = d->npath, *n = figures(d, &k); const Pt *v = d->path; if (d->pathing) { release(n); return 0; }
  if (how & 2) { u32 o = SelectObject(h, stock[8]); polygons(h, v, n, k); SelectObject(h, o); }
  if (how & 1) for (int i = 0, at = 0; i < k; at += n[i++]) { Polyline(h, v + at, n[i]); if (d->ptype[at + n[i] - 1] & 1) { Pt e[2] = {v[at + n[i] - 1], v[at]}; Polyline(h, e, 2); } }
  release(n); d->npath = 0; return 1;
}
int API StrokePath(u32 h) { return path_ink(h, 1); }
int API FillPath(u32 h) { return path_ink(h, 2); }
int API StrokeAndFillPath(u32 h) { return path_ink(h, 3); }
int API FlattenPath(u32 h) { return 1; } // 처음부터 곧은 선으로만 담는다
int API WidenPath(u32 h) { return 1; }
int API GetPath(u32 h, Pt *v, u8 *t, int n) { GET(d, Dc, h, DC, -1); if (d->pathing) return -1; if (!n) return d->npath; if (n < d->npath) return -1; memcpy(v, d->path, 8 * d->npath); memcpy(t, d->ptype, d->npath); return d->npath; }
u32 API PathToRegion(u32 h) {
  GET(d, Dc, h, DC, 0); if (d->pathing || !d->npath) return 0;
  int k, *n = figures(d, &k); Pt *v = alloc(8 * d->npath); for (int i = 0; i < d->npath; i++) v[i] = (Pt){X_(d, d->path[i].x), Y_(d, d->path[i].y)};
  u32 r = CreatePolyPolygonRgn(v, n, k, d->fill); release(n); release(v); d->npath = 0; return r;
}
int API SelectClipPath(u32 h, int mode) { u32 r = PathToRegion(h); if (!r) return 0; int e = ExtSelectClipRgn(h, r, mode); DeleteObject(r); return e != 0; }
int API LineDDA(int x0, int y0, int x1, int y1, void (STD *f)(int, int, u32), u32 v) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1, sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx - dy;
  while (x0 != x1 || y0 != y1) { f(x0, y0, v); int k = 2 * e; if (k > -dy) { e -= dy; x0 += sx; } if (k < dx) { e += dx; y0 += sy; } }
  return 1;
}

// ---- 글자 ----

static int same_name(const wch *a, const char *b) { while (*b && low(*a) == *b) a++, b++; return !*b; }
static int is_fixed(const wch *f) { static const char *n[] = {"courier", "fixedsys", "terminal", "consolas", "lucida console", "monospace", "bitstream vera sans mono", "dejavu sans mono", "gulimche", "dotumche"}; for (u32 i = 0; i < countof(n); i++) if (same_name(f, n[i])) return 1; return 0; }
u32 API CreateFontIndirectW(const void *lf) {
  Font *f = alloc(sizeof *f);
  f->type = FONT;
  memcpy(&f->lf, lf, sizeof f->lf);
  int h = f->lf.h ? f->lf.h : -12, fixed = is_fixed(f->lf.face) || (!f->lf.face[0] && (f->lf.pf & 3) == 1);
  // 양수는 줄 높이, 음수는 글자 크기. Tahoma와 비슷하게 줄 높이를 글자 크기의 약 1.2배로 둔다
  f->em = h < 0 ? -h : MAX(1, (h * 10 + 6) / 12);
  if (f->em > 400) f->em = 400;
  f->asc = (f->em * 100 + 50) / 100; f->desc = MAX(1, (f->em * 21 + 50) / 100);
  if (h > 0) { f->desc = MAX(1, h - f->asc); f->asc = h - f->desc; }
  f->face = fixed ? 2 : f->lf.weight >= 600 ? 1 : 0;
  f->cell = fixed ? MAX(1, f->lf.w ? f->lf.w : (f->em * 6 + 5) / 10) : 0;
  f->sx = fixed ? 1000 : f->lf.w ? MIN(3000, f->lf.w * 2000 / f->em) : 930;
  return handle(f);
}
static void widen_lf(wch *d, const u8 *lf) { memcpy(d, lf, 28); for (int i = 0; i < 32; i++) d[14 + i] = lf[28 + i]; }
u32 API CreateFontIndirectA(const void *lf) { wch t[46]; widen_lf(t, lf); return CreateFontIndirectW(t); }
u32 API CreateFontIndirectExW(const void *lf) { return CreateFontIndirectW(lf); }
u32 API CreateFontW(int h, int w, int e, int o, int wt, u32 it, u32 ul, u32 st, u32 cs, u32 op, u32 cp, u32 q, u32 pf, const wch *f) {
  struct { int v[5]; u8 b[8]; wch face[32]; } lf = {{h, w, e, o, wt}, {it, ul, st, cs, op, cp, q, pf}};
  for (int i = 0; f && f[i] && i < 31; i++) lf.face[i] = f[i];
  return CreateFontIndirectW(&lf);
}
u32 API CreateFontA(int h, int w, int e, int o, int wt, u32 it, u32 ul, u32 st, u32 cs, u32 op, u32 cp, u32 q, u32 pf, const char *f) {
  wch t[32] = {0}; for (int i = 0; f && f[i] && i < 31; i++) t[i] = (u8)f[i];
  return CreateFontW(h, w, e, o, wt, it, ul, st, cs, op, cp, q, pf, t);
}
static Glyph *load(Font *f, wch c) {
  struct { int adv, left, top, w, h; u8 cover[]; } *t = NULL;
  int cap = 32 + (f->em * 2 + 4) * (f->em * 2 + 4) * MAX(1, f->sx / 1000), face = f->face;
  t = alloc(cap);
  int ok = ZhGlyph(face, f->em, f->sx, c, t, cap);
  if (!ok && face) ok = ZhGlyph(0, f->em, f->sx, c, t, cap); // 굵은 글꼴과 고정폭 글꼴에 없는 글자는 보통 글꼴에서
  int thick = ok && face == 1 && f->lf.weight >= 600 && c > 0xff;
  if (!ok) { // 없는 글자는 빈 네모
    int w = f->em / 2 + 1, h = f->em * 7 / 10;
    t->adv = (w + 2) * 64; t->left = 1; t->top = -h; t->w = w; t->h = h;
    if (c <= ' ') t->w = t->h = 0;
    for (int y = 0; y < t->h; y++) for (int x = 0; x < w; x++) t->cover[y * w + x] = !y || !x || y == h - 1 || x == w - 1 ? 160 : 0;
  }
  Glyph *g = alloc(sizeof *g + (t->w + 1) * t->h);
  g->adv = (t->adv + 32) >> 6; g->left = t->left; g->top = t->top; g->w = t->w + thick; g->h = t->h;
  for (int y = 0; y < t->h; y++) for (int x = 0; x < g->w; x++) {
    int a = x < t->w ? t->cover[y * t->w + x] : 0, b = thick && x ? t->cover[y * t->w + x - 1] : 0;
    g->cover[y * g->w + x] = MAX(a, b);
  }
  if (f->cell) { int wide = c >= 0x1100 && (c < 0x2000 || (c >= 0x3000 && c < 0xfb00) || c >= 0xff00); int cell = f->cell * (wide ? 2 : 1); g->left += (cell - g->adv) / 2; g->adv = cell; }
  release(t);
  return g;
}
static Glyph *glyph(Font *f, wch c) {
  if (c < 32) c = c == 9 || c == 10 || c == 13 ? 32 : c;
  if (c < 256) { if (!f->ascii[c]) f->ascii[c] = load(f, c); return f->ascii[c]; }
  int lo = 0, hi = f->nmore;
  while (lo < hi) { int m = (lo + hi) / 2; if (f->more[m].c < c) lo = m + 1; else hi = m; }
  if (lo < f->nmore && f->more[lo].c == c) return f->more[lo].g;
  if (!(f->nmore & 63)) f->more = f->more ? HeapReAlloc(NULL, 0, f->more, (f->nmore + 64) * 8) : alloc(512);
  for (int i = f->nmore; i > lo; i--) f->more[i] = f->more[i - 1];
  f->nmore++;
  f->more[lo].c = c; f->more[lo].g = load(f, c);
  return f->more[lo].g;
}
static Font *font_of(Dc *d) { Font *f = obj(d->font, FONT); return f ? f : obj(stock[13], FONT); }
static int text_w(Dc *d, Font *f, const wch *s, int n, const int *dx) {
  int w = 0, sp = 0;
  for (int i = 0; i < n; i++) { w += dx ? W_(d, dx[i]) : glyph(f, s[i])->adv + d->extra; sp += s[i] == ' '; }
  return d->justn && !dx ? w + d->just * sp / d->justn : w;
}
static int out_text(u32 h, int x, int y, u32 opt, const Rect *rc, const wch *s, u32 n, const int *dx) {
  GET(d, Dc, h, DC, 0);
  Font *f = font_of(d);
  if (d->align & 1) { x = d->cx; y = d->cy; }
  int px = X_(d, x) + d->ox, py = Y_(d, y) + d->oy, w = text_w(d, f, s, n, dx), hh = f->asc + f->desc;
  if ((d->align & 6) == 6) { px -= w / 2; } else if (d->align & 2) { px -= w; if (d->align & 1) d->cx -= w; } else if (d->align & 1) d->cx += w;
  if ((d->align & 24) == 24) py -= f->asc; else if (d->align & 8) py -= hh;
  Rect box = {0};
  if (rc) box = box_of(d, rc->l, rc->t, rc->r - rc->l, rc->b - rc->t);
  if (rc && opt & 2) { Paint p = {.color = d->back}; fill(d, box, &p, 0xf0); }
  else if (d->bk == 2 && n) { Paint p = {.color = d->back}; Rect r = {px, py, px + w, py + hh}; if (!(rc && opt & 4) || cross(&r, &r, &box)) fill(d, r, &p, 0xf0); }
  Rgn *g = eff(d);
  Bitmap *b = d->bm;
  int base = py + f->asc, sp = 0, sx = px;
  for (u32 i = 0; i < n; i++) {
    Glyph *q = glyph(f, s[i]);
    Rect r = {px + q->left, base + q->top, px + q->left + q->w, base + q->top + q->h}, c;
    if (f->lf.it) r.r += f->em / 5;
    if (s[i] != ' ' && cross(&c, &r, &g->box)) for (int k = 0; k < g->n; k++) {
      if (!cross(&c, &r, &g->r[k]) || (rc && opt & 4 && !cross(&c, &c, &box))) continue;
      for (int yy = c.t; yy < c.b; yy++) {
        int lean = f->lf.it ? (base - yy) / 5 : 0;
        for (int xx = c.l; xx < c.r; xx++) {
          int u = xx - r.l - lean;
          if ((u32)u >= (u32)q->w) continue;
          u32 a = q->cover[(yy - r.t) * q->w + u];
          if (!a) continue;
          if (b->bpp <= 8) { if (a > 110) wr(b, xx, yy, d->text); continue; }
          if (a > 250) { wr(b, xx, yy, d->text); continue; }
          u32 o = rd(b, xx, yy), z = 0;
          for (int j = 0; j < 24; j += 8) z |= (((d->text >> j & 255) * a + (o >> j & 255) * (255 - a)) / 255) << j;
          wr(b, xx, yy, z);
        }
      }
    }
    px += dx ? W_(d, dx[i]) : q->adv + d->extra;
    if (s[i] == ' ' && d->justn && !dx) { px += d->just * (sp + 1) / d->justn - d->just * sp / d->justn; sp++; }
  }
  Paint p = {.color = d->text};
  int thin = MAX(1, f->em / 14);
  if (f->lf.ul) fill(d, (Rect){sx, base + 1, sx + w, base + 1 + thin}, &p, 0xf0);
  if (f->lf.st) fill(d, (Rect){sx, base - f->em * 3 / 10, sx + w, base - f->em * 3 / 10 + thin}, &p, 0xf0);
  return 1;
}
static wch *widen(const char *s, int n) { wch *w = alloc(2 * n + 2); for (int i = 0; i < n; i++) w[i] = (u8)s[i]; return w; }
int API ExtTextOutW(u32 h, int x, int y, u32 opt, const Rect *r, const wch *s, u32 n, const int *dx) { return out_text(h, x, y, opt, r, s, n, dx); }
int API ExtTextOutA(u32 h, int x, int y, u32 opt, const Rect *r, const char *s, u32 n, const int *dx) { wch *w = widen(s, n); int k = out_text(h, x, y, opt, r, w, n, dx); release(w); return k; }
int API TextOutW(u32 h, int x, int y, const wch *s, int n) { return out_text(h, x, y, 0, NULL, s, n, NULL); }
int API TextOutA(u32 h, int x, int y, const char *s, int n) { return ExtTextOutA(h, x, y, 0, NULL, s, n, NULL); }
typedef struct { int x, y, n; void *s; u32 opt; Rect rc; int *dx; } PolyText;
int API PolyTextOutW(u32 h, const PolyText *p, int n) { while (n--) { ExtTextOutW(h, p->x, p->y, p->opt, &p->rc, p->s, p->n, p->dx); p++; } return 1; }
int API GetTextExtentExPointW(u32 h, const wch *s, int n, int max, int *fit, int *dx, Pt *size) {
  GET(d, Dc, h, DC, 0);
  Font *f = font_of(d);
  int w = 0, k = 0;
  for (int i = 0; i < n; i++) { w += glyph(f, s[i])->adv + d->extra; int v = plain(d) ? w : MulDiv(w, d->wex, d->vex); if (v <= max) { k = i + 1; if (dx) dx[i] = v; } }
  if (fit) *fit = k;
  if (size) { size->x = text_w(d, f, s, n, NULL); size->y = f->asc + f->desc; if (!plain(d)) { size->x = MulDiv(size->x, d->wex, d->vex); size->y = MulDiv(size->y, d->wey, d->vey); if (size->x < 0) size->x = -size->x; if (size->y < 0) size->y = -size->y; } }
  return 1;
}
int API GetTextExtentExPointA(u32 h, const char *s, int n, int max, int *fit, int *dx, Pt *size) { wch *w = widen(s, n); int k = GetTextExtentExPointW(h, w, n, max, fit, dx, size); release(w); return k; }
int API GetTextExtentPoint32W(u32 h, const wch *s, int n, Pt *z) { return GetTextExtentExPointW(h, s, n, 0, NULL, NULL, z); }
int API GetTextExtentPointW(u32 h, const wch *s, int n, Pt *z) { return GetTextExtentPoint32W(h, s, n, z); }
int API GetTextExtentPoint32A(u32 h, const char *s, int n, Pt *z) { return GetTextExtentExPointA(h, s, n, 0, NULL, NULL, z); }
int API GetTextExtentPointA(u32 h, const char *s, int n, Pt *z) { return GetTextExtentPoint32A(h, s, n, z); }
int API GetCharWidth32W(u32 h, u32 a, u32 b, int *p) { GET(d, Dc, h, DC, 0); for (u32 c = a; c <= b; c++) *p++ = glyph(font_of(d), c)->adv; return 1; }
int API GetCharWidth32A(u32 h, u32 a, u32 b, int *p) { return GetCharWidth32W(h, a, b, p); }
int API GetCharWidthW(u32 h, u32 a, u32 b, int *p) { return GetCharWidth32W(h, a, b, p); }
int API GetCharWidthA(u32 h, u32 a, u32 b, int *p) { return GetCharWidth32W(h, a, b, p); }
typedef struct { int a; u32 b; int c; } Abc;
int API GetCharABCWidthsW(u32 h, u32 a, u32 b, Abc *p) { GET(d, Dc, h, DC, 0); for (u32 c = a; c <= b; c++, p++) { Glyph *g = glyph(font_of(d), c); p->a = g->w ? g->left : 0; p->b = MAX(1, g->w); p->c = g->adv - p->a - (int)p->b; } return 1; }
int API GetCharABCWidthsA(u32 h, u32 a, u32 b, Abc *p) { return GetCharABCWidthsW(h, a, b, p); }
int API GetCharWidthI(u32 h, u32 a, u32 n, const u16 *i, int *p) { GET(d, Dc, h, DC, 0); for (u32 k = 0; k < n; k++) p[k] = glyph(font_of(d), i ? i[k] : a + k)->adv; return 1; }
static void metrics(Font *f, int *m, u8 *t) {
  int sum = 0; for (int c = 'a'; c <= 'z'; c++) sum += glyph(f, c)->adv + glyph(f, c - 32)->adv;
  int ave = f->cell ? f->cell : (glyph(f, 'x')->adv * 0 + (sum + 26) / 52);
  int v[11] = {f->asc + f->desc, f->asc, f->desc, MAX(0, f->asc + f->desc - f->em), 0, ave, f->cell ? f->cell * 2 : f->em * 2, f->lf.weight ? f->lf.weight : 400, 0, 96, 96};
  memcpy(m, v, 44);
  t[0] = f->lf.it; t[1] = f->lf.ul; t[2] = f->lf.st; t[3] = f->cell ? 0x36 : 0x27; t[4] = f->lf.cs == 1 ? 0 : f->lf.cs; // 0x01은 "폭이 여러 가지"라는 뜻
}
int API GetTextMetricsW(u32 h, int *m) { GET(d, Dc, h, DC, 0); static const u16 c[4] = {0x20, 0xfffd, 0x1f, 0x20}; metrics(font_of(d), m, (u8 *)m + 52); memcpy(m + 11, c, 8); return 1; }
int API GetTextMetricsA(u32 h, int *m) { GET(d, Dc, h, DC, 0); static const u8 c[4] = {0x20, 0xff, 0x1f, 0x20}; metrics(font_of(d), m, (u8 *)m + 48); memcpy(m + 11, c, 4); return 1; }
u32 API GetOutlineTextMetricsW(u32 h, u32 n, void *p) { return 0; }
u32 API GetOutlineTextMetricsA(u32 h, u32 n, void *p) { return 0; }
int API GetTextFaceW(u32 h, int n, wch *p) { GET(d, Dc, h, DC, 0); Font *f = font_of(d); const wch *s = f->lf.face[0] ? f->lf.face : f->cell ? L"Fixedsys" : L"System"; int k = lenw(s) + 1; if (!p) return k; if (k > n) k = n; memcpy(p, s, 2 * k); p[k - 1] = 0; return k; }
int API GetTextFaceA(u32 h, int n, char *p) { wch t[33]; int k = GetTextFaceW(h, 33, t); if (!p) return k; if (k > n) k = n; for (int i = 0; i < k; i++) p[i] = t[i]; p[k - 1] = 0; return k; }
int API GetTextCharset(u32 h) { return 0; }
int API GetTextCharsetInfo(u32 h, void *p, u32 f) { if (p) memset(p, 0, 24); return 0; }
int API TranslateCharsetInfo(u32 v, u32 *p, u32 f) { memset(p, 0, 32); p[0] = f == 1 ? v & 255 : 0; p[1] = 1252; p[6] = 1; return 1; }
u32 API GetFontData(u32 h, u32 t, u32 o, void *p, u32 n) { return ~0u; }
u32 API GetFontLanguageInfo(u32 h) { return 0; }
u32 API GetGlyphIndicesW(u32 h, const wch *s, int n, u16 *p, u32 f) { u8 t[2048]; for (int i = 0; i < n; i++) p[i] = ZhGlyph(0, 8, 1000, s[i], t, sizeof t) ? s[i] : f & 1 ? 0xffff : 0; return n; }
u32 API GetGlyphIndicesA(u32 h, const char *s, int n, u16 *p, u32 f) { for (int i = 0; i < n; i++) p[i] = (u8)s[i]; return n; }
u32 API GetGlyphOutlineW(u32 h, u32 c, u32 f, void *m, u32 n, void *p, const void *x) { return ~0u; }
u32 API GetGlyphOutlineA(u32 h, u32 c, u32 f, void *m, u32 n, void *p, const void *x) { return ~0u; }
u32 API GetKerningPairsW(u32 h, u32 n, void *p) { return 0; }
u32 API GetKerningPairsA(u32 h, u32 n, void *p) { return 0; }
u32 API GetCharacterPlacementW(u32 h, const wch *s, int n, int max, void *r, u32 f) { Pt z; GetTextExtentPoint32W(h, s, n, &z); return z.x | z.y << 16; }
u32 API GetFontUnicodeRanges(u32 h, u32 *p) { if (p) { p[0] = 28; p[1] = 0; p[2] = 0x5f + 11172; p[3] = 2; p[4] = 0x20 | 0x5f << 16; p[5] = 0xac00 | 11172 << 16; } return 24; }
static const wch *const NAMES[] = {L"Tahoma", L"MS Shell Dlg", L"MS Sans Serif", L"Arial", L"Times New Roman", L"Courier New", L"Fixedsys", L"System", L"Pretendard"};
static int enum_fonts(u32 h, const wch *want, void *cb, u32 v, int wide) {
  GET(d, Dc, h, DC, 0);
  int r = 1;
  for (u32 i = 0; i < countof(NAMES) && r; i++) {
    int same = 1; if (want && want[0]) { const wch *a = want, *b = NAMES[i]; while (*a && low(*a) == low(*b)) a++, b++; same = !*a && !*b; }
    if (!same) continue;
    u32 f = make_font(12, NAMES[i]); Font *q = obj(f, FONT);
    struct { int m[11]; wch c[4]; u8 t[5]; u8 pad[3]; u32 more[4]; } tw = {0}; struct { int m[11]; u8 c[4]; u8 t[5]; u8 pad[3]; u32 more[4]; } ta = {0};
    metrics(q, tw.m, tw.t); metrics(q, ta.m, ta.t); tw.c[0] = ta.c[0] = 32; tw.c[1] = 0xfffd; ta.c[1] = 255;
    u8 lf[356] = {0}; q->lf.pf = q->cell ? 0x31 : 0x22; memcpy(lf, &q->lf, 28);
    for (int k = 0; k < 32; k++) if (wide) { ((wch *)(lf + 28))[k] = ((wch *)(lf + 92))[k] = NAMES[i][k]; if (!NAMES[i][k]) break; } else { lf[28 + k] = lf[60 + k] = NAMES[i][k]; if (!NAMES[i][k]) break; }
    r = ((int (STD *)(void *, void *, u32, u32))cb)(lf, wide ? (void *)&tw : (void *)&ta, 4, v);
    DeleteObject(f);
  }
  return r;
}
int API EnumFontFamiliesExW(u32 h, const void *lf, void *cb, u32 v, u32 f) { return enum_fonts(h, lf ? (wch *)((u8 *)lf + 28) : NULL, cb, v, 1); }
int API EnumFontFamiliesExA(u32 h, const void *lf, void *cb, u32 v, u32 f) { wch t[33] = {0}; for (int i = 0; lf && i < 32; i++) t[i] = ((u8 *)lf)[28 + i]; return enum_fonts(h, t, cb, v, 0); }
int API EnumFontFamiliesW(u32 h, const wch *n, void *cb, u32 v) { return enum_fonts(h, n, cb, v, 1); }
int API EnumFontFamiliesA(u32 h, const char *n, void *cb, u32 v) { wch t[33] = {0}; for (int i = 0; n && n[i] && i < 32; i++) t[i] = (u8)n[i]; return enum_fonts(h, t, cb, v, 0); }
int API EnumFontsW(u32 h, const wch *n, void *cb, u32 v) { return enum_fonts(h, n, cb, v, 1); }
int API EnumFontsA(u32 h, const char *n, void *cb, u32 v) { return EnumFontFamiliesA(h, n, cb, v); }
int API AddFontResourceW(const wch *p) { return 0; }
int API AddFontResourceA(const char *p) { return 0; }
int API AddFontResourceExW(const wch *p, u32 f, void *r) { return 0; }
int API RemoveFontResourceW(const wch *p) { return 0; }
int API RemoveFontResourceA(const char *p) { return 0; }
int API RemoveFontResourceExW(const wch *p, u32 f, void *r) { return 0; }
int API GetFontResourceInfoW(const wch *p, u32 *n, void *b, u32 t) { return 0; }
u32 API AddFontMemResourceEx(void *p, u32 n, void *r, u32 *k) { return 0; }

// ---- 색판. 화면이 모든 색을 보여 주므로 이름만 있다 ----

typedef struct { int type, stock, n; u32 c[]; } Pal;
u32 API CreatePalette(const u16 *p) { int n = p[1]; Pal *q = alloc(sizeof *q + 4 * n); q->type = PAL; q->n = n; memcpy(q->c, p + 2, 4 * n); return handle(q); }
u32 API CreateHalftonePalette(u32 dc) { u16 t[2] = {0x300, 0}; return CreatePalette(t); }
u32 API SelectPalette(u32 h, u32 p, int f) { GET(d, Dc, h, DC, 0); u32 o = d->pal; d->pal = p; return o; }
u32 API RealizePalette(u32 h) { return 0; }
u32 API GetPaletteEntries(u32 h, u32 a, u32 n, u32 *p) { GET(q, Pal, h, PAL, 0); u32 k = 0; for (; k < n && (int)(a + k) < q->n; k++) if (p) p[k] = q->c[a + k]; return p ? k : (u32)q->n; }
u32 API SetPaletteEntries(u32 h, u32 a, u32 n, const u32 *p) { GET(q, Pal, h, PAL, 0); u32 k = 0; for (; k < n && (int)(a + k) < q->n; k++) q->c[a + k] = p[k]; return k; }
int API ResizePalette(u32 h, u32 n) { return 0; }
int API AnimatePalette(u32 h, u32 a, u32 n, const u32 *p) { return SetPaletteEntries(h, a, n, p) != 0; }
u32 API GetNearestPaletteIndex(u32 h, u32 c) { GET(q, Pal, h, PAL, ~0u); int best = 0x7fffffff, k = 0; for (int i = 0; i < q->n; i++) { int s = 0; for (int j = 0; j < 24; j += 8) { int e = (int)(q->c[i] >> j & 255) - (int)(c >> j & 255); s += e * e; } if (s < best) best = s, k = i; } return k; }
u32 API GetSystemPaletteEntries(u32 h, u32 a, u32 n, u32 *p) { for (u32 i = 0; p && i < n; i++) p[i] = swap_rb(a + i < 16 ? VGA[a + i] : 0); return n; }
u32 API GetSystemPaletteUse(u32 h) { return 1; }
u32 API SetSystemPaletteUse(u32 h, u32 u) { return 1; }

// ---- 인쇄와 그림 파일(메타파일)은 없다고 답한다 ----

int API StartDocW(u32 h, const void *p) { return 0; }
int API StartDocA(u32 h, const void *p) { return 0; }
int API EndDoc(u32 h) { return 0; }
int API AbortDoc(u32 h) { return 0; }
int API StartPage(u32 h) { return 0; }
int API EndPage(u32 h) { return 0; }
int API SetAbortProc(u32 h, void *p) { return 1; }
int API Escape(u32 h, int f, int n, const void *a, void *b) { return 0; }
int API ExtEscape(u32 h, int f, int n, const void *a, int m, void *b) { return 0; }
u32 API CreateMetaFileW(const wch *p) { return 0; }
u32 API CreateMetaFileA(const char *p) { return 0; }
u32 API CloseMetaFile(u32 h) { return 0; }
int API DeleteMetaFile(u32 h) { return 0; }
int API PlayMetaFile(u32 h, u32 m) { return 0; }
u32 API SetMetaFileBitsEx(u32 n, const void *p) { return 0; }
u32 API GetMetaFileBitsEx(u32 h, u32 n, void *p) { return 0; }
u32 API CreateEnhMetaFileW(u32 h, const wch *p, const void *r, const wch *d) { return 0; }
u32 API CloseEnhMetaFile(u32 h) { return 0; }
int API DeleteEnhMetaFile(u32 h) { return 0; }
int API PlayEnhMetaFile(u32 h, u32 m, const Rect *r) { return 0; }
u32 API GetEnhMetaFileW(const wch *p) { return 0; }
u32 API GetEnhMetaFileHeader(u32 h, u32 n, void *p) { return 0; }
u32 API GetEnhMetaFileBits(u32 h, u32 n, void *p) { return 0; }
u32 API SetEnhMetaFileBits(u32 n, const void *p) { return 0; }
u32 API CopyEnhMetaFileW(u32 h, const wch *p) { return 0; }
u32 API SetWinMetaFileBits(u32 n, const void *p, u32 h, const void *m) { return 0; }
int API EnumMetaFile(u32 h, u32 m, void *f, u32 v) { return 0; }
int API EnumEnhMetaFile(u32 h, u32 m, void *f, void *v, const Rect *r) { return 0; }
int API ChoosePixelFormat(u32 h, const void *p) { return 0; }
int API SetPixelFormat(u32 h, int i, const void *p) { return 0; }
int API GetPixelFormat(u32 h) { return 0; }
int API DescribePixelFormat(u32 h, int i, u32 n, void *p) { return 0; }
int API SwapBuffers(u32 h) { return 0; }
int API GetICMProfileW(u32 h, u32 *n, wch *p) { return 0; }
int API SetICMMode(u32 h, int m) { return 1; }
#include "gdi_more.h"
