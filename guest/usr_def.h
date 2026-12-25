// 따로 처리하지 않은 메시지의 기본 동작: 창 테두리, 제목줄, 옮기기와 크기 바꾸기, 스크롤 막대

static u32 colors[31] = { // 0xRRGGBB, COLOR_ 번호 순서
  0xe6e8ec, 0x3a6ea5, 0xf0f2f6, 0xf0f2f6, 0xf7f8fa, 0xffffff, 0x8b93a1, 0x1b1e25, 0x1b1e25, 0x23272f, 0xe6e9ef, 0xe6e9ef, 0xabb1bd, 0x2f6fed, 0xffffff, 0xf0f0f0,
  0xa3a9b4, 0x9097a3, 0x1b1e25, 0x8b93a1, 0xffffff, 0x6b7280, 0xe3e5ea, 0x1b1e25, 0xfffff0, 0, 0x1a56c4, 0xf0f2f6, 0xf0f2f6, 0x2f6fed, 0xf0f2f6};
static u32 brushes[31];
u32 API GetSysColor(int i) { return (u32)i < 31 ? rgb(colors[i]) : 0; }
u32 API GetSysColorBrush(int i) { if ((u32)i >= 31) return 0; if (!brushes[i]) { brushes[i] = CreateSolidBrush(rgb(colors[i])); } return brushes[i]; }
int API SetSysColors(int n, const int *i, const u32 *c) { while (n--) { colors[i[n]] = rgb(c[n]); brushes[i[n]] = 0; } return 1; }
static u32 brush_of(u32 b) { return b && b <= 31 ? GetSysColorBrush(b - 1) : b; }

// ---- 스크롤 막대 ----

/** 막대 길이 len에서 손잡이의 시작과 끝(화살표 칸 포함한 좌표). 다 보이면 0 */
static int thumb(int len, int min, int max, u32 page, int pos, int *a, int *b) {
  int room = len - 2 * BAR, range = max - min + 1, size;
  if (room < 8 || range <= 0 || (int)page >= range) return 0;
  size = page ? MAX(14, MulDiv(room, page, range)) : BAR;
  if (size > room) return 0;
  int top = max - MAX(0, (int)page - 1) - min;
  *a = BAR + (top > 0 ? MulDiv(room - size, MIN(MAX(pos - min, 0), top), top) : 0);
  *b = *a + size;
  return 1;
}
static void draw_bar(u32 dc, Rect r, int vert, int min, int max, u32 page, int pos, int off, int hot) {
  int len = vert ? r.b - r.t : r.r - r.l, a, b;
  fill(dc, r, 0xf4f5f8);
  Rect u = vert ? (Rect){r.l, r.t, r.r, r.t + BAR} : (Rect){r.l, r.t, r.l + BAR, r.b}, d = vert ? (Rect){r.l, r.b - BAR, r.r, r.b} : (Rect){r.r - BAR, r.t, r.r, r.b};
  int live = thumb(len, min, max, page, pos, &a, &b) && !off;
  if (len >= 2 * BAR) { arrow(dc, u, vert ? 0 : 2, live ? 0x6b7280 : 0xc3c9d4, 4); arrow(dc, d, vert ? 1 : 3, live ? 0x6b7280 : 0xc3c9d4, 4); }
  if (live) { Rect t = vert ? (Rect){r.l + 4, r.t + a, r.r - 4, r.t + b} : (Rect){r.l + a, r.t + 4, r.l + b, r.b - 4}; pill(dc, t, hot ? 0x8b93a1 : 0xb9c0cc, hot ? 0x8b93a1 : 0xb9c0cc, 8); }
}
static Rect bar_rect(Wnd *w, int bar) { return bar ? (Rect){w->ex & 0x4000 ? w->cli.l - BAR : w->cli.r, w->cli.t, (w->ex & 0x4000 ? w->cli.l : w->cli.r + BAR), w->cli.b} : (Rect){w->cli.l, w->cli.b, w->cli.r, w->cli.b + BAR}; }
static void paint_bar(Wnd *w, int bar) {
  if (!(w->style & (bar ? S_V : S_H)) || !seen(w)) return;
  u32 dc = GetWindowDC(w->h);
  Rect r = bar_rect(w, bar); shift(&r, -w->win.l, -w->win.t);
  Scroll *s = &w->bar[bar];
  draw_bar(dc, r, bar, s->min, s->max, s->page, s->pos, w->baroff[bar], 0);
  ReleaseDC(w->h, dc);
}
extern Scroll *ctl_scroll(Wnd *w);
static int set_scroll(u32 h, int bar, const Scroll *s, int re) {
  WND(w, h, 0);
  Scroll *d = bar == 2 ? ctl_scroll(w) : &w->bar[bar & 1];
  if (!d) return 0;
  Scroll old = *d;
  if (s->mask & 1) { d->min = s->min; d->max = s->max; if (d->max < d->min) d->max = d->min; }
  if (s->mask & 2) d->page = s->page;
  if (s->mask & 4) d->pos = s->pos;
  int range = d->max - d->min + 1; if ((int)d->page > range) d->page = MAX(range, 0);
  int top = d->max - MAX(0, (int)d->page - 1);
  if (d->pos > top) d->pos = top;
  if (d->pos < d->min) d->pos = d->min;
  d->track = d->pos;
  if (s->mask & 3 && bar != 2) { int need = d->max - d->min >= (int)MAX(d->page, 1); if (s->mask & 8) { w->baroff[bar] = !need; if (!(w->style & (bar ? S_V : S_H))) ShowScrollBar(h, bar, 1); } else ShowScrollBar(h, bar, need); }
  if (re && memcmp(&old, d, sizeof old)) { if (bar == 2) InvalidateRect(h, NULL, 0); else paint_bar(w, bar); }
  return d->pos;
}
int API SetScrollInfo(u32 h, int bar, const Scroll *s, int re) { return set_scroll(h, bar, s, re); }
int API GetScrollInfo(u32 h, int bar, Scroll *s) {
  WND(w, h, 0);
  Scroll *d = bar == 2 ? ctl_scroll(w) : &w->bar[bar & 1];
  if (!d) return 0;
  if (s->mask & 1) { s->min = d->min; s->max = d->max; } if (s->mask & 2) s->page = d->page; if (s->mask & 4) s->pos = d->pos; if (s->mask & 16) s->track = d->track;
  return 1;
}
int API SetScrollPos(u32 h, int bar, int pos, int re) { Scroll g = {sizeof g, 4}; if (!GetScrollInfo(h, bar, &g)) return 0; int o = g.pos; g.pos = pos; set_scroll(h, bar, &g, re); return o; }
int API GetScrollPos(u32 h, int bar) { Scroll g = {sizeof g, 4}; return GetScrollInfo(h, bar, &g) ? g.pos : 0; }
int API SetScrollRange(u32 h, int bar, int a, int b, int re) { Scroll g = {sizeof g, 1, a, b}; set_scroll(h, bar, &g, re); return 1; }
int API GetScrollRange(u32 h, int bar, int *a, int *b) { Scroll g = {sizeof g, 1}; if (!GetScrollInfo(h, bar, &g)) return 0; *a = g.min; *b = g.max; return 1; }
int API ShowScrollBar(u32 h, int bar, int on) {
  WND(w, h, 0);
  if (bar == 2) return ShowWindow(h, on ? 8 : 0), 1;
  u32 f = bar == 3 ? S_V | S_H : bar ? S_V : S_H, n = on ? w->style | f : w->style & ~f;
  if (n != w->style) { w->style = n; SetWindowPos(h, 0, 0, 0, 0, 0, 0x37); }
  return 1;
}
int API EnableScrollBar(u32 h, u32 bar, u32 f) { WND(w, h, 0); if (bar == 0 || bar == 3) w->baroff[0] = f == 3; if (bar == 1 || bar == 3) w->baroff[1] = f == 3; if (bar < 2) paint_bar(w, bar); return 1; }
int API GetScrollBarInfo(u32 h, int id, int *p) { WND(w, h, 0); int bar = id == -5; Rect r = bar_rect(w, bar); memcpy(p + 1, &r, 16); p[5] = BAR; thumb(bar ? r.b - r.t : r.r - r.l, w->bar[bar].min, w->bar[bar].max, w->bar[bar].page, w->bar[bar].pos, p + 6, p + 7); memset(p + 8, 0, 28); if (!(w->style & (bar ? S_V : S_H))) p[9] = 0x8000; return 1; }
/** 막대를 누르고 있는 동안. ctl이면 스크롤 막대 부품(bar는 세로인가) */
static u32 track_bar(Wnd *w, int bar, Pt p, int ctl) {
  u32 h = w->h, to = ctl ? HW(w->parent) : h, src = ctl ? h : 0, m = bar ? 0x115 : 0x114;
  Scroll *s = ctl ? ctl_scroll(w) : &w->bar[bar];
  Rect r = ctl ? w->cli : bar_rect(w, bar);
  int len = bar ? r.b - r.t : r.r - r.l, a = 0, b = 0, at = bar ? p.y - r.t : p.x - r.l;
  int has = thumb(len, s->min, s->max, s->page, s->pos, &a, &b);
  if (!has) return 0;
  int code = at < BAR ? 0 : at >= len - BAR ? 1 : at < a ? 2 : at >= b ? 3 : 5, grab = at - a, last = s->pos, first = s->pos;
  SetCapture(h);
  if (code != 5) { SendMessageW(to, m, code, src); add_timer(h, 0xfffe, 400, 0, 1); }
  Msg q;
  while (W(h) == w && GetCapture() == h && GetMessageW(&q, 0, 0, 0)) {
    if (q.m == 0x202) break;
    if (q.m == 0x200) {
      p = q.pt;
      if (code == 5) {
        int now = bar ? p.y - r.t : p.x - r.l, off = bar ? p.x < r.l - 120 || p.x > r.r + 120 : p.y < r.t - 120 || p.y > r.b + 120;
        int room = len - 2 * BAR - (b - a), top = s->max - MAX(0, (int)s->page - 1) - s->min;
        int v = off ? first : s->min + (room > 0 ? MulDiv(MIN(MAX(now - grab - BAR, 0), room), top, room) : 0);
        if (v != last) {
          last = s->track = v;
          int keep = s->pos; s->pos = v;
          if (!ctl) paint_bar(w, bar); else { InvalidateRect(h, NULL, 0); UpdateWindow(h); }
          s->pos = keep;
          SendMessageW(to, m, PACK(5, v), src);
        }
      }
    } else if (q.m == 0x118 && q.w == 0xfffe) {
      add_timer(h, 0xfffe, 60, 0, 1);
      thumb(len, s->min, s->max, s->page, s->pos, &a, &b);
      at = bar ? p.y - r.t : p.x - r.l;
      if (code == 2 && at >= a || code == 3 && at < b) continue;
      SendMessageW(to, m, code, src);
    } else { TranslateMessage(&q); DispatchMessageW(&q); }
  }
  if (W(h) != w) return 0;
  kill(h, 0xfffe, 1);
  if (GetCapture() == h) ReleaseCapture();
  if (code == 5) SendMessageW(to, m, PACK(4, last), src);
  SendMessageW(to, m, 8, src);
  if (W(h) == w) { s->track = s->pos; if (!ctl) paint_bar(w, bar); else InvalidateRect(h, NULL, 0); }
  return 0;
}
static u32 track_scroll(Wnd *w, int bar, Pt p) { return track_bar(w, bar, p, 0); }

// ---- 제목줄 단추: 0 닫기, 1 최대, 2 최소, 3 도움말 ----

static int has_btn(Wnd *w, int i) { return w->style & S_SYS && (i == 0 || (i == 3 ? w->ex & E_HELP && !(w->style & (S_MINBOX | S_MAXBOX)) : !(w->ex & E_TOOL) && w->style & (S_MINBOX | S_MAXBOX) && (i == 1 ? w->style & S_MAXBOX : w->style & S_MINBOX))); }
static Rect btn_rect(Wnd *w, int i) { // 창 기준
  int b = frame(w->style, w->ex), cap = caption(w->style, w->ex), bw = w->ex & E_TOOL ? 22 : 34, x = w->win.r - w->win.l - b;
  for (int k = 0; k < i; k++) if (has_btn(w, k)) x -= bw;
  return (Rect){x - bw, b, x, b + cap};
}
static u32 hit_test(Wnd *w, int x, int y) {
  if (in_rect(&w->cli, x, y)) return 1;
  if (!in_rect(&w->win, x, y)) return 0;
  int b = frame(w->style, w->ex), cap = caption(w->style, w->ex), px = x - w->win.l, py = y - w->win.t, ww = w->win.r - w->win.l, hh = w->win.b - w->win.t;
  if (w->style & S_THICK && !(w->style & (S_MAX | S_MIN)) && !(is_child(w) && 0)) {
    int l = px < b + 1, r = px >= ww - b - 1, t = py < b, o = py >= hh - b - 1, e = 16;
    if (l || r || t || o) { if (px < e) l |= t | o; if (px >= ww - e) r |= t | o; if (py < e) t |= l | r; if (py >= hh - e) o |= l | r; return t ? l ? 13 : r ? 14 : 12 : o ? l ? 16 : r ? 17 : 15 : l ? 10 : 11; }
  } else if (px < b || py < b || px >= ww - b || py >= hh - b) return 18;
  if (cap && py < b + cap) {
    static const u8 code[] = {20, 9, 8, 21};
    for (int i = 0; i < 4; i++) if (has_btn(w, i)) { Rect r = btn_rect(w, i); if (in_rect(&r, px, py)) return code[i]; }
    if (w->style & S_SYS && !(w->ex & (E_TOOL | E_DLG)) && px < b + 26) return 3;
    return 2;
  }
  if (w->style & S_V) { Rect r = bar_rect(w, 1); if (in_rect(&r, x, y)) return 7; }
  if (w->style & S_H) { Rect r = bar_rect(w, 0); if (in_rect(&r, x, y)) return 6; }
  if (!is_child(w) && w->menu && y < w->cli.t && y >= w->win.t + b + cap) return 5;
  if (w->style & S_H && w->style & S_V && x >= w->cli.r && y >= w->cli.b) return 4;
  return 18;
}
static u32 small_icon(Wnd *w) { return w->small ? w->small : w->icon ? w->icon : w->cls->small ? w->cls->small : w->cls->icon; }
static u32 ncpaint(Wnd *w) {
  if (!seen(w)) return 0;
  u32 dc = GetWindowDC(w->h);
  int b = frame(w->style, w->ex), cap = caption(w->style, w->ex), ww = w->win.r - w->win.l, hh = w->win.b - w->win.t;
  Rect all = {0, 0, ww, hh}, c = w->cli; shift(&c, -w->win.l, -w->win.t);
  int active = w->ncactive || (is_child(w) && !(w->ex & E_MDI));
  if (b) {
    if (b == 1 && !cap) box(dc, all, w->style & S_BORDER ? 0xaab1be : C_LINE);
    else { fill(dc, (Rect){0, 0, ww, b}, C_FRAME); fill(dc, (Rect){0, hh - b, ww, hh}, C_FRAME); fill(dc, (Rect){0, b, b, hh - b}, C_FRAME); fill(dc, (Rect){ww - b, b, ww, hh - b}, C_FRAME); if (!is_child(w) || cap) box(dc, all, active && cap ? 0x9aa6bd : C_LINE); else if (w->style & S_DLG) box(dc, all, C_LINE); }
  }
  if (cap) {
    Rect r = {b, b, ww - b, b + cap};
    fill(dc, r, active ? 0xe3eaf8 : C_FRAME);
    int x = r.l + 8;
    if (w->style & S_SYS && !(w->ex & (E_TOOL | E_DLG)) && small_icon(w)) { DrawIconEx(dc, r.l + 6, r.t + (cap - 16) / 2, small_icon(w), 16, 16, 0, 0, 3); x += 20; }
    int right = r.r - 4;
    static const wch dummy;
    for (int i = 3; i >= 0; i--) if (has_btn(w, i)) {
      Rect q = btn_rect(w, i); right = MIN(right, q.l - 4);
      int on = w->hot == i + 1, cx = (q.l + q.r) / 2, cy = (q.t + q.b) / 2; u32 ink = active ? C_INK : C_DIM;
      if (on) { fill(dc, q, i == 0 ? 0xe5484d : 0xcfd8ea); if (!i) ink = 0xffffff; }
      if (i == 0) { Pt u[] = {{cx - 4, cy - 4}, {cx + 5, cy + 5}}, v[] = {{cx + 4, cy - 4}, {cx - 5, cy + 5}}; lines(dc, ink, 1, u, 2); lines(dc, ink, 1, v, 2); }
      else if (i == 1) { if (w->style & S_MAX) { box(dc, (Rect){cx - 4, cy - 2, cx + 3, cy + 5}, ink); Pt v[] = {{cx - 2, cy - 2}, {cx - 2, cy - 4}, {cx + 4, cy - 4}, {cx + 4, cy + 2}, {cx + 2, cy + 2}}; lines(dc, ink, 1, v, 5); } else box(dc, (Rect){cx - 4, cy - 4, cx + 5, cy + 5}, ink); }
      else if (i == 2) fill(dc, (Rect){cx - 4, cy, cx + 5, cy + 1}, ink);
      else text(dc, ui_bold, ink, L"?", q, 0x25);
    }
    text(dc, ui_font, active ? C_INK : C_DIM, w->text, (Rect){x, r.t, right, r.b}, 0x8824);
  }
  if (!is_child(w) && w->menu) { Rect r = {b, b + cap, ww - b, 0}; r.b = r.t + menu_layout(w, ww - 2 * b, &r); menu_draw_bar(w, dc, r); }
  if (w->ex & E_CLIENT) {
    Rect r = {b, b + cap, ww - b, hh - b};
    if (!is_child(w) && w->menu) r.t += menu_layout(w, ww - 2 * b, NULL);
    box(dc, r, 0xaab1be); r = inset(r, 1); box(dc, r, colors[5]);
  }
  if (w->style & S_H && w->style & S_V) { Rect r = {c.r, c.b, c.r + BAR, c.b + BAR}; fill(dc, r, 0xf4f5f8); if (!is_child(w)) for (int i = 0; i < 3; i++) for (int j = 0; j <= i; j++) fill(dc, (Rect){r.r - 4 - 4 * j, r.b - 4 - 4 * (2 - i) - 0, r.r - 2 - 4 * j, r.b - 2 - 4 * (2 - i)}, 0xb9c0cc); }
  ReleaseDC(w->h, dc);
  paint_bar(w, 0); paint_bar(w, 1);
  present();
  return 0;
}

// ---- 창을 끌어 옮기거나 크기를 바꾸기 ----

static void move_loop(Wnd *w, int how, Pt from) { // how: 2 옮기기, 그 밖에는 WMSZ_ 번호 + 100
  u32 h = w->h; Msg m; Rect r0 = w->win;
  if (w->style & S_MAX || w->style & S_MIN) return;
  SendMessageW(h, 0x231, 0, 0);
  SetCapture(h);
  int side = how - 100, lim[10]; min_max(w, lim);
  while (W(h) == w && GetCapture() == h && GetMessageW(&m, 0, 0, 0)) {
    if (m.m == 0x202 || m.m == 0x100 && m.w == 13) break;
    if (m.m == 0x100 && m.w == 27) { Rect r = r0; shift(&r, -w->parent->cli.l, -w->parent->cli.t); SetWindowPos(h, 0, r.l, r.t, r.r - r.l, r.b - r.t, 0x14); break; }
    if (m.m != 0x200) { TranslateMessage(&m); DispatchMessageW(&m); continue; }
    int dx = m.pt.x - from.x, dy = m.pt.y - from.y; Rect r = r0;
    if (how == 2) { shift(&r, dx, dy); SendMessageW(h, 0x216, 0, (u32)&r); }
    else {
      int l = side == 1 || side == 4 || side == 7, rr = side == 2 || side == 5 || side == 8, t = side >= 3 && side <= 5, b = side >= 6;
      if (l) r.l = MIN(r.l + dx, r.r - lim[6]); if (rr) r.r = MAX(r.r + dx, r.l + lim[6]); if (t) r.t = MIN(r.t + dy, r.b - lim[7]); if (b) r.b = MAX(r.b + dy, r.t + lim[7]);
      SendMessageW(h, 0x214, side, (u32)&r);
    }
    shift(&r, -w->parent->cli.l, -w->parent->cli.t);
    SetWindowPos(h, 0, r.l, r.t, r.r - r.l, r.b - r.t, 0x14);
  }
  if (W(h) != w) return;
  if (GetCapture() == h) ReleaseCapture();
  SendMessageW(h, 0x232, 0, 0);
}
static u32 sys_menu(Wnd *w) {
  if (!w->sysmenu) {
    u32 m = w->sysmenu = CreatePopupMenu();
    static const struct { u32 id; const wch *t; } v[] = {{0xf120, L"&Restore"}, {0xf010, L"&Move"}, {0xf000, L"&Size"}, {0xf020, L"Mi&nimize"}, {0xf030, L"Ma&ximize"}, {0}, {0xf060, L"&Close\tAlt+F4"}};
    for (int i = 0; i < 7; i++) AppendMenuW(m, v[i].id ? 0 : 0x800, v[i].id, v[i].t);
  }
  return w->sysmenu;
}
u32 API GetSystemMenu(u32 h, int revert) { WND(w, h, 0); if (revert) { if (w->sysmenu) menu_free(w->sysmenu); w->sysmenu = 0; return 0; } return w->style & S_SYS ? sys_menu(w) : 0; }
extern u32 API EnableMenuItem(u32, u32, u32);
static void show_sys_menu(Wnd *w, Pt p) {
  if (!(w->style & S_SYS)) return;
  u32 m = sys_menu(w), z = w->style & (S_MAX | S_MIN);
  EnableMenuItem(m, 0xf120, z ? 0 : 1); EnableMenuItem(m, 0xf010, z ? 1 : 0); EnableMenuItem(m, 0xf000, !z && w->style & S_THICK ? 0 : 1); EnableMenuItem(m, 0xf020, w->style & S_MINBOX && !(w->style & S_MIN) ? 0 : 1); EnableMenuItem(m, 0xf030, w->style & S_MAXBOX && !(w->style & S_MAX) ? 0 : 1);
  int c = TrackPopupMenu(m, 0x100, p.x, p.y, 0, w->h, NULL);
  if (c) PostMessageW(w->h, 0x112, c, PACK(p.x, p.y));
}
static u32 sys_command(Wnd *w, u32 a, u32 b) {
  if (hooks && call_hooks(5, 8, a, b)) return 0;
  switch (a & 0xfff0) {
    case 0xf000: { static const u8 s[] = {0, 1, 2, 3, 4, 5, 6, 7, 8}; int k = a & 15; if (k) move_loop(w, 100 + k, mouse); break; }
    case 0xf010: move_loop(w, 2, mouse); break;
    case 0xf020: ShowWindow(w->h, 6); break;
    case 0xf030: ShowWindow(w->h, 3); break;
    case 0xf120: ShowWindow(w->h, 9); break;
    case 0xf060: SendMessageW(w->h, 0x10, 0, 0); break;
    case 0xf070: case 0xf080: track_scroll(w, (a & 0xfff0) == 0xf070, mouse); break;
    case 0xf090: menu_track_bar(w, mouse.x, mouse.y, 0); break;
    case 0xf100: menu_track_bar(w, 0, 0, b ? (int)b : -1); break;
  }
  return 0;
}
/** 제목줄 단추를 누르고 뗄 때까지 */
static void press(Wnd *w, int i) {
  u32 h = w->h; Msg m; int in = 1;
  static const u16 cmd[] = {0xf060, 0xf030, 0xf020, 0xf180};
  SetCapture(h);
  while (W(h) == w && GetCapture() == h && GetMessageW(&m, 0, 0, 0)) {
    Rect r = btn_rect(w, i); shift(&r, w->win.l, w->win.t);
    if (m.m == 0x200 || m.m == 0x202) in = in_rect(&r, m.pt.x, m.pt.y);
    if (m.m == 0x202) break;
    if (m.m != 0x200) DispatchMessageW(&m);
  }
  if (W(h) != w) return;
  if (GetCapture() == h) ReleaseCapture();
  w->hot = 0; ncpaint(w);
  if (in) SendMessageW(h, 0x112, i == 1 && w->style & S_MAX ? 0xf120 : i == 2 && w->style & S_MIN ? 0xf120 : cmd[i], PACK(mouse.x, mouse.y));
}

static u32 def_proc(Wnd *w, u32 m, u32 a, u32 b) {
  u32 h = w->h; Pt p = {LO(b), HI(b)};
  switch (m) {
    case 0x81: { Create *c = (Create *)b; if (c->name && *(u16 *)c->name != 0xffff) { release(w->text); w->text = copy_of(c->name); } else if (c->name) { static wch t[8]; } return 1; }
    case 6: if (LO(a) && !HI(a) && !is_child(w)) SetFocus(h); return 0;
    case 0xc: { release(w->text); w->text = copy_of(b ? (wch *)b : L""); if ((w->style & S_CAP) == S_CAP && w->made) ncpaint(w); return 1; }
    case 0xd: put_text((wch *)b, w->text, a); return a ? MIN(lenw(w->text), a - 1) : 0;
    case 0xe: return lenw(w->text);
    case 0x55: return b == 3 ? (w->uni ? 2 : 1) : 0;
    case 0xf: { Paint ps; BeginPaint(h, &ps); EndPaint(h, &ps); return 0; }
    case 0x10: DestroyWindow(h); return 0;
    case 0x11: return 1;
    case 0x14: case 0x27: {
      u32 br = brush_of(w->cls->brush); if (!br) return 0;
      Rect r; if (w->cls->style & 0x20 || GetClipBox(a, &r) < 1) GetClientRect(h, &r);
      ZhFill(a, &r, br, 0xf0); return 1; }
    case 0x18: return 0;
    case 0x20: {
      if (is_child(w) && LO(b) != 18 && (LO(b) < 10 || LO(b) > 17) && SendMessageW(w->parent->h, m, a, b)) return 1;
      int ht = LO(b); static const u16 cur[] = {32644, 32644, 32645, 32642, 32643, 32645, 32643, 32642};
      if (ht >= 10 && ht <= 17) { SetCursor(LoadCursorW(0, (wch *)(u32)cur[ht - 10])); return 1; }
      if (ht == 1) { Wnd *t = W(a); u32 c = (t ? t : w)->cls->cursor; if (c) { SetCursor(c); return 1; } return 0; }
      SetCursor(LoadCursorW(0, (wch *)32512)); return 1; }
    case 0x21: if (is_child(w)) { u32 r = SendMessageW(w->parent->h, m, a, b); if (r) return r; } return LO(b) == 2 ? 1 : 1;
    case 0x24: case 0x25: return 0;
    case 0x37: return small_icon(w);
    case 0x46: { Pos *q = (Pos *)b; if (!(q->flags & 1) && w->style & S_THICK && !is_child(w)) { int v[10]; min_max(w, v); q->cx = MIN(MAX(q->cx, v[6]), v[8]); q->cy = MIN(MAX(q->cy, v[7]), v[9]); } return 0; }
    case 0x47: {
      Pos *q = (Pos *)b; Wnd *pp = w->parent;
      if (!(q->flags & 2) || q->flags & 0x20) SendMessageW(h, 3, 0, PACK(w->cli.l - pp->cli.l, w->cli.t - pp->cli.t));
      if (W(h) == w && (!(q->flags & 1) || q->flags & 0x20)) { w->shown = 1; SendMessageW(h, 5, w->style & S_MIN ? 1 : w->style & S_MAX ? 2 : 0, PACK(w->cli.r - w->cli.l, w->cli.b - w->cli.t)); }
      return 0; }
    case 0x53: if (is_child(w)) SendMessageW(w->parent->h, m, a, b); return 1;
    case 0x7b: if (is_child(w)) SendMessageW(w->parent->h, m, a, b); return 0;
    case 0x7f: return a == 1 ? w->icon : w->small ? w->small : w->icon;
    case 0x80: { u32 *s = a == 1 ? &w->icon : &w->small, o = *s; *s = b; if (w->style & S_CAP) ncpaint(w); return o; }
    case 0x82: return 0;
    case 0x83: nc_size(w, (Rect *)b); return 0;
    case 0x84: return hit_test(w, p.x, p.y);
    case 0x85: return ncpaint(w);
    case 0x86: w->ncactive = a != 0; if (w->style & S_CAP) ncpaint(w); return 1;
    case 0xa0: case 0x2a2: {
      int hot = 0; if (m == 0xa0) switch (a) { case 20: hot = 1; break; case 9: hot = 2; break; case 8: hot = 3; break; case 21: hot = 4; }
      if (hot != w->hot && w->style & S_CAP) { w->hot = hot; ncpaint(w); }
      return 0; }
    case 0xa1: switch (a) {
      case 2: { Wnd *t = top_of(w); set_active(t, 1); sys_command(w, 0xf012, b); return 0; }
      case 3: { Pt q = {w->win.l + frame(w->style, w->ex), w->win.t + frame(w->style, w->ex) + caption(w->style, w->ex)}; show_sys_menu(w, q); return 0; }
      case 5: SendMessageW(h, 0x112, 0xf090 + 5, b); return 0;
      case 6: SendMessageW(h, 0x112, 0xf080 + 6, b); return 0;
      case 7: SendMessageW(h, 0x112, 0xf070 + 7, b); return 0;
      case 8: press(w, 2); return 0; case 9: press(w, 1); return 0; case 20: press(w, 0); return 0; case 21: press(w, 3); return 0;
      case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: SendMessageW(h, 0x112, 0xf000 + a - 9, b); return 0;
      case 4: return 0;
    } return 0;
    case 0xa3: if (a == 2 && w->style & S_MAXBOX) SendMessageW(h, 0x112, w->style & S_MAX ? 0xf120 : 0xf030, b); else if (a == 3) SendMessageW(h, 0x112, 0xf060, b); else if (a == 8 || a == 9 || a == 20 || (a >= 4 && a <= 7)) def_proc(w, 0xa1, a, b); return 0;
    case 0xa5: if (a == 2 || a == 3) show_sys_menu(w, p); else SendMessageW(h, 0x7b, h, b); return 0;
    case 0x100: if (a == 0x79) SendMessageW(HW(top_of(w)), 0x112, 0xf100, 0); return 0;
    case 0x104: if (a == 0x73) { Wnd *t = top_of(w); if (t->style & S_SYS) PostMessageW(t->h, 0x112, 0xf060, 0); } else if (a == 0x79) PostMessageW(HW(top_of(w)), 0x112, 0xf100, 0); return 0;
    case 0x105: if (a == 18 && !(b & 0x2000)) SendMessageW(HW(top_of(w)), 0x112, 0xf100, 0); return 0;
    case 0x106: if (a == 32) { Wnd *t = top_of(w); show_sys_menu(t, (Pt){t->win.l + 4, t->win.t + CAPTION}); } else if (a != 27 && a != 13 && a != 9) SendMessageW(HW(top_of(w)), 0x112, 0xf100, a); return 0;
    case 0x112: return sys_command(w, a, b);
    case 0x127: case 0x128: if (m == 0x127) for (Wnd *c = w->child; c; c = c->next) SendMessageW(c->h, 0x128, a, b); return 0;
    case 0x132: case 0x133: case 0x134: SetTextColor(a, rgb(colors[8])); SetBkColor(a, rgb(colors[5])); return GetSysColorBrush(5);
    case 0x135: case 0x136: case 0x137: case 0x138: SetTextColor(a, rgb(colors[8])); SetBkColor(a, rgb(colors[15])); return GetSysColorBrush(15);
    case 0x205: { Pt q = {p.x + w->cli.l, p.y + w->cli.t}; SendMessageW(h, 0x7b, h, PACK(q.x, q.y)); return 0; }
    case 0x20a: case 0x20e: if (is_child(w)) return SendMessageW(w->parent->h, m, a, b); return 0;
    case 0x2e: case 0x2f: return (u32)-1;
    case 0x31: return w->font;
    case 0x317: if (b & 8) SendMessageW(h, 0x14, a, 0); if (b & 4) SendMessageW(h, 0x318, a, b); return 0;
    case 0x1b: case 0x50: return m == 0x50;
  }
  return 0;
}
u32 API DefWindowProcW(u32 h, u32 m, u32 a, u32 b) { Wnd *w = W(h); return w ? def_proc(w, m, a, b) : 0; }
static u32 STD def_w(u32 h, u32 m, u32 a, u32 b) { Wnd *w = W(h); return w ? def_proc(w, m, a, b) : 0; }
u32 API DefWindowProcA(u32 h, u32 m, u32 a, u32 b) { Wnd *w = W(h); return w ? convert_call(w, (u32)def_w, 0, 1, h, m, a, b) : 0; }

// ---- 창 글자 ----

int API SetWindowTextW(u32 h, const wch *s) { return SendMessageW(h, 0xc, 0, (u32)s); }
int API SetWindowTextA(u32 h, const char *s) { return SendMessageA(h, 0xc, 0, (u32)s); }
int API GetWindowTextW(u32 h, wch *p, int n) { if (n > 0) *p = 0; return SendMessageW(h, 0xd, n, (u32)p); }
int API GetWindowTextA(u32 h, char *p, int n) { if (n > 0) *p = 0; return SendMessageA(h, 0xd, n, (u32)p); }
int API GetWindowTextLengthW(u32 h) { return SendMessageW(h, 0xe, 0, 0); }
int API GetWindowTextLengthA(u32 h) { return SendMessageA(h, 0xe, 0, 0); }
int API InternalGetWindowText(u32 h, wch *p, int n) { WND(w, h, 0); put_text(p, w->text, n); return lenw(p); }
int API DrawCaption(u32 h, u32 dc, const Rect *r, u32 f) { WND(w, h, 0); fill(dc, *r, 0xe3eaf8); text(dc, ui_font, C_INK, w->text, (Rect){r->l + 4, r->t, r->r, r->b}, 0x8824); return 1; }
int API FlashWindow(u32 h, int on) { return 0; }
int API FlashWindowEx(void *p) { return 0; }
int API GetTitleBarInfo(u32 h, u32 *p) { return 0; }
int API GetWindowInfo(u32 h, u32 *p) { WND(w, h, 0); memcpy(p + 1, &w->win, 16); memcpy(p + 5, &w->cli, 16); p[9] = w->style; p[10] = w->ex; p[11] = front == h; p[12] = p[13] = frame(w->style, w->ex); p[14] = w->cls->atom | 0x600 << 16; return 1; }
