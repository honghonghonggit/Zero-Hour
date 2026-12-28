// WIC: 점의 모양 바꾸기, 자르기, 돌리기, 줄이기, 색 판, 잠그기, PNG와 BMP로 썼다가 다시 읽기, 아이콘과 비트맵에서 만들기.
// 섞어서 줄이는 방식은 반올림이 저마다 달라 가까운지만 보고, 압축한 파일의 크기도 견주지 않는다.
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <wincodec.h>
#include <stdio.h>
static IWICImagingFactory *f;
static void hr(const char *n, HRESULT r) { printf("%s %08lx\n", n, (unsigned long)r); }
#define SRC(p) ((IWICBitmapSource *)(p))
static void show(const char *n, void *p, int bytes) {
  UINT w = 0, h = 0; GUID g = {0}; double x = 0, y = 0; BYTE b[256] = {0};
  HRESULT a = IWICBitmapSource_GetSize(SRC(p), &w, &h); IWICBitmapSource_GetPixelFormat(SRC(p), &g); IWICBitmapSource_GetResolution(SRC(p), &x, &y);
  HRESULT c = IWICBitmapSource_CopyPixels(SRC(p), NULL, bytes, bytes * h, b);
  printf("%s: %08lx %ux%u 모양 %d %.0f,%.0f %08lx |", n, (unsigned long)a, w, h, g.Data4[7], x, y, (unsigned long)c);
  for (int i = 0; i < bytes * h && i < 64; i++) printf("%s%02x", i % bytes ? "" : " ", b[i]);
  printf("\n");
}
static void to(const char *n, void *src, const GUID *g, int bytes) {
  IWICFormatConverter *c; IWICImagingFactory_CreateFormatConverter(f, &c);
  HRESULT e = IWICFormatConverter_Initialize(c, SRC(src), g, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom);
  if (e) hr(n, e); else show(n, c, bytes);
  IWICFormatConverter_Release(c);
}
static void round_trip(const GUID *box, const char *n, void *src, const GUID *fmt, int bytes) {
  IStream *s; CreateStreamOnHGlobal(NULL, TRUE, &s);
  IWICBitmapEncoder *e; hr("encoder", IWICImagingFactory_CreateEncoder(f, box, NULL, &e));
  hr("init", IWICBitmapEncoder_Initialize(e, s, WICBitmapEncoderNoCache));
  IWICBitmapFrameEncode *fr; hr("frame", IWICBitmapEncoder_CreateNewFrame(e, &fr, NULL));
  hr("frame init", IWICBitmapFrameEncode_Initialize(fr, NULL)); hr("size", IWICBitmapFrameEncode_SetSize(fr, 4, 2));
  GUID g = *fmt; hr("format", IWICBitmapFrameEncode_SetPixelFormat(fr, &g)); printf("받아 준 모양 %d\n", g.Data4[7]);
  BYTE px[64]; hr("copy", IWICBitmapSource_CopyPixels(SRC(src), NULL, bytes, bytes * 2, px));
  hr("write", IWICBitmapFrameEncode_WritePixels(fr, 2, bytes, bytes * 2, px));
  hr("frame commit", IWICBitmapFrameEncode_Commit(fr)); hr("commit", IWICBitmapEncoder_Commit(e));
  IWICBitmapFrameEncode_Release(fr); IWICBitmapEncoder_Release(e);
  IWICBitmapDecoder *d; hr("decoder", IWICImagingFactory_CreateDecoderFromStream(f, s, NULL, WICDecodeMetadataCacheOnDemand, &d));
  UINT k = 0; GUID b; IWICBitmapDecoder_GetFrameCount(d, &k); IWICBitmapDecoder_GetContainerFormat(d, &b); printf("%s 장수 %u 같은 상자 %d\n", n, k, IsEqualGUID(&b, box));
  IWICBitmapFrameDecode *r = NULL; hr("get", IWICBitmapDecoder_GetFrame(d, 0, &r)); show(n, r, bytes);
  IWICBitmapFrameDecode *none = NULL; IWICBitmapFrameDecode_Release(r); IWICBitmapDecoder_Release(d); IStream_Release(s);
}
int main(void) {
  SetConsoleOutputCP(65001); CoInitialize(NULL); setvbuf(stdout, NULL, _IONBF, 0);
  hr("factory", CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f));
  DWORD px[8] = {0xffff0000, 0xff00ff00, 0xff0000ff, 0xffffffff, 0x80402010, 0x00000000, 0xff123456, 0x40ff8000};
  IWICBitmap *b; hr("memory", IWICImagingFactory_CreateBitmapFromMemory(f, 4, 2, &GUID_WICPixelFormat32bppBGRA, 16, 32, (BYTE *)px, &b));
  show("원본", b, 16);
  to("BGR24", b, &GUID_WICPixelFormat24bppBGR, 12); to("BGR32", b, &GUID_WICPixelFormat32bppBGR, 16); to("PBGRA", b, &GUID_WICPixelFormat32bppPBGRA, 16); to("RGBA", b, &GUID_WICPixelFormat32bppRGBA, 16);
  void *q; hr("ask source", IWICBitmap_QueryInterface(b, &IID_IWICBitmapSource, &q)); IUnknown_Release((IUnknown *)q);
  hr("ask converter", IWICBitmap_QueryInterface(b, &IID_IWICFormatConverter, &q)); printf("%d\n", q == NULL);
  BYTE part[64] = {0}; WICRect r = {1, 0, 2, 2}; hr("part", IWICBitmap_CopyPixels(b, &r, 8, 16, part)); printf("%02x%02x%02x %02x%02x%02x\n", part[0], part[1], part[2], part[12], part[13], part[14]);
  WICRect out = {3, 0, 2, 2}; hr("outside", IWICBitmap_CopyPixels(b, &out, 8, 16, part)); hr("narrow", IWICBitmap_CopyPixels(b, NULL, 8, 64, part)); hr("small", IWICBitmap_CopyPixels(b, NULL, 16, 20, part));

  IWICBitmapClipper *c; IWICImagingFactory_CreateBitmapClipper(f, &c); hr("clip", IWICBitmapClipper_Initialize(c, SRC(b), &r)); show("자르기", c, 8); IWICBitmapClipper_Release(c);
  for (int k = 0; k < 1; k++) { static const int how[] = {16}; /* Wine은 위아래로 뒤집기만 한다 */ IWICBitmapFlipRotator *t; IWICImagingFactory_CreateBitmapFlipRotator(f, &t); hr("turn", IWICBitmapFlipRotator_Initialize(t, SRC(b), how[k])); show("돌리기", t, how[k] == 1 ? 8 : 16); IWICBitmapFlipRotator_Release(t); }
  IWICBitmapScaler *s; IWICImagingFactory_CreateBitmapScaler(f, &s); UINT w, h; hr("before", IWICBitmapScaler_GetSize(s, &w, &h)); hr("scale", IWICBitmapScaler_Initialize(s, SRC(b), 8, 1, WICBitmapInterpolationModeNearestNeighbor)); show("늘리기", s, 32); IWICBitmapScaler_Release(s);
  DWORD flat[16]; for (int i = 0; i < 16; i++) flat[i] = 0xff336699; IWICBitmap *fb; IWICImagingFactory_CreateBitmapFromMemory(f, 4, 4, &GUID_WICPixelFormat32bppBGRA, 16, 64, (BYTE *)flat, &fb);
  IWICImagingFactory_CreateBitmapScaler(f, &s); IWICBitmapScaler_Initialize(s, SRC(fb), 3, 2, WICBitmapInterpolationModeFant); show("고르게 줄이기", s, 12); IWICBitmapScaler_Release(s); IWICBitmap_Release(fb);

  IWICPalette *p; IWICImagingFactory_CreatePalette(f, &p); UINT n = 9; hr("count", IWICPalette_GetColorCount(p, &n)); printf("%u\n", n);
  WICColor col[256]; UINT got = 0; hr("custom", IWICPalette_InitializeCustom(p, (WICColor *)px, 4)); hr("colors", IWICPalette_GetColors(p, 256, col, &got)); printf("%u %08x %08x\n", got, col[0], col[3]);
  static const int kinds[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  for (int i = 0; i < 11; i++) { IWICPalette_InitializePredefined(p, kinds[i], FALSE); IWICPalette_GetColorCount(p, &n); WICBitmapPaletteType t; IWICPalette_GetType(p, &t); printf("판 %d: %u개 갈래 %d", kinds[i], n, t); IWICPalette_GetColors(p, 256, col, &got); for (int j = 0; j < got; j += got / 9 + 1) printf(" %08x", col[j]); printf(" %08x", col[got - 1]); IWICPalette_InitializePredefined(p, kinds[i], TRUE); IWICPalette_GetColors(p, 256, col, &got); printf(" / %u %08x", got, col[got - 1]); printf("\n"); }
  hr("bad kind", IWICPalette_InitializePredefined(p, 0, FALSE)); IWICPalette_Release(p);

  IWICBitmap *m; hr("blank", IWICImagingFactory_CreateBitmap(f, 3, 2, &GUID_WICPixelFormat24bppBGR, WICBitmapCacheOnLoad, &m));
  IWICBitmapLock *l; WICRect lr = {1, 1, 2, 1}; hr("lock", IWICBitmap_Lock(m, &lr, WICBitmapLockWrite, &l)); UINT stride = 0, size = 0; BYTE *data = NULL; IWICBitmapLock_GetStride(l, &stride); IWICBitmapLock_GetDataPointer(l, &size, &data); IWICBitmapLock_GetSize(l, &w, &h); printf("잠금 %u %u %ux%u\n", stride, size, w, h);
  for (int i = 0; i < 6; i++) data[i] = 0x11 * (i + 1); IWICBitmapLock_Release(l); IWICBitmap_SetResolution(m, 72, 144); show("잠가 쓰기", m, 9); IWICBitmap_Release(m);

  round_trip(&GUID_ContainerFormatPng, "PNG", b, &GUID_WICPixelFormat32bppBGRA, 16);
  IWICStream *st; hr("stream", IWICImagingFactory_CreateStream(f, &st)); BYTE junk[16] = "not an image!!"; hr("memory", IWICStream_InitializeFromMemory(st, junk, 16));
  char two[8] = {0}; ULONG rd; LARGE_INTEGER at; at.QuadPart = 4; hr("seek", IWICStream_Seek(st, at, STREAM_SEEK_SET, NULL)); hr("read", IWICStream_Read(st, two, 5, &rd)); printf("%lu [%s]\n", rd, two);
  IWICBitmapDecoder *d = (void *)1; hr("junk", IWICImagingFactory_CreateDecoderFromStream(f, (IStream *)st, NULL, 0, &d)); printf("%d\n", d == NULL); IWICStream_Release(st);
  hr("no file", IWICImagingFactory_CreateDecoderFromFilename(f, L"C:\\nothing-here.png", NULL, GENERIC_READ, 0, &d));

  BITMAPINFO bi = {{sizeof(BITMAPINFOHEADER), 4, -2, 1, 32}}; void *bits; HBITMAP hb = CreateDIBSection(0, &bi, 0, &bits, 0, 0); memcpy(bits, px, 32); IWICBitmap *z;
  hr("hbitmap", IWICImagingFactory_CreateBitmapFromHBITMAP(f, hb, 0, WICBitmapUseAlpha, &z)); show("HBITMAP", z, 16); IWICBitmap_Release(z);
  hr("ignore", IWICImagingFactory_CreateBitmapFromHBITMAP(f, hb, 0, WICBitmapIgnoreAlpha, &z)); show("투명도 빼고", z, 16); IWICBitmap_Release(z);
  HBITMAP mask = CreateBitmap(4, 2, 1, 1, NULL); ICONINFO ii = {TRUE, 0, 0, mask, hb}; HICON ic = CreateIconIndirect(&ii); hr("icon", IWICImagingFactory_CreateBitmapFromHICON(f, ic, &z)); show("아이콘", z, 16); IWICBitmap_Release(z);
  printf("남은 참조 %lu\n", IWICBitmap_Release(b));
  return 0;
}
