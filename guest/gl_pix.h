// 점으로 된 그림: 여러 꼴의 그림을 읽고 쓰기, 입힐 그림(텍스처), 화면에 바로 붙이기
#pragma once
static int parts(u32 f) { switch (f) { case F_RGB: case F_BGR: return 3; case F_RGBA: case F_BGRA: return 4; case F_LUMA: return 2; case F_INDEX: case F_STENCIL: case F_DEPTH: case F_RED: case F_GREEN: case F_BLUE: case F_ALPHA: case F_LUM: return 1; } return 0; }
static int bytes_of(u32 t) { switch (t) { case T_BYTE: case T_UBYTE: return 1; case T_SHORT: case T_USHORT: return 2; case T_INT: case T_UINT: case T_FLOAT: return 4; case 0x8033: case 0x8034: case 0x8363: case 0x8365: case 0x8366: return 2; case 0x8035: case 0x8036: case 0x8367: return 4; case T_DOUBLE: return 8; } return 0; }
static int packed(u32 t) { return t == 0x8033 || t == 0x8034 || t == 0x8035 || t == 0x8036 || t >= 0x8362 && t <= 0x8368; } // 한 수에 여러 색을 넣은 꼴
static int stride(const Store *s, int w, u32 f, u32 t) { int n = s->row ? s->row : w; n = t == T_BITMAP ? (n + 7) / 8 : n * (packed(t) ? 1 : parts(f)) * bytes_of(t); return (n + s->align - 1) / s->align * s->align; }
static float one_part(const u8 *p, u32 t, int swap) {
  u8 b[4]; int n = bytes_of(t); if (swap && n > 1) { for (int i = 0; i < n; i++) b[i] = p[n - 1 - i]; p = b; }
  switch (t) { case T_UBYTE: return *p / 255.0f; case T_BYTE: return (2 * *(i8 *)p + 1) / 255.0f; case T_USHORT: return *(u16 *)p / 65535.0f; case T_SHORT: return (2 * *(i16 *)p + 1) / 65535.0f; case T_UINT: return *(u32 *)p / 4294967295.0; case T_INT: return (2.0 * *(int *)p + 1) / 4294967295.0; case T_FLOAT: return *(float *)p; }
  return 0;
}
static u32 byte_of(float v) { return v <= 0 ? 0 : v >= 1 ? 255 : (u32)(v * 255 + 0.5f); }
static u32 bgra(const float *c) { return byte_of(c[3]) << 24 | byte_of(c[0]) << 16 | byte_of(c[1]) << 8 | byte_of(c[2]); }
static void transfer(float *c) { // 옮기면서 색에 곱하고 더하기
  if (!memcmp(C->s.pix.scale, (float[]){1, 1, 1, 1}, 16) && !memcmp(C->s.pix.bias, (float[]){0, 0, 0, 0}, 16) && !C->s.pix.map_color) return;
  for (int i = 0; i < 4; i++) { c[i] = clamp(c[i] * C->s.pix.scale[i] + C->s.pix.bias[i]); if (C->s.pix.map_color) { int n = C->pmap_n[6 + i]; c[i] = n ? C->pmap[6 + i][(int)(c[i] * (n - 1) + 0.5f)] : c[i]; } }
}
static void index_color(int i, float *c) { i = (C->s.pix.shift > 0 ? i << C->s.pix.shift : i >> -C->s.pix.shift) + C->s.pix.offset; for (int k = 0; k < 4; k++) { int n = C->pmap_n[2 + k]; c[k] = n ? C->pmap[2 + k][i & n - 1] : k == 3; } }
static void one_pixel(const u8 *p, u32 f, u32 t, int swap, float *c) {
  if (packed(t)) {
    u32 v = bytes_of(t) == 2 ? *(u16 *)p : *(u32 *)p; float r[4] = {0, 0, 0, 1};
    switch (t) {
      case 0x8033: r[0] = (v >> 12) / 15.0f; r[1] = (v >> 8 & 15) / 15.0f; r[2] = (v >> 4 & 15) / 15.0f; r[3] = (v & 15) / 15.0f; break;
      case 0x8034: r[0] = (v >> 11) / 31.0f; r[1] = (v >> 6 & 31) / 31.0f; r[2] = (v >> 1 & 31) / 31.0f; r[3] = v & 1; break;
      case 0x8035: for (int i = 0; i < 4; i++) r[i] = (v >> 24 - 8 * i & 255) / 255.0f; break;
      case 0x8036: r[0] = (v >> 22) / 1023.0f; r[1] = (v >> 12 & 1023) / 1023.0f; r[2] = (v >> 2 & 1023) / 1023.0f; r[3] = (v & 3) / 3.0f; break;
      case 0x8363: r[0] = (v >> 11) / 31.0f; r[1] = (v >> 5 & 63) / 63.0f; r[2] = (v & 31) / 31.0f; break;
      case 0x8365: for (int i = 0; i < 4; i++) r[i] = (v >> 4 * i & 15) / 15.0f; break;
      case 0x8366: for (int i = 0; i < 3; i++) r[i] = (v >> 5 * i & 31) / 31.0f; r[3] = v >> 15; break;
      case 0x8367: for (int i = 0; i < 4; i++) r[i] = (v >> 8 * i & 255) / 255.0f; break;
    }
    int back = f == F_BGRA || f == F_BGR; for (int i = 0; i < 4; i++) c[i] = r[back && i < 3 ? 2 - i : i]; return;
  }
  int n = bytes_of(t), k = parts(f); float v[4]; if (f == F_INDEX) { index_color(t == T_FLOAT ? (int)*(float *)p : n == 1 ? *p : n == 2 ? *(u16 *)p : *(int *)p, c); return; }
  for (int i = 0; i < k; i++) v[i] = one_part(p + i * n, t, swap);
  set4(c, 0, 0, 0, 1);
  switch (f) {
    case F_RED: c[0] = v[0]; break; case F_GREEN: c[1] = v[0]; break; case F_BLUE: c[2] = v[0]; break; case F_ALPHA: c[3] = v[0]; break;
    case F_LUM: c[0] = c[1] = c[2] = v[0]; break; case F_LUMA: c[0] = c[1] = c[2] = v[0]; c[3] = v[1]; break;
    case F_BGR: case F_BGRA: c[0] = v[2]; c[1] = v[1]; c[2] = v[0]; if (k == 4) c[3] = v[3]; break;
    default: for (int i = 0; i < k; i++) c[i] = v[i];
  }
}
/** 프로그램이 준 그림을 파랑, 초록, 빨강, 투명 차례의 32비트 점으로 바꾼다 */
static u32 *unpack(const u8 *p, int w, int h, u32 f, u32 t) {
  const Store *s = &C->c.unpack; int step = stride(s, w, f, t), size = (packed(t) ? 1 : parts(f)) * bytes_of(t); u32 *d = alloc(4 * w * h + 4); if (!d || !p) return d;
  p += s->skip_rows * step + s->skip * size;
  int plain = t == T_UBYTE && !C->s.pix.map_color && C->s.pix.scale[0] == 1 && C->s.pix.bias[0] == 0;
  for (int y = 0; y < h; y++, p += step) {
    const u8 *q = p; u32 *o = d + y * w;
    if (plain && f == F_RGBA) for (int x = 0; x < w; x++, q += 4) { u32 v = *(u32 *)q; o[x] = v & 0xff00ff00 | v << 16 & 0xff0000 | v >> 16 & 255; }
    else if (plain && f == F_BGRA) memcpy(o, q, 4 * w);
    else if (plain && f == F_RGB) for (int x = 0; x < w; x++, q += 3) o[x] = 0xff000000 | q[0] << 16 | q[1] << 8 | q[2];
    else if (plain && f == F_BGR) for (int x = 0; x < w; x++, q += 3) o[x] = 0xff000000 | q[2] << 16 | q[1] << 8 | q[0];
    else if (plain && f == F_LUM) for (int x = 0; x < w; x++) o[x] = 0xff000000 | q[x] * 0x10101;
    else if (plain && f == F_ALPHA) for (int x = 0; x < w; x++) o[x] = q[x] << 24;
    else if (plain && f == F_LUMA) for (int x = 0; x < w; x++, q += 2) o[x] = q[1] << 24 | q[0] * 0x10101;
    else for (int x = 0; x < w; x++, q += size) { float c[4]; if (t == T_BITMAP) index_color(p[(x + s->skip) / 8] >> (s->lsb ? x + s->skip & 7 : 7 - (x + s->skip & 7)) & 1, c); else one_pixel(q, f, t, s->swap, c); transfer(c); o[x] = bgra(c); }
  }
  return d;
}
static void put_part(u8 *p, u32 t, float v, int swap) {
  switch (t) { case T_UBYTE: *p = byte_of(v); break; case T_BYTE: *p = (int)(clamp(v) * 127); break; case T_USHORT: *(u16 *)p = (u32)(clamp(v) * 65535 + 0.5f); break; case T_SHORT: *(i16 *)p = (int)(clamp(v) * 32767); break; case T_UINT: *(u32 *)p = v >= 1 ? ~0u : (u32)(clamp(v) * 4294967295.0); break; case T_INT: *(int *)p = v >= 1 ? 0x7fffffff : (int)(clamp(v) * 2147483647.0); break; case T_FLOAT: *(float *)p = v; break; }
  int n = bytes_of(t); if (swap && n > 1) for (int i = 0; i < n / 2; i++) { u8 x = p[i]; p[i] = p[n - 1 - i]; p[n - 1 - i] = x; }
}
static void pack_pixel(u8 *p, u32 f, u32 t, const float *c) {
  int n = bytes_of(t), sw = C->c.pack.swap; const float *q = c; float l = c[0] + c[1] + c[2];
  if (packed(t)) { float o[4]; int back = f == F_BGRA || f == F_BGR; for (int i = 0; i < 4; i++) o[i] = clamp(c[back && i < 3 ? 2 - i : i]);
    #define Q(v, m) ((u32)((v) * m + 0.5f))
    if (t == 0x8363) *(u16 *)p = Q(o[0], 31) << 11 | Q(o[1], 63) << 5 | Q(o[2], 31); else if (t == 0x8033) *(u16 *)p = Q(o[0], 15) << 12 | Q(o[1], 15) << 8 | Q(o[2], 15) << 4 | Q(o[3], 15); else if (t == 0x8034) *(u16 *)p = Q(o[0], 31) << 11 | Q(o[1], 31) << 6 | Q(o[2], 31) << 1 | Q(o[3], 1);
    else if (t == 0x8366) *(u16 *)p = Q(o[0], 31) | Q(o[1], 31) << 5 | Q(o[2], 31) << 10 | Q(o[3], 1) << 15; else if (t == 0x8365) *(u16 *)p = Q(o[0], 15) | Q(o[1], 15) << 4 | Q(o[2], 15) << 8 | Q(o[3], 15) << 12; else if (t == 0x8367) *(u32 *)p = Q(o[0], 255) | Q(o[1], 255) << 8 | Q(o[2], 255) << 16 | Q(o[3], 255) << 24; else if (t == 0x8035) *(u32 *)p = Q(o[3], 255) | Q(o[2], 255) << 8 | Q(o[1], 255) << 16 | Q(o[0], 255) << 24;
    return; }
  switch (f) {
    case F_RED: put_part(p, t, c[0], sw); break; case F_GREEN: put_part(p, t, c[1], sw); break; case F_BLUE: put_part(p, t, c[2], sw); break; case F_ALPHA: put_part(p, t, c[3], sw); break;
    case F_LUM: put_part(p, t, l, sw); break; case F_LUMA: put_part(p, t, l, sw); put_part(p + n, t, c[3], sw); break;
    case F_BGR: case F_BGRA: put_part(p, t, c[2], sw); put_part(p + n, t, c[1], sw); put_part(p + 2 * n, t, c[0], sw); if (f == F_BGRA) put_part(p + 3 * n, t, c[3], sw); break;
    default: for (int i = 0; i < parts(f); i++) put_part(p + i * n, t, c[i], sw);
  }
}
static void split(u32 v, float *c) { c[0] = (v >> 16 & 255) / 255.0f; c[1] = (v >> 8 & 255) / 255.0f; c[2] = (v & 255) / 255.0f; c[3] = (v >> 24) / 255.0f; }

// ---- 입힐 그림 ----

static u32 base_of(int inside) {
  switch (inside) {
    case 1: case F_LUM: case 0x803F: case 0x8040: case 0x8041: case 0x8042: return F_LUM;
    case 2: case F_LUMA: case 0x8043: case 0x8044: case 0x8045: case 0x8046: case 0x8047: case 0x8048: return F_LUMA;
    case 3: case F_RGB: case 0x2A10: case 0x804F: case 0x8050: case 0x8051: case 0x8052: case 0x8053: case 0x8054: return F_RGB;
    case 4: case F_RGBA: case 0x8055: case 0x8056: case 0x8057: case 0x8058: case 0x8059: case 0x805A: case 0x805B: return F_RGBA;
    case F_ALPHA: case 0x803B: case 0x803C: case 0x803D: case 0x803E: return F_ALPHA;
    case F_INTENSITY: case 0x804A: case 0x804B: case 0x804C: case 0x804D: return F_INTENSITY;
  }
  return 0;
}
// 안쪽 꼴에 없는 색은 버린다(밝기만 있는 그림은 빨강이 밝기다)
static void fit(u32 *p, int n, u32 base) {
  if (base == F_RGBA) return;
  for (int i = 0; i < n; i++) { u32 v = p[i], r = v >> 16 & 255; p[i] = base == F_RGB ? v | 0xff000000 : base == F_LUM ? 0xff000000 | r * 0x10101 : base == F_LUMA ? v & 0xff000000 | r * 0x10101 : base == F_ALPHA ? v & 0xff000000 : r * 0x1010101; }
}
static Tex *bound(u32 target) { int i = target == TEX2D; if (target != TEX1D && target != TEX2D) return NULL; return C->s.tex.bound[i] ? C->s.tex.bound[i] : &C->blank[i]; }
static void fresh_tex(Tex *t, u32 target) { t->target = target; t->wrap_s = t->wrap_t = 0x2901; t->min = 0x2702; t->mag = 0x2601; t->prio = 1; t->base = F_RGBA; }
static void image(u32 target, int lv, int inside, int w, int h, int border, u32 f, u32 t, const u8 *p) {
  u32 b = base_of(inside); if (target == 0x8063 || target == 0x8064) { err(0); return; } // 넣을 수 있는지 묻는 가짜 자리
  Tex *x = bound(target); if (!x) { err(E_ENUM); return; } if (lv < 0 || lv > 13 || w < 0 || h < 0 || border < 0 || border > 1 || !b) { err(E_VALUE); return; } if (!parts(f) || t != T_BITMAP && !bytes_of(t)) { err(E_ENUM); return; }
  int iw = w - 2 * border, ih = h > 1 || target == TEX2D ? h - 2 * border : h; if (iw & iw - 1 || ih & ih - 1 || iw > 2048 || ih > 2048) { err(E_VALUE); return; }
  Level *l = &x->lv[lv]; if (l->px) release(l->px); l->px = NULL; l->w = iw; l->h = ih; if (!lv) x->base = b, x->inside = inside;
  if (iw <= 0 || ih <= 0) return;
  u32 *d = unpack(p, w, h, f, t); fit(d, w * h, b);
  if (border) { u32 *e = alloc(4 * iw * ih); for (int y = 0; y < ih; y++) memcpy(e + y * iw, d + (y + (h > 1)) * w + 1, 4 * iw); release(d); d = e; } // 테두리 줄은 쓰지 않는다
  l->px = d;
}
static void sub_image(u32 target, int lv, int ox, int oy, int w, int h, const u32 *d) {
  Tex *x = bound(target); if (!x) { err(E_ENUM); return; } Level *l = lv < 0 || lv > 13 ? NULL : &x->lv[lv];
  if (!l || !l->px) { err(E_OP); return; } if (ox < 0 || oy < 0 || w < 0 || h < 0 || ox + w > l->w || oy + h > l->h) { err(E_VALUE); return; }
  for (int y = 0; y < h; y++) { memcpy(l->px + (oy + y) * l->w + ox, d + y * w, 4 * w); fit(l->px + (oy + y) * l->w + ox, w, x->base); }
}

// ---- 화면에서 읽고 화면에 붙이기 ----

static u32 *grab(int x, int y, int w, int h) { // 화면의 한 조각. 아래 줄이 먼저다
  u32 *d = alloc(4 * w * h + 4); Surface *f = C->to; if (!f || !f->color) return d;
  for (int j = 0; j < h; j++) { int r = f->h - 1 - (y + j); if (r < 0 || r >= f->h) continue; for (int i = 0; i < w; i++) if (x + i >= 0 && x + i < f->w) d[j * w + i] = f->color[r * f->w + x + i]; }
  return d;
}
static void stamp(int w, int h, const u32 *px, const u8 *bits, float ox, float oy, float zx, float zy, const float *col) {
  Job j; if (!C->s.cur.ras.ok || !job(&j)) return; const float *r = C->s.cur.ras.win; Spot s = {0};
  s.x = r[0] + ox; s.y = j.h - (r[1] + oy); s.z = r[2]; s.iw = 1; s.r = col[0]; s.g = col[1]; s.b = col[2]; s.a = col[3]; s.s = C->s.cur.ras.tex[0]; s.t = C->s.cur.ras.tex[1]; s.q = 1; s.fog = C->s.on[S_FOG] ? fog_at(C->s.cur.ras.dist) : 1;
  j.kind = px ? 4 : 5; j.n = 1; j.spots = (u32)&s; j.iw = w; j.ih = h; j.zx = zx; j.zy = zy; j.bits = px ? (u32)px : (u32)bits; ZhGl(&j);
}
static void blit_depth(int x, int y, int w, int h, const float *z, u32 what) { // 깊이나 스텐실만 고쳐 쓴다
  Surface *f = C->to; if (!f) return;
  for (int j = 0; j < h; j++) { int r = f->h - 1 - (y + j); if (r < 0 || r >= f->h) continue; for (int i = 0; i < w; i++) if (x + i >= 0 && x + i < f->w) { u32 *d = &f->depth[r * f->w + x + i]; float v = z[j * w + i]; if (what == F_DEPTH) { if (C->s.depth.write) *d = *d & 255 | (u32)(clamp(v) * 16777215.0f) << 8; } else *d = *d & ~(C->s.sten.write & 255) | (u32)v & C->s.sten.write & 255; } }
}
static void read_pixels(int x, int y, int w, int h, u32 f, u32 t, u8 *p) {
  if (w < 0 || h < 0) { err(E_VALUE); return; } if (!parts(f) || !bytes_of(t)) { err(E_ENUM); return; } flush_spots();
  const Store *s = &C->c.pack; int step = stride(s, w, f, t), size = (packed(t) ? 1 : parts(f)) * bytes_of(t); p += s->skip_rows * step + s->skip * size; Surface *b = C->to; if (!b) return;
  if (f == F_DEPTH || f == F_STENCIL) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { int r = b->h - 1 - y - j, q = x + i; u32 v = r < 0 || r >= b->h || q < 0 || q >= b->w ? 0 : b->depth[r * b->w + q]; if (f == F_DEPTH) put_part(p + j * step + i * size, t, (v >> 8) / 16777215.0f, s->swap); else if (t == T_FLOAT) *(float *)(p + j * step + i * 4) = v & 255; else if (size == 1) p[j * step + i] = v; else if (size == 2) *(u16 *)(p + j * step + i * 2) = v & 255; else *(u32 *)(p + j * step + i * 4) = v & 255; } return; }
  u32 *g = grab(x, y, w, h);
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { u32 v = g[j * w + i]; u8 *o = p + j * step + i * size; if (t == T_UBYTE && f == F_RGBA) *(u32 *)o = v & 0xff00ff00 | v >> 16 & 255 | v << 16 & 0xff0000; else if (t == T_UBYTE && f == F_BGRA) *(u32 *)o = v; else if (t == T_UBYTE && f == F_RGB) o[0] = v >> 16, o[1] = v >> 8, o[2] = v; else { float c[4]; split(v, c); transfer(c); pack_pixel(o, f, t, c); } }
  release(g);
}
