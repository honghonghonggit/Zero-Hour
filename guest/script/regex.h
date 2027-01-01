// 정규식. 읽어서 작은 명령들로 바꾸고, 안 맞으면 되돌아가며 맞춰 본다.
enum { R_CHAR, R_ANY, R_SET, R_SPLIT, R_JMP, R_SAVE, R_BOL, R_EOL, R_WB, R_NWB, R_BACK, R_LOOK, R_NLOOK, R_DONE, R_ZERO, R_LOOP, R_BODY, R_END, R_RANGE };
typedef struct { u16 *r; u32 n, cap; int neg; u32 low[8]; } Set; // r: 처음과 끝이 번갈아. low: 앞 256자는 표로
typedef struct Re { u32 *c, n, cap; Set *sets; u32 nsets; u32 caps, regs; int flags, refs; } Re; // regs: 잡은 자리와 반복 횟수를 담는 칸 수
typedef struct { Re *re; const u16 *p; u32 i, n, total; } Rp;
static void re_free(Re *r) { if (!r || --r->refs > 0) return; for (u32 i = 0; i < r->nsets; i++) free(r->sets[i].r); free(r->sets); free(r->c); free(r); }

#define MAPN(t) LEN(t)
static u32 map_ch(const u16 (*t)[4], int n, u32 c) { int a = 0, b = n; while (a < b) { int m = (a + b) / 2; if (c > t[m][1]) a = m + 1; else if (c < t[m][0]) b = m; else return (c - t[m][0]) % t[m][2] ? c : (c + t[m][3]) & 0xffff; } return c; }
static u32 up1(u32 c) { return c < 128 ? (c - 'a' < 26u ? c - 32 : c) : map_ch(UPPER, LEN(UPPER), c); }
static u32 low1(u32 c) { return c < 128 ? (c - 'A' < 26u ? c + 32 : c) : map_ch(LOWER, LEN(LOWER), c); }
static u32 canon(u32 c) { if (c < 128) return up1(c); for (int i = 0; i < LEN(UPPER_LONG); i++) if (UPPER_LONG[i][0] == c) return c; u32 u = up1(c); return u < 128 ? c : u; }

static NORETURN void re_bad(const char *m) { fail("SyntaxError", m); }
static void op(Rp *p, u32 x) { Re *r = p->re; if (r->n == r->cap) r->c = grow(r->c, (r->cap = r->cap ? r->cap * 2 : 32) * 4); r->c[r->n++] = x; }
static void insert(Rp *p, u32 at, int k) { for (int i = 0; i < k; i++) op(p, 0); memmove(p->re->c + at + k, p->re->c + at, (p->re->n - at - k) * 4); }
static void range(Set *s, u32 a, u32 b) { if (s->n + 2 > s->cap) s->r = grow(s->r, (s->cap = s->cap ? s->cap * 2 : 8) * 2); s->r[s->n++] = a; s->r[s->n++] = b; }
static int by_lo(const void *a, const void *b) { return *(const u16 *)a - *(const u16 *)b; }
static void tidy(Set *s) { u32 j = 0; qsort(s->r, s->n / 2, 4, by_lo); for (u32 i = 0; i < s->n; i += 2) if (j && s->r[i] <= s->r[j - 1] + 1) { if (s->r[i + 1] > s->r[j - 1]) s->r[j - 1] = s->r[i + 1]; } else { s->r[j] = s->r[i]; s->r[j + 1] = s->r[i + 1]; j += 2; } s->n = j; }
static void invert(Set *s, Set *to) { tidy(s); u32 at = 0; for (u32 i = 0; i < s->n; i += 2) { if (s->r[i] > at) range(to, at, s->r[i] - 1); at = s->r[i + 1] + 1; } if (at <= 0xffff) range(to, at, 0xffff); }
static void klass(Set *to, u32 c) {
  Set s = {0};
  switch (c | 32) {
    case 'd': range(&s, '0', '9'); break;
    case 'w': range(&s, '0', '9'); range(&s, 'A', 'Z'); range(&s, '_', '_'); range(&s, 'a', 'z'); break;
    default: if (g_old) { range(&s, 9, 13); range(&s, 32, 32); } else for (u32 i = 0; i < 0x10000; i++) { if (i == 0x200 && !is_ws(i)) i = 0x1600; if (i == 0x3100) i = 0xfe00; if (is_ws(i)) range(&s, i, i); }
  }
  if (c & 32) for (u32 i = 0; i < s.n; i += 2) range(to, s.r[i], s.r[i + 1]); else invert(&s, to);
  free(s.r);
}
static Set *new_set(Rp *p) { Re *r = p->re; r->sets = grow(r->sets, (r->nsets + 1) * sizeof(Set)); memset(&r->sets[r->nsets], 0, sizeof(Set)); return &r->sets[r->nsets++]; }
static void end_set(Rp *p, Set *s) {
  tidy(s);
  if (p->re->flags & 2) { u32 n = s->n; for (u32 i = 0; i < n; i += 2) for (u32 c = s->r[i], e = s->r[i + 1]; c <= e; c++) { u32 u = canon(c); if (u != c) { if (s->n > n && s->r[s->n - 1] + 1 == u) s->r[s->n - 1] = u; else if (s->n == n || s->r[s->n - 1] != u) range(s, u, u); } } tidy(s); }
  for (u32 i = 0; i < s->n; i += 2) for (u32 c = s->r[i]; c <= s->r[i + 1] && c < 256; c++) s->low[c >> 5] |= 1u << (c & 31);
}
static inline int in_set(const Set *s, u32 c) { int hit; if (c < 256) hit = s->low[c >> 5] >> (c & 31) & 1; else { u32 a = 0, b = s->n / 2; hit = 0; while (a < b) { u32 m = (a + b) / 2; if (c > s->r[m * 2 + 1]) a = m + 1; else if (c < s->r[m * 2]) b = m; else { hit = 1; break; } } } return hit != s->neg; }
#define MORE (p->i < p->n)
/// 역슬래시 다음. 글자 하나면 그 글자를, 묶음이면 -1 - 글자를 돌려준다
static int escape_(Rp *p, int in_class) {
  if (!MORE) re_bad("Syntax error in regular expression");
  u32 c = p->p[p->i++], v = 0;
  switch (c) {
    case 'd': case 'D': case 'w': case 'W': case 's': case 'S': return -1 - (int)c;
    case 'n': return 10; case 't': return 9; case 'r': return 13; case 'f': return 12; case 'v': return 11;
    case 'b': if (in_class) return 8; break;
    case 'c': if (MORE && (is_start(p->p[p->i]) && p->p[p->i] < 128 && p->p[p->i] != '$' && p->p[p->i] != '_')) return p->p[p->i++] & 31; if (in_class && MORE && (p->p[p->i] - '0' < 10u || p->p[p->i] == '_')) return p->p[p->i++] & 31; p->i--; return '\\';
    case 'x': case 'u': { int k = c == 'x' ? 2 : 4; for (int i = 0; i < k; i++) { int h = p->i + i < p->n ? hexv(p->p[p->i + i]) : -1; if (h < 0) return c; v = v * 16 + h; } p->i += k; return v; }
  }
  if (c - '0' < 8u) { v = c - '0'; if (MORE && p->p[p->i] - '0' < 8u) { v = v * 8 + p->p[p->i++] - '0'; if (v < 32 && MORE && p->p[p->i] - '0' < 8u) v = v * 8 + p->p[p->i++] - '0'; } return v; }
  return c;
}
static void re_class(Rp *p) {
  u32 k = p->re->nsets; Set s = {0};
  new_set(p);
  if (MORE && p->p[p->i] == '^') s.neg = 1, p->i++;
  for (int first = 1;; first = 0) {
    if (!MORE) re_bad("Expected ']' in regular expression");
    u32 c = p->p[p->i++]; (void)first;
    if (c == ']') break;
    int a = c == '\\' ? escape_(p, 1) : (int)c;
    if (p->i + 1 < p->n && p->p[p->i] == '-' && p->p[p->i + 1] != ']') {
      p->i++; u32 d = p->p[p->i++]; int b = d == '\\' ? escape_(p, 1) : (int)d;
      if (a >= 0 && b >= 0) { if (a > b) re_bad("Invalid range in character set"); range(&s, a, b); continue; }
      range(&s, '-', '-'); if (b < 0) klass(&s, -1 - b); else range(&s, b, b);
    }
    if (a < 0) klass(&s, -1 - a); else range(&s, a, a);
  }
  end_set(p, &s); p->re->sets[k] = s; op(p, R_SET); op(p, k);
}
static void re_alt(Rp *p);
static u32 re_num(Rp *p) { double v = 0; while (MORE && p->p[p->i] - '0' < 10u) v = v * 10 + p->p[p->i++] - '0'; return v > 4294967294.0 ? ~0u : (u32)v; }
static int braces(Rp *p, u32 *lo, u32 *hi) { // {2,5}처럼 생겼으면 읽고, 아니면 그냥 글자다
  u32 i = p->i++;
  if (MORE && p->p[p->i] - '0' < 10u) { *lo = *hi = re_num(p); if (MORE && p->p[p->i] == ',') { p->i++; *hi = ~0u; if (MORE && p->p[p->i] - '0' < 10u) *hi = re_num(p); } if (MORE && p->p[p->i] == '}') { p->i++; return 1; } }
  p->i = i; return 0;
}
static int re_term(Rp *p) {
  Re *re = p->re; u32 at = re->n, cap0 = re->caps, c = p->p[p->i], lo, hi; int can = 1, one = 1;
  if (c == '|' || c == ')') return 0;
  p->i++;
  switch (c) {
    case '^': op(p, R_BOL); can = 0; break;
    case '$': op(p, R_EOL); can = 0; break;
    case '(': {
      one = 0;
      char here; if (&here < g_bottom) fail("RangeError", "Out of stack space");
      if (MORE && p->p[p->i] == '?') {
        u32 k = p->i + 1 < p->n ? p->p[p->i + 1] : 0;
        if (k != ':' && k != '=' && k != '!') re_bad("Unexpected quantifier");
        p->i += 2;
        if (k == ':') re_alt(p); else { op(p, k == '=' ? R_LOOK : R_NLOOK); op(p, 0); re_alt(p); op(p, R_DONE); re->c[at + 1] = re->n - at; }
      } else { u32 g = ++re->caps; op(p, R_SAVE); op(p, g * 2); re_alt(p); op(p, R_SAVE); op(p, g * 2 + 1); }
      if (!MORE || p->p[p->i] != ')') re_bad("Expected ')' in regular expression");
      p->i++; break;
    }
    case '*': case '+': case '?': re_bad("Unexpected quantifier");
    case '{': p->i--; if (braces(p, &lo, &hi)) re_bad("Unexpected quantifier"); p->i++; op(p, R_CHAR); op(p, c); break;
    case '.': op(p, R_ANY); op(p, 0); break;
    case '[': re_class(p); break;
    case '\\':
      if (MORE && (p->p[p->i] | 32) == 'b') { op(p, p->p[p->i++] == 'b' ? R_WB : R_NWB); can = 0; break; }
      if (MORE && p->p[p->i] - '1' < 9u) {
        u32 i = p->i, g = re_num(p); // 묶음이 그만큼 있으면 앞에서 잡은 것, 없으면 8진수 글자
        if (g <= p->total) { op(p, R_BACK); op(p, g); one = 0; break; }
        p->i = i; if (p->p[i] >= '8') { p->i++; op(p, R_CHAR); op(p, p->p[i]); break; }
      }
      { int x = escape_(p, 0); if (x >= 0) { op(p, R_CHAR); op(p, x); } else { u32 k = re->nsets; Set s = {0}; new_set(p); klass(&s, -1 - x); end_set(p, &s); re->sets[k] = s; op(p, R_SET); op(p, k); } }
      break;
    default: op(p, R_CHAR); op(p, c);
  }
  if (re->n == at) one = 0; else if (re->c[at] == R_CHAR && re->flags & 2) re->c[at + 1] = canon(re->c[at + 1]);
  if (!MORE) return 1;
  c = p->p[p->i];
  if (c == '*') lo = 0, hi = ~0u, p->i++; else if (c == '+') lo = 1, hi = ~0u, p->i++; else if (c == '?') lo = 0, hi = 1, p->i++; else if (c != '{' || !braces(p, &lo, &hi)) return 1;
  if (!can) re_bad("Unexpected quantifier");
  if (lo > hi) re_bad("Syntax error in regular expression");
  int lazy = MORE && p->p[p->i] == '?'; p->i += lazy;
  if (one) { insert(p, at, 4); u32 *q = re->c + at; q[0] = R_RANGE; q[1] = lo; q[2] = hi; q[3] = lazy; return 1; }
  u32 reg = re->regs; re->regs += 2;
  insert(p, at, 12); u32 *q = re->c + at; // 뛸 곳은 모두 제자리에서 얼마나 떨어졌나로 적어서, 앞에 끼워 넣어도 안쪽은 그대로다
  q[0] = R_ZERO; q[1] = reg; q[2] = R_LOOP; q[3] = reg; q[4] = lo; q[5] = hi; q[6] = lazy; q[7] = re->n + 4 - (at + 2); q[8] = R_BODY; q[9] = reg; q[10] = cap0; q[11] = re->caps;
  u32 e = re->n; op(p, R_END); op(p, reg); op(p, lo); op(p, at + 2 - e);
  return 1;
}
static void re_alt(Rp *p) {
  u32 at = p->re->n;
  while (MORE && re_term(p));
  if (!MORE || p->p[p->i] != '|') return;
  p->i++; insert(p, at, 2); op(p, R_JMP); op(p, 0); u32 j = p->re->n;
  p->re->c[at] = R_SPLIT; p->re->c[at + 1] = j - at;
  re_alt(p); p->re->c[j - 1] = p->re->n - (j - 2);
}
static Re *re_compile(const u16 *s, u32 n, int flags) {
  Re *re = more(sizeof *re); Rp p = {re, s, 0, n, 0}; int in = 0;
  for (u32 i = 0; i < n; i++) { if (s[i] == '\\') i++; else if (s[i] == '[') in = 1; else if (s[i] == ']') in = 0; else if (s[i] == '(' && !in && !(i + 1 < n && s[i + 1] == '?')) p.total++; }
  re->flags = flags; re->refs = 1; re->regs = (p.total + 1) * 2;
  re_alt(&p);
  if (p.i < n) re_bad(s[p.i] == ')' ? "Syntax error in regular expression" : "Unexpected quantifier");
  op(&p, R_DONE);
  return re;
}

typedef struct { u32 pc, at, undo, lo, kind; } Bt; // kind: 0 그대로, 1 탐욕스러운 RANGE(한 글자씩 물러남), 2 게으른 RANGE(한 글자씩 더)
typedef struct { Re *re; const u16 *s; u32 n; i32 *r; Bt *b; u32 bn, bc; u32 *un; u32 unn, unc; int busy; } M;
static M g_m; // 되돌아갈 자리를 적는 곳은 다시 쓴다
static inline void set_reg(M *m, u32 i, i32 v) { if (m->unn + 2 > m->unc) m->un = grow(m->un, (m->unc = m->unc ? m->unc * 2 : 256) * 4); m->un[m->unn++] = i; m->un[m->unn++] = m->r[i]; m->r[i] = v; }
static inline void unwind(M *m, u32 to) { while (m->unn > to) { m->unn -= 2; m->r[m->un[m->unn]] = m->un[m->unn + 1]; } }
static inline void back(M *m, u32 pc, u32 at, u32 kind, u32 lo) {
  if (m->bn == m->bc) { if (m->bc > 4 << 20) fail("RangeError", "Out of stack space"); m->b = grow(m->b, (m->bc = m->bc ? m->bc * 2 : 256) * sizeof(Bt)); }
  m->b[m->bn++] = (Bt){pc, at, m->unn, lo, kind};
}
static inline int one_ok(const Re *re, const u32 *c, u32 ch) { if (c[0] == R_ANY) return !is_nl(ch); if (re->flags & 2) ch = canon(ch); return c[0] == R_CHAR ? ch == c[1] : in_set(&re->sets[c[1]], ch); }
static inline int is_word(M *m, i32 i) { if (i < 0 || (u32)i >= m->n) return 0; u32 c = m->s[i]; return c < 128 && c != '$' && is_part(c); }
static int re_run(M *m, u32 pc, u32 at, u32 *end) {
  Re *re = m->re; const u32 *c = re->c; u32 base = m->bn;
  char here; if (&here < g_bottom) fail("RangeError", "Out of stack space");
  for (;;) {
    const u32 *q = c + pc;
    switch (q[0]) {
      case R_CHAR: case R_ANY: case R_SET: if (at >= m->n || !one_ok(re, q, m->s[at])) goto no; at++; pc += 2; continue;
      case R_SPLIT: back(m, pc + q[1], at, 0, 0); pc += 2; continue;
      case R_JMP: pc += q[1]; continue;
      case R_SAVE: set_reg(m, q[1], at); pc += 2; continue;
      case R_BOL: if (at && !(re->flags & 4 && is_nl(m->s[at - 1]))) goto no; pc++; continue;
      case R_EOL: if (at < m->n && !(re->flags & 4 && is_nl(m->s[at]))) goto no; pc++; continue;
      case R_WB: case R_NWB: if ((is_word(m, at - 1) != is_word(m, at)) != (q[0] == R_WB)) goto no; pc++; continue;
      case R_BACK: {
        i32 a = m->r[q[1] * 2], b = m->r[q[1] * 2 + 1]; pc += 2;
        if (a < 0 || b < a) continue;
        if (at + (b - a) > m->n) goto no;
        for (; a < b; a++, at++) if (re->flags & 2 ? canon(m->s[a]) != canon(m->s[at]) : m->s[a] != m->s[at]) goto no;
        continue;
      }
      case R_LOOK: case R_NLOOK: { u32 x, un = m->unn, keep = m->bn; int ok = re_run(m, pc + 2, at, &x); m->bn = keep; if (ok != (q[0] == R_LOOK)) { unwind(m, un); goto no; } if (!ok || q[0] == R_NLOOK) unwind(m, un); pc += q[1]; continue; }
      case R_ZERO: set_reg(m, q[1], 0); pc += 2; continue;
      case R_LOOP: {
        u32 k = m->r[q[1]];
        if (k < q[2]) { pc += 6; continue; }
        if (k >= q[3]) { pc += q[5]; continue; }
        if (q[4]) { back(m, pc + 6, at, 0, 0); pc += q[5]; } else { back(m, pc + q[5], at, 0, 0); pc += 6; }
        continue;
      }
      case R_BODY: set_reg(m, q[1] + 1, at); for (u32 i = q[2] + 1; i <= q[3]; i++) if (m->r[i * 2] >= 0 || m->r[i * 2 + 1] >= 0) { set_reg(m, i * 2, -1); set_reg(m, i * 2 + 1, -1); } pc += 4; continue;
      case R_END: {
        u32 k = m->r[q[1]];
        if (m->r[q[1] + 1] == (i32)at) { if (k >= q[2]) goto no; k = q[2] - 1; } // 아무것도 먹지 않는 반복은 꼭 필요한 만큼만
        set_reg(m, q[1], k + 1); pc += (i32)q[3]; continue;
      }
      case R_RANGE: {
        u32 k = 0, lo = q[1], hi = q[2]; const u32 *w = q + 4;
        u32 lim = q[3] ? lo : hi;
        while (k < lim && at + k < m->n && one_ok(re, w, m->s[at + k])) k++;
        if (k < lo) goto no;
        if (q[3]) { if (lo < hi) back(m, pc, at + k, 2, hi == ~0u ? ~0u : hi - lo); at += k; }
        else { if (k > lo) back(m, pc + 6, at + k, 1, at + lo); at += k; }
        pc += 6; continue;
      }
      case R_DONE: *end = at; return 1;
    }
  no:
    if (m->bn == base) return 0;
    Bt *b = &m->b[m->bn - 1];
    unwind(m, b->undo);
    if (b->kind == 0) { pc = b->pc; at = b->at; m->bn--; }
    else if (b->kind == 1) { pc = b->pc; at = --b->at; if (at == b->lo) m->bn--; }
    else { u32 i = b->at; if (i >= m->n || !b->lo || !one_ok(re, c + b->pc + 4, m->s[i])) { m->bn--; goto no; } b->at = at = i + 1; if (b->lo != ~0u) b->lo--; pc = b->pc + 6; }
  }
}
/// from부터 찾는다. 찾으면 1이고 잡은 자리는 g_m.r에 있다
static int re_exec(Re *re, const u16 *s, u32 n, u32 from) {
  M *m = &g_m; static u32 rc;
  m->re = re; m->s = s; m->n = n;
  if (re->regs > rc) m->r = grow(m->r, (rc = re->regs * 2) * 4);
  u32 first = re->c[0] == R_CHAR && !(re->flags & 2) ? re->c[1] : ~0u;
  for (u32 at = from; at <= n; at++) {
    if (first != ~0u) { while (at < n && s[at] != first) at++; if (at == n) return 0; }
    for (u32 i = 0; i < re->regs; i++) m->r[i] = -1;
    m->bn = m->unn = 0; u32 e;
    if (re_run(m, 0, at, &e)) { m->r[0] = at; m->r[1] = e; return 1; }
    if (re->c[0] == R_BOL && !(re->flags & 4)) return 0;
  }
  return 0;
}
