// 읽어 둔 INF에서 줄과 칸을 찾아 주는 함수들
#pragma once
#define RET(e) return SetLastError(e), 0

Inf *API SetupOpenInfFileW(const wch *name, const wch *cls, u32 style, u32 *row) { Inf *f = inf_open(name, cls, style, row); return f ? f : (Inf *)NOPE; }
Inf *API SetupOpenInfFileA(const char *name, const char *cls, u32 style, u32 *row) { wch *n = wide(name), *c = wide(cls); Inf *f = inf_open(n, c, style, row); u32 e = GetLastError(); release(n); release(c); SetLastError(e); return f ? f : (Inf *)NOPE; }
void API SetupCloseInfFile(Inf *f) { if (f && f != (Inf *)NOPE) inf_free(f); }
int API SetupOpenAppendInfFileW(const wch *name, Inf *f, u32 *row) {
  Inf *g;
  if (!name) { // 이름이 없으면 [Version]의 LayoutFile을 덧붙인다
    Line *l = line_of(section(f, L"Version"), L"LayoutFile");
    if (!l || !l->n) RET(NO_LINE);
    wch b[600]; put_text(b, f->dir, 600); put_text(b + lenw(b), l->v[0], 300);
    g = inf_open(b, NULL, 2, row);
    if (!g) g = inf_open(l->v[0], NULL, 2, row);
  } else g = inf_open(name, NULL, 2, row);
  if (!g) return 0;
  while (f->more) f = f->more;
  f->more = g;
  return 1;
}
int API SetupOpenAppendInfFileA(const char *name, Inf *f, u32 *row) { wch *n = wide(name); int r = SetupOpenAppendInfFileW(n, f, row); release(n); return r; }

int API SetupFindFirstLineW(Inf *f, const wch *sec, const wch *key, At *c) {
  if (!f || f == (Inf *)NOPE) RET(6);
  for (Inf *g = f; g; g = g->more) {
    Section *s = section(g, sec);
    if (!s) continue;
    for (int i = 0; i < s->n; i++) if (!key || s->l[i].key && same(s->l[i].key, key)) { *c = (At){f, g, s - g->s, i}; SetLastError(0); return 1; }
  }
  RET(NO_LINE);
}
/** 이 줄 다음부터 찾는다. 덧붙인 파일에 같은 구역이 있으면 거기까지 이어서 본다 */
static int find_next(const At *from, const wch *key, At *to) {
  Inf *g = from->inf;
  if (!g || from->sec >= g->n) RET(NO_LINE);
  const wch *name = g->s[from->sec].name;
  int i = from->line + 1;
  for (Section *s = g->s + from->sec; g; g = g->more, i = 0, s = g ? section(g, name) : NULL)
    for (; s && i < s->n; i++) if (!key || s->l[i].key && same(s->l[i].key, key)) { *to = (At){from->first, g, s - g->s, i}; SetLastError(0); return 1; }
  RET(NO_LINE);
}
int API SetupFindNextLine(const At *a, At *b) { return find_next(a, NULL, b); }
int API SetupFindNextMatchLineW(const At *a, const wch *key, At *b) { return find_next(a, key, b); }
int API SetupGetLineCountW(Inf *f, const wch *sec) {
  int n = 0, have = 0;
  for (; f; f = f->more) { Section *s = section(f, sec); if (s) have = 1, n += s->n; }
  if (!have) { SetLastError(NO_SECTION); return -1; }
  SetLastError(0);
  return n;
}
int API SetupGetLineByIndexW(Inf *f, const wch *sec, u32 i, At *c) {
  for (Inf *g = f; g; g = g->more) {
    Section *s = section(g, sec);
    if (!s) continue;
    if (i < s->n) { *c = (At){f, g, s - g->s, i}; SetLastError(0); return 1; }
    i -= s->n;
  }
  RET(NO_LINE);
}
int API SetupFindFirstLineA(Inf *f, const char *sec, const char *key, At *c) { wch *s = wide(sec), *k = wide(key); int r = SetupFindFirstLineW(f, s, k, c); release(s); release(k); return r; }
int API SetupFindNextMatchLineA(const At *a, const char *key, At *b) { wch *k = wide(key); int r = find_next(a, k, b); release(k); return r; }
int API SetupGetLineCountA(Inf *f, const char *sec) { wch *s = wide(sec); int r = SetupGetLineCountW(f, s); release(s); return r; }
int API SetupGetLineByIndexA(Inf *f, const char *sec, u32 i, At *c) { wch *s = wide(sec); int r = SetupGetLineByIndexW(f, s, i, c); release(s); return r; }

/** 글을 받을 자리에 옮긴다. 자리를 안 주면 필요한 크기만 알린다 */
static int give(const wch *s, void *out, u32 cap, u32 *need, int uni) {
  char *a = uni ? NULL : narrow(s);
  u32 n = (uni ? lenw(s) : lena(a)) + 1;
  int ok = 1;
  if (need) *need = n;
  if (out) {
    if (n > cap) { SetLastError(122); ok = 0; }
    else if (uni) memcpy(out, s, 2 * n);
    else memcpy(out, a, n);
  }
  release(a);
  return ok;
}
int API SetupEnumInfSectionsW(Inf *f, u32 i, wch *out, u32 cap, u32 *need) { for (; f; i -= f->n, f = f->more) if (i < f->n) return give(f->s[i].name, out, cap, need, 1); RET(259); }
int API SetupEnumInfSectionsA(Inf *f, u32 i, char *out, u32 cap, u32 *need) { for (; f; i -= f->n, f = f->more) if (i < f->n) return give(f->s[i].name, out, cap, need, 0); RET(259); }

// ---- 칸 ----

u32 API SetupGetFieldCount(const At *c) { Line *l = line_at(c); return l ? l->n : 0; }
/** i번째 칸(0은 열쇠)을 %이름%까지 바꿔 넣어 돌려준다. 다 쓰면 release해야 한다 */
static wch *cell(const At *c, u32 i) {
  Line *l = line_at(c);
  const wch *s = !l ? NULL : !i ? l->key : i <= l->n ? l->v[i - 1] : NULL;
  if (!s) { SetLastError(87); return NULL; }
  SetLastError(0);
  return filled(c->inf, s);
}
static int get_string(const At *c, u32 i, void *out, u32 cap, u32 *need, int uni) { wch *s = cell(c, i); if (!s) return 0; int r = give(s, out, cap, need, uni); release(s); return r; }
int API SetupGetStringFieldW(const At *c, u32 i, wch *out, u32 cap, u32 *need) { return get_string(c, i, out, cap, need, 1); }
int API SetupGetStringFieldA(const At *c, u32 i, char *out, u32 cap, u32 *need) { return get_string(c, i, out, cap, need, 0); }
/** 10진수나 0x로 시작하는 16진수. 숫자가 아니면 0을 돌려준다 */
static int number(const wch *s, int *out, int base) {
  u32 v = 0; int neg = 0;
  if (*s == '-' || *s == '+') neg = *s++ == '-';
  if (base == 16 || s[0] == '0' && low(s[1]) == 'x') { if (s[0] == '0' && low(s[1]) == 'x') s += 2; base = 16; }
  else if (base == 0 && s[0] == '0') base = 8;
  if (!base) base = 10;
  for (; *s; s++) { int d = *s >= '0' && *s <= '9' ? *s - '0' : low(*s) >= 'a' && low(*s) <= 'f' ? low(*s) - 'a' + 10 : 99; if (d >= base) return 0; v = v * base + d; }
  *out = neg ? -v : v;
  return 1;
}
int API SetupGetIntField(const At *c, u32 i, int *out) {
  wch *s = cell(c, i);
  if (!s) return 0;
  int ok = number(s, out, 0);
  release(s);
  if (!ok) RET(13);
  return 1;
}
int API SetupGetBinaryField(const At *c, u32 i, u8 *out, u32 cap, u32 *need) {
  Line *l = line_at(c);
  if (!l || !i || i > l->n) RET(87);
  u32 n = l->n - i + 1;
  if (need) *need = n;
  if (!out) return 1;
  if (n > cap) RET(122);
  for (u32 k = 0; k < n; k++) { wch *s = cell(c, i + k); int v = 0, ok = number(s, &v, 16) && (u32)v < 256; release(s); if (!ok) RET(13); out[k] = v; }
  return 1;
}
/** 이 칸부터 끝까지를 0으로 끝나는 글들의 묶음으로 */
static int multi(const At *c, u32 i, void *out, u32 cap, u32 *need, int uni) {
  Line *l = line_at(c);
  if (!l || !i || i > l->n) RET(87);
  u32 n = 0, k;
  for (u32 pass = 0; pass < 2; pass++) {
    u32 at = 0;
    for (u32 j = i; j <= l->n; j++) {
      wch *s = cell(c, j);
      char *a = uni ? NULL : narrow(s);
      k = uni ? lenw(s) : lena(a);
      if (!k) { release(s); release(a); break; } // 빈 칸은 묶음의 끝이다
      if (pass) { if (uni) memcpy((wch *)out + at, s, 2 * k + 2); else memcpy((char *)out + at, a, k + 1); }
      at += k + 1;
      release(s); release(a);
    }
    n = at + 1;
    if (!pass) { if (need) *need = n; if (!out) return 1; if (n > cap) RET(122); }
    else if (uni) ((wch *)out)[at] = 0; else ((char *)out)[at] = 0;
  }
  return 1;
}
int API SetupGetMultiSzFieldW(const At *c, u32 i, wch *out, u32 cap, u32 *need) { return multi(c, i, out, cap, need, 1); }
int API SetupGetMultiSzFieldA(const At *c, u32 i, char *out, u32 cap, u32 *need) { return multi(c, i, out, cap, need, 0); }
static int line_text(const At *at, Inf *f, const wch *sec, const wch *key, void *out, u32 cap, u32 *need, int uni) {
  At c;
  if (!at) { if (!SetupFindFirstLineW(f, sec, key, &c)) return 0; at = &c; }
  Line *l = line_at(at);
  if (!l) RET(87);
  u32 n = 1;
  for (int i = 0; i < l->n; i++) n += fill(at->inf, l->v[i], NULL) + 1;
  wch *b = alloc(2 * n + 2), *p = b;
  for (int i = 0; i < l->n; i++) { if (i) *p++ = ','; p += fill(at->inf, l->v[i], p); }
  int r = give(b, out, cap, need, uni);
  release(b);
  return r;
}
int API SetupGetLineTextW(const At *at, Inf *f, const wch *sec, const wch *key, wch *out, u32 cap, u32 *need) { return line_text(at, f, sec, key, out, cap, need, 1); }
int API SetupGetLineTextA(const At *at, Inf *f, const char *sec, const char *key, char *out, u32 cap, u32 *need) { wch *s = wide(sec), *k = wide(key); int r = line_text(at, f, s, k, out, cap, need, 0); release(s); release(k); return r; }

// ---- 폴더 정하기 ----

int API SetupSetDirectoryIdW(Inf *f, u32 id, const wch *path) {
  Dir **p = &dirs;
  if (!id) { while (*p) { Dir *d = *p; if (d->inf == f) { *p = d->next; release(d->path); release(d); } else p = &d->next; } return 1; } // 번호가 0이면 정한 것을 모두 지운다
  for (Dir *d = dirs; d; d = d->next) if (d->inf == f && d->id == id) { release(d->path); d->path = copy_of(path); return 1; }
  Dir *d = alloc(sizeof *d);
  *d = (Dir){dirs, f, id, copy_of(path)};
  dirs = d;
  return 1;
}
int API SetupSetDirectoryIdA(Inf *f, u32 id, const char *path) { wch *w = wide(path); int r = SetupSetDirectoryIdW(f, id, w); release(w); return r; }
static wch *joined(const wch *a, const wch *b) {
  u32 n = lenw(a);
  wch *p = alloc(2 * (n + lenw(b) + 3));
  memcpy(p, a, 2 * n);
  while (*b == '\\') b++;
  if (*b && n && p[n - 1] != '\\') p[n++] = '\\';
  memcpy(p + n, b, 2 * lenw(b) + 2);
  return p;
}
/** [DestinationDirs]에서 그 구역의 파일을 둘 폴더를 찾는다 */
static wch *target_of(Inf *f, const wch *sec) {
  At c; int id;
  if (!(sec && SetupFindFirstLineW(f, L"DestinationDirs", sec, &c)) && !SetupFindFirstLineW(f, L"DestinationDirs", L"DefaultDestDir", &c)) return dir_path(f, 11);
  if (!SetupGetIntField(&c, 1, &id)) return dir_path(f, 11);
  wch *d = dir_path(c.inf, id), *sub = SetupGetFieldCount(&c) >= 2 ? cell(&c, 2) : NULL;
  if (!sub) return d;
  wch *r = joined(d, sub);
  release(d); release(sub);
  return r;
}
int API SetupGetTargetPathW(Inf *f, const At *c, const wch *sec, wch *out, u32 cap, u32 *need) {
  wch *d = target_of(c ? c->first : f, c ? c->inf->s[c->sec].name : sec);
  int r = give(d, out, cap, need, 1);
  release(d);
  return r;
}
int API SetupGetTargetPathA(Inf *f, const At *c, const char *sec, char *out, u32 cap, u32 *need) {
  wch *s = wide(sec), *d = target_of(c ? c->first : f, c ? c->inf->s[c->sec].name : s);
  int r = give(d, out, cap, need, 0);
  release(d); release(s);
  return r;
}
