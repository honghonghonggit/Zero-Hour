// DirectWrite. 요즘 화면 도구(Qt 6, GTK)가 글꼴을 찾고 글자의 모양을 얻는 길이다.
// 글꼴도 글자 그림도 gdi32가 이미 갖고 있으므로 여기서는 묻는 말만 바꿔 전한다. 그래서 두 길로 그린 글자가 같다.
// 글을 여러 줄로 앉히는 일(TextLayout)은 Direct2D와 함께 쓰는 것이라 만들지 않고 "없다"고 답한다.
#include "com.h"
#include "guigdi.h"
#include "gui.h"
// from gdi32.dll
u32 K GetFontData(u32, u32, u32, void *, u32);
u32 K GetGlyphOutlineW(u32, u32, u32, void *, u32, void *, const int *);
u32 K GetGlyphIndicesW(u32, const wch *, int, u16 *, u32);
u32 K AddFontMemResourceEx(const void *, u32, void *, u32 *);
u32 K GetCurrentObject(u32, u32);

#define G(a, b, c, ...) {a, b, c, {__VA_ARGS__}}
enum { FACTORY, COLLECTION, FAMILY, LIST, FONT_, FACE, NAMES, INTEROP, PARAMS, RUN, FILE_, LOADER, STREAM, TARGET, PATHS, FONT1, KINDS };
static const Guid ID[KINDS] = {
  G(0xb859ee5a, 0xd838, 0x4b5b, 0xa2, 0xe8, 0x1a, 0xdc, 0x7d, 0x93, 0xdb, 0x48), G(0xa84cee02, 0x3eea, 0x4eee, 0xa8, 0x27, 0x87, 0xc1, 0xa0, 0x2a, 0x0f, 0xcc),
  G(0xda20d8ef, 0x812a, 0x4c43, 0x98, 0x02, 0x62, 0xec, 0x4a, 0xbd, 0x7a, 0xdd), G(0x1a0d8438, 0x1d97, 0x4ec1, 0xae, 0xf9, 0xa2, 0xfb, 0x86, 0xed, 0x6a, 0xcb),
  G(0xacd16696, 0x8c14, 0x4f5d, 0x87, 0x7e, 0xfe, 0x3f, 0xc1, 0xd3, 0x27, 0x37), G(0x5f49804d, 0x7024, 0x4d43, 0xbf, 0xa9, 0xd2, 0x59, 0x84, 0xf5, 0x38, 0x49),
  G(0x08256209, 0x099a, 0x4b34, 0xb8, 0x6d, 0xc2, 0x2b, 0x11, 0x0e, 0x77, 0x71), G(0x1edd9491, 0x9853, 0x4299, 0x89, 0x8f, 0x64, 0x32, 0x98, 0x3b, 0x6f, 0x3a),
  G(0x2f0da53a, 0x2add, 0x47cd, 0x82, 0xee, 0xd9, 0xec, 0x34, 0x68, 0x8e, 0x75), G(0x7d97dbf7, 0xe085, 0x42d4, 0x81, 0xe3, 0x6a, 0x88, 0x3b, 0xde, 0xd1, 0x18),
  G(0x739d886a, 0xcef5, 0x47dc, 0x87, 0x69, 0x1a, 0x8b, 0x41, 0xbe, 0xbb, 0xb0), G(0x727cad4e, 0xd6af, 0x4c9e, 0x8a, 0x08, 0xd6, 0x95, 0xb1, 0x1c, 0xaa, 0x49),
  G(0x6d4865fe, 0x0ab8, 0x4d91, 0x8f, 0x62, 0x5d, 0xd6, 0xbe, 0x34, 0xa3, 0xe0), G(0x5e5a32a3, 0x8dff, 0x4773, 0x9f, 0xf6, 0x06, 0x96, 0xea, 0xb7, 0x72, 0x67),
  G(0xb2d9f3ec, 0xc9fe, 0x4a11, 0xa2, 0xec, 0xd8, 0x62, 0x08, 0xf7, 0xc0, 0xa2), G(0xacd16696, 0x8c14, 0x4f5d, 0x87, 0x7e, 0xfe, 0x3f, 0xc1, 0xd3, 0x27, 0x38),
};
static const Guid UNKNOWN = OLE_GUID(0);
enum { NO_FONT = 0x88985002, NO_FILE = 0x88985003, BAD_FILE = 0x88985000 };
typedef struct { float x, y; } P2;
typedef struct { float a, b, c, d, x, y; } Mat;
typedef struct { int l, t, r, b; } Box;

/** 글꼴 하나를 가리키는 말. slant: 0 바로, 1 기울임, 2 이탤릭 */
typedef struct { wch name[32]; int weight, slant; } Look;
typedef struct Coll { Obj o; int kind, n, cap; Look *v; } Coll;              // 이름이 같은 것끼리 모으지 않은 글꼴 전부
typedef struct { Obj o; int kind, n; Coll *in; Look *v; } Family;
typedef struct { Obj o; int kind; Look f; Coll *in; } Font;
typedef struct { Obj o; int kind; wch s[96]; } Names;
typedef struct { Obj o; int kind; float v[3]; u32 geometry, mode; } Params;
typedef struct { Obj o; int kind, sharp; Box r; u8 *a; } Run;
typedef struct { Obj o; int kind; void *loader; u32 n; u8 key[]; } File;
typedef struct { Obj o; int kind; u8 *data; u32 n; } Stream;
typedef struct { Obj o; int kind; Look f; u32 dc, font, sims; int em, glyphs, wide, longs; u8 *hmtx; u32 nhmtx; } Face;
typedef struct { Obj o; int kind; u32 dc, bmp, *px; int w, h; float dpi; Mat m; } Target;
typedef struct { Face *face; float em; u32 n; const u16 *id; const float *adv; const P2 *off; int side; u32 bidi; } GlyphRun;
typedef struct { int lsb; u32 adv; int rsb, tsb; u32 tall; int bsb, origin; } Metric;
typedef struct { int h, w, esc, dir, weight; u8 it, ul, st, cs, op, cp, q, pf; wch face[32]; } LogFont;
typedef struct { u32 w, h; Pt at; short dx, dy; } Shape;

static void *const *const TABLE[15];
static void *make(int kind, u32 size) { Coll *o = alloc(size); memset(o, 0, size); o->o = (Obj){(void **)TABLE[kind], 1}; o->kind = kind; return o; }
#define MAKE(kind, T) ((T *)make(kind, sizeof(T)))
static u32 STD ask(Coll *o, const Guid *g, void **p) {
  int k = o->kind, ok = guid_eq(g, &UNKNOWN) || guid_eq(g, &ID[k]) || (k == FAMILY && guid_eq(g, &ID[LIST])) || (k == FONT_ && guid_eq(g, &ID[FONT1])) || (k == PATHS && guid_eq(g, &ID[LOADER]));
  if (!ok) { *p = NULL; return NO_FACE; }
  o->o.refs++; *p = o;
  return 0;
}
static u32 STD drop(Coll *o) {
  if (--o->o.refs) return o->o.refs;
  switch (o->kind) {
    case COLLECTION: release(o->v); break;
    case FAMILY: case LIST: release(((Family *)o)->v); com_drop(((Family *)o)->in); break;
    case FONT_: com_drop(((Font *)o)->in); break;
    case RUN: release(((Run *)o)->a); break;
    case FILE_: com_drop(((File *)o)->loader); break;
    case STREAM: release(((Stream *)o)->data); break;
    case FACE: { Face *f = (Face *)o; DeleteDC(f->dc); DeleteObject(f->font); release(f->hmtx); break; }
    case TARGET: { Target *t = (Target *)o; DeleteDC(t->dc); DeleteObject(t->bmp); break; }
  }
  release(o);
  return 0;
}
#define COM (void *)ask, (void *)com_add, (void *)drop
static int alike(const wch *a, const wch *b) { while (*a && low(*a) == low(*b)) a++, b++; return !*a && !*b; }
static void put(wch *to, const wch *s, u32 n) { u32 i = 0; for (; s[i] && i + 1 < n; i++) to[i] = s[i]; to[i] = 0; }
static void join(wch *to, const wch *s, u32 n) { u32 k = lenw(to); put(to + k, s, n - k); }
static int be16(const u8 *b) { return (short)(b[0] << 8 | b[1]); }

// ---- 이름 ----

static Names *names_of(const wch *s) { Names *o = MAKE(NAMES, Names); put(o->s, s, 96); return o; }
static const wch US[] = L"en-us";
static u32 STD names_count(Names *o) { return 1; }
static u32 STD names_find(Names *o, const wch *l, u32 *i, int *yes) { *yes = alike(l, US); *i = *yes ? 0 : ~0u; return 0; }
static u32 give(const wch *s, u32 i, wch *to, u32 n) { if (i) { if (n) *to = 0; return FAILED_; } if (n <= lenw(s)) { if (n) *to = 0; return 0x8007007a; } put(to, s, n); return 0; }
static u32 STD names_locale_len(Names *o, u32 i, u32 *n) { *n = i ? ~0u : 5; return i ? FAILED_ : 0; }
static u32 STD names_locale(Names *o, u32 i, wch *to, u32 n) { return give(US, i, to, n); }
static u32 STD names_len(Names *o, u32 i, u32 *n) { *n = i ? ~0u : lenw(o->s); return i ? FAILED_ : 0; }
static u32 STD names_get(Names *o, u32 i, wch *to, u32 n) { return give(o->s, i, to, n); }
static void *const NAMES_T[] = {COM, names_count, names_find, names_locale_len, names_locale, names_len, names_get};

// ---- 글꼴 모음 ----

static void add(Coll *c, const wch *name, int weight, int slant) {
  for (int i = 0; i < c->n; i++) if (alike(c->v[i].name, name) && c->v[i].weight == weight && c->v[i].slant == slant) return;
  if (c->n == c->cap) c->v = resize(c->v, (c->cap = MAX(16, c->cap * 2)) * sizeof(Look));
  Look *f = &c->v[c->n++];
  put(f->name, name, 32); f->weight = weight; f->slant = slant;
}
// 점으로 된 옛 글꼴과 별명은 DirectWrite의 목록에 나오지 않는다
static int old(const wch *n) { return alike(n, L"System") || alike(n, L"Fixedsys") || alike(n, L"MS Sans Serif") || alike(n, L"MS Shell Dlg") || alike(n, L"MS Shell Dlg 2") || !*n; }
static int STD each_style(const LogFont *l, const int *m, u32 kind, Coll *c) { add(c, l->face, MIN(950, MAX(100, l->weight)), l->it ? 2 : 0); return 1; }
static int STD each_name(const LogFont *l, const int *m, u32 kind, Coll *c) { if (!old(l->face) && l->face[0] != '@') add(c, l->face, 0, 0); return 1; }
/** 한 이름에 딸린 굵기들. 굵은 것과 기울인 것은 없어도 만들어 그릴 수 있으므로 늘 채워 둔다. */
static void fill(Coll *c, u32 dc, const wch *name) {
  LogFont l = {0};
  int from = c->n, bold = 0;
  l.cs = 1; put(l.face, name, 32);
  EnumFontFamiliesExW(dc, &l, each_style, (u32)c, 0);
  for (int i = from; i < c->n; i++) bold |= c->v[i].weight >= 600;
  if (!bold && c->n > from) add(c, name, 700, 0);
  for (int i = from, n = c->n; i < n; i++) add(c, name, c->v[i].weight, 2);
}
static Coll *system_fonts(void) {
  u32 dc = CreateCompatibleDC(0);
  LogFont l = {0};
  Coll all = {0}, *c = MAKE(COLLECTION, Coll);
  l.cs = 1;
  EnumFontFamiliesExW(dc, &l, each_name, (u32)&all, 0);
  for (int i = 0; i < all.n; i++) fill(c, dc, all.v[i].name);
  release(all.v); DeleteDC(dc);
  return c;
}
/** i번째 이름이 처음 나오는 자리. 이름이 같은 것은 늘 붙어 있다. */
static int head(Coll *c, u32 i) { for (int k = 0; k < c->n; k++) if (!k || !alike(c->v[k].name, c->v[k - 1].name)) if (!i--) return k; return -1; }
static Family *family_at(Coll *c, int k) {
  Family *f = MAKE(FAMILY, Family);
  int n = 1;
  while (k + n < c->n && alike(c->v[k].name, c->v[k + n].name)) n++;
  f->v = memcpy(alloc(n * sizeof(Look)), c->v + k, n * sizeof(Look)); f->n = n;
  f->in = c; c->o.refs++;
  return f;
}
static u32 STD coll_count(Coll *c) { u32 n = 0; for (int k = 0; k < c->n; k++) n += !k || !alike(c->v[k].name, c->v[k - 1].name); return n; }
static u32 STD coll_get(Coll *c, u32 i, Family **p) { int k = head(c, i); *p = k < 0 ? NULL : family_at(c, k); return k < 0 ? FAILED_ : 0; }
static u32 STD coll_find(Coll *c, const wch *name, u32 *i, int *yes) {
  *i = 0;
  for (int k = 0; k < c->n; k++) { if (k && !alike(c->v[k].name, c->v[k - 1].name)) ++*i; if (alike(c->v[k].name, name)) return *yes = 1, 0; }
  *i = ~0u; *yes = 0;
  return 0;
}
static Font *font_of(Coll *c, const Look *f) { Font *o = MAKE(FONT_, Font); o->f = *f; o->in = c; c->o.refs++; return o; }
/** 바라는 것에 가장 가까운 글꼴. 기울기가 다르면 굵기가 아무리 같아도 뒤로 민다. */
static const Look *nearest(const Look *v, int n, int weight, int slant) {
  const Look *best = v; int least = 1 << 30;
  for (int i = 0; i < n; i++) { int d = v[i].weight - weight, far = (d < 0 ? -d : d) + (!v[i].slant != !slant) * 10000; if (far < least) least = far, best = v + i; }
  return best;
}
static Font *pick(Coll *c, const wch *name, int weight, int slant) {
  for (int k = 0; k < c->n; k++) if (alike(c->v[k].name, name)) { int n = 1; while (k + n < c->n && alike(c->v[k + n].name, name)) n++; return font_of(c, nearest(c->v + k, n, weight, slant)); }
  return NULL;
}
static u32 STD coll_from_face(Coll *c, Face *f, Font **p) { *p = pick(c, f->f.name, f->f.weight, f->f.slant); return *p ? 0 : NO_FONT; }
static void *const COLL_T[] = {COM, coll_count, coll_get, coll_find, coll_from_face};

static u32 STD fam_coll(Family *f, Coll **p) { f->in->o.refs++; *p = f->in; return 0; }
static u32 STD fam_count(Family *f) { return f->n; }
static u32 STD fam_get(Family *f, u32 i, Font **p) { *p = i < f->n ? font_of(f->in, &f->v[i]) : NULL; return *p ? 0 : BAD_ARG; }
static u32 STD fam_names(Family *f, Names **p) { *p = names_of(f->v[0].name); return 0; }
static u32 STD fam_first(Family *f, u32 weight, u32 stretch, u32 slant, Font **p) { *p = font_of(f->in, nearest(f->v, f->n, weight, slant)); return 0; }
static u32 STD fam_match(Family *f, u32 weight, u32 stretch, u32 slant, Family **p) {
  Family *l = MAKE(LIST, Family);
  l->v = alloc(f->n * sizeof(Look)); l->in = f->in; f->in->o.refs++;
  Look *left = memcpy(alloc(f->n * sizeof(Look)), f->v, f->n * sizeof(Look));
  for (int n = f->n; n; n--) { int k = nearest(left, n, weight, slant) - left; l->v[l->n++] = left[k]; memmove(left + k, left + k + 1, (n - k - 1) * sizeof(Look)); }
  release(left);
  *p = l;
  return 0;
}
static void *const FAMILY_T[] = {COM, fam_coll, fam_count, fam_get, fam_names, fam_first, fam_match};

// ---- 글꼴의 얼굴 ----

static void log_of(const Look *f, int h, LogFont *l) { memset(l, 0, sizeof *l); l->h = h; l->weight = f->weight; l->it = f->slant ? 255 : 0; l->cs = 1; l->q = 5; put(l->face, f->name, 32); }
static u32 table(u32 dc, const char *tag, u8 *to, u32 n) { u32 k = GetFontData(dc, *(u32 *)tag, 0, to, n); return k == ~0u ? 0 : k; }
static Face *face_of(const Look *f) {
  Face *o = MAKE(FACE, Face);
  LogFont l; u8 b[54] = {0};
  o->f = *f; o->sims = f->slant ? 2 : 0;
  o->dc = CreateCompatibleDC(0);
  log_of(f, -64, &l);
  o->font = CreateFontIndirectW(&l); SelectObject(o->dc, o->font);
  if (table(o->dc, "head", b, 54)) o->em = be16(b + 18) & 0xffff, o->wide = be16(b + 50);
  if (!o->em) o->em = 1000;
  // 단위와 같은 크기로 잡아 두면 gdi32가 주는 점의 값이 곧 글꼴의 단위다
  DeleteObject(SelectObject(o->dc, GetStockObject(13)));
  l.h = -o->em;
  o->font = CreateFontIndirectW(&l); SelectObject(o->dc, o->font);
  if (table(o->dc, "maxp", b, 6)) o->glyphs = be16(b + 4) & 0xffff;
  if (table(o->dc, "hhea", b, 36)) o->longs = be16(b + 34) & 0xffff;
  o->nhmtx = table(o->dc, "hmtx", NULL, 0);
  o->hmtx = alloc(o->nhmtx + 1);
  table(o->dc, "hmtx", o->hmtx, o->nhmtx);
  return o;
}
static void metrics_of(u32 dc, int em, u16 *m) {
  u8 h[36] = {0}, w[96] = {0}, p[16] = {0};
  table(dc, "hhea", h, 36); table(dc, "post", p, 16);
  u32 os2 = table(dc, "OS/2", w, 96);
  int up = be16(h + 4), down = -be16(h + 6), gap = be16(h + 8);
  if (os2 >= 78) {
    if (be16(w + 62) & 128) up = be16(w + 68), down = -be16(w + 70), gap = be16(w + 72);
    else { int u = be16(w + 74), d = be16(w + 76); gap = MAX(0, gap - (u + d - up - down)); up = u; down = d; }
  }
  int newer = os2 >= 90 && be16(w) >= 2;
  m[0] = em; m[1] = up; m[2] = down; m[3] = gap;
  m[4] = newer && be16(w + 88) ? be16(w + 88) : em * 7 / 10; m[5] = newer && be16(w + 86) ? be16(w + 86) : em / 2;
  m[6] = be16(p + 8) ? be16(p + 8) : -em / 10; m[7] = be16(p + 10) ? be16(p + 10) : em / 20;
  m[8] = os2 >= 30 && be16(w + 28) ? be16(w + 28) : em * 3 / 10; m[9] = os2 >= 30 && be16(w + 26) ? be16(w + 26) : em / 20;
}
/** 글자의 테두리를 gdi32가 주는 모양 그대로 받는다. 받은 것은 release한다. */
static u8 *outline(Face *f, u32 id, u32 kind, u32 *n) {
  Shape s; u8 *b;
  static const int same[4] = {65536, 0, 0, 65536};
  *n = GetGlyphOutlineW(f->dc, id, kind | 0x80, &s, 0, NULL, same);
  if (*n == ~0u) *n = 0;
  b = alloc(*n + 1);
  if (*n) GetGlyphOutlineW(f->dc, id, kind | 0x80, &s, *n, b, same);
  return b;
}
/** 글자를 둘러싼 상자(글꼴의 단위, 위가 +). 테두리가 없는 글자는 0이다. */
static Box box_of(Face *f, u32 id) {
  Box r = {0}; u8 b[10];
  u32 at[2], n = 0;
  if (id < f->glyphs) {
    int ok;
    if (f->wide) { u8 t[8]; ok = GetFontData(f->dc, *(u32 *)"loca", id * 4, t, 8) == 8; for (int i = 0; i < 2; i++) at[i] = (u32)(be16(t + 4 * i) & 0xffff) << 16 | (be16(t + 4 * i + 2) & 0xffff); }
    else { u8 t[4]; ok = GetFontData(f->dc, *(u32 *)"loca", id * 2, t, 4) == 4; for (int i = 0; i < 2; i++) at[i] = (be16(t + 2 * i) & 0xffff) * 2; }
    if (ok) { if (at[1] > at[0] && GetFontData(f->dc, *(u32 *)"glyf", at[0], b, 10) == 10) r = (Box){be16(b + 2), be16(b + 8), be16(b + 6), be16(b + 4)}; return r; }
  }
  // 포스트스크립트 테두리에는 상자가 적혀 있지 않아 점을 훑는다
  u8 *s = outline(f, id, 3, &n);
  int first = 1;
  for (u32 at = 0; at + 16 <= n;) {
    u32 end = at + *(u32 *)(s + at);
#define SEE(p) { int x = (p)[0] >> 16, y = (p)[1] >> 16; if (first) r = (Box){x, y, x, y}, first = 0; r.l = MIN(r.l, x); r.r = MAX(r.r, x); r.t = MAX(r.t, y); r.b = MIN(r.b, y); }
    SEE((int *)(s + at + 8))
    for (at += 16; at < end;) { u32 k = *(u16 *)(s + at + 2); for (u32 i = 0; i < k; i++) SEE((int *)(s + at + 4) + 2 * i) at += 4 + 8 * k; }
  }
  release(s);
  return r;
}
static int advance(Face *f, u32 id) {
  if (id < f->glyphs && f->longs) { u32 k = MIN(id, f->longs - 1) * 4; if (k + 2 <= f->nhmtx) return be16(f->hmtx + k) & 0xffff; }
  Shape s; static const int same[4] = {65536, 0, 0, 65536};
  return GetGlyphOutlineW(f->dc, id, 0x80, &s, 0, NULL, same) == ~0u ? f->em / 2 : s.dx;
}
static u32 STD face_type(Face *f) { u8 b[4]; GetFontData(f->dc, 0, 0, b, 4); return b[0] == 'O' ? 0 : 1; }
static u32 STD face_files(Face *f, u32 *n, File **p);
static u32 STD face_index(Face *f) { return 0; }
static u32 STD face_sims(Face *f) { return f->sims; }
static u32 STD face_symbol(Face *f) { return 0; }
static void STD face_metrics(Face *f, u16 *m) { metrics_of(f->dc, f->em, m); }
static u32 STD face_glyphs(Face *f) { return f->glyphs & 0xffff; }
static u32 STD face_design(Face *f, const u16 *id, u32 n, Metric *m, int side) {
  u16 all[10];
  metrics_of(f->dc, f->em, all);
  for (u32 i = 0; i < n; i++) {
    Box r = box_of(f, id[i]);
    int a = advance(f, id[i]), up = (short)all[1], down = (short)all[2];
    m[i] = (Metric){r.l, a, a - r.r, up - r.t, up + down, down + r.b, up};
  }
  return 0;
}
static u32 STD face_find(Face *f, const u32 *c, u32 n, u16 *id) {
  for (u32 i = 0; i < n; i++) { wch t = c[i]; id[i] = 0; if (c[i] < 0x10000) GetGlyphIndicesW(f->dc, &t, 1, id + i, 1); if (id[i] == 0xffff) id[i] = 0; }
  return 0;
}
static u32 STD face_table(Face *f, u32 tag, const void **p, u32 *n, void **ctx, int *yes) {
  u32 k = GetFontData(f->dc, tag, 0, NULL, 0);
  *yes = k != ~0u; *p = *ctx = NULL; *n = 0;
  if (!*yes) return 0;
  *ctx = alloc(k + 1); GetFontData(f->dc, tag, 0, *ctx, k);
  *p = *ctx; *n = k;
  return 0;
}
static void STD face_untable(Face *f, void *ctx) { release(ctx); }

/** 달리기 안의 i번째 글자가 놓일 자리를 차례로 준다. 오른쪽에서 왼쪽으로 쓰는 글은 글자의 오른쪽 끝을 펜에 맞춘다.
 *  이때 물러나는 거리는 건네받은 폭이 아니라 글자 본래의 폭이다. */
static P2 step(Face *f, float em, const u16 *id, const float *adv, const P2 *off, u32 i, int left, float *pen) {
  float own = advance(f, id[i]) * em / f->em, a = adv ? adv[i] : own, x = left ? *pen - own : *pen;
  P2 p = {x, 0};
  if (off) p.x += left ? -off[i].x : off[i].x, p.y = -off[i].y;
  *pen += left ? -a : a;
  return p;
}
static u32 STD face_outline(Face *f, float em, const u16 *id, const float *adv, const P2 *off, u32 n, int side, int left, void *sink) {
  float pen = 0, k = em / f->em / 65536;
  void **vt = *(void ***)sink;
  ((void (STD *)(void *, u32))vt[3])(sink, 1);
  for (u32 i = 0; i < n; i++) {
    P2 o = step(f, em, id, adv, off, i, left, &pen);
    u32 size; u8 *s = outline(f, id[i], 3, &size);
#define AT(q) ((P2){o.x + (q)[0] * k, o.y - (q)[1] * k})
    for (u32 at = 0; at + 16 <= size;) {
      u32 end = at + *(u32 *)(s + at);
      ((void (STD *)(void *, P2, u32))vt[5])(sink, AT((int *)(s + at + 8)), 0);
      for (at += 16; at < end;) {
        u32 kind = *(u16 *)(s + at), c = *(u16 *)(s + at + 2);
        P2 *p = alloc(c * sizeof(P2) + 1);
        for (u32 j = 0; j < c; j++) p[j] = AT((int *)(s + at + 4) + 2 * j);
        if (kind == 1) ((void (STD *)(void *, P2 *, u32))vt[6])(sink, p, c); else ((void (STD *)(void *, P2 *, u32))vt[7])(sink, p, c / 3);
        release(p);
        at += 4 + 8 * c;
      }
      ((void (STD *)(void *, u32))vt[8])(sink, 1);
    }
    release(s);
  }
  return 0;
}
static u32 STD face_mode(Face *f, float em, float dpi, u32 how, void *p, u32 *mode) { *mode = 5; return 0; }
static u32 STD face_gdi_metrics(Face *f, float em, float dpi, const Mat *m, u16 *to) { face_metrics(f, to); return 0; }
static u32 STD face_gdi_design(Face *f, float em, float dpi, const Mat *t, int natural, const u16 *id, u32 n, Metric *m, int side) {
  float k = em * dpi / f->em;
  face_design(f, id, n, m, side);
  for (u32 i = 0; i < n && k > 0; i++) { int a = (int)(m[i].adv * k + 0.5f) / k + 0.5f; m[i].rsb += a - (int)m[i].adv; m[i].adv = a; }
  return 0;
}
static void *const FACE_T[] = {COM, face_type, face_files, face_index, face_sims, face_symbol, face_metrics, face_glyphs, face_design, face_find, face_table, face_untable, face_outline, face_mode, face_gdi_metrics, face_gdi_design};

// ---- 글꼴 하나 ----

static u32 STD font_family(Font *f, Family **p) { u32 i; int yes; coll_find(f->in, f->f.name, &i, &yes); return coll_get(f->in, i, p); }
static u32 STD font_weight(Font *f) { return f->f.weight; }
static u32 STD font_stretch(Font *f) { return 5; }
static u32 STD font_slant(Font *f) { return f->f.slant; }
static u32 STD font_symbol(Font *f) { return 0; }
static void style_name(const Look *f, wch *to) {
  int w = f->weight;
  put(to, w < 150 ? L"Thin" : w < 250 ? L"ExtraLight" : w < 350 ? L"Light" : w < 450 ? L"Regular" : w < 550 ? L"Medium" : w < 650 ? L"SemiBold" : w < 750 ? L"Bold" : w < 850 ? L"ExtraBold" : L"Black", 32);
  if (f->slant) if (w >= 350 && w < 450) put(to, L"Italic", 32); else join(to, L" Italic", 32);
}
static u32 STD font_names(Font *f, Names **p) { wch t[32]; style_name(&f->f, t); *p = names_of(t); return 0; }
static u32 STD font_about(Font *f, u32 id, Names **p, int *yes) {
  wch t[96], s[32];
  style_name(&f->f, s); put(t, f->f.name, 96);
  *p = NULL; *yes = 1;
  switch (id) {
    case 11: case 13: break;
    case 12: case 14: put(t, s, 96); break;
    case 16: case 17: if (!alike(s, L"Regular")) join(t, id == 16 ? L" " : L"-", 96), join(t, s, 96); if (id == 17) { wch *q = t; for (wch *c = t; *c; c++) if (*c != ' ') *q++ = *c; *q = 0; } break;
    default: *yes = 0; return 0;
  }
  *p = names_of(t);
  return 0;
}
static u32 STD font_sims(Font *f) { return f->f.slant ? 2 : 0; }
static void STD font_metrics(Font *f, u16 *m) { Face *t = face_of(&f->f); metrics_of(t->dc, t->em, m); drop((void *)t); }
static u32 STD font_has(Font *f, u32 c, int *yes) { Face *t = face_of(&f->f); u16 id; face_find(t, &c, 1, &id); *yes = id != 0; drop((void *)t); return 0; }
static u32 STD font_face(Font *f, Face **p) { *p = face_of(&f->f); return 0; }
static void STD font_metrics1(Font *f, u16 *m) {
  Face *t = face_of(&f->f); u8 h[54] = {0}; int e = t->em;
  metrics_of(t->dc, e, m); table(t->dc, "head", h, 54);
  m[10] = be16(h + 36); m[11] = be16(h + 42); m[12] = be16(h + 40); m[13] = be16(h + 38);
  m[14] = 0; m[15] = -e * 14 / 100; m[16] = e * 65 / 100; m[17] = e * 60 / 100; m[18] = 0; m[19] = e * 48 / 100; m[20] = m[16]; m[21] = m[17];
  *(int *)(m + 22) = 0;
  drop((void *)t);
}
static int fixed(Font *f) { Face *t = face_of(&f->f); u8 p[16] = {0}; table(t->dc, "post", p, 16); drop((void *)t); return *(u32 *)(p + 12) != 0; }
static void STD font_panose(Font *f, u8 *p) { memset(p, 0, 10); p[0] = 2; p[2] = f->f.weight >= 600 ? 8 : 5; p[3] = fixed(f) ? 9 : 3; }
static u32 STD font_ranges(Font *f, u32 cap, u32 *r, u32 *n) { static const u32 HAS[] = {0x20, 0x7e, 0xac00, 0xd7a3}; *n = 2; if (cap < 2) return 0x8007007a; memcpy(r, HAS, 16); return 0; }
static u32 STD font_fixed(Font *f) { return fixed(f); }
static void *const FONT_T[] = {COM, font_family, font_weight, font_stretch, font_slant, font_symbol, font_names, font_about, font_sims, font_metrics, font_has, font_face, font_metrics1, font_panose, font_ranges, font_fixed};

// ---- 글꼴 파일 ----

static u32 STD stream_get(Stream *s, const void **p, u64 at, u64 n, void **ctx) { *ctx = NULL; *p = at + n <= s->n && at + n >= at ? s->data + at : NULL; return *p ? 0 : FAILED_; }
static void STD stream_put(Stream *s, void *ctx) {}
static u32 STD stream_size(Stream *s, u64 *n) { *n = s->n; return 0; }
static u32 STD stream_time(Stream *s, u64 *t) { *t = 0; return 0; }
static void *const STREAM_T[] = {COM, stream_get, stream_put, stream_size, stream_time};
/** 우리가 준 열쇠를 다시 글꼴로 바꾼다. 열쇠는 가짜 PC의 글꼴이면 Look, 파일이면 경로다. */
static u32 STD loader_open(Coll *l, const void *key, u32 size, Stream **p) {
  Stream *s = MAKE(STREAM, Stream);
  *p = NULL;
  if (l->kind == PATHS) {
    u32 got = 0, h = CreateFileW(key, 0x80000000, 1, NULL, 3, 0, 0);
    if (h == ~0u) { drop((void *)s); return NO_FILE; }
    s->n = GetFileSize(h, NULL); s->data = alloc(s->n + 1);
    ReadFile(h, s->data, s->n, &got, NULL); CloseHandle(h);
  } else {
    if (size != sizeof(Look)) { drop((void *)s); return BAD_ARG; }
    Face *f = face_of(key);
    s->n = GetFontData(f->dc, 0, 0, NULL, 0); s->data = alloc(s->n + 1);
    GetFontData(f->dc, 0, 0, s->data, s->n);
    drop((void *)f);
  }
  *p = s;
  return 0;
}
static u32 STD path_len(Coll *l, const wch *key, u32 size, u32 *n) { *n = lenw(key); return 0; }
static u32 STD path_get(Coll *l, const wch *key, u32 size, wch *to, u32 n) { return give(key, 0, to, n); }
static u32 STD path_time(Coll *l, const void *key, u32 size, u64 *t) { *t = 0; return 0; }
static void *const LOADER_T[] = {COM, loader_open, path_len, path_get, path_time};
static File *file_of(void *loader, const void *key, u32 n) { File *f = make(FILE_, sizeof(File) + n); f->loader = loader; f->n = n; memcpy(f->key, key, n); return f; }
static u32 STD face_files(Face *f, u32 *n, File **p) { if (p && *n) *p = file_of(make(LOADER, sizeof(Coll)), &f->f, sizeof(Look)); *n = 1; return 0; }
static u32 STD file_key(File *f, const void **p, u32 *n) { *p = f->key; *n = f->n; return 0; }
static u32 STD file_loader(File *f, void **p) { CALL_(f->loader, 1); *p = f->loader; return 0; }
/** 파일의 내용 전부. 읽어 주는 이가 프로그램이 만든 물건일 수도 있다. */
static u8 *content(File *f, u32 *n) {
  void *s = NULL, *ctx = NULL; const void *p = NULL; u64 size = 0; u8 *b = NULL;
  if ((int)CALL_(f->loader, 3, f->key, f->n, &s) < 0 || !s) return NULL;
  void **vt = *(void ***)s;
  ((u32 (STD *)(void *, u64 *))vt[5])(s, &size);
  if (size && (int)((u32 (STD *)(void *, const void **, u64, u64, void **))vt[3])(s, &p, 0, size, &ctx) >= 0) {
    b = memcpy(alloc((u32)size), p, (u32)size); *n = size;
    ((void (STD *)(void *, void *))vt[4])(s, ctx);
  }
  com_drop(s);
  return b;
}
static u32 STD file_look(File *f, int *yes, u32 *type, u32 *face, u32 *n) {
  u32 size = 0; u8 *b = content(f, &size);
  u32 tag = b && size > 12 ? *(u32 *)b : 0;
  *yes = tag == 0x00000100 || tag == *(u32 *)"OTTO" || tag == *(u32 *)"true" || tag == *(u32 *)"ttcf";
  if (type) *type = !*yes ? 0 : tag == *(u32 *)"OTTO" ? 1 : tag == *(u32 *)"ttcf" ? 3 : 2;
  if (face) *face = !*yes ? 4 : tag == *(u32 *)"OTTO" ? 0 : tag == *(u32 *)"ttcf" ? 2 : 1;
  *n = !*yes ? 0 : tag == *(u32 *)"ttcf" ? b[11] : 1;
  release(b);
  return b ? 0 : NO_FILE;
}
static void *const FILE_T[] = {COM, file_key, file_loader, file_look};

static u32 whole(const u8 *b) { return (u32)(be16(b) & 0xffff) << 16 | (be16(b + 2) & 0xffff); }
static const u8 *part(const u8 *b, u32 n, const char *tag) {
  if (n < 12) return NULL;
  u32 k = be16(b + 4) & 0xffff;
  for (u32 at = 12; k && at + 16 <= n; k--, at += 16) if (!memcmp(b + at, tag, 4)) { u32 o = whole(b + at + 8), z = whole(b + at + 12); return o < n && z <= n - o && z > 90 ? b + o : NULL; }
  return NULL;
}
typedef struct Loaded { struct Loaded *next; u32 n, sum; Look f; } Loaded;
static Loaded *loaded;
/** 파일의 글꼴을 gdi32에 올리고 뭐라고 부르면 되는지 알아낸다. 같은 파일을 거듭 여는 일이 흔해서 한 번 올린 것은 기억한다. */
static int load(File *f, Look *to) {
  if (*(void ***)f->loader == (void **)LOADER_T && ((Coll *)f->loader)->kind == LOADER) { memcpy(to, f->key, sizeof *to); return 1; }
  u32 n = 0, sum = 0, count = 0; u8 *b = content(f, &n);
  if (!b) return 0;
  for (u32 i = 0; i < n; i++) sum = sum * 31 + b[i];
  for (Loaded *l = loaded; l; l = l->next) if (l->n == n && l->sum == sum) { *to = l->f; release(b); return 1; }
  const u8 *t = part(b, n, "name"), *w = part(b, n, "OS/2");
  int found = 0;
  memset(to, 0, sizeof *to); to->weight = 400;
  for (int i = 0; t && i < be16(t + 2); i++) {
    const u8 *r = t + 6 + 12 * i, *s = t + be16(t + 4) + (be16(r + 10) & 0xffff);
    if (r + 12 > b + n || be16(r) != 3 || be16(r + 6) != 1 || s + be16(r + 8) > b + n || (found && be16(r + 4) != 0x409)) continue;
    int k = MIN(31, be16(r + 8) / 2);
    for (int j = 0; j < k; j++) to->name[j] = be16(s + 2 * j);
    to->name[k] = 0; found = 1;
  }
  if (w && w + 64 <= b + n) to->weight = be16(w + 4), to->slant = w[63] & 1 ? 2 : 0;
  if (!found || !AddFontMemResourceEx(b, n, NULL, &count) || !count) { release(b); return 0; }
  Loaded *l = alloc(sizeof *l);
  *l = (Loaded){loaded, n, sum, *to}; loaded = l;
  release(b);
  return 1;
}

// ---- 글자 그림 ----

static u32 STD params_geometry(Params *p) { return p->geometry; }
static u32 STD params_mode(Params *p) { return p->mode; }
static float STD params_gamma(Params *p) { return p->v[0]; }
static float STD params_contrast(Params *p) { return p->v[1]; }
static float STD params_level(Params *p) { return p->v[2]; }
static void *const PARAMS_T[] = {COM, params_gamma, params_contrast, params_level, params_geometry, params_mode};
static Params *params_of(float g, float c, float l, u32 geometry, u32 mode) { Params *p = MAKE(PARAMS, Params); p->v[0] = g; p->v[1] = c; p->v[2] = l; p->geometry = geometry; p->mode = mode; return p; }

static int near(float v) { int i = v; return v - i >= 0.5f ? i + 1 : i - v > 0.5f ? i - 1 : i; }
static int fix(float v) { return near(v * 65536); }
/** 달리기 하나를 농담 그림 한 장으로 그린다. */
static Run *draw(const GlyphRun *g, float dpi, const Mat *m, u32 mode, float x, float y) {
  static const Mat SAME = {1, 0, 0, 1, 0, 0};
  Face *f = g->face; Run *o = MAKE(RUN, Run);
  if (!m) m = &SAME;
  float k = g->em * dpi / f->em, pen = 0;
  // 우리 그림판은 아래가 +, gdi32의 글자는 위가 +라서 엇갈린 두 칸의 부호가 바뀐다
  int t[4] = {fix(m->a * k), fix(-m->b * k), fix(-m->c * k), fix(m->d * k)};
  typedef struct { Box r; u8 *b; int line; } Bit;
  Bit *v = alloc(g->n * sizeof(Bit) + 1);
  o->sharp = mode == 1;
  int any = 0;
  for (u32 i = 0; i < g->n; i++) {
    P2 p = step(f, g->em, g->id, g->adv, g->off, i, g->bidi & 1, &pen);
    float px = (p.x + x) * dpi, py = (p.y + y) * dpi;
    int ox = near(px * m->a + py * m->c + m->x * dpi), oy = near(px * m->b + py * m->d + m->y * dpi);
    Shape s = {0};
    u32 n = GetGlyphOutlineW(f->dc, g->id[i], 0x86, &s, 0, NULL, t);
    v[i].b = NULL;
    if (n == ~0u || !n || !s.w || !s.h) continue;
    v[i].b = alloc(n); v[i].line = (s.w + 3) & ~3;
    GetGlyphOutlineW(f->dc, g->id[i], 0x86, &s, n, v[i].b, t);
    v[i].r = (Box){ox + s.at.x, oy - s.at.y, ox + s.at.x + s.w, oy - s.at.y + s.h};
    if (!any) o->r = v[i].r, any = 1;
    o->r.l = MIN(o->r.l, v[i].r.l); o->r.t = MIN(o->r.t, v[i].r.t); o->r.r = MAX(o->r.r, v[i].r.r); o->r.b = MAX(o->r.b, v[i].r.b);
  }
  int w = o->r.r - o->r.l, h = o->r.b - o->r.t;
  o->a = memset(alloc(w * h + 1), 0, w * h);
  for (u32 i = 0; i < g->n; i++) {
    if (!v[i].b) continue;
    Box r = v[i].r;
    for (int b = r.t; b < r.b; b++) for (int a = r.l; a < r.r; a++) {
      u8 *q = o->a + (b - o->r.t) * w + a - o->r.l; int c = v[i].b[(b - r.t) * v[i].line + a - r.l] * 255 / 64;
      if (o->sharp) c = c > 127 ? 255 : 0;
      if (c > *q) *q = c;
    }
    release(v[i].b);
  }
  release(v);
  return o;
}
static int fits(Run *o, u32 kind) { return o->sharp ? kind == 0 : kind == 1; }
static u32 STD run_bounds(Run *o, u32 kind, Box *r) { if (kind > 1) return BAD_ARG; *r = fits(o, kind) ? o->r : (Box){0}; return 0; }
static u32 STD run_alpha(Run *o, u32 kind, const Box *r, u8 *to, u32 n) {
  int each = kind == 1 ? 3 : 1, w = r->r - r->l;
  if (kind > 1 || w < 0 || r->b < r->t) return BAD_ARG;
  if (n < w * (r->b - r->t) * each) return 0x8007007a;
  if (!fits(o, kind)) return 0x88985009;
  for (int y = r->t; y < r->b; y++) for (int x = r->l; x < r->r; x++) {
    int a = x >= o->r.l && x < o->r.r && y >= o->r.t && y < o->r.b ? o->a[(y - o->r.t) * (o->r.r - o->r.l) + x - o->r.l] : 0;
    for (int i = 0; i < each; i++) *to++ = a;
  }
  return 0;
}
static u32 STD run_blend(Run *o, void *p, float *g, float *c, float *l) { *g = 1.8f; *c = 0.5f; *l = 1; return 0; }
static void *const RUN_T[] = {COM, run_bounds, run_alpha, run_blend};

// 글자를 그려 넣을 그림판. gdi32의 그림판이라 프로그램이 BitBlt으로 옮겨 간다
static void board(Target *t, u32 w, u32 h) {
  int b[10] = {40, w, -(int)h, 1 | 32 << 16};
  u32 was = t->bmp;
  t->bmp = CreateDIBSection(0, b, 0, (void **)&t->px, NULL, 0); t->w = w; t->h = h;
  SelectObject(t->dc, t->bmp);
  if (was) DeleteObject(was);
}
static u32 STD target_draw(Target *t, float x, float y, u32 measure, const GlyphRun *g, Params *p, u32 color, Box *r) {
  Run *o = draw(g, t->dpi, &t->m, p ? CALL_(p, 7) : 0, x, y);
  int w = o->r.r - o->r.l;
  for (int b = MAX(0, o->r.t); b < MIN(t->h, o->r.b); b++) for (int a = MAX(0, o->r.l); a < MIN(t->w, o->r.r); a++) {
    u32 k = o->a[(b - o->r.t) * w + a - o->r.l], *q = &t->px[b * t->w + a], v = 0;
    for (int i = 0; i < 3; i++) v |= ((*q >> 8 * i & 255) * (255 - k) + (color >> 16 - 8 * i & 255) * k + 127) / 255 << 8 * i;
    if (k) *q = v;
  }
  if (r) *r = o->r;
  drop((void *)o);
  return 0;
}
static u32 STD target_dc(Target *t) { return t->dc; }
static float STD target_dpi(Target *t) { return t->dpi; }
static u32 STD target_set_dpi(Target *t, float v) { t->dpi = v; return 0; }
static u32 STD target_mat(Target *t, Mat *m) { *m = t->m; return 0; }
static u32 STD target_set_mat(Target *t, const Mat *m) { t->m = m ? *m : (Mat){1, 0, 0, 1, 0, 0}; return 0; }
static u32 STD target_size(Target *t, int *s) { s[0] = t->w; s[1] = t->h; return 0; }
static u32 STD target_resize(Target *t, u32 w, u32 h) { board(t, w, h); return 0; }
static void *const TARGET_T[] = {COM, target_draw, target_dc, target_dpi, target_set_dpi, target_mat, target_set_mat, target_size, target_resize};

// ---- gdi32의 글꼴과 오가기 ----

static u32 STD gdi_from_log(Obj *o, const LogFont *l, Font **p) {
  Coll *c = system_fonts();
  *p = pick(c, old(l->face) ? L"Tahoma" : l->face, l->weight ? l->weight : 400, l->it ? 2 : 0);
  drop(c);
  return *p ? 0 : NO_FONT;
}
static u32 STD gdi_to_log(Obj *o, Font *f, LogFont *l, int *sys) { log_of(&f->f, 0, l); *sys = 1; return 0; }
static u32 STD gdi_face_log(Obj *o, Face *f, LogFont *l) { log_of(&f->f, 0, l); return 0; }
static u32 STD gdi_from_dc(Obj *o, u32 dc, Face **p) {
  LogFont l = {0}; Font *f;
  *p = NULL;
  if (!GetObjectW(GetCurrentObject(dc, 6), sizeof l, &l)) return FAILED_;
  u32 no = gdi_from_log(o, &l, &f);
  if (no) return no;
  *p = face_of(&f->f); drop((void *)f);
  return 0;
}
static u32 STD gdi_target(Obj *o, u32 dc, u32 w, u32 h, Target **p) { Target *t = MAKE(TARGET, Target); t->dc = CreateCompatibleDC(dc); t->dpi = 1; target_set_mat(t, NULL); board(t, w, h); *p = t; return 0; }
static void *const INTEROP_T[] = {COM, gdi_from_log, gdi_to_log, gdi_face_log, gdi_from_dc, gdi_target};

// ---- 공장 ----

static u32 STD fac_fonts(Obj *o, Coll **p, int fresh) { *p = system_fonts(); return 0; }
static u32 STD fac_file(Obj *o, const wch *path, const void *time, File **p) { *p = file_of(make(PATHS, sizeof(Coll)), path, 2 * lenw(path) + 2); return 0; }
static u32 STD fac_custom_file(Obj *o, const void *key, u32 n, void *loader, File **p) { CALL_(loader, 1); *p = file_of(loader, key, n); return 0; }
static u32 STD fac_custom_fonts(Obj *o, void *loader, const void *key, u32 n, Coll **p) {
  void *each = NULL; File *f; Look l;
  *p = NULL;
  if ((int)CALL_(loader, 3, o, key, n, &each) < 0 || !each) return FAILED_;
  Coll *c = MAKE(COLLECTION, Coll), all = {0};
  for (int more = 0; (int)CALL_(each, 3, &more) >= 0 && more;) { f = NULL; if ((int)CALL_(each, 4, &f) >= 0 && f) { if (load(f, &l)) add(&all, l.name, l.weight, l.slant); com_drop(f); } }
  com_drop(each);
  // 이름이 같은 것끼리 붙여 놓는다
  for (int i = 0; i < all.n; i++) { int seen = 0; for (int k = 0; k < i; k++) seen |= alike(all.v[k].name, all.v[i].name); if (!seen) for (int k = i; k < all.n; k++) if (alike(all.v[k].name, all.v[i].name)) add(c, all.v[k].name, all.v[k].weight, all.v[k].slant); }
  release(all.v);
  *p = c;
  return 0;
}
static u32 STD fac_ok(Obj *o, void *loader) { return 0; }
static u32 STD fac_face(Obj *o, u32 type, u32 n, File **files, u32 idx, u32 sims, Face **p) {
  Look l;
  *p = NULL;
  if (!n || !load(files[0], &l)) return BAD_FILE;
  if (sims & 1) l.weight = MAX(l.weight, 700);
  if (sims & 2 && !l.slant) l.slant = 1;
  *p = face_of(&l); (*p)->sims = sims;
  return 0;
}
static u32 STD fac_params(Obj *o, Params **p) { *p = params_of(1.8f, 0.5f, 1, 1, 0); return 0; }
static u32 STD fac_params_for(Obj *o, u32 monitor, Params **p) { return fac_params(o, p); }
static u32 STD fac_params_as(Obj *o, float g, float c, float l, u32 geometry, u32 mode, Params **p) { *p = params_of(g, c, l, geometry, mode); return 0; }
static u32 STD fac_interop(Obj *o, void **p) { *p = make(INTEROP, sizeof(Coll)); return 0; }
static u32 STD fac_run(Obj *o, const GlyphRun *g, float dpi, const Mat *m, u32 mode, u32 measure, float x, float y, Run **p) { *p = draw(g, dpi, m, mode, x, y); return 0; }
// 만들지 않은 것들. 32비트에서는 인자 수를 맞춰야 스택이 어긋나지 않는다
static u32 STD no_format(Obj *o, void *a, void *b, u32 c, u32 d, u32 e, float f, void *g, void **p) { *p = NULL; return NOT_IMPL; }
static u32 STD no_one(Obj *o, void **p) { *p = NULL; return NOT_IMPL; }
static u32 STD no_layout(Obj *o, void *a, u32 n, void *b, float w, float h, void **p) { *p = NULL; return NOT_IMPL; }
static u32 STD no_gdi_layout(Obj *o, void *a, u32 n, void *b, float w, float h, float d, void *m, int k, void **p) { *p = NULL; return NOT_IMPL; }
static u32 STD no_sign(Obj *o, void *a, void **p) { *p = NULL; return NOT_IMPL; }
static u32 STD no_number(Obj *o, u32 a, void *b, int c, void **p) { *p = NULL; return NOT_IMPL; }
static void *const FACTORY_T[] = {
  COM, fac_fonts, fac_custom_fonts, fac_ok, fac_ok, fac_file, fac_custom_file, fac_face, fac_params, fac_params_for, fac_params_as, fac_ok, fac_ok,
  no_format, no_one, fac_interop, no_layout, no_gdi_layout, no_sign, no_one, no_number, fac_run,
};
static void *const *const TABLE[15] = {FACTORY_T, COLL_T, FAMILY_T, FAMILY_T, FONT_T, FACE_T, NAMES_T, INTEROP_T, PARAMS_T, RUN_T, FILE_T, LOADER_T, STREAM_T, TARGET_T, LOADER_T};

u32 API DWriteCreateFactory(u32 kind, const Guid *g, void **p) {
  Coll *o = make(FACTORY, sizeof(Coll));
  u32 no = ask(o, g, p);
  drop(o);
  return no;
}
int API DllMain(void *h, u32 why, void *r) { return 1; }
