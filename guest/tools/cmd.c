// 가짜 PC의 명령 프롬프트. 글을 나무로 바꾸고(parse) 나무를 돈다(run).
// 진짜 cmd처럼 한 줄씩 %변수%를 먼저 갈아 끼운 다음에 뜻을 푼다.
#include "tools.h"

enum { CMD, BOTH, AND, OR, PIPE, BLOCK, IF, FOR };
typedef struct Redir { int fd, how; wchar_t *file; struct Redir *next; } Redir; // how: 0 읽기, 1 새로, 2 이어서, 3 다른 번호로
typedef struct Node {
  int kind, not, fold; wchar_t *text; // 명령이면 한 줄, for면 변수와 옵션
  wchar_t *cond, *a, *b; // if의 조건과 두 값, for의 묶음(a)
  struct Node *l, *r, *no; Redir *re;
  const wchar_t *from, *to; // 원래 글에서의 자리. 통로로 이을 때 그대로 새 cmd에 넘긴다
} Node;

static struct Batch { char *buf, *at; wchar_t *arg[64]; int n; wchar_t path[MAX_PATH]; struct Batch *up; } *batch;
static HANDLE io[3];
static int code, quit, echo_on = 1, delayed, leave_batch;
static wchar_t forvar[128][512]; static char foron[128];
static struct { wchar_t *env, dir[MAX_PATH]; int delayed; } saved[16]; static int nsaved;
static wchar_t dirs[16][MAX_PATH]; static int ndirs;

static void run(Node *n);
static void line(const wchar_t *s);

// ---- 글자 내보내기 ----
static void put_to(HANDLE h, const wchar_t *s) { int n = wcslen(s); char *b = malloc(3 * n + 4); int k = WideCharToMultiByte(CP_ACP, 0, s, n, b, 3 * n + 3, NULL, NULL); DWORD w; WriteFile(h, b, k, &w, NULL); free(b); }
static void say(const wchar_t *f, ...) { static wchar_t b[9000]; va_list a; va_start(a, f); _vsnwprintf(b, 8999, f, a); put_to(io[1], b); }
static void grumble(const wchar_t *f, ...) { static wchar_t b[9000]; va_list a; va_start(a, f); _vsnwprintf(b, 8999, f, a); put_to(io[2], b); }
static int fail(DWORD e) { grumble(L"%ls\r\n", e == 2 ? L"The system cannot find the file specified." : e == 3 ? L"The system cannot find the path specified." : e == 5 ? L"Access is denied." : e == 183 || e == 80 ? L"A subdirectory or file already exists." : L"The command failed."); return code = 1; }

// ---- 변수 갈아 끼우기 ----
static const wchar_t *var(const wchar_t *k) {
  static wchar_t b[8192];
  if (GetEnvironmentVariableW(k, b, 8192)) return b;
  if (!_wcsicmp(k, L"cd")) { GetCurrentDirectoryW(8192, b); return b; }
  if (!_wcsicmp(k, L"errorlevel")) { wsprintfW(b, L"%d", code); return b; }
  if (!_wcsicmp(k, L"random")) { wsprintfW(b, L"%d", rand()); return b; }
  SYSTEMTIME t; GetLocalTime(&t);
  if (!_wcsicmp(k, L"date")) { wsprintfW(b, L"%04d-%02d-%02d", t.wYear, t.wMonth, t.wDay); return b; }
  if (!_wcsicmp(k, L"time")) { wsprintfW(b, L"%2d:%02d:%02d.%02d", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds / 10); return b; }
  return NULL;
}
// %이름:~시작,길이% 와 %이름:찾을 말=바꿀 말%
static wchar_t *named(const wchar_t *k) {
  wchar_t name[512], *c; static wchar_t out[8192]; lstrcpynW(name, k, 512);
  c = wcschr(name, ':'); if (c) *c++ = 0;
  const wchar_t *v = var(name); if (!v) return NULL;
  if (!c) return wcscpy(out, v);
  int n = wcslen(v);
  if (*c == '~') { wchar_t *e; int a = wcstol(c + 1, &e, 10), m = *e == ',' ? wcstol(e + 1, NULL, 10) : n; if (a < 0) a = max(0, n + a); a = min(a, n); int end = m < 0 ? n + m : min(n, a + m); if (end < a) end = a; wcsncpy(out, v + a, end - a); out[end - a] = 0; return out; }
  wchar_t *q = wcschr(c, '='); if (!q) return wcscpy(out, v);
  *q++ = 0; int o = 0, k2 = wcslen(c);
  for (const wchar_t *p = v; *p && o < 8000;) if (k2 && !_wcsnicmp(p, c, k2)) { wcscpy(out + o, q); o += wcslen(q); p += k2; } else out[o++] = *p++;
  out[o] = 0; return out;
}
// %1, %~dp0 따위. 물결 뒤의 글자들이 경로에서 꺼낼 부분을 고른다
static const wchar_t *pieces(const wchar_t *mods, int nm, const wchar_t *v) {
  static wchar_t o[1024]; wchar_t s[1024], full[1024], d[8], p[1024], n[260], x[260]; lstrcpynW(s, v, 1024);
  int k = wcslen(s); if (k > 1 && s[0] == '"' && s[k - 1] == '"') { s[k - 1] = 0; memmove(s, s + 1, 2 * k); }
  if (!nm) return wcscpy(o, s);
  GetFullPathNameW(s, 1024, full, NULL); _wsplitpath(full, d, p, n, x); *o = 0;
  for (int i = 0; i < nm; i++) switch (towlower(mods[i])) { case 'f': case 's': return wcscpy(o, full); case 'd': wcscat(o, d); break; case 'p': wcscat(o, p); break; case 'n': wcscat(o, n); break; case 'x': wcscat(o, x); break;
    case 'z': { WIN32_FILE_ATTRIBUTE_DATA a; if (GetFileAttributesExW(full, 0, &a)) wsprintfW(o + wcslen(o), L"%u", a.nFileSizeLow); } }
  return o;
}
static wchar_t *expand(const wchar_t *s) {
  wchar_t *o = malloc(2 * 32768), *p = o;
#define ADD(t) do { const wchar_t *q_ = t; if (q_) { int n_ = wcslen(q_); if (p - o + n_ < 32000) { wcscpy(p, q_); p += n_; } } } while (0)
  while (*s && p - o < 32000) {
    if (*s != '%') { *p++ = *s++; continue; }
    if (batch && s[1] == '%') { *p++ = '%'; s += 2; continue; }
    if (batch) {
      const wchar_t *q = s + 1, *m = q; int nm = 0;
      if (*q == '~') { m = ++q; while (wcschr(L"fdpnxszFDPNXSZ", *q) && *q) q++; nm = q - m; }
      if (*q >= '0' && *q <= '9') { int i = *q - '0'; const wchar_t *a = i < batch->n ? batch->arg[i] : L""; ADD(q == s + 1 ? a : pieces(m, nm, i ? a : batch->path)); s = q + 1; continue; }
      if (s[1] == '*') { for (int i = 1; i < batch->n; i++) { if (i > 1) ADD(L" "); ADD(batch->arg[i]); } s += 2; continue; }
    }
    const wchar_t *e = wcschr(s + 1, '%');
    if (e && e > s + 1 && e - s < 500) { wchar_t k[512]; wcsncpy(k, s + 1, e - s - 1); k[e - s - 1] = 0; wchar_t *v = named(k); if (v || batch) { ADD(v); s = e + 1; continue; } }
    if (batch) s++; else *p++ = *s++;
  }
  *p = 0; return o;
}
// 돌 때 갈아 끼우는 것: for의 %i와 !변수!
static wchar_t *late(const wchar_t *s) {
  wchar_t *o = malloc(2 * 32768), *p = o;
  while (*s && p - o < 32000) {
    if (*s == '%') {
      const wchar_t *q = s + 1, *m = q; int nm = 0;
      if (*q == '~') { m = ++q; while (*q && wcschr(L"fdpnxszFDPNXSZ", *q) && (q[1] < 128 && (foron[q[1]] || wcschr(L"fdpnxszFDPNXSZ", q[1])) && q[1])) q++; nm = q - m; }
      if (*q > 0 && *q < 128 && foron[*q]) { ADD(q == s + 1 ? forvar[*q] : pieces(m, nm, forvar[*q])); s = q + 1; continue; }
    }
    const wchar_t *e;
    if (delayed && *s == '!' && (e = wcschr(s + 1, '!')) && e - s < 500) { wchar_t k[512]; wcsncpy(k, s + 1, e - s - 1); k[e - s - 1] = 0; ADD(named(k)); s = e + 1; continue; }
    *p++ = *s++;
  }
  *p = 0; return o;
}

// ---- 뜻 풀기 ----
static const wchar_t *P; static int nest; // 묶음 안에서만 닫는 괄호가 명령을 끝낸다
static void blank(void) { while (*P == ' ' || *P == '\t' || *P == ',' || *P == ';' || *P == '=' || *P == '\r') P++; }
static Node *node(int k) { Node *n = calloc(1, sizeof *n); n->kind = k; n->from = P; return n; }
static wchar_t *upto(const wchar_t *a) { int n = P - a; wchar_t *s = malloc(2 * n + 2); wcsncpy(s, a, n); s[n] = 0; return s; }
static wchar_t *word(void) { blank(); const wchar_t *a = P; int q = 0; while (*P && *P != '\n' && (q || !wcschr(L" \t,;=&|<>()\r", *P))) { if (*P == '"') q = !q; else if (*P == '^' && !q && P[1]) P++; P++; } return upto(a); }
static Redir *redir(void) { // 번호는 이미 읽은 글의 끝에서 떼어 온다
  Redir *r = calloc(1, sizeof *r); if (*P == '<') r->fd = 0, P++; else { r->fd = 1; r->how = 1; P++; if (*P == '>') r->how = 2, P++; }
  if (*P == '&') { P++; r->how = 3; r->file = upto(P++); r->file = malloc(8); r->file[0] = P[-1]; r->file[1] = 0; } else r->file = word();
  return r;
}
static int is(const wchar_t *w) { int n = wcslen(w); return !_wcsnicmp(P, w, n) && !iswalnum(P[n]) && P[n] != '_' && P[n] != '.'; }
static Node *chain(void);
static void redirs(Node *n) { for (;;) { while (*P == ' ' || *P == '\t') P++; int fd = -1; if ((*P == '1' || *P == '2') && (P[1] == '>')) fd = *P++ - '0'; if (*P != '<' && *P != '>') return; Redir *r = redir(); if (fd >= 0) r->fd = fd; Redir **e = &n->re; while (*e) e = &(*e)->next; *e = r; } }
static Node *simple(void) {
  Node *n; blank(); while (*P == '@') { P++; blank(); }
  if (*P == '(') { n = node(BLOCK); P++; nest++; while (*P == '\n' || *P == ' ' || *P == '\t' || *P == '\r') P++; if (*P != ')') n->l = chain(); while (*P && *P != ')') P++; if (*P) P++; nest--; redirs(n); return n; }
  if (is(L"if")) {
    n = node(IF); P += 2; blank(); if (is(L"/i")) { n->fold = 1; P += 2; blank(); } if (is(L"not")) { n->not = 1; P += 3; blank(); }
    if (is(L"exist") || is(L"defined") || is(L"errorlevel")) { n->cond = word(); n->a = word(); }
    else { n->a = word(); while (*P == ' ') P++; if (P[0] == '=' && P[1] == '=') { P += 2; n->cond = L"=="; } else n->cond = word(); n->b = word(); }
    n->l = simple(); const wchar_t *back = P; while (*P == ' ' || *P == '\t' || *P == '\r') P++; if (is(L"else")) { P += 4; n->r = simple(); } else P = back;
    return n;
  }
  if (is(L"for")) {
    n = node(FOR); P += 3; const wchar_t *a = P; while (*P && *P != '\n' && !(is(L"in") && P[-1] == ' ')) P++; n->text = upto(a); P += 2; blank(); if (*P == '(') P++; a = P;
    for (int q = 0, d = 0; *P && (q || d || *P != ')'); P++) { if (*P == '"') q = !q; if (!q) d += (*P == '(') - (*P == ')'); } n->a = upto(a); if (*P) P++; blank(); if (is(L"do")) P += 2; n->l = simple(); return n;
  }
  n = node(CMD); wchar_t *o = malloc(2 * 32768); int k = 0, q = 0; int rem = is(L"rem");
  if (*P == ':') { while (*P && *P != '\n') P++; o[0] = 0; n->text = o; return n; }
  while (*P && *P != '\n' && k < 32000) {
    if (rem) { P++; continue; }
    if (*P == '"') q = !q;
    if (!q) {
      if (*P == '^') { P++; if (*P == '\r') P++; if (*P == '\n') { P++; continue; } if (*P) { o[k++] = 1; o[k++] = *P++; } continue; } // 1은 "뒤의 글자는 특별하지 않다"는 표시. 돌기 전에 지운다
      if (*P == '&' || *P == '|' || *P == ')' && nest) break;
      if (*P == '>' || *P == '<') { int fd = -1; if (k && (o[k - 1] == '1' || o[k - 1] == '2') && (k == 1 || o[k - 2] == ' ')) fd = o[--k] - '0'; Redir *r = redir(); if (fd >= 0) r->fd = fd; Redir **e = &n->re; while (*e) e = &(*e)->next; *e = r; continue; }
    }
    if (*P == '\r') { P++; continue; }
    o[k++] = *P++;
  }
  o[k] = 0; n->text = o; return n;
}
static Node *pair(int k, Node *l, Node *r) { Node *n = node(k); n->l = l; n->r = r; n->from = l->from; n->to = r ? r->to : l->to; return n; }
static Node *piped(void) { Node *n = simple(); n->to = P; while (blank(), *P == '|' && P[1] != '|') { P++; Node *r = simple(); r->to = P; n = pair(PIPE, n, r); } return n; }
static Node *anded(void) { Node *n = piped(); while (blank(), *P == '&' && P[1] == '&') { P += 2; Node *r = piped(); n = pair(AND, n, r); } return n; }
static Node *ored(void) { Node *n = anded(); while (blank(), *P == '|' && P[1] == '|') { P += 2; Node *r = anded(); n = pair(OR, n, r); } return n; }
static Node *chain(void) { Node *n = ored(); for (;;) { blank(); if ((*P != '&' || P[1] == '&') && *P != '\n') return n; while (*P == '&' || *P == '\n' || *P == ' ' || *P == '\t' || *P == '\r') P++; if (!*P || *P == ')') return n; n = pair(BOTH, n, ored()); } }

// ---- 인자 다루기 ----
static wchar_t *bare(wchar_t *s) { wchar_t *o = s, *p = s; for (; *p; p++) if (*p != '"') *o++ = *p; *o = 0; return s; } // 따옴표를 벗긴다
// 스위치(/x)와 나머지로 나눈다
typedef struct { wchar_t sw[128], *v[128]; int n; } Args;
static int has(Args *a, wchar_t c) { return wcschr(a->sw, c) != NULL; }
static Args split(wchar_t *s) {
  Args a; memset(&a, 0, sizeof a); s = _wcsdup(s); int k = 0;
  while (*s && a.n < 127) {
    while (*s && wcschr(L" \t,;", *s)) s++; if (!*s) break;
    wchar_t *b = s; if (*s == '/') { s++; if (k < 126 && *s) a.sw[k++] = towlower(*s); while (*s && !wcschr(L" \t,;/", *s)) s++; continue; }
    int q = 0; while (*s && (q || !wcschr(L" \t,;", *s))) { if (*s == '"') q = !q; s++; }
    if (*s) *s++ = 0; a.v[a.n++] = bare(b);
  }
  return a;
}
static int is_dir(const wchar_t *p) { DWORD a = GetFileAttributesW(p); return a != -1 && a & 16; }
static wchar_t *join(const wchar_t *d, const wchar_t *f) { static wchar_t b[4][1024]; static int i; wchar_t *o = b[i = i + 1 & 3]; int n = wcslen(d); wcscpy(o, d); if (n && !wcschr(L"\\/:", o[n - 1])) wcscat(o, L"\\"); return wcscat(o, f); }
static wchar_t *folder_of(const wchar_t *p) { static wchar_t b[1024]; wcscpy(b, p); wchar_t *e = b; for (wchar_t *q = b; *q; q++) if (wcschr(L"\\/:", *q)) e = q + 1; *e = 0; return b; }
// 별표가 든 이름을 펼쳐 하나씩 부른다. 하나도 없으면 0
static int each(const wchar_t *pat, int deep, int want, int (*f)(const wchar_t *, WIN32_FIND_DATAW *, void *), void *arg) {
  WIN32_FIND_DATAW d; int n = 0; wchar_t dir[1024]; wcscpy(dir, folder_of(pat)); HANDLE h = FindFirstFileW(pat, &d);
  if (h != INVALID_HANDLE_VALUE) { do { if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..") || !(want & (d.dwFileAttributes & 16 ? 2 : 1))) continue; n += f(join(dir, d.cFileName), &d, arg); } while (FindNextFileW(h, &d)); FindClose(h); }
  if (deep && (h = FindFirstFileW(join(dir, L"*"), &d)) != INVALID_HANDLE_VALUE) { do if (d.dwFileAttributes & 16 && wcscmp(d.cFileName, L".") && wcscmp(d.cFileName, L"..")) { wchar_t sub[1024]; wcscpy(sub, join(join(dir, d.cFileName), pat + wcslen(dir))); n += each(sub, 1, want, f, arg); } while (FindNextFileW(h, &d)); FindClose(h); }
  return n;
}

// ---- 속에 든 명령 ----
static int del_one(const wchar_t *p, WIN32_FIND_DATAW *d, void *a) { if (has(a, 'f')) SetFileAttributesW(p, 128); if (!DeleteFileW(p)) { grumble(L"%ls\r\n", p); fail(GetLastError()); } else if (has(a, 's')) say(L"Deleted file - %ls\r\n", p); return 1; }
static void do_del(wchar_t *s) { Args a = split(s); code = 0; for (int i = 0; i < a.n; i++) { wchar_t *p = is_dir(a.v[i]) ? join(a.v[i], L"*") : a.v[i]; if (!each(p, has(&a, 's'), 1, del_one, &a)) grumble(L"Could Not Find %ls\r\n", a.v[i]); } }
static int wipe(const wchar_t *p) { WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW(join(p, L"*"), &d); if (h != INVALID_HANDLE_VALUE) { wchar_t here[1024]; wcscpy(here, p); do if (wcscmp(d.cFileName, L".") && wcscmp(d.cFileName, L"..")) { wchar_t q[1024]; wcscpy(q, join(here, d.cFileName)); if (d.dwFileAttributes & 16) wipe(q); else { SetFileAttributesW(q, 128); DeleteFileW(q); } } while (FindNextFileW(h, &d)); FindClose(h); p = here; return RemoveDirectoryW(p); } return RemoveDirectoryW(p); }
static void do_rd(wchar_t *s) { Args a = split(s); code = 0; for (int i = 0; i < a.n; i++) if (!(has(&a, 's') ? wipe(a.v[i]) : RemoveDirectoryW(a.v[i]))) { if (GetLastError() == 145) { grumble(L"The directory is not empty.\r\n"); code = 145; } else code = fail(GetLastError()) + 1; } }
static void do_md(wchar_t *s) {
  Args a = split(s); code = 0;
  for (int i = 0; i < a.n; i++) { wchar_t p[1024]; GetFullPathNameW(a.v[i], 1024, p, NULL); int ok = 0; if (is_dir(p)) { grumble(L"A subdirectory or file %ls already exists.\r\n", a.v[i]); code = 1; continue; } for (wchar_t *q = p + 3;; q++) if (*q == '\\' || !*q) { wchar_t c = *q; *q = 0; ok = CreateDirectoryW(p, NULL); *q = c; if (!c) break; } if (!ok) fail(GetLastError()); }
}
typedef struct { Args *a; wchar_t *to; int dir, n, move, first; } Carry;
static int carry(const wchar_t *p, WIN32_FIND_DATAW *d, void *v) {
  Carry *c = v; wchar_t to[1024]; wcscpy(to, c->dir ? join(c->to, d->cFileName) : c->to); wchar_t *star = wcschr(to, '*'); if (star && star[1] == '.') { wchar_t ext[64], name[260]; wcscpy(ext, star + 1); wcscpy(name, d->cFileName); wchar_t *e = wcsrchr(name, '.'); if (e) *e = 0; wcscpy(star, name); wcscat(to, wcscmp(ext, L".*") ? ext : e ? wcsrchr(d->cFileName, '.') : L""); }
  if (c->a->n > 2 || wcschr(c->a->v[0], '*')) say(L"%ls\r\n", p);
  if (c->move ? !MoveFileExW(p, to, 3) : !CopyFileW(p, to, 0)) { fail(GetLastError()); return 1; }
  c->n++; return 1;
}
static void do_copy(wchar_t *s, int move) {
  Args a = split(s); code = 0; if (!a.n) { grumble(L"The syntax of the command is incorrect.\r\n"); code = 1; return; }
  wchar_t *to = a.n > 1 ? a.v[a.n - 1] : L"."; wchar_t *plus = wcschr(a.v[0], '+');
  if (plus && !move) { // 이어 붙이기
    HANDLE o = CreateFileW(to, GENERIC_WRITE, 3, NULL, 2, 0, NULL); if (o == INVALID_HANDLE_VALUE) { fail(GetLastError()); return; }
    for (wchar_t *f = wcstok(a.v[0], L"+"); f; f = wcstok(NULL, L"+")) { HANDLE h = CreateFileW(f, GENERIC_READ, 3, NULL, 3, 0, NULL); if (h == INVALID_HANDLE_VALUE) { fail(2); continue; } static char b[65536]; DWORD n, w; say(L"%ls\r\n", f); while (ReadFile(h, b, sizeof b, &n, NULL) && n) WriteFile(o, b, n, &w, NULL); CloseHandle(h); }
    CloseHandle(o); say(L"        1 file(s) copied.\r\n"); return;
  }
  Carry c = {&a, to, is_dir(to) || wcschr(L"\\/", to[wcslen(to) - 1]) != NULL, 0, move};
  if (move && is_dir(a.v[0])) { if (MoveFileW(a.v[0], c.dir ? join(to, wcsrchr(join(L".", a.v[0]), '\\') + 1) : to)) say(L"        1 dir(s) moved.\r\n"); else fail(GetLastError()); return; }
  if (!each(is_dir(a.v[0]) ? join(a.v[0], L"*") : a.v[0], 0, 1, carry, &c)) { fail(2); if (!move) say(L"        0 file(s) copied.\r\n"); return; }
  say(L"        %d file(s) %ls.\r\n", c.n, move ? L"moved" : L"copied");
}
static int ren_one(const wchar_t *p, WIN32_FIND_DATAW *d, void *v) { Args a = {L""}; a.n = 2; a.v[0] = L""; Carry c = {&a, join(folder_of(p), v), 0, 0, 1}; return carry(p, d, &c); }
static void do_ren(wchar_t *s) { Args a = split(s); code = 0; if (a.n < 2 || !each(a.v[0], 0, 3, ren_one, a.v[1])) fail(2); }
static int type_one(const wchar_t *p, WIN32_FIND_DATAW *d, void *v) { HANDLE h = CreateFileW(p, GENERIC_READ, 3, NULL, 3, 0, NULL); static char b[4096]; DWORD n, w; if (h == INVALID_HANDLE_VALUE) { fail(GetLastError()); return 1; } while (ReadFile(h, b, sizeof b, &n, NULL) && n) WriteFile(io[1], b, n, &w, NULL); CloseHandle(h); return 1; }
static void do_type(wchar_t *s) { Args a = split(s); code = 0; for (int i = 0; i < a.n; i++) if (!each(a.v[i], 0, 1, type_one, 0)) fail(2); }
static struct { int files, dirs; double bytes; } sum;
static int dir_one(const wchar_t *p, WIN32_FIND_DATAW *d, void *v) {
  if (d->dwFileAttributes & 6 && !has(v, 'a')) return 0;
  if (has(v, 'b')) { say(L"%ls\r\n", has(v, 's') ? p : d->cFileName); return 1; }
  SYSTEMTIME t; FILETIME l; FileTimeToLocalFileTime(&d->ftLastWriteTime, &l); FileTimeToSystemTime(&l, &t);
  say(L"%04d-%02d-%02d  %02d:%02d  ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute);
  if (d->dwFileAttributes & 16) sum.dirs++, say(L"  <DIR>         "); else sum.files++, sum.bytes += d->nFileSizeLow, say(L"  %14u", d->nFileSizeLow);
  say(L"  %ls\r\n", d->cFileName); return 1;
}
static void do_dir(wchar_t *s) {
  Args a = split(s); wchar_t p[1024], full[1024]; wcscpy(p, a.n ? a.v[0] : L"."); if (is_dir(p)) wcscpy(p, join(p, L"*")); GetFullPathNameW(p, 1024, full, NULL); code = 0; memset(&sum, 0, sizeof sum);
  if (!has(&a, 'b')) { wchar_t d[1024]; wcscpy(d, folder_of(full)); d[max(3, (int)wcslen(d) - 1)] = 0; say(L" Volume in drive C has no label.\r\n Volume Serial Number is 5A48-2026\r\n\r\n Directory of %ls\r\n\r\n", d); }
  if (!each(full, has(&a, 's'), 3, dir_one, &a)) { grumble(L"File Not Found\r\n"); code = 1; } else if (!has(&a, 'b')) say(L"%16d File(s) %14.0f bytes\r\n%16d Dir(s)  68,719,476,736 bytes free\r\n", sum.files, sum.bytes, sum.dirs);
}
// set /a의 셈
static const wchar_t *E; static int expr(int);
static void sp(void) { while (*E == ' ') E++; }
static int atom(void) { sp(); if (*E == '(') { E++; int v = expr(0); sp(); if (*E == ')') E++; return v; } if (*E == '-') { E++; return -atom(); } if (*E == '~') { E++; return ~atom(); } if (*E == '!') { E++; return !atom(); } if (*E == '+') { E++; return atom(); } if (iswdigit(*E)) return wcstol(E, (wchar_t **)&E, 0); wchar_t k[128]; int n = 0; while ((iswalnum(*E) || *E == '_') && n < 127) k[n++] = *E++; k[n] = 0; if (!n) { if (*E) E++; return 0; } sp(); int as = 0; if (*E == '=' && E[1] != '=') as = '='; else if (*E && wcschr(L"+-*/%&|^", *E) && E[1] == '=') as = *E; const wchar_t *v = var(k); int now = v ? wcstol(v, NULL, 0) : 0; if (!as) return now; E += as == '=' ? 1 : 2; int r = expr(0); switch (as) { case '+': r = now + r; break; case '-': r = now - r; break; case '*': r = now * r; break; case '/': r = r ? now / r : 0; break; case '%': r = r ? now % r : 0; break; case '&': r = now & r; break; case '|': r = now | r; break; case '^': r = now ^ r; } wchar_t b[16]; wsprintfW(b, L"%d", r); SetEnvironmentVariableW(k, b); return r; }
static int rank(int *w) { sp(); *w = 1; if (E[0] == '<' && E[1] == '<' || E[0] == '>' && E[1] == '>') { *w = 2; return 5; } if (E[1] == '=' && *E) return 0; switch (*E) { case '|': return 1; case '^': return 2; case '&': return 3; case '+': case '-': return 6; case '*': case '/': case '%': return 7; } return 0; }
static int expr(int low) { int l = atom(), w, k; while ((k = rank(&w)) > low) { wchar_t o = *E; E += w; int r = expr(k); switch (o) { case '|': l |= r; break; case '^': l ^= r; break; case '&': l &= r; break; case '<': l <<= r; break; case '>': l >>= r; break; case '+': l += r; break; case '-': l -= r; break; case '*': l *= r; break; default: if (!r) { grumble(L"Divide by zero error.\r\n"); return 0; } l = o == '/' ? l / r : l % r; } } if (!low) { sp(); if (*E == ',') { E++; return expr(0); } } return l; }
static int read_line(wchar_t *o, int cap) { int n = 0, any = 0; char c; DWORD k; while (ReadFile(io[0], &c, 1, &k, NULL) && k) { any = 1; if (c == '\n') break; if (c != '\r' && n < cap - 1) o[n++] = (unsigned char)c; } o[n] = 0; return any; }
static void do_set(wchar_t *s) {
  while (*s == ' ') s++;
  if (!_wcsnicmp(s, L"/a", 2)) { s += 2; wchar_t *t = bare(_wcsdup(s)); E = t; int v = expr(0); if (!batch) say(L"%d", v); code = 0; return; }
  int ask = !_wcsnicmp(s, L"/p", 2); if (ask) { s += 2; while (*s == ' ') s++; }
  if (*s == '"') { wchar_t *e = wcsrchr(s + 1, '"'); if (e) { *e = 0; s++; } }
  wchar_t *q = wcschr(s, '='); code = 0;
  if (!q) { wchar_t *b = GetEnvironmentStringsW(); int n = wcslen(s), hit = 0; for (wchar_t *p = b; *p; p += wcslen(p) + 1) if (*p != '=' && !_wcsnicmp(p, s, n)) say(L"%ls\r\n", p), hit = 1; if (!hit) { grumble(L"Environment variable %ls not defined\r\n", s); code = 1; } return; }
  *q++ = 0; if (ask) { static wchar_t b[4096]; put_to(io[1], bare(q)); if (!read_line(b, 4096)) { code = 1; return; } q = b; }
  SetEnvironmentVariableW(s, *q ? q : NULL);
}
static void do_cd(wchar_t *s) { Args a = split(s); wchar_t b[1024]; code = 0; while (*s == ' ') s++; if (!a.n) { GetCurrentDirectoryW(1024, b); say(L"%ls\r\n", b); return; } if (!_wcsnicmp(s, L"/d", 2)) for (s += 2; *s == ' ';) s++; if (!SetCurrentDirectoryW(bare(s))) fail(3); }

// ---- 배치 파일 ----
static int next_line(wchar_t *o, int cap) { struct Batch *b = batch; if (!*b->at) return 0; int n = 0; while (*b->at && *b->at != '\n') { if (n < cap - 1) o[n++] = (unsigned char)*b->at; b->at++; } if (*b->at) b->at++; if (n && o[n - 1] == '\r') n--; o[n] = 0; return 1; }
static int depth_of(const wchar_t *s) { int d = 0, q = 0; const wchar_t *p = s; while (*p == ' ' || *p == '\t' || *p == '@') p++; if (*p == ':' || !_wcsnicmp(p, L"rem ", 4)) return 0; for (; *p; p++) { if (*p == '"') q = !q; else if (!q && *p == '^' && p[1]) p++; else if (!q) d += (*p == '(') - (*p == ')'); } return d; }
static void do_goto(wchar_t *s) {
  while (*s == ' ' || *s == ':') s++; wchar_t want[128]; int k = 0; while (*s && !wcschr(L" \t:", *s) && k < 127) want[k++] = *s++; want[k] = 0;
  if (!batch) return; if (!_wcsicmp(want, L"eof")) { batch->at += strlen(batch->at); leave_batch = 1; return; }
  char *start = batch->at; static wchar_t b[8192]; for (int turn = 0; turn < 2; turn++) { batch->at = turn ? batch->buf : start; while (next_line(b, 8192)) { wchar_t *p = b; while (*p == ' ' || *p == '\t') p++; if (*p++ != ':') continue; while (*p == ' ') p++; int n = wcscspn(p, L" \t:"); if (n == k && !_wcsnicmp(p, want, n)) { leave_batch = 1; return; } } }
  grumble(L"The system cannot find the batch label specified - %ls\r\n", want); batch->at += strlen(batch->at); leave_batch = 1; code = 1;
}
static void lines(void) {
  static wchar_t b[32768];
  while (!quit && next_line(b, 8192)) {
    while (depth_of(b) > 0 || (*b && b[wcslen(b) - 1] == '^')) { int n = wcslen(b); if (b[n - 1] == '^') n--; else b[n++] = '\n'; if (n > 24000 || !next_line(b + n, 8192)) { b[n] = 0; break; } }
    leave_batch = 0; wchar_t *p = b; while (*p == ' ' || *p == '\t') p++;
    if (echo_on && *p && *p != '@' && *p != ':') { wchar_t d[1024], *x = expand(p); GetCurrentDirectoryW(1024, d); say(L"\r\n%ls>%ls\r\n", d, x); free(x); }
    if (*p) line(p);
  }
}
static int play(const wchar_t *path, wchar_t *args, const wchar_t *label) {
  struct Batch b; memset(&b, 0, sizeof b); HANDLE h = CreateFileW(path, GENERIC_READ, 3, NULL, 3, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0; DWORD n = GetFileSize(h, NULL), k; b.buf = b.at = calloc(1, n + 1); ReadFile(h, b.buf, n, &k, NULL); CloseHandle(h);
  GetFullPathNameW(path, MAX_PATH, b.path, NULL); b.arg[b.n++] = (wchar_t *)path; wchar_t *s = _wcsdup(args); while (*s && b.n < 63) { while (*s && wcschr(L" \t,;=", *s)) s++; if (!*s) break; b.arg[b.n++] = s; int q = 0; while (*s && (q || !wcschr(L" \t,;=", *s))) { if (*s == '"') q = !q; s++; } if (*s) *s++ = 0; }
  int keep = nsaved; b.up = batch; batch = &b; if (label) { wchar_t t[128]; lstrcpynW(t, label, 128); do_goto(t); } lines(); batch = b.up; leave_batch = 0; if (!batch) quit = quit == 1; else if (quit == 2) quit = 0; free(b.buf);
  while (nsaved > keep) line(L"endlocal"); return 1;
}

// ---- 바깥 프로그램 ----
static int locate(wchar_t *name, wchar_t *o) { static const wchar_t *const ext[] = {L"", L".com", L".exe", L".bat", L".cmd"}; for (int i = 0; i < 5; i++) { if (!i && !wcschr(name, '.')) continue; if (wcspbrk(name, L"\\/:")) { wcscpy(o, name); wcscat(o, ext[i]); if (GetFileAttributesW(o) != -1 && !is_dir(o)) return 1; } else if (SearchPathW(NULL, name, ext[i], MAX_PATH, o, NULL) && !is_dir(o)) return 1; } return 0; }
static HANDLE launch(wchar_t *cmd, wchar_t *path, DWORD fl) {
  STARTUPINFOW si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdInput = io[0]; si.hStdOutput = io[1]; si.hStdError = io[2];
  HANDLE keep[3]; for (int i = 0; i < 3; i++) { if (!DuplicateHandle((HANDLE)-1, io[i], (HANDLE)-1, &keep[i], 0, 1, 2)) keep[i] = io[i]; } si.hStdInput = keep[0]; si.hStdOutput = keep[1]; si.hStdError = keep[2];
  int ok = CreateProcessW(path, cmd, NULL, NULL, 1, fl, NULL, NULL, &si, &pi); DWORD e = GetLastError(); for (int i = 0; i < 3; i++) if (keep[i] != io[i]) CloseHandle(keep[i]);
  if (!ok) { if (e == 193) grumble(L"%ls is not a valid Win32 application.\r\n", path ? path : cmd); else fail(e); code = 9009; return NULL; } CloseHandle(pi.hThread); return pi.hProcess;
}
static int finish(HANDLE h) { DWORD c = 1; if (!h) return code; WaitForSingleObject(h, INFINITE); GetExitCodeProcess(h, &c); CloseHandle(h); return code = c; }
static int is_gui(const wchar_t *p) { HANDLE h = CreateFileW(p, GENERIC_READ, 3, NULL, 3, 0, NULL); if (h == INVALID_HANDLE_VALUE) return 0; unsigned char b[1024] = {0}; DWORD n; ReadFile(h, b, 1024, &n, NULL); CloseHandle(h); DWORD pe = *(DWORD *)(b + 60); return pe < 900 && b[pe + 92] == 2; }
static void external(wchar_t *s, int wait) {
  wchar_t name[1024], path[MAX_PATH], *p = s; int q = 0, k = 0; while (*p && k < 1023 && (q || !wcschr(L" \t/,;=", *p))) { if (*p == '"') q = !q; else name[k++] = *p; p++; } name[k] = 0; if (!k) return;
  if (!locate(name, path)) { grumble(L"'%ls' is not recognized as an internal or external command,\r\noperable program or batch file.\r\n", name); code = 9009; return; }
  wchar_t *x = wcsrchr(path, '.'); if (x && (!_wcsicmp(x, L".bat") || !_wcsicmp(x, L".cmd")) && wait) { int up = batch != NULL; play(path, p, NULL); if (up && wait == 1) { batch->at += strlen(batch->at); leave_batch = 1; } return; }
  if (x && !_wcsicmp(x, L".js")) { HMODULE m = LoadLibraryW(L"shell32.dll"); int (WINAPI *open)(HWND, const wchar_t *, const wchar_t *, const wchar_t *, const wchar_t *, int) = (void *)GetProcAddress(m, "ShellExecuteW"); while (*p == ' ') p++; code = open(NULL, NULL, path, p, NULL, 1) > 32 ? 0 : 1; return; } // 스크립트는 셸이 실행기를 찾아 켠다
  HANDLE h = launch(_wcsdup(s), path, wait ? 0 : 16); if (wait && (batch || !is_gui(path) || wait == 3)) finish(h); else if (h) CloseHandle(h), code = 0;
}
static void do_start(wchar_t *s) {
  while (*s == ' ') s++; if (*s == '"') { wchar_t *e = wcschr(s + 1, '"'); if (e) { s = e + 1; } } int wait = 0;
  for (;;) { while (*s == ' ') s++; if (*s != '/') break; if (!_wcsnicmp(s, L"/w", 2)) wait = 3; if (!_wcsnicmp(s, L"/d", 2)) { s += 2; while (*s == ' ') s++; if (*s == '"') { s++; while (*s && *s != '"') s++; } } while (*s && *s != ' ') s++; }
  wchar_t name[1024], path[MAX_PATH]; int k = 0, q = 0; for (wchar_t *p = s; *p && k < 1023 && (q || *p != ' '); p++) if (*p == '"') q = !q; else name[k++] = *p; name[k] = 0;
  wchar_t *x = wcsrchr(name, '.'); if (!k) return;
  if (locate(name, path) && (x = wcsrchr(path, '.')) && (!_wcsicmp(x, L".exe") || !_wcsicmp(x, L".com") || !_wcsicmp(x, L".bat") || !_wcsicmp(x, L".cmd"))) { external(s, wait); return; }
  HMODULE m = LoadLibraryW(L"shell32.dll"); int (WINAPI *open)(HWND, const wchar_t *, const wchar_t *, const wchar_t *, const wchar_t *, int) = (void *)GetProcAddress(m, "ShellExecuteW"); if (open(NULL, NULL, name, NULL, NULL, 1) <= 32) fail(2); else code = 0; // 문서와 주소는 셸이 맡는다
}

// ---- 돌기 ----
static int compare(const wchar_t *a, const wchar_t *b, int fold) { wchar_t *x, *y; long i = wcstol(a, &x, 0), j = wcstol(b, &y, 0); if (*a && *b && !*x && !*y) return (i > j) - (i < j); return fold ? _wcsicmp(a, b) : wcscmp(a, b); }
static int holds(Node *n) {
  wchar_t *a = late(n->a), *b = n->b ? late(n->b) : L""; const wchar_t *c = n->cond; int r = 0;
  if (!_wcsicmp(c, L"exist")) { WIN32_FIND_DATAW d; bare(a); HANDLE h = FindFirstFileW(a, &d); r = h != INVALID_HANDLE_VALUE; if (r) FindClose(h); else r = GetFileAttributesW(a) != -1; }
  else if (!_wcsicmp(c, L"defined")) r = var(a) != NULL; else if (!_wcsicmp(c, L"errorlevel")) r = code >= _wtoi(a); else if (!wcscmp(c, L"==")) r = !(n->fold ? _wcsicmp(a, b) : wcscmp(a, b));
  else { int v = compare(a, b, n->fold); r = !_wcsicmp(c, L"equ") ? v == 0 : !_wcsicmp(c, L"neq") ? v != 0 : !_wcsicmp(c, L"lss") ? v < 0 : !_wcsicmp(c, L"leq") ? v <= 0 : !_wcsicmp(c, L"gtr") ? v > 0 : v >= 0; }
  return r != n->not;
}
static void turn(Node *n, int k, const wchar_t *v) { if (quit || leave_batch) return; lstrcpynW(forvar[k], v, 512); foron[k] = 1; run(n->l); }
static int for_file(const wchar_t *p, WIN32_FIND_DATAW *d, void *v) { void **a = v; turn(a[0], (int)a[1], p); return 1; }
static void fields(Node *n, int k, wchar_t *l, const wchar_t *opt) { // for /f 한 줄
  wchar_t delims[64] = L" \t", toks[64] = L"1", eol = ';'; const wchar_t *p; if ((p = wcsstr(opt, L"delims="))) { int i = 0; for (p += 7; *p && *p != '"' && !(*p == ' ' && i) && i < 63; p++) delims[i++] = *p; delims[i] = 0; } if ((p = wcsstr(opt, L"tokens="))) { int i = 0; for (p += 7; *p && *p != ' ' && *p != '"' && i < 63; p++) toks[i++] = *p; toks[i] = 0; } if ((p = wcsstr(opt, L"eol="))) eol = p[4];
  if (*l == eol || !*l) return; wchar_t *t[64], *rest[65]; int nt = 0; wchar_t *s = _wcsdup(l), *orig = l;
  for (int i = 0; s[i] && nt < 63;) { while (s[i] && wcschr(delims, s[i])) i++; if (!s[i]) break; t[nt] = s + i; rest[nt++] = orig + i; while (s[i] && !wcschr(delims, s[i])) i++; if (s[i]) s[i++] = 0; }
  if (!nt) return; int slot = k; for (wchar_t *q = toks; *q;) { if (*q == '*') { int last = _wtoi(toks); while (nt > last && 0) ; wchar_t *z = L""; int i = q == toks ? 0 : slot - k; if (i < nt) z = rest[i]; lstrcpynW(forvar[slot], z, 512); foron[slot++] = 1; q++; continue; } int a = wcstol(q, &q, 10), b = a; if (*q == '-') b = wcstol(q + 1, &q, 10); for (int i = a; i <= b; i++) { lstrcpynW(forvar[slot], i >= 1 && i <= nt ? t[i - 1] : L"", 512); foron[slot++] = 1; } if (*q == ',') q++; else if (*q != '*') break; }
  if (!(toks[0] == '1' && 0)) { if (!quit && !leave_batch) run(n->l); }
}
static void do_for(Node *n) {
  wchar_t *t = late(n->text), *set = late(n->a), *v = wcschr(t, '%'); if (!v) return; while (v[1] == '%') v++; int k = v[1] & 127; wchar_t *opt = t; while (*opt == ' ') opt++;
  if (opt[0] == '/' && towlower(opt[1]) == 'l') { int a[3] = {0}, i = 0; for (wchar_t *p = wcstok(set, L", "); p && i < 3; p = wcstok(NULL, L", ")) a[i++] = _wtoi(p); for (int x = a[0]; a[1] >= 0 ? x <= a[2] : x >= a[2]; x += a[1]) { wchar_t b[16]; wsprintfW(b, L"%d", x); turn(n, k, b); if (quit || leave_batch || !a[1]) break; } }
  else if (opt[0] == '/' && towlower(opt[1]) == 'f') {
    int ub = wcsstr(opt, L"usebackq") != NULL; wchar_t *s = set; while (*s == ' ') s++; wchar_t *e = s + wcslen(s); while (e > s && e[-1] == ' ') *--e = 0; char *text = NULL; int len = 0;
    const wchar_t *sk = wcsstr(opt, L"skip="); int skip = sk ? _wtoi(sk + 5) : 0;
    if (*s == (ub ? '\'' : '"') && e > s + 1) { e[-1] = 0; fields(n, k, s + 1, opt); foron[k] = 0; return; }
    if (*s == (ub ? '`' : '\'') && e > s + 1) { // 명령의 출력
      e[-1] = 0; HANDLE r, w; SECURITY_ATTRIBUTES sa = {12, NULL, 1}; CreatePipe(&r, &w, &sa, 0); SetHandleInformation(r, 1, 0); wchar_t *c = malloc(2 * wcslen(s) + 64); wsprintfW(c, L"cmd /c %ls", s + 1); HANDLE was = io[1]; io[1] = w; HANDLE h = launch(c, _wgetenv(L"ComSpec"), 0); io[1] = was; CloseHandle(w);
      DWORD got; text = malloc(4096); while (ReadFile(r, text + len, 4000, &got, NULL) && got) { len += got; text = realloc(text, len + 4096); } CloseHandle(r); finish(h);
    } else { text = calloc(1, 1); for (wchar_t *f = s; *f;) { while (*f == ' ') f++; wchar_t *b = f; int q = 0; while (*f && (q || *f != ' ')) { if (*f == '"') q = !q; f++; } if (*f) *f++ = 0; HANDLE h = CreateFileW(bare(b), GENERIC_READ, 3, NULL, 3, 0, NULL); if (h == INVALID_HANDLE_VALUE) { grumble(L"The system cannot find the file %ls.\r\n", b); code = 1; continue; } DWORD z = GetFileSize(h, NULL), got; text = realloc(text, len + z + 2); ReadFile(h, text + len, z, &got, NULL); len += got; CloseHandle(h); } }
    text[len] = 0; static wchar_t b[8192]; for (char *p = text; *p;) { int i = 0; while (*p && *p != '\n') { if (*p != '\r' && i < 8191) b[i++] = (unsigned char)*p; p++; } if (*p) p++; b[i] = 0; if (skip-- > 0) continue; wchar_t *c = _wcsdup(b); fields(n, k, c, opt); free(c); if (quit || leave_batch) break; } free(text);
  } else {
    int dirs_only = opt[0] == '/' && towlower(opt[1]) == 'd', deep = opt[0] == '/' && towlower(opt[1]) == 'r'; void *a[2] = {n, (void *)k}; wchar_t root[1024] = L""; if (deep) { opt += 2; while (*opt == ' ') opt++; if (*opt != '%') { int i = 0, q = 0; while (*opt && (q || *opt != ' ')) { if (*opt == '"') q = !q; root[i++] = *opt++; } root[i] = 0; bare(root); } else GetCurrentDirectoryW(1024, root); }
    wchar_t *s = set; while (*s) { while (*s && wcschr(L" \t,;\n\r", *s)) s++; if (!*s) break; wchar_t *b = s; int q = 0; while (*s && (q || !wcschr(L" \t,;\n\r", *s))) { if (*s == '"') q = !q; s++; } if (*s) *s++ = 0; if (wcspbrk(b, L"*?")) each(deep ? join(root, bare(b)) : bare(b), deep, dirs_only ? 2 : 1, for_file, a); else turn(n, k, b); if (quit || leave_batch) break; }
  }
  foron[k] = 0;
}
static void command(wchar_t *s);
static void do_call(wchar_t *s) { while (*s == ' ') s++; if (*s == ':' && batch) { wchar_t l[128]; int k = 0; while (*s && *s != ' ' && k < 127) l[k++] = *s++; l[k] = 0; wchar_t p[MAX_PATH]; wcscpy(p, batch->path); play(p, s, l); } else { wchar_t *x = expand(s); wchar_t w[1024]; int k = 0; while (x[k] && x[k] != ' ' && k < 1000) w[k] = x[k], k++; w[k] = 0; wchar_t at[MAX_PATH]; wchar_t *e; if (locate(bare(w), at) && (e = wcsrchr(at, '.')) && (!_wcsicmp(e, L".bat") || !_wcsicmp(e, L".cmd"))) external(x, 2); else command(x); free(x); } }
static void do_exit(wchar_t *s) { while (*s == ' ') s++; int b = !_wcsnicmp(s, L"/b", 2); if (b) for (s += 2; *s == ' ';) s++; if (*s) code = _wtoi(s); if (b && batch) { batch->at += strlen(batch->at); leave_batch = 1; } else quit = 1; }
static void do_local(int on) { if (on) { if (nsaved < 16) { wchar_t *b = GetEnvironmentStringsW(), *p = b; while (*p) p += wcslen(p) + 1; int n = p - b + 1; saved[nsaved].env = memcpy(malloc(2 * n), b, 2 * n); GetCurrentDirectoryW(MAX_PATH, saved[nsaved].dir); saved[nsaved++].delayed = delayed; } return; } if (!nsaved) return; nsaved--; wchar_t *b = GetEnvironmentStringsW(), *all; int n; { wchar_t *p = b; while (*p) p += wcslen(p) + 1; n = p - b + 1; all = memcpy(malloc(2 * n), b, 2 * n); } for (int k = 0; k < 2; k++) for (wchar_t *p = k ? saved[nsaved].env : all; *p; p += wcslen(p) + 1) { wchar_t e[256]; wchar_t *q = wcschr(p + 1, '='); if (!q || *p == '=' || q - p > 250) continue; wcsncpy(e, p, q - p); e[q - p] = 0; SetEnvironmentVariableW(e, k ? q + 1 : NULL); } SetCurrentDirectoryW(saved[nsaved].dir); delayed = saved[nsaved].delayed; }
static void command(wchar_t *s) {
  while (*s && wcschr(L" \t,;=", *s)) s++; if (!*s) return;
  wchar_t w[64]; int k = 0; while (iswalpha(s[k]) && k < 63) w[k] = towlower(s[k]), k++; w[k] = 0; wchar_t *r = s + k;
  if (k && (!*r || !(iswalnum(*r) || wcschr(L"_-\"", *r)) || !wcscmp(w, L"echo"))) {
#define IS(n) (!wcscmp(w, n))
    int dotted = *r == '.' && r[1] && !wcschr(L" .\\", r[1]) && !IS(L"echo"); // cd.. 은 명령이고 set.exe는 파일이다
    if (!dotted) {
      if (IS(L"echo")) { if (*r) r++; wchar_t *t = r; while (*t == ' ') t++; int bareword = s[k] == ' ' || s[k] == 0; if (bareword && !_wcsnicmp(t, L"off", 3) && !t[3 + wcsspn(t + 3, L" ")]) echo_on = 0; else if (bareword && !_wcsnicmp(t, L"on", 2) && !t[2 + wcsspn(t + 2, L" ")]) echo_on = 1; else if (bareword && !*t) say(L"ECHO is %ls.\r\n", echo_on ? L"on" : L"off"); else { put_to(io[1], r); put_to(io[1], L"\r\n"); } return; }
      if (IS(L"set")) { do_set(r); return; } if (IS(L"cd") || IS(L"chdir")) { do_cd(r); return; } if (IS(L"md") || IS(L"mkdir")) { do_md(r); return; } if (IS(L"rd") || IS(L"rmdir")) { do_rd(r); return; } if (IS(L"del") || IS(L"erase")) { do_del(r); return; }
      if (IS(L"copy")) { do_copy(r, 0); return; } if (IS(L"move")) { do_copy(r, 1); return; } if (IS(L"ren") || IS(L"rename")) { do_ren(r); return; } if (IS(L"type")) { do_type(r); return; } if (IS(L"dir")) { do_dir(r); return; }
      if (IS(L"exit")) { do_exit(r); return; } if (IS(L"goto")) { do_goto(r); return; } if (IS(L"call")) { do_call(r); return; } if (IS(L"start")) { do_start(r); return; } if (IS(L"shift")) { if (batch && batch->n > 1) { memmove(batch->arg + 1, batch->arg + 2, 62 * 4); batch->n--; } return; }
      if (IS(L"setlocal")) { do_local(1); if (wcsstr(_wcslwr(r), L"enabledelayed")) delayed = 1; return; } if (IS(L"endlocal")) { do_local(0); return; } if (IS(L"pushd")) { if (ndirs < 16) GetCurrentDirectoryW(MAX_PATH, dirs[ndirs++]); do_cd(r); return; } if (IS(L"popd")) { if (ndirs) SetCurrentDirectoryW(dirs[--ndirs]); return; }
      if (IS(L"ver")) { say(L"\r\nMicrosoft Windows [Version 6.1.7601]\r\n"); return; } if (IS(L"vol")) { say(L" Volume in drive C has no label.\r\n Volume Serial Number is 5A48-2026\r\n"); return; } if (IS(L"path")) { while (*r == ' ' || *r == '=') r++; if (*r) SetEnvironmentVariableW(L"PATH", r); else say(L"PATH=%ls\r\n", var(L"PATH")); return; }
      if (IS(L"date") || IS(L"time")) { say(L"%ls\r\n", var(w)); return; } if (IS(L"pause")) { say(L"Press any key to continue . . . \r\n"); wchar_t b[4]; read_line(b, 4); return; }
      if (IS(L"rem") || IS(L"title") || IS(L"color") || IS(L"cls") || IS(L"prompt") || IS(L"verify") || IS(L"break") || IS(L"assoc") || IS(L"ftype")) { code = 0; return; }
    }
  }
  external(s, 1);
}
static void run(Node *n) {
  if (!n || quit || leave_batch) return; HANDLE was[3]; memcpy(was, io, sizeof io); HANDLE mine[8]; int k = 0;
  for (Redir *r = n->re; r && k < 8; r = r->next) {
    if (r->how == 3) { int f = r->file[0] - '0'; if (f >= 0 && f < 3) io[r->fd] = io[f]; continue; }
    wchar_t *f = bare(late(r->file)); int nul = !_wcsicmp(f, L"nul"); HANDLE h = CreateFileW(nul ? L"NUL" : f, r->how ? GENERIC_WRITE : GENERIC_READ, 3, NULL, r->how == 0 || nul ? 3 : r->how == 1 ? 2 : 4, 128, NULL);
    if (h == INVALID_HANDLE_VALUE) { fail(GetLastError()); memcpy(io, was, sizeof io); while (k) CloseHandle(mine[--k]); return; } if (r->how == 2) SetFilePointer(h, 0, NULL, 2); io[r->fd] = mine[k++] = h;
  }
  switch (n->kind) {
    case CMD: { wchar_t *t = late(n->text), *o = t; for (wchar_t *p = t; *p; p++) if (*p != 1) *o++ = *p; *o = 0; command(t); free(t); break; }
    case BLOCK: run(n->l); break; case BOTH: run(n->l); run(n->r); break; case AND: run(n->l); if (!code) run(n->r); break; case OR: run(n->l); if (code) run(n->r); break;
    case IF: if (holds(n)) run(n->l); else run(n->r); break; case FOR: do_for(n); break;
    case PIPE: { HANDLE r, w; SECURITY_ATTRIBUTES sa = {12, NULL, 1}; CreatePipe(&r, &w, &sa, 0); int m = n->l->to - n->l->from; wchar_t *c = malloc(2 * m + 64); wcscpy(c, L"cmd /c "); wcsncat(c, n->l->from, m); io[1] = w; HANDLE h = launch(c, _wgetenv(L"ComSpec"), 0); io[1] = was[1]; CloseHandle(w); io[0] = r; run(n->r); io[0] = was[0]; CloseHandle(r); int keep = code; finish(h); code = keep; }
  }
  while (k) CloseHandle(mine[--k]); memcpy(io, was, sizeof io);
}
static void line(const wchar_t *s) { wchar_t *x = expand(s); P = x; int was = nest; nest = 0; Node *n = chain(); nest = was; run(n); /* 나무는 통로로 넘길 글을 가리키고 있어 그대로 둔다 */ }

int cmd_main(wchar_t *l) {
  for (int i = 0; i < 3; i++) io[i] = GetStdHandle(-10 - i);
  // 첫 낱말(cmd 자신)을 건너뛰고 스위치를 읽는다
  int q = 0; while (*l && (q || *l != ' ')) { if (*l == '"') q = !q; else if (*l == '/' && !q) break; l++; } int s = 0, c = 0;
  for (;;) { while (*l == ' ') l++; if (*l != '/' || c) break; wchar_t k = towlower(l[1]); if (k == 'c' || k == 'k' || k == 'r') c = 1; if (k == 's') s = 1; if (k == 'v') delayed = !wcsstr(_wcslwr(_wcsdup(l)), L"/v:off"); l += 2; if (c) break; while (*l && *l != ' ' && *l != '/') l++; }
  if (!c) { static wchar_t b[8192]; echo_on = 0; say(L"Microsoft Windows [Version 6.1.7601]\r\n"); for (;;) { wchar_t d[1024]; GetCurrentDirectoryW(1024, d); say(L"\r\n%ls>", d); if (quit || !read_line(b, 8192)) break; line(b); if (quit) break; } return code; }
  while (*l == ' ') l++; l = _wcsdup(l); int n = wcslen(l); while (n && l[n - 1] == ' ') l[--n] = 0;
  // 따옴표로 시작하면, 꼭 두 개뿐이고 그 안이 실행 파일일 때만 그대로 두고, 아니면 맨 앞과 맨 뒤의 것을 벗긴다
  if (*l == '"') { int nq = 0; for (wchar_t *p = l; *p; p++) nq += *p == '"'; wchar_t in[1024], path[MAX_PATH]; wchar_t *e = wcschr(l + 1, '"'); int keep = 0; if (!s && nq == 2 && e && e - l < 1000 && !wcspbrk(l, L"&<>()@^|")) { wcsncpy(in, l + 1, e - l - 1); in[e - l - 1] = 0; keep = wcschr(in, ' ') && locate(in, path); if (!keep && locate(in, path)) keep = 1; } if (!keep) { wchar_t *z = wcsrchr(l + 1, '"'); if (z) memmove(z, z + 1, 2 * wcslen(z)); l++; } }
  line(l); return code;
}
