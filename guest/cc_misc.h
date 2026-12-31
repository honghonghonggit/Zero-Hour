// 창 갈아끼우기, 속성 시트, 배열 도우미, 나머지 부품

typedef uptr (STD *SubProc)(u32, u32, uptr, uptr, uptr, uptr); // 다섯째부터는 스택으로 가니, 폭을 맞춰야 위쪽 절반에 찌꺼기가 안 남는다
typedef struct SubItem { struct SubItem *next; SubProc f; uptr id, data; int dead; } SubItem;
typedef struct { u32 old; SubItem *v; SubItem *at; int depth; } Subs;
static uptr STD sub_main(u32 h, u32 m, uptr a, uptr b) {
  Subs *s = (Subs *)GetPropW(h, L"ZhSubclass"); if (!s) return DefWindowProcW(h, m, a, b);
  SubItem *was = s->at, *f = s->v; while (f && f->dead) f = f->next; s->at = f; s->depth++; u32 old = s->old; uptr r = f ? f->f(h, m, a, b, f->id, f->data) : (CallWindowProcW)(old, h, m, a, b);
  if (m == 0x82) return r; if (GetPropW(h, L"ZhSubclass") != (u32)s) return r; s->at = was; s->depth--;
  if (!s->depth) for (SubItem **p = &s->v; *p; ) if ((*p)->dead) { SubItem *d = *p; *p = d->next; release(d); } else p = &(*p)->next; return r;
}
uptr API DefSubclassProc(u32 h, u32 m, uptr a, uptr b) { Subs *s = (Subs *)GetPropW(h, L"ZhSubclass"); if (!s) return DefWindowProcW(h, m, a, b); SubItem *was = s->at, *f = was ? was->next : NULL; while (f && f->dead) f = f->next; uptr r; if (f) { s->at = f; r = f->f(h, m, a, b, f->id, f->data); } else r = (CallWindowProcW)(s->old, h, m, a, b); if (m != 0x82) s->at = was; return r; }
int API SetWindowSubclass(u32 h, void *f, u32 id, uptr data) { Subs *s = (Subs *)GetPropW(h, L"ZhSubclass"); if (!s) { s = alloc(sizeof *s); SetPropW(h, L"ZhSubclass", (u32)s); s->old = SetWindowLongW(h, -4, (u32)sub_main); } for (SubItem *i = s->v; i; i = i->next) if (i->f == f && i->id == id && !i->dead) { i->data = data; return 1; } SubItem *n = alloc(sizeof *n); *n = (SubItem){s->v, f, id, data}; s->v = n; return 1; }
int API GetWindowSubclass(u32 h, void *f, u32 id, uptr *data) { Subs *s = (Subs *)GetPropW(h, L"ZhSubclass"); for (SubItem *i = s ? s->v : NULL; i; i = i->next) if (i->f == f && i->id == id && !i->dead) { if (data) *data = i->data; return 1; } if (data) *data = 0; return 0; }
int API RemoveWindowSubclass(u32 h, void *f, u32 id) { Subs *s = (Subs *)GetPropW(h, L"ZhSubclass"); for (SubItem *i = s ? s->v : NULL; i; i = i->next) if (i->f == f && i->id == id && !i->dead) { i->dead = 1; return 1; } return 0; }
int API _TrackMouseEvent(Track *p) { return TrackMouseEvent(p); }

// ---- 늘어나는 배열 ----

typedef struct { int n; void **v; int cap, step; void *heap; } Dpa;
typedef struct { int n; u8 *v; int cap, size, step; } Dsa;
Dpa *API DPA_Create(int g) { Dpa *d = alloc(sizeof *d); d->step = g; return d; }
Dpa *API DPA_CreateEx(int g, void *h) { return DPA_Create(g); }
int API DPA_Destroy(Dpa *d) { if (d) { release(d->v); release(d); } return 1; }
int API DPA_Grow(Dpa *d, int n) { if (n > d->cap) { d->cap = MAX(n, d->cap * 2 + 8); d->v = resize(d->v, sizeof *d->v * d->cap); } return 1; }
int API DPA_InsertPtr(Dpa *d, int i, void *p) { if (!d || i < 0) return -1; if (i > d->n) i = d->n; DPA_Grow(d, d->n + 1); memmove(d->v + i + 1, d->v + i, sizeof *d->v * (d->n - i)); d->v[i] = p; d->n++; return i; }
int API DPA_SetPtr(Dpa *d, int i, void *p) { if (!d || i < 0) return 0; DPA_Grow(d, i + 1); d->v[i] = p; if (i >= d->n) d->n = i + 1; return 1; }
void *API DPA_GetPtr(Dpa *d, int i) { return d && i >= 0 && i < d->n ? d->v[i] : NULL; }
int API DPA_GetPtrIndex(Dpa *d, void *p) { for (int i = 0; d && i < d->n; i++) if (d->v[i] == p) return i; return -1; }
void *API DPA_DeletePtr(Dpa *d, int i) { if (!d || i < 0 || i >= d->n) return NULL; void *p = d->v[i]; d->n--; memmove(d->v + i, d->v + i + 1, sizeof *d->v * (d->n - i)); return p; }
int API DPA_DeleteAllPtrs(Dpa *d) { if (d) d->n = 0; return 1; }
Dpa *API DPA_Clone(Dpa *s, Dpa *d) { if (!d) d = DPA_Create(s->step); DPA_Grow(d, s->n); memcpy(d->v, s->v, sizeof *d->v * s->n); d->n = s->n; return d; }
void API DPA_EnumCallback(Dpa *d, void *f, void *p) { for (int i = 0; d && i < d->n; i++) if (!((int(STD *)(void *, void *))f)(d->v[i], p)) return; }
void API DPA_DestroyCallback(Dpa *d, void *f, void *p) { DPA_EnumCallback(d, f, p); DPA_Destroy(d); }
static void dpa_sort(void **v, void **t, int n, void *cb, u32 p) { if (n < 2) return; int m = n / 2, i = 0, j = m, k = 0; dpa_sort(v, t, m, cb, p); dpa_sort(v + m, t, n - m, cb, p); while (i < m && j < n) t[k++] = ((int(STD *)(void *, void *, u32))cb)(v[i], v[j], p) <= 0 ? v[i++] : v[j++]; while (i < m) t[k++] = v[i++]; while (j < n) t[k++] = v[j++]; memcpy(v, t, sizeof *v * n); }
int API DPA_Sort(Dpa *d, void *cb, u32 p) { if (!d) return 0; void **t = alloc(sizeof *t * (d->n + 1)); dpa_sort(d->v, t, d->n, cb, p); release(t); return 1; }
int API DPA_Search(Dpa *d, void *q, int from, void *cb, u32 p, u32 f) { if (!d) return -1; int (STD *c)(void *, void *, u32) = cb; if (f & 1) { int lo = 0, hi = d->n; while (lo < hi) { int m = (lo + hi) / 2; if (c(q, d->v[m], p) > 0) lo = m + 1; else hi = m; } if (lo < d->n && !c(q, d->v[lo], p)) return lo; return f & 6 ? lo : -1; } for (int i = MAX(0, from); i < d->n; i++) if (!c(q, d->v[i], p)) return i; return -1; }
Dsa *API DSA_Create(int size, int g) { Dsa *d = alloc(sizeof *d); d->size = size; d->step = g; return d; }
int API DSA_Destroy(Dsa *d) { if (d) { release(d->v); release(d); } return 1; }
static void dsa_grow(Dsa *d, int n) { if (n > d->cap) { d->cap = MAX(n, d->cap * 2 + 8); d->v = resize(d->v, d->size * d->cap); } }
void *API DSA_GetItemPtr(Dsa *d, int i) { return d && i >= 0 && i < d->n ? d->v + i * d->size : NULL; }
int API DSA_GetItem(Dsa *d, int i, void *p) { void *q = DSA_GetItemPtr(d, i); if (!q) return 0; memcpy(p, q, d->size); return 1; }
int API DSA_SetItem(Dsa *d, int i, const void *p) { if (!d || i < 0) return 0; dsa_grow(d, i + 1); memcpy(d->v + i * d->size, p, d->size); if (i >= d->n) d->n = i + 1; return 1; }
int API DSA_InsertItem(Dsa *d, int i, const void *p) { if (!d || i < 0) return -1; if (i > d->n) i = d->n; dsa_grow(d, d->n + 1); memmove(d->v + (i + 1) * d->size, d->v + i * d->size, (d->n - i) * d->size); memcpy(d->v + i * d->size, p, d->size); d->n++; return i; }
int API DSA_DeleteItem(Dsa *d, int i) { if (!d || i < 0 || i >= d->n) return 0; d->n--; memmove(d->v + i * d->size, d->v + (i + 1) * d->size, (d->n - i) * d->size); return 1; }
int API DSA_DeleteAllItems(Dsa *d) { if (d) d->n = 0; return 1; }
void API DSA_EnumCallback(Dsa *d, void *f, void *p) { for (int i = 0; d && i < d->n; i++) if (!((int(STD *)(void *, void *))f)(d->v + i * d->size, p)) return; }
void API DSA_DestroyCallback(Dsa *d, void *f, void *p) { DSA_EnumCallback(d, f, p); DSA_Destroy(d); }
void *API Alloc(u32 n) { return alloc(n); }
void *API ReAlloc(void *p, u32 n) { return resize(p, n); }
int API Free(void *p) { release(p); return 1; }
int API Str_SetPtrW(wch **p, const wch *s) { release(*p); *p = s ? copy_of(s) : NULL; return 1; }
int API Str_GetPtrW(const wch *s, wch *d, int n) { if (!d) return lenw(s) + 1; put_text(d, s, n); return lenw(d); }

// ---- 속성 시트 ----

typedef struct { u32 magic, dlg, own; int changed, made; u32 raw[20]; RAW full[20]; wch *title; int uni, cx, cy; } Page_; // full은 64비트 프로그램에 돌려줄 원래 모양
typedef struct { Page_ *v[64]; int n, cur, wizard, done, result, modal, uni; u32 h, tab, flags, parent, inst; Rect area; void *cb; wch *cap; int start; u32 btn[5]; } Sheet;
#define PAGE 0x50414745
#define PROPPAGE "#dppppppppppppp"
#define PROPHEAD "#dppppdppppppp"
static Page_ *page_of(const u32 *p, int uni) { Page_ *g = alloc(sizeof *g); KEEP(g->full, p); NARROW(p, PROPPAGE); g->magic = PAGE; g->uni = uni; memcpy(g->raw, p, MIN(p[0], sizeof g->raw)); if (p[1] & 8 && p[5]) { if (IS_ID(p[5])) { wch t[128] = {0}; LoadStringW(p[2], p[5], t, 128); g->title = copy_of(t); } else g->title = take_text((void *)p[5], uni); } if (!(p[1] & 1) && !uni && !IS_ID(p[3])) g->own = g->raw[3] = (u32)wide((char *)p[3]); return g; }
u32 API CreatePropertySheetPageW(const u32 *p) { return (u32)page_of(p, 1); }
u32 API CreatePropertySheetPageA(const u32 *p) { return (u32)page_of(p, 0); }
int API DestroyPropertySheetPage(u32 h) { Page_ *g = (Page_ *)h; if (g && g->magic == PAGE) { release(g->title); release((void *)g->own); release(g); } return 1; }
static const u32 *page_tpl(Page_ *g, u32 *size) { if (g->raw[1] & 1) { *size = 0; return (u32 *)g->raw[3]; } void *r = FindResourceW(g->raw[2], (wch *)g->raw[3], (wch *)5); if (!r) return NULL; *size = SizeofResource(g->raw[2], r); return LoadResource(g->raw[2], r); }
static u32 sheet_say(Sheet *s, int i, int code, u32 l) { if (i < 0 || i >= s->n || !s->v[i]->dlg) return 0; struct { Notify n; uptr l; } n = {{s->h, 0, code}, l}; SetWindowLongW(s->v[i]->dlg, 0, 0); SendMessageW(s->v[i]->dlg, 0x4e, 0, (u32)&n); return GetWindowLongW(s->v[i]->dlg, 0); }
static void sheet_make(Sheet *s, int i) {
  Page_ *g = s->v[i]; if (g->dlg) return; u32 size; const u16 *t = (u16 *)page_tpl(g, &size); if (!t) return; if (!size) size = 8192; u16 *c = alloc(size + 64); memcpy(c, t, size); int ex = c[0] == 1 && c[1] == 0xffff; u32 *st = (u32 *)(ex ? (u8 *)c + 12 : (u8 *)c), *xs = (u32 *)(ex ? (u8 *)c + 8 : (u8 *)c + 4); *st = *st & ~(0x80000000 | 0xc00000 | 0x80000 | 0x40000 | 0x30000 | VISIBLE | 0x80) | CHILD | 0x400; *xs |= 0x10000;
  if (g->raw[1] & 0x80 && g->raw[8]) ((u32(STD *)(u32, u32, void *))g->raw[8])(0, 2, FULL(g));
  g->dlg = CreateDialogIndirectParamW(g->raw[2], c, s->h, (void *)g->raw[6], (u32)FULL(g)); release(c); if (!g->dlg) return; SetWindowPos(g->dlg, 0, s->area.l, s->area.t, s->area.r - s->area.l, s->area.b - s->area.t, 0x14);
}
static int sheet_go(Sheet *s, int i) {
  if (i < 0 || i >= s->n) return 0; int o = s->cur; if (o == i) return 1; if (o >= 0 && sheet_say(s, o, -201, 0)) { SendMessageW(s->tab, 0x130c, o, 0); return 0; }
  for (int k = 0; k < s->n; k++) { sheet_make(s, i); int r = sheet_say(s, i, -200, 0); if (!r) break; if (r > 0) { for (int j = 0; j < s->n; j++) if ((int)s->v[j]->raw[3] == r) i = j; } else i = i + (i >= o ? 1 : -1); if (i < 0 || i >= s->n) return 0; }
  s->cur = i; if (o >= 0 && s->v[o]->dlg) ShowWindow(s->v[o]->dlg, 0); if (s->v[i]->dlg) { SetWindowPos(s->v[i]->dlg, 0, 0, 0, 0, 0, 0x43); u32 f = GetNextDlgTabItem(s->v[i]->dlg, 0, 0); if (f) SetFocus(f); } SendMessageW(s->tab, 0x130c, i, 0);
  if (s->wizard && s->v[i]->title) SetWindowTextW(s->h, s->v[i]->title); return 1;
}
static int sheet_apply(Sheet *s, int close) { if (sheet_say(s, s->cur, -201, 0)) return 0; for (int i = 0; i < s->n; i++) if (s->v[i]->dlg) { int r = sheet_say(s, i, -202, close); if (r > 0) { sheet_go(s, i); return 0; } s->v[i]->changed = 0; } EnableWindow(s->btn[2], 0); return 1; }
static void sheet_end(Sheet *s, int r) { s->result = r; s->done = 1; if (s->modal) PostMessageW(s->h, 0, 0, 0); }
static u32 STD sheet_proc(u32 h, u32 m, u32 a, u32 b) {
  Sheet *s = (Sheet *)GetPropW(h, L"ZhSheet"); if (!s) return DefDlgProcW(h, m, a, b);
  switch (m) {
    case 0x4e: { Notify *n = (Notify *)b; if (n->from == s->tab && n->code == -551) { int i = SendMessageW(s->tab, 0x130b, 0, 0); sheet_go(s, i); return 0; } break; }
    case 0x111: switch (LO(a)) {
      case 1: if (s->wizard) { sheet_say(s, s->cur, -207, 0); return 0; } if (sheet_apply(s, 1)) sheet_end(s, 1); return 0;
      case 2: if (sheet_say(s, s->cur, -209, 0)) return 0; for (int i = 0; i < s->n; i++) sheet_say(s, i, -203, 0); sheet_end(s, 0); return 0;
      case 0x3021: sheet_apply(s, 0); return 0; case 9: sheet_say(s, s->cur, -205, 0); return 0;
      case 0x3023: { int r = sheet_say(s, s->cur, -206, 0); if (!r) sheet_go(s, s->cur - 1); else if (r > 0) for (int j = 0; j < s->n; j++) if ((int)s->v[j]->raw[3] == r) sheet_go(s, j); return 0; }
      case 0x3024: { int r = sheet_say(s, s->cur, -207, 0); if (!r) sheet_go(s, s->cur + 1); else if (r > 0) for (int j = 0; j < s->n; j++) if ((int)s->v[j]->raw[3] == r) sheet_go(s, j); return 0; }
      case 0x3025: if (!sheet_say(s, s->cur, -208, 0)) sheet_end(s, 1); return 0; } break;
    case 0x10: SendMessageW(h, 0x111, 2, 0); return 0;
    case 0x401 + 100: case 0x402 + 100: case 0x400 + 1: break;
  }
  if (m >= 0x465 && m <= 0x480) switch (m - 0x400) {
    case 101: { int i = b ? -1 : (int)a; for (int k = 0; b && k < s->n; k++) if (s->v[k] == (Page_ *)b) i = k; return sheet_go(s, i); } case 104: for (int i = 0; i < s->n; i++) if (s->v[i]->dlg == a) s->v[i]->changed = 1; if (!(s->flags & 0x80)) EnableWindow(s->btn[2], 1); return 0; case 109: EnableWindow(s->btn[2], 0); return 0; case 105: case 106: case 107: return 0;
    case 103: { Page_ *g = (Page_ *)b; s->v[s->n++] = g; u32 t[7] = {1, 0, 0, (u32)(g->title ? g->title : L"")}; say(s->tab, 0x133e, s->n - 1, (u32)t); return 1; } case 108: for (int i = 0; i < s->n; i++) if (s->v[i]->dlg) { u32 r = SendMessageW(s->v[i]->dlg, m, a, b); if (r) return r; } return 0; case 110: return sheet_apply(s, 0);
    case 111: case 120: { wch *t = take_text((void *)b, m == 0x478); SetWindowTextW(h, t); release(t); return 0; } case 112: EnableWindow(s->btn[3], b & 1); EnableWindow(s->btn[4], !!(b & 0x32)); SetWindowTextW(s->btn[4], b & 4 ? L"Finish" : L"Next >"); SetWindowLongW(s->btn[4], -12, b & 4 ? 0x3025 : 0x3024); if (b & 4) EnableWindow(s->btn[4], 1); return 0;
    case 113: { static const u16 id[] = {0x3023, 0x3024, 0x3025, 1, 0x3021, 2, 9}; if (a < 7) SendMessageW(h, 0x111, id[a], 0); return 0; } case 115: SetWindowTextW(s->btn[4], (wch *)b); SetWindowLongW(s->btn[4], -12, 0x3025); return 0; case 116: return s->tab; case 117: return IsDialogMessageW(h, (Msg *)b); case 118: return s->done && !s->modal ? 0 : s->cur >= 0 ? s->v[s->cur]->dlg : 0; }
  return DefDlgProcW(h, m, a, b);
}
static int sheet(const u32 *p, int uni) {
  NARROW(p, PROPHEAD);
  Sheet *s = alloc(sizeof *s); s->flags = p[1]; s->wizard = p[1] & 0x20 || p[1] & 0x1000000 || p[1] & 0x2000; s->modal = !(p[1] & 0x400); s->uni = uni; s->cur = -1; s->parent = p[2]; s->inst = p[3]; const u32 *q = (u32 *)p[8]; int start = p[7];
  for (u32 i = 0; i < p[6] && i < 64; i++) { if (p[1] & 8) { s->v[i] = page_of(q, uni); q = (u32 *)((u8 *)q + q[0]); } else s->v[i] = (Page_ *)(u32)((uptr *)p[8])[i]; s->n++; }
  int w = 0, hh = 0; Rect u = {0, 0, 4, 8}; for (int i = 0; i < s->n; i++) { u32 z; const u16 *t = (u16 *)page_tpl(s->v[i], &z); if (!t) continue; int ex = t[0] == 1 && t[1] == 0xffff; const i16 *k = (i16 *)((u8 *)t + (ex ? 22 : 14)); w = MAX(w, k[0]); hh = MAX(hh, k[1]); if (!s->v[i]->title) { // 제목은 틀에 적힌 것
      const u16 *c = (u16 *)((u8 *)t + (ex ? 26 : 18)); for (int e = 0; e < 2; e++) if (*c == 0xffff) c += 2; else { while (*c) c++; c++; } s->v[i]->title = copy_of(c); } }
  Rect d = {0, 0, w, hh}; w = MulDiv(d.r, 6, 4) ; hh = MulDiv(d.b, 13, 8); w = MAX(w, 330); int top = s->wizard ? 6 : 34, W_ = w + (s->wizard ? 12 : 22), H_ = top + hh + 52; 
  u32 t[8] = {0}; u16 *k = (u16 *)t; *(u32 *)k = 0x80c800c0 & ~0xc0 | 0x80; k[4] = 0; k[7] = 10; k[8] = 10;
  wch cap[256] = {0}; if (p[1] & 0 || p[5]) { if (IS_ID(p[5])) LoadStringW(p[3], p[5], cap, 256); else { wch *c = take_text((void *)p[5], uni); put_text(cap, c, 200); release(c); } if (p[1] & 1) { wch o[256]; put_text(o, cap, 256); put_text(cap, o, 256); int n = lenw(cap); put_text(cap + n, L" Properties", 256 - n); } }
  u32 h = s->h = CreateWindowExW(0x10001, L"#32770", cap, 0x80c80000, 0, 0, W_ + 6, H_ + 31, s->parent, 0, s->inst, NULL); SetPropW(h, L"ZhSheet", (u32)s); SetWindowLongW(h, -4, (u32)sheet_proc);
  Rect r; if (s->parent && style(s->parent) & VISIBLE) GetWindowRect(s->parent, &r); else r = (Rect){0, 0, 1024, 768}; int x = MAX(0, MIN(1024 - W_ - 6, (r.l + r.r - W_) / 2)), y = MAX(0, MIN(768 - H_ - 31, (r.t + r.b - H_) / 2)); SetWindowPos(h, 0, x, y, 0, 0, 0x15);
  s->tab = CreateWindowExW(0, L"SysTabControl32", NULL, CHILD | TABSTOP | (s->wizard ? 0 : VISIBLE), 6, 6, W_ - 12, H_ - 48, h, 0x3020, self, NULL); for (int i = 0; i < s->n; i++) { u32 v[7] = {1, 0, 0, (u32)(s->v[i]->title ? s->v[i]->title : L"")}; say(s->tab, 0x133e, i, (u32)v); }
  s->area = (Rect){s->wizard ? 6 : 11, top, 0, 0}; s->area.r = s->area.l + w; s->area.b = top + hh;
  static const wch *const NAME[] = {L"OK", L"Cancel", L"Apply", L"< Back", L"Next >"}; static const u16 ID[] = {1, 2, 0x3021, 0x3023, 0x3024}; int bx = W_ - 6;
  static const u8 dlgord[] = {2, 1, 0}, wizord[] = {1, 4, 3}; for (int i = 0; i < 3; i++) { int e = s->wizard ? wizord[i] : dlgord[i]; if (e == 2 && p[1] & 0x80) continue; bx -= 80; s->btn[e] = CreateWindowExW(0, L"Button", NAME[e], CHILD | VISIBLE | TABSTOP | (e == 0 || e == 4 ? 1 : 0) | (e == 2 ? OFF : 0), bx, H_ - 34, 75, 25, h, ID[e], self, NULL); SendMessageW(s->btn[e], 0x30, face, 0); }
  if (p[1] & 0x100 && p[9]) ((int(STD *)(u32, u32, u32))p[9])(h, 1, 0);
  int dis = 0; if (s->modal && s->parent && !(style(s->parent) & OFF)) { EnableWindow(s->parent, 0); dis = 1; } sheet_go(s, MAX(0, MIN(start, s->n - 1))); ShowWindow(h, 5); if (!s->modal) return h;
  Msg m; while (!s->done && GetMessageW(&m, 0, 0, 0)) if (!IsDialogMessageW(h, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
  if (dis) EnableWindow(s->parent, 1); int res = s->result; DestroyWindow(h); for (int i = 0; i < s->n; i++) { if (s->v[i]->raw[1] & 0x80 && s->v[i]->raw[8]) ((u32(STD *)(u32, u32, void *))s->v[i]->raw[8])(0, 1, FULL(s->v[i])); DestroyPropertySheetPage((u32)s->v[i]); } release(s); return res;
}
int API PropertySheetW(const u32 *p) { return sheet(p, 1); }
int API PropertySheetA(const u32 *p) { return sheet(p, 0); }

// ---- 그림이 붙는 콤보 상자: 보통 콤보 상자에 맡기고 말만 옮긴다 ----

typedef struct { Base b; u32 combo, img; } CbEx;
typedef struct { wch *s; int img, sel, over, indent; u32 data; } CbItem;
static u32 STD comboex_proc(u32 h, u32 m, u32 a, u32 b) {
  CbEx *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); u32 *p = (u32 *)b; int i;
  switch (m) {
    case 1: { t = begin(h, b, sizeof *t); Create *c = (Create *)b; t->combo = CreateWindowExW(0, L"ComboBox", NULL, CHILD | VISIBLE | 0x200000 | 0x210 & ~0x200 | (style(h) & 3), 0, 0, c->cx, c->cy, h, GetWindowLongW(h, -12), self, NULL); u32 e = GetWindow(t->combo, 5); if (e) SetWindowLongW(e, -12, GetWindowLongW(h, -12)); SendMessageW(t->combo, 0x30, face, 0); Rect r; GetWindowRect(t->combo, &r); SetWindowPos(h, 0, 0, 0, c->cx, r.b - r.t, 0x16); return 0; }
    case 2: release(t); SetWindowLongW(h, 0, 0); return 0; case 5: if (t) { MoveWindow(t->combo, 0, 0, LO(b), 300, 1); } return 0; case 7: SetFocus(t->combo); return 0; case 0x30: SendMessageW(t->combo, m, a, b); return 0; case 0xa: EnableWindow(t->combo, a); return 0; case 0x14: return 1;
    case 0x2c: { u32 *z = (u32 *)b; z[4] = MAX(font_h(face) + 4, IL(t->img) ? IL(t->img)->cy + 2 : 0); return 1; }
    case 0x2b: { DrawItem *d = (DrawItem *)b; CbItem *q = (CbItem *)d->data; if (d->item == ~0u || !q || (u32)q == ~0u) return 1; int sel = d->state & 1; fill(d->hdc, d->rc, sel ? 0xdbe6fd : 0xffffff); Rect r = d->rc; r.l += 3; if (!(d->state & 0x1000)) r.l += q->indent * 10; Images *im = IL(t->img); if (im) { img_draw(im, sel ? q->sel : q->img, d->hdc, r.l, (r.t + r.b - im->cy) / 2, 0, 0, 1, ~0u, 0); r.l += im->cx + 4; } text(d->hdc, face, C_INK, q->s ? q->s : L"", r, 0x824); return 1; }
    case 0x401: case 0x40b: { i = p[1]; CbItem *q = alloc(sizeof *q); if (p[0] & 1) q->s = take_text((void *)p[2], m == 0x40b); q->img = p[0] & 2 ? p[4] : -1; q->sel = p[0] & 4 ? p[5] : q->img; q->indent = p[0] & 16 ? p[7] : 0; q->data = p[0] & 32 ? p[8] : 0; return SendMessageW(t->combo, 0x14a, i < 0 ? -1 : i, (u32)q); }
    case 0x402: { u32 o = t->img; t->img = b; SendMessageW(t->combo, 0x153, 0, IL(b) ? IL(b)->cy + 2 : 16); return o; } case 0x403: return t->img; case 0x404: case 0x40d: { CbItem *q = (CbItem *)SendMessageW(t->combo, 0x150, p[1], 0); if (!q || (u32)q == ~0u) return 0; if (p[0] & 1) give_text((void *)p[2], q->s, p[3], m == 0x40d); if (p[0] & 2) p[4] = q->img; if (p[0] & 4) p[5] = q->sel; if (p[0] & 32) p[8] = q->data; return 1; }
    case 0x406: return t->combo; case 0x407: return GetWindow(t->combo, 5); case 0x408: case 0x40e: return 0; case 0x409: return 0;
    case 0x111: if (b == t->combo) return SendMessageW(t->b.parent, m, PACK(GetWindowLongW(h, -12), a >> 16), h); break;
    case 0x150: { CbItem *q = (CbItem *)SendMessageW(t->combo, m, a, b); return q && (u32)q != ~0u ? q->data : ~0u; }
    case 0x151: { CbItem *q = (CbItem *)SendMessageW(t->combo, 0x150, a, 0); if (!q || (u32)q == ~0u) return ~0u; q->data = b; return 0; } // 속의 콤보 상자에는 우리 칸이 들어 있으니 덮어쓰면 안 된다
    case 0xc: case 0xd: case 0xe: if (GetWindow(t->combo, 5)) return SendMessageW(t->combo, m, a, b); break;
  }
  if (m >= 0x140 && m <= 0x165) return SendMessageW(t->combo, m, a, b);
  return DefWindowProcW(h, m, a, b);
}

// ---- 자주 쓰이지 않는 것들 ----

static u32 STD plain_proc(u32 h, u32 m, u32 a, u32 b) { Base *t = me(h); if (m == 1) { begin(h, b, sizeof(Base)); return 0; } if (m == 2) { release(t); SetWindowLongW(h, 0, 0); return 0; } if (t && m == 0xf) { Buf B; parent_fill(t, buf_begin(&B, h, a), B.r); buf_end(&B, h); return 0; } if (m == 0x14 || m >= 0x464 && m <= 0x470) return 1; return DefWindowProcW(h, m, a, b); }
static u32 STD pager_proc(u32 h, u32 m, u32 a, u32 b) { static u32 kid; if (m == 0x1401) { SetPropW(h, L"ZhKid", b); if (b) { SetParent(b, h); Rect r; GetClientRect(h, &r); MoveWindow(b, 0, 0, r.r, r.b, 1); } return 0; } if (m == 5 && GetPropW(h, L"ZhKid")) MoveWindow(GetPropW(h, L"ZhKid"), 0, 0, LO(b), HI(b), 1); if (m == 0x111 || m == 0x4e) return SendMessageW(GetParent(h), m, a, b); return DefWindowProcW(h, m, a, b); }
typedef struct { Base b; wch *raw; } Link;
static wch *link_plain(const wch *s) { wch *o = alloc(2 * lenw(s) + 2), *d = o; while (*s) if (*s == '<' && (low(s[1]) == 'a' || s[1] == '/')) { while (*s && *s != '>') s++; if (*s) s++; } else *d++ = *s++; return o; }
static u32 STD link_proc(u32 h, u32 m, u32 a, u32 b) {
  Link *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b);
  switch (m) { case 1: begin(h, b, sizeof(Link)); return 0; case 2: release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 0x30: t->b.font = a ? a : face; dirty(h); return 0; case 0xc: DefWindowProcW(h, m, a, b); dirty(h); return 1; case 0x87: return 1;
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); parent_fill(&t->b, dc, B.r); wch s[1024] = {0}; GetWindowTextW(h, s, 1024); wch *q = link_plain(s); int n = lenw(q) == lenw(s); text(dc, t->b.font, n ? C_INK : 0x1a56c4, q, B.r, 0x10); release(q); buf_end(&B, h); return 0; }
    case 0x202: { u32 n[600] = {0}; NOTE_AS("Hd190"); tell(t, -2, n); return 0; } }
  return DefWindowProcW(h, m, a, b);
}
typedef struct { Base b; u32 key; } Hot;
static u32 STD hotkey_proc(u32 h, u32 m, u32 a, u32 b) {
  Hot *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b);
  switch (m) { case 1: begin(h, b, sizeof(Hot)); return 0; case 2: release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 0x201: SetFocus(h); return 0; case 7: case 8: dirty(h); return 0; case 0x87: return 0x81; case 0x401: t->key = a; dirty(h); return 0; case 0x402: return t->key; case 0x403: return 0;
    case 0x100: case 0x104: { u32 md = (GetKeyState(16) < 0 ? 1 : 0) | (GetKeyState(17) < 0 ? 2 : 0) | (GetKeyState(18) < 0 ? 4 : 0); if (a == 8 || a == 0x2e) t->key = 0; else if (a < 16 || a > 18) t->key = a | md << 8; dirty(h); SendMessageW(t->b.parent, 0x111, PACK(GetWindowLongW(h, -12), 0x300), h); return 0; }
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); pill(dc, B.r, 0xffffff, GetFocus() == h ? C_BLUE : 0xb9c0cc, 5); wch s[32] = {0}; int n = 0; static const wch *const M[] = {L"Shift + ", L"Ctrl + ", L"Alt + "}; if (!t->key) put_text(s, L"None", 32); else { static const u8 o[] = {1, 0, 2}; for (int i = 0; i < 3; i++) if (t->key >> 8 & 1 << o[i]) { put_text(s + n, M[o[i]], 32 - n); n = lenw(s); } u32 k = t->key & 255; if (k >= 0x70 && k <= 0x7b) { s[n++] = 'F'; k -= 0x6f; if (k > 9) s[n++] = '1'; s[n++] = '0' + k % 10; } else s[n++] = k; s[n] = 0; } Rect r = inset(B.r, 4); text(dc, t->b.font, C_INK, s, r, 0x824); buf_end(&B, h); return 0; } }
  return DefWindowProcW(h, m, a, b);
}
typedef struct { Base b; u32 e[4]; int quiet; } Ip;
static u32 STD ip_proc(u32 h, u32 m, u32 a, u32 b) {
  Ip *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int i; Rect r;
  switch (m) { case 1: t = begin(h, b, sizeof *t); GetClientRect(h, &r); for (i = 0; i < 4; i++) { t->e[i] = CreateWindowExW(0, L"Edit", NULL, CHILD | VISIBLE | 0x2001, 2 + i * r.r / 4, 2, r.r / 4 - 6, r.b - 4, h, i, self, NULL); SendMessageW(t->e[i], 0x30, face, 0); SendMessageW(t->e[i], 0xc5, 3, 0); } return 0; case 2: release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 7: SetFocus(t->e[0]); return 0;
    case 0xf: { Buf B; u32 dc = buf_begin(&B, h, a); pill(dc, B.r, 0xffffff, 0xb9c0cc, 5); for (i = 1; i < 4; i++) { Rect q = {i * B.r.r / 4 - 4, 0, i * B.r.r / 4 + 2, B.r.b}; text(dc, face, C_INK, L".", q, 0x25); } buf_end(&B, h); return 0; }
    case 0x464: t->quiet = 1; for (i = 0; i < 4; i++) SetWindowTextW(t->e[i], L""); t->quiet = 0; return 0; case 0x465: t->quiet = 1; for (i = 0; i < 4; i++) SetDlgItemInt(h, i, b >> (24 - 8 * i) & 255, 0); t->quiet = 0; return 0; case 0x466: { u32 v = 0; int n = 0; for (i = 0; i < 4; i++) { int ok; u32 k = GetDlgItemInt(h, i, &ok, 0); v = v << 8 | k & 255; n += !!ok; } *(u32 *)b = v; return n; } case 0x467: return 1; case 0x468: SetFocus(t->e[a & 3]); return 0; case 0x469: { int ok; for (i = 0; i < 4; i++) { GetDlgItemInt(h, i, &ok, 0); if (ok) return 0; } return 1; }
    case 0x111: if (a >> 16 == 0x300 && !t->quiet) SendMessageW(t->b.parent, m, PACK(GetWindowLongW(h, -12), 0x300), h); return 0; }
  return DefWindowProcW(h, m, a, b);
}
typedef struct { Base b; u16 t[8], e[8]; wch *fmt; int none, most; u32 drop; } Date; // e: 여러 날을 고를 때 끝 날
static int days_in(int y, int m) { static const u8 d[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return m == 2 && (y % 4 == 0 && y % 100 || y % 400 == 0) ? 29 : d[m - 1]; }
static int weekday(int y, int m, int d) { static const u8 t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4}; if (m < 3) y--; return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7; }
static void put2(wch *s, int *n, int v, int k) { wch t[8]; for (int i = k; i--; v /= 10) t[i] = '0' + v % 10; for (int i = 0; i < k; i++) s[(*n)++] = t[i]; }
static void date_step(u16 *t, int d) { t[3] += d; if (!t[3]) { if (!--t[1]) t[1] = 12, t[0]--; t[3] = days_in(t[0], t[1]); } else if (t[3] > days_in(t[0], t[1])) { t[3] = 1; if (++t[1] > 12) t[1] = 1, t[0]++; } t[2] = weekday(t[0], t[1], t[3]); }
// 프로그램이 정한 꼴(yyyy-MM-dd HH:mm)은 날짜 글자와 시각 글자로 나눠 하나씩 커널에 맡긴다
static void date_words(Date *t, wch *o, int cap) {
  u32 k = style(t->b.h) & 0xc, one = (style(t->b.h) & 0xf) == 9; o[0] = 0;
  if (!t->fmt || !t->fmt[0]) { if (one || k == 8) GetTimeFormatW(0x400, 0, t->t, NULL, o, cap); else GetDateFormatW(0x400, k == 4 ? 2 : 1, t->t, NULL, o, cap); return; }
  int n = 0; for (const wch *f = t->fmt; *f && n < cap - 1;) {
    wch c = *f; if (c == '\'') { f++; while (*f && n < cap - 1) { if (*f == '\'') { if (f[1] != '\'') break; f++; } o[n++] = *f++; } if (*f) f++; continue; }
    int day = c == 'd' || c == 'M' || c == 'y' || c == 'g', hour = c == 'h' || c == 'H' || c == 'm' || c == 's' || c == 't'; if (!day && !hour) { o[n++] = c; f++; continue; }
    wch q[12], w[48]; int z = 0; while (*f == c) { if (z < 10) q[z++] = c; f++; } q[z] = 0; w[0] = 0; if (day) GetDateFormatW(0x400, 0, t->t, q, w, 48); else GetTimeFormatW(0x400, 0, t->t, q, w, 48); for (int i = 0; w[i] && n < cap - 1; i++) o[n++] = w[i];
  }
  o[n] = 0;
}
static void date_note(Date *t) { u32 n[8] = {0}; n[3] = t->none; memcpy(n + 4, t->t, 16); dirty(t->b.h); tell(t, -759, n); }
static void date_shut(Date *t) { u32 d = t->drop; if (!d) return; t->drop = 0; DestroyWindow(d); dirty(t->b.h); tell(t, -753, NULL); }
static u32 STD date_proc(u32 h, u32 m, u32 a, u32 b) {
  Date *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); int box = t && style(h) & 2 ? 18 : 0;
  switch (m) { case 1: t = begin(h, b, sizeof *t); GetLocalTime(t->t); return 0; case 2: if (t->drop) DestroyWindow(t->drop); release(t->fmt); release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 8: date_shut(t); case 7: dirty(h); return 0; case 0x30: t->b.font = a ? a : face; dirty(h); return 0; case 0x87: return 1;
    case 0x201: { Rect r; GetClientRect(h, &r); int x = (i16)LO(b), y = (i16)HI(b); if (t->drop) { date_shut(t); return 0; } SetFocus(h); if (box && x < box) { t->none = !t->none; date_note(t); return 0; } if (t->none) return 0;
      if (style(h) & 1) { if (x >= r.r - 18) SendMessageW(h, 0x100, y < r.b / 2 ? 0x26 : 0x28, 0); return 0; } if (x < r.r - 22) return 0;
      Pt p = {0, r.b + 1}; ClientToScreen(h, &p); t->drop = CreateWindowExW(8, L"SysMonthCal32", NULL, 0x80800000, p.x, p.y, 182, 160, h, 0, 0, NULL); SendMessageW(t->drop, 0x1002, 0, (u32)t->t); ((Base *)me(t->drop))->parent = h; ShowWindow(t->drop, 4); dirty(h); tell(t, -754, NULL); return 0; }
    case 0x4e: if (((Notify *)b)->code == -746 && t->drop) { u16 q[8]; SendMessageW(t->drop, 0x1001, 0, (u32)q); memcpy(t->t, q, 8); date_shut(t); date_note(t); } return 0;
    case 0x100: { int d = a == 0x26 ? 1 : a == 0x28 ? -1 : 0; if (t->drop && (a == 27 || a == 13)) date_shut(t); if (d && !t->none) { if ((style(h) & 0xf) == 9) t->t[5] = (t->t[5] + 60 + d) % 60; else date_step(t->t, d); date_note(t); } return 0; }
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); pill(dc, B.r, 0xffffff, GetFocus() == h || t->drop ? C_BLUE : 0xb9c0cc, 5); wch s[96]; date_words(t, s, 96); Rect r = {5 + box, 1, B.r.r - 20, B.r.b - 1}; if (box) { int y = (B.r.b - 13) / 2; Rect c = {4, y, 17, y + 13}; pill(dc, c, t->none ? 0xffffff : C_BLUE, t->none ? 0x8b93a1 : C_BLUE, 3); if (!t->none) text(dc, bold, 0xffffff, L"\x2713", c, 0x25); }
      text(dc, t->b.font, t->none ? 0x8b93a1 : C_INK, s, r, 0x824); if (style(h) & 1) { int q = B.r.b / 2; arrow(dc, (Rect){B.r.r - 18, 1, B.r.r, q}, 0, 0x4b5563, 3); arrow(dc, (Rect){B.r.r - 18, q, B.r.r, B.r.b - 1}, 1, 0x4b5563, 3); } else arrow(dc, (Rect){B.r.r - 18, 0, B.r.r, B.r.b}, 1, 0x4b5563, 4); buf_end(&B, h); return 0; }
    case 0x1001: memcpy((void *)b, t->t, 16); return t->none; case 0x1002: t->none = a; if (b && !a) memcpy(t->t, (void *)b, 16); dirty(h); return 1; case 0x1005: case 0x1032: release(t->fmt); t->fmt = !b ? NULL : m == 0x1005 ? wide((char *)b) : copy_of((wch *)b); dirty(h); return 1; case 0x1003: case 0x1004: return m == 0x1004; case 0x1008: return t->drop; }
  return DefWindowProcW(h, m, a, b);
}
static int day_key(const u16 *q) { return q[0] * 512 + q[1] * 32 + q[3]; }
static u32 STD month_proc(u32 h, u32 m, u32 a, u32 b) {
  Date *t = me(h); if (!t && m != 1) return DefWindowProcW(h, m, a, b); u16 *q = t ? t->t : NULL; int cw = 24, rh = 18;
  switch (m) { case 1: t = begin(h, b, sizeof *t); GetLocalTime(t->t); return 0; case 2: release(t); SetWindowLongW(h, 0, 0); return 0; case 0x14: return 1; case 0x1009: *(Rect *)b = (Rect){0, 0, 7 * cw + 12, 8 * rh + 14}; return 1; case 0x1001: memcpy((void *)b, q, 16); return 1; case 0x1002: memcpy(q, (void *)b, 16); q[2] = weekday(q[0], q[1], q[3]); memcpy(t->e, q, 16); dirty(h); return 1; case 0x1003: return MAX(t->most, 1); case 0x1004: t->most = a; return 1;
    case 0x1005: memcpy((void *)b, q, 16); memcpy((u8 *)b + 16, t->e[0] ? t->e : q, 16); return 1; case 0x1006: { const u16 *v = (u16 *)b; int back = day_key(v) > day_key(v + 8); memcpy(q, back ? v + 8 : v, 16); memcpy(t->e, back ? v : v + 8, 16); q[2] = weekday(q[0], q[1], q[3]); t->e[2] = weekday(t->e[0], t->e[1], t->e[3]); dirty(h); return 1; }
    case 0x21: if (style(h) & 0x80000000) return 3; break; case 0x100c: return 1; case 0x100d: GetLocalTime((u16 *)b); return 1;
    case 0x201: { int x = LO(b), y = HI(b); if (!(style(h) & 0x80000000)) SetFocus(h); if (y < rh + 4) { int d = x < 40 ? -1 : x > 7 * cw - 30 ? 1 : 0; if (!d) return 0; q[1] += d; if (!q[1]) q[1] = 12, q[0]--; if (q[1] > 12) q[1] = 1, q[0]++; q[3] = MIN(q[3], days_in(q[0], q[1])); } else { int d = (y - 2 * rh - 6) / rh * 7 + (x - 6) / cw - weekday(q[0], q[1], 1) + 1; if (d < 1 || d > days_in(q[0], q[1])) return 0; q[3] = d; } q[2] = weekday(q[0], q[1], q[3]); memcpy(t->e, q, 16); dirty(h); u32 n[11] = {0}; memcpy(n + 3, q, 16); memcpy(n + 7, q, 16); int turn = y < rh + 4; tell(t, -749, n); if (IsWindow(h) && !turn) tell(t, -746, n); return 0; }
    case 0xf: case 0x318: { Buf B; u32 dc = buf_begin(&B, h, a); fill(dc, B.r, 0xffffff); static const wch *const M[] = {L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December"}; wch s[40]; put_text(s, M[q[1] - 1], 20); int n = lenw(s); s[n++] = ' '; put2(s, &n, q[0], 4); s[n] = 0; Rect r = {0, 3, 7 * cw + 12, rh + 3}; text(dc, bold, C_INK, s, r, 0x25); arrow(dc, (Rect){6, 3, 26, rh + 3}, 2, 0x4b5563, 4); arrow(dc, (Rect){7 * cw - 14, 3, 7 * cw + 6, rh + 3}, 3, 0x4b5563, 4);
      static const wch W7[] = L"SMTWTFS"; for (int i = 0; i < 7; i++) { wch c[2] = {W7[i], 0}; text(dc, face, 0x8b93a1, c, (Rect){6 + i * cw, rh + 5, 6 + (i + 1) * cw, 2 * rh + 5}, 0x25); } int w = weekday(q[0], q[1], 1); for (int d = 1; d <= days_in(q[0], q[1]); d++) { int k = w + d - 1; Rect c = {6 + k % 7 * cw, 2 * rh + 6 + k / 7 * rh, 6 + (k % 7 + 1) * cw, 3 * rh + 6 + k / 7 * rh}; n = 0; put2(s, &n, d, d > 9 ? 2 : 1); s[n] = 0; int now = q[0] * 512 + q[1] * 32 + d, hit = now >= day_key(q) && now <= MAX(day_key(q), t->e[0] ? day_key(t->e) : 0); if (hit) pill(dc, c, C_BLUE, C_BLUE, 8); text(dc, face, hit ? 0xffffff : C_INK, s, c, 0x25); } buf_end(&B, h); return 0; } }
  return DefWindowProcW(h, m, a, b);
}

int API MakeDragList(u32 h) { return 1; }
int API LBItemFromPt(u32 h, Pt p, int s) { ScreenToClient(h, &p); u32 r = SendMessageW(h, 0x1a9, 0, PACK(p.x, p.y)); return r >> 16 ? -1 : (int)r; }
void API DrawInsert(u32 p, u32 lb, int i) {}
void API GetEffectiveClientRect(u32 h, Rect *r, const int *v) { GetClientRect(h, r); for (v += 2; *v; v += 2) { u32 c = GetDlgItem(h, v[1]); if (c && style(c) & VISIBLE) { Rect q; GetWindowRect(c, &q); MapWindowPoints(0, h, (Pt *)&q, 2); if (q.t <= r->t) r->t = MAX(r->t, q.b); else r->b = MIN(r->b, q.t); } } }
int API ShowHideMenuCtl(u32 h, u32 id, int *v) { return 0; }
int API InitializeFlatSB(u32 h) { return 1; }
int API UninitializeFlatSB(u32 h) { return 0; }
int API FlatSB_SetScrollInfo(u32 h, int b, const Scroll *s, int r) { return SetScrollInfo(h, b, s, r); }
int API FlatSB_GetScrollInfo(u32 h, int b, Scroll *s) { return GetScrollInfo(h, b, s); }
int API FlatSB_SetScrollPos(u32 h, int b, int p, int r) { return SetScrollPos(h, b, p, r); }
int API FlatSB_GetScrollPos(u32 h, int b) { return GetScrollPos(h, b); }
int API FlatSB_SetScrollRange(u32 h, int b, int lo, int hi, int r) { return SetScrollRange(h, b, lo, hi, r); }
int API FlatSB_ShowScrollBar(u32 h, int b, int s) { return ShowScrollBar(h, b, s); }
int API FlatSB_EnableScrollBar(u32 h, int b, u32 a) { return 1; }
int API FlatSB_SetScrollProp(u32 h, u32 i, int v, int r) { return 1; }
int API FlatSB_GetScrollProp(u32 h, int i, int *v) { return 0; }
u32 API GetMUILanguage(void) { return 0x409; }
void API InitMUILanguage(u16 l) {}
u32 API LoadIconMetric(u32 inst, const wch *n, int big, uptr *out) { *out = LoadImageW(inst, n, 1, big ? 32 : 16, big ? 32 : 16, 0); return *out ? 0 : 0x80070715; }
u32 API LoadIconWithScaleDown(u32 inst, const wch *n, int cx, int cy, uptr *out) { *out = LoadImageW(inst, n, 1, cx, cy, 0); return *out ? 0 : 0x80070715; }
static const wch *task_text(u32 inst, const wch *s, wch *b) { if (!s) return L""; if (!IS_ID(s)) return s; b[0] = 0; LoadStringW(inst, (u32)s, b, 256); return b; }
u32 API TaskDialog(u32 p, u32 inst, const wch *title, const wch *main, const wch *body, u32 btn, const wch *icon, int *out) { wch a[256], b[256], c[256], *t = alloc(8192); const wch *x = task_text(inst, main, b), *y = task_text(inst, body, c); put_text(t, x, 2000); int n = lenw(t); if (n && *y) { t[n++] = '\n'; t[n++] = '\n'; } put_text(t + n, y, 2000); u32 ty = btn & 2 ? (btn & 8 ? 3 : 4) : btn & 16 ? 5 : btn & 8 ? 1 : 0; int r = MessageBoxW(p, t, task_text(inst, title, a), ty | ((u32)icon == 0xffff ? 0x30 : (u32)icon == 0xfffe ? 0x10 : 0x40)); release(t); if (out) *out = r; return 0; }
u32 API TaskDialogIndirect(const u32 *p, int *btn, int *radio, int *chk) { if (!p || *p != PICK(96, 160)) return 0x80070057; NARROW(p, "dqqddqqqq"); if (radio) *radio = 0; if (chk) *chk = 0; return TaskDialog(p[1], p[2], (wch *)p[5], (wch *)p[7], (wch *)p[8], p[4], (wch *)p[6], btn); }
u32 API DllGetVersion(u32 *p) { p[1] = 6; p[2] = 10; if (p[0] >= 20) { p[3] = 2600; p[4] = 2; } return 0; }
u32 API DllInstall(int i, const wch *s) { return 0; }
