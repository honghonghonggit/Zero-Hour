// 날짜. 1970년부터의 밀리초 하나로 담고 셈은 15.9.1절의 식을 따른다.
#define DAY 86400000.0
static double g_tz = 540; // 세계 표준시와의 차이(분). 여름 시간은 다루지 않는다
static double now_ms(void);
static double fl(double a, double b) { return floor(a / b); }
static double md(double a, double b) { double r = fmod(a, b); return r < 0 ? r + b : r; }
static double days(double y, int m) { // y년 m월(0부터) 1일까지의 날수
  static const u16 before[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  int leap = !md(y, 4) && (md(y, 100) || !md(y, 400));
  return 365 * (y - 1970) + fl(y - 1969, 4) - fl(y - 1901, 100) + fl(y - 1601, 400) + before[m] + (leap && m > 1);
}
typedef struct { double y; int mo, d, h, mi, s, ms, wd; } Tm;
static void split_t(double t, Tm *o) {
  double d = fl(t, DAY), r = t - d * DAY, y = floor(d / 365.2425) + 1970;
  while (days(y, 0) > d) y--; while (days(y + 1, 0) <= d) y++;
  int m = 11; while (days(y, m) > d) m--;
  o->y = y; o->mo = m; o->d = (int)(d - days(y, m)) + 1; o->wd = (int)md(d + 4, 7);
  i32 q = (i32)r; o->ms = q % 1000; q /= 1000; o->s = q % 60; q /= 60; o->mi = q % 60; o->h = q / 60;
}
static double make_day(double y, double m, double d) { if (y - y || m - m || d - d) return NAN; y = trunc(y); m = trunc(m); d = trunc(d); y += fl(m, 12); if (fabs(y) > 400000) return NAN; return days(y, (int)md(m, 12)) + d - 1; }
static double make_time(double h, double m, double s, double ms) { if (h - h || m - m || s - s || ms - ms) return NAN; return trunc(h) * 3600000 + trunc(m) * 60000 + trunc(s) * 1000 + trunc(ms); }
static double clip(double t) { return !(fabs(t) <= 8.64e15) ? NAN : trunc(t) + 0.0; }
static double local(double t) { return t + g_tz * 60000; }
static double utc(double t) { return t - g_tz * 60000; }
static const char WD[] = "SunMonTueWedThuFriSat", MO[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
enum { D_ALL, D_DATE, D_TIME, D_UTC, D_ISO, D_LOC, D_LOCD, D_LOCT };
static V show(double t, int how) {
  Tm x; char b[120], z[20]; if (t != t) return VS(str8(g_old ? "NaN" : "Invalid Date"));
  split_t(how == D_UTC || how == D_ISO ? t : local(t), &x); int y = (int)x.y, ta = abs((int)g_tz); snprintf(z, 20, "%s%c%02d%02d", g_old ? "UTC" : "GMT", g_tz < 0 ? '-' : '+', ta / 60, ta % 60);
  char ys[20]; if (g_old && y <= 0) snprintf(ys, 20, "%d B.C.", 1 - y); else snprintf(ys, 20, y < 0 ? "-%06d" : "%04d", abs(y));
  const char *w = WD + x.wd * 3, *m = MO + x.mo * 3;
  switch (how) {
    case D_ALL: if (g_old) snprintf(b, 120, "%.3s %.3s %d %02d:%02d:%02d %s %s", w, m, x.d, x.h, x.mi, x.s, z, ys); else snprintf(b, 120, "%.3s %.3s %02d %s %02d:%02d:%02d %s", w, m, x.d, ys, x.h, x.mi, x.s, z); break;
    case D_DATE: snprintf(b, 120, g_old ? "%.3s %.3s %d %s" : "%.3s %.3s %02d %s", w, m, x.d, ys); break;
    case D_TIME: snprintf(b, 120, "%02d:%02d:%02d %s", x.h, x.mi, x.s, z); break;
    case D_UTC: snprintf(b, 120, g_old ? "%.3s, %d %.3s %s %02d:%02d:%02d UTC" : "%.3s, %02d %.3s %s %02d:%02d:%02d GMT", w, x.d, m, ys, x.h, x.mi, x.s); break;
    case D_ISO: if (y >= 0 && y <= 9999) snprintf(ys, 20, "%04d", y); else snprintf(ys, 20, "%c%06d", y < 0 ? '-' : '+', abs(y)); snprintf(b, 120, "%s-%02d-%02dT%02d:%02d:%02d.%03dZ", ys, x.mo + 1, x.d, x.h, x.mi, x.s, x.ms); break;
    default: { // 한국어 윈도우의 긴 날짜와 시각
      static const u16 wk[] = {0xc77c, 0xc6d4, 0xd654, 0xc218, 0xbaa9, 0xae08, 0xd1a0}; Buf o = {0};
      if (how != D_LOCT) { snprintf(b, 120, "%d", y); puts8(&o, b); put(&o, 0xb144); snprintf(b, 120, " %d", x.mo + 1); puts8(&o, b); put(&o, 0xc6d4); snprintf(b, 120, " %d", x.d); puts8(&o, b); put(&o, 0xc77c); put(&o, ' '); put(&o, wk[x.wd]); put(&o, 0xc694); put(&o, 0xc77c); }
      if (how == D_LOC) put(&o, ' ');
      if (how != D_LOCD) { put(&o, 0xc624); put(&o, x.h < 12 ? 0xc804 : 0xd6c4); snprintf(b, 120, " %d:%02d:%02d", x.h % 12 ? x.h % 12 : 12, x.mi, x.s); puts8(&o, b); }
      return VS(done(&o)); }
  }
  return VS(str8(b));
}
static int digits(const u16 *p, u32 n, u32 *i, int k, double *v) { *v = 0; while (k--) { if (*i >= n || p[*i] - '0' >= 10u) return 0; *v = *v * 10 + p[(*i)++] - '0'; } return 1; }
static double parse_iso(const u16 *p, u32 n) { // 2027-01-01T19:10:00.000Z
  u32 i = 0; double y, m = 1, d = 1, h = 0, mi = 0, s = 0, ms = 0, off = 0; int sg = 0, time = 0, z = 0;
#define NEXT(c) (i < n && p[i] == (c) && ++i)
  if (i < n && (p[i] == '+' || p[i] == '-')) { sg = p[i++] == '-' ? -1 : 1; if (!digits(p, n, &i, 6, &y)) return NAN; if (sg < 0 && !y) return NAN; y *= sg; } else if (!digits(p, n, &i, 4, &y)) return NAN;
  if (NEXT('-')) { if (!digits(p, n, &i, 2, &m)) return NAN; if (NEXT('-') && !digits(p, n, &i, 2, &d)) return NAN; }
  if (NEXT('T')) {
    time = 1; if (!digits(p, n, &i, 2, &h) || !NEXT(':') || !digits(p, n, &i, 2, &mi)) return NAN;
    if (NEXT(':')) { if (!digits(p, n, &i, 2, &s)) return NAN; if (NEXT('.')) { double f = 100; if (i >= n || p[i] - '0' >= 10u) return NAN; for (; i < n && p[i] - '0' < 10u; i++, f /= 10) if (f >= 1) ms += (p[i] - '0') * f; } }
    if (NEXT('Z')) z = 1; else if (i < n && (p[i] == '+' || p[i] == '-')) { int q = p[i++] == '-' ? -1 : 1; double a, b; if (!digits(p, n, &i, 2, &a) || !NEXT(':') || !digits(p, n, &i, 2, &b)) return NAN; z = 1; off = q * (a * 60 + b); }
  }
  if (i != n || m < 1 || m > 12 || d < 1 || d > days(y, (int)m % 12) - days(y, (int)m - 1) + (m == 12 ? 365 + (days(y + 1, 0) - days(y, 0) - 365) : 0) || h > 24 || mi > 59 || s > 59 || (h == 24 && (mi || s || ms))) return NAN;
  double t = make_day(y, m - 1, d) * DAY + make_time(h, mi, s, ms); return time && !z ? utc(t) : t - off * 60000;
}
static double parse_date(Str *str) {
  u16 *p = chars(str); u32 n = str->len, i = 0; double t = g_old ? NAN : parse_iso(p, n); if (t == t) return t;
  double y = NAN, mo = NAN, d = NAN, h = NAN, mi = 0, s = 0, off = NAN; int pm = -1, bc = 0;
  while (i < n) {
    u32 c = p[i];
    if (c == '(') { int k = 0; do { k += p[i] == '('; k -= p[i] == ')'; i++; } while (i < n && k); continue; }
    if (c - '0' < 10u) {
      u32 f = i; double v = 0; while (i < n && p[i] - '0' < 10u) v = v * 10 + p[i++] - '0'; u32 w = i - f, q = i < n ? p[i] : 0; int sign = f && (p[f - 1] == '+' || p[f - 1] == '-') ? p[f - 1] : 0;
      if (q == ':' && h != h) { h = v; i++; if (!digits(p, n, &i, 1, &mi)) return NAN; if (i < n && p[i] - '0' < 10u) mi = mi * 10 + p[i++] - '0'; if (i < n && p[i] == ':') { i++; if (!digits(p, n, &i, 1, &s)) return NAN; if (i < n && p[i] - '0' < 10u) s = s * 10 + p[i++] - '0'; } if (i < n && p[i] == '.') { i++; while (i < n && p[i] - '0' < 10u) i++; } }
      else if (sign && (h == h || off == off) && !(sign == '-' && y != y && off != off)) off = (sign == '-' ? -1 : 1) * (w <= 2 ? v * 60 : floor(v / 100) * 60 + fmod(v, 100));
      else if ((q == '/' || q == '-') && mo != mo) { double b; i++; u32 g = i; b = 0; while (i < n && p[i] - '0' < 10u) b = b * 10 + p[i++] - '0'; if (i == g) { if (q == '-') { d = v; continue; } return NAN; } if (w > 2) { y = v; mo = b - 1; } else { mo = v - 1; d = b; } if (i < n && p[i] == q) i++; }
      else if (w > 2 || v > 31 || d == d) { if (y == y) return NAN; y = v; } else d = v;
    } else if (is_start(c) && c < 128) {
      char w[16]; int k = 0; while (i < n && p[i] < 128 && (p[i] | 32) - 'a' < 26u) { if (k < 15) w[k++] = p[i] | 32; i++; } w[k] = 0; if (i < n && p[i] == '.') i++;
      if (!strcmp(w, "am") || !strcmp(w, "pm")) pm = w[0] == 'p'; else if (!strcmp(w, "gmt") || !strcmp(w, "utc") || !strcmp(w, "ut") || !strcmp(w, "z")) off = 0; else if (!strcmp(w, "t") && d == d) {} else if (!strcmp(w, "b") || !strcmp(w, "bc")) bc = 1; else if (!strcmp(w, "c") && bc) {}
      else if (!strcmp(w, "est")) off = -300; else if (!strcmp(w, "edt")) off = -240; else if (!strcmp(w, "cst")) off = -360; else if (!strcmp(w, "cdt")) off = -300; else if (!strcmp(w, "mst")) off = -420; else if (!strcmp(w, "mdt")) off = -360; else if (!strcmp(w, "pst")) off = -480; else if (!strcmp(w, "pdt")) off = -420;
      else { int ok = 0; for (int q = 0; q < 12 && k >= 3; q++) if (w[0] == (MO[q * 3] | 32) && w[1] == MO[q * 3 + 1] && w[2] == MO[q * 3 + 2]) mo = q, ok = 1; for (int q = 0; q < 7 && k >= 3; q++) if (w[0] == (WD[q * 3] | 32) && w[1] == WD[q * 3 + 1] && w[2] == WD[q * 3 + 2]) ok = 1; if (!ok) return NAN; }
    } else if (c == ' ' || c == ',' || c == '-' || c == '+' || c == '/' || c == 9) i++; else return NAN;
  }
  if (y != y || mo != mo || d != d) return NAN;
  if (y < 50 && !g_old) y += 2000; else if (y < 100) y += 1900;
  if (bc) y = 1 - y; if (pm >= 0) { if (h != h || h > 12) return NAN; h = fmod(h, 12) + pm * 12; }
  if (h != h) h = 0; if (mo < 0 || mo > 11 || d > 31 || h > 24 || mi > 59 || s > 59) return NAN;
  t = make_day(y, mo, d) * DAY + make_time(h, mi, s, 0); return clip(off == off ? t - off * 60000 : utc(t));
}
static double from_parts(V *a, int n) { double x[7] = {NAN, 0, 1, 0, 0, 0, 0}; for (int i = 0; i < 7 && i < n; i++) x[i] = to_num(a[i]); if (x[0] == x[0]) { double y = trunc(x[0]); if (y >= 0 && y <= 99) x[0] = 1900 + y; } return make_day(x[0], x[1], x[2]) * DAY + make_time(x[3], x[4], x[5], x[6]); }
FN(date_new) {
  if (!is_new()) return show(now_ms(), D_ALL);
  double t; if (!n) t = now_ms(); else if (n == 1) { V v = is_obj(a[0]) && O(a[0])->h.a == C_DATE ? O(a[0])->u.v : to_prim(a[0], 0); t = is_str(v) ? parse_date(S(v)) : clip(to_num(v)); } else t = clip(utc(from_parts(a, n)));
  Obj *o = mk(C_DATE, P_date); o->u.v = NUM(t); return VO(o);
}
static double this_t(V v) { if (!is_obj(v) || O(v)->h.a != C_DATE) fail("TypeError", "Date object expected"); return num_of(O(v)->u.v); }
FN(date_parse) { return NUM(parse_date(to_str(ARG(0)))); } FN(date_utc) { return NUM(clip(from_parts(a, n))); } FN(date_now) { return NUM(now_ms()); }
FN(date_valueOf) { return NUM(this_t(self)); }
#define SHOW(name, how) FN(date_##name) { return show(this_t(self), how); }
SHOW(toString, D_ALL) SHOW(toDateString, D_DATE) SHOW(toTimeString, D_TIME) SHOW(toUTC, D_UTC) SHOW(toLocale, D_LOC) SHOW(toLocaleDate, D_LOCD) SHOW(toLocaleTime, D_LOCT)
FN(date_toISO) { double t = this_t(self); if (t != t) fail("RangeError", "Invalid procedure call or argument"); return show(t, D_ISO); }
FN(date_toJSON) { Obj *o = to_obj(self); V v = to_prim(VO(o), 1); if (is_num(v) && num_of(v) - num_of(v) != 0) return NUL; V f = GET(o, "toISOString"); return call(f, VO(o), 0, 0); }
#define PART_(name, ex) static V date_get##name(V self, V *a, int n) { double t = this_t(self); Tm x; if (t != t) return DBL(NAN); split_t(local(t), &x); return NUM(ex); } static V date_getUTC##name(V self, V *a, int n) { double t = this_t(self); Tm x; if (t != t) return DBL(NAN); split_t(t, &x); return NUM(ex); }
PART_(FullYear, x.y) PART_(Month, x.mo) PART_(Date, x.d) PART_(Day, x.wd) PART_(Hours, x.h) PART_(Minutes, x.mi) PART_(Seconds, x.s) PART_(Milliseconds, x.ms) PART_(Year, x.y - (g_old && x.y >= 2000 ? 0 : 1900))
FN(date_tz) { double t = this_t(self); return t != t ? DBL(NAN) : NUM(-g_tz); }
FN(date_setTime) { this_t(self); double t = clip(to_num(ARG(0))); return O(self)->u.v = NUM(t); }
/// 몇 번째 부분부터 몇 개까지 바꾸나. 0 년, 1 월, 2 일, 3 시, 4 분, 5 초, 6 밀리초
static V set_part(V self, V *a, int n, int from, int max, int is_utc) {
  double t = this_t(self), q[7]; if (t != t && !from) t = 0; else if (!is_utc) t = local(t);
  double in[4]; for (int i = 0; i < max && (i < n || !i); i++) in[i] = to_num(ARG(i));
  Tm x; int dead = t != t; split_t(dead ? 0 : t, &x); q[0] = x.y; q[1] = x.mo; q[2] = x.d; q[3] = x.h; q[4] = x.mi; q[5] = x.s; q[6] = x.ms;
  for (int i = 0; i < max && (i < n || !i); i++) q[from + i] = in[i];
  double r = dead ? NAN : make_day(q[0], q[1], q[2]) * DAY + make_time(q[3], q[4], q[5], q[6]); return O(self)->u.v = NUM(clip(is_utc ? r : utc(r)));
}
#define SETTER(name, from, max) static V date_set##name(V self, V *a, int n) { return set_part(self, a, n, from, max, 0); } static V date_setUTC##name(V self, V *a, int n) { return set_part(self, a, n, from, max, 1); }
SETTER(FullYear, 0, 3) SETTER(Month, 1, 2) SETTER(Date, 2, 1) SETTER(Hours, 3, 4) SETTER(Minutes, 4, 3) SETTER(Seconds, 5, 2) SETTER(Milliseconds, 6, 1)
FN(date_setYear) { this_t(self); double y = to_num(ARG(0)); if (y != y) return O(self)->u.v = DBL(NAN); y = trunc(y); V v = NUM(y >= 0 && y <= 99 ? y + 1900 : y); return set_part(self, &v, 1, 0, 1, 0); }
