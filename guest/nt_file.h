// 파일의 나머지: 이름 바꾸기와 지우기, 폴더 훑기, 열지 않고 속성 보기
#pragma once
int K SetFileInformationByHandle(u32, u32, void *, u32);
u32 K FindFirstFileW(const wch *, void *);
int K FindNextFileW(u32, void *);
int K FindClose(u32);
int K GetFileAttributesExW(const wch *, u32, void *);
int K LockFileEx(u32, u32, u32, u32, u32, void *);
int K UnlockFileEx(u32, u32, u32, u32, void *);

u32 API NtSetInformationFile(u32 h, Io *io, u32 *p, u32 n, u32 kind) {
  typedef struct { u8 over; uptr root; u32 len; wch name[1]; } New; // FILE_RENAME_INFORMATION
  u32 e = 0; i64 to; u32 b[160];
  switch (kind) {
    case 4: e = SetFileInformationByHandle(h, 0, p, n) ? 0 : lost(); break; // 시각과 속성
    case 14: to = *(i64 *)p; e = SetFilePointerEx(h, to, NULL, 0) ? 0 : fail(); break; // 읽는 자리
    case 13: case 64: { u32 on = kind == 13 ? *(u8 *)p : *p & 1; e = SetFileInformationByHandle(h, 4, &on, 4) ? 0 : lost(); if (e == 0xC0000022) e = 0xC0000121; break; } // 닫을 때 지우기
    case 19: e = SetFileInformationByHandle(h, 5, p, 8) ? 0 : fail(); break;
    case 20: e = SetFileInformationByHandle(h, 6, p, 8) ? 0 : fail(); break; // 길이
    case 10: { // 이름 바꾸기. 폴더 없이 이름만 주면 있던 폴더 안에서 바꾼다
      New *q = (New *)p, *v = (New *)b; const wch *s = q->name; u32 k = q->len / 2, at = 0, root = q->root, c; wch ty[32], full[600], *t = v->name;
      for (u32 i = 0; i < k; i++) if (s[i] == '\\') at = 1;
      if (!at || root) {
        if (!ZhHandle(root ? root : h, ty, full, &c)) return BAD_HANDLE;
        u32 m = lenw(full), i = 0; if (!root) while (m && full[m - 1] != '\\') m--; else full[m++] = '\\';
        t[0] = 'C'; t[1] = ':'; for (i = 23; i < m && at + i - 23 < 250; i++) t[i - 21] = full[i]; // 앞의 \Device\HarddiskVolume1을 뗀다
        at = i - 21;
      } else { at = 0; if (k > 4 && s[1] == '?' && s[2] == '?') s += 4, k -= 4; }
      if (at + k > 300) return 0xC0000033;
      memcpy(t + at, s, 2 * k); *(u32 *)b = q->over; v->root = 0; v->len = 2 * (at + k);
      e = SetFileInformationByHandle(h, 3, b, __builtin_offsetof(New, name) + v->len) ? 0 : lost(); break;
    }
    case 16: break; // 쓰는 방식. 언제나 끝내고 돌아간다
    default: e = 0xC0000003;
  }
  if (io) { io->status = e; io->info = 0; }
  return e;
}
u32 API NtQueryAttributesFile(const Attr *a, u32 *o) {
  u32 d[9]; wch b[600];
  if (!a || !a->name) return BAD_PARAM;
  if (!GetFileAttributesExW(file_name(a, b, 600), 0, d)) return lost();
  memcpy(o, d + 1, 24); memcpy(o + 6, d + 5, 8); o[8] = d[0]; o[9] = 0;
  return 0;
}
u32 API NtQueryFullAttributesFile(const Attr *a, u32 *o) {
  u32 d[9]; wch b[600];
  if (!a || !a->name) return BAD_PARAM;
  if (!GetFileAttributesExW(file_name(a, b, 600), 0, d)) return lost();
  memcpy(o, d + 1, 24); memcpy(o + 6, d + 5, 8);
  o[8] = d[8] + 4095 & ~4095; o[9] = d[7]; o[10] = d[8]; o[11] = d[7]; o[12] = d[0]; o[13] = 0;
  return 0;
}
u32 API NtLockFile(u32 h, u32 ev, void *apc, void *arg, Io *io, const i64 *at, const i64 *n, u32 key, u8 now, u8 alone) { Over o = {0, 0, *at, *at >> 32}; int ok = LockFileEx(h, now | alone << 1, 0, *n, *n >> 32, &o); io->info = 0; return io->status = ok ? 0 : 0xC0000055; }
u32 API NtUnlockFile(u32 h, Io *io, const i64 *at, const i64 *n, u32 key) { Over o = {0, 0, *at, *at >> 32}; int ok = UnlockFileEx(h, 0, *n, *n >> 32, &o); io->info = 0; return io->status = ok ? 0 : 0xC000007E; }
u32 API NtCreateNamedPipeFile(uptr *h, u32 acc, const Attr *a, Io *io, u32 share, u32 how, u32 opt, u32 ty, u32 mode, u32 wait, u32 most, u32 in, u32 out, const i64 *t) { io->info = 0; return io->status = 0xC0000022; }
u32 API NtCreateMailslotFile(uptr *h, u32 acc, const Attr *a, Io *io, u32 opt, u32 quota, u32 most, const i64 *t) { io->info = 0; return io->status = 0xC0000022; }
u32 API NtNotifyChangeDirectoryFile(u32 h, u32 ev, void *apc, void *arg, Io *io, void *b, u32 n, u32 what, u8 deep) { return 0x103; } // 바뀔 때까지 기다리는 중

// ---- 폴더 훑기. 손잡이마다 어디까지 보았는지 기억한다 ----

typedef struct { u32 attr, made[2], used[2], wrote[2], hi, lo, r[2]; wch name[260], shorter[14]; } Found;
static struct { u32 dir, find; int left; Found next; wch mask[128]; } walks[16];
static int like(const wch *m, const wch *s) { // * 와 ? 로 이름 고르기. 커널은 <, >, "도 같은 뜻으로 쓴다
  for (; *m; m++, s++) {
    if (*m == '*' || *m == '<') { while (*m == '*' || *m == '<') m++; if (!*m) return 1; for (; *s; s++) if (like(m, s)) return 1; return like(m, s); }
    if (*m == '"' && !*s && !m[1]) return 1;
    if (!*s || *m != '?' && *m != '>' && up(*m) != up(*s) && !(*m == '"' && *s == '.')) return 0;
  }
  return !*s;
}
u32 API NtQueryDirectoryFile(u32 h, u32 ev, void *apc, void *arg, Io *io, u8 *o, u32 cap, u32 kind, u8 one, const Str *mask, u8 again) {
  static const u8 HEAD[] = {0, 64, 68, 94, 0, 0, 0, 0, 0, 0, 0, 0, 12}; // 모양마다 이름 앞의 길이
  u32 head = kind < countof(HEAD) ? HEAD[kind] : kind == 37 ? 104 : kind == 38 ? 80 : 0, w, at = 0, last = ~0u, c;
  wch ty[32], dir[600], look[600];
  if (!head) return 0xC0000003;
  for (w = 0; w < countof(walks) && walks[w].dir != h; w++);
  if (w == countof(walks) || again) {
    int fresh = w == countof(walks);
    if (fresh) { for (w = 0; w < countof(walks) - 1 && walks[w].dir; w++); }
    if (walks[w].find) FindClose(walks[w].find);
    walks[w].dir = 0; walks[w].find = 0;
    if (!ZhHandle(h, ty, dir, &c)) return BAD_HANDLE;
    if (lenw(dir) < 23 || dir[1] != 'D') return BAD_PARAM;
    u32 n = 2, i; look[0] = 'C'; look[1] = ':';
    for (i = 23; dir[i]; i++) look[n++] = dir[i];
    if (look[n - 1] != '\\') look[n++] = '\\'; look[n++] = '*'; look[n] = 0;
    u32 f = FindFirstFileW(look, &walks[w].next);
    if (f == ~0u) return io->status = lost();
    if (fresh) { walks[w].mask[0] = '*'; walks[w].mask[1] = 0; if (mask && mask->len) val_name(mask, walks[w].mask, 128); } // 고를 이름은 처음 물을 때 정해진다
    walks[w].dir = h; walks[w].find = f; walks[w].left = 1;
    again = 1;
  }
  while (walks[w].left) {
    Found *f = &walks[w].next; u32 n = 2 * lenw(f->name);
    if (like(walks[w].mask, f->name)) {
      at = at + 7 & ~7;
      if (at + head + n > cap) { if (last != ~0u) break; io->info = 0; return io->status = cap < head ? 0xC0000004 : 0x80000005; }
      u8 *p = o + at; memset(p, 0, head);
      if (last != ~0u) *(u32 *)(o + last) = at - last;
      if (kind == 12) *(u32 *)(p + 8) = n;
      else {
        memcpy(p + 8, f->made, 24); memcpy(p + 32, f->wrote, 8); // 시각 넷
        *(u32 *)(p + 40) = f->lo; *(u32 *)(p + 48) = f->attr & 16 ? 0 : f->lo + 4095 & ~4095; *(u32 *)(p + 56) = f->attr; *(u32 *)(p + 60) = n;
        if (kind == 3 || kind == 37) { u32 k = 2 * lenw(f->shorter); p[68] = k; memcpy(p + 70, f->shorter, k); }
      }
      memcpy(p + head, f->name, n);
      last = at; at += head + n;
    }
    walks[w].left = FindNextFileW(walks[w].find, f);
    if (one && last != ~0u) break;
  }
  io->info = last == ~0u ? 0 : at;
  if (last == ~0u) { u32 e = again ? 0xC000000F : 0x80000006; FindClose(walks[w].find); walks[w].find = 0; walks[w].left = 0; if (again) walks[w].dir = 0; return io->status = e; }
  return io->status = 0;
}
