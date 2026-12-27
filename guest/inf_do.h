// INF에 적힌 대로 설치하기. 파일은 한 줄로 세워 두었다가 한꺼번에 옮기고, 하나하나를 프로그램에 알린다.
#pragma once

enum { OP_COPY, OP_RENAME, OP_DELETE };
enum { SAY_START = 1, SAY_END, SAY_SUBSTART, SAY_SUBEND, SAY_DELETE, SAY_DELETED, SAY_DELETE_BAD, SAY_RENAME, SAY_RENAMED, SAY_RENAME_BAD, SAY_COPY, SAY_COPIED, SAY_COPY_BAD, SAY_MEDIA };
enum { ANS_ABORT, ANS_DO, ANS_SKIP };
typedef u32 (STD *Say)(void *, u32, uptr, uptr);
typedef struct Media { struct Media *next; wch *root, *desc, *tag; int ready; } Media; // 설치 디스크 한 장
typedef struct Job { struct Job *next; int op; wch *from, *to; u32 style; Media *disk; } Job;
typedef struct { u32 magic; Job *first[3], **last[3]; u32 n[3], flags; Media *disks; } Queue;
typedef struct { const void *to, *from; u32 error, flags; } Paths; // FILEPATHS
typedef struct { Say f; void *arg; int uni; } Ear;
#define MAGIC 0x51495a

static u32 say(const Ear *e, u32 what, const wch *to, const wch *from, u32 err) {
  if (!e->f) return ANS_DO;
  if (what < SAY_DELETE) return e->f(e->arg, what, (u32)to, (u32)from);
  if (!from) from = L"";
  Paths p = {to, from, err, 0};
  if (!e->uni) { p.to = narrow(to); p.from = narrow(from); }
  u32 r = e->f(e->arg, what, (u32)&p, what == SAY_DELETE || what == SAY_RENAME || what == SAY_COPY ? (what - SAY_DELETE) / 3 == 0 ? OP_DELETE : what == SAY_RENAME ? OP_RENAME : OP_COPY : 0);
  if (!e->uni) { release((void *)p.to); release((void *)p.from); }
  return r;
}
/** 파일을 둘 폴더를 위에서부터 만든다 */
static void folders(const wch *path) {
  wch *b = copy_of(path);
  for (u32 i = 3; b[i]; i++) if (b[i] == '\\') { b[i] = 0; CreateDirectoryW(b, NULL); b[i] = '\\'; }
  release(b);
}

Queue *API SetupOpenFileQueue(void) { Queue *q = alloc(sizeof *q); q->magic = MAGIC; for (int i = 0; i < 3; i++) q->last[i] = &q->first[i]; return q; }
#define QUE(q) if (!(q) || (q) == (Queue *)NOPE || (q)->magic != MAGIC) RET(6)
int API SetupCloseFileQueue(Queue *q) {
  QUE(q);
  for (int i = 0; i < 3; i++) for (Job *j = q->first[i], *n; j; j = n) { n = j->next; release(j->from); release(j->to); release(j); }
  for (Media *m = q->disks, *n; m; m = n) { n = m->next; release(m->root); release(m->desc); release(m->tag); release(m); }
  q->magic = 0;
  release(q);
  return 1;
}
static int push(Queue *q, int op, wch *from, wch *to, u32 style) {
  QUE(q);
  Job *j = alloc(sizeof *j);
  *j = (Job){NULL, op, from, to, style};
  *q->last[op] = j; q->last[op] = &j->next; q->n[op]++;
  return 1;
}
static int alike(const wch *a, const wch *b) { return a == b || a && b && same(a, b); }
static Media *disk_of(Queue *q, const wch *root, const wch *desc, const wch *tag) {
  Media **p = &q->disks;
  for (; *p; p = &(*p)->next) if (alike((*p)->root, root) && alike((*p)->desc, desc) && alike((*p)->tag, tag)) return *p;
  *p = alloc(sizeof **p);
  (*p)->root = copy_of(root); (*p)->desc = desc ? copy_of(desc) : NULL; (*p)->tag = tag ? copy_of(tag) : NULL;
  return *p;
}
int API SetupQueueCopyW(Queue *q, const wch *root, const wch *path, const wch *file, const wch *desc, const wch *tag, const wch *dir, const wch *name, u32 style) {
  QUE(q);
  wch *a = joined(root ? root : L"", path ? path : L""), *from = joined(a, file);
  release(a);
  push(q, OP_COPY, from, joined(dir ? dir : L"", name ? name : file), style);
  for (Job *j = q->first[OP_COPY]; j; j = j->next) if (!j->next) j->disk = disk_of(q, root ? root : L"", desc, tag);
  return 1;
}
int API SetupQueueCopyIndirectW(const uptr *p) { return SetupQueueCopyW((Queue *)p[1], (wch *)p[2], (wch *)p[3], (wch *)p[4], (wch *)p[5], (wch *)p[6], (wch *)p[7], (wch *)p[8], p[9]); }
int API SetupQueueDefaultCopyW(Queue *q, Inf *f, const wch *root, const wch *file, const wch *name, u32 style) {
  QUE(q);
  wch *d = target_of(f, NULL);
  int r = SetupQueueCopyW(q, root ? root : f->dir, NULL, file, NULL, NULL, d, name, style);
  release(d);
  return r;
}
int API SetupQueueDeleteW(Queue *q, const wch *dir, const wch *file) { return push(q, OP_DELETE, NULL, file ? joined(dir, file) : copy_of(dir), 0); }
int API SetupQueueRenameW(Queue *q, const wch *dir, const wch *from, const wch *to_dir, const wch *to) { return push(q, OP_RENAME, from ? joined(dir, from) : copy_of(dir), joined(to_dir ? to_dir : dir, to), 0); }
int API SetupQueueCopyA(Queue *q, const char *root, const char *path, const char *file, const char *desc, const char *tag, const char *dir, const char *name, u32 style) {
  wch *w[] = {wide(root), wide(path), wide(file), wide(dir), wide(name)};
  int r = SetupQueueCopyW(q, w[0], w[1], w[2], NULL, NULL, w[3], w[4], style);
  for (int i = 0; i < 5; i++) release(w[i]);
  return r;
}
int API SetupQueueCopyIndirectA(const uptr *p) { return SetupQueueCopyA((Queue *)p[1], (char *)p[2], (char *)p[3], (char *)p[4], (char *)p[5], (char *)p[6], (char *)p[7], (char *)p[8], p[9]); }
int API SetupQueueDefaultCopyA(Queue *q, Inf *f, const char *root, const char *file, const char *name, u32 style) { wch *a = wide(root), *b = wide(file), *c = wide(name); int r = SetupQueueDefaultCopyW(q, f, a, b, c, style); release(a); release(b); release(c); return r; }
int API SetupQueueDeleteA(Queue *q, const char *dir, const char *file) { wch *a = wide(dir), *b = wide(file); int r = SetupQueueDeleteW(q, a, b); release(a); release(b); return r; }
int API SetupQueueRenameA(Queue *q, const char *dir, const char *from, const char *to_dir, const char *to) { wch *a = wide(dir), *b = wide(from), *c = wide(to_dir), *d = wide(to); int r = SetupQueueRenameW(q, a, b, c, d); release(a); release(b); release(c); release(d); return r; }
int API SetupGetFileQueueCount(Queue *q, u32 op, u32 *n) { QUE(q); if (op > 2) RET(87); *n = q->n[op]; return 1; }
int API SetupGetFileQueueFlags(Queue *q, u32 *f) { QUE(q); *f = q->flags; return 1; }
int API SetupSetFileQueueFlags(Queue *q, u32 mask, u32 f) { QUE(q); q->flags = q->flags & ~mask | f & mask; return 1; }

/** 옮기기. 이미 있는 파일을 덮지 말라는 조건은 style로 온다 */
static u32 copy_one(const wch *from, const wch *to, u32 style) {
  folders(to);
  u32 there = GetFileAttributesW(to);
  if (there != ~0u && style & 0x8) return 0;     // SP_COPY_NOOVERWRITE
  if (there == ~0u && style & 0x400) return 0;   // SP_COPY_REPLACEONLY
  if (there != ~0u && there & 1) SetFileAttributesW(to, there & ~1);
  if (!CopyFileW(from, to, 0)) return GetLastError();
  if (style & 1) DeleteFileW(from);              // SP_COPY_DELETESOURCE
  return 0;
}
/** 다음 디스크를 넣어 달라고 한 번 묻는다. 프로그램이 다른 폴더를 알려 주면 그곳에서 찾는다 */
static u32 ask_disk(const Ear *e, Job *j) {
  Media *m = j->disk;
  if (!e->f || !m || m->ready) return ANS_DO;
  u32 i = lenw(j->from);
  while (i && j->from[i - 1] != '\\') i--;
  wch *dir = part(j->from, i ? i - 1 : 0), room[260] = {0};
  const void *v[6] = {NULL, m->tag, m->desc, dir, j->from + i, NULL}; // SOURCE_MEDIA
  char narrow_room[260] = {0};
  if (!e->uni) for (int x = 1; x < 5; x++) v[x] = narrow(v[x]);
  u32 r = e->f(e->arg, SAY_MEDIA, (u32)v, (u32)(e->uni ? (void *)room : (void *)narrow_room));
  if (!e->uni) { for (int x = 1; x < 5; x++) release((void *)v[x]); wch *w = wide(narrow_room); put_text(room, w, 260); release(w); }
  release(dir);
  if (r == 4 && *room) { release(m->root); m->root = copy_of(room); r = ANS_DO; }
  if (r == ANS_DO) m->ready = 1;
  return r;
}
static int commit(u32 owner, Queue *q, const Ear *ear) {
  static const u8 ORDER[] = {OP_DELETE, OP_RENAME, OP_COPY}, FIRST[] = {SAY_COPY, SAY_RENAME, SAY_DELETE};
  QUE(q);
  int ok = 1;
  if (!q->n[0] && !q->n[1] && !q->n[2]) return 1;
  if (!say(ear, SAY_START, (wch *)owner, NULL, 0)) RET(995);
  for (int k = 0; k < 3 && ok; k++) {
    int op = ORDER[k], what = FIRST[op];
    if (!q->n[op]) continue;
    if (!say(ear, SAY_SUBSTART, (wch *)op, (wch *)q->n[op], 0)) { SetLastError(995); ok = 0; break; }
    for (Job *j = q->first[op]; j && ok; j = j->next) {
      const wch *from = j->from, *to = j->to;
      u32 r = op == OP_COPY ? ask_disk(ear, j) : ANS_DO, e = 0;
      if (r == ANS_DO) r = say(ear, what, to, from, 0);
      if (r == ANS_ABORT) { SetLastError(995); ok = 0; break; }
      if (r == ANS_SKIP) continue;
      for (;;) {
        if (op == OP_DELETE) e = DeleteFileW(to) ? 0 : GetLastError();
        else if (op == OP_RENAME) { folders(to); e = MoveFileExW(from, to, 3) ? 0 : GetLastError(); }
        else e = copy_one(from, to, j->style);
        if (!e) break;
        r = say(ear, what + 2, to, from, e);
        if (r != ANS_DO || !ear->f) break; // ANS_DO는 여기서 "다시 해 보라"는 뜻이다
      }
      say(ear, what + 1, to, from, e);
      if (e && r == ANS_ABORT) { SetLastError(e); ok = 0; }
    }
    say(ear, SAY_SUBEND, (wch *)op, NULL, 0);
  }
  u32 e = GetLastError();
  say(ear, SAY_END, (wch *)ok, NULL, 0);
  SetLastError(ok ? 0 : e);
  return ok;
}
int API SetupCommitFileQueueW(u32 owner, Queue *q, Say f, void *arg) { Ear e = {f, arg, 1}; return commit(owner, q, &e); }
int API SetupCommitFileQueueA(u32 owner, Queue *q, Say f, void *arg) { Ear e = {f, arg, 0}; return commit(owner, q, &e); }
/** 줄에 선 파일을 훑어본다. 대상이 이미 있는지 보는 것(3)만 하고, 나머지는 있다고 하고 지나간다 */
static int scan(Queue *q, u32 flags, const Ear *e, u32 *res) {
  QUE(q);
  int all = 1;
  for (Job *j = q->first[OP_COPY]; j; j = j->next) {
    if (flags & 3 && GetFileAttributesW(j->to) == ~0u) all = 0;
    if (flags & 8 && e->f) { wch *t = j->to; void *p = e->uni ? (void *)copy_of(t) : (void *)narrow(t); u32 r = e->f(e->arg, 0xf, (u32)p, 0); release(p); if (r) { if (res) *res = 0; SetLastError(r); return 0; } }
  }
  if (res) *res = flags & 3 ? all : 1;
  return 1;
}
int API SetupScanFileQueueW(Queue *q, u32 flags, u32 wnd, Say f, void *arg, u32 *res) { Ear e = {f, arg, 1}; return scan(q, flags, &e, res); }
int API SetupScanFileQueueA(Queue *q, u32 flags, u32 wnd, Say f, void *arg, u32 *res) { Ear e = {f, arg, 0}; return scan(q, flags, &e, res); }

// ---- 프로그램이 따로 만들지 않았을 때 쓰는 기본 알림. 창은 띄우지 않고 실패만 조용히 넘긴다 ----

typedef struct { u32 magic, owner, alt, msg; } Keep;
void *API SetupInitDefaultQueueCallbackEx(u32 owner, u32 alt, u32 msg, u32 a, void *b) { Keep *k = alloc(sizeof *k); *k = (Keep){0x43515053, owner, alt, msg}; return k; }
void *API SetupInitDefaultQueueCallback(u32 owner) { return SetupInitDefaultQueueCallbackEx(owner, 0, 0, 0, NULL); }
void API SetupTermDefaultQueueCallback(void *p) { release(p); }
u32 API SetupDefaultQueueCallbackW(Keep *k, u32 what, u32 a, u32 b) {
  switch (what) {
    case SAY_START: case SAY_SUBSTART: case SAY_DELETE: case SAY_RENAME: case SAY_COPY: return 1;
    case SAY_DELETE_BAD: { u32 e = ((Paths *)a)->error; if (e == 2 || e == 3) return ANS_SKIP; }
    case SAY_RENAME_BAD: case SAY_COPY_BAD: SetLastError(((Paths *)a)->error); return ANS_ABORT;
    case SAY_MEDIA: return ANS_ABORT;
  }
  return 0;
}
u32 API SetupDefaultQueueCallbackA(Keep *k, u32 what, u32 a, u32 b) { return SetupDefaultQueueCallbackW(k, what, a, b); }

// ---- 구역에 적힌 파일들 ----

/** 설치 원본에서 그 파일이 든 폴더. [SourceDisksFiles]의 "파일 = 디스크, 폴더"와 [SourceDisksNames]의 넷째 칸을 이어 붙인다 */
static wch *source_dir(Inf *f, const wch *root, const wch *file, wch **desc, wch **tag) {
  static const wch *FILES[] = {L"SourceDisksFiles.x86", L"SourceDisksFiles"}, *DISKS[] = {L"SourceDisksNames.x86", L"SourceDisksNames"};
  wch *dir = copy_of(root ? root : f->dir);
  At c, d;
  if (desc) *desc = *tag = NULL;
  for (int i = 0; i < 2; i++) {
    if (!SetupFindFirstLineW(f, FILES[i], file, &c)) continue;
    wch *disk = cell(&c, 1), *sub = SetupGetFieldCount(&c) >= 2 ? cell(&c, 2) : NULL;
    for (int k = 0; k < 2 && disk; k++) if (SetupFindFirstLineW(f, DISKS[k], disk, &d)) {
      wch *more = SetupGetFieldCount(&d) >= 4 ? cell(&d, 4) : NULL;
      if (desc) { *desc = cell(&d, 1); *tag = SetupGetFieldCount(&d) >= 2 ? cell(&d, 2) : NULL; if (*tag && !**tag) { release(*tag); *tag = NULL; } }
      if (more) { wch *n = joined(dir, more); release(dir); release(more); dir = n; }
      break;
    }
    if (sub) { wch *n = joined(dir, sub); release(dir); release(sub); dir = n; }
    release(disk);
    break;
  }
  return dir;
}
int API SetupQueueCopySectionW(Queue *q, const wch *root, Inf *f, Inf *list, const wch *sec, u32 style) {
  At c;
  QUE(q);
  if (!list) list = f;
  if (!SetupFindFirstLineW(list, sec, NULL, &c)) return section(list, sec) != NULL;
  wch *to = target_of(f, sec);
  do { // "둘 이름, 원본 이름, , 조건"
    wch *name = cell(&c, SetupGetFieldCount(&c) >= 1 ? 1 : 0), *src = SetupGetFieldCount(&c) >= 2 ? cell(&c, 2) : NULL;
    int how = 0;
    if (SetupGetFieldCount(&c) >= 4) SetupGetIntField(&c, 4, &how);
    const wch *from = src && *src ? src : name;
    if (name && *name) {
      wch *desc, *tag, *dir = source_dir(f, root, from, &desc, &tag);
      SetupQueueCopyW(q, dir, NULL, from, desc, tag, to, name, style | (how & 0x10 ? 0x8 : 0) | (how & 0x400 ? 0x400 : 0));
      release(dir); release(desc); release(tag);
    }
    release(name); release(src);
  } while (SetupFindNextLine(&c, &c));
  release(to);
  return 1;
}
int API SetupQueueDeleteSectionW(Queue *q, Inf *f, Inf *list, const wch *sec) {
  At c;
  QUE(q);
  if (!list) list = f;
  if (!SetupFindFirstLineW(list, sec, NULL, &c)) return section(list, sec) != NULL;
  wch *to = target_of(f, sec);
  do { wch *n = cell(&c, SetupGetFieldCount(&c) >= 1 ? 1 : 0); if (n && *n) SetupQueueDeleteW(q, to, n); release(n); } while (SetupFindNextLine(&c, &c));
  release(to);
  return 1;
}
int API SetupQueueRenameSectionW(Queue *q, Inf *f, Inf *list, const wch *sec) { // "새 이름, 옛 이름"
  At c;
  QUE(q);
  if (!list) list = f;
  if (!SetupFindFirstLineW(list, sec, NULL, &c)) return section(list, sec) != NULL;
  wch *dir = target_of(f, sec);
  do { wch *a = cell(&c, 1), *b = cell(&c, 2); if (a && b) SetupQueueRenameW(q, dir, b, NULL, a); release(a); release(b); } while (SetupFindNextLine(&c, &c));
  release(dir);
  return 1;
}
int API SetupQueueCopySectionA(Queue *q, const char *root, Inf *f, Inf *list, const char *sec, u32 style) { wch *r = wide(root), *s = wide(sec); int k = SetupQueueCopySectionW(q, r, f, list, s, style); release(r); release(s); return k; }
int API SetupQueueDeleteSectionA(Queue *q, Inf *f, Inf *list, const char *sec) { wch *s = wide(sec); int k = SetupQueueDeleteSectionW(q, f, list, s); release(s); return k; }
int API SetupQueueRenameSectionA(Queue *q, Inf *f, Inf *list, const char *sec) { wch *s = wide(sec); int k = SetupQueueRenameSectionW(q, f, list, s); release(s); return k; }

// ---- 레지스트리와 설정 파일 ----

typedef struct { Inf *f, *layout; Queue *q; const wch *root; u32 style, hkr; } Work;

static u32 root_of(const wch *s, u32 hkr) {
  static const struct { const wch *n; u32 h; } R[] = {{L"HKCR", 0x80000000}, {L"HKCU", 0x80000001}, {L"HKLM", 0x80000002}, {L"HKU", 0x80000003}};
  for (int i = 0; i < 4; i++) if (same(s, R[i].n)) return R[i].h;
  return same(s, L"HKR") ? hkr : 0;
}
/** "HKLM, 자리, 이름, 종류, 값…" 한 줄 */
static int reg_line(const At *c, u32 hkr, int del) {
  wch *r = cell(c, 1), *key = SetupGetFieldCount(c) >= 2 ? cell(c, 2) : copy_of(L""), *name = SetupGetFieldCount(c) >= 3 ? cell(c, 3) : NULL;
  int flags = 0, ok = 1;
  uptr h; u32 root = r ? root_of(r, hkr) : 0, e;
  if (SetupGetFieldCount(c) >= 4) SetupGetIntField(c, 4, &flags);
  if (!root) goto out;
  if (del) {
    if (!name) SHDeleteKeyW(root, key);
    else if (!RegOpenKeyExW(root, key, 0, 0x2001f, &h)) { RegDeleteValueW(h, *name ? name : NULL); RegCloseKey(h); }
    goto out;
  }
  if (flags & 4) { // 값이나 키를 지우라는 줄
    if (!RegOpenKeyExW(root, key, 0, 0x2001f, &h)) { if (name) RegDeleteValueW(h, *name ? name : NULL); RegCloseKey(h); }
    if (!name) SHDeleteKeyW(root, key);
    goto out;
  }
  if (flags & 0x20) { if (RegOpenKeyExW(root, key, 0, 0x2001f, &h)) goto out; } // 이미 있을 때만 고친다
  else if ((e = RegCreateKeyExW(root, key, 0, NULL, 0, 0xf003f, NULL, &h, NULL))) { SetLastError(e); ok = 0; goto out; }
  if (!(flags & 0x10)) {
    const wch *n = name && *name ? name : NULL;
    int there = !RegQueryValueExW(h, n, NULL, NULL, NULL, NULL);
    if (!(flags & 2 && there) && !(flags & 0x20 && !there) && (name || SetupGetFieldCount(c) >= 5)) {
      u32 kind = flags & 0xffff0001, need = 0;
      if (kind == 0 || kind == 0x20000) { wch *v = SetupGetFieldCount(c) >= 5 ? cell(c, 5) : copy_of(L""); RegSetValueExW(h, n, 0, kind ? 2 : 1, v, 2 * lenw(v) + 2); release(v); }
      else if (kind == 0x10000) {
        if (SetupGetFieldCount(c) >= 5) SetupGetMultiSzFieldW(c, 5, NULL, 0, &need);
        if (!need) need = 1;
        wch *v = alloc(2 * need + 2);
        if (SetupGetFieldCount(c) >= 5) SetupGetMultiSzFieldW(c, 5, v, need, NULL);
        u32 have = 0;
        if (flags & 8 && !RegQueryValueExW(h, n, NULL, NULL, NULL, &have) && have > 2) { // 있던 묶음에 없는 것만 뒤에 붙인다
          wch *old = alloc(have + 2 * need + 4);
          RegQueryValueExW(h, n, NULL, NULL, old, &have);
          u32 at = have / 2 - 1; // 마지막 0의 자리
          for (wch *s = v; *s; s += lenw(s) + 1) { int dup = 0; for (wch *o = old; *o; o += lenw(o) + 1) dup |= same(o, s); if (!dup) { memcpy(old + at, s, 2 * lenw(s) + 2); at += lenw(s) + 1; old[at] = 0; } }
          RegSetValueExW(h, n, 0, 7, old, 2 * at + 2);
          release(old);
        } else RegSetValueExW(h, n, 0, 7, v, 2 * need);
        release(v);
      } else if (kind == 0x10001 && SetupGetFieldCount(c) <= 5) { int v = 0; if (SetupGetFieldCount(c) >= 5) SetupGetIntField(c, 5, &v); RegSetValueExW(h, n, 0, 4, &v, 4); }
      else { // 바이트를 하나씩 적은 값
        if (SetupGetFieldCount(c) >= 5) SetupGetBinaryField(c, 5, NULL, 0, &need);
        u8 *v = alloc(need + 1);
        if (need) SetupGetBinaryField(c, 5, v, need, NULL);
        RegSetValueExW(h, n, 0, kind == 1 ? 3 : kind == 0x10001 ? 4 : kind == 0x20001 ? 0 : kind >> 16, v, need);
        release(v);
      }
    }
  }
  RegCloseKey(h);
out:
  release(r); release(key); release(name);
  return ok;
}
/** "파일, 구역, 옛 줄, 새 줄" */
static int ini_line(const At *c) {
  u32 n = SetupGetFieldCount(c);
  wch *file = cell(c, 1), *sec = n >= 2 ? cell(c, 2) : NULL, *old = n >= 3 ? cell(c, 3) : NULL, *now = n >= 4 ? cell(c, 4) : NULL;
#define SPLIT(s) wch *v_##s = NULL; if (s) for (wch *p = s; *p; p++) if (*p == '=') { *p = 0; v_##s = p + 1; break; }
  if (file && sec) {
    SPLIT(old) SPLIT(now)
    if (old && *old && !(now && same(old, now))) WritePrivateProfileStringW(sec, old, NULL, file);
    if (now && *now) WritePrivateProfileStringW(sec, now, v_now ? v_now : L"", file);
  }
  release(file); release(sec); release(old); release(now);
  return 1;
}
/** 구역 안에서 "이름 = 구역, 구역, …"인 줄을 모두 찾아, 가리키는 구역마다 일을 시킨다 */
static int each_section(Work *w, const wch *sec, const wch *key, int (*f)(Work *, const wch *)) {
  At c;
  int ok = 1;
  if (SetupFindFirstLineW(w->f, sec, key, &c)) do {
    for (u32 i = 1, n = SetupGetFieldCount(&c); i <= n && ok; i++) { wch *s = cell(&c, i); if (s && *s) ok = f(w, s); release(s); }
  } while (ok && find_next(&c, key, &c));
  return ok;
}
static int each_line(Work *w, const wch *sec, int (*f)(Work *, const At *)) { At c; int ok = 1; if (SetupFindFirstLineW(w->f, sec, NULL, &c)) do ok = f(w, &c); while (ok && find_next(&c, NULL, &c)); return ok; }
static int add_reg(Work *w, const At *c) { return reg_line(c, w->hkr, 0); }
static int del_reg(Work *w, const At *c) { return reg_line(c, w->hkr, 1); }
static int up_ini(Work *w, const At *c) { return ini_line(c); }
static int do_add(Work *w, const wch *s) { return each_line(w, s, add_reg); }
static int do_del(Work *w, const wch *s) { return each_line(w, s, del_reg); }
static int do_ini(Work *w, const wch *s) { return each_line(w, s, up_ini); }
static int do_copy(Work *w, const wch *s) {
  if (*s != '@') return SetupQueueCopySectionW(w->q, w->root, w->layout, w->f, s, w->style);
  wch *desc, *tag, *dir = source_dir(w->layout, w->root, s + 1, &desc, &tag), *to = target_of(w->f, NULL); // "@파일"은 구역 없이 파일 하나를 바로 적은 것
  int r = SetupQueueCopyW(w->q, dir, NULL, s + 1, desc, tag, to, s + 1, w->style);
  release(dir); release(to); release(desc); release(tag);
  return r;
}
static int do_erase(Work *w, const wch *s) { return SetupQueueDeleteSectionW(w->q, w->layout, w->f, s); }
static int do_rename(Work *w, const wch *s) { return SetupQueueRenameSectionW(w->q, w->layout, w->f, s); }

int API SetupInstallFilesFromInfSectionW(Inf *f, Inf *layout, Queue *q, const wch *sec, const wch *root, u32 style) {
  Work w = {f, layout ? layout : f, q, root, style, 0};
  return each_section(&w, sec, L"DelFiles", do_erase) && each_section(&w, sec, L"RenFiles", do_rename) && each_section(&w, sec, L"CopyFiles", do_copy);
}
static int install(u32 owner, Inf *f, const wch *sec, u32 flags, u32 hkr, const wch *root, u32 style, const Ear *ear) {
  if (!f || f == (Inf *)NOPE) RET(6);
  Work w = {f, f, NULL, root, style, hkr};
  if (flags & 0x10) {
    Queue *q = SetupOpenFileQueue();
    int ok = SetupInstallFilesFromInfSectionW(f, NULL, q, sec, root, style) && commit(owner, q, ear);
    u32 e = GetLastError();
    SetupCloseFileQueue(q);
    if (!ok) RET(e);
  }
  if (flags & 2 && !each_section(&w, sec, L"UpdateInis", do_ini)) return 0;
  if (flags & 4 && !(each_section(&w, sec, L"DelReg", do_del) && each_section(&w, sec, L"AddReg", do_add))) return 0;
  SetLastError(0);
  return 1;
}
int API SetupInstallFromInfSectionW(u32 owner, Inf *f, const wch *sec, u32 flags, u32 hkr, const wch *root, u32 style, Say say, void *arg, u32 set, void *dev) { Ear e = {say, arg, 1}; return install(owner, f, sec, flags, hkr, root, style, &e); }
int API SetupInstallFromInfSectionA(u32 owner, Inf *f, const char *sec, u32 flags, u32 hkr, const char *root, u32 style, Say say, void *arg, u32 set, void *dev) { Ear e = {say, arg, 0}; wch *s = wide(sec), *r = wide(root); int k = install(owner, f, s, flags, hkr, r, style, &e); release(s); release(r); return k; }
int API SetupInstallFilesFromInfSectionA(Inf *f, Inf *layout, Queue *q, const char *sec, const char *root, u32 style) { wch *s = wide(sec), *r = wide(root); int k = SetupInstallFilesFromInfSectionW(f, layout, q, s, r, style); release(s); release(r); return k; }
/** rundll32로 부르는 길. "구역 번호 파일" */
void API InstallHinfSectionW(u32 wnd, u32 inst, const wch *cmd, int show) {
  const wch *p = cmd, *a = p;
  while (*p && *p != ' ') p++;
  wch *sec = part(a, p - a);
  while (*p == ' ') p++;
  while (*p && *p != ' ') p++;
  while (*p == ' ') p++;
  Inf *f = inf_open(p, NULL, 2, NULL);
  if (f) {
    void *k = SetupInitDefaultQueueCallback(wnd);
    static const wch *TAIL[] = {L".ntx86", L".nt", L""}; // 이 윈도우에 맞는 구역이 따로 있으면 그것이 먼저다
    for (int i = 0; i < 3; i++) {
      wch n[300]; put_text(n, sec, 260); put_text(n + lenw(n), TAIL[i], 20);
      if (section(f, n)) { SetupInstallFromInfSectionW(wnd, f, n, 0x1f, 0, NULL, 0, (Say)SetupDefaultQueueCallbackW, k, ~0u, NULL); break; }
    }
    SetupTermDefaultQueueCallback(k);
    inf_free(f);
  }
  release(sec);
}
void API InstallHinfSectionA(u32 wnd, u32 inst, const char *cmd, int show) { wch *w = wide(cmd); InstallHinfSectionW(wnd, inst, w, show); release(w); }
void API InstallHinfSection(u32 wnd, u32 inst, const char *cmd, int show) { InstallHinfSectionA(wnd, inst, cmd, show); }

/** 파일 하나만 옮긴다. INF의 줄로 줄 수도, 이름으로 줄 수도 있다 */
int API SetupInstallFileExW(Inf *f, const At *c, const wch *src, const wch *root, const wch *to, u32 style, Say say_, void *arg, int *busy) {
  Ear ear = {say_, arg, 1};
  if (busy) *busy = 0;
  wch *from, *name = NULL, *dir = NULL;
  if (c) {
    name = cell(c, 1);
    wch *s = SetupGetFieldCount(c) >= 2 ? cell(c, 2) : NULL;
    if (!name) { release(s); return 0; }
    const wch *file = s && *s ? s : name;
    dir = source_dir(c->first, root, file, NULL, NULL);
    from = joined(dir, file);
    release(dir); release(s);
    dir = target_of(c->first, c->inf->s[c->sec].name);
    to = joined(dir, name);
    release(dir); release(name);
  } else { from = root ? joined(root, src) : copy_of(src); to = copy_of(to); }
  u32 e = say(&ear, SAY_COPY, to, from, 0) == ANS_DO ? copy_one(from, to, style) : 995;
  if (e && e != 995) say(&ear, SAY_COPY_BAD, to, from, e);
  if (e != 995) say(&ear, SAY_COPIED, to, from, e);
  release(from); release((void *)to);
  SetLastError(e);
  return !e;
}
int API SetupInstallFileW(Inf *f, const At *c, const wch *src, const wch *root, const wch *to, u32 style, Say s, void *arg) { return SetupInstallFileExW(f, c, src, root, to, style, s, arg, NULL); }
int API SetupInstallFileExA(Inf *f, const At *c, const char *src, const char *root, const char *to, u32 style, Say s, void *arg, int *busy) { wch *a = wide(src), *b = wide(root), *d = wide(to); int r = SetupInstallFileExW(f, c, a, b, d, style, s, arg, busy); release(a); release(b); release(d); return r; }
int API SetupInstallFileA(Inf *f, const At *c, const char *src, const char *root, const char *to, u32 style, Say s, void *arg) { return SetupInstallFileExA(f, c, src, root, to, style, s, arg, NULL); }
