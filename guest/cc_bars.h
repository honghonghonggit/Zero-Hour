// 도구 모음, 상태 줄, 탭, 목록 머리글, 숫자 올림 단추, 진행 막대, 밀개, 풍선 도움말, 묶음 막대

/** 부모 창의 위나 아래에 스스로 붙는 막대의 자리 */
static void dock(u32 h, int tall) {
  u32 s = style(h); if (s & 0xc) return;
  Rect r; u32 p = GetParent(h); if (!p) return; GetClientRect(p, &r); int side = s & 3;
  Rect o; GetWindowRect(h, &o); MapWindowPoints(0, p, (Pt *)&o, 2);
  SetWindowPos(h, 0, side == 2 ? o.l : 0, side == 3 ? r.b - tall : side == 2 ? o.t : 0, r.r, tall, 0x14);
}

// ---- 도구 모음 ----

typedef struct { int img, id; u8 state, style, pad[2]; u32 data; int str; } Tbb; // 진짜 TBBUTTON과 같은 모양
typedef struct { Tbb b; wch *text; int cx; Rect r; } Btn;
typedef struct { u32 magic, inst, id; int n, first, std; } Strip;
typedef struct { Base b; Btn *v; int n, cap, bw, bh, iw, ih, padx, pady, hot, down, rows, indent, lead, minw, maxw, bwset, tracking, arrow, hotarrow; u32 img, dis, himg, tip, ex, own; wch **strs; int nstrs; int added; } Bar;
enum { TB_CHECKED = 1, TB_PRESSED = 2, TB_ENABLED = 4, TB_HIDDEN = 8, TB_MIXED = 16, TB_WRAP = 32 };
static const wch *btn_text(Bar *t, Btn *b) { if (b->text) return b->text; if (b->b.str >= 0 && b->b.str < t->nstrs) return t->strs[b->b.str]; return NULL; }
static Images *bar_img(Bar *t) { return IL(t->img ? t->img : t->own); }
static int bar_find(Bar *t, int id) { for (int i = 0; i < t->n; i++) if (t->v[i].b.id == id) return i; return -1; }
static int bar_size(Bar *t, Btn *b, u32 st) {
  if (b->b.style & 1) return b->cx ? b->cx : b->b.img > 0 ? b->b.img : 8;
  if (b->cx) return b->cx;
  const wch *s = btn_text(t, b); int shown = s && (!(st & 0x1000) || !(t->ex & 8) || b->b.style & 0x40), w;
  int drop = b->b.style & 8 && t->ex & 1 ? 13 : b->b.style & 0x80 ? 12 : 0, iw = IL(t->img) || t->own ? t->iw : 0; if (b->b.img == -2) iw = 0;
  if (st & 0x1000) w = iw + (shown ? text_w(t->b.font, s) + 6 : 0) + t->padx; else w = MAX(iw, shown && t->rows != -1 ? text_w(t->b.font, s) : 0) + t->padx;
  if (!(b->b.style & 0x10) && !(st & 0x1000 && shown)) w = MAX(w, t->bw);
  return MAX(w, t->minw) + drop;
}
static void bar_layout(Bar *t) {
  u32 st = style(t->b.h); Rect r; GetClientRect(t->b.h, &r); int x = t->indent, y = t->lead, text = 0;
  for (int i = 0; i < t->n; i++) if (!(t->v[i].b.style & 1)) { const wch *s = btn_text(t, &t->v[i]); if (s && *s && !(st & 0x1000 && t->ex & 8 && !(t->v[i].b.style & 0x40))) text = 1; }
  int fh = font_h(t->b.font), hh = st & 0x1000 ? MAX(t->ih, text ? fh : 0) + t->pady : t->ih + t->pady + (text ? fh : 0);
  if (!t->bwset || hh > t->bh) t->bh = MAX(hh, t->bwset ? t->bh : 0);
  if (!text && !t->bwset) t->bw = t->iw + t->padx; 
  if (st & 0x80) x = 0;
  for (int i = 0; i < t->n; i++) {
    Btn *b = &t->v[i]; if (b->b.state & TB_HIDDEN) { b->r = (Rect){0}; continue; }
    int w = bar_size(t, b, st);
    if (st & 0x80) { int k = b->b.style & 1 ? 8 : t->bh; b->r = (Rect){0, y, MAX(t->bw, w), y + k}; y += k; continue; }
    if (st & 0x200 && x + w > r.r && x > t->indent && r.r > 0) { x = t->indent; y += t->bh; }
    b->r = (Rect){x, y, x + w, y + t->bh}; x += w;
    if (b->b.state & TB_WRAP) { x = t->indent; y += t->bh + (b->b.style & 1 ? 8 : 0); }
  }
}
static int bar_rows(Bar *t) { int k = 1, y = -1; for (int i = 0; i < t->n; i++) if (!(t->v[i].b.state & TB_HIDDEN)) { if (y >= 0 && t->v[i].r.t > y) k++; y = MAX(y, t->v[i].r.t); } return k; }
static void bar_fit(Bar *t) { bar_layout(t); u32 s = style(t->b.h); int h = t->lead + 2 + t->bh; for (int i = 0; i < t->n; i++) h = MAX(h, t->v[i].r.b + 2); dock(t->b.h, h + (s & 0x40 ? 0 : 2)); bar_layout(t); dirty(t->b.h); }
static int bar_at(Bar *t, int x, int y) { for (int i = 0; i < t->n; i++) if (in_rect(&t->v[i].r, x, y)) return t->v[i].b.style & 1 ? -1 : i; return -1; }
static u32 custom(Base *b, u32 stage, u32 dc, Rect r, u32 item, u32 state, u32 data, u32 *more) { u32 v[24] = {0}; v[3] = stage; v[4] = dc; memcpy(v + 5, &r, 16); v[9] = item; v[10] = state; v[11] = data; if (more) memcpy(v + 12, more, 12); u32 k = tell(b, -12, v); if (more) memcpy(more, v + 12, 12); return k; }
static void bar_paint(Bar *t, u32 h, u32 a) {
  Buf B; u32 dc = buf_begin(&B, h, a), st = style(h); parent_fill(&t->b, dc, B.r); if (!(st & 0x8800)) fill(dc, B.r, C_FRAME);
  if (!(st & 0x40)) fill(dc, (Rect){0, 0, B.r.r, 1}, 0xe1e4ea);
  u32 cd = custom(&t->b, 1, dc, B.r, 0, 0, 0, NULL);
  if (!(cd & 4)) for (int i = 0; i < t->n; i++) {
    Btn *b = &t->v[i]; Rect r = b->r, x; if (b->b.state & TB_HIDDEN || !cross(&x, &r, &B.rc)) continue;
    if (b->b.style & 1) { if (st & 0x80) fill(dc, (Rect){r.l + 3, (r.t + r.b) / 2, r.r - 3, (r.t + r.b) / 2 + 1}, 0xcdd2db); else if (b->b.img <= 12) fill(dc, (Rect){(r.l + r.r) / 2, r.t + 3, (r.l + r.r) / 2 + 1, r.b - 3}, 0xcdd2db); continue; }
    int on = b->b.state & TB_CHECKED, off = !(b->b.state & TB_ENABLED) || st & OFF, press = b->b.state & TB_PRESSED || t->down == i && t->hot == i, hot = t->hot == i && !off;
    u32 s2 = cd & 0x20 ? custom(&t->b, 0x10001, dc, r, b->b.id, (on ? 8 : 0) | (off ? 4 : 0) | (hot ? 0x40 : 0) | (press ? 1 : 0), b->b.data, NULL) : 0; if (s2 & 4) continue;
    Rect f = inset(r, 1); if (press) pill(dc, f, 0xc9d9fb, 0x8fb0f3, 6); else if (on) pill(dc, f, 0xdbe6fd, 0x9dbaf5, 6); else if (hot) pill(dc, f, 0xe6eefe, 0xbcd0f8, 6);
    int whole = b->b.style & 0x80, drop = b->b.style & 8 && t->ex & 1; Rect in = r; if (drop) in.r -= 13; if (whole) in.r -= 10;
    const wch *s = btn_text(t, b); if (s && st & 0x1000 && t->ex & 8 && !(b->b.style & 0x40)) s = NULL;
    Images *im = off && IL(t->dis) ? IL(t->dis) : hot && IL(t->himg) ? IL(t->himg) : bar_img(t); int k = b->b.img & 0xffff, has = im && b->b.img >= 0 && k < im->n, iw = im && b->b.img != -2 ? t->iw : 0;
    int ix, iy; if (st & 0x1000) { ix = s && *s ? in.l + t->padx / 2 : (in.l + in.r - iw) / 2; iy = (in.t + in.b - t->ih) / 2; } else { ix = (in.l + in.r - iw) / 2; iy = s && *s ? in.t + t->pady / 2 : (in.t + in.b - t->ih) / 2; }
    if (has) img_draw(im, k, dc, ix, iy, 0, 0, 1, ~0u, off && !IL(t->dis));
    if (s && *s) { Rect q = in; u32 fl = 0x8024; if (st & 0x1000) q.l = ix + iw + (iw ? 4 : 0); else { q.t = im ? iy + t->ih : in.t; fl |= 1; } text(dc, t->b.font, off ? 0xa3a9b4 : C_INK, s, q, fl); }
    if (drop || whole) arrow(dc, (Rect){in.r - (whole ? 2 : 0), r.t, r.r - (whole ? 0 : 1), r.b}, 1, off ? 0xb3bac6 : 0x4b5563, 3);
  }
  if (cd & 0x10) custom(&t->b, 2, dc, B.r, 0, 0, 0, NULL);
  buf_end(&B, h);
}
/** 윈도우가 기본으로 주는 도구 그림. 선 몇 개로 직접 그린다 */
static u32 std_images(int set, int big) {
  int s = big ? 24 : 16; u32 il = ImageList_Create(s, s, 32, 16, 0); Images *im = IL(il);
  // 획마다 색 번호, 점들. 16x16 칸에 맞춘 좌표를 16진수 글자로 적는다
  static const char *const STD_SET[] = {
    "1:4142ab;1:b14cab;2:3b5d7b5939;2:9bbddbb99b", "1:22292b9b92622;2:5588;1:656dede868;", "3:33333e8e;3:33c3c7;1:52a254a4;2:777ededb7a7;", "2:c8c6a4646464;2:86446284;", "2:4846648a4b4;2:a2c4a6;",
    "4:33cc;4:c33c;", "1:323ede5aa232;1:a2a5d5;", "5:23235d6ded36;5:2363755b5;1:36f6dd2d;", "2:232dddd4c323;1:5359b9b3;1:4d4aca;", "1:333dcdc6936333;2:55a5;2:57a7;4:9aaccc;",
    "1:333dcdc3;2:55b5;2:58b8;2:5bb8;", "2:55657393b5868a;2:8c8d;", "2:626c;2:7393b5b7997973;1:99cc;", "2:4848c4;5:a2c4a6;5:62488c;", "1:46d6dc4c46;1:5653b3b6;2:5acace5e;"};
  static const char *const VIEW[] = {
    "2:3377733;5:9bbdbdb;", "2:3353;2:3858;5:88a8;", "1:3353;1:3656;1:3959;5:7393;5:7696;", "1:33d3;1:36d6;1:39d9;1:3cdc;", "2:43474b;1:73b3;1:76a6;1:7999;", "2:434b;1:7393;1:76b6;1:79d9;", "2:434b;1:73d3;1:7696;1:79b9;", "2:434b;1:73a3;1:76d6;1:7999;", "5:235ded36;2:8a84;2:6684a6;", "5:235ded36;2:c5c9;", "5:235ded36;4:7bb7;", "5:235ded36;2:8cc8;"};
  static const char *const HIST[] = {"2:d828;2:6428 6c;", "2:28d8;2:a4d8ac;", "5:3437dcd434;", "5:36b3dc3c36;", "2:4848 b8;"};
  static const u32 INK[] = {0, 0x4b5563, 0x2f6fed, 0xb7791f, 0xd9480f, 0xe0a82e};
  const char *const *v = set == 4 ? VIEW : set == 8 ? HIST : STD_SET; int n = set == 4 ? 12 : set == 8 ? 5 : 15;
  for (int i = 0; i < n; i++) {
    u32 *p, b = dib(s, s, &p), dc = CreateCompatibleDC(0), o = SelectObject(dc, b); Rect all = {0, 0, s, s}; fill(dc, all, 0xff00ff);
    for (const char *q = v[i]; *q; ) {
      u32 c = INK[*q - '0']; q += 2; Pt pt[24]; int m = 0;
      for (; *q && *q != ';'; ) { if (*q == ' ') { q++; continue; } if (!q[1] || q[1] == ';') { q++; continue; } int x = *q <= '9' ? *q - '0' : *q - 'a' + 10, y = q[1] <= '9' ? q[1] - '0' : q[1] - 'a' + 10; pt[m++] = (Pt){x * s / 16, y * s / 16}; q += 2; }
      if (*q == ';') q++;
      if (m == 1) pt[m++] = pt[0]; lines(dc, c, 1, pt, m); if (m > 1) fill(dc, (Rect){pt[m - 1].x, pt[m - 1].y, pt[m - 1].x + 1, pt[m - 1].y + 1}, c);
    }
    SelectObject(dc, o); DeleteDC(dc); add(im, b, 0, 0xff00ff, 1); DeleteObject(b);
  }
  return il;
}
static int bar_bitmap(Bar *t, int n, u32 inst, u32 id) {
  if (!t->own) { t->own = ImageList_Create(t->iw, t->ih, 32, 16, 0); }
  Images *o = IL(t->own); int at = o->n;
  if (inst == ~0u) { int big = id & 1; u32 s = std_images(id & ~3, big); Images *q = IL(s); if (!at && (o->cx != q->cx || o->cy != q->cy)) { ImageList_SetIconSize(t->own, q->cx, q->cy); t->iw = q->cx; t->ih = q->cy; } int k = o->n; if (q->cx == o->cx) { grow(o, k + q->n); memcpy(o->px + k * o->cx * o->cy, q->px, q->n * o->cx * o->cy * 4); o->n += q->n; } ImageList_Destroy(s); return at; }
  u32 b = inst ? LoadImageW(inst, (wch *)id, 0, 0, 0, 0) : id;
  if (b) { // 회색(c0c0c0)은 단추 바탕이라 비운다
    int bm[6]; GetObjectW(b, 24, bm); add(o, b, 0, 0xc0c0c0, 1); if (inst) DeleteObject(b);
  }
  if (o->n < at + n) { grow(o, at + n); memset(o->px + o->n * o->cx * o->cy, 0, (at + n - o->n) * o->cx * o->cy * 4); } o->n = MAX(o->n, at + n); if (n > 0) o->n = at + n;
  return at;
}
static int bar_insert(Bar *t, int at, const Tbb *b, int uni) {
  if (at < 0 || at > t->n) at = t->n;
  if (t->n == t->cap) t->v = resize(t->v, (t->cap = t->cap * 2 + 16) * sizeof(Btn));
  memmove(t->v + at + 1, t->v + at, (t->n - at) * sizeof(Btn)); t->n++;
  Btn *n = &t->v[at]; memset(n, 0, sizeof *n); n->b = *b; if (!IS_ID(b->str) && b->str != -1) { n->text = take_text((void *)b->str, uni); n->b.str = -1; } if (t->hot >= at) t->hot = -1;
  return 1;
}
static int bar_strings(Bar *t, u32 inst, u32 p, int uni) {
  int at = t->nstrs; wch buf[1024], *s = buf;
  if (inst) { int n = LoadStringW(inst, p, buf, 1023); if (!n) return -1; wch sep = buf[0]; buf[n] = buf[n + 1] = 0; if (sep < 0x80 && !(low(sep) >= 'a' && low(sep) <= 'z')) { s++; for (wch *q = s; *q; q++) if (*q == sep) *q = 0; } }
  else if (uni) s = (wch *)p; else { char *q = (char *)p; while (*q) { t->strs = resize(t->strs, 4 * (t->nstrs + 1)); t->strs[t->nstrs++] = wide(q); q += lena(q) + 1; } return at; }
  while (*s) { t->strs = resize(t->strs, 4 * (t->nstrs + 1)); t->strs[t->nstrs++] = copy_of(s); s += lenw(s) + 1; }
  return at;
}
static void bar_hot(Bar *t, int i) { if (t->hot == i) return; int o = t->hot; t->hot = i; if (o >= 0 && o < t->n) InvalidateRect(t->b.h, &t->v[o].r, 0); if (i >= 0) InvalidateRect(t->b.h, &t->v[i].r, 0); }
static u32 bar_state(Bar *t, int id, int bit, int on) { int i = bar_find(t, id); if (i < 0) return 0; u8 o = t->v[i].b.state; t->v[i].b.state = on ? o | bit : o & ~bit; if (o != t->v[i].b.state) { if (bit == TB_HIDDEN) { bar_layout(t); dirty(t->b.h); } else InvalidateRect(t->b.h, &t->v[i].r, 0); } return 1; }
static int bar_check(Bar *t, int i, int on) { // 묶인 단추는 하나만 눌려 있다
  if (on && t->v[i].b.style & 4) { for (int s = -1; s <= 1; s += 2) for (int k = i + s; k >= 0 && k < t->n && t->v[k].b.style & 4 && !(t->v[k].b.style & 1); k += s) if (t->v[k].b.state & 1) { t->v[k].b.state &= ~1; InvalidateRect(t->b.h, &t->v[k].r, 0); } }
  return bar_state(t, t->v[i].b.id, 1, on);
}
static u32 tip_make(Base *b);
static void tip_feed(u32 tip, u32 h, u32 m, u32 a, u32 l);
static u32 STD bar_proc(u32 h, u32 m, u32 a, u32 b) {
  Bar *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b);
  if (t && t->tip && (m == 0x200 || m == 0x201 || m == 0x202 || m == 0x204 || m == 0x2a3)) tip_feed(t->tip, h, m, a, b);
  int i;
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->iw = 16; t->ih = 15; t->padx = 7; t->pady = 6; t->bw = 23; t->bh = 22; t->hot = t->down = -1; t->indent = 0; t->lead = style(h) & 0x40 ? 0 : 2; if (style(h) & 0x100) t->tip = tip_make(&t->b); return 0;
    case 2: if (t->own) ImageList_Destroy(t->own); for (i = 0; i < t->n; i++) release(t->v[i].text); for (i = 0; i < t->nstrs; i++) release(t->strs[i]); release(t->v); release(t->strs); if (t->tip) DestroyWindow(t->tip); release(t); SetWindowLongW(h, 0, 0); return 0;
    case 0x14: return 1; case 0xf: case 0x318: bar_paint(t, h, a); return 0;
    case 5: if (!(style(h) & 0xc)) bar_fit(t); else { bar_layout(t); dirty(h); } return 0;
    case 0x30: t->b.font = a ? a : face; bar_layout(t); dirty(h); return 0; case 0x31: return t->b.font;
    case 0xa: dirty(h); return 0;
    case 0x200: { int k = bar_at(t, LO(b), HI(b)); if (t->down >= 0 && k != t->down) k = -1; if (k >= 0 && !(t->v[k].b.state & TB_ENABLED)) k = -1; if (k != t->hot) { u32 n[7] = {0, 0, 0, t->hot >= 0 ? t->v[t->hot].b.id : 0, k >= 0 ? t->v[k].b.id : 0, 1 | (t->hot < 0 ? 0x10 : 0) | (k < 0 ? 0x20 : 0)}; tell(t, -713, n); bar_hot(t, k); } if (!t->tracking) { u32 e[4] = {16, 2, h, 0}; TrackMouseEvent(e); t->tracking = 1; } return 0; }
    case 0x2a3: t->tracking = 0; if (t->down < 0) bar_hot(t, -1); return 0;
    case 0x201: case 0x203: {
      i = bar_at(t, LO(b), HI(b)); if (i < 0 || !(t->v[i].b.state & TB_ENABLED)) return 0; Btn *q = &t->v[i];
      if (q->b.style & 0x80 || q->b.style & 8 && (!(t->ex & 1) || LO(b) >= q->r.r - 13)) {
        u32 n[15] = {0}; n[3] = q->b.id; memcpy(n + 4, &q->b, 20); memcpy(n + 11, &q->r, 16); q->b.state |= TB_PRESSED; dirty(h); UpdateWindow(h); int id = q->b.id; u32 r = tell(t, -710, n); if (!IsWindow(h)) return 0; bar_state(t, id, TB_PRESSED, 0); dirty(h); if (r != 1) return 0; i = bar_find(t, id); if (i < 0) return 0;
      }
      t->down = t->hot = i; SetCapture(h); InvalidateRect(h, &t->v[i].r, 0); u32 n[15] = {0}; n[3] = t->v[i].b.id; tell(t, -701, n); return 0; }
    case 0x202: if (t->down >= 0) {
      int d = t->down, k = bar_at(t, LO(b), HI(b)); t->down = -1; ReleaseCapture(); if (d >= t->n) return 0; InvalidateRect(h, &t->v[d].r, 0); u32 n[15] = {0}; int id = n[3] = t->v[d].b.id; tell(t, -702, n); 
      if (k == d) { if (t->v[d].b.style & 2) { int on = !(t->v[d].b.state & 1); if (on || !(t->v[d].b.style & 4)) bar_check(t, d, on); } SendMessageW(t->b.parent, 0x111, id & 0xffff, h); }
      } return 0;
    case 0x204: case 0x205: { u32 n[15] = {0}; i = bar_at(t, LO(b), HI(b)); n[3] = i >= 0 ? t->v[i].b.id : -1; n[5] = LO(b); n[6] = HI(b); if (m == 0x205) tell(t, -5, n); break; }
    case 0x400 + 1: return bar_state(t, a, TB_ENABLED, LO(b)); case 0x400 + 2: i = bar_find(t, a); return i < 0 ? 0 : bar_check(t, i, LO(b)); case 0x400 + 3: return bar_state(t, a, TB_PRESSED, LO(b)); case 0x400 + 4: return bar_state(t, a, TB_HIDDEN, LO(b)); case 0x400 + 5: return bar_state(t, a, TB_MIXED, LO(b)); case 0x400 + 6: return bar_state(t, a, 0x80, LO(b));
    case 0x400 + 9: i = bar_find(t, a); return i < 0 ? -1 : !!(t->v[i].b.state & 4); case 0x400 + 10: i = bar_find(t, a); return i < 0 ? -1 : t->v[i].b.state & 1; case 0x400 + 11: i = bar_find(t, a); return i < 0 ? -1 : !!(t->v[i].b.state & 2); case 0x400 + 12: i = bar_find(t, a); return i < 0 ? -1 : !!(t->v[i].b.state & 8); case 0x400 + 13: i = bar_find(t, a); return i < 0 ? -1 : !!(t->v[i].b.state & 16);
    case 0x400 + 17: i = bar_find(t, a); if (i < 0) return 0; t->v[i].b.state = b; bar_layout(t); dirty(h); return 1; case 0x400 + 18: i = bar_find(t, a); return i < 0 ? -1 : t->v[i].b.state;
    case 0x400 + 19: { u32 *p = (u32 *)b; int r = bar_bitmap(t, a, p[0], p[1]); bar_layout(t); return r; }
    case 0x400 + 20: case 0x400 + 68: for (i = 0; i < (int)a; i++) bar_insert(t, -1, (Tbb *)b + i, m == 0x400 + 68); t->added = 1; bar_layout(t); dirty(h); return 1;
    case 0x400 + 21: case 0x400 + 67: bar_insert(t, a, (Tbb *)b, m == 0x400 + 67); bar_layout(t); dirty(h); return 1;
    case 0x400 + 22: if (a >= (u32)t->n) return 0; { u32 n[15] = {0}; n[3] = t->v[a].b.id; memcpy(n + 4, &t->v[a].b, 20); tell(t, -715, n); } release(t->v[a].text); t->n--; memmove(t->v + a, t->v + a + 1, (t->n - a) * sizeof(Btn)); t->hot = t->down = -1; bar_layout(t); dirty(h); return 1;
    case 0x400 + 23: if (a >= (u32)t->n) return 0; *(Tbb *)b = t->v[a].b; if (t->v[a].text) ((Tbb *)b)->str = (int)t->v[a].text; return 1;
    case 0x400 + 24: return t->n; case 0x400 + 25: return bar_find(t, a); case 0x400 + 26: case 0x400 + 76: case 0x400 + 27: return 0;
    case 0x400 + 28: case 0x400 + 77: return bar_strings(t, a, b, m == 0x400 + 77);
    case 0x400 + 29: case 0x400 + 51: i = m == 0x400 + 29 ? (int)a : bar_find(t, a); if (i < 0 || i >= t->n || t->v[i].b.state & TB_HIDDEN) return 0; bar_layout(t); *(Rect *)b = t->v[i].r; return 1;
    case 0x400 + 30: return 0;
    case 0x400 + 31: t->bw = LO(b) ? LO(b) : 24; t->bh = HI(b) ? HI(b) : 22; t->bwset = 1; bar_layout(t); dirty(h); return 1;
    case 0x400 + 32: t->iw = LO(b); t->ih = HI(b); if (!t->bwset) { t->bw = t->iw + t->padx; t->bh = t->ih + t->pady; } return 1;
    case 0x400 + 33: bar_fit(t); return 0; case 0x400 + 35: return t->tip; case 0x400 + 36: t->tip = a; return 0; case 0x400 + 37: { u32 o = t->b.parent; t->b.parent = a; return o; }
    case 0x400 + 39: if (b) GetClientRect(h, (Rect *)b); return 0; case 0x400 + 40: return bar_rows(t);
    case 0x400 + 42: if (a >= (u32)t->n) return 0; t->v[a].b.id = b; return 1;
    case 0x400 + 43: i = bar_find(t, a); if (i < 0) return 0; t->v[i].b.img = b; InvalidateRect(h, &t->v[i].r, 0); return 1; case 0x400 + 44: i = bar_find(t, a); return i < 0 ? 0 : t->v[i].b.img;
    case 0x400 + 46: { u32 *p = (u32 *)b; if (t->own) ImageList_SetImageCount(t->own, 0); bar_bitmap(t, p[4], p[2], p[3]); dirty(h); return 1; }
    case 0x400 + 45: case 0x400 + 75: { i = bar_find(t, a); const wch *s = i < 0 ? NULL : btn_text(t, &t->v[i]); return s ? give_text((void *)b, s, b ? 1024 : 0, m == 0x400 + 75) : -1; }
    case 0x400 + 47: t->indent = a; bar_layout(t); dirty(h); return 1;
    case 0x400 + 48: { u32 o = t->img; t->img = b; if (IL(b)) { t->iw = IL(b)->cx; t->ih = IL(b)->cy; if (!t->bwset) { t->bw = t->iw + t->padx; } } bar_layout(t); dirty(h); return o; }
    case 0x400 + 49: return t->img; case 0x400 + 50: return bar_bitmap(t, 0, ~0u, a); case 0x400 + 52: { u32 o = t->himg; t->himg = b; return o; } case 0x400 + 53: return t->himg; case 0x400 + 54: { u32 o = t->dis; t->dis = b; dirty(h); return o; } case 0x400 + 55: return t->dis;
    case 0x400 + 56: SetWindowLongW(h, -16, b); bar_layout(t); dirty(h); return 0; case 0x400 + 57: return style(h); case 0x400 + 58: return PACK(t->bw, t->bh);
    case 0x400 + 59: t->minw = LO(b); t->maxw = HI(b); bar_layout(t); return 1; case 0x400 + 60: t->rows = a ? a : -1; bar_layout(t); return 1; case 0x400 + 61: return 1;
    case 0x400 + 63: case 0x400 + 65: case 0x400 + 64: case 0x400 + 66: {
      u32 *p = (u32 *)b, mk = p[1]; i = mk & 0x80000000 ? (int)a : bar_find(t, a); if (i < 0 || i >= t->n) return m == 0x400 + 64 || m == 0x400 + 66 ? 0 : -1; Btn *q = &t->v[i]; int uni = m <= 0x400 + 64;
      // cbSize mask idCommand iImage fsState,fsStyle,cx lParam pszText cch
      if (m == 0x400 + 63 || m == 0x400 + 65) { if (mk & 1) p[3] = q->b.img; if (mk & 2) { const wch *s = btn_text(t, q); give_text((void *)p[6], s, p[7], uni); } if (mk & 4) *(u8 *)(p + 4) = q->b.state; if (mk & 8) ((u8 *)(p + 4))[1] = q->b.style; if (mk & 16) p[5] = q->b.data; if (mk & 32) p[2] = q->b.id; if (mk & 64) ((u16 *)(p + 4))[1] = q->r.r - q->r.l; return i; }
      if (mk & 1) q->b.img = p[3]; if (mk & 2) { release(q->text); q->text = take_text((void *)p[6], uni); } if (mk & 4) q->b.state = *(u8 *)(p + 4); if (mk & 8) q->b.style = ((u8 *)(p + 4))[1]; if (mk & 16) q->b.data = p[5]; if (mk & 32) q->b.id = p[2]; if (mk & 64) q->cx = ((u16 *)(p + 4))[1]; bar_layout(t); dirty(h); return 1; }
    case 0x400 + 69: { Pt *p = (Pt *)b; i = bar_at(t, p->x, p->y); return i; }
    case 0x400 + 71: return t->hot; case 0x400 + 72: { int o = t->hot; bar_hot(t, (int)a < t->n ? (int)a : -1); return o; } case 0x400 + 83: { Pt *p = (Pt *)b; bar_layout(t); int x = 0, y = 0; for (i = 0; i < t->n; i++) { x = MAX(x, t->v[i].r.r); y = MAX(y, t->v[i].r.b); } *p = (Pt){x, y}; return 1; }
    case 0x400 + 84: { u32 o = t->ex; t->ex = a ? (t->ex & ~a) | (b & a) : b; bar_layout(t); dirty(h); return o; } case 0x400 + 85: return t->ex; case 0x400 + 86: return PACK(t->padx, t->pady); case 0x400 + 87: { u32 o = PACK(t->padx, t->pady); t->padx = LO(b); t->pady = HI(b); bar_layout(t); return o; }
    case 0x2005: { int o = t->b.uni; t->b.uni = a; return o; } case 0x2006: return t->b.uni;
    case 0x4e: { Notify *n = (Notify *)b; if (n->code == -530 || n->code == -520) { u32 *p = (u32 *)b; i = bar_find(t, n->id); if (i >= 0) { const wch *s = btn_text(t, &t->v[i]); if (s && *s && (style(h) & 0x1000 && t->ex & 8)) { p[3] = (u32)s; return 0; } u32 g[8] = {0}; wch bf[256] = {0}; g[3] = (u32)bf; g[4] = 256; g[5] = n->id; g[6] = t->v[i].b.data; tell(t, t->b.uni ? -719 : -718, g); if (g[3] && *(wch *)g[3]) { static wch keep[256]; if (t->b.uni) put_text(keep, (wch *)g[3], 256); else { wch *w = wide((char *)g[3]); put_text(keep, w, 256); release(w); } p[3] = (u32)keep; return 0; } }
      if (t->b.uni || n->code == -520) return SendMessageW(t->b.parent, m, a, b);
      u32 d[90] = {0}; static wch got[256]; memcpy(d, n, 12); d[1] = n->id; ((Notify *)d)->code = -520; d[3] = (u32)(d + 4); SendMessageW(t->b.parent, m, a, (u32)d); if (d[3] && IS_ID(d[3])) { p[3] = d[3]; p[44] = d[24]; } else if (d[3]) { wch *w = wide((char *)d[3]); put_text(got, w, 256); release(w); p[3] = (u32)got; } return 0; } break; }
    case 0x111: case 0x2b: case 0x2c: case 0x134: case 0x133: return SendMessageW(t->b.parent, m, a, b);
  }
  return DefWindowProcW(h, m, a, b);
}
u32 API CreateToolbarEx(u32 p, u32 st, u32 id, int nb, u32 inst, u32 bm, const Tbb *v, int n, int dx, int dy, int bx, int by, u32 size) {
  u32 h = CreateWindowExW(0, L"ToolbarWindow32", NULL, st | CHILD, 0, 0, 0, 0, p, id, 0, NULL); if (!h) return 0;
  if (bx > 0 && by > 0) SendMessageW(h, 0x400 + 32, 0, PACK(bx, by)); if (dx > 0 && dy > 0) SendMessageW(h, 0x400 + 31, 0, PACK(dx, dy));
  if (nb || inst == ~0u) { u32 a[2] = {inst, bm}; SendMessageW(h, 0x400 + 19, nb, (u32)a); } if (n) SendMessageW(h, 0x400 + 68, n, (u32)v); SendMessageW(h, 0x400 + 33, 0, 0); return h;
}
u32 API CreateToolbar(u32 p, u32 st, u16 id, int nb, u32 inst, u16 bm, const Tbb *v, int n) { return CreateToolbarEx(p, st | 0x40, id, nb, inst, bm, v, n, 0, 0, 0, 0, 20); }
u32 API CreateMappedBitmap(u32 inst, int id, u32 f, void *m, int n) { return LoadImageW(inst, (wch *)(id & 0xffff), 0, 0, 0, 0x2000); }

// ---- 상태 줄 ----

typedef struct { wch *s; u32 data; int how, x; u32 icon; } Part;
typedef struct { Base b; Part v[64], simple; int n, is, minh; } Stat;
static int stat_h(Stat *s) { return MAX(font_h(s->b.font) + 8, s->minh + 4); }
static Rect stat_r(Stat *s, int i) { Rect r; GetClientRect(s->b.h, &r); int l = i ? s->v[i - 1].x : 0; return (Rect){l, 2, s->v[i].x == -1 ? r.r : MIN(s->v[i].x, r.r), r.b}; }
static u32 STD status_proc(u32 h, u32 m, u32 a, u32 b) {
  Stat *s = me(h); if (!s && m != 1) return DefWindowProcW(h, m, a, b); Part *p;
  switch (m) {
    case 1: s = begin(h, b, sizeof *s); s->n = 1; s->v[0].x = -1; if (!(style(h) & 3)) SetWindowLongW(h, -16, style(h) | 3); { Create *c = (Create *)b; if (c->name && !IS_ID(c->name)) s->v[0].s = copy_of(c->name); } return 0;
    case 2: release(s); SetWindowLongW(h, 0, 0); return 0;
    case 0x14: return 1; case 5: dock(h, stat_h(s)); dirty(h); return 0; case 0x30: s->b.font = a ? a : face; dock(h, stat_h(s)); dirty(h); return 0; case 0x31: return s->b.font;
    case 0xf: case 0x318: {
      Buf B; u32 dc = buf_begin(&B, h, a); fill(dc, B.r, 0xf7f8fa); fill(dc, (Rect){0, 0, B.r.r, 1}, 0xdfe3e9);
      for (int i = 0; i < (s->is ? 1 : s->n); i++) {
        p = s->is ? &s->simple : &s->v[i]; Rect r = s->is ? (Rect){0, 2, B.r.r, B.r.b} : stat_r(s, i); if (r.r <= r.l) continue;
        if (i + 1 < s->n && !s->is) fill(dc, (Rect){r.r - 1, 5, r.r, B.r.b - 4}, 0xd5dae2);
        if (p->how & 0x1000) { Rect q = {r.l + 1, r.t, r.r - 2, r.b}; DrawItem d = {0, GetWindowLongW(h, -12), i, 0, 0, h, dc, q, p->data}; int k = SaveDC(dc); SelectObject(dc, s->b.font); SetBkMode(dc, 1); IntersectClipRect(dc, q.l, q.t, q.r, q.b); SendMessageW(s->b.parent, 0x2b, d.id, (u32)&d); RestoreDC(dc, k); continue; }
        r.l += 7; r.r -= 4; if (p->icon) { DrawIconEx(dc, r.l - 3, (r.t + r.b - 16) / 2, p->icon, 16, 16, 0, 0, 3); r.l += 17; }
        if (p->s) { const wch *t = p->s; int al = 0; while (*t == '\t' && al < 2) t++, al++; text(dc, s->b.font, style(h) & OFF ? 0xa3a9b4 : 0x3f4654, t, r, 0x8824 | al); }
      }
      buf_end(&B, h); return 0; }
    case 0xc: a = 0; m = 0x40b; // 제목을 바꾸는 것은 첫 칸을 바꾸는 것
    case 0x401: case 0x40b: { int i = a & 0xff; if (i != 255 && i >= s->n) return 0; p = i == 255 ? &s->simple : &s->v[i]; p->how = a & 0xff00; if (p->how & 0x1000) p->data = b; else { release(p->s); p->s = take_text((void *)b, m == 0x40b); } dirty(h); return 1; }
    case 0xd: return give_text((void *)b, s->v[0].s, a, 1); case 0xe: return s->v[0].s ? lenw(s->v[0].s) : 0;
    case 0x402: case 0x40d: if (a >= (u32)s->n) return 0; if (s->v[a].how & 0x1000) return s->v[a].data; return PACK(give_text((void *)b, s->v[a].s, 1 << 20, m == 0x40d), s->v[a].how); case 0x403: case 0x40c: return a >= (u32)s->n ? 0 : PACK(s->v[a].s ? lenw(s->v[a].s) : 0, s->v[a].how);
    case 0x404: if ((int)a < 1 || !b) return 0; s->n = MIN(64, (int)a); for (int i = 0; i < s->n; i++) s->v[i].x = ((int *)b)[i]; dirty(h); return 1;
    case 0x406: if (b) for (int i = 0; i < s->n && i < (int)a; i++) ((int *)b)[i] = s->v[i].x; return s->n; case 0x407: ((int *)b)[0] = 0; ((int *)b)[1] = 2; ((int *)b)[2] = 2; return 1;
    case 0x408: s->minh = a; dock(h, stat_h(s)); return 0; case 0x409: s->is = a; dirty(h); tell(s, -880, NULL); return 1; case 0x40a: if (a >= (u32)s->n) return 0; *(Rect *)b = stat_r(s, a); return 1; case 0x40e: return s->is;
    case 0x40f: s->v[a & 63].icon = b; dirty(h); return 1; case 0x414: return s->v[a & 63].icon; case 0x410: case 0x411: return 0;
    case 0x84: { Rect r; GetWindowRect(h, &r); u32 top = GetParent(h); if (style(h) & 0x100 && LO(b) >= r.r - 16 && HI(b) >= r.b - 16 && style(top) & 0x40000 && !(style(top) & 0x01000000)) return 17; return 1; }
    case 0xa1: if (a == 17) return SendMessageW(GetParent(h), m, a, b); break;
    case 0x201: case 0x203: case 0x204: case 0x202: case 0x205: { u32 n[7] = {0}; n[3] = -1; for (int i = 0; i < s->n; i++) { Rect r = stat_r(s, i); if (in_rect(&r, LO(b), HI(b))) n[3] = i; } n[5] = LO(b); n[6] = HI(b); if (m == 0x202) tell(s, -2, n); if (m == 0x203) tell(s, -3, n); if (m == 0x205) tell(s, -5, n); return 0; }
    case 0x2005: { int o = s->b.uni; s->b.uni = a; return o; }
  }
  return DefWindowProcW(h, m, a, b);
}
u32 API CreateStatusWindowW(u32 st, const wch *t, u32 p, u32 id) { return CreateWindowExW(0, L"msctls_statusbar32", t, st, 0, 0, 0, 0, p, id, 0, NULL); }
u32 API CreateStatusWindowA(u32 st, const char *t, u32 p, u32 id) { wch *w = wide(t); u32 h = CreateStatusWindowW(st, w, p, id); release(w); return h; }
static void draw_stat(u32 dc, const Rect *r, const wch *s, u32 f) { if (!(f & 0x100)) box(dc, *r, 0xd5dae2); Rect q = inset(*r, 3); int al = 0; while (s && *s == '\t' && al < 2) s++, al++; if (s) text(dc, face, C_INK, s, q, 0x824 | al); }
int API DrawShadowText(u32 dc, const wch *s, u32 n, Rect *r, u32 f, u32 c, u32 sc, int dx, int dy) {
  Rect q = {r->l + dx, r->t + dy, r->r + dx, r->b + dy};
  int bk = SetBkMode(dc, 1); u32 was = SetTextColor(dc, sc);
  DrawTextW(dc, s, n, &q, f); SetTextColor(dc, c);
  int h = DrawTextW(dc, s, n, r, f); SetTextColor(dc, was); SetBkMode(dc, bk);
  return h;
}
void API DrawStatusTextW(u32 dc, const Rect *r, const wch *s, u32 f) { draw_stat(dc, r, s, f); }
void API DrawStatusTextA(u32 dc, const Rect *r, const char *s, u32 f) { wch *w = wide(s); draw_stat(dc, r, w, f); release(w); }
void API MenuHelp(u32 m, u32 a, u32 b, u32 menu, u32 inst, u32 st, u32 *ids) { if (m == 0x11f) { wch t[256] = {0}; int f = a >> 16; if (f == 0xffff && !b) { SendMessageW(st, 0x409, 0, 0); return; } if (!(f & 0x810)) LoadStringW(inst, (a & 0xffff) + ids[0], t, 256); SendMessageW(st, 0x409, 1, 0); SendMessageW(st, 0x40b, 0x1ff, (u32)t); } }

// ---- 탭 ----

typedef struct { wch *s; int img; u32 data, state; Rect r; } Page;
typedef struct { Base b; Page *v; int n, cur, foc, hot, th, tw, minw, rows, pad, padv, first, tracking; u32 img, tip; } Tabs;
static void tab_layout(Tabs *t) {
  u32 st = style(t->b.h); Rect r; GetClientRect(t->b.h, &r); int x = 2, fh = font_h(t->b.font), th = t->th ? t->th : MAX(fh, IL(t->img) ? IL(t->img)->cy : 0) + 2 * t->padv + 4, row = 0;
  for (int i = 0; i < t->n; i++) {
    int w = st & 0x400 && t->tw ? t->tw : (t->v[i].s ? text_w(t->b.font, t->v[i].s) : 0) + (IL(t->img) && t->v[i].img >= 0 ? IL(t->img)->cx + 4 : 0) + 2 * t->pad + 4; if (st & 0x2000 && t->tw) w = t->tw; w = MAX(w, t->minw > 0 ? t->minw : 34);
    if (st & 0x200 && x + w > r.r - 2 && x > 2) { x = 2; row++; }
    t->v[i].r = (Rect){x, row * th, x + w, (row + 1) * th}; x += w;
  }
  t->rows = row + 1; int off = 0;
  if (!(st & 0x200) && x > r.r && t->cur >= 0 && t->v[t->cur].r.r > r.r) off = t->v[t->cur].r.r - r.r + 2; // 고른 탭이 보이게 민다
  for (int i = 0; i < t->n; i++) { Rect *q = &t->v[i].r; q->l -= off; q->r -= off; int k = q->t / th; q->t = k * th + 2; q->b = q->t + th; if (st & 2) { q->t = r.b - 2 - (t->rows - k) * th; q->b = q->t + th; } }
}
static int tab_head(Tabs *t) { tab_layout(t); int th = t->n ? t->v[0].r.b - t->v[0].r.t : 20; return t->rows * th + 2; }
static int tab_at(Tabs *t, int x, int y) { for (int i = 0; i < t->n; i++) if (in_rect(&t->v[i].r, x, y)) return i; return -1; }
static void tab_pick(Tabs *t, int i) { if (i == t->cur) return; if (tell(t, -552, NULL)) return; t->cur = t->foc = i; tab_layout(t); dirty(t->b.h); tell(t, -551, NULL); }
static u32 STD tab_proc(u32 h, u32 m, u32 a, u32 b) {
  Tabs *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int i = a;
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->cur = t->foc = t->hot = -1; t->pad = 6; t->padv = 3; SetWindowLongW(h, -16, style(h) | 0x04000000); return 0;
    case 2: release(t->v); release(t); SetWindowLongW(h, 0, 0); return 0;
    case 0x14: return 1; case 5: tab_layout(t); dirty(h); return 0; case 0x30: t->b.font = a ? a : face; tab_layout(t); dirty(h); return 0; case 0x31: return t->b.font; case 0x87: return 0x81; case 7: case 8: dirty(h); return 0;
    case 0xf: case 0x318: {
      Buf B; u32 dc = buf_begin(&B, h, a), st = style(h); parent_fill(&t->b, dc, B.r); int hd = tab_head(t); Rect body = B.r; if (st & 2) body.b -= hd - 1; else body.t += hd - 1;
      if (!(st & 0x100)) { fill(dc, body, 0xfcfcfd); box(dc, body, 0xcfd4dd); }
      for (int k = 0; k < t->n; k++) {
        Page *p = &t->v[k]; Rect r = p->r; int on = k == t->cur, btn = st & 0x100;
        if (btn) { if (on) pill(dc, inset(r, 1), 0xdbe6fd, 0x9dbaf5, 6); else if (k == t->hot) pill(dc, inset(r, 1), 0xeef2fb, 0xd5deef, 6); }
        else if (on) { Rect q = r; if (st & 2) q.t = body.b - 1; else q.b = body.t + 1; if (t->rows > 1) q = r; fill(dc, q, 0xfcfcfd); fill(dc, (Rect){q.l, q.t, q.l + 1, q.b}, 0xcfd4dd); fill(dc, (Rect){q.r - 1, q.t, q.r, q.b}, 0xcfd4dd); if (st & 2) fill(dc, (Rect){q.l, q.b - 2, q.r, q.b}, C_BLUE); else fill(dc, (Rect){q.l, q.t, q.r, q.t + 2}, C_BLUE); }
        else if (k == t->hot) fill(dc, inset(r, 2), 0xe9eef8);
        if (st & 0x2000) { DrawItem d = {101, GetWindowLongW(h, -12), k, 1, on ? 1 : 0, h, dc, inset(r, 2), p->data}; int s = SaveDC(dc); SelectObject(dc, t->b.font); SendMessageW(t->b.parent, 0x2b, d.id, (u32)&d); RestoreDC(dc, s); continue; }
        Rect q = r; Images *im = IL(t->img); if (im && p->img >= 0) { int tw = p->s ? text_w(t->b.font, p->s) + 4 : 0, x = (r.l + r.r - im->cx - tw) / 2; img_draw(im, p->img, dc, x, (r.t + r.b - im->cy) / 2, 0, 0, 1, ~0u, 0); q.l = x + im->cx + 4; q.r = q.l + tw; }
        if (p->s) text(dc, t->b.font, st & OFF ? 0xa3a9b4 : on ? 0x1f2937 : 0x5b6472, p->s, q, 0x8025);
      }
      buf_end(&B, h); return 0; }
    case 0x200: { int k = tab_at(t, LO(b), HI(b)); if (k != t->hot) { t->hot = k; dirty(h); } if (!t->tracking) { u32 e[4] = {16, 2, h, 0}; TrackMouseEvent(e); t->tracking = 1; } if (t->tip) tip_feed(t->tip, h, m, a, b); return 0; } case 0x2a3: t->tracking = 0; if (t->hot >= 0) { t->hot = -1; dirty(h); } return 0;
    case 0x201: { int k = tab_at(t, LO(b), HI(b)); if (!(style(h) & 0x8000) && k >= 0) if (k == t->cur) SetFocus(h); if (k >= 0) tab_pick(t, k); return 0; }
    case 0x202: tell(t, -2, NULL); return 0; case 0x205: tell(t, -5, NULL); break;
    case 0x100: { u32 n[5] = {0}; n[3] = a; tell(t, -550, n); int k = t->cur; if (a == 0x25 || a == 0x26) k--; else if (a == 0x27 || a == 0x28) k++; else if (a == 0x24) k = 0; else if (a == 0x23) k = t->n - 1; if (k >= 0 && k < t->n) tab_pick(t, k); return 0; }
    case 0x1302: return t->img; case 0x1303: { u32 o = t->img; t->img = b; tab_layout(t); dirty(h); return o; } case 0x1304: return t->n;
    case 0x1305: case 0x133c: { u32 *p = (u32 *)b; if (i < 0 || i >= t->n) return 0; Page *g = &t->v[i]; if (p[0] & 1) give_text((void *)p[3], g->s, p[4], m == 0x133c); if (p[0] & 2) p[5] = g->img; if (p[0] & 8) p[6] = g->data; if (p[0] & 16) p[1] = g->state | (i == t->cur ? 1 : 0); return 1; }
    case 0x1306: case 0x133d: case 0x1307: case 0x133e: {
      u32 *p = (u32 *)b; int neu = m == 0x1307 || m == 0x133e, uni = m >= 0x133d; if (neu) { if (i < 0 || i > t->n) i = t->n; t->v = resize(t->v, (t->n + 1) * sizeof(Page)); memmove(t->v + i + 1, t->v + i, (t->n - i) * sizeof(Page)); t->n++; memset(&t->v[i], 0, sizeof(Page)); t->v[i].img = -1; if (t->cur < 0) t->cur = t->foc = 0; else if (i <= t->cur) t->cur++; } else if (i < 0 || i >= t->n) return 0;
      Page *g = &t->v[i]; if (p[0] & 1) { release(g->s); g->s = take_text((void *)p[3], uni); } if (p[0] & 2) g->img = p[5]; if (p[0] & 8) g->data = p[6]; tab_layout(t); dirty(h); return neu ? i : 1; }
    case 0x1308: if (i < 0 || i >= t->n) return 0; release(t->v[i].s); t->n--; memmove(t->v + i, t->v + i + 1, (t->n - i) * sizeof(Page)); if (t->cur == i) t->cur = -1; else if (t->cur > i) t->cur--; tab_layout(t); dirty(h); return 1; case 0x1309: t->n = 0; t->cur = t->foc = -1; dirty(h); return 1;
    case 0x130a: if (i < 0 || i >= t->n) return 0; tab_layout(t); *(Rect *)b = t->v[i].r; return 1; case 0x130b: return t->cur; case 0x130c: { int o = t->cur; if (i < -1 || i >= t->n) return -1; t->cur = t->foc = i; tab_layout(t); dirty(h); return o; }
    case 0x130d: { int *p = (int *)b, k = tab_at(t, p[0], p[1]); p[2] = k < 0 ? 1 : 6; return k; } case 0x130e: return 1;
    case 0x1328: { Rect *r = (Rect *)b; int hd = tab_head(t), k = style(h) & 0x100 ? 0 : 2; if (style(h) & 2) { if (a) { r->l -= k; r->t -= k; r->r += k; r->b += hd + k; } else { r->l += k; r->t += k; r->r -= k; r->b -= hd + k; } } else if (a) { r->l -= k + 2; r->t -= hd + k; r->r += k + 2; r->b += k; } else { r->l += k + 2; r->t += hd + k; r->r -= k + 2; r->b -= k; } return 0; }
    case 0x1329: { u32 o = PACK(t->tw, t->th); t->tw = LO(b); t->th = HI(b); tab_layout(t); dirty(h); return o; } case 0x132b: t->pad = LO(b); t->padv = HI(b); tab_layout(t); dirty(h); return 0; case 0x132c: tab_layout(t); return t->rows; case 0x132d: return t->tip; case 0x132e: t->tip = a; return 0; case 0x132f: return t->foc; case 0x1330: if (i >= 0 && i < t->n) tab_pick(t, i); return 0; case 0x1331: { int o = t->minw; t->minw = b; return o; }
    case 0x2005: { int o = t->b.uni; t->b.uni = a; return o; }
    case 0x111: case 0x4e: case 0x2b: case 0x133: case 0x134: case 0x135: case 0x138: return SendMessageW(t->b.parent, m, a, b);
  }
  return DefWindowProcW(h, m, a, b);
}

// ---- 목록 머리글 ----

typedef struct { wch *s; int cx, fmt, img, order; u32 data; } Col;
typedef struct { Base b; Col *v; int *ord, n, hot, down, drag, dx, tracking, tall; u32 img; } Head;
static int head_x(Head *t, int i) { int x = 0; for (int k = 0; k < t->n; k++) { if (t->ord[k] == i) return x; x += t->v[t->ord[k]].cx; } return x; }
static int head_at(Head *t, int x, int *edge) { int l = 0; *edge = 0; for (int k = 0; k < t->n; k++) { int i = t->ord[k], r = l + t->v[i].cx; if (x >= r - 4 && x < r + 5) { *edge = 1; int j = k; if (x >= r) for (j = k; j + 1 < t->n && !t->v[t->ord[j + 1]].cx; j++); return t->ord[j]; } if (x >= l && x < r) return i; l = r; } return -1; }
static u32 head_tell(Head *t, int code, int i) { u32 it[12] = {0}; if (i >= 0 && i < t->n) { it[0] = 1; it[1] = t->v[i].cx; } u32 n[6] = {0}; n[3] = i; n[4] = 0; n[5] = (u32)it; return tell(t, t->b.uni ? code - 20 : code, n); }
static u32 STD head_proc(u32 h, u32 m, u32 a, u32 b) {
  Head *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int i = a, e;
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->hot = t->down = t->drag = -1; return 0; case 2: release(t->v); release(t->ord); release(t); SetWindowLongW(h, 0, 0); return 0;
    case 0x14: return 1; case 0x30: t->b.font = a ? a : face; dirty(h); return 0; case 0x31: return t->b.font;
    case 0xf: case 0x318: {
      Buf B; u32 dc = buf_begin(&B, h, a); fill(dc, B.r, 0xfafbfc); fill(dc, (Rect){0, B.r.b - 1, B.r.r, B.r.b}, 0xdfe3e9); int x = 0;
      for (int k = 0; k < t->n; k++) {
        i = t->ord[k]; Col *c = &t->v[i]; Rect r = {x, 0, x + c->cx, B.r.b - 1}; x += c->cx; if (c->cx <= 0) continue; if (t->down == i) fill(dc, r, 0xdbe6fd); else if (t->hot == i) fill(dc, r, 0xeef3fd); fill(dc, (Rect){r.r - 1, 3, r.r, r.b - 3}, 0xdfe3e9);
        if (c->fmt & 0x8000) { DrawItem d = {100, GetWindowLongW(h, -12), i, 1, 0, h, dc, r, c->data}; SendMessageW(t->b.parent, 0x2b, d.id, (u32)&d); continue; }
        Rect q = {r.l + 6, r.t, r.r - 6, r.b}; Images *im = IL(t->img); if (im && c->fmt & 0x800 && c->img >= 0) { if (c->fmt & 0x1000) { img_draw(im, c->img, dc, q.r - im->cx, (r.b - im->cy) / 2, 0, 0, 1, ~0u, 0); q.r -= im->cx + 3; } else { img_draw(im, c->img, dc, q.l, (r.b - im->cy) / 2, 0, 0, 1, ~0u, 0); q.l += im->cx + 4; } }
        if (c->fmt & 0x600) { arrow(dc, (Rect){q.r - 9, 0, q.r, r.b}, c->fmt & 0x400 ? 0 : 1, 0x6b7280, 4); q.r -= 12; }
        if (c->s && c->s != CALL) text(dc, t->b.font, 0x4b5563, c->s, q, 0x8824 | ((c->fmt & 3) == 1 ? 2 : (c->fmt & 3) == 2 ? 1 : 0));
      }
      buf_end(&B, h); return 0; }
    case 0x20: { Pt p; GetCursorPos(&p); ScreenToClient(h, &p); head_at(t, p.x, &e); if (e || t->drag >= 0) { SetCursor(LoadCursorW(0, (wch *)32644)); return 1; } break; }
    case 0x200: if (t->drag >= 0) { int w = MAX(0, LO(b) - t->dx); if (w != t->v[t->drag].cx) { u32 it[12] = {1, w}, n[6] = {0}; n[3] = t->drag; n[5] = (u32)it; if (tell(t, t->b.uni ? -320 : -300, n)) return 0; t->v[t->drag].cx = it[1]; dirty(h); head_tell(t, -301, t->drag); head_tell(t, -308, t->drag); } return 0; } i = head_at(t, LO(b), &e); if (e) i = -1; if (t->hot != i) { t->hot = i; dirty(h); } if (!t->tracking) { u32 v[4] = {16, 2, h, 0}; TrackMouseEvent(v); t->tracking = 1; } return 0;
    case 0x2a3: t->tracking = 0; t->hot = -1; dirty(h); return 0;
    case 0x203: i = head_at(t, LO(b), &e); if (i >= 0) head_tell(t, e ? -305 : -303, i); if (e) return 0;
    case 0x201: i = head_at(t, LO(b), &e); if (i < 0) return 0; if (e) { if (head_tell(t, -306, i)) return 0; t->drag = i; t->dx = head_x(t, i); } else if (style(h) & 2) t->down = i; SetCapture(h); dirty(h); return 0;
    case 0x202: { int d = t->down, g = t->drag; t->down = t->drag = -1; if (GetCapture() == h) ReleaseCapture(); dirty(h); if (g >= 0) head_tell(t, -307, g); else if (d >= 0 && head_at(t, LO(b), &e) == d) head_tell(t, -302, d); return 0; }
    case 0x1200: return t->n;
    case 0x1201: case 0x120a: case 0x1204: case 0x120c: {
      u32 *p = (u32 *)b; int neu = m == 0x1201 || m == 0x120a, uni = m >= 0x120a; if (neu) { if (i < 0 || i > t->n) i = t->n; t->v = resize(t->v, (t->n + 1) * sizeof(Col)); t->ord = resize(t->ord, 4 * (t->n + 1)); memmove(t->v + i + 1, t->v + i, (t->n - i) * sizeof(Col)); memset(&t->v[i], 0, sizeof(Col)); t->v[i].img = -1; for (int k = 0; k < t->n; k++) if (t->ord[k] >= i) t->ord[k]++; int o = p[0] & 0x80 ? MIN(MAX(0, (int)p[8]), t->n) : i; memmove(t->ord + o + 1, t->ord + o, 4 * (t->n - o)); t->ord[o] = i; t->n++; } else if (i < 0 || i >= t->n) return 0;
      Col *c = &t->v[i]; if (p[0] & 1) c->cx = p[1]; if (p[0] & 2) { drop(c->s); c->s = take_text((void *)p[2], uni); } if (p[0] & 4) c->fmt = p[5]; if (p[0] & 8) c->data = p[6]; if (p[0] & 0x20) c->img = p[7]; dirty(h); if (!neu && p[0] & 1) head_tell(t, -301, i); return neu ? i : 1; }
    case 0x1203: case 0x120b: { u32 *p = (u32 *)b; if (i < 0 || i >= t->n) return 0; Col *c = &t->v[i]; if (p[0] & 1) p[1] = c->cx; if (p[0] & 2) give_text((void *)p[2], c->s == CALL ? L"" : c->s, p[4], m == 0x120b); if (p[0] & 4) p[5] = c->fmt; if (p[0] & 8) p[6] = c->data; if (p[0] & 0x20) p[7] = c->img; if (p[0] & 0x80) for (int k = 0; k < t->n; k++) if (t->ord[k] == i) p[8] = k; return 1; }
    case 0x1202: if (i < 0 || i >= t->n) return 0; drop(t->v[i].s); { int k = 0; for (int j = 0; j < t->n; j++) if (t->ord[j] != i) t->ord[k++] = t->ord[j] - (t->ord[j] > i); } t->n--; memmove(t->v + i, t->v + i + 1, (t->n - i) * sizeof(Col)); dirty(h); return 1;
    case 0x1205: { u32 *p = (u32 *)b; Rect *r = (Rect *)p[0]; Pos *w = (Pos *)p[1]; int k = font_h(t->b.font) + 9; *w = (Pos){h, 0, r->l, r->t, r->r - r->l, k, 0x14}; r->t += k; return 1; }
    case 0x1206: { int *p = (int *)b; i = head_at(t, p[0], &e); p[2] = i < 0 ? 1 : e ? 4 : 2; p[3] = i; return i; }
    case 0x1207: { Rect c; GetClientRect(h, &c); if (i < 0 || i >= t->n) return 0; int x = head_x(t, i); *(Rect *)b = (Rect){x, 0, x + t->v[i].cx, c.b}; return 1; }
    case 0x1208: { u32 o = t->img; t->img = b; dirty(h); return o; } case 0x1209: return t->img; case 0x120f: return i >= 0 && i < t->n ? t->ord[i] : i; case 0x1211: memcpy((void *)b, t->ord, 4 * MIN((int)a, t->n)); return 1; case 0x1212: memcpy(t->ord, (void *)b, 4 * MIN((int)a, t->n)); dirty(h); return 1;
    case 0x2005: { int o = t->b.uni; t->b.uni = a; return o; } case 0x2006: return t->b.uni;
  }
  return DefWindowProcW(h, m, a, b);
}

// ---- 숫자 올림 단추 ----

typedef struct { Base b; int lo, hi, pos, down, base, step; u32 buddy; } Spin;
static void spin_dock(Spin *t) { u32 s = style(t->b.h); if (!t->buddy || !(s & 12)) return; Rect r; GetWindowRect(t->buddy, &r); u32 p = GetParent(t->b.h); MapWindowPoints(0, p, (Pt *)&r, 2); int w = 17; if (r.r - r.l <= w) return; if (s & 4) { MoveWindow(t->buddy, r.l, r.t, r.r - r.l - w, r.b - r.t, 1); SetWindowPos(t->b.h, 0, r.r - w, r.t, w, r.b - r.t, 0x14); } else { MoveWindow(t->buddy, r.l + w, r.t, r.r - r.l - w, r.b - r.t, 1); SetWindowPos(t->b.h, 0, r.l, r.t, w, r.b - r.t, 0x14); } }
static void spin_show(Spin *t) { if (!t->buddy || !(style(t->b.h) & 2)) return; wch s[24]; int n = 0, neg = t->pos < 0 && t->base != 16; u32 v = neg ? -t->pos : t->pos; wch r[24]; int k = 0, g = 0; do { if (t->base == 10 && !(style(t->b.h) & 0x80) && g && g % 3 == 0) r[k++] = ','; int d = v % t->base; r[k++] = d < 10 ? '0' + d : 'A' + d - 10; v /= t->base; g++; } while (v); if (t->base == 16) { r[k++] = 'x'; r[k++] = '0'; } if (neg) r[k++] = '-'; while (k) s[n++] = r[--k]; s[n] = 0; wch o[24] = {0}; GetWindowTextW(t->buddy, o, 24); if (!same(o, s)) SetWindowTextW(t->buddy, s); }
static int spin_read(Spin *t) { if (!t->buddy || !(style(t->b.h) & 2)) return t->pos; wch s[32] = {0}; GetWindowTextW(t->buddy, s, 32); int v = 0, neg = 0, any = 0; for (wch *p = s; *p; p++) { int d = *p >= '0' && *p <= '9' ? *p - '0' : t->base == 16 && low(*p) >= 'a' && low(*p) <= 'f' ? low(*p) - 'a' + 10 : -1; if (*p == '-') neg = 1; else if (d >= 0) v = v * t->base + d, any = 1; } if (any) t->pos = neg ? -v : v; return t->pos; }
static int spin_put(Spin *t, int v) { int lo = MIN(t->lo, t->hi), hi = MAX(t->lo, t->hi), o = t->pos; t->pos = MAX(lo, MIN(hi, v)); spin_show(t); return o; }
static void spin_step(Spin *t, int up, int k) { u32 h = t->b.h; int d = (up ? 1 : -1) * (t->hi >= t->lo ? 1 : -1) * k; int p = spin_read(t); u32 n[5] = {0}; n[3] = p; n[4] = d; if (tell(t, -722, n) || !IsWindow(h)) return; int v = p + (int)n[4], lo = MIN(t->lo, t->hi), hi = MAX(t->lo, t->hi); if (v > hi) v = style(h) & 1 ? lo : hi; if (v < lo) v = style(h) & 1 ? hi : lo; spin_put(t, v); int hz = style(h) & 0x40; SendMessageW(t->b.parent, hz ? 0x114 : 0x115, PACK(4, t->pos), h); SendMessageW(t->b.parent, hz ? 0x114 : 0x115, PACK(8, t->pos), h); }
static u32 STD updown_proc(u32 h, u32 m, u32 a, u32 b) {
  Spin *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b);
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->hi = 0; t->lo = 100; t->base = 10; if (style(h) & 0x10) { t->buddy = GetWindow(h, 3); spin_dock(t); } return 0;
    case 2: release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 0xa: dirty(h); return 0;
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); parent_fill(&t->b, dc, B.r); int hz = style(h) & 0x40, off = style(h) & OFF; Rect u = B.r, d = B.r; if (hz) { u.l = d.r = B.r.r / 2; } else { u.b = d.t = B.r.b / 2; } u32 k = off ? 0xc3c9d4 : 0x4b5563; pill(dc, u, t->down == 1 ? 0xdbe6fd : 0xffffff, 0xc3c9d4, 5); pill(dc, d, t->down == 2 ? 0xdbe6fd : 0xffffff, 0xc3c9d4, 5); arrow(dc, u, hz ? 3 : 0, k, 3); arrow(dc, d, hz ? 2 : 1, k, 3); buf_end(&B, h); return 0; }
    case 0x201: case 0x203: { Rect r; GetClientRect(h, &r); int up = style(h) & 0x40 ? LO(b) >= r.r / 2 : HI(b) < r.b / 2; t->down = up ? 1 : 2; t->step = 0; SetCapture(h); dirty(h); SetTimer(h, 1, 400, NULL); if (t->buddy && GetFocus() != t->buddy) SetFocus(t->buddy); spin_step(t, up, 1); return 0; }
    case 0x113: if (t->down) { SetTimer(h, 1, 60, NULL); t->step++; spin_step(t, t->down == 1, t->step > 60 ? 20 : t->step > 25 ? 5 : 1); } return 0;
    case 0x202: if (t->down) { t->down = 0; KillTimer(h, 1); ReleaseCapture(); dirty(h); } return 0;
    case 0x465: t->hi = LO(b); t->lo = HI(b); return 0; case 0x466: return PACK(t->hi, t->lo); case 0x467: return PACK(spin_put(t, LO(b)), 0); case 0x468: return PACK(spin_read(t), 0); case 0x469: { u32 o = t->buddy; t->buddy = a; spin_dock(t); return o; } case 0x46a: return t->buddy; case 0x46b: return 1; case 0x46c: return 0;
    case 0x46d: { int o = t->base; t->base = a == 16 ? 16 : 10; spin_show(t); return o; } case 0x46e: return t->base; case 0x46f: t->lo = a; t->hi = b; return 0; case 0x470: if (a) *(int *)a = t->lo; if (b) *(int *)b = t->hi; return 0; case 0x471: return spin_put(t, b); case 0x472: if (b) *(int *)b = 0; return spin_read(t);
  }
  return DefWindowProcW(h, m, a, b);
}
u32 API CreateUpDownControl(u32 st, int x, int y, int cx, int cy, u32 p, int id, u32 inst, u32 bud, int hi, int lo, int pos) { u32 h = CreateWindowExW(0, L"msctls_updown32", NULL, st, x, y, cx, cy, p, id, inst, NULL); if (h) { SendMessageW(h, 0x469, bud, 0); SendMessageW(h, 0x46f, lo, hi); SendMessageW(h, 0x471, 0, pos); } return h; }

// ---- 진행 막대 ----

typedef struct { Base b; int lo, hi, pos, step, wait, phase; u32 color; } Prog;
static u32 STD progress_proc(u32 h, u32 m, u32 a, u32 b) {
  Prog *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int o;
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->hi = 100; t->step = 10; t->color = C_BLUE; SetWindowLongW(h, -20, GetWindowLongW(h, -20) & ~0x20200); SetWindowLongW(h, -16, style(h) & ~BORDER); return 0; case 2: release(t); SetWindowLongW(h, 0, 0); return 0;
    case 0x14: return 1; case 0x113: t->phase = (t->phase + 4) % 130; dirty(h); return 0;
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); parent_fill(&t->b, dc, B.r); pill(dc, B.r, 0xe6e9ef, 0xd5dae2, 6); int vert = style(h) & 4; Rect r = inset(B.r, 1); if (style(h) & 8) { int w = r.r - r.l; r.l += w * MAX(0, t->phase - 30) / 100; r.r = MIN(r.r, 1 + w * t->phase / 100); } else { int k = t->hi > t->lo ? MulDiv(vert ? r.b - r.t : r.r - r.l, t->pos - t->lo, t->hi - t->lo) : 0; if (vert) r.t = r.b - k; else r.r = r.l + k; } if (r.r > r.l && r.b > r.t) { if (r.r - r.l > 6 && r.b - r.t > 6) pill(dc, r, t->color, t->color, 5); else fill(dc, r, t->color); } buf_end(&B, h); return 0; }
    case 0x401: o = PACK(t->lo, t->hi); t->lo = LO(b); t->hi = HI(b); break; case 0x406: o = PACK(t->lo, t->hi); t->lo = a; t->hi = b; break; case 0x402: o = t->pos; t->pos = a; break; case 0x403: o = t->pos; t->pos += (int)a; break; case 0x404: o = t->step; t->step = a; return o; case 0x405: o = t->pos; t->pos += t->step; if (t->pos > t->hi) t->pos = t->lo; break;
    case 0x407: if (b) { ((int *)b)[0] = t->lo; ((int *)b)[1] = t->hi; } return a ? t->lo : t->hi; case 0x408: return t->pos; case 0x409: o = rgb(t->color); t->color = b == 0xff000000 ? C_BLUE : rgb(b); break; case 0x2001: return 0; case 0x40a: if (a) SetTimer(h, 1, b ? b : 30, NULL); else KillTimer(h, 1); return 1;
    default: return DefWindowProcW(h, m, a, b);
  }
  t->pos = MAX(t->lo, MIN(t->hi, t->pos)); dirty(h); return o;
}

// ---- 밀개 ----

typedef struct { Base b; int lo, hi, pos, page, line, freq, thumb, down, off, s0, s1; u32 bud[2]; } Slide;
static Rect slide_ch(Slide *t) { Rect r; GetClientRect(t->b.h, &r); int k = 11; return style(t->b.h) & 2 ? (Rect){12, k, 16, r.b - k} : (Rect){k, 12, r.r - k, 16}; }
static Rect slide_th(Slide *t) { Rect c = slide_ch(t); int v = style(t->b.h) & 2, len = v ? c.b - c.t : c.r - c.l, p = t->hi > t->lo ? MulDiv(len, t->pos - t->lo, t->hi - t->lo) : 0; return v ? (Rect){5, c.t + p - 5, 23, c.t + p + 6} : (Rect){c.l + p - 5, 5, c.l + p + 6, 23}; }
static void slide_tell(Slide *t, int code) { SendMessageW(t->b.parent, style(t->b.h) & 2 ? 0x115 : 0x114, PACK(code, code == 4 || code == 5 ? t->pos : 0), t->b.h); }
static void slide_to(Slide *t, int p, int code) { p = MAX(t->lo, MIN(t->hi, p)); if (p != t->pos) { t->pos = p; dirty(t->b.h); if (code >= 0) slide_tell(t, code); } }
static u32 STD track_proc(u32 h, u32 m, u32 a, u32 b) {
  Slide *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int v = style(h) & 2;
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->hi = 100; t->page = 20; t->line = 1; t->freq = 1; return 0; case 2: release(t); SetWindowLongW(h, 0, 0); return 0;
    case 0x14: return 1; case 7: case 8: case 0xa: dirty(h); return 0; case 0x87: return 1;
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); parent_fill(&t->b, dc, B.r); Rect c = slide_ch(t), q = slide_th(t); pill(dc, c, 0xd5dae2, 0xd5dae2, 4); Rect f = c; if (v) f.b = q.t + 5; else f.r = q.l + 5; if (f.r > f.l && f.b > f.t) fill(dc, inset(f, 1), 0x9dbaf5);
      if (!(style(h) & 0x10) && t->hi > t->lo) { int st = style(h) & 1 ? MAX(1, t->freq) : t->hi - t->lo; if ((t->hi - t->lo) / st > 200) st = (t->hi - t->lo) / 200 + 1; for (int k = t->lo; k <= t->hi; k += st) { int p = MulDiv(v ? c.b - c.t : c.r - c.l, k - t->lo, t->hi - t->lo); fill(dc, v ? (Rect){25, c.t + p, 28, c.t + p + 1} : (Rect){c.l + p, 25, c.l + p + 1, 28}, 0xa3a9b4); } }
      int off = style(h) & OFF; pill(dc, q, off ? 0xc3c9d4 : t->down ? 0x1a56c4 : C_BLUE, 0xffffff, 8); if (GetFocus() == h) box(dc, B.r, 0xbcd0f8); buf_end(&B, h); return 0; }
    case 0x201: { SetFocus(h); Rect q = slide_th(t); int p = v ? HI(b) : LO(b); if (in_rect(&q, LO(b), HI(b))) { t->down = 1; t->off = p - (v ? q.t : q.l) - 5; SetCapture(h); dirty(h); } else { int up = p > (v ? q.t : q.l); slide_to(t, t->pos + (up ? t->page : -t->page), up ? 3 : 2); slide_tell(t, 8); } return 0; }
    case 0x200: if (t->down) { Rect c = slide_ch(t); int len = v ? c.b - c.t : c.r - c.l, p = (v ? HI(b) - c.t : LO(b) - c.l) - t->off; slide_to(t, t->lo + MulDiv(p, t->hi - t->lo, MAX(1, len)), 5); } return 0;
    case 0x202: if (t->down) { t->down = 0; ReleaseCapture(); dirty(h); slide_tell(t, 4); slide_tell(t, 8); } return 0;
    case 0x100: switch (a) { case 0x25: case 0x26: slide_to(t, t->pos - t->line, 0); break; case 0x27: case 0x28: slide_to(t, t->pos + t->line, 1); break; case 0x21: slide_to(t, t->pos - t->page, 2); break; case 0x22: slide_to(t, t->pos + t->page, 3); break; case 0x24: slide_to(t, t->lo, 6); break; case 0x23: slide_to(t, t->hi, 7); break; default: return 0; } slide_tell(t, 8); return 0;
    case 0x20a: slide_to(t, t->pos - HI(a) / 120 * t->line, 4); return 0;
    case 0x400: return t->pos; case 0x401: return t->lo; case 0x402: return t->hi; case 0x405: t->pos = MAX(t->lo, MIN(t->hi, (int)b)); if (a) dirty(h); return 0; case 0x406: t->lo = LO(b); t->hi = HI(b); break; case 0x407: t->lo = b; break; case 0x408: t->hi = b; break; case 0x409: return 0; case 0x40a: case 0x40b: case 0x40c: return 0; case 0x40d: t->pos = t->lo; break;
    case 0x414: t->freq = a; dirty(h); return 0; case 0x415: { int o = t->page; t->page = b; return o; } case 0x416: return t->page; case 0x417: { int o = t->line; t->line = b; return o; } case 0x418: return t->line; case 0x419: *(Rect *)b = slide_th(t); return 0; case 0x41a: *(Rect *)b = slide_ch(t); return 0; case 0x41b: return 0; case 0x41c: return 18; case 0x410: return t->freq ? (t->hi - t->lo) / t->freq + 1 : 2; case 0x420: { u32 o = t->bud[!a]; t->bud[!a] = b; return o; } case 0x421: return t->bud[!a];
    default: return DefWindowProcW(h, m, a, b);
  }
  t->pos = MAX(t->lo, MIN(t->hi, t->pos)); dirty(h); return 0;
}

// ---- 풍선 도움말 ----

typedef struct { u32 flags, h, id; Rect r; u32 inst; wch *s; u32 data; } Tool;
typedef struct { Base b; Tool *v; int n, cur, off, maxw, track, tx, ty, armed; wch *shown; Pt last; } Tip;
static u32 tip_make(Base *b) { return CreateWindowExW(0x88, L"tooltips_class32", NULL, 0x80000003, 0, 0, 0, 0, b->h, 0, self, NULL); }
static int tip_find(Tip *t, u32 h, u32 id) { for (int i = 0; i < t->n; i++) if (t->v[i].h == h && t->v[i].id == id) return i; return -1; }
static void tip_hide(Tip *t) { KillTimer(t->b.h, 1); KillTimer(t->b.h, 2); t->armed = -1; if (t->cur < 0) return; int c = t->cur; t->cur = -1; if (c < t->n) { Notify n = {t->b.h, t->v[c].id, -522}; SendMessageW(t->v[c].h, 0x4e, n.id, (u32)&n); } ShowWindow(t->b.h, 0); }
static void tip_show(Tip *t, int i, int x, int y) {
  Tool *q = &t->v[i]; wch buf[512]; const wch *s = q->s; wch *own = NULL;
  if (s == CALL) { u32 d[90] = {0}; Notify *n = (Notify *)d; n->from = t->b.h; n->id = q->id; int uni = SendMessageW(q->h, 0x55, t->b.h, 3) == 2; n->code = uni ? -530 : -520; d[3] = (u32)(d + 4); SendMessageW(q->h, 0x4e, q->id, (u32)d); u32 inst = d[4 + (uni ? 40 : 20)]; if (d[3] && IS_ID(d[3])) { LoadStringW(inst, d[3], buf, 512); s = buf; } else if (!d[3]) return; else if (uni) { put_text(buf, (wch *)d[3], 512); s = buf; } else s = own = wide((char *)d[3]); }
  else if (s && IS_ID(s)) { LoadStringW(q->inst, (u32)s, buf, 512); s = buf; }
  if (!s || !*s) { release(own); return; }
  release(t->shown); t->shown = copy_of(s); release(own);
  u32 dc = GetDC(0), o = SelectObject(dc, t->b.font); Rect r = {0, 0, t->maxw > 0 ? t->maxw : 600, 0}; DrawTextW(dc, t->shown, -1, &r, 0x400 | 0x840 | (t->maxw > 0 ? 0x10 : 0x20)); SelectObject(dc, o); ReleaseDC(0, dc);
  int w = r.r + 14, h = r.b + 9; x = MIN(x, 1024 - w); if (y + h > 768) y -= h + 24; t->cur = i;
  Notify n = {t->b.h, q->id, -521}; SetWindowPos(t->b.h, TOPMOST, x, y, w, h, 0x10); if (!SendMessageW(q->h, 0x4e, n.id, (u32)&n)) SetWindowPos(t->b.h, TOPMOST, x, y, w, h, 0x10); ShowWindow(t->b.h, 8); dirty(t->b.h); SetTimer(t->b.h, 2, 5000, NULL);
}
static void tip_feed(u32 tip, u32 h, u32 m, u32 a, u32 l) {
  Tip *t = me(tip); if (!t) return;
  if (m != 0x200) { tip_hide(t); return; }
  if (t->off) return;
  int hit = -1; for (int i = 0; i < t->n && hit < 0; i++) if (t->v[i].flags & 1 ? t->v[i].id == h : t->v[i].h == h && in_rect(&t->v[i].r, LO(l), HI(l))) hit = i;
  if (hit < 0) { // 도구 모음은 단추마다 따로 등록하지 않는다
    Bar *q = me(h); wch c[32] = {0}; GetClassNameW(h, c, 32); if (same(c, L"ToolbarWindow32") && q && q->tip == tip) { int k = bar_at(q, LO(l), HI(l)); if (k >= 0) { hit = tip_find(t, h, q->v[k].b.id); if (hit < 0) { t->v = resize(t->v, (t->n + 1) * sizeof(Tool)); t->v[t->n] = (Tool){0, h, q->v[k].b.id, {0}, 0, CALL, 0}; hit = t->n++; } } }
  }
  if (hit == t->cur && hit >= 0) return; if (hit == t->armed && hit >= 0) return; tip_hide(t); t->armed = hit; if (hit >= 0) SetTimer(tip, 1, 500, NULL);
}
static u32 STD tip_sub(u32 h, u32 m, u32 a, u32 b, u32 id, u32 tip) { if (IsWindow(tip) && (m >= 0x200 && m <= 0x209 || m == 0x2a3)) tip_feed(tip, h, m, a, b); if (m == 0x82) RemoveWindowSubclass(h, tip_sub, id); return DefSubclassProc(h, m, a, b); }
static u32 STD tip_proc(u32 h, u32 m, u32 a, u32 b) {
  Tip *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int i, uni = m >= 0x432; u32 *p = (u32 *)b; int r;
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); t->cur = t->armed = -1; return 0; case 2: release(t->v); release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 0x84: return -1; case 0x30: t->b.font = a ? a : face; return 0; case 0x31: return t->b.font;
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); pill(dc, B.r, 0xffffff, 0xc3c9d4, 0); Rect q = {7, 4, B.r.r - 5, B.r.b}; text(dc, t->b.font, 0x3f4654, t->shown ? t->shown : L"", q, 0x840 | (t->maxw > 0 ? 0x10 : 0x20)); buf_end(&B, h); return 0; }
    case 0x113: if (a == 1) { KillTimer(h, 1); i = t->armed; Pt c; GetCursorPos(&c); if (i >= 0 && i < t->n) tip_show(t, i, c.x, c.y + 20); } else { KillTimer(h, 2); if (!t->track) { int k = t->cur; tip_hide(t); t->armed = k; } } return 0;
    case 0x401: t->off = !a; if (!a) tip_hide(t); return 0; case 0x403: return 0; case 0x415: return a == 2 ? 5000 : 500;
    case 0x404: case 0x432: case 0x409: case 0x436: case 0x40c: case 0x439: {
      int add = m == 0x404 || m == 0x432; i = add ? -1 : tip_find(t, p[2], p[3]); if (add) { t->v = resize(t->v, (t->n + 1) * sizeof(Tool)); i = t->n++; memset(&t->v[i], 0, sizeof(Tool)); } if (i < 0) return 0; Tool *q = &t->v[i];
      if (m != 0x40c && m != 0x439) { q->flags = p[1]; q->h = p[2]; q->id = p[3]; memcpy(&q->r, p + 4, 16); if (p[0] >= 44) q->data = p[10]; } q->inst = p[8]; if (!IS_ID(q->s)) drop(q->s); q->s = (void *)p[9] == CALL ? CALL : IS_ID(p[9]) ? (wch *)p[9] : take_text((void *)p[9], uni);
      if (add && q->flags & 0x10) SetWindowSubclass(q->flags & 1 ? q->id : q->h, tip_sub, h, h); if (!add && t->cur == i) { Rect w; GetWindowRect(h, &w); tip_show(t, i, w.l, w.t); } return 1; }
    case 0x405: case 0x433: i = tip_find(t, p[2], p[3]); if (i < 0) return 0; if (t->cur == i) tip_hide(t); t->n--; memmove(t->v + i, t->v + i + 1, (t->n - i) * sizeof(Tool)); return 0;
    case 0x406: case 0x434: i = tip_find(t, p[2], p[3]); if (i >= 0) memcpy(&t->v[i].r, p + 4, 16); return 0;
    case 0x407: { Msg *q = (Msg *)b; tip_feed(h, q->h, q->m, q->w, q->l); return 0; }
    case 0x408: case 0x435: case 0x40f: case 0x43b: case 0x40e: case 0x43a: i = m == 0x408 || m == 0x435 ? tip_find(t, p[2], p[3]) : m == 0x40e || m == 0x43a ? (int)a : t->cur; if (i < 0 || i >= t->n) return 0; if (!p) return 1; p[1] = t->v[i].flags; p[2] = t->v[i].h; p[3] = t->v[i].id; memcpy(p + 4, &t->v[i].r, 16); p[8] = t->v[i].inst; if (p[9] && !IS_ID(p[9]) && (void *)p[9] != CALL && t->v[i].s != CALL && !IS_ID(t->v[i].s)) give_text((void *)p[9], t->v[i].s, 80, uni); return 1;
    case 0x40b: case 0x438: i = tip_find(t, p[2], p[3]); if (i >= 0 && t->v[i].s != CALL && !IS_ID(t->v[i].s)) give_text((void *)p[9], t->v[i].s, 80, uni); return 0; case 0x40d: return t->n; case 0x410: return WindowFromPoint(*(Pt *)b);
    case 0x411: t->track = a; if (a) { i = tip_find(t, p[2], p[3]); if (i >= 0) tip_show(t, i, t->tx, t->ty); KillTimer(h, 2); } else tip_hide(t); return 0; case 0x412: t->tx = LO(b); t->ty = HI(b); if (t->track && t->cur >= 0) SetWindowPos(h, 0, t->tx, t->ty, 0, 0, 0x15); return 0;
    case 0x418: r = t->maxw; t->maxw = b; return r; case 0x419: return t->maxw; case 0x41c: tip_hide(t); return 0; case 0x413: case 0x414: case 0x41a: case 0x41d: return 0; case 0x2005: r = t->b.uni; t->b.uni = a; return r;
  }
  return DefWindowProcW(h, m, a, b);
}

// ---- 묶음 막대: 도구 모음들을 줄 세워 담는다 ----

typedef struct { u32 mask, style; wch *s; int img, minw, minh, cx, ideal, headw, childh; u32 child, id, data; Rect r; } Band;
typedef struct { Base b; Band *v; int n, tall; u32 img; } Rebar;
static void rebar_layout(Rebar *t) {
  Rect r; GetClientRect(t->b.h, &r); int w = MAX(r.r, 10), y = 0, i = 0, o = t->tall;
  while (i < t->n) {
    int j = i, sum = 0, hh = 0, vis = 0; // 한 줄에 들어갈 만큼
    for (; j < t->n; j++) { Band *q = &t->v[j]; if (q->style & 8) continue; int need = MAX(q->cx, q->minw + q->headw); if (vis && (q->style & 1 || sum + MAX(q->minw + q->headw, 20) > w)) break; sum += need; vis++; hh = MAX(hh, MAX(q->minh, q->childh) + (style(t->b.h) & 0x400 ? 2 : 0)); }
    int x = 0, left = w - sum, k = 0;
    for (int e = i; e < j; e++) { Band *q = &t->v[e]; if (q->style & 8) { if (q->child) ShowWindow(q->child, 0); continue; } k++; int need = MAX(q->cx, q->minw + q->headw); if (left < 0) { int cut = MIN(-left, need - q->minw - q->headw); need -= cut; left += cut; } if (k == vis) need = w - x; q->r = (Rect){x, y, x + need, y + hh}; x += need; if (q->child) { int ch = q->minh ? MIN(MAX(q->minh, q->childh), hh) : hh; SetWindowPos(q->child, 0, q->r.l + q->headw, y + (hh - ch) / 2, q->r.r - q->r.l - q->headw - 2, ch, 0x14); } }
    y += hh + (j < t->n ? 1 : 0); i = MAX(j, i + 1);
  }
  t->tall = y; if (o != y) { if (!(style(t->b.h) & 0xc)) dock(t->b.h, y); else { Rect q; GetWindowRect(t->b.h, &q); SetWindowPos(t->b.h, 0, 0, 0, q.r - q.l, y, 0x16); } tell(t, -831, NULL); } dirty(t->b.h);
}
static void band_set(Rebar *t, Band *q, u32 *p, int uni) {
  u32 mk = p[1]; if (mk & 1) q->style = p[2]; if (mk & 4) { release(q->s); q->s = take_text((void *)p[5], uni); } if (mk & 8) q->img = p[7]; if (mk & 0x10) { q->child = p[8]; if (q->child) SetParent(q->child, t->b.h); if (q->child) ShowWindow(q->child, 8); } if (mk & 0x20) { q->minw = p[9]; q->minh = p[10]; if (p[0] >= 68) q->childh = q->style & 0x40 ? p[14] : 0; } if (mk & 0x40) q->cx = p[11]; if (mk & 0x100) q->id = p[13]; if (mk & 0x200 && p[0] > 68) q->ideal = p[17]; if (mk & 0x400 && p[0] > 72) q->data = p[18];
  q->headw = (q->style & 0x102 ? 2 : 9) + (q->s ? text_w(t->b.font, q->s) + 6 : 0); if (mk & 0x800 && p[0] > 76) q->headw = p[19];
}
static u32 STD rebar_proc(u32 h, u32 m, u32 a, u32 b) {
  Rebar *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int i = a; u32 *p = (u32 *)b;
  switch (m) {
    case 1: t = begin(h, b, sizeof *t); return 0; case 2: release(t->v); release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 0x30: t->b.font = a ? a : face; return 0;
    case 5: rebar_layout(t); return 0;
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); fill(dc, B.r, 0xf4f5f8); for (i = 0; i < t->n; i++) { Band *q = &t->v[i]; if (q->style & 8) continue; if (!(q->style & 0x102)) for (int y = q->r.t + 5; y < q->r.b - 4; y += 3) fill(dc, (Rect){q->r.l + 3, y, q->r.l + 5, y + 1}, 0xb3bac6); if (q->s) { Rect r = q->r; r.l += q->style & 0x102 ? 4 : 9; text(dc, t->b.font, C_INK, q->s, r, 0x24); } if (q->r.b < B.r.b) fill(dc, (Rect){0, q->r.b, B.r.r, q->r.b + 1}, 0xe1e4ea); } buf_end(&B, h); return 0; }
    case 0x401: case 0x40a: if (i < 0 || i > t->n) i = t->n; t->v = resize(t->v, (t->n + 1) * sizeof(Band)); memmove(t->v + i + 1, t->v + i, (t->n - i) * sizeof(Band)); t->n++; memset(&t->v[i], 0, sizeof(Band)); band_set(t, &t->v[i], p, m == 0x40a); rebar_layout(t); return 1;
    case 0x406: case 0x40b: if (i < 0 || i >= t->n) return 0; band_set(t, &t->v[i], p, m == 0x40b); rebar_layout(t); return 1;
    case 0x402: if (i < 0 || i >= t->n) return 0; if (t->v[i].child) ShowWindow(t->v[i].child, 0); t->n--; memmove(t->v + i, t->v + i + 1, (t->n - i) * sizeof(Band)); rebar_layout(t); return 1;
    case 0x403: if (p[1] & 1) p[2] = t->img; return 1; case 0x404: if (p[1] & 1) t->img = p[2]; return 1; case 0x40c: return t->n; case 0x40d: return 1; case 0x40e: return t->tall; case 0x41b: return t->tall; case 0x409: if (i < 0 || i >= t->n) return 0; *(Rect *)b = t->v[i].r; return 1; case 0x410: for (i = 0; i < t->n; i++) if (t->v[i].id == a) return i; return -1;
    case 0x405: case 0x41c: case 0x41d: { if (i < 0 || i >= t->n) return 0; Band *q = &t->v[i]; u32 mk = p[1]; if (mk & 1) p[2] = q->style; if (mk & 4) give_text((void *)p[5], q->s, p[6], m == 0x41c); if (mk & 8) p[7] = q->img; if (mk & 0x10) p[8] = q->child; if (mk & 0x20) { p[9] = q->minw; p[10] = q->minh; } if (mk & 0x40) p[11] = q->r.r - q->r.l; if (mk & 0x100) p[13] = q->id; if (mk & 0x200 && p[0] > 68) p[17] = q->ideal; if (mk & 0x400 && p[0] > 72) p[18] = q->data; if (mk & 0x800 && p[0] > 76) p[19] = q->headw; return 1; }
    case 0x423: if (i < 0 || i >= t->n) return 0; if (b) t->v[i].style &= ~8; else t->v[i].style |= 8; if (t->v[i].child) ShowWindow(t->v[i].child, b ? 8 : 0); rebar_layout(t); return 1; case 0x427: return 1; case 0x413: case 0x414: return 0; case 0x2005: { int o = t->b.uni; t->b.uni = a; return o; }
    case 0x111: case 0x4e: case 0x2b: case 0x2c: case 0x133: case 0x134: case 0x7b: return SendMessageW(t->b.parent, m, a, b);
  }
  return DefWindowProcW(h, m, a, b);
}
