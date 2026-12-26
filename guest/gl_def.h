// OpenGL 1.1의 상태. 꼭짓점을 옮기고 자르고 빛을 셈하는 일은 가짜 PC 안에서 하고, 점을 칠하는 일(ZhGl)만 본체가 한다.
#pragma once
typedef float M4[16]; // 열 먼저
enum {
  E_ENUM = 0x500, E_VALUE, E_OP, E_OVER, E_UNDER, E_MEM,
  POINTS = 0, LINES, LINE_LOOP, LINE_STRIP, TRIS, TRI_STRIP, TRI_FAN, QUADS, QUAD_STRIP, POLYGON, OUTSIDE = 99,
  FRONT = 0x404, BACK = 0x405, BOTH = 0x408,
  T_BYTE = 0x1400, T_UBYTE, T_SHORT, T_USHORT, T_INT, T_UINT, T_FLOAT, T_2B, T_3B, T_4B, T_DOUBLE, T_BITMAP = 0x1A00,
  F_INDEX = 0x1900, F_STENCIL, F_DEPTH, F_RED, F_GREEN, F_BLUE, F_ALPHA, F_RGB, F_RGBA, F_LUM, F_LUMA, F_BGR = 0x80E0, F_BGRA, F_INTENSITY = 0x8049,
  TEX1D = 0xDE0, TEX2D = 0xDE1,
};
// 켜고 끄는 것들. 뒤의 수는 glPushAttrib에서 함께 보관되는 묶음
#define SWITCHES(_) _(ALPHA_TEST, 0xBC0, 0x4000) _(AUTO_NORMAL, 0xD80, 0x10000) _(BLEND, 0xBE2, 0x4000) _(COLOR_MATERIAL, 0xB57, 0x40) _(CULL, 0xB44, 8) _(DEPTH, 0xB71, 0x100) _(DITHER, 0xBD0, 0x4000) _(FOG, 0xB60, 0x80) \
  _(LIGHTING, 0xB50, 0x40) _(LINE_SMOOTH, 0xB20, 4) _(LINE_STIPPLE, 0xB24, 4) _(INDEX_LOGIC, 0xBF1, 0x4000) _(LOGIC, 0xBF2, 0x4000) _(NORMALIZE, 0xBA1, 0x1000) _(POINT_SMOOTH, 0xB10, 2) _(POLY_SMOOTH, 0xB41, 8) _(POLY_STIPPLE, 0xB42, 8) \
  _(OFF_POINT, 0x2A01, 8) _(OFF_LINE, 0x2A02, 8) _(OFF_FILL, 0x8037, 8) _(SCISSOR, 0xC11, 0x80000) _(STENCIL, 0xB90, 0x400) _(T1, 0xDE0, 0x40000) _(T2, 0xDE1, 0x40000) _(GEN_S, 0xC60, 0x40000) _(GEN_T, 0xC61, 0x40000) _(GEN_R, 0xC62, 0x40000) _(GEN_Q, 0xC63, 0x40000) \
  _(CLIP0, 0x3000, 0x1000) _(CLIP1, 0x3001, 0x1000) _(CLIP2, 0x3002, 0x1000) _(CLIP3, 0x3003, 0x1000) _(CLIP4, 0x3004, 0x1000) _(CLIP5, 0x3005, 0x1000) \
  _(L0, 0x4000, 0x40) _(L1, 0x4001, 0x40) _(L2, 0x4002, 0x40) _(L3, 0x4003, 0x40) _(L4, 0x4004, 0x40) _(L5, 0x4005, 0x40) _(L6, 0x4006, 0x40) _(L7, 0x4007, 0x40) \
  _(M1C, 0xD90, 0x10000) _(M1I, 0xD91, 0x10000) _(M1N, 0xD92, 0x10000) _(M1T1, 0xD93, 0x10000) _(M1T2, 0xD94, 0x10000) _(M1T3, 0xD95, 0x10000) _(M1T4, 0xD96, 0x10000) _(M1V3, 0xD97, 0x10000) _(M1V4, 0xD98, 0x10000) \
  _(M2C, 0xDB0, 0x10000) _(M2I, 0xDB1, 0x10000) _(M2N, 0xDB2, 0x10000) _(M2T1, 0xDB3, 0x10000) _(M2T2, 0xDB4, 0x10000) _(M2T3, 0xDB5, 0x10000) _(M2T4, 0xDB6, 0x10000) _(M2V3, 0xDB7, 0x10000) _(M2V4, 0xDB8, 0x10000)
#define NAME(n, e, g) S_##n,
enum { SWITCHES(NAME) SWITCH_N };
#undef NAME
static const struct { u16 name; u32 group; } SW[] = {
#define NAME(n, e, g) {e, g},
  SWITCHES(NAME)
#undef NAME
};

typedef struct { int w, h; u32 *px; } Level;
typedef struct Tex { struct Tex *next; u32 name, target, dead, wrap_s, wrap_t, min, mag, base, inside; float border[4], prio; Level lv[14]; } Tex;
typedef struct { float amb[4], dif[4], spec[4], pos[4], dir[4], spot, cut, k[3]; float coscut; } Light;
typedef struct { float amb[4], dif[4], spec[4], emit[4], shine; } Mat;
typedef struct { float obj[4], eye[4]; u32 mode; } Gen;
typedef struct { float clip[4], eye[4], col[4], tex[4], fog; u8 edge, code; } Vtx;
typedef struct { u8 on; int size; u32 type; int step; const u8 *p; } Arr;

typedef struct {
  u8 on[SWITCH_N];
  struct { float col[4], tex[4], nor[3], index; u8 edge; struct { float win[4], col[4], tex[4], dist; u8 ok; } ras; } cur;            // 1
  struct { float size; } point;                                                                                             // 2
  struct { float width; int factor; u32 pattern; } line;                                                                          // 4
  struct { u32 cull, face, front, back; float factor, units; } poly;                                                        // 8
  u32 stipple[32];                                                                                                          // 16
  struct { float scale[4], bias[4], zoom[2], dscale, dbias; int shift, offset, map_color; u32 read; } pix;                  // 32
  struct { Light l[8]; Mat m[2]; float amb[4]; u8 viewer, two; u32 shade, cm_face, cm_mode; } light;                        // 64
  struct { u32 mode; float density, start, end, index, col[4]; } fog;                                                       // 128
  struct { u32 func; u8 write; float clear; } depth;                                                                        // 256
  struct { u32 func, ref, mask, write, fail, zfail, pass, clear; } sten;                                                     // 1024
  struct { int x, y, w, h; float near, far; } view;                                                                         // 2048
  struct { u32 mode; float plane[6][4]; } xf;                                                                               // 4096
  struct { u32 afunc; float aref; u32 src, dst, src_a, dst_a, eq, eq_a, logic, draw; float clear[4]; u8 mask[4]; } col;                             // 16384
  u32 hint[5];                                                                                                              // 32768
  struct { float u1, u2, v1, v2, g1[2]; int un, vn, n1; } eval;                                                             // 65536
  u32 list_base;                                                                                                            // 0x20000
  struct { u32 mode; float col[4]; Tex *bound[2]; Gen gen[4]; } tex;                                                        // 0x40000
  struct { int x, y, w, h; } sci;                                                                                           // 0x80000
} State;
typedef struct { int swap, lsb, row, skip_rows, skip, align; } Store;
typedef struct { Store pack, unpack; Arr a[6]; } Client; // 배열 차례: 자리, 법선, 색, 색 번호, 그림 자리, 모서리
typedef struct { int order_u, order_v; float u1, u2, v1, v2; float *p; } Map;

// 본체가 읽는 칠하기 주문서. core/src/win/gl.rs와 차례가 같아야 한다.
typedef struct { float x, y, z, iw, r, g, b, a, s, t, q, fog; } Spot;
typedef struct {
  u32 color, depth; int w, h, x0, y0, x1, y1;
  u32 kind, n, spots, flags;
  u32 zfunc, afunc; float aref; u32 src, dst, cmask, logic;
  u32 sfunc, sref, smask, swrite, sfail, szfail, spass;
  u32 env, base, wrap_s, wrap_t, min, mag, levels; float env_col[4], fog_col[4], border[4];
  float size; u32 pattern, factor, stipple;
  int iw, ih; float zx, zy; u32 bits; Level lv[14];
} Job;
enum { J_DEPTH = 1, J_ZWRITE = 2, J_BLEND = 4, J_ALPHA = 8, J_TEX = 16, J_FOG = 32, J_STENCIL = 64, J_LOGIC = 128, J_STIPPLE = 256, J_ROUND = 512 };
// from gdi32.dll
void K ZhGl(const Job *);

typedef struct List { struct List *next; u32 name; u32 *code; u32 n, room; } List;
typedef struct { int ref; Tex *tex; List *list; u32 last_tex; } Share;
typedef struct Surface { struct Surface *next; u32 hwnd, dc, bmp, mem, old; int w, h, fmt; u32 *color, *depth; } Surface;
typedef struct Ctx {
  State s; Client c; Share *sh; Surface *to; u32 hdc, err, magic;
  M4 mv[32], pj[8], tx[8]; int mvi, pji, txi; M4 mvp, nrm; u8 dirty;
  struct { State s; u32 mask; } *stack[16]; int depth;
  struct { Client c; u32 mask; } *cstack[16]; int cdepth;
  u32 prim; int n, odd; Vtx v[4]; Vtx first; int stip;
  List *rec; u32 rec_mode; int nest;
  u32 render, *sel; int sel_n, sel_at, hits, hit; float zmin, zmax; u32 names[64]; int name_n;
  float *fb; int fb_n, fb_at; u32 fb_type;
  Map m1[9], m2[9];
  Tex blank[2];
  Spot spots[768]; int sn; u32 skind;
  float pmap[10][256]; int pmap_n[10];
} Ctx;
static Ctx none, *C = &none; // 그림판을 고르지 않고 부른 함수는 아무도 보지 않는 상태를 바꾼다

static void err(u32 e) { if (!C->err) C->err = e; }
#define ON(n) (C->s.on[S_##n])
static float clamp(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float absf(float v) { return v < 0 ? -v : v; }
static float root(float v) { __asm__("fsqrt" : "+t"(v)); return v; }
static float cosf_(float v) { __asm__("fcos" : "+t"(v)); return v; }
static float sinf_(float v) { __asm__("fsin" : "+t"(v)); return v; }
static float powf_(float a, float b) { // a의 b제곱, a > 0
  if (a <= 0) return b == 0; long double r, i;
  __asm__("fyl2x" : "=t"(r) : "0"((long double)a), "u"((long double)b) : "st(1)");
  if (r < -140) return 0; if (r > 127) r = 127;
  __asm__("fld %%st(0)\n frndint\n fsubr %%st,%%st(1)\n fxch\n f2xm1\n fld1\n faddp\n fscale\n fstp %%st(1)" : "=t"(i) : "0"(r));
  return i;
}
static int ifloor(float v) { int i = (int)v; return i > v ? i - 1 : i; }
static void set4(float *d, float a, float b, float c, float e) { d[0] = a; d[1] = b; d[2] = c; d[3] = e; }
static float dot3(const float *a, const float *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void unit(float *v) { float l = dot3(v, v); if (l > 0 && l != 1) { l = 1 / root(l); v[0] *= l; v[1] *= l; v[2] *= l; } }
static void mul(M4 d, const M4 a, const M4 b) { M4 t; for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) t[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3]; memcpy(d, t, sizeof t); }
static void apply(float *d, const M4 m, const float *v) { float x = v[0], y = v[1], z = v[2], w = v[3]; for (int r = 0; r < 4; r++) d[r] = m[r] * x + m[4 + r] * y + m[8 + r] * z + m[12 + r] * w; }
static void unity(M4 m) { memset(m, 0, sizeof(M4)); m[0] = m[5] = m[10] = m[15] = 1; }
static int invert(M4 d, const M4 m) {
  float a[4][8];
  for (int r = 0; r < 4; r++) for (int c = 0; c < 8; c++) a[r][c] = c < 4 ? m[c * 4 + r] : c - 4 == r;
  for (int i = 0; i < 4; i++) {
    int p = i; for (int r = i + 1; r < 4; r++) if (absf(a[r][i]) > absf(a[p][i])) p = r;
    if (a[p][i] == 0) return 0;
    for (int c = 0; c < 8; c++) { float t = a[i][c]; a[i][c] = a[p][c]; a[p][c] = t; }
    float k = 1 / a[i][i]; for (int c = 0; c < 8; c++) a[i][c] *= k;
    for (int r = 0; r < 4; r++) if (r != i) { float f = a[r][i]; if (f) for (int c = 0; c < 8; c++) a[r][c] -= f * a[i][c]; }
  }
  for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) d[c * 4 + r] = a[r][c + 4];
  return 1;
}
static M4 *top(void) { return C->s.xf.mode == 0x1700 ? &C->mv[C->mvi] : C->s.xf.mode == 0x1701 ? &C->pj[C->pji] : &C->tx[C->txi]; }
static void fresh(void) { // 행렬이 바뀌었으면 합친 행렬과 법선용 행렬을 다시 셈한다
  if (!C->dirty) return;
  C->dirty = 0; mul(C->mvp, C->pj[C->pji], C->mv[C->mvi]);
  M4 inv; if (!invert(inv, C->mv[C->mvi])) unity(inv);
  for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) C->nrm[c * 4 + r] = inv[r * 4 + c];
}
