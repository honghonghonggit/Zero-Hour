// 그림 모음: 같은 크기의 작은 그림들을 세로로 이어 붙인 한 장(32비트, 투명도 포함)

typedef struct { uptr magic; int cx, cy, n, cap; u32 bk, bmp, *px, flags; int over[16]; int dx, dy, refs; } Images;
static void *IMG_VT[]; // 이 자리의 주소가 그림 모음이라는 표시이면서, IImageList로 부르는 프로그램을 위한 함수 표다
#define IMG ((u32)IMG_VT)
static Images *IL(u32 h) { Images *i = (Images *)h; return h > 0x10000 && i->magic == IMG ? i : NULL; }
static u32 dib(int w, int h, u32 **bits) { int b[11] = {40, w, -h, 1 | 32 << 16}; return CreateDIBSection(0, b, 0, (void **)bits, NULL, 0); }
static void grow(Images *i, int n) {
  if (n <= i->cap) return;
  int cap = MAX(n, i->cap * 2 + 4); u32 *px, b = dib(i->cx, i->cy * cap, &px);
  if (i->n) memcpy(px, i->px, i->n * i->cx * i->cy * 4);
  if (i->bmp) DeleteObject(i->bmp);
  i->bmp = b; i->px = px; i->cap = cap;
}
u32 API ImageList_Create(int cx, int cy, u32 f, int n, int g) { if (cx <= 0 || cy <= 0) return 0; Images *i = alloc(sizeof *i); *i = (Images){IMG, cx, cy, 0, 0, 0xffffffff, .flags = f, .refs = 1}; for (int k = 0; k < 16; k++) i->over[k] = -1; grow(i, n + 1); return (u32)i; }
int API ImageList_Destroy(u32 h) { Images *i = IL(h); if (!i) return 0; if (--i->refs > 0) return 1; DeleteObject(i->bmp); i->magic = 0; release(i); return 1; }
int API ImageList_GetImageCount(u32 h) { Images *i = IL(h); return i ? i->n : 0; }
int API ImageList_SetImageCount(u32 h, u32 n) { Images *i = IL(h); if (!i) return 0; grow(i, n); i->n = n; return 1; }
int API ImageList_GetIconSize(u32 h, int *x, int *y) { Images *i = IL(h); if (!i) return 0; if (x) *x = i->cx; if (y) *y = i->cy; return 1; }
int API ImageList_SetIconSize(u32 h, int x, int y) { Images *i = IL(h); if (!i) return 0; i->cx = x; i->cy = y; i->n = i->cap = 0; if (i->bmp) DeleteObject(i->bmp); i->bmp = 0; grow(i, 4); return 1; }
u32 API ImageList_SetBkColor(u32 h, u32 c) { Images *i = IL(h); if (!i) return ~0u; u32 o = i->bk; i->bk = c; return o; }
u32 API ImageList_GetBkColor(u32 h) { Images *i = IL(h); return i ? i->bk : ~0u; }
int API ImageList_SetOverlayImage(u32 h, int k, int o) { Images *i = IL(h); if (!i || o < 1 || o > 15) return 0; i->over[o] = k; return 1; }
/** 그림 한 장을 32비트로 옮겨 적는다. 투명한 곳은 0, 나머지는 불투명. 색에 투명도를 곱해 둔 모양이다 */
static void load_px(u32 bmp, int w, int h, u32 *out, u32 mask, u32 key, int how) { // how: 0 가림 그림, 1 투명색, 2 왼쪽 위 색이 투명
  int bm[6]; GetObjectW(bmp, 24, bm); int deep = bm[4] >> 16 == 32, alpha = 0;
  u32 *p, *q = NULL, b = dib(w, h, &p), m = 0, a = CreateCompatibleDC(0), c = CreateCompatibleDC(0), oa = SelectObject(a, b), oc = SelectObject(c, bmp);
  BitBlt(a, 0, 0, w, h, c, 0, 0, 0xcc0020);
  if (deep) for (int i = 0; i < w * h && !alpha; i++) alpha = p[i] >> 24 && p[i] >> 24 != 255;
  if (deep && !alpha && !mask && !how) { int z = 0, f = 0; for (int i = 0; i < w * h; i++) if (p[i] >> 24) f = 1; else z = 1; alpha = z && f; }
  if (mask) { m = dib(w, h, &q); SelectObject(a, m); SelectObject(c, mask); BitBlt(a, 0, 0, w, h, c, 0, 0, 0xcc0020); }
  if (how == 2) key = p[0] & 0xffffff;
  for (int i = 0; i < w * h; i++) {
    u32 v = p[i], t = v >> 24;
    if (alpha) out[i] = t == 255 ? v : t == 0 ? 0 : t << 24 | (v >> 16 & 255) * t / 255 << 16 | (v >> 8 & 255) * t / 255 << 8 | (v & 255) * t / 255;
    else if (q ? q[i] & 0xffffff : how && (v & 0xffffff) == key) out[i] = 0;
    else out[i] = v | 0xff000000;
  }
  SelectObject(a, oa); SelectObject(c, oc); DeleteDC(a); DeleteDC(c); DeleteObject(b); if (m) DeleteObject(m);
}
static int add(Images *i, u32 bmp, u32 mask, u32 key, int how) {
  int bm[6]; if (!GetObjectW(bmp, 24, bm)) return -1;
  int w = bm[1], h = bm[2], n = MAX(1, w / i->cx), at = i->n; if (w < i->cx) w = i->cx;
  u32 *t = alloc(w * h * 4); load_px(bmp, w, h, t, mask, key, how); grow(i, i->n + n);
  for (int k = 0; k < n; k++) for (int y = 0; y < i->cy; y++) for (int x = 0; x < i->cx; x++) i->px[((at + k) * i->cy + y) * i->cx + x] = y < h ? t[y * w + k * i->cx + x] : 0;
  i->n += n; release(t); return at;
}
int API ImageList_Add(u32 h, u32 b, u32 m) { Images *i = IL(h); return i ? add(i, b, m, 0, 0) : -1; }
int API ImageList_AddMasked(u32 h, u32 b, u32 c) { Images *i = IL(h); return i ? add(i, b, 0, rgb(c) & 0xffffff, c == 0xff000000 ? 2 : c == ~0u ? 0 : 1) : -1; }
int API ImageList_Replace(u32 h, int k, u32 b, u32 m) { Images *i = IL(h); if (!i || k < 0 || k >= i->n) return 0; int n = i->n; int at = add(i, b, m, 0, 0); if (at >= 0) memcpy(i->px + k * i->cx * i->cy, i->px + at * i->cx * i->cy, i->cx * i->cy * 4); i->n = n; return at >= 0; }
int API ImageList_ReplaceIcon(u32 h, int k, u32 ic) {
  Images *i = IL(h); if (!i || k >= i->n || !ic) return -1; if (k < 0) { grow(i, i->n + 1); k = i->n++; }
  // 바탕을 흰색과 검은색으로 두 번 그려 투명도를 알아낸다
  u32 *a, *b, x = dib(i->cx, i->cy, &a), y = dib(i->cx, i->cy, &b), dc = CreateCompatibleDC(0), o = SelectObject(dc, x); int n = i->cx * i->cy;
  memset(a, 0, n * 4); memset(b, 0xff, n * 4); DrawIconEx(dc, 0, 0, ic, i->cx, i->cy, 0, 0, 3); SelectObject(dc, y); DrawIconEx(dc, 0, 0, ic, i->cx, i->cy, 0, 0, 3);
  for (int j = 0; j < n; j++) { int t = 255 - (int)((b[j] >> 8 & 255) - (a[j] >> 8 & 255)); t = MAX(0, MIN(255, t)); i->px[k * n + j] = t << 24 | (t ? a[j] & 0xffffff : 0); }
  SelectObject(dc, o); DeleteDC(dc); DeleteObject(x); DeleteObject(y); return k;
}
int API ImageList_AddIcon(u32 h, u32 ic) { return ImageList_ReplaceIcon(h, -1, ic); }
int API ImageList_Remove(u32 h, int k) { Images *i = IL(h); if (!i || k >= i->n) return 0; if (k < 0) { i->n = 0; return 1; } int s = i->cx * i->cy; memmove(i->px + k * s, i->px + (k + 1) * s, (i->n - k - 1) * s * 4); i->n--; return 1; }
int API ImageList_Copy(u32 d, int a, u32 s, int b, u32 f) { Images *i = IL(d), *j = IL(s); if (!i || !j || a < 0 || b < 0 || a >= i->n || b >= j->n) return 0; int n = i->cx * i->cy; if (n != j->cx * j->cy) return 0; for (int k = 0; k < n; k++) { u32 t = i->px[a * n + k]; i->px[a * n + k] = j->px[b * n + k]; if (f & 1) j->px[b * n + k] = t; } return 1; }
u32 API ImageList_Duplicate(u32 h) { Images *i = IL(h); if (!i) return 0; Images *j = IL(ImageList_Create(i->cx, i->cy, i->flags, i->n, 0)); memcpy(j->px, i->px, i->n * i->cx * i->cy * 4); j->n = i->n; j->bk = i->bk; memcpy(j->over, i->over, sizeof i->over); return (u32)j; }
static int img_draw(Images *i, int k, u32 dc, int x, int y, int cx, int cy, u32 f, u32 bk, int faint) {
  if (!i || k < 0 || k >= i->n) return 0;
  if (!cx) cx = i->cx; if (!cy) cy = i->cy;
  if (bk == 0xff000000) bk = i->bk;
  Rect r = {x, y, x + cx, y + cy}; if (bk != 0xffffffff && !(f & 1)) fill(dc, r, rgb(bk));
  int n = i->cx * i->cy; u32 *src = i->px + k * n, *p, b = dib(i->cx, i->cy, &p), s = CreateCompatibleDC(dc), o = SelectObject(s, b);
  if (f & 0x10) for (int j = 0; j < n; j++) p[j] = src[j] >> 24 ? 0xff000000 : 0xffffffff; else memcpy(p, src, n * 4);
  if (f & 6) for (int j = 0; j < n; j++) { u32 t = p[j] >> 24; if (t) p[j] = p[j] & 0xff000000 | (((p[j] >> 16 & 255) + 0x2f * t / 255) / 2) << 16 | (((p[j] >> 8 & 255) + 0x6f * t / 255) / 2) << 8 | ((p[j] & 255) + 0xed * t / 255) / 2; }
  if (faint) for (int j = 0; j < n; j++) { u32 t = p[j] >> 24, g = ((p[j] >> 16 & 255) * 3 + (p[j] >> 8 & 255) * 6 + (p[j] & 255)) / 10; t = t * 2 / 5; g = g * 2 / 5 + t / 4; g = MIN(g, t); p[j] = t << 24 | g << 16 | g << 8 | g; }
  int ov = f >> 8 & 15; if (ov && i->over[ov] >= 0 && i->over[ov] < i->n) { u32 *q = i->px + i->over[ov] * n; for (int j = 0; j < n; j++) if (q[j] >> 24) p[j] = q[j]; }
  if (f & 0x10) BitBlt(dc, x, y, cx, cy, s, 0, 0, 0xcc0020); else GdiAlphaBlend(dc, x, y, cx, cy, s, 0, 0, i->cx, i->cy, 0x01ff0000);
  SelectObject(s, o); DeleteDC(s); DeleteObject(b); return 1;
}
int API ImageList_Draw(u32 h, int k, u32 dc, int x, int y, u32 f) { return img_draw(IL(h), k, dc, x, y, 0, 0, f, 0xff000000, 0); }
int API ImageList_DrawEx(u32 h, int k, u32 dc, int x, int y, int cx, int cy, u32 bk, u32 fg, u32 f) { return img_draw(IL(h), k, dc, x, y, cx, cy, f, bk, 0); }
static int draw_thin(const u32 *p) { return img_draw(IL(p[1]), p[2], p[3], p[4], p[5], p[6], p[7], p[12], p[10], p[0] > 56 && p[14] & 4); }
int API ImageList_DrawIndirect(const u32 *p) { NARROW(p, "#pdpdddddddddddd"); return draw_thin(p); }
u32 API ImageList_GetIcon(u32 h, int k, u32 f) {
  Images *i = IL(h); if (!i || k < 0 || k >= i->n) return 0;
  int n = i->cx * i->cy; u32 *p, b = dib(i->cx, i->cy, &p); memcpy(p, i->px + k * n, n * 4); for (int j = 0; j < n; j++) { u32 t = p[j] >> 24; if (t && t < 255) p[j] = t << 24 | (p[j] >> 16 & 255) * 255 / t << 16 | (p[j] >> 8 & 255) * 255 / t << 8 | (p[j] & 255) * 255 / t; }
  int st = (i->cx + 15) / 16 * 2; u8 *m = alloc(st * i->cy); for (int y = 0; y < i->cy; y++) for (int x = 0; x < i->cx; x++) if (!(p[y * i->cx + x] >> 24)) m[y * st + x / 8] |= 0x80 >> (x & 7);
  u32 mb = CreateBitmap(i->cx, i->cy, 1, 1, m), r = CreateIconIndirect(&(IconInfo){1, 0, 0, mb, b}); DeleteObject(b); DeleteObject(mb); release(m); return r;
}
typedef struct { uptr image, mask; int unused[2]; Rect r; } ImageInfo;
int API ImageList_GetImageInfo(u32 h, int k, ImageInfo *p) { Images *i = IL(h); if (!i || k < 0 || k >= i->n) return 0; p->image = i->bmp; p->mask = 0; p->unused[0] = p->unused[1] = 0; p->r = (Rect){0, k * i->cy, i->cx, (k + 1) * i->cy}; return 1; }
int API ImageList_GetImageRect(u32 h, int k, Rect *r) { Images *i = IL(h); if (!i || k < 0 || k >= i->n) return 0; *r = (Rect){0, k * i->cy, i->cx, (k + 1) * i->cy}; return 1; }
u32 API ImageList_LoadImageW(u32 inst, const wch *n, int cx, int g, u32 key, u32 type, u32 f) {
  u32 b = LoadImageW(inst, n, type, 0, 0, f); if (!b) return 0; int bm[6] = {0}; if (type == 1) { u32 r = ImageList_Create(32, 32, 32, 1, 0); ImageList_ReplaceIcon(r, -1, b); return r; }
  GetObjectW(b, 24, bm); if (!cx) cx = bm[2]; u32 r = ImageList_Create(cx, bm[2], 32, bm[1] / cx, g); if (key == ~0u) ImageList_Add(r, b, 0); else ImageList_AddMasked(r, b, key); DeleteObject(b); return r;
}
u32 API ImageList_LoadImageA(u32 inst, const char *n, int cx, int g, u32 key, u32 type, u32 f) { wch *w = wide_id(n); u32 r = ImageList_LoadImageW(inst, w, cx, g, key, type, f); if (!IS_ID(n)) release(w); return r; }
u32 API ImageList_Merge(u32 a, int i, u32 b, int j, int dx, int dy) {
  Images *p = IL(a), *q = IL(b); if (!p || !q) return 0; int w = MAX(p->cx, q->cx + dx), h = MAX(p->cy, q->cy + dy); Images *r = IL(ImageList_Create(w, h, 32, 1, 0)); r->n = 1; memset(r->px, 0, w * h * 4);
  for (int y = 0; y < p->cy; y++) for (int x = 0; x < p->cx; x++) if (i < p->n) r->px[y * w + x] = p->px[(i * p->cy + y) * p->cx + x];
  for (int y = 0; y < q->cy; y++) for (int x = 0; x < q->cx; x++) if (j < q->n && x + dx >= 0 && y + dy >= 0) { u32 v = q->px[(j * q->cy + y) * q->cx + x]; if (v >> 24) r->px[(y + dy) * w + x + dx] = v; }
  return (u32)r;
}
// 파일로 적을 때의 모양: 머리말 28바이트 뒤에 네 칸씩 늘어놓은 그림 한 장, 가림 그림 한 장이 .bmp 모양 그대로 붙는다.
// 델파이로 만든 프로그램은 화면의 아이콘을 이 모양으로 실행 파일에 넣어 둔다.
typedef struct __attribute__((packed)) { u16 magic, ver, n, max, grow, cx, cy; u32 bk; u16 flags; i16 over[4]; } ListHead;
enum { PER_ROW = 4 };
#define STREAM(s, i, p, n) (((u32(STD *)(void *, void *, u32, u32 *))(*(void ***)(s))[i])(s, p, n, &got) < 0x80000000 && got == (u32)(n))
static int put_bmp(void *s, int w, int h, int deep, const void *bits, int size) {
  u32 got, table = deep == 1 ? 8 : 0, info[12] = {40, w, h, 1 | deep << 16, 0, size, 0, 0, 0, 0, 0, 0xffffff}; u16 f[7] = {0x4d42}; *(u32 *)(f + 1) = 54 + table + size; *(u32 *)(f + 5) = 54 + table;
  return STREAM(s, 4, f, 14) && STREAM(s, 4, info, 40 + table) && STREAM(s, 4, (void *)bits, size);
}
static u32 get_bmp(void *s) {
  u32 got; u16 f[7]; struct { int size, w, h; u16 planes, deep; u32 how, len, x, y, used, imp, table[256]; } v = {0};
  if (!STREAM(s, 3, f, 14) || f[0] != 0x4d42 || !STREAM(s, 3, &v, 40) || v.size != 40 || v.how || v.w <= 0 || v.w > 16384 || v.h <= 0 || v.h > 16384 || v.deep > 32) return 0;
  u32 colors = v.deep > 8 ? 0 : v.used && v.used <= 256 ? v.used : 1u << v.deep, len = (v.w * v.deep + 31) / 32 * 4 * v.h; if (colors && !STREAM(s, 3, v.table, colors * 4)) return 0;
  void *bits, *t = alloc(len); u32 b = STREAM(s, 3, t, len) ? CreateDIBSection(0, &v, 0, &bits, NULL, 0) : 0; if (b) memcpy(bits, t, len); release(t); return b;
}
int API ImageList_Write(u32 h, void *s) {
  Images *i = IL(h); if (!i || !s) return 0; u32 got; ListHead k = {0x4c49, 0x101, i->n, i->n + 4, 4, i->cx, i->cy, i->bk, i->flags | 1}; for (int j = 0; j < 4; j++) k.over[j] = i->over[j + 1];
  int w = i->cx * PER_ROW, tall = i->cy * ((k.max + PER_ROW - 1) / PER_ROW), st = (w + 31) / 32 * 4; u32 *p = alloc(w * tall * 4); u8 *m = alloc(st * tall);
  for (int j = 0; j < k.max; j++) for (int y = 0; y < i->cy; y++) for (int x = 0; x < i->cx; x++) {
    int col = j % PER_ROW * i->cx + x, row = tall - 1 - (j / PER_ROW * i->cy + y); u32 v = j < i->n ? i->px[(j * i->cy + y) * i->cx + x] : 0, t = v >> 24;
    if (!t) m[row * st + col / 8] |= 0x80 >> (col & 7); else p[row * w + col] = t << 24 | (v >> 16 & 255) * 255 / t << 16 | (v >> 8 & 255) * 255 / t << 8 | (v & 255) * 255 / t;
  }
  int ok = STREAM(s, 4, &k, sizeof k) && put_bmp(s, w, tall, 32, p, w * tall * 4) && put_bmp(s, w, tall, 1, m, st * tall); release(p); release(m); return ok;
}
u32 API ImageList_Read(void *s) {
  u32 got; ListHead k; if (!s || !STREAM(s, 3, &k, sizeof k) || k.magic != 0x4c49 || k.ver != 0x101) return 0; // 0x101이 네 칸씩 늘어놓는 판이다
  u32 h = ImageList_Create(k.cx, k.cy, k.flags, k.n, k.grow), b = h ? get_bmp(s) : 0, m = b && k.flags & 1 ? get_bmp(s) : 0; int v[6]; if (!b) { ImageList_Destroy(h); return 0; }
  Images *i = IL(h); GetObjectW(b, 24, v); int w = v[1], tall = v[2]; u32 *t = alloc(w * tall * 4); load_px(b, w, tall, t, m, 0, 0); i->n = k.n; i->bk = k.bk;
  for (int j = 0; j < i->n; j++) for (int y = 0; y < i->cy; y++) for (int x = 0; x < i->cx; x++) { int col = j % PER_ROW * i->cx + x, row = j / PER_ROW * i->cy + y; i->px[(j * i->cy + y) * i->cx + x] = col < w && row < tall ? t[row * w + col] : 0; }
  for (int j = 0; j < 4; j++) i->over[j + 1] = k.over[j]; release(t); DeleteObject(b); if (m) DeleteObject(m); return h;
}
int API ImageList_GetFlags(u32 h) { Images *i = IL(h); return i ? i->flags : 0; }

// 끌기: 커서를 따라다니는 그림. 밑그림을 떠 두었다가 되돌린다.
static struct { u32 img, win, save; int hx, hy, x, y, on, own; } drag;
static void drag_draw(int show) {
  Images *i = IL(drag.img); if (!i || drag.on == show) return;
  u32 dc = drag.win ? GetWindowDC(drag.win) : GetDC(0), s = CreateCompatibleDC(dc); if (!drag.save) drag.save = CreateCompatibleBitmap(dc, i->cx, i->cy);
  u32 o = SelectObject(s, drag.save); int x = drag.x - drag.hx, y = drag.y - drag.hy;
  if (show) { BitBlt(s, 0, 0, i->cx, i->cy, dc, x, y, 0xcc0020); img_draw(i, 0, dc, x, y, 0, 0, 1, ~0u, 0); } else BitBlt(dc, x, y, i->cx, i->cy, s, 0, 0, 0xcc0020);
  SelectObject(s, o); DeleteDC(s); ReleaseDC(drag.win, dc); drag.on = show;
}
int API ImageList_BeginDrag(u32 h, int k, int hx, int hy) { Images *i = IL(h); if (!i || drag.img || k < 0 || k >= i->n) return 0; u32 d = ImageList_Create(i->cx, i->cy, 32, 1, 0); int n = i->cx * i->cy; memcpy(IL(d)->px, i->px + k * n, n * 4); IL(d)->n = 1; memset(&drag, 0, sizeof drag); drag.img = d; drag.hx = hx; drag.hy = hy; return 1; }
void API ImageList_EndDrag(void) { drag_draw(0); if (drag.img) ImageList_Destroy(drag.img); if (drag.save) DeleteObject(drag.save); memset(&drag, 0, sizeof drag); }
int API ImageList_DragEnter(u32 h, int x, int y) { drag.win = h; drag.x = x; drag.y = y; drag_draw(1); return 1; }
int API ImageList_DragLeave(u32 h) { drag_draw(0); return 1; }
int API ImageList_DragMove(int x, int y) { int on = drag.on; drag_draw(0); drag.x = x; drag.y = y; if (on) drag_draw(1); return 1; }
int API ImageList_DragShowNolock(int s) { drag_draw(!!s); return 1; }
int API ImageList_SetDragCursorImage(u32 h, int k, int x, int y) { return 1; }
u32 API ImageList_GetDragImage(Pt *a, Pt *b) { if (a) *a = (Pt){drag.x, drag.y}; if (b) *b = (Pt){drag.hx, drag.hy}; return drag.img; }

// ---- 같은 것을 COM 물건으로 부를 때 ----

static u32 yes(int k) { return k ? 0 : 0x80004005; }
// 이름표의 첫 칸만 견준다: IUnknown, IImageList, IImageList2
static u32 STD ic_query(u32 h, const u32 *g, uptr *o) { if (*g && *g != 0x46eb5926 && *g != 0x192b9d83) { *o = 0; return 0x80004002; } IL(h)->refs++; *o = h; return 0; }
static u32 STD ic_ref(u32 h) { return ++IL(h)->refs; }
static u32 STD ic_drop(u32 h) { int n = IL(h)->refs - 1; ImageList_Destroy(h); return n; }
static u32 STD ic_add(u32 h, u32 b, u32 m, int *o) { *o = ImageList_Add(h, b, m); return yes(*o >= 0); }
static u32 STD ic_icon(u32 h, int k, u32 i, int *o) { *o = ImageList_ReplaceIcon(h, k, i); return yes(*o >= 0); }
static u32 STD ic_over(u32 h, int k, int o) { return yes(ImageList_SetOverlayImage(h, k, o)); }
static u32 STD ic_put(u32 h, int k, u32 b, u32 m) { return yes(ImageList_Replace(h, k, b, m)); }
static u32 STD ic_masked(u32 h, u32 b, u32 c, int *o) { *o = ImageList_AddMasked(h, b, c); return yes(*o >= 0); }
static u32 STD ic_draw(u32 h, u32 *p) { NARROW(p, "#pdpdddddddddddd"); p[1] = h; return yes(draw_thin(p)); }
static u32 STD ic_remove(u32 h, int k) { return yes(ImageList_Remove(h, k)); }
static u32 STD ic_get(u32 h, int k, u32 f, uptr *o) { *o = ImageList_GetIcon(h, k, f); return yes(*o); }
static u32 STD ic_info(u32 h, int k, ImageInfo *p) { return yes(ImageList_GetImageInfo(h, k, p)); }
static u32 STD ic_copy(u32 h, int k, u32 from, int i, u32 f) { return yes(ImageList_Copy(h, k, from, i, f)); }
static u32 STD ic_merge(u32 h, int k, u32 with, int i, int x, int y, const u32 *g, uptr *o) { *o = ImageList_Merge(h, k, with, i, x, y); return yes(*o); }
static u32 STD ic_clone(u32 h, const u32 *g, uptr *o) { *o = ImageList_Duplicate(h); return yes(*o); }
static u32 STD ic_rect(u32 h, int k, Rect *r) { return yes(ImageList_GetImageRect(h, k, r)); }
static u32 STD ic_size(u32 h, int *x, int *y) { return yes(ImageList_GetIconSize(h, x, y)); }
static u32 STD ic_resize(u32 h, int x, int y) { return yes(ImageList_SetIconSize(h, x, y)); }
static u32 STD ic_count(u32 h, int *n) { *n = ImageList_GetImageCount(h); return 0; }
static u32 STD ic_recount(u32 h, u32 n) { return yes(ImageList_SetImageCount(h, n)); }
static u32 STD ic_back(u32 h, u32 c, u32 *o) { *o = ImageList_SetBkColor(h, c); return 0; }
static u32 STD ic_getback(u32 h, u32 *o) { *o = ImageList_GetBkColor(h); return 0; }
static u32 STD ic_begin(u32 h, int k, int x, int y) { return yes(ImageList_BeginDrag(h, k, x, y)); }
static u32 STD ic_end(u32 h) { ImageList_EndDrag(); return 0; }
static u32 STD ic_enter(u32 h, u32 w, int x, int y) { return yes(ImageList_DragEnter(w, x, y)); }
static u32 STD ic_leave(u32 h, u32 w) { return yes(ImageList_DragLeave(w)); }
static u32 STD ic_move(u32 h, int x, int y) { return yes(ImageList_DragMove(x, y)); }
static u32 STD ic_cursor(u32 h, u32 from, int k, int x, int y) { return yes(ImageList_SetDragCursorImage(from, k, x, y)); }
static u32 STD ic_show(u32 h, int on) { return yes(ImageList_DragShowNolock(on)); }
static u32 STD ic_dragged(u32 h, Pt *a, Pt *b, const u32 *g, uptr *o) { *o = ImageList_GetDragImage(a, b); if (*o) ic_ref(*o); return yes(*o); }
static u32 STD ic_flags(u32 h, int k, u32 *f) { Images *i = IL(h); if (k < 0 || k >= i->n) return 0x80070057; *f = (i->flags & 0xfe) == 0x20 ? 1 : 0; return 0; } // 1: 투명도가 있다
static u32 STD ic_overlaid(u32 h, int o, int *k) { if (o < 1 || o > 15) return 0x80070057; *k = IL(h)->over[o]; return 0; }
// 여기부터 IImageList2
static u32 STD ic_original(u32 h, int k, u32 f, int *x, int *y) { return ic_size(h, x, y); }
static u32 STD ic_set_original(u32 h, int k, int x, int y) { return 0; }
static u32 STD ic_callback(u32 h, void *u) { return 0; }
static u32 STD ic_no_callback(u32 h, const u32 *g, uptr *o) { *o = 0; return 0x80004002; }
static u32 STD ic_force(u32 h, int k, u32 f) { return 0; }
static u32 STD ic_discard(u32 h, int a, int b, u32 f) { return 0; }
static u32 STD ic_preload(u32 h, void *p) { return 0; }
static u32 STD ic_counts(u32 h, u32 *p) { return 0x80004001; }
static u32 STD ic_start(u32 h, int x, int y, u32 f, int n, int more) { if (x <= 0 || y <= 0) return 0x80070057; IL(h)->flags = f; return ic_resize(h, x, y); }
static u32 STD ic_put2(u32 h, int k, u32 b, u32 m, void *u, u32 f) { return ic_put(h, k, b, m); }
static u32 STD ic_from(u32 h, int k, u32 from, int i, void *u, u32 f) { u32 ic = ImageList_GetIcon(from, i, 1); int at = ic ? ImageList_ReplaceIcon(h, k, ic) : -1; if (ic) DestroyIcon(ic); return yes(at >= 0); }
static void *IMG_VT[] = {
  ic_query, ic_ref, ic_drop, ic_add, ic_icon, ic_over, ic_put, ic_masked, ic_draw, ic_remove, ic_get, ic_info, ic_copy, ic_merge, ic_clone, ic_rect, ic_size, ic_resize, ic_count, ic_recount, ic_back, ic_getback,
  ic_begin, ic_end, ic_enter, ic_leave, ic_move, ic_cursor, ic_show, ic_dragged, ic_flags, ic_overlaid,
  ic_resize, ic_original, ic_set_original, ic_callback, ic_no_callback, ic_force, ic_discard, ic_preload, ic_counts, ic_start, ic_put2, ic_from,
};
u32 API HIMAGELIST_QueryInterface(u32 h, const u32 *g, uptr *o) { if (!IL(h)) { *o = 0; return 0x80070057; } return ic_query(h, g, o); }
/** 빈 그림 모음. 크기는 뒤이어 부르는 Initialize가 정한다. */
u32 API ImageList_CoCreateInstance(const u32 *cls, void *outer, const u32 *g, uptr *o) {
  u32 h = ImageList_Create(16, 16, 0x21, 0, 0), no = ic_query(h, g, o);
  ImageList_Destroy(h);
  return no;
}
