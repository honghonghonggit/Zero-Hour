// 클립보드를 COM 물건(IDataObject)으로 주고받는 부분.
// 실제 윈도우는 비어 있어도 물건을 준다. 받은 물건을 확인 없이 부르는 프로그램이 있어서 "없다"고 답하면 안 된다.
// 클립보드의 주인은 user32이다. COM만 쓰는 명령줄 프로그램까지 user32를 읽지 않도록 쓸 때 찾는다.
typedef struct { u16 f; void *dev; u32 aspect; int page; u32 kind; } Form;
typedef struct { u32 kind; void *v, *owner; } Med;
enum { NO_FORMAT = 0x80040064, NO_KIND = 0x80040069, NO_ADVISE = 0x80040003 };
#define CLIP(name, ...) ((u32 (STD *)())GetProcAddress(LoadLibraryA("user32.dll"), name))(__VA_ARGS__)

/** 핸들의 종류. 그림은 그림 핸들로, 나머지는 메모리 덩이로 오간다. */
static u32 kind_of(u32 f) { return f == 2 || f == 9 ? 16 : f == 3 ? 32 : f == 14 ? 64 : 1; }
static void *copy_block(void *h) {
  u32 n = GlobalSize(h); void *g = GlobalAlloc(2, n);
  if (!g) return NULL;
  memcpy(GlobalLock(g), GlobalLock(h), n); GlobalUnlock(g); GlobalUnlock(h);
  return g;
}

typedef struct { void **vt; u32 refs, n, i; u16 f[64]; } Forms;
static const Guid ENUM_FORM = OLE_GUID(0x103), DATA_OBJECT = OLE_GUID(0x10e);
static u32 STD forms_query(Forms *o, const Guid *g, void **p) { if (!guid_eq(g, &UNKNOWN_) && !guid_eq(g, &ENUM_FORM)) { *p = NULL; return NO_FACE; } o->refs++; *p = o; return 0; }
static u32 STD forms_drop(Forms *o) { if (--o->refs) return o->refs; release(o); return 0; }
static u32 STD forms_next(Forms *o, u32 n, Form *t, u32 *got) {
  u32 k = 0;
  for (; k < n && o->i < o->n; k++, o->i++) t[k] = (Form){o->f[o->i], NULL, 1, -1, kind_of(o->f[o->i])};
  if (got) *got = k;
  return k == n ? 0 : S_FALSE;
}
static u32 STD forms_skip(Forms *o, u32 n) { o->i += n; if (o->i <= o->n) return 0; o->i = o->n; return S_FALSE; }
static u32 STD forms_reset(Forms *o) { o->i = 0; return 0; }
static u32 STD forms_clone(Forms *o, Forms **p) { *p = alloc(sizeof **p); **p = *o; (*p)->refs = 1; return 0; }
static void *FORMS[] = {forms_query, com_add, forms_drop, forms_next, forms_skip, forms_reset, forms_clone};

static u32 STD clip_query(Obj *o, const Guid *g, void **p) { if (!guid_eq(g, &UNKNOWN_) && !guid_eq(g, &DATA_OBJECT)) { *p = NULL; return NO_FACE; } o->refs++; *p = o; return 0; }
static u32 STD clip_drop(Obj *o) { if (--o->refs) return o->refs; release(o); return 0; }
static u32 STD clip_has(Obj *o, const Form *w) { return !CLIP("IsClipboardFormatAvailable", w->f) ? NO_FORMAT : w->kind & kind_of(w->f) ? 0 : NO_KIND; }
static u32 STD clip_get(Obj *o, const Form *w, Med *m) {
  u32 no = clip_has(o, w); void *h;
  memset(m, 0, sizeof *m);
  if (no) return no;
  if (!CLIP("OpenClipboard", 0)) return 0x800401d0; // 다른 창이 열어 둔 채다
  h = (void *)CLIP("GetClipboardData", w->f);
  if (h && kind_of(w->f) == 1) h = copy_block(h); // 받은 쪽이 지우므로 원본을 주면 안 된다
  else if (h && w->f == 2) h = (void *)CLIP("CopyImage", h, 0, 0, 0, 0);
  CLIP("CloseClipboard");
  if (!h) return NO_FORMAT;
  m->kind = kind_of(w->f); m->v = h;
  return 0;
}
static u32 STD clip_here(Obj *o, const Form *w, Med *m) { return NOT_IMPL; }
static u32 STD clip_same(Obj *o, const Form *a, Form *b) { *b = *a; b->dev = NULL; return 0x40130; }
static u32 STD clip_set(Obj *o, const Form *w, Med *m, int mine) { return NOT_IMPL; }
static u32 STD clip_forms(Obj *o, u32 way, Forms **p) {
  *p = NULL;
  if (way != 1) return NOT_IMPL;
  Forms *l = alloc(sizeof *l); l->vt = FORMS; l->refs = 1;
  if (CLIP("OpenClipboard", 0)) { for (u32 f = 0; l->n < countof(l->f) && (f = CLIP("EnumClipboardFormats", f));) l->f[l->n++] = f; CLIP("CloseClipboard"); }
  *p = l;
  return 0;
}
static u32 STD clip_advise(Obj *o, const Form *w, u32 k, void *s, u32 *id) { return NO_ADVISE; }
static u32 STD clip_unadvise(Obj *o, u32 id) { return NO_ADVISE; }
static u32 STD clip_advised(Obj *o, void **p) { *p = NULL; return NO_ADVISE; }
static void *CLIPS[] = {clip_query, com_add, clip_drop, clip_get, clip_here, clip_has, clip_same, clip_set, clip_forms, clip_advise, clip_unadvise, clip_advised};

static void *put_on; // 이 프로그램이 올려 둔 물건. "아직 내 것인가"를 물을 때 쓴다
u32 API OleGetClipboard(void **p) {
  if (!p) return BAD_ARG;
  Obj *o = alloc(sizeof *o); o->vt = CLIPS; o->refs = 1; *p = o;
  return 0;
}
/** 실제 윈도우는 누가 붙여 넣을 때 물건에게 물어보지만 여기서는 올릴 때 한꺼번에 받아 둔다. 붙여 넣는 쪽에서 보이는 것은 같다. */
u32 API OleSetClipboard(void *d) {
  void *e = NULL, *old = put_on; Form w; u32 got;
  if (!CLIP("OpenClipboard", 0)) return 0x800401d0;
  CLIP("EmptyClipboard");
  if (d) { CALL_(d, 1); if (CALL_(d, 8, 1, &e)) e = NULL; }
  while (e && !CALL_(e, 3, 1, &w, &got)) {
    Med m = {0}; w.kind &= kind_of(w.f);
    if (w.kind && !CALL_(d, 3, &w, &m) && m.v) { CLIP("SetClipboardData", w.f, m.kind == 1 && m.owner ? copy_block(m.v) : m.v); if (m.owner) com_drop(m.owner); }
    if (w.dev) CoTaskMemFree(w.dev);
  }
  com_drop(e); CLIP("CloseClipboard");
  put_on = d; com_drop(old);
  return 0;
}
u32 API OleFlushClipboard(void) { com_drop(put_on); put_on = NULL; return 0; }
u32 API OleIsCurrentClipboard(void *d) { return d && d == put_on ? 0 : S_FALSE; }

// ---- 끌어다 놓기를 받는 창 ----
// 등록하면 물건을 하나 붙잡아 둬야 한다. 등록하자마자 자기 몫을 놓는 프로그램은 안 그러면 그 자리에서 물건이 사라진다.
#define DROP_PROP L"OleDropTargetInterface"
#define ON_COM(o, slot) ((u32 (STD *)(void *))(*(void ***)(o))[slot])(o)
u32 API RegisterDragDrop(u32 h, void *target) {
  if (!target) return 0x80070057;
  if (!CLIP("IsWindow", h)) return 0x80040102;
  if (CLIP("GetPropW", h, DROP_PROP)) return 0x80040101;
  ON_COM(target, 1);
  CLIP("SetPropW", h, DROP_PROP, (uptr)target);
  return 0;
}
u32 API RevokeDragDrop(u32 h) {
  if (!CLIP("IsWindow", h)) return 0x80040102;
  void *o = (void *)(uptr)CLIP("RemovePropW", h, DROP_PROP);
  if (!o) return 0x80040100;
  ON_COM(o, 2);
  return 0;
}
