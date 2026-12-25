// user32와 comctl32가 함께 쓰는 그리기 도우미. 색은 0xRRGGBB로 적는다.
#pragma once
#define C_FRAME 0xf0f2f6
#define C_LINE 0xc3c9d4
#define C_INK 0x23272f
#define C_DIM 0x8b93a1
#define C_BLUE 0x2f6fed
static u32 rgb(u32 v) { return (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff); }
static int in_rect(const Rect *r, int x, int y) { return x >= r->l && x < r->r && y >= r->t && y < r->b; }
static Rect inset(Rect r, int d) { return (Rect){r.l + d, r.t + d, r.r - d, r.b - d}; }
static void fill(u32 dc, Rect r, u32 c) { ZhFillColor(dc, &r, rgb(c)); }
static void box(u32 dc, Rect r, u32 c) { fill(dc, (Rect){r.l, r.t, r.r, r.t + 1}, c); fill(dc, (Rect){r.l, r.b - 1, r.r, r.b}, c); fill(dc, (Rect){r.l, r.t + 1, r.l + 1, r.b - 1}, c); fill(dc, (Rect){r.r - 1, r.t + 1, r.r, r.b - 1}, c); }
/** 모서리가 둥근 칸 */
static void pill(u32 dc, Rect r, u32 in, u32 line, int round) {
  u32 b = CreateSolidBrush(rgb(in)), p = CreatePen(0, 1, rgb(line)), ob = SelectObject(dc, b), op = SelectObject(dc, p);
  RoundRect(dc, r.l, r.t, r.r, r.b, round, round);
  SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
}
static void lines(u32 dc, u32 c, int w, const Pt *v, int n) { u32 p = CreatePen(0, w, rgb(c)), o = SelectObject(dc, p); Polyline(dc, v, n); SelectObject(dc, o); DeleteObject(p); }
/** 삼각형 화살표. way: 0 위, 1 아래, 2 왼쪽, 3 오른쪽 */
static void arrow(u32 dc, Rect r, int way, u32 c, int s) {
  int x = (r.l + r.r) / 2, y = (r.t + r.b) / 2;
  for (int i = 0; i < s; i++) { int k = way & 1 ? s - 1 - i : i; if (way < 2) fill(dc, (Rect){x - k, y - s / 2 + i, x + k + 1, y - s / 2 + i + 1}, c); else fill(dc, (Rect){x - s / 2 + i, y - k, x - s / 2 + i + 1, y + k + 1}, c); }
}
static void text(u32 dc, u32 font, u32 c, const wch *s, Rect r, u32 f) { u32 o = SelectObject(dc, font), k = SetTextColor(dc, rgb(c)); int b = SetBkMode(dc, 1); DrawTextW(dc, s, -1, &r, f); SetBkMode(dc, b); SetTextColor(dc, k); SelectObject(dc, o); }
