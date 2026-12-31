// 덜 쓰이지만 .NET의 System.Drawing이 부르는 GDI+ 함수들. gdiplus.c 끝에서 가져다 쓴다.
#pragma once
// from gdi32.dll
u32 K GetGlyphOutlineW(u32, u32, u32, void *, u32, void *, const int *);

// ---- 곡선의 일부만 ----

G GdipAddPathCurve3(Path *p, const P *v, int n, int from, int count, float k) {
  if (!p || !v || n < 2 || from < 0 || count < 1 || from + count >= n) return BAD_PARAM;
  k /= 3; path_to(p, v[from].x, v[from].y);
  for (int i = from; i < from + count; i++) { P a = v[i ? i - 1 : 0], b = v[i], c = v[i + 1], d = v[MIN(i + 2, n - 1)]; path_curve(p, b.x + (c.x - a.x) * k, b.y + (c.y - a.y) * k, c.x - (d.x - b.x) * k, c.y - (d.y - b.y) * k, c.x, c.y); }
  return OK;
}
G GdipAddPathCurve3I(Path *p, const Pt *v, int n, int from, int count, float k) { P *q = points(v, n); u32 e = GdipAddPathCurve3(p, q, n, from, count, k); release(q); return e; }
G GdipDrawCurve3(Gr *g, const Pen *p, const P *v, int n, int from, int count, float k) { Path t = {0}; u32 e = GdipAddPathCurve3(&t, v, n, from, count, k); if (!e) e = draw_path(g, p, &t); path_free(&t); return e; }
G GdipDrawCurve3I(Gr *g, const Pen *p, const Pt *v, int n, int from, int count, float k) { P *q = points(v, n); u32 e = GdipDrawCurve3(g, p, q, n, from, count, k); release(q); return e; }
G GdipDrawCurve2(Gr *g, const Pen *p, const P *v, int n, float k) { return GdipDrawCurve3(g, p, v, n, 0, n - 1, k); }
G GdipDrawCurve2I(Gr *g, const Pen *p, const Pt *v, int n, float k) { return GdipDrawCurve3I(g, p, v, n, 0, n - 1, k); }
G GdipDrawClosedCurve2(Gr *g, const Pen *p, const P *v, int n, float k) { Path t = {0}; u32 e = GdipAddPathClosedCurve2(&t, v, n, k); if (!e) e = draw_path(g, p, &t); path_free(&t); return e; }
G GdipDrawClosedCurve2I(Gr *g, const Pen *p, const Pt *v, int n, float k) { P *q = points(v, n); u32 e = GdipDrawClosedCurve2(g, p, q, n, k); release(q); return e; }
G GdipFillClosedCurve2(Gr *g, const Brush *b, const P *v, int n, float k, int mode) { Path t = {0}; u32 e = GdipAddPathClosedCurve2(&t, v, n, k); if (!e) e = fill_path(g, b, &t, mode); path_free(&t); return e; }
G GdipFillClosedCurve2I(Gr *g, const Brush *b, const Pt *v, int n, float k, int mode) { P *q = points(v, n); u32 e = GdipFillClosedCurve2(g, b, q, n, k, mode); release(q); return e; }

// ---- 길 ----

G GdipSetPathMarker(Path *p) { if (!p) return BAD_PARAM; if (p->n) p->t[p->n - 1] |= 0x20; return OK; }
G GdipClearPathMarkers(Path *p) { if (!p) return BAD_PARAM; for (int i = 0; i < p->n; i++) p->t[i] &= ~0x20; return OK; }
G GdipReversePath(Path *p) {
  if (!p) return BAD_PARAM;
  int n = p->n; if (!n) return OK;
  P *v = alloc(8 * n); u8 *t = alloc(n);
  for (int e = n, o = 0; e > 0;) { // 뒤의 도형부터, 도형 안에서도 뒤의 점부터
    int s = e - 1; while (s && (p->t[s] & 7)) s--;
    for (int i = e - 1; i >= s; i--, o++) { v[o] = p->v[i]; t[o] = i == e - 1 ? 0 : p->t[i + 1] & 7; }
    if (p->t[e - 1] & 0x80) t[o - 1] |= 0x80;
    e = s;
  }
  memcpy(p->v, v, 8 * n); memcpy(p->t, t, n); release(v); release(t); p->open = 0;
  return OK;
}

// ---- 글자를 줄로 나누고, 글자의 테두리를 길로 ----

typedef struct { int at, n, w; } Row;
/** max가 0보다 크면 그 너비에서 낱말 사이를 끊는다. 돌려주는 배열은 release한다. */
static Row *rows(u32 dc, const wch *s, int n, int max, int *count) {
  Row *r = alloc(sizeof(Row) * (n + 2)); int k = 0;
  for (int i = 0; i <= n;) {
    int e = i; while (e < n && s[e] != '\n') e++;
    int stop = e; if (stop > i && s[stop - 1] == '\r') stop--;
    for (int a = i;;) {
      Pt z = {0}; int fit = stop - a;
      if (max > 0 && fit) GetTextExtentExPointW(dc, s + a, stop - a, max, &fit, NULL, &z);
      int cut = a + MAX(fit, stop > a);
      if (cut < stop) { int b = cut; if (s[b] != ' ') while (b > a && s[b - 1] != ' ') b--; if (b > a) cut = b; }
      int last = cut; while (last > a && cut < stop && s[last - 1] == ' ') last--;
      z = (Pt){0}; if (last > a) GetTextExtentPoint32W(dc, s + a, last - a, &z);
      r[k++] = (Row){a, last - a, z.x};
      a = cut; while (a < stop && cut < stop && s[a] == ' ') a++;
      if (a >= stop) break;
    }
    if (e >= n) break;
    i = e + 1;
  }
  *count = k;
  return r;
}
G GdipAddPathString(Path *p, const wch *s, int n, const Fam *f, int style, float size, const R *r, const Fmt *m) {
  if (!p || !s || !f || !r) return BAD_PARAM;
  if (n < 0) n = lenw(s);
  // 큰 글꼴로 테두리를 받아 줄여야 모양이 곱다
  Font big = {*f, 384, style, 2}; float k = size / 384; u32 dc = CreateCompatibleDC(0), h = real_font(&big, 1), old = SelectObject(dc, h); int tm[16], cnt; static const int same[4] = {65536, 0, 0, 65536};
  GetTextMetricsW(dc, tm);
  float pad = m && m->flags & 4 && m->flags & 0x2000 ? 0 : 384 / 6.0f, line = tm[0] + tm[4];
  Row *w = rows(dc, s, n, r->w > 0 && !(m && m->flags & 0x1000) ? MAX((int)(r->w / k - 2 * pad), 1) : 0, &cnt);
  float y = r->y; if (m && m->line) y += (r->h - cnt * line * k) / (m->line == 1 ? 2 : 1);
  for (int i = 0; i < cnt; i++, y += line * k) {
    if (r->h > 0 && !(m && m->flags & 0x4000) && y >= r->y + r->h) break;
    int way = m ? m->align : 0; float x = r->x + (way == 0 ? pad * k : way == 1 ? (r->w - w[i].w * k) / 2 : r->w - (w[i].w + pad) * k), top = y + tm[1] * k;
    for (int c = w[i].at; c < w[i].at + w[i].n; c++) {
      int shape[5]; Pt z; u32 size_ = GetGlyphOutlineW(dc, s[c], 2, shape, 0, NULL, same); u8 *b;
      if (size_ != ~0u && size_) {
        b = alloc(size_ + 8); GetGlyphOutlineW(dc, s[c], 2, shape, size_, b, same);
#define AT(q) x + (q)[0] / 65536.0f * k, top - (q)[1] / 65536.0f * k
        for (u32 at_ = 0; at_ + 16 <= size_;) {
          u32 end = at_ + *(u32 *)(b + at_); int *q = (int *)(b + at_ + 8); p->open = 0; path_to(p, AT(q)); int cur[2] = {q[0], q[1]};
          for (at_ += 16; at_ < end;) {
            int kind = *(u16 *)(b + at_), num = *(u16 *)(b + at_ + 2); q = (int *)(b + at_ + 4);
            if (kind == 1) for (int j = 0; j < num; j++) path_to(p, AT(q + 2 * j));
            else if (kind == 3) for (int j = 0; j + 2 < num; j += 3) path_curve(p, AT(q + 2 * j), AT(q + 2 * j + 2), AT(q + 2 * j + 4));
            else for (int j = 0; j + 1 < num; j++) { // 이차 곡선: 조종점 사이의 가운데가 숨은 점이다
              float cx = q[2 * j], cy = q[2 * j + 1], ex = q[2 * j + 2], ey = q[2 * j + 3]; if (j + 2 < num) { ex = (ex + cx) / 2; ey = (ey + cy) / 2; }
              float a[6] = {(cur[0] + 2 * cx) / 3, (cur[1] + 2 * cy) / 3, (ex + 2 * cx) / 3, (ey + 2 * cy) / 3, ex, ey}; path_curve(p, AT(a), AT(a + 2), AT(a + 4)); cur[0] = ex; cur[1] = ey;
            }
            cur[0] = q[2 * num - 2]; cur[1] = q[2 * num - 1]; at_ += 4 + 8 * num;
          }
          path_close(p);
        }
        release(b);
      }
      GetTextExtentPoint32W(dc, s + c, 1, &z); x += z.x * k;
    }
  }
  release(w); SelectObject(dc, old); DeleteObject(h); DeleteDC(dc);
  return OK;
}
G GdipAddPathStringI(Path *p, const wch *s, int n, const Fam *f, int style, float size, const Rect *r, const Fmt *m) { R q = {r->l, r->t, r->r, r->b}; return GdipAddPathString(p, s, n, f, style, size, &q, m); }
G GdipSetStringFormatMeasurableCharacterRanges(Fmt *f, int n, const int *v) { if (!f || n < 0 || n > 32) return BAD_PARAM; f->nspan = n; memcpy(f->span, v, 8 * n); return OK; }
G GdipGetStringFormatMeasurableCharacterRangeCount(const Fmt *f, int *n) { if (!f) return BAD_PARAM; *n = f->nspan; return OK; }
G GdipMeasureCharacterRanges(Gr *g, const wch *s, int n, const Font *f, const R *r, const Fmt *m, int cnt, Reg **o) {
  if (!g || !s || !f || !r || !m || cnt < m->nspan) return BAD_PARAM;
  if (n < 0) n = lenw(s);
  u32 dc = CreateCompatibleDC(0), h = real_font(f, 1), old = SelectObject(dc, h); int tm[16], k; float pad = m->flags & 4 && m->flags & 0x2000 ? 0 : pixels(f) / 6;
  GetTextMetricsW(dc, tm);
  Row *w = rows(dc, s, n, r->w > 0 && !(m->flags & 0x1000) ? MAX((int)(r->w - 2 * pad), 1) : 0, &k);
  float top = r->y + (m->line == 1 ? (r->h - k * tm[0]) / 2 : m->line == 2 ? r->h - k * tm[0] : 0);
  for (int i = 0; i < m->nspan; i++) {
    int a = m->span[i][0], b = a + m->span[i][1]; GdipSetEmpty(o[i]);
    for (int j = 0; j < k; j++) {
      int from = MAX(a, w[j].at), to = MIN(b, w[j].at + w[j].n); Pt u = {0}, v = {0};
      if (from >= to) continue;
      if (from > w[j].at) GetTextExtentPoint32W(dc, s + w[j].at, from - w[j].at, &u);
      GetTextExtentPoint32W(dc, s + w[j].at, to - w[j].at, &v);
      float x = r->x + (m->align == 0 ? pad : m->align == 1 ? (r->w - w[j].w) / 2 : r->w - w[j].w - pad); R q = {x + u.x, top + j * tm[0], v.x - u.x, tm[0]};
      GdipCombineRegionRect(o[i], &q, 2);
    }
  }
  release(w); SelectObject(dc, old); DeleteObject(h); DeleteDC(dc);
  return OK;
}

// ---- 영역 ----

G GdipIsVisibleRegionRect(Reg *r, float x, float y, float w, float h, void *g, int *o) { if (!r) return BAD_PARAM; Rect q = whole(x, y, w, h); u32 a = reg_copy(r), b = CreateRectRgn(q.l, q.t, q.r, q.b); *o = CombineRgn(a, a, b, 1) > 1; DeleteObject(a); DeleteObject(b); return OK; }
G GdipIsVisibleRegionRectI(Reg *r, int x, int y, int w, int h, void *g, int *o) { return GdipIsVisibleRegionRect(r, x, y, w, h, g, o); }
G GdipIsEqualRegion(Reg *a, Reg *b, void *g, int *o) { if (!a || !b) return BAD_PARAM; u32 x = reg_copy(a), y = reg_copy(b); *o = CombineRgn(x, x, y, 3) == 1; DeleteObject(x); DeleteObject(y); return OK; }
/** 네모들로 쪼개 하나씩 옮긴다. 돌리거나 기울이면 네모마다 길로 바꿔 합친다. */
G GdipTransformRegion(Reg *r, const M *m) {
  if (!r || !m) return BAD_PARAM;
  if (r->all || !r->h) return OK;
  const Rgn *q = ZhRgn(r->h); u32 h = CreateRectRgn(0, 0, 0, 0);
  for (int i = 0; i < q->n; i++) { Path p = {0}; path_rect(&p, q->r[i].l, q->r[i].t, q->r[i].r - q->r[i].l, q->r[i].b - q->r[i].t); u32 one = path_rgn(&p, m); CombineRgn(h, h, one, 2); DeleteObject(one); path_free(&p); q = ZhRgn(r->h); }
  DeleteObject(r->h); r->h = h;
  return OK;
}
static Reg *moved(Reg *r, const M *m) { Reg *c; GdipCloneRegion(r, &c); if (m) GdipTransformRegion(c, m); return c; }
G GdipGetRegionScansCount(Reg *r, u32 *n, const M *m) { if (!r) return BAD_PARAM; Reg *c = moved(r, m); *n = c->all || !c->h ? 1 : ZhRgn(c->h)->n; GdipDeleteRegion(c); return OK; }
G GdipGetRegionScans(Reg *r, R *o, int *n, const M *m) { if (!r) return BAD_PARAM; Reg *c = moved(r, m); if (c->all || !c->h) { *n = 1; if (o) *o = (R){-FAR, -FAR, 2 * FAR, 2 * FAR}; } else { const Rgn *q = ZhRgn(c->h); *n = q->n; for (int i = 0; o && i < q->n; i++) o[i] = (R){q->r[i].l, q->r[i].t, q->r[i].r - q->r[i].l, q->r[i].b - q->r[i].t}; } GdipDeleteRegion(c); return OK; }

// ---- 적어 둔 값을 되묻는 것들 ----

G GdipGetPenStartCap(const Pen *p, int *o) { if (!p) return BAD_PARAM; *o = p->ends[0]; return OK; }
G GdipGetPenEndCap(const Pen *p, int *o) { if (!p) return BAD_PARAM; *o = p->ends[1]; return OK; }
G GdipGetPenDashCap197819(const Pen *p, int *o) { if (!p) return BAD_PARAM; *o = p->dcap; return OK; }
G GdipGetPenMiterLimit(const Pen *p, float *o) { if (!p) return BAD_PARAM; *o = p->miter; return OK; }
G GdipGetPenDashOffset(const Pen *p, float *o) { if (!p) return BAD_PARAM; *o = p->l.off; return OK; }
G GdipGetPenDashCount(const Pen *p, int *o) { if (!p) return BAD_PARAM; *o = p->l.ndash; return OK; }
G GdipGetPenDashArray(const Pen *p, float *o, int n) { if (!p || n > 16) return BAD_PARAM; memcpy(o, p->l.dashes, 4 * n); return OK; }
G GdipGetPenUnit(const Pen *p, int *o) { if (!p) return BAD_PARAM; *o = p->unit; return OK; }
G GdipGetLineBlendCount(const Brush *b, int *n) { if (!b) return BAD_PARAM; *n = MAX(b->nb, 1); return OK; }
G GdipGetLineBlend(const Brush *b, float *f, float *p, int n) { if (!b || n < 1) return BAD_PARAM; if (!b->nb) { f[0] = 1; p[0] = 0; return OK; } if (n < b->nb) return SMALL_BUF; memcpy(f, b->bf, 4 * b->nb); memcpy(p, b->bp, 4 * b->nb); return OK; }
G GdipGetPathGradientBlendCount(const Brush *b, int *n) { return GdipGetLineBlendCount(b, n); }
G GdipGetPathGradientBlend(const Brush *b, float *f, float *p, int n) { return GdipGetLineBlend(b, f, p, n); }
G GdipGetLinePresetBlendCount(const Brush *b, int *n) { if (!b) return BAD_PARAM; *n = b->nmix; return OK; }
G GdipGetLinePresetBlend(const Brush *b, u32 *c, float *p, int n) { if (!b || !b->nmix || n < b->nmix) return BAD_PARAM; memcpy(c, b->mix, 4 * b->nmix); memcpy(p, b->pos, 4 * b->nmix); return OK; }
G GdipGetPathGradientPresetBlendCount(const Brush *b, int *n) { return GdipGetLinePresetBlendCount(b, n); }
G GdipGetPathGradientPresetBlend(const Brush *b, u32 *c, float *p, int n) { return GdipGetLinePresetBlend(b, c, p, n); }
G GdipGetPathGradientSurroundColorsWithCount(const Brush *b, u32 *c, int *n) { if (!b) return BAD_PARAM; int k = MIN(*n, b->nrim); memcpy(c, b->rim, 4 * k); *n = k; return OK; }
G GdipGetPathGradientWrapMode(const Brush *b, int *o) { if (!b) return BAD_PARAM; *o = b->wrap; return OK; }
G GdipGetTextureWrapMode(const Brush *b, int *o) { if (!b) return BAD_PARAM; *o = b->wrap; return OK; }
G GdipGetTextureImage(const Brush *b, Img **o) { if (!b || !b->img) return BAD_PARAM; return GdipCloneImage(b->img, o); }
G GdipGetTextContrast(Gr *g, u32 *o) { if (!g) return BAD_PARAM; *o = 4; return OK; }

// ---- 직접 만든 선 끝 모양 ----

G GdipCreateAdjustableArrowCap(float h, float w, int fill, Cap **o) { Cap *c = *o = alloc(sizeof *c); c->type = 1; c->h = h; c->w = w; c->fill = fill; c->scale = 1; c->base = 3; c->inset = h; return OK; }
G GdipCreateCustomLineCap(const Path *fill, const Path *line, int base, float inset, Cap **o) {
  if (!fill && !line) return BAD_PARAM;
  Cap *c = *o = alloc(sizeof *c); const Path *s = fill && fill->n ? fill : line; Path *p; GdipClonePath(s, &p); c->shape = *p; release(p); c->fill = s == fill; c->base = base; c->inset = inset; c->scale = 1;
  return OK;
}
G GdipDeleteCustomLineCap(Cap *c) { if (!c) return BAD_PARAM; cap_free(c); return OK; }
G GdipCloneCustomLineCap(const Cap *c, Cap **o) { if (!c) return BAD_PARAM; *o = cap_twin(c); return OK; }
G GdipGetCustomLineCapType(const Cap *c, int *o) { if (!c) return BAD_PARAM; *o = c->type; return OK; }
#define CAPS(name, T, fld) G GdipSet##name(Cap *c, T v) { if (!c) return BAD_PARAM; c->fld = v; return OK; } G GdipGet##name(const Cap *c, T *v) { if (!c) return BAD_PARAM; *v = c->fld; return OK; }
CAPS(AdjustableArrowCapHeight, float, h) CAPS(AdjustableArrowCapWidth, float, w) CAPS(AdjustableArrowCapMiddleInset, float, mid) CAPS(AdjustableArrowCapFillState, int, fill)
CAPS(CustomLineCapBaseCap, int, base) CAPS(CustomLineCapBaseInset, float, inset) CAPS(CustomLineCapStrokeJoin, int, join) CAPS(CustomLineCapWidthScale, float, scale)
G GdipSetCustomLineCapStrokeCaps(Cap *c, int a, int b) { if (!c) return BAD_PARAM; c->ends[0] = a; c->ends[1] = b; return OK; }
G GdipGetCustomLineCapStrokeCaps(const Cap *c, int *a, int *b) { if (!c) return BAD_PARAM; *a = c->ends[0]; *b = c->ends[1]; return OK; }
static u32 own_cap(Pen *p, int i, const Cap *c) { if (!p) return BAD_PARAM; cap_free(p->own[i]); p->own[i] = c ? cap_twin(c) : NULL; p->ends[i] = c ? 0xff : 0; *(i ? &p->l.to : &p->l.from) = 0; return OK; }
G GdipSetPenCustomStartCap(Pen *p, const Cap *c) { return own_cap(p, 0, c); }
G GdipSetPenCustomEndCap(Pen *p, const Cap *c) { return own_cap(p, 1, c); }
G GdipGetPenCustomStartCap(const Pen *p, Cap **o) { if (!p) return BAD_PARAM; *o = p->own[0] ? cap_twin(p->own[0]) : NULL; return OK; }
G GdipGetPenCustomEndCap(const Pen *p, Cap **o) { if (!p) return BAD_PARAM; *o = p->own[1] ? cap_twin(p->own[1]) : NULL; return OK; }

// ---- 상자 안의 그리기, 작은 그림, 색 바꾸기 ----

G GdipBeginContainer(Gr *g, const R *to, const R *from, int unit, u32 *o) {
  static const float U[] = {1, 1, 1, 96 / 72.0f, 96, 96 / 300.0f, 96 / 25.4f};
  if (!g || !to || !from || unit < 2 || unit > 6 || !from->w || !from->h) return BAD_PARAM;
  GdipSaveGraphics(g, o); float k = U[unit], sx = to->w / (from->w * k), sy = to->h / (from->h * k);
  mix(&g->m, (M){{sx, 0, 0, sy, to->x - from->x * k * sx, to->y - from->y * k * sy}}, 0);
  return OK;
}
G GdipBeginContainerI(Gr *g, const int *to, const int *from, int unit, u32 *o) { if (!to || !from) return BAD_PARAM; R a = {to[0], to[1], to[2], to[3]}, b = {from[0], from[1], from[2], from[3]}; return GdipBeginContainer(g, &a, &b, unit, o); }
G GdipGetImageThumbnail(Img *p, u32 w, u32 h, Img **o, void *f, void *d) {
  if (!p || !o) return BAD_PARAM;
  if (!w && !h) w = h = 120; else if (!w) w = MAX(p->w * h / p->h, 1); else if (!h) h = MAX(p->h * w / p->w, 1);
  Gr *g; Img *t = img_new(w, h, FPARGB, NULL, 0); if (!t) return NO_MEM;
  GdipGetImageGraphicsContext(t, &g); GdipDrawImageRectI(g, p, 0, 0, w, h); GdipDeleteGraphics(g); *o = t;
  return OK;
}
G GdipSetImageAttributesRemapTable(Attr *a, int type, int on, int n, const u32 *v) { if (!a) return BAD_PARAM; release(a->swap); a->swap = on && n > 0 ? twin(v, 8 * n) : NULL; a->nswap = on ? n : 0; return OK; }
G GdipSetImageAttributesThreshold(Attr *a, int type, int on, float v) { if (!a) return BAD_PARAM; a->cut = on ? v : 0; return OK; }
G GdipSetImageAttributesOutputChannel(Attr *a, int type, int on, int c) { return a ? OK : BAD_PARAM; }
G GdipCreateFontFromHfont(u32 h, Font **o) { int lf[23]; if (!GetObjectW(h, 92, lf)) return BAD_PARAM; return GdipCreateFontFromLogfontW(0, lf, o); }
