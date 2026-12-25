// 글상자

typedef struct {
  wch *t; int n, cap;            // 글
  int *ln, nl, lcap;             // 줄이 시작하는 자리
  int a, b;                      // 고른 범위. b가 커서
  int top, left;                 // 맨 위 줄, 왼쪽으로 밀린 점
  int lh, dirty, limit, ro, pass, sized, focus, noredraw;
  Rect r; int ml, mr;
  wch *ut; int un, ua, ulen;     // 되돌리기: ua부터 ulen 글자를 ut(un 글자)로
  int typing, wantx;
  int *tabs, ntabs; void *brk; u32 hmem;
} Edit;
#define ED(w) (*(Edit **)(w)->extra)
static u32 g_handle(Wnd *w);
enum { ES_MULTI = 4, ES_UP = 8, ES_LOW = 16, ES_PASS = 32, ES_AV = 64, ES_AH = 128, ES_NOHIDE = 256, ES_RO = 0x800, ES_WANTRET = 0x1000, ES_NUM = 0x2000 };
static int multi(Wnd *w) { return w->style & ES_MULTI; }
static int wraps(Wnd *w) { return multi(w) && !(w->style & (ES_AH | S_H)); }
static u32 ed_dc(Wnd *w) { u32 dc = GetDC(w->h); SelectObject(dc, ctl_font(w)); return dc; }
/** 글 한 토막의 너비. 탭과 비밀번호 별표를 헤아린다 */
static int ed_w(Edit *e, u32 dc, const wch *s, int n, int x0) {
  if (e->pass) { wch c = e->pass; return n * width(dc, &c, 1); }
  int w = 0, st = 0; static int tabw; 
  for (int i = 0; i <= n; i++) if (i == n || s[i] == '\t') { w += width(dc, s + st, i - st); if (i < n) { int t = e->ntabs == 1 && e->tabs ? MAX(1, e->tabs[0] * 6 / 4) : 48; w = ((x0 + w) / t + 1) * t - x0; } st = i + 1; }
  return w;
}
static void put_line(Edit *e, int at) { if (e->nl == e->lcap) e->ln = resize(e->ln, (e->lcap = e->lcap * 2 + 64) * 4); e->ln[e->nl++] = at; }
static void layout(Wnd *w) {
  Edit *e = ED(w); u32 dc = ed_dc(w); int tm[15]; GetTextMetricsW(dc, tm); e->lh = tm[0];
  if (!e->sized) { Rect r; GetClientRect(w->h, &r); int b = w->style & S_BORDER || w->ex & E_CLIENT ? 1 : 0; r.l += e->ml + b; r.r -= e->mr + b; r.t += multi(w) ? b : MAX(0, multi(w) ? 0 : b); e->r = r; }
  e->nl = 0; put_line(e, 0);
  if (multi(w)) {
    int wd = MAX(8, e->r.r - e->r.l - 1), wr = wraps(w);
    for (int i = 0; i < e->n;) {
      int s = i; while (i < e->n && e->t[i] != '\n') i++;
      int end = i; if (wr) {
        int j = s, stop = end > s && e->t[end - 1] == '\r' ? end - 1 : end;
        while (j < stop) {
          int fit = 0; Pt z; int part = MIN(stop - j, 1024); GetTextExtentExPointW(dc, e->t + j, part, wd, &fit, NULL, &z);
          int has = 0; for (int q = j; q < j + part && q < j + fit + 1; q++) has |= e->t[q] == '\t';
          if (has) { fit = 0; int lo = 0, hi = part; while (lo < hi) { int m = (lo + hi + 1) / 2; if (ed_w(e, dc, e->t + j, m, 0) <= wd) lo = m; else hi = m - 1; } fit = lo; }
          if (fit >= stop - j) break;
          if (fit < 1) fit = 1;
          int k = fit; if (e->t[j + k] == ' ') { while (j + k < stop && e->t[j + k] == ' ') k++; } else { while (k > 0 && e->t[j + k - 1] != ' ' && e->t[j + k - 1] != '\t' && e->t[j + k - 1] < 0x1100) k--; if (!k) k = fit; }
          j += k; if (j < stop) put_line(e, j); else break;
        }
      }
      if (i < e->n) { i++; put_line(e, i); }
    }
  }
  ReleaseDC(w->h, dc);
}
static int line_of(Edit *e, int p) { int lo = 0, hi = e->nl - 1; while (lo < hi) { int m = (lo + hi + 1) / 2; if (e->ln[m] <= p) lo = m; else hi = m - 1; } return lo; }
/** 줄 끝(줄바꿈 글자 앞) */
static int line_end(Edit *e, int l) { int z = l + 1 < e->nl ? e->ln[l + 1] : e->n; if (l + 1 < e->nl && z > e->ln[l] && e->t[z - 1] == '\n') { z--; if (z > e->ln[l] && e->t[z - 1] == '\r') z--; } return z; }
static int rows(Edit *e) { return MAX(1, (e->r.b - e->r.t) / MAX(1, e->lh)); }
static int line_x(Wnd *w, u32 dc, int l) { Edit *e = ED(w); int al = w->style & 3, x = e->r.l - e->left; if (!al) return x; int tw = ed_w(e, dc, e->t + e->ln[l], line_end(e, l) - e->ln[l], 0), room = e->r.r - e->r.l; return tw >= room ? x : al == 1 ? e->r.l + (room - tw) / 2 : e->r.r - tw - 1; }
static Pt pos_xy(Wnd *w, int p) { Edit *e = ED(w); u32 dc = ed_dc(w); int l = line_of(e, p); Pt q = {line_x(w, dc, l) + ed_w(e, dc, e->t + e->ln[l], MIN(p, line_end(e, l)) - e->ln[l], 0), e->r.t + (l - e->top) * e->lh}; ReleaseDC(w->h, dc); return q; }
static int xy_pos(Wnd *w, int x, int y) {
  Edit *e = ED(w); int l = multi(w) ? e->top + (y >= e->r.t ? (y - e->r.t) / MAX(1, e->lh) : -1 - (e->r.t - y) / MAX(1, e->lh)) : 0; l = MAX(0, MIN(l, e->nl - 1));
  u32 dc = ed_dc(w); int s = e->ln[l], z = line_end(e, l) - s, x0 = line_x(w, dc, l), lo = 0, hi = z; x -= x0;
  while (lo < hi) { int m = (lo + hi) / 2, a = ed_w(e, dc, e->t + s, m, 0), b = ed_w(e, dc, e->t + s, m + 1, 0); if (x < (a + b) / 2) hi = m; else lo = m + 1; }
  ReleaseDC(w->h, dc); return s + lo;
}
static void ed_bars(Wnd *w) {
  Edit *e = ED(w);
  if (w->style & S_V) { Scroll s = {sizeof s, 7 | 8, 0, MAX(0, e->nl - 1), rows(e), e->top}; set_scroll(w->h, 1, &s, 1); }
  if (w->style & S_H) { int mx = 0; u32 dc = ed_dc(w); int longest = 0; for (int i = 0; i < e->nl; i++) { int k = line_end(e, i) - e->ln[i]; if (k * 2 >= longest) { if (k > longest) longest = k; mx = MAX(mx, ed_w(e, dc, e->t + e->ln[i], k, 0)); } } ReleaseDC(w->h, dc); Scroll s = {sizeof s, 7 | 8, 0, mx + 8, MAX(1, e->r.r - e->r.l), e->left}; set_scroll(w->h, 0, &s, 1); }
}
static void ed_paint(Wnd *w, u32 dc) {
  Edit *e = ED(w); Rect r; GetClientRect(w->h, &r); u32 of = SelectObject(dc, ctl_font(w));
  int off = w->style & S_OFF; u32 br = SendMessageW(w->h, 0x1ffe, dc, 0); if (!br) br = ctl_brush(w, off || w->style & ES_RO ? 0x138 : 0x133, dc); u32 ink = off ? rgb(0x8b93a1) : GetTextColor(dc), bk = GetBkColor(dc);
  FillRect(dc, &r, br);
  if (w->style & S_BORDER && 0) box(dc, r, 0xaab1be);
  int s = SaveDC(dc); IntersectClipRect(dc, e->r.l - 1, e->r.t, e->r.r + 1, e->r.b); Rect clip_; GetClipBox(dc, &clip_);
  int a = MIN(e->a, e->b), b = MAX(e->a, e->b); if (!e->focus && !(w->style & ES_NOHIDE)) a = b = -1;
  SetBkMode(dc, 1);
  for (int l = e->top; l < e->nl; l++) {
    int y = e->r.t + (l - e->top) * e->lh; if (y >= e->r.b) break; if (y + e->lh <= clip_.t || y >= clip_.b) continue;
    int i = e->ln[l], z = line_end(e, l), x = line_x(w, dc, l), x0 = x;
    if (a < b && a <= z && b > z && l + 1 < e->nl) { int ex = x + ed_w(e, dc, e->t + i, z - i, 0); fill(dc, (Rect){ex, y, ex + 4, y + e->lh}, colors[13]); }
    while (i < z) {
      int sel = i >= a && i < b, j = sel ? MIN(b, z) : i < a ? MIN(a, z) : z;
      for (int k = i; k < j; k++) if (e->t[k] == '\t') { j = k == i ? k + 1 : k; break; }
      int ww = ed_w(e, dc, e->t + i, j - i, x - x0);
      if (x < e->r.r && x + ww > e->r.l) {
        if (sel) fill(dc, (Rect){x, y, x + ww, y + e->lh}, colors[13]);
        SetTextColor(dc, sel ? rgb(colors[14]) : ink);
        if (e->pass) { wch c = e->pass; int cw = width(dc, &c, 1); for (int k = i; k < j; k++) ExtTextOutW(dc, x + (k - i) * cw, y, 0, NULL, &c, 1, NULL); }
        else if (e->t[i] != '\t') { int n = j - i, skip = 0; if (n > 2000) n = 2000; ExtTextOutW(dc, x, y, 0, NULL, e->t + i, n, NULL); }
      }
      x += ww; i = j;
    }
  }
  RestoreDC(dc, s); SelectObject(dc, of);
}
static void ed_caret(Wnd *w) { Edit *e = ED(w); if (!e->focus) return; Pt p = pos_xy(w, e->b); if (p.y < e->r.t || p.y >= e->r.b) p.y = -100; SetCaretPos(MIN(p.x, e->r.r - 1), p.y); }
static void ed_redraw(Wnd *w) { if (!ED(w)->noredraw) InvalidateRect(w->h, NULL, 0); }
static void ed_top(Wnd *w, int top) { Edit *e = ED(w); top = MAX(0, MIN(top, e->nl - (wraps(w) || 1 ? MIN(rows(e), e->nl) : 1))); if (top == e->top) return; int d = e->top - top; e->top = top; if (d < rows(e) && d > -rows(e) && !e->noredraw) ScrollWindowEx(w->h, 0, d * e->lh, &e->r, &e->r, 0, NULL, 2); else ed_redraw(w); ed_bars(w); ed_caret(w); }
static void ed_see(Wnd *w) { // 커서가 보이게 민다
  Edit *e = ED(w);
  if (multi(w)) { int l = line_of(e, e->b), v = rows(e); if (l < e->top) ed_top(w, l); else if (l >= e->top + v) { int t = l - v + 1; if (t != e->top) { int d = e->top - t; e->top = t; if (d > -v && !e->noredraw) ScrollWindowEx(w->h, 0, d * e->lh, &e->r, &e->r, 0, NULL, 2); else ed_redraw(w); } } }
  if (!wraps(w)) { Pt p = pos_xy(w, e->b); int room = e->r.r - e->r.l, x = p.x, old = e->left; if (x < e->r.l) e->left = MAX(0, e->left - (e->r.l - x) - room / 4); else if (x > e->r.r - 1) e->left += x - e->r.r + 1 + (multi(w) ? room / 4 : 0); if (old != e->left) ed_redraw(w); }
  ed_caret(w);
}
static void ed_sel(Wnd *w, int a, int b) { Edit *e = ED(w); int oa = e->a, ob = e->b; e->a = a; e->b = b; e->typing = 0; if ((oa != ob || a != b) && (oa != a || ob != b)) { int lo = line_of(e, MIN(MIN(oa, ob), MIN(a, b))), hi = line_of(e, MAX(MAX(oa, ob), MAX(a, b))); if (oa == a && oa != ob) { lo = line_of(e, MIN(ob, b)); hi = line_of(e, MAX(ob, b)); } Rect r = {0, e->r.t + (lo - e->top) * e->lh, 9999, e->r.t + (hi - e->top + 1) * e->lh}; if (!e->noredraw) InvalidateRect(w->h, &r, 0); } }
/** 고른 곳을 s로 바꾼다. how 1: 되돌리기에 적는다, 2: 부모에게 알린다 */
static void ed_put(Wnd *w, const wch *s, int n, int how) {
  Edit *e = ED(w); int a = MIN(e->a, e->b), b = MAX(e->a, e->b), len = b - a; u32 h = w->h;
  if (e->limit && how & 2 && e->n - len + n > e->limit) { n = MAX(0, e->limit - e->n + len); command(w, 0x501); if (W(h) != w) return; if (!n && !len) return; }
  if (!n && !len) return;
  if (how & 1) {
    if (e->typing && !len && n == 1 && a == e->ua + e->ulen) e->ulen++;
    else { release(e->ut); e->ut = alloc(2 * len + 2); memcpy(e->ut, e->t + a, 2 * len); e->un = len; e->ua = a; e->ulen = n; }
    e->typing = n == 1;
  } else { e->un = e->ulen = 0; e->typing = 0; }
  int keep = e->typing;
  if (e->n - len + n + 1 > e->cap) { e->cap = (e->n - len + n) * 3 / 2 + 64; e->t = resize(e->t, 2 * e->cap); }
  int ol = line_of(e, a), nl0 = e->nl, simple = !multi(w) ? 0 : 1; for (int i = a; i < b && simple; i++) if (e->t[i] == '\n') simple = 0; for (int i = 0; i < n && simple; i++) if (s[i] == '\n' || s[i] == '\r') simple = 0;
  memmove(e->t + a + n, e->t + b, 2 * (e->n - b)); memcpy(e->t + a, s, 2 * n); e->n += n - len; e->t[e->n] = 0;
  for (int i = 0; i < n && w->style & (ES_UP | ES_LOW); i++) { wch *c = e->t + a + i; if (w->style & ES_LOW) *c = low(*c); else if (*c >= 'a' && *c <= 'z') *c -= 32; }
  e->a = e->b = a + n; e->dirty = 1;
  if (simple && !wraps(w)) { for (int i = ol + 1; i < e->nl; i++) e->ln[i] += n - len; } else layout(w);
  e->typing = keep;
  if (how & 2) { command(w, 0x400); if (W(h) != w) return; }
  if (!e->noredraw) { if (multi(w) && e->nl == nl0) { Rect r = {0, e->r.t + (ol - 1 - e->top) * e->lh, 9999, wraps(w) ? e->r.b : e->r.t + (ol + 1 - e->top) * e->lh}; InvalidateRect(h, &r, 0); } else ed_redraw(w); }
  if (e->top > e->nl - 1) e->top = MAX(0, e->nl - 1);
  if (e->nl != nl0 || w->style & S_H) ed_bars(w);
  if (how & 2) { command(w, 0x300); if (W(h) != w) return; }
  ed_see(w);
}
static void ed_undo(Wnd *w) { Edit *e = ED(w); if (!e->un && !e->ulen) return; wch *t = e->ut; int n = e->un, a = e->ua; e->a = a; e->b = MIN(e->n, a + e->ulen); e->ut = NULL; e->typing = 0; ed_put(w, t ? t : L"", n, 3); e->a = a; e->b = a + n; e->typing = 0; ed_redraw(w); release(t); ed_see(w); }
static void ed_copy(Wnd *w) { Edit *e = ED(w); int a = MIN(e->a, e->b), n = MAX(e->a, e->b) - a; if (!n || e->pass) return; void *g = GlobalAlloc(2, 2 * n + 2); wch *p = GlobalLock(g); memcpy(p, e->t + a, 2 * n); p[n] = 0; GlobalUnlock(g); if (OpenClipboard(w->h)) { EmptyClipboard(); SetClipboardData(13, (u32)g); CloseClipboard(); } }
static void ed_paste(Wnd *w) { if (!OpenClipboard(w->h)) return; u32 g = GetClipboardData(13); if (g) { wch *p = GlobalLock((void *)g); int n = lenw(p); if (!multi(w)) for (int i = 0; i < n; i++) if (p[i] == '\r' || p[i] == '\n') n = i; ed_put(w, p, n, 3); GlobalUnlock((void *)g); } CloseClipboard(); }
static int word_left(Edit *e, int p) { while (p > 0 && e->t[p - 1] <= ' ') p--; while (p > 0 && e->t[p - 1] > ' ') p--; return p; }
static int word_right(Edit *e, int p) { while (p < e->n && e->t[p] > ' ') p++; while (p < e->n && e->t[p] <= ' ') p++; return p; }
static void ed_move(Wnd *w, int p, int sh) { Edit *e = ED(w); ed_sel(w, sh ? e->a : p, p); ed_see(w); }
static void ed_key(Wnd *w, u32 k) {
  Edit *e = ED(w); int sh = keys[16] >> 7, ct = keys[17] >> 7, p = e->b, l = line_of(e, p), keep = 0; int ro = w->style & ES_RO;
  switch (k) {
    case 0x25: if (!sh && !ct && e->a != e->b) { ed_move(w, MIN(e->a, e->b), 0); break; } if (ct) p = word_left(e, p); else if (p) { p--; if (p && e->t[p] == '\n' && e->t[p - 1] == '\r') p--; } ed_move(w, p, sh); break;
    case 0x27: if (!sh && !ct && e->a != e->b) { ed_move(w, MAX(e->a, e->b), 0); break; } if (ct) p = word_right(e, p); else if (p < e->n) { if (e->t[p] == '\r' && p + 1 < e->n && e->t[p + 1] == '\n') p++; p++; } ed_move(w, p, sh); break;
    case 0x26: case 0x28: case 0x21: case 0x22: {
      if (!multi(w)) { if (k == 0x26 || k == 0x28) ed_key(w, k == 0x26 ? 0x25 : 0x27); return; }
      int d = k == 0x26 ? -1 : k == 0x28 ? 1 : k == 0x21 ? -rows(e) : rows(e); if (e->wantx < 0) e->wantx = pos_xy(w, p).x; int to = MAX(0, MIN(l + d, e->nl - 1)); if (k == 0x21 || k == 0x22) ed_top(w, e->top + d);
      p = xy_pos(w, e->wantx, e->r.t + (to - e->top) * e->lh); ed_move(w, p, sh); keep = 1; break; }
    case 0x24: ed_move(w, ct ? 0 : e->ln[l], sh); break;
    case 0x23: ed_move(w, ct ? e->n : line_end(e, l), sh); break;
    case 0x2e: if (ro) break; if (sh) { if (e->a != e->b) { ed_copy(w); ed_put(w, NULL, 0, 3); } break; } if (e->a == e->b) { if (p >= e->n) break; e->b = ct ? word_right(e, p) : e->t[p] == '\r' && p + 1 < e->n && e->t[p + 1] == '\n' ? p + 2 : p + 1; } ed_put(w, NULL, 0, 3); break;
    case 0x2d: if (ct) ed_copy(w); else if (sh && !ro) ed_paste(w); break;
    case 'A': if (ct) { ed_sel(w, 0, e->n); ed_caret(w); } break;
    case 13: if (!multi(w) || !(w->style & ES_WANTRET)) { if (D(w->parent)) { } } break;
  }
  if (!keep) e->wantx = -1;
}
static void ed_char(Wnd *w, u32 c) {
  Edit *e = ED(w); int ro = w->style & ES_RO;
  switch (c) {
    case 3: ed_copy(w); return; case 22: if (!ro) ed_paste(w); return; case 24: if (!ro) { ed_copy(w); ed_put(w, NULL, 0, 3); } return; case 26: if (!ro) ed_undo(w); return; case 1: return;
    case 8: if (ro) return; if (e->a == e->b) { if (!e->b) return; e->a = e->b - (e->b > 1 && e->t[e->b - 1] == '\n' && e->t[e->b - 2] == '\r' ? 2 : 1); } ed_put(w, NULL, 0, 3); return;
    case 13: case 10: if (!multi(w) || ro) return; ed_put(w, L"\r\n", 2, 3); return;
    case 9: if (!multi(w)) return;
  }
  if (c < 32 && c != 9 || c == 127) return;
  if (ro || w->style & ES_NUM && !(c >= '0' && c <= '9')) { MessageBeep(0); return; }
  wch t = c; ed_put(w, &t, 1, 3);
}
static void ed_scroll(Wnd *w, int v, u32 a) {
  Edit *e = ED(w); int c = LO(a);
  if (v) { int t = e->top, p = rows(e); switch (c) { case 0: t--; break; case 1: t++; break; case 2: t -= p; break; case 3: t += p; break; case 4: case 5: { Scroll s = {sizeof s, 16}; GetScrollInfo(w->h, 1, &s); t = c == 5 ? s.track : HI(a); break; } case 6: t = 0; break; case 7: t = e->nl; break; default: return; } ed_top(w, t); command(w, 0x602); }
  else { int x = e->left, p = e->r.r - e->r.l; switch (c) { case 0: x -= 12; break; case 1: x += 12; break; case 2: x -= p; break; case 3: x += p; break; case 4: case 5: x = HI(a) & 0xffff; break; case 6: x = 0; break; default: return; } Scroll s = {sizeof s, 3}; GetScrollInfo(w->h, 0, &s); x = MAX(0, MIN(x, s.max - (int)s.page + 1)); if (x != e->left) { e->left = x; ed_redraw(w); ed_bars(w); ed_caret(w); command(w, 0x601); } }
}
static u32 ed_set(Wnd *w, const wch *s) { Edit *e = ED(w); int d = 0; u32 h = w->h; if (!s) s = L""; e->a = 0; e->b = e->n; e->top = e->left = 0; int lim = e->limit; e->limit = 0; int n = lenw(s); if (!multi(w)) for (int i = 0; i < n; i++) if (s[i] == '\r' || s[i] == '\n') n = i; if (n || e->n) { ed_put(w, s, n, multi(w) ? 0 : 2); if (W(h) != w) return 1; } e = ED(w); e->limit = lim; if (e->limit && e->limit < e->n) e->limit = e->n; e->a = e->b = 0; e->dirty = 0; e->un = e->ulen = 0; e->left = 0; e->top = 0; ed_redraw(w); ed_bars(w); ed_caret(w); return 1; }
static u32 STD edit_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0; Edit *e = ED(w);
  if (!e && m != 0x81) return DefWindowProcW(h, m, a, b);
  switch (m) {
    case 0x81: { e = ED(w) = alloc(sizeof *e); e->cap = 64; e->t = alloc(128); e->limit = multi(w) ? 0x7ffffffe : 30000; e->wantx = -1; if (w->style & ES_PASS) e->pass = 0x25cf; DefWindowProcW(h, m, a, b); if (w->style & S_BORDER && !(w->ex & E_CLIENT)) ; return 1; }
    case 1: layout(w); if (((Create *)b)->name && *(u16 *)((Create *)b)->name) { e->noredraw = 1; ED(w)->a = 0; const wch *s = ((Create *)b)->name; if (*s != 0xffff) { int lim = e->limit; e->limit = 0; ed_put(w, s, lenw(s), 0); e->limit = lim; } e->a = e->b = 0; e->dirty = 0; e->left = e->top = 0; e->noredraw = 0; } ed_bars(w); return 0;
    case 0x82: release(e->t); release(e->ln); release(e->ut); release(e->tabs); release(e); ED(w) = NULL; break;
    case 0x87: { u32 r = 0x89; if (multi(w)) { r |= 1 | 0; if (b && ((Msg *)b)->m == 0x100 && ((Msg *)b)->w == 13 && !(D(w->parent) && !(w->style & ES_WANTRET) && !(keys[17] & 0x80))) r |= 4; else if (b && ((Msg *)b)->m == 0x100 && ((Msg *)b)->w == 9 && !D(w->parent)) r |= 2; else if (!b) r |= 4; if (b && ((Msg *)b)->m == 0x102 && (((Msg *)b)->w == 13)) r |= 4; } return r; }
    case 0xf: case 0x318: { Paint p; if (m == 0xf) BeginPaint(h, &p); else p.hdc = a; ed_paint(w, p.hdc); if (m == 0xf) EndPaint(h, &p); return 0; }
    case 0x14: return 1;
    case 0xb: e->noredraw = !a; if (a) InvalidateRect(h, NULL, 1); return 0;
    case 5: layout(w); if (e->top) e->top = MAX(0, MIN(e->top, e->nl - 1)); ed_bars(w); ed_redraw(w); ed_caret(w); return 0;
    case 0x30: w->font = a; layout(w); ed_bars(w); if (e->focus) { DestroyCaret(); CreateCaret(h, 0, 1, e->lh); ShowCaret(h); ed_caret(w); } if (b) ed_redraw(w); return 0;
    case 0xa: ed_redraw(w); return 0;
    case 7: e->focus = 1; CreateCaret(h, 0, 1, e->lh); ed_caret(w); ShowCaret(h); if (e->a != e->b) ed_redraw(w); command(w, 0x100); return 0;
    case 8: e->focus = 0; DestroyCaret(); if (e->a != e->b) ed_redraw(w); command(w, 0x200); return 0;
    case 0xc: return ed_set(w, (wch *)b);
    case 0xd: { int n = MIN(e->n, (int)a - 1); if ((int)a <= 0) return 0; memcpy((void *)b, e->t, 2 * n); ((wch *)b)[n] = 0; return n; }
    case 0xe: return e->n;
    case 0x100: ed_key(w, a); return 0;
    case 0x102: if (a == 13 && !multi(w)) return 0; ed_char(w, a); return 0;
    case 0x201: SetFocus(h); if (W(h) != w) return 0; SetCapture(h); ed_move(w, xy_pos(w, LO(b), HI(b)), a & 4); e->wantx = -1; add_timer(h, 0xfffd, 50, 0, 1); return 0;
    case 0x200: if (GetCapture() == h) ed_move(w, xy_pos(w, LO(b), HI(b)), 1); return 0;
    case 0x118: if (GetCapture() == h) { Pt p = {mouse.x - w->cli.l, mouse.y - w->cli.t}; if (!in_rect(&e->r, p.x, p.y)) ed_move(w, xy_pos(w, p.x, p.y), 1); } return 0;
    case 0x202: if (GetCapture() == h) { ReleaseCapture(); kill(h, 0xfffd, 1); } return 0;
    case 0x203: { int p = xy_pos(w, LO(b), HI(b)), l = p, r = p; while (l > 0 && e->t[l - 1] > ' ') l--; while (r < e->n && e->t[r] > ' ') r++; ed_sel(w, l, r); ed_caret(w); return 0; }
    case 0x20a: if (multi(w)) { ed_top(w, e->top - HI(a) * 3 / 120); return 0; } break;
    case 0x114: ed_scroll(w, 0, a); return 0; case 0x115: ed_scroll(w, 1, a); return 0;
    case 0x7b: { u32 k = CreatePopupMenu(); int s = e->a != e->b, ro = w->style & ES_RO; AppendMenuW(k, !ro && (e->un || e->ulen) ? 0 : 1, 0x304, L"&Undo"); AppendMenuW(k, 0x800, 0, NULL); AppendMenuW(k, s && !ro ? 0 : 1, 0x300, L"Cu&t"); AppendMenuW(k, s ? 0 : 1, 0x301, L"&Copy"); AppendMenuW(k, !ro && IsClipboardFormatAvailable(13) ? 0 : 1, 0x302, L"&Paste"); AppendMenuW(k, s && !ro ? 0 : 1, 0x303, L"&Delete"); AppendMenuW(k, 0x800, 0, NULL); AppendMenuW(k, 0, 0xb1, L"Select &All"); int c = TrackPopupMenu(k, 0x180, b == TOPMOST ? w->cli.l : LO(b), b == TOPMOST ? w->cli.t : HI(b), 0, h, NULL); DestroyMenu(k); if (c) SendMessageW(h, c, 0, c == 0xb1 ? -1 : 0); return 0; }
    case 0x300: if (!(w->style & ES_RO)) { ed_copy(w); ed_put(w, NULL, 0, 3); } return 0; case 0x301: ed_copy(w); return 0; case 0x302: if (!(w->style & ES_RO)) ed_paste(w); return 0; case 0x303: if (!(w->style & ES_RO)) ed_put(w, NULL, 0, 3); return 0;
    case 0x304: case 0xc7: ed_undo(w); return 1;
    case 0xb0: { int s = MIN(e->a, e->b), z = MAX(e->a, e->b); if (a) *(int *)a = s; if (b) *(int *)b = z; return s > 0xffff || z > 0xffff ? (u32)-1 : PACK(s, z); }
    case 0xb1: { int s = a, z = b; if (s == -1) { s = z = e->b; } else { if (z < 0 || z > e->n) z = e->n; s = MIN(MAX(s, 0), e->n); } ed_sel(w, s, z); e->wantx = -1; ed_caret(w); if (!multi(w)) ; return 0; }
    case 0xb2: case 0xd4 + 0x1000: { Rect *r = (Rect *)b; *r = e->r; return 0; }
    case 0xb3: case 0xb4: if (multi(w)) { if (b) { e->r = *(Rect *)b; e->sized = 1; } else e->sized = 0; layout(w); if (m == 0xb3) ed_redraw(w); } return 0;
    case 0xb5: ed_scroll(w, 1, a); return 0x10000;
    case 0xb6: if (multi(w)) { ed_top(w, e->top + (int)b); return 1; } return 0;
    case 0xb7: ed_see(w); return 0;
    case 0xb8: return e->dirty; case 0xb9: e->dirty = a != 0; return 0;
    case 0xba: return e->nl;
    case 0xbb: { int l = a == TOPMOST ? line_of(e, e->b) : (int)a; return l < e->nl ? e->ln[l] : (u32)-1; }
    case 0xbc: { wch *p = GlobalLock((void *)a); if (p) { e->noredraw = 1; ed_set(w, p); e->noredraw = 0; ed_redraw(w); GlobalUnlock((void *)a); } if (e->hmem != a) { GlobalFree((void *)e->hmem); e->hmem = a; } return 0; }
    case 0xbd: return g_handle(w);
    case 0xbe: return e->top;
    case 0xc1: { if (a == TOPMOST) { int s = MIN(e->a, e->b), z = MAX(e->a, e->b), l1 = line_of(e, s), l2 = line_of(e, z); return s - e->ln[l1] + line_end(e, l2) - z; } if ((int)a > e->n) return 0; int l = line_of(e, a); return line_end(e, l) - e->ln[l]; }
    case 0xc2: e->typing = 0; { int before = e->limit; ed_put(w, b ? (wch *)b : L"", b ? lenw((wch *)b) : 0, a ? 3 : 2); } return 0;
    case 0xc4: { int cap = *(u16 *)b; if (!multi(w)) a = 0; if ((int)a >= e->nl) return 0; int n = MIN(cap, line_end(e, a) - e->ln[a]); memcpy((void *)b, e->t + e->ln[a], 2 * n); if (n < cap) ((wch *)b)[n] = 0; return n; }
    case 0xc5: e->limit = a ? MIN(a, 0x7ffffffe) : multi(w) ? 0x7ffffffe : 0x7ffffffe; return 0; case 0xd5: return e->limit;
    case 0xc6: return e->un || e->ulen;
    case 0xc8: return 0; case 0xc9: return line_of(e, a == TOPMOST ? MIN(e->a, e->b) : MIN((int)a, e->n));
    case 0xcb: release(e->tabs); e->tabs = NULL; e->ntabs = a; if (a) { e->tabs = alloc(4 * a); memcpy(e->tabs, (void *)b, 4 * a); } layout(w); return 1;
    case 0xcc: e->pass = a; if (a) w->style |= ES_PASS; else w->style &= ~ES_PASS; ed_redraw(w); return 0; case 0xd2: return e->pass;
    case 0xcd: e->un = e->ulen = 0; return 0; case 0xce: return e->top;
    case 0xcf: if (a) w->style |= ES_RO; else w->style &= ~ES_RO; ed_redraw(w); return 1;
    case 0xd3: if (a & 1) e->ml = LO(b) == -1 ? 2 : LO(b); if (a & 2) e->mr = HI(b) == -1 ? 2 : HI(b); layout(w); ed_redraw(w); return 0; case 0xd4: return PACK(e->ml, e->mr);
    case 0xd6: { if (multi(w) && a > (u32)e->n) return -1; Pt p = pos_xy(w, MIN((int)a, e->n)); return PACK(p.x, p.y); }
    case 0xd7: { int p = xy_pos(w, LO(b), HI(b)); return PACK(p, line_of(e, p)); }
    case 0x20: if (LO(b) == 1) { SetCursor(LoadCursorW(0, (wch *)32513)); return 1; } break;
  }
  return DefWindowProcW(h, m, a, b);
}
/** 글이 담긴 메모리를 달라고 하면 사본을 하나 두고 그것을 준다 */
static u32 g_handle(Wnd *w) { Edit *e = ED(w); if (e->hmem) GlobalFree((void *)e->hmem); e->hmem = (u32)GlobalAlloc(0x42, 2 * e->n + 2); memcpy(GlobalLock((void *)e->hmem), e->t, 2 * e->n); GlobalUnlock((void *)e->hmem); return e->hmem; }
