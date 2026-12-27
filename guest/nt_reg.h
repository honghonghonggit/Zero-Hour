// 레지스트리를 커널의 이름(\Registry\Machine\…)으로 다루는 길. advapi32의 함수에 넘긴다.
// advapi32가 이 DLL을 먼저 찾으므로, 여기서는 처음 쓸 때 주소를 물어 온다.
#pragma once
enum { HKLM = 0x80000002, HKU = 0x80000003 };
static struct {
  u32 (STD *open)(u32, const wch *, u32, u32, uptr *);
  u32 (STD *create)(u32, const wch *, u32, void *, u32, u32, void *, uptr *, u32 *);
  u32 (STD *get)(u32, const wch *, u32 *, u32 *, void *, u32 *);
  u32 (STD *set)(u32, const wch *, u32, u32, const void *, u32);
  u32 (STD *unset)(u32, const wch *);
  u32 (STD *drop)(u32, const wch *);
  u32 (STD *key)(u32, u32, wch *, u32 *, void *, void *, void *, u64 *);
  u32 (STD *value)(u32, u32, wch *, u32 *, void *, u32 *, void *, u32 *);
  u32 (STD *info)(u32, void *, void *, void *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, void *, u64 *);
} reg;
static void reg_ready(void) {
  static const char *const N[] = {"RegOpenKeyExW", "RegCreateKeyExW", "RegQueryValueExW", "RegSetValueExW", "RegDeleteValueW", "RegDeleteKeyW", "RegEnumKeyExW", "RegEnumValueW", "RegQueryInfoKeyW"};
  if (!reg.open) for (u32 i = 0; i < countof(N); i++) ((void **)&reg)[i] = far(L"advapi32.dll", N[i]);
}
static u32 reg_error(u32 e) { switch (e) { case 0: return 0; case 2: return 0xC0000034; case 5: return 0xC0000022; case 6: return BAD_HANDLE; case 87: return BAD_PARAM; case 259: return 0x8000001A; case 1018: return 0xC000017C; } return 0xC0000001; }
static const wch *after(const wch *s, const wch *head) { for (; *head; s++, head++) if (up(*s) != up(*head)) return NULL; return *s == '\\' ? s + 1 : *s ? NULL : s; }
/** 커널의 이름을 뿌리와 나머지로 가른다 */
static u32 reg_path(const Attr *a, u32 *root, wch *b, u32 cap, const wch **sub) {
  const wch *r;
  if (!a || !a->name) return BAD_PARAM;
  u32 n = a->name->len / 2; if (n >= cap) return 0xC0000033;
  memcpy(b, a->name->p, 2 * n); b[n] = 0;
  while (n && b[n - 1] == '\\') b[--n] = 0;
  if (a->root) { *root = a->root; *sub = b; return *b == '\\' ? 0xC000003B : 0; }
  if ((r = after(b, L"\\Registry\\Machine"))) { *root = HKLM; *sub = r; return 0; }
  if ((r = after(b, L"\\Registry\\User"))) { *root = HKU; *sub = r; return 0; }
  return *b == '\\' ? 0xC0000034 : 0xC000003B;
}
u32 API NtOpenKeyEx(uptr *h, u32 acc, const Attr *a, u32 opt) { wch b[600]; const wch *s; u32 r, e = reg_path(a, &r, b, 600, &s); if (e) return e; reg_ready(); return reg_error(reg.open(r, s, 0, acc, h)); }
u32 API NtOpenKey(uptr *h, u32 acc, const Attr *a) { return NtOpenKeyEx(h, acc, a, 0); }
u32 API NtCreateKey(uptr *h, u32 acc, const Attr *a, u32 title, const Str *cls, u32 opt, u32 *how) {
  wch b[600]; const wch *s; u32 r, e = reg_path(a, &r, b, 600, &s); if (e) return e;
  reg_ready();
  return reg_error(reg.create(r, s, 0, NULL, opt, acc, NULL, h, how));
}
static wch *val_name(const Str *n, wch *b, u32 cap) { if (!n || !n->len) { *b = 0; return b; } u32 k = n->len / 2 < cap ? n->len / 2 : cap - 1; memcpy(b, n->p, 2 * k); b[k] = 0; return b; }
u32 API NtSetValueKey(u32 h, const Str *n, u32 title, u32 ty, const void *d, u32 z) { wch b[300]; reg_ready(); return reg_error(reg.set(h, val_name(n, b, 300), 0, ty, d, z)); }
u32 API NtDeleteValueKey(u32 h, const Str *n) { wch b[300]; reg_ready(); return reg_error(reg.unset(h, val_name(n, b, 300))); }
u32 API NtDeleteKey(u32 h) { reg_ready(); return reg_error(reg.drop(h, L"")); }
u32 API NtFlushKey(u32 h) { return 0; }
u32 API NtRenameKey(u32 h, const Str *n) { return 0xC0000022; }
u32 API NtNotifyChangeKey(u32 h, u32 ev, void *apc, void *arg, Io *io, u32 what, u8 deep, void *b, u32 n, u8 async) { return 0x103; } // 바뀔 때까지 기다리는 중
u32 API NtLoadKey(const Attr *a, const Attr *b) { return 0xC0000061; }
u32 API NtSaveKey(u32 h, u32 f) { return 0xC0000061; }

/** 값 하나를 세 가지 모양 가운데 하나로 적는다 */
static u32 give_value(u32 kind, const wch *n, u32 ty, const void *d, u32 z, u32 *o, u32 cap, u32 *need) {
  u32 k = 2 * lenw(n), all, head;
  if (kind == 0) { head = 12; all = 12 + k; }
  else if (kind == 1) { head = 20; all = z ? (20 + k + 3 & ~3) + z : 20 + k; }
  else if (kind == 2) { head = 12; all = 12 + z; }
  else return BAD_PARAM;
  *need = all;
  if (cap < head) return TOO_SMALL;
  o[0] = 0; o[1] = ty;
  if (kind == 0) o[2] = k; else if (kind == 1) { o[2] = z ? 20 + k + 3 & ~3 : ~0u; o[3] = z; o[4] = k; } else o[2] = z;
  if (cap < all) return 0x80000005;
  if (kind != 2) memcpy(o + head / 4, n, k);
  if (kind) memcpy((u8 *)o + all - z, d, z);
  return 0;
}
u32 API NtQueryValueKey(u32 h, const Str *n, u32 kind, u32 *o, u32 cap, u32 *need) {
  wch b[300]; u32 ty = 0, z = 0, e, none; val_name(n, b, 300); reg_ready();
  if ((e = reg.get(h, b, NULL, &ty, NULL, &z))) return reg_error(e);
  void *d = HeapAlloc(NULL, 8, z + 4);
  reg.get(h, b, NULL, &ty, d, &z);
  e = give_value(kind, b, ty, d, z, o, cap, need ? need : &none);
  HeapFree(NULL, 0, d);
  return e;
}
u32 API NtEnumerateValueKey(u32 h, u32 i, u32 kind, u32 *o, u32 cap, u32 *need) {
  wch b[300]; u32 ty = 0, z = 0, c = 300, e, none; reg_ready();
  if ((e = reg.value(h, i, b, &c, NULL, &ty, NULL, &z)) && e != 234) return reg_error(e);
  void *d = HeapAlloc(NULL, 8, z + 4);
  c = 300; reg.value(h, i, b, &c, NULL, &ty, d, &z);
  e = give_value(kind, b, ty, d, z, o, cap, need ? need : &none);
  HeapFree(NULL, 0, d);
  return e;
}
static u32 give_key(u32 h, u32 kind, const wch *n, u64 when, u32 *o, u32 cap, u32 *need) {
  u32 k = 2 * lenw(n), none, head = kind == 0 ? 16 : kind == 1 ? 24 : kind == 2 ? 44 : kind == 3 ? 4 : 40, v[5];
  if (!need) need = &none;
  if (kind > 4) return BAD_PARAM;
  *need = kind == 2 || kind == 4 ? head : head + k;
  if (cap < head) return TOO_SMALL;
  memset(o, 0, head);
  if (kind != 3) *(u64 *)o = when;
  if (kind == 2 || kind == 4) {
    if (reg.info(h, NULL, NULL, NULL, v, v + 1, NULL, v + 2, v + 3, v + 4, NULL, NULL)) return BAD_HANDLE;
    u32 *q = o + (kind == 2 ? 5 : 3); if (kind == 2) o[3] = ~0u;
    q[0] = v[0]; q[1] = 2 * v[1]; q += kind == 2; // 이름은 글자가 아니라 바이트로 센다. 완전판에는 그 뒤에 분류 이름의 길이가 하나 더 있다
    q[2] = v[2]; q[3] = 2 * v[3]; q[4] = v[4];
    return 0;
  }
  if (kind == 0) o[3] = k; else if (kind == 1) { o[3] = ~0u; o[5] = k; } else o[0] = k;
  if (cap < *need) return 0x80000005;
  memcpy((u8 *)o + head, n, k);
  return 0;
}
u32 API NtEnumerateKey(u32 h, u32 i, u32 kind, u32 *o, u32 cap, u32 *need) {
  wch b[300]; u32 c = 300, e; uptr s; u64 t = 0; reg_ready();
  if ((e = reg.key(h, i, b, &c, NULL, NULL, NULL, &t))) return reg_error(e);
  if (kind == 2) { if ((e = reg.open(h, b, 0, 0x20019, &s))) return reg_error(e); e = give_key(s, kind, b, t, o, cap, need); CloseHandle(s); return e; }
  return give_key(h, kind, b, t, o, cap, need);
}
u32 API NtQueryKey(u32 h, u32 kind, u32 *o, u32 cap, u32 *need) {
  wch ty[32], n[600], *p = n; u32 c; u64 t = 0; reg_ready();
  if (!ZhHandle(h, ty, n, &c) || ty[0] != 'K') return BAD_HANDLE;
  if (kind != 3) for (wch *q = n; *q; q++) if (*q == '\\') p = q + 1; // 이름 전체는 따로 물을 때만 준다
  reg.info(h, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, &t);
  return give_key(h, kind, p, t, o, cap, need);
}
static const wch MY_KEY[] = L"\\REGISTRY\\USER\\S-1-5-21-23112-8230-4645-1000";
u32 API RtlFormatCurrentUserKeyPath(Str *o) { o->len = sizeof MY_KEY - 2; o->cap = sizeof MY_KEY; memcpy(o->p = HeapAlloc(NULL, 0, sizeof MY_KEY), MY_KEY, sizeof MY_KEY); return 0; }
u32 API RtlOpenCurrentUser(u32 acc, uptr *h) { reg_ready(); return reg_error(reg.open(0x80000001, L"", 0, acc, h)); }

// 레지스트리의 정해진 자리에서 값 하나를 다루는 짧은 길
static u32 rel(u32 where, const wch *p, u32 acc, int make, uptr *h) {
  static const wch *const R[] = {NULL, L"\\Registry\\Machine\\System\\CurrentControlSet\\Services\\", L"\\Registry\\Machine\\System\\CurrentControlSet\\Control\\", L"\\Registry\\Machine\\Software\\Microsoft\\Windows NT\\CurrentVersion\\", L"\\Registry\\Machine\\Hardware\\DeviceMap\\", L"\\Registry\\User\\S-1-5-21-23112-8230-4645-1000\\"};
  wch b[600]; u32 n = 0; where &= ~0x80000000;
  if (where & 0x40000000) return DuplicateHandle(~0u, (u32)p, ~0u, h, 0, 0, 2) ? 0 : BAD_HANDLE;
  if (where >= countof(R)) return BAD_PARAM;
  if (R[where]) for (; R[where][n]; n++) b[n] = R[where][n];
  for (; *p && n < 598; n++) b[n] = *p++;
  b[n] = 0;
  Str s = {2 * n, 2 * n, b}; Attr a = {sizeof a, 0, &s};
  return make ? NtCreateKey(h, acc, &a, 0, NULL, 0, NULL) : NtOpenKey(h, acc, &a);
}
u32 API RtlWriteRegistryValue(u32 where, const wch *p, const wch *n, u32 ty, const void *d, u32 z) { uptr h; u32 e = rel(where, p, 0x2001f, 1, &h); if (e) return e; e = reg_error(reg.set(h, n, 0, ty, d, z)); CloseHandle(h); return e; }
u32 API RtlDeleteRegistryValue(u32 where, const wch *p, const wch *n) { uptr h; u32 e = rel(where, p, 0x2001f, 0, &h); if (e) return e; e = reg_error(reg.unset(h, n)); CloseHandle(h); return e; }
u32 API RtlCheckRegistryKey(u32 where, const wch *p) { uptr h; u32 e = rel(where, p, 0x20019, 0, &h); if (!e) CloseHandle(h); return e; }
u32 API RtlCreateRegistryKey(u32 where, const wch *p) { uptr h; u32 e = rel(where, p, 0x2001f, 1, &h); if (!e) CloseHandle(h); return e; }
// 표에 적힌 값을 차례로 읽어 함수에 건네거나 바로 채운다
typedef struct { u32 (STD *f)(const wch *, u32, void *, u32, void *, void *); u32 flags; const wch *name; void *arg; u32 ty; void *def; u32 z; } Query;
u32 API RtlQueryRegistryValues(u32 where, const wch *p, Query *t, void *ctx, void *env) {
  uptr h; u32 e = rel(where, p, 0x20019, 0, &h); if (e) return e;
  for (; !e && (t->f || t->flags & 0x21); t++) {
    u32 ty = 0, z = 0, bad = !t->name || reg.get(h, t->name, NULL, &ty, NULL, &z);
    if (bad && t->flags & 4) { e = 0xC0000034; break; }
    if (bad && !t->ty) continue; // 기본값도 없으면 건너뛴다
    u8 *d = HeapAlloc(NULL, 8, z + 8);
    if (bad) { ty = t->ty; HeapFree(NULL, 0, d); d = t->def; z = t->z ? t->z : ty == 4 ? 4 : 2 * lenw(t->def) + 2; } else reg.get(h, t->name, NULL, &ty, d, &z);
    if (t->flags & 0x20) { // 함수 없이 바로 채우기
      if (ty == 1 || ty == 2) { Str *s = t->arg; u32 n = 2 * lenw((wch *)d) + 2; if (!s->p) { s->p = HeapAlloc(NULL, 8, n); s->cap = n; } if (n > s->cap) n = s->cap; memcpy(s->p, d, n); s->len = n - 2; }
      else memcpy(t->arg, d, ty == 4 ? 4 : z);
    } else e = t->f(t->name, ty, d, z, ctx, t->arg);
    if (!bad) HeapFree(NULL, 0, d);
  }
  CloseHandle(h);
  return e;
}
