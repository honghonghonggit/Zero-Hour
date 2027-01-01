// 기본 기능: Object, Function, Error, Array, String, Number, Boolean, Math, RegExp, Date, JSON, 바깥 함수들
#define ARG(i) ((i) < n ? a[i] : UNDEF)
#define FN(name) static V name(V self, V *a, int n)
#define WC (P_W | P_C)
static int is_new(void) { int r = g_new != 0; g_new = 0; return r; }
static Obj *ctor(const char *name, Native fn, int len, Obj *proto) { Obj *f = native(fn, name, len, 1); padd(f, a_prototype, VO(proto), 0); padd(proto, a_constructor, VO(f), WC); def(g_global, A(name), VO(f), WC); return f; }

// ---- Object ----
static Obj *need(V v) { if (!is_obj(v)) fail("TypeError", "Object expected"); return O(v); }
FN(object_new) { is_new(); V v = ARG(0); return is_none(v) ? VO(mk(C_OBJECT, P_object)) : VO(to_obj(v)); }
static const char *const CLS[] = {"Object", "Function", "Array", "String", "Number", "Boolean", "Date", "RegExp", "Error", "Arguments", "Math", "JSON", "Object", "Object"};
FN(object_toString) { char b[40]; if (self == UNDEF && !g_old) return VS(str8("[object Undefined]")); if (self == NUL && !g_old) return VS(str8("[object Null]")); Obj *o = is_none(self) ? g_global : to_obj(self); snprintf(b, 40, "[object %s]", g_old && o->h.a == C_ARGS ? "Object" : CLS[o->h.a]); return VS(str8(b)); }
FN(object_toLocale) { V f = oget_(to_obj(self), a_toString, self); return call(f, self, 0, 0); }
FN(object_valueOf) { return VO(to_obj(self)); }
FN(object_has) { Str *k = key(ARG(0)); D d; return BOOL(own(to_obj(self), k, &d)); }
FN(object_isProto) { if (!is_obj(ARG(0))) return FALSE_; Obj *o = to_obj(self); for (Obj *q = O(a[0])->proto; q; q = q->proto) if (q == o) return TRUE_; return FALSE_; }
FN(object_isEnum) { Str *k = key(ARG(0)); D d; return BOOL(own(to_obj(self), k, &d) && d.fl & P_E); }
static Obj *soft(V v) { return to_obj(v); }
FN(o_getProto) { Obj *p = soft(ARG(0))->proto; return p ? VO(p) : NUL; }
static V from_desc(D *d) {
  Obj *o = mk(C_OBJECT, P_object);
  if (d->fl & P_ACC) { padd(o, a_get, d->g ? VO(d->g) : UNDEF, P_ALL); padd(o, a_set, d->s ? VO(d->s) : UNDEF, P_ALL); }
  else { padd(o, a_value, d->v, P_ALL); padd(o, a_writable, BOOL(d->fl & P_W), P_ALL); }
  padd(o, a_enumerable, BOOL(d->fl & P_E), P_ALL); padd(o, a_configurable, BOOL(d->fl & P_C), P_ALL); return VO(o);
}
static u32 to_desc(V v, D *d) {
  Obj *o = need(v); D x; u32 has = 0; d->v = UNDEF; d->g = d->s = 0; d->fl = 0;
  if (find(o, a_enumerable, &x)) { has |= H_E; if (truthy(oget(o, a_enumerable))) d->fl |= P_E; }
  if (find(o, a_configurable, &x)) { has |= H_C; if (truthy(oget(o, a_configurable))) d->fl |= P_C; }
  if (find(o, a_value, &x)) { has |= H_V; d->v = oget(o, a_value); }
  if (find(o, a_writable, &x)) { has |= H_W; if (truthy(oget(o, a_writable))) d->fl |= P_W; }
  if (find(o, a_get, &x)) { V g = oget(o, a_get); has |= H_G; if (g != UNDEF && !callable(g)) fail("TypeError", "Function expected"); d->g = g == UNDEF ? 0 : O(g); }
  if (find(o, a_set, &x)) { V s = oget(o, a_set); has |= H_S; if (s != UNDEF && !callable(s)) fail("TypeError", "Function expected"); d->s = s == UNDEF ? 0 : O(s); }
  if (has & (H_G | H_S) && has & (H_V | H_W)) fail("TypeError", "Invalid property descriptor");
  return has;
}
FN(o_getDesc) { Obj *o = soft(ARG(0)); Str *k = key(ARG(1)); D d; return own(o, k, &d) ? from_desc(&d) : UNDEF; }
FN(o_getNames) { Obj *o = soft(ARG(0)), *r = arr(0); names(o, r, 1); return VO(r); }
FN(o_keys) { Obj *o = soft(ARG(0)), *r = arr(0); names(o, r, 0); return VO(r); }
static void def_all(Obj *o, V ps) {
  Obj *p = to_obj(ps), *k = arr(0), *held = arr(0); names(p, k, 0);
  D *ds = more(k->len * sizeof(D) + 1); u32 *has = more(k->len * 4 + 1); // 모두 읽고 나서 바꾼다. 읽은 값은 held가 붙들어 둔다
  for (u32 i = 0; i < k->len; i++) { V v = oget(p, S(k->el[i])); push(held, v); has[i] = to_desc(v, &ds[i]); push(held, ds[i].v); if (ds[i].g) push(held, VO(ds[i].g)); if (ds[i].s) push(held, VO(ds[i].s)); }
  for (u32 i = 0; i < k->len; i++) define(o, S(k->el[i]), &ds[i], has[i], 1);
  free(ds); free(has);
}
FN(o_defProp) { Obj *o = need(ARG(0)); Str *k = key(ARG(1)); D d; u32 has = to_desc(ARG(2), &d); define(o, k, &d, has, 1); return a[0]; }
FN(o_defProps) { Obj *o = need(ARG(0)); def_all(o, ARG(1)); return a[0]; }
FN(o_create) { V p = ARG(0); if (p != NUL) need(p); Obj *o = mk(C_OBJECT, p == NUL ? 0 : O(p)); if (ARG(1) != UNDEF) def_all(o, a[1]); return VO(o); }
static void lock(Obj *o, int freeze) {
  ripe(o);
  Obj *k = arr(0); names(o, k, 1);
  if (o->h.a == C_ARRAY || o->h.a == C_ARGS) spread(o);
  for (u32 i = 0; i < k->len; i++) { D d; if (!own(o, S(k->el[i]), &d)) continue; u32 has = H_C; if (freeze && !(d.fl & P_ACC)) has |= H_W; d.fl = 0; define(o, S(k->el[i]), &d, has, 1); }
  o->h.b = 1;
}
static int locked(Obj *o, int freeze) { if (!o->h.b) return 0; Obj *k = arr(0); names(o, k, 1); for (u32 i = 0; i < k->len; i++) { D d; if (own(o, S(k->el[i]), &d) && (d.fl & P_C || (freeze && !(d.fl & P_ACC) && d.fl & P_W))) return 0; } return 1; }
FN(o_seal) { if (is_obj(ARG(0))) lock(O(a[0]), 0); return ARG(0); }
FN(o_freeze) { if (is_obj(ARG(0))) lock(O(a[0]), 1); return ARG(0); }
FN(o_prevent) { if (is_obj(ARG(0))) { ripe(O(a[0])); O(a[0])->h.b = 1; } return ARG(0); }
FN(o_isSealed) { return BOOL(!is_obj(ARG(0)) || locked(O(a[0]), 0)); }
FN(o_isFrozen) { return BOOL(!is_obj(ARG(0)) || locked(O(a[0]), 1)); }
FN(o_isExt) { return BOOL(is_obj(ARG(0)) && !O(a[0])->h.b); }

// ---- Function ----
static Obj *fn_of(V v) { if (!callable(v)) fail("TypeError", "Function expected"); return O(v); }
extern Scope *g_top;
FN(function_new) {
  is_new(); Buf b = {0}; puts8(&b, "function anonymous(");
  for (int i = 0; i + 1 < n; i++) { if (i) put(&b, ','); putstr(&b, to_str(a[i])); }
  puts8(&b, g_old ? ") {\n" : "\n) {\n"); u32 at = b.n; if (n) putstr(&b, to_str(a[n - 1])); u32 end = b.n; puts8(&b, "\n}");
  Src *s = more(sizeof *s); s->s = b.s; s->n = b.n; s->name = a_empty;
  if (n) { Src *t = more(sizeof *t); *t = *s; t->s = s->s + at; t->n = end - at; P p = {t, t->s, 0, t->n}; p.fn = new_fn(&p, 0); next(&p); stmts(&p, 0); } // 몸만 따로 읽어도 맞아야 한다
  Fn *f = parse(s, 1);
  if (!f->body || f->body->t != N_FDECL || f->body->next) fail("SyntaxError", "Syntax error");
  return VO(closure(f->body->fn, g_top));
}
FN(function_toString) { Obj *f = fn_of(self); Buf b = {0}; if (f->u.f.f) { Fn *d = f->u.f.f; return VS(str16(d->src->s + d->from, d->to - d->from)); } puts8(&b, "\nfunction "); V nm = GET(f, "name"); if (is_str(nm)) putstr(&b, S(nm)); puts8(&b, "() {\n    [native code]\n}\n"); return VS(done(&b)); }
FN(function_proto) { return UNDEF; }
FN(function_call) { fn_of(self); return call(self, ARG(0), a + 1, n > 1 ? n - 1 : 0); }
static double to_len(V v) { if (g_old) return (u32)to_i32(v); double d = to_int(v); return d <= 0 ? 0 : d > 9007199254740991.0 ? 9007199254740991.0 : d; }
FN(function_apply) {
  fn_of(self); V l = ARG(1); if (is_none(l)) return call(self, ARG(0), 0, 0);
  Obj *o = need(l); if (g_old && o->h.a != C_ARRAY && o->h.a != C_ARGS) fail("TypeError", "Array or arguments object expected");
  double k = to_len(oget(o, a_length)); if (k > 200000) fail("RangeError", "Out of stack space");
  Obj *t = arr(0); for (u32 i = 0; i < k; i++) push(t, geti(o, i));
  return call(self, ARG(0), t->el, t->len);
}
FN(function_bind) {
  Obj *f = fn_of(self), *b = mk(C_FUNCTION, P_function); b->u.f.fn = 0; b->u.f.f = 0; b->u.f.sc = 0; b->u.f.to = f; b->u.f.args = 0; b->u.f.n = 0; b->ctor = f->ctor;
  b->u.f.args = more((n ? n : 1) * 8); b->u.f.args[0] = ARG(0); for (int i = 1; i < n; i++) b->u.f.args[i] = a[i]; b->u.f.n = n ? n : 1;
  D d; double l = 0; if (own(f, a_length, &d)) { V v = oget(f, a_length); if (is_num(v)) l = to_int(v) - (n ? n - 1 : 0); }
  padd(b, a_length, NUM(l > 0 ? l : 0), P_C);
  for (int i = 0; i < 2; i++) { Prop *p = padd(b, A(i ? "arguments" : "caller"), VO(g_thrower), P_ACC); p->set = g_thrower; }
  return VO(b);
}
FN(thrower) { fail("TypeError", "Object doesn't support this action"); }

// ---- Error ----
static const struct { const char *m; int n; } CODES[] = {{"Syntax error", 1002}, {"Expected ':'", 1003}, {"Expected ';'", 1004}, {"Expected '('", 1005}, {"Expected ')'", 1006}, {"Expected ']'", 1007}, {"Expected '{'", 1008}, {"Expected '}'", 1009}, {"Expected identifier", 1010}, {"Expected '='", 1011}, {"Expected '/'", 1012}, {"Invalid character", 1014}, {"Unterminated string constant", 1015}, {"Unterminated comment", 1016}, {"'return' statement outside of function", 1018}, {"Can't have 'break' outside of loop", 1019}, {"Can't have 'continue' outside of loop", 1020}, {"Expected hexadecimal digit", 1023}, {"Expected 'while'", 1024}, {"Label redefined", 1025}, {"Label not found", 1026}, {"'default' can only appear once in a 'switch' statement", 1027}, {"Expected identifier, string or number", 1028}, {"Expected '@end'", 1029}, {"Conditional compilation is turned off", 1030}, {"Expected '@'", 1032}, {"Expected 'catch'", 1033},
  {"Out of memory", 7}, {"Out of stack space", 28}, {"Object doesn't support this property or method", 438}, {"Object doesn't support this action", 445}, {"Invalid procedure call or argument", 5}, {"Number expected", 5001}, {"Function expected", 5002}, {"Cannot assign to a function result", 5003}, {"String expected", 5005}, {"Date object expected", 5006}, {"Object expected", 5007}, {"Illegal assignment", 5008}, {"Boolean expected", 5010}, {"Regular Expression object expected", 5016}, {"Syntax error in regular expression", 5017}, {"Unexpected quantifier", 5018}, {"Expected ']' in regular expression", 5019}, {"Expected ')' in regular expression", 5020}, {"Invalid range in character set", 5021}, {"The URI to be encoded contains an invalid character", 5024}, {"The URI to be decoded is not a valid encoding", 5025}, {"The number of fractional digits is out of range", 5026}, {"The precision is out of range", 5027}, {"Array or arguments object expected", 5028}, {"Array length must be a finite positive integer", 5029}};
static int code_of(Str *m) { for (int i = 0; i < LEN(CODES); i++) if (str_is(m, CODES[i].m)) return CODES[i].n; u16 *p = chars(m); u32 k = m->len; if (k > 12 && p[0] == '\'') return p[k - 1] == 'd' ? 5009 : 5007; return 0; }
static V err_new(Obj *p, V *a, int n) {
  is_new(); Obj *e = mk(C_ERROR, p); V m = ARG(0);
  if (g_old) { // JScript는 번호를 먼저 받기도 한다: new Error(번호, 설명)
    if (n > 1) { padd(e, A("number"), NUM(to_num(a[0])), WC); m = a[1]; } else if (n) padd(e, A("number"), INT(0), WC);
    Str *s = n ? to_str(m) : a_empty; padd(e, a_message, VS(s), WC); padd(e, A("description"), VS(s), WC); return VO(e);
  }
  if (m != UNDEF) { Str *s = to_str(m); padd(e, a_message, VS(s), WC); }
  return VO(e);
}
FN(error_new) { return err_new(P_error, a, n); }
FN(err0) { return err_new(P_errs[0], a, n); } FN(err1) { return err_new(P_errs[1], a, n); } FN(err2) { return err_new(P_errs[2], a, n); }
FN(err3) { return err_new(P_errs[3], a, n); } FN(err4) { return err_new(P_errs[4], a, n); } FN(err5) { return err_new(P_errs[5], a, n); }
FN(error_toString) {
  Obj *o = need(self); if (g_old) return VS(str8("[object Error]"));
  V x = oget(o, a_name); Str *nm = x == UNDEF ? str8("Error") : to_str(x); x = oget(o, a_message); Str *m = x == UNDEF ? a_empty : to_str(x);
  if (!nm->len) return VS(m); if (!m->len) return VS(nm);
  Buf b = {0}; putstr(&b, nm); puts8(&b, ": "); putstr(&b, m); return VS(done(&b));
}

// ---- Array ----
// 배열이 아닌 것에도 쓸 수 있어야 해서 칸 번호는 소수로 센다(2의 32제곱을 넘을 수 있다)
static Str *ikey(double i) { return i < 4294967295.0 ? idx_str((u32)i) : key(NUM(i)); }
static int has_at(Obj *o, double i, V *v) { if (o->el && o->h.a == C_ARRAY && i < o->len) { V x = o->el[(u32)i]; if (x != EMPTY) { *v = x; return 1; } } Str *k = ikey(i); D d; if (!find(o, k, &d)) return 0; *v = d.fl & P_ACC ? (d.g ? call(VO(d.g), VO(o), 0, 0) : UNDEF) : d.v; return 1; }
static V at(Obj *o, double i) { V v; return has_at(o, i, &v) ? v : UNDEF; }
static void put_at(Obj *o, double i, V v) { if (o->h.a == C_ARRAY && o->el && i < o->len && o->el[(u32)i] != EMPTY) { o->el[(u32)i] = v; return; } oput_t(o, ikey(i), v); }
static void set_length(Obj *o, double l) { oput_t(o, a_length, NUM(l)); }
static double len_of(Obj *o) { return o->h.a == C_ARRAY ? o->len : to_len(oget(o, a_length)); }
static double rel(V v, double len, double dflt) { if (v == UNDEF) return dflt; double d = to_int(v); return d < 0 ? (d + len > 0 ? d + len : 0) : d < len ? d + 0.0 : len; }
/// 아주 넓고 거의 빈 것을 훑을 때 다음에 볼 번호. 빈 번호를 하나씩 세지 않는다
static double skip(Obj *o, double i, double len) {
  if (len - i < 100000 || o->el) return i;
  double best = len; for (Obj *q = o; q; q = q->proto) { if (q->el && i < q->len) return i; for (u32 k = 0; k < q->n; k++) { if (q->p[k].fl & P_DEAD) continue; Str *s = q->p[k].k; double x = s->idx != ~0u ? s->idx : str_num(s); if (x >= i && x < best && x == floor(x)) best = x; } }
  return best;
}
FN(array_new) {
  is_new();
  if (n == 1 && is_num(a[0])) { double d = num_of(a[0]); if (d != (u32)d || d < 0) fail("RangeError", "Array length must be a finite positive integer"); Obj *o = arr(0); if (d > 65536) { o->thin = 1; free(o->el); o->el = 0; o->ecap = 0; } else room(o, d); o->len = (u32)d; return VO(o); }
  Obj *o = arr(n); memcpy(o->el, a, n * 8); return VO(o);
}
FN(array_isArray) { return BOOL(is_obj(ARG(0)) && O(a[0])->h.a == C_ARRAY); }
static Obj *g_joining[256]; static int g_joinn;
static Str *join(Obj *o, Str *sep, int locale) {
  double len = len_of(o); Buf b = {0};
  for (int i = 0; i < g_joinn; i++) if (g_joining[i] == o) return a_empty; // 자기를 품은 배열
  if (len > 0x1fffffff) fail("RangeError", "Out of memory");
  if (g_joinn == 256) fail("RangeError", "Out of stack space");
  int mine = g_joinn; g_joining[g_joinn++] = o;
  Try t; t.up = g_try; t.fr = g_fr; g_try = &t;
  if (__builtin_setjmp(t.jb)) { g_try = t.up; g_joinn = mine; throw_(g_exc); }
  Obj *parts = arr(0);
  for (double i = 0; i < len; i++) { V v = at(o, i); if (is_none(v)) v = VS(a_empty); else if (locale) { V f = get_dot(v, A("toLocaleString")); v = call(f, v, 0, 0); } push(parts, VS(to_str(v))); }
  g_try = t.up; g_joinn = mine;
  for (u32 i = 0; i < parts->len; i++) { if (i && sep->len) putstr(&b, sep); putstr(&b, S(parts->el[i])); }
  return done(&b);
}
FN(array_join) { Obj *o = to_obj(self); double l = len_of(o); (void)l; Str *s = ARG(0) == UNDEF ? str8(",") : to_str(a[0]); return VS(join(o, s, 0)); }
FN(array_toString) { Obj *o = to_obj(self); if (o->h.a == C_ARRAY) { V f = GET(o, "join"); if (callable(f) && O(f)->u.f.fn != array_join) return call(f, self, 0, 0); return VS(join(o, str8(","), 0)); } V f = GET(o, "join"); return callable(f) ? call(f, VO(o), 0, 0) : object_toString(VO(o), 0, 0); }
FN(array_toLocale) { return VS(join(to_obj(self), str8(g_old ? ", " : ","), 1)); }
FN(array_concat) {
  Obj *r = arr(0), *o = to_obj(self); double k = 0;
  for (int i = -1; i < n; i++) { V v = i < 0 ? VO(o) : a[i]; if (is_obj(v) && O(v)->h.a == C_ARRAY) { Obj *s = O(v); u32 l = s->len; for (double j = 0; j < l; j++) { j = skip(s, j, l); V x; if (j < l && has_at(s, j, &x)) { D d = {x, 0, 0, P_ALL}; define(r, ikey(k + j), &d, 15, 1); } } k += l; } else { D d = {v, 0, 0, P_ALL}; define(r, ikey(k++), &d, 15, 1); } }
  set_length(r, k); return VO(r);
}
FN(array_push) { Obj *o = to_obj(self); double l = len_of(o); if (o->h.a == C_ARRAY && o->el && !g_odd && !o->h.b && !o->lenro && l + n < 4e9) { for (int i = 0; i < n; i++) push(o, a[i]); return NUM(o->len); } if (l + n > 9007199254740991.0) fail("TypeError", "Invalid procedure call or argument"); for (int i = 0; i < n; i++) put_at(o, l++, a[i]); set_length(o, l); return NUM(l); }
FN(array_pop) { Obj *o = to_obj(self); double l = len_of(o); if (!l) { set_length(o, 0); return UNDEF; } V v = at(o, l - 1); del(o, ikey(l - 1), 1); set_length(o, l - 1); return v; }
FN(array_shift) {
  Obj *o = to_obj(self); double l = len_of(o); if (!l) { set_length(o, 0); return UNDEF; }
  V v = at(o, 0);
  if (o->h.a == C_ARRAY && o->el && !g_odd && !o->lenro) { memmove(o->el, o->el + 1, (o->len - 1) * 8); o->el[--o->len] = EMPTY; return v; }
  for (double i = 1; i < l; i++) { V x; if (has_at(o, i, &x)) put_at(o, i - 1, x); else del(o, ikey(i - 1), 1); }
  del(o, ikey(l - 1), 1); set_length(o, l - 1); return v;
}
FN(array_unshift) {
  Obj *o = to_obj(self); double l = len_of(o); if (l + n > 9007199254740991.0) fail("TypeError", "Invalid procedure call or argument");
  if (n) for (double i = l; i > 0; i--) { V x; if (has_at(o, i - 1, &x)) put_at(o, i + n - 1, x); else del(o, ikey(i + n - 1), 1); }
  for (int i = 0; i < n; i++) put_at(o, i, a[i]);
  set_length(o, l + n); return NUM(l + n);
}
FN(array_reverse) { Obj *o = to_obj(self); double l = len_of(o); for (double i = 0, j = l - 1; i < j; i++, j--) { V x, y; int p = has_at(o, i, &x), q = has_at(o, j, &y); if (q) put_at(o, i, y); else if (p) del(o, ikey(i), 1); if (p) put_at(o, j, x); else if (q) del(o, ikey(j), 1); } return VO(o); }
FN(array_slice) { Obj *o = to_obj(self), *r = arr(0); double l = len_of(o), i = rel(ARG(0), l, 0), e = rel(ARG(1), l, l), k = 0; if (e - i > 4294967295.0) fail("RangeError", "Array length must be a finite positive integer"); for (; i < e; i++, k++) { double q = skip(o, i, e); k += q - i; i = q; V v; if (i < e && has_at(o, i, &v)) { D d = {v, 0, 0, P_ALL}; define(r, ikey(k), &d, 15, 1); } if (i >= e) break; } set_length(r, k); return VO(r); }
FN(array_splice) {
  Obj *o = to_obj(self), *r = arr(0); double l = len_of(o), s = rel(ARG(0), l, 0), c = n == 0 ? 0 : n == 1 ? (g_old ? 0 : l - s) : to_int(a[1]); int add = n > 2 ? n - 2 : 0;
  if (c < 0) c = 0; if (c > l - s) c = l - s;
  if (l + add - c > 9007199254740991.0) fail("TypeError", "Invalid procedure call or argument");
  if (c > 4294967295.0) fail("RangeError", "Array length must be a finite positive integer");
  for (double i = 0; i < c; i++) { V v; if (has_at(o, s + i, &v)) { D d = {v, 0, 0, P_ALL}; define(r, ikey(i), &d, 15, 1); } }
  set_length(r, c);
  if (add < c) { for (double i = s; i < l - c; i++) { V v; if (has_at(o, i + c, &v)) put_at(o, i + add, v); else del(o, ikey(i + add), 1); } for (double i = l; i > l - c + add; i--) del(o, ikey(i - 1), 1); }
  else if (add > c) for (double i = l - c; i > s; i--) { V v; if (has_at(o, i + c - 1, &v)) put_at(o, i + add - 1, v); else del(o, ikey(i + add - 1), 1); }
  for (int i = 0; i < add; i++) put_at(o, s + i, a[i + 2]);
  set_length(o, l - c + add); return VO(r);
}
static int order(V x, V y, V f) { if (f != UNDEF) { V p[2] = {x, y}; double d = to_num(call(f, UNDEF, p, 2)); return d > 0 ? 1 : d < 0 ? -1 : 0; } Str *s = to_str(x), *t = to_str(y); return str_cmp(s, t); }
static void msort(V *v, V *t, u32 n, V f) { if (n < 2) return; u32 m = n / 2; msort(v, t, m, f); msort(v + m, t, n - m, f); u32 i = 0, j = m, k = 0; while (i < m && j < n) t[k++] = order(v[i], v[j], f) <= 0 ? v[i++] : v[j++]; while (i < m) t[k++] = v[i++]; while (j < n) t[k++] = v[j++]; memcpy(v, t, n * 8); }
FN(array_sort) {
  V f = ARG(0); if (f != UNDEF && !callable(f) && !(g_old && f == NUL)) fail("TypeError", "Function expected"); if (f == NUL) f = UNDEF;
  Obj *o = to_obj(self); double l = len_of(o), un = 0; Obj *v = arr(0);
  for (double i = 0; i < l; i++) { i = skip(o, i, l); V x; if (i < l && has_at(o, i, &x)) { if (x == UNDEF) un++; else push(v, x); } }
  Obj *t = arr(v->len); for (u32 i = 0; i < v->len; i++) t->el[i] = UNDEF;
  msort(v->el, t->el, v->len, f);
  double i = 0; for (; i < v->len; i++) put_at(o, i, v->el[(u32)i]); for (; un--; i++) put_at(o, i, UNDEF);
  for (; i < l; i++) { i = skip(o, i, l); if (i < l) del(o, ikey(i), 1); }
  return VO(o);
}
FN(array_indexOf) { Obj *o = to_obj(self); double l = len_of(o); if (!l) return INT(-1); for (double i = rel(ARG(1), l, 0); i < l; i++) { i = skip(o, i, l); V v; if (i < l && has_at(o, i, &v) && strict(v, ARG(0))) return NUM(i); } return INT(-1); }
FN(array_lastIndexOf) { Obj *o = to_obj(self); double l = len_of(o), i; if (!l) return INT(-1); i = n > 1 ? to_int(a[1]) : l - 1; i = i < 0 ? l + i : i < l - 1 ? i + 0.0 : l - 1; for (; i >= 0; i--) { V v; if (has_at(o, i, &v) && strict(v, ARG(0))) return NUM(i); if (!o->el && l > 1e6 && i > 1e6) { double q = -1; for (u32 k = 0; k < o->n; k++) { Str *s = o->p[k].k; double x = o->p[k].fl & P_DEAD ? -1 : s->idx != ~0u ? s->idx : str_num(s); if (x < i && x > q && x == floor(x)) q = x; } i = q + 1; } } return INT(-1); }
enum { EACH, EVERY, SOME, MAP, FILTER };
static V iterate(V self, V *a, int n, int how) {
  Obj *o = to_obj(self); double l = len_of(o), k = 0; V f = ARG(0); fn_of(f);
  if (how == MAP && l > 4294967295.0) fail("RangeError", "Array length must be a finite positive integer");
  Obj *r = how >= MAP ? arr(0) : 0; if (how == MAP) set_len(r, NUM(l), 1);
  for (double i = 0; i < l; i++) {
    i = skip(o, i, l); V v; if (i >= l || !has_at(o, i, &v)) continue;
    V p[3] = {v, NUM(i), VO(o)}, x = call(f, ARG(1), p, 3);
    if (how == EVERY && !truthy(x)) return FALSE_; if (how == SOME && truthy(x)) return TRUE_;
    if (how == MAP || (how == FILTER && truthy(x))) { D d = {how == MAP ? x : v, 0, 0, P_ALL}; define(r, ikey(how == MAP ? i : k++), &d, 15, 1); }
  }
  return how == EVERY ? TRUE_ : how == SOME ? FALSE_ : r ? VO(r) : UNDEF;
}
FN(array_forEach) { return iterate(self, a, n, EACH); } FN(array_every) { return iterate(self, a, n, EVERY); } FN(array_some) { return iterate(self, a, n, SOME); } FN(array_map) { return iterate(self, a, n, MAP); } FN(array_filter) { return iterate(self, a, n, FILTER); }
static V reduce(V self, V *a, int n, int right) {
  Obj *o = to_obj(self); double l = len_of(o), i = 0; V f = ARG(0), v, acc = UNDEF; fn_of(f); int got = n > 1; if (got) acc = a[1];
  for (; i < l; i++) { double k = right ? l - 1 - i : i; if (!right) { i = k = skip(o, i, l); if (i >= l) break; } if (!has_at(o, k, &v)) continue; if (!got) { acc = v; got = 1; continue; } V p[4] = {acc, v, NUM(k), VO(o)}; acc = call(f, UNDEF, p, 4); }
  if (!got) fail("TypeError", "Object doesn't support this action"); return acc;
}
FN(array_reduce) { return reduce(self, a, n, 0); } FN(array_reduceRight) { return reduce(self, a, n, 1); }

// ---- String ----
static Str *this_str(V v) { if (is_none(v)) fail("TypeError", "Object expected"); return to_str(v); }
static V sub(Str *s, double i, double e) { if (i < 0) i = 0; if (e > s->len) e = s->len; if (i >= e) return VS(a_empty); if (i == 0 && e == s->len) return VS(s); u16 *p = chars(s); return VS(str16(p + (u32)i, (u32)(e - i))); }
FN(string_new) { int nw = is_new(); V v = n ? VS(to_str(a[0])) : VS(a_empty); return nw ? VO(to_obj(v)) : v; }
FN(string_valueOf) { if (is_str(self)) return self; if (is_obj(self) && O(self)->h.a == C_STRING) return O(self)->u.v; fail("TypeError", "String expected"); }
FN(string_fromCharCode) { Str *s = 0; u16 b[64], *p = n <= 64 ? b : more(n * 2); for (int i = 0; i < n; i++) p[i] = to_i32(a[i]); s = str16(p, n); if (p != b) free(p); return VS(s); }
FN(string_charAt) { Str *s = this_str(self); double i = to_int(ARG(0)); return sub(s, i < 0 ? s->len : i, i + 1); }
FN(string_charCodeAt) { Str *s = this_str(self); double i = to_int(ARG(0)); return i < 0 || i >= s->len ? DBL(NAN) : INT(chars(s)[(u32)i]); }
FN(string_concat) { Str *s = this_str(self); for (int i = 0; i < n; i++) s = cat(s, to_str(a[i])); return VS(s); }
static i32 seek(Str *s, Str *t, u32 from) { u32 k = t->len; if (!k) return from <= s->len ? (i32)from : (i32)s->len; if (k > s->len) return -1; u16 *p = chars(s), *q = chars(t); for (u32 i = from; i <= s->len - k; i++) if (p[i] == q[0] && !memcmp(p + i, q, k * 2)) return i; return -1; }
FN(string_indexOf) { Str *s = this_str(self), *t = to_str(ARG(0)); double i = to_int(ARG(1)); return INT(seek(s, t, i < 0 ? 0 : i > s->len ? s->len : (u32)i)); }
FN(string_lastIndexOf) { Str *s = this_str(self), *t = to_str(ARG(0)); double d = to_num(ARG(1)), i = d != d ? s->len : trunc(d); if (t->len > s->len) return INT(-1); if (i < 0) i = 0; if (i > s->len - t->len) i = s->len - t->len; u16 *p = chars(s), *q = chars(t); for (i32 k = (i32)i; k >= 0; k--) if (!memcmp(p + k, q, t->len * 2)) return INT(k); return INT(-1); }
static u32 fold_key(u32 c) { u32 l = low1(c); return l * 2 + (c != l); } // 사전 차례: 같은 글자면 소문자가 먼저
FN(string_localeCompare) { Str *s = this_str(self), *t = to_str(ARG(0)); u16 *p = chars(s), *q = chars(t); u32 k = s->len < t->len ? s->len : t->len; for (int pass = 0; pass < 2; pass++) { for (u32 i = 0; i < k; i++) { u32 x = fold_key(p[i]), y = fold_key(q[i]); if (!pass) x /= 2, y /= 2; if (x != y) return INT(x < y ? -1 : 1); } if (s->len != t->len) return INT(s->len < t->len ? -1 : 1); } return INT(0); }
FN(string_slice) { Str *s = this_str(self); double i = rel(ARG(0), s->len, 0), e = rel(ARG(1), s->len, s->len); return sub(s, i, e); }
FN(string_substring) { Str *s = this_str(self); double l = s->len, i = to_int(ARG(0)), e = ARG(1) == UNDEF ? l : to_int(a[1]); i = i < 0 ? 0 : i > l ? l : i; e = e < 0 ? 0 : e > l ? l : e; return i < e ? sub(s, i, e) : sub(s, e, i); }
FN(string_substr) { Str *s = this_str(self); double l = s->len, i = to_int(ARG(0)), k = ARG(1) == UNDEF ? l : to_int(a[1]); if (i < 0) i = g_old ? 0 : i + l > 0 ? i + l : 0; return k <= 0 ? VS(a_empty) : sub(s, i, i + k); }
FN(string_trim) { Str *s = this_str(self); u16 *p = chars(s); u32 i = 0, e = s->len; while (i < e && is_ws(p[i])) i++; while (e > i && is_ws(p[e - 1])) e--; return sub(s, i, e); }
static V recase(Str *s, int up) {
  u16 *p = chars(s); Buf b = {0}; u32 k = s->len;
  for (u32 i = 0; i < k; i++) {
    u32 c = p[i]; int j = LEN(UPPER_LONG);
    if (up && c >= 128 && !g_old) for (j = 0; j < LEN(UPPER_LONG) && UPPER_LONG[j][0] != c; j++);
    if (j < LEN(UPPER_LONG)) { for (int q = 1; q < 4; q++) if (UPPER_LONG[j][q]) put(&b, UPPER_LONG[j][q]); }
    else if (!up && c == 0x130 && !g_old) { put(&b, 'i'); put(&b, 0x307); }
    else if (!up && c == 0x3a3 && i && low1(p[i - 1]) != up1(p[i - 1]) && !(i + 1 < k && low1(p[i + 1]) != up1(p[i + 1]))) put(&b, 0x3c2); // 낱말 끝의 시그마
    else if (c >= 0xd800 && c < 0xdc00 && i + 1 < k && c == 0xd801) { u32 d = p[i + 1]; put(&b, c); if (up && d >= 0xdc28 && d <= 0xdc4f) d -= 40; else if (!up && d >= 0xdc00 && d <= 0xdc27) d += 40; put(&b, d); i++; }
    else put(&b, up ? up1(c) : low1(c));
  }
  return VS(done(&b));
}
FN(string_upper) { return recase(this_str(self), 1); } FN(string_lower) { return recase(this_str(self), 0); }

static V mk_regexp(Str *src, Re *re, int flags) {
  Obj *o = mk(C_REGEXP, P_regexp); o->u.re.src = src; o->u.re.re = re; re->refs++; o->u.re.g = flags & 1; o->u.re.i = flags >> 1 & 1; o->u.re.m = flags >> 2 & 1;
  if (!g_old) { padd(o, A("source"), VS(src->len ? src : str8("(?:)")), 0); padd(o, A("global"), BOOL(flags & 1), 0); padd(o, A("ignoreCase"), BOOL(flags & 2), 0); padd(o, A("multiline"), BOOL(flags & 4), 0); }
  else { padd(o, A("source"), VS(src), 0); padd(o, A("global"), BOOL(flags & 1), 0); padd(o, A("ignoreCase"), BOOL(flags & 2), 0); padd(o, A("multiline"), BOOL(flags & 4), 0); }
  padd(o, a_lastIndex, INT(0), P_W); return VO(o);
}
static int flags_of(Str *s) { int f = 0; for (u32 i = 0; i < s->len; i++) { u32 c = chars(s)[i]; int b = c == 'g' ? 1 : c == 'i' ? 2 : c == 'm' ? 4 : 0; if (!b || f & b) fail("SyntaxError", "Syntax error in regular expression"); f |= b; } return f; }
static V make_re(V p, V f) {
  Str *s = p == UNDEF ? a_empty : to_str(p), *g = f == UNDEF ? a_empty : to_str(f); int fl = flags_of(g); Re *re = re_compile(chars(s), s->len, fl);
  Buf b = {0}; int in = 0; u16 *q = chars(s); // 소스로 다시 읽을 수 있게 빗금과 줄바꿈을 적는다
  for (u32 i = 0; i < s->len; i++) { u32 c = q[i]; if (c == '\\' && i + 1 < s->len) { if (is_nl(q[i + 1])) { c = q[++i]; puts8(&b, c == 10 ? "\\n" : c == 13 ? "\\r" : c == 0x2028 ? "\\u2028" : "\\u2029"); continue; } put(&b, c); put(&b, q[++i]); continue; } if (c == '[') in = 1; if (c == ']') in = 0; if (c == '/' && !in) put(&b, '\\'); if (is_nl(c)) puts8(&b, c == 10 ? "\\n" : c == 13 ? "\\r" : c == 0x2028 ? "\\u2028" : "\\u2029"); else put(&b, c); }
  V v = mk_regexp(done(&b), re, fl); re->refs--; return v;
}
static Obj *re_of(V v) { if (!is_obj(v) || O(v)->h.a != C_REGEXP || !O(v)->u.re.re) fail("TypeError", "Regular Expression object expected"); return O(v); }
FN(regexp_new) { int nw = is_new(); V p = ARG(0), f = ARG(1); if (is_obj(p) && O(p)->h.a == C_REGEXP) { if (!nw && f == UNDEF) return p; Obj *o = O(p); int fl = f == UNDEF ? o->u.re.re->flags : flags_of(to_str(f)); Str *s = o->u.re.src; Re *re = re_compile(chars(s), s->len, fl); V v = mk_regexp(s, re, fl); re->refs--; return v; } return make_re(p, f); }
static Str *g_last_in; static i32 g_last[20]; // RegExp.$1 … $9
static void remember(Str *s, Re *re) { g_last_in = s; for (u32 i = 0; i < 20; i++) g_last[i] = i < (re->caps + 1) * 2 ? g_m.r[i] : -1; }
static V cap(Str *s, u32 i) { i32 b = g_m.r[i * 2], e = g_m.r[i * 2 + 1]; return b < 0 || e < 0 ? (g_old ? VS(a_empty) : UNDEF) : VS(str16(chars(s) + b, e - b)); }
static V match_arr(Str *s, Re *re) {
  Obj *r = arr(0); i32 b = g_m.r[0], e = g_m.r[1]; for (u32 i = 0; i <= re->caps; i++) push(r, cap(s, i));
  padd(r, a_index, INT(b), P_ALL); padd(r, a_input, VS(s), P_ALL); if (g_old) padd(r, a_lastIndex, INT(e), P_ALL); return VO(r);
}
static V exec1(Obj *o, Str *s) { // 15.10.6.2
  Re *re = o->u.re.re; V li = oget(o, a_lastIndex); double i = to_int(li);
  if (!o->u.re.g || (i < 0 && !g_old)) i = 0;
  if (i < 0 || i > s->len || !re_exec(re, chars(s), s->len, (u32)i)) { if (o->u.re.g || g_old || i < 0) oput_t(o, a_lastIndex, INT(0)); return NUL; }
  if (o->u.re.g || g_old) oput_t(o, a_lastIndex, INT(g_m.r[1]));
  remember(s, re); return TRUE_;
}
FN(regexp_exec) { Obj *o = re_of(self); Str *s = to_str(ARG(0)); return exec1(o, s) == NUL ? NUL : match_arr(s, o->u.re.re); }
FN(regexp_test) { Obj *o = re_of(self); Str *s = to_str(ARG(0)); return BOOL(exec1(o, s) != NUL); }
FN(regexp_toString) { Obj *o = re_of(self); Buf b = {0}; put(&b, '/'); putstr(&b, to_str(GET(o, "source"))); put(&b, '/'); if (o->u.re.g) put(&b, 'g'); if (o->u.re.i) put(&b, 'i'); if (o->u.re.m) put(&b, 'm'); return VS(done(&b)); }
FN(regexp_compile) { Obj *o = re_of(self); V v = ARG(0); if (is_obj(v) && O(v)->h.a == C_REGEXP) { if (ARG(1) != UNDEF) fail("TypeError", "Invalid procedure call or argument"); } else v = make_re(v, ARG(1)); Obj *p = O(v); Re *old = o->u.re.re; o->u.re = p->u.re; p->u.re.re->refs++; re_free(old); for (u32 i = 0; i < p->n; i++) { Prop *q = pfind(o, p->p[i].k); if (q && p->p[i].k != a_lastIndex) q->v = p->p[i].v; } oput_t(o, a_lastIndex, INT(0)); return self; }
static V last_cap(int i) { if (!g_last_in || g_last[i * 2] < 0) return VS(a_empty); return VS(str16(chars(g_last_in) + g_last[i * 2], g_last[i * 2 + 1] - g_last[i * 2])); }
#define DOLLAR(i) FN(dollar##i) { return last_cap(i); }
DOLLAR(1) DOLLAR(2) DOLLAR(3) DOLLAR(4) DOLLAR(5) DOLLAR(6) DOLLAR(7) DOLLAR(8) DOLLAR(9) DOLLAR(0)
FN(last_input) { return VS(g_last_in ? g_last_in : a_empty); }
FN(last_left) { return g_last_in ? sub(g_last_in, 0, g_last[0]) : VS(a_empty); }
FN(last_right) { return g_last_in ? sub(g_last_in, g_last[1], g_last_in->len) : VS(a_empty); }
FN(last_index) { return INT(g_last_in ? g_last[0] : -1); }
FN(last_paren) { for (int i = 9; i; i--) if (g_last_in && g_last[i * 2] >= 0) return last_cap(i); return VS(a_empty); }
FN(ignore_set) { return UNDEF; }

static Obj *as_re(V v) { return is_obj(v) && O(v)->h.a == C_REGEXP ? O(v) : O(make_re(v, UNDEF)); }
FN(string_match) {
  Str *s = this_str(self); Obj *r = as_re(ARG(0)); if (!r->u.re.g) return exec1(r, s) == NUL ? NUL : match_arr(s, r->u.re.re);
  oput_t(r, a_lastIndex, INT(0)); Obj *o = arr(0); u32 i = 0;
  while (i <= s->len && re_exec(r->u.re.re, chars(s), s->len, i)) { remember(s, r->u.re.re); i32 b = g_m.r[0], e = g_m.r[1]; push(o, cap(s, 0)); i = e == b ? e + 1 : e; }
  return o->len ? VO(o) : NUL;
}
FN(string_search) { Str *s = this_str(self); Obj *r = as_re(ARG(0)); if (!re_exec(r->u.re.re, chars(s), s->len, 0)) return INT(-1); remember(s, r->u.re.re); return INT(g_m.r[0]); }
static void expand(Buf *b, Str *t, Str *s, i32 *r, u32 caps) { // 바꿀 글의 $1, $& 같은 것
  u16 *p = chars(t);
  for (u32 i = 0; i < t->len; i++) {
    u32 c = p[i], d = i + 1 < t->len ? p[i + 1] : 0;
    if (c != '$' || !d) { put(b, c); continue; }
    if (d == '$') put(b, '$'), i++; else if (d == '&') puts16(b, chars(s) + r[0], r[1] - r[0]), i++; else if (d == '`') puts16(b, chars(s), r[0]), i++; else if (d == '\'') puts16(b, chars(s) + r[1], s->len - r[1]), i++;
    else if (d - '0' < 10u) { u32 k = d - '0', w = 1, e = i + 2 < t->len ? p[i + 2] - '0' : 99; if (e < 10 && k * 10 + e <= caps && k * 10 + e) k = k * 10 + e, w = 2; if (!k || k > caps) { put(b, c); continue; } if (r[k * 2] >= 0 && r[k * 2 + 1] >= 0) puts16(b, chars(s) + r[k * 2], r[k * 2 + 1] - r[k * 2]); i += w; }
    else put(b, c);
  }
}
FN(string_replace) {
  Str *s = this_str(self), *pat = 0, *with = 0; V f = ARG(1), x = ARG(0); Obj *r = is_obj(x) && O(x)->h.a == C_REGEXP ? O(x) : 0;
  if (!r) pat = to_str(x); if (!callable(f)) with = to_str(f);
  Re *re = r ? r->u.re.re : 0; u32 caps = re ? re->caps : 0, i = 0, done_ = 0; int all = r && r->u.re.g, any = 0;
  if (all) oput_t(r, a_lastIndex, INT(0)); else if (r) to_int(oget(r, a_lastIndex));
  Obj *out = arr(0); i32 *m = alloca((caps + 1) * 8);
  for (;;) {
    if (re) { if (i > s->len || !re_exec(re, chars(s), s->len, i)) break; memcpy(m, g_m.r, (caps + 1) * 8); remember(s, re); } else { m[0] = seek(s, pat, 0); if (m[0] < 0) break; m[1] = m[0] + pat->len; }
    any = 1; push(out, sub(s, done_, m[0]));
    if (with) { Buf b = {0}; expand(&b, with, s, m, caps); push(out, VS(done(&b))); }
    else { V *p = alloca((caps + 3) * 8); for (u32 k = 0; k <= caps; k++) p[k] = m[k * 2] < 0 || m[k * 2 + 1] < 0 ? (g_old ? VS(a_empty) : UNDEF) : VS(str16(chars(s) + m[k * 2], m[k * 2 + 1] - m[k * 2])); p[caps + 1] = INT(m[0]); p[caps + 2] = VS(s); push(out, VS(to_str(call(f, UNDEF, p, caps + 3)))); }
    done_ = m[1]; i = m[1] == m[0] ? m[1] + 1 : m[1];
    if (!all) break;
  }
  if (!any) { if (r && !g_old) oput_t(r, a_lastIndex, INT(0)); return VS(s); }
  Buf b = {0}; for (u32 k = 0; k < out->len; k++) putstr(&b, S(out->el[k])); if (done_ < s->len) puts16(&b, chars(s) + done_, s->len - done_); return VS(done(&b));
}
FN(string_split) {
  Str *s = this_str(self), *t = 0; V x = ARG(0); Obj *o = arr(0), *r = is_obj(x) && O(x)->h.a == C_REGEXP ? O(x) : 0; u32 lim = ARG(1) == UNDEF ? ~0u : (u32)to_i32(a[1]);
  if (!r) t = to_str(x); if (!lim) return VO(o);
  if (x == UNDEF) { push(o, VS(s)); return VO(o); }
  if (!r) {
    if (!t->len) { for (u32 i = 0; i < s->len && i < lim; i++) push(o, VS(str16(chars(s) + i, 1))); return VO(o); }
    u32 p = 0; for (i32 q; (q = seek(s, t, p)) >= 0 && p <= s->len; p = q + t->len) { push(o, sub(s, p, q)); if (o->len == lim) return VO(o); }
    push(o, sub(s, p, s->len)); return VO(o);
  }
  Re *re = r->u.re.re; u32 p = 0, q = 0;
  if (!s->len) { if (!re_exec(re, chars(s), 0, 0) ) push(o, VS(s)); return VO(o); }
  while (q < s->len && re_exec(re, chars(s), s->len, q)) {
    i32 b = g_m.r[0], e = g_m.r[1]; if ((u32)b >= s->len) break; if (e == (i32)p || (e == b && (u32)b == p)) { q = (b > (i32)q ? b : (i32)q) + 1; continue; }
    V *c = alloca((re->caps + 1) * 8); for (u32 i = 1; i <= re->caps; i++) c[i] = cap(s, i);
    if (!(g_old && (u32)b == p)) { push(o, sub(s, p, b)); if (o->len == lim) return VO(o); } // JScript는 빈 조각을 버린다
    if (!g_old) for (u32 i = 1; i <= re->caps; i++) { push(o, c[i]); if (o->len == lim) return VO(o); }
    p = e; q = e == b ? e + 1 : e;
  }
  if (!(g_old && p == s->len)) push(o, sub(s, p, s->len)); return VO(o);
}
static V tag(V self, const char *t, const char *at_, V v) { Str *s = this_str(self); Buf b = {0}; put(&b, '<'); puts8(&b, t); if (at_) { put(&b, ' '); puts8(&b, at_); puts8(&b, "=\""); Str *x = to_str(v); for (u32 i = 0; i < x->len; i++) if (chars(x)[i] == '"') puts8(&b, "&quot;"); else put(&b, chars(x)[i]); put(&b, '"'); } put(&b, '>'); putstr(&b, s); puts8(&b, "</"); puts8(&b, t); put(&b, '>'); return VS(done(&b)); }
#define TAG0(name, t) FN(string_##name) { return tag(self, t, 0, UNDEF); }
#define TAG1(name, t, x) FN(string_##name) { return tag(self, t, x, ARG(0)); }
TAG0(big, g_old ? "BIG" : "big") TAG0(blink, g_old ? "BLINK" : "blink") TAG0(bold, g_old ? "B" : "b") TAG0(fixed, g_old ? "TT" : "tt") TAG0(italics, g_old ? "I" : "i") TAG0(small, g_old ? "SMALL" : "small") TAG0(strike, g_old ? "STRIKE" : "strike") TAG0(sub, g_old ? "SUB" : "sub") TAG0(sup, g_old ? "SUP" : "sup")
TAG1(anchor, g_old ? "A" : "a", g_old ? "NAME" : "name") TAG1(fontcolor, g_old ? "FONT" : "font", g_old ? "COLOR" : "color") TAG1(fontsize, g_old ? "FONT" : "font", g_old ? "SIZE" : "size") TAG1(link, g_old ? "A" : "a", g_old ? "HREF" : "href")

// ---- Number, Boolean, Math ----
FN(number_new) { int nw = is_new(); V v = n ? NUM(to_num(a[0])) : INT(0); return nw ? VO(to_obj(v)) : v; }
static double this_num(V v) { if (is_num(v)) return num_of(v); if (is_obj(v) && O(v)->h.a == C_NUMBER) return num_of(O(v)->u.v); fail("TypeError", "Number expected"); }
FN(number_valueOf) { return NUM(this_num(self)); }
FN(number_toString) {
  double x = this_num(self), r = ARG(0) == UNDEF ? 10 : to_int(a[0]); if (r < 2 || r > 36) fail("RangeError", "Invalid procedure call or argument");
  if (r == 10 || x != x || isinf(x) || !x) return VS(num_str(x));
  char b[1200], *p = b + 1100, *q = p; int neg = x < 0; x = fabs(x); double ip = floor(x), f = x - ip;
  if (!ip) *--p = '0';
  while (ip >= 1) { double t = floor(ip / r); int d = (int)fmod(ip, r); *--p = "0123456789abcdefghijklmnopqrstuvwxyz"[d]; ip = t; }
  if (neg) *--p = '-';
  if (f) { *q++ = '.'; double eps = ldexp(1, (x ? ilogb(x) : 0) - 53); do { f *= r; eps *= r; int d = (int)f; f -= d; if (f > 1 - eps) { d++; f = 0; } if (d >= r) d = (int)r - 1; *q++ = "0123456789abcdefghijklmnopqrstuvwxyz"[d]; } while (f > eps && q < b + 1190); }
  *q = 0; return VS(str8(p));
}
FN(number_toLocale) { // 세 자리마다 쉼표, 소수 둘째 자리까지
  double x = this_num(self); if (x != x || isinf(x)) return VS(num_str(x)); char b[420], o[560]; snprintf(b, sizeof b, "%.2f", fabs(x)); int k = (int)strlen(b) - 3, j = 0; if (x < 0) o[j++] = '-'; for (int i = 0; i < k; i++) { if (i && (k - i) % 3 == 0) o[j++] = ','; o[j++] = b[i]; }
  strcpy(o + j, b + k); return VS(str8(o));
}
static V fixed(double x, int f) { Dec o; Buf b = {0}; if (x < 0) put(&b, '-'); dec_of(fabs(x), &o); if (x == 0) o.n = 0, o.e = 0; else dec_round(&o, o.e + f); if (!o.n && x < 0 && g_old) { } if (o.e <= 0) put(&b, '0'); for (int i = 0; i < o.e; i++) put(&b, i < o.n ? o.d[i] : '0'); if (f) { put(&b, '.'); for (int i = o.e; i < o.e + f; i++) put(&b, i >= 0 && i < o.n ? o.d[i] : '0'); } return VS(done(&b)); }
FN(number_toFixed) { double x = this_num(self), f = to_int(ARG(0)); if (f < 0 || f > (g_old ? 20 : 100)) fail("RangeError", "The number of fractional digits is out of range"); if (x != x || fabs(x) >= 1e21) return VS(num_str(x)); return fixed(x, (int)f); }
static V expo(double x, int p, int auto_) { // p: 앞자리 뒤의 자릿수
  Dec o; Buf b = {0}; if (x < 0) put(&b, '-'); x = fabs(x); if (x == 0) { o.d[0] = '0'; o.n = 1; o.e = 1; } else if (auto_) shortest(x, &o); else { dec_of(x, &o); dec_round(&o, p + 1); } if (auto_) p = o.n - 1;
  put(&b, o.d[0]); if (p) put(&b, '.'); for (int i = 1; i <= p; i++) put(&b, i < o.n ? o.d[i] : '0'); char e[12]; snprintf(e, 12, "e%c%d", o.e > 0 ? '+' : '-', abs(o.e - 1)); puts8(&b, e); return VS(done(&b));
}
FN(number_toExponential) { double x = this_num(self), f = to_int(ARG(0)); if (x != x || isinf(x)) return VS(num_str(x)); if (f < 0 || f > (g_old ? 20 : 100)) fail("RangeError", "The number of fractional digits is out of range"); return expo(x, (int)f, ARG(0) == UNDEF); }
FN(number_toPrecision) {
  double x = this_num(self); if (ARG(0) == UNDEF) return VS(num_str(x)); double p = to_int(a[0]); if (x != x || isinf(x)) return VS(num_str(x)); if (p < 1 || p > (g_old ? 21 : 100)) fail("RangeError", "The precision is out of range");
  if (x == 0) return fixed(0, (int)p - 1); Dec o; dec_of(fabs(x), &o); dec_round(&o, (int)p); int e = o.e - 1; if (e < -6 || e >= p) return expo(x, (int)p - 1, 0); return fixed(x, (int)p - 1 - e);
}
FN(boolean_new) { int nw = is_new(); V v = BOOL(truthy(ARG(0))); return nw ? VO(to_obj(v)) : v; }
static V this_bool(V v) { if (is_bool(v)) return v; if (is_obj(v) && O(v)->h.a == C_BOOLEAN) return O(v)->u.v; fail("TypeError", "Boolean expected"); }
FN(boolean_valueOf) { return this_bool(self); } FN(boolean_toString) { return VS(to_str(this_bool(self))); }
#define MATH(name, ex) FN(math_##name) { double x = to_num(ARG(0)); (void)x; return NUM(ex); }
MATH(abs, fabs(x)) MATH(acos, acos(x)) MATH(asin, asin(x)) MATH(atan, atan(x)) MATH(ceil, ceil(x)) MATH(cos, cos(x)) MATH(exp, exp(x)) MATH(floor, floor(x)) MATH(log, log(x)) MATH(sin, sin(x)) MATH(sqrt, sqrt(x)) MATH(tan, tan(x))
MATH(atan2, atan2(x, to_num(ARG(1)))) MATH(round, x != x || fabs(x) >= 4503599627370496.0 ? x : copysign(floor(x) + (x - floor(x) >= 0.5), x))
FN(math_pow) { double x = to_num(ARG(0)), y = to_num(ARG(1)); return NUM(y != y || (isinf(y) && fabs(x) == 1) ? NAN : pow(x, y)); }
static V most(V *a, int n, int mx) { double r = mx ? -INFINITY : INFINITY; for (int i = 0; i < n; i++) { double x = to_num(a[i]); if (r != r) continue; if (x != x || (mx ? x > r : x < r) || (x == 0 && r == 0 && (mx ? signbit(r) : signbit(x)))) r = x; } return NUM(r); }
FN(math_max) { return most(a, n, 1); } FN(math_min) { return most(a, n, 0); }
static double now_ms(void);
static u64 g_seed; FN(math_random) { if (!g_seed) { g_seed = (u64)now_ms(); g_seed = g_seed * 2654435761ull + 88172645463325252ull; } g_seed ^= g_seed << 13; g_seed ^= g_seed >> 7; g_seed ^= g_seed << 17; return DBL((double)(g_seed >> 11) / 9007199254740992.0); }

// ---- 바깥 함수 ----
FN(g_eval_) { return n ? do_eval(a[0], 0) : UNDEF; }
FN(parse_int) {
  Str *s = to_str(ARG(0)); i32 r = to_i32(ARG(1)); u16 *p = chars(s); u32 i = 0, k = s->len; int neg = 0;
  while (i < k && is_ws(p[i])) i++; if (i < k && (p[i] == '-' || p[i] == '+')) neg = p[i++] == '-';
  if (r && (r < 2 || r > 36)) return DBL(NAN);
  if ((!r || r == 16) && i + 1 < k && p[i] == '0' && (p[i + 1] | 32) == 'x') i += 2, r = 16; else if (!r) r = g_old && i + 1 < k && p[i] == '0' ? 8 : 10;
  u32 from = i; double v = 0; for (; i < k; i++) { u32 c = p[i], d = c - '0' < 10u ? c - '0' : (c | 32) - 'a' < 26u && c < 128 ? (c | 32) - 'a' + 10 : 99; if (d >= (u32)r) break; v = v * r + d; }
  if (i == from) return g_old && r == 8 ? INT(0) : DBL(NAN);
  if (v >= 9007199254740992.0 && r == 10) v = dec16(p + from, i - from);
  else if (v >= 9007199254740992.0 && !(r & (r - 1))) v = pow2(p + from, i - from, __builtin_ctz(r));
  return NUM(neg ? -v : v);
}
FN(parse_float) {
  Str *s = to_str(ARG(0)); u16 *p = chars(s); u32 i = 0, k = s->len; while (i < k && is_ws(p[i])) i++; u32 f = i; int any = 0; if (i < k && (p[i] == '-' || p[i] == '+')) i++;
  static const char inf[] = "Infinity"; u32 j = 0; while (j < 8 && i + j < k && p[i + j] == (u8)inf[j]) j++; if (j == 8) return DBL(p[f] == '-' ? -INFINITY : INFINITY);
  while (i < k && p[i] - '0' < 10u) i++, any = 1; if (i < k && p[i] == '.') { u32 q = i + 1; while (q < k && p[q] - '0' < 10u) q++, any = 1; if (any) i = q; }
  if (!any) return DBL(NAN); if (i < k && (p[i] | 32) == 'e') { u32 q = i + 1; if (q < k && (p[q] == '-' || p[q] == '+')) q++; if (q < k && p[q] - '0' < 10u) { while (q < k && p[q] - '0' < 10u) q++; i = q; } }
  return NUM(dec16(p + f, i - f));
}
FN(is_nan) { double d = to_num(ARG(0)); return BOOL(d != d); } FN(is_finite) { double d = to_num(ARG(0)); return BOOL(d - d == 0); }
static const char HEX[] = "0123456789ABCDEF";
static int in8(const char *s, u32 c) { return c && c < 128 && strchr(s, (int)c) != 0; }
static int alnum(u32 c) { return c - '0' < 10u || (c < 128 && (c | 32) - 'a' < 26u); }
static V encode(V v, const char *keep) {
  Str *s = to_str(v); u16 *p = chars(s); Buf b = {0};
  for (u32 i = 0; i < s->len; i++) {
    u32 c = p[i]; if (alnum(c) || in8(keep, c)) { put(&b, c); continue; }
    if ((c & 0xfc00) == 0xdc00 || ((c & 0xfc00) == 0xd800 && (i + 1 >= s->len || (p[i + 1] & 0xfc00) != 0xdc00))) { free(b.s); fail("URIError", "The URI to be encoded contains an invalid character"); }
    if ((c & 0xfc00) == 0xd800) c = 0x10000 + ((c & 0x3ff) << 10) + (p[++i] & 0x3ff);
    u8 u[4]; int k = 0; if (c < 0x80) u[k++] = c; else if (c < 0x800) u[k++] = 0xc0 | c >> 6, u[k++] = 0x80 | (c & 63); else if (c < 0x10000) u[k++] = 0xe0 | c >> 12, u[k++] = 0x80 | (c >> 6 & 63), u[k++] = 0x80 | (c & 63); else u[k++] = 0xf0 | c >> 18, u[k++] = 0x80 | (c >> 12 & 63), u[k++] = 0x80 | (c >> 6 & 63), u[k++] = 0x80 | (c & 63);
    for (int j = 0; j < k; j++) { put(&b, '%'); put(&b, HEX[u[j] >> 4]); put(&b, HEX[u[j] & 15]); }
  }
  return VS(done(&b));
}
static V decode(V v, const char *keep) {
  Str *s = to_str(v); u16 *p = chars(s); u32 n = s->len; Buf b = {0};
#define PCT(i) ((i) + 2 < n && p[i] == '%' && hexv(p[(i) + 1]) >= 0 && hexv(p[(i) + 2]) >= 0 ? hexv(p[(i) + 1]) * 16 + hexv(p[(i) + 2]) : -1)
  for (u32 i = 0; i < n; i++) {
    if (p[i] != '%') { put(&b, p[i]); continue; }
    u32 at_ = i; int c = PCT(i); if (c < 0) goto no; i += 2; if (c < 0x80) { if (in8(keep, c)) puts16(&b, p + at_, 3); else put(&b, c); continue; }
    { int k = c >= 0xf0 && c < 0xf8 ? 3 : c >= 0xe0 && c < 0xf0 ? 2 : c >= 0xc0 && c < 0xe0 ? 1 : 0; if (!k) goto no; u32 x = c & (0x3f >> k); for (int j = k; j--;) { c = PCT(i + 1); if (c < 0 || (c & 0xc0) != 0x80) goto no; x = x << 6 | (c & 63); i += 3; }
      if (x < (k == 1 ? 0x80u : k == 2 ? 0x800u : 0x10000u) || x > 0x10ffff || (x >= 0xd800 && x < 0xe000)) goto no;
      if (x < 0x10000) put(&b, x); else x -= 0x10000, put(&b, 0xd800 | x >> 10), put(&b, 0xdc00 | (x & 0x3ff)); }
  }
  return VS(done(&b));
no: free(b.s); fail("URIError", "The URI to be decoded is not a valid encoding");
}
FN(encode_uri) { return encode(ARG(0), ";/?:@&=+$,#-_.!~*'()"); } FN(encode_comp) { return encode(ARG(0), "-_.!~*'()"); }
FN(decode_uri) { return decode(ARG(0), ";/?:@&=+$,#"); } FN(decode_comp) { return decode(ARG(0), ""); }
FN(g_escape) { Str *s = to_str(ARG(0)); u16 *p = chars(s); Buf b = {0}; for (u32 i = 0; i < s->len; i++) { u32 c = p[i]; if (alnum(c) || in8("@*_+-./", c)) put(&b, c); else { put(&b, '%'); if (c > 255) put(&b, 'u'), put(&b, HEX[c >> 12]), put(&b, HEX[c >> 8 & 15]); put(&b, HEX[c >> 4 & 15]); put(&b, HEX[c & 15]); } } return VS(done(&b)); }
FN(g_unescape) { Str *s = to_str(ARG(0)); u16 *p = chars(s); Buf b = {0}; u32 m = s->len; for (u32 i = 0; i < m; i++) { if (p[i] == '%') { int k = i + 1 < m && p[i + 1] == 'u', w = k ? 4 : 2; u32 v = 0, j = i + 1 + k, e = j + w; if (e <= m) { for (; j < e; j++) { int h = hexv(p[j]); if (h < 0) break; v = v * 16 + h; } if (j == e) { put(&b, v); i = e - 1; continue; } } } put(&b, p[i]); } return VS(done(&b)); }
FN(engine_name) { return VS(str8("JScript")); } FN(engine_major) { return INT(5); } FN(engine_minor) { return INT(8); } FN(engine_build) { return INT(18702); }
FN(collect) { gc(); return UNDEF; }

// ---- JSON ----
typedef struct { const u16 *p; u32 i, n; } Jp;
static NORETURN void jbad(void) { fail("SyntaxError", "Syntax error"); }
static void jws(Jp *j) { while (j->i < j->n && (j->p[j->i] == 32 || j->p[j->i] == 9 || j->p[j->i] == 10 || j->p[j->i] == 13)) j->i++; }
static Str *jstr(Jp *j) { Buf b = {0}; for (j->i++;;) { if (j->i >= j->n || j->p[j->i] < 32) jbad(); u32 c = j->p[j->i++]; if (c == '"') return done(&b); if (c == '\\') { c = j->i < j->n ? j->p[j->i++] : 0; static const char f[] = "\"\\/bfnrt", t[] = "\"\\/\b\f\n\r\t"; const char *q = c && c < 128 ? strchr(f, (int)c) : 0; if (q) c = t[q - f]; else if (c == 'u') { c = 0; for (int k = 4; k--;) { int h = j->i < j->n ? hexv(j->p[j->i++]) : -1; if (h < 0) jbad(); c = c * 16 + h; } } else jbad(); } put(&b, c); } }
static V jval(Jp *j) {
  char here; if (&here < g_bottom) fail("RangeError", "Out of stack space"); jws(j); if (j->i >= j->n) jbad(); u32 c = j->p[j->i];
  if (c == '"') return VS(jstr(j));
  if (c == '{' || c == '[') {
    Obj *o = c == '[' ? arr(0) : mk(C_OBJECT, P_object); u32 e = c == '[' ? ']' : '}'; j->i++; jws(j); if (j->i < j->n && j->p[j->i] == e) { j->i++; return VO(o); }
    for (;;) { if (c == '[') push(o, jval(j)); else { jws(j); if (j->i >= j->n || j->p[j->i] != '"') jbad(); Str *k = atom(jstr(j)); jws(j); if (j->i >= j->n || j->p[j->i++] != ':') jbad(); V v = jval(j); def(o, k, v, P_ALL); } jws(j); if (j->i >= j->n) jbad(); u32 d = j->p[j->i++]; if (d == e) return VO(o); if (d != ',') jbad(); }
  }
  static const struct { const char *w; V v; } lit[] = {{"null", NUL}, {"true", TRUE_}, {"false", FALSE_}}; for (int i = 0; i < 3; i++) { u32 k = 0; while (lit[i].w[k] && j->i + k < j->n && j->p[j->i + k] == (u8)lit[i].w[k]) k++; if (!lit[i].w[k]) { j->i += k; return lit[i].v; } }
  u32 f = j->i, i = f; const u16 *p = j->p; u32 n = j->n;
#define DIG(i) ((i) < n && p[i] - '0' < 10u)
  if (p[i] == '-') i++; if (!DIG(i)) jbad(); if (p[i] == '0') i++; else while (DIG(i)) i++; if (i < n && p[i] == '.') { i++; if (!DIG(i)) jbad(); while (DIG(i)) i++; } if (i < n && (p[i] | 32) == 'e') { i++; if (i < n && (p[i] == '+' || p[i] == '-')) i++; if (!DIG(i)) jbad(); while (DIG(i)) i++; }
  j->i = i; return NUM(dec16(p + f, i - f));
}
static V revive(Obj *h, Str *k, V f) {
  V v = oget(h, k); char here; if (&here < g_bottom) fail("RangeError", "Out of stack space");
  if (is_obj(v)) { Obj *o = O(v), *ks = arr(0); if (o->h.a == C_ARRAY) for (u32 i = 0; i < o->len; i++) push(ks, VS(idx_str(i))); else names(o, ks, 0); for (u32 i = 0; i < ks->len; i++) { Str *q = S(ks->el[i]); V x = revive(o, q, f); if (x == UNDEF) del(o, q, 0); else { D d = {x, 0, 0, P_ALL}; define(o, q, &d, 15, 0); } } }
  V p[2] = {VS(k), v}; return call(f, VO(h), p, 2);
}
FN(json_parse) { Str *s = to_str(ARG(0)); Jp j = {chars(s), 0, s->len}; V v = jval(&j); jws(&j); if (j.i < j.n) jbad(); if (callable(ARG(1))) { Obj *h = mk(C_OBJECT, P_object); padd(h, a_empty, v, P_ALL); return revive(h, a_empty, a[1]); } return v; }
typedef struct { V f; Obj *list; Str *gap; Obj *stack; } Js;
static void jquote(Buf *b, Str *s) { u16 *p = chars(s); put(b, '"'); for (u32 i = 0; i < s->len; i++) { u32 c = p[i]; if (c == '"' || c == '\\') put(b, '\\'), put(b, c); else if (c < 32) { put(b, '\\'); const char *q = c == 8 ? "b" : c == 9 ? "t" : c == 10 ? "n" : c == 12 ? "f" : c == 13 ? "r" : 0; if (q) put(b, *q); else puts8(b, "u00"), put(b, HEX[c >> 4]), put(b, "0123456789abcdef"[c & 15]); } else put(b, c); } put(b, '"'); }
static Str *jser(Js *j, Obj *h, Str *k, Str *ind) { // 없애야 할 값이면 0
  char here; if (&here < g_bottom) fail("RangeError", "Out of stack space");
  V v = oget(h, k); if (is_obj(v)) { V t = oget(O(v), a_toJSON); if (callable(t)) { V p = VS(k); v = call(t, v, &p, 1); } }
  if (j->f != UNDEF) { V p[2] = {VS(k), v}; v = call(j->f, VO(h), p, 2); }
  if (is_obj(v)) { Obj *o = O(v); if (o->h.a == C_NUMBER) v = NUM(to_num(v)); else if (o->h.a == C_STRING) v = VS(to_str(v)); else if (o->h.a == C_BOOLEAN) v = o->u.v; }
  if (is_str(v)) { Buf b = {0}; jquote(&b, S(v)); return done(&b); } if (is_num(v)) { double d = num_of(v); return d - d == 0 ? to_str(v) : str8("null"); } if (is_bool(v) || v == NUL) return to_str(v); if (!is_obj(v) || callable(v)) return 0;
  Obj *o = O(v), *ks, *out = arr(0); for (u32 i = 0; i < j->stack->len; i++) if (j->stack->el[i] == v) fail("TypeError", "Circular reference in value argument not supported");
  push(j->stack, v); Str *in = cat(ind, j->gap); int is_arr = o->h.a == C_ARRAY;
  if (is_arr) { double l = len_of(o); for (double i = 0; i < l; i++) { Str *s = jser(j, o, ikey(i), in); push(out, VS(s ? s : str8("null"))); } }
  else { if (j->list) ks = j->list; else names(o, ks = arr(0), 0); for (u32 i = 0; i < ks->len; i++) { Str *s = jser(j, o, S(ks->el[i]), in); if (!s) continue; Buf b = {0}; jquote(&b, S(ks->el[i])); put(&b, ':'); if (j->gap->len) put(&b, ' '); putstr(&b, s); push(out, VS(done(&b))); } }
  Buf b = {0}; put(&b, is_arr ? '[' : '{'); for (u32 i = 0; i < out->len; i++) { if (i) put(&b, ','); if (j->gap->len) put(&b, 10), putstr(&b, in); putstr(&b, S(out->el[i])); } if (out->len && j->gap->len) put(&b, 10), putstr(&b, ind); put(&b, is_arr ? ']' : '}');
  j->stack->len--; j->stack->el[j->stack->len] = EMPTY; return done(&b);
}
FN(json_stringify) {
  Js j = {UNDEF, 0, a_empty, arr(0)}; V f = ARG(1), g = ARG(2); Obj *list = 0;
  if (callable(f)) j.f = f; else if (is_obj(f) && O(f)->h.a == C_ARRAY) { j.list = list = arr(0); double l = len_of(O(f)); for (double i = 0; i < l; i++) { V v = at(O(f), i); if (is_str(v) || is_num(v) || (is_obj(v) && (O(v)->h.a == C_STRING || O(v)->h.a == C_NUMBER))) { Str *k = key(v); u32 q = 0; while (q < list->len && S(list->el[q]) != k) q++; if (q == list->len) push(list, VS(k)); } } }
  if (is_obj(g)) { if (O(g)->h.a == C_NUMBER) g = NUM(to_num(g)); else if (O(g)->h.a == C_STRING) g = VS(to_str(g)); }
  if (is_num(g)) { double d = to_int(g); j.gap = S(sub(str8("          "), 0, d > 10 ? 10 : d)); } else if (is_str(g)) j.gap = S(sub(S(g), 0, 10));
  Obj *h = mk(C_OBJECT, P_object); padd(h, a_empty, ARG(0), P_ALL); Str *s = jser(&j, h, a_empty, a_empty); return s ? VS(s) : UNDEF;
}
