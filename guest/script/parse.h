// 소스를 읽어 나무로 만든다. ECMAScript 5와 JScript가 더 받아 주는 것(문장 자리의 함수, 조건부 컴파일)을 읽는다.
enum { N_CONST = 1, N_ID, N_THIS, N_ARR, N_HOLE, N_OBJ, N_PROP, N_RE, N_FN, N_DOT, N_IDX, N_CALL, N_NEW, N_NEG, N_POS, N_NOT, N_BNOT, N_TYPEOF, N_DEL, N_VOID, N_PRE, N_POST, N_BIN, N_AND, N_OR, N_COND, N_ASG, N_ASGOP, N_COMMA,
  N_BLOCK, N_VAR, N_DECL, N_EXPR, N_IF, N_FOR, N_FORIN, N_WHILE, N_DO, N_CONT, N_BRK, N_RET, N_WITH, N_SWITCH, N_CASE, N_LABEL, N_THROW, N_TRY, N_EMPTY, N_FDECL };
enum { B_ADD, B_SUB, B_MUL, B_DIV, B_MOD, B_SHL, B_SHR, B_USHR, B_AND, B_OR, B_XOR, B_LT, B_GT, B_LE, B_GE, B_EQ, B_NE, B_SEQ, B_SNE, B_IN, B_INST };
struct Node {
  u8 t, op, hops, st; // st: 이름을 어디서 찾을지 정했나(run.h의 find)
  u32 pos, slot;
  Node *a, *b, *c, *d, *next, *labels; // labels: 반복문에 붙은 가장 바깥 이름
  Str *s;
  V v;
  Fn *fn;
  struct Re *re;
};
typedef struct { u16 *s; u32 n; Str *name; } Src;
struct Fn {
  Str *name, *hint, **names; // hint: 이름 없는 함수를 처음 담은 변수나 속성의 이름. 범인을 부를 때만 쓴다
  u32 n, cap, np; // 이름 있는 칸의 수, 그중 매개변수
  Node *decls, **last, *body;
  u8 uses_args, has_eval, kind, inner; // kind: 0 함수, 1 프로그램, 2 eval. inner: 안에 함수가 있나
  i32 arg_slot;
  u32 from, to;
  Src *src;
};
#define P2(a, b) ((u32)(a) | (u32)(b) << 8)
#define P3(a, b, c) (P2(a, b) | (u32)(c) << 16)
#define P4(a, b, c, d) (P3(a, b, c) | (u32)(d) << 24)
enum { T_EOF, T_NUM, T_STRING, T_ID, T_KW, T_P };
static const char *const KW[] = {"break", "case", "catch", "continue", "debugger", "default", "delete", "do", "else", "finally", "for", "function", "if", "in", "instanceof", "new", "return", "switch", "this", "throw", "try", "typeof", "var", "void", "while", "with", "null", "true", "false", "class", "const", "enum", "export", "extends", "import", "super", 0};
enum { K_BREAK, K_CASE, K_CATCH, K_CONTINUE, K_DEBUGGER, K_DEFAULT, K_DELETE, K_DO, K_ELSE, K_FINALLY, K_FOR, K_FUNCTION, K_IF, K_IN, K_INSTANCEOF, K_NEW, K_RETURN, K_SWITCH, K_THIS, K_THROW, K_TRY, K_TYPEOF, K_VAR, K_VOID, K_WHILE, K_WITH, K_NULL, K_TRUE, K_FALSE, K_CLASS };
static Str *g_kw[40];
typedef struct Label { struct Label *up; Str *s; int loop; } Label; // loop: 2면 반복문에 붙은 이름
typedef struct {
  Src *src; const u16 *s; u32 i, n;
  int t; u32 p, at, end, nl, esc, before; // 지금 낱말. nl: 앞에 줄바꿈, before: 앞 낱말의 끝
  Str *str; V num;
  Fn *fn; Label *lab; int loops, breaks;
  int depth;
} P;
static int g_old; // 윈도우의 wscript처럼(JScript 5.7). 끄면 ECMAScript 5
static u32 g_errpos; static Src *g_errsrc;
static struct Re *re_compile(const u16 *p, u32 n, int flags);
struct Frame;
static V ev(Node *n, struct Frame *f);
static int truthy(V v);
static struct Frame *cc_frame(void);

static void hint(Node *f, Node *to) { if (f && f->t == N_FN && !f->fn->name) f->fn->hint = to->t == N_ID || to->t == N_DOT || to->t == N_PROP ? to->s : 0; }
static NORETURN void bad(P *p, const char *m) { g_errpos = p->at; g_errsrc = p->src; fail("SyntaxError", m); }
/// 나무는 프로그램이 끝날 때까지 지우지 않는다
static Node *node(P *p, int t) { static Node *pool; static u32 left; if (!left) { pool = more(sizeof(Node) * 256); left = 256; } Node *n = pool++; left--; n->t = t; n->pos = p->at; return n; }
static int in_runs(const u16 (*t)[2], int n, u32 c) { int a = 0, b = n; while (a < b) { int m = (a + b) / 2; if (c > t[m][1]) a = m + 1; else if (c < t[m][0]) b = m; else return 1; } return 0; }
#define LEN(a) ((int)(sizeof(a) / sizeof *(a)))
static int is_start(u32 c) { return c < 128 ? (c | 32) - 'a' < 26u || c == '$' || c == '_' : in_runs(LETTER, LEN(LETTER), c); }
static int is_part(u32 c) { return c < 128 ? is_start(c) || c - '0' < 10u : in_runs(LETTER, LEN(LETTER), c) || in_runs(PART, LEN(PART), c) || c == 0x200c || c == 0x200d; }
static int is_nl(u32 c) { return c == 10 || c == 13 || c == 0x2028 || c == 0x2029; }
static int is_ws(u32 c) { return c == 32 || (c >= 9 && c <= 13) || c == 0xa0 || c == 0xfeff || c == 0x1680 || c == 0x180e || (c >= 0x2000 && c <= 0x200a) || is_nl(c) || c == 0x202f || c == 0x205f || c == 0x3000; }
static int hexv(u32 c) { return c - '0' < 10u ? (int)c - '0' : (c | 32) - 'a' < 6u ? (int)(c | 32) - 'a' + 10 : -1; }
static double dec16(const u16 *s, u32 n) { char b[64], *q = n < 64 ? b : more(n + 1); for (u32 i = 0; i < n; i++) q[i] = (char)s[i]; q[n] = 0; double d = strtod(q, 0); if (q != b) free(q); return d; }

/// 16진수처럼 2의 거듭제곱 진법으로 적은 아주 큰 수. 자르는 자리의 비트를 직접 본다
static double pow2(const u16 *p, u32 n, int bits) {
  int got = 0, ex = 0, sticky = 0; u64 m = 0;
  for (u32 j = 0; j < n; j++) { u32 d = hexv(p[j]); if (p[j] >= 128 || d > 15) d = (p[j] | 32) - 'a' + 10; for (int b = bits; b--;) { int x = d >> b & 1; if (!got && !x) continue; if (got < 54) m = m * 2 + x, got++; else ex++, sticky |= x; } }
  if (got < 54) return (double)m;
  u64 h = m >> 1; if (m & 1 && (sticky || h & 1)) h++; return ldexp((double)h, ex + 1);
}

// 조건부 컴파일. /*@cc_on … @*/ 안의 것이 JScript에서만 돈다. 악성 스크립트가 흔히 쓴다
static int g_cc;
static struct { Str *k; V v; } g_ccv[64]; static int g_ccn;
static V *cc_var(Str *k, int make) {
  if (!g_ccn) { static const char *const on[] = {"_win32", "_x86", "_jscript", 0}; for (int i = 0; on[i]; i++) g_ccv[g_ccn].k = A(on[i]), g_ccv[g_ccn].k->h.b = 1, g_ccv[g_ccn++].v = TRUE_;
    g_ccv[g_ccn].k = A("_jscript_build"); g_ccv[g_ccn].k->h.b = 1; g_ccv[g_ccn++].v = INT(18702); g_ccv[g_ccn].k = A("_jscript_version"); g_ccv[g_ccn].k->h.b = 1; g_ccv[g_ccn++].v = DBL(5.8); }
  for (int i = 0; i < g_ccn; i++) if (g_ccv[i].k == k) return &g_ccv[i].v;
  if (!make || g_ccn == 64) return 0;
  g_ccv[g_ccn].k = k; k->h.b = 1; g_ccv[g_ccn].v = DBL(NAN); return &g_ccv[g_ccn++].v;
}
static Node *e_primary(P *p), *e_assign(P *p, int in), *e_comma(P *p, int in), *e_binary(P *p, int min, int in);
static void next(P *p);
static int word_at(P *p, u32 i, const char *w) { u32 k = 0; while (w[k]) { if (i + k >= p->n || p->s[i + k] != (u8)w[k]) return 0; k++; } return i + k >= p->n || !is_part(p->s[i + k]); }
static int cc_test(P *p) { // 여는 괄호부터 닫는 괄호까지 계산하고 그 뒤에 선다
  next(p);
  if (p->t != T_P || p->p != '(') bad(p, "Expected '('");
  u32 deep = 0, i = p->at; do { if (i >= p->n) bad(p, "Expected ')'"); deep += p->s[i] == '('; deep -= p->s[i] == ')'; i++; } while (deep);
  Node *e = e_primary(p); p->i = i;
  return truthy(ev(e, cc_frame()));
}
static void cc_skip(P *p, int can_else) { // 거짓인 갈래를 건너뛴다
  int deep = 0;
  for (; p->i < p->n; p->i++) if (p->s[p->i] == '@') {
    if (word_at(p, p->i + 1, "if")) deep++;
    else if (word_at(p, p->i + 1, "end")) { if (!deep--) { p->i += 4; return; } }
    else if (!deep && can_else && word_at(p, p->i + 1, "else")) { p->i += 5; return; }
    else if (!deep && can_else && word_at(p, p->i + 1, "elif")) { p->i += 5; if (cc_test(p)) return; p->i--; }
  }
  bad(p, "Expected '@end'");
}
static int cc(P *p) { // @에서 부른다. 낱말이 아니라 지시였으면 1
  u32 i = p->i + 1;
  if (i + 1 < p->n && p->s[i] == '*' && p->s[i + 1] == '/') { p->i += 3; return 1; }
  if (word_at(p, i, "cc_on")) { g_cc = 1; p->i += 6; return 1; }
  if (!g_cc) return 0;
  if (word_at(p, i, "if")) { p->i += 3; if (!cc_test(p)) cc_skip(p, 1); return 1; }
  if (word_at(p, i, "elif") || word_at(p, i, "else")) { p->i += 5; cc_skip(p, 0); return 1; }
  if (word_at(p, i, "end")) { p->i += 4; return 1; }
  if (word_at(p, i, "set")) {
    p->i += 4; next(p);
    if (p->t != T_ID) bad(p, "Expected '@'");
    Str *k = p->str; u32 nl = p->nl; next(p);
    if (p->t != T_P || p->p != '=') bad(p, "Expected '='");
    next(p); Node *e = e_binary(p, 0, 1); *cc_var(k, 1) = ev(e, cc_frame()); p->i = p->before; p->nl = nl; return 1;
  }
  return 0;
}

static u32 esc_u(P *p, int n) { u32 v = 0; while (n--) { int h = p->i < p->n ? hexv(p->s[p->i++]) : -1; if (h < 0) bad(p, "Expected hexadecimal digit"); v = v * 16 + h; } return v; }
static void ident(P *p) {
  Buf b = {0}; u32 from = p->i;
  p->esc = 0;
  for (;;) {
    u32 c = p->i < p->n ? p->s[p->i] : 0;
    if (c == '\\') { if (!p->esc) puts16(&b, p->s + from, p->i - from); p->esc = 1; p->i++; if (p->i >= p->n || p->s[p->i++] != 'u') bad(p, "Invalid character"); c = esc_u(p, 4); if (b.n ? !is_part(c) : !is_start(c)) bad(p, "Invalid character"); put(&b, c); }
    else if (is_part(c)) { p->i++; if (p->esc) put(&b, c); }
    else break;
  }
  p->str = p->esc ? atom16(b.s, b.n, 0) : atom16(p->s + from, p->i - from, 0);
  free(b.s);
  p->str->h.b = 1;
  p->t = T_ID;
  for (int k = 0; KW[k]; k++) if (p->str == g_kw[k]) { if (g_old && k >= K_CLASS) break; p->t = T_KW; p->p = k; }
}
static void number(P *p) {
  const u16 *s = p->s; u32 i = p->i, from = i; double v;
  if (s[i] == '0' && i + 1 < p->n && (s[i + 1] | 32) == 'x') { i += 2; u32 k = i; v = 0; while (i < p->n && hexv(s[i]) >= 0) v = v * 16 + hexv(s[i++]); if (i == k) bad(p, "Expected hexadecimal digit"); if (v >= 9007199254740992.0) v = pow2(s + k, i - k, 4); }
  else {
    int oct = s[i] == '0' && i + 1 < p->n && s[i + 1] - '0' < 10u;
    while (i < p->n && s[i] - '0' < 10u) { if (s[i] > '7') oct = 0; i++; }
    if (oct) { v = 0; for (u32 k = from; k < i; k++) v = v * 8 + s[k] - '0'; }
    else {
      if (i < p->n && s[i] == '.') { i++; while (i < p->n && s[i] - '0' < 10u) i++; }
      if (i < p->n && (s[i] | 32) == 'e') { u32 k = i + 1; if (k < p->n && (s[k] == '+' || s[k] == '-')) k++; if (k >= p->n || s[k] - '0' >= 10u) bad(p, "Expected digit"); while (k < p->n && s[k] - '0' < 10u) k++; i = k; }
      v = dec16(s + from, i - from);
    }
  }
  if (i < p->n && (is_start(s[i]) || s[i] - '0' < 10u || s[i] == '\\')) bad(p, "Expected ';'");
  p->i = i; p->num = NUM(v); p->t = T_NUM;
}
static void string(P *p) {
  u32 q = p->s[p->i++], from = p->i; Buf b = {0};
  p->esc = 0;
  for (;;) {
    if (p->i >= p->n || p->s[p->i] == 10 || p->s[p->i] == 13 || (!g_old && is_nl(p->s[p->i]))) { free(b.s); bad(p, "Unterminated string constant"); }
    u32 c = p->s[p->i++];
    if (c == q) break;
    if (c != '\\') { if (p->esc) put(&b, c); continue; }
    if (!p->esc) puts16(&b, p->s + from, p->i - 1 - from);
    p->esc = 1;
    if (p->i >= p->n) bad(p, "Unterminated string constant");
    c = p->s[p->i++];
    if (is_nl(c)) { if (c == 13 && p->i < p->n && p->s[p->i] == 10) p->i++; continue; }
    if (c - '0' < 8u) { u32 v = c - '0'; if (p->i < p->n && p->s[p->i] - '0' < 8u) { v = v * 8 + p->s[p->i++] - '0'; if (v < 32 && p->i < p->n && p->s[p->i] - '0' < 8u) v = v * 8 + p->s[p->i++] - '0'; } put(&b, v); continue; }
    put(&b, c == 'n' ? 10 : c == 't' ? 9 : c == 'r' ? 13 : c == 'b' ? 8 : c == 'f' ? 12 : c == 'v' ? 11 : c == 'x' ? esc_u(p, 2) : c == 'u' ? esc_u(p, 4) : c);
  }
  p->str = p->esc ? done(&b) : str16(p->s + from, p->i - 1 - from);
  p->str->h.b = 0; p->t = T_STRING;
}
static void next(P *p) {
  p->before = p->i; p->nl = 0;
again:
  for (; p->i < p->n && is_ws(p->s[p->i]); p->i++) if (is_nl(p->s[p->i])) p->nl = 1;
  const u16 *s = p->s; u32 i = p->i, c = i < p->n ? s[i] : 0, d = i + 1 < p->n ? s[i + 1] : 0, e = i + 2 < p->n ? s[i + 2] : 0;
  p->at = i;
  if (i >= p->n) { p->t = T_EOF; p->p = 0; p->end = i; return; }
  if (c == '/' && (d == '/' || d == '*') && g_old && e == '@' && (g_cc || word_at(p, i + 3, "cc_on"))) { p->i += 2; if (cc(p)) goto again; goto special; }
  if ((c == '/' && d == '/') || (c == '<' && d == '!' && e == '-' && i + 3 < p->n && s[i + 3] == '-') || (c == '-' && d == '-' && e == '>' && (p->nl || !p->before))) { while (p->i < p->n && !is_nl(s[p->i])) p->i++; goto again; }
  if (c == '/' && d == '*') { for (i += 2;; i++) { if (i + 1 >= p->n) bad(p, "Unterminated comment"); if (s[i] == '*' && s[i + 1] == '/') break; if (is_nl(s[i])) p->nl = 1; } p->i = i + 2; goto again; }
  if (c == '@' && g_old) { if (cc(p)) goto again; special: p->i++; if (!g_cc) bad(p, "Conditional compilation is turned off"); ident(p); p->t = T_ID; p->esc = 2; p->end = p->i; return; }
  if (is_start(c) || c == '\\') ident(p);
  else if (c - '0' < 10u || (c == '.' && d - '0' < 10u)) number(p);
  else if (c == '"' || c == '\'') string(p);
  else {
    u32 f = i + 3 < p->n ? s[i + 3] : 0; int k = 1;
    p->t = T_P;
    if (c == '>' && d == '>' && e == '>' && f == '=') k = 4;
    else if ((c == '>' && d == '>' && (e == '>' || e == '=')) || (c == '<' && d == '<' && e == '=') || ((c == '=' || c == '!') && d == '=' && e == '=')) k = 3;
    else if ((d == '=' && strchr("+-*/%&|^<>=!", c < 128 ? (int)c : 1)) || (c == d && (c == '+' || c == '-' || c == '<' || c == '>' || c == '&' || c == '|'))) k = 2;
    else if (c >= 128 || !strchr("{}()[].;,<>+-*/%&|^!~?:=", (int)c)) bad(p, "Invalid character");
    p->p = k == 1 ? c : k == 2 ? P2(c, d) : k == 3 ? P3(c, d, e) : P4(c, d, e, f);
    p->i += k;
  }
  p->end = p->i;
}
#define ISP(x) (p->t == T_P && p->p == (x))
#define ISK(x) (p->t == T_KW && p->p == (x) && p->esc != 1)
static void want(P *p, u32 c, const char *m) { if (!ISP(c)) bad(p, m); next(p); }
static void semi(P *p) { if (ISP(';')) { next(p); return; } if (ISP('}') || p->t == T_EOF || p->nl) return; bad(p, "Expected ';'"); }

static u32 slot_of(Fn *f, Str *s, int add) {
  for (u32 i = f->n; i--;) if (f->names[i] == s) return i;
  if (!add) return ~0u;
  if (f->n == f->cap) f->names = grow(f->names, (f->cap = f->cap ? f->cap * 2 : 8) * sizeof *f->names);
  f->names[f->n] = s; return f->n++;
}
static Node *s_stmt(P *p);
static Node *stmts(P *p, int until_brace) { Node *h = 0, **t = &h; while (until_brace ? !ISP('}') : p->t != T_EOF) { if (p->t == T_EOF) bad(p, "Expected '}'"); if (until_brace == 2 && (ISK(K_CASE) || ISK(K_DEFAULT))) break; Node *n = s_stmt(p); *t = n; t = &n->next; } return h; }
static Fn *new_fn(P *p, int kind) { Fn *f = more(sizeof *f); f->kind = kind; f->src = p->src; f->last = &f->decls; f->arg_slot = -1; return f; }
/// 이름과 괄호 앞에서 부른다. accessor: 1 get, 2 set
static Fn *func(P *p, int from, int accessor, Str *name) {
  Fn *f = new_fn(p, 0), *out = p->fn; Label *lab = p->lab; int l = p->loops, b = p->breaks;
  out->inner = 1;
  f->from = from; f->name = name;
  want(p, '(', "Expected '('");
  if (!ISP(')')) for (;;) {
    if (p->t != T_ID) bad(p, "Expected identifier");
    if (f->n == f->cap) f->names = grow(f->names, (f->cap = f->cap ? f->cap * 2 : 8) * sizeof *f->names);
    f->names[f->n++] = p->str; f->np++; // 같은 이름이 둘이면 뒤의 것이 이긴다(slot_of가 뒤에서부터 찾는다)
    next(p);
    if (!ISP(',')) break;
    next(p);
  }
  want(p, ')', "Expected ')'");
  if (accessor && f->np != (u32)accessor - 1) bad(p, "Expected ')'");
  p->fn = f; p->lab = 0; p->loops = p->breaks = 0;
  if (!ISP('{')) bad(p, "Expected '{'");
  next(p); f->body = stmts(p, 1); f->to = p->end;
  p->fn = out; p->lab = lab; p->loops = l; p->breaks = b;
  next(p);
  Str *args = A("arguments"); args->h.b = 1;
  if (f->has_eval) f->uses_args = 1;
  if (f->uses_args) { u32 i = slot_of(f, args, 0); int is_fn = 0; for (Node *d = f->decls; d; d = d->next) is_fn |= d->fn->name == args; if (i != ~0u && (i < f->np || is_fn)) f->uses_args = 0; else f->arg_slot = slot_of(f, args, 1); }
  return f;
}
static Str *prop_name(P *p) { Str *s; if (p->t == T_ID || p->t == T_KW) s = p->str; else if (p->t == T_STRING) s = atom(p->str); else if (p->t == T_NUM) { extern Str *num_str(double); s = atom(num_str(num_of(p->num))); } else bad(p, "Expected identifier, string or number"); s->h.b = 1; return s; }
static void deeper(P *p) { char here; if (&here < g_bottom) fail("RangeError", "Out of stack space"); p->depth++; }

static Node *e_object(P *p) {
  Node *o = node(p, N_OBJ), **t = &o->a; next(p);
  while (!ISP('}')) {
    Node *n = node(p, N_PROP); int from = p->at; int id = p->t == T_ID && p->esc != 1; Str *s = prop_name(p); next(p);
    if (id && !ISP(':') && (str_is(s, "get") || str_is(s, "set")) && !g_old) { n->op = str_is(s, "get") ? 1 : 2; n->s = prop_name(p); next(p); n->b = node(p, N_FN); n->b->fn = func(p, from, n->op, 0); n->b->op = 1; }
    else { n->s = s; want(p, ':', "Expected ':'"); n->b = e_assign(p, 1); hint(n->b, n); }
    // 같은 이름을 값과 함수로 섞어 쓰면 읽을 때 틀린 것이다
    for (Node *q = o->a; q; q = q->next) if (q->s == n->s && (!q->op != !n->op || (n->op && q->op == n->op))) bad(p, "Duplicate property");
    *t = n; t = &n->next;
    if (!ISP(',')) break;
    next(p);
  }
  want(p, '}', "Expected '}'");
  return o;
}
static Node *e_primary(P *p) {
  Node *n;
  deeper(p);
  if (p->t == T_ID) {
    if (p->esc == 2) { n = node(p, N_CONST); V *v = cc_var(p->str, 0); n->v = v ? *v : DBL(NAN); next(p); return n; }
    n = node(p, N_ID); n->s = p->str;
    if (str_is(n->s, "arguments")) p->fn->uses_args = 1;
    next(p); return n;
  }
  if (p->t == T_NUM) { n = node(p, N_CONST); n->v = p->num; next(p); return n; }
  if (p->t == T_STRING) { n = node(p, N_CONST); Str *s = p->str; if (s->len < 64) s = atom(s); s->h.b = 1; if (!s->h.a) { extern void pin(Str *); pin(s); } n->v = VS(s); next(p); return n; }
  if (p->t == T_KW && p->esc != 1) switch (p->p) {
    case K_THIS: n = node(p, N_THIS); next(p); return n;
    case K_NULL: case K_TRUE: case K_FALSE: n = node(p, N_CONST); n->v = p->p == K_NULL ? NUL : BOOL(p->p == K_TRUE); next(p); return n;
    case K_FUNCTION: { n = node(p, N_FN); int from = p->at; Str *s = 0; next(p); if (p->t == T_ID) { s = p->str; next(p); } n->fn = func(p, from, 0, s); return n; }
  }
  if (ISP('(')) { next(p); n = e_comma(p, 1); want(p, ')', "Expected ')'"); return n; }
  if (ISP('{')) return e_object(p);
  if (ISP('[')) {
    Node *o = node(p, N_ARR), **t = &o->a; next(p);
    while (!ISP(']')) {
      if (ISP(',')) { n = node(p, N_HOLE); next(p); *t = n; t = &n->next; if (g_old && ISP(']')) { n = node(p, N_HOLE); *t = n; } continue; }
      *t = n = e_assign(p, 1); while (*t) t = &(*t)->next; // 괄호로 묶인 것도 한 칸이다
      o->slot++;
      if (!ISP(',')) break;
      next(p);
      if (g_old && ISP(']')) { n = node(p, N_HOLE); *t = n; } // JScript는 끝의 쉼표 뒤에 빈 칸이 하나 더 있다고 본다
    }
    want(p, ']', "Expected ']'");
    return o;
  }
  if (ISP('/') || ISP(P2('/', '='))) {
    u32 i = p->at + 1, from = i; int in = 0;
    for (;; i++) { u32 c = i < p->n ? p->s[i] : 10; if (is_nl(c)) bad(p, "Expected '/'"); if (c == '\\') { i++; if (i >= p->n || is_nl(p->s[i])) bad(p, "Expected '/'"); } else if (c == '[') in = 1; else if (c == ']') in = 0; else if (c == '/' && !in) break; }
    n = node(p, N_RE); n->s = str16(p->s + from, i - from); n->s->h.b = 1; { extern void pin(Str *); pin(n->s); }
    for (i++; i < p->n && is_part(p->s[i]); i++) { int b = p->s[i] == 'g' ? 1 : p->s[i] == 'i' ? 2 : p->s[i] == 'm' ? 4 : 0; if (!b || n->op & b) bad(p, "Syntax error in regular expression"); n->op |= b; }
    if (i < p->n && p->s[i] == '\\') bad(p, "Syntax error in regular expression");
    n->re = re_compile(n->s->s, n->s->len, n->op);
    p->i = i; next(p); return n;
  }
  bad(p, "Syntax error");
}
static Node *args(P *p) { Node *h = 0, **t = &h; next(p); if (!ISP(')')) for (;;) { Node *a = node(p, N_HOLE); a->a = e_assign(p, 1); *t = a; t = &a->next; if (!ISP(',')) break; next(p); } want(p, ')', "Expected ')'"); return h; }
static Node *e_member(P *p, int call) {
  Node *n;
  if (ISK(K_NEW)) { deeper(p); n = node(p, N_NEW); next(p); n->a = e_member(p, 0); if (ISP('(')) n->b = args(p); }
  else n = e_primary(p);
  for (;;) {
    Node *m;
    if (ISP('.')) { m = node(p, N_DOT); next(p); if (p->t != T_ID && p->t != T_KW) bad(p, "Expected identifier"); m->s = p->str; next(p); }
    else if (ISP('[')) { m = node(p, N_IDX); next(p); m->b = e_comma(p, 1); want(p, ']', "Expected ']'"); }
    else if (call && ISP('(')) { m = node(p, N_CALL); m->pos = n->pos; if (n->t == N_ID && str_is(n->s, "eval")) p->fn->has_eval = 1; m->b = args(p); }
    else return n;
    m->a = n; n = m;
  }
}
static void target(P *p, Node *n) { if (n->t != N_ID && n->t != N_DOT && n->t != N_IDX && n->t != N_CALL) { g_errpos = n->pos; g_errsrc = p->src; fail("ReferenceError", "Cannot assign to this expression"); } }
static Node *e_unary(P *p) {
  static const u8 kinds[][2] = {{'-', N_NEG}, {'+', N_POS}, {'!', N_NOT}, {'~', N_BNOT}};
  Node *n; int t = 0;
  deeper(p);
  if (p->t == T_P) for (int i = 0; i < 4; i++) if (p->p == kinds[i][0]) t = kinds[i][1];
  if (ISK(K_TYPEOF)) t = N_TYPEOF; if (ISK(K_DELETE)) t = N_DEL; if (ISK(K_VOID)) t = N_VOID;
  if (t) { n = node(p, t); next(p); n->a = e_unary(p); if (t == N_NEG && n->a->t == N_CONST && is_num(n->a->v)) { n->a->v = NUM(-num_of(n->a->v)); return n->a; } return n; }
  if (ISP(P2('+', '+')) || ISP(P2('-', '-'))) { n = node(p, N_PRE); n->op = p->p == P2('+', '+'); next(p); n->a = e_unary(p); target(p, n->a); return n; }
  Node *a = e_member(p, 1);
  if (!p->nl && (ISP(P2('+', '+')) || ISP(P2('-', '-')))) { target(p, a); n = node(p, N_POST); n->op = p->p == P2('+', '+'); n->a = a; next(p); return n; }
  return a;
}
static int level(P *p, int in, int *op) {
  static const struct { u32 p; u8 lv, op; } t[] = {{'*', 10, B_MUL}, {'/', 10, B_DIV}, {'%', 10, B_MOD}, {'+', 9, B_ADD}, {'-', 9, B_SUB}, {P2('<', '<'), 8, B_SHL}, {P2('>', '>'), 8, B_SHR}, {P3('>', '>', '>'), 8, B_USHR},
    {'<', 7, B_LT}, {'>', 7, B_GT}, {P2('<', '='), 7, B_LE}, {P2('>', '='), 7, B_GE}, {P2('=', '='), 6, B_EQ}, {P2('!', '='), 6, B_NE}, {P3('=', '=', '='), 6, B_SEQ}, {P3('!', '=', '='), 6, B_SNE}, {'&', 5, B_AND}, {'^', 4, B_XOR}, {'|', 3, B_OR}, {P2('&', '&'), 2, 100}, {P2('|', '|'), 1, 101}};
  if (p->t == T_KW) { if (ISK(K_INSTANCEOF)) { *op = B_INST; return 7; } if (ISK(K_IN) && in) { *op = B_IN; return 7; } return 0; }
  if (p->t == T_P) for (int i = 0; i < LEN(t); i++) if (t[i].p == p->p) { *op = t[i].op; return t[i].lv; }
  return 0;
}
static Node *e_binary(P *p, int min, int in) {
  Node *a = e_unary(p);
  for (int op, lv; (lv = level(p, in, &op)) > min;) { Node *n = node(p, op == 100 ? N_AND : op == 101 ? N_OR : N_BIN); n->op = op; next(p); n->a = a; n->b = e_binary(p, lv, in); a = n; }
  return a;
}
static Node *e_assign(P *p, int in) {
  static const struct { u32 p; u8 op; } t[] = {{P2('+', '='), B_ADD}, {P2('-', '='), B_SUB}, {P2('*', '='), B_MUL}, {P2('/', '='), B_DIV}, {P2('%', '='), B_MOD}, {P3('<', '<', '='), B_SHL}, {P3('>', '>', '='), B_SHR}, {P4('>', '>', '>', '='), B_USHR}, {P2('&', '='), B_AND}, {P2('^', '='), B_XOR}, {P2('|', '='), B_OR}};
  Node *a = e_binary(p, 0, in), *n;
  if (ISP('?')) { n = node(p, N_COND); next(p); n->a = a; n->b = e_assign(p, 1); want(p, ':', "Expected ':'"); n->c = e_assign(p, in); return n; }
  if (ISP('=')) { target(p, a); n = node(p, N_ASG); next(p); n->a = a; n->b = e_assign(p, in); hint(n->b, a); return n; }
  if (p->t == T_P) for (int i = 0; i < LEN(t); i++) if (t[i].p == p->p) { target(p, a); n = node(p, N_ASGOP); n->op = t[i].op; next(p); n->a = a; n->b = e_assign(p, in); return n; }
  return a;
}
static Node *e_comma(P *p, int in) { Node *a = e_assign(p, in); while (ISP(',')) { Node *n = node(p, N_COMMA); next(p); n->a = a; n->b = e_assign(p, in); a = n; } return a; }

static Node *s_block(P *p) { Node *n = node(p, N_BLOCK); want(p, '{', "Expected '{'"); n->a = stmts(p, 1); next(p); return n; }
static Node *s_var(P *p, int in) { // var 다음부터
  Node *v = node(p, N_VAR), **t = &v->a;
  for (;;) {
    if (p->t != T_ID) bad(p, "Expected identifier");
    Node *d = node(p, N_DECL); d->a = node(p, N_ID); d->a->s = p->str; slot_of(p->fn, p->str, 1);
    if (str_is(p->str, "arguments")) p->fn->uses_args = 1;
    next(p);
    if (ISP('=')) { next(p); d->b = e_assign(p, in); hint(d->b, d->a); }
    *t = d; t = &d->next;
    if (!ISP(',')) return v;
    next(p);
  }
}
static Node *body(P *p) { p->loops++; p->breaks++; Node *n = s_stmt(p); p->loops--; p->breaks--; return n; }
static Node *s_for(P *p) {
  Node *n = node(p, N_FOR); next(p); want(p, '(', "Expected '('");
  if (ISK(K_VAR)) { next(p); n->a = s_var(p, 0); if (ISK(K_IN) && !n->a->a->next) goto in; }
  else if (!ISP(';')) {
    Node *e = e_comma(p, 0);
    if (ISK(K_IN)) { target(p, e); n->a = e; goto in; }
    n->a = node(p, N_EXPR); n->a->a = e;
  }
  want(p, ';', "Expected ';'"); if (!ISP(';')) n->b = e_comma(p, 1);
  want(p, ';', "Expected ';'"); if (!ISP(')')) n->c = e_comma(p, 1);
  want(p, ')', "Expected ')'"); n->d = body(p); return n;
in:
  n->t = N_FORIN; next(p); n->b = e_comma(p, 1); want(p, ')', "Expected ')'"); n->d = body(p); return n;
}
static Node *paren(P *p) { want(p, '(', "Expected '('"); Node *e = e_comma(p, 1); want(p, ')', "Expected ')'"); return e; }
static Node *s_stmt(P *p) {
  Node *n;
  deeper(p);
  if (ISP('{')) return s_block(p);
  if (ISP(';')) { n = node(p, N_EMPTY); next(p); return n; }
  if (p->t == T_KW && p->esc != 1) switch (p->p) {
    case K_VAR: { u32 at = p->at; next(p); n = s_var(p, 1); n->pos = at; semi(p); return n; }
    case K_FUNCTION: {
      n = node(p, N_FDECL); int from = p->at; next(p);
      if (p->t != T_ID) bad(p, "Expected identifier");
      Str *s = p->str; next(p); n->fn = func(p, from, 0, s);
      Node *d = node(p, N_FDECL); d->fn = n->fn; slot_of(p->fn, s, 1); *p->fn->last = d; p->fn->last = &d->next; // 어디에 적혀 있든 함수가 시작될 때 만들어진다
      return n;
    }
    case K_IF: n = node(p, N_IF); next(p); n->a = paren(p); n->b = s_stmt(p); if (ISK(K_ELSE)) { next(p); n->c = s_stmt(p); } return n;
    case K_FOR: return s_for(p);
    case K_WHILE: n = node(p, N_WHILE); next(p); n->a = paren(p); n->d = body(p); return n;
    case K_DO: n = node(p, N_DO); next(p); n->d = body(p); if (!ISK(K_WHILE)) bad(p, "Expected 'while'"); next(p); n->a = paren(p); if (ISP(';')) next(p); return n;
    case K_CONTINUE: case K_BREAK: {
      int brk = p->p == K_BREAK; n = node(p, brk ? N_BRK : N_CONT); next(p);
      if (p->t == T_ID && !p->nl) { Label *l = p->lab; while (l && l->s != p->str) l = l->up; if (!l || (!brk && !l->loop)) bad(p, "Label not found"); n->s = p->str; next(p); }
      else if (brk ? !p->breaks : !p->loops) bad(p, brk ? "Can't have 'break' outside of loop" : "Can't have 'continue' outside of loop");
      semi(p); return n;
    }
    case K_RETURN: n = node(p, N_RET); if (p->fn->kind) bad(p, "'return' statement outside of function"); next(p); if (!p->nl && !ISP(';') && !ISP('}') && p->t != T_EOF) n->a = e_comma(p, 1); semi(p); return n;
    case K_WITH: n = node(p, N_WITH); next(p); n->a = paren(p); n->b = s_stmt(p); return n;
    case K_SWITCH: {
      n = node(p, N_SWITCH); next(p); n->a = paren(p); want(p, '{', "Expected '{'"); p->breaks++; int dflt = 0;
      for (Node **t = &n->b; !ISP('}');) { Node *c = node(p, N_CASE); if (ISK(K_CASE)) { next(p); c->a = e_comma(p, 1); } else if (ISK(K_DEFAULT)) { if (dflt++) bad(p, "Can't have multiple default"); next(p); } else bad(p, "Syntax error"); want(p, ':', "Expected ':'"); c->b = stmts(p, 2); *t = c; t = &c->next; }
      p->breaks--; next(p); return n;
    }
    case K_THROW: n = node(p, N_THROW); next(p); if (p->nl) bad(p, "Syntax error"); n->a = e_comma(p, 1); semi(p); return n;
    case K_TRY:
      n = node(p, N_TRY); next(p); n->a = s_block(p);
      if (ISK(K_CATCH)) { next(p); want(p, '(', "Expected '('"); if (p->t != T_ID) bad(p, "Expected identifier"); n->s = p->str; next(p); want(p, ')', "Expected ')'"); n->b = s_block(p); }
      if (ISK(K_FINALLY)) { next(p); n->c = s_block(p); }
      if (!n->b && !n->c) bad(p, "Expected 'catch'");
      return n;
    case K_DEBUGGER: n = node(p, N_EMPTY); next(p); semi(p); return n;
  }
  n = node(p, N_EXPR);
  if (p->t == T_ID && p->esc != 2) {
    Str *s = p->str; Node *e = e_comma(p, 1);
    if (e->t == N_ID && ISP(':') && e->s == s) {
      if (p->s[n->pos] == '(') bad(p, "Syntax error");
      for (Label *l = p->lab; l; l = l->up) if (l->s == s) bad(p, "Label redefined");
      next(p); Label l = {p->lab, s, ISK(K_FOR) || ISK(K_WHILE) || ISK(K_DO)};
      // 이름이 겹겹이 붙어도 끝이 반복문이면 모두 반복문의 이름이다
      if (p->t == T_ID) { P q = *p; while (q.t == T_ID) { next(&q); if (q.t != T_P || q.p != ':') break; next(&q); } l.loop = q.t == T_KW && (q.p == K_FOR || q.p == K_WHILE || q.p == K_DO); }
      n->t = N_LABEL; n->s = s; p->lab = &l; n->a = s_stmt(p); p->lab = l.up; Node *q = n->a; while (q->t == N_LABEL) q = q->a; q->labels = n; return n;
    }
    n->a = e; semi(p); return n;
  }
  n->a = e_comma(p, 1); semi(p); return n;
}
/// 소스 하나를 통째로. kind 1은 프로그램, 2는 eval
static Fn *parse(Src *src, int kind) { P p = {src, src->s, 0, src->n}; p.fn = new_fn(&p, kind); Fn *f = p.fn; next(&p); f->body = stmts(&p, 0); f->to = src->n; return f; }
