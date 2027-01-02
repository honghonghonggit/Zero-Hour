// 매크로 말(VBA)의 글을 읽어 프로시저마다 평평한 문장 목록으로 만든다.
// 문장을 나무가 아니라 목록으로 두는 까닭: GoTo, On Error GoTo, Resume Next, GoSub가 블록 안팎을 마음대로 드나든다. 목록이면 모두 "몇째 문장으로"가 된다.
#define LEN2(s) (sizeof(s) - 1)
enum { VT_EMPTY, VT_NULL, VT_I2, VT_I4, VT_R4, VT_R8, VT_CY, VT_DATE, VT_BSTR, VT_OBJ, VT_ERR, VT_BOOL, VT_VAR, VT_DEC = 14, VT_UI1 = 17, VT_I8 = 20, VT_REC = 36 };
typedef struct Rec Rec; typedef struct Mod Mod; typedef struct Proc Proc; typedef struct N N; typedef struct Ty Ty; typedef struct Var Var;
struct Ty { u8 vt, arr, isnew; u16 fix; Str *cls; Rec *rec; N *dims; N *fixn; }; // dims: 적어 둔 크기. fixn: String * 이만큼
struct Var { Str *name; Ty ty; u8 opt, byval, parr, pub, konst, withev; N *init; V v; Mod *in; };
struct Rec { Str *name; Var *f; u32 n; Mod *in; u8 pub; };
enum { E_CONST, E_NAME, E_CALL, E_DOT, E_WITH, E_BIN, E_NEG, E_NOT, E_PAREN, E_NEW, E_TYPEOF, E_NAMED, E_MISS, E_BYVAL, E_ADDR, E_BANG, E_RANGE, E_HASH, E_PLUS };
enum { O_ADD, O_SUB, O_MUL, O_DIV, O_IDIV, O_MOD, O_POW, O_CAT, O_AND, O_OR, O_XOR, O_EQV, O_IMP, O_EQ, O_NE, O_LT, O_LE, O_GT, O_GE, O_LIKE, O_IS };
struct N { u32 t, op, pos; N *a, *b, *next; Str *s; V v; u8 var, done; int slot; void *to, *at; }; // next: 인자의 다음. done: 이름을 무엇으로 풀었나(run.h)
enum { S_LET, S_SET, S_CALL_, S_IFNOT, S_GOTO, S_ONERR, S_RESUME, S_GOSUB, S_RETURN, S_ONGO, S_FOR, S_NEXT, S_EACH, S_EACHN, S_STORE, S_CASE, S_WITHOBJ, S_EXITP, S_DIM, S_REDIM, S_ERASE, S_END, S_STOP, S_LSET, S_RSET, S_MID, S_RAISE, S_NOP,
  S_OPEN, S_CLOSE, S_PRINT, S_WRITE, S_LINEIN, S_INPUT, S_GET, S_PUT, S_SEEK, S_LOCK, S_NAMEAS, S_EVENT, S_DEBUG };
typedef struct { u32 op, pos; N *a, *b, *c, *d; int to, slot, mode; Var *var; } St_;
struct Proc { Str *name; Var *loc; u32 nloc, npar; St_ *st; u32 n; Ty ret; u8 kind, pub, statics, bound, isdecl, isdef, isenum; Mod *in; u32 pos; int ntmp; Obj *stat; Str *lib, *alias; void *fp; Fn fn; u32 *line; }; // kind: 0 Sub 1 Function 2 Get 3 Let 4 Set
struct Mod { Str *name; Src src; Var *v; u32 nv; Proc **p; u32 np; Rec **r; u32 nr; int cls, base, text, expl; Obj *inst; Str *err; u8 ready; u8 deft[26]; Str *file, *raw; };
static Mod *g_mods; static u32 g_modn;

// ---- 낱말 ----
enum { T_EOL, T_ID, T_NUM, T_STRING, T_OP, T_END };
typedef struct { u8 t, sp; char op, suf; u32 pos; Str *s, *raw; V v; } Tok; // s: 소문자로 바꾼 이름, raw: 적힌 대로. sp: 앞에 빈칸이 있었나
typedef struct { Mod *m; Tok *t; u32 n, cap, i; Proc *p; struct Lab { Str *s; int at; } *lab; u32 nlab; struct Fix { Str *s; u32 st; u32 pos; int which; } *fix; u32 nfix; N *with; int nowith; } P;
static V mk_date(double d), mk_cy(int64_t v), mk_i8(int64_t v), mk_sgl(double d), I2(i32 i); // val.h
static NORETURN void verr(int num); static NORETURN void verr_s(int num, Str *s);
static NORETURN void synt(P *p, const char *why) { char b[160]; u32 pos = p->i < p->n ? p->t[p->i].pos : p->m->src.n, ln = 1; for (u32 i = 0; i < pos && i < p->m->src.n; i++) ln += p->m->src.s[i] == 10; snprintf(b, sizeof b, "Compile error (line %u): %s", ln, why); verr_s(-1, str8(b)); }
static Str *lower(const u16 *s, u32 n) { u16 b[256]; u16 *q = n > 256 ? more(n * 2) : b; for (u32 i = 0; i < n; i++) q[i] = s[i] - 'A' < 26u ? s[i] + 32 : s[i] > 127 ? to_lower(s[i]) : s[i]; Str *r = atom16(q, n, 0); if (q != b) free(q); pin(r); return r; }
static int letter(u32 c) { return (c | 32) - 'a' < 26u || c == '_' || c > 127; }
static int digit(u32 c) { return c - '0' < 10u; }
static double lit_num(const u16 *s, u32 n) { char b[400]; u32 k = 0; for (u32 i = 0; i < n && k < 398; i++) b[k++] = (s[i] | 32) == 'd' ? 'e' : s[i]; b[k] = 0; return strtod(b, 0); }
static double date_text(const u16 *s, u32 n, int *ok), cd(V v); static V keep(V v);
static void tok(P *p, Tok t) { if (p->n == p->cap) p->t = grow(p->t, (p->cap = p->cap ? p->cap * 2 : 512) * sizeof *p->t); p->t[p->n++] = t; }
/// #If 따위의 조건. 32비트 오피스 2010 뒤의 판인 척한다
typedef struct { Str *s; i32 v; } Cc; static Cc g_cc[64]; static int g_ccnum;
static i32 cc_of(P *p, const u16 *s, u32 n) { // 짧은 식만: A, Not A, A And B, A = 1
  i32 v = 0; u32 i = 0; int op = 0, neg = 0;
  while (i < n) {
    while (i < n && (s[i] == ' ' || s[i] == 9 || s[i] == '(' || s[i] == ')')) i++; if (i >= n || s[i] == '\'') break; i32 x = 0; u32 j = i;
    if (letter(s[i])) { while (j < n && (letter(s[j]) || digit(s[j]))) j++; Str *w = lower(s + i, j - i); i = j; if (str_is(w, "then")) break; if (str_is(w, "not")) { neg = !neg; continue; } if (str_is(w, "and")) { op = 1; continue; } if (str_is(w, "or")) { op = 2; continue; }
      if (str_is(w, "vba7") || str_is(w, "vba6") || str_is(w, "win32") || str_is(w, "true")) x = -1; else for (int k = 0; k < g_ccnum; k++) if (g_cc[k].s == w) x = g_cc[k].v; }
    else if (digit(s[i]) || s[i] == '-') { j++; while (j < n && digit(s[j])) j++; x = (i32)lit_num(s + i, j - i); i = j; }
    else if (s[i] == '=') { op = 3; i++; continue; } else if (s[i] == '<') { op = 4; i++; if (i < n && s[i] == '>') i++; else op = 5; continue; } else if (s[i] == '>') { op = 6; i++; if (i < n && s[i] == '=') i++, op = 7; continue; } else { i++; continue; }
    if (neg) x = ~x, neg = 0; v = op == 1 ? v & x : op == 2 ? v | x : op == 3 ? -(v == x) : op == 4 ? -(v != x) : op == 5 ? -(v < x) : op == 6 ? -(v > x) : op == 7 ? -(v >= x) : x; op = 0;
  }
  return v;
}
static void lex(P *p) {
  const u16 *s = p->m->src.s; u32 n = p->m->src.n, i = 0; int sp = 0, bol = 1; u8 st[32]; int d = 0; st[0] = 1; // st: 지금 켜진 갈래인가(1), 이미 켜졌었나(2)
  while (i <= n) {
    u32 c = i < n ? s[i] : 10; Tok t = {0}; t.pos = i; t.sp = sp; sp = 0;
    if (bol) { u32 j = i; while (j < n && (s[j] == ' ' || s[j] == 9)) j++;
      if (j < n && s[j] == '#' && !(j + 1 < n && digit(s[j + 1]))) {
        u32 e = j; while (e < n && s[e] != 10 && s[e] != 13) e++; u32 k = ++j; while (k < e && letter(s[k])) k++; Str *w = lower(s + j, k - j);
        if (str_is(w, "if") && d < 30) { int on = st[d] & 1 && cc_of(p, s + k, e - k); d++; st[d] = on | on << 1 | (st[d - 1] & 1 ? 0 : 2); }
        else if (str_is(w, "elseif") && d) { int on = !(st[d] & 2) && cc_of(p, s + k, e - k); st[d] = (st[d] & 2) | on | on << 1; } else if (str_is(w, "else") && d) st[d] = st[d] & 2 ? 2 : 3; else if (str_is(w, "end") && d) d--;
        else if (str_is(w, "const") && g_ccnum < 64 && st[d] & 1) { while (k < e && s[k] == ' ') k++; u32 a = k; while (k < e && (letter(s[k]) || digit(s[k]))) k++; g_cc[g_ccnum].s = lower(s + a, k - a); while (k < e && s[k] != '=') k++; g_cc[g_ccnum].v = cc_of(p, s + k + 1, e > k ? e - k - 1 : 0); g_ccnum++; }
        i = e; bol = 0; continue;
      }
      if (!(st[d] & 1)) { while (i < n && s[i] != 10) i++; i++; if (i > n) break; continue; }
    }
    bol = 0;
    if (c == ' ' || c == 9 || c == 0xa0 || c == 0xfeff) { i++; sp = 1; continue; }
    if (c == 13) { i++; if (i < n && s[i] == 10) continue; t.t = T_EOL; tok(p, t); bol = 1; continue; }
    if (c == 10) { i++; t.t = T_EOL; tok(p, t); bol = 1; continue; }
    if (c == '_' && (i + 1 >= n || s[i + 1] == 13 || s[i + 1] == 10 || s[i + 1] == ' ' || s[i + 1] == 9)) { u32 j = i + 1; while (j < n && (s[j] == ' ' || s[j] == 9)) j++; if (j >= n || s[j] == 13 || s[j] == 10) { if (j < n && s[j] == 13) j++; if (j < n && s[j] == 10) j++; i = j; sp = 1; continue; } }
    int first = !p->n || p->t[p->n - 1].t == T_EOL;
    if (c == '\'' || ((c | 32) == 'r' && i + 3 <= n && (s[i + 1] | 32) == 'e' && (s[i + 2] | 32) == 'm' && (i + 3 == n || s[i + 3] <= ' ') && (first || (p->t[p->n - 1].t == T_OP && p->t[p->n - 1].op == ':')))) { // 설명도 _로 다음 줄에 이어진다
      for (;;) { while (i < n && s[i] != 10 && s[i] != 13) i++; u32 j = i; if (j >= 2 && s[j - 1] == '_' && (s[j - 2] == ' ' || s[j - 2] == 9) && i < n) { if (s[i] == 13) i++; if (i < n && s[i] == 10) i++; continue; } break; } continue; }
    if (c == '[') { u32 j = i + 1; while (j < n && s[j] != ']' && s[j] != 10) j++; t.t = T_ID; t.s = lower(s + i + 1, j - i - 1); t.raw = str16(s + i + 1, j - i - 1); pin(t.raw); t.op = '['; i = j + 1; tok(p, t); continue; }
    if (letter(c)) {
      u32 j = i; while (j < n && (letter(s[j]) || digit(s[j]))) j++; t.t = T_ID; t.s = lower(s + i, j - i); t.raw = str16(s + i, j - i); pin(t.raw);
      if (j < n && strchr("%&!#@$^", (int)s[j] < 128 ? (int)s[j] : 1) && s[j]) { u32 q = j + 1 < n ? s[j + 1] : 10; if (!(s[j] == '!' && (letter(q) || q == '[')) && !(s[j] == '&' && (letter(q) || digit(q) || q == '"')) && !(s[j] == '^' && q > ' ' && q != ')' && q != ',')) t.suf = s[j++]; }
      i = j; tok(p, t); continue;
    }
    if (digit(c) || (c == '.' && i + 1 < n && digit(s[i + 1]))) {
      u32 j = i; int real = 0; while (j < n && digit(s[j])) j++; if (j < n && s[j] == '.') { real = 1; j++; while (j < n && digit(s[j])) j++; }
      if (j < n && ((s[j] | 32) == 'e' || (s[j] | 32) == 'd')) { u32 k = j + 1; if (k < n && (s[k] == '+' || s[k] == '-')) k++; if (k < n && digit(s[k])) { real = 1; while (k < n && digit(s[k])) k++; j = k; } }
      double v = lit_num(s + i, j - i); t.t = T_NUM; u32 q = j < n ? s[j] : 0; if (q == '&' || q == '%' || q == '!' || q == '#' || q == '@' || q == '^') j++; else q = 0;
      t.v = q == '#' ? DBL(v) : q == '!' ? mk_sgl(v) : q == '@' ? mk_cy((int64_t)(v * 10000 + .5)) : q == '^' ? mk_i8((int64_t)v) : q == '&' ? INT((i32)v) : real ? DBL(v) : v <= 32767 ? I2((i32)v) : v <= 2147483647.0 ? INT((i32)v) : DBL(v);
      i = j; tok(p, t); continue;
    }
    if (c == '&' && i + 1 < n && ((s[i + 1] | 32) == 'h' || (s[i + 1] | 32) == 'o') && i + 2 < n && ((s[i + 1] | 32) == 'h' ? hexv(s[i + 2]) >= 0 : s[i + 2] - '0' < 8u)) {
      int hx = (s[i + 1] | 32) == 'h'; u32 j = i + 2; u64 v = 0; while (j < n && (hx ? hexv(s[j]) >= 0 : s[j] - '0' < 8u)) v = v * (hx ? 16 : 8) + hexv(s[j++]);
      t.t = T_NUM; u32 q = j < n ? s[j] : 0; if (q == '&' || q == '%' || q == '^') j++; else q = 0; t.v = q == '^' || v >> 32 ? mk_i8((int64_t)v) : q == '&' || v > 0xffff ? INT((u32)v) : I2((int16_t)v); i = j; tok(p, t); continue;
    }
    if (c == '"' || c == 0x201c) { Buf b = {0}; i++; for (;; i++) { if (i >= n || s[i] == 10 || s[i] == 13) break; if (s[i] == '"') { if (i + 1 < n && s[i + 1] == '"') i++; else { i++; break; } } put(&b, s[i]); } t.t = T_STRING; Str *q = done(&b); pin(q); t.v = VS(q); tok(p, t); continue; }
    if (c == '#' && i + 1 < n) { u32 j = i + 1; while (j < n && s[j] != '#' && s[j] != 10) j++; if (j < n && s[j] == '#' && j - i > 3) { int ok; double v = date_text(s + i + 1, j - i - 1, &ok); if (ok) { t.t = T_NUM; t.v = keep(mk_date(v)); i = j + 1; tok(p, t); continue; } } }
    t.t = T_OP; t.op = c < 128 ? c : 0; i++; u32 q = i < n ? s[i] : 0;
    if (c == '<' && q == '>') t.op = 'n', i++; else if (c == '<' && q == '=') t.op = 'l', i++; else if (c == '>' && q == '=') t.op = 'g', i++; else if (c == '=' && q == '>') t.op = 'g', i++; else if (c == '=' && q == '<') t.op = 'l', i++; else if (c == ':' && q == '=') t.op = 'a', i++;
    if (!t.op) { p->i = p->n; tok(p, t); synt(p, "Invalid character"); } tok(p, t);
  }
  Tok e = {T_EOL}; e.pos = n; tok(p, e); e.t = T_END; tok(p, e);
}

// ---- 식 ----
static inline Tok *cur(P *p) { return &p->t[p->i]; }
static inline int isop(P *p, char c) { return cur(p)->t == T_OP && cur(p)->op == c; }
static inline int tword(Tok *t, const char *w) { return t->t == T_ID && t->op != '[' && !t->suf && str_is(t->s, w); }
static inline int isw(P *p, const char *w) { return tword(cur(p), w); }
static int eat(P *p, char c) { if (isop(p, c)) { p->i++; return 1; } return 0; }
static int eatw(P *p, const char *w) { if (isw(p, w)) { p->i++; return 1; } return 0; }
static void need(P *p, char c) { if (!eat(p, c)) { char b[40]; snprintf(b, 40, "Expected: %c", c); synt(p, b); } }
static void needw(P *p, const char *w) { if (!eatw(p, w)) { char b[60]; snprintf(b, 60, "Expected: %s", w); synt(p, b); } }
static int ateol(P *p) { return cur(p)->t == T_EOL || cur(p)->t == T_END || isop(p, ':'); }
static N *node(P *p, int t, N *a, N *b) { N *x = more(sizeof *x); x->t = t; x->a = a; x->b = b; x->pos = cur(p)->pos; x->v = UNDEF; x->slot = -1; return x; }
static Str *ident(P *p) { if (cur(p)->t != T_ID) synt(p, "Expected: identifier"); return p->t[p->i++].s; }
static N *expr(P *p); static N *bin(P *p, int lv);
static int vt_suffix(char c) { return c == '%' ? VT_I2 : c == '&' ? VT_I4 : c == '!' ? VT_R4 : c == '#' ? VT_R8 : c == '@' ? VT_CY : c == '$' ? VT_BSTR : c == '^' ? VT_I8 : 0; }
static N *args(P *p, char end) { // 이름 붙은 인자와 비운 인자까지
  N *head = 0, **at = &head;
  #define OVER_ (end ? isop(p, end) : ateol(p))
  if (OVER_) return 0;
  for (;;) {
    N *x; if (isop(p, ',') || isop(p, ';') || OVER_) x = node(p, E_MISS, 0, 0);
    else if (cur(p)->t == T_ID && p->t[p->i + 1].t == T_OP && p->t[p->i + 1].op == 'a') { x = node(p, E_NAMED, 0, 0); x->s = ident(p); p->i++; x->a = expr(p); }
    else if (isw(p, "byval") && !(p->t[p->i + 1].t == T_OP && p->t[p->i + 1].op != '(')) { x = node(p, E_BYVAL, 0, 0); p->i++; x->a = expr(p); } else { x = expr(p); if (eatw(p, "to")) { N *r = node(p, E_RANGE, x, 0); r->b = expr(p); x = r; } }
    if (x->next || (at != &head && x == head)) { N *w = node(p, E_PLUS, x, 0); x = w; } *at = x; at = &x->next;
    if (!eat(p, ',')) break; if (OVER_) { break; }
  }
  return head;
}
static N *postfix(P *p, N *x, int stmt) {
  for (;;) {
    Tok *t = cur(p);
    if (isop(p, '(')) {
      if (stmt) { // 문장의 맨 앞이면 괄호가 첨자인지 첫 인자를 감싼 것인지 닫는 괄호의 뒤를 보고 정한다
        u32 j = p->i; int d = 0; do { if (p->t[j].t == T_OP && p->t[j].op == '(') d++; else if (p->t[j].t == T_OP && p->t[j].op == ')') d--; else if (p->t[j].t == T_EOL || p->t[j].t == T_END) synt(p, "Expected: )"); j++; } while (d);
        Tok *q = &p->t[j]; int ix = q->t == T_EOL || q->t == T_END || (q->t == T_OP && (q->op == '=' || q->op == '.' || q->op == '(' || q->op == '!' || q->op == ':')) || tword(q, "else"); if (q->sp && q->t == T_OP && q->op == '.') ix = 0; if (!ix) return x;
      }
      N *c = node(p, E_CALL, x, 0); c->pos = x->pos; p->i++; c->b = args(p, ')'); need(p, ')'); c->v = EMPTY; x = c; continue;
    }
    if (isop(p, '.') && (!t->sp || !stmt) && p->t[p->i + 1].t == T_ID) { p->i++; if (cur(p)->op == '[') { N *d = node(p, E_DOT, x, 0), *c = node(p, E_CALL, d, 0), *k = node(p, E_CONST, 0, 0); d->s = A("range"); d->op = (u32)p->i; d->to = d->s; k->v = VS(cur(p)->raw); k->done = 1; c->b = k; c->v = EMPTY; p->i++; x = c; continue; } N *c = node(p, E_DOT, x, 0); c->s = cur(p)->s; c->op = (u32)p->i; c->to = cur(p)->raw; p->i++; x = c; continue; }
    if (isop(p, '!') && !t->sp && p->t[p->i + 1].t == T_ID) { p->i++; N *c = node(p, E_BANG, x, 0); c->v = VS(cur(p)->raw); p->i++; x = c; continue; }
    return x;
  }
}
static int vt_name(Str *s) { static const struct { const char *n; int vt; } t[] = {{"integer", VT_I2}, {"long", VT_I4}, {"single", VT_R4}, {"double", VT_R8}, {"currency", VT_CY}, {"date", VT_DATE}, {"string", VT_BSTR}, {"object", VT_OBJ}, {"boolean", VT_BOOL}, {"variant", VT_VAR}, {"decimal", VT_DEC}, {"byte", VT_UI1}, {"longlong", VT_I8}, {"longptr", VT_I4}, {"any", VT_VAR}}; for (int i = 0; i < LEN(t); i++) if (str_is(s, t[i].n)) return t[i].vt; return 0; }
static Str *typename_(P *p) { Str *s = ident(p); while (eat(p, '.')) s = ident(p); return s; }
static N *prim(P *p, int stmt) {
  Tok *t = cur(p); N *x;
  if (t->t == T_NUM || t->t == T_STRING) { x = node(p, E_CONST, 0, 0); x->v = t->v; p->i++; return x; }
  if (eat(p, '(')) { x = node(p, E_PAREN, 0, 0); x->a = expr(p); need(p, ')'); return postfix(p, x, 0); }
  if (isop(p, '.') || isop(p, '!')) { if (!p->nowith) synt(p, "Invalid or unqualified reference"); x = node(p, E_WITH, 0, 0); x->slot = p->nowith - 1; return postfix(p, x, 0); }
  if (eat(p, '#')) { x = node(p, E_HASH, 0, 0); x->a = prim(p, 0); return x; }
  if (t->t != T_ID) synt(p, "Expected: expression");
  if (t->op != '[' && !t->suf) {
    V k = str_is(t->s, "true") ? TRUE_ : str_is(t->s, "false") ? FALSE_ : str_is(t->s, "null") ? NUL : str_is(t->s, "empty") ? UNDEF : str_is(t->s, "nothing") ? MK(T_MISC, 5) : EMPTY;
    if (k != EMPTY) { x = node(p, E_CONST, 0, 0); x->v = k; p->i++; return x; }
    if (str_is(t->s, "new")) { p->i++; x = node(p, E_NEW, 0, 0); x->s = typename_(p); return x; }
    if (str_is(t->s, "addressof")) { p->i++; x = node(p, E_ADDR, 0, 0); x->a = prim(p, 0); return x; }
    if (str_is(t->s, "typeof")) { p->i++; x = node(p, E_TYPEOF, 0, 0); x->a = postfix(p, prim(p, 0), 0); needw(p, "is"); x->s = typename_(p); return x; }
  }
  x = node(p, E_NAME, 0, 0); x->s = t->s; x->to = t->raw; x->op = t->suf; if (t->op == '[') x->slot = -2; p->i++; return postfix(p, x, stmt); // -2: [A1]처럼 꺾쇠로 적은 것
}
static int bin_op(P *p, int *lv) {
  Tok *t = cur(p); int o = -1;
  if (t->t == T_OP) switch (t->op) { case '^': o = O_POW; *lv = 10; break; case '*': o = O_MUL; *lv = 8; break; case '/': o = O_DIV; *lv = 8; break; case '\\': o = O_IDIV; *lv = 7; break; case '+': o = O_ADD; *lv = 5; break; case '-': o = O_SUB; *lv = 5; break; case '&': o = O_CAT; *lv = 4; break;
    case '=': o = O_EQ; *lv = 3; break; case 'n': o = O_NE; *lv = 3; break; case '<': o = O_LT; *lv = 3; break; case 'l': o = O_LE; *lv = 3; break; case '>': o = O_GT; *lv = 3; break; case 'g': o = O_GE; *lv = 3; break; }
  else if (t->t == T_ID && t->op != '[') { static const struct { const char *n; int o, l; } w[] = {{"mod", O_MOD, 6}, {"like", O_LIKE, 3}, {"is", O_IS, 3}, {"and", O_AND, 1}, {"or", O_OR, 0}, {"xor", O_XOR, -1}, {"eqv", O_EQV, -2}, {"imp", O_IMP, -3}}; for (int i = 0; i < LEN(w); i++) if (str_is(t->s, w[i].n)) { o = w[i].o; *lv = w[i].l; break; } }
  return o;
}
static N *unary(P *p) {
  N *x; if (isop(p, '-')) { x = node(p, E_NEG, 0, 0); p->i++; x->a = bin(p, 10); return x; } if (eat(p, '+')) return bin(p, 10); // -2^2는 -(2^2)
  return prim(p, 0);
}
static N *bin(P *p, int lv) {
  N *a; if (isw(p, "not") && lv <= 2) { a = node(p, E_NOT, 0, 0); p->i++; a->a = bin(p, 2); } else if (isw(p, "not")) { a = node(p, E_NOT, 0, 0); p->i++; a->a = bin(p, 2); } else a = unary(p);
  for (int l; ;) { int o = bin_op(p, &l); if (o < 0 || l < lv) return a; N *x = node(p, E_BIN, a, 0); x->op = o; p->i++; if (o == O_POW && isop(p, '-')) x->b = unary(p); else x->b = bin(p, l + 1); a = x; }
}
static N *expr(P *p) { return bin(p, -3); }

// ---- 선언 ----
static void as_type(P *p, Ty *ty, char suf) {
  if (suf) ty->vt = vt_suffix(suf);
  if (eatw(p, "as")) {
    if (eatw(p, "new")) ty->isnew = 1; Str *s = typename_(p); int vt = vt_name(s); ty->vt = vt ? vt : VT_OBJ; if (!vt) ty->cls = s;
    if (vt == VT_BSTR && eat(p, '*')) ty->fixn = prim(p, 0); if (eat(p, '(')) { need(p, ')'); ty->arr = 1; }
  }
}
static Var *add_var(Var **v, u32 *n, Var x) { *v = grow(*v, (*n + 1) * sizeof x); (*v)[*n] = x; return &(*v)[(*n)++]; }
static void default_ty(P *p, Ty *ty, Str *s) { if (!ty->vt) { u32 c = chars(s)[0] - 'a'; ty->vt = c < 26 && p->m->deft[c] ? p->m->deft[c] : VT_VAR; } }
static Var one_var(P *p) {
  Var x = {0}; x.v = UNDEF; if (eatw(p, "withevents")) x.withev = 1; Tok *t = cur(p); x.name = ident(p); char suf = t->suf;
  if (eat(p, '(')) { x.ty.arr = 1; if (!isop(p, ')')) x.ty.dims = args(p, ')'); need(p, ')'); }
  as_type(p, &x.ty, suf); default_ty(p, &x.ty, x.name); x.in = p->m; return x;
}
static St_ *emit(P *p, int op, N *a, N *b) { Proc *f = p->p; f->st = grow(f->st, (f->n + 1) * sizeof *f->st); St_ *s = &f->st[f->n++]; memset(s, 0, sizeof *s); s->op = op; s->a = a; s->b = b; s->to = -1; s->pos = cur(p)->pos; return s; }
static int tmp(P *p) { Var v = {0}; v.ty.vt = VT_VAR; v.v = UNDEF; v.name = a_empty; add_var(&p->p->loc, &p->p->nloc, v); return p->p->nloc - 1; }
static void skip_eol(P *p) { while (cur(p)->t == T_EOL || isop(p, ':')) p->i++; }
static int local_of(Proc *f, Str *s) { for (u32 i = 0; i < f->nloc; i++) if (f->loc[i].name == s) return i; return -1; }
static void dim(P *p, int pub, int stat, int konst) { // 프로시저 밖이면 모듈의 변수, 안이면 그 프로시저의 변수
  do {
    u32 pos = p->i; Var x = one_var(p); x.pub = pub; if (konst) { need(p, '='); x.init = expr(p); x.konst = 1; }
    if (!p->p) { add_var(&p->m->v, &p->m->nv, x); continue; }
    if (local_of(p->p, x.name) >= 0) { p->i = pos; synt(p, "Duplicate declaration in current scope"); }
    x.opt = stat ? 2 : 0; add_var(&p->p->loc, &p->p->nloc, x); if (x.ty.arr && !stat) { St_ *s = emit(p, S_DIM, 0, 0); s->slot = p->p->nloc - 1; } // 여러 번 지나가도 처음 한 번만 만든다
  } while (eat(p, ','));
}

// ---- 문장 ----
static void rest(P *p) { while (cur(p)->t != T_EOL && cur(p)->t != T_END) p->i++; }
static void stmt(P *p); static void jump_to(P *p, u32 st, int which) { p->fix = grow(p->fix, (p->nfix + 1) * sizeof *p->fix); Tok *t = cur(p); Str *s; if (t->t == T_NUM) { char b[20]; snprintf(b, 20, "%d", (i32)cd(t->v)); s = A(b); pin(s); p->i++; } else s = ident(p); p->fix[p->nfix++] = (struct Fix){s, st, t->pos, which}; }
static void label(P *p, Str *s) { p->lab = grow(p->lab, (p->nlab + 1) * sizeof *p->lab); p->lab[p->nlab++] = (struct Lab){s, p->p->n}; }
static int at2(P *p, const char *a, const char *b) { return isw(p, a) && (!b || tword(&p->t[p->i + 1], b)); }
static u32 *g_exits; static u32 g_exitn; static int g_loops[3] = {-1, -1, -1}; // Exit For / Do. 나갈 곳은 블록이 끝나야 안다
typedef struct { u32 st; int kind; } Out; static Out *g_outs; static u32 g_outn;
static void close_loop(P *p, u32 from, int kind) { u32 j = from; for (u32 i = from; i < g_outn; i++) if (g_outs[i].kind == kind) p->p->st[g_outs[i].st].to = p->p->n; else g_outs[j++] = g_outs[i]; g_outn = j; }
static void block(P *p, int (*end)(P *)) { for (;;) { skip_eol(p); if (cur(p)->t == T_END) synt(p, "Block without end"); if (end(p)) return; stmt(p); if (!ateol(p)) { if (end(p)) return; synt(p, "Expected: end of statement"); } } }
static int e_if(P *p) { return at2(p, "end", "if") || isw(p, "else") || isw(p, "elseif") || isw(p, "endif"); }
static int e_next(P *p) { return isw(p, "next"); } static int e_loop(P *p) { return isw(p, "loop"); } static int e_wend(P *p) { return isw(p, "wend"); }
static int e_sel(P *p) { return at2(p, "end", "select") || (isw(p, "case")); } static int e_with(P *p) { return at2(p, "end", "with"); }
static int e_sub(P *p) { return at2(p, "end", "sub") || at2(p, "end", "function") || at2(p, "end", "property"); }
static void line_stmts(P *p) { // 한 줄짜리 If의 몸
  for (;;) { while (eat(p, ':')); if (cur(p)->t == T_EOL || cur(p)->t == T_END || isw(p, "else")) return; if (cur(p)->t == T_NUM) { u32 s = p->p->n; emit(p, S_GOTO, 0, 0); jump_to(p, s, 0); } else stmt(p); if (!isop(p, ':') && cur(p)->t != T_EOL && cur(p)->t != T_END && !isw(p, "else")) synt(p, "Expected: end of statement"); }
}
static void p_if(P *p) {
  N *c = expr(p); u32 st = p->p->n; emit(p, S_IFNOT, c, 0); u32 *outs = 0, no = 0; if (!eatw(p, "then") && !isw(p, "goto")) synt(p, "Expected: Then or GoTo");
  if (cur(p)->t != T_EOL) { line_stmts(p); if (eatw(p, "else")) { u32 j = p->p->n; emit(p, S_GOTO, 0, 0); p->p->st[st].to = p->p->n; line_stmts(p); p->p->st[j].to = p->p->n; } else p->p->st[st].to = p->p->n; return; }
  for (;;) {
    block(p, e_if); if (at2(p, "end", "if") || isw(p, "endif")) { p->i += isw(p, "endif") ? 1 : 2; break; }
    outs = grow(outs, (no + 1) * 4); outs[no++] = p->p->n; emit(p, S_GOTO, 0, 0); if (st != ~0u) p->p->st[st].to = p->p->n; st = ~0u;
    if (eatw(p, "elseif")) { c = expr(p); eatw(p, "then"); st = p->p->n; emit(p, S_IFNOT, c, 0); } else p->i++;
  }
  if (st != ~0u) p->p->st[st].to = p->p->n; while (no) p->p->st[outs[--no]].to = p->p->n; free(outs);
}
static int g_nextmore; // Next j, i 처럼 한 번에 여럿을 닫을 때 남은 수
static void p_next(P *p) { if (g_nextmore) { g_nextmore--; return; } needw(p, "next"); if (ateol(p)) return; prim(p, 0); while (eat(p, ',')) { prim(p, 0); g_nextmore++; } }
static void body_next(P *p) { for (;;) { skip_eol(p); if (cur(p)->t == T_END) synt(p, "For without Next"); if (g_nextmore || e_next(p)) return; stmt(p); if (g_nextmore) return; if (!ateol(p) && !e_next(p)) synt(p, "Expected: end of statement"); } }
static void p_for(P *p) {
  u32 o0 = g_outn;
  if (eatw(p, "each")) { N *v = prim(p, 0); needw(p, "in"); N *in = expr(p); int k = tmp(p); tmp(p); u32 st = p->p->n; St_ *s = emit(p, S_EACH, v, in); s->slot = k; u32 top = p->p->n; s = emit(p, S_EACHN, v, 0); s->slot = k; body_next(p); p_next(p); s = emit(p, S_GOTO, 0, 0); s->to = top; p->p->st[top].to = p->p->n; p->p->st[st].to = p->p->n; close_loop(p, o0, 0); return; }
  N *v = prim(p, 0); need(p, '='); N *a = expr(p); needw(p, "to"); N *b = expr(p), *c = eatw(p, "step") ? expr(p) : 0; int k = tmp(p); tmp(p); u32 st = p->p->n; St_ *s = emit(p, S_FOR, v, a); s->c = b; s->d = c; s->slot = k; body_next(p); p_next(p);
  s = emit(p, S_NEXT, v, 0); s->slot = k; s->to = st + 1; p->p->st[st].to = p->p->n; close_loop(p, o0, 0);
}
static void p_do(P *p) {
  u32 o0 = g_outn, top = p->p->n; int st = -1; if (isw(p, "while") || isw(p, "until")) { int u = isw(p, "until"); p->i++; N *c = expr(p); st = p->p->n; emit(p, S_IFNOT, c, 0)->mode = u; }
  block(p, e_loop); p->i++; if (isw(p, "while") || isw(p, "until")) { int u = isw(p, "until"); p->i++; N *c = expr(p); St_ *s = emit(p, S_IFNOT, c, 0); s->mode = !u; s->to = top; } else emit(p, S_GOTO, 0, 0)->to = top;
  if (st >= 0) p->p->st[st].to = p->p->n; close_loop(p, o0, 1);
}
static void p_select(P *p) {
  needw(p, "case"); N *x = expr(p); int k = tmp(p); emit(p, S_STORE, x, 0)->slot = k; u32 *outs = 0, no = 0; int st = -1; skip_eol(p);
  while (!at2(p, "end", "select")) {
    needw(p, "case"); if (st >= 0) p->p->st[st].to = p->p->n; st = -1;
    if (eatw(p, "else")) ; else {
      N *head = 0, **at = &head; do { N *c; if (eatw(p, "is") || (cur(p)->t == T_OP && strchr("=<>nlg", cur(p)->op))) { int l, o = bin_op(p, &l); if (o < 0) synt(p, "Expected: comparison"); p->i++; c = node(p, E_PLUS, 0, 0); c->op = o; c->a = expr(p); } else { c = node(p, E_PLUS, 0, 0); c->op = O_EQ; c->a = expr(p); if (eatw(p, "to")) { c->t = E_RANGE; c->b = expr(p); } } *at = c; at = &c->next; } while (eat(p, ','));
      st = p->p->n; emit(p, S_CASE, head, 0)->slot = k;
    }
    block(p, e_sel); outs = grow(outs, (no + 1) * 4); outs[no++] = p->p->n; emit(p, S_GOTO, 0, 0);
  }
  p->i += 2; if (st >= 0) p->p->st[st].to = p->p->n; while (no) p->p->st[outs[--no]].to = p->p->n; free(outs);
}
static N *filenum(P *p) { eat(p, '#'); return expr(p); }
static N *print_list(P *p) { // ;와 ,를 구별해서. v: 뒤에 온 것(0 끝, ; 붙여, , 다음 칸)
  N *head = 0, **at = &head; while (!ateol(p) && !isw(p, "else")) { N *x = node(p, E_PLUS, 0, 0); if (!isop(p, ';') && !isop(p, ',')) x->a = expr(p); x->op = isop(p, ';') ? ';' : isop(p, ',') ? ',' : 0; if (x->op) p->i++; else if (!ateol(p) && !isw(p, "else")) x->op = ';'; *at = x; at = &x->next; } return head;
}
static void stmt(P *p) {
  Tok *t = cur(p), *q = &p->t[p->i + 1]; u32 pos = t->pos; St_ *s;
  int first = !p->i || p->t[p->i - 1].t == T_EOL;
  if (first && t->t == T_NUM) { char b[20]; snprintf(b, 20, "%d", (i32)cd(t->v)); Str *l = A(b); pin(l); label(p, l); p->i++; eat(p, ':'); emit(p, S_NOP, 0, 0)->mode = (i32)cd(t->v); if (ateol(p)) return; t = cur(p); q = t + 1; }
  if (t->t == T_ID && first && q->t == T_OP && q->op == ':' && !(str_is(t->s, "else") || str_is(t->s, "stop") || str_is(t->s, "return") || str_is(t->s, "beep") || str_is(t->s, "doevents") || str_is(t->s, "end") || str_is(t->s, "do") || str_is(t->s, "loop") || str_is(t->s, "wend") || str_is(t->s, "close") || str_is(t->s, "randomize"))) { label(p, t->s); p->i += 2; if (ateol(p)) return; stmt(p); return; }
  #define ST(o, a, b) (s = emit(p, o, a, b), s->pos = pos, s)
  if (t->t == T_ID && t->op != '[' && !t->suf) {
    int eq = q->t == T_OP && (q->op == '=' || (q->op == '.' && !q->sp)); const Str *w = t->s; (void)w;
    #define W(x) (str_is(t->s, x) && !eq)
    if (W("if")) { p->i++; p_if(p); return; }
    if (W("for")) { p->i++; p_for(p); return; }
    if (W("do")) { p->i++; p_do(p); return; }
    if (W("while")) { p->i++; u32 top = p->p->n; N *c = expr(p); emit(p, S_IFNOT, c, 0); block(p, e_wend); p->i++; emit(p, S_GOTO, 0, 0)->to = top; p->p->st[top].to = p->p->n; return; }
    if (W("select")) { p->i++; p_select(p); return; }
    if (W("with")) { p->i++; N *x = expr(p); int k = tmp(p), was = p->nowith; ST(S_WITHOBJ, x, 0)->slot = k; p->nowith = k + 1; block(p, e_with); p->i += 2; p->nowith = was; return; }
    if (W("set") && q->t == T_ID | (q->t == T_OP && q->op == '.')) { p->i++; N *l = prim(p, 0); need(p, '='); N *r = expr(p); ST(S_SET, l, r); return; }
    if (W("let") && q->t == T_ID) { p->i++; N *l = prim(p, 0); need(p, '='); N *r = expr(p); ST(S_LET, l, r); return; }
    if (W("call")) { p->i++; N *c = prim(p, 0); ST(S_CALL_, c, 0); return; }
    if (W("dim") || W("static") || W("const")) { int st = str_is(t->s, "static"), k = str_is(t->s, "const"); p->i++; dim(p, 0, st, k); return; }
    if (W("redim")) { p->i++; int keep = eatw(p, "preserve"); do { N *x = prim(p, 0); Ty ty = {0}; if (x->t != E_CALL) synt(p, "Expected: array"); as_type(p, &ty, 0); if (x->a->t == E_NAME && ty.vt == 0 && x->a->op) ty.vt = vt_suffix(x->a->op); ST(S_REDIM, x, 0)->mode = keep; if (ty.vt) { s->var = more(sizeof(Var)); s->var->ty = ty; } } while (eat(p, ',')); return; }
    if (W("erase")) { p->i++; do { N *x = prim(p, 0); ST(S_ERASE, x, 0); } while (eat(p, ',')); return; }
    if (W("goto")) { p->i++; u32 k = p->p->n; ST(S_GOTO, 0, 0); jump_to(p, k, 0); return; }
    if (W("gosub")) { p->i++; u32 k = p->p->n; ST(S_GOSUB, 0, 0); jump_to(p, k, 0); return; }
    if (W("return") && (ateol(p) || q->t != T_OP)) { p->i++; ST(S_RETURN, 0, 0); return; }
    if (W("on")) {
      p->i++; eatw(p, "local"); if (eatw(p, "error")) { u32 k = p->p->n; if (eatw(p, "resume")) { needw(p, "next"); ST(S_ONERR, 0, 0)->mode = 2; return; } needw(p, "goto"); ST(S_ONERR, 0, 0)->mode = 1; if (isop(p, '-')) { p->i += 2; s->mode = 3; return; } if (cur(p)->t == T_NUM && !(cur(p)->v & 0xffffffff)) { p->i++; s->mode = 0; return; } jump_to(p, k, 0); return; }
      N *x = expr(p); int sub = isw(p, "gosub"); p->i++; int k0 = p->p->n; int cnt = 0; u32 save = p->i; do { jump_to(p, 0, 0); p->nfix--; cnt++; } while (eat(p, ',')); p->i = save; St_ *g = ST(S_ONGO, x, 0); g->mode = cnt; g->to = sub; for (int i = 0; i < cnt; i++) { u32 k = p->p->n; emit(p, sub ? S_GOSUB : S_GOTO, 0, 0); jump_to(p, k, 0); eat(p, ','); if (sub) ; } (void)k0; return;
    }
    if (W("resume")) { p->i++; u32 k = p->p->n; ST(S_RESUME, 0, 0); if (eatw(p, "next")) s->mode = 1; else if (ateol(p) || (cur(p)->t == T_NUM && !(cur(p)->v & 0xffffffff) && ++p->i)) s->mode = 0; else { s->mode = 2; jump_to(p, k, 0); } return; }
    if (W("exit")) { p->i++; Str *k = ident(p); if (str_is(k, "for") || str_is(k, "do")) { g_outs = grow(g_outs, (g_outn + 1) * sizeof *g_outs); g_outs[g_outn++] = (Out){p->p->n, str_is(k, "do")}; ST(S_GOTO, 0, 0); } else ST(S_EXITP, 0, 0); return; }
    if (W("end") && (q->t == T_EOL || q->t == T_END || (q->t == T_OP && q->op == ':') || tword(q, "else"))) { p->i++; ST(S_END, 0, 0); return; }
    if (W("stop") && q->t != T_OP) { p->i++; ST(S_STOP, 0, 0); return; }
    if (W("error") && q->t != T_EOL) { p->i++; N *x = expr(p); ST(S_RAISE, x, 0); return; }
    if (W("raiseevent")) { p->i++; N *x = prim(p, 0); ST(S_EVENT, x, 0); return; }
    if ((W("lset") || W("rset")) && q->t == T_ID) { int r = str_is(t->s, "rset"); p->i++; N *l = prim(p, 0); need(p, '='); N *x = expr(p); ST(r ? S_RSET : S_LSET, l, x); return; }
    if (W("open") && q->t != T_EOL) { // Open 이름 For 방식 As #번호
      p->i++; N *nm = expr(p); int mode = 4; N *len = 0; if (eatw(p, "for")) { Str *k = ident(p); mode = str_is(k, "input") ? 1 : str_is(k, "output") ? 2 : str_is(k, "append") ? 3 : str_is(k, "binary") ? 5 : 4; }
      while (!isw(p, "as")) { if (ateol(p)) synt(p, "Expected: As"); p->i++; } p->i++; N *no = filenum(p); if (eatw(p, "len")) { need(p, '='); len = expr(p); } ST(S_OPEN, nm, no)->mode = mode; s->c = len; return; }
    if (W("close")) { p->i++; if (ateol(p) || isw(p, "else")) { ST(S_CLOSE, 0, 0); return; } do { N *x = filenum(p); ST(S_CLOSE, x, 0); } while (eat(p, ',')); return; }
    if (W("reset") && ateol(p + 0) ) { }
    if ((W("print") || W("write")) && q->t == T_OP && q->op == '#') { int wr = str_is(t->s, "write"); p->i++; N *no = filenum(p); eat(p, ','); N *l = print_list(p); ST(wr ? S_WRITE : S_PRINT, no, l); return; }
    if (W("line") && tword(q, "input")) { p->i += 2; N *no = filenum(p); need(p, ','); N *l = prim(p, 0); ST(S_LINEIN, no, l); return; }
    if (W("input") && q->t == T_OP && q->op == '#') { p->i++; N *no = filenum(p); need(p, ','); N *l = args(p, 0); ST(S_INPUT, no, l); return; }
    if ((W("get") || W("put")) && ((q->t == T_OP && q->op == '#') || q->t == T_NUM || q->t == T_ID)) { int pu = str_is(t->s, "put"); p->i++; N *no = filenum(p), *at = 0; need(p, ','); if (!isop(p, ',')) at = expr(p); need(p, ','); N *l = pu ? expr(p) : prim(p, 0); ST(pu ? S_PUT : S_GET, no, at)->c = l; return; }
    if (W("seek") && q->t != T_EOL && !(q->t == T_OP && q->op == '(')) { p->i++; N *no = filenum(p); need(p, ','); N *x = expr(p); ST(S_SEEK, no, x); return; }
    if ((W("lock") || W("unlock")) && q->t != T_EOL) { while (!ateol(p)) p->i++; ST(S_NOP, 0, 0); return; }
    if (W("name") && q->t != T_EOL && !(q->t == T_OP && q->op != '(')) { u32 j = p->i; p->i++; N *a = expr(p); if (eatw(p, "as")) { N *b = expr(p); ST(S_NAMEAS, a, b); return; } p->i = j; }
    if (W("attribute")) { for (; cur(p)->t != T_EOL; p->i++) if (isw(p, "vb_usermemid")) { Tok *z = cur(p) + 2; if (z->t == T_NUM && !cd(z->v)) p->p->isdef = 1; if (z->t == T_OP && z->op == '-' && z[1].t == T_NUM && cd(z[1].v) == 4) p->p->isenum = 1; } return; }
    if (W("option")) { rest(p); return; }
    if ((str_is(t->s, "mid") || str_is(t->s, "midb")) && q->t == T_OP && q->op == '(') { u32 j = p->i; p->i++; eat(p, '('); N *l = prim(p, 0); if (eat(p, ',')) { N *a = expr(p), *b = eat(p, ',') ? expr(p) : 0; if (eat(p, ')') && eat(p, '=')) { N *x = expr(p); ST(S_MID, l, x)->c = a; s->d = b; return; } } p->i = j; }
    if (W("debug") || (str_is(t->s, "debug") && q->t == T_OP && q->op == '.')) { Tok *r = q + 1; if (tword(r, "print")) { p->i += 3; N *l = print_list(p); ST(S_DEBUG, l, 0); return; } if (tword(r, "assert")) { p->i += 3; N *x = expr(p); ST(S_DEBUG, x, 0)->mode = 1; return; } }
  }
  if (t->t == T_ID && t->suf == '$' && str_is(t->s, "mid") && q->t == T_OP && q->op == '(') { u32 j = p->i; p->i += 2; N *l = prim(p, 0); if (eat(p, ',')) { N *a = expr(p), *b = eat(p, ',') ? expr(p) : 0; if (eat(p, ')') && eat(p, '=')) { N *x = expr(p); ST(S_MID, l, x)->c = a; s->d = b; return; } } p->i = j; }
  N *l = prim(p, 1);
  if (eat(p, '=')) { N *r = expr(p); ST(S_LET, l, r); return; }
  if (!ateol(p) && !isw(p, "else")) { N *c = node(p, E_CALL, l, 0); c->pos = l->pos; c->b = args(p, 0); l = c; } else if (l->t == E_CALL && l->b && !l->b->next && l->b->t != E_NAMED && l->b->t != E_MISS) { N *w = node(p, E_PAREN, l->b, 0); w->pos = l->b->pos; l->b = w; } // f (x)는 x를 값으로 넘긴다
  if (isop(p, ';')) synt(p, "Expected: end of statement");
  ST(S_CALL_, l, 0);
}
static void params(P *p, Proc *f) {
  if (!eat(p, '(')) return; while (!isop(p, ')')) { Var x = {0}; x.v = UNDEF; for (;;) { if (eatw(p, "optional")) x.opt = 1; else if (eatw(p, "byval")) x.byval = 1; else if (eatw(p, "byref")) x.byval = 0; else if (eatw(p, "paramarray")) x.parr = 1; else break; }
    Tok *t = cur(p); x.name = ident(p); if (eat(p, '(')) { need(p, ')'); x.ty.arr = 1; } as_type(p, &x.ty, t->suf); default_ty(p, &x.ty, x.name); if (eat(p, '=')) x.init = expr(p); x.in = p->m; add_var(&f->loc, &f->nloc, x); f->npar++; if (!eat(p, ',')) break; }
  need(p, ')');
}
static void finish_proc(P *p) { for (u32 i = 0; i < p->nfix; i++) { u32 k = 0; while (k < p->nlab && p->lab[k].s != p->fix[i].s) k++; if (k == p->nlab) { while (p->i && p->t[p->i].pos > p->fix[i].pos) p->i--; synt(p, "Label not defined"); } p->p->st[p->fix[i].st].to = p->lab[k].at; } p->nfix = p->nlab = 0; }
static void proc(P *p, int pub, int stat) {
  Proc *f = more(sizeof *f); u32 from = cur(p)->pos; f->in = p->m; f->pub = pub; f->statics = stat; f->pos = from; if (eatw(p, "sub")) f->kind = 0; else if (eatw(p, "function")) f->kind = 1; else { p->i++; f->kind = eatw(p, "get") ? 2 : eatw(p, "let") ? 3 : (needw(p, "set"), 4); }
  Tok *t = cur(p); f->name = ident(p); params(p, f); as_type(p, &f->ret, t->suf); default_ty(p, &f->ret, f->name); eatw(p, "static");
  f->fn.name = t->raw; f->fn.src = &p->m->src; f->fn.from = from; if (f->kind == 1 || f->kind == 2) { Var r = {0}; r.v = UNDEF; r.name = f->name; r.ty = f->ret; if (f->ret.arr) r.ty.dims = 0; add_var(&f->loc, &f->nloc, r); }
  p->p = f; g_outn = 0; p->nowith = 0; g_nextmore = 0; p->nlab = p->nfix = 0; block(p, e_sub); p->i += 2; finish_proc(p); p->p = 0; p->m->p = grow(p->m->p, (p->m->np + 1) * sizeof f); p->m->p[p->m->np++] = f;
}
static void declare(P *p, int pub) { // 윈도우 함수를 바로 부르는 선언
  eatw(p, "ptrsafe"); Proc *f = more(sizeof *f); f->in = p->m; f->pub = pub; f->isdecl = 1; f->kind = eatw(p, "function") ? 1 : (needw(p, "sub"), 0); Tok *t = cur(p); f->name = ident(p); f->alias = t->raw; eatw(p, "cdecl"); needw(p, "lib"); f->lib = S(cur(p)->v); p->i++; if (eatw(p, "alias")) { f->alias = S(cur(p)->v); p->i++; }
  params(p, f); as_type(p, &f->ret, t->suf); if (!f->ret.vt) f->ret.vt = VT_I4; f->fn.name = t->raw; f->fn.src = &p->m->src; f->fn.from = t->pos; p->m->p = grow(p->m->p, (p->m->np + 1) * sizeof f); p->m->p[p->m->np++] = f;
}
static void module(P *p) {
  Mod *m = p->m; lex(p);
  for (;;) {
    skip_eol(p); if (cur(p)->t == T_END) break; int pub = -1, stat = 0; u32 at = p->i;
    for (;;) { if (eatw(p, "public") || eatw(p, "global") || eatw(p, "friend")) pub = 1; else if (eatw(p, "private")) pub = 0; else if (isw(p, "static") && (tword(cur(p) + 1, "sub") || tword(cur(p) + 1, "function") || tword(cur(p) + 1, "property"))) { p->i++; stat = 1; } else break; }
    if (eatw(p, "attribute")) { if (isw(p, "vb_predeclaredid") && tword(cur(p) + 2, "true") && m->cls) m->cls = 2; rest(p); }
    else if (eatw(p, "option")) { if (eatw(p, "explicit")) m->expl = 1; else if (eatw(p, "base")) { m->base = cur(p)->t == T_NUM && (cur(p)->v & 1); } else if (eatw(p, "compare")) m->text = isw(p, "text"); rest(p); }
    else if (isw(p, "sub") || isw(p, "function") || isw(p, "property")) proc(p, pub != 0, stat);
    else if (eatw(p, "declare")) declare(p, pub != 0);
    else if (isw(p, "type") && cur(p)[1].t == T_ID) { p->i++; Rec *r = more(sizeof *r); r->name = ident(p); r->in = m; r->pub = pub != 0; for (;;) { skip_eol(p); if (at2(p, "end", "type")) { p->i += 2; break; } if (cur(p)->t == T_END) synt(p, "Expected: End Type"); Var x = one_var(p); add_var(&r->f, &r->n, x); } m->r = grow(m->r, (m->nr + 1) * sizeof r); m->r[m->nr++] = r; }
    else if (isw(p, "enum") && cur(p)[1].t == T_ID) { p->i++; Rec *r = more(sizeof *r); r->name = ident(p); r->in = m; r->pub = 2; m->r = grow(m->r, (m->nr + 1) * sizeof r); m->r[m->nr++] = r; Str *prev = 0;
      for (;;) { skip_eol(p); if (at2(p, "end", "enum")) { p->i += 2; break; } if (cur(p)->t == T_END) synt(p, "Expected: End Enum"); Var x = {0}; x.v = UNDEF; x.name = ident(p); x.ty.vt = VT_I4; x.konst = 1; x.pub = pub != 0; x.in = m; if (eat(p, '=')) x.init = expr(p); else if (prev) { N *a = node(p, E_NAME, 0, 0), *b = node(p, E_CONST, 0, 0); a->s = prev; b->v = INT(1); x.init = node(p, E_BIN, a, b); x.init->op = O_ADD; } else { x.init = node(p, E_CONST, 0, 0); x.init->v = INT(0); } prev = x.name; add_var(&m->v, &m->nv, x); add_var(&r->f, &r->n, x); } }
    else if (eatw(p, "const")) dim(p, pub > 0, 0, 1); else if (eatw(p, "dim")) dim(p, 0, 0, 0); else if (eatw(p, "event") || eatw(p, "implements")) rest(p);
    else if (cur(p)->t == T_ID && str_is(cur(p)->s, "version") && at == p->i) { rest(p); while (!isw(p, "end") && cur(p)->t != T_END) p->i++; p->i++; } // 내보낸 .cls 파일의 머리
    else if (cur(p)->t == T_ID && chars(cur(p)->s)[0] == 'd' && cur(p)->s->len > 5 && chars(cur(p)->s)[1] == 'e' && chars(cur(p)->s)[2] == 'f' && pub < 0) { Str *w = ident(p); int vt = vt_name(str16(chars(w) + 3, w->len - 3)); static const struct { const char *s; int v; } q[] = {{"defint", VT_I2}, {"deflng", VT_I4}, {"defsng", VT_R4}, {"defdbl", VT_R8}, {"defcur", VT_CY}, {"defstr", VT_BSTR}, {"defbool", VT_BOOL}, {"defbyte", VT_UI1}, {"defdate", VT_DATE}, {"defobj", VT_OBJ}, {"defvar", VT_VAR}}; for (int i = 0; i < LEN(q); i++) if (str_is(w, q[i].s)) vt = q[i].v; if (!vt) synt(p, "Expected: declaration");
      do { u32 a = chars(ident(p))[0] - 'a', b = a; if (eat(p, '-')) b = chars(ident(p))[0] - 'a'; for (; a <= b && b < 26; a++) m->deft[a] = vt; } while (eat(p, ',')); }
    else if (pub >= 0 && cur(p)->t == T_ID) dim(p, pub, 0, 0);
    else synt(p, "Invalid outside procedure");
    if (!ateol(p)) synt(p, "Expected: end of statement");
  }
  for (u32 i = 0; i < p->n; i++) if (p->t[i].t == T_NUM || p->t[i].t == T_STRING) if (TAG(p->t[i].v) >= T_STR) keep(p->t[i].v); // 글에 적힌 날짜 따위는 쓸어 내지 않는다
  free(p->t);
}
