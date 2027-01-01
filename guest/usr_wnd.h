// 창 종류 등록, 만들기, 없애기, 옮기기, 보이기

static struct { u32 proc; int uni; } odd[512]; static int nodd; // 두 글자 체계 사이를 잇는 함수 번호
/** 글자 체계가 다른 쪽에 넘겨줄 창 함수 번호 */
static u32 proc_out(u32 p, int uni, int want) {
  if (uni == want || !p) return p;
  for (int i = 0; i < nodd; i++) if (odd[i].proc == p && odd[i].uni == uni) return 0xffff0000 | i;
  odd[nodd].proc = p; odd[nodd].uni = uni;
  return 0xffff0000 | nodd++;
}
static u32 proc_in(u32 p, int *uni) { if (p >> 16 == 0xffff && (int)(p & 0xffff) < nodd) { *uni = odd[p & 0xffff].uni; return odd[p & 0xffff].proc; } return p; }

// ---- 창 종류 ----

static Class *class_find(const wch *n, u32 inst) {
  Class *any = NULL;
  for (Class *c = classes; c; c = c->next)
    if (IS_ID(n) ? c->atom == (u16)(u32)n : same(c->name, n)) { if (c->inst == inst || c->own || c->style & 0x4000) return c; if (!any) any = c; }
  return any;
}
static u16 reg_class(const ClassW *c, int uni) {
  u32 inst = c->inst ? c->inst : GetModuleHandleW(NULL);
  for (Class *k = classes; k; k = k->next) if (k->inst == inst && !k->own && (IS_ID(c->name) ? k->atom == (u16)(u32)c->name : same(k->name, c->name))) { SetLastError(1410); return 0; }
  Class *k = alloc(sizeof *k + c->cx + 4);
  if (IS_ID(c->name)) GlobalGetAtomNameW((u32)c->name, k->name, 80); else put_text(k->name, c->name, 80);
  k->atom = IS_ID(c->name) ? (u32)c->name : GlobalAddAtomW(k->name);
  k->uni = uni; k->own = inst == self; k->style = c->style; k->proc = (u32)c->proc; k->proc = proc_in(k->proc, &uni); k->uni = uni;
  k->cx = c->cx; k->wx = c->wx; k->inst = inst; k->icon = c->icon; k->small = c->small; k->cursor = c->cursor; k->brush = c->brush;
  k->menu = c->menu && !IS_ID(c->menu) ? copy_of(c->menu) : (wch *)c->menu;
  k->next = classes; classes = k;
  return k->atom;
}
u16 API RegisterClassExW(const ClassW *c) { return reg_class(c, 1); }
u16 API RegisterClassExA(const ClassW *c) { ClassW t = *c; t.name = wide_id((char *)c->name); t.menu = wide_id((char *)c->menu); u16 r = reg_class(&t, 0); free_id((void *)t.name); free_id((void *)t.menu); return r; }
#define PLAIN PICK(36, 64) // 크기 칸이 없는 옛 모양(WNDCLASS)은 첫 칸이 style이고, 창 함수부터는 새 모양과 같다
static ClassW class_in(const u8 *c) { ClassW t = {sizeof t}; t.style = *(u32 *)c; memcpy(&t.proc, c + sizeof(void *), PLAIN); return t; }
static void class_out(u8 *o, const ClassW *t) { *(u32 *)o = t->style; memcpy(o + sizeof(void *), &t->proc, PLAIN); }
u16 API RegisterClassW(const void *c) { ClassW t = class_in(c); return reg_class(&t, 1); }
u16 API RegisterClassA(const void *c) { ClassW t = class_in(c); return RegisterClassExA(&t); }
int API UnregisterClassW(const wch *n, u32 inst) {
  for (Class **p = &classes; *p; p = &(*p)->next) if (!(*p)->own && (IS_ID(n) ? (*p)->atom == (u16)(u32)n : same((*p)->name, n))) {
    for (int i = 0; i < 4096; i++) if (wnds[i] && wnds[i]->cls == *p) { SetLastError(1412); return 0; }
    *p = (*p)->next; return 1;
  }
  SetLastError(1411);
  return 0;
}
int API UnregisterClassA(const char *n, u32 inst) { wch *w = wide_id(n); int r = UnregisterClassW(w, inst); free_id(w); return r; }
static u32 class_info(u32 inst, const wch *n, ClassW *o, int uni) {
  Class *c = class_find(n, inst);
  if (!c) { SetLastError(1411); return 0; }
  int u = c->uni;
  *o = (ClassW){sizeof(ClassW), c->style, (void *)proc_out(c->proc, u, uni), c->cx, c->wx, inst, c->icon, c->cursor, c->brush, c->menu, n, c->small};
  return c->atom;
}
int API GetClassInfoExW(u32 i, const wch *n, ClassW *o) { return class_info(i, n, o, 1); }
int API GetClassInfoW(u32 i, const wch *n, void *o) { ClassW t; int r = class_info(i, n, &t, 1); if (r) class_out(o, &t); return r; }
int API GetClassInfoExA(u32 i, const char *n, ClassW *o) { wch *w = wide_id(n); int r = class_info(i, w, o, 0); o->name = (wch *)n; free_id(w); return r; }
int API GetClassInfoA(u32 i, const char *n, void *o) { ClassW t; int r = GetClassInfoExA(i, n, &t); if (r) class_out(o, &t); return r; }
int API GetClassNameW(u32 h, wch *p, int n) { WND(w, h, 0); put_text(p, w->cls->name, n); return lenw(p); }
int API GetClassNameA(u32 h, char *p, int n) { WND(w, h, 0); int i = 0; for (; w->cls->name[i] && i < n - 1; i++) p[i] = w->cls->name[i]; if (n) p[i] = 0; return i; }
u32 API RealGetWindowClassW(u32 h, wch *p, u32 n) { return GetClassNameW(h, p, n); }
static u32 class_long(u32 h, int i, u32 *set, int uni) {
  WND(w, h, 0);
  Class *c = w->cls;
  u32 *p, old;
  switch (i) {
    case -8: p = (u32 *)&c->menu; break; case -10: p = &c->brush; break; case -12: p = &c->cursor; break; case -14: p = &c->icon; break; case -34: p = &c->small; break;
    case -16: p = &c->inst; break; case -18: p = (u32 *)&c->wx; break; case -20: p = (u32 *)&c->cx; break; case -26: p = &c->style; break; case -32: return c->atom;
    case -24: old = proc_out(c->proc, c->uni, uni); if (set) { int u = uni; c->proc = proc_in(*set, &u); c->uni = u; } return old;
    default: if (i < 0 || i + 4 > c->cx) { SetLastError(1413); return 0; } p = (u32 *)((u8 *)c->extra + i);
  }
  old = *p;
  if (set) *p = *set;
  return old;
}
u32 API GetClassLongW(u32 h, int i) { return class_long(h, i, NULL, 1); }
u32 API GetClassLongA(u32 h, int i) { return class_long(h, i, NULL, 0); }
u32 API SetClassLongW(u32 h, int i, u32 v) { return class_long(h, i, &v, 1); }
u32 API SetClassLongA(u32 h, int i, u32 v) { return class_long(h, i, &v, 0); }
#ifdef _WIN64
// 주소가 들어가는 칸은 이 이름으로 읽고 쓴다. 정해진 칸은 앞 4바이트만 뜻이 있고, 프로그램이 덤으로 잡은 자리는 8바이트를 다 쓴다.
static uptr class_ptr(u32 h, int i, uptr *set, int uni) {
  if (i < 0) { u32 v = set ? *set : 0; return class_long(h, i, set ? &v : NULL, uni); }
  WND(w, h, 0);
  if (i + 8 > w->cls->cx) { SetLastError(1413); return 0; }
  uptr *p = (uptr *)((u8 *)w->cls->extra + i), old = *p; if (set) *p = *set; return old;
}
uptr API GetClassLongPtrW(u32 h, int i) { return class_ptr(h, i, NULL, 1); }
uptr API GetClassLongPtrA(u32 h, int i) { return class_ptr(h, i, NULL, 0); }
uptr API SetClassLongPtrW(u32 h, int i, uptr v) { return class_ptr(h, i, &v, 1); }
uptr API SetClassLongPtrA(u32 h, int i, uptr v) { return class_ptr(h, i, &v, 0); }
#endif
u16 API GetClassWord(u32 h, int i) { return class_long(h, i, NULL, 1); }

// ---- 창이 가진 값 ----

static u32 wnd_long(u32 h, int i, u32 *set, int uni) {
  WND(w, h, 0);
  u32 old;
  switch (i) {
    case -4: old = proc_out(w->proc, w->uni, uni); if (set) { int u = uni; w->proc = proc_in(*set, &u); w->uni = u; } return old;
    case -6: old = w->inst; if (set) w->inst = *set; return old;
    case -8: if (is_child(w)) { old = HW(w->parent == desk ? NULL : w->parent); if (set) SetParent(h, *set); } else { old = HW(w->owner); if (set) w->owner = W(*set); } return old;
    case -12: old = is_child(w) ? w->id : w->menu; if (set) { if (is_child(w)) w->id = *set; else w->menu = *set; } return old;
    case -16: case -20: {
      u32 *p = i == -16 ? &w->style : &w->ex;
      old = *p;
      if (set) {
        u32 s[2] = {old, *set};
        SendMessageW(h, 0x7c, i, (u32)s);
        if (i == -16) s[1] = (s[1] & ~0) ;
        int vis = (s[0] ^ s[1]) & S_VIS && i == -16;
        *p = s[1];
        SendMessageW(h, 0x7d, i, (u32)s);
        if (vis && !is_child(w)) present();
      }
      return old; }
    case -21: old = w->user; if (set) w->user = *set; return old;
  }
  if (i < 0 || i + 4 > w->cls->wx) { SetLastError(1413); return 0; }
  old = *(u32 *)(w->extra + i);
  if (set) *(u32 *)(w->extra + i) = *set;
  return old;
}
u32 API GetWindowLongW(u32 h, int i) { return wnd_long(h, i, NULL, 1); }
u32 API GetWindowLongA(u32 h, int i) { return wnd_long(h, i, NULL, 0); }
u32 API SetWindowLongW(u32 h, int i, u32 v) { return wnd_long(h, i, &v, 1); }
u32 API SetWindowLongA(u32 h, int i, u32 v) { return wnd_long(h, i, &v, 0); }
#ifdef _WIN64
static uptr wnd_ptr(u32 h, int i, uptr *set, int uni) {
  if (i < 0 && i != -21) { u32 v = set ? *set : 0; return wnd_long(h, i, set ? &v : NULL, uni); }
  WND(w, h, 0);
  if (i >= 0 && i + 8 > w->cls->wx) { SetLastError(1413); return 0; }
  uptr *p = i < 0 ? &w->user : (uptr *)(w->extra + i), old = *p; if (set) *p = *set; return old;
}
uptr API GetWindowLongPtrW(u32 h, int i) { return wnd_ptr(h, i, NULL, 1); }
uptr API GetWindowLongPtrA(u32 h, int i) { return wnd_ptr(h, i, NULL, 0); }
uptr API SetWindowLongPtrW(u32 h, int i, uptr v) { return wnd_ptr(h, i, &v, 1); }
uptr API SetWindowLongPtrA(u32 h, int i, uptr v) { return wnd_ptr(h, i, &v, 0); }
#endif
u16 API GetWindowWord(u32 h, int i) { WND(w, h, 0); return i >= 0 && i + 2 <= w->cls->wx ? *(u16 *)(w->extra + i) : i == -6 ? w->inst : i == -12 ? w->id : i == -8 ? HW(w->parent) : 0; }
u16 API SetWindowWord(u32 h, int i, u16 v) { WND(w, h, 0); u16 o = 0; if (i >= 0 && i + 2 <= w->cls->wx) { o = *(u16 *)(w->extra + i); *(u16 *)(w->extra + i) = v; } return o; }
int API IsWindowUnicode(u32 h) { WND(w, h, 0); return w->uni; }

// ---- 자리와 크기 ----

static int frame(u32 st, u32 ex) {
  int b = 0;
  if (st & S_THICK && !(st & S_MIN)) b = 4;
  else if (ex & E_DLG || (st & S_CAP) == S_CAP || (st & S_DLG)) b = 3;
  else if (st & S_BORDER) b = 1;
  if (ex & E_STATIC) b++;
  return b;
}
static int caption(u32 st, u32 ex) { return (st & S_CAP) == S_CAP ? ex & E_TOOL ? 20 : CAPTION : 0; }
int API AdjustWindowRectEx(Rect *r, u32 st, int menu, u32 ex) {
  int b = frame(st, ex) + (ex & E_CLIENT ? 2 : 0);
  r->l -= b; r->r += b; r->b += b; r->t -= b + caption(st, ex) + (menu ? MENU_H : 0);
  if (st & S_V) r->r += 0;
  return 1;
}
int API AdjustWindowRect(Rect *r, u32 st, int menu) { return AdjustWindowRectEx(r, st, menu, 0); }
/** 창 네모에서 안쪽 네모를 구한다(WM_NCCALCSIZE) */
static void nc_size(Wnd *w, Rect *r) {
  int b = frame(w->style, w->ex);
  Rect o = *r;
  r->l += b; r->t += b; r->r -= b; r->b -= b;
  r->t += caption(w->style, w->ex);
  if (!is_child(w) && w->menu) r->t += menu_layout(w, r->r - r->l, NULL);
  if (w->ex & E_CLIENT) { r->l += 2; r->t += 2; r->r -= 2; r->b -= 2; }
  if (w->style & S_V && r->r - r->l > BAR) { if (w->ex & 0x4000) r->l += BAR; else r->r -= BAR; }
  if (w->style & S_H && r->b - r->t > BAR) r->b -= BAR;
  if (r->r < r->l) r->r = r->l;
  if (r->b < r->t) r->b = r->t;
}
static void shift_tree(Wnd *w, int dx, int dy) { shift(&w->win, dx, dy); shift(&w->cli, dx, dy); if (w->updh) OffsetRgn(w->updh, dx, dy); for (Wnd *c = w->child; c; c = c->next) shift_tree(c, dx, dy); }
static void unlink_wnd(Wnd *w) { if (!w->parent) return; for (Wnd **p = &w->parent->child; *p; p = &(*p)->next) if (*p == w) { *p = w->next; break; } w->next = NULL; }
/** after: 0 맨 위, 1 맨 아래, -1 늘 위, -2 늘 위 풀기, 아니면 그 창 바로 아래 */
static void link_wnd(Wnd *w, u32 after) {
  Wnd **p = &w->parent->child;
  if (after == TOPMOST) w->ex |= E_TOP;
  else if (after == (u32)-2) w->ex &= ~E_TOP;
  if (after == 1) { w->ex &= ~E_TOP; while (*p) p = &(*p)->next; }
  else if (after && after != TOPMOST && after != (u32)-2) { Wnd *a = W(after); while (*p && *p != a) p = &(*p)->next; if (*p) p = &(*p)->next; if (a && a->ex & E_TOP && w->parent == desk && !(w->ex & E_TOP) && *p && (*p)->ex & E_TOP) while (*p && (*p)->ex & E_TOP) p = &(*p)->next; }
  else if (!(w->ex & E_TOP)) while (*p && (*p)->ex & E_TOP && w->parent == desk) p = &(*p)->next;
  w->next = *p; *p = w;
}
static void change_pos(Wnd *w, Pos *p) {
  Wnd *par = w->parent ? w->parent : desk;
  int ox = par->cli.l, oy = par->cli.t;
  if (!(p->flags & 0x400)) SendMessageW(w->h, 0x46, 0, (u32)p);
  if (w->dead) return;
  Rect old = w->win, oldc = w->cli, now = old;
  int was = seen(w);
  if (!(p->flags & 2)) { now.l = p->x + ox; now.t = p->y + oy; now.r = now.l + old.r - old.l; now.b = now.t + old.b - old.t; }
  if (!(p->flags & 1)) { now.r = now.l + MAX(0, p->cx); now.b = now.t + MAX(0, p->cy); }
  if (now.l == old.l && now.t == old.t) p->flags |= 2;
  if (now.r - now.l == old.r - old.l && now.b - now.t == old.b - old.t) p->flags |= 1;
  if (p->flags & 0x40 && w->style & S_VIS) p->flags &= ~0x40;
  if (p->flags & 0x80 && !(w->style & S_VIS)) p->flags &= ~0x80;
  int moved = !(p->flags & 2), sized = !(p->flags & 1), z = 0;
  p->x = now.l - ox; p->y = now.t - oy; p->cx = now.r - now.l; p->cy = now.b - now.t;
  u32 gone = 0;
  if (was && is_child(w) && !(p->flags & 8)) { gone = CreateRectRgnIndirect(&old); }
  if (!(p->flags & 4) && w->parent) {
    Wnd *next = w->next, *first = w->parent->child;
    if (p->after != w->h) { unlink_wnd(w); link_wnd(w, p->after); }
    z = next != w->next || first != w->parent->child;
    if (!z && !(p->flags & 0x80)) p->flags |= 4;
    // 딸린 창은 늘 주인 위에 있다
    if (z && !is_child(w) && !(p->flags & 0x200)) for (Wnd *o = desk->child, *n; o; o = n) { n = o->next; if (o->owner == w && o != w) { Wnd *q = desk->child; while (q && q != o && q != w) q = q->next; if (q == w) { unlink_wnd(o); Wnd **pp = &desk->child; while (*pp != w) pp = &(*pp)->next; o->next = w; *pp = o; } } }
  }
  if (moved || sized || p->flags & 0x20) {
    Rect cli;
    if (sized || p->flags & 0x20) {
      struct { Rect r[3]; Pos *p; } nc = {{now, old, oldc}, p};
      for (int i = 0; i < 3; i++) shift(&nc.r[i], -ox, -oy);
      SendMessageW(w->h, 0x83, 1, (u32)&nc);
      cli = nc.r[0]; shift(&cli, ox, oy);
    } else { cli = oldc; shift(&cli, now.l - old.l, now.t - old.t); }
    for (Wnd *c = w->child; c; c = c->next) shift_tree(c, cli.l - oldc.l, cli.t - oldc.t);
    if (w->updh) OffsetRgn(w->updh, cli.l - oldc.l, cli.t - oldc.t);
    w->win = now; w->cli = cli;
  }
  if (p->flags & 0x40) w->style |= S_VIS;
  if (p->flags & 0x80) { w->style &= ~S_VIS; if (w->updh) SetRectRgn(w->updh, 0, 0, 0, 0); }
  int show = seen(w), same_client = w->cli.r - w->cli.l == oldc.r - oldc.l && w->cli.b - w->cli.t == oldc.b - oldc.t;
  if (is_child(w)) { if (moved || sized || z || p->flags & 0xc0) refresh_dcs(top_of(w)); }
  else if (w->parent == desk) { if (show || w->bmp) { surface(w); } refresh_dcs(w); }
  if (!(p->flags & 8)) {
    if (gone) {
      if (moved || sized || z || p->flags & 0x80) {
        if (show && !(w->ex & E_CLEAR) && !z) { u32 t = CreateRectRgnIndirect(&w->win); CombineRgn(gone, gone, t, 4); DeleteObject(t); }
        invalidate(w->parent, gone, 0x85 | (0));
      }
      DeleteObject(gone);
    }
    if (show) {
      if (p->flags & 0x40) invalidate(w, 0, 0x485);
      else if (is_child(w) ? moved || sized || z || p->flags & 0x20 : sized || p->flags & 0x20) {
        if (is_child(w) && (moved || z || p->flags & 0x100)) invalidate(w, 0, 0x485);
        else {
          w->ncdirty = 1;
          if (!same_client || p->flags & 0x20 || memcmp(&oldc, &w->cli, 16)) {
            if (w->cls->style & 3 || p->flags & 0x100 || oldc.l != w->cli.l || oldc.t != w->cli.t || oldc.r == oldc.l) invalidate(w, 0, 0x405);
            else {
              u32 a = CreateRectRgnIndirect(&w->cli), b = CreateRectRgnIndirect(&oldc);
              if (CombineRgn(a, a, b, 4) != 1) invalidate(w, a, 0x405);
              DeleteObject(a); DeleteObject(b);
            }
          }
        }
      }
    }
  } else if (gone) DeleteObject(gone);
  if (!is_child(w)) present();
  if (!(p->flags & 0x10) && !is_child(w) && w->style & S_VIS && !w->dead) set_active(w, 0);
  if (w->dead) return;
  // 안쪽 크기와 자리가 그대로면 그렇다고 적어 준다. 이 표시가 있으면 WM_SIZE와 WM_MOVE가 가지 않는다
  p->flags = p->flags & ~0x1800 | (same_client ? 0x800 : 0) | (oldc.l == w->cli.l && oldc.t == w->cli.t ? 0x1000 : 0);
  if (!(p->flags & 0x400) || moved || sized || p->flags & 0xe0) if ((p->flags & 0xe7) != 7 || p->flags & 0x20) SendMessageW(w->h, 0x47, 0, (u32)p);
}
int API SetWindowPos(u32 h, u32 after, int x, int y, int cx, int cy, u32 f) {
  WND(w, h, 0);
  if (w == desk) return 0;
  Pos p = {h, after, x, y, cx, cy, f};
  change_pos(w, &p);
  return 1;
}
int API MoveWindow(u32 h, int x, int y, int cx, int cy, int paint) { return SetWindowPos(h, 0, x, y, cx, cy, 0x14 | (paint ? 0 : 8)); }
typedef struct { int n, cap; Pos *p; } Defer;
u32 API BeginDeferWindowPos(int n) { Defer *d = alloc(sizeof *d); return (u32)d; }
u32 API DeferWindowPos(Defer *d, u32 h, u32 after, int x, int y, int cx, int cy, u32 f) { if (!d) return 0; if (d->n == d->cap) d->p = resize(d->p, (d->cap += 16) * sizeof(Pos)); d->p[d->n++] = (Pos){h, after, x, y, cx, cy, f}; return (u32)d; }
int API EndDeferWindowPos(Defer *d) { if (!d) return 0; for (int i = 0; i < d->n; i++) { Wnd *w = W(d->p[i].h); if (w) change_pos(w, &d->p[i]); } release(d->p); release(d); return 1; }

int API GetClientRect(u32 h, Rect *r) { WND(w, h, 0); *r = (Rect){0, 0, w->cli.r - w->cli.l, w->cli.b - w->cli.t}; return 1; }
int API GetWindowRect(u32 h, Rect *r) { WND(w, h, 0); *r = w->win; return 1; }
int API ClientToScreen(u32 h, Pt *p) { WND(w, h, 0); p->x += w->cli.l; p->y += w->cli.t; return 1; }
int API ScreenToClient(u32 h, Pt *p) { WND(w, h, 0); p->x -= w->cli.l; p->y -= w->cli.t; return 1; }
int API MapWindowPoints(u32 a, u32 b, Pt *p, u32 n) {
  Wnd *f = a ? W(a) : desk, *t = b ? W(b) : desk;
  if (!f || !t) return 0;
  int dx = f->cli.l - t->cli.l, dy = f->cli.t - t->cli.t;
  while (n--) { p->x += dx; p->y += dy; p++; }
  return PACK(dx, dy);
}
u32 API GetParent(u32 h) { WND(w, h, 0); if (w->style & S_POPUP) return HW(w->owner); return is_child(w) ? HW(w->parent) : 0; }
u32 API GetAncestor(u32 h, u32 f) { WND(w, h, 0); if (w == desk) return 0; if (f == 1) return HW(w->parent); w = top_of(w); if (f == 3) while (w->owner) w = top_of(w->owner); return w->h; }
u32 API GetWindow(u32 h, u32 k) {
  WND(w, h, 0);
  Wnd *p = w->parent ? w->parent->child : w, *r = NULL;
  switch (k) { case 0: r = p; break; case 1: for (r = w; r->next; r = r->next); break; case 2: r = w->next; break; case 3: if (p != w) for (r = p; r && r->next != w; r = r->next); break; case 4: r = w->owner; break; case 5: r = w->child; break;
    case 6: r = w; for (Wnd *o = desk->child; o; o = o->next) if (o->owner == w && o->style & S_VIS) { r = o; break; } }
  return HW(r);
}
u32 API GetTopWindow(u32 h) { Wnd *w = h ? W(h) : desk; return w ? HW(w->child) : 0; }
u32 API GetNextWindow(u32 h, u32 k) { return GetWindow(h, k); }
int API IsWindow(u32 h) { return W(h) != NULL; }
int API IsChild(u32 p, u32 h) { Wnd *a = W(p), *w = W(h); if (!a || !w) return 0; while (w && is_child(w)) { w = w->parent; if (w == a) return 1; } return 0; }
int API IsWindowVisible(u32 h) { WND(w, h, 0); return seen(w); }
int API IsWindowEnabled(u32 h) { WND(w, h, 0); return !(w->style & S_OFF); }
int API IsIconic(u32 h) { WND(w, h, 0); return !!(w->style & S_MIN); }
int API IsZoomed(u32 h) { WND(w, h, 0); return !!(w->style & S_MAX); }
int API IsHungAppWindow(u32 h) { return 0; }
u32 API GetWindowThreadProcessId(u32 h, u32 *p) { WND(w, h, 0); if (p) *p = w->pid; return w->tid ? w->tid : w->pid ? w->pid + 4 : 0; }
u32 API GetDesktopWindow(void) { return desk->h; }
u32 API GetShellWindow(void) { return shell[1]->h; }
u32 API SetParent(u32 h, u32 p) {
  WND(w, h, 0);
  Wnd *np = p == (u32)-3 ? hidden : p ? W(p) : desk, *old = w->parent;
  if (!np) return 0;
  int vis = w->style & S_VIS;
  if (vis) ShowWindow(h, 0);
  int x = w->win.l - old->cli.l, y = w->win.t - old->cli.t;
  unlink_wnd(w);
  w->parent = np; link_wnd(w, 0);
  shift_tree(w, np->cli.l + x - w->win.l, np->cli.t + y - w->win.t);
  if (vis) ShowWindow(h, 5);
  return HW(old == desk ? desk : old);
}
int API EnableWindow(u32 h, int on) {
  WND(w, h, 0);
  int was = !!(w->style & S_OFF);
  if (was == !on) return was;
  if (!on) SendMessageW(h, 0x1f, 0, 0);
  if (on) w->style &= ~S_OFF; else w->style |= S_OFF;
  if (!on) { Queue *q = queue_of(w->tid); if (q->focus == h || IsChild(h, q->focus)) SetFocus(0); if (q->capture == h) ReleaseCapture(); }
  SendMessageW(h, 0xa, on != 0, 0);
  return was;
}
static void min_max(Wnd *w, int *v) { // MINMAXINFO: 예약, 최대 크기, 최대일 때 자리, 가장 작게, 가장 크게
  int b = frame(w->style, w->ex);
  Rect d = w->parent && w->parent != desk ? w->parent->cli : desk->win;
  int t[10] = {0, 0, d.r - d.l + 2 * b, d.b - d.t + 2 * b, -b, -b, w->style & S_CAP ? 132 : 2 * b, w->style & S_CAP ? CAPTION + 2 * b : 2 * b, SCREEN_W + 12, SCREEN_H + 12};
  memcpy(v, t, 40);
  SendMessageW(w->h, 0x24, 0, (u32)v);
}
/** 쓰던 창이 사라질 때 다음 창에 자리를 넘긴다 */
static void leave(Wnd *w) {
  u32 h = w->h; Wnd *n = w->owner && w->owner->style & S_VIS ? w->owner : NULL;
  if (!n) for (n = desk->child; n; n = n->next) if (n != w && n->style & S_VIS && !(n->style & (S_OFF | S_MIN | S_CHILD)) && !(n->ex & E_TOOL)) break;
  if (n) { set_active(n, 0); return; }
  mine()->active = 0; front = 0; ZhFront(0);
  SendMessageW(h, 0x86, 0, 0); if (W(h)) SendMessageW(h, 6, 0, 0); if (W(h)) SendMessageW(h, 0x1c, 0, 0);
}
int API ShowWindow(u32 h, int c) {
  WND(w, h, 0);
  int was = !!(w->style & S_VIS);
  if (c == 10 || c == 11) c = 1;
  if (!c) {
    if (!was) return 0;
    SendMessageW(h, 0x18, 0, 0);
    if (is_child(w) && !seen(w->parent)) { w->style &= ~S_VIS; goto off; } // 부모가 안 보이면 표시만 바꾼다
    SetWindowPos(h, 0, 0, 0, 0, 0, is_child(w) ? 0x97 : 0x83);
    if (!is_child(w) && (front == h || mine()->active == h)) leave(w);
  off:;
    Queue *q = queue_of(w->tid); if (q->focus == h || IsChild(h, q->focus)) SetFocus(is_child(w) ? HW(w->parent) : 0);
    return was;
  }
  int small = c == 2 || c == 6 || c == 7 || c == 11, big = c == 3, back = c == 1 || c == 9 || c == 4;
  Pos p = {h, 0, 0, 0, 0, 0, 0x43};
  int first = !was;
  if (small && !(w->style & S_MIN)) { if (!(w->style & S_MAX)) w->normal = w->win; w->wasmax = !!(w->style & S_MAX); w->style = (w->style & ~S_MAX) | S_MIN; p.flags = 0x8054 | 0x20; p.x = -32000; p.y = -32000; p.cx = 160; p.cy = CAPTION; }
  else if (big && !(w->style & S_MAX)) {
    if (!(w->style & S_MIN)) w->normal = w->win;
    w->style = (w->style & ~S_MIN) | S_MAX;
    int v[10]; min_max(w, v);
    p = (Pos){h, 0, v[4], v[5], v[2], v[3], 0x8060};
  } else if (back && w->style & (S_MIN | S_MAX)) {
    if (w->style & S_MIN && w->wasmax && c == 9) { w->style = (w->style & ~S_MIN); int v[10]; w->style |= S_MAX; min_max(w, v); p = (Pos){h, 0, v[4], v[5], v[2], v[3], 0x8060}; }
    else { w->style &= ~(S_MIN | S_MAX); Rect n = w->normal; Wnd *q = w->parent; shift(&n, -q->cli.l, -q->cli.t); p = (Pos){h, 0, n.l, n.t, n.r - n.l, n.b - n.t, 0x8060}; }
  } else if (was && c != 5 && c != 1) return was;
  if (c == 4 || c == 8 || c == 7 || is_child(w)) p.flags |= 0x14;
  if (first) SendMessageW(h, 0x18, 1, 0);
  if (w->dead) return was;
  if (first && is_child(w) && !seen(w->parent) && p.flags & 1) { w->style |= S_VIS; return was; }
  change_pos(w, &p);
  if (!w->shown && !w->dead) { w->shown = 1; int t = w->style & S_MIN ? 1 : w->style & S_MAX ? 2 : 0; SendMessageW(h, 5, t, PACK(w->cli.r - w->cli.l, w->cli.b - w->cli.t)); if (!w->dead) { Wnd *q = w->parent; SendMessageW(h, 3, 0, PACK(w->cli.l - q->cli.l, w->cli.t - q->cli.t)); } }
  return was;
}
int API ShowWindowAsync(u32 h, int c) { ShowWindow(h, c); return 1; }
int API CloseWindow(u32 h) { ShowWindow(h, 6); return 1; }
int API OpenIcon(u32 h) { ShowWindow(h, 9); return 1; }
int API ShowOwnedPopups(u32 h, int on) { for (Wnd *o = desk->child, *n; o; o = n) { n = o->next; if (HW(o->owner) == h) { if (!on && o->style & S_VIS) { ShowWindow(o->h, 0); o->hot = 1; } else if (on && o->hot) { o->hot = 0; ShowWindow(o->h, 8); } } } return 1; }
static Rect *room(Wnd *w) { return w->parent ? &w->parent->cli : &w->cli; } // 바탕 화면의 창에는 부모가 없다. 그때는 자기 자리가 기준이다
int API GetWindowPlacement(u32 h, u32 *p) {
  WND(w, h, 0);
  p[1] = w->wasmax && w->style & S_MIN ? 2 : 0;
  p[2] = !(w->style & S_VIS) && !(w->style & (S_MIN | S_MAX)) ? 1 : w->style & S_MIN ? 2 : w->style & S_MAX ? 3 : 1;
  p[3] = p[4] = p[5] = p[6] = -1;
  Rect n = w->style & (S_MIN | S_MAX) ? w->normal : w->win;
  shift(&n, -room(w)->l, -room(w)->t);
  memcpy(p + 7, &n, 16);
  return 1;
}
int API SetWindowPlacement(u32 h, const u32 *p) {
  WND(w, h, 0);
  Rect n = *(Rect *)(p + 7);
  if (w->style & (S_MIN | S_MAX) || p[2] == 3) { w->normal = n; shift(&w->normal, room(w)->l, room(w)->t); }
  if (!(w->style & (S_MIN | S_MAX))) SetWindowPos(h, 0, n.l, n.t, n.r - n.l, n.b - n.t, 0x14);
  ShowWindow(h, p[2]);
  return 1;
}
int API SetWindowRgn(u32 h, u32 g, int re) { WND(w, h, 0); if (w->rgn) DeleteObject(w->rgn); w->rgn = g; refresh_dcs(top_of(w)); if (re) invalidate(w, 0, 0x485); return 1; }
int API GetWindowRgn(u32 h, u32 g) { WND(w, h, 0); return w->rgn ? CombineRgn(g, w->rgn, 0, 5) : 0; }

// ---- 만들기와 없애기 ----

static int cascade;
static u32 create(u32 ex, const wch *cn, const wch *name, u32 st, int x, int y, int cx, int cy, u32 par, u32 menu, u32 inst, void *param, int uni, const void *cs_name, const void *cs_cls) {
  Class *c = class_find(cn, inst);
  if (!c && !IS_ID(cn) && !GetModuleHandleW(L"comctl32.dll") && LoadLibraryW(L"comctl32.dll")) c = class_find(cn, inst); // 새 윈도우는 공용 부품의 이름을 보면 comctl32를 스스로 올린다
  if (!c) { SetLastError(1407); return 0; }
  Wnd *p = par == (u32)-3 ? hidden : par ? W(par) : NULL;
  if (par && !p) { SetLastError(1400); return 0; }
  if ((st & (S_CHILD | S_POPUP)) == S_CHILD && !p) { SetLastError(1406); return 0; }
  Wnd *w = alloc(sizeof *w + MAX(c->wx, PICK(30, 48)) + 8); // 대화 상자용 자리를 안 잡은 클래스로도 대화 상자를 만들 수 있으니 늘 그만큼은 둔다
  static u32 last = 16;
  int i = 0;
  for (int k = 0; k < 4096; k++) { last = (last + 1) & 4095; if (last > 9 && !wnds[last]) { i = last; break; } }
  if (!i) return 0;
  wnds[i] = w;
  static u32 gen = 2;
  w->h = 0x10000 * gen | i << 1;
  w->tid = fs_get(TID); w->pid = GetCurrentProcessId();
  w->cls = c; w->proc = c->proc; w->uni = c->uni; w->inst = inst;
  if (c->style & 0x40 && (st & S_CHILD) == 0) ;
  int child = (st & (S_CHILD | S_POPUP)) == S_CHILD;
  if (!child && !(st & S_POPUP)) st |= S_CAP | S_SIBS;
  else if (!child) st |= S_SIBS;
  if ((st & S_CAP) == S_CAP && !(st & S_CHILD) || st & S_THICK) if (!(ex & 0x20000)) ex |= 0x100;
  if ((st & S_DLG) && !(st & S_THICK) && !child) ;
  w->style = st & ~(S_VIS | S_MIN | S_MAX); w->ex = ex;
  if (child || p == hidden) { w->parent = p; w->id = menu; } else { w->parent = desk; w->owner = p && p != desk ? top_of(p) : NULL; if (w->owner && w->owner->ex & E_TOP) w->ex |= E_TOP; }
  w->sysmenu = 0;
  int def = x == (int)0x80000000, defs = cx == (int)0x80000000, showcmd = y;
  if (def) { x = y = 0; if (!child) { x = 60 + 26 * (cascade % 8); y = 40 + 26 * (cascade++ % 8); } }
  if (defs) { cx = child ? 0 : SCREEN_W * 3 / 4; cy = child ? 0 : SCREEN_H * 3 / 4; }
  if (cy == (int)0x80000000) cy = SCREEN_H * 3 / 4;
  if (!child && !(menu)) { if (c->menu) { extern u32 API LoadMenuW(u32, const wch *); menu = LoadMenuW(c->inst, c->menu); } }
  if (!child) w->menu = menu;
  w->text = copy_of(L"");
  if (!(w->style & (S_CAP | S_CHILD))) ;
  Wnd *pp = w->parent;
  // 만들 때는 먼저 크기를 묻는다
  if (!child && w->style & (S_THICK | S_CAP)) {
    w->win = w->cli = (Rect){x, y, x + cx, y + cy};
    int v[10]; min_max(w, v);
    if (w->style & S_THICK) { cx = MAX(cx, v[6]); cy = MAX(cy, v[7]); }
  }
  w->win = (Rect){pp->cli.l + x, pp->cli.t + y, pp->cli.l + x + MAX(0, cx), pp->cli.t + y + MAX(0, cy)};
  w->cli = w->win; w->normal = w->win;
  Create cs = {(u32)param, inst, menu, par, cy, cx, y, x, st, cs_name, cs_cls, ex};
  u32 h = w->h;
  if (hooks) { uptr cbt[2] = {(u32)&cs, 0}; if (call_hooks(5, 3, h, (u32)cbt)) goto fail; }
  if (!call_wnd(w, 0x81, 0, (u32)&cs, !uni)) goto fail;
  if (W(h) != w) return 0;
  // 부모의 자식 목록에는 이제야 들어간다. MFC의 나눔창은 이 앞의 메시지에서 부모를 다시 배치하므로, 먼저 넣으면 덜 만든 자기를 건드린다
  { Wnd *q = w->parent->child; while (q && q != w) q = q->next; if (!q) link_wnd(w, child ? 1 : 0); }
  { Rect r = w->win; shift(&r, -pp->cli.l, -pp->cli.t); struct { Rect r[3]; Pos *p; } nc = {{r}}; call_wnd(w, 0x83, 0, (u32)&nc, 0); w->cli = nc.r[0]; shift(&w->cli, pp->cli.l, pp->cli.t); }
  if ((u32)call_wnd(w, 1, 0, (u32)&cs, !uni) == (u32)-1) { if (W(h) == w) goto fail; return 0; }
  if (W(h) != w) return 0;
  w->made = 1;
  if (child || st & S_POPUP) { // 자식과 팝업은 만들자마자 크기를 알려 준다
    w->shown = 1;
    SendMessageW(h, 5, 0, PACK(w->cli.r - w->cli.l, w->cli.b - w->cli.t));
    if (W(h) != w) return 0;
    SendMessageW(h, 3, 0, PACK(w->cli.l - pp->cli.l, w->cli.t - pp->cli.t));
    if (child && !(ex & E_NONOTIFY)) for (Wnd *q = w; is_child(q) && !(q->ex & E_NONOTIFY) && q->parent != desk && q->parent != hidden; q = q->parent) SendMessageW(q->parent->h, 0x210, PACK(1, w->id), h);
  }
  if (W(h) != w) return 0;
  if (st & (S_MAX | S_MIN)) { int vis = st & S_VIS; if (vis) ShowWindow(h, st & S_MAX ? 3 : 2); else if (st & S_MAX) { w->normal = w->win; w->style |= S_MAX; int v[10]; min_max(w, v); SetWindowPos(h, 0, v[4], v[5], v[2], v[3], 0x34); } else w->style |= 0; }
  else if (st & S_VIS) ShowWindow(h, child ? 8 : 5);
  if (W(h) != w) return 0;
  return h;
fail:
  if (W(h) == w) { DestroyWindow(h); }
  return 0;
}
u32 API CreateWindowExW(u32 ex, const wch *c, const wch *n, u32 st, int x, int y, int cx, int cy, u32 p, u32 m, u32 i, void *v) { return create(ex, c, n, st, x, y, cx, cy, p, m, i, v, 1, n, c); }
u32 API CreateWindowExA(u32 ex, const char *c, const char *n, u32 st, int x, int y, int cx, int cy, u32 p, u32 m, u32 i, void *v) {
  wch *w = wide_id(c);
  u32 r = create(ex, w, NULL, st, x, y, cx, cy, p, m, i, v, 0, n, c);
  free_id(w);
  return r;
}
static void destroy_tree(Wnd *w, u32 m) {
  if (m == 2) { if (w->dead > 1) return; w->dead = MAX(w->dead, 1); if (frozen == w->h) frozen = 0; SendMessageW(w->h, 2, 0, 0); for (Wnd *c = w->child, *n; c; c = n) { n = c->next; destroy_tree(c, 2); } return; }
  for (Wnd *c; (c = w->child);) destroy_tree(c, 0);
  SendMessageW(w->h, 0x82, 0, 0);
  ENTER;
  for (Queue *q = queues; q; q = q->next) {
    if (q->focus == w->h) q->focus = 0;
    if (q->active == w->h) q->active = 0;
    if (q->capture == w->h) q->capture = 0;
    if (q->track == w->h) q->track = 0;
    int k = 0; for (int i = 0; i < q->np; i++) if (q->post[i].h != w->h || q->post[i].m == 0x12) q->post[k++] = q->post[i]; q->np = k;
  }
  LEAVE;
  for (Timer **t = &timers; *t;) if ((*t)->h == w->h) { Timer *d = *t; *t = d->next; release(d); } else t = &(*t)->next;
  if (front == w->h) front = 0;
  if (last_click == w) last_click = NULL;
  caret_gone(w);
  for (int i = 0; i < 256; i++) if (lent[i].dc && lent[i].w == w) { DeleteDC(lent[i].dc); lent[i].dc = 0; }
  unlink_wnd(w);
  for (Wnd *o = desk->child; o; o = o->next) if (o->owner == w) o->owner = NULL;
  wnds[(w->h & 0xffff) >> 1] = NULL;
  if (w->updh) DeleteObject(w->updh);
  if (w->bmp) DeleteObject(w->bmp);
  if (w->menu && !is_child(w)) menu_free(w->menu);
  if (w->sysmenu) menu_free(w->sysmenu);
  while (w->props) { Prop *q = w->props->next; release(w->props->name); release(w->props); w->props = q; }
  release(w->text); release(w->items); release(w);
}
int API DestroyWindow(u32 h) {
  WND(w, h, 0);
  if (w->dead || w == desk || w == hidden) return 0;
  if (hooks) call_hooks(5, 4, h, 0);
  w->dead = 1;
  if (is_child(w) && !(w->ex & E_NONOTIFY) && w->made) for (Wnd *q = w; is_child(q) && !(q->ex & E_NONOTIFY) && q->parent != desk && q->parent != hidden; q = q->parent) SendMessageW(q->parent->h, 0x210, PACK(2, w->id), h);
  w->dead = 0;
  for (Wnd *o = desk->child, *n; o; o = n) { n = o->next; if (o->owner == w) { DestroyWindow(o->h); n = desk->child; } }
  if (w->style & S_VIS) { if (is_child(w)) ShowWindow(h, 0); else { SetWindowPos(h, 0, 0, 0, 0, 0, 0x97); if (front == h || mine()->active == h) leave(w); if (W(h) == w && (mine()->focus == h || IsChild(h, mine()->focus))) SetFocus(0); } if (W(h) != w) return 1; }
  w->dead = 1;
  Queue *q = queue_of(w->tid);
  if (q->focus == h || IsChild(h, q->focus)) q->focus = 0;
  destroy_tree(w, 2);
  destroy_tree(w, 0);
  present();
  return 1;
}

// ---- 창 찾기 ----

u32 API FindWindowExW(u32 p, u32 after, const wch *c, const wch *n) {
  if (c && !IS_ID(c) && ZhAsked(3, 0, c)) return 0x30a12; // 본체가 분석 도구의 창이 있는 척하라고 한 때
  if (n && *n) ZhAsked(3, 0, n);
  Wnd *w = p ? W(p) : desk;
  if (!w) return 0;
  w = after ? W(after) ? W(after)->next : NULL : w->child;
  if (!p && !after) for (int i = 0; i < 2; i++) if (c && !IS_ID(c) && same(shell[i]->cls->name, c) || !c && n && same(shell[i]->text ? shell[i]->text : L"", n) && *n) return shell[i]->h;
  for (; w; w = w->next) if ((!c || (IS_ID(c) ? w->cls->atom == (u16)(u32)c : same(w->cls->name, c))) && (!n || same(w->text, n))) return w->h;
  return 0;
}
u32 API FindWindowW(const wch *c, const wch *n) { return FindWindowExW(0, 0, c, n); }
u32 API FindWindowExA(u32 p, u32 a, const char *c, const char *n) { wch *x = wide_id(c), *y = wide(n); u32 r = FindWindowExW(p, a, x, y); free_id(x); release(y); return r; }
u32 API FindWindowA(const char *c, const char *n) { return FindWindowExA(0, 0, c, n); }
typedef int (STD *Each)(u32, u32);
static int each(Wnd *p, Each f, u32 v, int deep, u32 tid) {
  int n = 0, r = 1; Wnd *c;
  for (c = p->child; c; c = c->next) n++;
  u32 *l = alloc(4 * n + 4); n = 0;
  for (c = p->child; c; c = c->next) l[n++] = c->h;
  for (int i = 0; i < n && r; i++) if ((c = W(l[i])) && (!tid || c->tid == tid)) { r = f(l[i], v); if (r && deep && (c = W(l[i]))) r = each(c, f, v, 1, 0); }
  release(l);
  return r;
}
int API EnumWindows(Each f, u32 v) { int r = each(desk, f, v, 0, 0); for (int i = 0; i < 2 && r; i++) r = f(shell[i]->h, v); return r; }
int API EnumChildWindows(u32 h, void *f, u32 v) { Wnd *w = h ? W(h) : desk; return w ? each(w, f, v, 1, 0) : 0; }
int API EnumThreadWindows(u32 t, Each f, u32 v) { return each(desk, f, v, 0, t); }
int API EnumDesktopWindows(u32 d, Each f, u32 v) { return each(desk, f, v, 0, 0); }
static Wnd *hit(Wnd *p, int x, int y, u32 skip) { // skip 1: 숨은 것, 2: 꺼진 것, 4: 투명한 것
  for (Wnd *w = p->child; w; w = w->next) {
    if (!in_rect(&w->win, x, y) || (skip & 1 && !(w->style & S_VIS)) || (skip & 2 && w->style & S_OFF) || (skip & 4 && w->ex & E_CLEAR) || w->style & S_MIN) continue;
    if (w->rgn && !PtInRegion(w->rgn, x - w->win.l, y - w->win.t)) continue;
    return w;
  }
  return NULL;
}
u32 API ChildWindowFromPointEx(u32 h, Pt p, u32 f) { WND(w, h, 0); int x = p.x + w->cli.l, y = p.y + w->cli.t; if (!in_rect(&w->cli, x, y)) return 0; Wnd *c = hit(w, x, y, f); return c ? c->h : h; }
u32 API ChildWindowFromPoint(u32 h, Pt p) { return ChildWindowFromPointEx(h, p, 0); }
u32 API RealChildWindowFromPoint(u32 h, Pt p) { return ChildWindowFromPointEx(h, p, 1); }
/** 그 자리에 있는 창. 스스로 "나는 투명하다"고 답하는 창은 건너뛴다 */
static Wnd *at_point(Pt p, int *code) {
  Wnd *w = hit(desk, p.x, p.y, 1 | 4);
  if (!w) return NULL;
  *code = 1;
  if (w->style & S_OFF) return w;
  for (;;) {
    Wnd *c = in_rect(&w->cli, p.x, p.y) ? w->child : NULL;
    for (; c; c = c->next) {
      if (!in_rect(&c->win, p.x, p.y) || (c->style & (S_VIS | S_OFF)) != S_VIS) continue;
      if (c->rgn && !PtInRegion(c->rgn, p.x - c->win.l, p.y - c->win.t)) continue;
      if (!(in_rect(&c->cli, p.x, p.y) && hit(c, p.x, p.y, 3)) && c->tid == fs_get(TID) && (int)SendMessageW(c->h, 0x84, 0, PACK(p.x, p.y)) == -1) continue;
      break;
    }
    if (!c) break;
    w = c;
  }
  if (w->tid == fs_get(TID)) *code = SendMessageW(w->h, 0x84, 0, PACK(p.x, p.y));
  return w;
}
u32 API WindowFromPoint(Pt p) { int c; return HW(at_point(p, &c)); }
int API AnyPopup(void) { return 0; }
