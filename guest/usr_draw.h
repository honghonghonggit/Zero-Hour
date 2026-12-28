// 네모 계산과 글 쓰기, 자잘한 그림

int API SetRect(Rect *r, int l, int t, int e, int b) { if (!r) return 0; *r = (Rect){l, t, e, b}; return 1; }
int API SetRectEmpty(Rect *r) { if (!r) return 0; *r = (Rect){0}; return 1; }
int API CopyRect(Rect *d, const Rect *s) { if (!d || !s) return 0; *d = *s; return 1; }
int API IsRectEmpty(const Rect *r) { return !r || empty(r); }
int API EqualRect(const Rect *a, const Rect *b) { return a && b && !memcmp(a, b, 16); }
int API InflateRect(Rect *r, int x, int y) { if (!r) return 0; r->l -= x; r->r += x; r->t -= y; r->b += y; return 1; }
int API OffsetRect(Rect *r, int x, int y) { if (!r) return 0; shift(r, x, y); return 1; }
int API PtInRect(const Rect *r, Pt p) { return r && in_rect(r, p.x, p.y); }
int API IntersectRect(Rect *d, const Rect *a, const Rect *b) { if (!d || !a || !b) return 0; return cross(d, a, b); }
int API UnionRect(Rect *d, const Rect *a, const Rect *b) { if (!d || !a || !b) return 0; if (empty(a)) { if (empty(b)) { *d = (Rect){0}; return 0; } *d = *b; } else if (empty(b)) *d = *a; else *d = (Rect){MIN(a->l, b->l), MIN(a->t, b->t), MAX(a->r, b->r), MAX(a->b, b->b)}; return 1; }
int API SubtractRect(Rect *d, const Rect *a, const Rect *b) { if (!d || !a || !b) return 0; Rect x, r = *a; if (cross(&x, a, b)) { if (x.t == r.t && x.b == r.b) { if (x.l == r.l) r.l = x.r; else if (x.r == r.r) r.r = x.l; } else if (x.l == r.l && x.r == r.r) { if (x.t == r.t) r.t = x.b; else if (x.b == r.b) r.b = x.t; } } *d = r; return !empty(&r); }
int API FillRect(u32 dc, const Rect *r, u32 b) { return ZhFill(dc, r, brush_of(b), 0xf0); }
int API InvertRect(u32 dc, const Rect *r) { return PatBlt(dc, r->l, r->t, r->r - r->l, r->b - r->t, 0x550009); }
int API FrameRect(u32 dc, const Rect *r, u32 b) {
  if (r->r <= r->l || r->b <= r->t) return 0;
  Rect v[4] = {{r->l, r->t, r->r, r->t + 1}, {r->l, r->b - 1, r->r, r->b}, {r->l, r->t, r->l + 1, r->b}, {r->r - 1, r->t, r->r, r->b}};
  for (int i = 0; i < 4; i++) FillRect(dc, &v[i], b);
  return 1;
}
int API DrawFocusRect(u32 dc, const Rect *r) { // 한 칸 걸러 하나씩 뒤집는다. 두 번 그리면 사라진다
  static u32 br;
  if (!br) { static const u16 v[8] = {0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa}; u32 b = CreateBitmap(8, 8, 1, 1, v); br = CreatePatternBrush(b); }
  u32 t = SetTextColor(dc, 0), b = SetBkColor(dc, 0xffffff), o = SelectObject(dc, br); int w = r->r - r->l, h = r->b - r->t;
  if (w > 0 && h > 0) { PatBlt(dc, r->l, r->t, w, 1, 0x5a0049); PatBlt(dc, r->l, r->b - 1, w, 1, 0x5a0049); PatBlt(dc, r->l, r->t + 1, 1, h - 2, 0x5a0049); PatBlt(dc, r->r - 1, r->t + 1, 1, h - 2, 0x5a0049); }
  SelectObject(dc, o); SetTextColor(dc, t); SetBkColor(dc, b);
  return 1;
}
static void edge(u32 dc, Rect *r, u32 f, u32 a, u32 b) { if (f & 1) fill(dc, (Rect){r->l, r->t, r->l + 1, r->b}, a); if (f & 2) fill(dc, (Rect){r->l, r->t, r->r, r->t + 1}, a); if (f & 4) fill(dc, (Rect){r->r - 1, r->t, r->r, r->b}, b); if (f & 8) fill(dc, (Rect){r->l, r->b - 1, r->r, r->b}, b); if (f & 1) r->l++; if (f & 2) r->t++; if (f & 4) r->r--; if (f & 8) r->b--; }
int API DrawEdge(u32 dc, Rect *q, u32 e, u32 f) {
  Rect r = *q;
  u32 hi = 0xffffff, lo = 0xb3bac6, dk = 0x8b93a1;
  if (f & 0x4000 || f & 0x8000) { if (e & 3) edge(dc, &r, f, lo, lo); if (e & 12) edge(dc, &r, f, colors[f & 0x8000 ? 5 : 15], colors[f & 0x8000 ? 5 : 15]); }
  else { if (e & 1) edge(dc, &r, f, 0xe6e9ef, dk); else if (e & 2) edge(dc, &r, f, lo, hi); if (e & 4) edge(dc, &r, f, hi, lo); else if (e & 8) edge(dc, &r, f, dk, 0xe6e9ef); }
  if (f & 0x800) fill(dc, r, colors[15]);
  if (f & 0x2000) *q = r;
  return 1;
}
static void check_mark(u32 dc, Rect r, u32 c) { int x = (r.l + r.r) / 2, y = (r.t + r.b) / 2; Pt v[] = {{x - 3, y}, {x - 1, y + 2}, {x + 4, y - 3}}, u[] = {{x - 3, y + 1}, {x - 1, y + 3}, {x + 4, y - 2}}; lines(dc, c, 1, v, 3); lines(dc, c, 1, u, 3); }
static void push_face(u32 dc, Rect r, int down, int off, int def, int hot) { pill(dc, r, off ? 0xf0f2f6 : down ? 0xd9e4fb : hot ? 0xf1f5fe : 0xffffff, off ? 0xd5d9e1 : def ? C_BLUE : down || hot ? 0x8fb0f3 : 0xb9c0cc, 7); }
int API DrawFrameControl(u32 dc, Rect *q, u32 type, u32 st) {
  Rect r = *q; int down = st & 0x200, off = st & 0x100, on = st & 0x400;
  int s = MIN(r.r - r.l, r.b - r.t); Rect c = {(r.l + r.r - s) / 2, (r.t + r.b - s) / 2}; c.r = c.l + s; c.b = c.t + s;
  u32 ink = off ? 0xb3bac6 : C_INK;
  if (type == 4) {
    u32 k = st & 0xff;
    if (k & 0x10) push_face(dc, r, down || on, off, 0, 0);
    else if (k & 4) { u32 b = CreateSolidBrush(rgb(on ? C_BLUE : 0xffffff)), p = CreatePen(0, 1, rgb(on ? C_BLUE : 0x8b93a1)), ob = SelectObject(dc, b), op = SelectObject(dc, p); Ellipse(dc, c.l, c.t, c.r, c.b); SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p); if (on) { Rect d = inset(c, s / 3); pill(dc, d, 0xffffff, 0xffffff, s); } }
    else { pill(dc, c, off ? 0xf0f2f6 : on ? C_BLUE : down ? 0xd9e4fb : 0xffffff, on && !off ? C_BLUE : 0x8b93a1, 4); if (on) check_mark(dc, c, off ? 0x8b93a1 : 0xffffff); }
  } else if (type == 3) {
    push_face(dc, r, down, off, 0, 0);
    int k = st & 7; if (k == 5) k = 1; if (st & 8) k = 4;
    if (k < 4) arrow(dc, r, k, ink, 4);
  } else if (type == 1) {
    push_face(dc, r, down, off, 0, 0);
    int x = (r.l + r.r) / 2, y = (r.t + r.b) / 2, k = st & 15;
    if (k == 0) { Pt u[] = {{x - 3, y - 3}, {x + 4, y + 4}}, v[] = {{x + 3, y - 3}, {x - 4, y + 4}}; lines(dc, ink, 1, u, 2); lines(dc, ink, 1, v, 2); } else if (k == 1) fill(dc, (Rect){x - 3, y + 2, x + 4, y + 3}, ink); else box(dc, (Rect){x - 3, y - 3, x + 4, y + 4}, ink);
  } else if (type == 2) { if (st & 1) check_mark(dc, r, ink); else if (st & 2) pill(dc, inset(c, s / 3), ink, ink, s); else arrow(dc, r, 3, ink, 4); }
  if (st & 0x2000) *q = inset(r, 2);
  return 1;
}

// ---- DrawText ----

static int width(u32 dc, const wch *s, int n) { Pt z = {0}; if (n > 0) GetTextExtentPoint32W(dc, s, n, &z); return z.x; }
/** &를 떼고 밑줄 그을 자리를 돌려준다 */
static int strip(const wch *s, int n, wch *o, int *m, int keep) { int k = 0, u = -1; for (int i = 0; i < n; i++) { if (!keep && s[i] == '&') { if (i + 1 < n && s[i + 1] == '&') i++; else { if (i + 1 < n) u = k; continue; } } o[k++] = s[i]; } *m = u; return k; }
static int draw_text(u32 dc, const wch *s, int n, Rect *rc, u32 f, const int *par) {
  if (n < 0) n = s ? lenw(s) : 0;
  int tm[15]; GetTextMetricsW(dc, tm);
  int lh = tm[0] + (f & 0x200 ? tm[4] : 0), wmax = rc->r - rc->l, y = rc->t, widest = 0, lines_n = 0, tab = (f & 0x80 && !par ? f >> 8 & 255 : par ? par[1] : 8) * tm[5];
  if (f & 0x80 && !par) f &= 0xff;
  if (par) { rc->l += par[2]; rc->r -= par[3]; wmax = rc->r - rc->l; }
  if (!n && !(f & 0x400)) return 0;
  wch *t = alloc(2 * n + 8); int mark; n = strip(s, n, t, &mark, f & 0x800);
  struct { int a, n; } *ln = alloc(8 * (n + 2));
  // 줄 나누기
  if (f & 0x20) ln[lines_n].a = 0, ln[lines_n++].n = n;
  else for (int i = 0;;) {
    int e = i; while (e < n && t[e] != '\n' && t[e] != '\r') e++;
    int end = e; e += e < n && t[e] == '\r' && e + 1 < n && t[e + 1] == '\n' ? 2 : e < n ? 1 : 0;
    if (f & 0x10) {
      while (i < end && width(dc, t + i, end - i) > wmax) {
        int fit = 0; Pt z; GetTextExtentExPointW(dc, t + i, end - i, wmax, &fit, NULL, &z);
        int k = fit; if (k < 1) k = 1;
        if (i + k < end && t[i + k] != ' ') { int j = k; while (j > 0 && t[i + j - 1] != ' ' && t[i + j - 1] < 0x1100) j--; if (j > 0) k = j; else if (!(f & 0x2000)) { j = k; while (i + j < end && t[i + j] != ' ' && t[i + j] < 0x1100) j++; k = j; } }
        int q = k; while (q > 0 && t[i + q - 1] == ' ') q--;
        ln[lines_n].a = i; ln[lines_n++].n = q;
        i += k; while (i < end && t[i] == ' ') i++;
        if (i >= end) goto next;
      }
    }
    ln[lines_n].a = i; ln[lines_n++].n = end - i;
  next:
    if (e >= n && !(e > end && e == n)) break;
    i = e;
    if (i >= n) { break; }
  }
  if (f & 0x20) { if (f & 8) y = rc->b - lh; else if (f & 4) y = rc->t + (rc->b - rc->t - lh) / 2; }
  int calc = f & 0x400, saved = 0;
  if (!calc && !(f & 0x100)) { saved = SaveDC(dc); IntersectClipRect(dc, rc->l, rc->t, rc->r, rc->b); }
  for (int i = 0; i < lines_n; i++, y += lh) {
    wch *p = t + ln[i].a; int k = ln[i].n, w = 0; wch cut[260];
    int tabs = 0; if (f & 0x40) for (int j = 0; j < k; j++) tabs |= p[j] == '\t';
    w = tabs ? 0 : width(dc, p, k);
    if (tabs) for (int j = 0, st = 0; j <= k; j++) if (j == k || p[j] == '\t') { w += width(dc, p + st, j - st); if (j < k) w = (w / tab + 1) * tab; st = j + 1; }
    if (f & 0x4c000 && w > wmax && !tabs && k < 250) { // 넘치면 말줄임표
      int dots = width(dc, L"...", 3), q = k;
      if (f & 0x4000) { int tail = k; while (tail > 0 && p[tail - 1] != '\\') tail--; if (tail) { q = tail; while (q > 0 && width(dc, p, q) + dots + width(dc, p + tail - 1, k - tail + 1) > wmax) q--; memcpy(cut, p, 2 * q); memcpy(cut + q, L"...", 6); memcpy(cut + q + 3, p + tail - 1, 2 * (k - tail + 1)); k = q + 3 + k - tail + 1; goto done; } }
      while (q > 0 && width(dc, p, q) + dots > wmax) q--;
      memcpy(cut, p, 2 * q); memcpy(cut + q, L"...", 6); k = q + 3;
    done: p = cut; w = width(dc, p, k);
    }
    widest = MAX(widest, w);
    if (calc) continue;
    int x = f & 1 ? rc->l + (wmax - w) / 2 : f & 2 ? rc->r - w : rc->l;
    if (tabs) { int at = 0; for (int j = 0, st = 0; j <= k; j++) if (j == k || p[j] == '\t') { ExtTextOutW(dc, x + at, y, 0, NULL, p + st, j - st, NULL); at += width(dc, p + st, j - st); if (j < k) at = (at / tab + 1) * tab; st = j + 1; } }
    else ExtTextOutW(dc, x, y, 0, NULL, p, k, NULL);
    if (mark >= ln[i].a && mark < ln[i].a + ln[i].n && !(f & 0x100000)) { int a = width(dc, t + ln[i].a, mark - ln[i].a), b = width(dc, t + mark, 1); Rect u = {x + a, y + tm[1] + 1, x + a + b, y + tm[1] + 2}; ZhFillColor(dc, &u, GetTextColor(dc)); }
  }
  if (saved) RestoreDC(dc, saved);
  if (calc) { rc->r = rc->l + widest; if (f & 0x20 && f & 12) ; rc->b = rc->t + lh * lines_n; }
  if (par) { rc->l -= par[2]; rc->r += par[3]; }
  release(t); release(ln);
  return calc || !(f & 0x20) ? lh * lines_n : y - rc->t;
}
int API DrawTextW(u32 dc, const wch *s, int n, Rect *r, u32 f) { return draw_text(dc, s, n, r, f, NULL); }
int API DrawTextExW(u32 dc, wch *s, int n, Rect *r, u32 f, const int *p) { return draw_text(dc, s, n, r, f, p); }
int API DrawTextA(u32 dc, const char *s, int n, Rect *r, u32 f) { if (n < 0) n = lena(s); wch *w = alloc(2 * n + 2); int k = MultiByteToWideChar(0, 0, s, n, w, n); int v = draw_text(dc, w, k, r, f, NULL); release(w); return v; }
int API DrawTextExA(u32 dc, char *s, int n, Rect *r, u32 f, const int *p) { if (n < 0) n = lena(s); wch *w = alloc(2 * n + 2); int k = MultiByteToWideChar(0, 0, s, n, w, n); int v = draw_text(dc, w, k, r, f, p); release(w); return v; }
static int tabbed(u32 dc, int x, int y, const wch *s, int n, int nt, const int *t, int org, int out) {
  int tm[15], w = 0; GetTextMetricsW(dc, tm);
  for (int i = 0, st = 0; i <= n; i++) if (i == n || s[i] == '\t') {
    if (out) ExtTextOutW(dc, x + w, y, 0, NULL, s + st, i - st, NULL);
    w += width(dc, s + st, i - st); st = i + 1;
    if (i < n) { int at = x + w - org, k = 0; if (nt == 1 && t[0] > 0 || !nt) { int d = nt ? t[0] : 8 * tm[5]; k = (at / d + 1) * d; } else { for (int j = 0; j < nt; j++) if (t[j] > at) { k = t[j]; break; } if (!k) k = (at / (8 * tm[5]) + 1) * 8 * tm[5]; } w = k + org - x; }
  }
  return PACK(w, tm[0]);
}
int API TabbedTextOutW(u32 dc, int x, int y, const wch *s, int n, int nt, const int *t, int org) { return tabbed(dc, x, y, s, n, nt, t, org, 1); }
u32 API GetTabbedTextExtentW(u32 dc, const wch *s, int n, int nt, const int *t) { return tabbed(dc, 0, 0, s, n, nt, t, 0, 0); }
int API TabbedTextOutA(u32 dc, int x, int y, const char *s, int n, int nt, const int *t, int org) { wch *w = alloc(2 * n + 2); n = MultiByteToWideChar(0, 0, s, n, w, n); int r = tabbed(dc, x, y, w, n, nt, t, org, 1); release(w); return r; }
u32 API GetTabbedTextExtentA(u32 dc, const char *s, int n, int nt, const int *t) { wch *w = alloc(2 * n + 2); n = MultiByteToWideChar(0, 0, s, n, w, n); int r = tabbed(dc, 0, 0, w, n, nt, t, 0, 0); release(w); return r; }
int API GrayStringW(u32, u32, void *, u32, int, int, int, int, int);
int API GrayStringA(u32 dc, u32 br, void *f, uptr l, int n, int x, int y, int w, int h) { wch *t = wide((char *)l); GrayStringW(dc, br, f, (u32)t, 0, x, y, w, h); release(t); return 1; }
int API GrayStringW(u32 dc, u32 br, void *f, u32 l, int n, int x, int y, int w, int h) { u32 o = SetTextColor(dc, rgb(C_DIM)); ExtTextOutW(dc, x, y, 0, NULL, (wch *)l, n ? n : lenw((wch *)l), NULL); SetTextColor(dc, o); return 1; }
int API DrawStateW(u32 dc, u32 br, void *f, u32 l, u32 n, int x, int y, int w, int h, u32 k) {
  int t = k & 15, off = k & 0x20;
  if (t == 1 || t == 2) { u32 o = GetTextColor(dc); if (off) SetTextColor(dc, rgb(C_DIM)); int b = SetBkMode(dc, 1); Rect r = {x, y, x + (w ? w : 2000), y + (h ? h : 200)}; draw_text(dc, (wch *)l, n ? n : -1, &r, 0x120 | (t == 1 ? 0x800 : 0), NULL); SetBkMode(dc, b); SetTextColor(dc, o); }
  else if (t == 3) DrawIconEx(dc, x, y, l, w, h, 0, 0, 3);
  else if (t == 4) { int bm[6]; GetObjectW(l, 24, bm); u32 m = CreateCompatibleDC(dc), o = SelectObject(m, l); if (off) GdiAlphaBlend(dc, x, y, bm[1], bm[2], m, 0, 0, bm[1], bm[2], 0x600000); else BitBlt(dc, x, y, bm[1], bm[2], m, 0, 0, 0xcc0020); SelectObject(m, o); DeleteDC(m); }
  else if (f) return ((int (STD *)(u32, u32, u32, int, int))f)(dc, l, n, w, h);
  return 1;
}
int API DrawStateA(u32 dc, u32 br, void *f, u32 l, u32 n, int x, int y, int w, int h, u32 k) { int t = k & 15; if (t != 1 && t != 2) return DrawStateW(dc, br, f, l, n, x, y, w, h, k); wch *s = wide((char *)l); int r = DrawStateW(dc, br, f, (u32)s, n, x, y, w, h, k); release(s); return r; }

// ---- 화면 크기와 설정 ----

int API GetSystemMetrics(int i) {
  int sw = SCREEN_W, sh = SCREEN_H;
  i16 v[] = {sw, sh, BAR, BAR, CAPTION + 1, 1, 1, 3, 3, BAR, BAR, 32, 32, 32, 32, MENU_H, sw, sh - CAPTION, 0, 1, BAR, BAR, 0, 0, 0, 0, 0, 0, 132, CAPTION + 8, 34, 26, 4, 4, 132, CAPTION + 8, 4, 4, 75, 75, 0, 0, 0, 5, 0, 2, 2, 160, CAPTION, 16, 16, 21, 22, 20, 20, MENU_H, 0, 160, CAPTION, sw + 12, sh + 12, sw + 8, sh + 8, 3, 0, 0, 0, 0, 4, 4, 0, 16, 16, 0, 0, 1, 0, 0, sw, sh, 1, 1};
  return (u32)i < countof(v) ? v[i] : i == 0x1000 ? 0 : 0;
}
static int spi(u32 a, u32 u, u32 *p, int wide_) {
  static u32 on = 0;
  switch (a) {
    case 0x30: *(Rect *)p = (Rect){0, 0, SCREEN_W, SCREEN_H}; return 1;
    case 0x29: { // NONCLIENTMETRICS
      u32 n = wide_ ? 500 : 340; u8 *q = (u8 *)p; memset(q + 4, 0, MIN(p[0], n) - 4);
      p[1] = 1; p[2] = p[3] = BAR; p[4] = 34; p[5] = CAPTION;
      int lf = wide_ ? 92 : 60, at = 24;
      for (int i = 0; i < 5; i++) { int *f = (int *)(q + at); f[0] = -12; f[4] = 400; for (int k = 0; k < 6; k++) if (wide_) ((wch *)(f + 7))[k] = L"Tahoma"[k]; else ((char *)(f + 7))[k] = "Tahoma"[k]; at += lf; if (i == 0) { *(int *)(q + at) = 20; *(int *)(q + at + 4) = 20; at += 8; } if (i == 1) { *(int *)(q + at) = 20; *(int *)(q + at + 4) = MENU_H; at += 8; } }
      return 1; }
    case 0x1f: { int *f = (int *)p; memset(f, 0, wide_ ? 92 : 60); f[0] = -12; f[4] = 400; for (int k = 0; k < 6; k++) if (wide_) ((wch *)(f + 7))[k] = L"Tahoma"[k]; else ((char *)(f + 7))[k] = "Tahoma"[k]; return 1; }
    case 0x2d: memset(p + 1, 0, p[0] - 4); return 1;
    case 0x68: *p = 3; return 1; case 0x6c: *p = 3; return 1;
    case 0x26: case 0x4a: case 0x1022: case 0x1002: case 0x1004: case 0x1006: case 0x1008: *p = a == 0x26 || a == 0x4a; return 1;
    case 0x42: if (p) p[1] = 0; return 1;
    case 0x6a: case 0x5e: *p = 0; return 1; case 0x66: *p = 400; return 1; case 0x62: case 0x64: *p = 4; return 1; case 0x16: *p = 0; return 1; case 0x0a: *p = 31; return 1; case 5: *p = 1; return 1; case 0x2006: *p = 1; return 1; case 0x1b: *p = 0; return 1;
    case 0x200a: *p = 1; return 1;
    case 3: p[0] = p[1] = 0; p[2] = 0; return 1; case 0x73: if (p) { if (wide_) *(wch *)p = 0; else *(char *)p = 0; } return 1; case 0x10: *p = 0; return 1; case 0x0e: *p = 0; return 1; case 0x72: *p = 0; return 1;
  }
  return !(a & 1) || a > 0x2000 ? 0 : 1; // 정하는 쪽(홀수)은 받아들이는 척만 한다
}
int API SystemParametersInfoW(u32 a, u32 u, void *p, u32 f) { return a == 0x14 ? ZhWallpaper(p ? p : L"") : spi(a, u, p, 1); }
int API SystemParametersInfoA(u32 a, u32 u, void *p, u32 f) { if (a != 0x14) return spi(a, u, p, 0); wch *w = wide(p ? p : ""); int r = ZhWallpaper(w); release(w); return r; }
#define MON 0x10001
u32 API MonitorFromWindow(u32 h, u32 f) { return MON; }
u32 API MonitorFromPoint(Pt p, u32 f) { return f || in_rect(&desk->win, p.x, p.y) ? MON : 0; }
u32 API MonitorFromRect(const Rect *r, u32 f) { Rect x; return f || cross(&x, r, &desk->win) ? MON : 0; }
int API GetMonitorInfoW(u32 m, u32 *p) { memcpy(p + 1, &desk->win, 16); memcpy(p + 5, &desk->win, 16); p[9] = 1; if (p[0] >= 104) put_text((wch *)(p + 10), L"\\\\.\\DISPLAY1", 32); return 1; }
int API GetMonitorInfoA(u32 m, u32 *p) { memcpy(p + 1, &desk->win, 16); memcpy(p + 5, &desk->win, 16); p[9] = 1; if (p[0] >= 72) memcpy(p + 10, "\\\\.\\DISPLAY1", 13); return 1; }
int API EnumDisplayMonitors(u32 dc, const Rect *r, int (STD *f)(u32, u32, Rect *, u32), u32 v) { Rect d = desk->win; f(MON, dc, &d, v); return 1; }
int API EnumDisplayDevicesW(const wch *d, u32 i, u32 *p, u32 f) { if (i) return 0; memset(p + 1, 0, p[0] - 4); put_text((wch *)(p + 1), L"\\\\.\\DISPLAY1", 32); put_text((wch *)(p + 17), L"Zero-Hour Display", 128); if (p[0] > 324) p[81] = 5; return 1; }
int API EnumDisplaySettingsW(const wch *d, u32 i, u8 *p) { if (i && i < 0xfffffffe) return 0; *(u32 *)(p + 72) = 0x5c0000; *(u32 *)(p + 168) = 32; *(u32 *)(p + 172) = SCREEN_W; *(u32 *)(p + 176) = SCREEN_H; *(u32 *)(p + 184) = 60; return 1; }
int API EnumDisplaySettingsA(const char *d, u32 i, u8 *p) { if (i && i < 0xfffffffe) return 0; *(u32 *)(p + 40) = 0x5c0000; *(u32 *)(p + 104) = 32; *(u32 *)(p + 108) = SCREEN_W; *(u32 *)(p + 112) = SCREEN_H; *(u32 *)(p + 120) = 60; return 1; }
int API EnumDisplaySettingsExW(const wch *d, u32 i, u8 *p, u32 f) { return EnumDisplaySettingsW(d, i, p); }
int API EnumDisplaySettingsExA(const char *d, u32 i, u8 *p, u32 f) { return EnumDisplaySettingsA(d, i, p); }
int API ChangeDisplaySettingsW(void *p, u32 f) { return 0; }
int API ChangeDisplaySettingsA(void *p, u32 f) { return 0; }
int API ChangeDisplaySettingsExW(const wch *d, void *p, u32 h, u32 f, void *l) { return 0; }
int API SetProcessDPIAware(void) { return 1; }
int API IsProcessDPIAware(void) { return 1; }
int API SetProcessDefaultLayout(u32 l) { return 1; }
int API GetProcessDefaultLayout(u32 *p) { *p = 0; return 1; }

// ---- 화면 설정(DisplayConfig). 길은 하나, 모드는 그 길의 화면 쪽과 모니터 쪽 둘이다. ----
// Qt 6은 "없다"는 답을 확인하지 않고 받은 개수만큼 자리를 잡는다.
static u32 display_paths(u32 f, u32 *n, u32 *m) {
  if (!n || !m || !(f & 7)) return 87;
  *n = 1; *m = 2;
  return 0;
}
u32 API GetDisplayConfigBufferSizes(u32 f, u32 *n, u32 *m) { return display_paths(f, n, m); }
u32 API QueryDisplayConfig(u32 f, u32 *n, u32 *path, u32 *m, u32 *mode, u32 *topology) {
  if (!n || !m || !path || !mode) return 87;
  if (*n < 1 || *m < 2) return 122;
  u32 no = display_paths(f, n, m);
  if (no) return no;
  // 카드 번호(LUID)는 1, 화면 쪽 모드가 0번, 모니터 쪽 모드가 1번. 60Hz, 배율 없음.
  static const u32 PATH[18] = {1, 0, 0, 0, 1, 1, 0, 0, 1, 5, 1, 1, 60, 1, 1, 1, 1, 1};
  memcpy(path, PATH, sizeof PATH);
  memset(mode, 0, 128);
  mode[0] = 1; mode[2] = 1; mode[4] = SCREEN_W; mode[5] = SCREEN_H; mode[6] = 4;
  u32 *t = mode + 16;
  t[0] = 2; t[2] = 1; t[4] = SCREEN_W * SCREEN_H * 60;
  t[6] = SCREEN_H * 60; t[7] = 1; t[8] = 60; t[9] = 1;
  t[10] = t[12] = SCREEN_W; t[11] = t[13] = SCREEN_H; t[15] = 1;
  if (topology) *topology = 1;
  return 0;
}
u32 API DisplayConfigGetDeviceInfo(u32 *p) {
  if (!p) return 87;
  if (p[2] != 1 || p[3]) return 1168;
  if (p[0] == 1 && p[1] >= 84) { put_text((wch *)(p + 5), L"\\\\.\\DISPLAY1", 32); return 0; }
  if (p[0] == 2 && p[1] >= 420) {
    memset(p + 5, 0, p[1] - 20);
    p[5] = 1; p[6] = 5; p[8] = 1;
    put_text((wch *)(p + 9), L"Zero-Hour Display", 64);
    put_text((wch *)(p + 41), L"\\\\?\\DISPLAY#ZERO#1", 128);
    return 0;
  }
  return p[0] < 1 || p[0] > 2 ? 50 : 87;
}
