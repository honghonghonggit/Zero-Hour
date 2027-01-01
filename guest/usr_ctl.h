// 단추, 글자판, 스크롤 막대

static u32 ctl_font(Wnd *w) { return w->font ? w->font : GetStockObject(17); }
static u32 ctl_brush(Wnd *w, u32 m, u32 dc) { u32 b = SendMessageW(w->parent->h, m, dc, w->h); return GetObjectType(b) == 2 ? b : def_proc(w, m, dc, w->h); }
static void command(Wnd *w, int code) { SendMessageW(w->parent->h, 0x111, PACK(w->id, code), w->h); }

// ---- 단추: extra 0 상태(1 켜짐, 2 가운데, 4 눌림, 8 초점, 0x10 커서 올라옴), 4 그림 ----

#define BS(w) DWL(w, 0)
static void draw_button(Wnd *w, u32 dc) {
  int t = w->style & 15, off = !!(w->style & S_OFF), st = BS(w); Rect r; GetClientRect(w->h, &r);
  u32 font = ctl_font(w), of = SelectObject(dc, font), ink = off ? 0xa3a9b4 : colors[18];
  int just = w->style & 0x300, vert = w->style & 0xc00;
  if (t == 11) { DrawItem d = {4, w->id, 0, 1 | 0, (off ? 4 : 0) | (st & 4 ? 1 : 0) | (st & 8 ? 0x10 : 0), w->h, dc, r, 0}; ctl_brush(w, 0x135, dc); int s = SaveDC(dc); SendMessageW(w->parent->h, 0x2b, w->id, (u32)&d); RestoreDC(dc, s); SelectObject(dc, of); return; }
  u32 image = DWL(w, 4);
  if (t < 2 || t == 14 || t == 15 || t == 8 || w->style & 0x1000 && t != 7) {
    u32 b = ctl_brush(w, 0x135, dc); FillRect(dc, &r, b);
    push_face(dc, r, st & 4 || (st & 3 && t > 1), off, t == 1, st & 0x10);
    Rect c = inset(r, 4);
    if (image && w->style & 0xc0) {
      int iw, ih; if (w->style & 0x40) { Icon *i = icon_of(image); iw = i ? i->w : 0; ih = i ? i->h : 0; } else bmp_size(image, &iw, &ih);
      int x = (r.l + r.r - iw) / 2, y = (r.t + r.b - ih) / 2;
      if (w->style & 0x40) DrawIconEx(dc, x, y, image, iw, ih, 0, 0, 3); else draw_bmp(dc, image, x, y, off);
    } else { u32 f = just == 0x100 ? 0 : just == 0x200 ? 2 : 1; if (w->style & 0x2000) f |= 0x10; else f |= 0x24; Rect z = c; if (w->style & 0x2000) { int hh = DrawTextW(dc, w->text, -1, &z, f | 0x400); z = c; z.t = MAX(c.t, (c.t + c.b - hh) / 2); } else if (vert == 0x400) f &= ~4; else if (vert == 0x800) f = f & ~4 | 8; text(dc, font, ink, w->text, z, f); }
    if (st & 8 && !off) { Rect f = inset(r, 3); DrawFocusRect(dc, &f); }
  } else if (t == 7) {
    int tm[15]; GetTextMetricsW(dc, tm); Rect f = {r.l, r.t + tm[0] / 2, r.r, r.b};
    u32 b = ctl_brush(w, 0x138, dc);
    pill(dc, f, colors[15], 0xd0d5de, 6);
    { Rect in = inset(f, 1); FillRect(dc, &in, b); }
    if (*w->text) { Rect z = {0, 0, 2000, 50}; DrawTextW(dc, w->text, -1, &z, 0x420); int x = just == 0x300 ? (r.r - z.r) / 2 : just == 0x200 ? r.r - z.r - 9 : r.l + 9; Rect q = {x - 2, r.t, x + z.r + 2, r.t + tm[0]}; FillRect(dc, &q, b); q.l += 2; text(dc, font, ink, w->text, q, 0x20); }
  } else {
    u32 b = ctl_brush(w, 0x138, dc); FillRect(dc, &r, b); u32 c = GetTextColor(dc);
    int radio = t == 4 || t == 9, left = w->style & 0x20, y = vert == 0x400 ? r.t : vert == 0x800 ? r.b - 13 : (r.t + r.b - 13) / 2;
    if (w->style & 0x2000 && !vert) y = (r.t + r.b - 13) / 2;
    Rect k = left ? (Rect){r.r - 13, y, r.r, y + 13} : (Rect){r.l, y, r.l + 13, y + 13};
    DrawFrameControl(dc, &k, 4, (radio ? 4 : 0) | (st & 3 ? 0x400 : 0) | (st & 4 ? 0x200 : 0) | (off ? 0x100 : 0));
    Rect z = left ? (Rect){r.l, r.t, r.r - 17, r.b} : (Rect){r.l + 17, r.t, r.r, r.b};
    if (image && w->style & 0xc0) { if (w->style & 0x40) DrawIconEx(dc, z.l, z.t, image, 0, 0, 0, 0, 3); else draw_bmp(dc, image, z.l, z.t, off); }
    else {
      u32 f = w->style & 0x2000 ? 0x10 : 0x20; Rect m = z; int hh = DrawTextW(dc, w->text, -1, &m, f | 0x400); m.t = vert == 0x400 ? r.t : vert == 0x800 ? r.b - hh : (r.t + r.b - hh) / 2; m.b = m.t + hh; if (just == 0x200) shift(&m, z.r - m.r, 0);
      SetBkMode(dc, 1); SetTextColor(dc, off ? rgb(0xa3a9b4) : c); DrawTextW(dc, w->text, -1, &m, f);
      if (st & 8 && *w->text) { m.l -= 1; m.r += 2; m.r = MIN(m.r, r.r); DrawFocusRect(dc, &m); }
    }
  }
  SelectObject(dc, of);
}
static void set_check(Wnd *w, int v) { int t = w->style & 15; if ((BS(w) & 3) == (u32)v) return; BS(w) = BS(w) & ~3 | v; if (t == 4 || t == 9) { if (v) w->style |= S_TAB; else w->style &= ~S_TAB; } InvalidateRect(w->h, NULL, 0); }
static void click(Wnd *w) {
  int t = w->style & 15, c = BS(w) & 3; u32 h = w->h;
  if (t == 3) set_check(w, !c); else if (t == 6) set_check(w, (c + 1) % 3);
  else if (t == 9) { // 같은 묶음에서 하나만 켠다
    Wnd *a = w, *p = w->parent->child;
    for (Wnd *q = p; q; q = q->next) { if (q->style & S_GROUP) a = q; if (q == w) break; }
    if (!(a->style & S_GROUP)) a = p;
    for (Wnd *q = a; q; q = q->next) { if (q != a && q->style & S_GROUP) break; if (q != w && q->cls == w->cls && (q->style & 15) == 9) set_check(q, 0); }
    set_check(w, 1);
  }
  if (W(h) == w) command(w, 0);
}
static u32 STD button_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0;
  int t = w->style & 15;
  switch (m) {
    case 0x87: return 0x2000 | (t == 1 ? 0x10 : t == 0 ? 0x20 : t == 4 || t == 9 ? 0x40 : t == 7 ? 0x100 : 0);
    case 1: if (t == 1) ; return 0;
    case 0xf: case 0x318: { Paint p; if (m == 0xf) BeginPaint(h, &p); else p.hdc = a; draw_button(w, p.hdc); if (m == 0xf) EndPaint(h, &p); return 0; }
    case 0x14: return 1;
    case 0x84: if (t == 7) return -1; break;
    case 0x201: case 0x203: if (t == 7) return 0; SetFocus(h); if (W(h) != w) return 0; SetCapture(h); BS(w) |= 4 | 0x20; InvalidateRect(h, NULL, 0); if (m == 0x203 && (t == 11 || t == 8 || t == 4 || w->style & 0x4000)) command(w, 5); return 0;
    case 0x200: if (!(BS(w) & 0x10) && t != 7) { BS(w) |= 0x10; Track e = {sizeof e, 2, h}; TrackMouseEvent(&e); InvalidateRect(h, NULL, 0); } if (GetCapture() == h && BS(w) & 0x20) { Rect r; GetClientRect(h, &r); int in = in_rect(&r, LO(b), HI(b)); if (in != !!(BS(w) & 4)) { BS(w) ^= 4; InvalidateRect(h, NULL, 0); } } return 0;
    case 0x2a3: BS(w) &= ~0x10; InvalidateRect(h, NULL, 0); return 0;
    case 0x202: if (BS(w) & 0x20) { int in = BS(w) & 4; BS(w) &= ~0x24; ReleaseCapture(); InvalidateRect(h, NULL, 0); if (in && W(h) == w) click(w); } return 0;
    case 0x100: if (a == 32 && !(BS(w) & 4)) { BS(w) |= 4; InvalidateRect(h, NULL, 0); } return 0;
    case 0x101: if (a == 32 && BS(w) & 4) { BS(w) &= ~4; InvalidateRect(h, NULL, 0); click(w); } return 0;
    case 0x215: if (BS(w) & 4) { BS(w) &= ~0x24; InvalidateRect(h, NULL, 0); } return 0;
    case 7: BS(w) |= 8; InvalidateRect(h, NULL, 0); if ((t == 9) && !(BS(w) & 3) && !(keys[1] & 0x80) && keys[9] & 0x80 && 0) click(w); if (w->style & 0x4000) command(w, 6); return 0;
    case 8: BS(w) &= ~0xc; InvalidateRect(h, NULL, 0); if (w->style & 0x4000) command(w, 7); return 0;
    case 0xa: InvalidateRect(h, NULL, 0); return 0;
    case 0xc: def_proc(w, m, a, b); InvalidateRect(h, NULL, 1); return 1;
    case 0x30: w->font = a; if (b) InvalidateRect(h, NULL, 1); return 0;
    case 0xf0: return BS(w) & 3;
    case 0xf1: set_check(w, a > 2 ? 1 : a); return 0;
    case 0xf2: return BS(w) & 0xf;
    case 0xf3: { int o = BS(w) & 4; BS(w) = BS(w) & ~4 | (a ? 4 : 0); if (o != (int)(BS(w) & 4)) InvalidateRect(h, NULL, 0); return 0; }
    case 0xf4: w->style = w->style & ~0xffff & ~0 | a & 0xffff | w->style & 0xffff0000; if (b) InvalidateRect(h, NULL, 0); return 0;
    case 0xf5: SetFocus(h); if (W(h) != w) return 0; BS(w) |= 4; UpdateWindow(h); BS(w) &= ~4; InvalidateRect(h, NULL, 0); click(w); return 0;
    case 0xf6: return DWL(w, 4);
    case 0xf7: { u32 o = DWL(w, 4); DWL(w, 4) = b; InvalidateRect(h, NULL, 0); return o; }
    case 0x1601: { Pt *s = (Pt *)b; u32 dc = GetDC(h), o = SelectObject(dc, ctl_font(w)); Rect r = {0, 0, 2000, 50}; DrawTextW(dc, w->text, -1, &r, 0x420); SelectObject(dc, o); ReleaseDC(h, dc); *s = (Pt){r.r + 16, r.b + 10}; return 1; }
  }
  return DefWindowProcW(h, m, a, b);
}

// ---- 글자판(Static): extra 0 그림 ----

static u32 STD static_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0;
  int t = w->style & 31;
  switch (m) {
    case 0x87: return 0x100;
    case 0x84: return w->style & 0x100 ? 1 : (u32)-1;
    case 0x81: { Create *c = (Create *)b; const wch *n = c->name; if (t == 3 || t == 14) { wch id = 0; if (n && *n == 0xffff) id = n[1]; if (n && (*n || id)) { const wch *res = id ? (wch *)(u32)id : n; u32 g = t == 3 ? LoadIconW(c->inst, res) : LoadBitmapW(c->inst, res); if (!g && t == 3) g = LoadCursorW(c->inst, res); SendMessageW(h, 0x172, t == 3 ? 1 : 0, g); } return 1; } return DefWindowProcW(h, m, a, b); }
    case 0x172: case 0x170: { if (m == 0x170) b = a; u32 o = DWL(w, 0); DWL(w, 0) = b; int iw = 0, ih = 0; if (t == 3) { Icon *i = icon_of(b); if (i) iw = i->w, ih = i->h; } else if (t == 14) bmp_size(b, &iw, &ih); if (iw && !(w->style & 0xa00)) SetWindowPos(h, 0, 0, 0, iw, ih, 0x16); InvalidateRect(h, NULL, 1); return o; }
    case 0x173: case 0x171: return DWL(w, 0);
    case 0x14: return 1;
    case 0xc: def_proc(w, m, a, b); InvalidateRect(h, NULL, 1); return 1;
    case 0x30: w->font = a; if (b) InvalidateRect(h, NULL, 1); return 0;
    case 0xa: InvalidateRect(h, NULL, 1); return 0;
    case 5: InvalidateRect(h, NULL, 1); return 0;
    case 0x201: case 0x203: if (w->style & 0x100) command(w, m == 0x201 ? 0 : 1); return 0;
    case 0xf: case 0x318: {
      Paint p; if (m == 0xf) BeginPaint(h, &p); else p.hdc = a;
      u32 dc = p.hdc, o = SelectObject(dc, ctl_font(w)); Rect r; GetClientRect(h, &r);
      u32 br = ctl_brush(w, 0x138, dc), ink = w->style & S_OFF ? rgb(0xa3a9b4) : GetTextColor(dc);
      if (w->style & 0x1000) { box(dc, r, 0xc3c9d4); r = inset(r, 1); }
      if (t == 13) { DrawItem d = {5, w->id, 0, 1, w->style & S_OFF ? 4 : 0, h, dc, r, 0}; SendMessageW(w->parent->h, 0x2b, w->id, (u32)&d); }
      else if (t >= 4 && t <= 6) fill(dc, r, t == 4 ? colors[16] : t == 5 ? colors[1] : colors[5]);
      else if (t >= 7 && t <= 9) { FillRect(dc, &r, br); box(dc, r, t == 7 ? 0x8b93a1 : t == 8 ? 0xaab1be : 0xffffff); }
      else if (t == 16) { FillRect(dc, &r, br); fill(dc, (Rect){r.l, r.t, r.r, r.t + 1}, 0xd0d5de); } else if (t == 17) { FillRect(dc, &r, br); fill(dc, (Rect){r.l, r.t, r.l + 1, r.b}, 0xd0d5de); } else if (t == 18) { FillRect(dc, &r, br); box(dc, r, 0xd0d5de); }
      else if (t == 3) { FillRect(dc, &r, br); Icon *i = icon_of(DWL(w, 0)); if (i) DrawIconEx(dc, w->style & 0x200 ? (r.r - i->w) / 2 : 0, w->style & 0x200 ? (r.b - i->h) / 2 : 0, DWL(w, 0), i->w, i->h, 0, 0, 3); }
      else if (t == 14) { FillRect(dc, &r, br); int iw, ih; bmp_size(DWL(w, 0), &iw, &ih); if (iw) draw_bmp(dc, DWL(w, 0), w->style & 0x200 ? (r.r - iw) / 2 : 0, w->style & 0x200 ? (r.b - ih) / 2 : 0, 0); }
      else {
        FillRect(dc, &r, br);
        u32 f = t == 1 ? 0x10 : t == 2 ? 0x12 : t == 11 ? 0x20 : t == 12 ? 0 : 0x10; if (t == 1) f |= 1; f |= 0x40; if (w->style & 0x80) f |= 0x800;
        if (w->style & 0x200) f = f & ~0x10 | 0x24; u32 el = w->style >> 14 & 3; if (el) f = f & ~0x10 | 0x20 | (el == 1 ? 0x8000 : el == 2 ? 0x4000 : 0x40000);
        SetTextColor(dc, ink); SetBkMode(dc, 1); DrawTextW(dc, w->text, -1, &r, f | 0x100);
      }
      SelectObject(dc, o); if (m == 0xf) EndPaint(h, &p); return 0; }
  }
  return DefWindowProcW(h, m, a, b);
}

// ---- 스크롤 막대: extra 0 Scroll ----

static u32 STD scroll_proc(u32 h, u32 m, u32 a, u32 b);
// 스크롤 막대를 본떠 제 이름과 제 창 함수로 등록한 것(.NET의 WindowsForms10.SCROLLBAR…)은 이름으로는 모른다. 우리 창 함수까지 온 적이 있는 분류를 기억한다
static void *sb_kin[32]; static int sb_nkin;
static int sb_like(Wnd *w) { for (int i = 0; i < sb_nkin; i++) if (sb_kin[i] == (void *)w->cls) return 1; return 0; }
Scroll *ctl_scroll(Wnd *w) { if (w->cls->proc != (u32)scroll_proc && !same(w->cls->name, L"ScrollBar") && !sb_like(w)) return NULL; if (!DWL(w, 0)) { Scroll *s = alloc(sizeof *s); s->max = 100; DWL(w, 0) = (u32)s; } return (Scroll *)DWL(w, 0); }
static u32 STD scroll_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0;
  if (!ctl_scroll(w) && sb_nkin < 32) sb_kin[sb_nkin++] = (void *)w->cls;
  Scroll *s = ctl_scroll(w); if (!s) return DefWindowProcW(h, m, a, b); int vert = w->style & 1;
  switch (m) {
    case 0x82: release(s); DWL(w, 0) = 0; break;
    case 0x87: return 1;
    case 1: if (w->style & 6 && !(w->style & 8)) { Create *c = (Create *)b; if (vert) { int x = w->style & 4 ? c->x + c->cx - BAR : c->x; SetWindowPos(h, 0, x, c->y, BAR, c->cy, 0x14); } else { int y = w->style & 4 ? c->y + c->cy - BAR : c->y; SetWindowPos(h, 0, c->x, y, c->cx, BAR, 0x14); } } return 0;
    case 0x14: return 1;
    case 0xf: { Paint p; BeginPaint(h, &p); Rect r; GetClientRect(h, &r); if (w->style & 0x18) fill(p.hdc, r, 0xf4f5f8); else draw_bar(p.hdc, r, vert, s->min, s->max, s->page, s->pos, !!(w->style & S_OFF), 0); EndPaint(h, &p); return 0; }
    case 0x201: case 0x203: if (w->style & S_TAB) SetFocus(h); if (!(w->style & 0x18)) { Pt p = {LO(b) + w->cli.l, HI(b) + w->cli.t}; track_bar(w, vert, p, 1); } return 0;
    case 0x100: { int c = -1; switch (a) { case 0x21: c = 2; break; case 0x22: c = 3; break; case 0x24: c = 6; break; case 0x23: c = 7; break; case 0x25: case 0x26: c = 0; break; case 0x27: case 0x28: c = 1; } if (c >= 0) { SendMessageW(w->parent->h, vert ? 0x115 : 0x114, c, h); SendMessageW(w->parent->h, vert ? 0x115 : 0x114, 8, h); } return 0; }
    case 0xa: InvalidateRect(h, NULL, 0); return 0;
    case 0xe0: { int o = s->pos; Scroll t = {sizeof t, 4, 0, 0, 0, a}; set_scroll(h, 2, &t, b); return o; }
    case 0xe1: return s->pos;
    case 0xe2: case 0xe6: { Scroll t = {sizeof t, 1, a, b}; set_scroll(h, 2, &t, m == 0xe6); return s->pos; }
    case 0xe3: if (a) *(int *)a = s->min; if (b) *(int *)b = s->max; return 0;
    case 0xe4: return EnableWindow(h, a != 3), 1;
    case 0xe9: return set_scroll(h, 2, (Scroll *)b, a);
    case 0xea: return GetScrollInfo(h, 2, (Scroll *)b);
  }
  return DefWindowProcW(h, m, a, b);
}
