// GDI+: 투명한 그림과 부드러운 도형을 그리는 라이브러리. 바탕이 되는 계산은 gdiplus.h에 있다.
// 창에 그릴 때는 그 자리의 점들을 잠깐 떠 와서 칠한 뒤 되돌려 놓는다. 그래서 창의 자르기 영역도 그대로 지켜진다.
// 모든 함수는 0이면 성공이고, 아니면 GDI+가 정한 오류 번호를 돌려준다.
#include "gdiplus.h"
#include "gui.h"
// from gdi32.dll
u32 K ZhPicture(const u8 *, u32, u32 *);
// from user32.dll
int K DrawTextW(u32, const wch *, int, Rect *, u32);
#define G u32 API

// ---- 켜고 끄기 ----

static u32 STD hook_on(uptr *t) { *t = 1; return OK; }
static void STD hook_off(u32 t) {}
G GdiplusStartup(uptr *t, const u32 *in, void **out) { if (!t || !in) return BAD_PARAM; if (in[0] < 1 || in[0] > 3) return BAD_VERSION; if (in[PICK(2, 4)]) { if (!out) return BAD_PARAM; out[0] = hook_on; out[1] = hook_off; } *t = 1; return OK; }
void API GdiplusShutdown(u32 t) {}
void *API GdipAlloc(u32 n) { return alloc(n); }
void API GdipFree(void *p) { release(p); }

// ---- 행렬 ----

G GdipCreateMatrix(M **o) { *o = alloc(sizeof(M)); **o = SAME; return OK; }
G GdipCreateMatrix2(float a, float b, float c, float d, float e, float f, M **o) { *o = alloc(sizeof(M)); **o = (M){{a, b, c, d, e, f}}; return OK; }
G GdipCreateMatrix3(const R *r, const P *v, M **o) {
  if (!r->w || !r->h) return BAD_PARAM;
  float a = (v[1].x - v[0].x) / r->w, b = (v[1].y - v[0].y) / r->w, c = (v[2].x - v[0].x) / r->h, d = (v[2].y - v[0].y) / r->h;
  return GdipCreateMatrix2(a, b, c, d, v[0].x - r->x * a - r->y * c, v[0].y - r->x * b - r->y * d, o);
}
G GdipCloneMatrix(const M *m, M **o) { if (!m) return BAD_PARAM; *o = alloc(sizeof(M)); **o = *m; return OK; }
G GdipDeleteMatrix(M *m) { if (!m) return BAD_PARAM; release(m); return OK; }
G GdipSetMatrixElements(M *m, float a, float b, float c, float d, float e, float f) { if (!m) return BAD_PARAM; *m = (M){{a, b, c, d, e, f}}; return OK; }
G GdipGetMatrixElements(const M *m, float *o) { if (!m) return BAD_PARAM; memcpy(o, m, 24); return OK; }
G GdipMultiplyMatrix(M *m, const M *b, int k) { if (!m) return BAD_PARAM; mix(m, *b, k); return OK; }
G GdipInvertMatrix(M *m) { if (!m) return BAD_PARAM; M o; if (!back(m, &o)) return BAD_PARAM; *m = o; return OK; }
G GdipIsMatrixInvertible(const M *m, int *o) { if (!m) return BAD_PARAM; M t; *o = back(m, &t); return OK; }
G GdipIsMatrixIdentity(const M *m, int *o) { if (!m) return BAD_PARAM; *o = !memcmp(m, &SAME, 24); return OK; }
G GdipIsMatrixEqual(const M *a, const M *b, int *o) { if (!a) return BAD_PARAM; *o = !memcmp(a, b, 24); return OK; }
G GdipTransformMatrixPoints(const M *m, P *v, int n) { if (!m) return BAD_PARAM; for (; n-- > 0; v++) *v = at(m, v->x, v->y); return OK; }
G GdipTransformMatrixPointsI(const M *m, Pt *v, int n) { if (!m) return BAD_PARAM; for (; n-- > 0; v++) { P p = at(m, v->x, v->y); *v = (Pt){near(p.x), near(p.y)}; } return OK; }
G GdipVectorTransformMatrixPoints(const M *m, P *v, int n) { if (!m) return BAD_PARAM; M t = *m; t.m[4] = t.m[5] = 0; return GdipTransformMatrixPoints(&t, v, n); }
G GdipVectorTransformMatrixPointsI(const M *m, Pt *v, int n) { if (!m) return BAD_PARAM; M t = *m; t.m[4] = t.m[5] = 0; return GdipTransformMatrixPointsI(&t, v, n); }
G GdipShearMatrix(M *m, float x, float y, int k) { if (!m) return BAD_PARAM; mix(m, (M){{1, y, x, 1, 0, 0}}, k); return OK; }
// 붓, 펜, 그리는 곳이 저마다 자리 바꿈을 하나씩 갖는다. 고치는 함수의 모양은 모두 같다.
#define MOVES(name, T, fld) \
  G GdipTranslate##name(T *p, float x, float y, int k) { if (!p) return BAD_PARAM; mix(fld, (M){{1, 0, 0, 1, x, y}}, k); return OK; } \
  G GdipScale##name(T *p, float x, float y, int k) { if (!p) return BAD_PARAM; mix(fld, (M){{x, 0, 0, y, 0, 0}}, k); return OK; } \
  G GdipRotate##name(T *p, float a, int k) { if (!p) return BAD_PARAM; mix(fld, turn(a), k); return OK; }
#define HOLDS(name, T) \
  G GdipMultiply##name(T *p, const M *b, int k) { if (!p) return BAD_PARAM; mix(&p->m, *b, k); return OK; } G GdipReset##name(T *p) { if (!p) return BAD_PARAM; p->m = SAME; return OK; } \
  G GdipSet##name(T *p, const M *b) { if (!p || !b) return BAD_PARAM; p->m = *b; return OK; } G GdipGet##name(T *p, M *o) { if (!p) return BAD_PARAM; *o = p->m; return OK; } MOVES(name, T, &p->m)
MOVES(Matrix, M, p)

// ---- 길 ----

G GdipCreatePath(int fill, Path **o) { *o = alloc(sizeof(Path)); (*o)->fill = fill; return OK; }
G GdipCreatePath2(const P *v, const u8 *t, int n, int fill, Path **o) { GdipCreatePath(fill, o); for (int i = 0; i < n; i++) path_add(*o, v[i].x, v[i].y, t[i]); return OK; }
static P *points(const Pt *v, int n) { P *p = alloc(8 * n + 8); for (int i = 0; i < n; i++) p[i] = (P){v[i].x, v[i].y}; return p; }
G GdipCreatePath2I(const Pt *v, const u8 *t, int n, int fill, Path **o) { P *p = points(v, n); GdipCreatePath2(p, t, n, fill, o); release(p); return OK; }
G GdipClonePath(const Path *p, Path **o) { if (!p) return BAD_PARAM; GdipCreatePath2(p->v, p->t, p->n, p->fill, o); (*o)->open = p->open; return OK; }
G GdipDeletePath(Path *p) { if (!p) return BAD_PARAM; if (!p) return BAD_PARAM; path_free(p); release(p); return OK; }
G GdipResetPath(Path *p) { if (!p) return BAD_PARAM; p->n = 0; p->open = 0; p->fill = 0; return OK; }
G GdipSetPathFillMode(Path *p, int f) { if (!p) return BAD_PARAM; p->fill = f; return OK; }
G GdipGetPathFillMode(Path *p, int *f) { if (!p) return BAD_PARAM; *f = p->fill; return OK; }
G GdipStartPathFigure(Path *p) { if (!p) return BAD_PARAM; p->open = 0; return OK; }
G GdipClosePathFigure(Path *p) { if (!p) return BAD_PARAM; path_close(p); return OK; }
G GdipClosePathFigures(Path *p) { if (!p) return BAD_PARAM; for (int i = 0; i < p->n; i++) if (i + 1 == p->n || !(p->t[i + 1] & 7)) p->t[i] |= 0x80; p->open = 0; return OK; }
G GdipGetPointCount(Path *p, int *n) { if (!p) return BAD_PARAM; *n = p->n; return OK; }
G GdipGetPathPoints(Path *p, P *o, int n) { if (!p) return BAD_PARAM; if (n < p->n) return SMALL_BUF; memcpy(o, p->v, 8 * p->n); return OK; }
G GdipGetPathPointsI(Path *p, Pt *o, int n) { if (!p) return BAD_PARAM; if (n < p->n) return SMALL_BUF; for (int i = 0; i < p->n; i++) o[i] = (Pt){near(p->v[i].x), near(p->v[i].y)}; return OK; }
G GdipGetPathTypes(Path *p, u8 *o, int n) { if (!p) return BAD_PARAM; if (n < p->n) return SMALL_BUF; memcpy(o, p->t, p->n); return OK; }
G GdipGetPathLastPoint(Path *p, P *o) { if (!p) return BAD_PARAM; if (!p->n) return BAD_PARAM; *o = p->v[p->n - 1]; return OK; }
G GdipTransformPath(Path *p, const M *m) { if (!p) return BAD_PARAM; return m ? GdipTransformMatrixPoints(m, p->v, p->n) : OK; }
G GdipFlattenPath(Path *p, const M *m, float f) { if (!p) return BAD_PARAM; Path o = flatten(p, m ? m : &SAME); path_free(p); o.fill = p->fill; *p = o; return OK; }
G GdipAddPathLine(Path *p, float a, float b, float c, float d) { if (!p) return BAD_PARAM; path_to(p, a, b); path_to(p, c, d); return OK; }
G GdipAddPathLineI(Path *p, int a, int b, int c, int d) { if (!p) return BAD_PARAM; return GdipAddPathLine(p, a, b, c, d); }
G GdipAddPathLine2(Path *p, const P *v, int n) { if (!p) return BAD_PARAM; while (n-- > 0) path_to(p, v->x, v->y), v++; return OK; }
G GdipAddPathPolygon(Path *p, const P *v, int n) { if (!p) return BAD_PARAM; p->open = 0; GdipAddPathLine2(p, v, n); path_close(p); return OK; }
G GdipAddPathBezier(Path *p, float a, float b, float c, float d, float e, float f, float g, float h) { if (!p) return BAD_PARAM; path_to(p, a, b); path_curve(p, c, d, e, f, g, h); return OK; }
G GdipAddPathBezierI(Path *p, int a, int b, int c, int d, int e, int f, int g, int h) { if (!p) return BAD_PARAM; return GdipAddPathBezier(p, a, b, c, d, e, f, g, h); }
G GdipAddPathBeziers(Path *p, const P *v, int n) { if (!p) return BAD_PARAM; if (n < 4 || n % 3 != 1) return BAD_PARAM; path_to(p, v[0].x, v[0].y); for (int i = 1; i + 2 < n; i += 3) path_curve(p, v[i].x, v[i].y, v[i + 1].x, v[i + 1].y, v[i + 2].x, v[i + 2].y); return OK; }
/** 점들을 부드럽게 지나는 곡선 */
static void spline(Path *p, const P *v, int n, float k, int closed) {
  k /= 3;
  path_to(p, v[0].x, v[0].y);
  for (int i = 0; i < (closed ? n : n - 1); i++) {
    P a = v[i ? i - 1 : closed ? n - 1 : 0], b = v[i], c = v[(i + 1) % n], d = v[closed ? (i + 2) % n : MIN(i + 2, n - 1)];
    path_curve(p, b.x + (c.x - a.x) * k, b.y + (c.y - a.y) * k, c.x - (d.x - b.x) * k, c.y - (d.y - b.y) * k, c.x, c.y);
  }
  if (closed) path_close(p);
}
G GdipAddPathCurve2(Path *p, const P *v, int n, float k) { if (!p) return BAD_PARAM; if (n < 2) return BAD_PARAM; spline(p, v, n, k, 0); return OK; }
G GdipAddPathCurve(Path *p, const P *v, int n) { if (!p) return BAD_PARAM; return GdipAddPathCurve2(p, v, n, 0.5f); }
G GdipAddPathClosedCurve2(Path *p, const P *v, int n, float k) { if (!p) return BAD_PARAM; if (n < 3) return BAD_PARAM; p->open = 0; spline(p, v, n, k, 1); return OK; }
G GdipAddPathClosedCurve(Path *p, const P *v, int n) { if (!p) return BAD_PARAM; return GdipAddPathClosedCurve2(p, v, n, 0.5f); }
G GdipAddPathArc(Path *p, float x, float y, float w, float h, float a, float s) { if (!p) return BAD_PARAM; path_arc(p, x, y, w, h, a, s); return OK; }
G GdipAddPathArcI(Path *p, int x, int y, int w, int h, float a, float s) { if (!p) return BAD_PARAM; path_arc(p, x, y, w, h, a, s); return OK; }
G GdipAddPathEllipse(Path *p, float x, float y, float w, float h) { if (!p) return BAD_PARAM; p->open = 0; path_arc(p, x, y, w, h, 0, 360); path_close(p); return OK; }
G GdipAddPathEllipseI(Path *p, int x, int y, int w, int h) { if (!p) return BAD_PARAM; return GdipAddPathEllipse(p, x, y, w, h); }
G GdipAddPathPie(Path *p, float x, float y, float w, float h, float a, float s) { if (!p) return BAD_PARAM; p->open = 0; path_to(p, x + w / 2, y + h / 2); path_arc(p, x, y, w, h, a, s); path_close(p); return OK; }
G GdipAddPathPieI(Path *p, int x, int y, int w, int h, float a, float s) { if (!p) return BAD_PARAM; return GdipAddPathPie(p, x, y, w, h, a, s); }
G GdipAddPathRectangle(Path *p, float x, float y, float w, float h) { if (!p) return BAD_PARAM; path_rect(p, x, y, w, h); return OK; }
G GdipAddPathRectangleI(Path *p, int x, int y, int w, int h) { if (!p) return BAD_PARAM; path_rect(p, x, y, w, h); return OK; }
G GdipAddPathRectangles(Path *p, const R *r, int n) { if (!p) return BAD_PARAM; for (; n-- > 0; r++) path_rect(p, r->x, r->y, r->w, r->h); return OK; }
G GdipAddPathRectanglesI(Path *p, const Rect *r, int n) { if (!p) return BAD_PARAM; for (; n-- > 0; r++) path_rect(p, r->l, r->t, r->r, r->b); return OK; }
G GdipAddPathPath(Path *p, const Path *q, int join) { if (!p) return BAD_PARAM; for (int i = 0; i < q->n; i++) path_add(p, q->v[i].x, q->v[i].y, !i && join && p->n && p->open ? 1 : q->t[i]); p->open = q->open; return OK; }
#define FROM_INTS(name, T, ...) { P *f = points(v, n); u32 e = name(p, f, n, ##__VA_ARGS__); release(f); return e; }
G GdipAddPathLine2I(Path *p, const Pt *v, int n) FROM_INTS(GdipAddPathLine2, Path)
G GdipAddPathPolygonI(Path *p, const Pt *v, int n) FROM_INTS(GdipAddPathPolygon, Path)
G GdipAddPathBeziersI(Path *p, const Pt *v, int n) FROM_INTS(GdipAddPathBeziers, Path)
G GdipAddPathCurveI(Path *p, const Pt *v, int n) FROM_INTS(GdipAddPathCurve, Path)
G GdipAddPathCurve2I(Path *p, const Pt *v, int n, float k) FROM_INTS(GdipAddPathCurve2, Path, k)
G GdipAddPathClosedCurveI(Path *p, const Pt *v, int n) FROM_INTS(GdipAddPathClosedCurve, Path)
G GdipAddPathClosedCurve2I(Path *p, const Pt *v, int n, float k) FROM_INTS(GdipAddPathClosedCurve2, Path, k)

// ---- 붓과 펜 ----

enum { SOLID, HATCH, TEXTURE, RADIAL, LINEAR };
typedef struct { int type; u32 c, d; M m; int wrap, style; P a, b; float *pos; u32 *mix; int nmix; Path path; P mid; u32 *rim; int nrim; Img *img; R rc; float *bp, *bf; int nb; } Brush;
typedef struct { int type, fill, base, join, ends[2]; float w, h, mid, inset, scale; Path shape; } Cap; // 직접 만든 선 끝 모양. type이 1이면 화살촉
typedef struct { Brush *b; Line l; int unit, dash; M m; float miter; int align, ends[2], dcap; Cap *own[2]; } Pen;
static Brush *brush(int type) { Brush *b = alloc(sizeof *b); b->type = type; b->m = SAME; return b; }
static void *twin(const void *p, u32 n) { if (!p) return NULL; void *d = alloc(n); memcpy(d, p, n); return d; }
G GdipCreateSolidFill(u32 c, Brush **o) { (*o = brush(SOLID))->c = c; return OK; }
G GdipSetSolidFillColor(Brush *b, u32 c) { if (!b) return BAD_PARAM; b->c = c; return OK; }
G GdipGetSolidFillColor(Brush *b, u32 *c) { if (!b) return BAD_PARAM; *c = b->c; return OK; }
G GdipGetBrushType(Brush *b, int *t) { if (!b) return BAD_PARAM; *t = b->type; return OK; }
static const u8 HATCHES[53][8] = { // 여덟 칸짜리 무늬. 한 줄이 한 바이트이고 앞쪽 비트가 왼쪽이다
  {0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, {0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80}, {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01}, {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80},
  {0xff, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80}, {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81}, {0x08, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00}, {0x08, 0x00, 0x80, 0x00, 0x08, 0x00, 0x80, 0x00},
  {0x22, 0x00, 0x88, 0x00, 0x22, 0x00, 0x88, 0x00}, {0x22, 0x88, 0x22, 0x88, 0x22, 0x88, 0x22, 0x88}, {0x88, 0x77, 0x22, 0x77, 0x88, 0x77, 0x22, 0x77}, {0xa2, 0x55, 0xaa, 0x54, 0x2a, 0x55, 0xaa, 0x45},
  {0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55, 0xaa, 0x55}, {0x77, 0x88, 0xdd, 0x88, 0x77, 0x88, 0xdd, 0x88}, {0xdd, 0x77, 0xdd, 0x77, 0xdd, 0x77, 0xdd, 0x77}, {0xdd, 0xff, 0x77, 0xff, 0xdd, 0xff, 0x77, 0xff},
  {0xf7, 0xff, 0x7f, 0xff, 0xf7, 0xff, 0x7f, 0xff}, {0xf7, 0xff, 0xff, 0xff, 0x7f, 0xff, 0xff, 0xff}, {0x22, 0x11, 0x88, 0x44, 0x22, 0x11, 0x88, 0x44}, {0x22, 0x44, 0x88, 0x11, 0x22, 0x44, 0x88, 0x11},
  {0xcc, 0x66, 0x33, 0x99, 0xcc, 0x66, 0x33, 0x99}, {0xcc, 0x99, 0x33, 0x66, 0xcc, 0x99, 0x33, 0x66}, {0x1c, 0x0e, 0x07, 0x83, 0xc1, 0xe0, 0x70, 0x38}, {0x1c, 0x38, 0x70, 0xe0, 0xc1, 0x83, 0x07, 0x0e},
  {0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22, 0x22}, {0x00, 0x00, 0xff, 0x00, 0x00, 0x00, 0xff, 0x00}, {0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55}, {0x00, 0xff, 0x00, 0xff, 0x00, 0xff, 0x00, 0xff},
  {0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33, 0x33}, {0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00}, {0x88, 0x44, 0x22, 0x11, 0x00, 0x00, 0x00, 0x00}, {0x11, 0x22, 0x44, 0x88, 0x00, 0x00, 0x00, 0x00},
  {0x00, 0x00, 0xf0, 0x00, 0x00, 0x00, 0x0f, 0x00}, {0x20, 0x20, 0x20, 0x20, 0x02, 0x02, 0x02, 0x02}, {0x80, 0x08, 0x40, 0x02, 0x10, 0x01, 0x20, 0x04}, {0xb1, 0x30, 0x03, 0x1b, 0xd8, 0xc0, 0x0c, 0x8d},
  {0x81, 0x42, 0x24, 0x18, 0x81, 0x42, 0x24, 0x18}, {0x00, 0x18, 0x25, 0xc0, 0x00, 0x18, 0x25, 0xc0}, {0x01, 0x02, 0x04, 0x08, 0x18, 0x24, 0x42, 0x81}, {0xff, 0x80, 0x80, 0x80, 0xff, 0x08, 0x08, 0x08},
  {0x88, 0x54, 0x22, 0x45, 0x88, 0x14, 0x22, 0x51}, {0xaa, 0x55, 0xaa, 0x55, 0xf0, 0xf0, 0xf0, 0xf0}, {0x00, 0x10, 0x08, 0x10, 0x00, 0x01, 0x80, 0x01}, {0xaa, 0x00, 0x80, 0x00, 0x80, 0x00, 0x80, 0x00},
  {0x80, 0x00, 0x22, 0x00, 0x08, 0x00, 0x22, 0x00}, {0x03, 0x84, 0x48, 0x30, 0x0c, 0x02, 0x01, 0x01}, {0xff, 0x33, 0xff, 0xcc, 0xff, 0x33, 0xff, 0xcc}, {0x77, 0x98, 0xf8, 0xf8, 0x77, 0x89, 0x8f, 0x8f},
  {0xff, 0x88, 0x88, 0x88, 0xff, 0x88, 0x88, 0x88}, {0xcc, 0xcc, 0x33, 0x33, 0xcc, 0xcc, 0x33, 0x33}, {0xf0, 0xf0, 0xf0, 0xf0, 0x0f, 0x0f, 0x0f, 0x0f}, {0x82, 0x44, 0x28, 0x10, 0x28, 0x44, 0x82, 0x01},
  {0x10, 0x38, 0x7c, 0xfe, 0x7c, 0x38, 0x10, 0x00},
};
G GdipCreateHatchBrush(int s, u32 c, u32 d, Brush **o) { Brush *b = *o = brush(HATCH); b->style = s; b->c = c; b->d = d; return OK; }
G GdipGetHatchStyle(Brush *b, int *o) { if (!b) return BAD_PARAM; *o = b->style; return OK; }
G GdipGetHatchForegroundColor(Brush *b, u32 *o) { if (!b) return BAD_PARAM; *o = b->c; return OK; }
G GdipGetHatchBackgroundColor(Brush *b, u32 *o) { if (!b) return BAD_PARAM; *o = b->d; return OK; }
G GdipCreateLineBrush(const P *p, const P *q, u32 c, u32 d, int wrap, Brush **o) { Brush *b = *o = brush(LINEAR); b->a = *p; b->b = *q; b->c = c; b->d = d; b->wrap = wrap; b->rc = (R){MIN(p->x, q->x), MIN(p->y, q->y), abs_(q->x - p->x), abs_(q->y - p->y)}; return OK; }
G GdipCreateLineBrushI(const Pt *p, const Pt *q, u32 c, u32 d, int wrap, Brush **o) { P a = {p->x, p->y}, b = {q->x, q->y}; return GdipCreateLineBrush(&a, &b, c, d, wrap, o); }
G GdipCreateLineBrushFromRectWithAngle(const R *r, u32 c, u32 d, float deg, int scale, int wrap, Brush **o) {
  double a = deg * PI / 180, x = cos_(a), y = sin_(a), l = (abs_(r->w * x) + abs_(r->h * y)) / 2, cx = r->x + r->w / 2, cy = r->y + r->h / 2;
  if (!r->w || !r->h) return BAD_PARAM;
  P p = {cx - x * l, cy - y * l}, q = {cx + x * l, cy + y * l};
  GdipCreateLineBrush(&p, &q, c, d, wrap, o); (*o)->rc = *r;
  return OK;
}
G GdipCreateLineBrushFromRect(const R *r, u32 c, u32 d, int mode, int wrap, Brush **o) {
  if (mode < 2) return GdipCreateLineBrushFromRectWithAngle(r, c, d, mode * 90, 0, wrap, o);
  float a = atan_(r->w, r->h) * 180 / PI; // 대각선은 모서리에서 모서리까지
  return GdipCreateLineBrushFromRectWithAngle(r, c, d, mode == 2 ? a : 180 - a, 0, wrap, o);
}
static R real(const Rect *r) { return (R){r->l, r->t, r->r, r->b}; } // 정수 네모는 왼쪽, 위, 너비, 높이 순서다
G GdipCreateLineBrushFromRectI(const Rect *r, u32 c, u32 d, int mode, int wrap, Brush **o) { R f = real(r); return GdipCreateLineBrushFromRect(&f, c, d, mode, wrap, o); }
G GdipCreateLineBrushFromRectWithAngleI(const Rect *r, u32 c, u32 d, float a, int s, int wrap, Brush **o) { R f = real(r); return GdipCreateLineBrushFromRectWithAngle(&f, c, d, a, s, wrap, o); }
G GdipSetLineColors(Brush *b, u32 c, u32 d) { if (!b) return BAD_PARAM; b->c = c; b->d = d; return OK; }
G GdipGetLineColors(Brush *b, u32 *o) { if (!b) return BAD_PARAM; o[0] = b->c; o[1] = b->d; return OK; }
G GdipGetLineRect(Brush *b, R *o) { if (!b) return BAD_PARAM; *o = b->rc; return OK; }
static u32 set_mix(Brush *b, const u32 *c, const float *p, int n) { if (n < 2) return BAD_PARAM; release(b->mix); release(b->pos); b->mix = twin(c, 4 * n); b->pos = twin(p, 4 * n); b->nmix = n; return OK; }
G GdipSetLinePresetBlend(Brush *b, const u32 *c, const float *p, int n) { if (!b) return BAD_PARAM; return set_mix(b, c, p, n); }
G GdipSetPathGradientPresetBlend(Brush *b, const u32 *c, const float *p, int n) { if (!b) return BAD_PARAM; return set_mix(b, c, p, n); }
static u32 set_blend(Brush *b, const float *f, const float *p, int n) { if (n < 1) return BAD_PARAM; release(b->bf); release(b->bp); b->bf = twin(f, 4 * n); b->bp = twin(p, 4 * n); b->nb = n; return OK; }
G GdipSetLineBlend(Brush *b, const float *f, const float *p, int n) { if (!b) return BAD_PARAM; return set_blend(b, f, p, n); }
G GdipSetPathGradientBlend(Brush *b, const float *f, const float *p, int n) { if (!b) return BAD_PARAM; return set_blend(b, f, p, n); }
G GdipSetLineLinearBlend(Brush *b, float focus, float scale) { if (!b) return BAD_PARAM; float f[3] = {0, scale, 0}, p[3] = {0, focus, 1}; return set_blend(b, f, p, 3); }
static u32 bell(Brush *b, float focus, float scale) { float f[17], p[17]; for (int i = 0; i < 17; i++) { float t = p[i] = i / 16.0f, u = t < focus ? (focus ? t / focus : 1) : focus < 1 ? (1 - t) / (1 - focus) : 1; f[i] = scale * u * u * (3 - 2 * u); } return set_blend(b, f, p, 17); }
G GdipSetLineSigmaBlend(Brush *b, float focus, float scale) { if (!b) return BAD_PARAM; return bell(b, focus, scale); }
G GdipSetPathGradientSigmaBlend(Brush *b, float focus, float scale) { if (!b) return BAD_PARAM; return bell(b, focus, scale); }
G GdipSetPathGradientLinearBlend(Brush *b, float focus, float scale) { if (!b) return BAD_PARAM; return GdipSetLineLinearBlend(b, focus, scale); }
G GdipSetLineGammaCorrection(Brush *b, int on) { if (!b) return BAD_PARAM; return OK; }
G GdipSetPathGradientGammaCorrection(Brush *b, int on) { if (!b) return BAD_PARAM; return OK; }
G GdipSetLineWrapMode(Brush *b, int w) { if (!b) return BAD_PARAM; b->wrap = w; return OK; }
G GdipGetLineWrapMode(Brush *b, int *w) { if (!b) return BAD_PARAM; *w = b->wrap; return OK; }
G GdipSetPathGradientWrapMode(Brush *b, int w) { if (!b) return BAD_PARAM; b->wrap = w; return OK; }
HOLDS(LineTransform, Brush) HOLDS(PathGradientTransform, Brush) HOLDS(TextureTransform, Brush)
static u32 radial(Brush *b) {
  b->path = flatten(&b->path, &SAME); b->c = 0xff000000; b->nrim = 1; b->rim = alloc(4); b->rim[0] = 0xffffffff;
  P lo = {1e9, 1e9}, hi = {-1e9, -1e9};
  for (int i = 0; i < b->path.n; i++) { P p = b->path.v[i]; b->mid.x += p.x / b->path.n; b->mid.y += p.y / b->path.n; lo.x = MIN(lo.x, p.x); lo.y = MIN(lo.y, p.y); hi.x = MAX(hi.x, p.x); hi.y = MAX(hi.y, p.y); }
  b->rc = (R){lo.x, lo.y, hi.x - lo.x, hi.y - lo.y};
  return OK;
}
G GdipCreatePathGradientFromPath(const Path *p, Brush **o) { if (!p) return BAD_PARAM; if (!p || p->n < 2) return NO_MEM; Path *c; Brush *b = *o = brush(RADIAL); GdipClonePath(p, &c); b->path = *c; release(c); b->wrap = 4; return radial(b); }
G GdipCreatePathGradient(const P *v, int n, int wrap, Brush **o) { if (n < 2) return NO_MEM; Brush *b = *o = brush(RADIAL); b->wrap = wrap; GdipAddPathPolygon(&b->path, v, n); return radial(b); }
G GdipCreatePathGradientI(const Pt *v, int n, int wrap, Brush **o) { P *p = points(v, n); u32 e = GdipCreatePathGradient(p, n, wrap, o); release(p); return e; }
G GdipSetPathGradientCenterColor(Brush *b, u32 c) { if (!b) return BAD_PARAM; b->c = c; return OK; }
G GdipGetPathGradientCenterColor(Brush *b, u32 *c) { if (!b) return BAD_PARAM; *c = b->c; return OK; }
G GdipSetPathGradientCenterPoint(Brush *b, const P *p) { if (!b) return BAD_PARAM; b->mid = *p; return OK; }
G GdipSetPathGradientCenterPointI(Brush *b, const Pt *p) { if (!b) return BAD_PARAM; b->mid = (P){p->x, p->y}; return OK; }
G GdipGetPathGradientCenterPoint(Brush *b, P *p) { if (!b) return BAD_PARAM; *p = b->mid; return OK; }
G GdipGetPathGradientPointCount(Brush *b, int *n) { if (!b) return BAD_PARAM; *n = b->path.n; return OK; }
G GdipGetPathGradientRect(Brush *b, R *o) { if (!b) return BAD_PARAM; *o = b->rc; return OK; }
G GdipSetPathGradientSurroundColorsWithCount(Brush *b, const u32 *c, int *n) { if (!b) return BAD_PARAM; if (*n < 1) return BAD_PARAM; release(b->rim); b->rim = twin(c, 4 * *n); b->nrim = *n; return OK; }
G GdipGetPathGradientSurroundColorCount(Brush *b, int *n) { if (!b) return BAD_PARAM; *n = b->path.n; return OK; }
G GdipSetPathGradientFocusScales(Brush *b, float x, float y) { if (!b) return BAD_PARAM; return OK; }
G GdipCloneBitmapArea(float, float, float, float, u32, Img *, Img **);
G GdipCreateTexture2(Img *p, int wrap, float x, float y, float w, float h, Brush **o) { if (!p) return BAD_PARAM; Img *c; u32 e = GdipCloneBitmapArea(x, y, w, h, FARGB, p, &c); if (e) return e; Brush *b = *o = brush(TEXTURE); b->img = c; b->wrap = wrap; return OK; }
G GdipCreateTexture(Img *p, int wrap, Brush **o) { if (!p) return BAD_PARAM; return GdipCreateTexture2(p, wrap, 0, 0, p->w, p->h, o); }
G GdipCreateTexture2I(Img *p, int wrap, int x, int y, int w, int h, Brush **o) { if (!p) return BAD_PARAM; return GdipCreateTexture2(p, wrap, x, y, w, h, o); }
G GdipCreateTextureIA(Img *p, void *a, float x, float y, float w, float h, Brush **o) { if (!p) return BAD_PARAM; return GdipCreateTexture2(p, 0, x, y, w, h, o); }
G GdipCreateTextureIAI(Img *p, void *a, int x, int y, int w, int h, Brush **o) { if (!p) return BAD_PARAM; return GdipCreateTexture2(p, 0, x, y, w, h, o); }
G GdipSetTextureWrapMode(Brush *b, int w) { if (!b) return BAD_PARAM; b->wrap = w; return OK; }
G GdipCloneImage(Img *, Img **);
G GdipCloneBrush(const Brush *s, Brush **o) { if (!s) return BAD_PARAM;
  Brush *b = *o = twin(s, sizeof *s); Path *p;
  b->mix = twin(s->mix, 4 * s->nmix); b->pos = twin(s->pos, 4 * s->nmix); b->rim = twin(s->rim, 4 * s->nrim); b->bf = twin(s->bf, 4 * s->nb); b->bp = twin(s->bp, 4 * s->nb);
  if (s->type == RADIAL) { GdipClonePath(&s->path, &p); b->path = *p; release(p); }
  if (s->img) GdipCloneImage(s->img, &b->img);
  return OK;
}
G GdipDeleteBrush(Brush *b) { if (!b) return BAD_PARAM; if (!b) return BAD_PARAM; release(b->mix); release(b->pos); release(b->rim); release(b->bf); release(b->bp); path_free(&b->path); if (b->img) img_free(b->img); release(b); return OK; }

G GdipCreatePen2(const Brush *b, float w, int unit, Pen **o) { if (!b) return BAD_PARAM; Pen *p = *o = alloc(sizeof *p); GdipCloneBrush(b, &p->b); p->l.w = w; p->unit = unit; p->m = SAME; p->miter = 10; return OK; }
G GdipCreatePen1(u32 c, float w, int unit, Pen **o) { Brush b = {SOLID, c}; b.m = SAME; return GdipCreatePen2(&b, w, unit, o); }
static Cap *cap_twin(const Cap *c) { if (!c) return NULL; Cap *d = twin(c, sizeof *c); Path *p; GdipClonePath(&c->shape, &p); d->shape = *p; release(p); return d; }
static void cap_free(Cap *c) { if (c) { path_free(&c->shape); release(c); } }
G GdipClonePen(const Pen *s, Pen **o) { if (!s) return BAD_PARAM; Pen *p = *o = twin(s, sizeof *s); p->own[0] = cap_twin(s->own[0]); p->own[1] = cap_twin(s->own[1]); return GdipCloneBrush(s->b, &p->b); }
G GdipDeletePen(Pen *p) { if (!p) return BAD_PARAM; if (!p) return BAD_PARAM; GdipDeleteBrush(p->b); cap_free(p->own[0]); cap_free(p->own[1]); release(p); return OK; }
G GdipSetPenWidth(Pen *p, float w) { if (!p) return BAD_PARAM; p->l.w = w; return OK; }
G GdipGetPenWidth(Pen *p, float *w) { if (!p) return BAD_PARAM; *w = p->l.w; return OK; }
G GdipSetPenUnit(Pen *p, int u) { if (!p) return BAD_PARAM; p->unit = u; return OK; }
G GdipSetPenColor(Pen *p, u32 c) { if (!p) return BAD_PARAM; p->b->type = SOLID; p->b->c = c; return OK; }
G GdipGetPenColor(Pen *p, u32 *c) { if (!p) return BAD_PARAM; *c = p->b->c; return OK; }
G GdipSetPenBrushFill(Pen *p, const Brush *b) { if (!p) return BAD_PARAM; Brush *c; GdipCloneBrush(b, &c); GdipDeleteBrush(p->b); p->b = c; return OK; }
G GdipGetPenBrushFill(Pen *p, Brush **o) { if (!p) return BAD_PARAM; return GdipCloneBrush(p->b, o); }
G GdipGetPenFillType(Pen *p, int *o) { if (!p) return BAD_PARAM; *o = p->b->type; return OK; }
static int cap_(int c) { c &= 15; return c > 2 ? 0 : c; } // 화살촉 같은 끝 모양은 anchor가 따로 그린다
G GdipSetPenStartCap(Pen *p, int c) { if (!p) return BAD_PARAM; p->l.from = cap_(c); p->ends[0] = c; return OK; }
G GdipSetPenEndCap(Pen *p, int c) { if (!p) return BAD_PARAM; p->l.to = cap_(c); p->ends[1] = c; return OK; }
G GdipSetPenLineCap197819(Pen *p, int a, int b, int c) { if (!p) return BAD_PARAM; p->l.from = cap_(a); p->l.to = cap_(b); p->ends[0] = a; p->ends[1] = b; p->dcap = c; return OK; }
G GdipSetPenDashCap197819(Pen *p, int c) { if (!p) return BAD_PARAM; p->dcap = c; return OK; }
G GdipSetPenLineJoin(Pen *p, int j) { if (!p) return BAD_PARAM; p->l.join = j; return OK; }
G GdipGetPenLineJoin(Pen *p, int *j) { if (!p) return BAD_PARAM; *j = p->l.join; return OK; }
G GdipSetPenMiterLimit(Pen *p, float m) { if (!p) return BAD_PARAM; p->miter = m; return OK; }
G GdipSetPenMode(Pen *p, int a) { if (!p) return BAD_PARAM; p->align = a; return OK; }
G GdipGetPenMode(Pen *p, int *a) { if (!p) return BAD_PARAM; *a = p->align; return OK; }
G GdipSetPenDashStyle(Pen *p, int s) { if (!p) return BAD_PARAM; static const float D[5][6] = {{0}, {3, 1}, {1, 1}, {3, 1, 1, 1}, {3, 1, 1, 1, 1, 1}}; static const u8 N[] = {0, 2, 2, 4, 6}; p->dash = s; if (s < 5) { memcpy(p->l.dashes, D[s], 24); p->l.ndash = N[s]; } return OK; }
G GdipGetPenDashStyle(Pen *p, int *s) { if (!p) return BAD_PARAM; *s = p->dash; return OK; }
G GdipSetPenDashArray(Pen *p, const float *d, int n) { if (!p) return BAD_PARAM; if (n < 1) return BAD_PARAM; n = MIN(n, 16); memcpy(p->l.dashes, d, 4 * n); p->l.ndash = n; p->dash = 5; return OK; }
G GdipSetPenDashOffset(Pen *p, float o) { if (!p) return BAD_PARAM; p->l.off = o; return OK; }
HOLDS(PenTransform, Pen)

// ---- 영역: 모두 칠하는 "끝없는" 영역이거나, gdi32의 네모 모음 ----

typedef struct { int all; u32 h; } Reg;
#define FAR 0x400000
static u32 far_rgn(void) { return CreateRectRgn(-FAR, -FAR, FAR, FAR); }
static Rect whole(float x, float y, float w, float h) { return (Rect){ceil_(x - 0.5), ceil_(y - 0.5), ceil_(x + w - 0.5), ceil_(y + h - 0.5)}; }
static void stack(void *a, int y, int l, int r, const u16 *c) { u32 *h = a; for (int x = l; x < r; x++) if (c[x - l]) { int e = x; while (e < r && c[e - l]) e++; u32 q = CreateRectRgn(x, y, e, y + 1); CombineRgn(*h, *h, q, 2); DeleteObject(q); x = e; } }
static u32 path_rgn(const Path *p, const M *m) { Path f = flatten(p, m); u32 h = CreateRectRgn(0, 0, 0, 0); raster(&f, p->fill, 0, (Rect){-4000, -4000, 8000, 8000}, stack, &h); path_free(&f); return h; }
/** GDI+의 합치기 번호: 0 바꿈, 1 겹친 곳, 2 합침, 3 한쪽만, 4 뺌, 5 거꾸로 뺌 */
static void join(Reg *r, u32 h, int mode) {
  static const u8 GDI[] = {5, 1, 2, 3, 4};
  if (!r->h) r->h = far_rgn();
  if (mode == 5) { CombineRgn(r->h, h, r->h, 4); } else CombineRgn(r->h, r->h, h, mode ? GDI[mode] : 5);
  if (!mode) CombineRgn(r->h, h, 0, 5);
  r->all = 0;
  DeleteObject(h);
}
static Reg *reg(u32 h) { Reg *r = alloc(sizeof *r); r->h = h; r->all = !h; return r; }
static u32 reg_copy(const Reg *r) { if (!r->h) return far_rgn(); u32 h = CreateRectRgn(0, 0, 0, 0); CombineRgn(h, r->h, 0, 5); return h; }
G GdipCreateRegion(Reg **o) { *o = reg(0); return OK; }
G GdipCreateRegionRect(const R *r, Reg **o) { Rect q = whole(r->x, r->y, r->w, r->h); *o = reg(CreateRectRgnIndirect(&q)); return OK; }
G GdipCreateRegionRectI(const Rect *r, Reg **o) { *o = reg(CreateRectRgn(r->l, r->t, r->l + r->r, r->t + r->b)); return OK; }
G GdipCreateRegionPath(const Path *p, Reg **o) { if (!p) return BAD_PARAM; *o = reg(path_rgn(p, &SAME)); return OK; }
G GdipCreateRegionHrgn(u32 h, Reg **o) { Reg s = {0, h}; *o = reg(reg_copy(&s)); return OK; }
G GdipCloneRegion(const Reg *r, Reg **o) { if (!r) return BAD_PARAM; *o = reg(r->h ? reg_copy(r) : 0); return OK; }
G GdipDeleteRegion(Reg *r) { if (!r) return BAD_PARAM; if (!r) return BAD_PARAM; if (r->h) DeleteObject(r->h); release(r); return OK; }
G GdipSetInfinite(Reg *r) { if (!r) return BAD_PARAM; if (r->h) DeleteObject(r->h); r->h = 0; r->all = 1; return OK; }
G GdipSetEmpty(Reg *r) { if (!r) return BAD_PARAM; join(r, CreateRectRgn(0, 0, 0, 0), 0); return OK; }
G GdipCombineRegionRect(Reg *r, const R *b, int k) { if (!r) return BAD_PARAM; Rect q = whole(b->x, b->y, b->w, b->h); join(r, CreateRectRgnIndirect(&q), k); return OK; }
G GdipCombineRegionRectI(Reg *r, const Rect *b, int k) { if (!r) return BAD_PARAM; join(r, CreateRectRgn(b->l, b->t, b->l + b->r, b->t + b->b), k); return OK; }
G GdipCombineRegionRegion(Reg *r, const Reg *b, int k) { if (!r) return BAD_PARAM; join(r, reg_copy(b), k); return OK; }
G GdipCombineRegionPath(Reg *r, const Path *p, int k) { if (!r) return BAD_PARAM; join(r, path_rgn(p, &SAME), k); return OK; }
G GdipTranslateRegion(Reg *r, float x, float y) { if (!r) return BAD_PARAM; if (r->h) OffsetRgn(r->h, near(x), near(y)); return OK; }
G GdipTranslateRegionI(Reg *r, int x, int y) { if (!r) return BAD_PARAM; if (r->h) OffsetRgn(r->h, x, y); return OK; }
G GdipGetRegionHRgn(Reg *r, void *g, uptr *o) { if (!r) return BAD_PARAM; *o = r->h ? reg_copy(r) : 0; return OK; }
G GdipIsInfiniteRegion(Reg *r, void *g, int *o) { if (!r) return BAD_PARAM; *o = !r->h; return OK; }
G GdipIsEmptyRegion(Reg *r, void *g, int *o) { if (!r) return BAD_PARAM; Rect b; *o = r->h && GetRgnBox(r->h, &b) == 1; return OK; }
G GdipGetRegionBoundsI(Reg *r, void *g, Rect *o) { if (!r) return BAD_PARAM; Rect b = {-FAR, -FAR, FAR, FAR}; if (r->h) GetRgnBox(r->h, &b); *o = (Rect){b.l, b.t, b.r - b.l, b.b - b.t}; return OK; }
G GdipGetRegionBounds(Reg *r, void *g, R *o) { if (!r) return BAD_PARAM; Rect b; GdipGetRegionBoundsI(r, g, &b); *o = real(&b); return OK; }
G GdipIsVisibleRegionPointI(Reg *r, int x, int y, void *g, int *o) { if (!r) return BAD_PARAM; *o = !r->h || PtInRegion(r->h, x, y); return OK; }
G GdipIsVisibleRegionPoint(Reg *r, float x, float y, void *g, int *o) { if (!r) return BAD_PARAM; return GdipIsVisibleRegionPointI(r, near(x), near(y), g, o); }

// ---- 그리는 곳 ----

typedef struct Gr { int type; u32 dc, wnd; Img *img; M m; Reg clip; int smooth, offset, interp, copy, quality, hint, unit; float scale; u32 mem, bmp, old; u32 *bits; struct Gr *saved; u32 mark; int ox, oy; } Gr;
typedef struct { Img *img; u32 *px; Rect box; u32 dc, bmp, old; int ok; } Work; // px가 있으면 창에서 떠 온 점들
static Gr *gr_new(u32 dc, Img *p) { Gr *g = alloc(sizeof *g); g->dc = dc; g->img = p; g->m = SAME; g->scale = 1; g->unit = 1; g->interp = 3; g->smooth = 3; return g; }
G GdipCreateFromHDC(u32 dc, Gr **o) { if (!dc) return NO_MEM; *o = gr_new(dc, NULL); return OK; }
G GdipCreateFromHDC2(u32 dc, u32 dev, Gr **o) { return GdipCreateFromHDC(dc, o); }
G GdipCreateFromHWND(u32 h, Gr **o) { *o = gr_new(GetDC(h), NULL); (*o)->wnd = h; (*o)->type = 1; return OK; }
G GdipCreateFromHWNDICM(u32 h, Gr **o) { return GdipCreateFromHWND(h, o); }
G GdipGetImageGraphicsContext(Img *p, Gr **o) { if (!p) return BAD_PARAM; if (!p || bits_of(p->fmt) <= 8) return NO_MEM; *o = gr_new(0, p); return OK; }
G GdipDeleteGraphics(Gr *g) { if (!g) return BAD_PARAM; if (!g) return BAD_PARAM; if (g->type == 1) ReleaseDC(g->wnd, g->dc); if (g->clip.h) DeleteObject(g->clip.h); while (g->saved) { Gr *s = g->saved; g->saved = s->saved; if (s->clip.h) DeleteObject(s->clip.h); release(s); } release(g); return OK; }
static M place(const Gr *g) { // 페이지 단위까지 합친 자리 바꿈
  static const float U[] = {1, 1, 1, 96 / 72.0f, 96, 96 / 300.0f, 96 / 25.4f};
  float k = g->scale * (g->unit < 7 ? U[g->unit] : 1); M s = {{k, 0, 0, k, 0, 0}};
  return k == 1 ? g->m : then(&g->m, &s);
}
/** box(그리는 곳의 점 단위) 안을 칠할 준비를 한다 */
static int open_(const Gr *g, Rect box, Work *w) {
  memset(w, 0, sizeof *w);
  if (g->img) { Rect all = {0, 0, g->img->w, g->img->h}; w->img = g->img; return cross(&w->box, &box, &all); }
  Rect c; Pt v[2] = {{box.l, box.t}, {box.r, box.b}};
  if (GetClipBox(g->dc, &c) <= 1) return 0;
  LPtoDP(g->dc, (Pt *)&c, 2); LPtoDP(g->dc, v, 2);
  Rect q = {v[0].x, v[0].y, v[1].x, v[1].y};
  if (!cross(&w->box, &q, &c)) return 0;
  // 이제부터는 점 단위(box의 원점)로 센다
  w->box = (Rect){w->box.l - v[0].x + box.l, w->box.t - v[0].y + box.t, w->box.r - v[0].x + box.l, w->box.b - v[0].y + box.t};
  int cw = w->box.r - w->box.l, ch = w->box.b - w->box.t, info[10] = {40, cw, -ch, 1 | 32 << 16};
  w->dc = CreateCompatibleDC(g->dc); w->bmp = CreateDIBSection(0, info, 0, (void **)&w->px, NULL, 0);
  if (!w->bmp) { DeleteDC(w->dc); return 0; }
  w->old = SelectObject(w->dc, w->bmp);
  BitBlt(w->dc, 0, 0, cw, ch, g->dc, w->box.l, w->box.t, 0xcc0020);
  return 1;
}
static void close_(const Gr *g, Work *w) {
  if (g->img) return;
  BitBlt(g->dc, w->box.l, w->box.t, w->box.r - w->box.l, w->box.b - w->box.t, w->dc, 0, 0, 0xcc0020);
  SelectObject(w->dc, w->old); DeleteDC(w->dc); DeleteObject(w->bmp);
}
static u32 over(u32 d, u32 s, u32 a, int copy) { // a: 0~256의 덮임. 곱하지 않은 색끼리 겹친다
  u32 sa = (s >> 24) * a >> 8, da = d >> 24;
  if (copy && a == 256) return s;
  if (sa == 255) return s;
  if (!sa) return d;
  u32 back = da * (255 - sa) / 255, oa = sa + back, o = oa << 24;
  if (!oa) return 0;
  for (int i = 0; i < 24; i += 8) o |= ((s >> i & 255) * sa + (d >> i & 255) * back + oa / 2) / oa << i;
  return o;
}
static void dab(const Gr *g, const Work *w, int x, int y, u32 c, u32 a) {
  if (w->px) { u32 *p = w->px + (y - w->box.t) * (w->box.r - w->box.l) + x - w->box.l; *p = over(*p | 0xff000000, c, a, 0); return; }
  Img *p = w->img; u8 *row = p->px + y * p->stride;
  px_write(row, x, p->fmt, over(px_read(row, x, p->fmt, p->pal), c, a, g->copy), p->pal, p->npal);
}
static u32 blend(u32 a, u32 b, float t) { u32 o = 0, k = t <= 0 ? 0 : t >= 1 ? 256 : (u32)(t * 256 + 0.5f); for (int i = 0; i < 32; i += 8) o |= ((a >> i & 255) * (256 - k) + (b >> i & 255) * k + 128) >> 8 << i; return o; }
static float curve(const Brush *b, float t) { if (!b->nb) return t; if (b->nb == 1) return b->bf[0] * t; for (int i = 1; i < b->nb; i++) if (t <= b->bp[i] || i == b->nb - 1) { float d = b->bp[i] - b->bp[i - 1]; return d <= 0 ? b->bf[i] : b->bf[i - 1] + (b->bf[i] - b->bf[i - 1]) * (t - b->bp[i - 1]) / d; } return t; }
static u32 ramp(const Brush *b, u32 c, u32 d, float t) {
  if (b->nmix) { for (int i = 1; i < b->nmix; i++) if (t <= b->pos[i] || i == b->nmix - 1) { float w = b->pos[i] - b->pos[i - 1]; return blend(b->mix[i - 1], b->mix[i], w <= 0 ? 1 : (t - b->pos[i - 1]) / w); } }
  return blend(c, d, curve(b, t));
}
typedef struct { const Gr *g; Work *w; const Brush *b; M inv; u32 plain; } Ink;
static int fold(int v, int n, int flip) { int k = v / n; if (v % n < 0) k--; v -= k * n; return flip && k & 1 ? n - 1 - v : v; }
static u32 ink_at(const Ink *k, int x, int y) {
  const Brush *b = k->b;
  if (b->type == HATCH) { int on = HATCHES[(u32)b->style < 53 ? b->style : 0][y & 7] >> (7 - (x & 7)) & 1; return on ? b->c : b->d; }
  P p = at(&k->inv, x + 0.0f, y + 0.0f);
  if (b->type == LINEAR) {
    float dx = b->b.x - b->a.x, dy = b->b.y - b->a.y, l = dx * dx + dy * dy, t = l ? ((p.x - b->a.x) * dx + (p.y - b->a.y) * dy) / l : 0;
    int n = floor_(t);
    if (b->wrap == 4) t = t < 0 ? 0 : t > 1 ? 1 : t; else { t -= n; if (b->wrap && n & 1) t = 1 - t; }
    return ramp(b, b->c, b->d, t);
  }
  if (b->type == TEXTURE) { int u = floor_(p.x + 0.5f), v = floor_(p.y + 0.5f); if (b->wrap == 4 && ((u32)u >= b->img->w || (u32)v >= b->img->h)) return 0; return img_get(b->img, fold(u, b->img->w, b->wrap & 1), fold(v, b->img->h, b->wrap & 2)); }
  // 가운데에서 나를 지나 가장자리까지 가는 길에서 내가 어디쯤인가
  float dx = p.x - b->mid.x, dy = p.y - b->mid.y, best = -1, side = 0; int hit = 0; const Path *q = &b->path;
  if (dx == 0 && dy == 0) return b->nmix ? b->mix[b->nmix - 1] : b->c;
  for (int i = 0; i < q->n; i++) {
    P a = q->v[i], c = q->v[(i + 1) % q->n]; float ex = c.x - a.x, ey = c.y - a.y, d = dx * ey - dy * ex;
    if (d == 0) continue;
    float t = ((a.x - b->mid.x) * ey - (a.y - b->mid.y) * ex) / d, s = ((a.x - b->mid.x) * dy - (a.y - b->mid.y) * dx) / d;
    if (t > 0 && s >= -0.001f && s <= 1.001f && t > best) { best = t; hit = i; side = s; }
  }
  if (best < 1) return 0; // 길 밖
  u32 rim = b->nrim == 1 ? b->rim[0] : blend(b->rim[MIN(hit, b->nrim - 1)], b->rim[hit + 1 < q->n ? MIN(hit + 1, b->nrim - 1) : 0], side);
  return ramp(b, rim, b->c, 1 - 1 / best);
}
static void ink_span(void *arg, int y, int l, int r, const u16 *c) {
  const Ink *k = arg; const Reg *z = &k->g->clip; const Rgn *g = z->h ? ZhRgn(z->h) : NULL; Rect all = {l, y, r, y + 1};
  for (int i = 0; i < (g ? g->n : 1); i++) {
    Rect q = all;
    if (g && !cross(&q, &all, &g->r[i])) continue;
    // 창 배경처럼 넓은 칠이 느리지 않게, 한 줄이 한 색이거나 그림을 그대로 옮기는 흔한 때는 점마다 자리를 계산하지 않는다
    const Brush *b = k->b; int same = b->type == SOLID, keep = 0, u = 0, v = 0; u32 one = b->c;
    if (b->type == LINEAR && (b->b.x - b->a.x) * k->inv.m[0] + (b->b.y - b->a.y) * k->inv.m[1] == 0) same = 1, one = ink_at(k, q.l, y);
    if (b->type == TEXTURE && b->wrap == 0 && k->inv.m[0] == 1 && k->inv.m[1] == 0) { P p = at(&k->inv, q.l, y); keep = 1; u = fold(floor_(p.x + 0.5f), b->img->w, 0); v = fold(floor_(p.y + 0.5f), b->img->h, 0); }
    if (same || keep) {
      u32 *to = k->w->px ? k->w->px + (y - k->w->box.t) * (k->w->box.r - k->w->box.l) - k->w->box.l : NULL;
      for (int x = q.l; x < q.r; x++) {
        if (keep) { one = c[x - l] ? img_get(b->img, u, v) : 0; if (++u == b->img->w) u = 0; }
        if (to && c[x - l] >= 256 && one >> 24 == 255) to[x] = one; else if (c[x - l]) dab(k->g, k->w, x, y, one, MIN(c[x - l], 256));
      }
      continue;
    }
    for (int x = q.l; x < q.r; x++) if (c[x - l]) dab(k->g, k->w, x, y, k->b->type == SOLID ? k->b->c : ink_at(k, x, y), MIN(c[x - l], 256));
  }
}
/** 이미 점 단위로 바뀐 길을 칠한다 */
static u32 paint(Gr *g, const Path *f, int winding, const Brush *b, const M *m, int smooth) {
  if (!f->n) return OK;
  P lo = f->v[0], hi = lo;
  for (int i = 1; i < f->n; i++) { P p = f->v[i]; lo.x = MIN(lo.x, p.x); lo.y = MIN(lo.y, p.y); hi.x = MAX(hi.x, p.x); hi.y = MAX(hi.y, p.y); }
  if (lo.x > 30000 || lo.y > 30000 || hi.x < -30000 || hi.y < -30000) return OK;
  Rect box = {floor_(MAX(lo.x, -30000)), floor_(MAX(lo.y, -30000)), ceil_(MIN(hi.x, 30000)) + 1, ceil_(MIN(hi.y, 30000)) + 1};
  Work w; Ink k = {g, &w, b};
  if (g->clip.h) { Rect c; GetRgnBox(g->clip.h, &c); if (!cross(&box, &box, &c)) return OK; }
  if (b->type != SOLID) { M t = then(&b->m, m); if (!back(&t, &k.inv)) return OK; }
  if (!open_(g, box, &w)) return OK;
  raster(f, winding, smooth, w.box, ink_span, &k);
  close_(g, &w);
  return OK;
}
static int is_smooth(const Gr *g) { return g->smooth == 2 || g->smooth >= 4; }
static M device(const Gr *g, int fill) { // 점의 가운데를 정수로 보는 기본 방식에서는 반 점을 옮겨야 칸이 맞는다
  M m = place(g); int whole_ = m.m[1] == 0 && m.m[2] == 0;
  if (g->offset != 2 && g->offset != 4 && !(fill && whole_)) { m.m[4] += 0.5f; m.m[5] += 0.5f; }
  return m;
}
static u32 fill_path(Gr *g, const Brush *b, const Path *p, int fill) {
  if (!g || !b || !p) return BAD_PARAM;
  if (g->mem) return BUSY;
  M m = place(g), d = m; int curved = 0;
  for (int i = 0; i < p->n; i++) curved |= (p->t[i] & 7) == 3;
  if (curved || p->n > 5) d = device(g, 0); else d = device(g, 1);
  Path f = flatten(p, &d);
  u32 e = paint(g, &f, fill, b, &m, is_smooth(g));
  path_free(&f);
  return e;
}
/** 선 끝 하나의 모양을 out에 넣고, 선을 얼마나 줄여야 하는지 돌려준다. (x, y)는 끝점, (ux, uy)는 바깥쪽 */
static float anchor(int kind, const Cap *c, float w, P e, float ux, float uy, Path *out) {
  P q[4]; int n = 0; float cut = 0;
#define TIP(back, side) (P){e.x - ux * (back) - uy * (side), e.y - uy * (back) + ux * (side)}
  if (kind == 0x14) { q[0] = TIP(0, 0); q[1] = TIP(2 * w, 1.1547f * w); q[2] = TIP(2 * w, -1.1547f * w); n = 3; cut = 1.8f * w; }
  else if (kind == 0x11) { float r = w * 0.7071f; q[0] = TIP(-r, r); q[1] = TIP(r, r); q[2] = TIP(r, -r); q[3] = TIP(-r, -r); n = 4; }
  else if (kind == 0x13) { q[0] = TIP(-w, 0); q[1] = TIP(0, w); q[2] = TIP(w, 0); q[3] = TIP(0, -w); n = 4; }
  else if (kind == 0x12) dot(out, e, w);
  else if (kind == 0xff && c && c->type) {
    float k = w * c->scale, h = c->h * k, r = c->w * k / 2, in = c->mid * k;
    if (c->fill) { q[0] = TIP(0, 0); q[1] = TIP(h, r); q[2] = TIP(h - in, 0); q[3] = TIP(h, -r); n = 4; cut = h - in - 0.5f; piece(out, (P[]){q[0], q[1], q[2]}, 3); q[1] = q[2]; q[2] = q[3]; n = 3; }
    else { bar(out, TIP(0, 0), TIP(h, r), w / 2, 0, 0); bar(out, TIP(0, 0), TIP(h, -r), w / 2, 0, 0); }
  } else if (kind == 0xff && c) { // 모양은 끝점이 원점이고 +y가 바깥쪽이라고 보고 그려 둔 것
    float k = w * c->scale; M m = {{-uy * k, ux * k, ux * k, uy * k, e.x, e.y}}; Path f = flatten(&c->shape, &m); Line l = {w, 0, 0, c->join};
    if (c->fill) { for (int i = 0; i < f.n;) { int j = i + 1; while (j < f.n && f.t[j] & 7) j++; piece(out, f.v + i, j - i); i = j; } } else { Path o = widen(&f, &l, 1); for (int i = 0; i < o.n; i++) path_add(out, o.v[i].x, o.v[i].y, o.t[i]); path_free(&o); }
    path_free(&f); cut = c->inset * k;
  }
  if (n) piece(out, q, n);
  return cut;
}
/** 열린 도형마다 두 끝에 모양을 붙이고, 뾰족한 끝이 뭉개지지 않게 선을 줄인다 */
static void anchors(const Pen *p, const Line *l, Path *f, Path *out) {
  for (int i = 0; i < f->n;) {
    int k = i; while (k + 1 < f->n && f->t[k + 1] & 7) k++;
    if (k > i && !(f->t[k] & 0x80)) for (int s = 0; s < 2; s++) if (p->ends[s] > 15) {
      int a = s ? k : i, step = s ? -1 : 1, b = a + step; P e = f->v[a]; float dx, dy, d;
      for (;; b += step) { dx = e.x - f->v[b].x; dy = e.y - f->v[b].y; d = sqrt_(dx * dx + dy * dy); if (d >= 2 * l->w || b == (s ? i : k)) break; }
      if (d <= 0) continue;
      float cut = anchor(p->ends[s], p->own[s], l->w, e, dx / d, dy / d, out); if (cut > d) cut = d;
      if (cut > 0) for (; a != b; a += step) f->v[a] = (P){e.x - dx / d * cut, e.y - dy / d * cut};
    }
    i = k + 1;
  }
}
static u32 draw_path(Gr *g, const Pen *p, const Path *s) {
  if (!g || !p || !s) return BAD_PARAM;
  if (g->mem) return BUSY;
  M m = place(g), d = device(g, 0); Line l = p->l; Path f = flatten(s, &d);
  if (p->unit != 2) { float k = sqrt_(abs_(m.m[0] * m.m[3] - m.m[1] * m.m[2])); l.w *= k; } // 펜 굵기도 함께 커진다
  if (l.w < 1) l.w = 1;
  Path tip = {0}; if (p->ends[0] > 15 || p->ends[1] > 15) anchors(p, &l, &f, &tip);
  Path w = widen(&f, &l, is_smooth(g));
  for (int i = 0; i < tip.n; i++) path_add(&w, tip.v[i].x, tip.v[i].y, tip.t[i]);
  path_free(&tip);
  u32 e = paint(g, &w, 1, p->b, &m, is_smooth(g));
  path_free(&f); path_free(&w);
  return e;
}
#define SHAPE(add) Path t = {0}; add; 
#define DRAW(name, args, iargs, add) \
  G GdipDraw##name(Gr *g, const Pen *p, ARGS_##args(float)) { SHAPE(add) u32 e = draw_path(g, p, &t); path_free(&t); return e; } \
  G GdipDraw##name##I(Gr *g, const Pen *p, ARGS_##args(int)) { SHAPE(add) u32 e = draw_path(g, p, &t); path_free(&t); return e; }
#define FILL(name, args, iargs, add) \
  G GdipFill##name(Gr *g, const Brush *p, ARGS_##args(float)) { SHAPE(add) u32 e = fill_path(g, p, &t, 0); path_free(&t); return e; } \
  G GdipFill##name##I(Gr *g, const Brush *p, ARGS_##args(int)) { SHAPE(add) u32 e = fill_path(g, p, &t, 0); path_free(&t); return e; }
#define ARGS_4(T) T x, T y, T w, T h
#define ARGS_6(T) T x, T y, T w, T h, float a, float s
#define ARGS_8(T) T x, T y, T w, T h, T a, T b, T c, T d
DRAW(Line, 4, , GdipAddPathLine(&t, x, y, w, h)) DRAW(Rectangle, 4, , path_rect(&t, x, y, w, h)) DRAW(Ellipse, 4, , GdipAddPathEllipse(&t, x, y, w, h))
DRAW(Arc, 6, , path_arc(&t, x, y, w, h, a, s)) DRAW(Pie, 6, , GdipAddPathPie(&t, x, y, w, h, a, s)) DRAW(Bezier, 8, , GdipAddPathBezier(&t, x, y, w, h, a, b, c, d))
FILL(Rectangle, 4, , path_rect(&t, x, y, w, h)) FILL(Ellipse, 4, , GdipAddPathEllipse(&t, x, y, w, h)) FILL(Pie, 6, , GdipAddPathPie(&t, x, y, w, h, a, s))
G GdipDrawPath(Gr *g, const Pen *p, const Path *s) { if (!g) return BAD_PARAM; return draw_path(g, p, s); }
G GdipFillPath(Gr *g, const Brush *b, const Path *s) { if (!g) return BAD_PARAM; return s ? fill_path(g, b, s, s->fill) : BAD_PARAM; }
#define MANY(name, T, own, add, run) \
  G Gdip##name(Gr *g, const T *p, const P *v, int n) { Path t = {0}; u32 e = add(&t, v, n); if (!e) e = run; path_free(&t); return e; } \
  G Gdip##name##I(Gr *g, const T *p, const Pt *v, int n) { P *f = points(v, n); u32 e = Gdip##name(g, p, f, n); release(f); return e; }
MANY(DrawLines, Pen, , GdipAddPathLine2, draw_path(g, p, &t)) MANY(DrawPolygon, Pen, , GdipAddPathPolygon, draw_path(g, p, &t)) MANY(DrawBeziers, Pen, , GdipAddPathBeziers, draw_path(g, p, &t))
MANY(DrawCurve, Pen, , GdipAddPathCurve, draw_path(g, p, &t)) MANY(DrawClosedCurve, Pen, , GdipAddPathClosedCurve, draw_path(g, p, &t)) MANY(FillPolygon2, Brush, , GdipAddPathPolygon, fill_path(g, p, &t, 0)) MANY(FillClosedCurve, Brush, , GdipAddPathClosedCurve, fill_path(g, p, &t, 0))
G GdipFillPolygon(Gr *g, const Brush *b, const P *v, int n, int mode) { if (!g) return BAD_PARAM; Path t = {0}; GdipAddPathPolygon(&t, v, n); u32 e = fill_path(g, b, &t, mode); path_free(&t); return e; }
G GdipFillPolygonI(Gr *g, const Brush *b, const Pt *v, int n, int mode) { if (!g) return BAD_PARAM; P *f = points(v, n); u32 e = GdipFillPolygon(g, b, f, n, mode); release(f); return e; }
G GdipFillRectangles(Gr *g, const Brush *b, const R *r, int n) { if (!g) return BAD_PARAM; u32 e = OK; for (; n-- > 0 && !e; r++) e = GdipFillRectangle(g, b, r->x, r->y, r->w, r->h); return e; }
G GdipFillRectanglesI(Gr *g, const Brush *b, const Rect *r, int n) { if (!g) return BAD_PARAM; u32 e = OK; for (; n-- > 0 && !e; r++) e = GdipFillRectangle(g, b, r->l, r->t, r->r, r->b); return e; }
G GdipDrawRectangles(Gr *g, const Pen *p, const R *r, int n) { if (!g) return BAD_PARAM; u32 e = OK; for (; n-- > 0 && !e; r++) e = GdipDrawRectangle(g, p, r->x, r->y, r->w, r->h); return e; }
G GdipDrawRectanglesI(Gr *g, const Pen *p, const Rect *r, int n) { if (!g) return BAD_PARAM; u32 e = OK; for (; n-- > 0 && !e; r++) e = GdipDrawRectangle(g, p, r->l, r->t, r->r, r->b); return e; }
G GdipGetVisibleClipBoundsI(Gr *, Rect *);
G GdipFillRegion(Gr *g, const Brush *b, const Reg *r) { if (!g) return BAD_PARAM;
  Rect c; Path t = {0};
  if (!r->h) { GdipGetVisibleClipBoundsI(g, &c); path_rect(&t, c.l, c.t, c.r, c.b); }
  else for (Rgn *q = ZhRgn(r->h), *e = q; e; e = NULL) for (int i = 0; i < q->n; i++) path_rect(&t, q->r[i].l, q->r[i].t, q->r[i].r - q->r[i].l, q->r[i].b - q->r[i].t);
  u32 e = fill_path(g, b, &t, 1); path_free(&t);
  return e;
}
G GdipGraphicsClear(Gr *g, u32 c) { if (!g) return BAD_PARAM;
  if (g->mem) return BUSY;
  Gr t = *g; Brush b = {SOLID, c}; Path p = {0}; Rect r;
  b.m = SAME; t.m = SAME; t.scale = 1; t.unit = 1; t.copy = 1; t.smooth = 0;
  if (g->img) r = (Rect){0, 0, g->img->w, g->img->h}; else GetClipBox(g->dc, &r);
  if (g->dc) b.c = 0xff000000 | blend_in(c); // 창에는 투명이 없다
  path_rect(&p, r.l, r.t, r.r - r.l, r.b - r.t);
  u32 e = paint(&t, &p, 0, &b, &SAME, 0);
  path_free(&p);
  return e;
}

// ---- 그리는 곳의 설정 ----

#define KNOB(name, fld, T) G GdipSet##name(Gr *g, T v) { if (!g) return BAD_PARAM; g->fld = v; return OK; } G GdipGet##name(Gr *g, T *v) { if (!g) return BAD_PARAM; *v = g->fld; return OK; }
KNOB(SmoothingMode, smooth, int) KNOB(PixelOffsetMode, offset, int) KNOB(InterpolationMode, interp, int) KNOB(CompositingMode, copy, int) KNOB(CompositingQuality, quality, int) KNOB(TextRenderingHint, hint, int) KNOB(PageUnit, unit, int) KNOB(PageScale, scale, float)
G GdipSetTextContrast(Gr *g, u32 v) { if (!g) return BAD_PARAM; return OK; }
G GdipSetRenderingOrigin(Gr *g, int x, int y) { if (!g) return BAD_PARAM; g->ox = x; g->oy = y; return OK; }
G GdipGetRenderingOrigin(Gr *g, int *x, int *y) { if (!g) return BAD_PARAM; *x = g->ox; *y = g->oy; return OK; }
HOLDS(WorldTransform, Gr)
G GdipResetPageTransform(Gr *g) { if (!g) return BAD_PARAM; g->scale = 1; g->unit = 1; return OK; }
G GdipGetDpiX(Gr *g, float *o) { if (!g) return BAD_PARAM; *o = g->img ? g->img->dpix : 96; return OK; }
G GdipGetDpiY(Gr *g, float *o) { if (!g) return BAD_PARAM; *o = g->img ? g->img->dpiy : 96; return OK; }
G GdipFlush(Gr *g, int k) { if (!g) return BAD_PARAM; return OK; }
G GdipGetNearestColor(Gr *g, u32 *c) { if (!g) return BAD_PARAM; return OK; }
G GdipTransformPoints(Gr *g, int to, int from, P *v, int n) { if (!g) return BAD_PARAM; M m = place(g), i; if (to == from) return OK; if (!back(&m, &i)) return GENERIC; return GdipTransformMatrixPoints(from == 0 ? &m : to == 0 ? &i : &SAME, v, n); }
G GdipTransformPointsI(Gr *g, int to, int from, Pt *v, int n) { if (!g) return BAD_PARAM; P *f = points(v, n); u32 e = GdipTransformPoints(g, to, from, f, n); for (int i = 0; i < n; i++) v[i] = (Pt){near(f[i].x), near(f[i].y)}; release(f); return e; }
static Rect seen(Gr *g) { Rect a, b; if (g->img) a = (Rect){0, 0, g->img->w, g->img->h}; else GetClipBox(g->dc, &a); if (g->clip.h) { GetRgnBox(g->clip.h, &b); cross(&a, &a, &b); } return a; }
static R undo(Gr *g, Rect r) { M m = place(g), i; if (!back(&m, &i)) return (R){0}; P a = at(&i, r.l, r.t), b = at(&i, r.r, r.b); return (R){MIN(a.x, b.x), MIN(a.y, b.y), abs_(b.x - a.x), abs_(b.y - a.y)}; }
G GdipGetVisibleClipBounds(Gr *g, R *o) { if (!g) return BAD_PARAM; *o = undo(g, seen(g)); return OK; }
G GdipGetVisibleClipBoundsI(Gr *g, Rect *o) { if (!g) return BAD_PARAM; R r = undo(g, seen(g)); *o = (Rect){near(r.x), near(r.y), near(r.w), near(r.h)}; return OK; }
G GdipGetClipBounds(Gr *g, R *o) { if (!g) return BAD_PARAM; Rect b = {-FAR, -FAR, FAR, FAR}; if (g->clip.h) GetRgnBox(g->clip.h, &b); *o = undo(g, b); return OK; }
G GdipGetClipBoundsI(Gr *g, Rect *o) { if (!g) return BAD_PARAM; R r; GdipGetClipBounds(g, &r); *o = (Rect){near(r.x), near(r.y), near(r.w), near(r.h)}; return OK; }
G GdipResetClip(Gr *g) { if (!g) return BAD_PARAM; return GdipSetInfinite(&g->clip); }
static u32 clip_rect(Gr *g, float x, float y, float w, float h, int k) { M m = place(g); if (m.m[1] || m.m[2]) { Path p = {0}; path_rect(&p, x, y, w, h); join(&g->clip, path_rgn(&p, &m), k); path_free(&p); return OK; } P a = at(&m, x, y), b = at(&m, x + w, y + h); Rect q = whole(MIN(a.x, b.x), MIN(a.y, b.y), abs_(b.x - a.x), abs_(b.y - a.y)); join(&g->clip, CreateRectRgnIndirect(&q), k); return OK; }
G GdipSetClipRect(Gr *g, float x, float y, float w, float h, int k) { if (!g) return BAD_PARAM; return clip_rect(g, x, y, w, h, k); }
G GdipSetClipRectI(Gr *g, int x, int y, int w, int h, int k) { if (!g) return BAD_PARAM; return clip_rect(g, x, y, w, h, k); }
G GdipSetClipPath(Gr *g, const Path *p, int k) { if (!g) return BAD_PARAM; M m = device(g, 1); join(&g->clip, path_rgn(p, &m), k); return OK; }
G GdipSetClipRegion(Gr *g, const Reg *r, int k) { if (!g) return BAD_PARAM; u32 h; if (!r->h && !k) return GdipResetClip(g); h = reg_copy(r); M m = place(g); if (r->h) OffsetRgn(h, near(m.m[4]), near(m.m[5])); join(&g->clip, h, k); return OK; }
G GdipSetClipHrgn(Gr *g, u32 h, int k) { if (!g) return BAD_PARAM; Reg r = {0, h}; join(&g->clip, reg_copy(&r), k); return OK; }
G GdipSetClipGraphics(Gr *g, const Gr *s, int k) { if (!g) return BAD_PARAM; join(&g->clip, reg_copy(&s->clip), k); return OK; }
G GdipTranslateClip(Gr *g, float x, float y) { if (!g) return BAD_PARAM; return GdipTranslateRegion(&g->clip, x, y); }
G GdipTranslateClipI(Gr *g, int x, int y) { if (!g) return BAD_PARAM; return GdipTranslateRegionI(&g->clip, x, y); }
G GdipGetClip(Gr *g, Reg *r) { if (!g) return BAD_PARAM; if (!g->clip.h) return GdipSetInfinite(r); join(r, reg_copy(&g->clip), 0); M m = place(g); OffsetRgn(r->h, -near(m.m[4]), -near(m.m[5])); return OK; }
G GdipIsClipEmpty(Gr *g, int *o) { if (!g) return BAD_PARAM; return GdipIsEmptyRegion(&g->clip, g, o); }
G GdipIsVisibleClipEmpty(Gr *g, int *o) { if (!g) return BAD_PARAM; Rect r = seen(g); *o = empty(&r); return OK; }
G GdipIsVisiblePoint(Gr *g, float x, float y, int *o) { if (!g) return BAD_PARAM; M m = place(g); P p = at(&m, x, y); Rect r = seen(g); int i = near(p.x), j = near(p.y); *o = i >= r.l && i < r.r && j >= r.t && j < r.b && (!g->clip.h || PtInRegion(g->clip.h, i, j)); return OK; }
G GdipIsVisiblePointI(Gr *g, int x, int y, int *o) { if (!g) return BAD_PARAM; return GdipIsVisiblePoint(g, x, y, o); }
G GdipIsVisibleRect(Gr *g, float x, float y, float w, float h, int *o) { if (!g) return BAD_PARAM; M m = place(g); P a = at(&m, x, y), b = at(&m, x + w, y + h); Rect q = {floor_(MIN(a.x, b.x)), floor_(MIN(a.y, b.y)), ceil_(MAX(a.x, b.x)), ceil_(MAX(a.y, b.y))}, r = seen(g); *o = cross(&q, &q, &r) && (!g->clip.h || RectInRegion(g->clip.h, &q)); return OK; }
G GdipIsVisibleRectI(Gr *g, int x, int y, int w, int h, int *o) { if (!g) return BAD_PARAM; return GdipIsVisibleRect(g, x, y, w, h, o); }
G GdipSaveGraphics(Gr *g, u32 *o) { if (!g) return BAD_PARAM; Gr *s = twin(g, sizeof *g); if (g->clip.h) s->clip.h = reg_copy(&g->clip); s->mark = g->saved ? g->saved->mark + 1 : 1; g->saved = s; *o = s->mark; return OK; }
G GdipRestoreGraphics(Gr *g, u32 id) { if (!g) return BAD_PARAM;
  int have = 0;
  for (Gr *s = g->saved; s; s = s->saved) have |= s->mark == id;
  while (have && g->saved) { Gr *s = g->saved; int last = s->mark == id; if (last) { if (g->clip.h) DeleteObject(g->clip.h); *g = *s; } else { g->saved = s->saved; if (s->clip.h) DeleteObject(s->clip.h); } release(s); if (last) break; }
  return OK;
}
G GdipBeginContainer2(Gr *g, u32 *o) { if (!g) return BAD_PARAM; GdipSaveGraphics(g, o); return OK; }
G GdipEndContainer(Gr *g, u32 id) { if (!g) return BAD_PARAM; return GdipRestoreGraphics(g, id); }
/** 그림 위에 GDI로 그리게 해 준다. 잠깐 베껴 두었다가 ReleaseDC에서 되돌려 적는다. */
G GdipGetDC(Gr *g, uptr *o) { if (!g) return BAD_PARAM;
  if (g->mem) return BUSY;
  if (!g->img) { g->mem = *o = g->dc; return OK; }
  Img *p = g->img; int info[10] = {40, p->w, -p->h, 1 | 32 << 16};
  g->mem = CreateCompatibleDC(0); g->bmp = CreateDIBSection(0, info, 0, (void **)&g->bits, NULL, 0); g->old = SelectObject(g->mem, g->bmp);
  for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) g->bits[y * p->w + x] = blend_in(img_get(p, x, y));
  *o = g->mem;
  return OK;
}
G GdipReleaseDC(Gr *g, u32 dc) { if (!g) return BAD_PARAM;
  if (!g->mem || g->mem != dc) return BAD_PARAM;
  if (g->img) { Img *p = g->img; for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) { u32 c = g->bits[y * p->w + x], was = img_get(p, x, y); if (c != blend_in(was)) px_write(p->px + y * p->stride, x, p->fmt, c >> 24 ? blend_out(c) : c | 0xff000000, p->pal, p->npal); } SelectObject(g->mem, g->old); DeleteDC(g->mem); DeleteObject(g->bmp); }
  g->mem = 0;
  return OK;
}

// ---- 그림 ----

G GdipCreateBitmapFromScan0(int w, int h, int stride, u32 fmt, u8 *px, Img **o) { *o = NULL; if (px && !stride) return BAD_PARAM; *o = img_new(w, h, fmt, px, stride); return *o ? OK : BAD_PARAM; }
static u32 load(const u8 *b, u32 n, Img **o) {
  u32 size[3], *px = (u32 *)ZhPicture(b, n, size);
  *o = NULL;
  if (!px) return UNKNOWN_IMAGE;
  Img *p = img_new(size[0], size[1], size[2] >> 8 ? FARGB : F24, NULL, 0);
  if (!p) { release(px); return UNKNOWN_IMAGE; }
  static const u8 KIND[] = {0x10, 0xf, 0xe, 0xb, 0x15}; // GIF, PNG, JPEG, BMP, ICO
  p->raw = 0xb96b3ca0 + KIND[size[2] & 7];
  for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) px_write(p->px + y * p->stride, x, p->fmt, px[y * p->w + x], NULL, 0);
  release(px); *o = p;
  return OK;
}
G GdipLoadImageFromStream(void *s, Img **o) { if (!s) return BAD_PARAM; u32 n; u8 *b = stream_all(s, &n); u32 e = load(b, n, o); release(b); return e; }
G GdipLoadImageFromFile(const wch *f, Img **o) {
  *o = NULL;
  u32 h = CreateFileW(f, 0x80000000, 1, NULL, 3, 0, 0), got = 0, n;
  if (h == ~0u) return BAD_PARAM;
  n = GetFileSize(h, NULL); u8 *b = alloc(n + 1);
  ReadFile(h, b, n, &got, NULL); CloseHandle(h);
  n = load(b, got, o); release(b);
  return n == UNKNOWN_IMAGE ? NO_MEM : n; // 진짜도 못 읽는 파일에 이렇게 답한다
}
G GdipLoadImageFromFileICM(const wch *f, Img **o) { return GdipLoadImageFromFile(f, o); }
G GdipLoadImageFromStreamICM(void *s, Img **o) { return GdipLoadImageFromStream(s, o); }
G GdipCreateBitmapFromFile(const wch *f, Img **o) { return GdipLoadImageFromFile(f, o); }
G GdipCreateBitmapFromFileICM(const wch *f, Img **o) { return GdipLoadImageFromFile(f, o); }
G GdipCreateBitmapFromStream(void *s, Img **o) { return GdipLoadImageFromStream(s, o); }
G GdipCreateBitmapFromStreamICM(void *s, Img **o) { return GdipLoadImageFromStream(s, o); }
G GdipCreateBitmapFromHBITMAP(u32 h, u32 pal, Img **o) {
  int b[6] = {0}; *o = NULL;
  if (!GetObjectW(h, 24, b)) return BAD_PARAM;
  Img *p = img_new(b[1], b[2], F32, NULL, 0); int info[10] = {40, b[1], -b[2], 1 | 32 << 16};
  if (!p) return BAD_PARAM;
  u32 dc = CreateCompatibleDC(0); GetDIBits(dc, h, 0, b[2], p->px, info, 0); DeleteDC(dc);
  *o = p;
  return OK;
}
G GdipCreateBitmapFromGdiDib(const int *info, void *bits, Img **o) {
  u32 mem, dc = CreateCompatibleDC(0); void *px; *o = NULL;
  mem = CreateDIBSection(0, info, 0, &px, NULL, 0);
  if (!mem) { DeleteDC(dc); return BAD_PARAM; }
  int h = info[2] < 0 ? -info[2] : info[2], bpp = info[3] >> 16;
  memcpy(px, bits, (info[1] * bpp + 31) / 32 * 4 * h);
  u32 e = GdipCreateBitmapFromHBITMAP(mem, 0, o); DeleteObject(mem); DeleteDC(dc);
  return e;
}
G GdipCreateBitmapFromHICON(u32 icon, Img **o) {
  IconInfo i; Img *m; *o = NULL;
  if (!GetIconInfo(icon, &i)) return BAD_PARAM;
  u32 e = i.color ? GdipCreateBitmapFromHBITMAP(i.color, 0, o) : BAD_PARAM;
  if (!e) {
    Img *p = *o; int any = 0;
    for (int k = 0; k < p->w * p->h; k++) any |= ((u32 *)p->px)[k] >> 24;
    p->fmt = FARGB;
    if (!any && !GdipCreateBitmapFromHBITMAP(i.mask, 0, &m)) { for (int k = 0; k < p->w * p->h && k < m->w * m->h; k++) ((u32 *)p->px)[k] = ((u32 *)m->px)[k] & 0xffffff ? 0 : ((u32 *)p->px)[k] | 0xff000000; img_free(m); }
  }
  if (i.color) DeleteObject(i.color);
  DeleteObject(i.mask);
  return e;
}
G GdipCreateBitmapFromResource(u32 mod, const wch *name, Img **o) { void *r = FindResourceW(mod, name, (wch *)2); *o = NULL; if (!r) return BAD_PARAM; const int *i = LoadResource(mod, r); int n = i[8] ? i[8] : (i[3] >> 16) <= 8 ? 1 << (i[3] >> 16) : 0; return GdipCreateBitmapFromGdiDib(i, (u8 *)i + i[0] + 4 * n, o); }
G GdipCreateBitmapFromGraphics(int w, int h, Gr *g, Img **o) { *o = img_new(w, h, FPARGB, NULL, 0); return *o ? OK : BAD_PARAM; }
G GdipCreateHBITMAPFromBitmap(Img *p, uptr *o, u32 back) { if (!p) return BAD_PARAM;
  int info[10] = {40, p->w, -p->h, 1 | 32 << 16}; u32 *b;
  *o = CreateDIBSection(0, info, 0, (void **)&b, NULL, 0);
  if (!*o) return GENERIC;
  for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) { u32 c = img_get(p, x, y); *b++ = back >> 24 ? over(back, c, 256, 0) : blend_in(c); }
  return OK;
}
G GdipCreateHICONFromBitmap(Img *p, uptr *o) { if (!p) return BAD_PARAM;
  IconInfo i = {1}; int n = (p->w + 15) / 16 * 2; u8 *m = alloc(n * p->h + 1);
  for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) if (img_get(p, x, y) >> 24 < 128) m[y * n + x / 8] |= 0x80 >> (x & 7);
  int info[10] = {40, p->w, -p->h, 1 | 32 << 16}; u32 *b;
  i.color = CreateDIBSection(0, info, 0, (void **)&b, NULL, 0); i.mask = CreateBitmap(p->w, p->h, 1, 1, m);
  for (int y = 0; y < p->h; y++) for (int x = 0; x < p->w; x++) *b++ = img_get(p, x, y);
  *o = CreateIconIndirect(&i);
  DeleteObject(i.mask); DeleteObject(i.color); release(m);
  return *o ? OK : GENERIC;
}
G GdipCloneBitmapArea(float x, float y, float w, float h, u32 fmt, Img *p, Img **o) {
  int l = near(x), t = near(y), cw = near(w), ch = near(h); *o = NULL;
  if (l < 0 || t < 0 || cw <= 0 || ch <= 0 || l + cw > p->w || t + ch > p->h) return NO_MEM;
  Img *d = img_new(cw, ch, fmt ? fmt : p->fmt, NULL, 0);
  if (!d) return NO_MEM;
  if (p->pal && bits_of(d->fmt) <= 8) { d->pal = twin(p->pal, 4 * 256); d->npal = p->npal; }
  d->dpix = p->dpix; d->dpiy = p->dpiy; d->raw = p->raw;
  for (int j = 0; j < ch; j++) for (int i = 0; i < cw; i++) px_write(d->px + j * d->stride, i, d->fmt, img_get(p, l + i, t + j), d->pal, d->npal);
  *o = d;
  return OK;
}
G GdipCloneBitmapAreaI(int x, int y, int w, int h, u32 fmt, Img *p, Img **o) { return GdipCloneBitmapArea(x, y, w, h, fmt, p, o); }
G GdipCloneImage(Img *p, Img **o) { if (!p) return BAD_PARAM; return p ? GdipCloneBitmapArea(0, 0, p->w, p->h, p->fmt, p, o) : BAD_PARAM; }
G GdipDisposeImage(Img *p) { if (!p) return BAD_PARAM; if (!p) return BAD_PARAM; img_free(p); return OK; }
G GdipGetImageWidth(Img *p, u32 *o) { if (!p) return BAD_PARAM; if (!p) return BAD_PARAM; *o = p->w; return OK; }
G GdipGetImageHeight(Img *p, u32 *o) { if (!p) return BAD_PARAM; if (!p) return BAD_PARAM; *o = p->h; return OK; }
G GdipGetImageDimension(Img *p, float *w, float *h) { if (!p) return BAD_PARAM; if (!p) return BAD_PARAM; *w = p->w; *h = p->h; return OK; }
G GdipGetImageBounds(Img *p, R *o, int *unit) { if (!p) return BAD_PARAM; *o = (R){0, 0, p->w, p->h}; *unit = 2; return OK; }
G GdipGetImageType(Img *p, int *o) { if (!p) return BAD_PARAM; if (!p) return BAD_PARAM; *o = 1; return OK; }
G GdipGetImageFlags(Img *p, u32 *o) { if (!p) return BAD_PARAM; *o = 0x10010 | (p->fmt & 0x40000 ? 2 : 0); return OK; }
G GdipGetImagePixelFormat(Img *p, u32 *o) { if (!p) return BAD_PARAM; *o = p->fmt; return OK; }
G GdipGetImageHorizontalResolution(Img *p, float *o) { if (!p) return BAD_PARAM; *o = p->dpix; return OK; }
G GdipGetImageVerticalResolution(Img *p, float *o) { if (!p) return BAD_PARAM; *o = p->dpiy; return OK; }
G GdipBitmapSetResolution(Img *p, float x, float y) { if (!p) return BAD_PARAM; p->dpix = x; p->dpiy = y; return OK; }
static const u8 FORMAT_REST[12] = {0x28, 0x07, 0xd3, 0x11, 0x9d, 0x7b, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e};
G GdipGetImageRawFormat(Img *p, u32 *o) { if (!p) return BAD_PARAM; *o = p->raw; memcpy(o + 1, FORMAT_REST, 12); return OK; }
G GdipImageForceValidation(Img *p) { if (!p) return BAD_PARAM; return OK; }
G GdipImageGetFrameDimensionsCount(Img *p, u32 *o) { if (!p) return BAD_PARAM; *o = 1; return OK; }
static const Guid TIME = {0x6aedbd6d, 0x3fb5, 0x418a, {0x83, 0xa6, 0x7f, 0x45, 0x22, 0x9d, 0xc8, 0x72}}, PAGE = {0x7462dc86, 0x6180, 0x4c7e, {0x8e, 0x3f, 0xee, 0x73, 0x33, 0xa7, 0xa4, 0x83}};
G GdipImageGetFrameDimensionsList(Img *p, Guid *o, u32 n) { if (!p) return BAD_PARAM; if (n) *o = p->raw == 0xb96b3cb0 ? TIME : PAGE; return OK; }
G GdipImageGetFrameCount(Img *p, const Guid *g, u32 *o) { if (!p) return BAD_PARAM; *o = 1; return OK; } // 움직이는 그림은 첫 장만 안다
G GdipImageSelectActiveFrame(Img *p, const Guid *g, u32 n) { if (!p) return BAD_PARAM; return n ? WIN32_ERR : OK; }
G GdipGetPropertyCount(Img *p, u32 *o) { if (!p) return BAD_PARAM; *o = 0; return OK; }
G GdipGetPropertyItemSize(Img *p, u32 id, u32 *o) { if (!p) return BAD_PARAM; *o = 0; return NO_PROPERTY; }
G GdipGetPropertyItem(Img *p, u32 id, u32 n, void *o) { if (!p) return BAD_PARAM; return NO_PROPERTY; }
G GdipGetPropertySize(Img *p, u32 *n, u32 *k) { if (!p) return BAD_PARAM; *n = *k = 0; return OK; }
G GdipGetPropertyIdList(Img *p, u32 n, u32 *o) { if (!p) return BAD_PARAM; return OK; }
G GdipSetPropertyItem(Img *p, const void *i) { if (!p) return BAD_PARAM; return OK; }
G GdipRemovePropertyItem(Img *p, u32 id) { if (!p) return BAD_PARAM; return NO_PROPERTY; }
static int colors(const Img *p) { int b = bits_of(p->fmt); return b <= 8 ? 1 << b : 0; }
G GdipGetImagePaletteSize(Img *p, int *o) { if (!p) return BAD_PARAM; *o = 8 + 4 * MAX(colors(p), 1); return OK; }
G GdipGetImagePalette(Img *p, u32 *o, int n) { if (!p) return BAD_PARAM; int k = colors(p); if (n < 8 + 4 * k) return BAD_PARAM; o[0] = 0; o[1] = k; for (int i = 0; i < k; i++) o[2 + i] = p->pal ? p->pal[i] : k == 2 ? (i ? 0xffffffff : 0xff000000) : 0xff000000 | i * (k == 16 ? 0x111111 : 0x10101); return OK; }
G GdipSetImagePalette(Img *p, const u32 *v) { if (!p) return BAD_PARAM; u32 n = MIN(v[1], 256); if (!p->pal) p->pal = alloc(1024); memcpy(p->pal, v + 2, 4 * n); p->npal = n; return OK; }
G GdipBitmapGetPixel(Img *p, int x, int y, u32 *c) { if (!p) return BAD_PARAM; if ((u32)x >= p->w || (u32)y >= p->h) return BAD_PARAM; *c = img_get(p, x, y); return OK; }
G GdipBitmapSetPixel(Img *p, int x, int y, u32 c) { if (!p) return BAD_PARAM; if ((u32)x >= p->w || (u32)y >= p->h) return BAD_PARAM; px_write(p->px + y * p->stride, x, p->fmt, c, p->pal, p->npal); return OK; }
typedef struct { u32 w, h; int stride; u32 fmt; u8 *px; u32 res; } Lock;
G GdipBitmapLockBits(Img *p, const Rect *r, u32 mode, u32 fmt, Lock *o) { if (!p) return BAD_PARAM;
  Rect q = r ? *r : (Rect){0, 0, p->w, p->h}; // 왼쪽, 위, 너비, 높이
  if (p->lock_mode) return WRONG_STATE;
  if (q.l < 0 || q.t < 0 || q.r <= 0 || q.b <= 0 || q.l + q.r > p->w || q.t + q.b > p->h || !bits_of(fmt)) return BAD_PARAM;
  o->w = q.r; o->h = q.b; o->fmt = fmt; o->res = 0;
  p->lock_mode = 8 | mode; p->lock_fmt = fmt; memcpy(p->lock, &q, 16);
  if (fmt == p->fmt && !(mode & 4) && q.l * bits_of(fmt) % 8 == 0) { o->stride = p->stride; o->px = p->px + q.t * p->stride + q.l * bits_of(fmt) / 8; return OK; } // 같은 모양이면 그 자리를 그대로 내준다
  if (!(mode & 4)) { o->stride = (q.r * bits_of(fmt) + 31) / 32 * 4; o->px = p->lock_px = alloc(o->stride * q.b); }
  p->lock_stride = o->stride; p->lock_mode |= 16;
  if (mode & 1) for (int y = 0; y < q.b; y++) for (int x = 0; x < q.r; x++) px_write(o->px + y * o->stride, x, fmt, img_get(p, q.l + x, q.t + y), p->pal, p->npal);
  return OK;
}
G GdipBitmapUnlockBits(Img *p, Lock *o) { if (!p) return BAD_PARAM;
  int *q = p->lock;
  if (!p->lock_mode) return WRONG_STATE;
  if ((p->lock_mode & 18) == 18) for (int y = 0; y < q[3]; y++) for (int x = 0; x < q[2]; x++) px_write(p->px + (q[1] + y) * p->stride, q[0] + x, p->fmt, px_read(o->px + y * o->stride, x, p->lock_fmt, p->pal), p->pal, p->npal);
  release(p->lock_px); p->lock_px = NULL; p->lock_mode = 0;
  return OK;
}
/** 앞의 두 자리는 오른쪽으로 90도씩, 셋째 자리는 좌우 뒤집기 */
G GdipImageRotateFlip(Img *p, int k) { if (!p) return BAD_PARAM;
  Img *d = img_new(k & 1 ? p->h : p->w, k & 1 ? p->w : p->h, p->fmt, NULL, 0); int w = p->w, h = p->h;
  if (!d) return NO_MEM;
  for (int y = 0; y < d->h; y++) for (int x = 0; x < d->w; x++) {
    int u = k & 4 ? d->w - 1 - x : x, v = y, a, b;
    switch (k & 3) { case 0: a = u; b = v; break; case 1: a = v; b = h - 1 - u; break; case 2: a = w - 1 - u; b = h - 1 - v; break; default: a = w - 1 - v; b = u; }
    px_write(d->px + y * d->stride, x, d->fmt, img_get(p, a, b), p->pal, p->npal);
  }
  if (p->own) release(p->px);
  p->px = d->px; p->own = 1; p->w = d->w; p->h = d->h; p->stride = d->stride; release(d);
  return OK;
}

// ---- 그림을 그리는 법(색 바꾸기 포함) ----

typedef struct { float m[25]; int matrix, key; u32 lo, hi; int wrap, nswap; u32 *swap; float cut; } Attr;
G GdipCreateImageAttributes(Attr **o) { *o = alloc(sizeof(Attr)); (*o)->wrap = 4; return OK; }
G GdipCloneImageAttributes(const Attr *a, Attr **o) { if (!a) return BAD_PARAM; *o = twin(a, sizeof *a); (*o)->swap = twin(a->swap, 8 * a->nswap); return OK; }
G GdipDisposeImageAttributes(Attr *a) { if (!a) return BAD_PARAM; release(a->swap); release(a); return OK; }
G GdipSetImageAttributesColorMatrix(Attr *a, int type, int on, const float *m, const float *gray, int f) { if (!a) return BAD_PARAM; a->matrix = on && m; if (a->matrix) memcpy(a->m, m, 100); return OK; }
G GdipSetImageAttributesColorKeys(Attr *a, int type, int on, u32 lo, u32 hi) { if (!a) return BAD_PARAM; a->key = on; a->lo = lo; a->hi = hi; return OK; }
G GdipSetImageAttributesWrapMode(Attr *a, int w, u32 c, int clamp) { if (!a) return BAD_PARAM; a->wrap = w; return OK; }
G GdipSetImageAttributesGamma(Attr *a, int type, int on, float g) { if (!a) return BAD_PARAM; return OK; }
G GdipSetImageAttributesNoOp(Attr *a, int type, int on) { if (!a) return BAD_PARAM; return OK; }
G GdipResetImageAttributes(Attr *a, int type) { if (!a) return BAD_PARAM; a->matrix = a->key = a->nswap = 0; a->cut = 0; return OK; }
G GdipSetImageAttributesToIdentity(Attr *a, int type) { if (!a) return BAD_PARAM; return GdipResetImageAttributes(a, type); }
static u32 tint(const Attr *a, u32 c) {
  if (a->key) { int in = 1; for (int i = 0; i < 24; i += 8) in &= (c >> i & 255) >= (a->lo >> i & 255) && (c >> i & 255) <= (a->hi >> i & 255); if (in) return 0; }
  for (int i = 0; i < a->nswap; i++) if (a->swap[2 * i] == c) { c = a->swap[2 * i + 1]; break; }
  if (a->cut > 0) { u32 o = c & 0xff000000; for (int i = 0; i < 24; i += 8) if ((c >> i & 255) >= a->cut * 255) o |= 255 << i; c = o; }
  if (!a->matrix) return c;
  float v[5] = {c >> 16 & 255, c >> 8 & 255, c & 255, c >> 24, 255}; u32 o = 0; static const u8 S[] = {16, 8, 0, 24};
  for (int j = 0; j < 4; j++) { float s = 0; for (int i = 0; i < 5; i++) s += v[i] * a->m[5 * i + j]; int k = near(s); o |= (k < 0 ? 0 : k > 255 ? 255 : k) << S[j]; }
  return o;
}
static u32 sample(const Img *p, float x, float y, Rect lim, int soft) {
  if (!soft) { int u = floor_(x), v = floor_(y); return img_get(p, MAX(lim.l, MIN(u, lim.r - 1)), MAX(lim.t, MIN(v, lim.b - 1))); }
  x -= 0.5f; y -= 0.5f;
  int u = floor_(x), v = floor_(y), fx = (x - u) * 256, fy = (y - v) * 256; u32 s[4] = {0};
  for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { // 투명한 점의 색이 번지지 않게 곱한 색끼리 섞는다
    u32 c = blend_in(img_get(p, MAX(lim.l, MIN(u + i, lim.r - 1)), MAX(lim.t, MIN(v + j, lim.b - 1)))), w = (i ? fx : 256 - fx) * (j ? fy : 256 - fy);
    for (int k = 0; k < 4; k++) s[k] += (c >> 8 * k & 255) * w;
  }
  return blend_out((s[3] + 32768) >> 16 << 24 | (s[2] + 32768) >> 16 << 16 | (s[1] + 32768) >> 16 << 8 | (s[0] + 32768) >> 16);
}
/** 줄일 때는 한 점에 들어오는 원본 점들을 모두 평균 낸다 */
static u32 shrink(const Img *p, float x, float y, float w, float h, Rect lim) {
  int l = MAX(floor_(x), lim.l), t = MAX(floor_(y), lim.t), r = MIN(ceil_(x + w), lim.r), b = MIN(ceil_(y + h), lim.b); u32 s[4] = {0}, n = 0;
  for (int j = t; j < b; j++) for (int i = l; i < r; i++, n++) { u32 c = blend_in(img_get(p, i, j)); for (int k = 0; k < 4; k++) s[k] += c >> 8 * k & 255; }
  if (!n) return 0;
  return blend_out((s[3] + n / 2) / n << 24 | (s[2] + n / 2) / n << 16 | (s[1] + n / 2) / n << 8 | (s[0] + n / 2) / n);
}
/** 원본의 네모 s를, 세 점(왼쪽 위, 오른쪽 위, 왼쪽 아래)이 정하는 자리에 그린다 */
static u32 draw_image(Gr *g, Img *p, const P *v, R s, const Attr *a) {
  if (!g || !p) return BAD_PARAM;
  if (g->mem) return BUSY;
  if (!s.w || !s.h) return OK;
  M m = place(g), t = {{(v[1].x - v[0].x) / s.w, (v[1].y - v[0].y) / s.w, (v[2].x - v[0].x) / s.h, (v[2].y - v[0].y) / s.h, 0, 0}}, inv;
  t.m[4] = v[0].x - s.x * t.m[0] - s.y * t.m[2]; t.m[5] = v[0].y - s.x * t.m[1] - s.y * t.m[3];
  t = then(&t, &m);
  if (!back(&t, &inv)) return OK;
  P c[4] = {at(&t, s.x, s.y), at(&t, s.x + s.w, s.y), at(&t, s.x + s.w, s.y + s.h), at(&t, s.x, s.y + s.h)}, lo = c[0], hi = c[0];
  for (int i = 1; i < 4; i++) { lo.x = MIN(lo.x, c[i].x); lo.y = MIN(lo.y, c[i].y); hi.x = MAX(hi.x, c[i].x); hi.y = MAX(hi.y, c[i].y); }
  Rect box = whole(lo.x, lo.y, hi.x - lo.x, hi.y - lo.y), lim = {MAX(floor_(s.x), 0), MAX(floor_(s.y), 0), MIN(ceil_(s.x + s.w), p->w), MIN(ceil_(s.y + s.h), p->h)}, z;
  Work w; const Rgn *r = g->clip.h ? ZhRgn(g->clip.h) : NULL;
  if (empty(&lim)) return OK;
  if (r && !cross(&box, &box, &r->box)) return OK;
  if (!open_(g, box, &w)) return OK;
  int straight = t.m[1] == 0 && t.m[2] == 0, same_ = straight && t.m[0] == 1 && t.m[3] == 1, less = straight && (abs_(inv.m[0]) > 1.01f || abs_(inv.m[3]) > 1.01f) && g->interp != 5, soft = !same_ && g->interp != 5;
  for (int y = w.box.t; y < w.box.b; y++) for (int i = 0; i < (r ? r->n : 1); i++) {
    Rect line = {w.box.l, y, w.box.r, y + 1};
    if (r && !cross(&line, &line, &r->r[i])) continue;
    for (int x = line.l; x < line.r; x++) {
      P q = at(&inv, x + 0.5f, y + 0.5f); u32 k;
      if (!straight && (q.x < s.x || q.y < s.y || q.x >= s.x + s.w || q.y >= s.y + s.h)) continue;
      if (same_ && ((int)floor_(q.x) >= p->w || (int)floor_(q.y) >= p->h || q.x < 0 || q.y < 0)) continue;
      if (less) { float iw = abs_(inv.m[0]), ih = abs_(inv.m[3]); k = shrink(p, q.x - iw / 2, q.y - ih / 2, iw, ih, lim); } else k = sample(p, q.x, q.y, lim, soft);
      if (a) k = tint(a, k);
      if (k >> 24 || g->copy) dab(g, &w, x, y, k, 256);
    }
  }
  close_(g, &w);
  return OK;
}
G GdipDrawImageRectRect(Gr *g, Img *p, float x, float y, float w, float h, float sx, float sy, float sw, float sh, int unit, const Attr *a, void *f, void *d) { if (!g) return BAD_PARAM; P v[3] = {{x, y}, {x + w, y}, {x, y + h}}; return draw_image(g, p, v, (R){sx, sy, sw, sh}, a); }
G GdipDrawImageRectRectI(Gr *g, Img *p, int x, int y, int w, int h, int sx, int sy, int sw, int sh, int unit, const Attr *a, void *f, void *d) { if (!g) return BAD_PARAM; return GdipDrawImageRectRect(g, p, x, y, w, h, sx, sy, sw, sh, unit, a, f, d); }
G GdipDrawImageRect(Gr *g, Img *p, float x, float y, float w, float h) { if (!g) return BAD_PARAM; if (!p) return BAD_PARAM; return GdipDrawImageRectRect(g, p, x, y, w, h, 0, 0, p->w, p->h, 2, NULL, NULL, NULL); }
G GdipDrawImageRectI(Gr *g, Img *p, int x, int y, int w, int h) { if (!g) return BAD_PARAM; return GdipDrawImageRect(g, p, x, y, w, h); }
G GdipDrawImage(Gr *g, Img *p, float x, float y) { if (!g) return BAD_PARAM; if (!p) return BAD_PARAM; return GdipDrawImageRect(g, p, x, y, p->w * 96 / p->dpix, p->h * 96 / p->dpiy); } // 그림에 적힌 해상도대로의 크기
G GdipDrawImageI(Gr *g, Img *p, int x, int y) { if (!g) return BAD_PARAM; return GdipDrawImage(g, p, x, y); }
G GdipDrawImagePointRect(Gr *g, Img *p, float x, float y, float sx, float sy, float sw, float sh, int unit) { if (!g) return BAD_PARAM; return GdipDrawImageRectRect(g, p, x, y, sw, sh, sx, sy, sw, sh, unit, NULL, NULL, NULL); }
G GdipDrawImagePointRectI(Gr *g, Img *p, int x, int y, int sx, int sy, int sw, int sh, int unit) { if (!g) return BAD_PARAM; return GdipDrawImagePointRect(g, p, x, y, sx, sy, sw, sh, unit); }
G GdipDrawImagePointsRect(Gr *g, Img *p, const P *v, int n, float sx, float sy, float sw, float sh, int unit, const Attr *a, void *f, void *d) { if (!g) return BAD_PARAM; return n == 3 ? draw_image(g, p, v, (R){sx, sy, sw, sh}, a) : NOT_DONE; }
G GdipDrawImagePointsRectI(Gr *g, Img *p, const Pt *v, int n, int sx, int sy, int sw, int sh, int unit, const Attr *a, void *f, void *d) { if (!g) return BAD_PARAM; P *q = points(v, n); u32 e = GdipDrawImagePointsRect(g, p, q, n, sx, sy, sw, sh, unit, a, f, d); release(q); return e; }
G GdipDrawImagePoints(Gr *g, Img *p, const P *v, int n) { if (!g) return BAD_PARAM; return p && n == 3 ? draw_image(g, p, v, (R){0, 0, p->w, p->h}, NULL) : BAD_PARAM; }
G GdipDrawImagePointsI(Gr *g, Img *p, const Pt *v, int n) { if (!g) return BAD_PARAM; P *q = points(v, n); u32 e = GdipDrawImagePoints(g, p, q, n); release(q); return e; }

// ---- 글자 ----

typedef struct { wch name[32]; int fixed; } Fam;
typedef struct { Fam f; float size; int style, unit; } Font;
typedef struct { u32 flags; int align, line, trim, key, nspan, span[32][2]; } Fmt;
static int STD found(const int *lf, const int *tm, u32 type, u32 arg) { put_text((wch *)arg, (const wch *)(lf + 7), 32); return 0; }
G GdipCreateFontFamilyFromName(const wch *n, void *col, Fam **o) {
  wch lf[46] = {0}, got[32] = {0}; u32 dc = GetDC(0);
  put_text(lf + 14, n, 32); ((u8 *)lf)[23] = 1; EnumFontFamiliesExW(dc, lf, found, (u32)got, 0); ReleaseDC(0, dc);
  *o = NULL;
  if (!got[0]) return NO_FAMILY;
  *o = alloc(sizeof(Fam)); put_text((*o)->name, n, 32);
  return OK;
}
static u32 generic(const wch *n, Fam **o) { *o = alloc(sizeof(Fam)); put_text((*o)->name, n, 32); return OK; }
G GdipGetGenericFontFamilySansSerif(Fam **o) { return generic(L"Microsoft Sans Serif", o); }
G GdipGetGenericFontFamilySerif(Fam **o) { return generic(L"Times New Roman", o); }
G GdipGetGenericFontFamilyMonospace(Fam **o) { return generic(L"Courier New", o); }
G GdipDeleteFontFamily(Fam *f) { release(f); return OK; }
G GdipCloneFontFamily(const Fam *f, Fam **o) { *o = twin(f, sizeof *f); return OK; }
G GdipGetFamilyName(const Fam *f, wch *o, u16 lang) { put_text(o, f->name, 32); return OK; }
G GdipIsStyleAvailable(const Fam *f, int s, int *o) { *o = 1; return OK; }
G GdipCreateFont(const Fam *f, float size, int style, int unit, Font **o) { if (!f || size <= 0) return BAD_PARAM; Font *t = *o = alloc(sizeof *t); t->f = *f; t->size = size; t->style = style; t->unit = unit; return OK; }
G GdipCreateFontFromLogfontW(u32 dc, const int *lf, Font **o) {
  Font *t = *o = alloc(sizeof *t); const u8 *b = (const u8 *)lf;
  put_text(t->f.name, (const wch *)(lf + 7), 32); t->unit = 2; t->style = (lf[4] >= 600) | (b[20] != 0) << 1 | (b[21] != 0) << 2 | (b[22] != 0) << 3;
  t->size = lf[0] < 0 ? -lf[0] : lf[0] ? lf[0] * 0.84f : 12;
  return OK;
}
G GdipCreateFontFromLogfontA(u32 dc, const int *lf, Font **o) { int w[23]; memcpy(w, lf, 28); MultiByteToWideChar(0, 0, (const char *)(lf + 7), -1, (wch *)(w + 7), 32); return GdipCreateFontFromLogfontW(dc, w, o); }
// from gdi32.dll
u32 K GetCurrentObject(u32, u32);
G GdipCreateFontFromDC(u32 dc, Font **o) { int lf[23]; if (!GetObjectW(GetCurrentObject(dc, 6), 92, lf)) return BAD_PARAM; return GdipCreateFontFromLogfontW(dc, lf, o); }
G GdipCloneFont(const Font *f, Font **o) { if (!f) return BAD_PARAM; *o = twin(f, sizeof *f); return OK; }
G GdipDeleteFont(Font *f) { if (!f) return BAD_PARAM; if (!f) return BAD_PARAM; release(f); return OK; }
G GdipGetFamily(const Font *f, Fam **o) { if (!f) return BAD_PARAM; *o = twin(&f->f, sizeof(Fam)); return OK; }
G GdipGetFontSize(const Font *f, float *o) { if (!f) return BAD_PARAM; *o = f->size; return OK; }
G GdipGetFontStyle(const Font *f, int *o) { if (!f) return BAD_PARAM; *o = f->style; return OK; }
G GdipGetFontUnit(const Font *f, int *o) { if (!f) return BAD_PARAM; *o = f->unit; return OK; }
static float pixels(const Font *f) { return f->size * (f->unit == 3 ? 96 / 72.0f : f->unit == 4 ? 96 : f->unit == 5 ? 96 / 300.0f : f->unit == 6 ? 96 / 25.4f : 1); }
static u32 real_font(const Font *f, float scale) { int lf[23] = {-MAX(near(pixels(f) * scale), 1), 0, 0, 0, f->style & 1 ? 700 : 400}; u8 *b = (u8 *)lf; b[20] = f->style >> 1 & 1; b[21] = f->style >> 2 & 1; b[22] = f->style >> 3 & 1; b[23] = 1; put_text((wch *)(lf + 7), f->f.name, 32); return CreateFontIndirectW(lf); }
G GdipGetLogFontW(const Font *f, Gr *g, void *o) { if (!f) return BAD_PARAM; u32 h = real_font(f, 1); GetObjectW(h, 92, o); DeleteObject(h); return OK; }
G GdipGetLogFontA(const Font *f, Gr *g, void *o) { if (!f) return BAD_PARAM; int w[23]; GdipGetLogFontW(f, g, w); memcpy(o, w, 28); WideCharToMultiByte(0, 0, (wch *)(w + 7), -1, (char *)o + 28, 32, NULL, NULL); return OK; }
static void metrics(const Font *f, int *tm) { u32 dc = CreateCompatibleDC(0), h = real_font(f, 1), o = SelectObject(dc, h); GetTextMetricsW(dc, tm); SelectObject(dc, o); DeleteObject(h); DeleteDC(dc); }
G GdipGetFontHeight(const Font *f, Gr *g, float *o) { if (!f) return BAD_PARAM; int tm[16]; metrics(f, tm); *o = tm[0] + tm[4]; return OK; }
G GdipGetFontHeightGivenDPI(const Font *f, float dpi, float *o) { if (!f) return BAD_PARAM; GdipGetFontHeight(f, NULL, o); *o = *o * dpi / 96; return OK; }
static u32 em(const Fam *f, int style, int which, u16 *o) { Font t = {*f, 2048, style, 2}; int tm[16]; metrics(&t, tm); *o = which == 0 ? 2048 : which == 1 ? tm[1] : which == 2 ? tm[2] : tm[0] + tm[4]; return OK; }
G GdipGetEmHeight(const Fam *f, int s, u16 *o) { return em(f, s, 0, o); }
G GdipGetCellAscent(const Fam *f, int s, u16 *o) { return em(f, s, 1, o); }
G GdipGetCellDescent(const Fam *f, int s, u16 *o) { return em(f, s, 2, o); }
G GdipGetLineSpacing(const Fam *f, int s, u16 *o) { return em(f, s, 3, o); }
static int STD count_font(const int *lf, const int *tm, u32 type, wch **list) { int n = 0; for (; list[n]; n++) if (same(list[n], (const wch *)(lf + 7))) return 1; if (n < 255) list[n] = copy_of((const wch *)(lf + 7)); return 1; }
G GdipNewInstalledFontCollection(void **o) { static wch *all[256]; if (!all[0]) { wch lf[46] = {0}; ((u8 *)lf)[23] = 1; u32 dc = GetDC(0); EnumFontFamiliesExW(dc, lf, count_font, (u32)all, 0); ReleaseDC(0, dc); } *o = all; return OK; }
G GdipNewPrivateFontCollection(void **o) { *o = alloc(1024); return OK; }
G GdipDeletePrivateFontCollection(void **o) { release(*o); *o = NULL; return OK; }
// from gdi32.dll
u32 K AddFontMemResourceEx(const void *, u32, void *, u32 *);
int K AddFontResourceExW(const wch *, u32, void *);
int K GetFontResourceInfoW(const wch *, u32 *, void *, u32);
int K ZhFont(const void *, u32, u32, void *);
static void collect(wch **list, const wch *name) { int n = 0; for (; list[n]; n++) if (same(list[n], name)) return; if (n < 255) list[n] = copy_of(name); }
G GdipPrivateAddFontFile(wch **c, const wch *f) {
  u32 n = 0;
  if (!c || !f) return BAD_PARAM;
  if (!AddFontResourceExW(f, 0x10, NULL)) return NO_FILE;
  GetFontResourceInfoW(f, &n, NULL, 2);
  u8 *b = alloc(n + 1); GetFontResourceInfoW(f, &n, b, 2);
  for (u32 i = 0; i < n; i += 92) collect(c, (const wch *)(b + i + 28));
  release(b);
  return OK;
}
G GdipPrivateAddMemoryFont(wch **c, const void *b, int n) {
  u32 k; struct { int v[13]; wch name[192]; int spare[8]; } t;
  if (!c || !b || n <= 0) return BAD_PARAM;
  if (!AddFontMemResourceEx(b, n, NULL, &k)) return NO_FILE;
  for (u32 i = 0; i < k; i++) if (ZhFont(b, n, i, &t)) collect(c, t.name);
  return OK;
}
G GdipGetFontCollectionFamilyCount(wch **c, int *o) { for (*o = 0; c[*o]; ++*o); return OK; }
G GdipGetFontCollectionFamilyList(wch **c, int n, Fam **o, int *got) { for (*got = 0; *got < n && c[*got]; ++*got) generic(c[*got], &o[*got]); return OK; }
G GdipCreateStringFormat(u32 f, u16 lang, Fmt **o) { *o = alloc(sizeof(Fmt)); (*o)->flags = f; (*o)->trim = 1; return OK; }
G GdipStringFormatGetGenericDefault(Fmt **o) { return GdipCreateStringFormat(0, 0, o); }
G GdipStringFormatGetGenericTypographic(Fmt **o) { return GdipCreateStringFormat(0x6004, 0, o); }
G GdipCloneStringFormat(const Fmt *f, Fmt **o) { if (!f) return BAD_PARAM; *o = twin(f, sizeof *f); return OK; }
G GdipDeleteStringFormat(Fmt *f) { if (!f) return BAD_PARAM; release(f); return OK; }
#define KEEP(name, fld) G GdipSetStringFormat##name(Fmt *f, int v) { if (!f) return BAD_PARAM; f->fld = v; return OK; } G GdipGetStringFormat##name(Fmt *f, int *v) { if (!f) return BAD_PARAM; *v = f->fld; return OK; }
KEEP(Align, align) KEEP(LineAlign, line) KEEP(Trimming, trim) KEEP(HotkeyPrefix, key) KEEP(Flags, flags)
G GdipSetStringFormatTabStops(Fmt *f, float first, int n, const float *v) { if (!f) return BAD_PARAM; return OK; }
G GdipSetStringFormatDigitSubstitution(Fmt *f, u16 lang, int k) { if (!f) return BAD_PARAM; return OK; }
static u32 dt(const Fmt *f, int wide) { u32 v = 0x100; if (f) { v |= f->align == 1 ? 1 : f->align == 2 ? 2 : 0; if (f->flags & 1) v |= 0x20000; if (f->trim >= 3) v |= 0x8000; if (!f->key) v |= 0x800; if (f->key == 2) v |= 0x100000; } else v |= 0x800; if (wide && !(f && f->flags & 0x1000)) v |= 0x10; return v; }
G GdipMeasureString(Gr *g, const wch *s, int n, const Font *f, const R *r, const Fmt *m, R *o, int *chars, int *lines) { if (!g) return BAD_PARAM;
  if (!s || !f) return BAD_PARAM;
  if (n < 0) n = lenw(s);
  u32 dc = CreateCompatibleDC(0), h = real_font(f, 1), old = SelectObject(dc, h); int tm[16], pad = m && m->flags & 4 && m->flags & 0x2000 ? 0 : near(pixels(f) / 6);
  Rect q = {0, 0, r && r->w > 0 ? MAX(near(r->w) - 2 * pad, 1) : 0x7fff, 0};
  GetTextMetricsW(dc, tm);
  if (n) DrawTextW(dc, s, n, &q, dt(m, r && r->w > 0) | 0x400); else q = (Rect){0};
  SelectObject(dc, old); DeleteObject(h); DeleteDC(dc);
  float w = n ? q.r - q.l + 2 * pad : 0, t = q.b;
  if (r && r->w > 0) w = MIN(w, r->w);
  if (r && r->h > 0) t = MIN(t, r->h);
  if (o) { *o = (R){r ? r->x : 0, r ? r->y : 0, w, t}; if (r && m && m->align) o->x += (r->w - w) / (m->align == 1 ? 2 : 1); if (r && m && m->line) o->y += (r->h - t) / (m->line == 1 ? 2 : 1); }
  if (chars) *chars = n;
  if (lines) *lines = tm[0] ? near(t / tm[0]) : 0;
  return OK;
}
G GdipAddPathString(Path *, const wch *, int, const Fam *, int, float, const R *, const Fmt *);
G GdipDrawString(Gr *g, const wch *s, int n, const Font *f, const R *r, const Fmt *m, const Brush *b) { if (!g) return BAD_PARAM;
  if (!g || !s || !f || !b || !r) return BAD_PARAM;
  if (g->mem) return BUSY;
  if (n < 0) n = lenw(s);
  R z; M mt = place(g); Work w; float k = abs_(mt.m[3]) + abs_(mt.m[2]);
  GdipMeasureString(g, s, n, f, r, m, &z, NULL, NULL);
  if (!n || z.w <= 0) return OK;
  if (mt.m[1] || mt.m[2]) { // 돌리거나 기울인 글자는 테두리를 길로 만들어 칠한다
    Path t = {0}; u32 e = GdipAddPathString(&t, s, n, &f->f, f->style, pixels(f), r, m); int was = g->smooth; g->smooth = 4;
    if (!e) e = fill_path(g, b, &t, 1); g->smooth = was; path_free(&t); return e;
  }
  int pad = m && m->flags & 4 && m->flags & 0x2000 ? 0 : near(pixels(f) * k / 6);
  P a = at(&mt, r->w > 0 ? r->x : z.x, z.y); float wide_ = (r->w > 0 ? r->w : z.w) * k;
  if (r->w <= 0 && m && m->align) a.x -= (m->align == 1 ? z.w / 2 : z.w) * k; // 너비가 없으면 준 점을 기준으로 맞춘다
  Rect box = {near(a.x), near(a.y), near(a.x + wide_) + 1, near(a.y + z.h * k) + 2};
  if (g->clip.h) { Rect c; GetRgnBox(g->clip.h, &c); Rect t; if (!cross(&t, &box, &c)) return OK; }
  if (!open_(g, box, &w)) return OK;
  // 검은 바탕에 흰 글자를 그려, 그 밝기를 붓의 덮임으로 쓴다
  int cw = w.box.r - w.box.l, ch = w.box.b - w.box.t, info[10] = {40, cw, -ch, 1 | 32 << 16}; u32 *px, dc = CreateCompatibleDC(0), bm = CreateDIBSection(0, info, 0, (void **)&px, NULL, 0), ob = SelectObject(dc, bm), h = real_font(f, k), of = SelectObject(dc, h);
  Rect q = {box.l - w.box.l + pad, box.t - w.box.t, box.r - w.box.l - pad, box.b - w.box.t + 100}; Ink ink = {g, &w, b};
  SetTextColor(dc, 0xffffff); SetBkMode(dc, 1);
  DrawTextW(dc, s, n, &q, dt(m, r->w > 0));
  if (b->type != SOLID) { M t = then(&b->m, &mt); if (!back(&t, &ink.inv)) ink.inv = SAME; }
  u16 *cov = alloc(2 * cw + 2);
  for (int y = 0; y < ch; y++) { for (int x = 0; x < cw; x++) { u32 v = px[y * cw + x] >> 8 & 255; cov[x] = v + (v >> 7); } ink_span(&ink, w.box.t + y, w.box.l, w.box.r, cov); }
  release(cov); SelectObject(dc, of); SelectObject(dc, ob); DeleteObject(h); DeleteObject(bm); DeleteDC(dc);
  close_(g, &w);
  return OK;
}

// ---- 길의 크기와 안팎 ----

G GdipGetPathWorldBounds(const Path *p, R *o, const M *m, const Pen *pen) { if (!p) return BAD_PARAM;
  Path f = flatten(p, m ? m : &SAME); *o = (R){0};
  if (f.n) { P lo = f.v[0], hi = lo; for (int i = 1; i < f.n; i++) { lo.x = MIN(lo.x, f.v[i].x); lo.y = MIN(lo.y, f.v[i].y); hi.x = MAX(hi.x, f.v[i].x); hi.y = MAX(hi.y, f.v[i].y); } float w = pen ? pen->l.w / 2 : 0; *o = (R){lo.x - w, lo.y - w, hi.x - lo.x + 2 * w, hi.y - lo.y + 2 * w}; }
  path_free(&f);
  return OK;
}
G GdipGetPathWorldBoundsI(const Path *p, Rect *o, const M *m, const Pen *pen) { if (!p) return BAD_PARAM; R r; GdipGetPathWorldBounds(p, &r, m, pen); *o = (Rect){floor_(r.x), floor_(r.y), ceil_(r.w), ceil_(r.h)}; return OK; }
static int inside(const Path *f, int winding, float x, float y) {
  int c = 0;
  for (int i = 0, from = 0; i < f->n; i++) { int end = i + 1 == f->n || !(f->t[i + 1] & 7); P a = f->v[i], b = f->v[end ? from : i + 1]; if (end) from = i + 1; if ((a.y <= y) != (b.y <= y) && a.x + (y - a.y) * (b.x - a.x) / (b.y - a.y) > x) c += winding ? (a.y < b.y ? 1 : -1) : 1; }
  return winding ? c != 0 : c & 1;
}
G GdipIsVisiblePathPoint(const Path *p, float x, float y, Gr *g, int *o) { if (!p) return BAD_PARAM; Path f = flatten(p, &SAME); *o = inside(&f, p->fill, x, y); path_free(&f); return OK; }
G GdipIsVisiblePathPointI(const Path *p, int x, int y, Gr *g, int *o) { if (!p) return BAD_PARAM; return GdipIsVisiblePathPoint(p, x, y, g, o); }
G GdipIsOutlineVisiblePathPoint(const Path *p, float x, float y, const Pen *q, Gr *g, int *o) { if (!p) return BAD_PARAM; Path f = flatten(p, &SAME), w = widen(&f, &q->l, 1); *o = inside(&w, 1, x, y); path_free(&f); path_free(&w); return OK; }
G GdipIsOutlineVisiblePathPointI(const Path *p, int x, int y, const Pen *q, Gr *g, int *o) { if (!p) return BAD_PARAM; return GdipIsOutlineVisiblePathPoint(p, x, y, q, g, o); }
G GdipWidenPath(Path *p, const Pen *q, const M *m, float f) { if (!p) return BAD_PARAM; Path t = flatten(p, m ? m : &SAME), w = widen(&t, &q->l, 1); path_free(&t); path_free(p); w.fill = 1; *p = w; return OK; }

// ---- 그림 저장 ----
#include "gdipsave.h"

typedef struct { Guid codec, format; const wch *name, *dll, *desc, *ext, *mime; u32 flags, version, nsig, sig; const u8 *pat, *mask; } Codec;
#define CODEC(n) {0x557cf400 + n, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}}
#define FORMAT(n) {0xb96b3ca0 + n, 0x0728, 0x11d3, {0x9d, 0x7b, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}}
static const Codec CODECS[] = { // 앞의 넷은 저장도 할 수 있다
  {CODEC(0), FORMAT(0xb), L"Built-in BMP Codec", NULL, L"BMP", L"*.BMP;*.DIB;*.RLE", L"image/bmp", 0x10003, 1, 1, 2, "BM", "\xff\xff"},
  {CODEC(1), FORMAT(0xe), L"Built-in JPEG Codec", NULL, L"JPEG", L"*.JPG;*.JPEG;*.JPE;*.JFIF", L"image/jpeg", 0x10003, 1, 1, 2, "\xff\xd8", "\xff\xff"},
  {CODEC(2), FORMAT(0x10), L"Built-in GIF Codec", NULL, L"GIF", L"*.GIF", L"image/gif", 0x10003, 1, 1, 4, "GIF8", "\xff\xff\xff\xff"},
  {CODEC(6), FORMAT(0xf), L"Built-in PNG Codec", NULL, L"PNG", L"*.PNG", L"image/png", 0x10003, 1, 1, 4, "\x89PNG", "\xff\xff\xff\xff"},
  {CODEC(7), FORMAT(0x15), L"Built-in ICO Codec", NULL, L"ICO", L"*.ICO", L"image/x-icon", 0x10002, 1, 1, 4, "\0\0\1\0", "\xff\xff\xff\xff"},
};
static u32 list(int have, u32 n, u32 size, Codec *o) { if (n != have || size != have * sizeof(Codec)) return GENERIC; memcpy(o, CODECS, size); return OK; }
G GdipGetImageEncodersSize(u32 *n, u32 *size) { *n = 4; *size = 4 * sizeof(Codec); return OK; }
G GdipGetImageEncoders(u32 n, u32 size, Codec *o) { return list(4, n, size, o); }
G GdipGetImageDecodersSize(u32 *n, u32 *size) { *n = countof(CODECS); *size = sizeof CODECS; return OK; }
G GdipGetImageDecoders(u32 n, u32 size, Codec *o) { return list(countof(CODECS), n, size, o); }
static u32 crc(const u8 *b, u32 n) { u32 c = ~0u; while (n--) { c ^= *b++; for (int i = 0; i < 8; i++) c = c >> 1 ^ (c & 1 ? 0xedb88320 : 0); } return ~c; }
static u8 *big(u8 *p, u32 v) { for (int i = 24; i >= 0; i -= 8) *p++ = v >> i; return p; }
static u8 *chunk(u8 *p, const char *name, u32 n) { u8 *at = p + 4; big(p, n); memcpy(at, name, 4); return big(at + 4 + n, crc(at, n + 4)); } // 내용은 이미 자리에 있다
/** 저장할 바이트를 만든다. PNG는 줄이지 않고 그대로 담는다(PNG가 허락하는 방식이다). */
typedef struct { u32 n; struct { Guid id; u32 n, type; const u32 *v; } p[1]; } Params;
static u8 *encode(Img *p, const Guid *codec, const Params *set, u32 *size) {
  int w = p->w, h = p->h, clear = p->fmt & 0x40000;
  if (codec->a == 0x557cf400) {
    int row = (w * (clear ? 32 : 24) + 31) / 32 * 4; u8 *b = alloc(54 + row * h);
    *size = 54 + row * h; b[0] = 'B'; b[1] = 'M'; memcpy(b + 2, size, 4); b[10] = 54;
    int info[10] = {40, w, h, 1 | (clear ? 32 : 24) << 16, 0, row * h, 3780, 3780}; memcpy(b + 14, info, 40);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px_write(b + 54 + (h - 1 - y) * row, x, clear ? FARGB : F24, img_get(p, x, y), NULL, 0);
    return b;
  }
  if (codec->a == 0x557cf401) { int q = 75; for (u32 i = 0; set && i < set->n; i++) if (set->p[i].id.a == 0x1d5be4b5 && set->p[i].v) q = set->p[i].type == 1 ? *(const u8 *)set->p[i].v : set->p[i].type == 3 ? *(const u16 *)set->p[i].v : *set->p[i].v; return save_jpeg(p, q, size); }
  if (codec->a == 0x557cf402) return save_gif(p, size);
  if (codec->a != 0x557cf406) return NULL;
  int k = clear ? 4 : 3; u32 row = 1 + w * k, raw = row * h, nb = (raw + 65534) / 65535, z = 2 + raw + 5 * nb + 4; u8 *b = alloc(8 + 25 + 12 + z + 12), *o = b, *d; u8 *t = alloc(raw);
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { u32 c = img_get(p, x, y); d = t + y * row + 1 + x * k; d[0] = c >> 16; d[1] = c >> 8; d[2] = c; if (clear) d[3] = c >> 24; }
  memcpy(o, "\x89PNG\r\n\x1a\n", 8); o += 8;
  d = big(big(o + 8, w), h); d[0] = 8; d[1] = clear ? 6 : 2; o = chunk(o, "IHDR", 13);
  d = o + 8; *d++ = 0x78; *d++ = 1;
  for (u32 i = 0; i < raw; i += 65535) { u32 n = MIN(raw - i, 65535); *d++ = i + n == raw; *d++ = n; *d++ = n >> 8; *d++ = ~n; *d++ = ~n >> 8; memcpy(d, t + i, n); d += n; }
  u32 s = 1, r = 0; for (u32 i = 0; i < raw; i++) { s = (s + t[i]) % 65521; r = (r + s) % 65521; }
  big(d, r << 16 | s); o = chunk(o, "IDAT", z); o = chunk(o, "IEND", 0);
  release(t); *size = o - b;
  return b;
}
G GdipSaveImageToStream(Img *p, void *s, const Guid *codec, const void *q) { if (!p) return BAD_PARAM; u32 n; if (!p || !s || !codec) return BAD_PARAM; u8 *b = encode(p, codec, q, &n); if (!b) return UNKNOWN_IMAGE; CALL_(s, 4, b, n, NULL); release(b); return OK; }
G GdipSaveImageToFile(Img *p, const wch *f, const Guid *codec, const void *q) { if (!p) return BAD_PARAM;
  u32 n, h, put; if (!p || !f || !codec) return BAD_PARAM;
  u8 *b = encode(p, codec, q, &n); if (!b) return UNKNOWN_IMAGE;
  h = CreateFileW(f, 0x40000000, 0, NULL, 2, 0x80, 0);
  if (h != ~0u) { WriteFile(h, b, n, &put, NULL); CloseHandle(h); }
  release(b);
  return h == ~0u ? GENERIC : OK;
}
// .NET의 Stream은 COM 스트림이 아니라서, 바이트로 주고받는 문을 따로 둔다
G ZhLoadImage(const u8 *b, u32 n, Img **o) { return load(b, n, o); }
G ZhSaveImage(Img *p, const Guid *codec, const void *q, u8 **o, u32 *n) { if (!p) return BAD_PARAM; *o = encode(p, codec, q, n); return *o ? OK : UNKNOWN_IMAGE; }
G GdipGetEncoderParameterListSize(Img *p, const Guid *c, u32 *n) { if (!p) return BAD_PARAM; *n = 0; return NOT_DONE; }
#include "gdipmore.h"
u32 API GdipCreateHalftonePalette(void) { return GetStockObject(15); }
int API DllMain(void *h, u32 why, void *r) { return 1; }
