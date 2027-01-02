// 매크로가 만지는 물건 가운데 어디서나 같은 것: Err, Collection, 정규식, 엑셀 프로그램 자체(Application), 그리고 윈도우 물건과 값을 주고받는 법.
static V h_raw(V v) { return v == MISSING ? UNDEF : v; }
/// 매크로의 값을 윈도우 물건(host.h)이 아는 값으로
static V to_h(V v) {
  int t = vt(v); if (v == MISSING) return UNDEF; if (v == NOTHING) return NUL; if (t == VT_I2 || t == VT_UI1) return INT((i32)v); if (t == VT_ERR) return INT((i32)v); if (!is_obj(v)) return t == VT_R4 ? DBL(cd(v)) : v; Obj *o = O(v);
  if (o->h.a == C_BOX) { if (t == VT_DATE) { Obj *d = mk(C_DATE, P_date); d->u.v = DBL(utc((o->u.v ? boxd(v) - 25569 : -25569) * DAY)); return VO(d); } return DBL(boxd(v)); }
  if (o->h.a == C_VARR) {
    #ifdef _WIN32
    if (t == (0x2000 | VT_UI1)) { u8 *p = more(o->len + 1); for (u32 i = 0; i < o->len; i++) p[i] = (u8)o->el[i]; V b = bytes(p, o->len); free(p); return b; } Obj *l = arr(0); for (u32 i = 0; i < o->len; i++) push(l, to_h(o->el[i])); return safe(l);
    #endif
  }
  return v;
}
static V from_h(V v) {
  if (v == EMPTY) return UNDEF; if (!is_obj(v)) return v; Obj *o = O(v); if (o->h.a == C_DATE) { double d = num_of(o->u.v); return mk_date(floor(local(d) / 1000 + .5) / 86400 + 25569); }
  if (o->h.a == C_ARRAY) { V r = flat(VT_VAR, o->len, 0); for (u32 i = 0; i < o->len; i++) O(r)->el[i] = from_h(o->el[i]); return r; }
  #ifdef _WIN32
  Bytes *b = is_bytes(v); if (b) return from_u8(b->d, b->n); if (o->h.a == C_HOST && o->u.host.k == &K_safe) return from_h(SLOT(o, 0));
  #endif
  return v;
}
static int keeps(Obj *o); // 값을 담아 두기만 하는 물건이면 종류를 잃지 않게 그대로 건넨다
static V g_ctx; // 지금 부르는 물건에 그대로 건넨 값들을 쥐고 있을 자리
static void let_go(void);
static int is_raw(Obj *o); static V raw_do(Obj *o, Str *k, V *a, int n); static void raw_put(Obj *o, Str *k, V *a, int n); // range.h
static V h_do(Obj *o, Str *k, V *a, int n) { if (o->h.a != C_HOST) verr(438); if (is_raw(o)) return raw_do(o, k, a, n); if (!strcmp(o->u.host.k->name, "FileSystemObject") || !strcmp(o->u.host.k->name, "WScript.Shell")) let_go(); V *b = alloca(n * 8 + 8); int kp = keeps(o); for (int i = 0; i < n; i++) b[i] = kp && (i || (k && str_is(k, "add") && o->u.host.k->n < 3)) ? h_raw(a[i]) : to_h(a[i]); while (n && b[n - 1] == UNDEF && a[n - 1] == MISSING) n--; if (!member(o, k)) { char z[120]; snprintf(z, 120, "%s.%s", o->u.host.k->name, k ? name_of(k) : "(default)"); missing_(str8(z)); verr(438); } return from_h(host_call(o, k, b, n)); }
static void h_put(Obj *o, Str *k, V *a, int n) { if (o->h.a != C_HOST) verr(438); if (is_raw(o)) { raw_put(o, k, a, n); return; } V *b = alloca(n * 8 + 8); int kp = keeps(o); for (int i = 0; i < n; i++) b[i] = kp && i == n - 1 ? a[i] : to_h(a[i]); if (!member(o, k)) { char z[120]; snprintf(z, 120, "%s.%s", o->u.host.k->name, k ? name_of(k) : "(default)"); missing_(str8(z)); verr(438); } host_put(o, k, b, n); }

// ---- Collection ----
static Obj *coll_new(void) { Obj *o = mk(C_COLL, 0); o->u.host.p = 0; o->u.host.v = VO(arr(0)); o->el = more(8); o->ecap = 1; return o; }
static int coll_key(Obj *o, Str *k) { Obj *ks = O(o->u.host.v); for (u32 i = 0; i < ks->len; i++) if (is_str(ks->el[i]) && S(ks->el[i])->len == k->len && !text_cmp(S(ks->el[i]), k, 1)) return i; return -1; }
static int coll_at(Obj *o, V v) { if (is_str(v)) { int i = coll_key(o, S(v)); if (i < 0) verr(5); return i; } i32 i = cl(v); if (i < 1 || (u32)i > o->len) verr(9); return i - 1; }
static V coll_do(Obj *o, Str *k, V *a, int n) {
  Obj *ks = O(o->u.host.v); if (str_is(k, "count")) return INT(o->len); if (str_is(k, "item")) { if (!n) verr(449); return o->el[coll_at(o, a[0])]; }
  if (str_is(k, "remove")) { if (!n) verr(449); int i = coll_at(o, a[0]); memmove(o->el + i, o->el + i + 1, (o->len - i - 1) * 8); memmove(ks->el + i, ks->el + i + 1, (ks->len - i - 1) * 8); o->len--; ks->len--; return UNDEF; }
  if (str_is(k, "add")) {
    if (!n) verr(449); V key = n > 1 ? a[1] : MISSING, be = n > 2 ? a[2] : MISSING, af = n > 3 ? a[3] : MISSING; if (key != MISSING) { if (!is_str(key)) verr(13); if (coll_key(o, S(key)) >= 0) verr(457); } u32 i = o->len; if (be != MISSING) i = coll_at(o, be); else if (af != MISSING) i = coll_at(o, af) + 1;
    if (o->len + 1 >= o->ecap) { u32 c = o->ecap * 2 + 8; o->el = grow(o->el, c * 8); for (u32 j = o->len; j < c; j++) o->el[j] = UNDEF; o->ecap = c; } push(ks, UNDEF); memmove(o->el + i + 1, o->el + i, (o->len - i) * 8); memmove(ks->el + i + 1, ks->el + i, (ks->len - 1 - i) * 8); o->el[i] = is_obj(a[0]) ? copy_v(a[0]) : a[0]; ks->el[i] = key == MISSING ? UNDEF : key; o->len++; return UNDEF; }
  missing_(cat(str8("Collection."), k)); verr(438);
}

// ---- Err ----
ME(er_num) { if (set) { g_err.num = to_i32(a[0]); return UNDEF; } return INT(g_err.num); }
ME(er_desc) { if (set) { g_err.desc = to_str(a[0]); return UNDEF; } return VS(g_err.desc ? g_err.desc : a_empty); }
ME(er_src) { if (set) { g_err.src = to_str(a[0]); return UNDEF; } return VS(g_err.src ? g_err.src : a_empty); }
ME(er_raise) { i32 k = to_i32(a[0]); if (!k) verr(5); int i = k; Str *d = n > 2 && a[2] != UNDEF ? to_str(a[2]) : err_text(i), *s = n > 1 && a[1] != UNDEF ? to_str(a[1]) : str8("VBAProject"); verr_x(k, d, s); }
ME(er_clear) { g_err.num = 0; g_err.desc = g_err.src = a_empty; return UNDEF; }
ME(er_erl) { return INT(g_erl); } ME(er_dll) { return INT(g_err.dll); } ME(er_help) { return set ? UNDEF : VS(a_empty); } ME(er_ctx) { return set ? UNDEF : INT(0); }
KIND(err, "ErrObject", 0, {"Number", er_num, R | W | DEF}, {"Description", er_desc, R | W}, {"Source", er_src, R | W}, {"Raise", er_raise, CALL_, 1}, {"Clear", er_clear, CALL_}, {"LastDllError", er_dll, R}, {"HelpFile", er_help, R | W}, {"HelpContext", er_ctx, R | W});

// ---- VBScript.RegExp ----
enum { RX_PAT, RX_G, RX_I, RX_M, RX_N };
ME(rx_pat) { if (set) { SLOT(o, RX_PAT) = VS(to_str(a[0])); return UNDEF; } return SLOT(o, RX_PAT); }
#define FLAG_(nm, i) ME(nm) { if (set) { SLOT(o, i) = BOOL(truthy(a[0])); return UNDEF; } return SLOT(o, i); }
FLAG_(rx_g, RX_G) FLAG_(rx_i, RX_I) FLAG_(rx_m, RX_M)
static V rx_of(Obj *o) { Str *s = S(SLOT(o, RX_PAT)); int f = (SLOT(o, RX_G) == TRUE_) | (SLOT(o, RX_I) == TRUE_) << 1 | (SLOT(o, RX_M) == TRUE_) << 2; return mk_regexp(s, re_compile(chars(s), s->len, f), f); }
ME(mt_val) { return SLOT(o, 0); } ME(mt_at) { return SLOT(o, 1); } ME(mt_len) { return INT(S(SLOT(o, 0))->len); } ME(mt_subs) { return SLOT(o, 2); }
ME(ls_item) { Obj *v = O(SLOT(o, 0)); i32 i = to_i32(a[0]); if (i < 0 || (u32)i >= v->len) FAIL(0x800a0009, "Subscript out of range"); return v->el[i]; } ME(ls_count) { return INT(O(SLOT(o, 0))->len); }
KIND(list, "MatchCollection", 0, {"Item", ls_item, R | X | DEF, 1}, {"Count", ls_count, R}); KIND(subs, "SubMatches", 0, {"Item", ls_item, R | X | DEF, 1}, {"Count", ls_count, R});
KIND(match, "Match", 0, {"Value", mt_val, R | DEF}, {"FirstIndex", mt_at, R}, {"Length", mt_len, R}, {"SubMatches", mt_subs, R});
ME(rx_exec) {
  V rv = rx_of(o); Re *re = O(rv)->u.re.re; Str *s = to_str(a[0]); Obj *out = arr(0); u32 i = 0;
  while (i <= s->len && re_exec(re, chars(s), s->len, i)) { i32 *m = alloca((re->caps + 1) * 8); memcpy(m, g_m.r, (re->caps + 1) * 8); Obj *e = host(&K_match, 0, 3); SLOT(e, 0) = VS(str16(chars(s) + m[0], m[1] - m[0])); SLOT(e, 1) = INT(m[0]); Obj *q = arr(0); for (u32 k = 1; k <= re->caps; k++) push(q, m[k * 2] < 0 ? VS(a_empty) : VS(str16(chars(s) + m[k * 2], m[k * 2 + 1] - m[k * 2]))); Obj *sm = host(&K_subs, 0, 1); SLOT(sm, 0) = VO(q); SLOT(e, 2) = VO(sm); push(out, VO(e)); i = m[1] == m[0] ? m[1] + 1 : m[1]; if (SLOT(o, RX_G) != TRUE_) break; }
  Obj *l = host(&K_list, 0, 1); SLOT(l, 0) = VO(out); return VO(l);
}
ME(rx_test) { V rv = rx_of(o); Str *s = to_str(a[0]); return BOOL(re_exec(O(rv)->u.re.re, chars(s), s->len, 0)); }
ME(rx_replace) { V b[2] = {rx_of(o), VS(cs(a[1]))}; return string_replace(VS(to_str(a[0])), b, 2); }
KIND(rx, "VBScript.RegExp", 0, {"Pattern", rx_pat, R | W | DEF}, {"Global", rx_g, R | W}, {"IgnoreCase", rx_i, R | W}, {"Multiline", rx_m, R | W}, {"Execute", rx_exec, CALL_, 1}, {"Test", rx_test, CALL_, 1}, {"Replace", rx_replace, CALL_, 2});
static Obj *rx_new(void) { Obj *r = host(&K_rx, 0, RX_N); SLOT(r, RX_PAT) = VS(a_empty); SLOT(r, RX_G) = SLOT(r, RX_I) = SLOT(r, RX_M) = FALSE_; return r; }

// ---- Application ----
ME(xl_self) { return g_app; }
#include "sheet.h"
#include "xls.h"
#include "calc.h"
static const Kind K_xl;
#include "range.h"
#include "shape.h"
#include "write.h"
// 칸과 시트에 대한 것(APPS)은 range.h에 있다.
static V g_errobj; static Obj *g_later; // g_later: OnTime으로 미룬 것
static V x_run(Str *what, V *a, int n);
static Str *ext_user(void); static void nap(double ms);
ME(xl_err) { return g_errobj; } ME(xl_name) { return VS(str8("Microsoft Excel")); } ME(xl_version) { return VS(str8("16.0")); } ME(xl_os) { return VS(str8("Windows (32-bit) NT 10.00")); } ME(xl_build) { return INT(17328); } ME(xl_user) { return VS(ext_user()); } ME(xl_sep) { return VS(str8("\\")); } ME(xl_hwnd) { return INT(0x10010); }
ME(xl_bag) { Obj *m = O(SLOT(o, 0)); Str *k = A(g_doing.name); Prop *p = pfind(m, k); if (set) { if (p) p->v = a[0]; else padd(m, k, a[0], P_ALL); return UNDEF; } return p ? p->v : TRUE_; }
ME(xl_quit) { g_end = 1; verr_x(-1, a_empty, 0); }
ME(xl_run) { return x_run(cs(a[0]), a + 1, n - 1); }
ME(xl_ontime) { Obj *e = arr(2); V t = a[0]; e->el[0] = DBL(is_str(t) ? boxd(cdate(t)) : cd(t)); e->el[1] = VS(cs(a[1])); if (n > 3 && !truthy(a[3])) { for (u32 i = 0; i < g_later->len; i++) { Obj *q = O(g_later->el[i]); if (is_str(q->el[1]) && !text_cmp(S(q->el[1]), S(e->el[1]), 1)) { q->el[1] = UNDEF; return UNDEF; } } FAIL(1004, "Method 'OnTime' of object '_Application' failed"); } push(g_later, VO(e)); return UNDEF; }
ME(xl_wait) { double t = is_str(a[0]) ? 0 : cd(a[0]); if (is_str(a[0])) t = boxd(cdate(a[0])); double ms = (t - wall()) * DAY; if (t < 1) ms = (t - (wall() - floor(wall()))) * DAY; if (ms > 0) nap(ms); return TRUE_; }
ME(xl_nop) { return UNDEF; } /// 문서 모듈의 이름을 그 물건으로: 책이나 시트의 코드 이름
ME(xl_doc) { Str *s = cs(a[0]); if (!g_this) return NUL; if (!text_cmp(s, g_this->code, 1) || like(s, "thisworkbook") || like(s, "thisdocument") || !text_cmp(s, str16(u"현재_통합_문서", 8), 1)) return book_obj(g_this); for (i32 i = 0; i < g_this->n; i++) if (!text_cmp(s, g_this->s[i]->code, 1)) return sheet_obj(g_this->s[i]); return NUL; }
static int g_events(void) { Prop *p = pfind(O(SLOT(O(g_app), 0)), A("EnableEvents")); return !p || truthy(p->v); }
#define BAG(s) {s, xl_bag, R | W}
KIND(xl, "Application", 0, {"Application", xl_self, R}, {"Err", xl_err, R}, {"Erl", er_erl, R}, {"Name", xl_name, R | DEF}, {"Version", xl_version, R}, {"OperatingSystem", xl_os, R}, {"Build", xl_build, R}, {"UserName", xl_user, R}, {"PathSeparator", xl_sep, R}, {"Hwnd", xl_hwnd, R}, {"ThisWorkbook", ap_this, R}, {"ActiveWorkbook", ap_actb, R}, {"ActiveDocument", ap_actb, R}, APPS, {"Quit", xl_quit, CALL_}, {"Run", xl_run, CALL_, 1}, {"OnTime", xl_ontime, CALL_, 2}, {"Wait", xl_wait, CALL_, 1}, {"Calculate", ap_calcf, CALL_}, {"zhdocument", xl_doc, CALL_, 1},
  BAG("ScreenUpdating"), BAG("DisplayAlerts"), BAG("EnableEvents"), BAG("StatusBar"), BAG("Calculation"), BAG("Visible"), BAG("Cursor"), BAG("EnableCancelKey"), BAG("AutomationSecurity"), BAG("DisplayStatusBar"), BAG("DisplayFormulaBar"), BAG("DisplayFullScreen"), BAG("WindowState"), BAG("Interactive"), BAG("Caption"), BAG("AskToUpdateLinks"), BAG("EnableAnimations"), BAG("DisplayCommentIndicator"), BAG("ReferenceStyle"), BAG("CopyObjectsWithCells"), BAG("MaxChange"), BAG("Iteration"), BAG("SheetsInNewWorkbook"), BAG("DisplayScrollBars"), BAG("PrintCommunication"));
static int app_has(Str *s) { static const char *const no[] = {"name", "version", "caption", "visible", "build"}; for (int i = 0; i < LEN(no); i++) if (str_is(s, no[i])) return 0; return is_obj(g_app) && !str_is(s, "zhdocument") && member(O(g_app), s) != 0; }
static int doc_has(Mod *m, Str *s) { if (!is_obj(g_app) || str_is(s, "name") || str_is(s, "parent") || str_is(s, "type") || str_is(s, "application") || str_is(s, "index")) return 0; V a[1] = {VS(m->name)}, d = xl_doc(0, a, 1, 0); return is_obj(d) && member(O(d), s) != 0; }
static void app_open(void) { Obj *o = host(&K_xl, 0, 1); SLOT(o, 0) = VO(mk(C_OBJECT, 0)); g_app = keep(VO(o)); g_errobj = keep(VO(host(&K_err, 0, 0))); g_later = arr(0); keep(VO(g_later)); }

static V new_named(Mod *from, Str *cls) {
  Mod *m = mod_of(cls); if (m && m->cls) return m->cls == 2 ? VO(home(m)) : new_inst(m); if (str_is(cls, "collection")) return VO(coll_new());
  static const struct { const char *a, *b; } t[] = {{"dictionary", "Scripting.Dictionary"}, {"filesystemobject", "Scripting.FileSystemObject"}, {"wshshell", "WScript.Shell"}, {"iwshshell3", "WScript.Shell"}, {"wshnetwork", "WScript.Network"}, {"regexp", "VBScript.RegExp"}, {"xmlhttp", "MSXML2.XMLHTTP"}, {"xmlhttp60", "MSXML2.XMLHTTP"}, {"serverxmlhttp", "MSXML2.ServerXMLHTTP"}, {"serverxmlhttp60", "MSXML2.ServerXMLHTTP"}, {"winhttprequest", "WinHttp.WinHttpRequest"}, {"domdocument", "MSXML2.DOMDocument"}, {"domdocument60", "MSXML2.DOMDocument"}, {"stream", "ADODB.Stream"}, {"shell", "Shell.Application"}};
  for (int i = 0; i < LEN(t); i++) if (str_is(cls, t[i].a)) { Obj *o = make(str8(t[i].b)); if (o) return VO(o); } if (str_is(cls, "application")) return g_app; missing_(cls); verr(429);
}
