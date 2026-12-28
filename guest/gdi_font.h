// 글꼴: 우리 글꼴 셋(보통, 굵게, 고정폭)과 프로그램이 들고 온 글꼴 파일. 글자 모양은 본체(core/src/font.rs)가 읽는다.
// from gdi32.dll
int K ZhGlyph(int, int, int, int, void *, int);
int K ZhFont(const void *, u32, u32, void *);
u32 K ZhShape(const void *, void *, u32);
u32 K ZhFontData(u32, u32, void *, u32);
// from kernel32.dll
u32 K CreateFileW(const wch *, u32, u32, void *, u32, u32, u32);
u32 K GetFileSize(u32, u32 *);
int K ReadFile(u32, void *, u32, u32 *, void *);
int K CloseHandle(u32);

#define INDEX 0x10000 // 글자가 아니라 글꼴 속 번호를 가리킨다는 표시
#define SPARE 0x4000  // 굵은 글꼴과 고정폭 글꼴에 없어 보통 글꼴에서 빌려 온 글자의 번호는 여기부터 센다

// 앞의 숫자들과 이름은 본체의 font_info가 적는 차례와 같다
typedef struct Face {
  int em, asc, desc, line_up, line_down, weight, ave, italic, fixed, count, symbol, ul_at, ul_size;
  wch name[64], style[64], full[64];
  const u8 *data; u32 len; int idx, owner; const wch *path;
  struct Face *next;
} Face;
static Face *faces, **faces_end = &faces;

static int alike(const wch *a, const wch *b, u32 n) { u32 i = 0; while (i < n && a[i] && low(a[i]) == low(b[i])) i++; return i == n || a[i] == b[i]; }
static int curvy(const Face *f) { return *f->data == 'O'; } // 포스트스크립트 테두리(OTTO)는 TrueType라고 하지 않는다
static wch *copy_w(const wch *s) { u32 n = 2 * lenw(s) + 2; return memcpy(alloc(n), s, n); }

// ---- 프로그램이 들고 온 글꼴 ----

static int add_faces(const u8 *data, u32 len, const wch *path) {
  static int owners;
  Face t = {0};
  int n = len ? ZhFont(data, len, 0, &t) : 0;
  if (!n) return 0;
  owners++;
  for (int i = 0; i < n; i++) {
    if (i && !ZhFont(data, len, i, &t)) continue;
    Face *f = *faces_end = alloc(sizeof t);
    faces_end = &f->next;
    memcpy(f, &t, sizeof t);
    f->data = data; f->len = len; f->idx = i; f->owner = owners; f->path = path ? copy_w(path) : NULL;
  }
  return n;
}
// 이미 만든 글꼴이 계속 쓸 수 있도록 내용은 두고 이름으로 못 찾게만 한다
static int drop_faces(int owner, const wch *path) {
  int n = 0;
  for (Face *f = faces; f; f = f->next) if (f->owner && (path ? f->path && alike(f->path, path, ~0u) : f->owner == owner)) { if (path) owner = f->owner, path = NULL; f->owner = 0; n++; }
  return n;
}
int API AddFontResourceExW(const wch *p, u32 flags, void *r) {
  u32 f = p ? CreateFileW(p, 0x80000000, 1, NULL, 3, 0, 0) : ~0u, n, got;
  if (f == ~0u) return 0;
  n = GetFileSize(f, NULL);
  u8 *b = alloc(n + 1);
  int k = ReadFile(f, b, n, &got, NULL) && got == n ? add_faces(b, n, p) : 0;
  CloseHandle(f);
  if (!k) release(b);
  return k;
}
static int wide_path(const char *p, wch *t) { int i = 0; for (; p && p[i] && i < 299; i++) t[i] = (u8)p[i]; t[i] = 0; return i; }
int API AddFontResourceExA(const char *p, u32 f, void *r) { wch t[300]; return wide_path(p, t) ? AddFontResourceExW(t, f, r) : 0; }
int API AddFontResourceW(const wch *p) { return AddFontResourceExW(p, 0, NULL); }
int API AddFontResourceA(const char *p) { return AddFontResourceExA(p, 0, NULL); }
int API RemoveFontResourceExW(const wch *p, u32 f, void *r) { return p && drop_faces(0, p); }
int API RemoveFontResourceExA(const char *p, u32 f, void *r) { wch t[300]; return wide_path(p, t) && drop_faces(0, t); }
int API RemoveFontResourceW(const wch *p) { return RemoveFontResourceExW(p, 0, NULL); }
int API RemoveFontResourceA(const char *p) { return RemoveFontResourceExA(p, 0, NULL); }
u32 API AddFontMemResourceEx(const void *p, u32 n, void *r, u32 *k) {
  if (!p || !n || !k) return SetLastError(87), 0;
  u8 *b = memcpy(alloc(n), p, n);
  *k = add_faces(b, n, NULL);
  if (!*k) return release(b), 0;
  int o = 0;
  for (Face *f = faces; f; f = f->next) o = MAX(o, f->owner);
  return 0xf0000 | o;
}
int API RemoveFontMemResourceEx(u32 h) { return h >> 16 == 0xf && drop_faces(h & 0xffff, NULL); }

// ---- 글꼴 만들기 ----

static int same_name(const wch *a, const char *b) { while (*b && low(*a) == *b) a++, b++; return !*b; }
static int is_fixed(const wch *f) { static const char *n[] = {"courier", "fixedsys", "terminal", "consolas", "lucida console", "monospace", "bitstream vera sans mono", "dejavu sans mono", "gulimche", "dotumche"}; for (u32 i = 0; i < countof(n); i++) if (same_name(f, n[i])) return 1; return 0; }
// 이름이 같은 것 가운데 굵기와 기울기가 가장 가까운 것
static Face *find_face(const wch *name, int weight, int italic) {
  Face *best = NULL; int far = 1 << 30;
  if (name[0] == '@') name++;
  for (Face *f = faces; f; f = f->next) {
    if (!f->owner || !(alike(f->name, name, 31) || alike(f->full, name, 31))) continue;
    int w = f->weight - (weight ? weight : 400), d = (w < 0 ? -w : w) + (!f->italic != !italic) * 2000 + !alike(f->name, name, 31) * 5000;
    if (d < far) far = d, best = f;
  }
  return best;
}
static int part(int v, int em, int unit) { return (v * em * 2 + unit) / (2 * unit); }
u32 API CreateFontIndirectW(const void *lf) {
  Font *f = alloc(sizeof *f);
  f->type = FONT;
  memcpy(&f->lf, lf, sizeof f->lf);
  int h = f->lf.h ? f->lf.h : -12, fixed = is_fixed(f->lf.face) || (!f->lf.face[0] && (f->lf.pf & 3) == 1);
  Face *p = f->lf.face[0] ? find_face(f->lf.face, f->lf.weight, f->lf.it) : NULL;
  if (p) {
    f->own = p;
    f->em = h < 0 ? -h : MAX(1, h * p->em / MAX(1, p->asc + p->desc));
    if (f->em > 1000) f->em = 1000;
    f->asc = part(p->asc, f->em, p->em); f->desc = part(p->desc, f->em, p->em);
    f->sx = f->lf.w && p->ave > 0 ? MIN(10000, f->lf.w * 1000 / MAX(1, part(p->ave, f->em, p->em))) : 1000;
    f->lean = f->lf.it && !p->italic;
    f->thick = f->lf.weight >= 600 && p->weight < 600;
    return handle(f);
  }
  // 양수는 줄 높이, 음수는 글자 크기. Tahoma와 비슷하게 줄 높이를 글자 크기의 약 1.2배로 둔다
  f->em = h < 0 ? -h : MAX(1, (h * 10 + 6) / 12);
  if (f->em > 400) f->em = 400;
  f->asc = (f->em * 100 + 50) / 100; f->desc = MAX(1, (f->em * 21 + 50) / 100);
  if (h > 0) { f->desc = MAX(1, h - f->asc); f->asc = h - f->desc; }
  f->face = fixed ? 2 : f->lf.weight >= 600 ? 1 : 0;
  f->cell = fixed ? MAX(1, f->lf.w ? f->lf.w : (f->em * 6 + 5) / 10) : 0;
  f->sx = fixed ? 1000 : f->lf.w ? MIN(3000, f->lf.w * 2000 / f->em) : 930;
  f->lean = f->lf.it;
  return handle(f);
}
static void widen_lf(wch *d, const u8 *lf) { memcpy(d, lf, 28); for (int i = 0; i < 32; i++) d[14 + i] = lf[28 + i]; }
u32 API CreateFontIndirectA(const void *lf) { wch t[46]; widen_lf(t, lf); return CreateFontIndirectW(t); }
u32 API CreateFontIndirectExW(const void *lf) { return CreateFontIndirectW(lf); }
u32 API CreateFontW(int h, int w, int e, int o, int wt, u32 it, u32 ul, u32 st, u32 cs, u32 op, u32 cp, u32 q, u32 pf, const wch *f) {
  struct { int v[5]; u8 b[8]; wch face[32]; } lf = {{h, w, e, o, wt}, {it, ul, st, cs, op, cp, q, pf}};
  for (int i = 0; f && f[i] && i < 31; i++) lf.face[i] = f[i];
  return CreateFontIndirectW(&lf);
}
u32 API CreateFontA(int h, int w, int e, int o, int wt, u32 it, u32 ul, u32 st, u32 cs, u32 op, u32 cp, u32 q, u32 pf, const char *f) {
  wch t[32] = {0}; for (int i = 0; f && f[i] && i < 31; i++) t[i] = (u8)f[i];
  return CreateFontW(h, w, e, o, wt, it, ul, st, cs, op, cp, q, pf, t);
}

// ---- 글자 하나 ----

typedef struct { const void *data; u32 len; int idx, c, kind, m[4]; } Ask; // 본체의 shape에 건네는 요청
typedef struct { int adv, left, top, w, h; u8 cover[]; } Raw;

// 글자가 어느 글꼴 파일의 몇 번인지 찾는다. 없으면 0
static u32 locate(Font *f, u32 c, Ask *q) {
  *q = (Ask){0};
  if (f->own) { q->data = f->own->data; q->len = f->own->len; q->idx = f->own->idx; } else q->data = (void *)f->face;
  if (c & INDEX) {
    q->c = c & 0xffff;
    if (!f->own && q->c >= SPARE) { q->data = 0; q->c -= SPARE; }
    return 1;
  }
  q->c = c;
  u32 g = ZhShape(q, NULL, 0);
  if (!g && (f->own || f->face)) { // 없는 글자는 우리 보통 글꼴에서 빌린다
    Ask t = {.c = c}; g = ZhShape(&t, NULL, 0);
    if (g) *q = t;
  }
  q->c = g;
  return g;
}
static Raw *raster(Ask *q, int xx, int xy, int yx, int yy) {
  q->kind = 1; q->m[0] = xx; q->m[1] = xy; q->m[2] = yx; q->m[3] = yy;
  u32 cap = 8192, n;
  Raw *t = alloc(cap);
  if ((n = ZhShape(q, t, cap)) > cap) { release(t); t = alloc(n); ZhShape(q, t, n); }
  return t;
}
static Glyph *finish(Font *f, Raw *t, int thick, u32 c) {
  Glyph *g = alloc(sizeof *g + (t->w + 1) * t->h);
  thick = thick && t->w;
  g->adv = (t->adv + 32) >> 6; g->left = t->left; g->top = t->top; g->w = t->w + thick; g->h = t->h;
  for (int y = 0; y < t->h; y++) for (int x = 0; x < g->w; x++) {
    int a = x < t->w ? t->cover[y * t->w + x] : 0, b = thick && x ? t->cover[y * t->w + x - 1] : 0;
    g->cover[y * g->w + x] = MAX(a, b);
  }
  if (f->cell) { int wide = c >= 0x1100 && (c < 0x2000 || (c >= 0x3000 && c < 0xfb00) || (c >= 0xff00 && c < INDEX) || c >= (INDEX | SPARE)); int cell = f->cell * (wide ? 2 : 1); g->left += (cell - g->adv) / 2; g->adv = cell; }
  release(t);
  return g;
}
static Glyph *load(Font *f, u32 c) {
  if (f->own || c & INDEX) {
    Ask q;
    if (!locate(f, c, &q) && c <= ' ') { Raw *t = alloc(sizeof *t); t->adv = f->em * 16; return finish(f, t, 0, c); }
    // 어디에도 없으면 그 글꼴의 0번(없는 글자 표시)이 그려진다
    return finish(f, raster(&q, MulDiv(f->em << 16, f->sx, 1000), 0, 0, f->em << 16), f->thick || (f->face == 1 && (c & 0xffff) >= SPARE), c);
  }
  int cap = 32 + (f->em * 2 + 4) * (f->em * 2 + 4) * MAX(1, f->sx / 1000), face = f->face;
  Raw *t = alloc(cap);
  int ok = ZhGlyph(face, f->em, f->sx, c, t, cap);
  if (!ok && face) ok = ZhGlyph(0, f->em, f->sx, c, t, cap); // 굵은 글꼴과 고정폭 글꼴에 없는 글자는 보통 글꼴에서
  int thick = ok && face == 1 && f->lf.weight >= 600 && c > 0xff;
  if (!ok) { // 없는 글자는 빈 네모
    int w = f->em / 2 + 1, h = f->em * 7 / 10;
    t->adv = (w + 2) * 64; t->left = 1; t->top = -h; t->w = w; t->h = h;
    if (c <= ' ') t->w = t->h = 0;
    for (int y = 0; y < t->h; y++) for (int x = 0; x < w; x++) t->cover[y * w + x] = !y || !x || y == h - 1 || x == w - 1 ? 160 : 0;
  }
  return finish(f, t, thick, c);
}
static Glyph *glyph(Font *f, u32 c) {
  if (c < 32) c = c == 9 || c == 10 || c == 13 ? 32 : c;
  if (c < 256) { if (!f->ascii[c]) f->ascii[c] = load(f, c); return f->ascii[c]; }
  int lo = 0, hi = f->nmore;
  while (lo < hi) { int m = (lo + hi) / 2; if (f->more[m].c < c) lo = m + 1; else hi = m; }
  if (lo < f->nmore && f->more[lo].c == c) return f->more[lo].g;
  if (!(f->nmore & 63)) f->more = f->more ? HeapReAlloc(NULL, 0, f->more, (f->nmore + 64) * sizeof *f->more) : alloc(64 * sizeof *f->more);
  for (int i = f->nmore; i > lo; i--) f->more[i] = f->more[i - 1];
  f->nmore++;
  f->more[lo].c = c; f->more[lo].g = load(f, c);
  return f->more[lo].g;
}
static Font *font_of(Dc *d) { Font *f = obj(d->font, FONT); return f ? f : obj(stock[13], FONT); }
