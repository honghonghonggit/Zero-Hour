// 자원: 글, 그림, 아이콘, 커서, 단축키, 클립보드, 이름표

int API LoadStringW(u32 m, u32 id, wch *p, int n) {
  u32 *r = FindResourceW(m, (wch *)((id >> 4) + 1), (wch *)6);
  if (n > 0) *p = 0;
  if (!r) return 0;
  wch *s = LoadResource(m, r);
  for (u32 i = 0; i < (id & 15); i++) s += *s + 1;
  int k = *s++;
  if (!n) { *(wch **)p = s; return k; }
  if (k > n - 1) k = n - 1;
  memcpy(p, s, 2 * k); p[k] = 0;
  return k;
}
int API LoadStringA(u32 m, u32 id, char *p, int n) { wch *s; int k = LoadStringW(m, id, (wch *)&s, 0); if (n <= 0) return 0; int r = k ? WideCharToMultiByte(0, 0, s, k, p, n - 1, NULL, NULL) : 0; p[r] = 0; return r; }

// ---- 아이콘과 커서 ----

typedef struct { u32 magic; int w, h, x, y, cursor; u32 sys; u32 px[]; } Icon; // px는 0xAARRGGBB
#define ICON 0x4e4f4349
static Icon *icon_of(u32 h) { return h > 0x20000 && !(h & 3) && ((Icon *)h)->magic == ICON ? (Icon *)h : NULL; }
static Icon *icon_new(int w, int h) { Icon *i = alloc(sizeof *i + 4 * w * h); i->magic = ICON; i->w = w; i->h = h; i->x = w / 2; i->y = h / 2; return i; }
static u32 pal_at(const u8 *p, int w, int bpp, const u32 *pal, int x, int y) {
  p += y * ((w * bpp + 31) / 32 * 4);
  switch (bpp) { case 1: return pal[p[x / 8] >> (7 - x % 8) & 1]; case 4: return pal[x & 1 ? p[x / 2] & 15 : p[x / 2] >> 4]; case 8: return pal[p[x]]; case 16: { u32 v = ((u16 *)p)[x]; return (v >> 10 & 31) << 19 | (v >> 5 & 31) << 11 | (v & 31) << 3; } case 24: return p[3 * x] | p[3 * x + 1] << 8 | p[3 * x + 2] << 16; default: return ((u32 *)p)[x]; }
}
/** 아이콘 자원 하나(DIB, 아래 절반은 가리개)를 읽는다 */
static Icon *icon_bits(const u32 *d, u32 size, int cx, int cy) {
  if (d[0] != 40) return NULL; // PNG로 적힌 큰 아이콘
  int w = d[1], h = (int)d[2] / 2, bpp = d[3] >> 16, n = d[8] ? d[8] : bpp <= 8 ? 1 << bpp : 0;
  const u32 *pal = d + 10; const u8 *px = (u8 *)(pal + n), *and = px + h * ((w * bpp + 31) / 32 * 4);
  static const u32 bw[2] = {0, 0xffffff};
  if (!cx) cx = w; if (!cy) cy = h;
  Icon *o = icon_new(cx, cy);
  int alpha = 0; if (bpp == 32) for (int i = 0; i < w * h; i++) if (((u32 *)px)[i] >> 24) { alpha = 1; break; }
  for (int y = 0; y < cy; y++) for (int x = 0; x < cx; x++) {
    int sx = x * w / cx, sy = h - 1 - y * h / cy;
    if (alpha && (cx < w || cy < h)) { // 줄일 때는 평균을 낸다
      int x1 = MAX((x + 1) * w / cx, sx + 1), y0 = y * h / cy, y1 = MAX((y + 1) * h / cy, y0 + 1); u32 a = 0, r = 0, g = 0, b = 0, k = 0;
      for (int v = y0; v < y1; v++) for (int u = sx; u < x1; u++, k++) { u32 c = ((u32 *)px)[(h - 1 - v) * w + u], q = c >> 24; a += q; r += (c >> 16 & 255) * q; g += (c >> 8 & 255) * q; b += (c & 255) * q; }
      o->px[y * cx + x] = a ? (a / k) << 24 | (r / a) << 16 | (g / a) << 8 | b / a : 0; continue;
    }
    u32 c = pal_at(px, w, bpp, pal, sx, sy);
    if (!alpha) { int m = pal_at(and, w, 1, bw, sx, sy) != 0; c = m ? c & 0xffffff ? 0x01000000 | c & 0xffffff : 0 : c | 0xff000000; } // 가리개가 켜졌는데 색이 있으면 뒤집는 점(커서)
    o->px[y * cx + x] = c;
  }
  return o;
}
u32 API CreateIconFromResourceEx(u32 *d, u32 n, int icon, u32 ver, int cx, int cy, u32 f) {
  Pt hot = {0}; if (!icon) { hot = (Pt){*(u16 *)d, d[0] >> 16}; d++; }
  Icon *i = icon_bits(d, n, cx, cy);
  if (i) { i->cursor = !icon; if (!icon) { i->x = hot.x; i->y = hot.y; } }
  return (u32)i;
}
u32 API CreateIconFromResource(u32 *d, u32 n, int icon, u32 ver) { return CreateIconFromResourceEx(d, n, icon, ver, 0, 0, 0); }
int API LookupIconIdFromDirectoryEx(const u16 *d, int icon, int cx, int cy, u32 f) {
  int n = d[2], best = 0x7fffffff, id = 0; if (!cx) cx = 32;
  for (int i = 0; i < n; i++) { const u8 *e = (u8 *)(d + 3) + 14 * i; int w = icon ? e[0] ? e[0] : 256 : *(u16 *)e, bpp = icon ? *(u16 *)(e + 6) : 1; if (w == 256 && n > 1) continue; int s = (w > cx ? w - cx : (cx - w) * 2) * 64 + (32 - bpp); if (s < best) { best = s; id = *(u16 *)(e + 12); } }
  return id;
}
int API LookupIconIdFromDirectory(const u16 *d, int icon) { return LookupIconIdFromDirectoryEx(d, icon, 0, 0, 0); }
static u32 disc(int x, int y, int cx, int cy, int r) { int d = (x - cx) * (x - cx) + (y - cy) * (y - cy); int a = (r * r - d) * 255 / (2 * r) + 128; return MIN(MAX(a, 0), 255); }
/** 윈도우가 늘 가지고 있는 아이콘을 그린다 */
static Icon *stock_icon(u32 id, int s) {
  Icon *o = icon_new(32, 32);
  u32 c = id == 32513 ? 0xe5484d : id == 32514 || id == 32516 ? 0x2f6fed : id == 32515 ? 0xf5b301 : 0x5b7fc7;
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    u32 a = 0, k = c; int dx = x - 16, dy = y - 16;
    if (id == 32515) { int e = (y - 3) * 15 / 26; if (y >= 3 && y < 30 && x >= 15 - e && x <= 16 + e) a = 255; if ((x == 15 || x == 16) && (y >= 12 && y < 21 || y >= 23 && y < 26)) k = 0x3a2c00; }
    else if (id == 32513 || id == 32514 || id == 32516) {
      a = disc(x, y, 16, 16, 14);
      if (id == 32513) { int p = dx - dy, q = dx + dy; if (dx > -7 && dx < 7 && dy > -7 && dy < 7 && (p >= -2 && p <= 2 || q >= -2 && q <= 2)) k = 0xffffff; }
      else if (id == 32516) { if (x >= 15 && x <= 17 && (y >= 8 && y < 11 || y >= 13 && y < 25)) k = 0xffffff; }
      else { int r = dx * dx + (y - 12) * (y - 12); if (r >= 9 && r <= 27 && (y <= 12 || x > 16) || x >= 15 && x <= 17 && (y >= 15 && y < 20 || y >= 22 && y < 25)) k = 0xffffff; }
    } else if (x >= 3 && x < 29 && y >= 5 && y < 27) { a = 255; k = y < 11 ? c : x == 3 || x == 28 || y == 26 ? 0x9aa6bd : 0xffffff; }
    o->px[y * 32 + x] = a << 24 | k;
  }
  if (s && s != 32) { Icon *q = icon_new(s, s); for (int y = 0; y < s; y++) for (int x = 0; x < s; x++) q->px[y * s + x] = o->px[(y * 32 / s) * 32 + x * 32 / s]; release(o); o = q; }
  o->sys = id;
  return o;
}
static struct { u32 inst; const wch *id; int cx, cur; u32 h; } cache[128]; static int ncache;
static u32 load_icon(u32 inst, const wch *id, int cx, int cy, int cursor, int shared) {
  if (!inst && IS_ID(id) || inst && inst == GetModuleHandleW(L"user32.dll")) {
    static u32 cur[256], ico[64][2]; u32 k = (u32)id;
    if (cursor) { if (k < 32512 || k > 32760) return 0; if (!cur[k - 32512]) { Icon *i = icon_new(1, 1); i->cursor = 1; i->sys = k; cur[k - 32512] = (u32)i; } return cur[k - 32512]; }
    if (k < 32512 || k > 32518) return 0; int s = cx && cx <= 16; if (!ico[k - 32512][s]) ico[k - 32512][s] = (u32)stock_icon(k, s ? 16 : 32); return ico[k - 32512][s];
  }
  if (IS_ID(id)) for (int i = 0; i < ncache; i++) if (cache[i].inst == inst && cache[i].id == id && cache[i].cx == cx && cache[i].cur == cursor) return cache[i].h;
  void *r = FindResourceW(inst, id, (wch *)(cursor ? 12 : 14));
  if (!r) { SetLastError(1814); return 0; }
  int n = LookupIconIdFromDirectoryEx(LoadResource(inst, r), !cursor, cx, cy, 0);
  r = FindResourceW(inst, (wch *)n, (wch *)(cursor ? 1 : 3));
  if (!r) return 0;
  u32 h = CreateIconFromResourceEx(LoadResource(inst, r), SizeofResource(inst, r), !cursor, 0x30000, cx, cy, 0);
  if (h && IS_ID(id) && shared && ncache < 128) { cache[ncache].inst = inst; cache[ncache].id = id; cache[ncache].cx = cx; cache[ncache].cur = cursor; cache[ncache++].h = h; ((Icon *)h)->sys = 1; }
  return h;
}
u32 API LoadIconW(u32 i, const wch *n) { return load_icon(i, n, 32, 32, 0, 1); }
u32 API LoadIconA(u32 i, const char *n) { wch *w = wide_id(n); u32 r = LoadIconW(i, w); free_id(w); return r; }
u32 API LoadCursorW(u32 i, const wch *n) { return load_icon(i, n, 32, 32, 1, 1); }
u32 API LoadCursorA(u32 i, const char *n) { wch *w = wide_id(n); u32 r = LoadCursorW(i, w); free_id(w); return r; }
static void *read_file(const wch *n, u32 *size) { u32 f = CreateFileW(n, 0x80000000, 1, NULL, 3, 0, 0); if (f == TOPMOST) return NULL; u32 k = GetFileSize(f, NULL), g; u8 *p = alloc(k + 4); ReadFile(f, p, k, &g, NULL); CloseHandle(f); *size = k; return p; }
u32 API LoadCursorFromFileW(const wch *n) { u32 k; u8 *p = read_file(n, &k); if (!p) return 0; Icon *i = k > 22 ? icon_bits((u32 *)(p + *(u32 *)(p + 18)), k, 0, 0) : NULL; if (i) { i->cursor = 1; i->x = *(u16 *)(p + 10); i->y = *(u16 *)(p + 12); } release(p); return (u32)i; }
u32 API LoadCursorFromFileA(const char *n) { wch *w = wide(n); u32 r = LoadCursorFromFileW(w); release(w); return r; }
int API DestroyIcon(u32 h) { Icon *i = icon_of(h); if (!i) return 0; if (i->sys) return 1; i->magic = 0; release(i); return 1; }
int API DestroyCursor(u32 h) { return DestroyIcon(h); }
u32 API CopyIcon(u32 h) { Icon *i = icon_of(h); if (!i) return 0; Icon *o = icon_new(i->w, i->h); u32 n = sizeof *i + 4 * i->w * i->h; memcpy(o, i, n); if (o->sys == 1) o->sys = 0; return (u32)o; }
static u32 read_bmp(u32 h, int *w, int *hh, u32 **px) {
  int bm[6]; if (GetObjectW(h, 24, bm) < 24) return 0;
  *w = bm[1]; *hh = bm[2]; u32 bi[11] = {40, bm[1], -bm[2], 1 | 32 << 16}; *px = alloc(4 * bm[1] * bm[2] + 4);
  u32 dc = CreateCompatibleDC(0); GetDIBits(dc, h, 0, bm[2], *px, bi, 0); DeleteDC(dc);
  return (u32)bm[4] >> 16;
}
u32 API CreateIconIndirect(const IconInfo *p) {
  int w, h, w2, h2; u32 *m, *c = NULL, bpp;
  if (!read_bmp(p->mask, &w, &h, &m)) return 0;
  if (p->color) bpp = read_bmp(p->color, &w2, &h2, &c); else h /= 2;
  Icon *o = icon_new(w, h); o->cursor = !p->icon; if (!p->icon) { o->x = p->x; o->y = p->y; }
  int alpha = 0; if (c && bpp == 32) { int bm[6]; GetObjectW(p->color, 24, bm); if (bm[5]) for (int i = 0; i < w * h; i++) if (((u32 *)c)[i] >> 24) alpha = 1; }
  for (int i = 0; i < w * h; i++) { u32 a = m[i] & 0xffffff, x = c ? (i % w < w2 && i / w < h2 ? c[i / w * w2 + i % w] : 0) : m[w * h + i]; o->px[i] = alpha ? x : a ? x & 0xffffff ? 0x01000000 | x & 0xffffff : 0 : 0xff000000 | x & 0xffffff; }
  release(m); release(c);
  return (u32)o;
}
static u32 mono(const Icon *i, int what, int cx, int cy) { // 0: 가리개, 1: 흑백 커서의 두 겹
  int st = (cx + 15) / 16 * 2; u8 *b = alloc(st * cy * 2 + 4);
  for (int y = 0; y < cy; y++) for (int x = 0; x < cx; x++) { u32 c = i->px[(y * i->h / cy) * i->w + x * i->w / cx]; if (c >> 24 < 128) b[y * st + x / 8] |= 0x80 >> x % 8; if (what && c & 0xffffff) b[(cy + y) * st + x / 8] |= 0x80 >> x % 8; }
  u32 r = CreateBitmap(cx, what ? cy * 2 : cy, 1, 1, b); release(b); return r;
}
int API GetIconInfo(u32 h, IconInfo *p) {
  Icon *i = icon_of(h); if (!i) return 0;
  p->icon = !i->cursor; p->x = i->x; p->y = i->y; p->mask = mono(i, 0, i->w, i->h);
  u32 *t = alloc(4 * i->w * i->h); for (int k = 0; k < i->w * i->h; k++) t[k] = i->px[k] >> 24 == 1 ? i->px[k] & 0xffffff : i->px[k] >> 24 ? i->px[k] : 0;
  p->color = CreateBitmap(i->w, i->h, 1, 32, t); release(t); // DIB 구역이 아니라 화면용 비트맵이다. wxWidgets는 DIB 구역이면 제 것으로 삼은 뒤 원래 것을 지운다
  return 1;
}
u32 API CreateIcon(u32 inst, int w, int h, u8 planes, u8 bpp, const u8 *and, const u8 *xor) { IconInfo p = {1, 0, 0, CreateBitmap(w, h, 1, 1, and), CreateBitmap(w, h, planes, bpp, xor)}; u32 r = CreateIconIndirect(&p); DeleteObject(p.mask); DeleteObject(p.color); return r; }
u32 API CreateCursor(u32 inst, int x, int y, int w, int h, const u8 *and, const u8 *xor) { int st = (w + 15) / 16 * 2; u8 *b = alloc(st * h * 2); memcpy(b, and, st * h); memcpy(b + st * h, xor, st * h); IconInfo p = {0, x, y, CreateBitmap(w, h * 2, 1, 1, b), 0}; u32 r = CreateIconIndirect(&p); release(b); DeleteObject(p.mask); return r; }
int API DrawIconEx(u32 dc, int x, int y, u32 h, int cx, int cy, u32 step, u32 br, u32 f) {
  Icon *i = icon_of(h); if (!i) return 0;
  if (!cx) cx = f & 8 ? 32 : i->w; if (!cy) cy = f & 8 ? 32 : i->h;
  if (br) { Rect r = {x, y, x + cx, y + cy}; FillRect(dc, &r, br); }
  u32 bi[11] = {40, cx, -cy, 1 | 32 << 16}, *px, b = CreateDIBSection(0, bi, 0, (void **)&px, 0, 0), m = CreateCompatibleDC(dc), o = SelectObject(m, b);
  int inv = 0;
  for (int v = 0; v < cy; v++) for (int u = 0; u < cx; u++) {
    u32 c = i->px[(v * i->h / cy) * i->w + u * i->w / cx], a = c >> 24;
    if (a == 1) { inv = 1; a = 0; c = 0; }
    if ((f & 3) == 1) { a = 255; c = c >> 24 > 127 ? 0 : 0xffffff; }
    px[v * cx + u] = a << 24 | ((c >> 16 & 255) * a / 255) << 16 | ((c >> 8 & 255) * a / 255) << 8 | (c & 255) * a / 255;
  }
  GdiAlphaBlend(dc, x, y, cx, cy, m, 0, 0, cx, cy, 0x1ff0000);
  if (inv) { for (int v = 0; v < cy; v++) for (int u = 0; u < cx; u++) { u32 c = i->px[(v * i->h / cy) * i->w + u * i->w / cx]; px[v * cx + u] = c >> 24 == 1 ? c & 0xffffff : 0; } BitBlt(dc, x, y, cx, cy, m, 0, 0, 0x660046); }
  SelectObject(m, o); DeleteDC(m); DeleteObject(b);
  return 1;
}
int API DrawIcon(u32 dc, int x, int y, u32 h) { return DrawIconEx(dc, x, y, h, 0, 0, 0, 0, 11); }
u32 API SetCursor(u32 h) { u32 o = cursor_now; cursor_now = h; Icon *i = icon_of(h); board.cursor = !h ? 0 : i && i->sys > 1 ? i->sys : 1; return o; }
u32 API GetCursor(void) { return cursor_now; }
int API ShowCursor(int on) { Queue *q = mine(); q->cursor_count += on ? 1 : -1; return q->cursor_count; }
int API ClipCursor(const Rect *r) { return 1; }
int API GetClipCursor(Rect *r) { *r = desk->win; return 1; }
int API SetSystemCursor(u32 h, u32 id) { return 1; }

// ---- 그림 자원 ----

static u32 load_dib(const u32 *d, const void *bits, u32 f, int cx, int cy) {
  int core = d[0] == 12, bpp = core ? d[2] >> 16 : d[3] >> 16, n = core ? bpp <= 8 ? 1 << bpp : 0 : d[8] ? d[8] : bpp <= 8 ? 1 << bpp : 0, w = core ? (u16)d[1] : (int)d[1], h = core ? d[1] >> 16 : d[2];
  int hd = d[0] + (core ? 3 : 4) * n + (!core && d[4] == 3 && d[0] == 40 ? 12 : 0);
  if (!bits) bits = (u8 *)d + hd;
  u32 *t = alloc(hd); memcpy(t, d, hd);
  if (f & 0x1020 && !core && bpp <= 8) { // 회색을 창 색으로 바꾸기, 투명색을 바탕색으로 바꾸기
    u32 *pal = (u32 *)((u8 *)t + d[0]);
    if (f & 0x1000) for (int i = 0; i < n; i++) { u32 c = pal[i] & 0xffffff; pal[i] = c == 0x808080 ? colors[16] : c == 0xc0c0c0 ? colors[15] : c == 0xdfdfdf ? colors[22] : pal[i]; }
    if (f & 0x20) { const u8 *p = bits; int i = bpp == 8 ? *p : bpp == 4 ? *p >> 4 : *p >> 7; pal[i] = colors[f & 0x1000 ? 15 : 5]; }
  }
  u32 r, ah = h < 0 ? -h : h;
  if (f & 0x2000) { void *px; r = CreateDIBSection(0, t, 0, &px, 0, 0); if (r) memcpy(px, bits, (w * bpp + 31) / 32 * 4 * ah); }
  else r = CreateDIBitmap(0, NULL, 4, bits, t, 0);
  release(t);
  if (r && (cx && cx != w || cy && cy != (int)ah)) r = CopyImage(r, 0, cx, cy, 8);
  return r;
}
// 윈도우가 갖고 있는 그림(OBM_*): 메뉴의 체크와 화살표는 흑백, 나머지는 단추 모양
static u32 stock_bitmap(u32 id) {
  int dir = id == 32753 ? 0 : id == 32752 || id == 32738 ? 1 : id == 32750 ? 2 : id == 32751 || id == 32739 ? 3 : -1, mono = id == 32760 || id == 32739 || id == 32738;
  int cap = id == 32754 ? 0 : id == 32749 ? 1 : id == 32748 ? 2 : id == 32747 ? 3 : -1; if (dir < 0 && cap < 0 && !mono) return 0;
  int z = mono ? 15 : 17; u32 scr = GetDC(0), bm = mono ? CreateBitmap(z, z, 1, 1, NULL) : CreateCompatibleBitmap(scr, z, z), dc = CreateCompatibleDC(scr), o = SelectObject(dc, bm); ReleaseDC(0, scr);
  Rect r = {0, 0, z, z}; u32 w = CreateSolidBrush(0xffffff); FillRect(dc, &r, w); DeleteObject(w);
  if (id == 32760) check_mark(dc, r, 0); else if (mono) arrow(dc, r, dir, 0, 4); else DrawFrameControl(dc, &r, dir >= 0 ? 3 : 1, dir >= 0 ? dir : cap);
  SelectObject(dc, o); DeleteDC(dc); return bm;
}
u32 API LoadImageW(u32 inst, const wch *n, u32 type, int cx, int cy, u32 f) {
  if (!inst && !type && (uptr)n >= 32734 && (uptr)n < 32768 && !(f & 0x10)) return stock_bitmap((u32)(uptr)n);
  if (f & 0x40) { if (!cx && type) cx = 32; if (!cy && type) cy = 32; }
  if (f & 0x10) {
    u32 k, r = 0; u8 *p = read_file(n, &k); if (!p) return 0;
    if (type == 0 && k > 54 && *(u16 *)p == 0x4d42) { u32 off = *(u32 *)(p + 10); u32 *d = alloc(k); memcpy(d, p + 14, k - 14); r = load_dib(d, (u8 *)d + off - 14, f, cx, cy); release(d); }
    else if (type && k > 22) { int c = *(u16 *)(p + 4), best = 0x7fffffff, at = 0; for (int i = 0; i < c; i++) { u8 *e = p + 6 + 16 * i; int w = e[0] ? e[0] : 256, s = w > cx ? w - cx : 2 * (cx - w); if (s < best) best = s, at = *(u32 *)(e + 12); } u32 *d = alloc(k); memcpy(d, p + at, k - at); r = (u32)icon_bits(d, k, cx, cy); release(d); }
    release(p); return r;
  }
  if (type) return load_icon(inst, n, cx, cy, type == 2, f & 0x8000);
  void *r = FindResourceW(inst, n, (wch *)2);
  if (!r) { SetLastError(1814); return 0; }
  return load_dib(LoadResource(inst, r), NULL, f, cx, cy);
}
u32 API LoadImageA(u32 i, const char *n, u32 t, int cx, int cy, u32 f) { wch *w = wide_id(n); u32 r = LoadImageW(i, w, t, cx, cy, f); free_id(w); return r; }
u32 API LoadBitmapW(u32 i, const wch *n) { return LoadImageW(i, n, 0, 0, 0, 0); }
u32 API LoadBitmapA(u32 i, const char *n) { return LoadImageA(i, n, 0, 0, 0, 0); }
u32 API CopyImage(u32 h, u32 type, int cx, int cy, u32 f) {
  if (type) { Icon *i = icon_of(h); if (!i) return 0; if (!cx) cx = i->w; if (!cy) cy = i->h; Icon *o = icon_new(cx, cy); o->cursor = i->cursor; for (int y = 0; y < cy; y++) for (int x = 0; x < cx; x++) o->px[y * cx + x] = i->px[(y * i->h / cy) * i->w + x * i->w / cx]; if (f & 8) DestroyIcon(h); return (u32)o; }
  int bm[6]; if (GetObjectW(h, 24, bm) < 24) return 0;
  int w = cx ? cx : bm[1], hh = cy ? cy : bm[2]; u32 r;
  if (f & 0x2000) { u32 bi[11] = {40, w, hh, 1 | ((u32)bm[4] >> 16 < 16 ? 24 : (u32)bm[4] >> 16) << 16}; r = CreateDIBSection(0, bi, 0, NULL, 0, 0); } else r = CreateBitmap(w, hh, 1, (u32)bm[4] >> 16 == 1 || f & 1 ? 1 : 32, NULL);
  u32 a = CreateCompatibleDC(0), b = CreateCompatibleDC(0), x = SelectObject(a, h), y = SelectObject(b, r);
  if (!x) { u32 bi[266] = {40, w, -hh, 1 | 32 << 16}; if (w == bm[1] && hh == bm[2]) { u32 *px = alloc(4 * w * hh); GetDIBits(a, h, 0, hh, px, bi, 0); SetDIBits(a, r, 0, hh, px, bi, 0); release(px); } } // 다른 DC가 물고 있는 그림
  else StretchBlt(b, 0, 0, w, hh, a, 0, 0, bm[1], bm[2], 0xcc0020);
  SelectObject(a, x); SelectObject(b, y); DeleteDC(a); DeleteDC(b);
  if (f & 8) DeleteObject(h);
  return r;
}

// ---- 단축키 ----

typedef struct { u8 f, pad; u16 key, cmd; } Accel;
typedef struct { u32 magic; int n; Accel v[]; } Accels;
#define ACCEL 0x4c454341
u32 API CreateAcceleratorTableW(const Accel *v, int n) { Accels *a = alloc(sizeof *a + 6 * n); a->magic = ACCEL; a->n = n; memcpy(a->v, v, 6 * n); return (u32)a; }
u32 API CreateAcceleratorTableA(const Accel *v, int n) { return CreateAcceleratorTableW(v, n); }
u32 API LoadAcceleratorsW(u32 m, const wch *n) {
  void *r = FindResourceW(m, n, (wch *)9); if (!r) return 0;
  u16 *p = LoadResource(m, r); int k = SizeofResource(m, r) / 8; Accels *a = alloc(sizeof *a + 6 * k); a->magic = ACCEL; a->n = k;
  for (int i = 0; i < k; i++, p += 4) a->v[i] = (Accel){p[0] & 0x7f, 0, p[1], p[2]};
  return (u32)a;
}
u32 API LoadAcceleratorsA(u32 m, const char *n) { wch *w = wide_id(n); u32 r = LoadAcceleratorsW(m, w); free_id(w); return r; }
int API DestroyAcceleratorTable(u32 h) { if (h) { ((Accels *)h)->magic = 0; release((void *)h); } return 1; }
int API CopyAcceleratorTableW(u32 h, Accel *v, int n) { Accels *a = (Accels *)h; if (!v) return a->n; n = MIN(n, a->n); memcpy(v, a->v, 6 * n); return n; }
int API CopyAcceleratorTableA(u32 h, Accel *v, int n) { return CopyAcceleratorTableW(h, v, n); }
extern u32 API GetMenuState(u32, u32, u32);
int API TranslateAcceleratorW(u32 h, u32 t, Msg *m) {
  Accels *a = (Accels *)t;
  if (!h || !a || a->magic != ACCEL || (m->m != 0x100 && m->m != 0x104 && m->m != 0x102 && m->m != 0x106)) return 0;
  int mod = (keys[16] & 0x80 ? 4 : 0) | (keys[17] & 0x80 ? 8 : 0) | (keys[18] & 0x80 ? 16 : 0);
  wch plain = m->m == 0x100 ? key_char(m->w) : 0;
  for (int i = 0; i < a->n; i++) {
    Accel *v = &a->v[i];
    if (m->m == 0x100 || m->m == 0x104) { if (v->f & 1 ? v->key != m->w || (v->f & 28) != mod : !(plain && plain == v->key && !(v->f & 16) == !(mod & 16))) continue; } else continue;
    Wnd *w = W(h); if (!w) return 0;
    if (!is_child(w) && w->menu) { u32 s = GetMenuState(w->menu, v->cmd, 0); SendMessageW(h, 0x116, w->menu, 0); s = GetMenuState(w->menu, v->cmd, 0); if (s != TOPMOST && s & 3) return 1; }
    if (v->cmd >= 0xf000) SendMessageW(h, 0x112, v->cmd, 0); else SendMessageW(h, 0x111, PACK(v->cmd, 1), 0);
    return 1;
  }
  return 0;
}
int API TranslateAcceleratorA(u32 h, u32 t, Msg *m) { return TranslateAcceleratorW(h, t, m); }

// ---- 클립보드 ----

static struct { u32 f, h; int made; } clip[64]; static int nclip; static u32 clip_owner, clip_open, clip_by, clip_view, clip_seq, clip_told;
int API OpenClipboard(u32 h) { if (clip_open && clip_open != fs_get(TID)) return 0; clip_open = fs_get(TID); clip_by = h; return 1; }
int API CloseClipboard(void) { if (!clip_open) return 0; clip_open = 0; if (clip_told != clip_seq && (clip_told = clip_seq, clip_view) && W(clip_view)) SendMessageW(clip_view, 0x308, clip_owner, 0); return 1; }
int API EmptyClipboard(void) { if (!clip_open) return 0; if (clip_owner && W(clip_owner)) SendMessageW(clip_owner, 0x307, 0, 0); for (int i = 0; i < nclip; i++) if (clip[i].h) { u32 f = clip[i].f; if (f == 2 || f == 9) DeleteObject(clip[i].h); else if (f != 3 && f != 14) GlobalFree((void *)clip[i].h); } nclip = 0; clip_owner = clip_by; clip_seq++; return 1; }
u32 API SetClipboardData(u32 f, u32 h) { int i = 0; while (i < nclip && clip[i].f != f) i++; if (i == 64) return 0; if (i == nclip) nclip++; clip[i].f = f; clip[i].h = h; clip[i].made = 0; clip_seq++; return h; }
static int clip_find(u32 f) { for (int i = 0; i < nclip; i++) if (clip[i].f == f) return i; return -1; }
u32 API GetClipboardData(u32 f) {
  int i = clip_find(f);
  if (i < 0 && (f == 1 || f == 7 || f == 13)) { // 글자는 서로 바꿔 준다
    int j = clip_find(f == 13 ? 1 : 13); if (j < 0) j = clip_find(f == 7 ? 1 : 7); if (j < 0) return 0;
    u32 s = GetClipboardData(clip[j].f); if (!s) return 0;
    void *p = GlobalLock((void *)s), *t = f == 13 ? (void *)wide(p) : clip[j].f == 13 ? (void *)narrow(p) : (void *)p; u32 n = f == 13 ? 2 * lenw(t) + 2 : lena(t) + 1;
    void *g = GlobalAlloc(2, n); memcpy(GlobalLock(g), t, n); GlobalUnlock(g); if (t != p) release(t); GlobalUnlock((void *)s);
    SetClipboardData(f, (u32)g); return (u32)g;
  }
  if (i < 0 && f == 2 && (i = clip_find(8)) >= 0) { u32 *d = GlobalLock((void *)GetClipboardData(8)); u32 b = load_dib(d, NULL, 0, 0, 0); SetClipboardData(2, b); return b; }
  if (i < 0 && f == 8 && (i = clip_find(2)) >= 0) { int bm[6]; GetObjectW(clip[i].h, 24, bm); int st = (bm[1] * 24 + 31) / 32 * 4; void *g = GlobalAlloc(2, 40 + st * bm[2]); u32 *d = GlobalLock(g); u32 bi[10] = {40, bm[1], bm[2], 1 | 24 << 16, 0, st * bm[2]}; memcpy(d, bi, 40); u32 dc = CreateCompatibleDC(0); GetDIBits(dc, clip[i].h, 0, bm[2], d + 10, d, 0); DeleteDC(dc); SetClipboardData(8, (u32)g); return (u32)g; }
  if (i < 0) return 0;
  if (!clip[i].h && clip_owner) SendMessageW(clip_owner, 0x305, f, 0); // 늦게 만들어 주기로 한 것
  return clip[i].h;
}
int API IsClipboardFormatAvailable(u32 f) { return clip_find(f) >= 0 || ((f == 1 || f == 13 || f == 7) && (clip_find(1) >= 0 || clip_find(13) >= 0)) || (f == 2 && clip_find(8) >= 0) || (f == 8 && clip_find(2) >= 0); }
int API CountClipboardFormats(void) { return nclip; }
u32 API EnumClipboardFormats(u32 f) { if (!f) return nclip ? clip[0].f : 0; int i = clip_find(f); return i >= 0 && i + 1 < nclip ? clip[i + 1].f : 0; }
int API GetPriorityClipboardFormat(const u32 *l, int n) { if (!nclip) return 0; for (int i = 0; i < n; i++) if (IsClipboardFormatAvailable(l[i])) return l[i]; return -1; }
u32 API GetClipboardOwner(void) { return clip_owner; }
u32 API GetOpenClipboardWindow(void) { return clip_open ? clip_by : 0; }
u32 API GetClipboardViewer(void) { return clip_view; }
u32 API GetClipboardSequenceNumber(void) { return clip_seq; }
u32 API SetClipboardViewer(u32 h) { u32 o = clip_view; clip_view = h; SendMessageW(h, 0x308, clip_owner, 0); return o; }
int API ChangeClipboardChain(u32 h, u32 n) { if (clip_view == h) { clip_view = n; return 1; } if (clip_view) SendMessageW(clip_view, 0x30d, h, n); return 0; }
int API AddClipboardFormatListener(u32 h) { return 1; }
int API RemoveClipboardFormatListener(u32 h) { return 1; }
u32 API RegisterWindowMessageW(const wch *n) { return GlobalAddAtomW(n); }
u32 API RegisterWindowMessageA(const char *n) { wch *w = wide(n); u32 r = GlobalAddAtomW(w); release(w); return r; }
u32 API RegisterClipboardFormatW(const wch *n) { return GlobalAddAtomW(n); }
u32 API RegisterClipboardFormatA(const char *n) { return RegisterWindowMessageA(n); }
int API GetClipboardFormatNameW(u32 f, wch *p, int n) { return f < 0xc000 ? 0 : GlobalGetAtomNameW(f, p, n); }
int API GetClipboardFormatNameA(u32 f, char *p, int n) { wch t[256]; int k = GetClipboardFormatNameW(f, t, 256); if (!k) return 0; for (int i = 0; i <= k && i < n; i++) p[i] = t[i]; return k; }

// ---- 창에 붙이는 이름표 ----

static Prop **prop(Wnd *w, const wch *n) { wch t[256]; if (IS_ID(n)) { GlobalGetAtomNameW((u32)n, t, 256); n = t; } Prop **p = &w->props; while (*p && !same((*p)->name, n)) p = &(*p)->next; return p; }
int API SetPropW(u32 h, const wch *n, u32 v) { WND(w, h, 0); Prop **p = prop(w, n); if (!*p) { wch t[256]; if (IS_ID(n)) GlobalGetAtomNameW((u32)n, t, 256); *p = alloc(sizeof(Prop)); (*p)->name = copy_of(IS_ID(n) ? t : n); } (*p)->v = v; return 1; }
u32 API GetPropW(u32 h, const wch *n) { WND(w, h, 0); Prop **p = prop(w, n); return *p ? (*p)->v : 0; }
u32 API RemovePropW(u32 h, const wch *n) { WND(w, h, 0); Prop **p = prop(w, n), *q = *p; if (!q) return 0; u32 v = q->v; *p = q->next; release(q->name); release(q); return v; }
int API SetPropA(u32 h, const char *n, u32 v) { wch *w = wide_id(n); int r = SetPropW(h, w, v); free_id(w); return r; }
u32 API GetPropA(u32 h, const char *n) { wch *w = wide_id(n); u32 r = GetPropW(h, w); free_id(w); return r; }
u32 API RemovePropA(u32 h, const char *n) { wch *w = wide_id(n); u32 r = RemovePropW(h, w); free_id(w); return r; }
int API EnumPropsExW(u32 h, int (STD *f)(u32, wch *, u32, u32), u32 v) { WND(w, h, -1); int r = -1; for (Prop *p = w->props, *n; p; p = n) { n = p->next; r = f(h, p->name, p->v, v); if (!r) break; } return r; }
int API EnumPropsW(u32 h, int (STD *f)(u32, wch *, u32)) { WND(w, h, -1); int r = -1; for (Prop *p = w->props, *n; p; p = n) { n = p->next; r = f(h, p->name, p->v); if (!r) break; } return r; }
