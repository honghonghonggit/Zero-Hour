// ---- 날짜와 시각 ----

typedef struct { int s, mi, h, d, m, y, wd, yd, dst; } Tm;
X int _timezone = -32400, _daylight = 0, _dstbias = 0;
static char tz0[64] = "KST", tz1[64] = "";
X char *_tzname[2] = {tz0, tz1};
X int *__p__timezone(void) { return &_timezone; }
X int *__p__daylight(void) { return &_daylight; }
X char **__p__tzname(void) { return _tzname; }
X int _get_timezone(int *v) { *v = _timezone; return 0; }
X int _get_daylight(int *v) { *v = _daylight; return 0; }
X void _tzset(void) {
  char *t = getenv("TZ");
  if (!t || !*t) return;
  int i = 0;
  for (; i < 3 && t[i]; i++) tz0[i] = t[i];
  tz0[i] = 0;
  int neg = t[i] == '-', h = atoi(t + i + (t[i] == '-' || t[i] == '+'));
  _timezone = (neg ? -h : h) * 3600;
}
X i64 _time64(i64 *p) { u64 t; GetSystemTimeAsFileTime(&t); i64 v = t / 10000000 - 11644473600ull; if (p) *p = v; return v; }
X int _time32(int *p) { int v = _time64(NULL); if (p) *p = v; return v; }
X Time time(Time *p) { Time v = _time64(NULL); if (p) *p = v; return v; }
X int clock(void) { return GetTickCount() - start_tick; }
X double _difftime64(i64 a, i64 b) { return (double)(a - b); }
X double _difftime32(int a, int b) { return (double)a - b; }
X double difftime(Time a, Time b) { return (double)a - b; }
X void _ftime32(struct { int t; u16 ms; i16 tz, dst; } *o) { u64 t; GetSystemTimeAsFileTime(&t); o->t = t / 10000000 - 11644473600ull; o->ms = t / 10000 % 1000; o->tz = _timezone / 60; o->dst = 0; }
X void _ftime64(struct { i64 t; u16 ms; i16 tz, dst; } *o) { u64 t; GetSystemTimeAsFileTime(&t); o->t = t / 10000000 - 11644473600ull; o->ms = t / 10000 % 1000; o->tz = _timezone / 60; o->dst = 0; }
X void _ftime(void *o) { if (sizeof(Time) == 8) _ftime64(o); else _ftime32(o); }
static i64 day_no(i64 y, int m, int d) { // 1970-01-01이 0
  y -= m <= 2;
  i64 era = (y >= 0 ? y : y - 399) / 400;
  u32 yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + (i64)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
static Tm *split_time(i64 t, Tm *o) {
  i64 day = t / 86400; int r = t % 86400;
  if (r < 0) r += 86400, day--;
  o->h = r / 3600; o->mi = r / 60 % 60; o->s = r % 60;
  o->wd = (int)((day % 7 + 11) % 7);
  i64 z = day + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
  u32 doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  int y = yoe + era * 400;
  o->d = doy - (153 * mp + 2) / 5 + 1; o->m = mp < 10 ? mp + 2 : mp - 10;
  if (o->m <= 1) y++;
  o->y = y - 1900;
  o->yd = day - day_no(y, 1, 1);
  o->dst = 0;
  return o;
}
#define TM() ((Tm *)ptd()->tm)
X Tm *_gmtime64(const i64 *t) { return *t < 0 ? NULL : split_time(*t, TM()); }
X Tm *_localtime64(const i64 *t) { return *t < 0 ? NULL : split_time(*t - _timezone, TM()); }
X Tm *gmtime(const Time *t) { return *t < 0 ? NULL : split_time(*t, TM()); }
X Tm *localtime(const Time *t) { return *t < 0 ? NULL : split_time((i64)*t - _timezone, TM()); }
X Tm *_gmtime32(const int *t) { Time v = *t; return gmtime(&v); }
X Tm *_localtime32(const int *t) { Time v = *t; return localtime(&v); }
X int _localtime64_s(Tm *o, const i64 *t) { split_time(*t - _timezone, o); return 0; }
X int _gmtime64_s(Tm *o, const i64 *t) { split_time(*t, o); return 0; }
X int _localtime32_s(Tm *o, const int *t) { split_time((i64)*t - _timezone, o); return 0; }
X int _gmtime32_s(Tm *o, const int *t) { split_time(*t, o); return 0; }
static i64 join_time(Tm *t, int off) {
  int y = t->y + 1900 + (t->m >= 0 ? t->m / 12 : -((11 - t->m) / 12)), m = t->m % 12;
  if (m < 0) m += 12;
  i64 v = (((day_no(y, m + 1, 1) + t->d - 1) * 24 + t->h) * 60 + t->mi) * 60 + t->s;
  split_time(v, t);
  v += off;
  return v < 0 ? -1 : v;
}
X i64 _mktime64(Tm *t) { return join_time(t, _timezone); }
X int _mktime32(Tm *t) { return join_time(t, _timezone); }
X Time mktime(Tm *t) { return join_time(t, _timezone); }
X i64 _mkgmtime64(Tm *t) { return join_time(t, 0); }
X int _mkgmtime32(Tm *t) { return join_time(t, 0); }
X Time _mkgmtime(Tm *t) { return join_time(t, 0); }
static const char DAYS[] = "SunMonTueWedThuFriSat", MONS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
static const char *const DAYL[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *const MONL[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
X char *asctime(const Tm *t) { char *b = ptd()->asc; sprintf(b, "%.3s %.3s %02d %02d:%02d:%02d %d\n", DAYS + 3 * t->wd, MONS + 3 * t->m, t->d, t->h, t->mi, t->s, t->y + 1900); return b; }
X char *ctime(const Time *t) { Tm *m = localtime(t); return m ? asctime(m) : NULL; }
X char *_ctime32(const int *t) { Time v = *t; return ctime(&v); }
X char *_ctime64(const i64 *t) { Tm *m = _localtime64(t); return m ? asctime(m) : NULL; }
X char *_strdate(char *b) { Time t = time(NULL); Tm *m = localtime(&t); sprintf(b, "%02d/%02d/%02d", m->m + 1, m->d, m->y % 100); return b; }
X char *_strtime(char *b) { Time t = time(NULL); Tm *m = localtime(&t); sprintf(b, "%02d:%02d:%02d", m->h, m->mi, m->s); return b; }
X u32 strftime(char *o, u32 cap, const char *f, const Tm *t) {
  u32 n = 0; char b[128];
  for (; *f; f++) {
    if (*f != '%') { if (n + 1 >= cap) goto over; o[n++] = *f; continue; }
    int bare = 0;
    if (*++f == '#') bare = 1, f++;
    const char *d2 = bare ? "%d" : "%02d", *d3 = bare ? "%d" : "%03d";
    int h12 = t->h % 12 ? t->h % 12 : 12;
    b[0] = 0;
    switch (*f) {
    case 'a': sprintf(b, "%.3s", DAYS + 3 * t->wd); break;
    case 'A': strcpy(b, DAYL[t->wd]); break;
    case 'b': case 'h': sprintf(b, "%.3s", MONS + 3 * t->m); break;
    case 'B': strcpy(b, MONL[t->m]); break;
    case 'c': if (bare) sprintf(b, "%s, %s %02d, %d %02d:%02d:%02d", DAYL[t->wd], MONL[t->m], t->d, t->y + 1900, t->h, t->mi, t->s); else sprintf(b, "%02d/%02d/%02d %02d:%02d:%02d", t->m + 1, t->d, t->y % 100, t->h, t->mi, t->s); break;
    case 'd': sprintf(b, d2, t->d); break;
    case 'H': sprintf(b, d2, t->h); break;
    case 'I': sprintf(b, d2, h12); break;
    case 'j': sprintf(b, d3, t->yd + 1); break;
    case 'm': sprintf(b, d2, t->m + 1); break;
    case 'M': sprintf(b, d2, t->mi); break;
    case 'p': strcpy(b, t->h < 12 ? "AM" : "PM"); break;
    case 'S': sprintf(b, d2, t->s); break;
    case 'U': sprintf(b, d2, (t->yd + 7 - t->wd) / 7); break;
    case 'W': sprintf(b, d2, (t->yd + 7 - (t->wd + 6) % 7) / 7); break;
    case 'w': sprintf(b, "%d", t->wd); break;
    case 'x': if (bare) sprintf(b, "%s, %s %02d, %d", DAYL[t->wd], MONL[t->m], t->d, t->y + 1900); else sprintf(b, "%02d/%02d/%02d", t->m + 1, t->d, t->y % 100); break;
    case 'X': sprintf(b, "%02d:%02d:%02d", t->h, t->mi, t->s); break;
    case 'y': sprintf(b, d2, t->y % 100); break;
    case 'Y': sprintf(b, "%d", t->y + 1900); break;
    case 'z': case 'Z': strcpy(b, tz0); break;
    case '%': strcpy(b, "%"); break;
    case 0: f--; break;
    }
    u32 k = strlen(b);
    if (n + k + 1 > cap) goto over;
    memcpy(o + n, b, k); n += k;
  }
  if (cap) o[n] = 0;
  return n;
over:
  if (cap) *o = 0;
  return 0;
}
X u32 wcsftime(wch *o, u32 cap, const wch *f, const Tm *t) {
  char a[256], b[512]; int i = 0;
  for (; f[i] && i < 255; i++) a[i] = f[i];
  a[i] = 0;
  u32 n = strftime(b, cap < 512 ? cap : 512, a, t);
  for (u32 k = 0; k <= n; k++) o[k] = b[k];
  return n;
}
