// 대화상자

typedef struct { u32 focus; int end; int result; u32 font; int ux, uy; int ansi, def, ownfont; u32 off; } Dlg; // off: 이 창이 떠 있는 동안 막아 둔 주인
static Dlg *D(Wnd *w) { return w && w->isdlg ? *(Dlg **)(w->extra + PICK(12, 24)) : NULL; }
#define DWL(w, i) (*(uptr *)((w)->extra + PICK(1, 2) * (i))) // 답 0, 창 함수 4, 프로그램의 값 8, 우리 것 12. 64비트에서는 자리가 두 배다

static int units(u32 font, int *uy) { u32 dc = CreateCompatibleDC(0), o = SelectObject(dc, font); int tm[15]; GetTextMetricsW(dc, tm); int x = width(dc, L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 52); *uy = tm[0]; SelectObject(dc, o); DeleteDC(dc); return (x / 26 + 1) / 2; }
int API GetDialogBaseUnits(void) { return PACK(8, 16); }
int API MapDialogRect(u32 h, Rect *r) { Dlg *d = D(W(h)); int x = d ? d->ux : 6, y = d ? d->uy : 13; r->l = MulDiv(r->l, x, 4); r->r = MulDiv(r->r, x, 4); r->t = MulDiv(r->t, y, 8); r->b = MulDiv(r->b, y, 8); return 1; }

static u32 def_push(u32 dlg) { u32 r = SendMessageW(dlg, 0x400, 0, 0); if (r >> 16 == 0x534b) { u32 h = GetDlgItem(dlg, (u16)r); if (h) return h; } for (Wnd *c = W(dlg)->child; c; c = c->next) if (SendMessageW(c->h, 0x87, 0, 0) & 0x10) return c->h; return 0; }
static void set_def(u32 dlg, u32 to) { // 파란 테두리를 가진 단추는 하나뿐이다
  Wnd *w = W(dlg); if (!w) return;
  int push = to && SendMessageW(to, 0x87, 0, 0) & 0x30; u32 d = push ? to : def_push(dlg);
  for (Wnd *c = w->child; c; c = c->next) { u32 k = SendMessageW(c->h, 0x87, 0, 0); if (k & 0x10 && c->h != d) SendMessageW(c->h, 0xf4, 0, 1); }
  if (d && SendMessageW(d, 0x87, 0, 0) & 0x20) SendMessageW(d, 0xf4, 1, 1);
}
static void dlg_focus(u32 h) { if (!h) return; if (SendMessageW(h, 0x87, 0, 0) & 8) SendMessageW(h, 0xb1, 0, -1); SetFocus(h); }
static u32 def_dlg(Wnd *w, u32 m, u32 a, u32 b) {
  Dlg *d = D(w); u32 h = w->h;
  switch (m) {
    case 0x14: { u32 br = SendMessageW(h, 0x136, a, h); if (GetObjectType(br) != 2) br = GetSysColorBrush(15); Rect r; GetClipBox(a, &r); FillRect(a, &r, br); return 1; }
    case 0x82: if (d) { if (d->ownfont) DeleteObject(d->font); release(d); w->isdlg = 0; DWL(w, 12) = 0; } break;
    case 6: if (d) { if (LO(a)) { if (d->focus && W(d->focus) && IsChild(h, d->focus)) SetFocus(d->focus); else if (d->focus != TOPMOST) { u32 f = GetNextDlgTabItem(h, 0, 0); dlg_focus(f ? f : h); } } else { u32 f = GetFocus(); if (IsChild(h, f)) d->focus = f; } } return 0;
    case 7: { if (d && d->end) return 0; u32 f = d && d->focus && d->focus != TOPMOST && W(d->focus) ? d->focus : GetNextDlgTabItem(h, 0, 0); if (f && f != h) SetFocus(f); return 0; }
    case 0x18: if (!a && d) { u32 f = GetFocus(); if (IsChild(h, f)) d->focus = f; } break;
    case 0x400: if (d && d->def) return PACK(d->def, 0x534b); for (Wnd *c = w->child; c; c = c->next) if (c->cls->proc == (u32)CreateWindowExW) ; return 0;
    case 0x401: if (d) d->def = a; set_def(h, GetDlgItem(h, a)); return 1;
    case 0x402: return 0;
    case 0x28: { u32 t = b ? a : GetNextDlgTabItem(h, GetFocus(), a); if (t) { dlg_focus(t); set_def(h, t); } return 0; }
    case 0x10: { u32 c = GetDlgItem(h, 2); if (c && W(c)->style & S_OFF) { MessageBeep(0); return 0; } PostMessageW(h, 0x111, 2, c); return 0; }
    case 0x31: return d ? d->font : 0;
    case 0x30: return 0;
    case 0x211: break;
  }
  return def_proc(w, m, a, b);
}
static uptr dlg_proc(u32 h, u32 m, uptr a, uptr b, int uni) {
  Wnd *w = W(h); if (!w) return 0;
  if (w->cls->wx < PICK(30, 48) && !w->isdlg) return def_proc(w, m, a, b);
  if (!w->isdlg) { w->isdlg = 1; Dlg *d = alloc(sizeof *d); d->ux = 6; d->uy = 13; DWL(w, 12) = (u32)d; }
  u32 p = DWL(w, 4); uptr r = 0;
  DWL(w, 0) = 0;
  if (p) { int u = *(u8 *)(w->extra + PICK(16, 32)) ? 0 : 1; p = proc_in(p, &u); r = convert_call(w, p, uni, u, h, m, a, b); if (W(h) != w) return r; }
  if (r) { if (m >= 0x132 && m <= 0x138 || m == 0x39 || m == 0x2e || m == 0x2f || m == 0x37 || m == 0x110) return r; return DWL(w, 0); }
  return WIDE(def_dlg(w, m, a, b));
}
uptr API (DefDlgProcW)(u32 h, u32 m, uptr a, uptr b) { return dlg_proc(h, m, a, b, 1); }
uptr API DefDlgProcA(u32 h, u32 m, uptr a, uptr b) { return dlg_proc(h, m, a, b, 0); }

static const u16 *word(const u16 *p, const wch **o) { if (*p == 0) { *o = NULL; return p + 1; } if (*p == 0xffff) { *o = (wch *)(u32)p[1]; return p + 2; } *o = p; return p + lenw(p) + 1; }
static u32 create_dlg(u32 inst, const void *t, u32 owner, void *proc, u32 param, int ansi, int modal) {
  if (owner == desk->h) owner = 0; // 바탕 창을 주인으로 삼으면 주인이 없는 것과 같다
  const u16 *p = t; int ex = p[1] == 0xffff && p[0] == 1; u32 style, exs; const wch *menu, *cls, *title;
  if (ex) { p += 4; exs = *(u32 *)p; style = *(u32 *)(p + 2); p += 4; } else { style = *(u32 *)p; exs = *(u32 *)(p + 2); p += 4; }
  int n = *p++; i16 x = p[0], y = p[1], cx = p[2], cy = p[3]; p += 4;
  p = word(p, &menu); p = word(p, &cls); p = word(p, &title); if (IS_ID(title)) title = L"";
  u32 font = 0; int ux, uy;
  if (style & 0x40) {
    struct { int h, w, e, o, wt; u8 b[8]; wch f[32]; } lf = {0};
    int size = (i16)*p++; lf.wt = 400;
    if (ex) { if (*p) lf.wt = *p; lf.b[0] = p[1]; lf.b[3] = p[1] >> 8; p += 2; }
    put_text(lf.f, p, 32); p += lenw(p) + 1;
    lf.h = size == 0x7fff ? -12 : -MulDiv(size, 96, 72);
    font = CreateFontIndirectW(&lf);
    ux = units(font, &uy);
    if (size <= 9 && size > 0) ux = 6; // 옛 대화상자는 이 폭에 맞춰 만들어졌다
  } else { ux = 8; uy = 16; }
  Rect r = {0, 0, MulDiv(cx, ux, 4), MulDiv(cy, uy, 8)}; int cw = r.r, ch = r.b;
  if (style & 0x400) style &= ~(S_CAP | S_SYS);
  exs |= E_CONTROL; if (style & 0x80) exs |= E_DLG;
  int px = MulDiv(x, ux, 4), py = MulDiv(y, uy, 8);
  Wnd *own = owner ? W(owner) : NULL;
  if (own && !(style & S_CHILD)) owner = top_of(own)->h, own = W(owner);
  AdjustWindowRectEx(&r, style, menu != NULL, exs);
  int w0 = r.r - r.l, h0 = r.b - r.t;
  if (!(style & S_CHILD)) {
    if (x == (i16)0x8000 || style & 0x800 || (!own && !(style & 1) && !x && !y)) { Rect c = own ? own->win : desk->win; if (own && !(own->style & S_VIS) || own && own->style & S_MIN) c = desk->win; px = (c.l + c.r - w0) / 2; py = (c.t + c.b - h0) / 2; }
    else { px += r.l; py += r.t; if (own && !(style & 1)) { px += own->cli.l; py += own->cli.t; } }
    px = MAX(0, MIN(px, SCREEN_W - w0)); py = MAX(0, MIN(py, SCREEN_H - h0));
  } else { px += r.l; py += r.t; }
  u32 hm = menu ? LoadMenuW(inst, menu) : 0;
  u32 off = modal && own && !(own->style & S_OFF) ? owner : 0; if (off) EnableWindow(off, 0);
  u32 h = CreateWindowExW(exs, cls ? cls : (wch *)32770, title, style & ~S_VIS, px, py, w0, h0, owner, hm, inst, NULL);
  if (!h) { if (off) EnableWindow(off, 1); if (font) DeleteObject(font); return 0; }
  Wnd *w = W(h);
  if (!D(w)) { w->isdlg = 1; DWL(w, 12) = (u32)alloc(sizeof(Dlg)); }
  Dlg *d = D(w); d->off = off; d->font = font; d->ownfont = 1; d->ux = ux; d->uy = uy; w->extra[PICK(16, 32)] = ansi;
  if (font && proc) { DWL(w, 4) = (u32)proc; SendMessageW(h, 0x30, font, 0); } else if (font) SendMessageW(h, 0x30, font, 0);
  for (int i = 0; i < n; i++) {
    p = (u16 *)(((u32)p + 3) & ~3);
    u32 st, e, id; const wch *c, *tx;
    if (ex) { e = *(u32 *)(p + 2); st = *(u32 *)(p + 4); p += 6; } else { st = *(u32 *)p; e = *(u32 *)(p + 2); p += 4; }
    i16 ix = p[0], iy = p[1], iw = p[2], ih = p[3]; p += 4;
    if (ex) { id = *(u32 *)p; p += 2; } else id = *p++;
    p = word(p, &c); p = word(p, &tx);
    int k = *p++; const void *data = k ? p - (ex ? 0 : 1) : NULL; p = (u16 *)((u8 *)p + (k & ~0)); if (!ex && k) p = (u16 *)((u8 *)p - 0);
    static const wch *const names[] = {L"Button", L"Edit", L"Static", L"ListBox", L"ScrollBar", L"ComboBox"};
    if (IS_ID(c) && (u32)c >= 0x80 && (u32)c <= 0x85) c = names[(u32)c - 0x80];
    wch idt[3] = {0xffff, (u32)tx, 0};
    int x0 = MulDiv(ix, ux, 4), y0 = MulDiv(iy, uy, 8);
    u32 k2 = CreateWindowExW(e | E_NONOTIFY, c, tx && IS_ID(tx) ? idt : tx ? tx : L"", st | S_CHILD, x0, y0, MulDiv(ix + iw, ux, 4) - x0, MulDiv(iy + ih, uy, 8) - y0, h, id, inst, (void *)data);
    if (W(h) != w) return 0;
    if (!k2) { if (style & 0x10) continue; DestroyWindow(h); return 0; }
    if (font) SendMessageW(k2, 0x30, font, 0);
    if (W(k2) && SendMessageW(k2, 0x87, 0, 0) & 0x10 && !d->def) d->def = id;
  }
  if (proc && !font) DWL(w, 4) = (u32)proc; // 글꼴을 알릴 때 이미 넣었다. 그사이 프로그램이 제 함수로 바꿔 놓았을 수 있다(ATL)
  if (proc) {
    u32 first = GetNextDlgTabItem(h, 0, 0); if (!first) first = GetNextDlgTabItem(h, 0, 0);
    Dlg *dd = D(w); dd->focus = TOPMOST;
    u32 r2 = SendMessageW(h, 0x110, first, param);
    if (W(h) != w) return 0;
    d = D(w); if (d && d->focus == TOPMOST) d->focus = 0;
    if (r2 && !(d && d->end) && (!(style & S_CHILD) || style & 0x400) ) { u32 f = GetNextDlgTabItem(h, 0, 0); if (!(style & S_CHILD)) { if (d) d->focus = f; } }
    else if (d && !(style & S_CHILD)) { u32 f = GetFocus(); if (IsChild(h, f)) d->focus = f; else if (!d->focus) d->focus = 0; }
    if (d && !d->end && r2 && !(style & S_CHILD) && (modal || style & S_VIS)) { ShowWindow(h, 5); if (W(h) == w && (d = D(w)) && d->focus && W(d->focus)) dlg_focus(d->focus); if (W(h) == w) set_def(h, GetFocus()); return h; }
  }
  if (style & S_VIS && W(h) == w && !(w->style & S_VIS) && !(D(w) && D(w)->end)) ShowWindow(h, 5);
  return W(h) == w ? h : 0;
}
/** 창을 바로 숨기고 주인에게 돌려준다. 없애는 것은 대화상자를 연 쪽(dlg_loop)이 한다. */
int API EndDialog(u32 h, int r) {
  Dlg *d = D(WE(h)); if (!d) return 0;
  Wnd *w = W(h); d->end = 1; d->result = r;
  if (d->off && W(d->off)) { u32 o = d->off; d->off = 0; EnableWindow(o, 1); }
  if (W(h) == w && IsChild(h, GetFocus())) SetFocus(h);
  if (W(h) == w && w->style & S_VIS) { SetWindowPos(h, 0, 0, 0, 0, 0, 0x97); if (W(h) == w && mine()->active == h) leave(w); }
  PostMessageW(h, 0, 0, 0);
  return 1;
}
static int dlg_loop(u32 h, u32 owner) {
  Wnd *w = W(h); if (!w) return -1;
  u32 oh = HW(w->owner), off = D(w)->off; Dlg *d = D(w); int r = -1, idle = 1; Msg m;
  if (!d->end && !(w->style & S_VIS)) ShowWindow(h, 5);
  while (W(h) == w && !(d = D(w))->end) {
    if (idle && !PeekMessageW(&m, 0, 0, 0, 0)) { idle = 0; if (!(w->style & 0x100) && oh && W(oh)) SendMessageW(oh, 0x121, 0, h); if (W(h) != w || D(w)->end) break; }
    if (!GetMessageW(&m, 0, 0, 0)) { PostQuitMessage(m.w); break; }
    if (m.m != 0) idle = 1;
    if (!IsDialogMessageW(h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
  }
  if (W(h) == w) { r = D(w)->result; off = D(w)->off; if (off && W(off)) EnableWindow(off, 1); DestroyWindow(h); }
  else if (off && W(off) && W(off)->style & S_OFF) EnableWindow(off, 1);
  return r;
}
static const void *dlg_res(u32 i, const wch *n) { void *r = FindResourceW(i, n, (wch *)5); return r ? LoadResource(i, r) : NULL; }
u32 API CreateDialogIndirectParamW(u32 i, const void *t, u32 o, void *p, u32 v) { return create_dlg(i, t, o, p, v, 0, 0); }
u32 API CreateDialogIndirectParamA(u32 i, const void *t, u32 o, void *p, u32 v) { return create_dlg(i, t, o, p, v, 1, 0); }
u32 API CreateDialogParamW(u32 i, const wch *n, u32 o, void *p, u32 v) { const void *t = dlg_res(i, n); return t ? create_dlg(i, t, o, p, v, 0, 0) : 0; }
u32 API CreateDialogParamA(u32 i, const char *n, u32 o, void *p, u32 v) { wch *w = wide_id(n); const void *t = dlg_res(i, w); free_id(w); return t ? create_dlg(i, t, o, p, v, 1, 0) : 0; }
static int box_dlg(u32 i, const void *t, u32 o, void *p, u32 v, int ansi) { if (!t) return -1; if (o && !W(o)) return 0; u32 h = create_dlg(i, t, o, p, v, ansi, 1); return h ? dlg_loop(h, o) : -1; }
iptr API DialogBoxIndirectParamW(u32 i, const void *t, u32 o, void *p, u32 v) { return box_dlg(i, t, o, p, v, 0); }
iptr API DialogBoxIndirectParamA(u32 i, const void *t, u32 o, void *p, u32 v) { return box_dlg(i, t, o, p, v, 1); }
iptr API DialogBoxParamW(u32 i, const wch *n, u32 o, void *p, u32 v) { return box_dlg(i, dlg_res(i, n), o, p, v, 0); }
iptr API DialogBoxParamA(u32 i, const char *n, u32 o, void *p, u32 v) { wch *w = wide_id(n); const void *t = dlg_res(i, w); free_id(w); return box_dlg(i, t, o, p, v, 1); }

// ---- 칸 찾기 ----

u32 API GetDlgItem(u32 h, int id) { WND(w, h, 0); for (Wnd *c = w->child; c; c = c->next) if (c->id == (u32)id) return c->h; SetLastError(1421); return 0; }
int API GetDlgCtrlID(u32 h) { WND(w, h, 0); return is_child(w) ? w->id : 0; }
int API SetDlgItemTextW(u32 h, int id, const wch *s) { u32 c = GetDlgItem(h, id); return c && SetWindowTextW(c, s); }
int API SetDlgItemTextA(u32 h, int id, const char *s) { u32 c = GetDlgItem(h, id); return c && SetWindowTextA(c, s); }
u32 API GetDlgItemTextW(u32 h, int id, wch *s, int n) { u32 c = GetDlgItem(h, id); if (c) return GetWindowTextW(c, s, n); if (n) *s = 0; return 0; }
u32 API GetDlgItemTextA(u32 h, int id, char *s, int n) { u32 c = GetDlgItem(h, id); if (c) return GetWindowTextA(c, s, n); if (n) *s = 0; return 0; }
uptr API (SendDlgItemMessageW)(u32 h, int id, u32 m, uptr a, uptr b) { u32 c = GetDlgItem(h, id); return c ? (SendMessageW)(c, m, a, b) : 0; }
uptr API SendDlgItemMessageA(u32 h, int id, u32 m, uptr a, uptr b) { u32 c = GetDlgItem(h, id); return c ? (SendMessageA)(c, m, a, b) : 0; }
int API SetDlgItemInt(u32 h, int id, u32 v, int sig) { wch t[16], *p = t + 15; *p = 0; int neg = sig && (int)v < 0; if (neg) v = -v; do *--p = '0' + v % 10; while (v /= 10); if (neg) *--p = '-'; return SetDlgItemTextW(h, id, p); }
u32 API GetDlgItemInt(u32 h, int id, int *ok, int sig) { wch t[40]; GetDlgItemTextW(h, id, t, 40); wch *p = t; while (*p == ' ') p++; int neg = sig && *p == '-', n = 0; if (neg) p++; u32 v = 0; for (; *p >= '0' && *p <= '9'; p++, n++) v = v * 10 + *p - '0'; if (ok) *ok = n && !*p; return n && !*p ? neg ? -v : v : 0; }
int API CheckDlgButton(u32 h, int id, u32 v) { SendDlgItemMessageW(h, id, 0xf1, v, 0); return 1; }
u32 API IsDlgButtonChecked(u32 h, int id) { return SendDlgItemMessageW(h, id, 0xf0, 0, 0); }
int API CheckRadioButton(u32 h, int a, int b, int c) { for (int i = a; i <= b; i++) SendDlgItemMessageW(h, i, 0xf1, i == c, 0); return 1; }
/** 대화상자 안의 칸을 차례대로 늘어놓는다(E_CONTROL인 안쪽 대화상자는 그 안까지) */
static int tabs(Wnd *w, Wnd **v, int n) { for (Wnd *c = w->child; c && n < 500; c = c->next) { if (c->ex & E_CONTROL && c->style & S_VIS && !(c->style & S_OFF)) n = tabs(c, v, n); else v[n++] = c; } return n; }
static int can_tab(Wnd *c) { return (c->style & (S_VIS | S_OFF)) == S_VIS; }
u32 API GetNextDlgTabItem(u32 h, u32 c, int back) {
  WND(w, h, 0); Wnd **v = alloc(sizeof *v * 501); int n = tabs(w, v, 0), at = -1; u32 r = 0;
  Wnd *cw = c ? W(c) : NULL;
  while (cw && at < 0) { for (int i = 0; i < n; i++) if (v[i] == cw) at = i; cw = cw->parent; if (!cw || cw == w || cw == desk) break; }
  for (int k = 1; k <= n; k++) { int i = back ? ((at < 0 ? n : at) - k + 2 * n) % n : (at + k) % n; if (v[i]->style & S_TAB && can_tab(v[i])) { r = v[i]->h; break; } }
  release(v); return r ? r : c;
}
u32 API GetNextDlgGroupItem(u32 h, u32 c, int back) {
  WND(w, h, 0); Wnd **v = alloc(sizeof *v * 501); int n = tabs(w, v, 0), at = -1; u32 r = c;
  for (int i = 0; i < n; i++) if (v[i]->h == c) at = i;
  if (at >= 0) { int a = at, b = at + 1; while (a > 0 && !(v[a]->style & S_GROUP)) a--; while (b < n && !(v[b]->style & S_GROUP)) b++; int z = b - a; for (int k = 1; k <= z; k++) { int i = a + ((at - a) + (back ? -k : k) + 2 * z) % z; if (can_tab(v[i]) && !(SendMessageW(v[i]->h, 0x87, 0, 0) & 0x100)) { r = v[i]->h; break; } } }
  release(v); return r;
}
static int mnem(const wch *t, wch c) { for (; t && *t; t++) if (*t == '&') { if (t[1] == '&') t++; else return low(t[1]) == low(c); } return 0; }
static int do_mnemonic(Wnd *w, wch c) {
  Wnd **v = alloc(sizeof *v * 501); int n = tabs(w, v, 0), at = -1, hit_ = 0; u32 f = GetFocus();
  for (int i = 0; i < n; i++) if (v[i]->h == f) at = i;
  for (int k = 1; k <= n && !hit_; k++) {
    int i = (at + k) % n; Wnd *q = v[i]; if (!can_tab(q)) continue;
    u32 code = SendMessageW(q->h, 0x87, 0, 0); if (code & 0x80 && !(code & 0x100)) continue;
    if (!mnem(q->text, c) || same(q->cls->name, L"Static") && q->style & 0x80) continue;
    hit_ = 1; u32 h = q->h;
    if (code & 0x100 || (code & 0x2000 && (q->style & 15) == 7)) { u32 t = 0; for (int j = i + 1; j < n; j++) if (can_tab(v[j]) && !(SendMessageW(v[j]->h, 0x87, 0, 0) & 0x100)) { t = v[j]->h; break; } if (t) dlg_focus(t); }
    else if (code & 0x2000) { dlg_focus(h); SendMessageW(h, 0xf5, 0, 0); }
    else dlg_focus(h);
  }
  release(v); return hit_;
}
int API IsDialogMessageW(u32 h, Msg *m) {
  Wnd *w = W(h); if (!w || (m->h != h && !IsChild(h, m->h))) return 0;
  if (hooks && CallMsgFilterW(m, 0)) return 1;
  u32 code = m->m >= 0x100 && m->m <= 0x106 ? SendMessageW(m->h, 0x87, m->w, (u32)m) : 0;
  switch (m->m) {
    case 0x100: {
      if (code & 4) break;
      int sh = keys[16] >> 7; u32 to;
      switch (m->w) {
        case 9: if (code & 2) break; to = GetNextDlgTabItem(h, GetFocus(), sh); if (to) { dlg_focus(to); set_def(h, to); } return 1;
        case 0x25: case 0x26: case 0x27: case 0x28: if (code & 1) break;
          to = GetNextDlgGroupItem(h, GetFocus(), m->w <= 0x26); if (to && to != GetFocus()) { u32 k = SendMessageW(to, 0x87, 0, 0); dlg_focus(to); if (k & 0x40) SendMessageW(to, 0xf5, 0, 0); set_def(h, to); } return 1;
        case 13: case 27: {
          int id = 2; if (m->w == 13) { u32 f = GetFocus(), k = f ? SendMessageW(f, 0x87, 0, 0) : 0; if (f && k & 0x30 && IsChild(h, f)) id = GetDlgCtrlID(f); else { u32 r = SendMessageW(h, 0x400, 0, 0); id = r >> 16 == 0x534b ? (u16)r : 1; } }
          u32 c = GetDlgItem(h, id); if (c && W(c)->style & S_OFF) MessageBeep(0); else SendMessageW(h, 0x111, id & 0xffff, c); return 1; }
      }
      break; }
    case 0x102: if (code & 0x84) break; if (m->w == 9 || m->w == 13 || m->w == 27) return 1; if (m->w != 32 && do_mnemonic(w, m->w)) return 1; break;
    case 0x106: if (do_mnemonic(w, m->w)) return 1; break;
  }
  TranslateMessage(m); DispatchMessageW(m);
  return 1;
}
int API IsDialogMessageA(u32 h, Msg *m) { return IsDialogMessageW(h, m); }
int API DlgDirListW(u32 h, wch *p, int l, int s, u32 t) { return 0; }
int API DlgDirListA(u32 h, char *p, int l, int s, u32 t) { return 0; }
