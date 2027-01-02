// 매크로를 돌린다: 이름 묶기, 식, 넣기, 부르기, 문장, 오류.
enum { B_NO, B_LOC, B_VAR, B_PROC, B_MOD, B_FN, B_APP, B_VBA, B_ENUM, B_UNDEF };
typedef struct { V *p; Ty *ty; V hold; Var *var; } Ref; // p: 담긴 자리. hold: 자리가 든 물건을 쥐고 있거나, 자리가 없으면 값
typedef struct { Frame f; Proc *p; Obj *inst; V **lp; Ty **lt; V last; int pc, cur, mode, to, inh, gn, lastm, line; int gs[16]; } VF;
#define CUR ((VF *)g_fr)
typedef V (*Bi)(V *a, int n); typedef struct { const char *n; Bi f; u8 min, max, typed; } Fb; // typed: 돌려주는 종류가 정해져 있나(넘침을 따질 때 쓴다)
static const Fb *find_fn(Str *s); static int fn_args(const Fb *f, N *args, V *a); static int find_const(Str *s, V *v); // vlib.h
static V g_app; static int app_has(Str *s), doc_has(Mod *m, Str *s); // app.h
static V new_named(Mod *from, Str *cls), host_each(V o); static V coll_do(Obj *o, Str *k, V *a, int n);
static V ev(N *n); static int ref(N *n, Ref *r); static void assign(N *l, V v, int set); static V run_proc(Proc *p, Obj *inst, Ref *r);
static Obj *g_kept, *g_sinks; static V keep(V v) { push(g_kept, v); return v; }
static void missing_(Str *s); // 없는 기능을 만났다고 적는다
static Str *a_err; static i32 g_erl; // 마지막 오류가 난 줄 번호(글에 번호를 적었을 때만)

// ---- 모듈과 종류 ----
static Mod *mod_of(Str *s) { for (u32 i = 0; i < g_modn; i++) if (g_mods[i].name == s) return &g_mods[i]; return 0; }
static Proc *proc_of(Mod *m, Str *s, int kinds) { for (u32 i = 0; i < m->np; i++) if (m->p[i]->name == s && kinds >> m->p[i]->kind & 1) return m->p[i]; return 0; }
static int var_of(Mod *m, Str *s) { for (u32 i = 0; i < m->nv; i++) if (m->v[i].name == s) return i; return -1; }
static Rec *rec_of(Mod *m, Str *s) { for (u32 i = 0; i < m->nr; i++) if (m->r[i]->name == s) return m->r[i]; return 0; }
static V ev_const(Mod *m, N *n);
static void fix_ty(Mod *m, Ty *t) { // 이름만 적힌 종류가 무엇인지 찾는다
  if (t->fixn) { N *x = t->fixn; t->fixn = 0; t->fix = cl(ev_const(m, x)); }
  if (!t->cls || t->rec || t->vt != VT_OBJ) return; Rec *r = rec_of(m, t->cls); for (u32 i = 0; i < g_modn && !r; i++) { r = rec_of(&g_mods[i], t->cls); if (r && !r->pub) r = 0; }
  if (r && r->pub == 2) { t->vt = VT_I4; t->cls = 0; } else if (r) { t->vt = VT_REC; t->rec = r; for (u32 i = 0; i < r->n; i++) fix_ty(r->in, &r->f[i].ty); } else if (str_is(t->cls, "ole_color") || str_is(t->cls, "ole_handle") || (chars(t->cls)[0] == 'x' && chars(t->cls)[1] == 'l') || (t->cls->len > 2 && chars(t->cls)[0] == 'v' && chars(t->cls)[1] == 'b' && !mod_of(t->cls))) { t->vt = VT_I4; t->cls = 0; }
}
static void dims_of(N *d, int base, Bound *b, int *nd) { *nd = 0; for (; d; d = d->next) { if (*nd == 60) verr(9); i32 lo = base, hi; if (d->t == E_RANGE) lo = cl(ev(d->a)), hi = cl(ev(d->b)); else hi = cl(ev(d)); if (hi < lo - 1) verr(9); b[(*nd)++] = (Bound){lo, (u32)(hi - lo + 1)}; } }
static Str *blanks(u32 n, u32 c) { Str *s = str_new(n); for (u32 i = 0; i < n; i++) s->s[i] = c; return s; }
static V fresh_v(Ty *t) {
  if (t->arr) return VO(varr(t, 0, 0));
  switch (t->vt) { case VT_UI1: return UI1(0); case VT_I2: return I2(0); case VT_I4: return INT(0); case VT_R4: return mk_sgl(0); case VT_R8: return DBL(0); case VT_CY: return mk_cy(0); case VT_DATE: return mk_date(0); case VT_BOOL: return FALSE_; case VT_I8: return mk_i8(0); case VT_DEC: return mk_dec(0); case VT_OBJ: return NOTHING;
    case VT_BSTR: return VS(t->fix ? blanks(t->fix, 0) : a_empty);
    case VT_REC: { Rec *r = t->rec; Obj *o = mk(C_REC, 0); o->u.host.p = r; o->el = more(r->n * 8 + 8); for (u32 i = 0; i < r->n; i++) { o->el[i] = UNDEF; } o->ecap = o->len = r->n; for (u32 i = 0; i < r->n; i++) { Ty *q = &r->f[i].ty; if (q->dims) { Bound b[60]; int nd; dims_of(q->dims, r->in->base, b, &nd); o->el[i] = VO(varr(q, nd, b)); } else o->el[i] = fresh_v(q); } return VO(o); } }
  return UNDEF;
}
static V first_v(Mod *m, Ty *t) { if (t->arr && t->dims) { Bound b[60]; int nd; dims_of(t->dims, m->base, b, &nd); return VO(varr(t, nd, b)); } return fresh_v(t); }
static Obj *inst_of(Mod *m) { Obj *o = mk(C_INST, 0); o->u.host.p = m; o->el = more(m->nv * 8 + 8); for (u32 i = 0; i < m->nv; i++) o->el[i] = UNDEF; o->ecap = o->len = m->nv; for (u32 i = 0; i < m->nv; i++) if (!m->v[i].konst) { fix_ty(m, &m->v[i].ty); o->el[i] = first_v(m, &m->v[i].ty); } return o; }
static V call_v(Proc *p, Obj *inst, V *a, int n);
static V new_inst(Mod *m) { Obj *o = inst_of(m); Proc *p = proc_of(m, A("class_initialize"), 1); if (p) call_v(p, o, 0, 0); return VO(o); }
static Obj *home(Mod *m) { if (!m->inst) { m->inst = mk(C_INST, 0); m->inst->u.host.p = m; keep(VO(m->inst)); Obj *o = inst_of(m); Obj *k = m->inst; k->el = o->el; k->len = k->ecap = o->len; o->el = 0; o->len = o->ecap = 0; } return m->inst; }

// ---- 이름 묶기 ----
typedef struct { Mod *m; Proc *p; } Bd;
static V const_of(Var *v); static void bind_n(Bd *b, N *n);
static V ev_const(Mod *m, N *n) { Bd b = {m, 0}; bind_n(&b, n); return ev(n); }
static V const_of(Var *v) { if (v->konst == 2) verr_s(-1, str8("Compile error: Circular dependencies")); if (v->konst == 1) { v->konst = 2; V x = ev_const(v->in, v->init); fix_ty(v->in, &v->ty); v->v = keep(v->ty.vt == VT_VAR ? x : to_vt(x, v->ty.vt)); v->konst = 3; } return v->v; }
static int vba_ns(Str *s) { static const char *const w[] = {"vba", "strings", "interaction", "conversion", "datetime", "math", "information", "filesystem", "constants", "financial", "vbmsgboxresult", "vbmsgboxstyle", "colorconstants", "keycodeconstants", "vbvartype", "vbstrconv", "vbcomparemethod", "vbfileattribute", "vbdayofweek", "vbtristate"}; for (int i = 0; i < LEN(w); i++) if (str_is(s, w[i])) return 1; return 0; }
static int seek(Bd *b, N *n, Mod *m, Str *s, int own) { // 모듈 하나에서 찾는다
  int k = var_of(m, s); if (k >= 0 && (own || m->v[k].pub)) { Var *v = &m->v[k]; if (v->konst) { n->t = E_CONST; n->v = const_of(v); n->var = 0; return 1; } fix_ty(m, &v->ty); n->done = B_VAR; n->at = v; n->slot = k; n->var = v->ty.vt == VT_VAR; return 1; }
  for (u32 i = 0; i < m->np; i++) if (m->p[i]->name == s && (own || m->p[i]->pub)) { n->done = B_PROC; n->at = m; Proc *p = m->p[i]; fix_ty(m, &p->ret); n->var = p->ret.vt == VT_VAR; return 1; }
  return 0;
}
static void bind_name(Bd *b, N *n) {
  Str *s = n->s; if (b->p) { int k = local_of(b->p, s); if (k >= 0) { Var *v = &b->p->loc[k]; if (v->konst) { n->t = E_CONST; n->v = const_of(v); return; } n->done = B_LOC; n->slot = k; n->var = v->ty.vt == VT_VAR; return; } }
  if (seek(b, n, b->m, s, 1)) return; if (str_is(s, "me")) { n->done = B_MOD; n->at = 0; return; }
  for (u32 i = 0; i < g_modn; i++) if (&g_mods[i] != b->m && !g_mods[i].cls && seek(b, n, &g_mods[i], s, 0)) return;
  for (u32 i = 0; i < g_modn; i++) if (g_mods[i].cls) { Mod *m = &g_mods[i]; int k = var_of(m, s); if (k >= 0 && m->v[k].konst && m->v[k].pub) { n->t = E_CONST; n->v = const_of(&m->v[k]); return; } } // 클래스에 적은 Enum
  Mod *m = mod_of(s); if (m) { n->done = B_MOD; n->at = m; return; }
  for (u32 i = 0; i < g_modn; i++) { Rec *r = rec_of(&g_mods[i], s); if (r && r->pub == 2) { n->done = B_ENUM; n->at = r; return; } }
  V v; const Fb *f = find_fn(s); if (f) { n->done = B_FN; n->at = (void *)f; n->var = !f->typed && n->op != '$'; return; } if (find_const(s, &v)) { n->t = E_CONST; n->v = TAG(v) >= T_STR ? keep(v) : v; return; }
  if (n->slot == -2) { N *f = more(sizeof *f), *c = more(sizeof *c); f->t = E_NAME; f->s = A("evaluate"); f->v = UNDEF; f->pos = n->pos; f->done = B_APP; f->var = 1; c->t = E_CONST; c->v = VS(n->to); c->pos = n->pos; c->done = 1; n->t = E_CALL; n->a = f; n->b = c; n->done = 1; n->var = 1; return; } // [A1]은 Evaluate("A1")과 같다
  if (b->m->cls == 2 && doc_has(b->m, s)) { N *f = more(sizeof *f); f->t = E_NAME; f->s = A("me"); f->v = UNDEF; f->pos = n->pos; f->done = B_MOD; n->t = E_DOT; n->a = f; n->done = 1; n->var = 1; return; } // 시트의 모듈에서 그냥 적은 Range는 그 시트의 것이다
  if (app_has(s)) { n->done = B_APP; n->var = 1; return; } if (vba_ns(s)) { n->done = B_VBA; return; }
  n->done = B_UNDEF; n->var = 1;
}
/// 선언하지 않은 이름. Option Explicit가 없으면 처음 쓸 때 Variant 변수가 생긴다
static void make_local(Bd *b, N *n) { if (!b->p || b->m->expl) return; Var v = {0}; v.name = n->s; v.ty.vt = n->op ? vt_suffix(n->op) : 0; if (!v.ty.vt) { u32 c = chars(n->s)[0] - 'a'; v.ty.vt = c < 26 && b->m->deft[c] ? b->m->deft[c] : VT_VAR; } v.v = UNDEF; v.in = b->m; n->slot = b->p->nloc; add_var(&b->p->loc, &b->p->nloc, v); n->done = B_LOC; n->var = v.ty.vt == VT_VAR; }
static void bind_n(Bd *b, N *n) {
  for (; n; n = n->next) {
    if (n->done || n->t == E_CONST) continue;
    if (n->a) bind_n(b, n->a); if (n->b) bind_n(b, n->b);
    switch (n->t) {
      case E_NAME: bind_name(b, n); if (n->done == B_UNDEF) make_local(b, n); continue;
      case E_CALL: if (n->a->done == B_LOC && n->a->t == E_NAME && n->b && b->p->loc[n->a->slot].ty.vt != VT_VAR && !b->p->loc[n->a->slot].ty.arr && b->p->loc[n->a->slot].ty.vt != VT_OBJ && n->a->s != b->p->name) ; n->var = n->a->var; break;
      case E_DOT: if (n->a->t == E_NAME && (n->a->done == B_MOD || n->a->done == B_VBA || n->a->done == B_ENUM || n->a->done == B_APP)) { // 앞이 모듈이나 이름 공간이면 지금 정해진다
          n->var = 1; if (n->a->done == B_ENUM) { Rec *r = n->a->at; for (u32 i = 0; i < r->n; i++) if (r->f[i].name == n->s) { int k = var_of(r->in, n->s); n->t = E_CONST; n->v = const_of(&r->in->v[k]); n->a = 0; break; } }
          else if (n->a->done == B_MOD && n->a->at && !((Mod *)n->a->at)->cls) { N q = {0}; q.t = E_NAME; q.s = n->s; if (seek(b, &q, n->a->at, n->s, n->a->at == b->m)) { q.next = n->next; q.pos = n->pos; *n = q; } }
          else if (n->a->done == B_VBA) { const Fb *f = find_fn(n->s); V v; if (f) { n->t = E_NAME; n->a = 0; n->done = B_FN; n->at = (void *)f; n->var = !f->typed; } else if (find_const(n->s, &v)) { n->t = E_CONST; n->v = keep(v); n->a = 0; } else if (vba_ns(n->s)) { n->t = E_NAME; n->a = 0; n->done = B_VBA; } else if (app_has(n->s)) { n->t = E_NAME; n->a = 0; n->done = B_APP; } } }
        else n->var = 1; if (n->t != E_DOT) continue; break;
      case E_WITH: case E_BANG: n->var = 1; break; case E_BIN: n->var = n->a->var | n->b->var; break; case E_NEG: case E_NOT: case E_PAREN: case E_NAMED: case E_BYVAL: n->var = n->a->var; break;
    }
    n->done = 1;
  }
}
static void bind(Proc *p) {
  Bd b = {p->in, p}; p->bound = 1; for (u32 i = 0; i < p->nloc; i++) { fix_ty(p->in, &p->loc[i].ty); if (p->loc[i].init && !p->loc[i].konst) bind_n(&b, p->loc[i].init); if (p->loc[i].ty.dims) bind_n(&b, p->loc[i].ty.dims); } fix_ty(p->in, &p->ret);
  for (u32 i = 0; i < p->n; i++) { St_ *s = &p->st[i]; if (s->op == S_EVENT) { if (s->a->t == E_CALL) bind_n(&b, s->a->b); continue; } bind_n(&b, s->a); bind_n(&b, s->b); bind_n(&b, s->c); bind_n(&b, s->d); if (s->op == S_ONERR || s->op == S_RESUME) p->ntmp = 1; if (s->var) { fix_ty(p->in, &s->var->ty); } }
}

// ---- 식 ----
static Ty T_VAR = {VT_VAR};
static V val1(Ref *r) { V v = *r->p; if (v == NOTHING && r->ty && r->ty->isnew && r->ty->cls) v = *r->p = new_named(CUR ? CUR->p->in : 0, r->ty->cls); return v; }
static Str *g_nm[32]; static V *g_nma; static int g_nmn; // 이름을 붙여 건넨 인자들의 이름. 바로 앞에서 모은 인자(g_nma)의 것이다
static int evargs(N *a, V *o, int max) { int n = 0; N *all = a; int nm = 0; for (; a; a = a->next) { nm |= a->t == E_NAMED; if (n == max) verr(450); N *x = a->t == E_BYVAL || a->t == E_NAMED ? a->a : a; V v = x->t == E_MISS ? MISSING : ev(x); o[n++] = v; } g_nma = 0; if (nm) { g_nma = o; g_nmn = n; n = 0; for (a = all; a; a = a->next, n++) if (n < 32) g_nm[n] = a->t == E_NAMED ? a->s : 0; } return n; }
static int count(N *a) { int n = 0; for (; a; a = a->next) n++; return n; }
/// 배열에서 몇째 칸인가. 앞 차원이 먼저 돈다
static V *cell_at(Obj *o, V *ix, int n) { Arr *a = ARRP(o); if (n != a->nd) verr(9); u32 at = 0, step = 1; for (int i = 0; i < n; i++) { i32 k = cl(ix[i]); u32 d = (u32)k - (u32)a->b[i].lo; if (k < a->b[i].lo || d >= a->b[i].n) verr(9); at += d * step; step *= a->b[i].n; } return &o->el[at]; }
static Proc *default_proc(Mod *m, int kinds) { for (u32 i = 0; i < m->np; i++) if (m->p[i]->isdef && kinds >> m->p[i]->kind & 1) return m->p[i]; return 0; }
static V to_h(V v), from_h(V v); static V h_do(Obj *o, Str *k, V *a, int n); static void h_put(Obj *o, Str *k, V *a, int n);
static V call_n(Proc *p, Obj *inst, N *args, V put);
/// 물건을 이름 없이 부른다
static V bare(V v, V *a, int n) {
  if (v == NOTHING) verr(91); if (!is_obj(v)) mism(); Obj *o = O(v);
  if (o->h.a == C_INST) { Proc *p = default_proc(o->u.host.p, 6); if (!p) verr(438); return call_v(p, o, a, n); } if (o->h.a == C_COLL) { if (!n) verr(450); return coll_do(o, A("item"), a, n); }
  return h_do(o, 0, a, n);
}
static V plain(V v) { for (int i = 0; i < 8 && is_obj(v) && O(v)->h.a != C_BOX && O(v)->h.a != C_VARR && O(v)->h.a != C_REC; i++) v = bare(v, 0, 0); return v; }
static int index_(V v, N *args, Ref *r) { // v(args)
  int n = count(args); V *a = alloca(n * 8 + 8); evargs(args, a, n); if (is_arr(v)) { if (!n) { r->hold = v; return 0; } r->p = cell_at(O(v), a, n); r->ty = &ARRP(O(v))->ty; r->hold = v; return 1; }
  if (!n && v != NOTHING && !is_obj(v)) { r->hold = v; return 0; } r->hold = bare(v, a, n); return 0;
}
/// 이름이나 .이름이 가리키는 것. 부르지는 않는다
typedef struct { enum { G_LOC, G_PROC, G_HOST, G_FN, G_VAL, G_COLL } k; Ref r; Obj *o; Mod *m; const Fb *f; } Tg;
static V with_of(N *n) { V v = *CUR->lp[n->slot]; return v; }
static void look(N *n, Tg *t) {
  if (n->t == E_NAME) switch (n->done) {
    case B_LOC: t->k = G_LOC; t->r.p = CUR->lp[n->slot]; t->r.ty = CUR->lt[n->slot]; t->r.hold = UNDEF; t->r.var = 0; return;
    case B_VAR: { Var *v = n->at; Obj *o = v->in->cls == 1 ? CUR->inst : home(v->in); t->k = G_LOC; t->r.p = &o->el[n->slot]; t->r.ty = &v->ty; t->r.hold = VO(o); t->r.var = v->withev ? v : 0; return; }
    case B_PROC: t->k = G_PROC; t->m = n->at; t->o = t->m->cls == 1 ? CUR->inst : home(t->m); return;
    case B_MOD: { Mod *m = n->at; t->k = G_VAL; t->r.hold = VO(m ? (m->cls == 1 ? (verr(91), (Obj *)0) : home(m)) : CUR->inst); return; }
    case B_FN: t->k = G_FN; t->f = n->at; return; case B_APP: t->k = G_HOST; t->o = O(g_app); return;
    default: missing_(n->to ? n->to : n->s); verr_f(35, "Sub or Function not defined: %s", n->to ? n->to : n->s);
  }
  V v = ev(n->a); if (v == NOTHING) verr(91); if (!is_obj(v)) verr(424); Obj *o = O(v); t->o = o; t->r.hold = v; t->r.var = 0;
  if (o->h.a == C_REC) { Rec *r = o->u.host.p; for (u32 i = 0; i < r->n; i++) if (r->f[i].name == n->s) { t->k = G_LOC; t->r.p = &o->el[i]; t->r.ty = &r->f[i].ty; return; } verr(438); }
  if (o->h.a == C_INST) { t->m = o->u.host.p; int k = var_of(t->m, n->s); if (k >= 0 && !t->m->v[k].konst) { t->k = G_LOC; t->r.p = &o->el[k]; t->r.ty = &t->m->v[k].ty; t->r.var = t->m->v[k].withev ? &t->m->v[k] : 0; return; } if (!proc_of(t->m, n->s, 31)) { if (t->m->cls == 2 && is_obj(g_app)) { V d = h_do(O(g_app), A("zhdocument"), (V[]){VS(t->m->name)}, 1); if (is_obj(d)) { t->k = G_HOST; t->o = O(d); return; } } missing_(n->to ? n->to : n->s); verr(438); } t->k = G_PROC; return; }
  if (o->h.a == C_COLL) { t->k = G_COLL; return; } if (o->h.a == C_BOX || o->h.a == C_VARR) verr(424); t->k = G_HOST;
}
static int takes(Proc *p) { return p->npar; }
static int ref(N *n, Ref *r) {
  Tg t; r->var = 0;
  if (n->t == E_CALL) {
    N *f = n->a; if (f->t != E_NAME && f->t != E_DOT) return index_(ev(f), n->b, r);
    if (f->t == E_NAME && f->done == B_LOC && f->s == CUR->p->name && f->slot == (int)CUR->p->npar && (CUR->p->kind == 1 || CUR->p->kind == 2) && !is_arr(*CUR->lp[f->slot])) { r->hold = call_n(CUR->p, CUR->inst, n->b, EMPTY); return 0; } // 자기를 다시 부른다
    look(f, &t);
    switch (t.k) {
      case G_LOC: return index_(val1(&t.r), n->b, r);
      case G_PROC: { Proc *p = proc_of(t.m, f->s, 7); if (!p) verr(450); if (n->b && !takes(p) && p->kind) return index_(call_n(p, t.o, 0, EMPTY), n->b, r); r->hold = call_n(p, t.o, n->b, EMPTY); return 0; }
      case G_FN: { int k = count(n->b); int z = k > 32 ? k : 32; V *a = alloca(z * 8 + 8); for (int i = 0; i < z; i++) a[i] = MISSING; k = fn_args(t.f, n->b, a); if (k < t.f->min) verr(449); if (k > t.f->max && t.f->max < 30) verr(450); r->hold = t.f->f(a, k); return 0; }
      case G_VAL: return index_(t.r.hold, n->b, r);
      default: { int k = count(n->b); V *a = alloca(k * 8 + 8); evargs(n->b, a, k); r->hold = t.k == G_COLL ? coll_do(t.o, f->s, a, k) : h_do(t.o, f->s, a, k); return 0; }
    }
  }
  if (n->t != E_NAME && n->t != E_DOT) { r->hold = ev(n); return 0; }
  look(n, &t);
  switch (t.k) {
    case G_LOC: *r = t.r; return 1; case G_PROC: { Proc *p = proc_of(t.m, n->s, 7); if (!p) verr(450); r->hold = call_n(p, t.o, 0, EMPTY); return 0; }
    case G_FN: { V a[32]; if (t.f->min) verr(449); for (int i = 0; i < 32; i++) a[i] = MISSING; r->hold = t.f->f(a, 0); return 0; } case G_VAL: r->hold = t.r.hold; return 0; case G_COLL: r->hold = coll_do(t.o, n->s, 0, 0); return 0; default: r->hold = h_do(t.o, n->s, 0, 0); return 0;
  }
}
static int same_obj(V a, V b) { if (a == UNDEF) a = NOTHING; if (b == UNDEF) b = NOTHING; if ((a != NOTHING && !is_obj(a)) || (b != NOTHING && !is_obj(b))) verr(424); return a == b; }
static int is_a(V v, Str *s) { if (v == NOTHING) verr(91); if (!is_obj(v)) verr(424); if (str_is(s, "object")) return 1; if (O(v)->h.a == C_INST) return ((Mod *)O(v)->u.host.p)->name == s; if (O(v)->h.a == C_COLL) return str_is(s, "collection"); const char *k = O(v)->h.a == C_HOST ? O(v)->u.host.k->name : ""; const char *d = strrchr(k, '.'); return like(s, d ? d + 1 : k); }
static V ev(N *n) {
  if (n->pos) CUR ? CUR->f.at = (Node *)n : 0;
  switch (n->t) {
    case E_CONST: return n->v;
    case E_NAME: if (n->done == B_LOC) { V v = *CUR->lp[n->slot]; if (v != NOTHING) return v; } // 가장 흔한 길
    case E_CALL: case E_DOT: { Ref r; return ref(n, &r) ? val1(&r) : r.hold; }
    case E_WITH: return with_of(n); case E_PAREN: { V v = ev(n->a); return is_obj(v) && O(v)->h.a != C_BOX && O(v)->h.a != C_VARR && O(v)->h.a != C_REC ? plain(v) : copy_v(v); }
    case E_BIN: {
      V a = ev(n->a), b = ev(n->b); CUR ? CUR->f.at = (Node *)n : 0; u32 o = n->op; if (o <= O_CAT) return arith(o, a, b, n->var); if (o <= O_IMP) return logic(o, a, b); if (o == O_IS) return BOOL(same_obj(a, b)); int tx = CUR ? CUR->p->in->text : 0;
      if (o == O_LIKE) { a = unobj(a); b = unobj(b); if (a == NUL || b == NUL) return NUL; Str *s = cs(a), *p = cs(b); return BOOL(like_(chars(s), s->len, chars(p), p->len, tx)); }
      int c = compare(a, b, n->a->var, n->b->var, tx); if (c == 2) return NUL; return BOOL(o == O_EQ ? !c : o == O_NE ? c : o == O_LT ? c < 0 : o == O_LE ? c <= 0 : o == O_GT ? c > 0 : c >= 0);
    }
    case E_NEG: if (n->a->t == E_CONST && n->a->v == DBL(2147483648.0)) return DBL(-2147483648.0); return negate(ev(n->a), n->var); case E_NOT: return invert(ev(n->a));
    case E_NEW: return new_named(CUR ? CUR->p->in : 0, n->s); case E_TYPEOF: return BOOL(is_a(ev(n->a), n->s)); case E_HASH: case E_BYVAL: case E_NAMED: return ev(n->a);
    case E_BANG: { V v = ev(n->a); return bare(v, &n->v, 1); } case E_MISS: return MISSING;
    case E_ADDR: { N *f = n->a; if (f->t != E_NAME || f->done != B_PROC) verr(5); Proc *p = proc_of(f->at, f->s, 3); u32 callback(Proc *); return INT(p ? callback(p) : 0); }
  }
  verr(51);
}

// ---- 넣기 ----
static V bytes_of(Str *s) { V v = flat(VT_UI1, s->len * 2, 0); for (u32 i = 0; i < s->len; i++) O(v)->el[i * 2] = UI1(chars(s)[i] & 255), O(v)->el[i * 2 + 1] = UI1(s->s[i] >> 8); return v; }
static V conv(V v, Ty *t, int set) { // 종류가 t인 변수에 넣을 값
  if (set) { if (v != NOTHING && (!is_obj(v) || O(v)->h.a == C_BOX || O(v)->h.a == C_VARR || O(v)->h.a == C_REC)) verr(424); if (t->vt != VT_OBJ && t->vt != VT_VAR) verr(13); return v; }
  if (t->arr) { if (is_str(v) && t->vt == VT_UI1) return bytes_of(S(v)); if (!is_arr(v)) mism(); Arr *a = ARRP(O(v)); if (a->ty.vt != t->vt && !(a->ty.vt == VT_UI1 && t->vt == VT_UI1)) mism(); return copy_v(v); }
  if (t->vt == VT_VAR) { if (is_obj(v)) { int c = O(v)->h.a; return c == C_BOX ? v : c == C_VARR || c == C_REC ? copy_v(v) : plain(v); } if (v == NOTHING) verr(91); return v; }
  if (t->vt == VT_REC) { if (!is_obj(v) || O(v)->h.a != C_REC || O(v)->u.host.p != t->rec) mism(); return copy_v(v); } if (t->vt == VT_OBJ) return conv(v, t, 1);
  if (t->vt == VT_BSTR && t->fix) { Str *s = cs(v); Str *o = blanks(t->fix, ' '); memcpy(o->s, chars(s), (s->len < t->fix ? s->len : t->fix) * 2); return VS(o); }
  if (v == NOTHING) verr(91); return to_vt(v, t->vt);
}
static void sink_add(V src, Obj *sink, Var *v) { Obj *e = arr(3); e->el[0] = src; e->el[1] = VO(sink); e->el[2] = VS(v->name); for (u32 i = 0; i < g_sinks->len; i++) { Obj *q = O(g_sinks->el[i]); if (q->el[1] == e->el[1] && q->el[2] == e->el[2]) { g_sinks->el[i] = VO(e); return; } } push(g_sinks, VO(e)); }
static void put_bare(V o, V *a, int n, int set) { // o(a…) = 마지막
  if (o == NOTHING) verr(91); if (!is_obj(o)) mism(); Obj *x = O(o); if (x->h.a == C_INST) { Proc *p = default_proc(x->u.host.p, set ? 16 : 8); if (!p) p = default_proc(x->u.host.p, 24); if (!p) verr(438); call_v(p, x, a, n); return; } if (x->h.a == C_COLL) verr(438); h_put(x, 0, a, n);
}
static void store(Ref *r, V v, int set) {
  Ty *t = r->ty ? r->ty : &T_VAR; if (!set && t->vt == VT_OBJ && !t->arr) { if (is_obj(*r->p) && !(is_obj(v) && O(v)->h.a >= C_INST)) { put_bare(*r->p, &v, 1, 0); return; } verr(91); }
  *r->p = conv(v, t, set); if (set && r->var) sink_add(v, O(r->hold), r->var);
}
static Proc *setter(Mod *m, Str *s, int set) { Proc *p = proc_of(m, s, set ? 16 : 8); return p ? p : proc_of(m, s, 24); }
static void assign(N *l, V v, int set) {
  Tg t; if (l->t == E_NAME || l->t == E_DOT) {
    look(l, &t); switch (t.k) { case G_LOC: store(&t.r, v, set); return; case G_PROC: { Proc *p = setter(t.m, l->s, set); if (!p) { Proc *g = proc_of(t.m, l->s, 7); if (g && g->kind == 2) { V o = call_n(g, t.o, 0, EMPTY); put_bare(o, &v, 1, set); return; } verr(451); } call_n(p, t.o, 0, v); return; } case G_HOST: h_put(t.o, l->s, &v, 1); return; case G_VAL: put_bare(t.r.hold, &v, 1, set); return; default: verr(450); }
  }
  if (l->t == E_BANG) { V a[2] = {l->v, v}; put_bare(ev(l->a), a, 2, set); return; } if (l->t != E_CALL) { Ref r; if (ref(l, &r)) { store(&r, v, set); return; } put_bare(r.hold, &v, 1, set); return; }
  int n = count(l->b); V *a = alloca(n * 8 + 16); N *f = l->a; V base;
  if (f->t == E_NAME || f->t == E_DOT) {
    look(f, &t); switch (t.k) {
      case G_LOC: base = val1(&t.r); break; case G_PROC: { Proc *p = setter(t.m, f->s, set); if (p && takes(p) > 1) { call_n(p, t.o, l->b, v); return; } p = proc_of(t.m, f->s, 7); if (!p) verr(451); base = call_n(p, t.o, takes(p) ? l->b : 0, EMPTY); if (takes(p)) { put_bare(base, &v, 1, set); return; } break; }
      case G_HOST: evargs(l->b, a, n); a[n] = v; h_put(t.o, f->s, a, n + 1); return; case G_VAL: base = t.r.hold; break; case G_COLL: evargs(l->b, a, n); base = coll_do(t.o, f->s, a, n); put_bare(base, &v, 1, set); return; default: verr(450);
    }
  } else base = ev(f);
  evargs(l->b, a, n); if (is_arr(base)) { Ref r = {cell_at(O(base), a, n), &ARRP(O(base))->ty, base, 0}; store(&r, v, set); return; } a[n] = v; put_bare(base, a, n + 1, set);
}

// ---- 부르기 ----
static V win_call(Proc *p, N *args); // decl.h
static V call_n(Proc *p, Obj *inst, N *args, V put) {
  if (p->isdecl) return win_call(p, args); if (!p->bound) bind(p);
  int np = p->npar, k = 0; Ref *r = alloca(np * sizeof *r + sizeof *r); u8 *has = alloca(np + 1); memset(has, 0, np + 1); int lim = np - (put != EMPTY); Obj *rest = 0;
  if (np && p->loc[np - 1].parr) { rest = O(flat(VT_VAR, 0, 0)); lim = np - 1; }
  for (N *a = args; a; a = a->next, k++) {
    int i = k; N *x = a; if (a->t == E_NAMED) { for (i = 0; i < np && p->loc[i].name != a->s; i++); if (i == np) verr(448); x = a->a; if (has[i]) verr(448); }
    if (i >= lim && rest) { rest->el = grow(rest->el, (rest->len + 1) * 8); rest->el[rest->len] = UNDEF; rest->el[rest->len] = x->t == E_MISS ? MISSING : ev(x); rest->ecap = ++rest->len; ARRP(rest)->b[0].n = rest->len; continue; }
    if (i >= lim) verr(450); if (x->t == E_MISS) continue; has[i] = 1; r[i].p = 0; if (x->t == E_BYVAL) x = x->a; if (p->loc[i].byval || x->t == E_PAREN) r[i].hold = ev(x); else { Ref q; if (ref(x, &q)) { val1(&q); r[i] = q; } else { r[i] = q; r[i].p = 0; } }
  }
  if (put != EMPTY) { has[np - 1] = 1; r[np - 1].p = 0; r[np - 1].hold = put; } if (rest) { has[np - 1] = 1; r[np - 1].p = 0; r[np - 1].hold = VO(rest); }
  for (int i = 0; i < np; i++) if (!has[i]) { if (!p->loc[i].opt) verr(449); r[i].p = 0; r[i].hold = EMPTY; }
  return run_proc(p, inst, r);
}
static V call_v(Proc *p, Obj *inst, V *a, int n) { if (!p->bound) bind(p); int np = p->npar; Ref *r = alloca(np * sizeof *r + sizeof *r); if (n > np) verr(450); for (int i = 0; i < np; i++) { r[i].p = 0; r[i].hold = i < n ? a[i] : EMPTY; if (i >= n && !p->loc[i].opt && !p->loc[i].parr) verr(449); if (i >= n && p->loc[i].parr) r[i].hold = flat(VT_VAR, 0, 0); } return run_proc(p, inst, r); }
static void exec(VF *f);
static NOINLINE void guarded(VF *f) { // On Error가 든 프로시저. 던져진 것을 받아 어디로 갈지 정하고 다시 돈다
  for (;;) {
    Try t; t.up = g_try; t.fr = &f->f; g_try = &t; if (!__builtin_setjmp(t.jb)) { exec(f); g_try = t.up; return; }
    g_try = t.up; if (f->mode == 0 || f->inh || g_thrown == -1) toss(g_exc); caught(); g_err.num = g_thrown; g_err.desc = g_tdesc; g_err.src = g_tsrc ? g_tsrc : str8("VBAProject"); f->lastm = f->cur; g_erl = f->line;
    if (f->mode == 2) f->pc = f->cur + 1; else { f->inh = 1; f->pc = f->to; }
  }
}
static Obj *g_hold_[1]; static int g_end; // End를 만나면 모두 그만둔다
static V run_proc(Proc *p, Obj *inst, Ref *r) {
  char here; if (&here < g_bottom) verr(28); VF f; memset(&f, 0, sizeof f); u32 n = p->nloc; V *st = alloca(n * 8 + 8); f.lp = alloca(n * sizeof(V *) + 8); f.lt = alloca(n * sizeof(Ty *) + 8); f.p = p; f.inst = inst; f.last = UNDEF;
  for (u32 i = 0; i < n; i++) st[i] = UNDEF, f.lp[i] = &st[i], f.lt[i] = &p->loc[i].ty;
  VF *up = CUR;
  for (u32 i = 0; i < p->npar; i++) {
    Var *v = &p->loc[i]; V x = r[i].hold; Ty *t = &v->ty;
    if (r[i].p) { Ty *q = r[i].ty ? r[i].ty : &T_VAR; x = *r[i].p; if (t->arr ? is_arr(x) : t->vt == VT_VAR || (q->vt == t->vt && !q->arr && (t->vt != VT_BSTR || !q->fix))) { f.lp[i] = r[i].p; if (!t->arr && t->vt == VT_VAR) f.lt[i] = q; continue; } }
    if (x == EMPTY) { if (v->init) { g_fr = &f.f; f.f.fn = &p->fn; f.f.up = up ? &up->f : 0; st[i] = conv(ev(v->init), t, 0); g_fr = up ? &up->f : 0; } else st[i] = t->vt == VT_VAR && !t->arr ? MISSING : fresh_v(t); continue; }
    if (t->arr) { if (!is_arr(x)) { if (is_str(x) && t->vt == VT_UI1) x = bytes_of(S(x)); else mism(); } st[i] = v->byval ? copy_v(x) : x; } else if (t->vt == VT_VAR) st[i] = v->byval ? copy_v(x) : x; else if (t->vt == VT_OBJ) { if (x != NOTHING && !is_obj(x)) verr(x == UNDEF ? 13 : 424); st[i] = x; } else st[i] = conv(x, t, 0);
  }
  f.f.fn = &p->fn; f.f.up = up ? &up->f : 0; g_fr = &f.f;
  if (p->stat == 0) for (u32 i = p->npar; i < n; i++) if (p->loc[i].opt == 2 || p->statics) { p->stat = arr(n); keep(VO(p->stat)); for (u32 j = 0; j < n; j++) p->stat->el[j] = UNDEF; for (u32 j = p->npar; j < n; j++) if ((p->loc[j].opt == 2 || p->statics) && !p->loc[j].konst) p->stat->el[j] = first_v(p->in, &p->loc[j].ty); break; }
  for (u32 i = p->npar; i < n; i++) if (!p->loc[i].konst) { if (p->stat && (p->loc[i].opt == 2 || (p->statics && p->loc[i].name != a_empty && p->loc[i].name != p->name))) f.lp[i] = &p->stat->el[i]; else st[i] = fresh_v(&p->loc[i].ty); }
  if (p->ntmp) guarded(&f); else exec(&f);
  V out = UNDEF; if (p->kind == 1 || p->kind == 2) out = *f.lp[p->npar]; g_fr = up ? &up->f : 0; return out;
}

// ---- 문장 ----
static void redim(St_ *s) {
  N *x = s->a; Ref r; V old; Ty *t; Bound b[60]; int nd; dims_of(x->b, CUR->p->in->base, b, &nd); if (!nd) verr(9);
  if (!ref(x->a, &r)) verr(13); old = *r.p; t = r.ty; Ty ty = {0}; if (is_arr(old)) ty = ARRP(O(old))->ty; else if (t && t->arr) ty = *t; else ty.vt = VT_VAR; if (s->var && (!is_arr(old) || (t && t->vt == VT_VAR && !t->arr))) ty = s->var->ty; if (t && t->arr && t->dims) verr(10); if (t && !t->arr && t->vt != VT_VAR) verr(13); ty.arr = 0; ty.dims = 0; ty.cls = ty.cls;
  Obj *o = varr(&ty, nd, b);
  if (s->mode && is_arr(old) && ARRP(O(old))->nd) { Arr *a = ARRP(O(old)); if (a->nd != nd) verr(9); u32 step = 1; for (int i = 0; i < nd; i++) { if (i < nd - 1 && (a->b[i].n != b[i].n || a->b[i].lo != b[i].lo)) verr(9); if (i < nd - 1) step *= b[i].n; } if (a->b[nd - 1].lo != b[nd - 1].lo) verr(9); u32 k = (a->b[nd - 1].n < b[nd - 1].n ? a->b[nd - 1].n : b[nd - 1].n) * step; memcpy(o->el, O(old)->el, k * 8); } // 묶음은 옛 배열과 나눠 갖지만 옛 배열은 버려진다
  *r.p = VO(o);
}
static void print_to(Buf *b, N *l, int *col); static void file_stmt(St_ *s); static void dbg(Str *s);
static void raise_event(N *n) { Str *nm = n->t == E_CALL ? n->a->s : n->s; N *args = n->t == E_CALL ? n->b : 0; V me = VO(CUR->inst); for (u32 i = 0; i < g_sinks->len; i++) { Obj *q = O(g_sinks->el[i]); if (q->el[0] != me) continue; Mod *m = O(q->el[1])->u.host.p; Str *k = atom(cat(cat(S(q->el[2]), str8("_")), nm)); Proc *p = proc_of(m, k, 1); if (p) call_n(p, O(q->el[1]), args, EMPTY); } }
static V each_list(V v) { if (v == NOTHING) verr(91); if (!is_obj(v)) mism(); Obj *o = O(v), *l = arr(0); if (o->h.a == C_VARR) { for (u32 i = 0; i < o->len; i++) push(l, o->el[i]); return VO(l); } if (o->h.a == C_COLL) { for (u32 i = 0; i < o->len; i++) push(l, o->el[i]); return VO(l); }
  if (o->h.a == C_INST) { Mod *m = o->u.host.p; for (u32 i = 0; i < m->np; i++) if (m->p[i]->isenum) return each_list(call_v(m->p[i], o, 0, 0)); verr(438); } return host_each(v); }
static void mid_set(N *l, V sv, V a, V b) { Ref r; if (!ref(l, &r)) verr(5); Str *o = cs(*r.p), *s = cs(sv); i32 at = cl(a), k = b == MISSING ? 0x7fffffff : cl(b); if (at < 1 || (u32)at > o->len || k < 0) verr(5); at--; if (k > (i32)s->len) k = s->len; if (k > (i32)o->len - at) k = o->len - at; Str *q = str16(chars(o), o->len); memcpy(q->s + at, chars(s), k * 2); *r.p = VS(q); }
#define PUMP_ 4096
static void idle(void); static u32 g_steps;
static void exec(VF *f) {
  Proc *p = f->p; St_ *st = p->st;
  while ((u32)f->pc < p->n) {
    St_ *s = &st[f->cur = f->pc++]; f->f.at = (Node *)(s->a ? s->a : 0); if (!(++g_steps & 65535)) idle();
    switch (s->op) {
      case S_LET: { V v = ev(s->b); if (s->a->t == E_NAME && s->a->done == B_LOC && f->lt[s->a->slot]->vt == VT_I4 && is_int(v) && !f->lt[s->a->slot]->arr) { *f->lp[s->a->slot] = v; break; } f->f.at = (Node *)s->a; assign(s->a, v, 0); break; }
      case S_SET: { V v = ev(s->b); if (v != NOTHING && !is_obj(v)) verr(424); assign(s->a, v, 1); break; }
      case S_CALL_: { Ref r; f->last = ref(s->a, &r) ? *r.p : r.hold; break; }
      case S_IFNOT: { V v = unobj(ev(s->a)); int t = v == TRUE_ ? 1 : v == FALSE_ || v == NUL ? 0 : cb(v); if (s->mode ? t : !t) f->pc = s->to; break; }
      case S_GOTO: f->pc = s->to; break;
      case S_ONERR: f->mode = s->mode == 3 ? f->mode : s->mode; if (s->mode == 3) f->inh = 0; if (s->mode == 0) f->inh = f->inh; f->to = s->to; g_err.num = 0; g_err.desc = a_empty; break;
      case S_RESUME: if (!f->inh) verr(20); f->inh = 0; g_err.num = 0; g_err.desc = a_empty; f->pc = s->mode == 0 ? f->lastm : s->mode == 1 ? f->lastm + 1 : s->to; break;
      case S_GOSUB: if (f->gn == 16) verr(28); f->gs[f->gn++] = f->pc; f->pc = s->to; break; case S_RETURN: if (!f->gn) verr(3); f->pc = f->gs[--f->gn]; break;
      case S_ONGO: { i32 k = cl(ev(s->a)); if (k < 0 || k > 255) verr(5); if (!k || k > s->mode) { f->pc = f->cur + 1 + s->mode; break; } if (s->to) f->gs[f->gn++] = f->cur + 1 + s->mode; f->pc = st[f->cur + k].to; break; }
      case S_FOR: {
        V a = ev(s->b), b = ev(s->c), c = s->d ? ev(s->d) : INT(1); assign(s->a, a, 0); V now = ev(s->a); int t = vt(now); if (t == VT_BSTR) a = DBL(cd(now)); b = t == VT_I4 || t == VT_I2 ? INT(cl(b)) : DBL(cd(b)); c = t == VT_I4 || t == VT_I2 ? INT(cl(c)) : t == VT_R4 ? to_vt(c, VT_R4) : unobj(c); *f->lp[s->slot] = b; *f->lp[s->slot + 1] = c;
        double x = cd(now), y = cd(b); if (cd(c) >= 0 ? x > y : x < y) f->pc = s->to; break; }
      case S_NEXT: {
        V b = *f->lp[s->slot], c = *f->lp[s->slot + 1]; if (b == UNDEF) verr(92); if (s->a->t == E_NAME && s->a->done == B_LOC && is_int(*f->lp[s->a->slot]) && is_int(b) && is_int(c)) { int64_t x = (int64_t)(i32)*f->lp[s->a->slot] + (i32)c; if (x != (i32)x) { if (f->lt[s->a->slot]->vt != VT_VAR) verr(6); } else { *f->lp[s->a->slot] = INT(x); if ((i32)c >= 0 ? x <= (i32)b : x >= (i32)b) f->pc = s->to; break; } }
        V x = ev(s->a); int t = vt(x); if ((t == VT_I2 || t == VT_UI1) && is_int(c)) { double d = (i32)x + (double)(i32)c; x = whole(t, d, s->a->var); } else x = arith(O_ADD, x, c, s->a->var); assign(s->a, x, 0); double d = cd(x), e = cd(b); if (cd(c) >= 0 ? d <= e : d >= e) f->pc = s->to; break; }
      case S_EACH: { V l = each_list(ev(s->b)); *f->lp[s->slot] = l; *f->lp[s->slot + 1] = INT(0); break; }
      case S_EACHN: { V l = *f->lp[s->slot]; if (!is_obj(l)) verr(92); u32 i = (u32)*f->lp[s->slot + 1]; if (i >= O(l)->len) { f->pc = s->to; break; } *f->lp[s->slot + 1] = INT(i + 1); V v = O(l)->el[i]; assign(s->a, v, v == NOTHING || (is_obj(v) && O(v)->h.a != C_BOX && O(v)->h.a != C_VARR && O(v)->h.a != C_REC)); break; }
      case S_STORE: *f->lp[s->slot] = unobj(ev(s->a)); st[f->cur].mode = s->a->var; break;
      case S_CASE: { V x = *f->lp[s->slot]; int hit = 0, tx = p->in->text; for (N *c = s->a; c && !hit; c = c->next) { V a = ev(c->a); int k = compare(x, a, 0, 0, tx); if (k == 2) continue; if (c->t == E_RANGE) { if (k >= 0) { int q = compare(x, ev(c->b), 0, 0, tx); hit = q != 2 && q <= 0; } } else hit = c->op == O_EQ ? !k : c->op == O_NE ? k != 0 : c->op == O_LT ? k < 0 : c->op == O_LE ? k <= 0 : c->op == O_GT ? k > 0 : c->op == O_GE ? k >= 0 : 0; } if (!hit) f->pc = s->to; break; }
      case S_WITHOBJ: *f->lp[s->slot] = ev(s->a); break;
      case S_EXITP: if (f->inh) g_err.num = 0, g_err.desc = a_empty; return; 
      case S_DIM: { V *q = f->lp[s->slot]; if (is_arr(*q) && !ARRP(O(*q))->nd && p->loc[s->slot].ty.dims) *q = first_v(p->in, &p->loc[s->slot].ty); break; }
      case S_REDIM: redim(s); break;
      case S_ERASE: { Ref r; if (!ref(s->a, &r) || !is_arr(*r.p)) verr(13); Arr *a = ARRP(O(*r.p)); if (r.ty && r.ty->arr && r.ty->dims) { Obj *o = O(*r.p); for (u32 i = 0; i < o->len; i++) o->el[i] = fresh_v(&a->ty); } else *r.p = VO(varr(&a->ty, 0, 0)); break; }
      case S_END: g_end = 1; g_exc = EMPTY; verr_x(-1, a_empty, 0); case S_STOP: break; case S_NOP: f->line = s->mode; break;
      case S_LSET: case S_RSET: { V v = ev(s->b); Ref r; if (!ref(s->a, &r)) verr(5); if (is_obj(*r.p) && O(*r.p)->h.a == C_REC) { if (!is_obj(v) || O(v)->h.a != C_REC) mism(); Obj *o = O(*r.p), *q = O(v); for (u32 i = 0; i < o->len && i < q->len; i++) o->el[i] = conv(copy_v(q->el[i]), &((Rec *)o->u.host.p)->f[i].ty, 0); break; } Str *o = cs(*r.p), *x = cs(v); Str *q = blanks(o->len, ' '); u32 k = x->len < o->len ? x->len : o->len; memcpy(q->s + (s->op == S_RSET ? o->len - k : 0), chars(x), k * 2); *r.p = VS(q); break; }
      case S_MID: { V v = ev(s->b), a = ev(s->c), b = s->d ? ev(s->d) : MISSING; mid_set(s->a, v, a, b); break; }
      case S_RAISE: { i32 k = cl(ev(s->a)); verr(k); } case S_EVENT: raise_event(s->a); break;
      case S_DEBUG: if (s->mode) break; { Buf b = {0}; int col = 0; print_to(&b, s->a, &col); dbg(done(&b)); } break;
      default: file_stmt(s);
    }
  }
  if (f->inh) g_err.num = 0;
}
