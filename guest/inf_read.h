// INF 파일 읽기. 설치할 때 무엇을 어디에 둘지 적어 둔 글 파일이다.
// [구역] 아래에 "열쇠 = 값, 값, …"이 줄마다 있고, ;부터는 설명, 줄 끝의 \는 다음 줄로 이어진다는 뜻이다.
#pragma once

#define NOPE ((iptr)-1) /* INVALID_HANDLE_VALUE */
typedef struct { wch *key, **v; int n; } Line;       // key가 NULL이면 "="가 없는 줄
typedef struct { wch *name; Line *l; int n, cap; } Section;
typedef struct Inf { struct Inf *more; wch *path, *dir; Section *s; int n, cap; } Inf; // more: 뒤에 덧붙인 파일
typedef struct { Inf *first, *inf; u32 sec, line; } At; // 바깥에 주는 INFCONTEXT와 같은 모양

enum {
  NO_SECTION_NAME = 0xE0000000, BAD_SECTION_LINE = 0xE0000001, BAD_LINE = 0xE0000003,
  WRONG_STYLE = 0xE0000100, NO_SECTION = 0xE0000101, NO_LINE = 0xE0000102,
};

static int blank(wch c) { return c == ' ' || c == '\t' || c == '\r'; }
static wch *part(const wch *a, u32 n) { wch *p = alloc(2 * n + 2); memcpy(p, a, 2 * n); return p; }

static Section *section(Inf *f, const wch *name) { for (int i = 0; i < f->n; i++) if (same(f->s[i].name, name)) return f->s + i; return NULL; }
static Line *line_of(Section *s, const wch *key) { for (int i = 0; s && i < s->n; i++) if (s->l[i].key && same(s->l[i].key, key)) return s->l + i; return NULL; }
static Line *line_at(const At *c) { return c && c->inf && c->sec < c->inf->n && c->line < c->inf->s[c->sec].n ? c->inf->s[c->sec].l + c->line : NULL; }

// ---- 폴더 번호. "%11%\a.dll"의 11은 system32라는 뜻이다 ----

typedef struct Dir { struct Dir *next; Inf *inf; u32 id; wch *path; } Dir;
static Dir *dirs; // 프로그램이 스스로 정한 번호
static wch *dir_path(Inf *f, u32 id) {
  static const struct { u16 id; const wch *path; } KNOWN[] = {
    {10, L"C:\\Windows"}, {11, L"C:\\Windows\\System32"}, {12, L"C:\\Windows\\System32\\drivers"}, {17, L"C:\\Windows\\inf"}, {18, L"C:\\Windows\\Help"},
    {20, L"C:\\Windows\\Fonts"}, {21, L"C:\\Windows\\System32\\viewers"}, {23, L"C:\\Windows\\System32\\spool\\drivers\\color"}, {24, L"C:\\"}, {25, L"C:\\Windows"},
    {30, L"C:\\"}, {50, L"C:\\Windows\\System"}, {51, L"C:\\Windows\\System32\\spool"}, {52, L"C:\\Windows\\System32\\spool\\drivers"}, {54, L"C:\\"},
  };
  for (Dir *d = dirs; d; d = d->next) if (d->id == id && (!d->inf || d->inf == f)) return copy_of(d->path);
  if (id == 1) return copy_of(f ? f->dir : L"C:\\");
  if (id == 0xffff) return copy_of(L"");
  for (int i = 0; i < sizeof KNOWN / sizeof *KNOWN; i++) if (KNOWN[i].id == id) return copy_of(KNOWN[i].path);
  wch b[260];
  if (id == 53 && SHGetFolderPathW(0, 0x28, 0, 0, b) == 0) return copy_of(b);
  if (id >= 0x4000 && id < 0x8000 && SHGetFolderPathW(0, id - 0x4000, 0, 0, b) == 0) return copy_of(b); // 셸 폴더 번호에 0x4000을 더한 것
  return copy_of(L"C:\\Windows\\System32\\unknown");
}

// ---- %이름% 바꿔 넣기 ----

static Line *string_of(Inf *f, const wch *name) {
  static const wch *PLACES[] = {L"Strings.0409", L"Strings.0009", L"Strings.09", L"Strings"};
  for (int i = 0; i < 4; i++) { Line *l = line_of(section(f, PLACES[i]), name); if (l) return l; }
  return NULL;
}
/** 바꿔 넣은 글을 out에 적고 길이를 돌려준다. out이 NULL이면 길이만 잰다 */
static u32 fill(Inf *f, const wch *s, wch *out) {
  u32 n = 0;
#define ADD(c) do { if (out) out[n] = (c); n++; } while (0)
  while (*s) {
    if (*s != '%') { ADD(*s); s++; continue; }
    const wch *e = s + 1;
    while (*e && *e != '%') e++;
    if (!*e) { ADD(*s); s++; continue; } // 닫는 %가 없으면 그냥 글자다
    if (e == s + 1) { ADD('%'); s += 2; continue; }
    wch *name = part(s + 1, e - s - 1), *own = NULL;
    const wch *v = NULL;
    Line *l = string_of(f, name);
    if (l) v = l->n ? l->v[0] : L"";
    else {
      u32 id = 0; const wch *p = name;
      while (*p >= '0' && *p <= '9') id = id * 10 + *p++ - '0';
      if (!*p) { v = own = dir_path(f, id); int k = lenw(own); if (k && own[k - 1] == '\\' && e[1] == '\\') own[k - 1] = 0; }
    }
    if (v) { u32 k = lenw(v); if (out) memcpy(out + n, v, 2 * k); n += k; }
    else for (const wch *p = s; p <= e; p++) ADD(*p); // 모르는 이름은 적힌 그대로 둔다
    release(name); release(own);
    s = e + 1;
  }
#undef ADD
  if (out) out[n] = 0;
  return n;
}
static wch *filled(Inf *f, const wch *s) { wch *p = alloc(2 * fill(f, s, NULL) + 2); fill(f, s, p); return p; }

// ---- 읽기 ----

/** 칸 하나를 읽는다. 큰따옴표 안에서는 쉼표와 ;도 글자이고 ""는 따옴표 하나다. stop에 든 글자에서 멈춘다 */
static wch *field(const wch **at, const wch *stop) {
  const wch *p = *at;
  u32 n = 0, cap = 64, keep = 0; // keep: 뒤쪽 빈칸을 떼더라도 남겨야 할 길이
  wch *b = alloc(2 * cap);
  int in = 0;
  while (blank(*p)) p++;
  for (; *p; p++) {
    if (*p == '\n') break;
    if (*p == '"') { if (in && p[1] == '"') { p++; } else { in = !in; keep = n; continue; } }
    else if (!in) {
      if (*p == ';') { while (*p && *p != '\n') p++; break; }
      if (*p == '\\') { // 줄 끝의 \는 다음 줄로 이어진다
        const wch *q = p + 1; while (blank(*q)) q++;
        if (*q == ';') while (*q && *q != '\n') q++;
        if (*q == '\n') { p = q; while (blank(p[1])) p++; continue; }
      }
      int hit = 0; for (const wch *q = stop; *q; q++) hit |= *q == *p;
      if (hit) break;
    }
    if (n + 2 > cap) b = resize(b, 2 * (cap *= 2));
    b[n++] = *p;
    if (in) keep = n;
  }
  while (n > keep && blank(b[n - 1])) n--;
  b[n] = 0;
  *at = p;
  return b;
}
static u32 parse(Inf *f, const wch *p, u32 *row) {
  Section *s = NULL;
  *row = 0;
  for (; *p;) {
    ++*row;
    while (blank(*p)) p++;
    if (*p == ';' || *p == '\n') { while (*p && *p != '\n') p++; if (*p) p++; continue; }
    if (*p == '[') {
      const wch *a = ++p;
      while (*p && *p != '\n' && *p != ']') p++;
      if (*p != ']') return BAD_SECTION_LINE;
      wch *name = part(a, p - a);
      while (*p && *p != '\n') p++;
      if (!(s = section(f, name))) { // 같은 이름의 구역이 또 나오면 이어 붙인다
        if (f->n == f->cap) f->s = resize(f->s, (f->cap = f->cap * 2 + 8) * sizeof(Section));
        s = f->s + f->n++;
        memset(s, 0, sizeof *s); s->name = name;
      } else release(name);
      if (*p) p++;
      continue;
    }
    if (*p == 26) break; // 옛 글 파일의 끝 표시
    if (!*p) break;
    if (!s) return NO_SECTION_NAME;
    const wch *start = p;
    Line l = {0};
    int cap = 4;
    l.v = alloc(sizeof *l.v * cap);
    wch *t = field(&p, L"=,");
    if (*p == '=') { l.key = t; p++; t = field(&p, L","); }
    for (;;) {
      if (l.n == cap) l.v = resize(l.v, sizeof *l.v * (cap *= 2));
      l.v[l.n++] = t;
      if (*p != ',') break;
      p++;
      t = field(&p, L",");
    }
    if (!l.key && l.n == 1) l.key = copy_of(l.v[0]);                 // 값 하나만 있는 줄은 그 값이 곧 열쇠다
    for (; start < p; start++) if (*start == '\n') ++*row;
    if (*p == '\n') p++;
    if (s->n == s->cap) s->l = resize(s->l, (s->cap = s->cap * 2 + 8) * sizeof(Line));
    s->l[s->n++] = l;
  }
  return 0;
}
static void inf_free(Inf *f) {
  while (f) {
    Inf *next = f->more;
    for (int i = 0; i < f->n; i++) {
      Section *s = f->s + i;
      for (int k = 0; k < s->n; k++) { for (int j = 0; j < s->l[k].n; j++) release(s->l[k].v[j]); release(s->l[k].v); release(s->l[k].key); }
      release(s->l); release(s->name);
    }
    release(f->s); release(f->path); release(f->dir); release(f);
    f = next;
  }
}
/** 파일을 통째로 읽어 글자로 바꾼다. 유니코드 표시가 있으면 그대로, 없으면 한 바이트 글자로 본다 */
static wch *slurp(const wch *path) {
  u32 h = CreateFileW(path, 0x80000000, 1, NULL, 3, 0, 0);
  if (h == ~0u) return NULL;
  u32 n = GetFileSize(h, NULL), got = 0;
  u8 *b = alloc(n + 4);
  ReadFile(h, b, n, &got, NULL);
  CloseHandle(h);
  wch *w;
  if (n >= 2 && b[0] == 0xff && b[1] == 0xfe) w = copy_of((wch *)b + 1);
  else {
    int utf8 = n >= 3 && b[0] == 0xef && b[1] == 0xbb && b[2] == 0xbf;
    const char *s = (char *)b + (utf8 ? 3 : 0);
    int k = MultiByteToWideChar(utf8 ? 65001 : 0, 0, s, -1, NULL, 0);
    w = alloc(2 * k + 2);
    MultiByteToWideChar(utf8 ? 65001 : 0, 0, s, -1, w, k);
  }
  release(b);
  return w;
}
static Inf *inf_open(const wch *name, const wch *cls, u32 style, u32 *row) {
  wch b[600]; u32 none = 0;
  if (!row) row = &none;
  // 폴더 없이 이름만 주면 윈도우의 inf 폴더와 system32에서 찾는다
  int bare = 1;
  for (const wch *p = name; *p; p++) if (*p == '\\' || *p == '/') bare = 0;
  if (!bare) GetFullPathNameW(name, 600, b, NULL);
  else {
    static const wch *PLACES[] = {L"C:\\Windows\\inf\\", L"C:\\Windows\\System32\\"};
    for (int i = 0; i < 2; i++) { put_text(b, PLACES[i], 600); put_text(b + lenw(b), name, 300); if (GetFileAttributesW(b) != ~0u) break; }
  }
  wch *t = slurp(b);
  if (!t) return NULL;
  if (!*t) { release(t); SetLastError(1006); return NULL; } // 빈 파일
  Inf *f = alloc(sizeof *f);
  u32 at, e = parse(f, t, &at);
  if (e) *row = at;
  release(t);
  f->path = copy_of(b);
  f->dir = copy_of(b);
  for (int i = lenw(f->dir); i-- && f->dir[i] != '\\';) f->dir[i] = 0;
  if (!e && style & 2) { // 윈도우 95부터의 방식이라면 [Version]에 표시가 있어야 한다
    Line *l = line_of(section(f, L"Version"), L"Signature");
    const wch *v = l && l->n ? l->v[0] : L"";
    if (!same(v, L"$Chicago$") && !same(v, L"$Windows NT$") && !same(v, L"$Windows 95$")) e = WRONG_STYLE, *row = 0;
  }
  if (!e && cls) {
    Line *l = line_of(section(f, L"Version"), L"Class");
    if (!l || !l->n || !same(l->v[0], cls)) e = 0xE0000200 + 6; // ERROR_CLASS_MISMATCH
  }
  if (e) { inf_free(f); SetLastError(e); return NULL; }
  return f;
}
