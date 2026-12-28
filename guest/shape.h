// 64비트 프로그램이 건네는 구조체를 우리 부품이 쓰는 4바이트 칸 배열로 바꾸고, 끝나면 되돌린다.
// 공용 부품의 메시지와 알림은 구조체가 수십 가지인데 차이는 "주소나 핸들 칸이 8바이트"라는 것뿐이다.
// 그래서 부품 안은 32비트 모양 그대로 두고, 들어오고 나가는 문에서만 아래 글자대로 옮긴다. 32비트에서는 아무 일도 하지 않는다.
//   d 4바이트(d20은 스무 칸)  p 주소 한 칸  q 줄을 맞추지 않은 주소  | 8바이트에 맞추기  H 알림 머리말(NMHDR)
//   # 구조체 크기(이보다 뒤는 건드리지 않는다)  ? 앞의 |부터 셌을 때 첫 칸(mask)에 0x80이 있을 때만 있는 4바이트  I HDITEM을 가리키는 주소
#ifdef _WIN64
#define HDITEM "ddppddpdddpd"
#define THIN 192  // 가장 긴 것이 NMTTDISPINFO(47칸)이고 SysLink 알림은 따로 자른다
typedef struct { const char *s; u32 thin, wide, left, base; } Step; // 읽는 중인 자리
/** 다음 칸 하나. 칸의 종류를 주고, 끝이면 0 */
static int step(Step *t, u32 *at_thin, u32 *at_wide) {
  for (;;) {
    if (t->left) { t->left--; *at_thin = t->thin++; *at_wide = t->wide; t->wide += 4; return 'd'; }
    int c = *t->s; if (!c) return 0; t->s++;
    switch (c) {
      case '|': t->wide = (t->wide + 7) & ~7; t->base = t->thin; continue;
      case 'H': case 'p': case 'I': case 'q':
        if (c == 'H') { // 앞의 둘은 8바이트, 번호는 4바이트, 그 뒤 빈 4바이트
          if (t->thin < 2) { t->s--; c = 'p'; } else { *at_thin = t->thin++; *at_wide = t->wide; t->wide += 8; return 'd'; }
        }
        if (c != 'q') t->wide = (t->wide + 7) & ~7;
        *at_thin = t->thin++; *at_wide = t->wide; t->wide += 8; return c;
      case '#': case '?': *at_thin = t->thin++; *at_wide = t->wide; t->wide += 4; return c;
      case 'd': for (; *t->s >= '0' && *t->s <= '9'; t->s++) t->left = t->left * 10 + *t->s - '0'; if (!t->left) t->left = 1; continue;
    }
  }
}
static u32 thin_count(const char *s) { Step t = {s}; u32 a, b; while (step(&t, &a, &b)); return t.thin; }
static u32 wide_size(const char *s) { Step t = {s}; u32 a, b; while (step(&t, &a, &b)); return (t.wide + 7) & ~7; }
/** 넓은 것을 좁게. 다 옮긴 칸 수 */
static u32 to_thin(const char *s, const u8 *w, u32 *n) {
  Step t = {s}; u32 a, b, end = ~0u, k;
  while ((k = step(&t, &a, &b))) {
    if (b + (k == 'p' || k == 'q' || k == 'I' ? 8 : 4) > end) { n[0] = 4 * a; for (; k; k = step(&t, &a, &b)) n[a] = 0; break; } // 크기를 적은 칸도 좁은 쪽의 크기로 바꾼다
    if (k == '#') end = *(u32 *)w;
    if (k == '?' && !(n[t.base] & 0x80)) { n[a] = 0; continue; }
    n[a] = *(u32 *)(w + b);
    if (k == '#') n[a] = 4 * 64;
  }
  return t.thin;
}
/** 좁은 것을 넓게. 달라진 칸만 적어서, 읽기만 하는 구조체와 8바이트를 다 쓰는 값을 망가뜨리지 않는다 */
static void to_wide(const char *s, u8 *w, const u32 *n, u32 limit) {
  Step t = {s}; u32 a, b, k;
  while ((k = step(&t, &a, &b))) {
    int big = k == 'p' || k == 'q' || k == 'I';
    if (b + (big ? 8 : 4) > limit) break;
    if (k == '#' || k == '?' && !(n[t.base] & 0x80) || *(u32 *)(w + b) == n[a]) continue;
    if (big) *(uptr *)(w + b) = WIDE(n[a]); else *(u32 *)(w + b) = n[a];
  }
}
/** 좁은 구조체 안을 가리키던 주소를 넓은 구조체의 같은 칸으로 옮긴다. 거꾸로도 한다(back) */
static void move_inner(const char *s, u8 *w, u32 *n, int back) {
  u32 size = wide_size(s), a, b, k, c, d; Step t = {s};
  while ((k = step(&t, &a, &b))) if (k == 'p') {
    u32 v = back ? *(u32 *)(w + b) : n[a], from = back ? (u32)w : (u32)n, len = back ? size : 4 * thin_count(s);
    if (v < from || v - from >= len) continue;
    Step u = {s}; while (step(&u, &c, &d)) if (back ? d == v - from : 4 * c == v - from) { if (back) n[a] = (u32)(n + c); else *(uptr *)(w + b) = (u32)(w + d); break; }
  }
}
/** 좁은 구조체 n을 넓혀서 보내고, 받는 쪽이 고친 것을 n에 되돌려 받는다 */
static uptr send_wide(const char *s, u32 h, u32 m, uptr a, u32 *n) {
  u8 w[1024], in[128]; u32 size = wide_size(s), x, y, k, *item = NULL; memset(w, 0, size);
  to_wide(s, w, n, size); move_inner(s, w, n, 0);
  Step t = {s}; while ((k = step(&t, &x, &y))) {
    if (k == '#') *(u32 *)(w + y) = size;
    if (k == 'I' && n[x]) { item = (u32 *)n[x]; memset(in, 0, sizeof in); to_wide(HDITEM, in, item, sizeof in); *(uptr *)(w + y) = (u32)in; }
  }
  u32 keep = item ? n[5] : 0;
  uptr r = (SendMessageW)(h, m, a, (u32)w);
  to_thin(s, w, n); move_inner(s, w, n, 1);
  if (item) { to_thin(HDITEM, in, item); n[5] = keep; }
  return r;
}
/** 프로그램이 건넨 넓은 구조체를 좁혀서 f에 주고, f가 고친 칸을 되돌린다 */
static uptr with_thin(const char *s, Proc f, u32 h, u32 m, uptr a, uptr b) {
  u32 n[THIN]; if (!b || (u32)b < 0x10000) return f(h, m, a, b);
  to_thin(s, (u8 *)(u32)b, n); move_inner(s, (u8 *)(u32)b, n, 1);
  uptr r = f(h, m, a, (u32)n);
  move_inner(s, (u8 *)(u32)b, n, 0); to_wide(s, (u8 *)(u32)b, n, *s == '#' ? *(u32 *)(u32)b : ~0u);
  return r;
}
/** 진입 함수의 앞뒤에서 쓴다. NARROW가 좁힌 것을 p로 삼고, WIDEN이 고친 칸을 원래 구조체에 적는다 */
#define NARROW(p, s) const void *p##_was = p; u32 p##_thin[THIN]; to_thin(s, (u8 *)p, p##_thin); p = p##_thin
#define WIDEN(p, s) to_wide(s, (u8 *)p##_was, p##_thin, *(u32 *)p##_was)
#else
#define NARROW(p, s)
#define WIDEN(p, s)
#endif
