// 창과 잇기(wgl*): 고를 수 있는 꼴, 그림판, 다 그린 그림을 창에 옮기기
#pragma once
// from gdi32.dll
int K SetDIBitsToDevice(u32, int, int, u32, u32, int, int, u32, u32, const void *, const u32 *, u32);
u32 K GetCurrentObject(u32, u32);
int K GdiFlush(void);
int K TextOutW(u32, int, int, const wch *, int);
u32 K SetTextColor(u32, u32);
u32 K SetBkColor(u32, u32);
// from user32.dll
u32 K WindowFromDC(u32);
int K GetClientRect(u32, Rect *);
static Surface *surfaces;
static const u8 FORMATS[8][4] = {{1, 8, 24, 8}, {1, 0, 24, 8}, {1, 8, 16, 8}, {1, 0, 16, 8}, {0, 8, 24, 8}, {0, 0, 24, 8}, {0, 8, 16, 8}, {0, 0, 16, 8}}; // 두 장 쓰기, 투명, 깊이, 스텐실

static void start(Ctx *c) {
  Ctx *was = C; C = c; State *s = &c->s; c->magic = 0x4c47; c->prim = OUTSIDE; c->dirty = 1;
  for (int i = 0; i < 32; i++) unity(c->mv[i]); for (int i = 0; i < 8; i++) unity(c->pj[i]), unity(c->tx[i]);
  set4(s->cur.col, 1, 1, 1, 1); set4(s->cur.tex, 0, 0, 0, 1); s->cur.nor[2] = 1; s->cur.index = 1; s->cur.edge = 1; s->cur.ras.ok = 1; set4(s->cur.ras.win, 0, 0, 0, 1); set4(s->cur.ras.col, 1, 1, 1, 1); set4(s->cur.ras.tex, 0, 0, 0, 1);
  s->point.size = s->line.width = 1; s->line.factor = 1; s->line.pattern = 0xffff; s->poly.cull = BACK; s->poly.face = 0x901; s->poly.front = s->poly.back = 0x1B02; memset(s->stipple, 255, 128);
  set4(s->pix.scale, 1, 1, 1, 1); s->pix.zoom[0] = s->pix.zoom[1] = s->pix.dscale = 1; s->pix.read = BACK;
  for (int i = 0; i < 8; i++) { Light *l = &s->light.l[i]; set4(l->amb, 0, 0, 0, 1); set4(l->dif, !i, !i, !i, 1); set4(l->spec, !i, !i, !i, 1); set4(l->pos, 0, 0, 1, 0); l->dir[2] = -1; l->cut = 180; l->k[0] = 1; l->coscut = -1; }
  for (int i = 0; i < 2; i++) { Mat *m = &s->light.m[i]; set4(m->amb, .2f, .2f, .2f, 1); set4(m->dif, .8f, .8f, .8f, 1); set4(m->spec, 0, 0, 0, 1); set4(m->emit, 0, 0, 0, 1); }
  set4(s->light.amb, .2f, .2f, .2f, 1); s->light.shade = 0x1D01; s->light.cm_face = BOTH; s->light.cm_mode = 0x1602;
  s->fog.mode = 0x800; s->fog.density = s->fog.end = 1; s->depth.func = 0x201; s->depth.write = 1; s->depth.clear = 1; s->sten.func = 0x207; s->sten.mask = s->sten.write = ~0u; s->sten.fail = s->sten.zfail = s->sten.pass = 0x1E00;
  s->view.far = 1; s->xf.mode = 0x1700; s->col.afunc = 0x207; s->col.src = s->col.src_a = 1; s->col.logic = 0x1503; s->col.draw = BACK; memset(s->col.mask, 1, 4); s->on[S_DITHER] = 1; for (int i = 0; i < 5; i++) s->hint[i] = 0x1100;
  s->eval.un = s->eval.vn = s->eval.n1 = 1; s->eval.u2 = s->eval.v2 = s->eval.g1[1] = 1; s->tex.mode = 0x2100; for (int i = 0; i < 4; i++) { s->tex.gen[i].mode = 0x2400; if (i < 2) s->tex.gen[i].obj[i] = s->tex.gen[i].eye[i] = 1; }
  c->c.pack.align = c->c.unpack.align = 4; for (int i = 0; i < 6; i++) c->c.a[i].type = i == 5 ? T_UBYTE : T_FLOAT, c->c.a[i].size = i == 1 ? 3 : i == 3 || i == 5 ? 1 : 4;
  fresh_tex(&c->blank[0], TEX1D); fresh_tex(&c->blank[1], TEX2D); for (int i = 0; i < 10; i++) c->pmap_n[i] = 1; c->zmin = 1; C = was;
}
// ---- 그림판 ----
static Surface *surface_of(u32 dc, int make_new) {
  u32 w = WindowFromDC(dc), b = w ? 0 : GetCurrentObject(dc, 7); if (!w && !b) return NULL;
  for (Surface *s = surfaces; s; s = s->next) if (w ? s->hwnd == w : s->bmp == b) { s->dc = dc; return s; }
  if (!make_new) return NULL; Surface *s = alloc(sizeof *s); s->hwnd = w; s->bmp = b; s->dc = dc; s->next = surfaces; surfaces = s; return s;
}
static void fit_surface(Surface *s) {
  int w, h; if (s->hwnd) { Rect r = {0}; GetClientRect(s->hwnd, &r); w = r.r; h = r.b; } else { int b[6] = {0}; GetObjectW(s->bmp, 24, b); w = b[1]; h = absf(b[2]); }
  if (w < 1) w = 1; if (h < 1) h = 1; if (s->color && w == s->w && h == s->h) return;
  release(s->color); release(s->depth); s->w = w; s->h = h; s->color = alloc(4 * w * h); s->depth = alloc(4 * w * h); for (int i = 0; i < w * h; i++) s->depth[i] = 0xffffff00;
}
static void size_check(void) { if (C->to) fit_surface(C->to); }
static void put_out(Surface *s, u32 dc) { if (!s->color) return; u32 bi[10] = {40, s->w, -s->h, 1 | 32 << 16}; SetDIBitsToDevice(dc, 0, 0, s->w, s->h, 0, 0, 0, s->h, s->color, bi, 0); }
static void show(int swap) { Surface *s = C->to; if (s && (swap || s->fmt > 4)) put_out(s, s->dc); } // 한 장만 쓰는 꼴은 glFlush에서 바로 보인다

int API wglDescribePixelFormat(u32 dc, int i, u32 n, u8 *p) {
  if (!p) return 8; if (i < 1 || i > 8 || n < 40) { SetLastError(87); return 0; } const u8 *f = FORMATS[i - 1]; u8 d[40]; memset(d, 0, 40);
  *(u16 *)d = 40; *(u16 *)(d + 2) = 1; *(u32 *)(d + 4) = 0x64 | (f[0] ? 0x401 : 0x18); d[9] = 32; d[10] = 8; d[11] = 16; d[12] = 8; d[13] = 8; d[14] = 8; d[16] = f[1]; d[17] = f[1] ? 24 : 0; d[23] = f[2]; d[24] = f[3]; memcpy(p, d, 40); return 8;
}
int API wglChoosePixelFormat(u32 dc, const u8 *p) { // 바라는 것과 가장 가까운 꼴
  u32 fl = *(u32 *)(p + 4); int best = 0, low = 1 << 30; if (p[8] == 1) return 0;
  for (int i = 0; i < 8; i++) { const u8 *f = FORMATS[i]; int c = 0; if (!(fl & 0x40000000) && !(fl & 1) != !f[0]) c += 1000; if (!!p[16] != !!f[1]) c += p[16] ? 200 : 10; if (f[2] < p[23]) c += 100 + p[23] - f[2]; else if (p[23]) c += f[2] - p[23]; if (c < low) low = c, best = i + 1; }
  return best;
}
int API wglSetPixelFormat(u32 dc, int i, const void *p) { Surface *s; if (i < 1 || i > 8 || !(s = surface_of(dc, 1))) { SetLastError(2000); return 0; } if (s->fmt && s->fmt != i) { SetLastError(2000); return 0; } s->fmt = i; return 1; }
int API wglGetPixelFormat(u32 dc) { Surface *s = surface_of(dc, 0); if (!s || !s->fmt) { SetLastError(2000); return 0; } return s->fmt; }
u32 API wglCreateContext(u32 dc) { Surface *s = surface_of(dc, 0); if (!s || !s->fmt) { SetLastError(2000); return 0; } Ctx *c = alloc(sizeof *c); start(c); c->sh = alloc(sizeof(Share)); c->sh->ref = 1; return (u32)c; }
u32 API wglCreateLayerContext(u32 dc, int l) { return l ? 0 : wglCreateContext(dc); }
int API wglDeleteContext(u32 h) {
  Ctx *c = (Ctx *)h; if (!c || c->magic != 0x4c47) { SetLastError(6); return 0; } if (C == c) C = &none;
  while (c->depth) release(c->stack[--c->depth]); while (c->cdepth) release(c->cstack[--c->cdepth]); for (int i = 0; i < 9; i++) release(c->m1[i].p), release(c->m2[i].p); for (int i = 0; i < 28; i++) release(c->blank[i / 14].lv[i % 14].px);
  if (!--c->sh->ref) { Ctx *was = C; C = c; while (c->sh->list) drop_list(c->sh->list->name); while (c->sh->tex) { Tex *t = c->sh->tex; c->sh->tex = t->next; for (int k = 0; k < 14; k++) release(t->lv[k].px); release(t); } release(c->sh); C = was; } c->magic = 0; release(c); return 1;
}
int API wglShareLists(u32 a, u32 b) { Ctx *x = (Ctx *)a, *y = (Ctx *)b; if (!x || !y || x->magic != 0x4c47 || y->magic != 0x4c47 || y->sh->list || y->sh->tex) { SetLastError(6); return 0; } if (x->sh != y->sh) { release(y->sh); y->sh = x->sh; x->sh->ref++; } return 1; }
int API wglCopyContext(u32 a, u32 b, u32 mask) { Ctx *x = (Ctx *)a, *y = (Ctx *)b; if (!x || !y) return 0; y->s = x->s; y->dirty = 1; return 1; }
int API wglMakeCurrent(u32 dc, u32 h) {
  Ctx *c = (Ctx *)h; if (C != &none) flush_spots(); if (!c) { C = &none; return 1; } if (c->magic != 0x4c47) { SetLastError(6); return 0; }
  Surface *s = surface_of(dc, 0); if (!s || !s->fmt) { SetLastError(2000); return 0; }
  fit_surface(s); int first = !c->to; c->to = s; c->hdc = dc; C = c; if (first) { c->s.view.w = c->s.sci.w = s->w; c->s.view.h = c->s.sci.h = s->h; if (s->fmt > 4) c->s.col.draw = c->s.pix.read = FRONT; } return 1;
}
u32 API wglGetCurrentContext(void) { return C == &none ? 0 : (u32)C; }
u32 API wglGetCurrentDC(void) { return C == &none ? 0 : C->hdc; }
void API glAddSwapHintRectWIN(int x, int y, int w, int h) {}
// 1.1 뒤에 나온 기능. 있는 것만 있다고 답한다
static int turns = 1;
const char *API wglGetExtensionsStringEXT(void) { return "WGL_ARB_extensions_string WGL_EXT_extensions_string WGL_EXT_swap_control"; }
const char *API wglGetExtensionsStringARB(u32 dc) { return wglGetExtensionsStringEXT(); }
int API wglSwapIntervalEXT(int n) { if (n < 0) { SetLastError(13); return 0; } turns = n; return 1; }
int API wglGetSwapIntervalEXT(void) { return turns; }
// 그림을 여러 겹 붙이는 기능. 겹은 하나뿐이라고 답하지만(규격이 허락한다) 함수는 있어야 한다. 있는지 보지 않고 부르는 SDL 판이 있다.
#define UNIT(u) if ((u) != 0x84C0) { err(E_ENUM); return; }
void API glActiveTexture(u32 u) { UNIT(u) }
void API glClientActiveTexture(u32 u) { UNIT(u) }
void API glMultiTexCoord2f(u32 u, float s, float t) { UNIT(u) glTexCoord4f(s, t, 0, 1); }
void API glMultiTexCoord2fv(u32 u, const float *v) { UNIT(u) glTexCoord4f(v[0], v[1], 0, 1); }
void API glMultiTexCoord4f(u32 u, float s, float t, float r, float q) { UNIT(u) glTexCoord4f(s, t, r, q); }
u32 API wglGetProcAddress(const char *n) {
  #define BOTH(f) {#f, f}, {#f "ARB", f}
  static const struct { const char *name; void *f; } LATER[] = {
    {"glAddSwapHintRectWIN", glAddSwapHintRectWIN}, {"glBlendEquation", glBlendEquation}, {"glBlendEquationEXT", glBlendEquation},
    {"glBlendFuncSeparate", glBlendFuncSeparate}, {"glBlendFuncSeparateEXT", glBlendFuncSeparate}, {"glBlendEquationSeparate", glBlendEquationSeparate}, {"glBlendEquationSeparateEXT", glBlendEquationSeparate},
    BOTH(glActiveTexture), BOTH(glClientActiveTexture), BOTH(glMultiTexCoord2f), BOTH(glMultiTexCoord2fv), BOTH(glMultiTexCoord4f),
    {"wglGetExtensionsStringARB", wglGetExtensionsStringARB}, {"wglGetExtensionsStringEXT", wglGetExtensionsStringEXT}, {"wglSwapIntervalEXT", wglSwapIntervalEXT}, {"wglGetSwapIntervalEXT", wglGetSwapIntervalEXT},
  };
  for (u32 i = 0; n && i < sizeof LATER / sizeof *LATER; i++) if (!lstrcmpA(n, LATER[i].name)) return (u32)LATER[i].f;
  SetLastError(127);
  return 0;
}
u32 API wglGetDefaultProcAddress(const char *n) { return 0; }
int API wglSwapBuffers(u32 dc) { Surface *s = surface_of(dc, 0); if (!s) { SetLastError(2000); return 0; } if (C->to == s) flush_spots(); if (s->fmt <= 4) put_out(s, dc); return 1; }
int API wglSwapLayerBuffers(u32 dc, u32 f) { return f & 1 ? wglSwapBuffers(dc) : 1; }
u32 API wglSwapMultipleBuffers(u32 n, const u32 *p) { u32 r = 0; for (u32 i = 0; i < n; i++) if (wglSwapBuffers(p[2 * i])) r |= 1 << i; return r; }
int API wglDescribeLayerPlane(u32 dc, int i, int l, u32 n, void *p) { return 0; }
int API wglSetLayerPaletteEntries(u32 dc, int l, int s, int n, const u32 *c) { return 0; }
int API wglGetLayerPaletteEntries(u32 dc, int l, int s, int n, u32 *c) { return 0; }
int API wglRealizeLayerPalette(u32 dc, int l, int r) { return 0; }
// 글자 하나마다 목록 하나를 만든다. 글자 모양은 메모리 그림에 한 번 써 보고 읽어 온다.
static int fonts(u32 dc, u32 first, u32 n, u32 base, int wide) {
  if (!C->sh) return 0; u32 mem = CreateCompatibleDC(dc), old_font = SelectObject(mem, GetCurrentObject(dc, 6)); int tm[16]; GetTextMetricsW(mem, tm); int w = tm[6] * 2 + 8, h = tm[0], pad = 4; u32 bi[10] = {40, w, h, 1 | 32 << 16}, *px;
  u32 bmp = CreateDIBSection(mem, bi, 0, (void **)&px, NULL, 0), old = SelectObject(mem, bmp); SetTextColor(mem, 0xffffff); SetBkColor(mem, 0);
  for (u32 i = 0; i < n; i++) {
    wch c = first + i; int z[2] = {0}; if (!wide) { char a = c; MultiByteToWideChar(0, 0, &a, 1, &c, 1); } GetTextExtentPoint32W(mem, &c, 1, z);
    memset(px, 0, 4 * w * h); TextOutW(mem, pad, 0, &c, 1); GdiFlush(); int o = (w + 7) / 8; u8 *b = alloc(o * h + 4);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if ((px[y * w + x] & 255) > 127) b[y * o + x / 8] |= 128 >> (x & 7);
    glNewList(base + i, 0x1300); u32 a[7] = {w, h}; float f[4] = {pad, tm[2], z[0], 0}; memcpy(a + 2, f, 16); record(bitmap_done, 7, a, 6, b, o * h); glEndList(); release(b);
  }
  SelectObject(mem, old); SelectObject(mem, old_font); DeleteObject(bmp); DeleteDC(mem); return 1;
}
int API wglUseFontBitmapsA(u32 dc, u32 f, u32 n, u32 b) { return fonts(dc, f, n, b, 0); }
int API wglUseFontBitmapsW(u32 dc, u32 f, u32 n, u32 b) { return fonts(dc, f, n, b, 1); }
int API wglUseFontOutlinesA(u32 dc, u32 f, u32 n, u32 b, float d, float e, int k, void *m) { SetLastError(120); return 0; } // 글자를 입체로 만드는 것은 못 한다
int API wglUseFontOutlinesW(u32 dc, u32 f, u32 n, u32 b, float d, float e, int k, void *m) { SetLastError(120); return 0; }
