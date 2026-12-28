// 서식 글상자(RichEdit). 글을 고치는 일은 user32의 EDIT에 맡기고, 여기서는 서식 글상자만의 메시지를 옮겨 준다.
// 서식은 창 전체에 하나만 있다. RTF 파일은 글만 뽑아 보여 준다.
// 글자 자리도 다르다. EDIT는 줄 끝을 \r\n 두 글자로, 서식 글상자는 한 글자로 센다. in/out이 그 둘을 바꾼다.
#include "guikern.h"
#include "guigdi.h"
#include "gui.h"
#include "draw.h"
// from user32.dll
int K GetClassInfoExW(u32, const wch *, ClassW *);

typedef struct { u32 h; int uni; u32 mask, back, ink, font, own, brush, opt; u32 cf[23]; u32 pf[47]; } Rich;
static u32 edit; // EDIT의 창 함수
static const wch *const TAG = L"ZhRich";
static u32 ed(Rich *r, u32 m, u32 a, u32 b) { return CallWindowProcW(edit, r->h, m, a, b); }
static wch *all(Rich *r) { int n = ed(r, 0xe, 0, 0); wch *s = alloc(2 * n + 4); ed(r, 0xd, n + 1, (u32)s); return s; }
static int in(const wch *s, int p) { int i = 0; if (p < 0) return lenw(s); for (; s[i] && p; i++) if (s[i] != '\r' || s[i + 1] != '\n') p--; return i; }
static int out(const wch *s, int p) { int k = 0; for (int i = 0; s[i] && i < p; i++) if (s[i] != '\r' || s[i + 1] != '\n') k++; return k; }
/** 줄 끝을 \r 하나로 줄인다 */
static wch *lean(const wch *s, int a, int b) { wch *d = alloc(2 * (b - a) + 2); int k = 0; for (int i = a; i < b; i++) if (s[i] != '\n' || !i || s[i - 1] != '\r') d[k++] = s[i]; d[k] = 0; return d; }
/** 어떤 줄 끝이 와도 \r\n으로 */
static wch *full(const wch *s) { int n = 0, k = 0; for (int i = 0; s[i]; i++) n += s[i] == '\n' || s[i] == '\r' ? 2 : 1; wch *d = alloc(2 * n + 2); for (int i = 0; s[i]; i++) if (s[i] == '\r' || s[i] == '\n') { if (s[i] == '\r' && s[i + 1] == '\n') i++; d[k++] = '\r'; d[k++] = '\n'; } else d[k++] = s[i]; return d; }

// ---- RTF ----

typedef struct { wch *s; int n, cap; } Str;
static void add(Str *b, wch c) { if (b->n + 2 > b->cap) b->s = resize(b->s, 2 * (b->cap = b->cap * 2 + 64)); b->s[b->n++] = c; b->s[b->n] = 0; }
static int hex(int c) { return c >= '0' && c <= '9' ? c - '0' : low(c) >= 'a' && low(c) <= 'f' ? low(c) - 'a' + 10 : 0; }
static int word(const char *w, const char *s) { while (*w && *w == *s) w++, s++; return !*w && !*s; }
static wch *from_rtf(const char *p, int *size) {
  Str b = {0}; add(&b, 0); b.n = 0; int deep = 0, skip = 0, uc = 1, star = 0; // skip: 이 깊이 안쪽은 본문이 아니다
  static const char *const HIDE[] = {"fonttbl", "colortbl", "stylesheet", "info", "pict", "header", "footer", "headerl", "headerr", "footerl", "footerr", "object", "listtable", "listoverridetable", "generator", "themedata", "datastore"};
  static const struct { const char *w; wch c; } SIGN[] = {{"par", '\n'}, {"line", '\n'}, {"row", '\n'}, {"tab", '\t'}, {"cell", '\t'}, {"bullet", 0x2022}, {"emdash", 0x2014}, {"endash", 0x2013}, {"lquote", 0x2018}, {"rquote", 0x2019}, {"ldblquote", 0x201c}, {"rdblquote", 0x201d}};
  while (*p) {
    char c = *p++;
    if (c == '{') deep++; else if (c == '}') { if (skip && deep <= skip) skip = 0; deep--; if (!deep) break; }
    else if (c == '\\') {
      if ((*p | 32) >= 'a' && (*p | 32) <= 'z') {
        char w[32]; int n = 0, v = 0, g = 0, has = 0; while ((*p | 32) >= 'a' && (*p | 32) <= 'z') { if (n < 31) w[n++] = *p; p++; } w[n] = 0; if (*p == '-') g = 1, p++; while (*p >= '0' && *p <= '9') v = v * 10 + *p++ - '0', has = 1; if (g) v = -v; if (*p == ' ') p++;
        if (word(w, "bin")) { for (; v > 0 && *p; v--) p++; continue; } if (skip) continue; if (star) { skip = deep; star = 0; continue; }
        for (int i = 0; i < countof(HIDE); i++) if (word(w, HIDE[i])) skip = deep;
        if (word(w, "uc")) uc = v; if (word(w, "fs") && has && size && !*size) *size = v;
        if (word(w, "u")) { add(&b, v); for (int i = 0; i < uc && *p && *p != '\\' && *p != '{' && *p != '}'; i++) p++; for (int i = 0; i < uc && p[0] == '\\' && p[1] == '\''; i++) p += 4; }
        for (int i = 0; i < countof(SIGN); i++) if (word(w, SIGN[i].w)) add(&b, SIGN[i].c);
      } else if (*p == '\'') { char k[2]; k[0] = hex(p[1]) * 16 + hex(p[2]); k[1] = 0; p += 3; wch t[3] = {0}; MultiByteToWideChar(0, 0, k, -1, t, 3); if (!skip) add(&b, t[0]); }
      else if (*p == '*') { star = 1; p++; } else if (*p) { char e = *p++; if (!skip) { if (e == '~') add(&b, 0xa0); else if (e == '\\' || e == '{' || e == '}') add(&b, e); else if (e == '\n' || e == '\r') add(&b, '\n'); else if (e == '_') add(&b, '-'); } }
    } else if (c != '\r' && c != '\n' && !skip) add(&b, c == '\t' ? '\t' : (u8)c);
  }
  if (b.n && b.s[b.n - 1] == '\n') b.s[--b.n] = 0; return b.s;
}
typedef struct { char *s; int n, cap; } Bytes;
static void put(Bytes *b, const void *s, int n) { if (b->n + n + 1 > b->cap) b->s = resize(b->s, b->cap = (b->cap + n) * 2 + 64); memcpy(b->s + b->n, s, n); b->n += n; b->s[b->n] = 0; }
static void puts8(Bytes *b, const char *s) { put(b, s, lena(s)); }
static void num(Bytes *b, int v) { char t[12]; int i = 11; if (v < 0) { put(b, "-", 1); v = -v; } do t[--i] = '0' + v % 10; while (v /= 10); put(b, t + i, 11 - i); }
static void to_rtf(Rich *r, Bytes *b, const wch *s) {
  char *f = narrow((wch *)((u8 *)r->cf + 26)); puts8(b, "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0\\fnil "); puts8(b, f && *f ? f : "Tahoma"); puts8(b, ";}}\r\n\\pard\\f0\\fs"); num(b, r->cf[3] / 10); put(b, " ", 1); release(f);
  for (; *s; s++) { if (*s == '\r') { puts8(b, "\\par\r\n"); if (s[1] == '\n') s++; } else if (*s == '\t') puts8(b, "\\tab "); else if (*s == '\\' || *s == '{' || *s == '}') { put(b, "\\", 1); char c = *s; put(b, &c, 1); } else if (*s < 128) { char c = *s; put(b, &c, 1); } else { puts8(b, "\\u"); num(b, (i16)*s); put(b, "?", 1); } }
  puts8(b, "\\par\r\n}\r\n");
}

// ---- 흘려 넣기와 빼기 ----

typedef u32 (STD *Pump)(uptr, void *, int, int *);
static int is_rtf(const char *s, int n) { return n > 5 && s[0] == '{' && s[1] == '\\' && s[2] == 'r' && s[3] == 't' && s[4] == 'f'; }
static void size_all(Rich *r, int half) { if (half > 0) { r->cf[3] = half * 10; } }
static void refont(Rich *r) {
  u32 f[23] = {-MulDiv(r->cf[3], 96, 1440), 0, 0, 0, r->cf[2] & 1 ? 700 : 400}; ((u8 *)f)[20] = !!(r->cf[2] & 2); ((u8 *)f)[21] = !!(r->cf[2] & 4); ((u8 *)f)[22] = !!(r->cf[2] & 8); put_text((wch *)(f + 7), (wch *)((u8 *)r->cf + 26), 32);
  u32 n = CreateFontIndirectW(f), o = r->own; r->own = n; ed(r, 0x30, n, 1); if (o) DeleteObject(o);
}
static void load(Rich *r, const char *s, int n, int uni, int rtf, int sel) {
  wch *w; int half = 0; if (rtf || is_rtf(s, n)) { w = from_rtf(s, &half); if (!sel && half) { size_all(r, half); refont(r); } } else if (uni) { const wch *p = (wch *)s; if (*p == 0xfeff) p++; w = copy_of(p); } else w = wide(s);
  wch *t = full(w); if (sel) ed(r, 0xc2, 1, (u32)t); else ed(r, 0xc, 0, (u32)t); release(t); release(w);
}
#define FAIL PICK(1, 2) // EDITSTREAM은 64비트에서도 4바이트씩 붙어 있다
#define PUMP PICK(2, 3)
static u32 stream_in(Rich *r, u32 f, u32 *es) {
  Bytes b = {0}; for (;;) { char t[4096]; int got = 0; es[FAIL] = ((Pump)es[PUMP])(*(uptr *)es, t, sizeof t, &got); if (es[FAIL] || got <= 0) break; put(&b, t, got); if (b.n == got && f & 2 && !is_rtf(b.s, b.n)) { es[FAIL] = -16; break; } }
  put(&b, "\0", 2); if (es[FAIL] != (u32)-16) load(r, b.s, b.n - 2, f & 16, f & 2, f & 0x8000); release(b.s); return b.n - 2;
}
static u32 stream_out(Rich *r, u32 f, u32 *es) {
  wch *s = all(r), *cut = s; Bytes b = {0}; if (f & 0x8000) { u32 x, y; ed(r, 0xb0, (u32)&x, (u32)&y); s[y] = 0; cut = s + x; }
  if (f & 2) to_rtf(r, &b, cut); else if (f & 16) put(&b, cut, 2 * lenw(cut)); else { char *a = narrow(cut); puts8(&b, a); release(a); }
  int at = 0; es[FAIL] = 0; while (at < b.n) { int n = MIN(4096, b.n - at), did = 0; es[FAIL] = ((Pump)es[PUMP])(*(uptr *)es, b.s + at, n, &did); if (es[FAIL] || did <= 0) break; at += did; } release(b.s); release(s); return at;
}

// ---- 자잘한 것 ----

static int give(void *d, const wch *s, int cap, int uni) { if (uni) { put_text(d, s, cap); return MIN((int)lenw(s), cap - 1); } int n = WideCharToMultiByte(0, 0, s, -1, d, cap, NULL, NULL); return MAX(0, n - 1); }
static void sel_changed(Rich *r) { if (!(r->mask & 0x80000)) return; struct { Notify n; int a, b; u32 kind; } n = {{r->h, GetDlgCtrlID(r->h), 0x702}}; u32 a, b; wch *s = all(r); ed(r, 0xb0, (u32)&a, (u32)&b); n.a = out(s, a); n.b = out(s, b); n.kind = a != b; release(s); SendMessageW(GetParent(r->h), 0x4e, n.n.id, (u32)&n); }
static int find(Rich *r, u32 f, int *rng, const void *what, int uni, int *hit) {
  wch *s = all(r), *w = uni ? copy_of(what) : wide(what); int n = lenw(w), len = lenw(s), a = in(s, rng[0]), b = in(s, rng[1]), got = -1; int down = f & 1 || r->opt & 0x80000000;
  if (!down && a < b) { int t = a; a = b; b = t; }
  for (int i = down ? a : a - n; n && (down ? i + n <= b : i >= b); i += down ? 1 : -1) { if (i < 0 || i + n > len) continue; int k = 0; while (k < n && (f & 4 ? s[i + k] == w[k] : low(s[i + k]) == low(w[k]))) k++; if (k < n) continue;
    if (f & 2) { u16 t = 0; if (i) { GetStringTypeW(1, s + i - 1, 1, &t); if (t & 0x104) continue; } if (s[i + n]) { GetStringTypeW(1, s + i + n, 1, &t); if (t & 0x104) continue; } } got = i; break; }
  if (hit) { hit[0] = got < 0 ? -1 : out(s, got); hit[1] = got < 0 ? -1 : out(s, got + n); } if (got >= 0) got = out(s, got); release(s); release(w); return got;
}
static u32 set_format(Rich *r, u32 *c, int whole) {
  u32 m = c[1], e = 0x4000001f & m & 0x1f; int uni = c[0] != 60; r->cf[2] = r->cf[2] & ~e | c[2] & e; if (m & 0x40000000) { r->cf[5] = c[5]; r->ink = c[2] & 0x40000000 ? ~0u : c[5]; } if (m & 0x80000000) r->cf[3] = c[3];
  if (m & 0x20000000) { if (uni) put_text((wch *)((u8 *)r->cf + 26), (wch *)((u8 *)c + 26), 32); else { wch *w = wide((char *)c + 26); put_text((wch *)((u8 *)r->cf + 26), w, 32); release(w); } }
  if (m & (0xa0000000 | 0x1f)) refont(r); else InvalidateRect(r->h, NULL, 1); return 1;
}
static u32 STD proc(u32 h, u32 m, u32 a, u32 b) {
  Rich *r = (Rich *)GetPropW(h, TAG);
  if (!r) {
    if (m != 0x81) return DefWindowProcW(h, m, a, b);
    wch n[32]; GetClassNameW(h, n, 32); r = alloc(sizeof *r); r->h = h; r->uni = !(same(n, L"RichEdit") || same(n, L"RichEdit20A")); r->back = r->ink = ~0u; SetPropW(h, TAG, (u32)r);
    r->cf[0] = 92; r->cf[1] = 0xe800001f; r->cf[3] = 165; r->cf[2] = 0x40000000; put_text((wch *)((u8 *)r->cf + 26), L"Tahoma", 32); r->pf[0] = 188; r->pf[6] = 1;
  }
  switch (m) {
    case 0x81: { u32 v = ed(r, m, a, b); return v; }
    case 1: { u32 v = ed(r, m, a, b); refont(r); return v; }
    case 0x82: { u32 v = ed(r, m, a, b); RemovePropW(h, TAG); if (r->own) DeleteObject(r->own); if (r->brush) DeleteObject(r->brush); release(r); return v; }
    case 0x1ffe: SetTextColor(a, r->ink == ~0u ? GetSysColor(8) : r->ink); SetBkColor(a, r->back == ~0u ? GetSysColor(5) : r->back); return r->brush ? r->brush : GetSysColorBrush(5); // EDIT가 그리기 직전에 색을 물어본다
    case 0x30: ed(r, m, a, b); return 0;
    case 0xc: { const wch *s = (wch *)b; char *n = s ? narrow(s) : NULL; if (n && is_rtf(n, lena(n))) load(r, n, lena(n), 0, 1, 0); else { wch *t = full(s ? s : L""); ed(r, m, a, (u32)t); release(t); } release(n); sel_changed(r); return 1; }
    case 0x87: { u32 v = ed(r, m, a, b); return v | 0x81; }
    case 0x100: case 0x102: case 0x202: case 0x300: case 0x302: case 0x304: case 0xb1: { u32 v = ed(r, m, a, b); if (IsWindow(h)) sel_changed(r); return v; }
    case 0xbb: case 0xc1: case 0xc9: { wch *s = all(r); u32 v; if (m == 0xbb) { v = ed(r, m, a, b); if ((int)v >= 0) v = out(s, v); } else v = ed(r, m, a == ~0u ? a : in(s, a), b); release(s); return v; }
    case 0xd6: { wch *s = all(r); int p = in(s, IS_ID(a) ? a : b); int v = ed(r, m, p, 0); release(s); if (IS_ID(a)) return v; ((int *)a)[0] = LO(v); ((int *)a)[1] = HI(v); return 0; }
    case 0xd7: { int *p = (int *)b; int v = ed(r, m, 0, IS_ID(b) ? b : PACK(p[0], p[1])); if (LO(v) == -1) return -1; wch *s = all(r); int line = ed(r, 0xc9, in(s, 0), 0); u32 at = LO(v) & 0xffff; line = at; v = out(s, line); release(s); return v; }
    case 0x432: return IsClipboardFormatAvailable(13) || IsClipboardFormatAvailable(1);
    case 0x434: { int x, y; ed(r, 0xb0, (u32)&x, (u32)&y); wch *s = all(r); ((int *)b)[0] = out(s, x); ((int *)b)[1] = out(s, y); release(s); return 0; }
    case 0x435: ed(r, 0xc5, b, 0); return 0;
    case 0x436: { wch *s = all(r); u32 v = ed(r, 0xc9, b == ~0u ? b : in(s, b), 0); release(s); return v; }
    case 0x437: { int *p = (int *)b; wch *s = all(r); int x = in(s, p[0]), y = in(s, p[1]); if (p[0] == 0 && p[1] == -1) ed(r, 0xb1, 0, -1); else ed(r, 0xb1, x, y); y = out(s, y); release(s); sel_changed(r); return y; }
    case 0x438: case 0x47b: return find(r, a, (int *)b, (void *)((u32 *)b)[2], m == 0x47b || r->uni, NULL);
    case 0x44f: case 0x47c: return find(r, a, (int *)b, (void *)((u32 *)b)[2], m == 0x47c || r->uni, (int *)b + PICK(3, 4));
    case 0x439: return b ? ((int *)b)[11] : 0;
    case 0x43a: { u32 *c = (u32 *)b; u32 z = c[0]; memcpy(c + 1, r->cf + 1, 22); if (z == 60) { char *n = narrow((wch *)((u8 *)r->cf + 26)); int i = 0; for (; n[i] && i < 31; i++) ((char *)c)[26 + i] = n[i]; ((char *)c)[26 + i] = 0; release(n); } else if (z >= 92) memcpy((u8 *)c + 26, (u8 *)r->cf + 26, 64); return c[1]; }
    case 0x444: { if (a & 1 && !(a & 4)) { u32 x, y; ed(r, 0xb0, (u32)&x, (u32)&y); int n = ed(r, 0xe, 0, 0); if (n && (x != 0 || y < (u32)n)) return 1; } return set_format(r, (u32 *)b, 1); }
    case 0x43b: return r->mask; case 0x445: { u32 o = r->mask; r->mask = b; return o; }
    case 0x43c: if (b) *(uptr *)b = 0; return 0; case 0x43d: { u32 *p = (u32 *)b, z = p[0]; if (z > 188) z = 188; memcpy(p + 1, r->pf + 1, z - 4); return p[1]; } case 0x447: { u32 *p = (u32 *)b; memcpy(r->pf + 1, p + 1, MIN(p[0], 188) - 4); return 1; }
    case 0x43e: { u32 x, y; ed(r, 0xb0, (u32)&x, (u32)&y); wch *s = all(r), *t = lean(s, x, y); int n = give((void *)b, t, 1 << 28, r->uni); release(t); release(s); return n; }
    case 0x442: { u32 x, y; ed(r, 0xb0, (u32)&x, (u32)&y); return x == y ? 0 : y - x > 1 ? 5 : 1; }
    case 0x443: { u32 o = r->back == ~0u ? GetSysColor(5) : r->back; r->back = a ? ~0u : b; if (r->brush) DeleteObject(r->brush); r->brush = a ? 0 : CreateSolidBrush(b); InvalidateRect(h, NULL, 1); return o; }
    case 0x446: case 0x448: case 0x459: return m == 0x446; case 0x449: { u32 v = stream_in(r, a, (u32 *)b); sel_changed(r); return v; } case 0x44a: return stream_out(r, a, (u32 *)b);
    case 0x44b: { u32 *p = (u32 *)b; wch *s = all(r), *t = lean(s, in(s, p[0]), in(s, p[1])); int n = give((void *)p[2], t, 1 << 28, r->uni); release(t); release(s); return n; }
    case 0x44d: { u32 o = r->opt; r->opt = a == 1 ? b : a == 2 ? o | b : a == 3 ? o & b : o ^ b; ed(r, 0xcf, !!(r->opt & 0x800), 0); return r->opt; } case 0x44e: return r->opt;
    case 0x452: return a; case 0x454: case 0x455: case 0x456: case 0x457: case 0x458: case 0x45a: case 0x45b: return 0;
    case 0x45e: { u32 *g = (u32 *)a; wch *s = all(r), *t = s, *q = NULL; if (g[1] & 2) { u32 x, y; ed(r, 0xb0, (u32)&x, (u32)&y); s[y] = 0; t = s + x; } if (!(g[1] & 1)) t = q = lean(t, 0, lenw(t)); int n = g[2] == 1200 ? give((void *)b, t, g[0] / 2, 1) : MAX(0, WideCharToMultiByte(g[2], 0, t, -1, (char *)b, g[0], NULL, NULL) - 1); release(q); release(s); return n; }
    case 0x45f: { u32 *g = (u32 *)a; wch *s = all(r); int n = lenw(s); if (!(g[0] & 1)) n = out(s, n); if (g[0] & 16 && g[1] == 1200) n *= 2; release(s); return n; }
    case 0x461: { u32 *g = (u32 *)a; const char *t = (char *)b; if (!t) t = "\0"; int rtf = is_rtf(t, 6 > 0 && t[0] ? lena(t) : 0); load(r, t, g[1] == 1200 && !rtf ? 2 * lenw((wch *)t) : lena(t), g[1] == 1200 && !rtf, rtf, g[0] & 2); sel_changed(r); return 1; }
    case 0x4dd: ((Pt *)b)->x = GetScrollPos(h, 0); ((Pt *)b)->y = GetScrollPos(h, 1); return 1; case 0x4e0: *(u32 *)a = *(u32 *)b = 0; return 1;
  }
  if (m > 0x400 && m < 0x500) return 0;
  return ed(r, m, a, b);
}
int API DllMain(u32 h, u32 why, void *x) {
  if (why != 1) return 1;
  ClassW c = {sizeof c}; GetClassInfoExW(0, L"EDIT", &c); edit = (u32)c.proc; c.style = 0x4008; c.proc = proc; c.inst = h; c.menu = NULL;
  static const wch *const N[] = {L"RichEdit20W", L"RichEdit20A", L"RICHEDIT50W", L"RichEdit"}; for (int i = 0; i < 4; i++) { c.name = N[i]; RegisterClassExW(&c); }
  return 1;
}
