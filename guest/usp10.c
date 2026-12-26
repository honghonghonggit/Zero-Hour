// 글을 문자 체계별 조각으로 나누고, 글자를 글꼴 속 번호로 바꿔 자리를 잡는 도구(Uniscribe).
// 여러 나라 글을 다루는 옛 프로그램(Qt 3, 웹 브라우저, 편집기)은 글자 폭 하나를 잴 때도 이것을 거친다.
// 아랍어처럼 앞뒤에 따라 모양이 바뀌는 글은 순서만 맞추고 모양은 잇지 않는다. 가짜 PC의 글꼴에 그런 모양이 없기 때문이다.
#include "guikern.h"
#include "gdi.h"
#define COUNT(a) (int)(sizeof(a) / sizeof *(a))
#include "usp_table.h"
// from gdi32.dll
u32 K GetGlyphIndicesW(u32, const wch *, int, u16 *, u32);
int K GetCharABCWidthsI(u32, u32, u32, const u16 *, void *);
int K GetCharABCWidthsW(u32, u32, u32, void *);
int K GetTextMetricsW(u32, void *);
u32 K GetCurrentObject(u32, u32);
int K GetObjectW(u32, int, void *);
int K ExtTextOutW(u32, int, int, u32, const Rect *, const wch *, u32, const int *);
u32 K SetBkColor(u32, u32);
u32 K SetTextColor(u32, u32);
int K SetBkMode(u32, int);
u32 K GetTextAlign(u32);
int K GetCurrentPositionEx(u32, Pt *);
int K MoveToEx(u32, int, int, Pt *);
int K SaveDC(u32);
int K RestoreDC(u32, int);
int K IntersectClipRect(u32, int, int, int, int);
// from user32.dll
u32 K GetSysColor(int);

typedef struct { u16 kind : 10, rtl : 1, layout : 1, before : 1, after : 1, logical : 1, plain : 1; u16 level : 5, forced : 1, noswap : 1, shape : 1, digits : 1, nolig : 1, zwg : 1, more : 5; } Sa;
typedef struct { int at; Sa a; } Item;
typedef struct { int a; u32 b; int c; } Abc;
typedef struct { int du, dv; } Off;
#define ODD 0x80070057u
#define FULL 0x8007000eu
#define PENDING 0x8000000au
#define NONE 0xffff
enum { DIGIT = 3, CONTROL = 4, MARK = 44 }; // KIND의 번호 가운데 따로 다루는 것

static int kind_of(wch c) { int lo = 0, hi = COUNT(KIND); while (hi - lo > 1) { int m = (lo + hi) / 2; if (KIND[m] >> 8 <= c) lo = m; else hi = m; } return KIND[lo] & 255; }
static int complex_kind(int k) { return PROPS[k][0] >> 17 & 1; }
static int script_rtl(int k) { return k == 6 || k == 8 || k == 9 || k == 11 || k == 65; }
static int in_set(wch c, const wch *s) { while (*s && *s != c) s++; return *s != 0; }
static int blank(wch c) { return c == ' ' || c == 0x3000 || (c >= 0x2000 && c <= 0x200a && c != 0x2007) || (c >= 9 && c <= 13) || c == 0x2028 || c == 0x2029; }

// ---- 글의 방향 (유니코드 양방향 규칙에서 방향 기호를 뺀 것) ----
enum { L, R, AL, EN, AN, ES, ET, CS, NSM, B, S, WS, ON };
static u8 side_of(wch c, int k) {
  if (c == '\n' || c == '\r' || c == 0x2029) return B;
  if (c == '\t' || c == 11) return S;
  if (blank(c)) return WS;
  if (c >= '0' && c <= '9' || c >= 0x6f0 && c <= 0x6f9) return EN;
  if (k == 7) return AN;
  if (c == '+' || c == '-') return ES;
  if (c == '#' || c == '$' || c == '%' || c >= 0xa2 && c <= 0xa5 || c == 0xb0 || c == 0xb1 || c >= 0x20a0 && c < 0x20d0) return ET;
  if (c == ',' || c == '.' || c == '/' || c == ':' || c == 0xa0) return CS;
  if (k == MARK || c >= 0x591 && c < 0x5be || c >= 0x64b && c < 0x660) return NSM;
  if (k == 8 || k == 65) return R;
  if (script_rtl(k)) return AL;
  if (c >= 0x2010 && c < 0x2071 || c >= 0x2190 && c < 0x2800 || c >= 0x2900 && c < 0x2c00 || c >= 0x3001 && c < 0x3005 || c >= 0x3008 && c < 0x3021) return ON;
  u16 t; GetStringTypeW(1, &c, 1, &t);
  return t & 0x100 ? L : ON;
}
/** 괄호는 짝끼리 같은 방향이 된다. 안에 문단과 같은 방향의 글이 있거나, 앞에서 이어지는 방향이 문단과 같으면 문단을 따른다 */
static void brackets(const wch *s, int n, int base, u8 *t) {
  static const wch open[] = L"([{<\x300c\x300e\x3010", shut[] = L")]}>\x300d\x300f\x3011"; int own = base & 1 ? R : L;
  for (int i = 0; i < n; i++) {
    int k = 0; while (open[k] && open[k] != s[i]) k++;
    if (!open[k] || k == 3 || t[i] != ON) continue;
    int deep = 0, e = i, in = 0, before = own;
    for (; e < n; e++) { if (s[e] == open[k]) deep++; if (s[e] == shut[k] && !--deep) break; }
    if (e == n) continue;
    for (int j = i + 1; j < e; j++) if (t[j] <= AN) in |= (t[j] == L ? L : R) == own ? 1 : 2;
    if (!in) continue;
    for (int j = i - 1; j >= 0; j--) if (t[j] <= AN) { before = t[j] == L ? L : R; break; }
    t[i] = t[e] = in & 1 ? own : before;
  }
}
/** kind에는 규칙을 다 적용한 뒤의 성질을 남긴다. 영어 속의 수와 히브리어 속의 수를 가르는 데 쓴다 */
static void levels(const wch *s, int n, int base, u8 *lv, u8 *kind) {
  u8 *t = alloc(2 * n + 1), *was = t + n; int sor = base & 1 ? R : L;
  for (int i = 0; i < n; i++) t[i] = was[i] = side_of(s[i], kind_of(s[i]));
  for (int i = 0, last = sor; i < n; i++) { if (t[i] == NSM) t[i] = i ? t[i - 1] : sor; if (t[i] == EN && last == AL) t[i] = AN; if (t[i] <= AL) last = t[i]; if (t[i] == B || t[i] == S) last = sor; }
  for (int i = 0; i < n; i++) if (t[i] == AL) t[i] = R;
  for (int i = 1; i + 1 < n; i++) if (t[i - 1] == t[i + 1] && (t[i] == CS && (t[i - 1] == EN || t[i - 1] == AN) || t[i] == ES && t[i - 1] == EN)) t[i] = t[i - 1];
  for (int i = 0; i < n; i++) if (t[i] == ET) { int e = i; while (e < n && t[e] == ET) e++; int v = i && t[i - 1] == EN || e < n && t[e] == EN ? EN : ON; while (i < e) t[i++] = v; i--; }
  for (int i = 0, last = sor; i < n; i++) { if (t[i] >= ES && t[i] <= CS) t[i] = ON; if (t[i] == EN && last == L) t[i] = L; if (t[i] <= R) last = t[i]; if (t[i] == B || t[i] == S) last = sor; }
  brackets(s, n, base, t); memcpy(kind, t, n);
  // 방향이 없는 글자들은 양쪽이 같으면 그 방향, 다르면 문단의 방향을 따른다
  for (int i = 0; i < n; i++) if (t[i] >= B) {
    int e = i; while (e < n && t[e] >= B) e++;
    int a = i ? t[i - 1] : sor, z = e < n ? t[e] : sor;
    if (a != L) a = R; if (z != L) z = R;
    for (; i < e; i++) t[i] = a == z ? a : sor; i--;
  }
  for (int i = 0; i < n; i++) lv[i] = base & 1 ? (t[i] == R ? base : base + 1) : t[i] == L ? base : t[i] == R ? base + 1 : base + 2;
  for (int i = n - 1, end = 1; i >= 0; i--) { if (was[i] == B || was[i] == S) lv[i] = base, end = 1; else if (was[i] == WS && end) lv[i] = base; else end = 0; }
  release(t);
}

static int weak(wch c) { u8 t = side_of(c, 5); return t >= ES && t <= CS; }

// ---- 조각 나누기 ----
u32 API ScriptItemizeOpenType(const wch *s, int n, int cap, const u32 *ctl, const Sa *st, Item *out, u32 *tag, int *count) {
  const u16 *state = (const u16 *)st;
  if (!s || !n || !out || !count) return ODD;
  if (cap < 2) return ODD;
  *count = 0;
  int base = state ? *state & 31 : 0, forced = state && *state >> 5 & 1, mixed = 0, made = 0;
  u8 *lv = NULL, *bd = NULL;
  if (ctl && state) {
    for (int i = 0; i < n && !mixed; i++) mixed = script_rtl(kind_of(s[i])) || kind_of(s[i]) == 7;
    if (mixed || base) { lv = alloc(2 * n); bd = lv + n; if (forced) memset(lv, base, n); else levels(s, n, base, lv, bd); }
  }
  int *k = alloc(4 * n);
  for (int i = 0; i < n; i++) k[i] = kind_of(s[i]);
  for (int i = 0; i < n; i++) {
    // 빈칸은 앞 조각에 붙는다. 앞과 방향이 다르면 뒤 조각의 것이다
    if (s[i] == ' ' && i && (!lv || lv[i] == lv[i - 1]) && k[i - 1] != CONTROL) k[i] = k[i - 1];
    else if (s[i] == ' ') { int e = i; while (e < n && s[e] == ' ') e++; if (e < n && k[e] != CONTROL && (!lv || lv[e] == lv[i])) k[i] = k[e]; }
    else if (k[i] == MARK && i) k[i] = k[i - 1]; // 덧붙는 부호는 앞 글자와 한 몸이다
    // 오른쪽에서 왼쪽으로 쓰는 글 속의 12:30은 통째로 수다
    if (lv && i && i + 1 < n && (s[i] == ':' || s[i] == ',' || s[i] == '.' || s[i] == '/') && k[i - 1] == DIGIT && kind_of(s[i + 1]) == DIGIT) k[i] = DIGIT;
  }
  for (int i = 0; i < n; i++) {
    int l = lv ? lv[i] : k[i] == 7 ? 2 : script_rtl(k[i]) ? 1 : base;
    int cut = bd && i && s[i] != ' ' && (k[i] == 5) && weak(s[i]) != weak(s[i - 1]); // 수식 부호와 여느 부호는 방향을 정하는 힘이 달라 따로 나눈다
    if (i && k[i] == k[i - 1] && k[i] != CONTROL && out[made - 1].a.level == l && !cut) continue;
    if (made + 1 >= cap) { release(k); release(lv); return FULL; }
    memset(out + made, 0, sizeof *out);
    out[made].at = i; out[made].a.kind = k[i]; out[made].a.level = l;
    out[made].a.rtl = l & 1; out[made].a.layout = l & 1 || (l && (k[i] == 7 || k[i] == DIGIT && bd && (bd[i] == EN || bd[i] == AN)));
    if (state) out[made].a.forced = forced, out[made].a.digits = *state >> 8 & 1, out[made].a.zwg = *state >> 10 & 1;
    if (tag) tag[made] = k[i] == 1 ? 0x6e74616c : 0; // 'latn'
    made++;
  }
  memset(out + made, 0, sizeof *out); out[made].at = n; *count = made;
  release(k); release(lv);
  return 0;
}
u32 API ScriptItemize(const wch *s, int n, int cap, const u32 *ctl, const Sa *st, Item *out, int *count) { return ScriptItemizeOpenType(s, n, cap, ctl, st, out, NULL, count); }
u32 API ScriptGetProperties(const u32 ***p, int *n) { static const u32 *list[COUNT(PROPS)]; if (!p && !n) return ODD; for (int i = 0; i < COUNT(PROPS); i++) list[i] = PROPS[i]; if (p) *p = list; if (n) *n = COUNT(PROPS); return 0; }
// 0은 "그렇다"이다. 4는 복잡하지 않은 글도 치라는 뜻이다
u32 API ScriptIsComplex(const wch *s, int n, u32 f) { for (int i = 0; i < n; i++) if (f & 2 && s[i] >= '0' && s[i] <= '9' || f & (complex_kind(kind_of(s[i])) ? 1 : 4)) return 0; return 1; }
/** 조각들을 화면에 놓을 순서로 바꾼다. 가장 깊은 방향부터 그 구간을 통째로 뒤집는다 */
u32 API ScriptLayout(int n, const u8 *lv, int *v2l, int *l2v) {
  if (!lv || (!v2l && !l2v)) return ODD;
  int *o = alloc(4 * n + 4), top = 0;
  for (int i = 0; i < n; i++) { o[i] = i; if (lv[i] > top) top = lv[i]; }
  for (; top > 0; top--) for (int i = 0; i < n; i++) if (lv[o[i]] >= top) { int e = i; while (e < n && lv[o[e]] >= top) e++; for (int a = i, b = e - 1; a < b; a++, b--) { int t = o[a]; o[a] = o[b]; o[b] = t; } i = e; }
  for (int i = 0; i < n; i++) { if (v2l) v2l[i] = o[i]; if (l2v) l2v[o[i]] = i; }
  release(o); return 0;
}

// ---- 글꼴의 기억. 프로그램은 같은 글꼴로 같은 글자를 수없이 묻고, 두 번째부터는 DC 없이도 묻는다 ----
typedef struct Cache { int tm[15]; u8 font[92]; u16 *index[256]; Abc *wide[256]; } Cache;
static int open_cache(u32 dc, Cache **p, Cache **out) {
  if (!p) return ODD;
  if (*p) { *out = *p; return 0; }
  if (!dc) return PENDING;
  Cache *c = alloc(sizeof *c);
  if (!GetTextMetricsW(dc, c->tm)) { release(c); return ODD; }
  GetObjectW(GetCurrentObject(dc, 6), 92, c->font);
  *out = *p = c; return 0;
}
u32 API ScriptFreeCache(Cache **p) { if (p && *p) { Cache *c = *p; for (int i = 0; i < 256; i++) release(c->index[i]), release(c->wide[i]); release(c); *p = NULL; } return 0; }
u32 API ScriptCacheGetHeight(u32 dc, Cache **p, int *h) { Cache *c; if (!h) return ODD; u32 r = open_cache(dc, p, &c); if (!r) *h = c->tm[0]; return r; }
/** 글자 256개를 한꺼번에 물어 둔다 */
static int index_of(u32 dc, Cache *c, wch w, u16 *g) {
  if (!c->index[w >> 8]) { if (!dc) return 0; wch s[256]; for (int i = 0; i < 256; i++) s[i] = (w & 0xff00) | i; u16 *t = alloc(512); GetGlyphIndicesW(dc, s, 256, t, 0); c->index[w >> 8] = t; }
  *g = c->index[w >> 8][w & 255]; return 1;
}
static int wide_of(u32 dc, Cache *c, u16 g, Abc *o) {
  if (!c->wide[g >> 8]) c->wide[g >> 8] = alloc(256 * sizeof(Abc));
  Abc *a = c->wide[g >> 8] + (g & 255);
  if (!(a->a | a->b | a->c)) { if (!dc) return 0; GetCharABCWidthsI(dc, 0, 1, &g, a); }
  *o = *a; return 1;
}
u32 API ScriptGetCMap(u32 dc, Cache **p, const wch *s, int n, u32 f, u16 *g) {
  Cache *c; u32 r = open_cache(dc, p, &c); if (r) return r;
  for (int i = 0; i < n; i++) { if (!index_of(dc, c, s[i], g + i)) return PENDING; if (!g[i]) r = 1; }
  return r;
}
u32 API ScriptGetGlyphABCWidth(u32 dc, Cache **p, u16 g, Abc *o) { Cache *c; if (!o) return ODD; u32 r = open_cache(dc, p, &c); return r ? r : wide_of(dc, c, g, o) ? 0 : PENDING; }
u32 API ScriptGetFontProperties(u32 dc, Cache **p, u16 *o) {
  Cache *c; if (!o) return ODD; u32 r = open_cache(dc, p, &c); if (r) return r;
  if (*(int *)o != 16) return ODD;
  u16 blank_ = 0; if (!index_of(dc, c, ' ', &blank_)) return PENDING;
  o[2] = blank_; o[3] = 0; o[4] = NONE; o[5] = NONE; *(int *)(o + 6) = 1;
  return 0;
}

// ---- 글자를 번호로, 번호를 자리로 ----
#define JUST_CHAR 2
#define JUST_BLANK 4
static int marks(wch c) { int k = kind_of(c); return k == MARK || c >= 0x591 && c < 0x5be || c >= 0x64b && c < 0x660; }
static int hidden(wch c) { return c >= 0x200b && c <= 0x200f || c >= 0x202a && c <= 0x202e || c == 0xfeff; }
u32 API ScriptShape(u32 dc, Cache **p, const wch *s, int n, int cap, Sa *a, u16 *g, u16 *cl, u16 *va, int *count) {
  if (!va || !count) return ODD;
  *count = n; if (n > cap) return FULL;
  Cache *c; u32 r = open_cache(dc, p, &c); if (r) return r;
  int back = a && a->rtl && !a->logical, k = a ? a->kind : 0;
  for (int i = 0; i < n; i++) {
    int at = back ? n - 1 - i : i; wch w = s[i];
    // 괄호는 읽는 방향을 따라 뒤집힌다
    if (a && a->rtl && !a->noswap) { static const wch pair[] = L"()[]{}<>\xab\xbb"; for (int j = 0; j < 10; j++) if (w == pair[j]) { w = pair[j ^ 1]; break; } }
    if (!a || !a->plain) { if (!index_of(dc, c, k == CONTROL || hidden(w) ? ' ' : w, g + at)) return PENDING; } else g[at] = w;
    if (cl) cl[i] = at;
    va[at] = 16 | (blank(w) ? JUST_BLANK : k == 6 ? 0 : JUST_CHAR) | (k == CONTROL || hidden(w) ? 64 : 0);
  }
  return 0;
}
u32 API ScriptShapeOpenType(u32 dc, Cache **p, Sa *a, u32 script, u32 lang, int *rc, void **rp, int ranges, const wch *s, int n, int cap, u16 *cl, u16 *cp, u16 *g, u32 *gp, int *count) {
  u16 *va = alloc(2 * cap + 2); u32 r = ScriptShape(dc, p, s, n, cap, a, g, cl, va, count);
  if (!r) for (int i = 0; i < n; i++) { if (cp) cp[i] = 0; if (gp) gp[i] = va[i]; }
  release(va); return r;
}
u32 API ScriptPlace(u32 dc, Cache **p, const u16 *g, int n, const u16 *va, Sa *a, int *adv, Off *off, Abc *all) {
  if (!va) return ODD;
  if (a && a->plain && !dc) return PENDING;
  Cache *c; u32 r = open_cache(dc, p, &c); if (r) return r;
  Abc sum = {0}, t;
  for (int i = 0; i < n; i++) {
    if (a && a->plain) GetCharABCWidthsW(dc, g[i], g[i], &t); else if (!wide_of(dc, c, g[i], &t)) return PENDING;
    if (va[i] & 64) t = (Abc){0};
    int w = t.a + (int)t.b + t.c;
    if (adv) adv[i] = w; if (off) off[i] = (Off){0};
    if (!i) sum.a = t.a; if (i == n - 1) sum.c = t.c; sum.b += w;
  }
  sum.b -= sum.a + sum.c; if (all) *all = sum;
  return 0;
}
u32 API ScriptPlaceOpenType(u32 dc, Cache **p, Sa *a, u32 script, u32 lang, int *rc, void **rp, int ranges, const wch *s, u16 *cl, u16 *cp, int chars, const u16 *g, const u32 *gp, int n, int *adv, Off *off, Abc *all) {
  u16 *va = alloc(2 * n + 2); for (int i = 0; i < n; i++) va[i] = gp ? gp[i] : 16; u32 r = ScriptPlace(dc, p, g, n, va, a, adv, off, all); release(va); return r;
}
u32 API ScriptTextOut(u32 dc, Cache **p, int x, int y, u32 opt, const Rect *rc, const Sa *a, const wch *s, int sn, const u16 *g, int n, const int *adv, const int *just, const Off *off) {
  if (!dc || !p) return ODD; if (!adv || !a || !g) return ODD;
  u32 how = (opt & 6) | (a->plain ? 0 : 16);
  const int *w = just ? just : adv;
  int turn = a->rtl && a->logical, moved = 0, sum = 0, ok = 1;
  for (int i = 0; off && i < n; i++) moved |= off[i].du | off[i].dv;
  if (!turn && !moved) return ExtTextOutW(dc, x, y, how, rc, g, n, w) ? 0 : 0x80004005;
  if (opt & 2 && rc) ExtTextOutW(dc, x, y, how, rc, g, 0, NULL);
  for (int j = 0; j < n; j++) { int i = turn ? n - 1 - j : j; ok &= ExtTextOutW(dc, x + sum + (off ? off[i].du : 0), y - (off ? off[i].dv : 0), how & ~2, rc, g + i, 1, w + i); sum += w[i]; }
  return ok ? 0 : 0x80004005;
}
/** 줄을 길이에 맞춘다. 빈칸이 있으면 빈칸만, 없으면 글자 사이를 고르게 늘린다 */
u32 API ScriptJustify(const u16 *va, const int *adv, int n, int dx, int kashida, int *out) {
  int best = 0, k = 0;
  for (int i = 0; i < n; i++) { out[i] = adv[i]; int j = va[i] & 15; if (j > best && i < n - 1) best = j; }
  if (!best || !dx) return 0;
  for (int i = 0; i < n - 1; i++) k += (va[i] & 15) == best;
  for (int i = 0, m = 0; i < n - 1; i++) if ((va[i] & 15) == best) { int part = dx * (m + 1) / k - dx * m / k; m++; out[i] = MAX(0, adv[i] + part); }
  return 0;
}

// ---- 줄을 바꿔도 되는 자리 ----
static int wide_char(wch c) { return c >= 0x1100 && c < 0x1200 || c >= 0x2e80 && c < 0xa000 || c >= 0xac00 && c < 0xd7a4 || c >= 0xf900 && c < 0xfb00 || c >= 0xff00 && c < 0xffe0; }
static int closes(wch c) { return in_set(c, L")]}!?,.:;%\x2019\x201d\x2026\x3001\x3002\x300d\x300f\x3011\xff09\xff0c\xff0e\xff01\xff1f\x3009\x300b\x3015\xff1a\xff1b/") || c == 0xbb; }
static int opens(wch c) { return in_set(c, L"([{\x2018\x201c\x300c\x300e\x3010\xff08\x3008\x300a\x3014"); }
u32 API ScriptBreak(const wch *s, int n, const Sa *a, u8 *la) {
  if (n < 0 || !la) return ODD; if (n == 0) return 1; // S_FALSE
  for (int i = 0; i < n; i++) {
    wch c = s[i], b = i ? s[i - 1] : 0; int m = marks(c), v = (c == ' ' || c >= 0x2000 && c <= 0x200a) ? 6 : m ? 0 : 4;
    if (i && !m && !(v & 2)) {
      u16 t; GetStringTypeW(1, &c, 1, &t); int letter = t & 0x100;
      if (blank(b) && b != 0x3000) v |= 9;
      else if ((wide_char(c) || wide_char(b)) && !closes(c) && !opens(b)) v |= 9;
      else if (letter && (b == '-' || b == '/' || b == '?' || b == '!' || b == '}')) v |= 9;
    }
    la[i] = v;
  }
  return 0;
}

// ---- 글자 자리와 가로 자리 사이를 오가기 ----
// 한 덩이(cluster)는 여러 글자가 한 그림을 나눠 쓰는 것이라, 그 안에서는 폭을 글자 수로 나눈다
typedef struct { int from, to, x, w; } Lump;
static Lump lump_of(int i, int chars, int glyphs, const u16 *cl, const int *adv, int back) {
  Lump o = {i, i + 1, 0, 0};
  while (o.from > 0 && cl[o.from - 1] == cl[i]) o.from--;
  while (o.to < chars && cl[o.to] == cl[i]) o.to++;
  int a = cl[i], b;
  if (back) { b = a + 1; a = o.to < chars ? cl[o.to] + 1 : 0; } else b = o.to < chars ? cl[o.to] : glyphs;
  for (int g = 0; g < b; g++) if (g < a) o.x += adv[g]; else o.w += adv[g];
  return o;
}
u32 API ScriptCPtoX(int cp, int trail, int chars, int glyphs, const u16 *cl, const u16 *va, const int *adv, const Sa *a, int *x) {
  int i = cp + !!trail, all = 0, back = a->rtl && !a->logical;
  for (int g = 0; g < glyphs; g++) all += adv[g];
  if (cp < 0) i = trail ? 0 : cp;
  if (i <= 0 || i >= chars) { *x = (i <= 0) == !a->rtl ? 0 : all; return 0; }
  Lump o = lump_of(i, chars, glyphs, cl, adv, back);
  int in = o.w * (i - o.from) / (o.to - o.from);
  *x = a->rtl ? (back ? o.x + o.w - in : all - o.x - in) : o.x + in;
  return 0;
}
u32 API ScriptGetLogicalWidths(const Sa *a, int chars, int glyphs, const int *adv, const u16 *cl, const u16 *va, int *dx) {
  int back = a->rtl && !a->logical;
  for (int i = 0; i < chars;) { Lump o = lump_of(i, chars, glyphs, cl, adv, back); int n = o.to - o.from; for (int j = 0; j < n; j++) dx[i + j] = o.w * (j + 1) / n - o.w * j / n; i = o.to; }
  return 0;
}
u32 API ScriptXtoCP(int x, int chars, int glyphs, const u16 *cl, const u16 *va, const int *adv, const Sa *a, int *cp, int *trail) {
  int all = 0; for (int g = 0; g < glyphs; g++) all += adv[g];
  if (x < 0 || x >= all) { int first = (x < 0) != a->rtl; *cp = first ? -1 : chars; *trail = first; return 0; }
  int *dx = alloc(4 * chars + 4), at = 0; ScriptGetLogicalWidths(a, chars, glyphs, adv, cl, va, dx);
  if (a->rtl) x = all - x;
  for (int i = 0; i < chars; i++) { if (x < at + dx[i] || i == chars - 1) { *cp = i; *trail = (x - at) * 2 >= dx[i]; break; } at += dx[i]; }
  release(dx); return 0;
}
u32 API ScriptApplyLogicalWidth(const int *dx, int chars, int glyphs, const u16 *cl, const u16 *va, const int *adv, const Sa *a, Abc *abc, int *just) {
  int back = a->rtl && !a->logical, was = 0, now = 0;
  for (int g = 0; g < glyphs; g++) just[g] = adv[g], was += adv[g];
  for (int i = 0; i < chars;) {
    Lump o = lump_of(i, chars, glyphs, cl, adv, back); int want = 0, g = cl[i];
    for (int j = o.from; j < o.to; j++) want += dx[j];
    if (!back) { int e = o.to < chars ? cl[o.to] : glyphs; g = e - 1; }
    just[g] += want - o.w; i = o.to;
  }
  for (int g = 0; g < glyphs; g++) now += just[g];
  if (abc) abc->b += now - was;
  return 0;
}
u32 API ScriptRecordDigitSubstitution(u32 loc, u32 *o) { if (!o) return ODD; o[0] = 9 | 9 << 16; o[1] = 1; o[2] = 0; return 0; }
u32 API ScriptApplyDigitSubstitution(const u32 *d, u32 *ctl, u16 *st) { if (!ctl || !st) return ODD; *ctl = 0x409; *st = 0; return 0; }
// 글꼴에 든 다듬기 규칙은 쓰지 않는다. 묻는 프로그램에는 "그런 규칙이 없는 글꼴"이라고 답한다
#define NO_SCRIPT 0x80040200u
static u32 no_tags(u32 dc, Cache **p, int cap, int *n) { Cache *c; if (!n || !cap) return ODD; u32 r = open_cache(dc, p, &c); if (r) return r; *n = 0; return NO_SCRIPT; }
u32 API ScriptGetFontScriptTags(u32 dc, Cache **p, Sa *a, int cap, u32 *t, int *n) { return no_tags(dc, p, cap, n); }
u32 API ScriptGetFontLanguageTags(u32 dc, Cache **p, Sa *a, u32 s, int cap, u32 *t, int *n) { return no_tags(dc, p, cap, n); }
u32 API ScriptGetFontFeatureTags(u32 dc, Cache **p, Sa *a, u32 s, u32 l, int cap, u32 *t, int *n) { return no_tags(dc, p, cap, n); }
u32 API ScriptGetFontAlternateGlyphs(u32 dc, Cache **p, Sa *a, u32 s, u32 l, u32 f, u16 g, int cap, u16 *o, int *n) { return no_tags(dc, p, cap, n); }
u32 API ScriptSubstituteSingleGlyph(u32 dc, Cache **p, Sa *a, u32 s, u32 l, u32 f, int v, u16 g, u16 *o) { if (!o) return ODD; *o = g; return 0; }
u32 API ScriptPositionSingleGlyph(u32 dc, Cache **p, Sa *a, u32 s, u32 l, u32 f, int v, u16 g, int adv, Off off, int *oa, Off *oo) { if (oa) *oa = adv; if (oo) *oo = off; return 0; }

// ---- 한 줄을 통째로 맡기는 쪽 ----
typedef struct { int at, n, *adv, glyphs, x, w; u16 *g, *cl, *va; Off *off; Abc abc; Sa a; } Run;
typedef struct { u32 magic, dc, flags; Cache *cache; wch *s; int n, runs, fit; Pt size; Run *run; u8 *la; int *order; } Line;
#define LINE 0x656e694c
#define GETL(l, h) Line *l = *(Line **)&h; if (!l || l->magic != LINE) return ODD
u32 API ScriptStringFree(Line **p) {
  if (!p || !*p) return ODD; Line *l = *p; if (l->magic != LINE) return ODD;
  for (int i = 0; i < l->runs; i++) { Run *r = l->run + i; release(r->adv); release(r->g); release(r->cl); release(r->va); release(r->off); }
  ScriptFreeCache(&l->cache); release(l->run); release(l->order); release(l->la); release(l->s); l->magic = 0; release(l); *p = NULL; return 0;
}
u32 API ScriptStringAnalyse(u32 dc, const void *str, int n, int cap, int cs, u32 f, int want, u32 *ctl, Sa *st, const int *dx, const int *tab, const u8 *cls, Line **out) {
  if (!str || !out || n < 1) return ODD;
  if (!dc) return PENDING;
  Line *l = alloc(sizeof *l); l->magic = LINE; l->dc = dc; l->flags = f; l->n = n; l->s = alloc(2 * n + 2);
  if (cs == -1) memcpy(l->s, str, 2 * n); else l->n = n = MultiByteToWideChar(0, 0, str, n, l->s, n);
  if (f & 1) for (int i = 0; i < n; i++) l->s[i] = '*'; // 비밀번호 칸
  Item *it = alloc((n + 2) * sizeof *it); u32 zero = 0; u16 state = st ? *(u16 *)st : 0; if (f & 0x100) state = state & ~31 | 1;
  u32 r = ScriptItemize(l->s, n, n + 1, ctl ? ctl : &zero, (Sa *)&state, it, &l->runs);
  if (r) { release(it); l->runs = 0; ScriptStringFree(&l); return r; }
  l->run = alloc(l->runs * sizeof(Run)); l->order = alloc(4 * l->runs); l->la = alloc(n);
  ScriptCacheGetHeight(dc, &l->cache, &l->size.y);
  u8 *lv = alloc(l->runs); int left = f & 12 ? want : 0x7fffffff;
  for (int i = 0; i < l->runs; i++) {
    Run *q = l->run + i; q->at = it[i].at; q->n = q->glyphs = it[i + 1].at - q->at; q->a = it[i].a; lv[i] = q->a.level;
    q->adv = alloc(4 * q->n); q->g = alloc(2 * q->n); q->cl = alloc(2 * q->n); q->va = alloc(2 * q->n); q->off = alloc(8 * q->n);
    ScriptShape(dc, &l->cache, l->s + q->at, q->n, q->n, &q->a, q->g, q->cl, q->va, &q->glyphs);
    ScriptPlace(dc, &l->cache, q->g, q->glyphs, q->va, &q->a, q->adv, q->off, &q->abc);
    if (f & 2 && l->s[q->at] == '\t') { // 탭은 다음 칸까지 벌린다
      int step = tab && tab[0] == 1 && tab[2] ? *(int *)tab[2] : l->cache->tm[5] * 8, x = 0; if (step < 1) step = 1;
      for (int j = 0; j < i; j++) x += l->run[j].w; q->adv[0] = step - x % step; q->va[0] &= ~64;
    }
    if (dx) { int *t = alloc(4 * q->n); memcpy(t, q->adv, 4 * q->n); ScriptApplyLogicalWidth(dx + q->at, q->n, q->glyphs, q->cl, q->va, t, &q->a, &q->abc, q->adv); release(t); }
    for (int j = 0; j < q->glyphs; j++) q->w += q->adv[j];
    if (f & 0x40) ScriptBreak(l->s + q->at, q->n, &q->a, l->la + q->at);
    if (left != 0x7fffffff) for (int j = 0; j < q->n; j++) { int w = q->adv[q->cl[j]]; if (w > left) { left = -1; break; } left -= w; l->fit++; }
    l->size.x += q->w;
  }
  if (!(f & 12)) l->fit = n;
  if (f & 8 && l->runs) { // 정한 길이에 맞춘다
    int more = want - l->size.x; Run *q = l->run + l->runs - 1; int *t = alloc(4 * q->glyphs + 4);
    if (more > 0) { ScriptJustify(q->va, q->adv, q->glyphs, more, 1, t); int w = 0; for (int j = 0; j < q->glyphs; j++) w += q->adv[j] = t[j]; l->size.x += w - q->w; q->w = w; }
    release(t);
  }
  if (f & 4 && l->size.x > want) l->size.x = want;
  ScriptLayout(l->runs, lv, l->order, NULL);
  for (int i = 0, x = 0; i < l->runs; i++) { Run *q = l->run + l->order[i]; q->x = x; x += q->w; }
  release(lv); release(it); *out = l;
  return 0;
}
const Pt *API ScriptString_pSize(Line *l) { return l && l->magic == LINE && l->flags & 0x80 ? &l->size : NULL; }
const int *API ScriptString_pcOutChars(Line *l) { return l && l->magic == LINE ? &l->fit : NULL; }
const u8 *API ScriptString_pLogAttr(Line *l) { return l && l->magic == LINE && l->flags & 0x40 ? l->la : NULL; }
u32 API ScriptStringValidate(Line *h) { GETL(l, h); return 0; }
u32 API ScriptStringGetOrder(Line *h, u32 *o) {
  GETL(l, h); u32 at = 0;
  for (int i = 0; i < l->runs; i++) { Run *q = l->run + l->order[i]; for (int j = 0; j < q->n; j++) o[q->at + (q->a.rtl ? q->n - 1 - j : j)] = at++; }
  return 0;
}
u32 API ScriptStringGetLogicalWidths(Line *h, int *dx) { GETL(l, h); if (!dx) return ODD; for (int i = 0; i < l->runs; i++) { Run *q = l->run + i; ScriptGetLogicalWidths(&q->a, q->n, q->glyphs, q->adv, q->cl, q->va, dx + q->at); } return 0; }
u32 API ScriptStringCPtoX(Line *h, int cp, int trail, int *x) {
  GETL(l, h); if (!x) return ODD; if (!(l->flags & 0x80)) return ODD;
  for (int i = 0; i < l->runs; i++) { Run *q = l->run + i; if (cp >= q->at && cp < q->at + q->n) { int v; ScriptCPtoX(cp - q->at, trail, q->n, q->glyphs, q->cl, q->va, q->adv, &q->a, &v); *x = q->x + v; return 0; } }
  return ODD;
}
u32 API ScriptStringXtoCP(Line *h, int x, int *cp, int *trail) {
  GETL(l, h); if (!cp || !trail) return ODD; if (!(l->flags & 0x80)) return ODD;
  if (x < 0) { *cp = -1; *trail = 1; return 0; }
  for (int i = 0; i < l->runs; i++) { Run *q = l->run + l->order[i]; if (x >= q->x && x < q->x + q->w) { ScriptXtoCP(x - q->x, q->n, q->glyphs, q->cl, q->va, q->adv, &q->a, cp, trail); *cp += q->at; return 0; } }
  *cp = l->n; *trail = 0; return 0;
}
u32 API ScriptStringOut(Line *h, int x, int y, u32 opt, const Rect *rc, int from, int to, int gray) {
  GETL(l, h); if (!(l->flags & 0x80)) return ODD;
  Pt now; int saved = SaveDC(l->dc);
  if (GetTextAlign(l->dc) & 1) { GetCurrentPositionEx(l->dc, &now); x = now.x; y = now.y; }
  if (rc && opt & 4) IntersectClipRect(l->dc, rc->l, rc->t, rc->r, rc->b);
  if (opt & 2 && rc) ExtTextOutW(l->dc, x, y, 2, rc, L"", 0, NULL);
  for (int pass = 0; pass < (from < to ? 2 : 1); pass++) {
    if (pass) { SetBkColor(l->dc, GetSysColor(13)); SetTextColor(l->dc, GetSysColor(14)); SetBkMode(l->dc, 2); }
    for (int i = 0; i < l->runs; i++) {
      Run *q = l->run + i; Rect r = {x + q->x, y, x + q->x + q->w, y + l->size.y};
      if (pass) { // 고른 부분만 색을 바꿔 다시 그린다
        int a = MAX(from, q->at) - q->at, b = MIN(to, q->at + q->n) - q->at, xa, xb; if (a >= b) continue;
        ScriptCPtoX(a, 0, q->n, q->glyphs, q->cl, q->va, q->adv, &q->a, &xa); ScriptCPtoX(b - 1, 1, q->n, q->glyphs, q->cl, q->va, q->adv, &q->a, &xb);
        r.l = x + q->x + MIN(xa, xb); r.r = x + q->x + MAX(xa, xb);
      }
      ScriptTextOut(l->dc, &l->cache, x + q->x, y, pass ? 6 : opt & 4, pass ? &r : rc, &q->a, NULL, 0, q->g, q->glyphs, q->adv, NULL, q->off);
    }
  }
  RestoreDC(l->dc, saved);
  return 0;
}
int API DllMain(u32 h, u32 why, void *r) { return 1; }
