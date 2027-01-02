// 파일을 여닫고 읽고 쓰는 문장(Open, Print #, Get, Line Input …). 글은 이 컴퓨터의 한 바이트 글자로 적힌다.
typedef struct { FILE *f; int mode, rec, col, last; Str *name; } File; static File g_file[512]; // mode: 1 Input, 2 Output, 3 Append, 4 Random, 5 Binary
static FILE *fo(Str *s, const char *m); static int is_dir(Str *s), has_dir(Str *s); // sys.h
static File *file_of(V v) { i32 k = cl(v); if (k < 1 || k > 511 || !g_file[k].f) verr(52); return &g_file[k]; }
static File *file_in(V v) { File *f = file_of(v); if (f->mode == 2 || f->mode == 3) verr(54); return f; } static File *file_out(V v) { File *f = file_of(v); if (f->mode == 1) verr(54); return f; }
static void shut(File *f) { if (f->f) { fclose(f->f); f->f = 0; f->name = 0; } }
static void fbytes(File *f, const u8 *p, u32 n) { if (f->last == 1) fseek(f->f, 0, SEEK_CUR); f->last = 2; if (n && fwrite(p, 1, n, f->f) != n) verr(61); }
static u32 fgets_(File *f, u8 *p, u32 n) { if (f->last == 2) fseek(f->f, 0, SEEK_CUR); f->last = 1; return (u32)fread(p, 1, n, f->f); }
static int peek_(File *f) { u8 c; if (!fgets_(f, &c, 1)) return -1; fseek(f->f, -1, SEEK_CUR); return c; }
static long size_(File *f) { long at = ftell(f->f); fseek(f->f, 0, SEEK_END); long n = ftell(f->f); fseek(f->f, at, SEEK_SET); return n; }
static void ftext(File *f, Str *s) { u32 n; u8 *b = w_ansi(s, &n); fbytes(f, b, n); free(b); }
// ---- 값을 바이트로 ----
typedef struct { u8 *p; u32 n, cap; } Bin;
static void bput(Bin *b, const void *p, u32 n) { if (b->n + n > b->cap) b->p = grow(b->p, b->cap = (b->n + n) * 2); memcpy(b->p + b->n, p, n); b->n += n; }
static u32 wsz(int t) { switch (t) { case VT_UI1: return 1; case VT_I2: case VT_BOOL: return 2; case VT_I4: case VT_R4: case VT_OBJ: return 4; } return 8; }
/// 수 하나. 프로그램의 메모리에 놓이는 모양 그대로
static void num_bytes(V v, int t, u8 *o) { v = to_vt(v == NOTHING ? INT(0) : v, t); if (t == VT_BOOL) { i32 k = v == TRUE_ ? -1 : 0; memcpy(o, &k, 2); } else if (t <= VT_I4 || t == VT_UI1 || t == VT_R4 || t == VT_OBJ) { u32 k = (u32)v; memcpy(o, &k, wsz(t)); } else if (t == VT_R8) memcpy(o, &v, 8); else { u64 k = O(v)->u.v; memcpy(o, &k, 8); } }
static V bytes_num(const u8 *p, int t) { u32 k = 0; u64 q = 0; if (wsz(t) == 8) memcpy(&q, p, 8); else memcpy(&k, p, wsz(t)); switch (t) { case VT_UI1: return UI1(k); case VT_I2: return I2((int16_t)k); case VT_BOOL: return BOOL(k & 0xffff); case VT_I4: case VT_OBJ: return INT(k); case VT_R4: return SMALL(VT_R4, k); case VT_R8: return DBL(dbl(q)); } return boxed(t, t == VT_DATE || t == VT_DEC ? DBL(dbl(q)) : q); }
enum { M_FILE, M_MEM }; // M_MEM: 윈도우 함수에 건네는 묶음. 자리를 맞춘다
static u32 al_of(Ty *t) { if (t->vt == VT_REC) { u32 m = 1; for (u32 i = 0; i < t->rec->n; i++) { u32 a = al_of(&t->rec->f[i].ty); if (a > m) m = a; } return m; } if (t->vt == VT_BSTR) return t->fix ? 1 : 4; u32 w = wsz(t->vt); return w > 4 ? 4 : w; }
static void pack(Bin *b, V v, Ty *t, int how, int in);
static void pack1(Bin *b, V v, Ty *t, int how, int in) {
  int k = t->vt == VT_VAR ? vt(v) : t->vt; static const u8 zero[8]; if (how == M_MEM) while (b->n % al_of(t)) bput(b, zero, 1);
  if (k == VT_REC) { Rec *r = O(v)->u.host.p; for (u32 i = 0; i < r->n; i++) pack(b, O(v)->el[i], &r->f[i].ty, how, 1); if (how == M_MEM) { Ty q = {VT_REC}; q.rec = r; while (b->n % al_of(&q)) bput(b, zero, 1); } return; }
  if (t->vt == VT_VAR) { u16 w = k; bput(b, &w, 2); } if (k == VT_BSTR) { u32 n; u8 *p = w_ansi(cs(v), &n); if (t->fix) { if (n > t->fix) n = t->fix; bput(b, p, n); while (n++ < t->fix) bput(b, " ", 1); } else if (how == M_MEM) { static u8 *ring[16]; static int ri; ri = (ri + 1) & 15; free(ring[ri]); ring[ri] = more(n + 260); memcpy(ring[ri], p, n); u32 q = (u32)(uintptr_t)ring[ri]; bput(b, &q, 4); } else { if (in) { u16 w = n; bput(b, &w, 2); } bput(b, p, n); } free(p); return; }
  if (k == VT_EMPTY || k == VT_NULL) return; u8 o[8]; num_bytes(v, k, o); bput(b, o, wsz(k));
}
static void pack(Bin *b, V v, Ty *t, int how, int in) { if (is_arr(v)) { Obj *o = O(v); if (ARRP(o)->ty.vt == VT_UI1) { u8 c[1024]; for (u32 i = 0; i < o->len;) { u32 k = 0; for (; k < 1024 && i < o->len; k++) c[k] = (u8)o->el[i++]; bput(b, c, k); } return; } for (u32 i = 0; i < o->len; i++) pack1(b, o->el[i], &ARRP(o)->ty, how, in); } else pack1(b, v, t, how, in); }
typedef struct { const u8 *p; u32 n, at; File *f; } Un; // f가 있으면 파일에서 바로 읽는다
static int take(Un *u, u8 *o, u32 n) { if (u->f) { u32 k = fgets_(u->f, o, n); if (k < n) memset(o + k, 0, n - k); return k == n; } if (u->at + n > u->n) { memset(o, 0, n); u->at = u->n; return 0; } memcpy(o, u->p + u->at, n); u->at += n; return 1; }
static V unpack(Un *u, V old, Ty *t, int how, int in);
static V unpack1(Un *u, V old, Ty *t, int how, int in) {
  int k = t->vt; u8 o[8]; if (how == M_MEM) while (u->at % al_of(t)) u->at++;
  if (k == VT_REC) { Obj *q = O(old); Rec *r = q->u.host.p; for (u32 i = 0; i < r->n; i++) q->el[i] = unpack(u, q->el[i], &r->f[i].ty, how, 1); if (how == M_MEM) while (u->at % al_of(t)) u->at++; return old; }
  if (k == VT_VAR) { take(u, o, 2); k = o[0] | o[1] << 8; if (k == VT_EMPTY) return UNDEF; if (k == VT_NULL) return NUL; if (k > VT_I8) return UNDEF; if (k == VT_BSTR) in = 1; }
  if (k == VT_BSTR) { u32 n = t->fix; if (!n && how == M_MEM) { take(u, o, 4); u32 q; memcpy(&q, o, 4); return q ? VS(ansi_w((u8 *)(uintptr_t)q, (u32)strlen((char *)(uintptr_t)q))) : old; } if (!n && in) { take(u, o, 2); n = o[0] | o[1] << 8; } else if (!n) n = S(old)->len; u8 *b = more(n + 1); take(u, b, n); Str *s = ansi_w(b, n); free(b); return VS(s); }
  take(u, o, wsz(k)); return bytes_num(o, k);
}
static V unpack(Un *u, V old, Ty *t, int how, int in) { if (is_arr(old)) { Obj *o = O(old); if (ARRP(o)->ty.vt == VT_UI1 && u->f) { u8 b[4096]; for (u32 i = 0; i < o->len;) { u32 k = o->len - i < 4096 ? o->len - i : 4096; take(u, b, k); for (u32 j = 0; j < k; j++) o->el[i++] = UI1(b[j]); } return old; } /* 사진 한 장이 수십만 바이트라 한 번에 읽는다 */ for (u32 i = 0; i < o->len; i++) o->el[i] = unpack1(u, o->el[i], &ARRP(o)->ty, how, in); return old; } return unpack1(u, old, t, how, in); }
u32 sz_of(V v, int how) { Bin b = {0}; Ty t = {VT_REC}; t.rec = O(v)->u.host.p; pack(&b, v, &t, how, 0); free(b.p); return b.n; }

// ---- 문장 ----
static Str *shown(V v) { int t = vt(v); if (t == VT_OBJ && v != NOTHING) v = plain(v), t = vt(v); if (v == NOTHING) verr(91); if (t == VT_NULL) return str8("Null"); if (t == VT_ERR) { char z[30]; snprintf(z, 30, "Error %d", (i32)v); return str8(z); } Str *s = cs(v); if (isnum(t) && t != VT_BOOL && t != VT_DATE && t != VT_EMPTY) { if (!(s->len && chars(s)[0] == '-')) s = cat(str8(" "), s); s = cat(s, str8(" ")); } return s; }
static void print_to(Buf *b, N *l, int *col) { // ,는 열네 칸 너비의 다음 자리로, ;는 바로 이어서
  int nl = 1; for (; l; l = l->next) {
    N *x = l->a; u32 was = b->n; if (x && x->t == E_CALL && x->a->t == E_NAME && x->b && (str_is(x->a->s, "tab") || str_is(x->a->s, "spc"))) { i32 k = cl(ev(x->b)); if (str_is(x->a->s, "spc")) while (k-- > 0) put(b, ' '); else { if (k < 1) k = 1; if (*col >= k) { put(b, 13); put(b, 10); *col = 0; was = b->n; } for (int i = *col; i < k - 1; i++) put(b, ' '); } }
    else if (x && x->t == E_NAME && str_is(x->s, "tab")) do put(b, ' '); while ((*col + (int)(b->n - was)) % 14); else if (x) { Str *s = shown(ev(x)); putstr(b, s); }
    for (u32 i = was; i < b->n; i++) *col = b->s[i] == 10 || b->s[i] == 13 ? 0 : *col + 1; if (l->op == ',') { do { put(b, ' '); ++*col; } while (*col % 14); } nl = !l->op || (l->op == ';' && !l->next && l->a && 0); if (l->op) nl = 0;
  }
  if (nl) { put(b, 13); put(b, 10); *col = 0; }
}
static Str *field_(File *f, int *quoted) { // Input #이 읽는 한 토막
  Buf b = {0}; int c; *quoted = 0; while ((c = peek_(f)) == ' ' || c == 9) { u8 z; fgets_(f, &z, 1); } if (c < 0) verr(62); Bin o = {0}; u8 z; if (c == '"') { *quoted = 1; fgets_(f, &z, 1); while (fgets_(f, &z, 1) && z != '"') bput(&o, &z, 1); while ((c = peek_(f)) == ' ') fgets_(f, &z, 1); if (c == ',') fgets_(f, &z, 1); else if (c == 13 || c == 10) { fgets_(f, &z, 1); if (z == 13 && peek_(f) == 10) fgets_(f, &z, 1); } }
  else { while (fgets_(f, &z, 1)) { if (z == ',') break; if (z == 13 || z == 10) { if (z == 13 && peek_(f) == 10) fgets_(f, &z, 1); break; } bput(&o, &z, 1); } while (o.n && o.p[o.n - 1] == ' ') o.n--; }
  (void)b; Str *s = ansi_w(o.p, o.n); free(o.p); return s;
}
static void file_stmt(St_ *s) {
  switch (s->op) {
    case S_OPEN: { Str *nm = cs(ev(s->a)); i32 k = cl(ev(s->b)); if (k < 1 || k > 511) verr(52); if (g_file[k].f) verr(55); if (!nm->len) verr(75); int m = s->mode; if (is_dir(nm)) verr(75); for (int i = 1; i < 512; i++) if (g_file[i].f && !text_cmp(g_file[i].name, nm, 1) && (m == 2 || m == 3 || g_file[i].mode == 2 || g_file[i].mode == 3)) verr(55); FILE *f = m == 1 ? fo(nm, "rb") : m == 2 ? fo(nm, "wb") : m == 3 ? fo(nm, "ab") : fo(nm, "r+b"); if (!f && m > 3) { f = fo(nm, "w+b"); if (!f) f = fo(nm, "rb"); } if (!f) verr(!has_dir(nm) ? 76 : m == 1 ? 53 : 75);
      g_file[k] = (File){f, m, s->c ? cl(ev(s->c)) : 128, 0, 0, nm}; keep(VS(nm)); if (m == 3) fseek(f, 0, SEEK_END); return; }
    case S_CLOSE: if (!s->a) { for (int i = 1; i < 512; i++) shut(&g_file[i]); return; } { i32 k = cl(ev(s->a)); if (k > 0 && k < 512) shut(&g_file[k]); } return;
    case S_PRINT: { File *f = file_out(ev(s->a)); Buf b = {0}; int col = f->col; print_to(&b, s->b, &col); f->col = col; ftext(f, done(&b)); return; }
    case S_WRITE: { File *f = file_out(ev(s->a)); Buf b = {0}; for (N *l = s->b; l; l = l->next) { V v = l->a ? unobj(ev(l->a)) : UNDEF; int t = vt(v); if (t == VT_BSTR) { put(&b, '"'); putstr(&b, S(v)); put(&b, '"'); } else if (t == VT_BOOL) puts8(&b, v == TRUE_ ? "#TRUE#" : "#FALSE#"); else if (t == VT_NULL) puts8(&b, "#NULL#"); else if (t == VT_ERR) { char z[40]; snprintf(z, 40, "#ERROR %d#", (i32)v); puts8(&b, z); } else if (t == VT_DATE) { double d = boxd(v); Dt q; dt_of(d, &q); put(&b, '#'); putstr(&b, fmt_date(d, !trunc(d) ? u"hh:nn:ss" : q.h || q.mi || q.s ? u"yyyy\\-mm\\-dd hh:nn:ss" : u"yyyy\\-mm\\-dd", !trunc(d) ? 8 : q.h || q.mi || q.s ? 21 : 12, 1, 1)); put(&b, '#'); } else if (t != VT_EMPTY) putstr(&b, cs(v)); if (l->next) put(&b, ','); } put(&b, 13); put(&b, 10); ftext(f, done(&b)); return; }
    case S_LINEIN: { File *f = file_in(ev(s->a)); Bin o = {0}; u8 z; int any = 0; while (fgets_(f, &z, 1)) { any = 1; if (z == 13 || z == 10) { if (z == 13 && peek_(f) == 10) fgets_(f, &z, 1); break; } bput(&o, &z, 1); } if (!any) verr(62); Str *t = ansi_w(o.p, o.n); free(o.p); assign(s->b, VS(t), 0); return; }
    case S_INPUT: { File *f = file_in(ev(s->a)); for (N *l = s->b; l; l = l->next) { int q; Str *t = field_(f, &q); V v = VS(t); double d; N *x = l->t == E_PLUS ? l->a : l; Ref r; if (!q) { if (ieq(chars(t), t->len, "#true#")) v = TRUE_; else if (ieq(chars(t), t->len, "#false#")) v = FALSE_; else if (ieq(chars(t), t->len, "#null#")) v = NUL; else if (t->len > 2 && chars(t)[0] == '#') { int ok; d = date_text(chars(t) + 1, t->len - 2, &ok); if (ok) v = mk_date(d); } else if (str_num(t, &d)) v = NUM(d); } int have = ref(x, &r), ty = have && r.ty ? r.ty->vt : VT_VAR; if (ty == VT_BSTR) v = v == NUL ? VS(a_empty) : VS(t); else if (ty != VT_VAR && is_str(v)) v = INT(0); assign(x, v, 0); } return; }
    case S_GET: case S_PUT: {
      File *f = file_of(ev(s->a)); if (f->mode < 4) verr(54); if (s->b) { V at = ev(s->b); double p = cd(at); if (p < 1) verr(63); fseek(f->f, (long)((p - 1) * (f->mode == 4 ? f->rec : 1)), SEEK_SET); f->last = 0; }
      long from = ftell(f->f); int in = f->mode == 4; Ref r; V v; Ty t = {VT_VAR}; if (s->op == S_PUT) { int have = ref(s->c, &r); v = have ? *r.p : r.hold; if (have && r.ty) t = *r.ty; else t.vt = vt(v); if (t.vt == VT_VAR && is_obj(v) && O(v)->h.a == C_REC) t.vt = VT_REC; if (t.vt == VT_REC) t.rec = O(v)->u.host.p; Bin b = {0}; pack(&b, v, &t, M_FILE, in); if (in && b.n > (u32)f->rec) verr(59); fbytes(f, b.p, b.n); free(b.p); }
      else { if (!ref(s->c, &r)) verr(13); t = r.ty ? *r.ty : T_VAR; v = *r.p; if (is_obj(v) && O(v)->h.a == C_REC) t.vt = VT_REC, t.rec = O(v)->u.host.p; Un u = {0}; u.f = f; V q = unpack(&u, v, &t, M_FILE, in); if (!is_arr(v)) *r.p = q; }
      if (in) { f->last = 0; fseek(f->f, from + f->rec, SEEK_SET); } return; }
    case S_SEEK: { File *f = file_of(ev(s->a)); double p = cd(ev(s->b)); if (p < 1) verr(63); fseek(f->f, (long)((p - 1) * (f->mode == 4 ? f->rec : 1)), SEEK_SET); f->last = 0; return; }
    case S_NAMEAS: { void move_(Str *, Str *); Str *x = cs(ev(s->a)), *y = cs(ev(s->b)); move_(x, y); return; }
  }
  verr(51);
}
B_(f_freefile) { for (int i = GIVEN(0) && cl(a[0]) ? 256 : 1; i < 512; i++) if (!g_file[i].f) return I2(i); verr(67); }
B_(f_eof) { File *f = file_of(a[0]); if (f->mode == 2 || f->mode == 3) return TRUE_; return BOOL(ftell(f->f) >= size_(f)); } B_(f_lof) { return INT(size_(file_of(a[0]))); }
B_(f_loc) { File *f = file_of(a[0]); long p = ftell(f->f); return INT(f->mode == 4 ? p / f->rec : f->mode == 5 ? p : p / 128); } B_(f_seek) { File *f = file_of(a[0]); long p = ftell(f->f); return INT((f->mode == 4 ? p / f->rec : p) + 1); }
B_(f_input) { File *f = file_in(a[1]); u32 k = pos_(a[0]); Bin o = {0}; u32 got = 0; while (got < k) { u8 z[2]; if (!fgets_(f, z, 1)) { if (f->mode == 5) break; verr(62); } bput(&o, z, 1); if (z[0] >= 0x81 && g_ko) if (fgets_(f, z + 1, 1)) bput(&o, z + 1, 1); got++; } Str *s = ansi_w(o.p, o.n); free(o.p); return VS(s); }
B_(f_inputb) { File *f = file_in(a[1]); u32 k = pos_(a[0]); u8 *p = more(k + 1); u32 m = fgets_(f, p, k); return from_raw(p, m); }
B_(f_reset) { for (int i = 1; i < 512; i++) shut(&g_file[i]); return UNDEF; } B_(f_fileattr) { int m = file_of(a[0])->mode; return INT(m == 1 ? 1 : m == 2 ? 2 : m == 3 ? 8 : m == 4 ? 4 : 32); }
