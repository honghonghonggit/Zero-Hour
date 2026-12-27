// 형 설명서(type library, .tlb): "이 물건에는 이런 이름의 함수가 있고 인자는 이런 형이다"를 적은 파일.
// 스크립트와 자동화 프로그램은 이것을 보고 이름으로 함수를 찾고, 받은 값을 함수가 바라는 형으로 바꿔 부른다.
// 파일의 구조는 MSFT로 시작하는 새 형식만 읽는다. 윈도우 95 이전의 SLTG 형식은 "모르는 형식"이라고 답한다.
// from kernel32.dll
u32 K LoadLibraryExW(const wch *, u32, u32);
u32 K SearchPathW(const wch *, const wch *, const wch *, u32, wch *, wch **);
void *K LockResource(void *);
// from advapi32.dll
u32 K RegCreateKeyExW(u32, const wch *, u32, wch *, u32, u32, void *, uptr *, u32 *);
u32 K RegOpenKeyExW(u32, const wch *, u32, u32, uptr *);
u32 K RegSetValueExW(u32, const wch *, u32, u32, const void *, u32);
u32 K RegQueryValueExW(u32, const wch *, u32 *, u32 *, void *, u32 *);
u32 K RegEnumKeyExW(u32, u32, wch *, u32 *, u32 *, wch *, u32 *, void *);
u32 K RegDeleteKeyW(u32, const wch *);
u32 K RegCloseKey(u32);
// from oleaut32.dll
u32 K LoadTypeLib(const wch *, void **);
u32 K LoadRegTypeLib(const Guid *, u16, u16, u32, void **);

enum { ELSEWHERE = 0x8002802b, NO_NAME = 0x80020006, NO_MEMBER = 0x80020003, NO_PARAM = 0x80020004, BAD_COUNT = 0x8002000e, THREW = 0x80020009, NOT_OPTIONAL = 0x8002000f, NOT_REGISTERED = 0x8002801d, CANNOT_LOAD = 0x80029c4a };
enum { K_ENUM, K_RECORD, K_MODULE, K_INTERFACE, K_DISPATCH, K_COCLASS, K_ALIAS, K_UNION };
enum { T_VOID = 24, T_HRESULT, T_PTR, T_SAFE, T_CARRAY, T_USER };
enum { P_LCID = 4, P_RET = 8, P_OPT = 16, P_DEF = 32, F_DUAL = 0x40, F_OLEAUTO = 0x100 };

typedef struct Td { union { struct Td *to; struct Ad *arr; u32 href; }; u16 vt; } Td;
typedef struct Ad { Td of; u16 dims; Bound b[1]; } Ad;
typedef struct { Td t; void *def; u16 flags; } Ed;
typedef struct { u32 id; u32 *codes; Ed *par; int kind, inv, conv; i16 n, opt, slot, ncodes; Ed ret; u16 flags; } Fd;
typedef struct { u32 id; wch *schema; union { u32 at; Var *val; }; Ed t; u16 flags; int kind; } Vd;
typedef struct { Guid id; u32 lang, r, make, unmake; wch *schema; u32 size; int kind; u16 funcs, vars, impls, vft, align, flags, major, minor; Td alias; u32 r2; u16 idl; } Ta;
typedef struct { Guid id; u32 lang; int sys; u16 major, minor, flags; } La;

typedef struct { Fd d; wch *name, *help, **par; u32 ctx; } Func;
typedef struct { Vd d; wch *name, *help; u32 ctx; } Vari;
typedef struct { u32 href; int flags; } Impl;
typedef struct Info { Obj o; struct Lib *lib; int no, view; struct Data *d; } Info; // view: 이중 인터페이스를 함수 표 쪽에서 본 것
typedef struct Data { Ta a; wch *name, *help; u32 ctx; Func *f; Vari *v; Impl *im; u32 base; } Data;
typedef struct Lib { Obj o; La a; wch *name, *help, *file, path[260]; u32 ctx; int n; Data *t; u8 *b; u32 len, *seg, widen; struct Bit { struct Bit *next; } *bits; struct Lib *next; } Lib;

static Lib *open_libs;

// ---- 파일 읽기 ----
/** 설명서와 함께 살고 함께 없어지는 메모리 */
static void *keep(Lib *l, u32 n) { struct Bit *p = alloc(n + sizeof *p); p->next = l->bits; l->bits = p; return p + 1; }
static u32 at32(Lib *l, u32 o) { return o + 4 <= l->len ? *(u32 *)(l->b + o) : ~0u; }
static u16 at16(Lib *l, u32 o) { return o + 2 <= l->len ? *(u16 *)(l->b + o) : 0; }
/** 구역 s의 자리 o가 파일의 어디인가 */
static u32 place(Lib *l, int s, u32 o) { return l->seg[4 * s] + o; }
enum { S_INFO, S_IMP, S_FILE, S_REF, S_HASH, S_GUID, S_X, S_NAME, S_TEXT, S_TYPE, S_ARRAY, S_VALUE };
static wch *text_at(Lib *l, u32 o, u32 n) {
  if (o + n > l->len) return NULL;
  char *t = alloc(n + 1); memcpy(t, l->b + o, n); wch *w = keep(l, 2 * n + 2); MultiByteToWideChar(0, 0, t, n, w, n); release(t); return w;
}
static wch *name_at(Lib *l, u32 o) { if ((int)o < 0) return NULL; o = place(l, S_NAME, o); return text_at(l, o + 12, at32(l, o + 8) & 255); }
static wch *help_at(Lib *l, u32 o) { if ((int)o < 0) return NULL; o = place(l, S_TEXT, o); return text_at(l, o + 2, at16(l, o)); }
static Guid guid_at(Lib *l, u32 o) { Guid g = {0}; if ((int)o >= 0) { o = place(l, S_GUID, o); if (o + 16 <= l->len) memcpy(&g, l->b + o, 16); } return g; }
static Td type_at(Lib *l, u32 t, int deep) {
  Td o = {0};
  if ((int)t < 0) { o.vt = t & 0xfff; return o; } // 간단한 형은 번호 그대로 적혀 있다
  u32 p = place(l, S_TYPE, t), v = at32(l, p + 4); o.vt = at16(l, p) & 0xfff;
  if (deep > 20) return o;
  if (o.vt == T_PTR || o.vt == T_SAFE) { o.to = keep(l, sizeof(Td)); *o.to = type_at(l, v, deep + 1); }
  else if (o.vt == T_USER) o.href = v;
  else if (o.vt == T_CARRAY) {
    u32 a = place(l, S_ARRAY, v); int n = at16(l, a + 4); Ad *d = o.arr = keep(l, sizeof *d + n * sizeof(Bound));
    d->of = type_at(l, at32(l, a), deep + 1); d->dims = n; for (int i = 0; i < n; i++) d->b[i] = (Bound){at32(l, a + 8 + 8 * i), at32(l, a + 12 + 8 * i)};
  }
  return o;
}
static void value_at(Lib *l, u32 o, Var *v) {
  memset(v, 0, sizeof *v);
  if ((int)o < 0) { v->vt = o >> 26 & 31; v->w = o & 0x3ffffff; if (v->vt == BOOL && v->w) v->w = 0xffff; return; } // 작은 값은 자리 대신 값이 들어 있다
  o = place(l, S_VALUE, o); v->vt = at16(l, o); o += 2;
  if (v->vt == BSTR) { int n = at32(l, o); if (n >= 0) { wch *t = text_at(l, o + 4, n); v->s = SysAllocStringLen(t, n); } return; }
  v->lo = at32(l, o); if (v->vt == R8 || v->vt == CY || v->vt == DATE || v->vt == I8_ || v->vt == UI8) v->hi = at32(l, o + 4);
}
static void funcs_at(Lib *l, Data *d, u32 at) {
  int nf = d->a.funcs, nv = d->a.vars; u32 len = at32(l, at), rec = at + 4, tail = rec + len;
  d->f = keep(l, nf * sizeof(Func)); d->v = keep(l, nv * sizeof(Vari));
  for (int i = 0; i < nf + nv; i++, rec += at32(l, rec) & 0xffff) {
    u32 size = at32(l, rec) & 0xffff, id = at32(l, tail + 4 * i), name = at32(l, tail + 4 * (nf + nv) + 4 * i);
    if (size < 20 || rec + size > l->len) { d->a.funcs = MIN(i, nf); d->a.vars = MAX(0, i - nf); return; }
    if (i >= nf) {
      Vari *v = d->v + i - nf; int more = (size - 20) / 4;
      v->name = name_at(l, name); v->d.id = id; v->d.kind = at16(l, rec + 12); v->d.flags = at32(l, rec + 8); v->d.t.t = type_at(l, at32(l, rec + 4), 0);
      if (v->d.kind == 2) { v->d.val = keep(l, sizeof(Var)); value_at(l, at32(l, rec + 16), v->d.val); } else v->d.at = at32(l, rec + 16);
      if (more > 0) v->ctx = at32(l, rec + 20); if (more > 1) v->help = help_at(l, at32(l, rec + 24));
      continue;
    }
    Func *f = d->f + i; u32 how = at32(l, rec + 16); int n = at16(l, rec + 20), defs = how >> 12 & 1, more = ((int)size - 24 - n * (defs ? 16 : 12)) / 4;
    f->name = name_at(l, name); f->d.id = id; f->d.kind = how & 7; f->d.inv = how >> 3 & 15; f->d.conv = how >> 8 & 15; f->d.n = n; f->d.opt = at16(l, rec + 22); f->d.slot = f->d.kind == 4 ? 0 : (at16(l, rec + 12) & ~1) * l->widen; // 이름으로만 부르는 함수에는 표의 칸이 없다
    f->d.flags = at32(l, rec + 8); f->d.ret.t = type_at(l, at32(l, rec + 4), 0);
    if (more > 0) f->ctx = at32(l, rec + 24); if (more > 1) f->help = help_at(l, at32(l, rec + 28));
    f->d.par = keep(l, n * sizeof(Ed)); f->par = keep(l, sizeof(void *) * n);
    u32 p = rec + size - 12 * n, q = p - 4 * n;
    for (int j = 0; j < n; j++, p += 12) {
      Ed *e = f->d.par + j; e->t = type_at(l, at32(l, p), 0); f->par[j] = name_at(l, at32(l, p + 4)); e->flags = at32(l, p + 8);
      if (defs && e->flags & P_DEF) { u32 *x = keep(l, 8 + sizeof(Var)); x[0] = 8 + sizeof(Var); value_at(l, at32(l, q + 4 * j), (Var *)(x + 2)); e->def = x; }
    }
  }
}
static Lib *parse(u8 *b, u32 len, const wch *path) {
  Lib *l = alloc(sizeof *l); l->b = b; l->len = len;
  l->n = at32(l, 0x20); u32 vary = at32(l, 0x14); l->widen = (vary & 15) == 3 ? 1 : sizeof(void *) / 4; u32 at = 0x54 + (vary >> 8 & 1) * 4;
  if (l->n > 100000 || at + 4 * l->n + 240 > len) { release(l); return NULL; }
  l->seg = (u32 *)(b + at + 4 * l->n);
  l->a = (La){guid_at(l, at32(l, 8)), at32(l, 16), l->widen == 2 ? 3 : vary & 15, at16(l, 0x18), at16(l, 0x1a), at16(l, 0x1c) | (*path ? 8 : 0)};
  l->name = name_at(l, at32(l, 0x38)); l->help = help_at(l, at32(l, 0x24)); l->file = help_at(l, at32(l, 0x3c)); l->ctx = at32(l, 0x2c); put_text(l->path, path, 260);
  l->t = keep(l, l->n * sizeof(Data));
  for (int i = 0; i < l->n; i++) {
    Data *d = l->t + i; u32 r = place(l, S_INFO, 0x64 * i), k = at32(l, r), one = at32(l, r + 0x54);
    d->name = name_at(l, at32(l, r + 0x34)); d->help = help_at(l, at32(l, r + 0x3c)); d->ctx = at32(l, r + 0x44); d->base = ~0u;
    d->a = (Ta){.id = guid_at(l, at32(l, r + 0x2c)), .lang = l->a.lang, .make = ~0u, .unmake = ~0u, .kind = k & 15, .align = k >> 11 & 31, .funcs = at16(l, r + 0x18), .vars = at16(l, r + 0x1a),
      .impls = at16(l, r + 0x4c), .vft = at16(l, r + 0x4e) * l->widen, .size = at32(l, r + 0x50), .flags = at32(l, r + 0x30), .major = at16(l, r + 0x38), .minor = at16(l, r + 0x3a)};
    if (d->a.kind == K_ALIAS) d->a.alias = type_at(l, one, 0);
    else if (d->a.kind == K_COCLASS) {
      d->im = keep(l, d->a.impls * sizeof(Impl)); u32 q = one;
      for (int j = 0; j < d->a.impls && (int)q >= 0; j++) { u32 p = place(l, S_REF, q); d->im[j] = (Impl){at32(l, p), at32(l, p + 4)}; q = at32(l, p + 12); }
    } else if (d->a.kind == K_INTERFACE || d->a.kind == K_DISPATCH) { if (one != ~0u) { d->base = one; d->im = keep(l, sizeof(Impl)); d->im[0].href = one; d->a.impls = 1; } }
    u32 mem = at32(l, r + 4);
    if (mem != ~0u && d->a.funcs + d->a.vars) funcs_at(l, d, mem); else d->a.funcs = d->a.vars = 0;
  }
  return l;
}

// ---- 형 하나(ITypeInfo) ----
static void *INFO_VT[];
static Info *info_of(Lib *l, int i, int view) { Info *t = alloc(sizeof *t); t->o = (Obj){INFO_VT, 1}; t->lib = l; t->no = i; t->view = view; t->d = l->t + i; l->o.refs++; return t; }
static int kind_of(Info *t) { return t->view ? K_INTERFACE : t->d->a.kind; }
static u32 STD ti_ask(Info *t, const Guid *g, void **o) { *o = NULL; if (!guid_eq(g, &OLE_GUID(0)) && !guid_eq(g, &OLE_GUID(0x20401))) return NO_FACE; *o = t; t->o.refs++; return 0; }
static u32 STD ti_free(Info *t) { if (--t->o.refs) return t->o.refs; com_drop(t->lib); release(t); return 0; }
static u32 STD ti_ref(Info *t, u32 href, Info **o);
static Info *base_of(Info *t) { Info *b = NULL; if (t->d->base != ~0u) ti_ref(t, t->d->base, &b); if (b && b->d->a.kind == K_DISPATCH) b->view = 1; return b; }
/** 물려받은 것까지 모두 몇 개의 함수인가 */
static int inherited(Info *t) { Info *b = base_of(t); int n = b ? inherited(b) + b->d->a.funcs : 0; com_drop(b); return n; }
static u32 STD ti_attr(Info *t, Ta **o) {
  if (!o) return BAD_ARG; Ta *a = *o = alloc(sizeof *a); *a = t->d->a;
  if (kind_of(t) == K_DISPATCH) { if (a->flags & F_DUAL) a->funcs = a->vft / sizeof(void *); a->vft = 7 * sizeof(void *); a->impls = 1; a->flags &= ~F_OLEAUTO; }
  else if (t->view) { a->kind = K_INTERFACE; Info *b = base_of(t); a->funcs = t->d->a.funcs; com_drop(b); }
  return 0;
}
static u32 STD ti_comp(Info *t, void **o) { *o = NULL; return NOT_IMPL; }
/** 물려받은 함수의 형은 그 위 형의 이름표로 적혀 있다. 몇 대 위의 것인지를 이름표 맨 위 바이트에 적어 옮긴다 */
static int links(const Td *t) { int n = 0; while (t->vt == T_PTR || t->vt == T_SAFE) t = t->to, n++; return n; }
static Td *lifted(Td *t, Td *room, int up) { for (;; t = room, room++) { if (t->vt == T_USER) t->href += up << 24; if (t->vt != T_PTR && t->vt != T_SAFE) return room; *room = *t->to; t->to = room; } }
static Fd *copy_fd(const Fd *f, int disp, int up) {
  int n = links(&f->ret.t); for (int i = 0; i < f->n; i++) n += links(&f->par[i].t);
  Fd *d = alloc(sizeof *d + f->n * sizeof(Ed) + n * sizeof(Td)); *d = *f; d->par = (Ed *)(d + 1); memcpy(d->par, f->par, f->n * sizeof(Ed));
  if (up) { Td *room = lifted(&d->ret.t, (Td *)(d->par + f->n), up); for (int i = 0; i < f->n; i++) room = lifted(&d->par[i].t, room, up); }
  if (disp && d->ret.t.vt == T_HRESULT) { // 스크립트 쪽에서는 마지막 [retval] 인자가 함수의 결과로 보인다
    if (d->n && d->par[d->n - 1].flags & P_RET && d->par[d->n - 1].t.vt == T_PTR) d->ret.t = *d->par[--d->n].t.to; else d->ret.t = (Td){.vt = T_VOID};
  }
  return d;
}
/** 스크립트 쪽에서 본 번호 i의 함수. 물려받은 함수가 앞에 온다 */
static Func *func_no(Info *t, int i, int all, int *up) {
  if (all) { Info *b = base_of(t); int n = b ? inherited(b) + b->d->a.funcs : 0; if (i < n) { Func *f = func_no(b, i, 1, up); com_drop(b); ++*up; return f; } com_drop(b); i -= n; }
  *up = 0; return (u32)i < t->d->a.funcs ? t->d->f + i : NULL;
}
static u32 STD ti_func(Info *t, u32 i, Fd **o) {
  if (!o) return BAD_ARG; *o = NULL; int disp = kind_of(t) == K_DISPATCH; int up; Func *f = func_no(t, i, disp && t->d->a.flags & F_DUAL, &up); if (!f) return ELSEWHERE;
  *o = copy_fd(&f->d, disp, up); if (disp) (*o)->kind = 4; return 0;
}
static u32 STD ti_var(Info *t, u32 i, Vd **o) { if (!o) return BAD_ARG; if (i >= t->d->a.vars) return ELSEWHERE; *o = alloc(sizeof **o); **o = t->d->v[i].d; return 0; }
static Func *func_id(Info *t, u32 id, int inv) { for (int i = 0; i < t->d->a.funcs; i++) { Func *f = t->d->f + i; if (f->d.id == id && (!inv || f->d.inv & inv)) return f; } return NULL; }
static Vari *var_id(Info *t, u32 id) { for (int i = 0; i < t->d->a.vars; i++) if (t->d->v[i].d.id == id) return t->d->v + i; return NULL; }
static u32 names_of(Info *t, u32 id, wch **o, u32 cap, u32 *n, int disp) {
  if (!o) return BAD_ARG; *n = 0; Func *f = func_id(t, id, 0); Vari *v = f ? NULL : var_id(t, id);
  if (v) { *o = SysAllocString(v->name); *n = 1; return 0; }
  if (!f) { Info *b = base_of(t); u32 r = ELSEWHERE; if (b) r = names_of(b, id, o, cap, n, disp); com_drop(b); return r; }
  for (int i = 0; i <= f->d.n && i < cap; i++) { wch *s = i ? f->par[i - 1] : f->name; if (!s || i && disp && f->d.par[i - 1].flags & P_RET) break; o[i] = SysAllocString(s); ++*n; }
  return 0;
}
static u32 STD ti_names(Info *t, u32 id, wch **o, u32 cap, u32 *n) { return names_of(t, id, o, cap, n, kind_of(t) == K_DISPATCH); }
static u32 STD ti_impl(Info *t, u32 i, u32 *o) {
  if (!o) return BAD_ARG; int k = kind_of(t);
  if (i == ~0u) { if (t->d->a.kind != K_DISPATCH || !(t->d->a.flags & F_DUAL)) return ELSEWHERE; *o = -2; return 0; } // 짝이 되는 다른 쪽 모습
  if (k == K_DISPATCH) { if (i) return ELSEWHERE; *o = t->d->base == ~0u ? -1 : -3; if (*o == -1) *o = -3; return 0; }
  if (i >= t->d->a.impls || !t->d->im) return ELSEWHERE; *o = t->d->im[i].href; return 0;
}
static u32 STD ti_impl_flags(Info *t, u32 i, int *o) { if (!o) return BAD_ARG; *o = 0; if (t->d->a.kind == K_DISPATCH && !i) return 0; if (i >= t->d->a.impls) return ELSEWHERE; *o = t->d->im ? t->d->im[i].flags : 0; return 0; }
static int member(Info *t, const wch *n, int k, u32 *id, Func **f) {
  for (int i = 0; i < t->d->a.funcs; i++) if (t->d->f[i].name && same(n, t->d->f[i].name)) { *id = t->d->f[i].d.id; *f = t->d->f + i; return 1; }
  for (int i = 0; i < t->d->a.vars; i++) if (t->d->v[i].name && same(n, t->d->v[i].name)) { *id = t->d->v[i].d.id; *f = NULL; return 1; }
  return 0;
}
static u32 STD ti_ids(Info *t, wch **n, u32 k, u32 *id) {
  if (!n || !id || !k) return BAD_ARG; Func *f = NULL;
  for (u32 i = 0; i < k; i++) id[i] = ~0u;
  if (!member(t, *n, k, id, &f)) {
    u32 r = NO_NAME; // 물려받은 쪽에서 이어 찾는다
    for (int i = 0; i < t->d->a.impls && t->d->im && r == NO_NAME; i++) { Info *b; if (ti_ref(t, t->d->im[i].href, &b)) continue; r = ti_ids(b, n, k, id); com_drop(b); }
    return r;
  }
  u32 r = 0;
  for (u32 i = 1; i < k; i++) { int j = 0; for (; f && j < f->d.n; j++) if (f->par[j] && same(n[i], f->par[j])) break; if (f && j < f->d.n) id[i] = j; else r = NO_NAME; }
  return r;
}
static u32 STD ti_doc(Info *t, u32 id, wch **name, wch **help, u32 *ctx, wch **file) {
  wch *n = t->d->name, *h = t->d->help; u32 c = t->d->ctx;
  if (id != ~0u) {
    Func *f = func_id(t, id, 0); Vari *v = f ? NULL : var_id(t, id);
    if (f) n = f->name, h = f->help, c = f->ctx; else if (v) n = v->name, h = v->help, c = v->ctx;
    else { Info *b = base_of(t); u32 r = b ? ti_doc(b, id, name, help, ctx, file) : ELSEWHERE; com_drop(b); return r; }
  }
  if (name) *name = SysAllocString(n); if (help) *help = SysAllocString(h); if (ctx) *ctx = c; if (file) *file = SysAllocString(t->lib->file);
  return 0;
}
static u32 STD ti_entry(Info *t, u32 id, int inv, wch **dll, wch **name, u16 *no) { if (dll) *dll = NULL; if (name) *name = NULL; if (no) *no = 0; return t->d->a.kind == K_MODULE ? NOT_IMPL : 0x8002801b; }
static Lib *std_lib(void);
/** 이름표(href)가 가리키는 형. 다른 설명서의 것이면 그 설명서를 불러온다 */
static u32 STD ti_ref(Info *t, u32 href, Info **o) {
  if (!o) return BAD_ARG; *o = NULL; Lib *l = t->lib;
  if (href == -2) { if (!(t->d->a.flags & F_DUAL)) return ELSEWHERE; *o = info_of(l, t->no, !t->view); return 0; }
  if (href == -1) { *o = t; t->o.refs++; return 0; }
  if (href == -3) { Lib *s = std_lib(); return s ? CALL_(s, 6, &OLE_GUID(0x20400), o) : ELSEWHERE; }
  if (href >> 24) { Info *b = base_of(t); u32 r = b ? ti_ref(b, href - (1 << 24), o) : ELSEWHERE; com_drop(b); return r; }
  if (!(href & 1)) { u32 i = href / 0x64; if (i >= l->n) return ELSEWHERE; *o = info_of(l, i, 0); return 0; }
  u32 p = place(l, S_IMP, href & ~3), f = place(l, S_FILE, at32(l, p + 4)), how = at32(l, p); if (p + 12 > l->len) return ELSEWHERE;
  Guid g = guid_at(l, at32(l, p + 8)), lg = guid_at(l, at32(l, f)); void *other = NULL; u32 r;
  if (how & 0x10000 && (guid_eq(&g, &OLE_GUID(0)) || guid_eq(&g, &OLE_GUID(0x20400))) || guid_eq(&lg, &std_lib()->a.id)) { other = std_lib(); com_add(other); }
  else if (LoadRegTypeLib(&lg, at16(l, f + 8), at16(l, f + 10), 0, &other)) {
    u32 n = at16(l, f + 12) >> 2; wch *w = text_at(l, f + 14, n), full[260]; int cut = lenw(l->path); put_text(full, l->path, 260); while (cut && full[cut - 1] != '\\') cut--; put_text(full + cut, w, 260 - cut);
    if (LoadTypeLib(full, &other) && LoadTypeLib(w, &other)) return CANNOT_LOAD;
  }
  r = how & 0x10000 ? CALL_(other, 6, &g, o) : CALL_(other, 4, at32(l, p + 8) / 0x64, o); com_drop(other); return r;
}
static u32 STD ti_address(Info *t, u32 id, int inv, void **o) { *o = NULL; return 0x800288bd; }
static u32 STD ti_make(Info *t, void *outer, const Guid *g, void **o) {
  *o = NULL; if (t->d->a.kind != K_COCLASS) return 0x80020010;
  u32 m = LoadLibraryW(L"ole32.dll"); u32 (STD *make)() = (void *)GetProcAddress(m, "CoCreateInstance"); return make(&t->d->a.id, outer, 21, g, o);
}
static u32 STD ti_mops(Info *t, u32 id, wch **o) { *o = NULL; return 0; }
static u32 STD ti_lib(Info *t, Lib **o, u32 *no) { if (o) { *o = t->lib; t->lib->o.refs++; } if (no) *no = t->no; return 0; }
static void STD ti_done(Info *t, void *p) { release(p); }

// ---- 이름으로 부르기 ----
#define PTR_ PICK(I4, I8_) /* 주소 한 칸 */
#ifdef _WIN64
/** 앞의 네 칸은 레지스터로도 건넨다. 정수인지 소수인지는 받는 쪽만 알므로 양쪽에 다 넣는다. 소수로 돌아온 값은 *f에 적는다 */
static u64 raw_call(void *fn, const uptr *a, int n, double *f) {
  u64 r = n, kept; const uptr *from = a; register double x __asm__("xmm0");
  __asm__ volatile("mov %%rsp, %1\n lea 4(%0), %%rcx\n and $-2, %%rcx\n shl $3, %%rcx\n sub %%rcx, %%rsp\n mov %%rsp, %%rdi\n mov %0, %%rcx\n mov %5, %%rax\n rep movsq\n"
    "mov (%%rsp), %%rcx\n mov 8(%%rsp), %%rdx\n mov 16(%%rsp), %%r8\n mov 24(%%rsp), %%r9\n movq %%rcx, %%xmm0\n movq %%rdx, %%xmm1\n movq %%r8, %%xmm2\n movq %%r9, %%xmm3\n call *%%rax\n mov %1, %%rsp\n mov %%rax, %0"
    : "+&b"(r), "=&r"(kept), "=x"(x), "+S"(from) : "0"(r), "r"(fn) : "rax", "rcx", "rdx", "rdi", "r8", "r9", "r10", "r11", "xmm1", "xmm2", "xmm3", "xmm4", "xmm5", "memory", "cc");
  *f = x; return r;
}
#else
/** 인자 n칸을 그대로 쌓고 부른다. 받는 쪽이 치우든 부른 쪽이 치우든 뒤에 esp를 되돌린다 */
static u64 raw_call(void *fn, const u32 *a, int n) {
  u32 lo, hi, left = n;
  __asm__ volatile("push %%ebx\n mov %%esp, %%ebx\n 1: test %%ecx, %%ecx\n jz 2f\n dec %%ecx\n pushl (%4, %%ecx, 4)\n jmp 1b\n 2: call *%3\n mov %%ebx, %%esp\n pop %%ebx" : "=a"(lo), "=d"(hi), "+c"(left) : "D"(fn), "S"(a) : "memory", "cc");
  return lo | (u64)hi << 32;
}
#endif
static int is_wide(int vt) { return vt == R8 || vt == CY || vt == DATE || vt == I8_ || vt == UI8; }
u32 API DispCallFunc(void *me, uptr slot, int conv, u16 ret, u32 n, const u16 *vt, Var **arg, Var *out) {
  uptr *a = alloc(16 * n + 16); u32 k = 0; if (me) a[k++] = (uptr)me;
  if (conv != 1 && conv != 4) { release(a); return BAD_ARG; }
#ifdef _WIN64 // 어떤 값이든 한 칸이고, 한 칸에 안 들어가는 VARIANT는 주소로 건넨다
  void *fn = me ? (*(void ***)me)[slot / 8] : (void *)slot; Var o = {.vt = ret}; double f;
  if (ret == VARI) a[k++] = (uptr)&o;
  for (u32 i = 0; i < n; i++) { int t = vt[i], z = size_of(t & (ARRAY | BYREF) ? BSTR : t); a[k] = 0; if (t == VARI || t == DEC) a[k] = (uptr)arg[i]; else memcpy(a + k, &arg[i]->w, z ? z : 4); k++; }
  u64 v = raw_call(fn, a, k, &f); if (ret == R4) o.r4 = *(float *)&f; else if (ret == R8 || ret == DATE) o.r8 = f; else if (ret != VARI) o.u8_ = size_of(ret & (ARRAY | BYREF) ? BSTR : ret) == 8 ? v : (u32)v;
#else
  for (u32 i = 0; i < n; i++) { int t = vt[i]; if (t == VARI) { memcpy(a + k, arg[i], 16); k += 4; } else if (is_wide(t)) { a[k++] = arg[i]->lo; a[k++] = arg[i]->hi; } else if (t == I2 || t == BOOL) a[k++] = arg[i]->i2; else if (t == UI2) a[k++] = (u16)arg[i]->i2; else if (t == I1) a[k++] = arg[i]->i1; else if (t == UI1) a[k++] = (u8)arg[i]->i1; else a[k++] = arg[i]->w; }
  void *fn = me ? (*(void ***)me)[slot / 4] : (void *)slot; Var o = {.vt = ret};
  if (ret == VARI) { // 큰 결과는 담을 자리를 맨 앞(me 다음이 아니라 앞)에 받는다
    memmove(a + 1, a, 4 * k); a[0] = (u32)&o; k++; if (me) { a[0] = (u32)me; a[1] = (u32)&o; } raw_call(fn, a, k);
  } else { u64 v = raw_call(fn, a, k); if (ret == R4) __asm__ volatile("fstps %0" : "=m"(o.r4)); else if (ret == R8 || ret == DATE) __asm__ volatile("fstpl %0" : "=m"(o.r8)); else o.u8_ = is_wide(ret) ? v : (u32)v; }
#endif
  if (out && ret != T_VOID) *out = o; else if (out) out->vt = EMPTY; release(a); return 0;
}
/** 형을 값의 종류로. 열거형은 정수, 인터페이스는 물건의 주소가 된다 */
static int plain_vt(Info *t, const Td *d, int deep) {
  if (deep > 8) return I4;
  if (d->vt == T_HRESULT) return ERR; if (d->vt == INT) return I4; if (d->vt == UINT) return UI4;
  if (d->vt == T_SAFE) return ARRAY | plain_vt(t, d->to, deep + 1);
  if (d->vt == T_USER || d->vt == T_PTR && d->to->vt == T_USER) {
    Info *r; int v = I4, k, p = d->vt == T_PTR; Td *u = p ? d->to : (Td *)d; if (ti_ref(t, u->href, &r)) return UNK; k = r->d->a.kind;
    if (k == K_ALIAS) { Td a = r->d->a.alias, q = {.to = &a, .vt = T_PTR}; v = plain_vt(r, p ? &q : &a, deep + 1); }
    else if (k == K_ENUM) v = p ? BYREF | I4 : I4; else if (k == K_DISPATCH) v = DISP;
    else if (k == K_INTERFACE) { v = UNK; Info *b = r; b->o.refs++; while (b) { if (guid_eq(&b->d->a.id, &OLE_GUID(0x20400))) v = DISP; Info *c = base_of(b); com_drop(b); b = c; } }
    else if (k == K_COCLASS) v = DISP; else v = BYREF | 36;
    com_drop(r); return v;
  }
  if (d->vt == T_PTR) { int v = plain_vt(t, d->to, deep + 1); return v & BYREF ? BYREF | I4 : BYREF | v; }
  return d->vt;
}
typedef struct { Var *v; u32 *named, n, nn; } Args; // DISPPARAMS
typedef struct { u16 code, z; wch *from, *what, *help; u32 ctx; void *z2, *later; u32 hr; } Fault; // EXCEPINFO
static u32 STD ti_call(Info *t, void *me, u32 id, u16 how, Args *dp, Var *out, Fault *ex, u32 *bad) {
  if (!dp) return BAD_ARG; Var *va = dp->v; u32 *named = dp->named, na = dp->n, nn = dp->nn;
  if (na && !va || nn && !named) return BAD_ARG;
  Func *f = func_id(t, id, how);
  if (!f) {
    Vari *v = var_id(t, id);
    if (!v) { Info *b = base_of(t); u32 r = NO_MEMBER; if (b && b->d->a.kind != K_INTERFACE || b && !guid_eq(&b->d->a.id, &OLE_GUID(0x20400))) r = ti_call(b, me, id, how, dp, out, ex, bad); com_drop(b); return r; }
    if (v->d.kind == 2) { if (how & 2 && out) return VariantCopy(out, v->d.val); return NO_MEMBER; }
    if (v->d.kind == 0) { // 구조체의 칸을 바로 읽고 쓴다
      Var w = {.vt = BYREF | plain_vt(t, &v->d.t.t, 0), .p = (u8 *)me + v->d.at};
      if (how & 2) { if (na) return BAD_COUNT; VariantInit(out); return VariantCopyInd(out, &w); }
      if (na != 1) return BAD_COUNT; Var c = {0}; u32 r = VariantChangeType(&c, va, 0, w.vt & ~BYREF); if (!r) { if (c.vt == VARI) memcpy(w.p, &c, sizeof c); else memcpy(w.p, &c.w, size_of(c.vt & ARRAY ? BSTR : c.vt)); } return r;
    }
    return NO_MEMBER;
  }
  int n = f->d.n, used = 0, put = nn && named[0] == (u32)-3; u32 r = 0;
  if (t->d->a.kind == K_DISPATCH && !(t->d->a.flags & F_DUAL) && f->d.kind == 4) { // 함수 표가 없는 것은 물건에게 이름 번호로 다시 부탁한다
    void *d; if (CALL_(me, 0, &OLE_GUID(0x20400), &d)) return NOT_IMPL; Guid z = {0}; r = CALL_(d, 6, id, &z, 0x409, how, dp, out, ex, bad); com_drop(d); return r;
  }
  int need = 0; for (int i = 0; i < n; i++) need += !(f->d.par[i].flags & (P_OPT | P_DEF | P_RET | P_LCID));
  if (na > n || na < need) return BAD_COUNT;
  Var *tmp = alloc(n * sizeof(Var) + 16), *hold = alloc(n * sizeof(Var) + 16), **arg = alloc(sizeof *arg * (n + 1)); u16 *vt = alloc(2 * n + 2); int back = -1;
  for (int i = 0; i < n && !r; i++) {
    Ed *e = f->d.par + i; int want = plain_vt(t, &e->t, 0), j; Var *s = NULL; arg[i] = tmp + i; vt[i] = want & (BYREF | ARRAY) ? PTR_ : want;
    if (e->flags & P_LCID) { tmp[i].vt = I4; tmp[i].w = 0x409; vt[i] = I4; continue; }
    if (e->flags & P_RET) { back = i; tmp[i].vt = I4; tmp[i].p = &hold[i].w; vt[i] = PTR_; hold[i].vt = want & ~BYREF; if (hold[i].vt == VARI) { hold[i].vt = EMPTY; tmp[i].p = hold + i; } continue; }
    for (j = 0; j < nn; j++) if (named[j] == i || put && j == 0 && i == n - 1 - (f->d.n && f->d.par[n - 1].flags & P_RET ? 1 : 0)) s = va + j;
    if (!s && used < na - nn) s = va + na - 1 - used++;
    if (s && s->vt == (VARI | BYREF)) s = s->p;
    if (!s || s->vt == ERR && s->w == NO_PARAM && want != VARI) {
      if (e->flags & P_DEF && e->def) s = (Var *)((u8 *)e->def + 8);
      else if (e->flags & P_OPT) { Var *m = hold + i; m->vt = ERR; m->w = NO_PARAM; if (want == VARI) *arg[i] = *m; else if (want == (VARI | BYREF)) tmp[i].p = m; else tmp[i].i8 = 0; continue; }
      else { r = NOT_OPTIONAL; if (bad) *bad = MAX(0, (int)na - 1 - i); break; }
    }
    if (want == VARI) { if (s->vt & BYREF) VariantCopyInd(hold + i, s); else hold[i] = *s, hold[i].r[0] = 0; tmp[i] = hold[i]; if (!(s->vt & BYREF)) hold[i].vt = EMPTY; }
    else if (want == (VARI | BYREF)) { tmp[i].p = s->vt == want ? s->p : s; }
    else if (s->vt == want) tmp[i] = *s;
    else if (want & BYREF) { // 주소를 바라는데 값을 받았다. 값을 옮겨 담고 그 자리를 준다
      if (s->vt & BYREF && (s->vt ^ want) & 0xfff) r = MISMATCH; else if (s->vt & BYREF) tmp[i] = *s; else { r = VariantChangeType(hold + i, s, 0, want & ~BYREF); tmp[i].p = &hold[i].w; }
    } else if (want & ARRAY) { if ((s->vt & ~BYREF) == want) tmp[i].p = *(void **)s->p; else r = MISMATCH; }
    else { r = VariantChangeType(hold + i, s, 0, want); tmp[i] = hold[i]; }
    if (r && bad) for (j = 0; j < na; j++) if (va + j == s) *bad = j;
  }
  if (!r) {
    Var res = {0}; int rt = f->d.ret.t.vt == T_VOID ? T_VOID : plain_vt(t, &f->d.ret.t, 0);
    DispCallFunc(me, f->d.slot, f->d.conv, rt & BYREF ? PTR_ : rt, n, vt, arg, &res);
    if (rt == ERR && (int)res.w < 0) { // 물건이 남긴 오류 설명을 옮겨 적는다
      if (ex) {
        void *e = NULL; memset(ex, 0, sizeof *ex); ex->hr = res.w; GetErrorInfo(0, &e);
        if (e) { CALL_(e, 4, &ex->from); CALL_(e, 5, &ex->what); CALL_(e, 6, &ex->help); CALL_(e, 7, &ex->ctx); com_drop(e); }
      }
      r = THREW;
    } else if (out) { if (back >= 0) { *out = hold[back]; hold[back].vt = EMPTY; } else if (rt != ERR && rt != T_VOID) *out = res; else out->vt = EMPTY; }
  }
  for (int i = 0; i < n; i++) if (i != back || r) VariantClear(hold + i);
  release(tmp); release(hold); release(arg); release(vt); return r;
}
static void *INFO_VT[] = {ti_ask, com_add, ti_free, ti_attr, ti_comp, ti_func, ti_var, ti_names, ti_impl, ti_impl_flags, ti_ids, ti_call, ti_doc, ti_entry, ti_ref, ti_address, ti_make, ti_mops, ti_lib, ti_done, ti_done, ti_done};

// ---- 설명서 하나(ITypeLib) ----
static u32 STD tl_ask(Lib *l, const Guid *g, void **o) { *o = NULL; if (!guid_eq(g, &OLE_GUID(0)) && !guid_eq(g, &OLE_GUID(0x20402))) return NO_FACE; *o = l; l->o.refs++; return 0; }
static u32 STD tl_free(Lib *l) {
  if (--l->o.refs) return l->o.refs;
  for (Lib **p = &open_libs; *p; p = &(*p)->next) if (*p == l) { *p = l->next; break; }
  for (struct Bit *b = l->bits, *n; b; b = n) { n = b->next; release(b); } release(l->b); release(l); return 0;
}
static u32 STD tl_count(Lib *l) { return l->n; }
static u32 STD tl_info(Lib *l, u32 i, Info **o) { if (!o) return BAD_ARG; if (i >= l->n) return ELSEWHERE; *o = info_of(l, i, 0); return 0; }
static u32 STD tl_kind(Lib *l, u32 i, int *o) { if (!o) return BAD_ARG; if (i >= l->n) return ELSEWHERE; *o = l->t[i].a.kind; return 0; }
static u32 STD tl_guid(Lib *l, const Guid *g, Info **o) { *o = NULL; for (int i = 0; i < l->n; i++) if (guid_eq(g, &l->t[i].a.id)) { *o = info_of(l, i, 0); return 0; } return ELSEWHERE; }
static u32 STD tl_attr(Lib *l, La **o) { if (!o) return BAD_ARG; *o = alloc(sizeof **o); **o = l->a; return 0; }
static u32 STD tl_comp(Lib *l, void **o) { *o = NULL; return NOT_IMPL; }
static u32 STD tl_doc(Lib *l, int i, wch **name, wch **help, u32 *ctx, wch **file) {
  if (i >= 0) { Info *t; u32 r = tl_info(l, i, &t); if (!r) { r = ti_doc(t, ~0u, name, help, ctx, file); com_drop(t); } return r; }
  if (name) *name = SysAllocString(l->name); if (help) *help = SysAllocString(l->help); if (ctx) *ctx = l->ctx; if (file) *file = SysAllocString(l->file); return 0;
}
/** 형, 함수, 변수, 인자 가운데 이 이름이 있는가. 있으면 설명서에 적힌 대소문자로 고쳐 준다 */
static int name_in(Data *d, wch *n, int params) {
  const wch *hit = same(n, d->name ? d->name : L"") ? d->name : NULL;
  for (int j = 0; !hit && j < d->a.funcs; j++) { if (d->f[j].name && same(n, d->f[j].name)) hit = d->f[j].name; for (int k = 0; params && !hit && k < d->f[j].d.n; k++) if (d->f[j].par[k] && same(n, d->f[j].par[k])) hit = d->f[j].par[k]; }
  for (int j = 0; !hit && j < d->a.vars; j++) if (d->v[j].name && same(n, d->v[j].name)) hit = d->v[j].name;
  if (hit) memcpy(n, hit, 2 * lenw(hit)); return hit != NULL;
}
static u32 STD tl_isname(Lib *l, wch *n, u32 hash, int *o) { *o = 0; for (int i = 0; i < l->n && !*o; i++) *o = name_in(l->t + i, n, 1); return 0; }
static u32 STD tl_find(Lib *l, wch *n, u32 hash, Info **o, u32 *id, u16 *k) {
  int m = 0; if (!n || !o || !id || !k) return BAD_ARG;
  for (int i = 0; i < l->n && m < *k; i++) {
    Data *d = l->t + i; Func *f; u32 v = ~0u; Info t = {.d = d, .lib = l};
    if (d->name && same(n, d->name) || member(&t, n, 1, &v, &f)) { o[m] = info_of(l, i, 0); id[m++] = v; }
  }
  *k = m; return 0;
}
static void STD tl_done(Lib *l, void *p) { release(p); }
static void *LIB_VT[] = {tl_ask, com_add, tl_free, tl_count, tl_info, tl_kind, tl_guid, tl_attr, tl_comp, tl_doc, tl_isname, tl_find, tl_done};

static u32 self_;
/** 기본 설명서(stdole2). IUnknown과 IDispatch는 거의 모든 설명서가 여기서 물려받는다 */
static Lib *std_lib(void) {
  static Lib *l;
  if (!l) { void *r = FindResourceW(self_, (wch *)1, L"TYPELIB"); u32 n = SizeofResource(self_, r); u8 *b = alloc(n); memcpy(b, LoadResource(self_, r), n); l = parse(b, n, L"C:\\Windows\\system32\\stdole2.tlb"); l->o = (Obj){LIB_VT, 1}; }
  return l;
}
u32 API LoadTypeLibEx(const wch *file, u32 how, Lib **o) {
  if (!file || !o) return BAD_ARG; *o = NULL;
  wch path[260], *end; int no = 1; u8 *b = NULL; u32 len = 0;
  if (same(file, L"stdole2.tlb") || same(file, L"stdole32.tlb")) { *o = std_lib(); (*o)->o.refs++; return 0; }
  if (!SearchPathW(NULL, file, NULL, 260, path, &end)) { // "파일.dll\3"은 파일 속의 세 번째 설명서다
    put_text(path, file, 260); int i = lenw(path); while (i && path[i - 1] >= '0' && path[i - 1] <= '9') i--;
    if (!i || path[i - 1] != '\\' || !path[i]) return CANNOT_LOAD;
    no = 0; for (int j = i; path[j]; j++) no = no * 10 + path[j] - '0'; path[i - 1] = 0; if (GetFileAttributesW(path) == ~0u) return CANNOT_LOAD;
  }
  for (Lib *l = open_libs; l; l = l->next) if (no == 1 && same(l->path, path)) { *o = l; l->o.refs++; return 0; }
  u32 h = CreateFileW(path, 0x80000000, 5, NULL, 3, 0, 0), magic = 0, got = 0; if (h == ~0u) return CANNOT_LOAD;
  ReadFile(h, &magic, 4, &got, NULL);
  if (magic == 0x5446534d) { len = GetFileSize(h, NULL); b = alloc(len); *(u32 *)b = magic; ReadFile(h, b + 4, len - 4, &got, NULL); }
  CloseHandle(h);
  if (!b && (u16)magic == 0x5a4d) {
    u32 m = LoadLibraryExW(path, 0, 2); void *r = m ? FindResourceW(m, (wch *)no, L"TYPELIB") : NULL;
    if (r) { len = SizeofResource(m, r); b = alloc(len); memcpy(b, LoadResource(m, r), len); }
    if (m) FreeLibrary(m); if (r && len > 4 && *(u32 *)b != 0x5446534d) { release(b); return 0x80028019; }
  }
  if (!b) return magic == 0x47544c53 ? 0x80028019 : CANNOT_LOAD;
  Lib *l = parse(b, len, path); if (!l) { release(b); return 0x80028018; }
  l->o = (Obj){LIB_VT, 1}; l->next = open_libs; open_libs = l; *o = l;
  // 이름만 주고 부르면(폴더 없이) 찾은 파일을 레지스트리에도 올린다
  int bare = 1; for (const wch *p = file; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') bare = 0;
  u32 API RegisterTypeLib(Lib *, const wch *, const wch *); if (how == 1 || !how && bare) RegisterTypeLib(l, path, NULL);
  return 0;
}
u32 API LoadTypeLib(const wch *f, void **o) { return LoadTypeLibEx(f, 0, (Lib **)o); }

// ---- 레지스트리에 적어 두기 ----
static wch *hexed(wch *p, u32 v, int n) { while (n--) { int d = v >> 4 * n & 15; *p++ = d < 10 ? '0' + d : 'A' + d - 10; } return p; }
static wch *guid_name(wch *p, const Guid *g) { *p++ = '{'; p = hexed(p, g->a, 8); *p++ = '-'; p = hexed(p, g->b, 4); *p++ = '-'; p = hexed(p, g->c, 4); *p++ = '-'; for (int i = 0; i < 8; i++) { p = hexed(p, g->d[i], 2); if (i == 1) *p++ = '-'; } *p++ = '}'; *p = 0; return p; }
static wch *small_hex(wch *p, u32 v) { int n = 1; while (n < 8 && v >> 4 * n) n++; p = hexed(p, v, n); for (wch *q = p - n; q < p; q++) *q = low(*q); *p = 0; return p; }
static wch *jot(wch *p, const wch *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static void write_key(const wch *path, const wch *v) { uptr k; if (!RegCreateKeyExW(0x80000000, path, 0, NULL, 0, 0x20006, NULL, &k, NULL)) { if (v) RegSetValueExW(k, NULL, 0, 1, v, 2 * lenw(v) + 2); RegCloseKey(k); } }
static wch *lib_key(wch *k, const Guid *g) { return guid_name(jot(k, L"TypeLib\\"), g); }
u32 API RegisterTypeLib(Lib *l, const wch *path, const wch *help) {
  if (!l || !path) return BAD_ARG; wch k[200], v[80], lid[40], *p, *q; La *a; CALL_(l, 7, &a); La at = *a; CALL_(l, 12, a);
  wch *doc = NULL, *nm = NULL; CALL_(l, 9, -1, &nm, &doc, NULL, NULL);
  p = lib_key(k, &at.id); *p++ = '\\'; p = small_hex(p, at.major); *p++ = '.'; p = small_hex(p, at.minor); write_key(k, doc ? doc : nm); SysFreeString(doc); SysFreeString(nm);
  q = p; *q++ = '\\'; q = small_hex(q, at.lang); jot(q, at.sys == 3 ? L"\\win64" : L"\\win32"); write_key(k, path);
  jot(p, L"\\FLAGS"); small_hex(v, at.flags); write_key(k, v);
  if (help) { jot(p, L"\\HELPDIR"); write_key(k, help); }
  guid_name(lid, &at.id); q = small_hex(v, at.major); *q++ = '.'; small_hex(q, at.minor);
  // 자동화에 쓸 수 있는 인터페이스는 프로그램 사이로 건넬 수 있게 따로 등록된다
  for (u32 i = 0, n = CALL_(l, 3); i < n; i++) {
    void *t; Ta *ta; wch *name = NULL; uptr kr; if (CALL_(l, 4, i, &t)) continue; CALL_(t, 3, &ta); int ok = ta->kind == K_DISPATCH || ta->kind == K_INTERFACE && ta->flags & (F_OLEAUTO | F_DUAL), dual = ta->flags & (F_DUAL | F_OLEAUTO); Guid id = ta->id; CALL_(t, 19, ta);
    if (ok) {
      CALL_(t, 12, ~0u, &name, NULL, NULL, NULL); p = guid_name(jot(k, L"Interface\\"), &id); write_key(k, name); SysFreeString(name);
      jot(p, L"\\ProxyStubClsid32"); write_key(k, dual ? L"{00020424-0000-0000-C000-000000000046}" : L"{00020420-0000-0000-C000-000000000046}");
      jot(p, L"\\TypeLib"); write_key(k, lid); if (!RegOpenKeyExW(0x80000000, k, 0, 0x20006, &kr)) { RegSetValueExW(kr, L"Version", 0, 1, v, 2 * lenw(v) + 2); RegCloseKey(kr); }
    }
    com_drop(t);
  }
  return 0;
}
u32 API RegisterTypeLibForUser(Lib *l, const wch *path, const wch *help) { return RegisterTypeLib(l, path, help); }
static void drop_tree(const wch *path) { uptr k; u32 n; wch s[80], sub[300]; while (!RegOpenKeyExW(0x80000000, path, 0, 0x20019, &k)) { n = 80; u32 r = RegEnumKeyExW(k, 0, s, &n, NULL, NULL, NULL, NULL); RegCloseKey(k); if (r) { RegDeleteKeyW(0x80000000, path); return; } wch *p = jot(sub, path); *p++ = '\\'; jot(p, s); drop_tree(sub); } }
static u32 parse_hex(const wch **s) { u32 v = 0; for (;; ++*s) { wch c = low(**s); if (c >= '0' && c <= '9') v = v * 16 + c - '0'; else if (c >= 'a' && c <= 'f') v = v * 16 + c - 'a' + 10; else return v; } }
u32 API QueryPathOfRegTypeLib(const Guid *g, u16 major, u16 minor, u32 lang, wch **o) {
  if (!g || !o) return BAD_ARG; wch k[200], s[80]; uptr h; u32 n, best = ~0u, r; wch *p = lib_key(k, g); *o = NULL;
  if (RegOpenKeyExW(0x80000000, k, 0, 0x20019, &h)) return NOT_REGISTERED;
  // 주 번호가 같고 부 번호가 찾는 것 이상인 가운데 가장 새것
  for (int i = 0; n = 80, !RegEnumKeyExW(h, i, s, &n, NULL, NULL, NULL, NULL); i++) { const wch *t = s; u32 a = parse_hex(&t), b = *t == '.' ? (t++, parse_hex(&t)) : 0; if ((a == major || major == 0xffff) && (b >= minor || major == 0xffff) && (best == ~0u || (a << 16 | b) > best)) best = a << 16 | b; }
  RegCloseKey(h); if (best == ~0u) return NOT_REGISTERED;
  *p++ = '\\'; p = small_hex(p, best >> 16); *p++ = '.'; p = small_hex(p, best & 0xffff); *p++ = '\\';
  u32 tries[] = {lang, lang & 0x3ff, 0, 9};
  for (int i = PICK(4, 0); i < 8; i++) { wch *q = small_hex(p, tries[i & 3]); jot(q, i < 4 ? L"\\win64" : L"\\win32"); if (RegOpenKeyExW(0x80000000, k, 0, 0x20019, &h)) continue; wch path[260]; n = 520; r = RegQueryValueExW(h, NULL, NULL, NULL, path, &n); RegCloseKey(h); if (!r) { *o = SysAllocString(path); return 0; } }
  return NOT_REGISTERED;
}
u32 API LoadRegTypeLib(const Guid *g, u16 major, u16 minor, u32 lang, void **o) {
  if (!o) return BAD_ARG; *o = NULL; if (guid_eq(g, &std_lib()->a.id)) { *o = std_lib(); std_lib()->o.refs++; return 0; }
  wch *p; u32 r = QueryPathOfRegTypeLib(g, major, minor, lang, &p); if (r) return r; r = LoadTypeLib(p, o); SysFreeString(p); return r;
}
u32 API UnRegisterTypeLib(const Guid *g, u16 major, u16 minor, u32 lang, u32 sys) {
  wch k[200], *p = lib_key(k, g), *q; uptr h; u32 n = 80; wch s[80]; Lib *l; if (LoadRegTypeLib(g, major, minor, lang, (void **)&l)) return 0x8002801c;
  if (sys != l->a.sys) { com_drop(l); return BAD_ARG; }
  *p++ = '\\'; p = small_hex(p, major); *p++ = '.'; small_hex(p, minor); drop_tree(k);
  for (int i = 0; i < l->n; i++) if (l->t[i].a.kind == K_DISPATCH || l->t[i].a.kind == K_INTERFACE && l->t[i].a.flags & (F_OLEAUTO | F_DUAL)) { guid_name(jot(k, L"Interface\\"), &l->t[i].a.id); drop_tree(k); }
  com_drop(l); lib_key(k, g); if (!RegOpenKeyExW(0x80000000, k, 0, 0x20019, &h)) { u32 e = RegEnumKeyExW(h, 0, s, &n, NULL, NULL, NULL, NULL); RegCloseKey(h); if (e) drop_tree(k); }
  return 0;
}

// ---- 형 설명만으로 만드는 IDispatch ----
typedef struct { Obj o; void *owner, *face; Info *t; } Std;
static u32 STD sd_ask(Std *d, const Guid *g, void **o) { *o = NULL; if (!guid_eq(g, &OLE_GUID(0)) && !guid_eq(g, &OLE_GUID(0x20400))) return NO_FACE; *o = d; d->o.refs++; return 0; }
static u32 STD sd_free(Std *d) { if (--d->o.refs) return d->o.refs; com_drop(d->t); com_drop(d->owner); release(d); return 0; }
static u32 STD sd_count(Std *d, u32 *n) { *n = 1; return 0; }
static u32 STD sd_info(Std *d, u32 i, u32 lang, void **o) { *o = NULL; if (i) return BAD_INDEX; *o = d->t; CALL_(d->t, 1); return 0; }
static u32 STD sd_ids(Std *d, const Guid *g, wch **n, u32 k, u32 lang, u32 *id) { return CALL_(d->t, 10, n, k, id); }
static u32 STD sd_call(Std *d, u32 id, const Guid *g, u32 lang, u32 how, void *p, void *r, void *ex, u32 *bad) { return CALL_(d->t, 11, d->face, id, how, p, r, ex, bad); }
static void *STD_VT[] = {sd_ask, com_add, sd_free, sd_count, sd_info, sd_ids, sd_call};
u32 API CreateStdDispatch(void *outer, void *face, Info *t, void **o) {
  if (!face || !t || !o) return BAD_ARG; Std *d = alloc(sizeof *d); d->o = (Obj){STD_VT, 1}; d->owner = outer; if (outer) CALL_(outer, 1); d->face = face; d->t = t; CALL_(t, 1); *o = d; return 0;
}
