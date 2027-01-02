// 칸과 시트: 엑셀 파일(.xlsx와 .xlsm, 옛 .xls)에서 칸의 값, 식, 꾸밈을 읽어 담는다. 셈은 calc.h, 매크로에게 보이는 모습은 range.h, 화면은 view.h가 한다.
// 줄은 번호 차례로, 줄 안의 칸은 열 차례로 놓는다. 값이 든 칸만 자리를 차지하므로 백만 줄짜리 시트도 작다.
enum { ROWS = 1048576, COLS = 16384 };
typedef struct Fx { Str *s; struct Nd *ast; u32 tick; u8 busy, bad, arr; i32 oy, ox; } Fx; // s: = 뒤의 식. tick: 언제 셈한 값인가. bad: 셈할 줄 모르는 식이라 파일에 적힌 값을 그대로 쓴다. oy, ox: 여러 칸에 걸친 배열 식에서 이 칸이 몇 번째 줄과 열인가
typedef struct { V v; Fx *f; u32 st; } Cell;
typedef struct { i32 r1, c1, r2, c2; } Rect;
typedef struct { i32 r, n, cap; float h; u8 hid; i32 *c; Cell *x; } Row;
typedef struct { i32 a, b; float w; u8 hid; u32 st; } Colw;
typedef struct { Rect at; int dx1, dy1, dx2, dy2; Str *text, *macro, *name, *kind; i32 fill, ink, line; float size; u8 bold, mid, hid; Blob pic; void *img; } Shape; // 시트 위에 얹은 그림, 글상자, 단추
typedef struct Sheet { Str *name, *code; Obj *obj; struct Book *bk; Row *rows; i32 nr, cap; Rect *mg; i32 nmg; Colw *cw; i32 ncw; Shape *sh; i32 nsh; float defw, defh; u8 hid, nogrid, prot; i32 tab; Rect sel; i32 ar, ac, top, left, fr, fc; } Sheet;
typedef struct { Str *name, *s; Sheet *in; u8 hid; } Name;
typedef struct { Str *name; Sheet *s; Rect r; u8 hdr, tot; i32 n; Str **col; } Tab; // 표: 이름을 붙여 둔 범위. 식에서 표[열]로 부른다
typedef struct Book { Str *name, *path, *full, *code; Obj *obj; Sheet **s; i32 n, act; Name *nm; i32 nnm; Tab *tb; i32 ntb; u8 d1904, saved, macros; Blob file; } Book;
typedef struct { Str *font, *fmt; float size; i32 ink, fill, line[4]; u8 bold, ital, under, strike, ha, va, wrap, edge[4], locked, indent; } Style; // ink, fill, line: 0xRRGGBB, 없으면 -1
static Book **g_books; static i32 g_nbook; static Book *g_cur, *g_this; static Style *g_sty; static u32 g_nsty, g_csty; static u32 g_tick = 1; static u32 g_touch; // g_touch: 화면이 다시 그려야 하는지 아는 번호
enum { E_NULL_ = 2000, E_DIV = 2007, E_VALUE = 2015, E_REF = 2023, E_NAME_ = 2029, E_NUM_ = 2036, E_NA = 2042 };
#define XERR(n) mk_err_v(n)
static const struct { i32 n; const char *s; } CELLERR[] = {{2000, "#NULL!"}, {2007, "#DIV/0!"}, {2015, "#VALUE!"}, {2023, "#REF!"}, {2029, "#NAME?"}, {2036, "#NUM!"}, {2042, "#N/A"}};
static int is_xerr(V v) { return vt(v) == VT_ERR && v != MISSING; }
static Str *err_name(V v) { for (int i = 0; i < LEN(CELLERR); i++) if (CELLERR[i].n == (i32)v) return str8(CELLERR[i].s); return str8("#VALUE!"); }
static V err_val(Str *s) { for (int i = 0; i < LEN(CELLERR); i++) if (like(s, CELLERR[i].s)) return XERR(CELLERR[i].n); return EMPTY; }

// 칸에 든 글과 물건은 여기서만 쥐고 있으므로 치우는 일(gc)에 알려 준다
static void mark_nd(struct Nd *n);
static void sheet_roots(void) {
  for (u32 i = 0; i < g_nsty; i++) mark(g_sty[i].font), mark(g_sty[i].fmt);
  for (i32 b = 0; b < g_nbook; b++) {
    Book *k = g_books[b]; mark(k->name); mark(k->path); mark(k->full); mark(k->code); mark(k->obj); for (i32 i = 0; i < k->nnm; i++) mark(k->nm[i].name), mark(k->nm[i].s); for (i32 i = 0; i < k->ntb; i++) { mark(k->tb[i].name); for (i32 j = 0; j < k->tb[i].n; j++) mark(k->tb[i].col[j]); }
    for (i32 i = 0; i < k->n; i++) { Sheet *s = k->s[i]; mark(s->name); mark(s->code); mark(s->obj); for (i32 j = 0; j < s->nsh; j++) mark(s->sh[j].text), mark(s->sh[j].macro), mark(s->sh[j].name), mark(s->sh[j].kind);
      for (i32 r = 0; r < s->nr; r++) for (i32 c = 0; c < s->rows[r].n; c++) { Cell *x = &s->rows[r].x[c]; mark_v(x->v); if (x->f) mark(x->f->s), mark_nd(x->f->ast); } }
  }
}

// ---- 칸 찾기 ----
static i32 row_at(Sheet *s, i32 r) { i32 a = 0, b = s->nr; if (b && s->rows[b - 1].r < r) return b; while (a < b) { i32 m = (a + b) / 2; if (s->rows[m].r < r) a = m + 1; else b = m; } return a; } // 없으면 들어갈 자리
static i32 col_in(Row *w, i32 c) { i32 a = 0, b = w->n; if (b && w->c[b - 1] < c) return b; while (a < b) { i32 m = (a + b) / 2; if (w->c[m] < c) a = m + 1; else b = m; } return a; }
static Row *row_of(Sheet *s, i32 r, int make_) {
  i32 i = row_at(s, r); if (i < s->nr && s->rows[i].r == r) return &s->rows[i]; if (!make_) return 0;
  if (s->nr == s->cap) s->rows = grow(s->rows, (s->cap = s->cap * 2 + 16) * sizeof(Row)); memmove(s->rows + i + 1, s->rows + i, (s->nr - i) * sizeof(Row)); s->nr++; memset(&s->rows[i], 0, sizeof(Row)); s->rows[i].r = r; return &s->rows[i];
}
static Cell *at_rc(Sheet *s, i32 r, i32 c) { Row *w = row_of(s, r, 0); if (!w) return 0; i32 i = col_in(w, c); return i < w->n && w->c[i] == c ? &w->x[i] : 0; }
static u32 col_style(Sheet *s, i32 c) { for (i32 i = 0; i < s->ncw; i++) if (c >= s->cw[i].a && c <= s->cw[i].b) return s->cw[i].st; return 0; }
static Cell *cell_(Sheet *s, i32 r, i32 c) {
  Row *w = row_of(s, r, 1); i32 i = col_in(w, c); if (i < w->n && w->c[i] == c) return &w->x[i];
  if (w->n == w->cap) { w->cap = w->cap * 2 + 4; w->c = grow(w->c, w->cap * 4); w->x = grow(w->x, w->cap * sizeof(Cell)); }
  memmove(w->c + i + 1, w->c + i, (w->n - i) * 4); memmove(w->x + i + 1, w->x + i, (w->n - i) * sizeof(Cell)); w->n++; w->c[i] = c; w->x[i] = (Cell){EMPTY, 0, col_style(s, c)}; return &w->x[i];
}
static void idle(void); static void changed(Sheet *s) { g_tick++; g_touch++; s->bk->saved = 0; if (!(g_touch & 31)) idle(); }
static Rect used(Sheet *s) { Rect u = {ROWS, COLS, -1, -1}; for (i32 i = 0; i < s->nr; i++) { Row *w = &s->rows[i]; for (i32 k = 0; k < w->n; k++) { Cell *x = &w->x[k]; if (x->v == EMPTY && !x->f && !x->st) continue; if (w->r < u.r1) u.r1 = w->r; if (w->r > u.r2) u.r2 = w->r; if (w->c[k] < u.c1) u.c1 = w->c[k]; if (w->c[k] > u.c2) u.c2 = w->c[k]; } } return u.r2 < 0 ? (Rect){0, 0, 0, 0} : u; }
static Rect clip_r(Sheet *s, Rect r) { Rect u = used(s); if (r.r2 > u.r2) r.r2 = u.r2; if (r.c2 > u.c2) r.c2 = u.c2; return r; } // 열 전체나 줄 전체는 값이 있는 데까지만 본다
static Colw *colw(Sheet *s, i32 c) { for (i32 i = 0; i < s->ncw; i++) if (c >= s->cw[i].a && c <= s->cw[i].b) return &s->cw[i]; return 0; }
static Colw *own_col(Sheet *s, i32 c) { // 열 하나만 따로 떼어 낸다
  Colw *w = colw(s, c), o = {c, c, 0, 0, 0}; if (w && w->a == c && w->b == c) return w; s->cw = grow(s->cw, (s->ncw + 3) * sizeof(Colw));
  if ((w = colw(s, c))) { Colw l = *w, r = *w; o = *w; o.a = o.b = c; *w = o; if (l.a < c) l.b = c - 1, s->cw[s->ncw++] = l; if (r.b > c) r.a = c + 1, s->cw[s->ncw++] = r; return w; } s->cw[s->ncw] = o; return &s->cw[s->ncw++];
}

// ---- 꾸밈 ----
static Style sty0(void) { Style t; memset(&t, 0, sizeof t); t.font = str16(u"맑은 고딕", 5); t.fmt = str8("General"); t.size = 11; t.ink = -1; t.fill = -1; for (int i = 0; i < 4; i++) t.line[i] = -1; t.locked = 1; return t; }
static int same_sty(const Style *a, const Style *b) { return str_eq(a->font, b->font) && str_eq(a->fmt, b->fmt) && a->size == b->size && a->ink == b->ink && a->fill == b->fill && !memcmp(a->line, b->line, 16) && !memcmp(&a->bold, &b->bold, (size_t)(&a->indent + 1 - &a->bold)); }
static u32 sty_add(Style t) { if (!g_nsty) { g_sty = grow(0, (g_csty = 64) * sizeof t); g_sty[0] = sty0(); g_nsty = 1; } for (u32 i = 0; i < g_nsty; i++) if (same_sty(&g_sty[i], &t)) return i; if (g_nsty == g_csty) g_sty = grow(g_sty, (g_csty *= 2) * sizeof t); g_sty[g_nsty] = t; return g_nsty++; }
static const char *fmt_no(int id) {
  static const char *const t[50] = {"General", "0", "0.00", "#,##0", "#,##0.00", "\"₩\"#,##0;-\"₩\"#,##0", "\"₩\"#,##0;[Red]-\"₩\"#,##0", "\"₩\"#,##0.00;-\"₩\"#,##0.00", "\"₩\"#,##0.00;[Red]-\"₩\"#,##0.00", "0%", "0.00%", "0.00E+00", "# ?/?", "# \?\?/\?\?", "yyyy-mm-dd", "dd-mmm-yy", "dd-mmm", "mmm-yy", "h:mm AM/PM", "h:mm:ss AM/PM", "h:mm", "h:mm:ss", "yyyy-mm-dd h:mm",
    [37] = "#,##0;-#,##0", "#,##0;[Red]-#,##0", "#,##0.00;-#,##0.00", "#,##0.00;[Red]-#,##0.00", "_-* #,##0_-;-* #,##0_-;_-* \"-\"_-;_-@_-", "_-\"₩\"* #,##0_-;-\"₩\"* #,##0_-;_-\"₩\"* \"-\"_-;_-@_-", "_-* #,##0.00_-;-* #,##0.00_-;_-* \"-\"??_-;_-@_-", "_-\"₩\"* #,##0.00_-;-\"₩\"* #,##0.00_-;_-\"₩\"* \"-\"??_-;_-@_-", "mm:ss", "[h]:mm:ss", "mm:ss.0", "##0.0E+0", "@"};
  if (id >= 0 && id < 50 && t[id]) return t[id]; if (id >= 27 && id <= 36) return "yyyy\"년\" mm\"월\" dd\"일\""; return "General";
}
static Str *u8str(const u8 *p, u32 n);
static Str *fmt_std(int id) { const char *s = fmt_no(id); return u8str((const u8 *)s, (u32)strlen(s)); }

// ---- XML ----
// 엑셀 파일에 나오는 만큼만 읽는다: 꼬리표, 속성, 그 사이의 글. 이름 공간의 앞말은 뗀다.
typedef struct { Blob b; u32 at; const u8 *tx, *tg, *ar; u32 tn, gn, an; u8 close, solo; } Xm; // tx: 이 꼬리표 앞의 글, tg: 이름, ar: 속성들
static int xnext(Xm *x) {
  const u8 *p = x->b.p; u32 n = x->b.n, i = x->at; x->tx = p + i; u32 from = i; while (i < n && p[i] != '<') i++; x->tn = i - from; if (i >= n) return 0;
  if (i + 8 < n && p[i + 1] == '!' && !memcmp(p + i, "<!--", 4)) { for (i += 4; i + 2 < n && memcmp(p + i, "-->", 3); i++); x->at = i + 3; x->gn = 0; x->close = 0; x->tg = p + i; x->an = 0; x->solo = 1; return 1; }
  if (i + 9 < n && p[i + 1] == '!' && !memcmp(p + i, "<![CDATA[", 9)) { u32 a = i + 9; for (i = a; i + 2 < n && memcmp(p + i, "]]>", 3); i++); x->tx = p + a; x->tn = i - a; x->at = i + 3; x->gn = 0; x->an = 0; x->solo = 1; x->close = 0; return 1; }
  i++; x->close = p[i] == '/'; if (x->close) i++; u32 a = i; while (i < n && p[i] != '>' && p[i] != ' ' && p[i] != '/' && p[i] != '\n' && p[i] != '\r' && p[i] != '\t') { if (p[i] == ':') a = i + 1; i++; } x->tg = p + a; x->gn = i - a; x->ar = p + i;
  u32 s = i; u8 q = 0; while (i < n && (q || p[i] != '>')) { if (q) { if (p[i] == q) q = 0; } else if (p[i] == '"' || p[i] == '\'') q = p[i]; i++; } x->solo = i > s && p[i - 1] == '/'; x->an = i - s; x->at = i < n ? i + 1 : n; return 1;
}
static int xis(Xm *x, const char *s) { const u8 *p = x->tg; u32 n = x->gn, i = 0; for (; i < n; i++) if (p[i] != (u8)s[i]) return 0; return !s[i]; } // 꼬리표마다 여러 번 불리므로 함수를 부르지 않는다
static Blob xattr(Xm *x, const char *k) { // 앞말을 적으면("r:id") 그대로, 아니면 앞말 없는 것만
  u32 n = (u32)strlen(k), i = 0; const u8 *p = x->ar; while (i < x->an) {
    while (i < x->an && (p[i] <= ' ' || p[i] == '/')) i++; u32 a = i; while (i < x->an && p[i] != '=' && p[i] > ' ') i++; u32 e = i; while (i < x->an && p[i] != '"' && p[i] != '\'') i++; if (i >= x->an) break; u8 q = p[i++]; u32 v = i; while (i < x->an && p[i] != q) i++;
    if (e - a == n && p[a] == (u8)k[0] && !memcmp(p + a, k, n)) return (Blob){p + v, i - v}; i++; }
  return (Blob){0};
}
static Str *u8str(const u8 *p, u32 n) {
  { u32 i = 0; while (i < n && p[i] < 128 && p[i] != '&' && p[i] != '_' && p[i] != '\r') i++; if (i == n) { Str *o = str_new(n); for (i = 0; i < n; i++) o->s[i] = p[i]; return o; } } // 바꿀 것이 없는 글이 대부분이다
  Buf b = {0}; for (u32 i = 0; i < n;) { u32 c = p[i++];
    if (c == '&') { u32 e = i; while (e < n && p[e] != ';' && e - i < 10) e++; if (e < n && p[e] == ';') { u32 k = e - i; const u8 *q = p + i; u32 v = 0; if (k == 2 && !memcmp(q, "lt", 2)) v = '<'; else if (k == 2 && !memcmp(q, "gt", 2)) v = '>'; else if (k == 3 && !memcmp(q, "amp", 3)) v = '&'; else if (k == 4 && !memcmp(q, "quot", 4)) v = '"'; else if (k == 4 && !memcmp(q, "apos", 4)) v = '\''; else if (*q == '#') v = q[1] == 'x' ? strtoul((const char *)q + 2, 0, 16) : strtoul((const char *)q + 1, 0, 10); if (v) { c = v; i = e + 1; if (c > 0xffff) { c -= 0x10000; put(&b, 0xd800 + (c >> 10)); c = 0xdc00 + (c & 1023); } put(&b, c); continue; } } put(&b, '&'); continue; }
    if (c == '_' && i + 5 < n && p[i] == 'x' && p[i + 5] == '_') { u32 v = 0, ok = 1; for (int k = 1; k < 5; k++) { u32 d = p[i + k], h = d - '0' < 10 ? d - '0' : (d | 32) - 'a' < 6 ? (d | 32) - 'a' + 10 : 99; if (h > 15) ok = 0; v = v * 16 + h; } if (ok) { put(&b, v); i += 6; continue; } } // 엑셀이 줄바꿈 따위를 적는 법
    if (c == '\r') { if (i < n && p[i] == '\n') continue; c = '\n'; }
    if (c >= 0xf0 && i + 2 < n) { c = (c & 7) << 18 | (p[i] & 63) << 12 | (p[i + 1] & 63) << 6 | (p[i + 2] & 63); i += 3; c -= 0x10000; put(&b, 0xd800 + (c >> 10 & 1023)); c = 0xdc00 + (c & 1023); } else if (c >= 0xe0 && i + 1 < n) c = (c & 15) << 12 | (p[i] & 63) << 6 | (p[i + 1] & 63), i += 2; else if (c >= 0xc0 && i < n) c = (c & 31) << 6 | (p[i++] & 63); put(&b, c); }
  return done(&b);
}
static Str *xstr(Blob b) { return b.p ? u8str(b.p, b.n) : a_empty; }
static double xnum(Blob b, double d) { char t[64]; if (!b.p || !b.n) return d; if (b.n < 9) { u32 v = 0, i = 0; while (i < b.n && b.p[i] - '0' < 10u) v = v * 10 + b.p[i++] - '0'; if (i == b.n) return v; } u32 n = b.n < 63 ? b.n : 63; memcpy(t, b.p, n); t[n] = 0; char *e; double v = strtod(t, &e); return e == t ? d : v; }
static int xbool(Blob b, int d) { return !b.p || !b.n ? d : b.p[0] == '1' || b.p[0] == 't' || (b.n == 2 && b.p[1] == 'n'); }
#define NUMA(k, d) xnum(xattr(&x, k), d)
static int beq(Blob b, const char *s) { u32 n = (u32)strlen(s); return b.p && b.n == n && !memcmp(b.p, s, n); }
/// "B12"를 줄과 열로. 읽은 글자 수, 아니면 0
static u32 a1(const u8 *p, u32 n, i32 *r, i32 *c) { u32 i = 0; i32 a = 0, b = 0; if (i < n && p[i] == '$') i++; u32 k = i; while (i < n && (u32)((p[i] | 32) - 'a') < 26 && i - k < 4) a = a * 26 + (p[i++] | 32) - 'a' + 1; if (i == k) return 0; if (i < n && p[i] == '$') i++; k = i; while (i < n && (u32)(p[i] - '0') < 10 && i - k < 8) b = b * 10 + p[i++] - '0'; if (i == k || !b) return 0; *r = b - 1; *c = a - 1; return i; }
static Rect xrect(Blob b) { Rect q = {0}; u32 k = a1(b.p, b.n, &q.r1, &q.c1); q.r2 = q.r1; q.c2 = q.c1; if (k && k + 1 < b.n && b.p[k] == ':') a1(b.p + k + 1, b.n - k - 1, &q.r2, &q.c2); return q; }

// ---- 새 파일(.xlsx, .xlsm) ----
typedef struct { Str *font; float size; i32 ink; u8 b, i, u, s; } Font_;
static i32 g_theme[12]; static i32 PAL[66];
static void pal0(void) { static const i32 t[56] = {0, 0xffffff, 0xff0000, 0xff00, 0xff, 0xffff00, 0xff00ff, 0xffff, 0x800000, 0x8000, 0x80, 0x808000, 0x800080, 0x8080, 0xc0c0c0, 0x808080, 0x9999ff, 0x993366, 0xffffcc, 0xccffff, 0x660066, 0xff8080, 0x66cc, 0xccccff, 0x80, 0xff00ff, 0xffff00, 0xffff, 0x800080, 0x800000, 0x8080, 0xff, 0xccff, 0xccffff, 0xccffcc, 0xffff99, 0x99ccff, 0xff99cc, 0xcc99ff, 0xffcc99, 0x3366ff, 0x33cccc, 0x99cc00, 0xffcc00, 0xff9900, 0xff6600, 0x666699, 0x969696, 0x3366, 0x339966, 0x3300, 0x333300, 0x993300, 0x993366, 0x333399, 0x333333}; for (int i = 0; i < 8; i++) PAL[i] = t[i]; for (int i = 0; i < 56; i++) PAL[i + 8] = t[i]; PAL[64] = 0; PAL[65] = 0xffffff; static const i32 th[12] = {0xffffff, 0, 0xe7e6e6, 0x44546a, 0x4472c4, 0xed7d31, 0xa5a5a5, 0xffc000, 0x5b9bd5, 0x70ad47, 0x563c1, 0x954f72}; memcpy(g_theme, th, sizeof th); }
static i32 tint(i32 c, double t) { // 테마 색을 밝게 또는 어둡게. 밝기만 바꾼다(HSL의 L)
  if (!t) return c; double v[3] = {(c >> 16) / 255.0, (c >> 8 & 255) / 255.0, (c & 255) / 255.0}, hi = fmax(v[0], fmax(v[1], v[2])), lo = fmin(v[0], fmin(v[1], v[2])), l = (hi + lo) / 2, d = hi - lo, s = d ? d / (1 - fabs(2 * l - 1)) : 0, h = 0;
  if (d) h = hi == v[0] ? fmod((v[1] - v[2]) / d + 6, 6) : hi == v[1] ? (v[2] - v[0]) / d + 2 : (v[0] - v[1]) / d + 4; l = t < 0 ? l * (1 + t) : l * (1 - t) + t; double C = (1 - fabs(2 * l - 1)) * s, X = C * (1 - fabs(fmod(h, 2) - 1)), m = l - C / 2; double o[6][3] = {{C, X, 0}, {X, C, 0}, {0, C, X}, {0, X, C}, {X, 0, C}, {C, 0, X}}; double *q = o[(int)h % 6]; i32 r = 0; for (int i = 0; i < 3; i++) r = r << 8 | (i32)((q[i] + m) * 255 + .5); return r;
}
static i32 xcolor(Xm *y) { Xm x = *y; Blob b = xattr(&x, "rgb"); double t = NUMA("tint", 0); if (b.n >= 6) { char h[9] = {0}; memcpy(h, b.p + b.n - 6, 6); return tint((i32)strtoul(h, 0, 16), t); } i32 k = (i32)NUMA("theme", -1); if (k >= 0 && k < 12) return tint(g_theme[k], t); k = (i32)NUMA("indexed", -1); if (k == 64) return -1; if (k >= 0 && k < 66) return PAL[k]; return -1; }
static const char *const EDGES[] = {"none", "thin", "medium", "dashed", "dotted", "thick", "double", "hair", "mediumDashed", "dashDot", "mediumDashDot", "dashDotDot", "mediumDashDotDot", "slantDashDot"};
static u32 *x_styles(Blob b, u32 *cnt) { // cellXfs의 차례 그대로 우리 꾸밈 번호로
  Xm x = {b}; Font_ *fo = 0; i32 nfo = 0; i32 *fi = 0, nfi = 0; Style *bo = 0; i32 nbo = 0; struct { i32 id; Str *s; } *nf = 0; i32 nnf = 0; u32 *out = 0; u32 n = 0; int in = 0, side = -1, solid = 0; Style cur; Obj *hold = arr(0); // hold: 읽는 동안 글을 쥐고 있는다
  enum { NO, FONTS, FILLS, EDGE, XFS, DXFS }; while (xnext(&x)) {
    if (x.close) { if (xis(&x, "fonts") || xis(&x, "fills") || xis(&x, "borders") || xis(&x, "dxfs")) in = NO; if (xis(&x, "cellXfs")) in = NO; if (in == XFS && xis(&x, "xf")) out[n - 1] = sty_add(cur); continue; }
    if (xis(&x, "fonts")) in = FONTS; else if (xis(&x, "fills")) in = FILLS; else if (xis(&x, "borders")) in = EDGE; else if (xis(&x, "cellXfs")) in = XFS; else if (xis(&x, "dxfs")) in = DXFS;
    else if (xis(&x, "numFmt") && in != DXFS) { nf = grow(nf, (nnf + 1) * sizeof *nf); nf[nnf].id = (i32)NUMA("numFmtId", 0); nf[nnf].s = xstr(xattr(&x, "formatCode")); push(hold, VS(nf[nnf].s)); nnf++; }
    else if (in == FONTS) { Font_ *f = fo + nfo - 1; if (xis(&x, "font")) { fo = grow(fo, (nfo + 1) * sizeof *fo); fo[nfo++] = (Font_){str8("Calibri"), 11, -1}; push(hold, VS(fo[nfo - 1].font)); } else if (!nfo) ; else if (xis(&x, "b")) f->b = xbool(xattr(&x, "val"), 1); else if (xis(&x, "i")) f->i = xbool(xattr(&x, "val"), 1); else if (xis(&x, "u")) f->u = !beq(xattr(&x, "val"), "none"); else if (xis(&x, "strike")) f->s = xbool(xattr(&x, "val"), 1); else if (xis(&x, "sz")) f->size = (float)NUMA("val", 11); else if (xis(&x, "color")) f->ink = xcolor(&x); else if (xis(&x, "name")) { f->font = xstr(xattr(&x, "val")); push(hold, VS(f->font)); } }
    else if (in == FILLS) { if (xis(&x, "fill")) { fi = grow(fi, (nfi + 1) * 4); fi[nfi++] = -1; solid = 0; } else if (xis(&x, "patternFill")) { Blob t = xattr(&x, "patternType"); solid = t.n && !beq(t, "none"); } else if (!nfi) ; else if (xis(&x, "fgColor") && solid) fi[nfi - 1] = xcolor(&x); else if (xis(&x, "bgColor") && solid && fi[nfi - 1] < 0) fi[nfi - 1] = xcolor(&x); else if (xis(&x, "color") && fi[nfi - 1] < 0) fi[nfi - 1] = xcolor(&x); }
    else if (in == EDGE) { static const char *const w[] = {"left", "right", "top", "bottom"}; if (xis(&x, "border")) { bo = grow(bo, (nbo + 1) * sizeof *bo); bo[nbo++] = sty0(); push(hold, VS(bo[nbo - 1].font)); side = -1; } else if (xis(&x, "color") && side >= 0 && nbo) bo[nbo - 1].line[side] = xcolor(&x); else if (nbo) { side = -1; for (int i = 0; i < 4; i++) if (xis(&x, w[i])) side = i; if (side >= 0) { Blob t = xattr(&x, "style"); for (int k = 0; k < LEN(EDGES); k++) if (beq(t, EDGES[k])) bo[nbo - 1].edge[side] = k; } } }
    else if (in == XFS) {
      if (xis(&x, "xf")) { cur = sty0(); i32 k = (i32)NUMA("fontId", 0); if (k >= 0 && k < nfo) cur.font = fo[k].font, cur.size = fo[k].size, cur.ink = fo[k].ink, cur.bold = fo[k].b, cur.ital = fo[k].i, cur.under = fo[k].u, cur.strike = fo[k].s; k = (i32)NUMA("fillId", 0); if (k >= 0 && k < nfi) cur.fill = fi[k]; k = (i32)NUMA("borderId", 0); if (k >= 0 && k < nbo) memcpy(cur.line, bo[k].line, 16), memcpy(cur.edge, bo[k].edge, 4);
        k = (i32)NUMA("numFmtId", 0); cur.fmt = 0; for (i32 i = 0; i < nnf; i++) if (nf[i].id == k) cur.fmt = nf[i].s; if (!cur.fmt) cur.fmt = fmt_std(k); out = grow(out, (n + 1) * 4); out[n++] = sty_add(cur); }
      else if (xis(&x, "alignment")) { Blob h = xattr(&x, "horizontal"), v = xattr(&x, "vertical"); cur.ha = beq(h, "left") ? 1 : beq(h, "center") ? 2 : beq(h, "right") ? 3 : beq(h, "centerContinuous") ? 2 : beq(h, "fill") ? 1 : beq(h, "justify") ? 1 : 0; cur.va = beq(v, "top") ? 1 : beq(v, "center") ? 2 : 0; cur.wrap = xbool(xattr(&x, "wrapText"), 0); cur.indent = (u8)NUMA("indent", 0); if (n) out[n - 1] = sty_add(cur); }
      else if (xis(&x, "protection")) { cur.locked = xbool(xattr(&x, "locked"), 1); if (n) out[n - 1] = sty_add(cur); } }
  }
  free(fo); free(fi); free(bo); free(nf); *cnt = n; return out;
}
static Str *x_rich(Xm *x, const char *end) { // <t>들을 이어 붙인다. 읽는 법을 적은 것(rPh)은 뺀다
  Buf b = {0}; int ph = 0; while (xnext(x)) { if (x->close && xis(x, end)) break; if (xis(x, "rPh")) { if (!x->solo) ph = !x->close; } else if (x->close && xis(x, "t") && !ph) { Str *s = u8str(x->tx, x->tn); putstr(&b, s); } } return done(&b);
}
static Str *f_shift(Str *s, i32 dr, i32 dc); // calc.h
static Fx *fx_new(Str *s) { Fx *f = more(sizeof *f); memset(f, 0, sizeof *f); f->s = s; return f; }
static void x_sheet(Blob b, Sheet *s, Obj *sst, u32 *xf, u32 nxf) {
  Xm x = {b}; i32 r = -1, c = -1; Obj *shared = arr(0); i32 *sat = 0; Cell *cur = 0; Blob ty = {0}; u32 st = 0;
  while (xnext(&x)) {
    if (x.close) { if (cur && xis(&x, "v")) { V v = EMPTY; if (beq(ty, "s")) { u32 k = (u32)xnum((Blob){x.tx, x.tn}, 0); v = k < sst->len ? sst->el[k] : EMPTY; } else if (beq(ty, "b")) v = BOOL(x.tn && x.tx[0] == '1'); else if (beq(ty, "e")) v = err_val(u8str(x.tx, x.tn)); else if (beq(ty, "str") || beq(ty, "d")) v = VS(u8str(x.tx, x.tn)); else if (x.tn) v = DBL(xnum((Blob){x.tx, x.tn}, 0)); cur->v = v; } else if (cur && xis(&x, "f") && x.tn) { Str *t = u8str(x.tx, x.tn); if (!cur->f) cur->f = fx_new(t); else cur->f->s = t; } else if (xis(&x, "c")) cur = 0; continue; }
    if (xis(&x, "c")) { Blob a = xattr(&x, "r"); if (!a.n || !a1(a.p, a.n, &r, &c)) c++; if (r < 0 || r >= ROWS || c < 0 || c >= COLS) { cur = 0; continue; } ty = xattr(&x, "t"); st = (u32)NUMA("s", 0); cur = cell_(s, r, c); cur->st = st < nxf ? xf[st] : 0; if (x.solo) cur = 0; }
    else if (xis(&x, "is") && cur) cur->v = VS(x_rich(&x, "is"));
    else if (xis(&x, "f") && cur) { Blob t = xattr(&x, "t"); if (beq(t, "shared")) { u32 k = (u32)NUMA("si", 0); if (k < 100000) { if (x.solo || (x.at < x.b.n && x.b.p[x.at] == '<')) { if (k < shared->len && is_str(shared->el[k])) cur->f = fx_new(f_shift(S(shared->el[k]), r - sat[k * 2], c - sat[k * 2 + 1])); } else { u32 e = x.at; while (e < x.b.n && x.b.p[e] != '<') e++; while (shared->len <= k) push(shared, UNDEF); sat = grow(sat, (shared->len + 1) * 8); sat[k * 2] = r; sat[k * 2 + 1] = c; shared->el[k] = VS(u8str(x.b.p + x.at, e - x.at)); } } } else if (beq(t, "array")) { cur->f = fx_new(a_empty); cur->f->arr = 1; } }
    else if (xis(&x, "row")) { i32 k = (i32)NUMA("r", r + 2) - 1; if (k < 0 || k >= ROWS) continue; r = k; c = -1; double h = NUMA("ht", 0); int hid = xbool(xattr(&x, "hidden"), 0); if (h || hid) { Row *w = row_of(s, r, 1); w->h = (float)h; w->hid = hid; } }
    else if (xis(&x, "col")) { i32 a = (i32)NUMA("min", 1) - 1, e = (i32)NUMA("max", 1) - 1; u32 q = (u32)NUMA("style", 0); if (a < 0 || e < a) continue; s->cw = grow(s->cw, (s->ncw + 1) * sizeof(Colw)); s->cw[s->ncw++] = (Colw){a, e, (float)NUMA("width", 0), xbool(xattr(&x, "hidden"), 0), q < nxf ? xf[q] : 0}; }
    else if (xis(&x, "sheetFormatPr")) { s->defw = (float)NUMA("defaultColWidth", 0); s->defh = (float)NUMA("defaultRowHeight", 0); }
    else if (xis(&x, "sheetPr")) { Blob k = xattr(&x, "codeName"); if (k.n) s->code = xstr(k); } else if (xis(&x, "tabColor")) s->tab = xcolor(&x);
    else if (xis(&x, "sheetView")) { s->nogrid = !xbool(xattr(&x, "showGridLines"), 1); Blob t = xattr(&x, "topLeftCell"); if (t.n) a1(t.p, t.n, &s->top, &s->left); }
    else if (xis(&x, "pane") && beq(xattr(&x, "state"), "frozen")) { s->fr = (i32)NUMA("ySplit", 0) + s->top; s->fc = (i32)NUMA("xSplit", 0) + s->left; Blob t = xattr(&x, "topLeftCell"); if (t.n) a1(t.p, t.n, &s->top, &s->left); }
    else if (xis(&x, "selection")) { Blob t = xattr(&x, "activeCell"), q = xattr(&x, "sqref"); if (t.n) a1(t.p, t.n, &s->ar, &s->ac); if (q.n) { u32 e = 0; while (e < q.n && q.p[e] != ' ') e++; s->sel = xrect((Blob){q.p, e}); } }
    else if (xis(&x, "mergeCell")) { s->mg = grow(s->mg, (s->nmg + 1) * sizeof(Rect)); s->mg[s->nmg++] = xrect(xattr(&x, "ref")); }
    else if (xis(&x, "sheetProtection")) s->prot = xbool(xattr(&x, "sheet"), 1);
  }
  free(sat);
}
/// zip 안의 이름으로 정확히 찾는다. unzip은 이름의 끝만 견주므로 sheet1.xml과 otherSheet1.xml을 가르려면 앞까지 적는다
static Blob part_x(Blob z, Str *s) { char t[300]; u32 n = s->len < 299 ? s->len : 299; for (u32 i = 0; i < n; i++) t[i] = (char)chars(s)[i]; t[n] = 0; return unzip(z, t); }
static Str *rel_path(const char *dir, Str *t) { u16 *c = chars(t); u32 n = t->len; if (n && c[0] == '/') return str16(c + 1, n - 1); char d[200]; strcpy(d, dir); while (n > 3 && c[0] == '.' && c[1] == '.' && c[2] == '/') { c += 3; n -= 3; u32 k = (u32)strlen(d); if (k) k--; while (k && d[k - 1] != '/') k--; d[k] = 0; } return cat(str8(d), str16(c, n)); }
static Str *rel_of(Blob rels, Blob id, const char *dir) { Xm x = {rels}; while (xnext(&x)) if (xis(&x, "Relationship")) { Blob k = xattr(&x, "Id"); if (k.n == id.n && !memcmp(k.p, id.p, k.n)) return rel_path(dir, xstr(xattr(&x, "Target"))); } return 0; }
static Str *rels_name(Str *p) { u16 *c = chars(p); u32 k = p->len; while (k && c[k - 1] != '/') k--; return cat(cat(str16(c, k), str8("_rels/")), cat(str16(c + k, p->len - k), str8(".rels"))); }
static Sheet *sheet_new(Book *b, Str *name, i32 at) { Sheet *s = more(sizeof *s); memset(s, 0, sizeof *s); s->name = name; s->code = a_empty; s->bk = b; s->tab = -1; b->s = grow(b->s, (b->n + 1) * sizeof *b->s); if (at < 0 || at > b->n) at = b->n; memmove(b->s + at + 1, b->s + at, (b->n - at) * sizeof *b->s); b->s[at] = s; b->n++; g_touch++; return s; }
static Book *book_new(void) { Book *b = more(sizeof *b); memset(b, 0, sizeof *b); b->name = b->path = b->full = b->code = a_empty; b->saved = 1; if (!g_nsty) sty_add(sty0()); if (!PAL[1]) pal0(); g_books = grow(g_books, (g_nbook + 1) * sizeof *g_books); g_books[g_nbook++] = b; return b; }
static void x_shapes(Blob z, Sheet *s, Str *path);
static void x_tables(Blob z, Sheet *s, Str *path) {
  Blob sr = part_x(z, rels_name(path)); if (!sr.n) return; Xm x = {sr}; while (xnext(&x)) if (xis(&x, "Relationship")) {
    Blob ty = xattr(&x, "Type"); if (ty.n < 6 || memcmp(ty.p + ty.n - 6, "/table", 6)) continue; Blob d = part_x(z, rel_path("xl/worksheets/", xstr(xattr(&x, "Target")))); if (!d.n) continue;
    Book *b = s->bk; b->tb = grow(b->tb, (b->ntb + 1) * sizeof(Tab)); Tab *t = &b->tb[b->ntb++]; memset(t, 0, sizeof *t); t->s = s; t->name = a_empty; Xm y = {d};
    while (xnext(&y)) { if (y.close) continue; if (xis(&y, "table") && !t->name->len) { Xm x = y; t->r = xrect(xattr(&y, "ref")); t->hdr = NUMA("headerRowCount", 1) != 0; t->tot = NUMA("totalsRowCount", 0) != 0; t->name = xstr(xattr(&y, "displayName")); } else if (xis(&y, "tableColumn")) { t->col = grow(t->col, (t->n + 1) * sizeof(Str *)); t->col[t->n++] = a_empty; t->col[t->n - 1] = xstr(xattr(&y, "name")); } } } }
static int x_book(Blob z, Book *b) {
  Blob wb = unzip(z, "xl/workbook.xml"), rels = unzip(z, "xl/_rels/workbook.xml.rels"); if (!wb.n) return 0;
  Blob th = unzip(z, "theme/theme1.xml"); if (th.n) { Xm x = {th}; int k = -1; static const char *const w[] = {"lt1", "dk1", "lt2", "dk2", "accent1", "accent2", "accent3", "accent4", "accent5", "accent6", "hlink", "folHlink"}; while (xnext(&x)) { if (x.close) { if (xis(&x, "clrScheme")) break; continue; } for (int i = 0; i < 12; i++) if (xis(&x, w[i])) k = i; if (k < 0) continue; Blob v = xis(&x, "srgbClr") ? xattr(&x, "val") : xis(&x, "sysClr") ? xattr(&x, "lastClr") : (Blob){0}; if (v.n == 6) { char h[7] = {0}; memcpy(h, v.p, 6); g_theme[k] = (i32)strtoul(h, 0, 16); } } }
  u32 nxf = 0; u32 *xf = x_styles(unzip(z, "xl/styles.xml"), &nxf); Obj *sst = arr(0); Blob ss = unzip(z, "xl/sharedStrings.xml"); if (ss.n) { Xm x = {ss}; while (xnext(&x)) if (!x.close && xis(&x, "si")) push(sst, x.solo ? VS(a_empty) : VS(x_rich(&x, "si"))); }
  Xm x = {wb}; i32 act = 0; while (xnext(&x)) {
    if (x.close) { if (xis(&x, "definedName") && b->nnm) b->nm[b->nnm - 1].s = u8str(x.tx, x.tn); continue; }
    if (xis(&x, "workbookPr")) { b->d1904 = xbool(xattr(&x, "date1904"), 0); b->code = xstr(xattr(&x, "codeName")); } else if (xis(&x, "workbookView")) act = (i32)NUMA("activeTab", 0);
    else if (xis(&x, "sheet")) {
      Sheet *s = sheet_new(b, xstr(xattr(&x, "name")), -1); Blob t = xattr(&x, "state"); s->hid = beq(t, "hidden") ? 1 : beq(t, "veryHidden") ? 2 : 0; Blob id = xattr(&x, "r:id"); if (!id.n) { u32 i = 0; for (; i + 3 < x.an; i++) if (!memcmp(x.ar + i, ":id=", 4)) { id = (Blob){x.ar + i + 5, 0}; while (id.p + id.n < x.ar + x.an && id.p[id.n] != id.p[-1]) id.n++; break; } }
      Str *p = rel_of(rels, id, "xl/"); if (p) { x_sheet(part_x(z, p), s, sst, xf, nxf); x_shapes(z, s, p); x_tables(z, s, p); } }
    else if (xis(&x, "definedName")) { b->nm = grow(b->nm, (b->nnm + 1) * sizeof(Name)); i32 k = (i32)NUMA("localSheetId", -1); b->nm[b->nnm] = (Name){xstr(xattr(&x, "name")), a_empty, 0, xbool(xattr(&x, "hidden"), 0)}; b->nm[b->nnm++].in = (Sheet *)(intptr_t)(k + 1); }
  }
  for (i32 i = 0; i < b->nnm; i++) { i32 k = (i32)(intptr_t)b->nm[i].in; b->nm[i].in = k > 0 && k <= b->n ? b->s[k - 1] : 0; }
  b->act = act >= 0 && act < b->n ? act : 0; free(xf); return b->n > 0;
}
