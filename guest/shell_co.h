// 셸이 만들어 주는 물건들: 바로 가기 파일, 작업 표시줄, 끌어 놓기 그림, 자동 완성.
// 작업 표시줄처럼 가짜 PC에 보이지 않는 것은 받아 두고 "했다"고만 답한다.

static void *LINK_W[], *LINK_A[], *LINK_F[];
typedef struct { void **w, **a, **f; u32 refs; wch path[300], about[300], dir[300], args[1024], icon[300], file[300]; int at, show; u16 key; u8 dirty; } Link;
#define FACE(p, i) ((Link *)((void **)(p) - (i))) /* i번째 얼굴에서 본래 자리로 */
static u32 link_query(Link *l, const u32 *g, void **o) {
  if (!o) return BAD_POINTER;
  *o = *g == 0 || *g == 0x214f9 ? (void *)&l->w : *g == 0x214ee ? (void *)&l->a : *g == 0x10b || *g == 0x10c ? (void *)&l->f : NULL;
  if (!*o) return NO_FACE; l->refs++; return 0;
}
static u32 link_drop(Link *l) { u32 n = --l->refs; if (!n) release(l); return n; }
#define FACES(n, i) static u32 STD n##_query(void *p, const u32 *g, void **o) { return link_query(FACE(p, i), g, o); } static u32 STD n##_add(void *p) { return ++FACE(p, i)->refs; } static u32 STD n##_drop(void *p) { return link_drop(FACE(p, i)); }
FACES(lw, 0) FACES(la, 1) FACES(lf, 2)
/** 글 하나를 넣고 꺼내는 함수 네 개(W, A) */
#define WORDS(name, fld, cap) \
  static u32 STD lw_get##name(void *p, wch *o, int n) { put_text(o, FACE(p, 0)->fld, n); return 0; } static u32 STD lw_set##name(void *p, const wch *s) { put_text(FACE(p, 0)->fld, s, cap); FACE(p, 0)->dirty = 1; return 0; } \
  static u32 STD la_get##name(void *p, char *o, int n) { WideCharToMultiByte(0, 0, FACE(p, 1)->fld, -1, o, n, NULL, NULL); return 0; } static u32 STD la_set##name(void *p, const char *s) { wch *w = wide(s); put_text(FACE(p, 1)->fld, w, cap); release(w); FACE(p, 1)->dirty = 1; return 0; }
WORDS(about, about, 300) WORDS(dir, dir, 300) WORDS(args, args, 1024)
static u32 STD lw_path(void *p, wch *o, int n, Found *f, u32 how) { Link *l = FACE(p, 0); put_text(o, l->path, n); if (f) { memset(f, 0, sizeof *f); u32 h = FindFirstFileW(l->path, f); if (h != ~0u) FindClose(h); } return l->path[0] ? 0 : 1; }
static u32 STD la_path(void *p, char *o, int n, void *f, u32 how) { Link *l = FACE(p, 1); WideCharToMultiByte(0, 0, l->path, -1, o, n, NULL, NULL); return l->path[0] ? 0 : 1; }
static u32 STD lw_setpath(void *p, const wch *s) { Link *l = FACE(p, 0); wch t[300]; int n = 0; if (*s == '"') s++; put_text(t, s, 300); while (t[n] && t[n] != '"') n++; t[n] = 0; put_text(l->path, t, 300); l->dirty = 1; return 0; }
static u32 STD la_setpath(void *p, const char *s) { wch *w = wide(s); lw_setpath(&FACE(p, 1)->w, w); release(w); return 0; }
#define BOTH(name, args, call) static u32 STD lw_##name args { Link *l = FACE(p, 0); call } static u32 STD la_##name args { Link *l = FACE(p, 1); call }
BOTH(getid, (void *p, u16 **o), *o = l->path[0] ? il_from(l->path) : NULL; return !*o;) BOTH(setid, (void *p, const u16 *id), il_path(id, l->path); return 0;)
BOTH(getkey, (void *p, u16 *k), *k = l->key; return 0;) BOTH(setkey, (void *p, u32 k), l->key = k; return 0;) BOTH(getshow, (void *p, int *k), *k = l->show; return 0;) BOTH(setshow, (void *p, int k), l->show = k; return 0;)
BOTH(relative, (void *p, void *s, u32 r), return 0;) BOTH(resolve, (void *p, u32 h, u32 f), return attr_of(l->path) == ~0u;)
static u32 STD lw_geticon(void *p, wch *o, int n, int *i) { put_text(o, FACE(p, 0)->icon, n); *i = FACE(p, 0)->at; return 0; }
static u32 STD la_geticon(void *p, char *o, int n, int *i) { WideCharToMultiByte(0, 0, FACE(p, 1)->icon, -1, o, n, NULL, NULL); *i = FACE(p, 1)->at; return 0; }
static u32 STD lw_seticon(void *p, const wch *s, int i) { put_text(FACE(p, 0)->icon, s, 300); FACE(p, 0)->at = i; return 0; }
static u32 STD la_seticon(void *p, const char *s, int i) { wch *w = wide(s); lw_seticon(&FACE(p, 1)->w, w, i); release(w); return 0; }
#define LINKS(k) k##_query, k##_add, k##_drop, k##_path, k##_getid, k##_setid, k##_getabout, k##_setabout, k##_getdir, k##_setdir, k##_getargs, k##_setargs, k##_getkey, k##_setkey, k##_getshow, k##_setshow, k##_geticon, k##_seticon, k##_relative, k##_resolve, k##_setpath
static void *LINK_W[] = {LINKS(lw)}, *LINK_A[] = {LINKS(la)};

// 바로 가기 파일(.lnk)의 꼴은 마이크로소프트가 공개한 문서(MS-SHLLINK)를 따른다. 진짜 윈도우에서도 열리는 꼴이다
static const Guid LNK = {0x21401, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
static u8 *put_word(u8 *p, const wch *s) { u32 n = lenw(s); *(u16 *)p = n; memcpy(p + 2, s, 2 * n); return p + 2 + 2 * n; }
static u32 STD lf_save(void *q, const wch *to, int keep) {
  Link *l = FACE(q, 2); if (!to) to = l->file; u8 *b = alloc(9000), *p = b; u32 *h = (u32 *)b, n;
  h[0] = 0x4c; memcpy(b + 4, &LNK, 16); h[5] = 0x82 | (l->about[0] ? 4 : 0) | (l->dir[0] ? 0x10 : 0) | (l->args[0] ? 0x20 : 0) | (l->icon[0] ? 0x40 : 0);
  u32 a = attr_of(l->path); h[6] = a == ~0u ? 0 : a; h[14] = l->at; h[15] = l->show ? l->show : 1; *(u16 *)(b + 64) = l->key; p += 0x4c;
  u32 *i = (u32 *)p; int len = WideCharToMultiByte(0, 0, l->path, -1, (char *)p + 0x2d, 600, NULL, NULL); // 드라이브 정보 0x11바이트 뒤에 경로
  i[1] = 0x1c; i[2] = 1; i[3] = 0x1c; i[4] = 0x2d; i[6] = 0x2d + len; i[7] = 0x11; i[8] = 3; i[10] = 0x10; i[0] = 0x2d + len + 1; p += i[0];
  if (l->about[0]) p = put_word(p, l->about); if (l->dir[0]) p = put_word(p, l->dir); if (l->args[0]) p = put_word(p, l->args); if (l->icon[0]) p = put_word(p, l->icon);
  *(u32 *)p = 0; p += 4;
  u32 f = CreateFileW(to, 0x40000000, 0, NULL, 2, 0x80, 0); if (f == ~0u) { release(b); return 0x80070003; }
  WriteFile(f, b, p - b, &n, NULL); CloseHandle(f); release(b); if (keep) put_text(l->file, to, 300); l->dirty = 0; return 0;
}
static const u8 *get_word(const u8 *p, const u8 *end, wch *o, int cap, int wide_) {
  if (p + 2 > end) return end; u32 n = *(u16 *)p, i; p += 2; if (p + (wide_ ? 2 * n : n) > end) return end;
  for (i = 0; i < n && i < cap - 1; i++) o[i] = wide_ ? ((wch *)p)[i] : p[i]; o[i] = 0; return p + (wide_ ? 2 * n : n);
}
static u32 STD lf_load(void *q, const wch *from, u32 mode) {
  Link *l = FACE(q, 2); u32 f = CreateFileW(from, 0x80000000, 1, NULL, 3, 0, 0), n; if (f == ~0u) return 0x80070002;
  u32 size = GetFileSize(f, NULL); u8 *b = alloc(size + 4); ReadFile(f, b, size, &n, NULL); CloseHandle(f);
  const u8 *p = b + 0x4c, *end = b + size; u32 k = size >= 0x4c ? ((u32 *)b)[5] : 0; wch t[300];
  if (size < 0x4c || *(u32 *)b != 0x4c || memcmp(b + 4, &LNK, 16)) { release(b); return FAILED_; }
  l->at = ((int *)b)[14]; l->show = ((int *)b)[15]; l->key = *(u16 *)(b + 64);
  if (k & 1 && p + 2 <= end) p += 2 + *(u16 *)p;
  if (k & 2 && p + 0x1c <= end) { const u32 *i = (u32 *)p; if (i[2] & 1 && i[4] < i[0] && p + i[0] <= end) { u32 c = i[4]; int j = 0; for (; c < i[0] && p[c] && j < 299; c++) l->path[j++] = p[c]; l->path[j] = 0; } p = i[0] > end - p ? end : p + i[0]; }
  int w = k >> 7 & 1;
  if (k & 4) p = get_word(p, end, l->about, 300, w); if (k & 8) p = get_word(p, end, t, 300, w); if (k & 16) p = get_word(p, end, l->dir, 300, w); if (k & 32) p = get_word(p, end, l->args, 1024, w); if (k & 64) p = get_word(p, end, l->icon, 300, w);
  put_text(l->file, from, 300); release(b); return 0;
}
static u32 STD lf_class(void *q, Guid *g) { *g = LNK; return 0; }
static u32 STD lf_dirty(void *q) { return !FACE(q, 2)->dirty; }
static u32 STD lf_done(void *q, void *s) { return 0; }
static u32 STD lf_where(void *q, wch **o) { *o = copy_of(FACE(q, 2)->file); return 0; }
static void *LINK_F[] = {lf_query, lf_add, lf_drop, lf_class, lf_dirty, lf_load, lf_save, lf_done, lf_where};

// 보이지 않는 것들. 받는 칸 수만 맞으면 된다
static u32 STD any_query(Obj *t, const u32 *g, void **o) { *o = t; t->refs++; return 0; }
static u32 STD any_drop(Obj *t) { u32 n = --t->refs; if (!n) release(t); return n; }
static u32 STD ok0(void *t) { return 0; }
static u32 STD ok1(void *t, u32 a) { return 0; }
static u32 STD ok2(void *t, u32 a, u32 b) { return 0; }
static u32 STD ok3(void *t, u32 a, u32 b, u32 c) { return 0; }
static u32 STD ok4(void *t, u32 a, u32 b, u32 c, u32 d) { return 0; }
static u32 STD ok5(void *t, u32 a, u32 b, u32 c, u32 d, u32 e) { return 0; }
static u32 STD ok_get(void *t, uptr *o) { *o = 0; return 0; }
static void *TASKBAR[] = {any_query, com_add, any_drop, ok0, ok1, ok1, ok1, ok1, ok2, ok5, ok2, ok2, ok1, ok2, ok3, ok3, ok3, ok2, ok3, ok2, ok2, ok2};
static void *DROP_PIC[] = {any_query, com_add, any_drop, ok4, ok0, ok2, ok3, ok1}, *DRAG_PIC[] = {any_query, com_add, any_drop, ok2, ok3};
static void *COMPLETE[] = {any_query, com_add, any_drop, ok4, ok1, ok1, ok_get};

static u32 make(u32 cls, const u32 *g, void **o) {
  *o = NULL;
  if (cls == 0x21401) { Link *l = alloc(sizeof *l); *l = (Link){LINK_W, LINK_A, LINK_F, 1}; l->show = 1; u32 e = link_query(l, g, o); link_drop(l); return e; }
  void **vt = NULL;
  if (cls == 0x56fdf344 && (!*g || *g == 0x56fdf342 || *g == 0x602d4995 || *g == 0xea1afb91 || *g == 0xc43dc798)) vt = TASKBAR;
  if (cls == 0x4657278a) vt = *g == 0xde5bf786 ? DRAG_PIC : *g == 0x4657278b || !*g ? DROP_PIC : NULL;
  if (cls == 0x00bb2763 && (!*g || *g == 0x00bb2762 || *g == 0xeac04bc0)) vt = COMPLETE;
  if (cls == 0x21400) { *o = NULL; Dir *d = dir_new(il_new(2)); u32 e = dir_query(d, g, o); dir_drop(d); return e; }
  if (!vt) return NO_FACE;
  Obj *t = alloc(sizeof *t); t->vt = vt; t->refs = 1; *o = t; return 0;
}
typedef struct { void **vt; u32 refs, cls; } Shop;
static u32 STD shop_query(Shop *t, const u32 *g, void **o) { if (*g > 1) { *o = NULL; return NO_FACE; } *o = t; t->refs++; return 0; }
static u32 STD shop_make(Shop *t, void *up, const u32 *g, void **o) { if (up) { *o = NULL; return 0x80040110; } return make(t->cls, g, o); }
static void *SHOP[] = {shop_query, com_add, any_drop, shop_make, ok1};
u32 API DllGetClassObject(const u32 *cls, const u32 *g, void **o) {
  static const u32 V[] = {0x21401, 0x21400, 0x56fdf344, 0x4657278a, 0x00bb2763};
  *o = NULL;
  for (int i = 0; i < 5; i++) if (V[i] == *cls) { Shop *t = alloc(sizeof *t); t->vt = SHOP; t->refs = 1; t->cls = *cls; u32 e = shop_query(t, g, o); any_drop((Obj *)t); return e; }
  return 0x80040111;
}
u32 API SHCoCreateInstance(const wch *s, const Guid *cls, void *up, const Guid *g, void **o) { u32 (STD *f)(const Guid *, void *, u32, const Guid *, void **) = (void *)GetProcAddress(LoadLibraryW(L"ole32.dll"), "CoCreateInstance"); *o = NULL; return f && cls ? f(cls, up, 1, g, o) : FAILED_; }

/** 네트워크 주소를 적는 칸. 글자를 치는 것은 보통 입력칸과 같고, 주소가 맞는지 묻는 것(NCM_GETADDRESS)에만 "아니오"라고 답한다 */
// from user32.dll
int K GetClassInfoExW(u32, const wch *, ClassW *);
// from kernel32.dll
static int (STD *plain_edit)(u32, u32, u32, u32);
static int STD address_box(u32 w, u32 m, u32 a, u32 b) { if (m == 0x401) return 0x80004001; if (m == 0x402 || m == 0x403) return 0; return plain_edit(w, m, a, b); }
int API InitNetworkAddressControl(void) {
  ClassW c = {48};
  if (plain_edit) return 1;
  if (!GetClassInfoExW(0, L"EDIT", &c)) return 0;
  plain_edit = (void *)c.proc; c.size = 48; c.proc = (void *)address_box; c.name = L"msctls_netaddress"; c.style |= 0x4000;
  return RegisterClassExW(&c) != 0;
}
