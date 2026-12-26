// OpenGL 위의 도우미: 눈의 자리 잡기, 그림 줄이기, 둥근 모양, 아무 모양의 다각형을 세모로 나누기
#include "guikern.h"
typedef float M4[16];
// from opengl32.dll
void K glBegin(u32);
void K glEnd(void);
void K glVertex3f(float, float, float);
void K glNormal3f(float, float, float);
void K glTexCoord2f(float, float);
void K glMultMatrixf(const float *);
void K glMultMatrixd(const double *);
void K glTranslatef(float, float, float);
void K glTranslated(double, double, double);
void K glScalef(float, float, float);
void K glOrtho(double, double, double, double, double, double);
void K glGetIntegerv(u32, int *);
void K glPixelStorei(u32, int);
void K glTexImage2D(u32, int, int, int, int, int, u32, u32, const void *);
void K glTexImage1D(u32, int, int, int, int, u32, u32, const void *);

static double fcos_(double v) { __asm__("fcos" : "+t"(v)); return v; }
static double fsin_(double v) { __asm__("fsin" : "+t"(v)); return v; }
static double root(double v) { __asm__("fsqrt" : "+t"(v)); return v; }
static double mag(double v) { return v < 0 ? -v : v; }
#define PI 3.14159265358979323846

const char *API gluErrorString(u32 e) {
  static const char *gl[] = {"invalid enumerant", "invalid value", "invalid operation", "stack overflow", "stack underflow", "out of memory"}, *tess[] = {"gluTessBeginPolygon() must precede a gluTessEndPolygon()", "gluTessBeginContour() must precede a gluTessEndContour()", "gluTessEndPolygon() must follow a gluTessBeginPolygon()", "gluTessEndContour() must follow a gluTessBeginContour()", "a coordinate is too large", "need combine callback"};
  if (!e) return "no error"; if (e - 0x500 < 6) return gl[e - 0x500]; if (e - 100900 < 3) return gl[e - 100900 == 2 ? 5 : e - 100900]; if (e - 100151 < 6) return tess[e - 100151]; return NULL;
}
const wch *API gluErrorUnicodeStringEXT(u32 e) { static wch b[80]; const char *s = gluErrorString(e); if (!s) return NULL; int i = 0; do b[i] = s[i]; while (s[i++]); return b; }
const char *API gluGetString(u32 e) { return e == 100800 ? "1.2.2.0 Microsoft Corporation" : e == 100801 ? "GL_EXT_bgra" : NULL; }

// ---- 눈의 자리 ----
void API gluPerspective(double fov, double aspect, double n, double f) { double a = fov * PI / 360, s = fsin_(a); if (f == n || s == 0 || aspect == 0) return; double c = fcos_(a) / s; double m[16] = {c / aspect, 0, 0, 0, 0, c, 0, 0, 0, 0, -(f + n) / (f - n), -1, 0, 0, -2 * n * f / (f - n), 0}; glMultMatrixd(m); }
void API gluOrtho2D(double l, double r, double b, double t) { glOrtho(l, r, b, t, -1, 1); }
static void unit(double *v) { double l = root(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); if (l) v[0] /= l, v[1] /= l, v[2] /= l; }
static void cross(double *d, const double *a, const double *b) { double x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0]; d[0] = x; d[1] = y; d[2] = z; }
void API gluLookAt(double ex, double ey, double ez, double cx, double cy, double cz, double ux, double uy, double uz) {
  double f[3] = {cx - ex, cy - ey, cz - ez}, u[3] = {ux, uy, uz}, s[3]; unit(f); cross(s, f, u); unit(s); cross(u, s, f);
  double m[16] = {s[0], u[0], -f[0], 0, s[1], u[1], -f[1], 0, s[2], u[2], -f[2], 0, 0, 0, 0, 1}; glMultMatrixd(m); glTranslated(-ex, -ey, -ez);
}
static void times(double *o, const double *m, const double *v) { double t[4]; for (int r = 0; r < 4; r++) t[r] = m[r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2] + m[12 + r] * v[3]; memcpy(o, t, 32); }
int API gluProject(double x, double y, double z, const double *mv, const double *pj, const int *vp, double *wx, double *wy, double *wz) {
  double v[4] = {x, y, z, 1}; times(v, mv, v); times(v, pj, v); if (v[3] == 0) return 0; *wx = vp[0] + vp[2] * (v[0] / v[3] + 1) / 2; *wy = vp[1] + vp[3] * (v[1] / v[3] + 1) / 2; *wz = (v[2] / v[3] + 1) / 2; return 1;
}
int API gluUnProject(double x, double y, double z, const double *mv, const double *pj, const int *vp, double *ox, double *oy, double *oz) {
  double a[4][5], v[4] = {(x - vp[0]) * 2 / vp[2] - 1, (y - vp[1]) * 2 / vp[3] - 1, 2 * z - 1, 1};
  for (int c = 0; c < 4; c++) { double t[4]; times(t, pj, mv + 4 * c); for (int r = 0; r < 4; r++) a[r][c] = t[r]; } for (int r = 0; r < 4; r++) a[r][4] = v[r];
  for (int i = 0; i < 4; i++) { int p = i; for (int r = i + 1; r < 4; r++) if (mag(a[r][i]) > mag(a[p][i])) p = r; if (a[p][i] == 0) return 0; for (int c = 0; c < 5; c++) { double t = a[i][c]; a[i][c] = a[p][c]; a[p][c] = t; } for (int r = 0; r < 4; r++) if (r != i) { double f = a[r][i] / a[i][i]; for (int c = i; c < 5; c++) a[r][c] -= f * a[i][c]; } }
  for (int i = 0; i < 4; i++) v[i] = a[i][4] / a[i][i]; if (v[3] == 0) return 0; *ox = v[0] / v[3]; *oy = v[1] / v[3]; *oz = v[2] / v[3]; return 1;
}
void API gluPickMatrix(double x, double y, double w, double h, const int *vp) { if (w <= 0 || h <= 0) return; glTranslatef((vp[2] - 2 * (x - vp[0])) / w, (vp[3] - 2 * (y - vp[1])) / h, 0); glScalef(vp[2] / w, vp[3] / h, 1); }

// ---- 그림 크기 바꾸기 ----
static int parts(u32 f) { switch (f) { case 0x1907: case 0x80E0: return 3; case 0x1908: case 0x80E1: return 4; case 0x190A: return 2; } return f >= 0x1900 && f <= 0x1909 ? 1 : 0; }
static int bytes_of(u32 t) { return t == 0x1400 || t == 0x1401 ? 1 : t == 0x1402 || t == 0x1403 ? 2 : t >= 0x1404 && t <= 0x1406 ? 4 : 0; }
static float in(const u8 *p, u32 t) { switch (t) { case 0x1400: return *(i8 *)p; case 0x1401: return *p; case 0x1402: return *(i16 *)p; case 0x1403: return *(u16 *)p; case 0x1404: return *(int *)p; case 0x1405: return *(u32 *)p; } return *(float *)p; }
static void out(u8 *p, u32 t, double v) { if (t == 0x1406) { *(float *)p = v; return; } v += v < 0 ? -0.5 : 0.5; switch (bytes_of(t)) { case 1: *p = (int)v; break; case 2: *(u16 *)p = (int)v; break; default: if (t == 0x1405) *(u32 *)p = (u32)v; else *(int *)p = (int)v; } }
/** 줄일 때는 덮이는 점들의 평균, 늘릴 때는 가까운 점 둘 사이를 섞는다 */
static void scale(const float *s, int sw, int sh, float *d, int dw, int dh, int n) {
  double rx = (double)sw / dw, ry = (double)sh / dh;
  for (int y = 0; y < dh; y++) for (int x = 0; x < dw; x++) {
    double sum[4] = {0}, all = 0, y0 = y * ry, y1 = y0 + ry, x0 = x * rx, x1 = x0 + rx;
    if (ry < 1) { double c = (y0 + y1) / 2; y0 = c - .5; y1 = c + .5; } if (rx < 1) { double c = (x0 + x1) / 2; x0 = c - .5; x1 = c + .5; }
    for (int j = (int)(y0 + 1) - 1; j < y1; j++) for (int i = (int)(x0 + 1) - 1; i < x1; i++) {
      double wy = (j + 1 < y1 ? j + 1 : y1) - (j > y0 ? j : y0), wx = (i + 1 < x1 ? i + 1 : x1) - (i > x0 ? i : x0), w = wx * wy; if (wx <= 0 || wy <= 0) continue;
      const float *p = s + ((j < 0 ? 0 : j >= sh ? sh - 1 : j) * sw + (i < 0 ? 0 : i >= sw ? sw - 1 : i)) * n; all += w; for (int k = 0; k < n; k++) sum[k] += p[k] * w;
    }
    for (int k = 0; k < n; k++) d[(y * dw + x) * n + k] = sum[k] / all;
  }
}
static int store(u32 e) { int v = 0; glGetIntegerv(e, &v); return v; }
static int row_of(int base, int w, int b) { int r = store(base + 2), a = store(base + 5); if (r > 0) w = r; return (w * b + a - 1) / a * a; }
static float *load(u32 f, u32 t, int w, int h, const u8 *p) { int n = parts(f), b = bytes_of(t), row = row_of(0xCF0, w, n * b); p += store(0xCF3) * row + store(0xCF4) * n * b; float *d = alloc(4 * w * h * n + 4); for (int y = 0; y < h; y++) for (int x = 0; x < w * n; x++) d[y * w * n + x] = in(p + y * row + x * b, t); return d; }
int API gluScaleImage(u32 f, int sw, int sh, u32 st, const void *s, int dw, int dh, u32 dt, void *d) {
  int n = parts(f), b = bytes_of(dt); if (sw < 0 || sh < 0 || dw < 0 || dh < 0) return 100901; if (!n || !b || !bytes_of(st)) return 100900; if (!sw || !sh || !dw || !dh) return 0;
  float *a = load(f, st, sw, sh, s), *o = alloc(4 * dw * dh * n); scale(a, sw, sh, o, dw, dh, n); int row = row_of(0xD00, dw, n * b); u8 *q = (u8 *)d + store(0xD03) * row + store(0xD04) * n * b;
  static const double full[] = {127, 255, 32767, 65535, 2147483647.0, 4294967295.0, 1}; double k = full[dt - 0x1400] / full[st - 0x1400];
  for (int y = 0; y < dh; y++) for (int x = 0; x < dw * n; x++) out(q + y * row + x * b, dt, o[y * dw * n + x] * (st == dt ? 1 : k)); release(a); release(o); return 0;
}
static int near2(int v) { int p = 1; while (p * 2 <= v) p *= 2; return v - p >= p / 2 && p > 1 ? p * 2 : p; } // 가장 가까운 2의 거듭제곱
static int mips(u32 target, int inside, int w, int h, u32 f, u32 t, const void *p) {
  if (w < 1 || h < 1) return 100901; int n = parts(f), b = bytes_of(t); float *a; u32 own = 0;
  if (!n || !b) return 100900;
  a = load(f, t, w, h, p); int W = near2(w), H = near2(h); if (W > 2048) W = 2048; if (H > 2048) H = 2048; float *o = alloc(4 * W * H * n); u8 *u = alloc(W * H * n * b); int keep[6];
  if (W != w || H != h) scale(a, w, h, o, W, H, n); else memcpy(o, a, 4 * w * h * n); release(a); a = alloc(4 * W * H * n);
  for (int i = 0; i < 6; i++) keep[i] = store(0xCF0 + i), glPixelStorei(0xCF0 + i, i == 5);
  for (int l = 0;; l++) {
    for (int i = 0; i < W * H * n; i++) out(u + i * b, t, o[i]); if (target == 0xDE0) glTexImage1D(target, l, inside, W, 0, f, t, u); else glTexImage2D(target, l, inside, W, H, 0, f, t, u);
    if (W == 1 && H == 1) break; int nw = W > 1 ? W / 2 : 1, nh = H > 1 ? H / 2 : 1; scale(o, W, H, a, nw, nh, n); float *x = o; o = a; a = x; W = nw; H = nh;
  }
  for (int i = 0; i < 6; i++) glPixelStorei(0xCF0 + i, keep[i]); release(a); release(o); release(u); return 0;
}
int API gluBuild2DMipmaps(u32 target, int inside, int w, int h, u32 f, u32 t, const void *p) { return mips(target, inside, w, h, f, t, p); }
int API gluBuild1DMipmaps(u32 target, int inside, int w, u32 f, u32 t, const void *p) { return mips(target, inside, w, 1, f, t, p); }

// ---- 둥근 모양 ----
typedef struct { u32 style, normals, orient; u8 tex; void (STD *error)(u32); } Quad;
Quad *API gluNewQuadric(void) { Quad *q = alloc(sizeof *q); q->style = 100012; q->normals = 100000; q->orient = 100020; return q; }
void API gluDeleteQuadric(Quad *q) { release(q); }
void API gluQuadricDrawStyle(Quad *q, u32 v) { q->style = v; }
void API gluQuadricNormals(Quad *q, u32 v) { q->normals = v; }
void API gluQuadricOrientation(Quad *q, u32 v) { q->orient = v; }
void API gluQuadricTexture(Quad *q, u8 v) { q->tex = v; }
void API gluQuadricCallback(Quad *q, u32 w, void *f) { q->error = f; }
typedef struct { float p[3], n[3], s, t; } Dot;
/** 격자 점들을 정한 꼴(점, 선, 윤곽, 면)로 그린다. 열은 바퀴를 돌고 줄은 위로 간다 */
static void net(Quad *q, const Dot *d, int cols, int rows, int spokes) {
  int in_ = q->orient == 100021; float k = in_ ? -1 : 1;
  #define DOT(j, i) do { const Dot *e = &d[(j) * (cols + 1) + (i)]; if (q->normals != 100002) glNormal3f(e->n[0] * k, e->n[1] * k, e->n[2] * k); if (q->tex) glTexCoord2f(e->s, e->t); glVertex3f(e->p[0], e->p[1], e->p[2]); } while (0)
  if (q->style == 100010) { glBegin(0); for (int j = 0; j <= rows; j++) for (int i = 0; i < cols; i++) DOT(j, i); glEnd(); return; }
  if (q->style == 100011 || q->style == 100013) {
    int sil = q->style == 100013 && spokes; for (int j = 0; j <= rows; j++) { if (sil && j && j < rows) continue; glBegin(3); for (int i = 0; i <= cols; i++) DOT(j, i); glEnd(); }
    if (q->style == 100011) for (int i = 0; i < cols; i++) { glBegin(3); for (int j = 0; j <= rows; j++) DOT(j, i); glEnd(); } return;
  }
  for (int j = 0; j < rows; j++) {
    if (q->normals == 100001) { glBegin(7); for (int i = 0; i < cols; i++) { DOT(j + in_, i); DOT(j + in_, i + 1); DOT(j + !in_, i + 1); DOT(j + !in_, i); } glEnd(); }
    else { glBegin(8); for (int i = 0; i <= cols; i++) { DOT(j + !in_, i); DOT(j + in_, i); } glEnd(); }
  }
}
static double turn(int i, int n) { return i == n ? 0 : 2 * PI * i / n; }
void API gluSphere(Quad *q, double r, int slices, int stacks) {
  if (slices < 2 || stacks < 1 || r < 0) { if (q->error) q->error(100901); return; } Dot *d = alloc(sizeof(Dot) * (slices + 1) * (stacks + 1));
  for (int j = 0; j <= stacks; j++) { double a = PI * (stacks - j) / stacks, sr = j == 0 || j == stacks ? 0 : fsin_(a), z = fcos_(a); for (int i = 0; i <= slices; i++) { double b = turn(i, slices); Dot *e = &d[j * (slices + 1) + i]; float x = -fsin_(b) * sr, y = fcos_(b) * sr; *e = (Dot){{x * r, y * r, z * r}, {x, y, z}, (float)i / slices, (float)j / stacks}; } }
  net(q, d, slices, stacks, 0); release(d);
}
void API gluCylinder(Quad *q, double b, double t, double h, int slices, int stacks) {
  if (slices < 2 || stacks < 1 || b < 0 || t < 0 || h < 0) { if (q->error) q->error(100901); return; } double l = root((b - t) * (b - t) + h * h), nz = l ? (b - t) / l : 0, nr = l ? h / l : 1; Dot *d = alloc(sizeof(Dot) * (slices + 1) * (stacks + 1));
  for (int j = 0; j <= stacks; j++) for (int i = 0; i <= slices; i++) { double a = turn(i, slices), s = fsin_(a), c = fcos_(a), r = b + (t - b) * j / stacks; d[j * (slices + 1) + i] = (Dot){{s * r, c * r, h * j / stacks}, {s * nr, c * nr, nz}, 1 - (float)i / slices, (float)j / stacks}; }
  for (int j = 0; j <= stacks; j++) for (int i = 0, k = slices; i < k; i++, k--) { Dot *x = &d[j * (slices + 1)], y = x[i]; x[i] = x[k]; x[k] = y; } // 바깥에서 볼 때 시계 반대로 돌게
  net(q, d, slices, stacks, 1);
  if (q->style == 100013) for (int i = 0; i < slices; i++) { glBegin(1); Dot *e = &d[i], *f = &d[stacks * (slices + 1) + i]; glVertex3f(e->p[0], e->p[1], e->p[2]); glVertex3f(f->p[0], f->p[1], f->p[2]); glEnd(); } release(d);
}
void API gluPartialDisk(Quad *q, double in_, double out_, int slices, int loops, double start, double sweep) {
  if (sweep < -360 || sweep > 360) sweep = 360; if (sweep < 0) start += sweep, sweep = -sweep; if (slices < 2 || loops < 1 || out_ <= 0 || in_ < 0 || in_ > out_) { if (q->error) q->error(100901); return; }
  Dot *d = alloc(sizeof(Dot) * (slices + 1) * (loops + 1));
  for (int j = 0; j <= loops; j++) for (int i = 0; i <= slices; i++) { double a = (start + sweep * (sweep == 360 && i == slices ? 0 : i) / slices) * PI / 180, s = fsin_(a), c = fcos_(a), r = in_ + (out_ - in_) * j / loops, k = r / out_ / 2; d[j * (slices + 1) + i] = (Dot){{s * r, c * r, 0}, {0, 0, 1}, s * k + .5f, c * k + .5f}; }
  net(q, d, slices, loops, 0); release(d);
}
void API gluDisk(Quad *q, double i, double o, int s, int l) { gluPartialDisk(q, i, o, s, l, 0, 360); }
#include "glu_tess.h"

// ---- 넙스 곡면은 못 한다. 만들어 주지 않으면 쓰는 쪽이 알 수 있다 ----
u32 API gluNewNurbsRenderer(void) { return 0; }
void API gluDeleteNurbsRenderer(u32 n) {}
void API gluBeginCurve(u32 n) {}
void API gluEndCurve(u32 n) {}
void API gluBeginSurface(u32 n) {}
void API gluEndSurface(u32 n) {}
void API gluBeginTrim(u32 n) {}
void API gluEndTrim(u32 n) {}
void API gluNurbsProperty(u32 n, u32 p, float v) {}
void API gluGetNurbsProperty(u32 n, u32 p, float *v) { *v = 0; }
void API gluNurbsCallback(u32 n, u32 w, void *f) {}
void API gluLoadSamplingMatrices(u32 n, const float *m, const float *p, const int *v) {}
void API gluNurbsCurve(u32 n, int c, float *k, int s, float *p, int o, u32 t) {}
void API gluNurbsSurface(u32 n, int sc, float *sk, int tc, float *tk, int ss, int ts, float *p, int so, int to, u32 t) {}
void API gluPwlCurve(u32 n, int c, float *a, int s, u32 t) {}
int API DllMain(u32 h, u32 why, void *r) { return 1; }
