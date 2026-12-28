// 파일 열기·저장, 색, 글꼴, 찾기, 인쇄 창
#include "guikern.h"
#include "guigdi.h"
#include "gui.h"
#include "shape.h"
#define OPENFILE "#ppppddpdpdppddpppppdd"
#define COLOR "#ppdpdppp"
#define FONT "#pppdddpppppddd"
#define SEEK "#ppdppdppp"
#include "draw.h"
#include "dlg.h"
static u32 last;
u32 API CommDlgExtendedError(void) { return last; }
static wch *take(const void *p, int uni) { return !p ? NULL : uni ? copy_of(p) : wide(p); }
static void give(void *d, const wch *s, int cap, int uni) { if (!d || cap <= 0) return; if (uni) put_text(d, s, cap); else WideCharToMultiByte(0, 0, s, -1, d, cap, NULL, NULL); }

// ---- 파일 열기와 저장 ----

typedef struct { const u32 *raw; int uni, save; wch dir[260], name[260], out[260]; wch *filter; int nf, off, ext; } File;
typedef struct { u32 attr, ct[2], at[2], wt[2], hi, lo, r0, r1; wch name[260], alt[14]; } Find;
static const wch *nth(const wch *s, int k) { while (k-- && s && *s) s += lenw(s) + 1; return s && *s ? s : NULL; }
static int match(const wch *p, const wch *s) { for (; *p; p++, s++) { if (*p == '*') { while (*p == '*') p++; if (!*p) return 1; for (; *s; s++) if (match(p, s)) return 1; return 0; } if (!*s || *p != '?' && low(*p) != low(*s)) return 0; } return !*s; }
static int match_any(const wch *f, const wch *s) { wch one[80]; while (f && *f) { int n = 0; while (*f == ' ') f++; while (*f && *f != ';') { if (n < 79) one[n++] = *f; f++; } one[n] = 0; if (*f) f++; if (same(one, L"*.*") || match(one, s)) return 1; } return 0; }
static void add_name(wch *d, const wch *n) { int k = lenw(d); if (k && d[k - 1] != '\\') d[k++] = '\\'; put_text(d + k, n, 260 - k); }
static void fill_list(u32 h, File *f) {
  u32 l = GetDlgItem(h, 100); SendMessageW(l, 0x184, 0, 0); wch q[270]; put_text(q, f->dir, 260); add_name(q, L"*"); Find d; u32 s = FindFirstFileW(q, &d); int k = SendDlgItemMessageW(h, 102, 0x147, 0, 0); const wch *pat = nth(f->filter, 2 * MAX(0, k) + 1);
  if (lenw(f->dir) > 3) SendMessageW(l, 0x19a, SendMessageW(l, 0x181, -1, (u32)L".."), 1);
  for (int pass = 0; pass < 2; pass++) { s = FindFirstFileW(q, &d); if (s == ~0u) break; int from = SendMessageW(l, 0x18b, 0, 0); do { int dir = !!(d.attr & 16); if (dir == pass || d.name[0] == '.' && (!d.name[1] || d.name[1] == '.' && !d.name[2]) || d.attr & 6) continue; if (!dir && pat && !match_any(pat, d.name)) continue; int at = from, e = SendMessageW(l, 0x18b, 0, 0); wch o[260]; while (at < e && SendMessageW(l, 0x189, at, (u32)o) && lstrcmpiW(o, d.name) < 0) at++; SendMessageW(l, 0x19a, SendMessageW(l, 0x181, at, (u32)d.name), dir); } while (FindNextFileW(s, &d)); FindClose(s); }
  SetDlgItemTextW(h, 103, f->dir);
}
static void up(wch *d) { int n = lenw(d); if (n <= 3) return; if (d[n - 1] == '\\') n--; while (n > 3 && d[n - 1] != '\\') n--; if (n > 3) n--; d[n] = 0; }
static int go(u32 h, File *f, const wch *n) {
  wch p[260]; if (same(n, L"..")) { up(f->dir); fill_list(h, f); return 0; } if (n[0] && n[1] == ':' || n[0] == '\\') put_text(p, n, 260); else { put_text(p, f->dir, 260); add_name(p, n); }
  wch full[260]; GetFullPathNameW(p, 260, full, NULL); u32 a = GetFileAttributesW(full); if (a != ~0u && a & 16) { put_text(f->dir, full, 260); int k = lenw(f->dir); if (k > 3 && f->dir[k - 1] == '\\') f->dir[k - 1] = 0; SetDlgItemTextW(h, 101, L""); fill_list(h, f); return 0; }
  int star = 0; for (const wch *q = n; *q; q++) star |= *q == '*' || *q == '?'; if (star) return 0; u32 fl = f->raw[13]; const wch *base = full; for (const wch *q = full; *q; q++) if (*q == '\\') base = q + 1; int dot = 0; for (const wch *q = base; *q; q++) dot |= *q == '.';
  if (!dot && a == ~0u) { wch *e = take((void *)f->raw[15], f->uni); wch pe[20] = {0}; const wch *pat = nth(f->filter, 2 * MAX(0, (int)SendDlgItemMessageW(h, 102, 0x147, 0, 0)) + 1); if (f->raw[15]) { if (pat && pat[0] == '*' && pat[1] == '.' && pat[2] != '*') { int k = 0; for (pat += 2; *pat && *pat != ';' && k < 18; pat++) pe[k++] = *pat; } int k = lenw(full); put_text(full + k, L".", 260 - k); put_text(full + k + 1, pe[0] ? pe : e, 259 - k); a = GetFileAttributesW(full); } release(e); }
  if (!f->save && fl & 0x1000 && a == ~0u) { wch m[400]; put_text(m, full, 260); int k = lenw(m); put_text(m + k, L"\nFile not found.", 60); MessageBoxW(h, m, L"Open", 0x30); return 0; }
  if (f->save && fl & 2 && a != ~0u) { wch m[400]; put_text(m, full, 260); int k = lenw(m); put_text(m + k, L" already exists.\nDo you want to replace it?", 60); if (MessageBoxW(h, m, L"Save As", 0x34) != 6) return 0; }
  put_text(f->out, full, 260); return 1;
}
static int STD file_proc(u32 h, u32 m, u32 a, u32 b) {
  File *f = (File *)GetWindowLongW(h, DLG_USER);
  switch (m) {
    case 0x110: { f = (File *)b; SetWindowLongW(h, DLG_USER, b); int n = 0; for (; nth(f->filter, 2 * n); n++) SendDlgItemMessageW(h, 102, 0x143, 0, (u32)nth(f->filter, 2 * n)); SendDlgItemMessageW(h, 102, 0x14e, f->raw[6] ? f->raw[6] - 1 : 0, 0); SendDlgItemMessageW(h, 100, 0x195, 170, 0); fill_list(h, f); SetDlgItemTextW(h, 101, f->name); if (f->raw[13] & 4) ShowWindow(GetDlgItem(h, 104), 0); SetFocus(GetDlgItem(h, 101)); SendDlgItemMessageW(h, 101, 0xb1, 0, -1); return 0; }
    case 0x2b: { DrawItem *d = (DrawItem *)b; if ((int)d->item < 0) return 1; wch s[260]; SendMessageW(d->h, 0x189, d->item, (u32)s); int dir = SendMessageW(d->h, 0x199, d->item, 0) == 1; fill(d->hdc, d->rc, d->state & 1 ? 0xdbe6fd : 0xffffff); int x = d->rc.l + 5, y = (d->rc.t + d->rc.b) / 2; if (dir) { pill(d->hdc, (Rect){x, y - 6, x + 8, y}, 0xe0a82e, 0xe0a82e, 3); pill(d->hdc, (Rect){x, y - 4, x + 15, y + 6}, 0xf4c451, 0xe0a82e, 3); } else { pill(d->hdc, (Rect){x + 1, y - 7, x + 13, y + 7}, 0xffffff, 0x9aa3b2, 3); for (int i = 0; i < 3; i++) fill(d->hdc, (Rect){x + 4, y - 3 + 3 * i, x + 10, y - 2 + 3 * i}, 0xb3bac6); } Rect r = d->rc; r.l += 25; text(d->hdc, SendMessageW(h, 0x31, 0, 0), C_INK, s, r, 0x8824); return 1; }
    case 0x2c: ((Measure *)b)->h = 19; return 1;
    case 0x111: switch (LO(a)) {
      case 100: { wch s[260] = {0}; int i = SendDlgItemMessageW(h, 100, 0x188, 0, 0); if (i < 0) return 1; SendDlgItemMessageW(h, 100, 0x189, i, (u32)s); int dir = SendDlgItemMessageW(h, 100, 0x199, i, 0); if (a >> 16 == 1 && !dir) SetDlgItemTextW(h, 101, s); if (a >> 16 == 2 && go(h, f, s)) { f->raw = f->raw; f->nf = SendDlgItemMessageW(h, 102, 0x147, 0, 0) + 1; EndDialog(h, 1); } return 1; }
      case 102: if (a >> 16 == 1) fill_list(h, f); return 1; case 105: up(f->dir); fill_list(h, f); return 1;
      case 1: { wch s[260] = {0}; GetDlgItemTextW(h, 101, s, 260); int k = lenw(s); if (k > 1 && s[0] == '"') { for (int i = 1; i < k; i++) s[i - 1] = s[i]; s[k - 1] = 0; if (s[k - 2] == '"') s[k - 2] = 0; } if (!s[0]) { int i = SendDlgItemMessageW(h, 100, 0x188, 0, 0); if (i < 0) return 1; SendDlgItemMessageW(h, 100, 0x189, i, (u32)s); } if (go(h, f, s)) { f->nf = SendDlgItemMessageW(h, 102, 0x147, 0, 0) + 1; EndDialog(h, 1); } return 1; }
      case 2: EndDialog(h, 0); return 1; }
  }
  return 0;
}
static int file_dlg(u32 *p, int uni, int save) {
  NARROW(p, OPENFILE);
  File *f = alloc(sizeof *f); f->raw = p; f->uni = uni; f->save = save; last = 0;
  if (p[3]) { if (uni) f->filter = (wch *)p[3]; else { const char *s = (char *)p[3]; int n = 0; while (s[n] || s[n + 1]) n++; f->filter = alloc(2 * n + 6); for (int i = 0; i < n; i++) f->filter[i] = (u8)s[i]; } }
  wch *n = take((void *)p[7], uni), *d = take((void *)p[11], uni), *t = take((void *)p[12], uni); wch *base = n; if (n) for (wch *q = n; *q; q++) if (*q == '\\') base = q + 1; if (n && base != n) { put_text(f->dir, n, base - n); } else if (d && *d) GetFullPathNameW(d, 260, f->dir, NULL); else GetCurrentDirectoryW(260, f->dir); if (f->dir[0] && f->dir[1] == ':' && !f->dir[2]) put_text(f->dir + 2, L"\\", 2); if (GetFileAttributesW(f->dir) == ~0u) GetCurrentDirectoryW(260, f->dir); if (n) put_text(f->name, base, 260);
  It v[] = {{TXT, L"Look in:", 0, 6, 8, 34, 9, -1}, {EDT, L"", 0x880, 42, 6, 190, 13, 103}, {BTN, L"Up", 0x10000, 236, 6, 34, 13, 105}, {LST, L"", 0x311351 & ~0x100 & ~0x200000 | 0x200, 6, 24, 264, 110, 100}, {TXT, L"File name:", 0, 6, 143, 38, 9, -1}, {EDT, L"", 0x10080, 46, 141, 166, 13, 101}, {TXT, L"Files of type:", 0, 6, 160, 40, 9, -1}, {CMB, L"", 0x210003, 46, 158, 166, 80, 102}, {BTN, save ? L"&Save" : L"&Open", 0x10001, 218, 140, 52, 14, 1}, {BTN, L"Cancel", 0x10000, 218, 158, 52, 14, 2}};
  int r = dlg_run(t && *t ? t : save ? L"Save As" : L"Open", 276, 180, v, countof(v), p[1], file_proc, (u32)f);
  if (r == 1) { int k = lenw(f->out), o = 0, e = 0; for (int i = 0; i < k; i++) if (f->out[i] == '\\') o = i + 1, e = 0; else if (f->out[i] == '.') e = i + 1; if (k + 1 > (int)p[8]) { last = 0x3003; r = 0; if (p[7] && p[8] >= 2) *(u16 *)p[7] = k + 1; } else { give((void *)p[7], f->out, p[8], uni); give((void *)p[9], f->out + o, p[10], uni); p[14] = o | e << 16; p[6] = f->nf; if (!(p[13] & 8)) SetCurrentDirectoryW(f->dir); } } else r = 0;
  release(n); release(d); release(t); if (!uni) release(f->filter); release(f); WIDEN(p, OPENFILE); return r;
}
int API GetOpenFileNameW(u32 *p) { return file_dlg(p, 1, 0); }
int API GetOpenFileNameA(u32 *p) { return file_dlg(p, 0, 0); }
int API GetSaveFileNameW(u32 *p) { return file_dlg(p, 1, 1); }
int API GetSaveFileNameA(u32 *p) { return file_dlg(p, 0, 1); }
i16 API GetFileTitleW(const wch *s, wch *d, u16 n) { const wch *b = s; for (; *s; s++) if (*s == '\\' || *s == '/' || *s == ':') b = s + 1; if (!*b) return -1; if (lenw(b) + 1 > n) return lenw(b) + 1; put_text(d, b, n); return 0; }
i16 API GetFileTitleA(const char *s, char *d, u16 n) { const char *b = s; for (; *s; s++) if (*s == '\\' || *s == '/' || *s == ':') b = s + 1; if (!*b) return -1; u32 k = lena(b) + 1; if (k > n) return k; memcpy(d, b, k); return 0; }

// ---- 색 고르기 ----

static u32 hsv(int h, int s, int v) { int c = v * s / 100, k = h / 60, f = h % 60, x = k & 1 ? c * (60 - f) / 60 : c * f / 60, m = v - c; static const u8 R[] = {2, 1, 0, 0, 1, 2}, G[] = {1, 2, 2, 1, 0, 0}, B[] = {0, 0, 1, 2, 2, 1}; int t[] = {0, x, c}; return (t[R[k]] + m) * 255 / 100 << 16 | (t[G[k]] + m) * 255 / 100 << 8 | (t[B[k]] + m) * 255 / 100; }
static u32 swatch(int i) { int r = i / 12, c = i % 12; return r == 0 ? c * 255 / 11 * 0x10101 : hsv(c * 30, r < 3 ? 35 * r : 100, r < 4 ? 100 : 100 - (r - 3) * 28); }
typedef struct { u32 *raw; u32 now; int quiet; } Color;
static Rect sw_rect(int i) { return (Rect){12 + i % 12 * 24, 12 + i / 12 * 24, 33 + i % 12 * 24, 33 + i / 12 * 24}; }
static void color_show(u32 h, Color *c) { c->quiet = 1; for (int i = 0; i < 3; i++) SetDlgItemInt(h, 10 + i, c->now >> (16 - 8 * i) & 255, 0); c->quiet = 0; InvalidateRect(h, NULL, 0); }
static int STD color_proc(u32 h, u32 m, u32 a, u32 b) {
  Color *c = (Color *)GetWindowLongW(h, DLG_USER);
  switch (m) {
    case 0x110: c = (Color *)b; SetWindowLongW(h, DLG_USER, b); color_show(h, c); return 1;
    case 0xf: { Paint p; u32 dc = BeginPaint(h, &p); for (int i = 0; i < 72; i++) { Rect r = sw_rect(i); u32 v = swatch(i); if (v == c->now) pill(dc, (Rect){r.l - 2, r.t - 2, r.r + 2, r.b + 2}, 0xffffff, C_BLUE, 6); pill(dc, r, v, v == 0xffffff ? 0xc3c9d4 : v, 4); } pill(dc, (Rect){12, 164, 102, 200}, c->now, 0xc3c9d4, 6); EndPaint(h, &p); return 1; }
    case 0x201: for (int i = 0; i < 72; i++) { Rect r = sw_rect(i); if (in_rect(&r, LO(b), HI(b))) { c->now = swatch(i); color_show(h, c); } } return 1; case 0x203: for (int i = 0; i < 72; i++) { Rect r = sw_rect(i); if (in_rect(&r, LO(b), HI(b))) SendMessageW(h, 0x111, 1, 0); } return 1;
    case 0x111: if (LO(a) >= 10 && LO(a) <= 12 && a >> 16 == 0x300 && c && !c->quiet) { c->now = MIN(255, GetDlgItemInt(h, 10, NULL, 0)) << 16 | MIN(255, GetDlgItemInt(h, 11, NULL, 0)) << 8 | MIN(255, GetDlgItemInt(h, 12, NULL, 0)); InvalidateRect(h, NULL, 0); } if (a == 1) EndDialog(h, 1); if (a == 2) EndDialog(h, 0); return 1;
  }
  return 0;
}
int API ChooseColorW(u32 *p) { NARROW(p, COLOR); Color c = {p, p[5] & 1 ? rgb(p[3]) : 0}; last = 0; It v[] = {{TXT, L"R", 0, 74, 103, 8, 9, -1}, {EDT, L"", 0x12080, 82, 101, 22, 13, 10}, {TXT, L"G", 0, 108, 103, 8, 9, -1}, {EDT, L"", 0x12080, 116, 101, 22, 13, 11}, {TXT, L"B", 0, 142, 103, 8, 9, -1}, {EDT, L"", 0x12080, 150, 101, 22, 13, 12}, {BTN, L"OK", 0x10001, 90, 128, 50, 14, 1}, {BTN, L"Cancel", 0x10000, 144, 128, 50, 14, 2}}; int r = dlg_run(L"Color", 202, 150, v, countof(v), p[1], color_proc, (u32)&c); if (r == 1) p[3] = rgb(c.now); WIDEN(p, COLOR); return r == 1; }
int API ChooseColorA(u32 *p) { return ChooseColorW(p); }

// ---- 글꼴 고르기 ----

typedef struct { u32 *raw; int uni; u32 lf[23]; u32 font; int pt; } Font;
static int STD font_add(const u32 *lf, const void *tm, u32 ty, u32 h) { const wch *s = (wch *)(lf + 7); if (*s != '@' && (int)SendDlgItemMessageW(h, 20, 0x1a2, -1, (u32)s) < 0) SendDlgItemMessageW(h, 20, 0x180, 0, (u32)s); return 1; }
static void font_now(u32 h, Font *f) { wch s[32]; int i = SendDlgItemMessageW(h, 20, 0x188, 0, 0); if (i >= 0) SendDlgItemMessageW(h, 20, 0x189, i, (u32)(f->lf + 7)); i = SendDlgItemMessageW(h, 21, 0x188, 0, 0); f->lf[4] = i & 1 ? 700 : 400; ((u8 *)f->lf)[20] = i >= 2; ((u8 *)f->lf)[21] = SendDlgItemMessageW(h, 23, 0xf0, 0, 0); ((u8 *)f->lf)[22] = SendDlgItemMessageW(h, 24, 0xf0, 0, 0); GetDlgItemTextW(h, 22, s, 32); int v = 0; for (wch *q = s; *q >= '0' && *q <= '9'; q++) v = v * 10 + *q - '0'; f->pt = v ? v : 10; f->lf[0] = -MulDiv(f->pt, 96, 72); if (f->font) DeleteObject(f->font); f->font = CreateFontIndirectW(f->lf); SendDlgItemMessageW(h, 25, 0x30, f->font, 1); }
static int STD font_proc(u32 h, u32 m, u32 a, u32 b) {
  Font *f = (Font *)GetWindowLongW(h, DLG_USER);
  switch (m) {
    case 0x110: { f = (Font *)b; SetWindowLongW(h, DLG_USER, b); u32 dc = GetDC(h), any[23] = {0}; ((u8 *)any)[23] = 1; EnumFontFamiliesExW(dc, any, font_add, h, 0); ReleaseDC(h, dc); static const wch *const S[] = {L"Regular", L"Bold", L"Italic", L"Bold Italic"}; for (int i = 0; i < 4; i++) SendDlgItemMessageW(h, 21, 0x180, 0, (u32)S[i]); static const u8 P[] = {8, 9, 10, 11, 12, 14, 16, 18, 20, 22, 24, 26, 28, 36, 48, 72}; for (int i = 0; i < 16; i++) { wch s[4] = {0}; int n = 0; if (P[i] > 9) s[n++] = '0' + P[i] / 10; s[n] = '0' + P[i] % 10; SendDlgItemMessageW(h, 26, 0x180, 0, (u32)s); } int i = SendDlgItemMessageW(h, 20, 0x1a2, -1, (u32)(f->lf + 7)); SendDlgItemMessageW(h, 20, 0x186, MAX(0, i), 0); SendDlgItemMessageW(h, 21, 0x186, (f->lf[4] >= 600 ? 1 : 0) | (((u8 *)f->lf)[20] ? 2 : 0), 0); SetDlgItemInt(h, 22, f->pt, 0); SendDlgItemMessageW(h, 23, 0xf1, ((u8 *)f->lf)[21], 0); SendDlgItemMessageW(h, 24, 0xf1, ((u8 *)f->lf)[22], 0); if (!(f->raw[5] & 0x100)) { ShowWindow(GetDlgItem(h, 23), 0); ShowWindow(GetDlgItem(h, 24), 0); } font_now(h, f); return 1; }
    case 0x111: if (LO(a) == 26 && a >> 16 == 1) { wch s[8]; SendDlgItemMessageW(h, 26, 0x189, SendDlgItemMessageW(h, 26, 0x188, 0, 0), (u32)s); SetDlgItemTextW(h, 22, s); } if (LO(a) >= 20 && LO(a) <= 26 && f && (a >> 16 == 1 || a >> 16 == 0x300 || LO(a) == 23 || LO(a) == 24)) font_now(h, f); if (a == 1) { font_now(h, f); EndDialog(h, 1); } if (a == 2) EndDialog(h, 0); return 1;
  }
  return 0;
}
static int font_dlg(u32 *p, int uni) {
  NARROW(p, FONT);
  Font f = {p, uni}; last = 0; if (p[5] & 0x40) { memcpy(f.lf, (void *)p[3], uni ? 92 : 28); if (!uni) { wch *w = wide((char *)(p[3] + 28)); put_text((wch *)(f.lf + 7), w, 32); release(w); } } else put_text((wch *)(f.lf + 7), L"Tahoma", 32); int hh = f.lf[0]; if (hh < 0) hh = -hh; f.pt = hh ? MulDiv(hh, 72, 96) : 10; if (!f.lf[4]) f.lf[4] = 400;
  It v[] = {{TXT, L"&Font:", 0, 6, 6, 60, 9, -1}, {LST, L"", 0x210003, 6, 17, 96, 78, 20}, {TXT, L"Font st&yle:", 0, 108, 6, 50, 9, -1}, {LST, L"", 0x210001, 108, 17, 62, 78, 21}, {TXT, L"&Size:", 0, 176, 6, 30, 9, -1}, {EDT, L"", 0x12080, 176, 17, 34, 13, 22}, {LST, L"", 0x210001, 176, 32, 34, 63, 26}, {BTN, L"Stri&keout", 0x10003, 6, 104, 60, 10, 23}, {BTN, L"&Underline", 0x10003, 6, 118, 60, 10, 24}, {TXT, L"AaBbYyZz 가나다 123", 0x201 | 0x800000, 72, 102, 138, 36, 25}, {BTN, L"OK", 0x10001, 106, 146, 50, 14, 1}, {BTN, L"Cancel", 0x10000, 160, 146, 50, 14, 2}};
  int r = dlg_run(L"Font", 216, 166, v, countof(v), p[1], font_proc, (u32)&f); if (r == 1) { u8 *d = (u8 *)p[3]; memcpy(d, f.lf, uni ? 92 : 28); if (!uni) give(d + 28, (wch *)(f.lf + 7), 32, 0); p[4] = f.pt * 10; } if (f.font) DeleteObject(f.font); WIDEN(p, FONT); return r == 1;
}
int API ChooseFontW(u32 *p) { return font_dlg(p, 1); }
int API ChooseFontA(u32 *p) { return font_dlg(p, 0); }

// ---- 찾기와 바꾸기 ----
// FINDREPLACE: 크기, 주인, 인스턴스, 깃발, 찾을 말, 바꿀 말, 두 길이(16비트씩)

typedef struct { u32 *raw; int uni, repl; } Seek;
static int STD seek_proc(u32 h, u32 m, u32 a, u32 b) {
  Seek *s = (Seek *)GetWindowLongW(h, DLG_USER); static u32 msg; if (!msg) msg = RegisterWindowMessageW(L"commdlg_FindReplace");
  switch (m) {
    case 0x110: { s = (Seek *)b; SetWindowLongW(h, DLG_USER, b); u32 *p = s->raw; NARROW(p, SEEK); wch *w = take((void *)p[4], s->uni); SetDlgItemTextW(h, 30, w ? w : L""); release(w); if (s->repl) { w = take((void *)p[5], s->uni); SetDlgItemTextW(h, 31, w ? w : L""); release(w); } SendDlgItemMessageW(h, 32, 0xf1, !!(p[3] & 2), 0); SendDlgItemMessageW(h, 33, 0xf1, !!(p[3] & 4), 0); if (!s->repl) SendDlgItemMessageW(h, p[3] & 1 ? 35 : 34, 0xf1, 1, 0); if (p[3] & 0x4000) ShowWindow(GetDlgItem(h, 34), 0), ShowWindow(GetDlgItem(h, 35), 0); if (p[3] & 0x10000) ShowWindow(GetDlgItem(h, 32), 0); if (p[3] & 0x8000) ShowWindow(GetDlgItem(h, 33), 0); return 1; }
    case 0x111: { int id = LO(a); if (id != 1 && id != 2 && id != 36 && id != 37) return 0; u32 *p = s->raw; NARROW(p, SEEK); p[3] &= ~(0x7f); if (id == 2) p[3] |= 0x40; else { wch t[512] = {0}; GetDlgItemTextW(h, 30, t, 512); give((void *)p[4], t, p[6] & 0xffff, s->uni); if (!t[0]) return 1; if (s->repl) { GetDlgItemTextW(h, 31, t, 512); give((void *)p[5], t, p[6] >> 16, s->uni); } p[3] |= (id == 1 ? 8 : id == 36 ? 0x10 : 0x20) | (s->repl || SendDlgItemMessageW(h, 35, 0xf0, 0, 0) ? 1 : 0) | (SendDlgItemMessageW(h, 32, 0xf0, 0, 0) ? 2 : 0) | (SendDlgItemMessageW(h, 33, 0xf0, 0, 0) ? 4 : 0); } u32 to = p[1]; WIDEN(p, SEEK); SendMessageW(to, msg, 0, (u32)s->raw); if (id == 2) DestroyWindow(h); return 1; }
    case 0x82: release(s); SetWindowLongW(h, DLG_USER, 0); return 0;
  }
  return 0;
}
static u32 seek_dlg(u32 *p, int uni, int repl) {
  Seek *s = alloc(sizeof *s); *s = (Seek){p, uni, repl}; last = 0;
  It f[] = {{TXT, L"Fi&nd what:", 0, 6, 8, 40, 9, -1}, {EDT, L"", 0x10080, 48, 6, 124, 13, 30}, {BTN, L"Match &whole word only", 0x10003, 6, 26, 100, 10, 32}, {BTN, L"Match &case", 0x10003, 6, 40, 60, 10, 33}, {BTN, L"&Up", 0x20009, 112, 26, 26, 10, 34}, {BTN, L"&Down", 0x9, 140, 26, 32, 10, 35}, {BTN, L"&Find Next", 0x10001, 178, 6, 50, 14, 1}, {BTN, L"Cancel", 0x10000, 178, 24, 50, 14, 2}};
  It r[] = {{TXT, L"Fi&nd what:", 0, 6, 8, 44, 9, -1}, {EDT, L"", 0x10080, 54, 6, 118, 13, 30}, {TXT, L"Re&place with:", 0, 6, 26, 46, 9, -1}, {EDT, L"", 0x10080, 54, 24, 118, 13, 31}, {BTN, L"Match &whole word only", 0x10003, 6, 46, 100, 10, 32}, {BTN, L"Match &case", 0x10003, 6, 60, 60, 10, 33}, {BTN, L"&Find Next", 0x10001, 178, 6, 50, 14, 1}, {BTN, L"&Replace", 0x10000, 178, 23, 50, 14, 36}, {BTN, L"Replace &All", 0x10000, 178, 40, 50, 14, 37}, {BTN, L"Cancel", 0x10000, 178, 57, 50, 14, 2}};
  void *t = repl ? dlg_make(L"Replace", 0x90c80880, 234, 78, r, countof(r)) : dlg_make(L"Find", 0x90c80880, 234, 56, f, countof(f)); u32 h = CreateDialogIndirectParamW(0, t, ((uptr *)p)[1], seek_proc, (u32)s); release(t); return h;
}
u32 API FindTextW(u32 *p) { return seek_dlg(p, 1, 0); }
u32 API FindTextA(u32 *p) { return seek_dlg(p, 0, 0); }
u32 API ReplaceTextW(u32 *p) { return seek_dlg(p, 1, 1); }
u32 API ReplaceTextA(u32 *p) { return seek_dlg(p, 0, 1); }

// ---- 인쇄. 이 PC에는 프린터가 없다 ----

static int no_printer(u32 owner, int quiet) { last = 0x1008; if (!quiet) MessageBoxW(owner, L"No printer is installed on this PC.", L"Print", 0x30); return 0; }
int API PrintDlgW(u32 *p) { NARROW(p, "#ppppd"); return no_printer(p[1], p[5] & 0x400 || ((u8 *)p)[21] & 4); }
int API PrintDlgA(u32 *p) { return PrintDlgW(p); }
u32 API PrintDlgExW(u32 *p) { return 0x80004005; }
int API PageSetupDlgW(u32 *p) { NARROW(p, "#pppd"); return no_printer(p[1], p[4] & 0x400); }
int API PageSetupDlgA(u32 *p) { return PageSetupDlgW(p); }
int API DllMain(u32 h, u32 why, void *r) { return 1; }
