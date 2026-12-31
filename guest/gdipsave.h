// 그림을 JPEG와 GIF로 저장한다. gdiplus.c가 가져다 쓴다.
#pragma once
typedef struct { u8 *b; u32 n, cap; u32 bits; int have; } Out;
static void put8(Out *o, int v) { if (o->n == o->cap) { o->cap = o->cap ? 2 * o->cap : 4096; o->b = resize(o->b, o->cap); } o->b[o->n++] = v; }
static void put16(Out *o, int v) { put8(o, v >> 8); put8(o, v); }

// ---- JPEG: 여덟 칸씩 물결로 바꾸고, 눈에 덜 띄는 물결을 거칠게 적는다. 색은 가로세로 반으로 줄인다 ----

static const u8 ZIG[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
static const u8 QLUM[64] = {16, 11, 10, 16, 24, 40, 51, 61, 12, 12, 14, 19, 26, 58, 60, 55, 14, 13, 16, 24, 40, 57, 69, 56, 14, 17, 22, 29, 51, 87, 80, 62, 18, 22, 37, 56, 68, 109, 103, 77, 24, 35, 55, 64, 81, 104, 113, 92, 49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99};
static const u8 QCHR[64] = {17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99, 24, 26, 56, 99, 99, 99, 99, 99, 47, 66, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99, 99};
// 표준이 권하는 허프만 표: 길이마다 몇 개인지, 그다음에 값들
static const u8 HUFF[4][16] = {{0, 1, 5, 1, 1, 1, 1, 1, 1}, {0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 125}, {0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1}, {0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 119}};
static const u8 HDC[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
static const u8 HAC0[162] = "\x01\x02\x03\x00\x04\x11\x05\x12\x21\x31\x41\x06\x13\x51\x61\x07\x22\x71\x14\x32\x81\x91\xa1\x08\x23\x42\xb1\xc1\x15\x52\xd1\xf0\x24\x33\x62\x72\x82\x09\x0a\x16\x17\x18\x19\x1a\x25\x26\x27\x28\x29\x2a\x34\x35\x36\x37\x38\x39\x3a\x43\x44\x45\x46\x47\x48\x49\x4a\x53\x54\x55\x56\x57\x58\x59\x5a\x63\x64\x65\x66\x67\x68\x69\x6a\x73\x74\x75\x76\x77\x78\x79\x7a\x83\x84\x85\x86\x87\x88\x89\x8a\x92\x93\x94\x95\x96\x97\x98\x99\x9a\xa2\xa3\xa4\xa5\xa6\xa7\xa8\xa9\xaa\xb2\xb3\xb4\xb5\xb6\xb7\xb8\xb9\xba\xc2\xc3\xc4\xc5\xc6\xc7\xc8\xc9\xca\xd2\xd3\xd4\xd5\xd6\xd7\xd8\xd9\xda\xe1\xe2\xe3\xe4\xe5\xe6\xe7\xe8\xe9\xea\xf1\xf2\xf3\xf4\xf5\xf6\xf7\xf8\xf9\xfa";
static const u8 HAC1[162] = "\x00\x01\x02\x03\x11\x04\x05\x21\x31\x06\x12\x41\x51\x07\x61\x71\x13\x22\x32\x81\x08\x14\x42\x91\xa1\xb1\xc1\x09\x23\x33\x52\xf0\x15\x62\x72\xd1\x0a\x16\x24\x34\xe1\x25\xf1\x17\x18\x19\x1a\x26\x27\x28\x29\x2a\x35\x36\x37\x38\x39\x3a\x43\x44\x45\x46\x47\x48\x49\x4a\x53\x54\x55\x56\x57\x58\x59\x5a\x63\x64\x65\x66\x67\x68\x69\x6a\x73\x74\x75\x76\x77\x78\x79\x7a\x82\x83\x84\x85\x86\x87\x88\x89\x8a\x92\x93\x94\x95\x96\x97\x98\x99\x9a\xa2\xa3\xa4\xa5\xa6\xa7\xa8\xa9\xaa\xb2\xb3\xb4\xb5\xb6\xb7\xb8\xb9\xba\xc2\xc3\xc4\xc5\xc6\xc7\xc8\xc9\xca\xd2\xd3\xd4\xd5\xd6\xd7\xd8\xd9\xda\xe2\xe3\xe4\xe5\xe6\xe7\xe8\xe9\xea\xf2\xf3\xf4\xf5\xf6\xf7\xf8\xf9\xfa";
static const u8 *const HVAL[4] = {HDC, HAC0, HDC, HAC1};
typedef struct { u16 code[4][256]; u8 len[4][256]; float cos_[8][8]; int q[2][64], dc[3]; } Jpeg;

static void bits(Out *o, u32 v, int n) { o->bits = o->bits << n | (v & ((1u << n) - 1)); o->have += n; while (o->have >= 8) { int b = o->bits >> (o->have - 8) & 255; put8(o, b); if (b == 255) put8(o, 0); o->have -= 8; } }
static int size_of(int v) { int n = 0; if (v < 0) v = -v; for (; v; v >>= 1) n++; return n; }
static void block(Jpeg *j, Out *o, const float *s, int comp) {
  int chroma = comp > 0, z[64], run = 0; float t[64], f[64];
  for (int y = 0; y < 8; y++) for (int u = 0; u < 8; u++) { float a = 0; for (int x = 0; x < 8; x++) a += s[8 * y + x] * j->cos_[u][x]; t[8 * y + u] = a; }
  for (int v = 0; v < 8; v++) for (int u = 0; u < 8; u++) { float a = 0; for (int y = 0; y < 8; y++) a += t[8 * y + u] * j->cos_[v][y]; f[8 * v + u] = a; }
  for (int i = 0; i < 64; i++) z[i] = near(f[ZIG[i]] / j->q[chroma][ZIG[i]]);
  int d = z[0] - j->dc[comp], n = size_of(d), h = 2 * chroma; j->dc[comp] = z[0];
  bits(o, j->code[h][n], j->len[h][n]); if (n) bits(o, d < 0 ? d - 1 : d, n);
  for (int i = 1; i < 64; i++) {
    if (!z[i]) { run++; continue; }
    for (; run > 15; run -= 16) bits(o, j->code[h + 1][0xf0], j->len[h + 1][0xf0]);
    n = size_of(z[i]); bits(o, j->code[h + 1][run << 4 | n], j->len[h + 1][run << 4 | n]); bits(o, z[i] < 0 ? z[i] - 1 : z[i], n); run = 0;
  }
  if (run) bits(o, j->code[h + 1][0], j->len[h + 1][0]);
}
static u8 *save_jpeg(Img *p, int quality, u32 *size) {
  Jpeg *j = alloc(sizeof *j); Out o = {0}; int w = p->w, h = p->h, k = quality < 1 ? 1 : quality > 100 ? 100 : quality; k = k < 50 ? 5000 / k : 200 - 2 * k;
  for (int i = 0; i < 64; i++) for (int c = 0; c < 2; c++) { int v = ((c ? QCHR : QLUM)[i] * k + 50) / 100; j->q[c][i] = v < 1 ? 1 : v > 255 ? 255 : v; }
  for (int u = 0; u < 8; u++) for (int x = 0; x < 8; x++) j->cos_[u][x] = cos_((2 * x + 1) * u * PI / 16) * (u ? 0.5 : 0.35355339059327);
  for (int t = 0; t < 4; t++) for (int l = 0, c = 0, i = 0; l < 16; l++, c <<= 1) for (int m = 0; m < HUFF[t][l]; m++, i++) { j->code[t][HVAL[t][i]] = c++; j->len[t][HVAL[t][i]] = l + 1; }
  put16(&o, 0xffd8); put16(&o, 0xffe0); put16(&o, 16); for (int i = 0; i < 14; i++) put8(&o, "JFIF\0\1\1\1\0\x60\0\x60\0\0"[i]);
  for (int c = 0; c < 2; c++) { put16(&o, 0xffdb); put16(&o, 67); put8(&o, c); for (int i = 0; i < 64; i++) put8(&o, j->q[c][ZIG[i]]); }
  put16(&o, 0xffc0); put16(&o, 17); put8(&o, 8); put16(&o, h); put16(&o, w); for (int i = 0; i < 10; i++) put8(&o, "\3\1\x22\0\2\x11\1\3\x11\1"[i]);
  for (int t = 0; t < 4; t++) { int n = 0; for (int i = 0; i < 16; i++) n += HUFF[t][i]; put16(&o, 0xffc4); put16(&o, 19 + n); put8(&o, (t & 1) << 4 | t >> 1); for (int i = 0; i < 16; i++) put8(&o, HUFF[t][i]); for (int i = 0; i < n; i++) put8(&o, HVAL[t][i]); }
  put16(&o, 0xffda); put16(&o, 12); for (int i = 0; i < 10; i++) put8(&o, "\3\1\0\2\x11\3\x11\0\x3f\0"[i]);
  for (int y = 0; y < h; y += 16) for (int x = 0; x < w; x += 16) {
    float lum[4][64], cb[64] = {0}, cr[64] = {0};
    for (int v = 0; v < 16; v++) for (int u = 0; u < 16; u++) {
      u32 c = img_get(p, MIN(x + u, w - 1), MIN(y + v, h - 1)); float r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255; int at = (v / 2) * 8 + u / 2;
      lum[(v >> 3) * 2 + (u >> 3)][(v & 7) * 8 + (u & 7)] = 0.299f * r + 0.587f * g + 0.114f * b - 128;
      cb[at] += (-0.168736f * r - 0.331264f * g + 0.5f * b) / 4; cr[at] += (0.5f * r - 0.418688f * g - 0.081312f * b) / 4;
    }
    for (int i = 0; i < 4; i++) block(j, &o, lum[i], 0);
    block(j, &o, cb, 1); block(j, &o, cr, 2);
  }
  if (o.have) bits(&o, 127, 8 - o.have);
  put16(&o, 0xffd9); release(j); *size = o.n;
  return o.b;
}

// ---- GIF: 색이 256가지 안이면 그대로, 넘으면 정해 둔 216색으로 바꾸고 모자란 색은 옆 점에 번갈아 섞는다 ----

static u8 *save_gif(Img *p, u32 *size) {
  int w = p->w, h = p->h, n = 0, clear = -1, exact = 1; u32 pal[256] = {0}; u8 *px = alloc(w * h + 1); Out o = {0};
  static const u8 MIX[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  for (int i = 0; i < w * h && exact; i++) {
    u32 c = img_get(p, i % w, i / w); int k = 0;
    if (c >> 24 < 128) c = 0;
    if (i && c == pal[px[i - 1]]) { px[i] = px[i - 1]; continue; }
    while (k < n && pal[k] != c) k++;
    if (k == n) { if (n == 256) { exact = 0; break; } pal[n++] = c; if (!c) clear = k; }
    px[i] = k;
  }
  if (!exact) {
    for (n = 0; n < 216; n++) pal[n] = 0xff000000 | n / 36 * 51 << 16 | n / 6 % 6 * 51 << 8 | n % 6 * 51;
    pal[clear = n++] = 0;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
      u32 c = img_get(p, x, y); int add = MIX[(y & 3) * 4 + (x & 3)] * 51 / 16, k = 0;
      for (int s = 16; s >= 0; s -= 8) k = k * 6 + MIN((int)(c >> s & 255) + add, 255) / 51;
      px[y * w + x] = c >> 24 < 128 ? clear : k;
    }
  }
  int depth = 1; while (1 << depth < n) depth++;
  for (int i = 0; i < 6; i++) put8(&o, "GIF89a"[i]);
  put8(&o, w); put8(&o, w >> 8); put8(&o, h); put8(&o, h >> 8); put8(&o, 0xf0 | depth - 1); put8(&o, 0); put8(&o, 0);
  for (int i = 0; i < 1 << depth; i++) { put8(&o, pal[i] >> 16); put8(&o, pal[i] >> 8); put8(&o, pal[i]); }
  if (clear >= 0) { for (int i = 0; i < 6; i++) put8(&o, "\x21\xf9\4\1\0\0"[i]); put8(&o, clear); put8(&o, 0); }
  put8(&o, 0x2c); for (int i = 0; i < 4; i++) put8(&o, 0); put8(&o, w); put8(&o, w >> 8); put8(&o, h); put8(&o, h >> 8); put8(&o, 0);
  // LZW: 본 적이 있는 줄무늬에 번호를 붙여 번호로 적는다
  int min = depth < 2 ? 2 : depth, top = 1 << min, next = top + 2, len = min + 1, cur = -1, have = 0, nb = 0; u32 acc = 0; u8 pack[256]; u16 *tab = alloc(2 * 4096 * 256);
#define EMIT(v) { acc |= (u32)(v) << have; for (have += len; have >= 8; have -= 8, acc >>= 8) { pack[nb++] = acc; if (nb == 255) { put8(&o, nb); for (int q = 0; q < nb; q++) put8(&o, pack[q]); nb = 0; } } }
  put8(&o, min); EMIT(top)
  for (int i = 0; i < w * h; i++) {
    if (cur < 0) { cur = px[i]; continue; }
    u16 *t = tab + cur * 256 + px[i];
    if (*t) { cur = *t; continue; }
    EMIT(cur)
    if (next < 4096) { *t = next; if (next == 1 << len && len < 12) len++; next++; }
    else { EMIT(top) memset(tab, 0, 2 * 4096 * 256); next = top + 2; len = min + 1; }
    cur = px[i];
  }
  if (cur >= 0) EMIT(cur)
  if (next == 1 << len && len < 12) len++;
  EMIT(top + 1)
  if (have) pack[nb++] = acc;
  if (nb) { put8(&o, nb); for (int q = 0; q < nb; q++) put8(&o, pack[q]); }
  put8(&o, 0); put8(&o, 0x3b); release(tab); release(px); *size = o.n;
  return o.b;
}
