// 보이는 곳 계산, 그릴 DC, 다시 그릴 자리

typedef struct { u32 dc; Wnd *w; u32 flags; u32 clip; } Lent; // 빌려준 DC
static Lent lent[256];

static void surface(Wnd *t) {
  int w = MAX(1, t->win.r - t->win.l), h = MAX(1, t->win.b - t->win.t);
  if (t->bmp && w <= t->bw && h <= t->bh && w * 2 > t->bw && h * 2 > t->bh) return;
  if (w > 4096) w = 4096;
  if (h > 4096) h = 4096;
  if (t->bmp && t->bw == w && t->bh == h) return;
  u32 b = CreateBitmap(w, h, 1, 32, NULL), old = t->bmp;
  if (old) {
    u32 *d = ZhBits(b), *s = ZhBits(old);
    for (int y = 0; y < MIN(h, t->bh); y++) memcpy(d + y * w, s + y * t->bw, 4 * MIN(w, t->bw));
  }
  t->bmp = b; t->bw = w; t->bh = h;
  if (old) { for (int i = 0; i < 256; i++) if (lent[i].dc && top_of(lent[i].w) == t) ZhWindowDC(lent[i].dc, b, 0, 0, ZhRgn(t->updh), lent[i].w); DeleteObject(old); }
}
/** 창에서 실제로 보이는 곳을 화면 좌표로 r에 넣는다. flags 1: 틀까지, 2: 자식을 뺀다, 8: 형제를 뺀다 */
static void visible(Wnd *w, u32 flags, u32 r) {
  if (!seen(w) || (top_of(w)->style & S_MIN && w != top_of(w))) { SetRectRgn(r, 0, 0, 0, 0); return; }
  Rect a = flags & 1 ? w->win : w->cli;
  for (Wnd *p = w; p && p != desk; p = p->parent) { if (p != w && !cross(&a, &a, &p->cli)) break; if (!cross(&a, &a, &p->win)) break; }
  SetRectRgn(r, a.l, a.t, a.r, a.b);
  if (empty(&a)) return;
  static u32 t; if (!t) t = CreateRectRgn(0, 0, 0, 0);
  Rect x;
  #define MINUS(q) if ((q)->style & S_VIS && !((q)->ex & E_CLEAR) && cross(&x, &(q)->win, &a)) { SetRectRgn(t, x.l, x.t, x.r, x.b); if ((q)->rgn) { OffsetRgn((q)->rgn, (q)->win.l, (q)->win.t); CombineRgn(t, t, (q)->rgn, 1); OffsetRgn((q)->rgn, -(q)->win.l, -(q)->win.t); } CombineRgn(r, r, t, 4); }
  if (flags & 2) for (Wnd *c = w->child; c; c = c->next) MINUS(c)
  for (Wnd *p = w; p->parent && p->parent != desk; p = p->parent)
    if (p != w ? p->style & S_SIBS : flags & 8) for (Wnd *c = p->parent->child; c && c != p; c = c->next) MINUS(c)
  for (Wnd *p = w; p && p != desk; p = p->parent) if (p->rgn) { OffsetRgn(p->rgn, p->win.l, p->win.t); CombineRgn(r, r, p->rgn, 1); OffsetRgn(p->rgn, -p->win.l, -p->win.t); }
}
/** 화면 좌표 영역 vis만 그릴 수 있는 DC */
static u32 make_dc(u32 old, Wnd *w, u32 vis, int full) {
  Wnd *t = top_of(w);
  if (t == hidden || w == hidden) t = w;
  surface(t);
  OffsetRgn(vis, -t->win.l, -t->win.t);
  Rect *o = full ? &w->win : &w->cli;
  return ZhWindowDC(old, t->bmp, o->l - t->win.l, o->t - t->win.t, ZhRgn(vis), w);
}
static u32 screen_bmp;
/** 화면 전체를 달라고 할 때만 창들을 한 장에 모은다 */
static void STD compose(void) {
  if (!screen_bmp) return;
  u32 *d = ZhBits(screen_bmp);
  for (int i = 0; i < SCREEN_W * SCREEN_H; i++) d[i] = 0x3a6ea5;
  Wnd *v[128]; int n = 0;
  for (Wnd *w = desk->child; w && n < 128; w = w->next) if ((w->style & (S_VIS | S_MIN)) == S_VIS && w->bmp) v[n++] = w;
  while (n--) {
    Wnd *w = v[n]; Rect r;
    u32 *s = ZhBits(w->bmp);
    if (cross(&r, &w->win, &desk->win)) for (int y = r.t; y < MIN(r.b, w->win.t + w->bh); y++) memcpy(d + y * SCREEN_W + r.l, s + (y - w->win.t) * w->bw + r.l - w->win.l, 4 * (MIN(r.r, w->win.l + w->bw) - r.l));
  }
}
static u32 clip_flags(Wnd *w, u32 f) { return (f & 1) | (f & 2) | (f & 0x10 ? 8 : 0); }
static u32 get_dc(Wnd *w, u32 clip, u32 f) { // f: DCX_
  u32 dc, old = 0;
  static u32 v; if (!v) v = CreateRectRgn(0, 0, 0, 0);
  if (w == desk) {
    if (!screen_bmp) screen_bmp = CreateBitmap(SCREEN_W, SCREEN_H, 1, 32, NULL);
    SetRectRgn(v, 0, 0, SCREEN_W, SCREEN_H);
    return ZhWindowDC(0, screen_bmp, 0, 0, ZhRgn(v), desk);
  }
  if (f & 0x10000) f = (f & 0x480 | (w->style & S_KIDS && !(w->style & S_MIN) ? 2 : 0) | (w->style & S_SIBS ? 0x10 : 0)); // 보통의 GetDC
  if (w->cls->style & 0x80 && is_child(w) && !(f & 1)) { w = w; }
  visible(w, clip_flags(w, f), v);
  if (clip) CombineRgn(v, v, clip, f & 0x40 ? 4 : 1);
  if (w->cls->style & 0x20 && !(f & 1)) old = w->dc;
  dc = make_dc(old, w, v, f & 1);
  if (!old) {
    for (int i = 0; i < 256; i++) if (!lent[i].dc) { lent[i] = (Lent){dc, w, f, clip}; break; }
    if (w->cls->style & 0x20 && !(f & 1)) w->dc = dc;
  }
  return dc;
}
/** 창이 움직이면 빌려 간 DC가 그릴 수 있는 곳도 바뀐다 */
static void refresh_dcs(Wnd *t) {
  static u32 v; if (!v) v = CreateRectRgn(0, 0, 0, 0);
  for (int i = 0; i < 256; i++) if (lent[i].dc && (!t || top_of(lent[i].w) == t)) { visible(lent[i].w, clip_flags(lent[i].w, lent[i].flags), v); make_dc(lent[i].dc, lent[i].w, v, lent[i].flags & 1); }
}
static int release_dc(u32 dc) {
  Wnd *w = ZhDcWindow(dc);
  if (!w) return 0;
  if (w->dc == dc) return 1;
  for (int i = 0; i < 256; i++) if (lent[i].dc == dc) lent[i].dc = 0;
  return DeleteDC(dc);
}
u32 API GetDC(u32 h) { if (!h) return get_dc(desk, 0, 0); WND(w, h, 0); return get_dc(w, 0, 0x10000); }
u32 API GetDCEx(u32 h, u32 clip, u32 f) { if (!h) return get_dc(desk, 0, 0); WND(w, h, 0); return get_dc(w, f & 0xc0 ? clip : 0, f | (f & 0x80000000 ? 0x10000 : 0)); }
u32 API GetWindowDC(u32 h) { if (!h) return get_dc(desk, 0, 0); WND(w, h, 0); return get_dc(w, 0, 1 | (w->style & S_SIBS ? 0x10 : 0)); }
int API ReleaseDC(u32 h, u32 dc) { return release_dc(dc); }
u32 API WindowFromDC(u32 dc) { return HW(ZhDcWindow(dc)); }

// ---- 다시 그릴 자리 ----

static void need_upd(Wnd *w) { if (!w->updh) { w->updh = CreateRectRgn(0, 0, 0, 0); w->upd = ZhRgn(w->updh); } }
/** r은 화면 좌표의 영역 */
static void invalidate(Wnd *w, u32 rgn, u32 f) {
  if (!seen(w) || w == desk) return;
  static u32 t[16]; static int depth;
  if (depth >= 16) return;
  if (!t[depth]) t[depth] = CreateRectRgn(0, 0, 0, 0);
  u32 v = t[depth];
  visible(w, w->style & S_SIBS ? 8 : 0, v);
  if (rgn) CombineRgn(v, v, rgn, 1);
  if (f & 1) {
    need_upd(w);
    if (CombineRgn(v, v, v, 5) != 1) {
      if (f & 0x400) w->ncdirty = 1;
      u32 n = v;
      if (w->style & S_KIDS && w->child) { visible(w, 2 | (w->style & S_SIBS ? 8 : 0), v); if (rgn) CombineRgn(v, v, rgn, 1); }
      if (CombineRgn(w->updh, w->updh, n, 2) != 1 && f & 4) w->erase = 1;
    }
    if (f & 0x400) w->ncdirty = 1;
  } else if (f & 8) {
    if (w->updh) CombineRgn(w->updh, w->updh, v, 4);
    if (w->updh && !w->upd->n && f & 0x20) w->erase = 0;
    if (f & 0x800 || !rgn) w->ncdirty = 0;
  }
  if (!(f & 0x40) && (f & 0x80 || !(w->style & S_KIDS))) { depth++; for (Wnd *c = w->child; c; c = c->next) if (c->style & S_VIS) invalidate(c, rgn, f & 1 ? (f & ~4) | 0x404 : f); depth--; }
}
static void paint_now(Wnd *w, int kids) {
  if (!seen(w)) return;
  if (w->ncdirty) { w->ncdirty = 0; SendMessageW(w->h, 0x85, 1, 0); }
  if (w->updh && w->upd->n) SendMessageW(w->h, 0xf, 0, 0);
  if (kids) for (Wnd *c = w->child, *n; c; c = n) { n = c->next; paint_now(c, 1); }
}
static void erase_now(Wnd *w) {
  if (w->ncdirty) { w->ncdirty = 0; SendMessageW(w->h, 0x85, 1, 0); }
  if (w->erase && w->updh && w->upd->n) { u32 dc = get_dc(w, w->updh, 0x80 | (w->style & S_KIDS ? 2 : 0) | (w->style & S_SIBS ? 0x10 : 0)); if (SendMessageW(w->h, 0x14, dc, 0)) w->erase = 0; release_dc(dc); }
  for (Wnd *c = w->child, *n; c; c = n) { n = c->next; if (c->style & S_VIS) erase_now(c); }
}
static int redraw(Wnd *w, const Rect *r, u32 rgn, u32 f) {
  u32 t = 0;
  if (w == desk) return 1;
  if (r || rgn) {
    t = r ? CreateRectRgn(r->l, r->t, r->r, r->b) : CreateRectRgn(0, 0, 0, 0);
    if (!r) CombineRgn(t, rgn, 0, 5);
    OffsetRgn(t, w->cli.l, w->cli.t);
  }
  if (f & 9) invalidate(w, t, f);
  if (f & 0x20 && f & 8 && !(f & 1)) w->erase = 0;
  if (t) DeleteObject(t);
  if (f & 0x100) paint_now(w, !(f & 0x40));
  else if (f & 0x200) erase_now(w);
  return 1;
}
int API RedrawWindow(u32 h, const Rect *r, u32 rgn, u32 f) { Wnd *w = h ? W(h) : desk; if (!w) return 0; if (!(f & 0x1ff)) f |= 1; return redraw(w, r, rgn, f); }
int API InvalidateRect(u32 h, const Rect *r, int e) {
  if (!h) { for (Wnd *w = desk->child; w; w = w->next) redraw(w, NULL, 0, 0x85 | 0x400); return 1; }
  WND(w, h, 0); return redraw(w, r, 0, 1 | (e ? 4 : 0));
}
int API InvalidateRgn(u32 h, u32 g, int e) { WND(w, h, 0); return redraw(w, NULL, g, 1 | (e ? 4 : 0)); }
int API ValidateRect(u32 h, const Rect *r) { if (!h) return InvalidateRect(0, NULL, 1); WND(w, h, 0); return redraw(w, r, 0, 8 | 0x40 | (r ? 0 : 0x20)); }
int API ValidateRgn(u32 h, u32 g) { WND(w, h, 0); return redraw(w, NULL, g, 8 | 0x40); }
int API UpdateWindow(u32 h) { WND(w, h, 0); paint_now(w, 1); return 1; }
int API GetUpdateRect(u32 h, Rect *r, int e) {
  WND(w, h, 0);
  Rect t = {0};
  int has = w->updh && w->upd->n;
  if (has) { t = w->upd->box; shift(&t, -w->cli.l, -w->cli.t); if (e) erase_now(w); }
  if (r) *r = t;
  return has;
}
int API GetUpdateRgn(u32 h, u32 g, int e) { WND(w, h, 0); if (!w->updh) { SetRectRgn(g, 0, 0, 0, 0); return 1; } if (e) erase_now(w); int k = CombineRgn(g, w->updh, 0, 5); OffsetRgn(g, -w->cli.l, -w->cli.t); return k; }
int API ExcludeUpdateRgn(u32 dc, u32 h) { return 1; }
u32 API BeginPaint(u32 h, Paint *p) {
  WND(w, h, 0);
  memset(p, 0, sizeof *p);
  caret_gone(w);
  need_upd(w);
  if (w->ncdirty) { w->ncdirty = 0; SendMessageW(h, 0x85, 1, 0); }
  u32 g = CreateRectRgn(0, 0, 0, 0);
  CombineRgn(g, w->updh, 0, 5);
  SetRectRgn(w->updh, 0, 0, 0, 0);
  if (w->cls->style & 0x20 && w->dc) SelectClipRgn(w->dc, 0);
  p->hdc = get_dc(w, g, 0x80 | (w->style & S_KIDS ? 2 : 0) | (w->style & S_SIBS ? 0x10 : 0));
  DeleteObject(g);
  if (w->cls->style & 0x20) { GetClipBox(p->hdc, &p->rc); } else GetClipBox(p->hdc, &p->rc);
  if (w->erase) { w->erase = 0; p->erase = !SendMessageW(h, w->style & S_MIN && !is_child(w) ? 0x27 : 0x14, p->hdc, 0); }
  for (int i = 0; i < 256; i++) if (lent[i].dc == p->hdc) lent[i].clip = 0;
  return p->hdc;
}
int API EndPaint(u32 h, const Paint *p) { if (p->hdc) { release_dc(p->hdc); caret_gone(NULL); } return 1; }
static int no_update; static u32 frozen;
int API LockWindowUpdate(u32 h) { frozen = h; return 1; }

// ---- 스크롤해서 옮기기 ----

int API ScrollWindowEx(u32 h, int dx, int dy, const Rect *rs, const Rect *rc, u32 urgn, Rect *upd, u32 f) {
  WND(w, h, 0);
  Rect cl = {0, 0, w->cli.r - w->cli.l, w->cli.b - w->cli.t}, s = cl, c = cl, d, r;
  if (rs) cross(&s, &cl, rs);
  if (rc) cross(&c, &cl, rc);
  caret_gone(w);
  u32 bad = CreateRectRgnIndirect(&s), t = CreateRectRgn(0, 0, 0, 0);
  d = s; shift(&d, dx, dy);
  if (cross(&r, &d, &c)) {
    u32 v = CreateRectRgn(0, 0, 0, 0);
    // 옮겨 올 곳이 가려져 있던 자리는 새로 그려야 한다
    visible(w, (w->style & S_KIDS && !(f & 1) ? 2 : 0) | (w->style & S_SIBS ? 8 : 0), v);
    OffsetRgn(v, -w->cli.l, -w->cli.t);
    CombineRgn(t, v, 0, 5); OffsetRgn(t, dx, dy);
    u32 dc = get_dc(w, 0, (w->style & S_KIDS && !(f & 1) ? 2 : 0) | 0x10);
    BitBlt(dc, r.l, r.t, r.r - r.l, r.b - r.t, dc, r.l - dx, r.t - dy, 0xcc0020);
    release_dc(dc);
    SetRectRgn(v, r.l, r.t, r.r, r.b);
    CombineRgn(t, t, v, 1);
    CombineRgn(bad, bad, t, 4);
    DeleteObject(v);
  }
  SetRectRgn(t, c.l, c.t, c.r, c.b);
  CombineRgn(bad, bad, t, 1);
  // 아직 못 그린 자리도 함께 옮긴다
  if (w->updh && w->upd->n) { CombineRgn(t, w->updh, 0, 5); OffsetRgn(t, dx - w->cli.l, dy - w->cli.t); CombineRgn(bad, bad, t, 2); }
  if (f & 1) for (Wnd *k = w->child; k; k = k->next) {
    Rect q = k->win; shift(&q, -w->cli.l, -w->cli.t);
    if (rs && !cross(&r, &q, rs)) continue;
    SetWindowPos(k->h, 0, q.l + dx, q.t + dy, 0, 0, 0x15 | 0x100 | 8);
  }
  if (urgn) CombineRgn(urgn, bad, 0, 5);
  if (upd) GetRgnBox(bad, upd);
  if (f & 2) redraw(w, NULL, bad, 1 | (f & 4 ? 4 : 0) | (f & 1 ? 0x80 : 0));
  int k = GetRgnBox(bad, &r);
  DeleteObject(bad); DeleteObject(t);
  return k;
}
int API ScrollWindow(u32 h, int dx, int dy, const Rect *r, const Rect *c) { return ScrollWindowEx(h, dx, dy, r, c, 0, NULL, r ? 6 : 7) != 0; }
int API ScrollDC(u32 dc, int dx, int dy, const Rect *r, const Rect *c, u32 g, Rect *u) {
  Rect s, d; GetClipBox(dc, &s); if (r) s = *r; d = s; shift(&d, dx, dy);
  if (c) cross(&d, &d, c);
  BitBlt(dc, d.l, d.t, d.r - d.l, d.b - d.t, dc, d.l - dx, d.t - dy, 0xcc0020);
  if (u) *u = dy > 0 ? (Rect){s.l, s.t, s.r, s.t + dy} : dy < 0 ? (Rect){s.l, s.b + dy, s.r, s.b} : dx > 0 ? (Rect){s.l, s.t, s.l + dx, s.b} : (Rect){s.r + dx, s.t, s.r, s.b};
  return 1;
}
