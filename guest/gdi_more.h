// 드물게 쓰이는 그리기: 번지는 색, 기울여 옮기기, 여러 꼴이 섞인 선

typedef struct { int x, y; u16 r, g, b, a; } Vertex;
static u32 mixed(const Vertex *a, const Vertex *b, int k, int n) {
  #define MIX_(f) ((a->f + (int)(((i64)b->f - a->f) * k / n)) >> 8 & 255)
  return MIX_(r) | MIX_(g) << 8 | MIX_(b) << 16;
}
static void one_box(u32 h, int l, int t, int r, int b, u32 c) { u32 o = SetDCBrushColor(h, c), s = SelectObject(h, stock[18]); PatBlt(h, l, t, r - l, b - t, 0xf00021); SelectObject(h, s); SetDCBrushColor(h, o); }
static void one_tri(u32 h, const Vertex *a, const Vertex *b, const Vertex *c) {
  int t = MIN(a->y, MIN(b->y, c->y)), e = MAX(a->y, MAX(b->y, c->y)), l = MIN(a->x, MIN(b->x, c->x)), r = MAX(a->x, MAX(b->x, c->x));
  i64 all = (i64)(b->x - a->x) * (c->y - a->y) - (i64)(b->y - a->y) * (c->x - a->x);
  if (!all) return;
  for (int y = t; y < e; y++) for (int x = l; x < r; x++) { // 세 꼭짓점에서 얼마나 가까운지로 색을 섞는다
    i64 u = (i64)(b->x - x) * (c->y - y) - (i64)(b->y - y) * (c->x - x), v = (i64)(c->x - x) * (a->y - y) - (i64)(c->y - y) * (a->x - x), w = all - u - v;
    if (all < 0 ? u > 0 || v > 0 || w > 0 : u < 0 || v < 0 || w < 0) continue;
    #define MIX3(f) ((u32)((a->f * u + b->f * v + c->f * w) / all) >> 8 & 255)
    SetPixelV(h, x, y, MIX3(r) | MIX3(g) << 8 | MIX3(b) << 16);
  }
}
int API GdiGradientFill(u32 h, const Vertex *v, u32 n, const u32 *m, u32 nm, u32 mode) {
  GET(d, Dc, h, DC, 0);
  if (!v || !m || mode > 2) return 0;
  for (; nm--; m += mode == 2 ? 3 : 2) {
    for (int i = 0; i < (mode == 2 ? 3 : 2); i++) if (m[i] >= n) return 0;
    const Vertex *a = v + m[0], *b = v + m[1];
    if (mode == 2) { one_tri(h, a, b, v + m[2]); continue; }
    if (mode == 0) { if (a->x > b->x) { const Vertex *t = a; a = b; b = t; } int w = b->x - a->x; for (int i = 0; i < w; i++) one_box(h, a->x + i, MIN(a->y, b->y), a->x + i + 1, MAX(a->y, b->y), mixed(a, b, i, w)); }
    else { if (a->y > b->y) { const Vertex *t = a; a = b; b = t; } int w = b->y - a->y; for (int i = 0; i < w; i++) one_box(h, MIN(a->x, b->x), a->y + i, MAX(a->x, b->x), a->y + i + 1, mixed(a, b, i, w)); }
  }
  return 1;
}
int API PlgBlt(u32 h, const Pt *p, u32 s, int sx, int sy, int w, int hh, u32 mask, int mx, int my) { // 세 꼭짓점이 정하는 기울어진 네모로 옮긴다
  i64 ax = p[1].x - p[0].x, ay = p[1].y - p[0].y, bx = p[2].x - p[0].x, by = p[2].y - p[0].y, all = ax * by - ay * bx;
  if (!all) return 0;
  int l = p[0].x + MIN(0, MIN(ax, MIN(bx, ax + bx))), r = p[0].x + MAX(0, MAX(ax, MAX(bx, ax + bx))), t = p[0].y + MIN(0, MIN(ay, MIN(by, ay + by))), b = p[0].y + MAX(0, MAX(ay, MAX(by, ay + by)));
  for (int y = t; y < b; y++) for (int x = l; x < r; x++) {
    i64 dx = x - p[0].x, dy = y - p[0].y, u = (dx * by - dy * bx) * w, v = (ax * dy - ay * dx) * hh;
    if (all < 0 ? u > 0 || v > 0 : u < 0 || v < 0) continue;
    u /= all; v /= all; if (u < w && v < hh) SetPixelV(h, x, y, GetPixel(s, sx + u, sy + v));
  }
  return 1;
}
int API PolyDraw(u32 h, const Pt *v, const u8 *t, int n) {
  Pt from = {0};
  for (int i = 0; i < n; i++) {
    int k = t[i] & 6;
    if (k == 6) { MoveToEx(h, v[i].x, v[i].y, NULL); from = v[i]; continue; }
    if (k == 2) LineTo(h, v[i].x, v[i].y); else if (k == 4 && i + 2 < n) { PolyBezierTo(h, v + i, 3); i += 2; } else return 0;
    if (t[i] & 1) LineTo(h, from.x, from.y);
  }
  return 1;
}
int API ScaleViewportExtEx(u32 h, int a, int b, int c, int e, Pt *o) { GET(d, Dc, h, DC, 0); if (!b || !e) return 0; return SetViewportExtEx(h, d->vex * a / b, d->vey * c / e, o); }
int API ScaleWindowExtEx(u32 h, int a, int b, int c, int e, Pt *o) { GET(d, Dc, h, DC, 0); if (!b || !e) return 0; return SetWindowExtEx(h, d->wex * a / b, d->wey * c / e, o); }
u32 API SetBoundsRect(u32 h, const Rect *r, u32 f) { return 5; }
u32 API GetBoundsRect(u32 h, Rect *r, u32 f) { return 1; }
int API GetDeviceGammaRamp(u32 h, u16 *p) { for (int k = 0; k < 768; k++) p[k] = (k & 255) * 257; return 1; }
int API SetDeviceGammaRamp(u32 h, const u16 *p) { return 1; }
int API AddFontResourceExA(const char *p, u32 f, void *r) { return 0; }
int API RemoveFontResourceExA(const char *p, u32 f, void *r) { return 0; }
u32 API CreateEnhMetaFileA(u32 h, const char *p, const void *r, const char *d) { return 0; }
u32 API GetEnhMetaFileA(const char *p) { return 0; }
u32 API GetMetaFileA(const char *p) { return 0; }
u32 API GetMetaFileW(const wch *p) { return 0; }
u32 API CopyMetaFileW(u32 h, const wch *p) { return 0; }
u32 API CopyMetaFileA(u32 h, const char *p) { return 0; }
u32 API CopyEnhMetaFileA(u32 h, const char *p) { return 0; }
u32 API GetWinMetaFileBits(u32 h, u32 n, void *p, int m, u32 d) { return 0; }
