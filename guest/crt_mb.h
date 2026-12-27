// 언어(locale)와 여러 바이트 글자. 언어가 "C"면 한 바이트가 그대로 한 글자고, 아니면 그 언어의 코드 페이지(UTF-8 포함)를 따른다.
int K MultiByteToWideChar(u32, u32, const char *, int, wch *, int);
int K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, char *, int *);
#define lc_cp __lc_codepage
#define EILSEQ 42

/** 글자 하나를 이루는 바이트 수. 잘못된 앞 바이트면 0 */
static u32 mb_len(u8 c) {
  if (lc_cp == 65001) return c < 0x80 ? 1 : c < 0xc2 ? 0 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : c < 0xf5 ? 4 : 0;
  return lc_cp == 949 && c > 0x80 && c < 0xff ? 2 : 1;
}
/** s의 첫 글자를 d에 푼다. 쓴 바이트 수, 모자라면 -2, 잘못됐으면 -1. d[1]은 두 칸이 드는 글자(이모지 등)일 때만 찬다 */
static int mb_one(wch *d, const char *s, u32 n) {
  u32 k = mb_len(*s);
  d[1] = 0;
  if (!lc_cp) return *d = (u8)*s, 1;
  if (k > n) { for (u32 i = 1; i < n; i++) if (lc_cp == 65001 && (s[i] & 0xc0) != 0x80) return -1; return -2; }
  return k && MultiByteToWideChar(lc_cp, 8, s, k, d, 2) ? (int)k : -1;
}
/** 글자 c(두 칸짜리면 c, low)를 바이트로. 쓴 수, 나타낼 수 없으면 -1 */
static int wc_one(char *d, wch c, wch low) {
  if (!lc_cp) return c > 255 ? -1 : (*d = c, 1);
  wch w[2] = {c, low}; int lost = 0, pair = c >> 10 == 0x36 && low >> 10 == 0x37;
  if (c >> 11 == 0x1b && !pair) return -1;
  int n = WideCharToMultiByte(lc_cp, 0, w, 1 + pair, d, 5, NULL, lc_cp == 65001 ? NULL : &lost);
  return lost || !n ? -1 : n;
}
static iptr mb_bad(void) { *_errno() = EILSEQ; return -1; }

X int mbtowc(wch *d, const char *s, u32 n) {
  wch w[2];
  if (!s || !n) return 0;
  int k = mb_one(w, s, n);
  if (k < 0 || w[1]) return mb_bad();
  if (d) *d = *w;
  return *s ? k : 0;
}
X int mblen(const char *s, u32 n) { return mbtowc(NULL, s, n); }
X int wctomb(char *d, wch c) { char b[5]; int k = d ? wc_one(b, c, 0) : 0; if (k < 0) return mb_bad(); memcpy(d, b, k); return k; }
X int wctomb_s(int *r, char *d, u32 n, wch c) { char b[5]; int k = d ? wc_one(b, c, 0) : 0; if (r) *r = k; if (k < 0) return *_errno() = EILSEQ; if ((u32)k > n) return *_errno() = 34; memcpy(d, b, k); return 0; }
/** 글자가 여러 번에 나뉘어 들어올 수 있다. st에는 아직 모자란 바이트들(아래 세 칸)과 그 수(맨 위 칸)를 둔다 */
X iptr mbrtowc(wch *d, const char *s, u32 n, int *st) {
  static int mine;
  if (!st) st = &mine;
  if (!s) { *st = 0; return 0; }
  if (!n) return -2;
  char b[8]; u32 had = *(u32 *)st >> 24, k = n < 4 ? n : 4; wch w[2];
  memcpy(b, st, had); memcpy(b + had, s, k);
  int r = mb_one(w, b, had + k);
  if (r == -2) { memcpy(st, b, had + k); ((u8 *)st)[3] = had + k; return -2; }
  *st = 0;
  if (r < 0 || w[1]) return mb_bad();
  if (d) *d = *w;
  return *w ? r - (int)had : 0;
}
X iptr mbrlen(const char *s, u32 n, int *st) { static int mine; return mbrtowc(NULL, s, n, st ? st : &mine); }
X iptr wcrtomb(char *d, wch c, int *st) { return d ? wctomb(d, c) : 1; }
X int wcrtomb_s(uptr *r, char *d, u32 cap, wch c, void *st) { int k = 1, e = d ? wctomb_s(&k, d, cap, c) : 0; if (r) *r = k; return e; }
X u16 btowc(int c) { char b = c; wch w[2]; return c < 0 || c > 255 || mb_one(w, &b, 1) != 1 ? 0xffff : *w; }
X int wctob(u16 c) { char b[5]; return wc_one(b, c, 0) == 1 ? (lc_cp ? *b : (u8)*b) : -1; }
X int mbsinit(const int *s) { return !s || !*s; }

/** 바이트 k개까지를 푼다. 칸이 모자라면 거기까지만. 끝 0은 세지 않는다. from은 어디까지 읽었는지(다 읽었으면 NULL) */
static iptr mb_text(wch *d, const char **from, u32 cap, u32 k) {
  const char *s = *from; u32 n = 0; wch w[2];
  while (k && n < cap) {
    int r = mb_one(w, s, k > 4 ? 4 : k), z = w[1] ? 2 : 1;
    if (r < 0) return mb_bad();
    if (n + z > cap) break;
    if (d) { d[n] = *w; if (w[1]) d[n + 1] = w[1]; }
    if (!*w) { s = NULL; break; }
    n += z; s += r; k -= r;
  }
  if (d) *from = s;
  return n;
}
static iptr wc_text(char *d, const wch **from, u32 cap, u32 k) {
  const wch *s = *from; u32 n = 0; char b[5];
  while (k && n < cap) {
    int r = wc_one(b, *s, k > 1 && *s ? s[1] : 0), pair = r == 4 && lc_cp == 65001;
    if (r < 0) return mb_bad();
    if (*s && n + r > cap) break;
    if (d) memcpy(d + n, b, r);
    if (!*s) { s = NULL; break; }
    n += r; s += 1 + pair; k -= 1 + pair;
  }
  if (d) *from = s;
  return n;
}
X iptr mbstowcs(wch *d, const char *s, u32 n) { return mb_text(d, &s, d ? n : ~0u, ~0u); }
X iptr wcstombs(char *d, const wch *s, u32 n) { return d || lc_cp ? wc_text(d, &s, d ? n : ~0u, ~0u) : wcslen(s); }
X iptr mbsrtowcs(wch *d, const char **s, u32 n, void *st) { return mb_text(d, s, d ? n : ~0u, ~0u); }
X iptr wcsrtombs(char *d, const wch **s, u32 n, void *st) { return wc_text(d, s, d ? n : ~0u, ~0u); }
// _s가 붙은 것: m은 담을 글자(바이트)의 최대 수고, ~0이면 자리가 되는 만큼만 담는다
#define SAFE(name, D, S, text) X int name(uptr *r, D *d, u32 n, const S *s, u32 m) { \
  const S *p = s; iptr k = text(NULL, &p, !d ? ~0u : m == ~0u ? n - 1 : m, ~0u); \
  if (r) *r = 0; \
  if (d && n) *d = 0; \
  if (k < 0) return EILSEQ; \
  if (d && (u32)k >= n) return *_errno() = 34; \
  if (r) *r = k + 1; \
  if (!d) return 0; \
  text(d, &p, k, ~0u); d[k] = 0; \
  return m == ~0u && p && *p ? 80 : 0; /* STRUNCATE */ \
}
SAFE(mbstowcs_s, wch, char, mb_text)
SAFE(wcstombs_s, char, wch, wc_text)

// ---- 언어 고르기. 가짜 PC에는 미국 영어와 한국어가 깔려 있다고 친다 ----

static const struct { const char *full, *tag; int cp; } LANG[] = {{"English_United States", "en-US", 1252}, {"Korean_Korea", "ko-KR", 949}};
static const char *const PART[] = {"LC_COLLATE", "LC_CTYPE", "LC_MONETARY", "LC_NUMERIC", "LC_TIME"};
static struct Lang { char name[64]; int cp, on; const char *tag; } lang[5] = {{"C"}, {"C"}, {"C"}, {"C"}, {"C"}};
static wch lang_tag[5][8], *lang_tags[6];
X wch **___lc_locale_name_func(void) { return lang_tags; }

/** 이름 하나를 풀이한다. 모르는 이름이면 0 */
static int lang_find(const char *s, struct Lang *o) {
  extern char __ImageBase;
  if (!strcmp(s, "C")) { *o = (struct Lang){"C"}; return 1; }
  const char *dot = strchr(s, '.'); u32 n = dot ? dot - s : strlen(s), hit = !n ? 0 : ~0u, tag = 0;
  for (u32 i = 0; n && i < countof(LANG); i++) {
    const char *f = LANG[i].full, *t = LANG[i].tag; u32 half = strchr(f, '_') - f;
    if (n == strlen(f) && !_strnicmp(s, f, n) || n == half && !_strnicmp(s, f, n)) hit = i;
    if (n == 5 && !_strnicmp(s, t, 2) && (s[2] == '-' || s[2] == '_') && !_strnicmp(s + 3, t + 3, 2)) hit = i, tag = !dot && s[2] == '-';
  }
  if (hit == ~0u) return 0;
  int cp = LANG[hit].cp;
  if (dot) {
    if (!_stricmp(dot + 1, "utf8") || !_stricmp(dot + 1, "utf-8")) cp = 65001;
    else if (!_stricmp(dot + 1, "ACP") || !_stricmp(dot + 1, "OCP")) cp = dot[1] == 'O' ? hit ? 949 : 437 : cp;
    else if (!(cp = atoi(dot + 1)) || !IsValidCodePage(cp)) return 0;
    // UTF-8 언어는 새 C 라이브러리(ucrtbase)에만 있다
    if (cp == 65001 && (void *)&__ImageBase != GetModuleHandleW(L"ucrtbase.dll")) return 0;
  }
  if (tag) { strcpy(o->name, s); } else sprintf(o->name, "%s.%d", LANG[hit].full, cp);
  o->cp = cp; o->on = 1; o->tag = LANG[hit].tag;
  return 1;
}
X char *setlocale(int c, const char *s) {
  static char all[400];
  if (c < 0 || c > 5) return NULL;
  if (s) {
    struct Lang want[5];
    memcpy(want, lang, sizeof want);
    if (!strncmp(s, "LC_", 3)) { // "LC_COLLATE=…;LC_CTYPE=…"처럼 하나씩 적은 것
      while (*s) {
        const char *eq = strchr(s, '='); char one[64]; int k = 0, n = 0;
        if (!eq) return NULL;
        while (k < 5 && (strlen(PART[k]) != (u32)(eq - s) || strncmp(PART[k], s, eq - s))) k++;
        for (s = eq + 1; *s && *s != ';' && n < 63; ) one[n++] = *s++;
        one[n] = 0; if (*s) s++;
        if (k == 5) return NULL;
        if ((!c || c == k + 1) && !lang_find(one, want + k)) return NULL;
      }
    } else {
      struct Lang one;
      if (!lang_find(s, &one)) return NULL;
      for (int i = 0; i < 5; i++) if (!c || c == i + 1) want[i] = one;
    }
    memcpy(lang, want, sizeof want);
    for (int i = 0; i < 5; i++) { lang_tags[i + 1] = lang[i].on ? lang_tag[i] : NULL; for (int k = 0; lang[i].on && k < 6; k++) lang_tag[i][k] = lang[i].tag[k]; }
    word_order = lang[0].on; __lc_collate_cp = lang[0].cp;
    lc_cp = lang[1].cp; __mb_cur_max = lc_cp == 65001 ? 4 : lc_cp == 949 ? 2 : 1;
  }
  if (c) return lang[c - 1].name;
  int same = 1; for (int i = 1; i < 5; i++) same &= !strcmp(lang[i].name, lang[0].name);
  if (same) return lang[0].name;
  char *o = all; for (int i = 0; i < 5; i++) o += sprintf(o, "%s%s=%s", i ? ";" : "", PART[i], lang[i].name);
  return all;
}
X wch *_wsetlocale(int c, const wch *s) {
  static wch w[6][400]; char b[400]; u32 i = 0;
  if (s) { for (; s[i] && i < 399; i++) b[i] = s[i] < 128 ? s[i] : '?'; b[i] = 0; }
  char *r = setlocale(c, s ? b : NULL);
  if (!r) return NULL;
  for (i = 0; (w[c][i] = r[i]); i++);
  return w[c];
}
X int ___mb_cur_max_func(void) { return __mb_cur_max; }
X u32 ___lc_codepage_func(void) { return lc_cp; }
X u32 ___lc_collate_cp_func(void) { return __lc_collate_cp; }
