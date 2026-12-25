// GDI+: 도형, 그림, 글자의 크기. 가장자리의 부드러운 정도는 구현마다 조금씩 달라서, 정해진 답이 있는 점과 값만 본다.
#include <windows.h>
#include <gdiplus.h>
#include <stdio.h>
using namespace Gdiplus;
using namespace Gdiplus::DllExports;

static GpBitmap *bmp; static GpGraphics *g;
static ARGB at(int x, int y) { ARGB c = 0; GdipBitmapGetPixel(bmp, x, y, &c); return c; }
static void fresh(int w, int h) { GdipCreateBitmapFromScan0(w, h, 0, PixelFormat32bppARGB, 0, &bmp); GdipGetImageGraphicsContext(bmp, &g); }
static void drop() { GdipDeleteGraphics(g); GdipDisposeImage(bmp); }
/** 색칠된 점들의 네모와 개수 */
static void box(const char *name) { int l = 99, t = 99, r = -1, b = -1, n = 0; UINT w, h; GdipGetImageWidth(bmp, &w); GdipGetImageHeight(bmp, &h); for (int y = 0; y < (int)h; y++) for (int x = 0; x < (int)w; x++) if (at(x, y) >> 24 > 127) { n++; if (x < l) l = x; if (x > r) r = x; if (y < t) t = y; if (y > b) b = y; } printf("%s %d,%d~%d,%d %d\n", name, l, t, r, b, n); }

static void shapes() {
  GpSolidFill *b; GpPen *p; GdipCreateSolidFill(0xff3366cc, &b); GdipCreatePen1(0xff112233, 1, UnitPixel, &p);
  fresh(40, 40); GdipFillRectangleI(g, b, 5, 6, 10, 12); box("네모"); printf("%08x %08x %08x\n", at(5, 6), at(14, 17), at(15, 18)); drop();
  fresh(40, 40); GdipDrawRectangleI(g, p, 5, 6, 10, 12); box("네모 테두리"); drop();
  fresh(40, 40); GdipDrawLineI(g, p, 3, 4, 20, 4); GdipDrawLineI(g, p, 30, 10, 30, 25); box("선"); drop();
  fresh(40, 40); GdipSetPenWidth(p, 4); GdipDrawLineI(g, p, 5, 10, 25, 10); box("굵은 선"); drop();
  fresh(40, 40); GpPointF v[] = {{0, 0}, {20, 0}, {20, 20}, {0, 20}}; GdipTranslateWorldTransform(g, 7, 3, MatrixOrderPrepend); GdipScaleWorldTransform(g, 0.5f, 1, MatrixOrderPrepend); GdipFillPolygon(g, b, v, 4, FillModeAlternate); box("옮긴 네모"); drop();
  fresh(40, 40); GdipSetClipRectI(g, 10, 10, 5, 5, CombineModeReplace); GdipFillRectangleI(g, b, 0, 0, 40, 40); box("자르기"); GdipSetClipRectI(g, 12, 12, 9, 9, CombineModeUnion); GdipFillRectangleI(g, b, 0, 0, 40, 40); box("자르기 합침"); drop();
  GdipSetSolidFillColor(b, 0x80ff0000); fresh(8, 8); GdipGraphicsClear(g, 0xff0000ff); GdipFillRectangleI(g, b, 2, 2, 3, 3); ARGB c = at(3, 3); printf("겹침 %d %d %08x\n", (int)(c >> 16 & 255) / 4, (int)(c & 255) / 4, at(0, 0)); drop();
  fresh(8, 8); GdipSetCompositingMode(g, CompositingModeSourceCopy); GdipFillRectangleI(g, b, 0, 0, 8, 8); printf("덮어쓰기 %08x\n", at(3, 3)); drop();
  GdipDeleteBrush(b); GdipDeletePen(p);
}
static void gradients() {
  GpLineGradient *l; GpPoint a(0, 0), b(100, 0); GdipCreateLineBrushI(&a, &b, 0xff000000, 0xffffffff, WrapModeTile, &l); fresh(100, 4); GdipFillRectangleI(g, l, 0, 0, 100, 4);
  for (int x = 0; x < 100; x += 20) printf("%d ", (int)((at(x, 1) & 255) + 4) / 8); puts(""); drop(); GdipDeleteBrush(l);
}
static void images() {
  GpBitmap *s, *c; GdipCreateBitmapFromScan0(4, 4, 0, PixelFormat32bppARGB, 0, &s); for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) GdipBitmapSetPixel(s, x, y, 0xff000000 | x * 60 << 16 | y * 60 << 8);
  fresh(20, 20); GdipSetInterpolationMode(g, InterpolationModeNearestNeighbor); GdipSetPixelOffsetMode(g, PixelOffsetModeHalf); GdipDrawImageRectI(g, s, 2, 2, 8, 8); box("늘린 그림"); printf("%08x %08x %08x\n", at(2, 2), at(5, 5), at(9, 9)); drop();
  fresh(20, 20); GdipDrawImageI(g, s, 3, 5); box("그대로"); printf("%08x %08x\n", at(3, 5), at(6, 8)); drop();
  for (int k = 0; k < 8; k++) { if (k == 5 || k == 7) continue; /* 이 둘은 문서의 설명(돌린 뒤 뒤집기)과 Wine이 서로 달라 비교에서 뺀다 */ GdipCloneBitmapAreaI(0, 0, 4, 3, PixelFormat32bppARGB, s, &c); GdipImageRotateFlip(c, (RotateFlipType)k); UINT w, h; ARGB p, q; GdipGetImageWidth(c, &w); GdipGetImageHeight(c, &h); GdipBitmapGetPixel(c, 0, 0, &p); GdipBitmapGetPixel(c, w - 1, h - 1, &q); printf("돌리기 %d %ux%u %08x %08x\n", k, w, h, p, q); GdipDisposeImage(c); }
  BitmapData d; GpRect r(1, 1, 2, 2); printf("%d ", GdipBitmapLockBits(s, &r, 3, PixelFormat24bppRGB, &d)); BYTE *p = (BYTE *)d.Scan0; printf("%d %02x%02x%02x ", d.Stride, p[0], p[1], p[2]); p[0] = 0x77; printf("%d ", GdipBitmapLockBits(s, &r, 1, PixelFormat24bppRGB, &d)); GdipBitmapUnlockBits(s, &d); ARGB q; GdipBitmapGetPixel(s, 1, 1, &q); printf("%08x\n", q);
  HBITMAP h; BITMAP bm; GdipCreateHBITMAPFromBitmap(s, &h, 0); GetObject(h, sizeof bm, &bm); printf("%ld %ld %d\n", bm.bmWidth, bm.bmHeight, bm.bmBitsPixel); GdipCreateBitmapFromHBITMAP(h, 0, &c); GdipBitmapGetPixel(c, 3, 2, &q); printf("%08x\n", q); GdipDisposeImage(c); DeleteObject(h);
  // 메모리에 저장했다가 다시 읽는다
  UINT n, z; GdipGetImageEncodersSize(&n, &z); ImageCodecInfo *i = (ImageCodecInfo *)malloc(z); GdipGetImageEncoders(n, z, i);
  for (UINT k = 0; k < n; k++) if (!wcscmp(i[k].MimeType, L"image/png") || !wcscmp(i[k].MimeType, L"image/bmp")) { IStream *m; CreateStreamOnHGlobal(0, TRUE, &m); int e = GdipSaveImageToStream(s, m, &i[k].Clsid, 0); LARGE_INTEGER o = {}; m->Seek(o, 0, 0); GUID f; int e2 = GdipCreateBitmapFromStream(m, &c); GdipBitmapGetPixel(c, 2, 3, &q); GdipGetImageRawFormat(c, &f); printf("%S %d %d %08x %lx\n", i[k].MimeType, e, e2, q & 0xffffff, f.Data1); GdipDisposeImage(c); m->Release(); }
  IStream *m; CreateStreamOnHGlobal(0, TRUE, &m); m->Write("not a picture", 13, 0); LARGE_INTEGER o = {}; m->Seek(o, 0, 0); printf("그림 아님 %d\n", GdipCreateBitmapFromStream(m, &c) != 0); m->Release();
  GpImageAttributes *t; ColorMatrix cm = {{{0, 1, 0, 0, 0}, {1, 0, 0, 0, 0}, {0, 0, 1, 0, 0}, {0, 0, 0, 1, 0}, {0, 0, 0, 0, 1}}}; GdipCreateImageAttributes(&t); GdipSetImageAttributesColorMatrix(t, ColorAdjustTypeDefault, TRUE, &cm, 0, ColorMatrixFlagsDefault); fresh(8, 8); GdipDrawImageRectRectI(g, s, 0, 0, 4, 4, 0, 0, 4, 4, UnitPixel, t, 0, 0); printf("색 바꾸기 %08x %08x\n", at(3, 0), at(0, 3)); drop(); GdipDisposeImageAttributes(t); GdipDisposeImage(s);
}
static void paths() {
  GpPath *p; INT n; GpRectF r; BOOL in; GdipCreatePath(FillModeAlternate, &p); GdipAddPathEllipseI(p, 10, 10, 20, 30); GdipGetPointCount(p, &n); printf("%d ", n); BYTE t[64]; GpPointF v[64]; GdipGetPathTypes(p, t, 64); GdipGetPathPoints(p, v, 64); for (int i = 0; i < n; i++) printf("%02x:%.1f,%.1f ", t[i], v[i].X, v[i].Y);
  GdipIsVisiblePathPoint(p, 20, 25, 0, &in); printf("%d ", in); GdipIsVisiblePathPoint(p, 11, 11, 0, &in); printf("%d\n", in);
  GdipResetPath(p); GdipAddPathLineI(p, 0, 0, 10, 0); GdipAddPathLineI(p, 10, 0, 10, 10); GdipClosePathFigure(p); GdipAddPathRectangleI(p, 20, 20, 5, 5); GdipGetPointCount(p, &n); GdipGetPathTypes(p, t, 64); for (int i = 0; i < n; i++) printf("%02x ", t[i]); GdipGetPathWorldBounds(p, &r, 0, 0); printf("%.0f %.0f %.0f %.0f\n", r.X, r.Y, r.Width, r.Height); GdipDeletePath(p);
  GpRegion *a, *b; GpRect q(0, 0, 10, 10), s(5, 5, 10, 10); GdipCreateRegionRectI(&q, &a); GdipCreateRegionRectI(&s, &b); fresh(30, 30);
  for (int k = 0; k < 6; k++) { GpRegion *c; GdipCloneRegion(a, &c); GdipCombineRegionRegion(c, b, (CombineMode)k); GpRectF z; GdipGetRegionBounds(c, g, &z); int hit = 0; for (int i = 0; i < 15; i++) { BOOL o; GdipIsVisibleRegionPointI(c, i, i, g, &o); hit = hit * 2 + o; } printf("%d %.0f %.0f %.0f %.0f %x\n", k, z.X, z.Y, z.Width, z.Height, hit); GdipDeleteRegion(c); }
  drop(); GdipDeleteRegion(a); GdipDeleteRegion(b);
  GpMatrix *m; REAL e[6]; GdipCreateMatrix2(1, 0, 0, 1, 5, 6, &m); GdipRotateMatrix(m, 90, MatrixOrderAppend); GdipScaleMatrix(m, 2, 3, MatrixOrderPrepend); GdipGetMatrixElements(m, e); for (int i = 0; i < 6; i++) printf("%.2f ", e[i]); GdipInvertMatrix(m); GdipGetMatrixElements(m, e); for (int i = 0; i < 6; i++) printf("%.3f ", e[i]); puts(""); GdipDeleteMatrix(m);
}
int main() {
  GdiplusStartupInput i; ULONG_PTR t; setvbuf(stdout, 0, _IOFBF, 65536); CoInitialize(0); printf("%d\n", GdiplusStartup(&t, &i, 0));
  shapes(); gradients(); images(); paths();
  GdiplusShutdown(t); return 0;
}
