// 메뉴 막대와 펼침 메뉴

typedef struct { u32 type, state, id, sub, on, off, data, bmp; wch *text; Rect r; int tab; } Mi;
typedef struct { u32 magic; int n, cap; Mi *v; u32 owner, style, data, brush; int w, h, top; } Menu;
#define MENU 0x554e454d
enum { MF_GRAY = 1, MF_OFF = 2, MF_BMP = 4, MF_CHECK = 8, MF_POP = 0x10, MF_BARBREAK = 0x20, MF_BREAK = 0x40, MF_HOT = 0x80, MF_DRAW = 0x100, MF_RADIO = 0x200, MF_POS = 0x400, MF_SEP = 0x800, MF_DEF = 0x1000, MF_RIGHT = 0x4000 };
static Menu *M(u32 h) { return h > 0x20000 && !(h & 3) && ((Menu *)h)->magic == MENU ? (Menu *)h : NULL; }
#define MNU(m, h, bad) Menu *m = M(h); if (!m) { SetLastError(1401); return bad; }
static int is_sep(const Mi *i) { return i->type & MF_SEP; }
u32 API CreateMenu(void) { Menu *m = alloc(sizeof *m); m->magic = MENU; return (u32)m; }
u32 API CreatePopupMenu(void) { return CreateMenu(); }
int API IsMenu(u32 h) { return M(h) != NULL; }
static void item_free(Mi *i, int deep) { release(i->text); if (deep && i->sub) menu_free(i->sub); }
static void menu_free(u32 h) { Menu *m = M(h); if (!m) return; for (int i = 0; i < m->n; i++) item_free(&m->v[i], 1); release(m->v); m->magic = 0; release(m); }
int API DestroyMenu(u32 h) { if (!M(h)) return 0; menu_free(h); return 1; }
/** 번호나 자리로 칸을 찾는다. 번호는 아래 메뉴까지 뒤진다 */
static Mi *find_item(u32 *h, u32 id, int pos, int *at) {
  Menu *m = M(*h); if (!m) return NULL;
  if (pos) { if ((int)id >= m->n || (int)id < 0) return NULL; if (at) *at = id; return &m->v[id]; }
  for (int i = 0; i < m->n; i++) if (m->v[i].id == id && !m->v[i].sub && !is_sep(&m->v[i])) { if (at) *at = i; return &m->v[i]; }
  for (int i = 0; i < m->n; i++) if (m->v[i].sub) { u32 s = m->v[i].sub; Mi *r = find_item(&s, id, 0, at); if (r) { *h = s; return r; } }
  for (int i = 0; i < m->n; i++) if (m->v[i].id == id) { if (at) *at = i; return &m->v[i]; }
  return NULL;
}
static Mi *new_item(Menu *m, int at) { if (at < 0 || at > m->n) at = m->n; if (m->n == m->cap) m->v = resize(m->v, (m->cap += 16) * sizeof(Mi)); memmove(m->v + at + 1, m->v + at, (m->n - at) * sizeof(Mi)); m->n++; memset(&m->v[at], 0, sizeof(Mi)); m->w = 0; return &m->v[at]; }
static void fill_item(Mi *i, u32 f, u32 id, const wch *t, int wide_) {
  i->type = f & (MF_SEP | MF_BMP | MF_DRAW | MF_BARBREAK | MF_BREAK | MF_RIGHT); i->state = f & (MF_GRAY | MF_OFF | MF_CHECK | MF_DEF | MF_HOT);
  if (f & MF_POP) { i->sub = id; i->id = id; } else i->id = id;
  if (f & MF_BMP) i->bmp = (u32)t; else if (f & MF_DRAW) i->data = (u32)t; else if (!(f & MF_SEP) && t) i->text = wide_ ? copy_of(t) : wide((char *)t); else if (!t && !(f & MF_SEP)) i->type |= MF_SEP;
}
static int add_item(u32 h, u32 at, u32 f, u32 id, const wch *t, int w) { MNU(m, h, 0); int p = -1; if (at != TOPMOST) { u32 k = h; Mi *i = find_item(&k, at, f & MF_POS, &p); if (!i) p = -1; else m = M(k); } fill_item(new_item(m, p), f, id, t, w); return 1; }
int API AppendMenuW(u32 h, u32 f, u32 id, const wch *t) { return add_item(h, TOPMOST, f, id, t, 1); }
int API AppendMenuA(u32 h, u32 f, u32 id, const char *t) { return add_item(h, TOPMOST, f, id, (wch *)t, 0); }
int API InsertMenuW(u32 h, u32 at, u32 f, u32 id, const wch *t) { return add_item(h, at, f, id, t, 1); }
int API InsertMenuA(u32 h, u32 at, u32 f, u32 id, const char *t) { return add_item(h, at, f, id, (wch *)t, 0); }
static int modify(u32 h, u32 at, u32 f, u32 id, const wch *t, int w) { Mi *i = find_item(&h, at, f & MF_POS, NULL); if (!i) return 0; u32 old = i->sub; release(i->text); memset(i, 0, sizeof *i); fill_item(i, f, id, t, w); if (!(f & MF_POP)) i->sub = old; else if (old && old != i->sub) menu_free(old); /* 아래로 펼쳐지는 메뉴는 새것을 줄 때만 바뀐다 */ M(h)->w = 0; return 1; }
int API ModifyMenuW(u32 h, u32 at, u32 f, u32 id, const wch *t) { return modify(h, at, f, id, t, 1); }
int API ModifyMenuA(u32 h, u32 at, u32 f, u32 id, const char *t) { return modify(h, at, f, id, (wch *)t, 0); }
static int remove_item(u32 h, u32 id, u32 f, int deep) { int at; Mi *i = find_item(&h, id, f & MF_POS, &at); if (!i) return 0; item_free(i, deep); Menu *m = M(h); m->n--; memmove(m->v + at, m->v + at + 1, (m->n - at) * sizeof(Mi)); m->w = 0; return 1; }
int API RemoveMenu(u32 h, u32 id, u32 f) { return remove_item(h, id, f, 0); }
int API DeleteMenu(u32 h, u32 id, u32 f) { return remove_item(h, id, f, 1); }
int API GetMenuItemCount(u32 h) { MNU(m, h, -1); return m->n; }
u32 API GetMenuItemID(u32 h, int i) { MNU(m, h, -1); return (u32)i < (u32)m->n && !m->v[i].sub ? m->v[i].id : TOPMOST; }
u32 API GetSubMenu(u32 h, int i) { MNU(m, h, 0); return (u32)i < (u32)m->n ? m->v[i].sub : 0; }
u32 API GetMenuState(u32 h, u32 id, u32 f) { Mi *i = find_item(&h, id, f & MF_POS, NULL); if (!i) return TOPMOST; u32 s = i->state & 0xffb | i->type & (MF_SEP | MF_BMP | MF_DRAW | MF_BREAK | MF_BARBREAK); return i->sub ? (s & 0xff) | MF_POP | M(i->sub)->n << 8 : s; }
u32 API EnableMenuItem(u32 h, u32 id, u32 f) { Mi *i = find_item(&h, id, f & MF_POS, NULL); if (!i) return TOPMOST; u32 o = i->state & 3; i->state = i->state & ~3 | f & 3; return o; }
u32 API CheckMenuItem(u32 h, u32 id, u32 f) { Mi *i = find_item(&h, id, f & MF_POS, NULL); if (!i) return TOPMOST; u32 o = i->state & 8; i->state = i->state & ~8 | f & 8; return o; }
int API CheckMenuRadioItem(u32 h, u32 a, u32 b, u32 c, u32 f) { int n = 0; for (u32 k = a; k <= b; k++) { u32 g = h; Mi *i = find_item(&g, k, f & MF_POS, NULL); if (!i) continue; if (k == c) { i->type |= MF_RADIO; i->state |= 8; n = 1; } else i->state &= ~8; } return n; }
int API HiliteMenuItem(u32 h, u32 m, u32 id, u32 f) { return 1; }
int API SetMenuDefaultItem(u32 h, u32 id, u32 pos) { MNU(m, h, 0); for (int i = 0; i < m->n; i++) m->v[i].state &= ~MF_DEF; if (id == TOPMOST) return 1; Mi *i = find_item(&h, id, pos, NULL); if (!i) return 0; i->state |= MF_DEF; return 1; }
u32 API GetMenuDefaultItem(u32 h, u32 pos, u32 f) { MNU(m, h, -1); for (int i = 0; i < m->n; i++) if (m->v[i].state & MF_DEF) return pos ? i : m->v[i].id; return TOPMOST; }
int API SetMenuItemBitmaps(u32 h, u32 id, u32 f, u32 off, u32 on) { Mi *i = find_item(&h, id, f & MF_POS, NULL); if (!i) return 0; i->off = off; i->on = on; return 1; }
int API GetMenuStringW(u32 h, u32 id, wch *p, int n, u32 f) { Mi *i = find_item(&h, id, f & MF_POS, NULL); if (n && p) *p = 0; if (!i || !i->text) return 0; if (!p || !n) return lenw(i->text); put_text(p, i->text, n); return lenw(p); }
int API GetMenuStringA(u32 h, u32 id, char *p, int n, u32 f) { Mi *i = find_item(&h, id, f & MF_POS, NULL); if (n && p) *p = 0; if (!i || !i->text) return 0; char *t = narrow(i->text); int k = lena(t); if (p && n) { k = MIN(k, n - 1); memcpy(p, t, k); p[k] = 0; } release(t); return k; }
static int set_info(Mi *i, const Item *p, int w) {
  u32 m = p->mask;
  if (m & 0x10) { i->type = p->type; if (!(p->type & (MF_SEP | MF_BMP))) { if (p->type & MF_DRAW) ; else { release(i->text); i->text = p->text ? w ? copy_of(p->text) : wide((char *)p->text) : NULL; } } else if (p->type & MF_BMP) i->bmp = (u32)p->text; }
  if (m & 0x100) i->type = p->type & ~MF_BMP;
  if (m & 0x40) { release(i->text); i->text = p->text ? w ? copy_of(p->text) : wide((char *)p->text) : NULL; if (p->text) i->type &= ~MF_SEP; }
  if (m & 0x80) i->bmp = p->bmp;
  if (m & 1) i->state = p->state; if (m & 2) i->id = p->id; if (m & 4) { u32 o = i->sub; i->sub = M(p->sub) ? p->sub : 0; } if (m & 8) { i->on = p->on; i->off = p->off; } if (m & 0x20) i->data = p->data;
  if (!i->text && !i->sub && !i->bmp && !(i->type & MF_DRAW)) i->type |= MF_SEP;
  return 1;
}
int API InsertMenuItemW(u32 h, u32 at, int pos, const Item *p) { MNU(m, h, 0); int k = -1; u32 g = h; if (find_item(&g, at, pos, &k)) m = M(g); return set_info(new_item(m, k), p, 1); }
int API InsertMenuItemA(u32 h, u32 at, int pos, const Item *p) { MNU(m, h, 0); int k = -1; u32 g = h; if (find_item(&g, at, pos, &k)) m = M(g); return set_info(new_item(m, k), p, 0); }
int API SetMenuItemInfoW(u32 h, u32 id, int pos, const Item *p) { Mi *i = find_item(&h, id, pos, NULL); if (!i) return 0; M(h)->w = 0; return set_info(i, p, 1); }
int API SetMenuItemInfoA(u32 h, u32 id, int pos, const Item *p) { Mi *i = find_item(&h, id, pos, NULL); if (!i) return 0; M(h)->w = 0; return set_info(i, p, 0); }
static int get_info(u32 h, u32 id, int pos, Item *p, int w) {
  Mi *i = find_item(&h, id, pos, NULL); if (!i) return 0;
  u32 m = p->mask;
  if (m & 0x110) p->type = i->type; if (m & 1) p->state = i->state; if (m & 2) p->id = i->id; if (m & 4) p->sub = i->sub; if (m & 8) { p->on = i->on; p->off = i->off; } if (m & 0x20) p->data = i->data; if (m & 0x80 && p->size >= 48) p->bmp = i->bmp;
  if (m & 0x50) { int n = i->text ? w ? lenw(i->text) : WideCharToMultiByte(0, 0, i->text, -1, NULL, 0, NULL, NULL) - 1 : 0; if (p->text && p->cch) { if (w) put_text(p->text, i->text ? i->text : L"", p->cch); else { char *t = i->text ? narrow(i->text) : NULL; int k = MIN(n, (int)p->cch - 1); if (t) memcpy(p->text, t, k); ((char *)p->text)[k] = 0; release(t); } n = MIN(n, (int)p->cch - 1); } p->cch = n; }
  return 1;
}
int API GetMenuItemInfoW(u32 h, u32 id, int pos, Item *p) { return get_info(h, id, pos, p, 1); }
int API GetMenuItemInfoA(u32 h, u32 id, int pos, Item *p) { return get_info(h, id, pos, p, 0); }
typedef struct { u32 size, mask, style, tall; uptr brush; u32 help; uptr data; } MenuInfo;
int API GetMenuInfo(u32 h, MenuInfo *p) { MNU(m, h, 0); if (p->mask & 0x10) p->style = m->style; if (p->mask & 2) p->brush = m->brush; if (p->mask & 8) p->data = m->data; return 1; }
int API SetMenuInfo(u32 h, const MenuInfo *p) { MNU(m, h, 0); if (p->mask & 0x10) m->style = p->style; if (p->mask & 2) m->brush = p->brush; if (p->mask & 8) m->data = p->data; return 1; }
u32 API GetMenuContextHelpId(u32 h) { return 0; }
int API SetMenuContextHelpId(u32 h, u32 i) { return 1; }
u32 API GetMenuCheckMarkDimensions(void) { return PACK(16, 16); }
static const u16 *parse(const u16 *p, u32 menu) { // 옛 형식
  for (;;) { u32 f = *p++, id = 0; if (!(f & MF_POP)) id = *p++; const wch *t = p; p += lenw(p) + 1; if (f & MF_POP) { id = CreatePopupMenu(); p = parse(p, id); } AppendMenuW(menu, f & ~0x80, id, !*t && !(f & MF_POP) ? NULL : t); if (f & 0x80) return p; }
}
static const u16 *parse_ex(const u16 *p, u32 menu) { // 새 형식
  for (;;) {
    u32 ty = *(u32 *)p, st = *(u32 *)(p + 2), id = *(u32 *)(p + 4); u16 f = p[6]; const wch *t = p += 7; p += lenw(p) + 1; p = (u16 *)(((u32)p + 3) & ~3);
    u32 sub = 0; if (f & 1) { p += 2; sub = CreatePopupMenu(); p = parse_ex(p, sub); }
    Item i = {48, 0x147 | (sub ? 0 : 0) , ty, st, id, sub, 0, 0, 0, (wch *)t}; if (!sub) i.mask &= ~4; if (ty & MF_SEP || !*t) { i.mask &= ~0x40; if (!sub) i.type |= MF_SEP; }
    InsertMenuItemW(menu, TOPMOST, 1, &i);
    if (f & 0x80) return p;
  }
}
u32 API LoadMenuIndirectW(const void *d) { const u16 *p = d; u32 m = CreateMenu(); if (!p) return 0; if (p[0] == 0) parse(p + 2 + p[1] / 2, m); else parse_ex((u16 *)((u8 *)(p + 2) + p[1]), m); return m; }
u32 API LoadMenuIndirectA(const void *d) { return LoadMenuIndirectW(d); }
u32 API LoadMenuW(u32 i, const wch *n) { void *r = FindResourceW(i, n, (wch *)4); return r ? LoadMenuIndirectW(LoadResource(i, r)) : 0; }
u32 API LoadMenuA(u32 i, const char *n) { wch *w = wide_id(n); u32 r = LoadMenuW(i, w); free_id(w); return r; }
u32 API GetMenu(u32 h) { WND(w, h, 0); return is_child(w) ? 0 : w->menu; }
int API SetMenu(u32 h, u32 m) { WND(w, h, 0); if (is_child(w)) return 0; if (w->menu == m) return 1; w->menu = m; SetWindowPos(h, 0, 0, 0, 0, 0, 0x37); return 1; }
int API DrawMenuBar(u32 h) { WND(w, h, 0); if (is_child(w)) return 0; if (w->menu && M(w->menu)) M(w->menu)->w = 0; SetWindowPos(h, 0, 0, 0, 0, 0, 0x37); return 1; }

// ---- 재기와 그리기 ----

static void item_text(const Mi *i, wch *o, wch *key) { int n = 0, k = 0; const wch *s = i->text ? i->text : L""; for (; *s && *s != '\t' && *s != '\b' && n < 250; s++) o[n++] = *s; if (*s) for (s++; *s && k < 60; s++) key[k++] = *s; o[n] = key[k] = 0; }
static void bmp_size(u32 b, int *w, int *h) { int v[6]; if (b > 12 && GetObjectW(b, 24, v)) { *w = v[1]; *h = v[2]; } else *w = *h = 0; }
static void draw_bmp(u32 dc, u32 b, int x, int y, int off) { if (GetObjectType(b) != 7) return; DrawStateW(dc, 0, NULL, b, 0, x, y, 0, 0, 4 | (off ? 0x20 : 0)); }
/** 메뉴 막대 높이를 구하고 칸 자리를 정한다. 막대 왼쪽 위가 (0,0) */
static int menu_layout(Wnd *w, int width_, Rect *out) {
  Menu *m = M(w->menu); if (!m || !m->n) return m ? MENU_H : 0;
  u32 dc = CreateCompatibleDC(0), o = SelectObject(dc, ui_font); int x = 4, y = 0;
  for (int i = 0; i < m->n; i++) {
    Mi *q = &m->v[i]; wch t[256], k[64]; int cw;
    if (q->type & MF_DRAW) { Measure z = {1, 0, q->id, 0, 0, q->data}; SendMessageW(w->h, 0x2c, 0, (u32)&z); cw = z.w + 12; }
    else if (q->bmp) { int h; bmp_size(q->bmp, &cw, &h); cw += 6; }
    else { item_text(q, t, k); Rect r = {0, 0, 2000, 50}; draw_text(dc, t, -1, &r, 0x420, NULL); cw = r.r + 16; }
    if (i && (x + cw > width_ || q->type & (MF_BREAK | MF_BARBREAK))) { x = 4; y += MENU_H; }
    q->r = (Rect){x, y, x + cw, y + MENU_H}; x += cw;
  }
  SelectObject(dc, o); DeleteDC(dc);
  return y + MENU_H;
}
static void menu_draw_bar(Wnd *w, u32 dc, Rect r) {
  Menu *m = M(w->menu);
  fill(dc, r, 0xffffff);
  fill(dc, (Rect){r.l, r.b - 1, r.r, r.b}, 0xe6e9ef);
  if (!m) return;
  u32 o = SelectObject(dc, ui_font);
  for (int i = 0; i < m->n; i++) {
    Mi *q = &m->v[i]; Rect c = q->r; shift(&c, r.l, r.t); int hot = w->barsel == i + 1; wch t[256], k[64];
    if (q->type & MF_DRAW) { DrawItem d = {1, 0, q->id, 1, hot ? 1 : 0, w->menu, dc, c, q->data}; SendMessageW(w->h, 0x2b, 0, (u32)&d); continue; }
    if (hot) pill(dc, (Rect){c.l, c.t + 1, c.r, c.b - 2}, 0xdbe6fd, 0xdbe6fd, 6);
    if (q->bmp) { draw_bmp(dc, q->bmp, c.l + 3, c.t + 2, 0); continue; }
    item_text(q, t, k); text(dc, ui_font, q->state & 3 ? C_DIM : C_INK, t, c, 0x25);
  }
  SelectObject(dc, o);
}
static void measure_popup(Menu *m, u32 owner) {
  u32 dc = CreateCompatibleDC(0), o = SelectObject(dc, ui_font); int y = 5, w = 40, kw = 0, x = 0, total = 0, h = 0;
  for (int i = 0; i < m->n; i++) {
    Mi *q = &m->v[i]; wch t[256], k[64]; int ch = 22, cw = 0;
    if (i && q->type & (MF_BREAK | MF_BARBREAK)) { for (int j = i - 1; j >= 0 && m->v[j].r.l == x; j--) m->v[j].r.r = x + w + kw; h = MAX(h, y); x += w + kw; w = 40; kw = 0; y = 5; }
    if (is_sep(q) && !(q->type & MF_DRAW)) ch = 9;
    else if (q->type & MF_DRAW) { Measure z = {1, 0, q->id, 0, 0, q->data}; SendMessageW(owner, 0x2c, 0, (u32)&z); cw = z.w + 24; ch = z.h ? z.h : 22; }
    else { int bw = 0, bh = 0; if (q->bmp) bmp_size(q->bmp, &bw, &bh); item_text(q, t, k); Rect r = {0, 0, 2000, 50}; if (*t) draw_text(dc, t, -1, &r, 0x420, NULL); else r.r = 0; cw = r.r + 48 + (q->text ? 0 : bw); ch = MAX(22, q->text ? 0 : bh + 4); if (*k) kw = MAX(kw, width(dc, k, lenw(k)) + 20); }
    q->r = (Rect){x, y, x, y + ch}; y += ch; w = MAX(w, cw);
  }
  for (int j = m->n - 1; j >= 0 && m->v[j].r.l == x; j--) m->v[j].r.r = x + w + kw;
  h = MAX(h, y); m->w = x + w + kw; m->h = h + 5;
  SelectObject(dc, o); DeleteDC(dc);
}
typedef struct { u32 menu, wnd; int sel; u32 owner; } Level;
static Level levels[8]; static int nlevel; static int menu_quit;
static void draw_popup(u32 dc, Menu *m, int sel, u32 owner) {
  Rect all = {0, 0, m->w, m->h};
  fill(dc, all, 0xffffff); box(dc, all, 0xc3c9d4);
  u32 o = SelectObject(dc, ui_font);
  for (int i = 0; i < m->n; i++) {
    Mi *q = &m->v[i]; Rect c = q->r; wch t[256], k[64]; int off = q->state & 3; u32 ink = off ? 0xa3a9b4 : C_INK;
    if (q->type & MF_DRAW) { DrawItem d = {1, 0, q->id, 1, (i == sel ? 1 : 0) | (off ? 6 : 0) | (q->state & 8), (u32)m, dc, c, q->data}; SendMessageW(owner, 0x2b, 0, (u32)&d); continue; }
    if (is_sep(q)) { fill(dc, (Rect){c.l + 8, c.t + 4, c.r - 8, c.t + 5}, 0xe6e9ef); continue; }
    if (i == sel) pill(dc, (Rect){c.l + 4, c.t, c.r - 4, c.b}, off ? 0xf3f5f9 : 0xdbe6fd, off ? 0xf3f5f9 : 0xdbe6fd, 6);
    Rect mk = {c.l + 6, c.t, c.l + 24, c.b};
    u32 mb = q->state & 8 ? q->on : q->off;
    if (mb) { int w, h; bmp_size(mb, &w, &h); draw_bmp(dc, mb, c.l + 8, (c.t + c.b - h) / 2, off); }
    else if (q->state & 8) { if (q->type & MF_RADIO) { Rect d = {c.l + 13, (c.t + c.b) / 2 - 3, c.l + 19, (c.t + c.b) / 2 + 3}; pill(dc, d, ink, ink, 6); } else check_mark(dc, mk, ink); }
    if (q->bmp) { int w, h; bmp_size(q->bmp, &w, &h); draw_bmp(dc, q->bmp, q->text ? c.l + 6 : c.l + 26, (c.t + c.b - h) / 2, off); }
    item_text(q, t, k); Rect r = {c.l + 28, c.t, c.r - 20, c.b};
    text(dc, q->state & MF_DEF ? ui_bold : ui_font, ink, t, r, 0x24);
    if (*k) text(dc, ui_font, off ? 0xa3a9b4 : 0x6b7280, k, r, 0x26);
    if (q->sub) arrow(dc, (Rect){c.r - 20, c.t, c.r - 6, c.b}, 3, ink, 4);
  }
  SelectObject(dc, o);
}
static u32 STD popup_proc(u32 h, u32 m, u32 a, u32 b) {
  Wnd *w = W(h); if (!w) return 0;
  for (int i = 0; i < nlevel; i++) if (levels[i].wnd == h) {
    if (m == 0xf) { Paint p; BeginPaint(h, &p); if (M(levels[i].menu)) draw_popup(p.hdc, M(levels[i].menu), levels[i].sel, levels[i].owner); EndPaint(h, &p); return 0; }
    if (m == 0x1e1) return levels[i].menu; // MN_GETHMENU
  }
  if (m == 0x14) return 1;
  if (m == 0x21) return 3;
  return DefWindowProcW(h, m, a, b);
}
static void close_to(int n, u32 owner) { while (nlevel > n) { Level *l = &levels[--nlevel]; DestroyWindow(l->wnd); SendMessageW(owner, 0x125, l->menu, 0); } }
static void open_popup(u32 menu, int x, int y, Rect avoid, u32 owner, int idx, int sys) {
  Menu *m = M(menu); if (!m || nlevel == 8) return;
  SendMessageW(owner, 0x117, menu, PACK(idx, sys));
  if (!(m = M(menu)) || !m->n) return;
  measure_popup(m, owner);
  if (x + m->w > SCREEN_W) x = avoid.r > avoid.l && avoid.b - avoid.t < 60 && avoid.l - m->w >= 0 && nlevel ? avoid.l - m->w : SCREEN_W - m->w;
  if (y + m->h > SCREEN_H) y = !nlevel && avoid.t - m->h >= 0 ? avoid.t - m->h : MAX(0, SCREEN_H - m->h);
  if (x < 0) x = 0;
  Level *l = &levels[nlevel]; *l = (Level){menu, 0, -1, owner}; nlevel++;
  l->wnd = CreateWindowExW(E_TOP | E_TOOL, (wch *)L"#32768", L"", S_POPUP, x, y, m->w, m->h, owner, 0, self, NULL);
  ShowWindow(l->wnd, 8); UpdateWindow(l->wnd);
}
static void select_item(int lv, int i, u32 owner) {
  Level *l = &levels[lv]; if (l->sel == i) return;
  l->sel = i; InvalidateRect(l->wnd, NULL, 0); UpdateWindow(l->wnd);
  Menu *m = M(l->menu);
  if (i >= 0) { Mi *q = &m->v[i]; SendMessageW(owner, 0x11f, PACK(q->sub ? i : q->id, q->state & 0xb | q->type & (MF_SEP | MF_DRAW) | (q->sub ? MF_POP : 0) | 0x80 | 0x8000), l->menu); }
}
static int item_at(Menu *m, int x, int y) { for (int i = 0; i < m->n; i++) if (in_rect(&m->v[i].r, x, y)) return i; return -1; }
static int step(Menu *m, int i, int d) { for (int k = 0; k < m->n; k++) { i = i < 0 ? d > 0 ? 0 : m->n - 1 : (i + d + m->n) % m->n; if (!is_sep(&m->v[i])) return i; } return -1; }
static int mnemonic(Menu *m, wch c, int from) { for (int k = 1; k <= m->n; k++) { int i = (from + k + m->n) % m->n; const wch *t = m->v[i].text; if (is_sep(&m->v[i])) continue; for (; t && *t; t++) if (*t == '&' && t[1] != '&' && low(t[1]) == low(c)) return i; } for (int k = 1; k <= m->n; k++) { int i = (from + k + m->n) % m->n; const wch *t = m->v[i].text; int amp = 0; for (const wch *q = t; q && *q; q++) amp |= *q == '&'; if (t && !amp && low(*t) == low(c)) return i; } return -1; }
static void open_sub(int lv, u32 owner, int first) { Level *l = &levels[lv]; Menu *m = M(l->menu); if (l->sel < 0) return; Mi *q = &m->v[l->sel]; if (!q->sub || q->state & 3) return; if (nlevel > lv + 1 && levels[lv + 1].menu == q->sub) return; close_to(lv + 1, owner); Wnd *w = W(l->wnd); Rect r = q->r; shift(&r, w->win.l, w->win.t); open_popup(q->sub, w->win.r - 3, r.t - 5, w->win, owner, l->sel, 0); if (first && nlevel > lv + 1) select_item(lv + 1, step(M(levels[lv + 1].menu), -1, 1), owner); }
static void open_bar(Wnd *w, int i, int first) {
  Menu *m = M(w->menu); u32 owner = w->h;
  close_to(0, owner);
  w->barsel = i + 1; ncpaint(w);
  if (i < 0 || i >= m->n) return;
  Mi *q = &m->v[i];
  SendMessageW(owner, 0x11f, PACK(q->sub ? i : q->id, (q->sub ? MF_POP : 0) | q->state & 3 | 0x8080), w->menu);
  if (!q->sub || q->state & 3) return;
  menu_layout(w, w->win.r - w->win.l - 2 * frame(w->style, w->ex), NULL);
  Rect r = q->r; int b = frame(w->style, w->ex); shift(&r, w->win.l + b, w->win.t + b + caption(w->style, w->ex));
  open_popup(q->sub, r.l, r.b, r, owner, i, 0);
  if (first && nlevel) select_item(0, step(M(levels[0].menu), -1, 1), owner);
}
static int bar_at(Wnd *w, Pt p) { Menu *m = w ? M(w->menu) : NULL; if (!m) return -1; int b = frame(w->style, w->ex); return item_at(m, p.x - w->win.l - b, p.y - w->win.t - b - caption(w->style, w->ex)); }
static void end_menu(void) { menu_quit = 1; }
int API EndMenu(void) { end_menu(); return 1; }
/** 고를 때까지 돈다. bar가 있으면 막대에서 시작한 것이다. 고른 칸의 번호를 돌려준다 */
static u32 menu_loop(u32 owner, Wnd *bar, u32 f, int pressed, Mi *out) {
  Msg m; u32 r = 0; int done = 0;
  menu_quit = 0; SetCapture(owner);
  while (!done && !menu_quit && W(owner) && (nlevel || bar && bar->barsel) && GetMessageW(&m, 0, 0, 0)) {
    int top = nlevel - 1;
    if (hooks && (m.m >= 0x100 && m.m < 0x10a || m.m >= 0x200 && m.m < 0x20f) && CallMsgFilterW(&m, 2)) continue;
    if (m.m >= 0x200 && m.m <= 0x20d || m.m >= 0xa0 && m.m <= 0xa9) {
      Pt p = m.pt; int lv = -1, i = -1, up = m.m == 0x202 || m.m == 0x205, down = m.m == 0x201 || m.m == 0x204;
      for (int k = top; k >= 0; k--) { Wnd *w = W(levels[k].wnd); if (w && in_rect(&w->win, p.x, p.y)) { lv = k; i = item_at(M(levels[k].menu), p.x - w->win.l, p.y - w->win.t); break; } }
      if (lv >= 0) {
        if (i >= 0 && is_sep(&M(levels[lv].menu)->v[i])) i = -1;
        if (levels[lv].sel != i) { if (i >= 0 || lv == top) { if (lv < top) close_to(lv + 1, owner); select_item(lv, i, owner); } }
        if (i >= 0) { Mi *q = &M(levels[lv].menu)->v[i]; if (q->sub) open_sub(lv, owner, 0); else if (up && !(q->state & 3)) { *out = *q; r = q->id; done = 1; } }
        if (up) pressed = 0;
      } else {
        int b = bar ? bar_at(bar, p) : -1;
        if (b >= 0) {
          if (down) { if (bar->barsel == b + 1 && nlevel) break; open_bar(bar, b, 0); Mi *q = &M(bar->menu)->v[b]; if (!q->sub && !(q->state & 3)) pressed = 2; }
          else if (m.m == 0x200 && bar->barsel != b + 1) open_bar(bar, b, 0);
          else if (up) { Mi *q = &M(bar->menu)->v[b]; if (!q->sub && !(q->state & 3)) { *out = *q; r = q->id; done = 1; } }
        } else { if (top >= 0 && levels[top].sel >= 0 && !M(levels[top].menu)->v[levels[top].sel].sub) select_item(top, -1, owner); if (down) { Queue *q = mine(); if (q->nr < 64) { memmove(q->raw + 1, q->raw, q->nr * sizeof(Raw)); q->nr++; q->raw[0] = (Raw){m.m, 0, PACK(p.x, p.y)}; } break; } }
      }
    } else if (m.m == 0x100 || m.m == 0x104) {
      Level *l = top >= 0 ? &levels[top] : NULL; Menu *q = l ? M(l->menu) : NULL;
      switch (m.w) {
        case 27: if (top > 0) close_to(top, owner); else if (bar && top == 0) { close_to(0, owner); } else done = 1; break;
        case 18: case 0x79: done = 1; break;
        case 0x28: if (l) select_item(top, step(q, l->sel, 1), owner); else if (bar) open_bar(bar, bar->barsel - 1, 1); break;
        case 0x26: if (l) select_item(top, step(q, l->sel, -1), owner); else if (bar) open_bar(bar, bar->barsel - 1, 1); break;
        case 0x24: if (l) select_item(top, step(q, -1, 1), owner); break; case 0x23: if (l) select_item(top, step(q, -1, -1), owner); break;
        case 0x27: if (l && l->sel >= 0 && q->v[l->sel].sub) open_sub(top, owner, 1); else if (bar) { int was = nlevel; int n = step(M(bar->menu), bar->barsel - 1, 1); open_bar(bar, n, 1); if (!was) close_to(0, owner); } break;
        case 0x25: if (top > 0) close_to(top, owner); else if (bar) { int was = nlevel; int n = step(M(bar->menu), bar->barsel - 1, -1); open_bar(bar, n, 1); if (!was) close_to(0, owner); } break;
        case 13: case 32: if (m.w == 32 && l) break; if (l && l->sel >= 0) { Mi *z = &q->v[l->sel]; if (z->sub) open_sub(top, owner, 1); else if (!(z->state & 3)) { *out = *z; r = z->id; done = 1; } } else if (bar && !l) { Mi *z = &M(bar->menu)->v[bar->barsel - 1]; if (z->sub) open_bar(bar, bar->barsel - 1, 1); else if (!(z->state & 3)) { *out = *z; r = z->id; done = 1; } } break;
        default: TranslateMessage(&m);
      }
    } else if (m.m == 0x102 || m.m == 0x106) {
      Menu *q = top >= 0 ? M(levels[top].menu) : bar ? M(bar->menu) : NULL; int i = q ? mnemonic(q, m.w, top >= 0 ? levels[top].sel : bar->barsel - 1) : -1;
      if (i >= 0) { Mi *z = &q->v[i]; if (top >= 0) { select_item(top, i, owner); if (z->sub) open_sub(top, owner, 1); else if (!(z->state & 3)) { *out = *z; r = z->id; done = 1; } } else { open_bar(bar, i, 1); if (!z->sub && !(z->state & 3)) { *out = *z; r = z->id; done = 1; } } }
      else if (q && m.w > 32) { u32 v = SendMessageW(owner, 0x120, PACK(m.w, MF_POP), (u32)q); if (v >> 16 == 2 && top >= 0 && (int)(u16)v < q->n) { *out = q->v[(u16)v]; r = out->id; done = 1; } }
    } else if (m.m == 0x101 || m.m == 0x105) ;
    else { TranslateMessage(&m); DispatchMessageW(&m); }
  }
  if (GetCapture() == owner) ReleaseCapture();
  if (!done) out->id = 0, r = 0, out->text = (wch *)1; // 고르지 않음
  close_to(0, owner);
  return done;
}
static u32 menu_track_bar(Wnd *w, int x, int y, int key) {
  Menu *m = M(w->menu); u32 h = w->h; int i = -1;
  if (is_child(w) || !m || !m->n) { if (key) MessageBeep(0); return 0; }
  if (key > 0) { i = mnemonic(m, key, -1); if (i < 0) { MessageBeep(0); return 0; } } else if (!key) { i = bar_at(w, (Pt){x, y}); if (i < 0) return 0; }
  SendMessageW(h, 0x211, 0, 0); SendMessageW(h, 0x20, h, PACK(-2 & 5, 0)); SendMessageW(h, 0x116, w->menu, 0);
  if (W(h) != w || !(m = M(w->menu))) return 0;
  Mi out = {0};
  if (key < 0) { w->barsel = 1; ncpaint(w); } else open_bar(w, i, key > 0);
  u32 owner = h; int ok = menu_loop(h, w, 0, !key, &out);
  if (W(h) != w) return 0;
  w->barsel = 0; ncpaint(w);
  SendMessageW(h, 0x11f, PACK(0, -1), 0);
  SendMessageW(h, 0x212, 0, 0);
  if (ok) { if (m->style & 0x08000000) PostMessageW(h, 0x126, 0, w->menu); else PostMessageW(h, 0x111, out.id & 0xffff, 0); }
  return 0;
}
int API TrackPopupMenuEx(u32 menu, u32 f, int x, int y, u32 owner, const u32 *ex) {
  if (!M(menu) || !W(owner) || nlevel) return 0;
  Mi out = {0};
  if (!(f & 0x80)) { SendMessageW(owner, 0x211, 1, 0); SendMessageW(owner, 0x20, owner, PACK(1, 0x200)); SendMessageW(owner, 0x116, menu, 0); }
  measure_popup(M(menu), owner);
  if (f & 4) x -= M(menu)->w / 2; else if (f & 8) x -= M(menu)->w;
  if (f & 0x10) y -= M(menu)->h / 2; else if (f & 0x20) y -= M(menu)->h;
  open_popup(menu, x, y, ex ? *(Rect *)(ex + 1) : (Rect){x, y, x, y}, owner, 0, 0);
  int ok = menu_loop(owner, NULL, f, 0, &out);
  if (W(owner) && !(f & 0x80)) { SendMessageW(owner, 0x11f, PACK(0, -1), 0); SendMessageW(owner, 0x212, 1, 0); }
  if (f & 0x100) return ok ? out.id : 0;
  if (ok && W(owner)) PostMessageW(owner, 0x111, out.id & 0xffff, 0);
  return 1;
}
int API TrackPopupMenu(u32 m, u32 f, int x, int y, int r, u32 owner, const Rect *rc) { return TrackPopupMenuEx(m, f, x, y, owner, NULL); }
int API GetMenuItemRect(u32 h, u32 menu, u32 i, Rect *r) {
  MNU(m, menu, 0); if ((int)i >= m->n) return 0;
  *r = m->v[i].r;
  for (int k = 0; k < nlevel; k++) if (levels[k].menu == menu) { Wnd *w = W(levels[k].wnd); shift(r, w->win.l, w->win.t); return 1; }
  Wnd *w = W(h); if (!w || w->menu != menu) return 0;
  int b = frame(w->style, w->ex); menu_layout(w, w->win.r - w->win.l - 2 * b, NULL); *r = m->v[i].r; shift(r, w->win.l + b, w->win.t + b + caption(w->style, w->ex)); return 1;
}
int API MenuItemFromPoint(u32 h, u32 menu, Pt p) { MNU(m, menu, -1); Rect r; for (int i = 0; i < m->n; i++) if (GetMenuItemRect(h, menu, i, &r) && in_rect(&r, p.x, p.y)) return i; return -1; }
int API GetMenuBarInfo(u32 h, int o, int i, u32 *p) { return 0; }
