// 목록 상자와 콤보 상자

typedef struct { wch *t; u32 data; int h, sel; } Li;
typedef struct { Li *v; int n, cap, top, cur, anchor, ih, wide, tabs[32], ntabs, colw, noredraw, focus, left, combo; } List;
#define LB(w) (*(List **)(w)->extra)
enum { LBS_NOTIFY = 1, LBS_SORT = 2, LBS_NOREDRAW = 4, LBS_MULTI = 8, LBS_FIXED = 0x10, LBS_VAR = 0x20, LBS_STR = 0x40, LBS_TAB = 0x80, LBS_NOINT = 0x100, LBS_COL = 0x200, LBS_WANTKEY = 0x400, LBS_EXT = 0x800, LBS_NOSEL = 0x4000 };
static int has_str(Wnd *w) { return !(w->style & (LBS_FIXED | LBS_VAR)) || w->style & LBS_STR; }
static int is_multi(Wnd *w) { return w->style & (LBS_MULTI | LBS_EXT); }
static int lb_h(List *l, Wnd *w, int i) { return w->style & LBS_VAR ? l->v[i].h : l->ih; }
static int per_col(Wnd *w) { return MAX(1, (w->cli.b - w->cli.t) / MAX(1, LB(w)->ih)); }
static int page_of(Wnd *w) { List *l = LB(w); if (w->style & LBS_COL) return per_col(w) * MAX(1, (w->cli.r - w->cli.l) / MAX(1, l->colw)); if (!(w->style & LBS_VAR)) return per_col(w); int y = w->cli.b - w->cli.t, n = 0; for (int i = l->top; i < l->n && (y -= l->v[i].h) >= 0; i++) n++; return MAX(1, n); }
static int max_top(Wnd *w) { List *l = LB(w); if (w->style & LBS_VAR) { int y = w->cli.b - w->cli.t, i = l->n; while (i > 0 && (y -= l->v[i - 1].h) >= 0) i--; return MIN(i, MAX(0, l->n - 1)); } int m = MAX(0, l->n - page_of(w)); if (w->style & LBS_COL) m = (m + per_col(w) - 1) / per_col(w) * per_col(w); return m; }
static Rect lb_rect(Wnd *w, int i) { List *l = LB(w); int cw = w->cli.r - w->cli.l; if (w->style & LBS_COL) { int p = per_col(w), c = i / p - l->top / p; return (Rect){c * l->colw, i % p * l->ih, (c + 1) * l->colw, (i % p + 1) * l->ih}; } int y = 0; if (w->style & LBS_VAR) { if (i >= l->top) for (int k = l->top; k < i; k++) y += l->v[k].h; else for (int k = i; k < l->top; k++) y -= l->v[k].h; } else y = (i - l->top) * l->ih; return (Rect){-l->left, y, MAX(cw, l->wide - l->left), y + (i < l->n ? lb_h(l, w, i) : l->ih)}; }
static void lb_bars(Wnd *w) { List *l = LB(w); if (l->noredraw) return; if (w->style & LBS_COL) { int p = per_col(w); if (w->style & S_H) { Scroll s = {sizeof s, 7, 0, MAX(0, (l->n - 1) / p), MAX(1, (w->cli.r - w->cli.l) / MAX(1, l->colw)), l->top / p}; set_scroll(w->h, 0, &s, 1); } return; } if (w->style & S_V || l->combo && 0) { Scroll s = {sizeof s, 7 | (w->style & 0x1000 ? 8 : 0), 0, MAX(0, l->n - 1), page_of(w), l->top}; set_scroll(w->h, 1, &s, 1); } if (w->style & S_H && l->wide) { Scroll s = {sizeof s, 7, 0, l->wide - 1, w->cli.r - w->cli.l, l->left}; set_scroll(w->h, 0, &s, 1); } }
static void lb_dirty(Wnd *w, int i) { if (LB(w)->noredraw) return; if (i < 0) InvalidateRect(w->h, NULL, 0); else { Rect r = lb_rect(w, i); InvalidateRect(w->h, &r, 0); } }
/** 막대를 붙일지는 목록 길이를 보고 정한다. S_V는 만들 때의 뜻을 id 대신 wasmax에 적어 둔다 */
static void lb_update(Wnd *w) { if (LB(w)->noredraw) return; if (w->wasmax && !(w->style & LBS_COL)) { int need = LB(w)->n > page_of(w) || LB(w)->top || w->style & 0x1000; if (!!(w->style & S_V) != need) ShowScrollBar(w->h, 1, need); } lb_bars(w); lb_dirty(w, -1); }
static void lb_top(Wnd *w, int t) { List *l = LB(w); t = MAX(0, MIN(t, max_top(w))); if (w->style & LBS_COL) t = t / per_col(w) * per_col(w); if (t == l->top) return; l->top = t; lb_bars(w); lb_dirty(w, -1); }
static void lb_see(Wnd *w, int i) { List *l = LB(w); if (i < 0 || i >= l->n) return; if (i < l->top) lb_top(w, i); else if (w->style & LBS_COL) { int p = page_of(w); if (i >= l->top + p) lb_top(w, i - p + per_col(w)); } else { Rect r = lb_rect(w, i); int h = w->cli.b - w->cli.t; while (r.b > h && i > l->top && l->top < max_top(w)) { l->top++; r = lb_rect(w, i); } lb_bars(w); lb_dirty(w, -1); } }
static void lb_tell(Wnd *w, int code) { if (LB(w)->combo) SendMessageW(HW(w->owner), 0x8000 + 0x70, code, 0); else if (w->style & LBS_NOTIFY) command(w, code); }
static void lb_draw(Wnd *w, u32 dc, int i, u32 act) {
  List *l = LB(w); Li *q = &l->v[i]; Rect r = lb_rect(w, i); int sel = is_multi(w) ? q->sel : l->cur == i && (!is_multi(w)); int foc = l->focus && l->cur == i; if (w->style & LBS_NOSEL) sel = foc = 0;
  if (w->style & (LBS_FIXED | LBS_VAR)) {
    DrawItem d = {l->combo ? 3 : 2, l->combo ? w->owner->id : w->id, i, act, (sel ? 1 : 0) | (foc ? 0x10 : 0) | (w->style & S_OFF ? 4 : 0), w->h, dc, r, has_str(w) && !q->data ? 0 : q->data};
    if (l->combo) d.h = w->h; int s = SaveDC(dc); SetTextColor(dc, rgb(colors[sel ? 14 : 8])); SetBkColor(dc, rgb(colors[sel ? 13 : 5]));
    SendMessageW(l->combo ? w->owner->parent->h : w->parent->h, 0x2b, d.id, (u32)&d); RestoreDC(dc, s); return;
  }
  if (sel) fill(dc, r, l->focus || l->combo ? colors[13] : 0xdbe6fd);
  u32 ink = GetTextColor(dc); if (sel && (l->focus || l->combo)) SetTextColor(dc, rgb(colors[14])); else if (w->style & S_OFF) SetTextColor(dc, rgb(0xa3a9b4));
  SetBkMode(dc, 1); int x = r.l + 3, y = r.t; const wch *t = q->t ? q->t : L"";
  if (w->style & LBS_TAB) { int tb[32]; for (int k = 0; k < l->ntabs; k++) tb[k] = l->tabs[k] * 6 / 4; int one = 48; TabbedTextOutW(dc, x, y, t, lenw(t), l->ntabs ? l->ntabs : 1, l->ntabs ? tb : &one, x); }
  else ExtTextOutW(dc, x, y, 4, &r, t, lenw(t), NULL);
  SetTextColor(dc, ink);
  if (foc && is_multi(w)) DrawFocusRect(dc, &r);
}
static int lb_at(Wnd *w, int x, int y) { List *l = LB(w); if (w->style & LBS_COL) { int p = per_col(w), i = l->top + (x / MAX(1, l->colw)) * p + MIN(MAX(y, 0) / l->ih, p - 1); return i < l->n ? i : -1; } if (y < 0) return l->top ? l->top - 1 : 0; int i = l->top; for (int yy = 0; i < l->n; i++) { yy += lb_h(l, w, i); if (y < yy) return i; } return l->n - 1; }
static int lb_find(Wnd *w, int from, const wch *s, int exact) { List *l = LB(w); if (from >= l->n) from = -1; int n = lenw(s); for (int k = 1; k <= l->n; k++) { int i = (from + k) % l->n; if (!has_str(w)) { if (l->v[i].data == (u32)s) return i; continue; } const wch *t = l->v[i].t ? l->v[i].t : L""; int j = 0; while (j < n && low(t[j]) == low(s[j])) j++; if (j == n && (!exact || !t[j])) return i; } return -1; }
static int lb_insert(Wnd *w, int at, u32 v) {
  List *l = LB(w); if (l->n == l->cap) l->v = resize(l->v, (l->cap = l->cap * 2 + 32) * sizeof(Li));
  if (at < 0 || at > l->n) at = l->n;
  memmove(l->v + at + 1, l->v + at, (l->n - at) * sizeof(Li)); l->n++; Li *q = &l->v[at]; *q = (Li){has_str(w) ? copy_of(v ? (wch *)v : L"") : NULL, has_str(w) ? 0 : v, l->ih, 0};
  if (w->style & LBS_VAR) { Wnd *o = l->combo ? w->owner : w; Measure z = {l->combo ? 3 : 2, o->id, at, 0, l->ih, has_str(w) ? v : q->data}; SendMessageW(o->parent->h, 0x2c, o->id, (u32)&z); l->v[at].h = z.h ? z.h : l->ih; }
  if (l->cur >= at && l->cur >= 0) l->cur++;
  lb_update(w); return at;
}
typedef struct { u32 type, id; uptr h; u32 i; uptr a; u32 j; uptr b; u32 locale; } Compare; // COMPAREITEMSTRUCT
typedef struct { u32 type, id, item; uptr h, data; } Deleted; // DELETEITEMSTRUCT
static int lb_sorted(Wnd *w, u32 v) { List *l = LB(w); int lo = 0, hi = l->n; while (lo < hi) { int m = (lo + hi) / 2, c; if (has_str(w)) c = lstrcmpiW(l->v[m].t, (wch *)v); else { Wnd *o = l->combo ? w->owner : w; Compare z = {l->combo ? 3 : 2, o->id, w->h, m, l->v[m].data, -1, v, 0x409}; c = SendMessageW(o->parent->h, 0x39, o->id, (u32)&z); } if (c <= 0) lo = m + 1; else hi = m; } return lo; }
static void lb_del(Wnd *w, int i) { List *l = LB(w); if (!has_str(w) || l->v[i].data && w->style & (LBS_FIXED | LBS_VAR)) { Wnd *o = l->combo ? w->owner : w; Deleted z = {l->combo ? 3 : 2, o->id, i, w->h, l->v[i].data}; SendMessageW(o->parent->h, 0x2d, o->id, (u32)&z); } release(l->v[i].t); }
static void lb_pick(Wnd *w, int i, int tell) { List *l = LB(w); int o = l->cur; if (i == o) return; l->cur = i; if (o >= 0 && o < l->n) lb_dirty(w, o); if (i >= 0) { lb_dirty(w, i); lb_see(w, i); } if (tell) lb_tell(w, 1); }
static void lb_click(Wnd *w, int i, int mod, int drag) {
  List *l = LB(w); if (i < 0) return;
  if (w->style & LBS_EXT) {
    int sh = mod & 4 || drag, ct = mod & 8;
    if (!sh) l->anchor = i; if (l->anchor < 0) l->anchor = i; int a = MIN(l->anchor, i), b = MAX(l->anchor, i);
    if (ct && !sh) l->v[i].sel = !l->v[i].sel; else for (int k = 0; k < l->n; k++) if (!ct || (k >= a && k <= b)) l->v[k].sel = k >= a && k <= b;
    l->cur = i; lb_dirty(w, -1); lb_see(w, i);
  } else if (w->style & LBS_MULTI) { if (!drag) { l->v[i].sel = !l->v[i].sel; l->cur = i; lb_dirty(w, -1); lb_tell(w, 1); } }
  else lb_pick(w, i, !l->combo && !drag ? 1 : 0);
}
static u32 STD list_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0; List *l = LB(w);
  if (!l && m != 0x81) return DefWindowProcW(h, m, a, b);
  int i = a;
  #define BAD(i) (i < 0 || i >= l->n)
  switch (m) {
    case 0x81: { l = LB(w) = alloc(sizeof *l); l->cur = -1; l->anchor = -1; l->ih = 13; l->colw = 90; l->combo = same(w->cls->name, L"ComboLBox"); w->wasmax = !!(w->style & S_V); if (!(w->style & 0x1000)) w->style &= ~S_V; return DefWindowProcW(h, m, a, b); }
    case 1: { int uy; units(ctl_font(w), &uy); l->ih = uy; if (w->style & LBS_FIXED && !l->combo) { Measure z = {2, w->id, 0, 0, l->ih, 0}; SendMessageW(w->parent->h, 0x2c, w->id, (u32)&z); if (z.h) l->ih = z.h; }
      return 0; }
    case 0x82: for (i = 0; i < l->n; i++) lb_del(w, i); release(l->v); release(l); LB(w) = NULL; break;
    case 0x87: return 0x81;
    case 0x30: w->font = a; if (!(w->style & (LBS_FIXED | LBS_VAR))) { int uy; units(ctl_font(w), &uy); l->ih = uy; } if (!(w->style & (LBS_NOINT | LBS_VAR)) && !l->combo) { int ch = w->cli.b - w->cli.t, ex = (w->win.b - w->win.t) - ch, k = ch / l->ih * l->ih; if (k && k != ch) SetWindowPos(h, 0, 0, 0, w->win.r - w->win.l, k + ex, 0x16); } lb_update(w); return 0;
    case 0xb: l->noredraw = !a; if (a) lb_update(w); return 0;
    case 0xf: case 0x318: {
      Paint p; if (m == 0xf) BeginPaint(h, &p); else p.hdc = a; u32 dc = p.hdc, o = SelectObject(dc, ctl_font(w)); Rect r, c, x; GetClientRect(h, &r); GetClipBox(dc, &c);
      u32 br = l->combo ? SendMessageW(HW(w->owner->parent), 0x134, dc, h) : ctl_brush(w, 0x134, dc); if (GetObjectType(br) != 2) br = GetSysColorBrush(5);
      FillRect(dc, &r, br);
      for (i = l->top; i < l->n; i++) { Rect q = lb_rect(w, i); if (w->style & LBS_COL ? q.l >= r.r : q.t >= r.b) break; if (cross(&x, &q, &c)) lb_draw(w, dc, i, 1); }
      if (l->focus && !l->n && 0) DrawFocusRect(dc, &r);
      SelectObject(dc, o); if (m == 0xf) EndPaint(h, &p); return 0; }
    case 0x14: return 1;
    case 5: if (l->top > max_top(w)) l->top = max_top(w); lb_update(w); return 0;
    case 0xa: lb_dirty(w, -1); return 0;
    case 7: l->focus = 1; lb_dirty(w, -1); lb_tell(w, 4); return 0;
    case 8: l->focus = 0; lb_dirty(w, -1); lb_tell(w, 5); return 0;
    case 0x201: case 0x203: { if (l->combo) return 0; SetFocus(h); if (W(h) != w) return 0; i = lb_at(w, LO(b), HI(b)); if (m == 0x203) { lb_tell(w, 2); return 0; } l->anchor = w->style & LBS_EXT && a & 4 ? l->anchor : i; SetCapture(h); lb_click(w, i, a, 0); if (W(h) == w) w->hot = 1; return 0; }
    case 0x200: if (l->combo) { if (in_rect(&w->cli, mouse.x, mouse.y)) { i = lb_at(w, LO(b), HI(b)); if (i >= 0 && HI(b) >= 0) lb_pick(w, i, 0); } } else if (GetCapture() == h && w->hot) { i = lb_at(w, LO(b), HI(b)); if (i >= 0 && i != l->cur) lb_click(w, i, a, 1); } return 0;
    case 0x202: if (GetCapture() == h && w->hot && !l->combo) { w->hot = 0; ReleaseCapture(); if (w->style & LBS_EXT) lb_tell(w, 1); } return 0;
    case 0x20a: if (l->n > page_of(w)) lb_top(w, l->top - HI(a) * 3 / 120); return 0;
    case 0x115: { int t = l->top, p = page_of(w); switch (LO(a)) { case 0: t--; break; case 1: t++; break; case 2: t -= p; break; case 3: t += p; break; case 4: case 5: { Scroll s = {sizeof s, 16}; GetScrollInfo(h, 1, &s); t = s.track; break; } case 6: t = 0; break; case 7: t = l->n; } lb_top(w, t); return 0; }
    case 0x114: { if (w->style & LBS_COL) { int p = per_col(w), t = l->top; switch (LO(a)) { case 0: t -= p; break; case 1: t += p; break; case 2: t -= page_of(w); break; case 3: t += page_of(w); break; case 4: case 5: t = HI(a) * p; } lb_top(w, t); } else { int x = l->left; switch (LO(a)) { case 0: x -= 10; break; case 1: x += 10; break; case 2: x -= 80; break; case 3: x += 80; break; case 4: case 5: x = HI(a); } l->left = MAX(0, MIN(x, l->wide - (w->cli.r - w->cli.l))); lb_bars(w); lb_dirty(w, -1); } return 0; }
    case 0x100: {
      if (w->style & LBS_WANTKEY) { int r = SendMessageW(w->parent->h, 0x2e, PACK(a, l->cur), h); if (r == -2) return 0; if (r >= 0) { lb_pick(w, r, 1); return 0; } }
      int c = l->cur, p = page_of(w), pc = w->style & LBS_COL ? per_col(w) : 1;
      switch (a) { case 0x25: if (pc > 1) c -= pc; else c--; break; case 0x26: c--; break; case 0x27: if (pc > 1) c += pc; else c++; break; case 0x28: c++; break; case 0x21: c -= p - 1; break; case 0x22: c += p - 1; break; case 0x24: c = 0; break; case 0x23: c = l->n - 1; break;
        case 32: if (w->style & LBS_MULTI && c >= 0) { l->v[c].sel ^= 1; lb_dirty(w, c); lb_tell(w, 1); } return 0; default: return 0; }
      if (!l->n) return 0; c = MAX(0, MIN(c, l->n - 1)); if (w->style & LBS_EXT) { lb_click(w, c, (keys[16] & 0x80 ? 4 : 0), 0); lb_tell(w, 1); } else if (w->style & LBS_MULTI) { l->cur = c; lb_see(w, c); lb_dirty(w, -1); } else lb_pick(w, c, 1);
      return 0; }
    case 0x102: { wch s[2] = {a, 0}; if (a > 32 && has_str(w)) { i = lb_find(w, l->cur, s, 0); if (i >= 0) { if (is_multi(w)) lb_click(w, i, 0, 0); else lb_pick(w, i, 1); } } return 0; }
    // LB_
    case 0x180: return lb_insert(w, w->style & LBS_SORT ? lb_sorted(w, b) : -1, b);
    case 0x181: if (i > l->n) return -1; return lb_insert(w, i, b);
    case 0x182: if (BAD(i)) return -1; lb_del(w, i); l->n--; memmove(l->v + i, l->v + i + 1, (l->n - i) * sizeof(Li)); if (l->cur == i) l->cur = -1; else if (l->cur > i) l->cur--; if (l->top > max_top(w)) l->top = max_top(w); lb_update(w); return l->n;
    case 0x183: case 0x19b: if (is_multi(w) && b >= 0) { int lo = LO(b), hi = HI(b); for (; lo <= hi && lo < l->n; lo++) l->v[lo].sel = 1; lb_dirty(w, -1); } return 0;
    case 0x184: for (i = 0; i < l->n; i++) lb_del(w, i); l->n = 0; l->top = 0; l->cur = l->anchor = -1; lb_update(w); return 0;
    case 0x185: if ((int)b == -1) { for (i = 0; i < l->n; i++) l->v[i].sel = a != 0; } else { if (BAD((int)b)) return -1; l->v[b].sel = a != 0; if (a) { l->cur = b; lb_see(w, b); } } lb_dirty(w, -1); return 0;
    case 0x186: if (is_multi(w)) return -1; if (i == -1) { lb_pick(w, -1, 0); return -1; } if (BAD(i)) return -1; lb_pick(w, i, 0); lb_see(w, i); return i;
    case 0x187: if (BAD(i)) return -1; return is_multi(w) ? l->v[i].sel : l->cur == i;
    case 0x188: return l->cur;
    case 0x189: if (BAD(i)) return -1; if (!has_str(w)) { *(uptr *)b = WIDE(l->v[i].data); return sizeof(uptr); } { int n = lenw(l->v[i].t); memcpy((void *)b, l->v[i].t, 2 * n + 2); return n; }
    case 0x18a: if (BAD(i)) return -1; return has_str(w) ? lenw(l->v[i].t) : 4;
    case 0x18b: return l->n;
    case 0x18c: i = lb_find(w, a, (wch *)b, 0); if (i >= 0) lb_pick(w, i, 0); return i;
    case 0x18e: return l->top;
    case 0x18f: return lb_find(w, a, (wch *)b, 0); case 0x1a2: return lb_find(w, a, (wch *)b, 1);
    case 0x190: { int n = 0; if (!is_multi(w)) return -1; for (i = 0; i < l->n; i++) n += l->v[i].sel; return n; }
    case 0x191: { int n = 0; if (!is_multi(w)) return -1; for (i = 0; i < l->n && n < (int)a; i++) if (l->v[i].sel) ((int *)b)[n++] = i; return n; }
    case 0x192: l->ntabs = MIN(a, 32); if (b) memcpy(l->tabs, (void *)b, 4 * l->ntabs); lb_dirty(w, -1); return 1;
    case 0x193: return l->wide; case 0x194: l->wide = a; lb_bars(w); return 0;
    case 0x195: l->colw = a; lb_update(w); return 0;
    case 0x197: lb_top(w, i); return 0;
    case 0x198: { if (BAD(i)) return -1; *(Rect *)b = lb_rect(w, i); return 1; }
    case 0x199: return BAD(i) ? -1 : l->v[i].data; case 0x19a: if (BAD(i)) return -1; l->v[i].data = b; if (!has_str(w)) lb_dirty(w, i); return 1;
    case 0x19c: l->anchor = a; return 0; case 0x19d: return l->anchor;
    case 0x19e: l->cur = a; lb_see(w, a); return 0; case 0x19f: return l->cur;
    case 0x1a0: if (w->style & LBS_VAR) { if (BAD(i)) return -1; l->v[i].h = b; } else l->ih = MAX(1, (int)b); lb_update(w); return 0;
    case 0x1a1: return w->style & LBS_VAR && !BAD(i) ? l->v[i].h : l->ih;
    case 0x1a5: return 0x409; case 0x1a6: return 0x409; case 0x1a7: while (l->n < (int)a) lb_insert(w, -1, 0); return 0; case 0x1a8: return a;
    case 0x1a9: { i = lb_at(w, LO(b), HI(b)); Rect r = lb_rect(w, i); return PACK(i, HI(b) < 0 || HI(b) >= r.b); }
  }
  return DefWindowProcW(h, m, a, b);
}

// ---- 콤보 상자 ----

typedef struct { u32 list, edit; int drop, dropw, droph, hot, focus, h, cur0; } Combo;
#define CB(w) (*(Combo **)(w)->extra)
static int cb_type(Wnd *w) { return w->style & 3; } // 1 늘 펼침, 2 글상자+펼침, 3 고르기만
static Rect cb_btn(Wnd *w) { Combo *c = CB(w); int r = w->cli.r - w->cli.l; return (Rect){r - 18, 0, r, c->h}; }
static void cb_text(Wnd *w) { Combo *c = CB(w); int i = SendMessageW(c->list, 0x188, 0, 0); if (c->edit && i >= 0 && has_str(W(c->list))) { int n = SendMessageW(c->list, 0x18a, i, 0); wch *t = alloc(2 * n + 2); SendMessageW(c->list, 0x189, i, (u32)t); c->hot |= 2; SetWindowTextW(c->edit, t); c->hot &= ~2; SendMessageW(c->edit, 0xb1, 0, -1); release(t); } InvalidateRect(w->h, NULL, 0); }
static void cb_close(Wnd *w, int ok) { Combo *c = CB(w); u32 h = w->h; if (!c->drop) return; c->drop = 0; ShowWindow(c->list, 0); if (GetCapture() == h) ReleaseCapture(); if (!ok) SendMessageW(c->list, 0x186, c->cur0, 0); InvalidateRect(h, NULL, 0); int now = SendMessageW(c->list, 0x188, 0, 0); if (ok) cb_text(w); command(w, ok ? 9 : 10); if (W(h) == w && ok) command(w, 1); if (W(h) == w) command(w, 8); }
static void cb_open(Wnd *w) {
  Combo *c = CB(w); u32 h = w->h; if (c->drop || cb_type(w) == 1) return; command(w, 7); if (W(h) != w) return;
  Wnd *l = W(c->list); int n = LB(l)->n, ih = MAX(1, LB(l)->ih), ch = c->droph ? c->droph - c->h - 2 : 0, want; if (l->style & LBS_VAR) { want = 0; for (int i = 0; i < n; i++) want += LB(l)->v[i].h; } else want = n * ih;
  int hh = MIN(MAX(ch, ih * (w->style & 0x400 ? 1 : 8)), MAX(want, ih)) + 2, ww = MAX(c->dropw, w->win.r - w->win.l), x = w->win.l, y = w->win.t + c->h + 2; if (y + hh > SCREEN_H) y = MAX(0, w->win.t - hh);
  c->cur0 = SendMessageW(c->list, 0x188, 0, 0); c->drop = 1; LB(l)->combo = 1;
  SetWindowPos(c->list, TOPMOST, x, y, ww, hh, 0x10); lb_update(l); if (c->cur0 >= 0) lb_see(l, c->cur0); ShowWindow(c->list, 8); SetCapture(h); InvalidateRect(h, NULL, 0);
}
static void cb_layout(Wnd *w) {
  Combo *c = CB(w); int uy, cw = w->cli.r - w->cli.l, ch = w->cli.b - w->cli.t; units(ctl_font(w), &uy);
  if (!c->hot || !(c->hot & 4)) c->h = uy + 8;
  if (cb_type(w) == 1) { if (c->edit) MoveWindow(c->edit, 3, 3, cw - 6, c->h - 6, 1); MoveWindow(c->list, 0, c->h, cw, MAX(0, ch - c->h), 1); }
  else { if (ch != c->h) { if (ch > c->h) c->droph = ch; SetWindowPos(w->h, 0, 0, 0, w->win.r - w->win.l, c->h + (w->win.b - w->win.t - ch), 0x16); } if (c->edit) MoveWindow(c->edit, 3, 4, cw - 23, c->h - 7, 1); }
}
static void cb_paint(Wnd *w, u32 dc) {
  Combo *c = CB(w); Rect r = {0, 0, w->cli.r - w->cli.l, c->h}; u32 o = SelectObject(dc, ctl_font(w)); int off = w->style & S_OFF;
  Rect all; GetClientRect(w->h, &all); FillRect(dc, &all, ctl_brush(w, 0x138, dc));
  pill(dc, r, off ? 0xf0f2f6 : 0xffffff, c->drop || c->focus ? C_BLUE : 0xb9c0cc, 7);
  if (cb_type(w) != 1) arrow(dc, cb_btn(w), 1, off ? 0xb3bac6 : 0x4b5563, 4);
  if (!c->edit) {
    Rect t = {3, 3, r.r - 19, r.b - 3}; int i = SendMessageW(c->list, 0x188, 0, 0); Wnd *l = W(c->list);
    if (w->style & 0x30) { if (i >= 0 || 1) { DrawItem d = {3, w->id, i, 1, (off ? 4 : 0) | (c->focus && !c->drop ? 0x11 : 0) | 0x1000, w->h, dc, t, i >= 0 ? LB(l)->v[i].data : 0}; int s = SaveDC(dc); IntersectClipRect(dc, t.l, t.t, t.r, t.b); SetTextColor(dc, rgb(colors[c->focus && !c->drop ? 14 : 8])); SetBkColor(dc, rgb(colors[c->focus && !c->drop ? 13 : 5])); if (i >= 0) SendMessageW(w->parent->h, 0x2b, w->id, (u32)&d); RestoreDC(dc, s); } }
    else if (i >= 0) { int f = c->focus && !c->drop; if (f) pill(dc, t, 0xdbe6fd, 0xdbe6fd, 4); t.l += 3; text(dc, ctl_font(w), off ? 0xa3a9b4 : colors[8], LB(l)->v[i].t, t, 0x8824); }
  }
  SelectObject(dc, o);
}
static u32 STD combo_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0; Combo *c = CB(w);
  if (!c && m != 0x81) return DefWindowProcW(h, m, a, b);
  switch (m) {
    case 0x81: c = CB(w) = alloc(sizeof *c); w->style &= ~(S_V | S_H | S_BORDER); w->ex &= ~E_CLIENT; return DefWindowProcW(h, m, a, b);
    case 1: {
      Create *cs = (Create *)b; int t = cb_type(w); u32 ls = (w->style & 0x30) | LBS_NOTIFY | (w->style & 0x100 ? LBS_SORT : 0) | (w->style & 0x200 ? LBS_STR : 0) | (cs->style & S_V ? S_V : 0) | S_BORDER | LBS_NOINT | (w->style & 0x800 ? 0x1000 : 0);
      c->droph = cs->cy;
      c->list = t == 1 ? CreateWindowExW(0, L"ComboLBox", L"", S_CHILD | S_VIS | ls, 0, 0, 0, 0, h, 1000, self, NULL) : CreateWindowExW(E_TOP | E_TOOL, L"ComboLBox", L"", S_POPUP | ls, 0, 0, 10, 10, h, 0, self, NULL);
      W(c->list)->owner = w; // 목록이 알릴 곳
      if (t != 3) c->edit = CreateWindowExW(0, L"Edit", L"", S_CHILD | S_VIS | ES_AH | ES_NOHIDE, 0, 0, 0, 0, h, 1001, self, NULL);
      if (w->style & 0x10) { int uy; units(ctl_font(w), &uy); Measure z = {3, w->id, (u32)-1, 0, uy + 2}; SendMessageW(w->parent->h, 0x2c, w->id, (u32)&z); if (z.h) { c->h = z.h + 6; c->hot |= 4; } z.item = 0; SendMessageW(w->parent->h, 0x2c, w->id, (u32)&z); if (z.h) LB(W(c->list))->ih = z.h; }
      cb_layout(w); return 0; }
    case 0x82: { u32 l = c->list; if (W(l)) { W(l)->owner = NULL; if (!is_child(W(l))) DestroyWindow(l); } release(c); CB(w) = NULL; break; }
    case 5: cb_layout(w); InvalidateRect(h, NULL, 0); return 0;
    case 0x30: w->font = a; SendMessageW(c->list, m, a, b); if (c->edit) SendMessageW(c->edit, m, a, b); cb_layout(w); InvalidateRect(h, NULL, 0); return 0;
    case 0xf: case 0x318: { Paint p; if (m == 0xf) BeginPaint(h, &p); else p.hdc = a; cb_paint(w, p.hdc); if (m == 0xf) EndPaint(h, &p); return 0; }
    case 0x14: return 1;
    case 0x87: return 0x81 | (b && c->drop && ((Msg *)b)->m == 0x100 && (((Msg *)b)->w == 13 || ((Msg *)b)->w == 27) ? 4 : 0);
    case 0xa: if (c->edit) EnableWindow(c->edit, a); InvalidateRect(h, NULL, 0); return 0;
    case 0x18: if (!a) cb_close(w, 0); break;
    case 7: if (c->edit) { SetFocus(c->edit); return 0; } c->focus = 1; InvalidateRect(h, NULL, 0); command(w, 3); return 0;
    case 8: c->focus = 0; cb_close(w, 0); if (W(h) == w) { InvalidateRect(h, NULL, 0); if (!c->edit) command(w, 4); } return 0;
    case 0x111: if (b == c->edit) switch (a >> 16) { case 0x100: c->focus = 1; InvalidateRect(h, NULL, 0); command(w, 3); break; case 0x200: c->focus = 0; cb_close(w, 0); if (W(h) == w) command(w, 4); break; case 0x300: if (!(c->hot & 2)) command(w, 5); break; case 0x400: if (!(c->hot & 2)) command(w, 6); break; } return 0;
    case 0x8000 + 0x70: if (cb_type(w) == 1 && a == 1) { cb_text(w); command(w, 1); } else if (a == 2) command(w, 2); return 0;
    case 0x201: case 0x203: {
      Wnd *l = W(c->list); if (c->drop) { if (in_rect(&l->win, mouse.x, mouse.y)) { if (in_rect(&l->cli, mouse.x, mouse.y)) { int i = lb_at(l, mouse.x - l->cli.l, mouse.y - l->cli.t); if (i >= 0) lb_pick(l, i, 0); c->hot |= 8; } else { ReleaseCapture(); track_scroll(l, 1, mouse); if (W(h) == w && c->drop) SetCapture(h); } } else cb_close(w, 0); return 0; }
      SetFocus(c->edit ? c->edit : h); if (W(h) != w) return 0; Rect r = cb_btn(w); if (!c->edit || in_rect(&r, LO(b), HI(b))) cb_open(w); return 0; }
    case 0x200: if (c->drop) { Wnd *l = W(c->list); if (in_rect(&l->cli, mouse.x, mouse.y)) SendMessageW(c->list, 0x200, a, PACK(mouse.x - l->cli.l, mouse.y - l->cli.t)); } return 0;
    case 0x202: if (c->drop) { Wnd *l = W(c->list); if (in_rect(&l->cli, mouse.x, mouse.y) && LB(l)->cur >= 0) cb_close(w, 1); } return 0;
    case 0x20a: if (c->drop) return SendMessageW(c->list, m, a, b); { int d = HI(a) > 0 ? -1 : 1, i = SendMessageW(c->list, 0x188, 0, 0) + d; if (c->focus && i >= 0 && i < LB(W(c->list))->n) { SendMessageW(c->list, 0x186, i, 0); cb_text(w); command(w, 1); } } return 0;
    case 0x104: if (a == 0x28 || a == 0x26) { if (c->drop) cb_close(w, 1); else cb_open(w); return 0; } break;
    case 0x100: {
      if (a == 13 || a == 27) { cb_close(w, a == 13); return 0; } if (a == 0x73) { if (c->drop) cb_close(w, 1); else cb_open(w); return 0; }
      int o = SendMessageW(c->list, 0x188, 0, 0); LB(W(c->list))->combo = 1; SendMessageW(c->list, m, a, b); if (o != (int)SendMessageW(c->list, 0x188, 0, 0) && !c->drop) { cb_text(w); command(w, 9); if (W(h) == w) command(w, 1); } return 0; }
    case 0x102: if (!c->edit) { int o = SendMessageW(c->list, 0x188, 0, 0); SendMessageW(c->list, m, a, b); if (o != (int)SendMessageW(c->list, 0x188, 0, 0) && !c->drop) { cb_text(w); command(w, 1); } } return 0;
    case 0xc: if (c->edit) return SetWindowTextW(c->edit, (wch *)b); return 0;
    case 0xd: if (c->edit) return SendMessageW(c->edit, m, a, b); { int i = SendMessageW(c->list, 0x188, 0, 0); if (i < 0 || !has_str(W(c->list))) { if (a) *(wch *)b = 0; return 0; } put_text((wch *)b, LB(W(c->list))->v[i].t, a); return lenw((wch *)b); }
    case 0xe: if (c->edit) return SendMessageW(c->edit, m, a, b); { int i = SendMessageW(c->list, 0x188, 0, 0); return i < 0 || !has_str(W(c->list)) ? 0 : lenw(LB(W(c->list))->v[i].t); }
    case 0x300: case 0x301: case 0x302: case 0x303: case 0x304: return c->edit ? SendMessageW(c->edit, m, a, b) : 0;
    case 0x133: case 0x134: return SendMessageW(w->parent->h, m, a, b);
    // CB_
    case 0x140: return c->edit ? SendMessageW(c->edit, 0xb0, a, b) : (u32)-1; case 0x141: return c->edit ? SendMessageW(c->edit, 0xc5, a, b), 1 : 1; case 0x142: return c->edit ? SendMessageW(c->edit, 0xb1, LO(b), HI(b)), 1 : (u32)-1;
    case 0x143: return SendMessageW(c->list, 0x180, a, b); case 0x144: { u32 r = SendMessageW(c->list, 0x182, a, b); InvalidateRect(h, NULL, 0); return r; } case 0x146: return SendMessageW(c->list, 0x18b, 0, 0); case 0x147: return SendMessageW(c->list, 0x188, 0, 0); case 0x148: return SendMessageW(c->list, 0x189, a, b); case 0x149: return SendMessageW(c->list, 0x18a, a, b); case 0x14a: return SendMessageW(c->list, 0x181, a, b);
    case 0x14b: SendMessageW(c->list, 0x184, 0, 0); if (c->edit) { c->hot |= 2; SetWindowTextW(c->edit, L""); c->hot &= ~2; } InvalidateRect(h, NULL, 0); return 0;
    case 0x14c: return SendMessageW(c->list, 0x18f, a, b); case 0x158: return SendMessageW(c->list, 0x1a2, a, b); case 0x14d: { u32 r = SendMessageW(c->list, 0x18c, a, b); if ((int)r >= 0) cb_text(w); return r; }
    case 0x14e: { u32 r = SendMessageW(c->list, 0x186, a, 0); if ((int)a == -1 && c->edit) SetWindowTextW(c->edit, L""); cb_text(w); return r; }
    case 0x14f: if (a) cb_open(w); else cb_close(w, 0); return 1; case 0x157: return c->drop;
    case 0x150: return SendMessageW(c->list, 0x199, a, 0); case 0x151: return SendMessageW(c->list, 0x19a, a, b); case 0x152: { Wnd *l = W(c->list); *(Rect *)b = c->drop ? l->win : (Rect){w->win.l, w->win.t, w->win.r, w->win.t + c->droph}; return 1; }
    case 0x153: if ((int)a == -1) { c->h = b + 8; c->hot |= 4; cb_layout(w); } else SendMessageW(c->list, 0x1a0, a, b); return 0; case 0x154: return (int)a == -1 ? c->h - 6 : SendMessageW(c->list, 0x1a1, a, 0); case 0x155: case 0x156: return m == 0x156 && 0;
    case 0x159: case 0x15a: return 0x409; case 0x15b: return SendMessageW(c->list, 0x18e, 0, 0); case 0x15c: return SendMessageW(c->list, 0x197, a, 0); case 0x15f: return MAX(c->dropw, w->win.r - w->win.l); case 0x160: c->dropw = a; return a; case 0x164: { u32 *p = (u32 *)b; Rect r = {0, 0, w->cli.r - w->cli.l - 18, c->h}, q = cb_btn(w); memcpy(p + 1, &r, 16); memcpy(p + 5, &q, 16); p[9] = 0; uptr *q2 = (uptr *)(p + 10); q2[0] = h; q2[1] = c->edit; q2[2] = c->list; return 1; }
  }
  return DefWindowProcW(h, m, a, b);
}
int API GetComboBoxInfo(u32 h, u32 *p) { return SendMessageW(h, 0x164, 0, (u32)p); }
u32 API GetListBoxInfo(u32 h) { return 1; }
