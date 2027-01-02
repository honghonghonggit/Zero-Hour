// 매크로 말의 값. 자바스크립트 실행기의 값 틀(js.h)을 그대로 쓰고, VBA에만 있는 것을 더 얹는다.
// Long은 T_INT, Double은 소수 그대로. 작은 것(Integer, Byte, Single, Error)은 T_MISC의 윗자리에 종류를 적고, 여덟 바이트가 다 필요한 것(Date, Currency 따위)은 작은 물건에 담는다.
#define NOTHING MK(T_MISC, 5)
#define MISSING MK(T_MISC, 6) // 안 준 인자
#define SMALL(vt, x) MK(T_MISC, (u64)(vt) << 32 | (u32)(x))
typedef struct { i32 lo; u32 n; } Bound;
typedef struct { int nd; Ty ty; Bound b[]; } Arr;
static V I2(i32 i) { return SMALL(VT_I2, i); }
static V UI1(u32 i) { return SMALL(VT_UI1, i & 255); }
static V mk_sgl(double d) { float f = (float)d; u32 b; memcpy(&b, &f, 4); return SMALL(VT_R4, b); }
static V mk_err_v(i32 n) { return SMALL(VT_ERR, n); }
static V boxed(int vt, u64 x) { Obj *o = mk(C_BOX, 0); o->h.b = vt; o->u.v = x; return VO(o); }
static V mk_date(double d) { return boxed(VT_DATE, DBL(d)); }
static V mk_cy(int64_t v) { return boxed(VT_CY, (u64)v); }
static V mk_i8(int64_t v) { return boxed(VT_I8, (u64)v); }
static V mk_dec(double d) { return boxed(VT_DEC, DBL(d)); }
static inline int vt(V v) {
  u32 t = TAG(v); if (t < T_MISC) return VT_R8; if (t == T_INT) return VT_I4; if (t == T_STR) return VT_BSTR;
  if (t == T_MISC) { u32 k = (u32)(v >> 32) & 0xffff; if (k) return k; switch ((u32)v) { case 0: case 4: return VT_EMPTY; case 1: return VT_NULL; case 2: case 3: return VT_BOOL; case 5: return VT_OBJ; default: return VT_ERR; } }
  Obj *o = O(v); return o->h.a == C_BOX ? o->h.b : o->h.a == C_VARR ? 0x2000 | ((Arr *)o->u.host.p)->ty.vt : o->h.a == C_REC ? VT_REC : VT_OBJ;
}
#define is_arr(v) (is_obj(v) && O(v)->h.a == C_VARR)
#define ARRP(o) ((Arr *)(o)->u.host.p)
#define raw8(x) ((int64_t)O(x)->u.v)
static inline double boxd(V v) { Obj *o = O(v); return o->h.b == VT_CY ? (double)(int64_t)o->u.v / 10000 : o->h.b == VT_I8 ? (double)(int64_t)o->u.v : dbl(o->u.v); }

// ---- 오류 ----
// 번호와 설명만 있다. 던질 때는 자바스크립트 실행기의 Try를 그대로 쓴다.
static struct { i32 num; Str *desc, *src; i32 dll; } g_err; // 지금 Err에 든 것
static i32 g_thrown; static Str *g_tdesc, *g_tsrc;
static const struct { int16_t n; const char *s; } ERRTEXT[] = {{3, "Return without GoSub"}, {5, "Invalid procedure call or argument"}, {6, "Overflow"}, {7, "Out of memory"}, {9, "Subscript out of range"}, {10, "This array is fixed or temporarily locked"}, {11, "Division by zero"}, {13, "Type mismatch"}, {14, "Out of string space"}, {17, "Can't perform requested operation"}, {18, "User interrupt occurred"}, {20, "Resume without error"}, {28, "Out of stack space"}, {35, "Sub or Function not defined"}, {48, "Error in loading DLL"}, {49, "Bad DLL calling convention"}, {51, "Internal error"}, {52, "Bad file name or number"}, {53, "File not found"}, {54, "Bad file mode"}, {55, "File already open"}, {57, "Device I/O error"}, {58, "File already exists"}, {59, "Bad record length"}, {61, "Disk full"}, {62, "Input past end of file"}, {63, "Bad record number"}, {67, "Too many files"}, {68, "Device unavailable"}, {70, "Permission denied"}, {71, "Disk not ready"}, {74, "Can't rename with different drive"}, {75, "Path/File access error"}, {76, "Path not found"}, {91, "Object variable or With block variable not set"}, {92, "For loop not initialized"}, {93, "Invalid pattern string"}, {94, "Invalid use of Null"}, {380, "Invalid property value"}, {424, "Object required"}, {429, "ActiveX component can't create object"}, {430, "Class does not support Automation or does not support expected interface"}, {438, "Object doesn't support this property or method"}, {440, "Automation error"}, {445, "Object doesn't support this action"}, {446, "Object doesn't support named arguments"}, {448, "Named argument not found"}, {449, "Argument not optional"}, {450, "Wrong number of arguments or invalid property assignment"}, {451, "Property let procedure not defined and property get procedure did not return an object"}, {453, "Can't find DLL entry point"}, {457, "This key is already associated with an element of this collection"}, {458, "Variable uses an Automation type not supported in Visual Basic"}, {462, "The remote server machine does not exist or is unavailable"}, {481, "Invalid picture"}, {1004, "Application-defined or object-defined error"}};
static int g_ko = 1; // 날짜와 오류 글을 적는 법이 한국어 윈도우인가
static const struct { int16_t n; const u16 *s; } ERRKO[] = {{5, u"프로시저 호출 또는 인수가 잘못되었습니다."}, {6, u"오버플로"}, {7, u"메모리가 부족합니다."}, {9, u"아래 첨자 사용이 잘못되었습니다."}, {11, u"0으로 나누었습니다."}, {13, u"형식이 일치하지 않습니다."}, {28, u"스택 공간이 부족합니다."}, {35, u"Sub 또는 Function이 정의되지 않았습니다."}, {52, u"파일 이름 또는 번호가 잘못되었습니다."}, {53, u"파일을 찾을 수 없습니다."}, {55, u"파일이 이미 열려 있습니다."}, {70, u"사용 권한이 없습니다."}, {76, u"경로를 찾을 수 없습니다."}, {91, u"개체 변수 또는 With 블록 변수가 설정되어 있지 않습니다."}, {94, u"Null 사용이 잘못되었습니다."}, {424, u"개체가 필요합니다."}, {429, u"ActiveX 구성 요소는 개체를 만들 수 없습니다."}, {438, u"개체가 이 속성 또는 메서드를 지원하지 않습니다."}, {449, u"인수는 선택 사항이 아닙니다."}};
static Str *err_text(i32 n) {
  if (g_ko) for (int i = 0; i < LEN(ERRKO); i++) if (ERRKO[i].n == n) { u32 k = 0; while (ERRKO[i].s[k]) k++; return str16(ERRKO[i].s, k); }
  for (int i = 0; i < LEN(ERRTEXT); i++) if (ERRTEXT[i].n == n) return str8(ERRTEXT[i].s); return str8("Application-defined or object-defined error"); }
static NORETURN void verr_x(int num, Str *desc, Str *src) { g_thrown = num; g_tdesc = desc; g_tsrc = src; toss(EMPTY); }
static NORETURN void verr(int num) { verr_x(num, err_text(num), 0); }
static NORETURN void verr_s(int num, Str *s) { verr_x(num, s, 0); }
static NORETURN void verr_f(int num, const char *f, Str *s) { char b[200]; snprintf(b, 200, f, name_of(s)); verr_x(num, str8(b), 0); }
/// 잡은 것이 무엇이었나. 윈도우의 물건이 던진 것은 오류 물건이라 번호를 꺼내 쓴다
static void caught(void) {
  if (g_exc == EMPTY) return; V e = g_exc; g_thrown = 440; g_tdesc = a_empty; g_tsrc = 0;
  if (is_obj(e) && O(e)->h.a == C_ERROR) { Prop *p = pfind(O(e), A("number")), *m = pfind(O(e), a_message); i32 n = p && is_int(p->v) ? (i32)p->v : 0; if ((n & 0xffff0000) == (i32)0x800a0000) n &= 0xffff; if (!n) n = strstr(name_of(m ? S(m->v) : a_empty), "stack") ? 28 : 13; g_thrown = n; g_tdesc = m ? S(m->v) : a_empty; }
}

// ---- 값 바꾸기 ----
static V plain(V v); // 물건이면 이름 없이 불렀을 때의 값(run.h)
typedef struct { int y, mo, d, h, mi, s, wd; } Dt; // mo는 1부터, wd는 일요일이 1
static void dt_of(double v, Dt *o) {
  double d = trunc(v), f = fabs(v - d); i32 s = (i32)floor(f * 86400 + .5); if (s >= 86400) s -= 86400, d++; // 0보다 작은 날짜도 시각은 앞으로 센다
  Tm t; split_t((d - 25569) * DAY, &t); o->y = (int)t.y; o->mo = t.mo + 1; o->d = t.d; o->wd = t.wd + 1; o->h = s / 3600; o->mi = s / 60 % 60; o->s = s % 60;
}
static double join_day(double y, double m, double d) { double x = days(y + fl(m - 1, 12), (int)md(m - 1, 12)) + d - 1 + 25569; return x; }
static double with_time(double day, double frac) { return day < 0 ? day - frac : day + frac; }
static void check_day(double d) { if (d < -657434 || d >= 2958466) verr(5); }
static u16 low(u32 c) { return c - 'A' < 26u ? c + 32 : c > 127 ? to_lower(c) : c; }
static int ieq(const u16 *s, u32 n, const char *t) { u32 i = 0; for (; i < n && t[i]; i++) if (low(s[i]) != (u8)t[i]) return 0; return i == n && !t[i]; }
static const char *const MON[] = {"january", "february", "march", "april", "may", "june", "july", "august", "september", "october", "november", "december"}, *const WDN[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
/// 글로 적힌 날짜. 2024-01-31, 1/31/2024, 31 Jan 2024, 오후 3:05, 3:05:10 PM 따위
static double date_text(const u16 *s, u32 n, int *ok) {
  int num[3], nn = 0, mon = 0, tm[3] = {0}, tn = 0, ap = 0, first4 = 0, dot = 0, mpos = 0; u32 i = 0; *ok = 0;
  while (i < n) {
    u32 c = s[i]; if (c <= ' ' || c == ',' || c == 0xa0) { i++; continue; }
    if (digit(c)) {
      u32 j = i, v = 0; while (j < n && digit(s[j]) && v < 100000) v = v * 10 + s[j++] - '0'; int len = j - i; if (len > 4) return 0; u32 k = j; while (k < n && s[k] == ' ') k++;
      if (k < n && s[k] == ':' && !tn) { tm[tn++] = v; i = k + 1; while (tn < 3) { while (i < n && s[i] == ' ') i++; if (i >= n || !digit(s[i])) return 0; for (v = 0; i < n && digit(s[i]) && v < 1000;) v = v * 10 + s[i++] - '0'; tm[tn++] = v; if (v > 59) return 0; k = i; while (k < n && s[k] == ' ') k++; if (k < n && s[k] == ':' && tn < 3) { i = k + 1; continue; } break; } continue; }
      if (k < n && !tn && ((low(s[k]) == 'a' || low(s[k]) == 'p') && k + 1 < n && low(s[k + 1]) == 'm')) { tm[0] = v; tn = 1; i = k; continue; }
      if (nn == 3) return 0; if (!nn && len >= 3) first4 = 1; num[nn++] = v; i = j; while (i < n && s[i] == ' ') i++; if (i < n && (s[i] == '/' || s[i] == '-' || (s[i] == '.' && ++dot))) i++; else if (i < n && (s[i] == 0xb144 || s[i] == 0xc6d4 || s[i] == 0xc77c)) { if (s[i] == 0xb144) first4 = 1; i++; } continue;
    }
    if (low(c) == 't' && i + 1 < n && digit(s[i + 1]) && nn == 3) { i++; continue; } // 2024-01-31T10:00
    if (letter(c)) {
      u32 j = i; while (j < n && letter(s[j])) j++; u32 k = j - i; if ((k == 2 && (ieq(s + i, k, "am") || ieq(s + i, k, "pm"))) || (k == 1 && tn && (low(c) == 'a' || low(c) == 'p'))) { if (ap) return 0; ap = low(c) == 'a' ? 1 : 2; i = j; continue; }
      if (k == 2 && c == 0xc624 && (s[i + 1] == 0xc804 || s[i + 1] == 0xd6c4)) { ap = s[i + 1] == 0xc804 ? 1 : 2; i = j; continue; }
      int hit = 0; for (int m = 0; m < 12; m++) if ((k == 3 && !memcmp((char[]){low(s[i]), low(s[i + 1]), low(s[i + 2])}, MON[m], 3)) || ieq(s + i, k, MON[m])) hit = m + 1; if (hit) { if (mon) return 0; mon = hit; mpos = nn; i = j; if (i < n && (s[i] == '-' || s[i] == '/' || s[i] == '.')) i++; continue; }
      for (int m = 0; m < 7; m++) if (k >= 3 && low(s[i]) == low(WDN[m][0]) && low(s[i + 1]) == (u8)WDN[m][1] && low(s[i + 2]) == (u8)WDN[m][2]) hit = 1; if (!hit) return 0; i = j; continue;
    }
    return 0;
  }
  double d = 0; if (!nn && !tn) return 0; if (dot == 1 && !tn) return 0;
  if (nn || mon) {
    int y, m, dd; Dt now; dt_of((now_ms() + g_tz * 60000) / DAY + 25569, &now); int yy = -1;
    if (mon) { m = mon; if (!nn) return 0; if (nn == 1) { if (num[0] > 31) { y = num[0]; yy = y; dd = 1; } else dd = num[0], y = now.y; } else if (nn == 2) { if (num[0] > 31 || first4) y = num[0], dd = num[1]; else dd = num[0], y = num[1]; yy = y; } else return 0; (void)mpos; }
    else if (nn == 1) return 0;
    else if (nn == 2) { y = now.y; if (num[1] > 31) { m = num[0]; y = num[1]; dd = 1; } else if (first4 || num[0] > 31) { y = num[0]; m = num[1]; dd = 1; } else if (num[0] > 12) dd = num[0], m = num[1]; else m = num[0], dd = num[1]; }
    else { if (first4 || num[0] > 31 || (g_ko && num[2] <= 31)) y = num[0], m = num[1], dd = num[2]; else if (num[0] > 12) dd = num[0], m = num[1], y = num[2]; else m = num[0], dd = num[1], y = num[2]; yy = y; }
    if (y < 30) y += 2000; else if (y < 100) y += 1900; (void)yy;
    if (m < 1 || m > 12 || dd < 1 || y < 100 || y > 9999) return 0; double len = join_day(y, m + 1, 1) - join_day(y, m, 1); if (dd > len) return 0; d = join_day(y, m, dd);
  }
  if (tn) { if (ap && (tm[0] > 12 || (!tm[0] && ap == 2))) { if (tm[0] > 12 && ap == 1) return 0; } else if (ap) tm[0] = tm[0] % 12 + (ap == 2 ? 12 : 0); if (tm[0] > 23) return 0; d = with_time(d, (tm[0] * 3600 + tm[1] * 60 + tm[2]) / 86400.0); } else if (ap) return 0;
  *ok = 1; return d;
}
/// 수를 글로. Double은 열다섯 자리, Single은 일곱 자리
static Str *num_text(double x, int prec) {
  if (x != x) return str8("-1.#IND"); if (fabs(x) == INFINITY) return str8(x < 0 ? "-1.#INF" : "1.#INF"); if (!x) return str8("0");
  Dec d; dec_of(fabs(x), &d); dec_round(&d, prec); while (d.n > 1 && d.d[d.n - 1] == '0') d.n--; char b[64]; int k = 0, e = d.e - 1; if (x < 0) b[k++] = '-';
  if (e >= prec || (e < 0 && d.n - e - 1 > prec)) { b[k++] = d.d[0]; if (d.n > 1) { b[k++] = '.'; memcpy(b + k, d.d + 1, d.n - 1); k += d.n - 1; } snprintf(b + k, 10, "E%c%02d", e < 0 ? '-' : '+', abs(e)); return str8(b); }
  if (e < 0) { b[k++] = '0'; b[k++] = '.'; for (int i = -1; i > e; i--) b[k++] = '0'; memcpy(b + k, d.d, d.n); k += d.n; } else for (int i = 0; i < d.n || i <= e; i++) { if (i == e + 1) b[k++] = '.'; b[k++] = i < d.n ? d.d[i] : '0'; }
  b[k] = 0; return str8(b);
}
static Str *cy_text(int64_t v) { char b[40]; u64 a = v < 0 ? -(u64)v : v; int k = snprintf(b, 40, "%s%llu", v < 0 ? "-" : "", (unsigned long long)(a / 10000)); if (a % 10000) { k += snprintf(b + k, 10, ".%04d", (int)(a % 10000)); while (b[k - 1] == '0') b[--k] = 0; } return str8(b); }
static Str *time_text(const Dt *t) { char b[40]; int h = t->h % 12 ? t->h % 12 : 12; if (g_ko) { static const u16 w[2][4] = {u"오전 ", u"오후 "}; snprintf(b, 40, "%d:%02d:%02d", h, t->mi, t->s); return cat(str16(w[t->h >= 12], 3), str8(b)); } snprintf(b, 40, "%d:%02d:%02d %s", h, t->mi, t->s, t->h < 12 ? "AM" : "PM"); return str8(b); }
static Str *day_text(const Dt *t) { char b[40]; if (g_ko) snprintf(b, 40, "%04d-%02d-%02d", t->y, t->mo, t->d); else snprintf(b, 40, "%d/%d/%04d", t->mo, t->d, t->y); return str8(b); }
static Str *date_str(double v) { Dt t; dt_of(v, &t); int none = !trunc(v), time = t.h || t.mi || t.s; if (none) return time_text(&t); return time ? cat(cat(day_text(&t), str8(" ")), time_text(&t)) : day_text(&t); }
static Str *cs(V v) { // CStr
  switch (vt(v)) {
    case VT_BSTR: return S(v); case VT_EMPTY: return a_empty; case VT_NULL: verr(94); case VT_BOOL: return str8(v == TRUE_ ? "True" : "False");
    case VT_I2: case VT_I4: case VT_UI1: { char b[20]; snprintf(b, 20, "%d", (i32)v); return str8(b); } case VT_R8: return num_text(num_of(v), 15);
    case VT_R4: { u32 x = (u32)v; float f; memcpy(&f, &x, 4); return num_text(f, 7); } case VT_DATE: return date_str(boxd(v)); case VT_CY: return cy_text(raw8(v)); case VT_DEC: return num_text(boxd(v), 15);
    case VT_I8: { char b[30]; snprintf(b, 30, "%lld", (long long)raw8(v)); return str8(b); } case VT_ERR: if (v == MISSING) verr(13); { char b[30]; snprintf(b, 30, "Error %d", (i32)v); return str8(b); }
    case VT_OBJ: if (v == NOTHING) verr(91); return cs(plain(v));
    case 0x2000 | VT_UI1: { Obj *o = O(v); Str *s = str_new(o->len / 2); for (u32 i = 0; i < s->len; i++) s->s[i] = (o->el[i * 2] & 255) | (o->el[i * 2 + 1] & 255) << 8; return s; } // 바이트 배열은 두 바이트씩 한 글자
  }
  verr(13);
}
/// 글자를 수로. 앞뒤 빈칸, 천 단위 쉼표, &H까지 받고 나머지가 있으면 실패다
static int str_num(Str *s, double *out) {
  u16 *p = chars(s); u32 i = 0, n = s->len; char b[420]; u32 k = 0; int neg = 0, dig = 0, par = 0; while (i < n && (p[i] <= ' ' || p[i] == 0xa0)) i++; while (n > i && (p[n - 1] <= ' ' || p[n - 1] == 0xa0)) n--; if (i == n) return 0;
  if (p[i] == '(' && p[n - 1] == ')') par = 1, i++, n--; if (i < n && (p[i] == '-' || p[i] == '+')) neg = p[i++] == '-'; else if (n > i + 1 && (p[n - 1] == '-' || p[n - 1] == '+')) neg = p[--n] == '-'; while (i < n && p[i] == ' ') i++; if (i < n && (p[i] == '$' || p[i] == 0x20a9)) i++;
  if (i + 2 < n && p[i] == '&' && (low(p[i + 1]) == 'h' || low(p[i + 1]) == 'o')) { int hx = low(p[i + 1]) == 'h'; u64 v = 0; for (i += 2; i < n; i++) { int h = hexv(p[i]); if (p[i] == '&' && i == n - 1) break; if (h < 0 || (!hx && h > 7)) return 0; v = v * (hx ? 16 : 8) + h; } *out = v <= 0xffff ? (int16_t)v : (i32)v; if (neg) *out = -*out; return 1; }
  for (; i < n && k < 400; i++) { u32 c = p[i]; if (digit(c)) dig = 1, b[k++] = c; else if (c == '.') b[k++] = c; else if (c == ',' && dig) continue; else if ((low(c) == 'e' || low(c) == 'd') && dig && i + 1 < n) { b[k++] = 'e'; if (p[i + 1] == '+' || p[i + 1] == '-') b[k++] = p[++i]; if (i + 1 >= n || !digit(p[i + 1])) return 0; } else return 0; }
  b[k] = 0; if (!dig) return 0; char *e; *out = strtod(b, &e); if (*e) return 0; if (neg != par) *out = -*out; return 1;
}
static double cd(V v) { // CDbl
  switch (vt(v)) {
    case VT_R8: return num_of(v); case VT_I4: case VT_I2: case VT_UI1: return (i32)v; case VT_EMPTY: return 0; case VT_BOOL: return v == TRUE_ ? -1 : 0; case VT_NULL: verr(94);
    case VT_R4: { u32 x = (u32)v; float f; memcpy(&f, &x, 4); return f; } case VT_DATE: case VT_CY: case VT_I8: case VT_DEC: return boxd(v); case VT_BSTR: { double d; if (!str_num(S(v), &d)) verr(13); return d; }
    case VT_OBJ: if (v == NOTHING) verr(91); return cd(plain(v)); case VT_ERR: verr(13);
  }
  verr(13);
}
static double even(double d) { double f = floor(d), r = d - f; return r > .5 || (r == .5 && fmod(f, 2)) ? f + 1 : f; } // 딱 가운데면 짝수로
static i32 cl(V v) { if (is_int(v) || vt(v) == VT_I2 || vt(v) == VT_UI1) return (i32)v; double d = even(cd(v)); if (!(d >= -2147483648.0 && d <= 2147483647.0)) verr(6); return (i32)d; }
static int cb(V v) { if (v == TRUE_) return 1; if (v == FALSE_) return 0; if (is_str(v)) { u16 *p = chars(S(v)); u32 n = S(v)->len; if (ieq(p, n, "true") || ieq(p, n, "#true#")) return 1; if (ieq(p, n, "false") || ieq(p, n, "#false#")) return 0; } return cd(v) != 0; }
static V cdate(V v) { if (vt(v) == VT_DATE) return v; if (is_str(v)) { int ok; double d = date_text(chars(S(v)), S(v)->len, &ok); if (ok) return mk_date(d); if (!str_num(S(v), &d)) verr(13); check_day(d); return mk_date(d); } double d = cd(v); if (d < -657434 || d >= 2958466) verr(6); return mk_date(d); }
static V ccur(V v) { if (vt(v) == VT_CY) return v; if (vt(v) == VT_I8) { int64_t x = raw8(v); return mk_cy(x * 10000); } double d = cd(v) * 10000; double r = even(d); Dec q; if (fabs(d) < 9e14) { dec_of(fabs(d), &q); dec_round(&q, q.e > 0 ? q.e + 3 : 3); } if (!(fabs(r) < 9.2233720368547758e18)) verr(6); return mk_cy((int64_t)r); }
static V cint8(V v) { if (vt(v) == VT_I8) return v; double d = even(cd(v)); if (!(d >= -9.2233720368547758e18 && d < 9.2233720368547758e18)) verr(6); return mk_i8((int64_t)d); }
static V fit(int t, double d) { switch (t) { case VT_UI1: if (!(d >= 0 && d <= 255)) verr(6); return UI1((u32)d); case VT_I2: if (!(d >= -32768 && d <= 32767)) verr(6); return I2((i32)d); case VT_I4: if (!(d >= -2147483648.0 && d <= 2147483647.0)) verr(6); return INT((i32)d); } return DBL(d); }
static V csng(double d) { if (fabs(d) > 3.4028235677973366e38) verr(6); return mk_sgl(d); }
// 정수끼리는 거의 모든 반복문이 지나는 길이라 실수를 거치지 않고 끝낸다. 넘치거나 0으로 나누면 아래의 느린 길이 판단한다
static inline int small_rank(V v) { int t = vt(v); return t == VT_I4 ? 3 : t == VT_I2 ? 2 : t == VT_UI1 ? 1 : 0; }
static inline int small_fit(int m, int64_t r, V *o) { if (m == 3) { if (r != (i32)r) return 0; *o = INT((i32)r); } else if (m == 2) { if (r != (int16_t)r) return 0; *o = I2((i32)r); } else { if (r != (u8)r) return 0; *o = UI1((u32)r); } return 1; }
static V to_vt(V v, int t) {
  if (vt(v) == t) return v; if (vt(v) == VT_ERR && v != MISSING && t != VT_BSTR) v = INT((i32)v); // CInt(CVErr(5))는 5
  if (small_rank(v)) { V o; if (t == VT_I4) return INT((i32)v); if ((t == VT_I2 || t == VT_UI1) && small_fit(t == VT_I2 ? 2 : 1, (i32)v, &o)) return o; }
  switch (t) {
    case VT_UI1: case VT_I2: case VT_I4: return fit(t, even(cd(v))); case VT_R4: return csng(cd(v)); case VT_R8: return DBL(cd(v)); case VT_CY: return ccur(v); case VT_DATE: return cdate(v); case VT_BSTR: return VS(cs(v)); case VT_BOOL: return BOOL(cb(v)); case VT_I8: return cint8(v); case VT_DEC: return mk_dec(cd(v));
  }
  return v;
}
// ---- 배열과 묶음 ----
static V fresh_v(Ty *ty); // 그 종류의 처음 값(run.h)
static Obj *varr(Ty *ty, int nd, Bound *b) {
  u64 n = nd ? 1 : 0; for (int i = 0; i < nd; i++) n *= b[i].n; if (n > 60000000) verr(7);
  Obj *o = mk(C_VARR, 0); Arr *a = more(sizeof *a + nd * sizeof *b); a->nd = nd; a->ty = *ty; a->ty.arr = 0; a->ty.dims = 0; memcpy(a->b, b, nd * sizeof *b); o->u.host.p = a; o->el = more(n * 8 + 8); o->ecap = o->len = (u32)n;
  if (n) { V z = fresh_v(&a->ty); int deep = is_obj(z); for (u32 i = 0; i < n; i++) o->el[i] = deep && i ? fresh_v(&a->ty) : z; } return o;
}
static V copy_v(V v) { // 배열과 묶음은 값이라 넣을 때 통째로 베낀다
  if (!is_obj(v)) return v; Obj *o = O(v); if (o->h.a != C_VARR && o->h.a != C_REC) return v;
  Obj *r = mk(o->h.a, 0); if (o->h.a == C_VARR) { size_t z = sizeof(Arr) + ARRP(o)->nd * sizeof(Bound); r->u.host.p = more(z); memcpy(r->u.host.p, ARRP(o), z); } else r->u.host.p = o->u.host.p;
  r->el = more(o->len * 8 + 8); r->ecap = r->len = o->len; for (u32 i = 0; i < o->len; i++) r->el[i] = is_obj(o->el[i]) ? copy_v(o->el[i]) : o->el[i]; return r ? VO(r) : v;
}
static V flat(int t, u32 n, i32 lo) { Ty ty = {0}; ty.vt = t; Bound b = {lo, n}; return VO(varr(&ty, 1, &b)); }
static V from_u8(const u8 *p, u32 n) { V v = flat(VT_UI1, n, 0); for (u32 i = 0; i < n; i++) O(v)->el[i] = UI1(p[i]); return v; }

// ---- 셈 ----
static NORETURN void mism(void) { verr(13); }
static inline int isnum(int t) { return t <= VT_R8 || t == VT_CY || t == VT_DATE || t == VT_BOOL || t == VT_UI1 || t == VT_I8 || t == VT_DEC; }
static int rank(int t) { switch (t) { case VT_UI1: return 1; case VT_EMPTY: case VT_BOOL: case VT_I2: return 2; case VT_I4: return 3; case VT_I8: return 4; case VT_R4: return 5; case VT_R8: case VT_BSTR: return 6; case VT_CY: return 7; case VT_DEC: return 8; case VT_DATE: return 9; } mism(); }
static V real(double d) { if (d - d) verr(6); return DBL(d); }
/// 정수 셈이 넘치면, 종류가 적힌 변수끼리는 오류고 Variant가 끼면 더 큰 종류로 간다
static V whole(int t, double d, int var) { if (t == VT_UI1 && !(d >= 0 && d <= 255)) { if (!var) verr(6); t = VT_I2; } if (t == VT_I2 && !(d >= -32768 && d <= 32767)) { if (!var) verr(6); t = VT_I4; } if (t == VT_I4 && !(d >= -2147483648.0 && d <= 2147483647.0)) { if (!var) verr(6); return DBL(d); } return fit(t, d); }
static V unobj(V v) { return vt(v) == VT_OBJ ? (v == NOTHING ? (verr(91), v) : plain(v)) : v; }
static V arith(int op, V a, V b, int var) {
  int ka = small_rank(a), kb = small_rank(b); if (ka && kb && op != O_CAT && op != O_DIV && op != O_POW) {
    int64_t r; i32 x = (i32)a, y = (i32)b; V o; int m = ka > kb ? ka : kb; if (op <= O_MUL) { r = op == O_ADD ? (int64_t)x + y : op == O_SUB ? (int64_t)x - y : (int64_t)x * y; if (small_fit(m, r, &o)) return o; if (m == 3) { if (!var) verr(6); return DBL((double)r); } }
    else if ((op == O_IDIV || op == O_MOD) && y && y != -1) { if (small_fit(m, op == O_IDIV ? x / y : x % y, &o)) return o; }
  }
  a = unobj(a); b = unobj(b); int s = vt(a), t = vt(b); if (op == O_CAT && (s == VT_NULL) != (t == VT_NULL)) return VS(s == VT_NULL ? cs(b) : cs(a)); if (s == VT_NULL || t == VT_NULL) return NUL;
  if (op == O_CAT) return VS(cat(cs(a), cs(b))); if (op == O_ADD && ((s == VT_BSTR && (t == VT_BSTR || t == VT_EMPTY)) || (t == VT_BSTR && s == VT_EMPTY))) return VS(cat(cs(a), cs(b)));
  int p = rank(s), q = rank(t), m = p > q ? p : q; double x = cd(a), y = cd(b);
  switch (op) {
    case O_ADD: case O_SUB: case O_MUL: {
      double r = op == O_ADD ? x + y : op == O_SUB ? x - y : x * y;
      if (m <= 3) return whole(m == 1 ? VT_UI1 : m == 2 ? VT_I2 : VT_I4, r, var);
      if (m == 4) { int64_t u = raw8(cint8(a)), v = raw8(cint8(b)), z; if (op == O_ADD ? __builtin_add_overflow(u, v, &z) : op == O_SUB ? __builtin_sub_overflow(u, v, &z) : 0) verr(6); if (op == O_MUL) { if (fabs(r) > 9.2e18) verr(6); z = (int64_t)((u64)u * (u64)v); } return mk_i8(z); }
      if (m == 9) { if (op == O_MUL || (op == O_SUB && p == 9 && q == 9)) return real(r); if (op == O_SUB && q == 9 && p != 9) return real(r); check_day(r); return mk_date(r); }
      if (m == 8) return mk_dec(r);
      if (m == 7) { if (op == O_MUL) { if (p == 6 || q == 6 || p == 5 || q == 5) return real(r); return ccur(DBL(r)); } return mk_cy(raw8(ccur(a)) + (op == O_ADD ? 1 : -1) * raw8(ccur(b))); }
      if (m == 5 && (p <= 2 || p == 5) && (q <= 2 || q == 5)) { if (var && fabs(r) > 3.4e38) return real(r); return csng(r); } return real(r);
    }
    case O_DIV: if (!y) verr(x ? 11 : 6); if (m == 8) return mk_dec(x / y); if (m == 5 && (p <= 2 || p == 5) && (q <= 2 || q == 5)) return csng(x / y); return real(x / y);
    case O_IDIV: case O_MOD: { x = even(x); y = even(y); if (!y) verr(11); if (m == 4 || (p == 4 || q == 4)) { int64_t u = raw8(cint8(a)), v = raw8(cint8(b)); return mk_i8(op == O_IDIV ? u / v : v == -1 ? 0 : u % v); }
      if (fabs(x) > 2147483648.0 || fabs(y) > 2147483648.0) verr(6); double r = op == O_IDIV ? trunc(x / y) : fmod(x, y) + 0.0; return fit(m == 1 ? VT_UI1 : m == 2 ? VT_I2 : VT_I4, r); }
    case O_POW: if (x < 0 && y != trunc(y)) verr(5); if (!x && y < 0) verr(5); return real(pow(x, y));
  }
  mism();
}
static int text_cmp(Str *a, Str *b, int text) {
  if (!text) return str_cmp(a, b); u16 *p = chars(a), *q = chars(b); for (u32 i = 0; i < a->len && i < b->len; i++) { int x = low(p[i]), y = low(q[i]); if (x != y) { // 글자로 견줄 때는 사전 차례다: 기호, 숫자, 글자
      int kx = x < 128 ? (letter(x) && x != '_' ? 2 : digit(x) ? 1 : 0) : 3, ky = y < 128 ? (letter(y) && y != '_' ? 2 : digit(y) ? 1 : 0) : 3; return kx != ky ? (kx < ky ? -1 : 1) : x < y ? -1 : 1; } } return a->len < b->len ? -1 : a->len > b->len;
}
/// -1, 0, 1. 2면 Null이 끼었다. va, vb: 그쪽의 종류가 Variant인가
static int compare(V a, V b, int va, int vb, int text) {
  if (small_rank(a) && small_rank(b)) return (i32)a < (i32)b ? -1 : (i32)a > (i32)b; a = unobj(a); b = unobj(b); int s = vt(a), t = vt(b);
  if (s == VT_NULL || t == VT_NULL) return 2; if (s == VT_ERR || t == VT_ERR) { if (s == t) return (i32)a < (i32)b ? -1 : (i32)a > (i32)b; mism(); } if (s >= 0x2000 && s != (0x2000 | VT_UI1)) mism(); if (t >= 0x2000 && t != (0x2000 | VT_UI1)) mism();
  int ss = s == VT_BSTR || s >= 0x2000, ts = t == VT_BSTR || t >= 0x2000; if ((ss && ts) || (ss && t == VT_EMPTY) || (ts && s == VT_EMPTY)) return text_cmp(cs(a), cs(b), text);
  if (ss != ts && va && vb) return ss ? 1 : -1; // Variant끼리면 수가 글자보다 늘 작다
  if (ss && t == VT_DATE) a = cdate(a); if (ts && s == VT_DATE) b = cdate(b); if (ss && t == VT_BOOL && !va) return text_cmp(cs(a), cs(b), text); if (ts && s == VT_BOOL && !vb) return text_cmp(cs(a), cs(b), text);
  if (s == VT_I8 && t == VT_I8) return raw8(a) < raw8(b) ? -1 : raw8(a) > raw8(b); double x = cd(a), y = cd(b); if (s == VT_R4 && t == VT_R8) y = (float)y; else if (t == VT_R4 && s == VT_R8) x = (float)x; return x < y ? -1 : x > y;
}
static V logic(int op, V a, V b) {
  a = unobj(a); b = unobj(b); int s = vt(a), t = vt(b); if (s == VT_NULL || t == VT_NULL) { V k = s == VT_NULL ? b : a; if (s != t) { int z = vt(k) != VT_BSTR ? cd(k) != 0 : cb(k); if (op == O_AND && !z) return vt(k) == VT_BOOL ? FALSE_ : k; if (op == O_OR && z) return k; if (op == O_IMP && ((s == VT_NULL && z) || (t == VT_NULL && !z))) return s == VT_NULL ? k : TRUE_; } return NUL; }
  if (s == VT_I8 || t == VT_I8) { int64_t x = raw8(cint8(a)), y = raw8(cint8(b)); return mk_i8(op == O_AND ? x & y : op == O_OR ? x | y : op == O_XOR ? x ^ y : op == O_EQV ? ~(x ^ y) : ~x | y); }
  int bo = s == VT_BOOL && t == VT_BOOL; i32 x, y; if (s == VT_BSTR && t == VT_BOOL) x = -cb(a), bo = 1; else x = cl(a); if (t == VT_BSTR && s == VT_BOOL) y = -cb(b), bo = 1; else y = cl(b);
  i32 r = op == O_AND ? x & y : op == O_OR ? x | y : op == O_XOR ? x ^ y : op == O_EQV ? ~(x ^ y) : ~x | y; if (bo) return BOOL(r);
  int p = rank(s), q = rank(t), m = p > q ? p : q; return m == 1 ? UI1(r) : m == 2 ? I2((int16_t)r) : INT(r);
}
static V negate(V a, int var) { a = unobj(a); int t = vt(a); if (t == VT_NULL) return NUL; double d = cd(a); switch (t) { case VT_UI1: case VT_EMPTY: case VT_BOOL: case VT_I2: return whole(VT_I2, -d, var); case VT_I4: return whole(VT_I4, -d, var); case VT_I8: return mk_i8(-raw8(a)); case VT_CY: return mk_cy(-raw8(a)); case VT_DEC: return mk_dec(-d); case VT_R4: return mk_sgl(-d); case VT_DATE: return mk_date(-d); } return DBL(-d); }
static V invert(V a) { a = unobj(a); int t = vt(a); if (t == VT_NULL) return NUL; if (t == VT_BOOL) return BOOL(a == FALSE_); if (t == VT_I8) return mk_i8(~raw8(a)); i32 x = ~cl(a); return t == VT_UI1 ? UI1(x) : t == VT_I2 || t == VT_EMPTY ? I2(x) : INT(x); }
static int like_(const u16 *s, u32 n, const u16 *p, u32 m, int text) {
  #define LC(c) (text ? low(c) : (c))
  while (m) {
    u32 c = *p; if (c == '*') { while (m && *p == '*') p++, m--; if (!m) return 1; for (u32 i = 0; i <= n; i++) if (like_(s + i, n - i, p, m, text)) return 1; return 0; }
    if (!n) { if (c == '[' && m > 1 && p[1] == ']') { p += 2; m -= 2; continue; } return 0; } // []는 빈 글자다
    if (c == '[') { u32 j = 1; while (j < m && p[j] != ']') j++; if (j >= m) verr(93); if (j == 1) { p += 2; m -= 2; continue; } u32 k = 1; int no = p[1] == '!' && j > 2, hit = 0; k += no; for (; k < j; k++) { if (k + 2 < j && p[k + 1] == '-') { if (LC(p[k]) > LC(p[k + 2])) verr(93); if (LC(*s) >= LC(p[k]) && LC(*s) <= LC(p[k + 2])) hit = 1; k += 2; } else if (LC(*s) == LC(p[k])) hit = 1; } if (hit == no) return 0; s++; n--; p += j + 1; m -= j + 1; continue; }
    if (c == '#' ? !digit(*s) : c != '?' && LC(c) != LC(*s)) return 0; s++; n--; p++; m--;
  }
  return !n;
}
