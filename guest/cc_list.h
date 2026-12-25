// 목록 보기: 아이콘, 자세히, 작은 아이콘, 목록 네 가지로 보여 준다

typedef struct { wch *s; int img; } Sub;
typedef struct { Sub *sub; int nsub; u32 data, state; int indent, x, y; } Row; // sub[0]이 첫 칸
typedef struct { wch *s; int cx, fmt, img; } LCol;
typedef struct {
  Base b; u32 head, edit, img[4], ex, mask; Row *v; int n, cap; LCol *c; int nc;
  int cur, mark, top, left, rh, nored, hot, sel, focus, ed, lw, sx, sy, count; // left: 가로로 민 픽셀. 아이콘 보기에서는 top도 픽셀
  u32 bk, fg, tbk, tip; Pt from; int downed, armed, band; Rect rub; u8 *vs; int nvs; // vs: 주인이 자료를 쥔 목록의 고른 표시
  u32 press; int hdrag; wch seek[32]; u32 seekat;
} LV;
enum { REPORT = 1, SMALL = 2, LISTV = 3, SINGLE = 4, SHOWSEL = 8, OWNDATA = 0x1000, OWNDRAW = 0x400, NOHEAD = 0x4000 };
static int mode(LV *t) { return style(t->b.h) & 3; }
static int virt(LV *t) { return style(t->b.h) & OWNDATA; }
static Images *lv_small(LV *t) { return IL(t->img[mode(t) ? 1 : 0]); }
static u32 lv_note(LV *t, int code, int i, int sub, u32 nw, u32 old, u32 ch, int x, int y) { u32 n[11] = {0}; n[3] = i; n[4] = sub; n[5] = nw; n[6] = old; n[7] = ch; n[8] = x; n[9] = y; n[10] = i >= 0 && i < t->n && !virt(t) ? t->v[i].data : 0; return tell(t, code, n); }
/** 글자나 그림을 주인에게 물어본다. 구조체는 LVITEM */
static void lv_ask(LV *t, int i, int sub, u32 mk, wch *buf, int cap, int *img, u32 *state) {
  u32 n[3 + 15] = {0}; char ab[520]; int uni = t->b.uni; u32 *q = n + 3; q[0] = mk; q[1] = i; q[2] = sub; q[5] = (u32)(uni ? (void *)buf : ab); q[6] = MIN(cap, 512); q[8] = virt(t) ? 0 : t->v[i].data; ab[0] = 0; if (buf) buf[0] = 0; q[4] = 0xffff;
  tell(t, uni ? -177 : -150, n);
  if (mk & 1 && q[5] && !IS_ID(q[5])) { if (uni) { if ((wch *)q[5] != buf) put_text(buf, (wch *)q[5], cap); } else { wch *w = wide((char *)q[5]); put_text(buf, w, cap); release(w); } }
  if (img) *img = mk & 2 ? (int)q[7] : 0; if (state) *state = q[3];
}
static const wch *lv_text(LV *t, int i, int sub, wch *buf, int cap) {
  if (virt(t)) { lv_ask(t, i, sub, 1, buf, cap, NULL, NULL); return buf; }
  Row *r = &t->v[i]; if (sub >= r->nsub || !r->sub[sub].s) return L"";
  if (r->sub[sub].s == CALL) { lv_ask(t, i, sub, 1, buf, cap, NULL, NULL); return buf; }
  return r->sub[sub].s;
}
static int lv_img(LV *t, int i, int sub) { int g = -1; if (virt(t)) { lv_ask(t, i, sub, 2, (wch[4]){0}, 2, &g, NULL); return g; } Row *r = &t->v[i]; if (sub >= r->nsub) return -1; g = r->sub[sub].img; if (g == -1 && sub == 0) lv_ask(t, i, sub, 2, (wch[4]){0}, 2, &g, NULL); return g; }
static u32 lv_state(LV *t, int i) { if (i < 0 || i >= t->n) return 0; u32 s = virt(t) ? (t->vs && t->vs[i] ? 2 : 0) | (i == t->cur ? 1 : 0) : t->v[i].state; if (t->mask && t->mask & 0xff00) { u32 k = 0; lv_ask(t, i, 0, 8, (wch[4]){0}, 2, NULL, &k); s |= k & t->mask; } return s; }
static int head_h(LV *t) { if (!t->head || !(style(t->head) & VISIBLE)) return 0; return font_h(t->b.font) + 9; }
static Rect lv_area(LV *t) { Rect r; GetClientRect(t->b.h, &r); if (mode(t) == REPORT) r.t += head_h(t); return r; }
static int lv_page(LV *t) { Rect r = lv_area(t); return MAX(1, (r.b - r.t) / MAX(1, t->rh)); }
static int lv_width(LV *t) { int w = 0; for (int i = 0; i < t->nc; i++) w += t->c[i].cx; return w; }
static int per_col(LV *t) { return lv_page(t); }
static void lv_metric(LV *t) { int fh = font_h(t->b.font); Images *s = IL(t->img[1]), *k = IL(t->img[2]); t->rh = MAX(fh + 6, MAX(s ? s->cy : 0, k ? k->cy : 0) + 2); if (style(t->b.h) & OWNDRAW && mode(t) == REPORT && t->hdrag) t->rh = t->hdrag; Images *b = IL(t->img[0]); if (!t->sx) t->sx = (b ? b->cx : 32) + 43; if (!t->sy) t->sy = (b ? b->cy : 32) + 43; if (mode(t) == LISTV || mode(t) == SMALL) { if (!t->lw) { t->lw = 100; for (int i = 0; i < t->n && i < 200; i++) { wch f[260]; int w = text_w(t->b.font, lv_text(t, i, 0, f, 260)) + (s ? s->cx + 3 : 0) + 12; t->lw = MAX(t->lw, w); } } } }
static void lv_place(LV *t, int i, int *x, int *y) { // 아이콘 보기에서 놓일 자리
  Rect r; GetClientRect(t->b.h, &r); int w = mode(t) ? t->lw : t->sx, h = mode(t) ? t->rh : t->sy;
  if (style(t->b.h) & 0x800) { int k = MAX(1, r.b / h); *x = i / k * w; *y = i % k * h; } else { int k = MAX(1, r.r / w); *x = i % k * w; *y = i / k * h; }
}
static Rect lv_rect(LV *t, int i) { // 한 줄(칸) 전체
  Rect a = lv_area(t);
  switch (mode(t)) {
    case REPORT: { int y = a.t + (i - t->top) * t->rh; return (Rect){-t->left, y, -t->left + lv_width(t), y + t->rh}; }
    case LISTV: { int k = per_col(t), c = i / k - t->top / k; return (Rect){c * t->lw, i % k * t->rh, (c + 1) * t->lw, (i % k + 1) * t->rh}; }
    default: { int x, y; if (!virt(t) && t->v[i].x != -1 << 20) { x = t->v[i].x; y = t->v[i].y; } else lv_place(t, i, &x, &y); return (Rect){x - t->left, y - t->top, x - t->left + (mode(t) ? t->lw : t->sx), y - t->top + (mode(t) ? t->rh : t->sy)}; }
  }
}
static int col_x(LV *t, int c) { int x = -t->left; Head *h = t->head ? me(t->head) : NULL; if (h && h->n == t->nc) return x + head_x(h, c); for (int i = 0; i < c; i++) x += t->c[i].cx; return x; }
/** which: 0 전체, 1 그림, 2 글자, 3 고를 때 칠하는 곳 */
static Rect lv_part(LV *t, int i, int which) {
  Rect r = lv_rect(t, i); Images *m = lv_small(t); wch f[260];
  if (!mode(t)) { int iw = m ? m->cx : 32, ih = m ? m->cy : 32, x = (r.l + r.r) / 2; if (which == 1) return (Rect){x - iw / 2, r.t + 4, x - iw / 2 + iw, r.t + 4 + ih}; if (which == 2) { int w = MIN(text_w(t->b.font, lv_text(t, i, 0, f, 260)) + 8, t->sx); return (Rect){x - w / 2, r.t + ih + 7, x + w / 2, r.t + ih + 7 + font_h(t->b.font) * 2}; } return r; }
  int ind = !virt(t) ? t->v[i].indent * (m ? m->cx : 16) : 0, x = r.l + 2 + ind; if (mode(t) == REPORT && t->nc) x = col_x(t, 0) + 2 + ind; int ck = IL(t->img[2]) ? IL(t->img[2])->cx : t->ex & 4 ? 18 : 0; x += ck;
  if (which == 1) return (Rect){x, r.t, x + (m ? m->cx : 0), r.b}; if (m) x += m->cx + 2;
  int w = text_w(t->b.font, lv_text(t, i, 0, f, 260)) + 8; if (mode(t) == REPORT && t->nc) { w = MIN(w, MAX(0, col_x(t, 0) + t->c[0].cx - x)); }
  if (which == 2 || which == 3 && !(t->ex & 0x20 && mode(t) == REPORT)) return (Rect){x, r.t, which == 2 && mode(t) == REPORT && t->nc ? MAX(x, col_x(t, 0) + t->c[0].cx) : x + w, r.b}; return r;
}
static void lv_bars(LV *t) {
  if (t->nored) return; u32 h = t->b.h; if (style(h) & 0x2000) return; Rect a = lv_area(t); lv_metric(t);
  switch (mode(t)) {
    case REPORT: { int w = lv_width(t); for (int k = 0; k < 2; k++) { a = lv_area(t); Scroll v = {28, 7, 0, MAX(0, t->n - 1), lv_page(t), t->top}, x = {28, 7, 0, MAX(0, w - 1), MAX(1, a.r), t->left}; t->top = MAX(0, MIN(t->top, t->n - lv_page(t))); v.pos = t->top; SetScrollInfo(h, 1, &v, 1); if (t->left > MAX(0, w - a.r)) t->left = MAX(0, w - a.r); x.pos = t->left; SetScrollInfo(h, 0, &x, 1); }
      if (t->head) { Rect r; GetClientRect(h, &r); SetWindowPos(t->head, 0, -t->left, 0, MAX(r.r + t->left, w + 20), font_h(t->b.font) + 9, 0x14); } break; }
    case LISTV: { int k = per_col(t); Scroll x = {28, 7, 0, MAX(0, (t->n - 1) / k), MAX(1, a.r / t->lw), t->top / k}; SetScrollInfo(h, 0, &x, 1); break; }
    default: { int mx = 0, my = 0; for (int i = 0; i < t->n; i++) { Rect r = lv_rect(t, i); mx = MAX(mx, r.r + t->left); my = MAX(my, r.b + t->top); } Scroll v = {28, 7, 0, MAX(0, my - 1), MAX(1, a.b), t->top}, x = {28, 7, 0, MAX(0, mx - 1), MAX(1, a.r), t->left}; t->top = MAX(0, MIN(t->top, my - a.b)); t->left = MAX(0, MIN(t->left, mx - a.r)); v.pos = t->top; x.pos = t->left; SetScrollInfo(h, 1, &v, 1); SetScrollInfo(h, 0, &x, 1); }
  }
}
static void lv_fresh(LV *t) { if (t->nored) return; lv_bars(t); dirty(t->b.h); }
static void lv_dirty(LV *t, int i) { if (t->nored || i < 0 || i >= t->n) return; Rect r = lv_rect(t, i); if (mode(t) == REPORT) { Rect c; GetClientRect(t->b.h, &c); r.l = 0; r.r = c.r; } InvalidateRect(t->b.h, &r, 0); }
static void lv_see(LV *t, int i) {
  if (i < 0 || i >= t->n) return; Rect a = lv_area(t); lv_metric(t);
  if (mode(t) == REPORT) { int p = lv_page(t); if (i < t->top) t->top = i; else if (i >= t->top + p) t->top = i - p + 1; else return; }
  else if (mode(t) == LISTV) { int k = per_col(t), c = i / k, s = MAX(1, a.r / t->lw); if (c < t->top / k) t->top = c * k; else if (c >= t->top / k + s) t->top = (c - s + 1) * k; else return; }
  else { Rect r = lv_rect(t, i); if (r.t < 0) t->top += r.t; else if (r.b > a.b) t->top += MIN(r.b - a.b, r.t); else return; }
  lv_fresh(t);
}
/** 상태를 바꾸고 알린다 */
static int lv_set(LV *t, int i, u32 st, u32 mk) {
  if (i < 0 || i >= t->n) return 0; u32 o = lv_state(t, i) & 0xffff, nw = (o & ~mk) | (st & mk); if (o == nw) return 1;
  if (nw & 2 && !(o & 2) && style(t->b.h) & SINGLE) for (int k = 0; k < t->n; k++) if (k != i && lv_state(t, k) & 2) lv_set(t, k, 0, 2);
  if (nw & 1 && !(o & 1) && t->cur >= 0 && t->cur != i) lv_set(t, t->cur, 0, 1);
  if (lv_note(t, -100, i, 0, nw, o, 8, 0, 0)) return 0; if (i >= t->n) return 0;
  if ((o ^ nw) & 2) t->sel += nw & 2 ? 1 : -1; if (virt(t)) { if (t->nvs < t->n) { t->vs = resize(t->vs, t->n + 64); t->nvs = t->n + 64; } t->vs[i] = !!(nw & 2); } else t->v[i].state = nw;
  if (nw & 1) t->cur = i; else if (o & 1 && t->cur == i) t->cur = -1;
  lv_dirty(t, i); lv_note(t, -101, i, 0, nw, o, 8, 0, 0); return 1;
}
static void lv_only(LV *t, int i) { if (t->sel) for (int k = 0; k < t->n && t->sel; k++) if (k != i) lv_set(t, k, 0, 2); if (i >= 0) { lv_set(t, i, 3, 3); t->mark = i; } }
static void lv_range(LV *t, int a, int b) { int lo = MIN(a, b), hi = MAX(a, b); for (int k = 0; k < t->n; k++) lv_set(t, k, k >= lo && k <= hi ? 2 : 0, 2); lv_set(t, b, 1, 1); }
static int lv_hit(LV *t, int x, int y, int *fl, int *sub) {
  *fl = 1; *sub = 0; Rect a = lv_area(t); if (y < a.t || x < 0 || y >= a.b || x >= a.r) { *fl = (y < a.t ? 8 : 0) | (y >= a.b ? 16 : 0) | (x < 0 ? 64 : 0) | (x >= a.r ? 32 : 0); return -1; }
  int i = -1; if (mode(t) == REPORT) { i = t->top + (y - a.t) / MAX(1, t->rh); if (i >= t->n) return -1; for (int c = 0; c < t->nc; c++) { int l = col_x(t, c); if (x >= l && x < l + t->c[c].cx) *sub = c; } }
  else if (mode(t) == LISTV) { int k = per_col(t); if (y / t->rh >= k) return -1; i = (t->top / k + x / t->lw) * k + y / t->rh; if (i >= t->n) return -1; } else for (int k = t->n - 1; k >= 0 && i < 0; k--) { Rect r = lv_rect(t, k); if (in_rect(&r, x, y)) i = k; }
  if (i < 0) return -1; Rect ic = lv_part(t, i, 1), tx = lv_part(t, i, mode(t) ? 3 : 2);
  if (mode(t) && t->ex & 4 && x < ic.l && x >= ic.l - 18) *fl = 8; else if (in_rect(&ic, x, y)) *fl = 2; else if (in_rect(&tx, x, y) || t->ex & 0x20 && mode(t) == REPORT) *fl = 4; else if (*sub && mode(t) == REPORT) { *fl = 1; return t->ex & 0x20 ? i : -2 - i; } else return -1;
  return i;
}
static void lv_draw_row(LV *t, u32 dc, int i, Rect clip, u32 cd) {
  Rect r = lv_rect(t, i), x; u32 h = t->b.h, st = lv_state(t, i); int full = t->ex & 0x20 && mode(t) == REPORT, focus = GetFocus() == h || t->edit; int sel = st & 2 && (focus || style(h) & SHOWSEL), drop = st & 8; wch f[520];
  u32 fg = t->fg == ~0u ? C_INK : rgb(t->fg), bg = ~0u, font = t->b.font; if (t->tbk != 0xffffffff && t->tbk != t->bk) bg = rgb(t->tbk);
  u32 dcs = 0, more[3] = {rgb(fg), bg == ~0u ? 0xff000000 : rgb(bg), 0}; int of = SelectObject(dc, font);
  if (cd & 0x20) { dcs = custom(&t->b, 0x10001, dc, r, i, (sel ? 1 : 0) | (st & 1 && focus ? 16 : 0), virt(t) ? 0 : t->v[i].data, more); if (dcs & 4) { SelectObject(dc, of); return; } if (!(more[0] >> 24)) fg = rgb(more[0]); if (!(more[1] >> 24)) bg = rgb(more[1]); }
  if (style(h) & OWNDRAW && mode(t) == REPORT) { Rect c; GetClientRect(h, &c); DrawItem d = {102, GetWindowLongW(h, -12), i, 1, (st & 2 ? 1 : 0) | (st & 1 ? 16 : 0), h, dc, r, virt(t) ? 0 : t->v[i].data}; int s = SaveDC(dc); SendMessageW(t->b.parent, 0x2b, d.id, (u32)&d); RestoreDC(dc, s); return; }
  Rect ic = lv_part(t, i, 1), tx = lv_part(t, i, 2), hi = lv_part(t, i, mode(t) ? 3 : 2); Images *m = lv_small(t);
  if (mode(t) == REPORT && full && bg != ~0u) fill(dc, r, bg);
  if (sel || drop) { u32 k = focus || drop ? 0xdbe6fd : 0xe9ecf1; if (full) fill(dc, r, k); else if (!mode(t)) { pill(dc, (Rect){r.l + 4, r.t + 1, r.r - 4, r.b - 2}, k, k, 8); } else fill(dc, hi, k); }
  else if (i == t->hot && t->ex & 0x48) { if (full) fill(dc, r, 0xf1f5fe); }
  if (t->ex & 4 && mode(t)) { Rect q = {ic.l - 17, (r.t + r.b - 13) / 2, ic.l - 4, (r.t + r.b - 13) / 2 + 13}; int k = st >> 12 & 15; if (IL(t->img[2])) img_draw(IL(t->img[2]), k - 1, dc, ic.l - IL(t->img[2])->cx, (r.t + r.b - IL(t->img[2])->cy) / 2, 0, 0, 1, ~0u, 0); else if (k) DrawFrameControl(dc, &q, 4, k == 2 ? 0x400 : 0); }
  else if (IL(t->img[2]) && st >> 12 & 15) img_draw(IL(t->img[2]), (st >> 12 & 15) - 1, dc, ic.l - IL(t->img[2])->cx, (r.t + r.b - IL(t->img[2])->cy) / 2, 0, 0, 1, ~0u, 0);
  if (m) img_draw(m, lv_img(t, i, 0), dc, ic.l, mode(t) ? (r.t + r.b - m->cy) / 2 : ic.t, 0, 0, 1 | (st & 0xf00) | (sel && !full && mode(t) == 0 && focus ? 2 : 0), ~0u, st & 4);
  if (mode(t) != REPORT) {
    if (i != t->ed || !t->edit) { const wch *s = lv_text(t, i, 0, f, 520); if (mode(t)) { tx.l += 3; text(dc, font, fg, s, tx, 0x8824); } else { Rect q = {r.l + 2, tx.t, r.r - 2, tx.b}; text(dc, font, fg, s, q, 0x8000 | 0x2811); } }
    if (st & 1 && focus) box(dc, mode(t) ? tx : (Rect){r.l + 4, r.t + 1, r.r - 4, r.b - 2}, 0x9dbaf5);
  } else {
    for (int c = 0; c < MAX(1, t->nc); c++) {
      int l = t->nc ? col_x(t, c) : 0, w = t->nc ? t->c[c].cx : 400; Rect q = {l, r.t, l + w, r.b}; if (w <= 0 || !cross(&x, &q, &clip)) continue; u32 cf = fg, cb = bg;
      if (dcs & 0x20) { u32 z[3] = {rgb(fg), bg == ~0u ? 0xff000000 : rgb(bg), c}; u32 e = custom(&t->b, 0x30001, dc, q, i, sel ? 1 : 0, virt(t) ? 0 : t->v[i].data, z); if (e & 4) continue; if (!(z[0] >> 24)) cf = rgb(z[0]); if (!(z[1] >> 24)) cb = rgb(z[1]); }
      if (cb != ~0u && !(full && (sel || cb == bg))) if (!(sel && c == 0)) fill(dc, c ? q : tx, cb);
      const wch *s = lv_text(t, i, c, f, 520); u32 al = t->nc ? t->c[c].fmt & 3 : 0;
      if (c == 0) { q.l = tx.l; q.l += 3; if (i == t->ed && t->edit) continue; } else { q.l += 6; if (t->ex & 2 && m) { int k = lv_img(t, i, c); if (k >= 0) { img_draw(m, k, dc, q.l - 2, (r.t + r.b - m->cy) / 2, 0, 0, 1, ~0u, 0); q.l += m->cx + 2; } } }
      q.r -= 4; if (q.r > q.l) { u32 nowf = SelectObject(dc, font); text(dc, dcs & 2 ? nowf : font, cf, s, q, 0x8824 | (c && al == 1 ? 2 : c && al == 2 ? 1 : 0)); }
    }
    if (st & 1 && focus) box(dc, full ? r : hi, 0x9dbaf5);
    if (t->ex & 1) { fill(dc, (Rect){0, r.b - 1, clip.r, r.b}, 0xeceff4); for (int c = 0; c < t->nc; c++) { int l = col_x(t, c) + t->c[c].cx; fill(dc, (Rect){l - 1, r.t, l, r.b}, 0xeceff4); } }
  }
  if (dcs & 0x10) custom(&t->b, 0x10002, dc, r, i, 0, virt(t) ? 0 : t->v[i].data, NULL);
  SelectObject(dc, of);
}
static void lv_paint(LV *t, u32 h, u32 a) {
  Buf B; u32 dc = buf_begin(&B, h, a); lv_metric(t); if (t->bk == ~0u) parent_fill(&t->b, dc, B.r); else fill(dc, B.rc, rgb(t->bk)); Rect ar = lv_area(t); if (!a && t->nored) { buf_end(&B, h); return; }
  u32 cd = custom(&t->b, 1, dc, ar, 0, 0, 0, NULL); int s = SaveDC(dc); IntersectClipRect(dc, 0, ar.t, ar.r, ar.b);
  if (!(cd & 4)) { int from = mode(t) == REPORT || mode(t) == LISTV ? t->top : 0; if (virt(t) && t->n) { u32 n[7] = {0}; n[3] = from; n[4] = MIN(t->n - 1, from + lv_page(t)); tell(t, -113, n); } for (int i = from; i < t->n; i++) { Rect r = lv_rect(t, i), x; if (mode(t) == REPORT ? r.t >= ar.b : mode(t) == LISTV && r.l >= ar.r) break; if (r.t < B.rc.b && r.b > B.rc.t && (mode(t) == REPORT || cross(&x, &r, &B.rc))) lv_draw_row(t, dc, i, B.rc, cd); } }
  if (t->band) { box(dc, t->rub, C_BLUE); }
  RestoreDC(dc, s); if (cd & 0x10) custom(&t->b, 2, dc, ar, 0, 0, 0, NULL); buf_end(&B, h);
}
static void row_free(Row *r) { for (int k = 0; k < r->nsub; k++) drop(r->sub[k].s); release(r->sub); }
static void row_sub(Row *r, int k) { if (k < r->nsub) return; r->sub = resize(r->sub, (k + 1) * sizeof(Sub)); for (int j = r->nsub; j <= k; j++) r->sub[j] = (Sub){NULL, 0}; r->nsub = k + 1; }
static int lv_del(LV *t, int i) { if (i < 0 || i >= t->n) return 0; if (lv_state(t, i) & 2) t->sel--; lv_note(t, -103, i, 0, 0, 0, 0, 0, 0); if (virt(t)) { t->n--; } else { row_free(&t->v[i]); t->n--; memmove(t->v + i, t->v + i + 1, (t->n - i) * sizeof(Row)); } if (t->cur == i) { t->cur = -1; } else if (t->cur > i) t->cur--; if (t->mark > i || t->mark >= t->n) t->mark--; t->hot = -1; return 1; }
static int lv_insert(LV *t, u32 *p, int uni) {
  if (virt(t) || p[2]) return -1; int i = MAX(0, MIN((int)p[1], t->n)); u32 st = style(t->b.h);
  if (st & 0x30 && p[0] & 1 && p[5] && (void *)p[5] != CALL) { wch *s = take_text((void *)p[5], uni); for (i = 0; i < t->n; i++) { wch f[260]; int c = lstrcmpiW(lv_text(t, i, 0, f, 260), s); if (st & 0x20 ? c < 0 : c > 0) break; } release(s); }
  if (t->n == t->cap) t->v = resize(t->v, (t->cap = t->cap * 2 + 32) * sizeof(Row)); memmove(t->v + i + 1, t->v + i, (t->n - i) * sizeof(Row)); t->n++; Row *r = &t->v[i]; memset(r, 0, sizeof *r); r->x = -1 << 20; row_sub(r, 0); r->sub[0].img = 0;
  if (p[0] & 1) r->sub[0].s = take_text((void *)p[5], uni); if (p[0] & 2) r->sub[0].img = p[7]; if (p[0] & 4) r->data = p[8]; if (p[0] & 16) r->indent = p[9]; if (t->cur >= i) t->cur++; if (t->mark >= i) t->mark++; if (t->ex & 4) r->state = 0x1000; t->lw = 0;
  lv_note(t, -102, i, 0, 0, 0, 0, 0, 0); if (p[0] & 8) lv_set(t, i, p[3], p[4]); return i;
}
static u32 STD lv_edit_sub(u32 h, u32 m, u32 a, u32 b, u32 id, u32 list);
static void lv_commit(LV *t, int ok) {
  if (!t->edit) return; u32 e = t->edit; int i = t->ed; wch s[512] = {0}; GetWindowTextW(e, s, 512); t->edit = 0; t->ed = -1; char *as = NULL; u32 n[18] = {0}; n[3] = 1; n[4] = i; n[11] = !virt(t) && i < t->n ? t->v[i].data : 0; if (ok) { n[8] = t->b.uni ? (u32)s : (u32)(as = narrow(s)); n[9] = 512; } int r = tell(t, t->b.uni ? -176 : -106, n);
  if (ok && r && !virt(t) && i < t->n) { drop(t->v[i].sub[0].s); if (as) { t->v[i].sub[0].s = wide((char *)n[8]); } else t->v[i].sub[0].s = copy_of((wch *)n[8]); } release(as); DestroyWindow(e); dirty(t->b.h);
}
static u32 edit_over(u32 h, u32 font, Rect r, const wch *s, void *sub) { u32 e = CreateWindowExW(0, L"Edit", s, CHILD | VISIBLE | BORDER | 0x80, r.l, r.t, MAX(60, r.r - r.l + 20), r.b - r.t, h, 1, self, NULL); SendMessageW(e, 0x30, font, 0); SetWindowSubclass(e, sub, 1, h); SetFocus(e); SendMessageW(e, 0xb1, 0, -1); return e; }
static u32 lv_begin_edit(LV *t, int i) { if (i < 0 || i >= t->n || !(style(t->b.h) & 0x200)) return 0; lv_commit(t, 1); lv_see(t, i); u32 n[18] = {0}; n[3] = 1; n[4] = i; n[11] = virt(t) ? 0 : t->v[i].data; wch f[260]; Rect r = lv_part(t, i, 2); if (!mode(t)) r.b = r.t + font_h(t->b.font) + 4; const wch *s = lv_text(t, i, 0, f, 260); r.r = MIN(r.r, r.l + text_w(t->b.font, s) + 16); t->ed = i; t->edit = edit_over(t->b.h, t->b.font, r, s, lv_edit_sub); u32 e = t->edit; if (tell(t, t->b.uni ? -175 : -105, n)) { t->edit = 0; t->ed = -1; DestroyWindow(e); return 0; } return e; }
static u32 STD lv_edit_sub(u32 h, u32 m, u32 a, u32 b, u32 id, u32 list) { LV *t = me(list); if (t && t->edit == h) { if (m == 0x87) return 4 | DefSubclassProc(h, m, a, b); if (m == 0x100 && (a == 13 || a == 27)) { SetFocus(list); if (t->edit == h) lv_commit(t, a == 13); return 0; } if (m == 0x102 && (a == 13 || a == 27)) return 0; if (m == 8) { u32 r = DefSubclassProc(h, m, a, b); lv_commit(t, 1); return r; } } return DefSubclassProc(h, m, a, b); }
static int lv_find(LV *t, int from, const wch *s, int part, int wrap) { int n = lenw(s); wch f[260]; for (int k = 1; k <= t->n; k++) { int i = from + k; if (i >= t->n) { if (!wrap) return -1; i -= t->n; } const wch *q = lv_text(t, i, 0, f, 260); int j = 0; while (j < n && low(q[j]) == low(s[j])) j++; if (j == n && (part || !q[j])) return i; } return -1; }
/** 병합 정렬. 견줄 함수가 메시지를 보내거나 순서가 엉성해도 안전하다 */
static void lv_sort(LV *t, Row *v, Row *tmp, int n, void *cb, u32 p, int byidx, int base) {
  if (n < 2) return; int m = n / 2; lv_sort(t, v, tmp, m, cb, p, byidx, base); lv_sort(t, v + m, tmp, n - m, cb, p, byidx, base + m); int i = 0, j = m, k = 0;
  while (i < m && j < n) { int c = ((int(STD *)(u32, u32, u32))cb)(byidx ? (u32)v[i].x : v[i].data, byidx ? (u32)v[j].x : v[j].data, p); tmp[k++] = c <= 0 ? v[i++] : v[j++]; }
  while (i < m) tmp[k++] = v[i++]; while (j < n) tmp[k++] = v[j++]; memcpy(v, tmp, n * sizeof(Row));
}
static void lv_scroll(LV *t, int vert, int code) { Scroll s = {28, 23}; GetScrollInfo(t->b.h, vert, &s); int p = s.pos, line = vert ? (mode(t) == REPORT ? 1 : 20) : mode(t) == LISTV ? 1 : 10; switch (code) { case 0: p -= line; break; case 1: p += line; break; case 2: p -= s.page; break; case 3: p += s.page; break; case 4: case 5: p = s.track; break; case 6: p = 0; break; case 7: p = s.max; } p = MAX(0, MIN(p, s.max - (int)s.page + 1)); if (p == s.pos) return; if (vert) t->top = p; else if (mode(t) == LISTV) t->top = p * per_col(t); else t->left = p; lv_fresh(t); if (t->edit) lv_commit(t, 1); }
static void lv_toggle(LV *t, int i) { u32 k = lv_state(t, i) >> 12 & 15; lv_set(t, i, (k == 2 ? 1 : 2) << 12, 0xf000); }
static u32 STD lv_proc(u32 h, u32 m, u32 a, u32 b) {
  LV *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int i = a, fl, sub; u32 *p = (u32 *)b; wch f[520];
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->cur = t->hot = t->ed = t->armed = -1; t->mark = -1; t->bk = 0xffffff; t->fg = t->tbk = ~0u; lv_metric(t);
      t->head = CreateWindowExW(0, L"SysHeader32", NULL, CHILD | (style(h) & 0x8000 ? 0 : 2) | (mode(t) == REPORT && !(style(h) & NOHEAD) ? VISIBLE : 0), 0, 0, 0, 0, h, 0, self, NULL); return 0;
    case 2: if (!virt(t)) for (i = 0; i < t->n; i++) row_free(&t->v[i]); release(t->v); release(t->vs); if (!(style(h) & 0x40)) for (i = 0; i < 3; i++) if (IL(t->img[i])) ImageList_Destroy(t->img[i]); release(t); SetWindowLongW(h, 0, 0); return 0;
    case 0x14: return 1; case 0xf: case 0x318: lv_paint(t, h, a); return 0; case 0xb: t->nored = !a; if (a) lv_fresh(t); DefWindowProcW(h, m, a, b); return 0; case 0x87: return 0x81; case 5: lv_fresh(t); return 0;
    case 0x30: t->b.font = a ? a : face; if (t->head) SendMessageW(t->head, 0x30, a, b); t->lw = 0; lv_fresh(t); return 0; case 0x31: return t->b.font;
    case 7: t->focus = 1; tell(t, -7, NULL); if (t->cur < 0 && t->n && 0) lv_set(t, 0, 1, 1); dirty(h); return 0; case 8: t->focus = 0; tell(t, -8, NULL); dirty(h); return 0; case 0xa: dirty(h); return 0;
    case 0x7d: { u32 *ss = (u32 *)b; if (a == -16u) { if (t->head) ShowWindow(t->head, (ss[1] & 3) == REPORT && !(ss[1] & NOHEAD) ? 8 : 0); if ((ss[0] ^ ss[1]) & 3) { t->top = t->left = 0; t->lw = 0; } lv_fresh(t); } return 0; }
    case 0x115: lv_scroll(t, 1, LO(a)); return 0; case 0x114: lv_scroll(t, 0, LO(a)); return 0;
    case 0x20a: { int o = t->top; int k = HI(a) * 3 / 120; if (mode(t) == LISTV) { lv_scroll(t, 0, k > 0 ? 0 : 1); return 0; } t->top = MAX(0, t->top - k * (mode(t) == REPORT ? 1 : 20)); lv_bars(t); if (o != t->top) dirty(h); return 0; }
    case 0x4e: { Notify *n = (Notify *)b; if (n->from == t->head) { int c = p[3]; if (n->code == -321 || n->code == -301 || n->code == -327 || n->code == -307) { Head *hd = me(t->head); for (int k = 0; k < t->nc && k < hd->n; k++) t->c[k].cx = hd->v[k].cx; lv_fresh(t); } else if (n->code == -322 || n->code == -302) { SetFocus(h); lv_note(t, -108, -1, c, 0, 0, 0, 0, 0); } else if ((n->code == -325 || n->code == -305) && c >= 0) SendMessageW(h, 0x101e, c, -1); return SendMessageW(t->b.parent, m, a, b); } break; }
    case 0x111: if (t->edit && b == t->edit) return 0; break;
    case 0x201: case 0x203: case 0x204: case 0x206: {
      int right = m >= 0x204, x = LO(b), y = HI(b); u32 md = key_mods(); if (GetFocus() != h) SetFocus(h); if (!me(h)) return 0; i = lv_hit(t, x, y, &fl, &sub); int bare = i < 0; if (i < -1) i = -1;
      if (!right && i >= 0 && fl == 8) { lv_toggle(t, i); lv_set(t, i, 1, 1); u32 n[11] = {0}; return 0; }
      if (m == 0x203 || m == 0x206) { int k = lv_hit(t, x, y, &fl, &sub); if (k < -1) k = -1; lv_note(t, m == 0x203 ? -3 : -6, k, sub, 0, 0, 0, x, y); if (m == 0x203 && k >= 0 && IsWindow(h)) lv_note(t, -114, k, sub, 0, 0, 0, x, y); return 0; }
      t->press = i >= 0 && lv_state(t, i) & 2 && t->sel == 1 && t->focus && !md && fl == 4 ? 1 : 0;
      if (i >= 0) { if (style(h) & SINGLE) lv_only(t, i); else if (md & 4 && !right) { if (t->mark < 0) t->mark = 0; lv_range(t, t->mark, i); } else if (md & 8 && !right) { lv_set(t, i, lv_state(t, i) & 2 ? 1 : 3, 3); t->mark = i; } else if (!(lv_state(t, i) & 2)) lv_only(t, i); else lv_set(t, i, 1, 1); } else if (!md) lv_only(t, -1);
      if (!me(h)) return 0; t->downed = right ? 2 : 1; t->armed = i; t->from = (Pt){x, y}; SetCapture(h); return 0; }
    case 0x200: {
      if (t->downed) { int x = LO(b), y = HI(b), far = x - t->from.x > 4 || t->from.x - x > 4 || y - t->from.y > 4 || t->from.y - y > 4;
        if (t->armed >= 0 && far) { int r = t->downed; t->downed = 0; ReleaseCapture(); t->press = 0; lv_note(t, r == 2 ? -111 : -109, t->armed, 0, 0, 0, 0, t->from.x, t->from.y); }
        else if (t->armed < 0 && (far || t->band) && !(style(h) & SINGLE) && t->downed == 1) { t->band = 1; t->rub = (Rect){MIN(x, t->from.x), MIN(y, t->from.y), MAX(x, t->from.x) + 1, MAX(y, t->from.y) + 1}; for (i = 0; i < t->n; i++) { Rect r = mode(t) ? lv_part(t, i, 3) : lv_rect(t, i), q; lv_set(t, i, cross(&q, &r, &t->rub) ? 2 : 0, 2); } dirty(h); }
      } else if (t->ex & 0x48) { i = lv_hit(t, LO(b), HI(b), &fl, &sub); if (i < 0) i = -1; if (i != t->hot) { lv_dirty(t, t->hot); t->hot = i; lv_dirty(t, i); } } return 0; }
    case 0x202: case 0x205: if (t->downed) {
      int x = LO(b), y = HI(b), right = m == 0x205, was = t->armed, bd = t->band; t->downed = 0; t->band = 0; ReleaseCapture(); if (bd) { dirty(h); return 0; } i = lv_hit(t, x, y, &fl, &sub); if (i < -1) i = -1;
      if (!right && i >= 0 && i == was && !key_mods() && t->sel > 1) lv_only(t, i);
      if (t->press && i == was && !right && style(h) & 0x200) SetTimer(h, 7, 550, NULL); lv_note(t, right ? -5 : -2, i, sub, 0, 0, 0, x, y); if (right && IsWindow(h)) { Pt q = {x, y}; ClientToScreen(h, &q); SendMessageW(h, 0x7b, h, PACK(q.x, q.y)); } } return 0;
    case 0x113: if (a == 7) { KillTimer(h, 7); if (t->press) lv_begin_edit(t, t->cur); } return 0;
    case 0x100: {
      u32 n[6] = {0}; ((u16 *)(n + 3))[0] = a; if (tell(t, -155, n) || !me(h)) return 0; int c = t->cur < 0 ? 0 : t->cur, o = c, pg = lv_page(t), md = key_mods(), k = mode(t) == LISTV ? pg : 1; Rect r; GetClientRect(h, &r); int co = mode(t) == 0 || mode(t) == SMALL ? MAX(1, r.r / (mode(t) ? t->lw : t->sx)) : 0;
      switch (a) {
        case 0x26: c -= co ? co : 1; break; case 0x28: c += co ? co : 1; break; case 0x25: if (mode(t) == REPORT) { lv_scroll(t, 0, 0); return 0; } c -= co ? 1 : k; break; case 0x27: if (mode(t) == REPORT) { lv_scroll(t, 0, 1); return 0; } c += co ? 1 : k; break;
        case 0x21: c -= pg - 1; break; case 0x22: c += pg - 1; break; case 0x24: c = 0; break; case 0x23: c = t->n - 1; break;
        case 13: tell(t, -4, NULL); if (IsWindow(h) && t->cur >= 0 && t->sel) lv_note(t, -114, t->cur, 0, 0, 0, 0, 0, 0); return 0;
        case 32: if (t->cur >= 0) { if (t->ex & 4) lv_toggle(t, t->cur); else if (md & 8) lv_set(t, t->cur, lv_state(t, t->cur) & 2 ^ 2, 2); else lv_only(t, t->cur); } return 0; default: return 0; }
      if (!t->n) return 0; if (co && (c < 0 || c >= t->n)) c = o; c = MAX(0, MIN(c, t->n - 1)); if (md & 4 && !(style(h) & SINGLE)) { if (t->mark < 0) t->mark = o; lv_range(t, t->mark, c); } else if (md & 8 && !(style(h) & SINGLE)) lv_set(t, c, 1, 1); else lv_only(t, c); lv_see(t, c); return 0; }
    case 0x102: { if (a <= 32) return 0; u32 now = GetTickCount(); int k = now - t->seekat < 1000 ? lenw(t->seek) : 0; t->seekat = now; if (k < 30) { t->seek[k++] = a; t->seek[k] = 0; } i = lv_find(t, k == 1 ? t->cur : MAX(-1, t->cur - 1), t->seek, 1, 1); if (i >= 0) { lv_only(t, i); lv_see(t, i); } return 0; }
    case 0x1000: return t->bk; case 0x1001: t->bk = b; dirty(h); return 1; case 0x1002: return a < 4 ? t->img[a] : 0; case 0x1003: { if (a > 3) return 0; u32 o = t->img[a]; t->img[a] = b; if (!a) t->sx = t->sy = 0; t->lw = 0; lv_fresh(t); return o; } case 0x1004: return t->n;
    case 0x1005: case 0x104b: { // 가져오기: LVITEM
      i = p[1]; sub = p[2]; if (i < 0 || i >= t->n) return 0; int uni = m == 0x104b; if (p[0] & 1) { if (!virt(t) && sub < t->v[i].nsub && t->v[i].sub[sub].s == CALL && p[0] & 0x1000) p[5] = (u32)CALL; else give_text((void *)p[5], lv_text(t, i, sub, f, 520), p[6], uni); } if (p[0] & 2) p[7] = lv_img(t, i, sub); if (p[0] & 4) p[8] = virt(t) ? 0 : t->v[i].data; if (p[0] & 8) p[3] = lv_state(t, i) & p[4]; if (p[0] & 16) p[9] = virt(t) ? 0 : t->v[i].indent; return 1; }
    case 0x1006: case 0x104c: { i = p[1]; sub = p[2]; if (i < 0 || i >= t->n) return 0; if (p[0] & 8) lv_set(t, i, p[3], p[4]); if (virt(t)) return 0; Row *r = &t->v[i]; row_sub(r, sub); if (p[0] & 1) { drop(r->sub[sub].s); r->sub[sub].s = take_text((void *)p[5], m == 0x104c); t->lw = 0; } if (p[0] & 2) r->sub[sub].img = p[7]; if (p[0] & 4 && !sub) r->data = p[8]; if (p[0] & 16) r->indent = p[9]; if (p[0] & 7) lv_note(t, -101, i, sub, 0, 0, p[0] & 7, 0, 0); lv_dirty(t, i); return 1; }
    case 0x1007: case 0x104d: i = lv_insert(t, p, m == 0x104d); lv_fresh(t); return i;
    case 0x1008: i = lv_del(t, a); lv_fresh(t); return i; case 0x1009: { u32 quiet = lv_note(t, -104, -1, 0, 0, 0, 0, 0, 0); if (virt(t)) { t->n = 0; if (t->vs) memset(t->vs, 0, t->nvs); } else for (i = t->n; i--;) { t->n = i + 1; if (!quiet) lv_note(t, -103, i, 0, 0, 0, 0, 0, 0); row_free(&t->v[i]); } t->n = 0; t->sel = 0; t->cur = t->mark = t->hot = -1; t->top = 0; lv_fresh(t); return 1; }
    case 0x100a: return t->mask; case 0x100b: t->mask = a; return 1;
    case 0x100c: { u32 w = LO(b); int d = w & 0x100 ? -1 : 1; if (!(w & 0x700)) d = 1; if (w & 3 || !(w & 0x700)) { } i = (int)a; if (w & 0x300 && !(w & 3) && mode(t) == REPORT) { } for (int k = i + d; k >= 0 && k < t->n; k += d) if (!(w & 15) || (lv_state(t, k) & (w & 15)) == (w & 15)) return k; return -1; }
    case 0x100d: case 0x1053: { if (p[0] & 1) { if (virt(t)) return -1; for (int k = i + 1; k < t->n; k++) if (t->v[k].data == p[2]) return k; return -1; } wch *s = take_text((void *)p[1], m == 0x1053); int r = lv_find(t, i, s, p[0] & 8, p[0] & 0x20); release(s); return r; }
    case 0x100e: if (i < 0 || i >= t->n) return 0; lv_metric(t); *(Rect *)b = lv_part(t, i, ((Rect *)b)->l); return 1; case 0x1038: { int c = ((Rect *)b)->t, w = ((Rect *)b)->l; if (i < 0 || i >= t->n) return 0; Rect r = lv_rect(t, i); if (c < t->nc && (c || w == 2)) { r.l = col_x(t, c); r.r = r.l + t->c[c].cx; if (w == 1) r.r = r.l + (t->ex & 2 && lv_small(t) ? lv_small(t)->cx : 0); } if (!c && w == 2) r.l = lv_part(t, i, 2).l; *(Rect *)b = r; return 1; }
    case 0x100f: case 0x1031: if (i >= 0 && i < t->n && !virt(t)) { t->v[i].x = m == 0x100f ? LO(b) : ((Pt *)b)->x; t->v[i].y = m == 0x100f ? HI(b) : ((Pt *)b)->y; lv_fresh(t); } return 1; case 0x1010: { if (i < 0 || i >= t->n) return 0; Rect r = lv_rect(t, i); if (mode(t) == 0) r = lv_part(t, i, 1); *(Pt *)b = (Pt){r.l, r.t}; return 1; }
    case 0x1011: case 0x1057: { wch *s = take_text((void *)b, m == 0x1057); int r = text_w(t->b.font, s) + 12; release(s); return r; }
    case 0x1012: case 0x1039: { lv_metric(t); i = lv_hit(t, p[0], p[1], &fl, &sub); if (i < -1) i = m == 0x1039 ? -2 - i : -1; p[2] = m == 0x1039 && i >= 0 && sub ? 4 : fl; p[3] = i; if (m == 0x1039) p[4] = sub; return i; }
    case 0x1013: lv_see(t, i); return 1; case 0x1014: if (mode(t) == REPORT) { t->left += (int)a; t->top += (int)b / MAX(1, t->rh); t->left = MAX(0, t->left); t->top = MAX(0, t->top); } else { t->left = MAX(0, t->left + (int)a); t->top = MAX(0, t->top + (int)b); } lv_fresh(t); return 1; case 0x1015: for (; i <= (int)b; i++) lv_dirty(t, i); return 1; case 0x1016: for (i = 0; !virt(t) && i < t->n; i++) t->v[i].x = -1 << 20; lv_fresh(t); return 1; case 0x102a: lv_dirty(t, i); return 1;
    case 0x1017: case 0x1076: SetFocus(h); return lv_begin_edit(t, i); case 0x1018: return t->edit; case 0x10b3: lv_commit(t, 0); return 0;
    case 0x1019: case 0x105f: { if (i < 0 || i >= t->nc) return 0; LCol *c = &t->c[i]; if (p[0] & 1) p[1] = c->fmt; if (p[0] & 2) p[2] = c->cx; if (p[0] & 4) give_text((void *)p[3], c->s, p[4], m == 0x105f); if (p[0] & 8) p[5] = i; if (p[0] & 16) p[6] = c->img; if (p[0] & 32) p[7] = i; return 1; }
    case 0x101a: case 0x1060: case 0x101b: case 0x1061: {
      int neu = m == 0x101b || m == 0x1061, uni = m >= 0x1060; if (neu) { if (i < 0 || i > t->nc) i = t->nc; t->c = resize(t->c, (t->nc + 1) * sizeof(LCol)); memmove(t->c + i + 1, t->c + i, (t->nc - i) * sizeof(LCol)); t->nc++; t->c[i] = (LCol){NULL, 10, 0, -1}; if (!virt(t) && t->nc > 1) for (int k = 0; k < t->n; k++) if (t->v[k].nsub > i && (i || t->nc > 1) && i < t->nc - 1) { row_sub(&t->v[k], t->v[k].nsub); memmove(t->v[k].sub + i + 1, t->v[k].sub + i, (t->v[k].nsub - i - 1) * sizeof(Sub)); t->v[k].sub[i] = (Sub){0}; } } else if (i < 0 || i >= t->nc) return 0;
      LCol *c = &t->c[i]; if (p[0] & 1) c->fmt = p[1]; if (p[0] & 2) c->cx = p[2]; if (p[0] & 4) { release(c->s); c->s = take_text((void *)p[3], uni); } if (p[0] & 16) c->img = p[6]; if (i == 0) c->fmt &= ~3; u32 hi[12] = {(p[0] & 2 || neu ? 1 : 0) | (p[0] & 4 ? 2 : 0) | 4, c->cx, (u32)c->s, 0, 0, 0x4000 | (c->fmt & 0xfe03), 0, c->img, p[7]}; if (p[0] & 16) hi[0] |= 0x20; if (p[0] & 32) hi[0] |= 0x80; SendMessageW(t->head, neu ? 0x120a : 0x120c, i, (u32)hi); lv_fresh(t); return neu ? i : 1; }
    case 0x101c: if (i < 0 || i >= t->nc) return 0; release(t->c[i].s); t->nc--; memmove(t->c + i, t->c + i + 1, (t->nc - i) * sizeof(LCol)); if (!virt(t)) for (int k = 0; k < t->n; k++) if (t->v[k].nsub > i && t->v[k].nsub > 1) { drop(t->v[k].sub[i].s); memmove(t->v[k].sub + i, t->v[k].sub + i + 1, (--t->v[k].nsub - i) * sizeof(Sub)); } SendMessageW(t->head, 0x1202, i, 0); lv_fresh(t); return 1;
    case 0x101d: return mode(t) == LISTV ? t->lw : i >= 0 && i < t->nc ? t->c[i].cx : 0;
    case 0x101e: { int w = LO(b); if (b == ~0u || b == ~1u || (u16)b >= 0xfffe) w = (short)b; if (mode(t) == LISTV) { if (w > 0) t->lw = w; lv_fresh(t); return 1; } if (i < 0 || i >= t->nc) return 0; if (w < 0) { int k = w == -2 && t->c[i].s ? text_w(t->b.font, t->c[i].s) + 24 : 10; Images *im = lv_small(t); for (int j = virt(t) ? t->top : 0; j < t->n && j < (virt(t) ? t->top + lv_page(t) : 5000); j++) k = MAX(k, text_w(t->b.font, lv_text(t, j, i, f, 520)) + 14 + (i == 0 && im ? im->cx + 4 : 0) + (i == 0 && t->ex & 4 ? 18 : 0)); if (w == -2 && i == t->nc - 1) { Rect r; GetClientRect(h, &r); k = MAX(k, r.r + t->left - col_x(t, i) - t->left); } w = k; } t->c[i].cx = w; u32 hi[12] = {1, w}; SendMessageW(t->head, 0x120c, i, (u32)hi); lv_fresh(t); return 1; }
    case 0x101f: return t->head; case 0x1021: return 0; case 0x1022: GetClientRect(h, (Rect *)b); return 1; case 0x1023: return t->fg == ~0u ? 0 : t->fg; case 0x1024: t->fg = b; dirty(h); return 1; case 0x1025: return t->tbk; case 0x1026: t->tbk = b; dirty(h); return 1; case 0x1027: return mode(t) == REPORT || mode(t) == LISTV ? t->top : 0; case 0x1028: return mode(t) == LISTV ? lv_page(t) * MAX(1, lv_area(t).r / t->lw) : mode(t) == REPORT ? lv_page(t) : t->n; case 0x1029: *(Pt *)b = (Pt){t->left, t->top}; return 1;
    case 0x102b: if (i == -1) { if (p[3] & p[4] & 2 && style(h) & SINGLE) return 0; for (i = 0; i < t->n; i++) lv_set(t, i, p[3], p[4] & ~1); if (p[4] & 1 && !(p[3] & 1) && t->cur >= 0) lv_set(t, t->cur, 0, 1); return 1; } return lv_set(t, i, p[3], p[4]);
    case 0x102c: return lv_state(t, i) & b; case 0x102d: case 0x1073: if (i < 0 || i >= t->n) return 0; return give_text((void *)p[5], lv_text(t, i, p[2], f, 520), p[6], m == 0x1073); case 0x102e: case 0x1074: { if (virt(t) || i < 0 || i >= t->n) return 0; row_sub(&t->v[i], p[2]); Sub *s = &t->v[i].sub[p[2]]; wch *neu = take_text((void *)p[5], m == 0x1074); if (s->s && neu && s->s != CALL && neu != CALL && !lstrcmpW(s->s, neu)) { release(neu); return 1; } drop(s->s); s->s = neu; if (!p[2]) t->lw = 0; lv_dirty(t, i); return 1; }
    case 0x102f: if (virt(t)) { t->n = a; if (t->nvs < t->n) { t->vs = resize(t->vs, t->n + 64); t->nvs = t->n + 64; } if (t->cur >= t->n) t->cur = -1; t->sel = 0; for (i = 0; i < t->nvs; i++) if (i >= t->n) t->vs[i] = 0; else t->sel += t->vs[i]; lv_fresh(t); } return 1;
    case 0x1030: case 0x1051: { if (virt(t)) return 0; Row *tmp = alloc((t->n + 1) * sizeof(Row)); int c = t->cur; u32 key = c >= 0 ? (u32)t->v[c].sub : 0, mk = t->mark >= 0 && t->mark < t->n ? (u32)t->v[t->mark].sub : 0; if (m == 0x1051) for (i = 0; i < t->n; i++) t->v[i].x = i; lv_sort(t, t->v, tmp, t->n, (void *)b, a, m == 0x1051, 0); for (i = 0; i < t->n; i++) { if (m == 0x1051) t->v[i].x = -1 << 20; if (key && (u32)t->v[i].sub == key) t->cur = i; if (mk && (u32)t->v[i].sub == mk) t->mark = i; } release(tmp); dirty(h); return 1; }
    case 0x1032: return t->sel; case 0x1033: return a ? PACK(t->lw ? t->lw : 100, t->rh) : PACK(t->sx, t->sy); case 0x1035: { u32 o = PACK(t->sx, t->sy); t->sx = LO(b) > 0 ? LO(b) : 0; t->sy = HI(b) > 0 ? HI(b) : 0; lv_fresh(t); return o; } case 0x1036: { u32 o = t->ex; t->ex = a ? (o & ~a) | (b & a) : b; if (t->ex & 4 && !(o & 4) && !virt(t)) for (i = 0; i < t->n; i++) if (!(t->v[i].state & 0xf000)) t->v[i].state |= 0x1000; lv_fresh(t); return o; } case 0x1037: return t->ex;
    case 0x103a: return SendMessageW(t->head, 0x1212, a, b); case 0x103b: return SendMessageW(t->head, 0x1211, a, b); case 0x103c: { int o = t->hot; t->hot = a; return o; } case 0x103d: return t->hot; case 0x1040: return PACK(200, t->rh * (i < 0 ? t->n : i) + head_h(t)); case 0x1042: return t->mark; case 0x1043: { int o = t->mark; t->mark = b; return o; } case 0x104a: { u32 o = t->tip; t->tip = a; return o; } case 0x104e: return t->tip;
    case 0x108e: SetWindowLongW(h, -16, style(h) & ~3 | (a & 3)); return 1; case 0x108f: return mode(t); case 0x10b6: return i >= 0 && i < t->n; case 0x10b4: case 0x10b5: return a; case 0x1034: case 0x1075: return 0;
    case 0x2005: { int o = t->b.uni; t->b.uni = a; return o; } case 0x2006: return t->b.uni;
  }
  return DefWindowProcW(h, m, a, b);
}
