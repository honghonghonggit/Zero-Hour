// 탐색기가 보는 세상: 바탕 화면 아래에 컴퓨터, 그 아래에 C:, 그 아래에 폴더와 파일.
// 자리 하나는 이름표(항목)를 바깥에서 안쪽으로 이어 붙인 것(PIDL)이다. 항목은 [길이 2][종류 2][이름], 길이 0이 끝이다.
// 프로그램은 항목의 속을 몰라도 되도록 약속되어 있어서 속은 마음대로 정해도 된다.
#include "com.h"
// from shell32.dll
int K SHGetSpecialFolderPathW(u32, wch *, int, int);
int K SHFileOperationW(void *);
// from kernel32.dll
int K MoveFileW(const wch *, const wch *);
u32 K LoadLibraryExW(const wch *, u32, u32);
int K EnumResourceNamesW(u32, const wch *, void *, u32);
int K FileTimeToSystemTime(const void *, u16 *);
int K FileTimeToLocalFileTime(const void *, void *);
void *K LockResource(void *);
// from user32.dll
int K LookupIconIdFromDirectoryEx(const void *, int, int, int, u32);
u32 K CreateIconFromResourceEx(void *, u32, int, u32, int, int, u32);
u32 K CopyIcon(u32);
u32 K LoadImageW(u32, const wch *, u32, int, int, u32);
// from kernel32.dll

typedef struct { u32 attr, t0[2], t1[2], t2[2], hi, lo, r[2]; wch name[260], alt[14]; } Found;
enum { K_PC = 1, K_NAME }; // 컴퓨터, 이름(드라이브·폴더·파일)
#define NEXT_(p) ((u16 *)((u8 *)(p) + *(p)))
static u32 il_size(const u16 *p) { u32 n = 2; if (!p) return 0; for (; *p; p = NEXT_(p)) n += *p; return n; }
static u16 *il_new(u32 n) { return alloc(n); } // 셸이 준 것은 받은 쪽이 CoTaskMemFree로 놓는다. 같은 더미를 쓴다.
static u16 *il_dup(const u16 *p) { if (!p) return NULL; u32 n = il_size(p); u16 *q = il_new(n); memcpy(q, p, n); return q; }
static u16 *il_join(const u16 *a, const u16 *b) { u32 n = a && *a ? il_size(a) - 2 : 0, m = b ? il_size(b) : 2; u16 *q = il_new(n + m); if (n) memcpy(q, a, n); if (b) memcpy((u8 *)q + n, b, m); return q; }
static u16 *il_last(const u16 *p) { const u16 *q = p; if (!p) return NULL; for (; *p; p = NEXT_(p)) q = p; return (u16 *)q; }
static u16 *il_item(int kind, const wch *s, int n) { u16 *p = il_new(4 + 2 * n + 2 + 2); p[0] = 4 + 2 * n + 2; p[1] = kind; memcpy(p + 2, s, 2 * n); return p; }
static u16 *il_push(u16 *a, u16 *b) { u16 *q = il_join(a, b); release(a); release(b); return q; }
/** 이 자리의 경로. 컴퓨터처럼 폴더가 아닌 자리면 0 */
static int il_path(const u16 *p, wch *o) {
  int n = 0; *o = 0;
  if (!p) return 0;
  if (!*p) return SHGetSpecialFolderPathW(0, o, 0x10, 0);
  for (; *p; p = NEXT_(p)) if (p[1] == K_NAME) { if (n && o[n - 1] != '\\') o[n++] = '\\'; u32 k = lenw(p + 2); if (n + k > 258) return 0; memcpy(o + n, p + 2, 2 * k + 2); n += k; }
  return n > 0;
}
static u16 *il_from(const wch *path) { // 있는 곳인지는 부른 쪽이 본다
  u16 *r = il_item(K_PC, L"", 0); int i = 0, s;
  for (;;) {
    while (path[i] == '\\') i++;
    if (!path[i]) return r;
    for (s = i; path[i] && path[i] != '\\'; i++);
    if (path[i - 1] == ':') { wch d[3] = {path[s] >= 'a' ? path[s] - 32 : path[s], ':', '\\'}; r = il_push(r, il_item(K_NAME, d, 3)); } else r = il_push(r, il_item(K_NAME, path + s, i - s));
  }
}
static int same_guid1(const void *g, u32 a) { return *(const u32 *)g == a; } // 셸 물건의 이름은 첫 4바이트가 모두 다르다
static u32 attr_of(const wch *p) { return GetFileAttributesW(p); }

u32 API ILGetSize(const u16 *p) { return il_size(p); }
u16 *API ILClone(const u16 *p) { return il_dup(p); }
u16 *API ILCloneFirst(const u16 *p) { if (!p) return NULL; u16 *q = il_new(*p + 2); memcpy(q, p, *p); return q; }
u16 *API ILCombine(const u16 *a, const u16 *b) { return a || b ? il_join(a, b) : NULL; }
u16 *API ILAppendID(u16 *p, const u16 *one, int end) { u16 *i = ILCloneFirst(one), *q = end ? il_join(p, i) : il_join(i, p); release(p); release(i); return q; }
u16 *API ILFindLastID(const u16 *p) { return il_last(p); }
u16 *API ILGetNext(const u16 *p) { return p && *p ? NEXT_(p) : NULL; }
int API ILRemoveLastID(u16 *p) { if (!p || !*p) return 0; *il_last(p) = 0; return 1; }
void API ILFree(u16 *p) { release(p); }
static int il_cmp(const u16 *a, const u16 *b) { // 폴더가 먼저, 그다음 이름 순서
  for (;; a = NEXT_(a), b = NEXT_(b)) { if (!*a || !*b) return !!*a - !!*b; if (a[1] != b[1]) return a[1] < b[1] ? -1 : 1; int c = lstrcmpiW(a + 2, b + 2); if (c) return c; }
}
int API ILIsEqual(const u16 *a, const u16 *b) { return a && b && !il_cmp(a, b); }
u16 *API ILFindChild(const u16 *a, const u16 *b) { if (!a || !b) return NULL; for (; *a; a = NEXT_(a), b = NEXT_(b)) if (!*b || a[1] != b[1] || lstrcmpiW(a + 2, b + 2)) return NULL; return (u16 *)b; }
int API ILIsParent(const u16 *a, const u16 *b, int direct) { u16 *c = ILFindChild(a, b); return c && *c && (!direct || !*NEXT_(c)); }
u16 *API ILCreateFromPathW(const wch *p) { wch f[300]; GetFullPathNameW(p, 260, f, NULL); return attr_of(f) == ~0u ? NULL : il_from(f); }
u16 *API ILCreateFromPathA(const char *p) { wch *w = wide(p); u16 *r = ILCreateFromPathW(w); release(w); return r; }
u16 *API SHSimpleIDListFromPath(const wch *p) { return il_from(p); }
u32 API SHILCreateFromPath(const wch *p, u16 **o, u32 *a) { *o = ILCreateFromPathW(p); if (!*o) return 0x80070002; if (a) *a &= 0x60000000; return 0; }
int API SHGetPathFromIDListW(const u16 *p, wch *o) { return il_path(p, o); }
int API SHGetPathFromIDListEx(const u16 *p, wch *o, u32 n, u32 f) { return il_path(p, o); }
int API SHGetPathFromIDListA(const u16 *p, char *o) { wch b[300]; *o = 0; return il_path(p, b) && WideCharToMultiByte(0, 0, b, -1, o, 260, NULL, NULL); }
int API SHGetPathFromIDList(const u16 *p, char *o) { return SHGetPathFromIDListA(p, o); }
u32 API SHGetSpecialFolderLocation(u32 h, int id, u16 **o) {
  wch p[300]; *o = NULL; id &= 0xff;
  if (id == 0) { *o = il_new(2); return 0; }
  if (id == 0x11) { *o = il_item(K_PC, L"", 0); return 0; }
  if (!SHGetSpecialFolderPathW(0, p, id, 0) || !*p) return 0x80070002;
  *o = il_from(p); return 0;
}
u32 API SHGetFolderLocation(u32 h, int id, u32 t, u32 r, u16 **o) { return SHGetSpecialFolderLocation(h, id, o); }
/** 아는 폴더의 이름표를 예전 번호로. 모르는 것은 -1 */
static int known(const u32 *g) {
  static const u32 V[] = {0xb4bfcc3a, 0x10, 0xfdd39ad0, 5, 0x374de290, 0x28, 0x3eb685db, 0x1a, 0xf1b32785, 0x1c, 0x62ab5d82, 0x23, 0x5e6c858f, 0x28, 0x4bd8d571, 0xd, 0x33e28130, 0x27, 0x18989b1d, 0xe, 0x905e63b6, 0x26, 0x7c5a40ef, 0x26, 0xf38bf404, 0x24, 0x1ac14e77, 0x25, 0xd65231b0, 0x29, 0xfd228cb7, 0x14, 0xb97d20bb, 0x17, 0x82a5ea35, 7, 0x625b53c3, 0xb, 0xa77f5d77, 2, 0x0ac0837c, 0x11, 0x1777f761, 6, 0xc4aa340d, 0x19, 0x8983036c, 9, 0xa63293e8, 0x15};
  for (int i = 0; i < sizeof V / 8; i++) if (V[2 * i] == *g) return V[2 * i + 1];
  return -1;
}
u32 API SHGetKnownFolderIDList(const u32 *g, u32 f, u32 t, u16 **o) { int k = known(g); *o = NULL; return k < 0 ? 0x80070002 : SHGetSpecialFolderLocation(0, k == 0x10 ? 0 : k, o); }
u32 API SHGetKnownFolderPath(const u32 *g, u32 f, u32 t, wch **o) { wch p[300]; int k = known(g); *o = NULL; if (k < 0 || !SHGetSpecialFolderPathW(0, p, k, 0) || !*p) return 0x80070002; *o = copy_of(p); return 0; }

// ---- 폴더 물건(IShellFolder2)과 목록 ----

typedef struct { void **vt; u32 refs; u16 *at; void **persist; } Dir;
typedef struct { void **vt; u32 refs, n, i; u16 *v[]; } List;
static void *DIR_[], *PERSIST[], *LIST[], *ITEM[], *PULL[];
static Dir *dir_new(u16 *at) { Dir *d = alloc(sizeof *d); d->vt = DIR_; d->persist = PERSIST; d->refs = 1; d->at = at; return d; }
#define PDIR(p) ((Dir *)((u8 *)(p) - 12)) /* 폴더 물건의 두 번째 얼굴에서 본래 자리로 */
static u32 STD dir_query(Dir *d, const u32 *g, void **o) {
  if (!o) return BAD_POINTER;
  *o = NULL;
  if (*g == 0 || *g == 0x214e6 || *g == 0x93f2f68c) *o = d; else if (*g == 0x10c || *g == 0xea || *g == 0x1ac3d9f0) *o = &d->persist; else return NO_FACE;
  d->refs++; return 0;
}
static u32 STD dir_drop(Dir *d) { u32 n = --d->refs; if (!n) { release(d->at); release(d); } return n; }
static u32 STD per_query(void *p, const u32 *g, void **o) { return dir_query(PDIR(p), g, o); }
static u32 STD per_add(void *p) { return ++PDIR(p)->refs; }
static u32 STD per_drop(void *p) { return dir_drop(PDIR(p)); }
static u32 STD per_class(void *p, Guid *g) { *g = *PDIR(p)->at ? (Guid){0xf3364ba0, 0x65b9, 0x11ce, {0xa9, 0xba, 0, 0xaa, 0, 0x4a, 0xe8, 0x37}} : (Guid){0x21400, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}; return 0; }
static u32 STD per_set(void *p, const u16 *at) { Dir *d = PDIR(p); u16 *n = il_dup(at); release(d->at); d->at = n; return 0; }
static u32 STD per_get(void *p, u16 **o) { *o = il_dup(PDIR(p)->at); return 0; }
static void *PERSIST[] = {per_query, per_add, per_drop, per_class, per_set, per_get};

static u32 STD list_query(List *l, const u32 *g, void **o) { if (*g && *g != 0x214f2) { *o = NULL; return NO_FACE; } *o = l; l->refs++; return 0; }
static u32 STD list_drop(List *l) { u32 n = --l->refs; if (!n) { for (u32 i = 0; i < l->n; i++) release(l->v[i]); release(l); } return n; }
static u32 STD list_next(List *l, u32 n, u16 **o, u32 *got) { u32 k = 0; while (k < n && l->i < l->n) o[k++] = il_dup(l->v[l->i++]); if (got) *got = k; return k == n ? 0 : 1; }
static u32 STD list_skip(List *l, u32 n) { l->i += n; if (l->i > l->n) { l->i = l->n; return 1; } return 0; }
static u32 STD list_reset(List *l) { l->i = 0; return 0; }
static u32 STD list_clone(List *l, List **o) { *o = alloc(sizeof(List) + sizeof *l->v * l->n); **o = *l; (*o)->refs = 1; for (u32 i = 0; i < l->n; i++) (*o)->v[i] = il_dup(l->v[i]); return 0; }
static void *LIST[] = {list_query, com_add, list_drop, list_next, list_skip, list_reset, list_clone};
static int bigger(const u16 *a, const u16 *b) { return il_cmp(a, b) > 0; }
static u32 STD dir_enum(Dir *d, u32 h, u32 flags, List **o) {
  u32 cap = 16; List *l = alloc(sizeof *l + sizeof *l->v * cap); l->vt = LIST; l->refs = 1; wch p[320]; Found f; int nfolder = 0;
  #define ADD_(x) do { if (l->n == cap) l = resize(l, sizeof *l + sizeof *l->v * (cap *= 2)); l->v[l->n++] = x; } while (0)
  if (!*d->at && flags & 0x20) ADD_(il_item(K_PC, L"", 0));
  if (*d->at && !il_path(d->at, p)) { if (flags & 0x20) ADD_(il_item(K_NAME, L"C:\\", 3)); }
  else if (il_path(d->at, p)) {
    u32 n = lenw(p); put_text(p + n, p[n - 1] == '\\' ? L"*" : L"\\*", 4);
    u32 s = FindFirstFileW(p, &f), first = l->n;
    if (s != ~0u) {
      do {
        int folder = f.attr >> 4 & 1;
        if (f.name[0] == '.' && (!f.name[1] || (f.name[1] == '.' && !f.name[2]))) continue;
        if (!(flags & (folder ? 0x20 : 0x40)) || (f.attr & 2 && !(flags & 0x80))) continue;
        u16 *q = il_item(K_NAME, f.name, lenw(f.name)); ADD_(q);
        // 폴더끼리 앞에 모으고, 각각 이름 순서로 끼워 넣는다
        u32 i = l->n - 1, lo = folder ? first : first + nfolder;
        if (folder) { for (; i > first + nfolder; i--) l->v[i] = l->v[i - 1]; l->v[i] = q; nfolder++; }
        for (; i > lo && bigger(l->v[i - 1], q); i--) l->v[i] = l->v[i - 1];
        l->v[i] = q;
      } while (FindNextFileW(s, &f));
      FindClose(s);
    }
  }
  *o = l; return l->n ? 0 : 1;
}
static u32 bind(const u16 *at, const u32 *g, void **o) {
  wch p[300]; *o = NULL;
  if (*at && il_path(at, p) && !(attr_of(p) != ~0u && attr_of(p) & 16)) return 0x80070002;
  Dir *d = dir_new(il_dup(at)); u32 e = dir_query(d, g, o); dir_drop(d); return e;
}
static u32 STD dir_bind(Dir *d, const u16 *p, void *bc, const u32 *g, void **o) { u16 *q = il_join(d->at, p); u32 e = bind(q, g, o); release(q); return e; }
static u32 STD dir_storage(Dir *d, const u16 *p, void *bc, const u32 *g, void **o) { *o = NULL; return NOT_IMPL; }
static u32 STD dir_cmp(Dir *d, u32 how, const u16 *a, const u16 *b) { return (u16)il_cmp(a, b); }
static u32 STD dir_view(Dir *d, u32 h, const u32 *g, void **o) { *o = NULL; return NO_FACE; }
static u32 item_attr(const u16 *full) { // SFGAO 표시
  wch p[300];
  if (!*full || !il_path(full, p)) return 0xb0000000;
  u32 a = attr_of(p), r = 0x40000000;
  if (a == ~0u) return r;
  if (a & 16) r |= 0x20000000 | 0x80000000 | 0x10000000; // 폴더, 하위 폴더 있음, 파일 시스템의 조상
  if (p[3]) r |= 0x37; else r |= 4;                       // 복사, 옮기기, 바로 가기, 이름 바꾸기, 지우기
  if (a & 1) r |= 0x40000; if (a & 2) r |= 0x80000;
  return r;
}
static u32 STD dir_attrs(Dir *d, u32 n, const u16 **v, u32 *f) { if (!n) { *f &= item_attr(d->at); return 0; } for (u32 i = 0; i < n; i++) { u16 *q = il_join(d->at, v[i]); *f &= item_attr(q); release(q); } return 0; }
static void show_name(const u16 *full, u32 how, wch *o) {
  const u16 *l = il_last(full);
  if (how & 0x8000 && !(how & 1)) { if (*full && !il_path(full, o)) put_text(o, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}", 60); else if (!*full) il_path(full, o); return; }
  if (!*full) put_text(o, L"Desktop", 20); else if (l[1] == K_PC) put_text(o, how & 0x8000 ? L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}" : L"Computer", 60);
  else if (l[4] == '\\' && l[3] == ':' && !(how & 0x8000)) { put_text(o, L"Local Disk (C:)", 30); o[12] = l[2]; }
  else put_text(o, l + 2, 260);
}
static u32 STD dir_name(Dir *d, const u16 *p, u32 how, u32 *ret) { wch b[300]; u16 *q = il_join(d->at, p); show_name(q, how, b); release(q); ret[0] = 0; *(void **)((u8 *)ret + sizeof(void *)) = copy_of(b); return 0; }
static u32 STD dir_rename(Dir *d, u32 h, const u16 *p, const wch *to, u32 how, u16 **o) {
  wch a[300], b[300]; u16 *q = il_join(d->at, p); int ok = il_path(q, a); release(q); if (!ok || !il_path(d->at, b)) return FAILED_;
  u32 n = lenw(b); if (b[n - 1] != '\\') b[n++] = '\\'; put_text(b + n, to, 299 - n);
  if (!MoveFileW(a, b)) return 0x80070005;
  if (o) *o = il_item(K_NAME, to, lenw(to)); return 0;
}
static u32 STD dir_parse(Dir *d, u32 h, void *bc, const wch *s, u32 *eaten, u16 **o, u32 *a) {
  wch p[300], b[300]; *o = NULL;
  if (!*d->at || (s[0] && s[1] == ':')) { // 바탕 화면에서는 전체 경로를 받는다
    if (s[0] == ':' && s[1] == ':') { *o = same(s, L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}") ? il_item(K_PC, L"", 0) : NULL; return *o ? 0 : 0x80070002; }
    if (s[0] && s[1] == ':') put_text(p, s, 300); else { il_path(d->at, p); u32 n = lenw(p); p[n++] = '\\'; put_text(p + n, s, 299 - n); }
  } else { if (!il_path(d->at, p)) return 0x80070002; u32 n = lenw(p); if (p[n - 1] != '\\') p[n++] = '\\'; put_text(p + n, s, 299 - n); }
  GetFullPathNameW(p, 300, b, NULL);
  if (attr_of(b) == ~0u) return 0x80070002;
  u16 *full = il_from(b), *in = *d->at ? ILFindChild(d->at, full) : full; if (a) *a &= item_attr(full);
  *o = il_dup(in ? in : full); release(full); if (eaten) *eaten = lenw(s); return 0;
}
static int icon_index(const u16 *full, int open); static u32 file_icon(const wch *, int, int);
/** 그림을 뽑아 주는 물건(IExtractIconW). A와 W는 자리를 답하는 글자만 다르다 */
typedef struct { void **vt; u32 refs; int wide_, idx; wch path[300]; } Pull;
static u32 STD pull_query(Pull *p, const u32 *g, void **o) { if (*g && *g != 0x214fa && *g != 0x214eb) { *o = NULL; return NO_FACE; } *o = p; p->refs++; return 0; }
static u32 STD pull_drop(Pull *p) { u32 n = --p->refs; if (!n) release(p); return n; }
static u32 STD pull_where(Pull *p, u32 f, void *o, u32 n, int *i, u32 *out) { const wch *s = p->path[0] ? p->path : L"C:\\Windows\\System32\\shell32.dll"; if (p->wide_) put_text(o, s, n); else WideCharToMultiByte(0, 0, s, -1, o, n, NULL, NULL); *i = p->path[0] ? 0 : p->idx; *out = 0; return 0; }
static u32 STD pull_icons(Pull *p, const void *f, int i, uptr *big, uptr *small, u32 size);
static void *PULL[] = {pull_query, com_add, pull_drop, pull_where, pull_icons};
static u32 STD dir_ui(Dir *d, u32 h, u32 n, const u16 **v, const u32 *g, u32 *r, void **o) {
  *o = NULL;
  if (n != 1 || (*g != 0x214fa && *g != 0x214eb)) return NO_FACE;
  Pull *p = alloc(sizeof *p); u16 *q = il_join(d->at, v[0]); p->vt = PULL; p->refs = 1; p->wide_ = *g == 0x214fa; p->idx = icon_index(q, 0);
  if (p->idx == 2) il_path(q, p->path); release(q); *o = p; return 0;
}
static u32 STD dir_no(Dir *d) { return NOT_IMPL; }
static u32 STD dir_no1(Dir *d, u32 a) { return NOT_IMPL; }
static u32 STD dir_col(Dir *d, u32 r, u32 *a, u32 *b) { *a = *b = 0; return 0; }
static u32 STD dir_colstate(Dir *d, u32 i, u32 *f) { if (i > 3) return BAD_ARG; *f = i == 1 ? 0x12 : i == 3 ? 0x13 : 0x11; return 0; }
static u32 STD dir_no3(Dir *d, u32 a, u32 b, u32 c) { return NOT_IMPL; }
static void type_name(const u16 *full, wch *o);
static void size_text(u32 hi, u32 lo, wch *o) { u64 n = (u64)hi << 32 | lo; u32 k = (u32)(n + 1023 >> 10); wch t[12]; int i = 0, j = 0; do { if (i % 4 == 3) t[i++] = ','; t[i++] = '0' + k % 10; k /= 10; } while (k && i < 11); while (i) o[j++] = t[--i]; put_text(o + j, L" KB", 4); }
static void time_text(const u32 *t, wch *o) {
  u16 s[8]; u32 l[2]; FileTimeToLocalFileTime(t, l); FileTimeToSystemTime(l, s); int n = 0;
  #define NUM_(v, w) { u32 q = v, d_ = 1; for (int z = 1; z < (w); z++) d_ *= 10; while (q / d_ >= 10) d_ *= 10; for (; d_; d_ /= 10) o[n++] = '0' + q / d_ % 10; }
  NUM_(s[1], 1) o[n++] = '/'; NUM_(s[3], 1) o[n++] = '/'; NUM_(s[0], 4) o[n++] = ' '; NUM_(s[4] % 12 ? s[4] % 12 : 12, 1) o[n++] = ':'; NUM_(s[5], 2) o[n++] = ' '; o[n++] = s[4] < 12 ? 'A' : 'P'; o[n++] = 'M'; o[n] = 0;
}
static u32 STD dir_details(Dir *d, const u16 *p, u32 i, u32 *o) { // [맞춤][너비][STRRET]
  static const wch *H[] = {L"Name", L"Size", L"Type", L"Date Modified"}; wch b[300] = {0}, w[300]; Found f;
  if (i > 3) return BAD_ARG;
  o[0] = i == 1; o[1] = i ? 15 : 25; o[2] = 0;
  if (!p) { *(void **)((u8 *)o + PICK(12, 16)) = copy_of(H[i]); return 0; }
  u16 *q = il_join(d->at, p);
  if (i == 0) show_name(q, 1, b); else if (i == 2) type_name(q, b);
  else if (il_path(q, w) && w[3]) { u32 h = FindFirstFileW(w, &f); if (h != ~0u) { FindClose(h); if (i == 3) time_text(f.t2, b); else if (!(f.attr & 16)) size_text(f.hi, f.lo, b); } }
  release(q); *(void **)((u8 *)o + PICK(12, 16)) = copy_of(b); return 0;
}
static u32 STD dir_scid(Dir *d, u32 i, void *o) { return NOT_IMPL; }
static void *DIR_[] = {dir_query, com_add, dir_drop, dir_parse, dir_enum, dir_bind, dir_storage, dir_cmp, dir_view, dir_attrs, dir_ui, dir_name, dir_rename, dir_no1, dir_no1, dir_col, dir_colstate, dir_no3, dir_details, dir_scid};

u32 API SHGetDesktopFolder(Dir **o) { *o = dir_new(il_new(2)); return 0; }
u32 API SHBindToParent(const u16 *p, const u32 *g, void **o, const u16 **last) { u16 *q = il_dup(p); ILRemoveLastID(q); u32 e = bind(q, g, o); release(q); if (last) *last = il_last(p); return e; }
u32 API SHBindToObject(Dir *in, const u16 *p, void *bc, const u32 *g, void **o) { return in ? (u32)CALL_(in, 5, p, bc, g, o) : bind(p, g, o); }
u32 API SHParseDisplayName(const wch *s, void *bc, u16 **o, u32 want, u32 *got) { Dir *d; SHGetDesktopFolder(&d); u32 a = want, e = dir_parse(d, 0, bc, s, NULL, o, &a); if (got) *got = e ? 0 : a; dir_drop(d); return e; }

// ---- 항목 물건(IShellItem) ----

typedef struct { void **vt; u32 refs; u16 *at; } Thing;
static u32 STD it_query(Thing *t, const u32 *g, void **o) { if (*g && *g != 0x43826d1e) { *o = NULL; return NO_FACE; } *o = t; t->refs++; return 0; }
static u32 STD it_drop(Thing *t) { u32 n = --t->refs; if (!n) { release(t->at); release(t); } return n; }
static u32 item_new(u16 *at, const u32 *g, void **o) { Thing *t = alloc(sizeof *t); t->vt = ITEM; t->refs = 1; t->at = at; u32 e = it_query(t, g, o); it_drop(t); return e; }
static const u32 IITEM[4] = {0x43826d1e, 0x42eee718, 0xe2a155bc, 0xfe7bc361};
static u32 STD it_bind(Thing *t, void *bc, const u32 *h, const u32 *g, void **o) { return bind(t->at, g, o); }
static u32 STD it_parent(Thing *t, void **o) { if (!*t->at) { *o = NULL; return FAILED_; } u16 *q = il_dup(t->at); ILRemoveLastID(q); return item_new(q, IITEM, o); }
static u32 STD it_name(Thing *t, u32 how, wch **o) { wch b[300]; *o = NULL; if (how == 0x80058000) { if (!il_path(t->at, b)) return BAD_ARG; } else show_name(t->at, how & 0xffff, b); *o = copy_of(b); return 0; }
static u32 STD it_attr(Thing *t, u32 m, u32 *o) { *o = item_attr(t->at) & m; return *o == m ? 0 : 1; }
static u32 STD it_cmp(Thing *t, Thing *u, u32 how, int *o) { wch *a, *b; CALL_(t, 5, 0x80028000, &a); CALL_(u, 5, 0x80028000, &b); *o = lstrcmpiW(a, b); release(a); release(b); return !!*o; }
static void *ITEM[] = {it_query, com_add, it_drop, it_bind, it_parent, it_name, it_attr, it_cmp};
u32 API SHCreateItemFromIDList(const u16 *p, const u32 *g, void **o) { return item_new(il_dup(p), g, o); }
u32 API SHCreateItemFromParsingName(const wch *s, void *bc, const u32 *g, void **o) { u16 *p; *o = NULL; u32 e = SHParseDisplayName(s, bc, &p, 0, NULL); return e ? e : item_new(p, g, o); }
u32 API SHCreateShellItem(const u16 *up, void *dir, const u16 *p, void **o) { return item_new(up ? il_join(up, p) : il_dup(p), IITEM, o); }
u32 API SHGetIDListFromObject(void *u, u16 **o) {
  static const u32 PF2[4] = {0x1ac3d9f0, 0x11d1175c, 0x6000be95, 0x4fea9797}; void *p; *o = NULL;
  if (*(void ***)u == ITEM) { *o = il_dup(((Thing *)u)->at); return 0; }
  if (*(void ***)u == DIR_) { *o = il_dup(((Dir *)u)->at); return 0; }
  if (CALL_(u, 0, PF2, &p)) return NO_FACE;
  u32 e = CALL_(p, 5, o); com_drop(p); return e;
}
u32 API SHGetNameFromIDList(const u16 *p, u32 how, wch **o) { Thing t = {ITEM, 1, (u16 *)p}; return it_name(&t, how, o); }
u32 API SHCreateShellItemArrayFromIDLists(u32 n, const void *v, void **o) { *o = NULL; return NOT_IMPL; }
u32 API SHGetMalloc(void **o) { u32 ole = LoadLibraryW(L"ole32.dll"), f = GetProcAddress(ole, "CoGetMalloc"); *o = NULL; return f ? ((u32 (STD *)(u32, void **))f)(1, o) : FAILED_; }
void *API SHAlloc(u32 n) { return alloc(n); }
void API SHFree(void *p) { release(p); }
void API SHFreeNameMappings(void *p) { }
int API SHFileOperation(void *p) { static int (STD *f)(void *); if (!f) f = (void *)GetProcAddress(GetModuleHandleW(L"shell32.dll"), "SHFileOperationA"); return f(p); }

// ---- 아이콘 ----

enum { I_DOC, I_RUN, I_APP, I_DIR, I_OPEN, I_DISK = 8, I_PC = 15 }; // 셸 그림 목록의 차례는 예전부터 정해져 있다
static int ends(const wch *s, const wch *e) { u32 n = lenw(s), m = lenw(e); return n >= m && same(s + n - m, e); }
static int icon_for(const wch *p, u32 a, int open) { if (p[0] && p[1] == ':' && (!p[2] || !p[3])) return I_DISK; if (a & 16) return open ? I_OPEN : I_DIR; return ends(p, L".exe") ? I_APP : ends(p, L".com") || ends(p, L".bat") || ends(p, L".cmd") ? I_RUN : I_DOC; }
static int icon_index(const u16 *full, int open) { wch p[300]; if (*full && il_last(full)[1] == K_PC) return I_PC; if (!*full) return open ? I_OPEN : I_DIR; il_path(full, p); return icon_for(p, attr_of(p) == ~0u ? 0 : attr_of(p), open); }
static void type_for(const wch *p, u32 a, wch *o) {
  static const wch *V[] = {L".exe", L"Application", L".dll", L"Application Extension", L".txt", L"Text Document", L".ini", L"Configuration Settings", L".bat", L"Windows Batch File", L".bmp", L"Bitmap Image"};
  if (p[0] && p[1] == ':' && (!p[2] || !p[3])) { put_text(o, L"Local Disk", 80); return; }
  if (a & 16) { put_text(o, L"File Folder", 80); return; }
  for (int i = 0; i < 12; i += 2) if (ends(p, V[i])) { put_text(o, V[i + 1], 80); return; }
  int n = lenw(p), d = n; while (d && p[d - 1] != '.' && p[d - 1] != '\\') d--;
  int k = 0; if (d && p[d - 1] == '.') { for (; p[d] && k < 60; d++) o[k++] = p[d] >= 'a' && p[d] <= 'z' ? p[d] - 32 : p[d]; o[k++] = ' '; }
  put_text(o + k, L"File", 5);
}
static void type_name(const u16 *full, wch *o) { wch p[300]; if (!il_path(full, p)) { put_text(o, L"System Folder", 80); return; } u32 a = attr_of(p); type_for(p, a == ~0u ? 0 : a, o); }
static u32 self(void) { static u32 h; if (!h) h = GetModuleHandleW(L"shell32.dll"); return h; }
static u32 own_icon(int i, int size) { return LoadImageW(self(), (wch *)(i + 1), 1, size, size, 0); }

/** 시스템 그림 목록. 공용 컨트롤은 이 목록을 찾는 프로그램에서만 올린다. */
static u32 image_list(int small) {
  static u32 have[2];
  if (have[small]) return have[small];
  u32 cc = LoadLibraryW(L"comctl32.dll"); int s = small ? 16 : 32;
  u32 (STD *make)(int, int, u32, int, int) = (void *)GetProcAddress(cc, "ImageList_Create"); int (STD *add)(u32, int, u32) = (void *)GetProcAddress(cc, "ImageList_ReplaceIcon");
  if (!make || !add) return 0;
  u32 l = make(s, s, 0x21, 40, 10);
  for (int i = 0; i < 40; i++) { u32 h = own_icon(i, s); if (!h) h = own_icon(I_DOC, s); add(l, -1, h); DestroyIcon(h); }
  return have[small] = l;
}
typedef struct { int want, seen, size, n; uptr *big, *small; } Take;
static u32 one_icon(u32 m, const wch *name, int size) {
  void *r = FindResourceW(m, name, (wch *)14); if (!r) return 0;
  void *d = LockResource(LoadResource(m, r)); int id = LookupIconIdFromDirectoryEx(d, 1, size, size, 0);
  r = FindResourceW(m, (wch *)id, (wch *)3); return r ? CreateIconFromResourceEx(LockResource(LoadResource(m, r)), SizeofResource(m, r), 1, 0x30000, size, size, 0) : 0;
}
static int STD take_one(u32 m, const wch *type, const wch *name, Take *t) {
  int i = t->seen++ - t->want;
  if (i < 0) return 1;
  if (i >= t->n) return t->n == 0;
  if (t->big) t->big[i] = one_icon(m, name, t->size); if (t->small) t->small[i] = one_icon(m, name, 16);
  return 1;
}
/** 파일 안의 아이콘. i가 음수면 번호로 찾는다. 몇 개나 들었는지, 또는 꺼낸 수를 답한다 */
static int extract(const wch *p, int i, uptr *big, uptr *small, int n, int size) {
  if (big) memset(big, 0, sizeof *big * n); if (small) memset(small, 0, sizeof *small * n);
  u32 m = same(p, L"C:\\Windows\\System32\\shell32.dll") || same(p, L"shell32.dll") ? self() : LoadLibraryExW(p, 0, 2);
  if (!m) {
    u32 h = ends(p, L".ico") && n ? LoadImageW(0, p, 1, size, size, 0x10) : 0;
    if (h) { if (big) *big = h; if (small) *small = LoadImageW(0, p, 1, 16, 16, 0x10); }
    return h != 0;
  }
  Take t = {i, 0, size, n, big, small}; int got;
  if (i < 0 && n) { if (big) *big = one_icon(m, (wch *)-i, size); if (small) *small = one_icon(m, (wch *)-i, 16); got = (big && *big) || (small && *small); }
  else { if (!n) t.want = 0; EnumResourceNamesW(m, (wch *)14, take_one, (u32)&t); got = n ? MAX(0, MIN(n, t.seen - i)) : t.seen; }
  if (m != self()) FreeLibrary(m);
  return got;
}
u32 API ExtractIconExW(const wch *p, int i, uptr *big, uptr *small, u32 n) { return i == -1 || (!big && !small) ? extract(p, 0, NULL, NULL, 0, 32) : extract(p, i, big, small, n, 32); }
u32 API ExtractIconExA(const char *p, int i, uptr *big, uptr *small, u32 n) { wch *w = wide(p); u32 r = ExtractIconExW(w, i, big, small, n); release(w); return r; }
u32 API ExtractIconW(u32 inst, const wch *p, int i) { uptr h = 0; if (i == -1) return extract(p, 0, NULL, NULL, 0, 32); extract(p, i, &h, NULL, 1, 32); return h ? h : attr_of(p) == ~0u ? 0 : 1; }
u32 API ExtractIconA(u32 inst, const char *p, int i) { wch *w = wide(p); u32 r = ExtractIconW(inst, w, i); release(w); return r; }
u32 API SHDefExtractIconW(const wch *p, int i, u32 f, uptr *big, uptr *small, u32 size) { int b = LO(size), s = size >> 16; int got = extract(p, i, big, NULL, 1, b ? b : 32); if (small) extract(p, i, small, NULL, 1, s ? s : 16); return got ? 0 : 1; }
static u32 file_icon(const wch *p, int i, int size) { uptr h = 0; if (i == I_APP) extract(p, 0, &h, NULL, 1, size); return h ? h : own_icon(i, size); }
u32 API ExtractAssociatedIconW(u32 inst, wch *p, u16 *i) { uptr h = 0; extract(p, *i, &h, NULL, 1, 32); if (!h) { u32 a = attr_of(p); h = own_icon(icon_for(p, a == ~0u ? 0 : a, 0), 32); } return h; }
u32 API ExtractAssociatedIconA(u32 inst, char *p, u16 *i) { wch *w = wide(p); u32 h = ExtractAssociatedIconW(inst, w, i); release(w); return h; }
u32 API DuplicateIcon(u32 inst, u32 h) { return CopyIcon(h); }
static u32 STD pull_icons(Pull *p, const void *f, int i, uptr *big, uptr *small, u32 size) { int b = LO(size) ? LO(size) : 32, s = size >> 16 ? size >> 16 : 16; if (big) *big = p->path[0] ? file_icon(p->path, I_APP, b) : own_icon(p->idx, b); if (small) *small = p->path[0] ? file_icon(p->path, I_APP, s) : own_icon(p->idx, s); return 0; }
int API Shell_GetImageLists(uptr *big, uptr *small) { if (big) *big = image_list(0); if (small) *small = image_list(1); return 1; }
/** 정해진 그림 하나. 번호는 SIID_…이고 우리에게 없는 것은 보통 문서 그림으로 준다. */
typedef struct { u32 size; uptr icon; int index, id; wch path[260]; } Stock;
u32 API SHGetStockIconInfo(u32 id, u32 f, Stock *o) {
  int k = id == 2 || id == 137 ? I_APP : id == 3 ? I_DIR : id == 4 ? I_OPEN : id >= 7 && id <= 11 ? I_DISK : id == 15 ? I_PC : I_DOC;
  if (id > 180 || o->size != sizeof *o) return 0x80070057;
  put_text(o->path, L"C:\\Windows\\System32\\shell32.dll", 260); o->id = -(k + 1); o->index = f & 0x4000 ? k : 0; o->icon = 0;
  if (f & 0x100) o->icon = id >= 77 && id <= 80 ? LoadIconW(0, (wch *)(id == 78 ? 32515 : id == 79 ? 32516 : id == 80 ? 32513 : 32518)) : own_icon(k, f & 1 ? 16 : 32); // 방패, 경고, 알림, 오류
  return 0;
}
u32 API SHGetImageList(int size, const void *g, uptr *o) { *o = image_list(size == 1); if (!*o) return FAILED_; CALL_((void *)*o, 1); return 0; }
int API SHMapPIDLToSystemImageListIndex(Dir *d, const u16 *p, int *open) { u16 *q = d ? il_join(d->at, p) : il_dup(p); int i = icon_index(q, 0); if (open) *open = icon_index(q, 1); release(q); return i; }

typedef struct { uptr icon; int index; u32 attr; wch name[260], type[80]; } InfoW;
u32 API SHGetFileInfoW(const wch *p, u32 a, InfoW *o, u32 n, u32 f) {
  wch path[300]; u16 *id = NULL;
  if (f & 8) id = il_dup((const u16 *)p); else { put_text(path, p, 300); if (!(f & 0x10)) { GetFullPathNameW(p, 300, path, NULL); a = attr_of(path); } if (a != ~0u) id = il_from(path); }
  if (f & 0x2000) return a == ~0u ? 0 : ends(path, L".exe") ? 0x4550 : 0; // "PE": 32비트 프로그램
  if (!id) return 0;
  int plain = f & 0x10 && !(f & 8), i = plain ? icon_for(path, a, f >> 1 & 1) : icon_index(id, f >> 1 & 1), size = f & 1 ? 16 : 32;
  if (f & 8) { if (!il_path(id, path)) *path = 0; }
  if (o) {
    if (f & 0x100) o->icon = plain ? own_icon(i, size) : file_icon(path, i, size);
    if (f & 0x4100) o->index = i;
    if (f & 0x800) o->attr = item_attr(id);
    if (f & 0x200) { wch b[300]; show_name(id, 0, b); put_text(o->name, b, 260); }
    if (f & 0x400) { if (plain) type_for(path, a, o->type); else type_name(id, o->type); }
    if (f & 0x1000) { put_text(o->name, i == I_APP ? path : L"C:\\Windows\\System32\\shell32.dll", 260); o->index = i == I_APP ? 0 : i; }
  }
  release(id);
  return f & 0x4000 ? image_list(f & 1) : 1;
}
u32 API SHGetFileInfoA(const char *, u32, char *, u32, u32);
u32 API SHGetFileInfo(const char *p, u32 a, char *o, u32 n, u32 f) { return SHGetFileInfoA(p, a, o, n, f); }
u32 API SHGetFileInfoA(const char *p, u32 a, char *o, u32 n, u32 f) { // [아이콘][번호][속성][이름 260][종류 80]
  InfoW w = {0}; wch *s = f & 8 ? (wch *)p : wide(p); u32 r = SHGetFileInfoW(s, a, &w, sizeof w, f);
  if (!(f & 8)) release(s);
  if (o && r) { char *name = (char *)((InfoW *)o)->name; if (f & 0x4100) memcpy(o, &w, sizeof w.icon + 4); if (f & 0x800) ((InfoW *)o)->attr = w.attr; if (f & 0x1200) WideCharToMultiByte(0, 0, w.name, -1, name, 260, NULL, NULL); if (f & 0x400) WideCharToMultiByte(0, 0, w.type, -1, name + 260, 80, NULL, NULL); }
  return r;
}

// ---- 폴더 고르기 ----

typedef struct { uptr owner; const u16 *root; void *show; const void *title; u32 flags; int (STD *tell)(u32, u32, u32, uptr); uptr arg; int image; } Browse;
typedef struct { const Browse *b; const wch *title; u16 *got; u32 tree; } Pick;
typedef struct { u32 mask; uptr item; u32 state, smask; wch *text; int cap, image, sel, kids; iptr param; } TvItem;
typedef struct { uptr parent, after; TvItem i; int more; } TvNew;
static u32 tv_put(Pick *k, u32 up, u16 *at) {
  wch t[300], p[320]; show_name(at, 0, t); int kids = 1; Found f;
  if (il_path(at, p) && *at && il_last(at)[1] == K_NAME) { kids = 0; u32 n = lenw(p); put_text(p + n, p[n - 1] == '\\' ? L"*" : L"\\*", 4); u32 h = FindFirstFileW(p, &f); if (h != ~0u) { do kids |= f.attr & 16 && f.name[0] != '.'; while (FindNextFileW(h, &f)); FindClose(h); } }
  TvNew v = {up, 0xffff0002, {0x67, 0, 0, 0, t, 0, icon_index(at, 0), icon_index(at, 1), kids, (u32)at}};
  return SendMessageW(k->tree, 0x1132, 0, (u32)&v);
}
static u16 *tv_at(Pick *k, u32 item) { TvItem i = {4, item}; SendMessageW(k->tree, 0x113e, 0, (u32)&i); return (u16 *)i.param; }
static void tv_open(Pick *k, u32 item) { // 처음 펼칠 때 채운다
  u16 *at = tv_at(k, item), *q; List *l;
  if (SendMessageW(k->tree, 0x110a, 4, item)) return;
  Dir *d = dir_new(il_dup(at)); dir_enum(d, 0, 0x20, &l);
  while (!list_next(l, 1, &q, NULL)) { tv_put(k, item, il_join(at, q)); release(q); }
  list_drop(l); dir_drop(d);
}
static int STD pick_proc(u32 h, u32 m, u32 a, u32 b) {
  Pick *k = (Pick *)GetWindowLongW(h, DLG_USER);
  if (m == 0x110) {
    k = (Pick *)b; SetWindowLongW(h, DLG_USER, b); k->tree = GetDlgItem(h, 100); SendMessageW(k->tree, 0x1109, 0, image_list(1));
    u16 *top = k->b->root ? il_dup(k->b->root) : il_item(K_PC, L"", 0); u32 r = tv_put(k, 0xffff0000, top); SendMessageW(k->tree, 0x1102, 2, r); SendMessageW(k->tree, 0x110b, 9, r);
    if (k->b->tell) k->b->tell(h, 1, 0, k->b->arg);
    return 1;
  }
  if (!k) return 0;
  if (m == 0x4e) {
    u32 *n = (u32 *)b; int code = n[2];
    if (n[1] == 100 && (code == -405 || code == -454) && n[3] == 2) tv_open(k, n[15]);
    if (n[1] == 100 && (code == -402 || code == -451)) { u16 *at = tv_at(k, n[15]); wch p[300]; EnableWindow(GetDlgItem(h, 1), !(k->b->flags & 1) || il_path(at, p)); if (k->b->tell) k->b->tell(h, 2, (u32)at, k->b->arg); }
    return 0;
  }
  if (m == 0x465) { EnableWindow(GetDlgItem(h, 1), b); return 1; }
  if (m == 0x466 || m == 0x467) { // 처음 고를 폴더를 프로그램이 알려 준다
    u16 *want = !a ? il_dup((u16 *)b) : m == 0x466 ? ILCreateFromPathA((char *)b) : ILCreateFromPathW((wch *)b); u32 item = SendMessageW(k->tree, 0x110a, 0, 0);
    while (want && item) { u16 *at = tv_at(k, item); if (ILIsEqual(at, want)) { SendMessageW(k->tree, 0x110b, 9, item); break; } if (ILFindChild(at, want)) { tv_open(k, item); SendMessageW(k->tree, 0x1102, 2, item); item = SendMessageW(k->tree, 0x110a, 4, item); } else item = SendMessageW(k->tree, 0x110a, 1, item); }
    release(want); return 1;
  }
  if (m == 0x111 && (LO(a) == 1 || LO(a) == 2)) { if (LO(a) == 1) { u32 i = SendMessageW(k->tree, 0x110a, 9, 0); if (i) k->got = il_dup(tv_at(k, i)); } EndDialog(h, LO(a) == 1); return 1; }
  return 0;
}
static u16 *browse(const Browse *b, const wch *title) {
  Pick k = {b, title}; LoadLibraryW(L"comctl32.dll");
  It v[] = {{TXT, title ? title : L"", 0, 8, 8, 200, 20, -1}, {(int)L"SysTreeView32", L"", 0x810027, 8, 32, 200, 130, 100}, {BTN, L"OK", 0x10001, 104, 170, 50, 14, 1}, {BTN, L"Cancel", 0x10000, 158, 170, 50, 14, 2}};
  dlg_run(L"Browse For Folder", 216, 192, v, 4, b->owner, pick_proc, (u32)&k);
  return k.got;
}
u16 *API SHBrowseForFolderW(Browse *b) { u16 *r = browse(b, b->title); if (r && b->show) { wch t[300]; show_name(r, 0, t); put_text(b->show, t, 260); } if (r) b->image = icon_index(r, 0); return r; }
u16 *API SHBrowseForFolderA(Browse *b) { wch *t = wide(b->title); u16 *r = browse(b, t); release(t); if (r && b->show) { wch n[300]; show_name(r, 0, n); WideCharToMultiByte(0, 0, n, -1, b->show, 260, NULL, NULL); } if (r) b->image = icon_index(r, 0); return r; }
u16 *API SHBrowseForFolder(Browse *b) { return SHBrowseForFolderA(b); }
