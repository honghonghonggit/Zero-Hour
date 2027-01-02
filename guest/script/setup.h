// 바깥에 보이는 것들을 차린다
Scope *g_top;
static Str *g_pins[4096]; static Str **g_pin = g_pins; static u32 g_pinn, g_pinc = 4096;
void pin(Str *s) { if (g_pinn == g_pinc) { Str **q = more(g_pinc * 2 * sizeof *q); memcpy(q, g_pin, g_pinc * sizeof *q); g_pin = q; g_pinc *= 2; } g_pin[g_pinn++] = s; }
static Obj *g_keep[32]; static int g_keepn;
#ifdef VBA
static void vb_roots(void);
#endif
static void mark_roots(void) {
#ifdef VBA
  vb_roots();
#endif
  mark(g_global); mark(g_top); mark(g_last_in); mark(g_thrower); mark_v(g_exc); mark_v(g_eval);
  Obj *ps[] = {P_object, P_function, P_array, P_string, P_number, P_boolean, P_date, P_regexp, P_error}; for (int i = 0; i < 9; i++) mark(ps[i]);
  for (int i = 0; i < 6; i++) mark(P_errs[i]); for (int i = 0; i < g_keepn; i++) mark(g_keep[i]);
  for (u32 i = 0; i < g_pinn; i++) mark(g_pin[i]); for (int i = 0; i < g_ccn; i++) mark_v(g_ccv[i].v);
  for (Frame *f = g_fr; f; f = f->up) { mark(f->sc); mark(f->vars); mark_v(f->self); mark_v(f->val); mark(f->me); }
}
typedef struct { const char *name; Native fn; int len; int es5; } Row; // es5: JScript에는 없는 것
static void table(Obj *o, const Row *t, int n) { for (int i = 0; i < n; i++) if (!(t[i].es5 && g_old)) method(o, t[i].name, t[i].fn, t[i].len); }
#define TABLE(o, ...) do { static const Row t_[] = {__VA_ARGS__}; table(o, t_, LEN(t_)); } while (0)
static void konst(Obj *o, const char *k, double v) { padd(o, A(k), NUM(v), 0); }
static void setup(void) {
  for (int i = 0; KW[i]; i++) g_kw[i] = A(KW[i]), g_kw[i]->h.b = 1;
  struct { Str **p; const char *s; } at_[] = {{&a_length, "length"}, {&a_prototype, "prototype"}, {&a_constructor, "constructor"}, {&a_valueOf, "valueOf"}, {&a_toString, "toString"}, {&a_index, "index"}, {&a_input, "input"}, {&a_message, "message"}, {&a_name, "name"}, {&a_lastIndex, "lastIndex"}, {&a_get, "get"}, {&a_set, "set"}, {&a_value, "value"}, {&a_writable, "writable"}, {&a_enumerable, "enumerable"}, {&a_configurable, "configurable"}, {&a_callee, "callee"}, {&a_toJSON, "toJSON"}, {&a_empty, ""}, {&a_undefined, "undefined"}};
  for (int i = 0; i < LEN(at_); i++) *at_[i].p = A(at_[i].s), (*at_[i].p)->h.b = 1;
  P_object = mk(C_OBJECT, 0); P_function = native(function_proto, "", 0, 0); P_function->proto = P_object;
  P_array = mk(C_ARRAY, P_object); room(P_array, 1); P_string = mk(C_STRING, P_object); P_string->u.v = VS(a_empty); P_number = mk(C_NUMBER, P_object); P_number->u.v = INT(0); P_boolean = mk(C_BOOLEAN, P_object); P_boolean->u.v = FALSE_;
  P_date = mk(g_old ? C_DATE : C_OBJECT, P_object); P_date->u.v = DBL(NAN); P_error = mk(g_old ? C_ERROR : C_OBJECT, P_object);
  Obj *G = g_global = mk(C_GLOBAL, P_object); g_top = scope(S_GLOBAL, 0); g_top->o = G;
  g_thrower = native(thrower, "", 0, 0); g_thrower->h.b = 1;
  Obj *c = ctor("Object", object_new, 1, P_object);
  TABLE(P_object, {"toString", object_toString, 0}, {"toLocaleString", object_toLocale, 0}, {"valueOf", object_valueOf, 0}, {"hasOwnProperty", object_has, 1}, {"isPrototypeOf", object_isProto, 1}, {"propertyIsEnumerable", object_isEnum, 1});
  TABLE(c, {"getPrototypeOf", o_getProto, 1, 1}, {"getOwnPropertyDescriptor", o_getDesc, 2, 1}, {"getOwnPropertyNames", o_getNames, 1, 1}, {"create", o_create, 2, 1}, {"defineProperty", o_defProp, 3, 1}, {"defineProperties", o_defProps, 2, 1}, {"seal", o_seal, 1, 1}, {"freeze", o_freeze, 1, 1}, {"preventExtensions", o_prevent, 1, 1}, {"isSealed", o_isSealed, 1, 1}, {"isFrozen", o_isFrozen, 1, 1}, {"isExtensible", o_isExt, 1, 1}, {"keys", o_keys, 1, 1});
  ctor("Function", function_new, 1, P_function);
  TABLE(P_function, {"toString", function_toString, 0}, {"apply", function_apply, 2}, {"call", function_call, 1}, {"bind", function_bind, 1, 1});
  c = ctor("Error", error_new, 1, P_error); (void)c; padd(P_error, a_name, VS(str8("Error")), WC); padd(P_error, a_message, VS(a_empty), WC); method(P_error, "toString", error_toString, 0);
  static const Native ef[] = {err0, err1, err2, err3, err4, err5};
  for (int i = 0; i < 6; i++) { P_errs[i] = mk(g_old ? C_ERROR : C_OBJECT, P_error); ctor(ERRS[i], ef[i], 1, P_errs[i]); padd(P_errs[i], a_name, VS(str8(ERRS[i])), WC); padd(P_errs[i], a_message, VS(a_empty), WC); }
  c = ctor("Array", array_new, 1, P_array); TABLE(c, {"isArray", array_isArray, 1, 1});
  TABLE(P_array, {"toString", array_toString, 0}, {"toLocaleString", array_toLocale, 0}, {"concat", array_concat, 1}, {"join", array_join, 1}, {"pop", array_pop, 0}, {"push", array_push, 1}, {"reverse", array_reverse, 0}, {"shift", array_shift, 0}, {"slice", array_slice, 2}, {"sort", array_sort, 1}, {"splice", array_splice, 2}, {"unshift", array_unshift, 1},
    {"indexOf", array_indexOf, 1, 1}, {"lastIndexOf", array_lastIndexOf, 1, 1}, {"every", array_every, 1, 1}, {"some", array_some, 1, 1}, {"forEach", array_forEach, 1, 1}, {"map", array_map, 1, 1}, {"filter", array_filter, 1, 1}, {"reduce", array_reduce, 1, 1}, {"reduceRight", array_reduceRight, 1, 1});
  c = ctor("String", string_new, 1, P_string); method(c, "fromCharCode", string_fromCharCode, 1);
  TABLE(P_string, {"toString", string_valueOf, 0}, {"valueOf", string_valueOf, 0}, {"charAt", string_charAt, 1}, {"charCodeAt", string_charCodeAt, 1}, {"concat", string_concat, 1}, {"indexOf", string_indexOf, 1}, {"lastIndexOf", string_lastIndexOf, 1}, {"localeCompare", string_localeCompare, 1}, {"match", string_match, 1}, {"replace", string_replace, 2}, {"search", string_search, 1}, {"slice", string_slice, 2}, {"split", string_split, 2}, {"substring", string_substring, 2}, {"substr", string_substr, 2},
    {"toLowerCase", string_lower, 0}, {"toLocaleLowerCase", string_lower, 0}, {"toUpperCase", string_upper, 0}, {"toLocaleUpperCase", string_upper, 0}, {"trim", string_trim, 0, 1}, {"anchor", string_anchor, 1}, {"big", string_big, 0}, {"blink", string_blink, 0}, {"bold", string_bold, 0}, {"fixed", string_fixed, 0}, {"fontcolor", string_fontcolor, 1}, {"fontsize", string_fontsize, 1}, {"italics", string_italics, 0}, {"link", string_link, 1}, {"small", string_small, 0}, {"strike", string_strike, 0}, {"sub", string_sub, 0}, {"sup", string_sup, 0});
  c = ctor("Number", number_new, 1, P_number); konst(c, "MAX_VALUE", 1.7976931348623157e308); konst(c, "MIN_VALUE", 5e-324); konst(c, "NaN", NAN); konst(c, "NEGATIVE_INFINITY", -INFINITY); konst(c, "POSITIVE_INFINITY", INFINITY);
  TABLE(P_number, {"toString", number_toString, 1}, {"toLocaleString", number_toLocale, 0}, {"valueOf", number_valueOf, 0}, {"toFixed", number_toFixed, 1}, {"toExponential", number_toExponential, 1}, {"toPrecision", number_toPrecision, 1});
  ctor("Boolean", boolean_new, 1, P_boolean); TABLE(P_boolean, {"toString", boolean_toString, 0}, {"valueOf", boolean_valueOf, 0});
  Obj *m = mk(C_MATH, P_object); def(G, A("Math"), VO(m), WC);
  konst(m, "E", M_E); konst(m, "LN10", M_LN10); konst(m, "LN2", M_LN2); konst(m, "LOG2E", M_LOG2E); konst(m, "LOG10E", M_LOG10E); konst(m, "PI", M_PI); konst(m, "SQRT1_2", M_SQRT1_2); konst(m, "SQRT2", M_SQRT2);
  TABLE(m, {"abs", math_abs, 1}, {"acos", math_acos, 1}, {"asin", math_asin, 1}, {"atan", math_atan, 1}, {"atan2", math_atan2, 2}, {"ceil", math_ceil, 1}, {"cos", math_cos, 1}, {"exp", math_exp, 1}, {"floor", math_floor, 1}, {"log", math_log, 1}, {"max", math_max, 2}, {"min", math_min, 2}, {"pow", math_pow, 2}, {"random", math_random, 0}, {"round", math_round, 1}, {"sin", math_sin, 1}, {"sqrt", math_sqrt, 1}, {"tan", math_tan, 1});
  // 5.1판에서는 RegExp.prototype도 정규식이다
  { Obj *r = O(mk_regexp(a_empty, re_compile(0, 0, 0), 0)); r->proto = P_object; P_regexp = r; if (g_old) { r->h.a = C_OBJECT; r->u.v = UNDEF; } }
  c = ctor("RegExp", regexp_new, 2, P_regexp); TABLE(P_regexp, {"exec", regexp_exec, 1}, {"test", regexp_test, 1}, {"toString", regexp_toString, 0}, {"compile", regexp_compile, 2});
  Obj *ig = native(ignore_set, "", 1, 0); static const Native dl[] = {dollar1, dollar2, dollar3, dollar4, dollar5, dollar6, dollar7, dollar8, dollar9};
  for (int i = 0; i < 9; i++) { char b[3] = {'$', (char)('1' + i), 0}; padd(c, A(b), VO(native(dl[i], "", 0, 0)), P_ACC | P_C)->set = ig; }
  static const Row more_[] = {{"$&", dollar0}, {"lastMatch", dollar0}, {"$_", last_input}, {"input", last_input}, {"$`", last_left}, {"leftContext", last_left}, {"$'", last_right}, {"rightContext", last_right}, {"$+", last_paren}, {"lastParen", last_paren}, {"index", last_index}};
  for (int i = 0; i < LEN(more_) - !g_old; i++) padd(c, A(more_[i].name), VO(native(more_[i].fn, "", 0, 0)), P_ACC | P_C)->set = ig;
  c = ctor("Date", date_new, 7, P_date); TABLE(c, {"parse", date_parse, 1}, {"UTC", date_utc, 7}, {"now", date_now, 0, 1});
#define GS(n) {"get" #n, date_get##n, 0}, {"getUTC" #n, date_getUTC##n, 0}
#define SS(n, k) {"set" #n, date_set##n, k}, {"setUTC" #n, date_setUTC##n, k}
  TABLE(P_date, {"toString", date_toString, 0}, {"toDateString", date_toDateString, 0}, {"toTimeString", date_toTimeString, 0}, {"toLocaleString", date_toLocale, 0}, {"toLocaleDateString", date_toLocaleDate, 0}, {"toLocaleTimeString", date_toLocaleTime, 0}, {"toUTCString", date_toUTC, 0}, {"valueOf", date_valueOf, 0}, {"getTime", date_valueOf, 0}, GS(FullYear), GS(Month), GS(Date), GS(Day), GS(Hours), GS(Minutes), GS(Seconds), GS(Milliseconds), {"getYear", date_getYear, 0}, {"getTimezoneOffset", date_tz, 0}, {"setTime", date_setTime, 1},
    SS(FullYear, 3), SS(Month, 2), SS(Date, 1), SS(Hours, 4), SS(Minutes, 3), SS(Seconds, 2), SS(Milliseconds, 1), {"setYear", date_setYear, 1}, {"toISOString", date_toISO, 0, 1}, {"toJSON", date_toJSON, 1, 1});
  padd(P_date, A("toGMTString"), pfind(P_date, A("toUTCString"))->v, WC);
  if (!g_old) { Obj *j = mk(C_JSON, P_object); def(G, A("JSON"), VO(j), WC); method(j, "parse", json_parse, 2); method(j, "stringify", json_stringify, 3); }
  TABLE(G, {"eval", g_eval_, 1}, {"parseInt", parse_int, 2}, {"parseFloat", parse_float, 1}, {"isNaN", is_nan, 1}, {"isFinite", is_finite, 1}, {"encodeURI", encode_uri, 1}, {"encodeURIComponent", encode_comp, 1}, {"decodeURI", decode_uri, 1}, {"decodeURIComponent", decode_comp, 1}, {"escape", g_escape, 1}, {"unescape", g_unescape, 1});
  if (g_old) TABLE(G, {"ScriptEngine", engine_name, 0}, {"ScriptEngineMajorVersion", engine_major, 0}, {"ScriptEngineMinorVersion", engine_minor, 0}, {"ScriptEngineBuildVersion", engine_build, 0}, {"CollectGarbage", collect, 0});
  g_eval = GET(G, "eval"); konst(G, "NaN", NAN); konst(G, "Infinity", INFINITY); padd(G, a_undefined, UNDEF, 0);
}
