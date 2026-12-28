// 글자의 폭과 모양을 묻는 함수들. 화면에 그리는 것과 같은 글자 그림(glyph)에서 답하므로 잰 폭과 그린 폭이 늘 같다.
typedef struct { int a; u32 b; int c; } Abc;
typedef struct { float a, b, c; } AbcF;
static void metrics(Font *f, int *m, u8 *t);
int API GetTextMetricsW(u32, int *);
int API GetTextMetricsA(u32, int *);

static void abc_of(Glyph *g, Abc *p) { p->a = g->w ? g->left : 0; p->b = MAX(1, g->w); p->c = g->adv - p->a - (int)p->b; }
int API GetCharABCWidthsW(u32 h, u32 a, u32 b, Abc *p) { GET(d, Dc, h, DC, 0); for (u32 c = a; c <= b; c++, p++) abc_of(glyph(font_of(d), c & 0xffff), p); return 1; }
int API GetCharABCWidthsA(u32 h, u32 a, u32 b, Abc *p) { return GetCharABCWidthsW(h, a, b, p); }
int API GetCharABCWidthsI(u32 h, u32 a, u32 n, const u16 *i, Abc *p) { GET(d, Dc, h, DC, 0); for (u32 k = 0; k < n; k++) abc_of(glyph(font_of(d), (i ? i[k] : a + k) | INDEX), p + k); return 1; }
int API GetCharWidthI(u32 h, u32 a, u32 n, const u16 *i, int *p) { GET(d, Dc, h, DC, 0); for (u32 k = 0; k < n; k++) p[k] = glyph(font_of(d), (i ? i[k] : a + k) | INDEX)->adv; return 1; }
int API GetCharABCWidthsFloatW(u32 h, u32 a, u32 b, AbcF *p) { GET(d, Dc, h, DC, 0); for (u32 c = a; c <= b; c++, p++) { Abc t; abc_of(glyph(font_of(d), c & 0xffff), &t); *p = (AbcF){t.a, t.b, t.c}; } return 1; }
int API GetCharABCWidthsFloatA(u32 h, u32 a, u32 b, AbcF *p) { return GetCharABCWidthsFloatW(h, a, b, p); }
// 문서대로 폭의 16분의 1을 준다
int API GetCharWidthFloatW(u32 h, u32 a, u32 b, float *p) { GET(d, Dc, h, DC, 0); for (u32 c = a; c <= b; c++) *p++ = glyph(font_of(d), c & 0xffff)->adv / 16.0f; return 1; }
int API GetCharWidthFloatA(u32 h, u32 a, u32 b, float *p) { return GetCharWidthFloatW(h, a, b, p); }

u32 API GetGlyphIndicesW(u32 h, const wch *s, int n, u16 *p, u32 f) {
  GET(d, Dc, h, DC, ~0u);
  for (int i = 0; i < n; i++) {
    Ask q; Font *t = font_of(d);
    u32 g = locate(t, s[i], &q);
    if (g && t->own) g = q.len ? g : 0; // 프로그램의 글꼴에 없어서 빌려 온 것은 없는 글자다
    else if (g && t->face && !q.data) g |= SPARE;
    p[i] = g ? g : f & 1 ? 0xffff : 0;
  }
  return n;
}
u32 API GetGlyphIndicesA(u32 h, const char *s, int n, u16 *p, u32 f) { wch *t = widen(s, n); u32 k = GetGlyphIndicesW(h, t, n, p, f); release(t); return k; }

typedef struct { u32 w, h; Pt at; short dx, dy; } Shape;
// 농담 그림을 약속된 단계 수로 줄여 담는다. 한 줄의 길이는 4의 배수다
static u32 pack(Glyph *g, u32 kind, u8 *to, u32 cap) {
  int deep = kind == 4 ? 4 : kind == 5 ? 16 : 64, line = kind == 1 ? (g->w + 31) / 32 * 4 : (g->w + 3) & ~3;
  u32 n = line * g->h;
  if (!to || !cap) return n;
  if (cap < n) return ~0u;
  memset(to, 0, n);
  for (int y = 0; y < g->h; y++) for (int x = 0; x < g->w; x++) {
    int a = g->cover[y * g->w + x];
    if (kind != 1) to[y * line + x] = (a * deep + 127) / 255; else if (a > 127) to[y * line + x / 8] |= 0x80 >> (x & 7);
  }
  return n;
}
u32 API GetGlyphOutlineW(u32 h, u32 c, u32 kind, Shape *o, u32 cap, void *to, const int *m) {
  GET(d, Dc, h, DC, ~0u);
  static const int same[4] = {65536, 0, 0, 65536};
  Font *f = font_of(d);
  Ask q;
  if (!o) return ~0u;
  if (!m) m = same;
  c = kind & 0x80 ? (c & 0xffff) | INDEX : c & 0xffff;
  kind &= ~0x180; // 번호로 물음, 다듬지 않음
  if (kind > 6) return ~0u;
  int plain = !memcmp(m, same, 16), found = locate(f, c, &q) != 0, wide = MulDiv(f->em << 16, f->sx, 1000);
  i64 xx = (i64)m[0] * wide >> 16, xy = (i64)m[1] * wide >> 16, yx = (i64)m[2] * f->em, yy = (i64)m[3] * f->em;
  Glyph *g = plain || (!found && !f->own) ? glyph(f, c) : finish(f, raster(&q, xx, xy, yx, yy), 0, c);
  *o = (Shape){MAX(1, g->w), MAX(1, g->h), {g->w ? g->left : 0, g->h ? -g->top : 0}, g->adv, 0};
  u32 n = 1; // 치수만 물으면 1
  if (kind == 2 || kind == 3) {
    q.kind = 2; q.m[0] = xx; q.m[1] = xy; q.m[2] = yx; q.m[3] = yy;
    n = found || f->own ? ZhShape(&q, to, to ? cap : 0) : 0;
    if (to && cap && cap < n) n = ~0u;
  } else if (kind) n = pack(g, kind, to, cap);
  if (g != (plain || (!found && !f->own) ? glyph(f, c) : NULL)) release(g);
  return n;
}
u32 API GetGlyphOutlineA(u32 h, u32 c, u32 kind, Shape *o, u32 cap, void *to, const int *m) { return GetGlyphOutlineW(h, c, kind, o, cap, to, m); }

// 글꼴 파일의 표 하나, 또는 파일 전체
static u32 raw(Font *f, u32 at, void *to, u32 n) {
  u32 all = f->own ? f->own->len : ZhFontData(f->face, 0, NULL, 0);
  if (at >= all) return 0;
  n = MIN(n, all - at);
  if (f->own) memcpy(to, f->own->data + at, n); else ZhFontData(f->face, at, to, n);
  return n;
}
static u32 be32(const u8 *b) { return b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
u32 API GetFontData(u32 h, u32 tag, u32 off, void *to, u32 n) {
  GET(d, Dc, h, DC, ~0u);
  Font *f = font_of(d);
  u8 b[16]; u32 at = 0, size = f->own ? f->own->len : ZhFontData(f->face, 0, NULL, 0);
  raw(f, 0, b, 16);
  int many = be32(b) == 0x74746366;
  if (tag == 0x66637474) { if (!many) return ~0u; }
  else if (tag) {
    u32 dir = 0;
    if (many) { raw(f, 12 + 4 * (f->own ? f->own->idx : 0), b, 4); dir = be32(b); }
    raw(f, dir, b, 12);
    int k = b[4] << 8 | b[5];
    for (dir += 12; k; k--, dir += 16) { raw(f, dir, b, 16); if (*(u32 *)b == tag) break; }
    if (!k) return ~0u;
    at = be32(b + 8); size = be32(b + 12);
  }
  if (off > size) return ~0u;
  if (!to || !n) return size - off;
  return raw(f, at + off, to, MIN(n, size - off));
}

// 글꼴 전체의 자세한 치수. 이름 네 개가 뒤에 붙는다
static u32 outline_metrics(u32 h, u32 cap, u8 *to, int wide) {
  GET(d, Dc, h, DC, 0);
  Font *f = font_of(d);
  Face t;
  if (f->own) t = *f->own; else if (!ZhFont((void *)f->face, 0, 0, &t)) return 0;
  const wch *name[4] = {f->own ? t.name : f->lf.face[0] ? f->lf.face : L"System", f->own ? t.full : NULL, f->own ? t.style : f->lf.weight >= 600 ? L"Bold" : L"Regular", f->own ? t.full : NULL};
  if (!name[1]) name[1] = name[3] = name[0];
  u32 names = wide || sizeof(void *) == 8 ? 200 : 196, head = names + 4 * sizeof(void *), n = head;
  for (int i = 0; i < 4; i++) n += (lenw(name[i]) + 1) << wide;
  if (!to) return n;
  if (cap < head) return 0;
  u8 *b = alloc(n);
  int *v = (int *)(b + (wide ? 76 : 72));
  *(u32 *)b = n;
  if (wide) GetTextMetricsW(h, (int *)(b + 4)); else GetTextMetricsA(h, (int *)(b + 4));
  u8 *pan = b + (wide ? 65 : 61);
  pan[0] = 2; pan[2] = f->lf.weight >= 600 ? 8 : 5; pan[3] = f->cell || t.fixed ? 9 : 3;
  v[0] = (f->lf.it ? 1 : 0) | (f->lf.ul ? 2 : 0) | (f->lf.st ? 16 : 0) | (f->lf.weight >= 600 ? 32 : 0) | (!f->lf.it && f->lf.weight < 600 ? 64 : 0);
  v[2] = 1; v[5] = t.em; // 기울기 없음, 글꼴의 단위
#define UNIT(x) part(x, f->em, t.em)
  v[6] = UNIT(t.line_up); v[7] = -UNIT(t.line_down); v[8] = 0; v[9] = f->em * 7 / 10; v[10] = f->em / 2;
  v[11] = 0; v[12] = UNIT(t.line_up); v[13] = f->em; v[14] = -UNIT(t.line_down);
  v[15] = v[6]; v[16] = v[7]; v[17] = 0; v[18] = 8;
  v[19] = v[23] = f->em * 65 / 100; v[20] = v[24] = f->em * 6 / 10; v[22] = f->em * 14 / 100; v[26] = f->em * 48 / 100;
  v[27] = v[29] = MAX(1, UNIT(t.ul_size)); v[28] = f->em * 26 / 100; v[30] = MIN(-1, UNIT(t.ul_at));
  u32 at = head;
  for (int i = 0; i < 4; i++) {
    ((uptr *)(b + names))[i] = at;
    for (u32 k = 0; k <= lenw(name[i]); k++, at += 1 << wide) if (wide) *(wch *)(b + at) = name[i][k]; else b[at] = name[i][k];
  }
  memcpy(to, b, MIN(n, cap));
  release(b);
  return MIN(n, cap);
}
u32 API GetOutlineTextMetricsW(u32 h, u32 n, void *p) { return outline_metrics(h, n, p, 1); }
u32 API GetOutlineTextMetricsA(u32 h, u32 n, void *p) { return outline_metrics(h, n, p, 0); }

// 올려 둔 글꼴 파일의 됨됨이(1: 전체 이름, 2: LOGFONT 목록)
int API GetFontResourceInfoW(const wch *p, u32 *n, u8 *b, u32 kind) {
  u32 need = 0, room = b ? *n : 0;
  for (Face *f = faces; f; f = f->next) {
    if (!f->owner || !f->path || !alike(f->path, p, ~0u)) continue;
    if (kind == 1 && !need) { need = 2 * lenw(f->full) + 2; if (need <= room) memcpy(b, f->full, need); }
    if (kind != 2) continue;
    if (need + 92 <= room) {
      int *v = memset(b + need, 0, 92);
      v[0] = -f->em; v[4] = f->weight; b[need + 20] = f->italic ? 255 : 0; b[need + 23] = f->symbol ? 2 : 1; b[need + 27] = f->fixed ? 0x31 : 0x22;
      memcpy(b + need + 28, f->name, 62);
    }
    need += 92;
  }
  *n = need;
  return need != 0;
}
