// 나무를 따라 걸으며 실행한다.
enum { DONE, BREAK, CONTINUE, RETURN };
typedef struct { V *p; Obj *o; int ro; } Ref; // 이름이 가리키는 곳. 칸이거나 물건의 속성
static int ex(Node *n, Frame *f);
static NORETURN void no_name(Str *k) { failf(g_old ? "TypeError" : "ReferenceError", "'%s' is undefined", k); }
static Scope *scope(int kind, Scope *up) { Scope *s = cell(K_SCOPE, sizeof(Scope)); s->h.a = kind; s->up = up; s->v = s->in; return s; }
extern Scope *g_top;
static Frame *cc_frame(void) { static Fn fn; static Frame f; f.sc = f.vars = g_top; f.self = UNDEF; f.fn = &fn; return &f; } // 조건부 컴파일의 셈은 아무 함수 안도 아니다
enum { F_NEW, F_SLOT, F_CATCH, F_GLOBAL, F_ANY };
/// 이름 찾기. 한 번 찾은 길(몇 겹 위의 몇째 칸)은 나무에 적어 둔다. with나 eval이 끼면 길이 바뀔 수 있어 그때마다 걷는다.
static NOINLINE int look(Node *n, Scope *s, Ref *r) {
  Str *k = n->s; int fixed = n->st == F_NEW; u32 hops = 0; D d;
  r->p = 0; r->o = 0; r->ro = 0;
  for (; s; s = s->up, hops++) switch (s->h.a) {
    case S_FN: {
      u32 i = slot_of(s->f, k, 0);
      if (i != ~0u) { if (fixed && hops < 250) { n->st = F_SLOT; n->hops = hops; n->slot = i; } r->p = &s->v[i]; return 1; }
      if (s->f->has_eval) { fixed = 0; n->st = F_ANY; if (s->o && own(s->o, k, &d)) { r->o = s->o; return 1; } }
      break;
    }
    case S_WITH: fixed = 0; n->st = F_ANY; if (find(s->o, k, &d)) { r->o = s->o; r->ro = 2; return 1; } break; // 2: 부를 때 this가 된다
    case S_CATCH: if (s->name == k) { if (fixed && hops < 250) { n->st = F_CATCH; n->hops = hops; } r->p = &s->v[0]; return 1; } break;
    case S_NAME: if (s->name == k) { r->p = &s->v[0]; r->ro = 1; n->st = F_ANY; return 1; } break;
    case S_GLOBAL: if (fixed) n->st = F_GLOBAL; if (find(s->o, k, &d)) { r->o = s->o; return 1; } return 0;
  }
  return 0;
}
static inline V *near(Node *n, Scope *s) { if (n->st != F_SLOT && n->st != F_CATCH) return 0; for (u32 h = n->hops; h--;) s = s->up; return &s->v[n->st == F_SLOT ? n->slot : 0]; }
/// 바깥 변수의 자리. 지난번에 찾은 번호를 나무에 적어 두고, 그 자리에 아직 그 이름이 있는지만 본다
static inline Prop *outer(Node *n) {
  if (n->st != F_GLOBAL) return 0;
  Obj *g = g_global; Prop *p = &g->p[n->slot];
  if (n->slot < g->n && p->k == n->s && (p->fl & (P_W | P_ACC | P_DEAD)) == P_W) return p;
  p = pfind(g, n->s); if (!p || (p->fl & (P_W | P_ACC)) != P_W) return 0;
  n->slot = (u32)(p - g->p); return p;
}
static inline Prop *quick(Node *n) { Obj *g = g_global; Prop *p = &g->p[n->slot]; return n->st == F_GLOBAL && n->slot < g->n && p->k == n->s && (p->fl & (P_W | P_ACC | P_DEAD)) == P_W ? p : 0; }
/// a.b. 지난번에 찾은 자리에 같은 이름이 있으면 바로 쓴다. 같은 꼴의 물건은 속성이 같은 차례로 들어 있어 물건이 달라도 잘 맞는다
static inline V dot(Node *n, V b) {
  Obj *o = is_obj(b) ? O(b) : is_str(b) ? P_string : 0; Str *k = n->s;
  if (o && n->slot < o->n && o->p[n->slot].k == k && !(o->p[n->slot].fl & (P_ACC | P_DEAD))) return o->p[n->slot].v;
  V v = get_dot(b, k);
  if (o && k != a_length) { Prop *p = pfind(o, k); if (p) n->slot = (u32)(p - o->p); }
  return v;
}
static NOINLINE V far(Node *n, Frame *f) {
  Prop *q = outer(n); if (q) return q->v;
  Ref r; if (!look(n, f->sc, &r)) no_name(n->s);
  return r.p ? *r.p : oget(r.o, n->s);
}
static void assign(Str *k, Ref *r, int found, V v) {
  if (!found) oput(g_global, k, v); // 아무 데도 없는 이름에 넣으면 바깥 변수가 생긴다
  else if (r->p) { if (r->ro != 1) *r->p = v; }
  else oput(r->o, k, v);
}
static Obj *closure(Fn *fn, Scope *sc) { Obj *o = mk(C_FUNCTION, P_function); o->u.f.fn = 0; o->u.f.f = fn; o->u.f.sc = sc; o->u.f.to = 0; o->u.f.args = 0; o->u.f.n = 0; o->ctor = 1; return o; }

static NOINLINE Obj *arguments(Obj *me, Scope *s, V *a, int n) {
  Fn *f = s->f; Obj *o = mk(C_ARGS, P_object);
  o->u.args.map = 0; o->u.args.sc = s; o->u.args.n = 0;
  room(o, n ? n : 1); memcpy(o->el, a, n * 8); o->len = n;
  u32 m = n < (int)f->np ? n : f->np;
  if (m) { o->u.args.map = more(m * 4); o->u.args.n = m; for (u32 i = 0; i < m; i++) { o->u.args.map[i] = i; for (u32 j = i + 1; j < f->np; j++) if (f->names[j] == f->names[i]) o->u.args.map[i] = -1; } }
  padd(o, a_length, INT(n), P_W | P_C); padd(o, a_callee, VO(me), P_W | P_C);
  return o;
}
static V run_fn(Obj *me, V self, V *a, int n) {
  Fn *fn = me->u.f.f; Scope *s = scope(S_FN, me->u.f.sc);
  s->f = fn;
  if (fn->n > LEN(s->in)) s->v = more(fn->n * 8);
  for (u32 i = 0; i < fn->n; i++) s->v[i] = i < (u32)n && i < fn->np ? a[i] : UNDEF;
  s->n = fn->n;
  if (fn->uses_args && fn->arg_slot >= 0) s->v[fn->arg_slot] = VO(arguments(me, s, a, n));
  for (Node *d = fn->decls; d; d = d->next) { if (!d->st) d->slot = slot_of(fn, d->fn->name, 0), d->st = 1; s->v[d->slot] = VO(closure(d->fn, s)); }
  Frame f = {s, s, self, UNDEF, fn, 0, 0, g_fr, me};
  g_fr = &f;
  for (Node *b = fn->body; b; b = b->next) if (ex(b, &f) == RETURN) break; else f.val = UNDEF;
  g_fr = f.up;
  // 안에 함수가 없으면 아무도 이 칸을 붙들지 못한다. 쓸 때까지 두지 않고 바로 돌려준다
  if (!fn->inner && !fn->uses_args && !fn->has_eval) { if (s->v != s->in) free(s->v); s->h.kind = K_FREE; Free *x = (Free *)s; int c = (int)((sizeof(Scope) + 15) / 16); x->next = g_free[c]; g_free[c] = x; }
  return f.val;
}
/// 프로그램이나 eval을 돌린다. 변수는 vars에 생긴다
static V run_code(Fn *fn, Scope *sc, Scope *vars, V self, Obj *me) {
  Frame f = {sc, vars, self, UNDEF, fn, 0, 0, g_fr, me};
  u32 fl = P_W | P_E | (fn->kind == 2 ? P_C : 0);
  Obj *o = vars->o;
  if (vars->h.a == S_FN && !o && fn->n) o = vars->o = mk(C_OBJECT, 0);
  g_fr = &f;
  for (Node *d = fn->decls; d; d = d->next) {
    V v = VO(closure(d->fn, sc)); Str *k = d->fn->name; u32 i = vars->h.a == S_FN ? slot_of(vars->f, k, 0) : ~0u; D c;
    if (i != ~0u) vars->v[i] = v;
    else if (own(o, k, &c)) { if (!(c.fl & P_C) && (c.fl & P_ACC || (c.fl & (P_W | P_E)) != (P_W | P_E))) fail("TypeError", "Cannot redefine property"); if (c.fl & P_C) { D x = {v, 0, 0, fl}; define(o, k, &x, H_V | H_W | H_E | H_C, 1); } else oput(o, k, v); }
    else def(o, k, v, fl);
  }
  for (u32 i = 0; i < fn->n; i++) { D c; if ((vars->h.a == S_FN && slot_of(vars->f, fn->names[i], 0) != ~0u) || own(o, fn->names[i], &c)) continue; def(o, fn->names[i], UNDEF, fl); }
  for (Node *b = fn->body; b; b = b->next) if (ex(b, &f) != DONE) break;
  g_fr = f.up;
  return f.val;
}
static V g_eval;
static V do_eval(V code, Frame *f) { // f가 없으면 바깥에서 부른 것
  if (!is_str(code)) return code;
  Src *src = more(sizeof *src); Str *s = S(code); src->n = s->len; src->s = more((size_t)s->len * 2 + 2); memcpy(src->s, chars(s), s->len * 2); src->name = a_empty;
  Fn *fn = parse(src, 2);
  if (f) return run_code(fn, f->sc, f->vars, f->self, f->me);
  extern Scope *g_top; return run_code(fn, g_top, g_top, VO(g_global), 0);
}

static NOINLINE V add_slow(V a, V b) {
  a = to_prim(a, 0); b = to_prim(b, 0);
  if (is_str(a) || is_str(b)) { Str *x = to_str(a), *y = to_str(b); return VS(cat(x, y)); }
  double x = to_num(a); return NUM(x + to_num(b));
}
static V bin(int op, V a, V b) {
  if (is_int(a) && is_int(b)) {
    i32 x = (i32)a, y = (i32)b, z;
    switch (op) {
      case B_ADD: if (!__builtin_add_overflow(x, y, &z)) return INT(z); break;
      case B_SUB: if (!__builtin_sub_overflow(x, y, &z)) return INT(z); break;
      case B_MUL: if (!__builtin_mul_overflow(x, y, &z) && (z || (x >= 0 && y >= 0))) return INT(z); break;
      case B_MOD: if (x >= 0 && y > 0) return INT(x % y); break;
      case B_AND: return INT(x & y); case B_OR: return INT(x | y); case B_XOR: return INT(x ^ y);
      case B_SHL: return INT((u32)x << (y & 31)); case B_SHR: return INT(x >> (y & 31)); case B_USHR: return NUM((u32)x >> (y & 31));
      case B_LT: return BOOL(x < y); case B_GT: return BOOL(x > y); case B_LE: return BOOL(x <= y); case B_GE: return BOOL(x >= y);
      case B_EQ: case B_SEQ: return BOOL(x == y); case B_NE: case B_SNE: return BOOL(x != y);
    }
  }
  if (is_num(a) && is_num(b)) {
    double x = num_of(a), y = num_of(b);
    switch (op) {
      case B_ADD: return NUM(x + y); case B_SUB: return NUM(x - y); case B_MUL: return NUM(x * y); case B_DIV: return NUM(x / y);
      case B_LT: return BOOL(x < y); case B_GT: return BOOL(x > y); case B_LE: return BOOL(x <= y); case B_GE: return BOOL(x >= y);
    }
  }
  int r; double x; i32 i;
  switch (op) {
    case B_ADD: if (is_str(a) && is_str(b)) return VS(cat(S(a), S(b))); return add_slow(a, b);
    case B_SUB: x = to_num(a); return NUM(x - to_num(b));
    case B_MUL: x = to_num(a); return NUM(x * to_num(b));
    case B_DIV: x = to_num(a); return NUM(x / to_num(b));
    case B_MOD: { x = to_num(a); double y = to_num(b); return isinf(y) && !isinf(x) ? NUM(x) : NUM(fmod(x, y)); }
    case B_SHL: i = to_i32(a); return INT((u32)i << (to_i32(b) & 31));
    case B_SHR: i = to_i32(a); return INT(i >> (to_i32(b) & 31));
    case B_USHR: i = to_i32(a); return NUM((u32)i >> (to_i32(b) & 31));
    case B_AND: i = to_i32(a); return INT(i & to_i32(b));
    case B_OR: i = to_i32(a); return INT(i | to_i32(b));
    case B_XOR: i = to_i32(a); return INT(i ^ to_i32(b));
    case B_LT: case B_GE: a = to_prim(a, 1); b = to_prim(b, 1); r = less(a, b); return BOOL(op == B_LT ? r == 1 : r == 0);
    case B_GT: case B_LE: a = to_prim(a, 1); b = to_prim(b, 1); r = less(b, a); return BOOL(op == B_GT ? r == 1 : r == 0);
    case B_EQ: return BOOL(loose(a, b)); case B_NE: return BOOL(!loose(a, b));
    case B_SEQ: return BOOL(strict(a, b)); case B_SNE: return BOOL(!strict(a, b));
    case B_IN: { if (!is_obj(b)) fail("TypeError", "Object expected"); D d; return BOOL(find(O(b), key(a), &d)); }
    default: return BOOL(instance(a, b));
  }
}
static NOINLINE V ev_call(Node *n, Frame *f) {
  Node *c = n->a; V self = UNDEF, fn = UNDEF; int k = 0, i = 0; Str *hk = 0; // hk: 윈도우 물건의 이름을 부를 때 그 이름
  if (n->t == N_NEW) fn = ev(c, f);
  else if (c->t == N_DOT) { self = ev(c->a, f); f->at = n; if (is_obj(self) && O(self)->h.a == C_HOST) hk = c->s; else fn = dot(c, self); }
  else if (c->t == N_IDX) { self = ev(c->a, f); V x = ev(c->b, f); f->at = n; if (is_obj(self) && O(self)->h.a == C_HOST) hk = key(x); else fn = get_idx(self, x); }
  else if (c->t == N_ID && !near(c, f->sc)) {
    Prop *q = outer(c); if (q) { fn = q->v; goto call_it; }
    Ref r; if (!look(c, f->sc, &r)) { if (g_old) fail("TypeError", "Object expected"); no_name(c->s); }
    fn = r.p ? *r.p : oget(r.o, c->s); if (r.ro == 2) self = VO(r.o);
  } else fn = ev(c, f);
call_it:
  for (Node *a = n->b; a; a = a->next) k++;
  V *v = alloca(k * 8 + 8);
  for (Node *a = n->b; a; a = a->next) v[i++] = ev(a->a, f);
  f->at = n;
  if (n->t == N_NEW) return construct(fn, v, k);
  if (hk) return host_call(O(self), hk, v, k);
  if (!callable(fn)) { if (is_obj(fn) && O(fn)->h.a == C_HOST) return host_call(O(fn), 0, v, k); if (c->t == N_DOT || c->t == N_IDX) fail("TypeError", "Object doesn't support this property or method"); fail("TypeError", fn == UNDEF || fn == NUL ? "Object expected" : "Function expected"); }
  if (fn == g_eval && c->t == N_ID && str_is(c->s, "eval")) return k ? do_eval(v[0], f) : UNDEF;
  return call(fn, self, v, k);
}
static NOINLINE V ev_lit(Node *n, Frame *f) {
  if (n->t == N_ARR) { Obj *o = arr(0); for (Node *a = n->a; a; a = a->next) push(o, a->t == N_HOLE ? EMPTY : ev(a, f)); return VO(o); }
  Obj *o = mk(C_OBJECT, P_object);
  for (Node *a = n->a; a; a = a->next) {
    V v = ev(a->b, f);
    if (a->op) { D d = {UNDEF, a->op == 1 ? O(v) : 0, a->op == 2 ? O(v) : 0, P_E | P_C}; define(o, a->s, &d, (a->op == 1 ? H_G : H_S) | H_E | H_C, 0); O(v)->ctor = 0; }
    else if (!o->ix && !pfind(o, a->s)) padd(o, a->s, v, P_ALL); else def(o, a->s, v, P_ALL);
  }
  return VO(o);
}
static NOINLINE V ev_del(Node *n, Frame *f) {
  Node *a = n->a; Ref r;
  if (a->t == N_DOT || a->t == N_IDX) { V b = ev(a->a, f), x = a->t == N_IDX ? ev(a->b, f) : VS(a->s); Obj *o = to_obj(b); return BOOL(del(o, key(x), 0)); }
  if (a->t != N_ID) { ev(a, f); return TRUE_; }
  if (!look(a, f->sc, &r)) return TRUE_;
  return BOOL(!r.p && del(r.o, a->s, 0));
}
/// 넣기, 더해 넣기, 하나 늘리기를 한곳에서. how: 0 넣기, 1 계산해 넣기, 2 앞에서 늘리기, 3 뒤에서 늘리기
static NOINLINE V ev_set(Node *n, Frame *f, int how) {
  Node *t = n->a; V b = UNDEF, x = UNDEF, old = UNDEF, v; V *p = 0; Ref r; int found = 1;
  if (t->t == N_ID) { p = near(t, f->sc); if (!p) { Prop *q = outer(t); if (q && how < 2) { old = q->v; v = ev(n->b, f); f->at = n; if (how) v = bin(n->op, old, v); q = outer(t); if (q) { q->v = v; return v; } oput(g_global, t->s, v); return v; } found = look(t, f->sc, &r); if (how) { if (!found) no_name(t->s); old = r.p ? *r.p : oget(r.o, t->s); } } else old = *p; }
  else if (t->t == N_CALL) { // 윈도우의 물건은 부른 결과에 값을 넣을 수 있다: dict("a") = 1, env.Item("X") = "y"
    Node *c = t->a; V o = c->t == N_DOT || c->t == N_IDX ? ev(c->a, f) : ev(c, f); Str *k = 0; int m = 0, i = 0;
    if (c->t == N_DOT) k = c->s; else if (c->t == N_IDX) k = key(ev(c->b, f));
    if (!is_obj(o) || O(o)->h.a != C_HOST) { ev(t, f); fail("ReferenceError", "Cannot assign to a function result"); }
    for (Node *q = t->b; q; q = q->next) m++;
    V *w = alloca((m + 1) * 8); for (Node *q = t->b; q; q = q->next) w[i++] = ev(q->a, f);
    if (how) old = host_call(O(o), k, w, m);
    w[m] = how == 0 ? ev(n->b, f) : how == 1 ? bin(n->op, old, ev(n->b, f)) : NUM(to_num(old) + (n->op ? 1 : -1));
    f->at = n; host_put(O(o), k, w, m + 1); return how == 3 ? old : w[m];
  }
  else {
    b = ev(t->a, f);
    if (t->t == N_IDX) { x = ev(t->b, f); if (is_none(b)) put_idx(b, x, UNDEF); if (!is_num(x)) x = VS(key(x)); }
    else if (is_none(b)) put_dot(b, t->s, UNDEF);
    if (how) old = t->t == N_DOT ? get_dot(b, t->s) : get_idx(b, x);
  }
  if (how == 0) v = ev(n->b, f);
  else if (how == 1) { v = ev(n->b, f); f->at = n; v = bin(n->op, old, v); }
  else { if (!is_num(old)) old = NUM(to_num(old)); v = is_int(old) && (i32)old != (n->op ? 2147483647 : -2147483647 - 1) ? INT((i32)old + (n->op ? 1 : -1)) : NUM(num_of(old) + (n->op ? 1 : -1)); }
  if (t->t == N_ID) { if (p) *near(t, f->sc) = v; else assign(t->s, &r, found, v); }
  else if (t->t == N_DOT) put_dot(b, t->s, v);
  else put_idx(b, x, v);
  return how == 3 ? old : v;
}
static NOINLINE V ev_chain(Node *n, Frame *f) { // a + b + c + … 수천 개를 이어 쓴 스크립트가 있어 왼쪽으로는 되풀이로 내려간다
  int k = 0; for (Node *m = n; m->t == N_BIN; m = m->a) k++;
  Node **st = k > 64 ? more(k * sizeof *st) : alloca(k * sizeof *st); int i = 0;
  for (Node *m = n; m->t == N_BIN; m = m->a) st[i++] = m;
  V v = ev(st[k - 1]->a, f);
  while (i--) { V b = ev(st[i]->b, f); f->at = st[i]; v = bin(st[i]->op, v, b); }
  if (k > 64) free(st);
  return v;
}
/// 없는 것의 속성을 찾았다. JScript는 속성이 아니라 그 앞에 적힌 것의 이름을 댄다: 'a.b' is null or not an object
static NORETURN void nothing(Str *k) {
  Node *n = g_old && g_fr && g_fr->at ? g_fr->at : 0; if (n && (n->t == N_CALL || n->t == N_NEW)) n = n->a;
  if (n && (n->t == N_DOT || n->t == N_IDX)) {
    Node *b = n->a; Buf o = {0}; Str *st[16]; int i = 0;
    while (b->t == N_DOT && i < 15) st[i++] = b->s, b = b->a;
    if (b->t == N_ID || b->t == N_THIS) { putstr(&o, b->t == N_ID ? b->s : str8("this")); while (i) put(&o, '.'), putstr(&o, st[--i]); k = done(&o); }
  }
  failf("TypeError", "'%s' is null or not an object", k);
}
static V mk_regexp(Str *src, struct Re *re, int flags);
static V ev(Node *n, Frame *f) {
  V v; V *p;
again:
  switch (n->t) {
    case N_CONST: return n->v;
    case N_ID: { if ((p = near(n, f->sc))) return *p; Prop *q = quick(n); if (q) return q->v; } f->at = n; return far(n, f);
    case N_THIS: return f->self;
    case N_ARR: case N_OBJ: return ev_lit(n, f);
    case N_RE: return mk_regexp(n->s, n->re, n->op);
    case N_FN: { Scope *s = f->sc; if (n->fn->name) { s = scope(S_NAME, s); s->name = n->fn->name; s->n = 1; } Obj *o = closure(n->fn, s); if (n->fn->name) s->v[0] = VO(o); return VO(o); }
    case N_DOT: v = ev(n->a, f); f->at = n; return dot(n, v);
    case N_IDX: { v = ev(n->a, f); V i = ev(n->b, f); f->at = n; return get_idx(v, i); }
    case N_CALL: case N_NEW: { char here; if (&here < g_bottom) fail("RangeError", "Out of stack space"); return ev_call(n, f); }
    case N_NEG: v = ev(n->a, f); if (is_int(v) && (i32)v && (u32)v != 0x80000000u) return INT(-(i32)v); return NUM(-to_num(v));
    case N_POS: v = ev(n->a, f); return is_num(v) ? v : NUM(to_num(v));
    case N_NOT: return BOOL(!truthy(ev(n->a, f)));
    case N_BNOT: return INT(~to_i32(ev(n->a, f)));
    case N_TYPEOF: {
      Ref r; if (n->a->t == N_ID && !near(n->a, f->sc) && !look(n->a, f->sc, &r)) return VS(a_undefined);
      v = ev(n->a, f); if (is_obj(v) && O(v)->h.a == C_HOST && host_odd(O(v))) return VS(A("unknown"));
      return VS(v == UNDEF ? a_undefined : A(is_num(v) ? "number" : is_str(v) ? "string" : is_bool(v) ? "boolean" : callable(v) ? "function" : "object"));
    }
    case N_DEL: return ev_del(n, f);
    case N_VOID: ev(n->a, f); return UNDEF;
    case N_PRE: case N_POST:
      if (n->a->t == N_ID && ((p = near(n->a, f->sc)) || (outer(n->a) && (p = &outer(n->a)->v))) && is_int(*p) && (i32)*p < 2147483647 && (i32)*p > -2147483647) { v = *p; *p = INT((i32)v + (n->op ? 1 : -1)); return n->t == N_PRE ? *p : v; }
      return ev_set(n, f, n->t == N_PRE ? 2 : 3);
    case N_BIN: if (n->a->t == N_BIN) return ev_chain(n, f); v = ev(n->a, f); { V b = ev(n->b, f); f->at = n; if (is_int(v) && is_int(b)) { i32 x = (i32)v, y = (i32)b, z; if (n->op == B_LT) return BOOL(x < y); if (n->op == B_ADD && !__builtin_add_overflow(x, y, &z)) return INT(z); if (n->op == B_SUB && !__builtin_sub_overflow(x, y, &z)) return INT(z); } return bin(n->op, v, b); }
    case N_AND: v = ev(n->a, f); if (!truthy(v)) return v; n = n->b; goto again;
    case N_OR: v = ev(n->a, f); if (truthy(v)) return v; n = n->b; goto again;
    case N_COND: n = truthy(ev(n->a, f)) ? n->b : n->c; goto again;
    case N_ASG: if (n->a->t == N_ID && near(n->a, f->sc)) { v = ev(n->b, f); *near(n->a, f->sc) = v; return v; } return ev_set(n, f, 0);
    case N_ASGOP: return ev_set(n, f, 1);
    case N_COMMA: if (n->a->t == N_COMMA) { Node *m = n; int k = 0; while (m->t == N_COMMA) m = m->a, k++; ev(m, f); while (--k) { m = n; for (int i = k; i--;) m = m->a; ev(m->b, f); } } else ev(n->a, f); n = n->b; goto again;
  }
  fail("SyntaxError", "Syntax error");
}

static NOINLINE int ex_try(Node *n, Frame *f) {
  Try t; volatile int r = DONE, threw = 0; Scope *volatile sc = f->sc; volatile V exc = UNDEF; Obj *volatile hold = 0;
  t.up = g_try; t.fr = f; g_try = &t;
  if (!__builtin_setjmp(t.jb)) { r = ex(n->a, f); g_try = t.up; }
  else { g_try = t.up; f->sc = sc; threw = 1; exc = g_exc; }
  if (threw && n->b) {
    Scope *s = scope(S_CATCH, sc); s->name = n->s; s->n = 1; s->v[0] = exc; threw = 0; f->sc = s;
    if (n->c) { g_try = &t; if (!__builtin_setjmp(t.jb)) { r = ex(n->b, f); g_try = t.up; } else { g_try = t.up; threw = 1; exc = g_exc; } } else r = ex(n->b, f);
    f->sc = sc;
  }
  __typeof__(g_where) at = g_where;
  if (n->c) { Str *lab = f->label; V val = f->val; int q = ex(n->c, f); if (q != DONE) return q; f->label = lab; f->val = val; }
  if (threw) { if (n->c) g_where = at; toss(exc); }
  return r;
}
/// 반복문의 몸을 한 번. 1이면 반복을 끝내고 *r을 돌려준다
static inline int turn(Node *n, Frame *f, int *r) {
  int q = ex(n->d, f);
  if (q == DONE) return 0;
  if (q == CONTINUE) { if (f->label && n->labels) for (Node *l = n->labels; f->label && l != n; l = l->a) if (l->s == f->label) f->label = 0; if (!f->label) return 0; *r = q; return 1; }
  if (q == BREAK && !f->label) { *r = DONE; return 1; }
  *r = q; return 1;
}
static NOINLINE int ex_forin(Node *n, Frame *f) {
  int r = DONE; Node *t = n->a, d = {0};
  if (t->t == N_VAR) { if (t->a->b) ex(t, f); t = t->a->a; }
  V v = ev(n->b, f);
  if (is_none(v)) return DONE;
  Obj *o = to_obj(v), *keys = arr(0);
  for (Obj *q = o; q; q = q->proto) {
    u32 from = keys->len; names(q, keys, 0);
    if (q != o) for (u32 i = from; i < keys->len; i++) for (Obj *w = o; w != q; w = w->proto) { D x; if (keys->el[i] != EMPTY && own(w, S(keys->el[i]), &x)) keys->el[i] = EMPTY; }
  }
  d.t = N_ASG; d.a = t;
  for (u32 i = 0; i < keys->len; i++) {
    if (keys->el[i] == EMPTY) continue;
    Str *k = S(keys->el[i]); D x;
    if (!find(o, k, &x)) continue; // 도는 사이에 지워졌다
    Node c = {0}; c.t = N_CONST; c.v = VS(k); d.b = &c; ev(&d, f);
    if (turn(n, f, &r)) break;
  }
  return r;
}
static NOINLINE int ex_switch(Node *n, Frame *f) {
  V v = ev(n->a, f); Node *hit = 0;
  for (Node *c = n->b; c && !hit; c = c->next) if (c->a && strict(v, ev(c->a, f))) hit = c;
  if (!hit) for (Node *c = n->b; c; c = c->next) if (!c->a) hit = c;
  for (; hit; hit = hit->next) for (Node *s = hit->b; s; s = s->next) { int r = ex(s, f); if (r == BREAK && !f->label) return DONE; if (r != DONE) return r; }
  return DONE;
}
static int ex(Node *n, Frame *f) {
  int r = DONE;
  switch (n->t) {
    case N_EXPR: f->at = n; if (f->fn->kind) f->val = ev(n->a, f); else ev(n->a, f); return DONE;
    case N_BLOCK: for (Node *s = n->a; s; s = s->next) if ((r = ex(s, f)) != DONE) return r; return DONE;
    case N_VAR: f->at = n; for (Node *d = n->a; d; d = d->next) if (d->b) { V *p = near(d->a, f->sc); if (p) { V v = ev(d->b, f); *near(d->a, f->sc) = v; } else { Node a = {0}; a.t = N_ASG; a.a = d->a; a.b = d->b; ev_set(&a, f, 0); } } return DONE;
    case N_IF: f->at = n; if (truthy(ev(n->a, f))) return ex(n->b, f); return n->c ? ex(n->c, f) : DONE;
    case N_FOR: if (n->a) ex(n->a, f); while (!n->b || truthy(ev(n->b, f))) { if (turn(n, f, &r)) return r; if (n->c) ev(n->c, f); } return DONE;
    case N_WHILE: while (truthy(ev(n->a, f))) if (turn(n, f, &r)) return r; return DONE;
    case N_DO: do if (turn(n, f, &r)) return r; while (truthy(ev(n->a, f))); return DONE;
    case N_FORIN: return ex_forin(n, f);
    case N_BRK: f->label = n->s; return BREAK;
    case N_CONT: f->label = n->s; return CONTINUE;
    case N_RET: f->at = n; f->val = n->a ? ev(n->a, f) : UNDEF; return RETURN;
    case N_WITH: { V v = ev(n->a, f); Scope *s = scope(S_WITH, f->sc); s->o = to_obj(v); Scope *old = f->sc; f->sc = s; r = ex(n->b, f); f->sc = old; return r; }
    case N_SWITCH: return ex_switch(n, f);
    case N_LABEL: r = ex(n->a, f); if (r == BREAK && f->label == n->s) { f->label = 0; return DONE; } return r;
    case N_THROW: { V v = ev(n->a, f); f->at = n; throw_(v); }
    case N_TRY: return ex_try(n, f);
  }
  return DONE;
}
