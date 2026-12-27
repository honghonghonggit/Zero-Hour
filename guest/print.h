// printf 계열의 서식 처리. msvcrt와 kernel32(FormatMessage), user32(wsprintf)가 함께 쓴다.

// 받는 곳: 바이트 버퍼 b, 두 바이트 글자 버퍼 w, 또는 한 글자씩 넘길 함수 put
typedef struct { char *b; wch *w; u32 cap, n; void (*put)(void *, int); void *arg; int exp2; } Out;
static void out(Out *o, int c) {
  if (o->put) o->put(o->arg, c);
  else if (o->n < o->cap) { if (o->w) o->w[o->n] = c; else o->b[o->n] = c < 256 ? c : '?'; }
  o->n++;
}
static int p_low(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int p_digit(int c) { return c >= '0' && c <= '9'; }
// 실수를 십진수로. 큰 정수 계산으로 한 자리도 틀리지 않게 한다. d에 자릿수를, 지수를 돌려준다(값 = 0.d1d2… × 10^지수).
static int digits(double v, char *d, int *count) {
  u32 big[120];
  u64 b = *(u64 *)&v, m = b & ((1ull << 52) - 1);
  int e = b >> 52 & 0x7ff;
  if (e) m |= 1ull << 52; else e = 1;
  e -= 1075;
  if (!m) { d[0] = 0; *count = 0; return 0; }
  int n = 0, point = 0;
  for (u64 t = m; t; t /= 1000000000) big[n++] = t % 1000000000;
  for (int i = 0; i < e; i++) {
    u32 c = 0;
    for (int j = 0; j < n; j++) { u32 x = big[j] * 2 + c; c = x >= 1000000000; big[j] = c ? x - 1000000000 : x; }
    if (c) big[n++] = c;
  }
  // 2로 나누는 대신 5를 곱하고 소수점을 한 자리씩 옮긴다.
  for (int i = 0; i < -e; i++) {
    u32 c = 0;
    for (int j = 0; j < n; j++) { u64 x = (u64)big[j] * 5 + c; c = x / 1000000000; big[j] = x % 1000000000; }
    if (c) big[n++] = c;
    point++;
  }
  int k = 0;
  for (int i = n - 1; i >= 0; i--) {
    char t[9];
    u32 x = big[i];
    for (int j = 8; j >= 0; j--) t[j] = x % 10, x /= 10;
    for (int j = 0; j < 9; j++) if (k || t[j]) d[k++] = t[j];
  }
  *count = k;
  return k - point;
}
// 앞의 keep자리만 남기고 반올림한다. 자리가 하나 늘면 1을 돌려준다.
static int round_at(char *d, int *n, int keep) {
  if (keep >= *n) return 0;
  if (keep < 0) { *n = 0; return 0; }
  int up = d[keep] >= 5;
  *n = keep;
  if (!up) return 0;
  int i = keep - 1;
  while (i >= 0 && d[i] == 9) d[i--] = 0;
  if (i >= 0) { d[i]++; return 0; }
  for (i = keep; i > 0; i--) d[i] = d[i - 1];
  d[0] = 1;
  *n = keep + 1;
  return 1;
}
// 스레드가 여럿일 수 있어서 임시 자리는 모두 스택에 둔다.
static int fmt_float(char *s, double v, int prec, char c, int alt, int exp2) {
  char dbuf[1100];
  u64 b = *(u64 *)&v;
  char *p = s;
  int n, lc = p_low(c);
  if ((b >> 52 & 0x7ff) == 0x7ff) {
    const char *t = exp2 ? (b << 12 ? (b >> 63 && !(b << 13) ? "nan(ind)" : "nan") : "inf") : b << 12 ? (b >> 63 && !(b << 13) ? "1.#IND" : "1.#QNAN") : "1.#INF";
    u32 k = 0;
    while (t[k]) *p++ = t[k++];
    return p - s;
  }
  if (prec < 0) prec = 6;
  int e = digits(v, dbuf, &n);
  if (lc == 'g') {
    if (!prec) prec = 1;
    int e2 = e;
    if (n) e2 += round_at(dbuf, &n, prec);
    else e2 = 1;
    int sci = e2 - 1 < -4 || e2 - 1 >= prec;
    if (!alt) while (n && !dbuf[n - 1]) n--;
    if (sci) {
      lc = 'e'; prec = alt ? prec - 1 : n ? n - 1 : 0;
    } else {
      lc = 'f'; prec = alt ? prec - e2 : n > e2 ? n - e2 : 0;
    }
    e = e2;
    if (!n) e = 1;
  }
  if (lc == 'e') {
    e += round_at(dbuf, &n, prec + 1);
    *p++ = '0' + (n ? dbuf[0] : 0);
    if (prec || alt) *p++ = '.';
    for (int i = 1; i <= prec; i++) *p++ = '0' + (i < n ? dbuf[i] : 0);
    int x = n ? e - 1 : 0;
    *p++ = c == 'g' || c == 'e' ? 'e' : 'E';
    *p++ = x < 0 ? '-' : '+';
    if (x < 0) x = -x;
    if (x > 99 || !exp2) *p++ = '0' + x / 100;
    *p++ = '0' + x / 10 % 10; *p++ = '0' + x % 10; // 옛 msvcrt는 지수를 세 자리로 쓴다
    return p - s;
  }
  e += round_at(dbuf, &n, e + prec);
  if (e <= 0) *p++ = '0';
  for (int i = 0; i < e; i++) *p++ = '0' + (i < n ? dbuf[i] : 0);
  if (prec || alt) *p++ = '.';
  for (int i = e; i < e + prec; i++) *p++ = '0' + (i >= 0 && i < n ? dbuf[i] : 0);
  return p - s;
}
// wide: 서식 글자가 두 바이트인가. %s의 뜻도 함께 바뀐다.
static void format_text(Out *o, const void *fmt, int wide, va_list ap) {
  char fbuf[1500];
#define AT(i) (wide ? ((const wch *)fmt)[i] : ((const u8 *)fmt)[i])
  for (u32 i = 0; AT(i); i++) {
    int c = AT(i);
    if (c != '%') { out(o, c); continue; }
    int left = 0, plus = 0, space = 0, alt = 0, zero = 0, w = 0, prec = -1, sz = 4;
    for (;; ) {
      c = AT(++i);
      if (c == '-') left = 1; else if (c == '+') plus = 1; else if (c == ' ') space = 1; else if (c == '#') alt = 1; else if (c == '0') zero = 1; else break;
    }
    if (c == '*') { w = va_arg(ap, int); if (w < 0) left = 1, w = -w; c = AT(++i); }
    else while (p_digit(c)) w = w * 10 + c - '0', c = AT(++i);
    if (c == '.') {
      prec = 0; c = AT(++i);
      if (c == '*') { prec = va_arg(ap, int); c = AT(++i); }
      else while (p_digit(c)) prec = prec * 10 + c - '0', c = AT(++i);
    }
    int str_wide = wide;
    for (;; c = AT(++i)) {
      if (c == 'h') sz = sz == 2 ? 1 : 2, str_wide = 0;
      else if (c == 'l') sz = sz == 5 ? 8 : 5, str_wide = 1;
      else if (c == 'w') str_wide = 1;
      else if (c == 'I' && AT(i + 1) == '6' && AT(i + 2) == '4') sz = 8, i += 2;
      else if (c == 'I' && AT(i + 1) == '3' && AT(i + 2) == '2') i += 2;
      else if (c == 'z' || c == 't' || c == 'j' || c == 'I' && sizeof(uptr) == 8) sz = PICK(sz, 8);
      else if (c == 'L' || c == 'q') sz = c == 'q' ? 8 : sz;
      else break;
    }
    if (!c) break;
    if (sz == 5) sz = 4;
    char sign = 0;
    const void *s = NULL;
    int n = 0, zeros = 0, sw = 0;
    const char *pre = "";
    u64 v = 0;
    switch (c) {
    case '%': out(o, '%'); continue;
    case 'n': *va_arg(ap, int *) = o->n; continue;
    case 'C': str_wide = !wide; // 아래로 이어짐
    case 'c': *(wch *)fbuf = va_arg(ap, int); s = fbuf; n = 1; sw = str_wide; zero = 0; break;
    case 'S': str_wide = !wide; // 아래로 이어짐
    case 's':
      s = va_arg(ap, void *); sw = str_wide;
      if (!s) s = "(null)", sw = 0;
      zero = 0;
#ifdef P_NARROW
      if (sw && !wide) s = P_NARROW((wch *)s, prec), sw = 0;
#endif
      while ((prec < 0 || n < prec) && (sw ? ((wch *)s)[n] : ((char *)s)[n])) n++;
      break;
    case 'd': case 'i': {
      i64 x = sz == 8 ? va_arg(ap, i64) : va_arg(ap, int);
      if (sz == 2) x = (short)x; if (sz == 1) x = (signed char)x;
      sign = x < 0 ? '-' : plus ? '+' : space ? ' ' : 0;
      v = x < 0 ? -(u64)x : x;
      goto num; }
    case 'p': prec = PICK(8, 16); c = 'X'; v = va_arg(ap, uptr); goto num;
    case 'u': case 'x': case 'X': case 'o':
      v = sz == 8 ? va_arg(ap, u64) : va_arg(ap, u32);
      if (sz == 2) v = (wch)v; if (sz == 1) v = (u8)v;
      if (alt && v && p_low(c) == 'x') pre = c == 'x' ? "0x" : "0X";
      if (alt && c == 'o') pre = "0";
    num: {
      u32 base = c == 'o' ? 8 : p_low(c) == 'x' ? 16 : 10;
      char *e = fbuf + 80, *p = e;
      do { u32 d = v % base; *--p = d < 10 ? '0' + d : (c == 'x' ? 'a' : 'A') + d - 10; v /= base; } while (v);
      n = e - p; s = p;
      if (!prec && n == 1 && *p == '0') n = 0;
      if (prec > n) zeros = prec - n;
      if (prec >= 0) zero = 0;
      break; }
    case 'f': case 'e': case 'E': case 'g': case 'G': {
      double x = va_arg(ap, double);
      sign = *(u64 *)&x >> 63 ? '-' : plus ? '+' : space ? ' ' : 0;
      if (prec > 1000) prec = 1000;
      n = fmt_float(fbuf, x, prec, c, alt, o->exp2); s = fbuf;
      break; }
    default: out(o, c); continue;
    }
    int pl = (*pre ? pre[1] ? 2 : 1 : 0), pad = w - n - zeros - pl - !!sign;
    if (zero && !left && pad > 0) zeros += pad, pad = 0;
    if (!left) while (pad-- > 0) out(o, ' ');
    if (sign) out(o, sign);
    for (int j = 0; j < pl; j++) out(o, pre[j]);
    while (zeros--) out(o, '0');
    for (int j = 0; j < n; j++) out(o, sw ? ((wch *)s)[j] : ((u8 *)s)[j]);
    if (left) while (pad-- > 0) out(o, ' ');
  }
}
