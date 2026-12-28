// DirectWrite: 프로그램이 들고 온 글꼴로 모음 만들기, 이름, 치수, 글자 번호, 표, 테두리, 농담 그림, gdi32와 오가기
#include <windows.h>
#include <dwrite.h>
#include <d2d1.h>
#include <stdio.h>
#include <algorithm>
#include <initializer_list>
using std::min;
using std::max;
#include "font_data.h"
static const unsigned char *data; static unsigned size;

// 메모리에 든 글꼴을 내주는 물건들. 하나씩만 쓰고 지우지 않으므로 참조 수는 세지 않는다
#define PLAIN(I) HRESULT WINAPI QueryInterface(REFIID g, void **p) override { if (g == __uuidof(IUnknown) || g == __uuidof(I)) { *p = this; return S_OK; } *p = NULL; return E_NOINTERFACE; } \
  ULONG WINAPI AddRef() override { return 2; } ULONG WINAPI Release() override { return 1; }
struct Stream : IDWriteFontFileStream {
  PLAIN(IDWriteFontFileStream)
  HRESULT WINAPI ReadFileFragment(void const **p, UINT64 at, UINT64 n, void **ctx) override { *ctx = NULL; *p = NULL; if (at + n > size) return E_FAIL; *p = data + at; return S_OK; }
  void WINAPI ReleaseFileFragment(void *) override {}
  HRESULT WINAPI GetFileSize(UINT64 *n) override { *n = size; return S_OK; }
  HRESULT WINAPI GetLastWriteTime(UINT64 *t) override { *t = 0; return S_OK; }
} stream;
struct Loader : IDWriteFontFileLoader {
  PLAIN(IDWriteFontFileLoader)
  HRESULT WINAPI CreateStreamFromKey(void const *, UINT32, IDWriteFontFileStream **p) override { *p = &stream; return S_OK; }
} loader;
struct Each : IDWriteFontFileEnumerator {
  PLAIN(IDWriteFontFileEnumerator)
  IDWriteFactory *f; int at;
  HRESULT WINAPI MoveNext(BOOL *yes) override { *yes = at++ < 1; return S_OK; }
  HRESULT WINAPI GetCurrentFontFile(IDWriteFontFile **p) override { return f->CreateCustomFontFileReference("k", 1, &loader, p); }
} each;
struct Maker : IDWriteFontCollectionLoader {
  PLAIN(IDWriteFontCollectionLoader)
  HRESULT WINAPI CreateEnumeratorFromKey(IDWriteFactory *f, void const *, UINT32, IDWriteFontFileEnumerator **p) override { each.f = f; each.at = 0; *p = &each; return S_OK; }
} maker;
// 테두리를 받아 적는 그림판. 선과 곡선을 몇 개로 나눴는지는 구현마다 달라도 되므로 넓이와 둘레 상자만 본다
struct Sink : IDWriteGeometrySink {
  double area; D2D1_POINT_2F at, first; float l, t, r, b; int figures;
  PLAIN(IDWriteGeometrySink)
  void go(D2D1_POINT_2F p) { area += (double)at.x * p.y - (double)at.y * p.x; at = p; see(p); }
  void see(D2D1_POINT_2F p) { l = min(l, p.x); r = max(r, p.x); t = min(t, p.y); b = max(b, p.y); }
  void WINAPI SetFillMode(D2D1_FILL_MODE) override {}
  void WINAPI SetSegmentFlags(D2D1_PATH_SEGMENT) override {}
  void WINAPI BeginFigure(D2D1_POINT_2F p, D2D1_FIGURE_BEGIN) override { at = first = p; see(p); figures++; }
  void WINAPI AddLines(const D2D1_POINT_2F *p, UINT n) override { while (n--) go(*p++); }
  void WINAPI AddBeziers(const D2D1_BEZIER_SEGMENT *z, UINT n) override {
    for (; n--; z++) { D2D1_POINT_2F a = at; for (int i = 1; i <= 16; i++) { float s = i / 16.0f, u = 1 - s; D2D1_POINT_2F p;
      p.x = u * u * u * a.x + 3 * u * u * s * z->point1.x + 3 * u * s * s * z->point2.x + s * s * s * z->point3.x;
      p.y = u * u * u * a.y + 3 * u * u * s * z->point1.y + 3 * u * s * s * z->point2.y + s * s * s * z->point3.y; go(p); } }
  }
  void WINAPI EndFigure(D2D1_FIGURE_END) override { go(first); }
  HRESULT WINAPI Close() override { return S_OK; }
};
static int whole(double v) { return v < 0 ? (int)(v - 0.5) : (int)(v + 0.5); }
static void text(const char *what, IDWriteLocalizedStrings *s) {
  WCHAR t[96] = L""; UINT32 n = 0, i = 9; BOOL yes = 0;
  s->FindLocaleName(L"en-us", &i, &yes); s->GetStringLength(0, &n); s->GetString(0, t, 96);
  printf("%s %u개 en-us %d/%u 길이 %u %ls\n", what, s->GetCount(), yes, i, n, t);
  printf("  좁은 자리 %lx 없는 번호 %lx\n", s->GetString(0, t, 2), s->GetString(5, t, 96));
  s->Release();
}
static void look() {
  IDWriteFactory *f = NULL; IUnknown *u;
  printf("공장 %lx\n", DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&f));
  printf("모르는 얼굴 %lx\n", f->QueryInterface(__uuidof(IDWriteFont), (void **)&u));
  f->RegisterFontFileLoader(&loader); f->RegisterFontCollectionLoader(&maker);

  IDWriteFontCollection *c = NULL; IDWriteFontFamily *fam = NULL; IDWriteFont *font = NULL; IDWriteLocalizedStrings *s; UINT32 i; BOOL yes;
  printf("모음 %lx", f->CreateCustomFontCollection(&maker, "x", 1, &c)); printf(" 이름 %u개\n", c->GetFontFamilyCount());
  c->GetFontFamily(0, &fam); fam->GetFamilyNames(&s); WCHAR name[64]; s->GetString(0, name, 64); text("이름", s);
  c->FindFamilyName(name, &i, &yes); printf("찾기 %d/%u", yes, i); c->FindFamilyName(L"No Such Font", &i, &yes); printf(" 없는 것 %d/%u\n", yes, i);
  fam->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font);
  printf("글꼴 굵기 %d 너비 %d 기울기 %d 기호 %d 흉내 %d\n", font->GetWeight(), font->GetStretch(), font->GetStyle(), font->IsSymbolFont(), font->GetSimulations());
  font->GetFaceNames(&s); text("모양 이름", s);
  for (int k : {(int)DWRITE_INFORMATIONAL_STRING_WIN32_FAMILY_NAMES, (int)DWRITE_INFORMATIONAL_STRING_FULL_NAME}) { s = NULL; font->GetInformationalStrings((DWRITE_INFORMATIONAL_STRING_ID)k, &s, &yes); printf("알림 %d 있음 %d\n", k, yes); if (s) text("  글", s); }
  for (UINT32 ch : {(UINT32)'A', (UINT32)'?', (UINT32)0xac00}) { font->HasCharacter(ch, &yes); printf("글자 %x 있음 %d\n", ch, yes); }

  IDWriteFontFace *face = NULL; font->CreateFontFace(&face);
  DWRITE_FONT_METRICS m; face->GetMetrics(&m);
  // 포스트스크립트 글꼴에 Wine 9.0은 1(트루타입)이라고 답한다. 파일을 살펴볼 때는 0이라고 하므로 우리는 0으로 맞췄다
  printf("얼굴 종류 %d 번호 %u 글자 %u개\n", data == CFF_FONT ? -1 : face->GetType(), face->GetIndex(), face->GetGlyphCount());
  printf("치수 단위 %u 위 %u 아래 %u 사이 %d 밑줄 %d/%u\n", m.designUnitsPerEm, m.ascent, m.descent, m.lineGap, m.underlinePosition, m.underlineThickness);
  UINT32 ask[] = {'A', 'B', 'C', ' ', '?', 0xac00}; UINT16 id[6]; face->GetGlyphIndices(ask, 6, id);
  printf("번호 %u %u %u %u %u %u\n", id[0], id[1], id[2], id[3], id[4], id[5]);
  DWRITE_GLYPH_METRICS g[4]; face->GetDesignGlyphMetrics(id, 4, g, FALSE);
  for (int k = 0; k < 4; k++) printf("  %c 왼 %d 폭 %u 오른 %d 위 %d 높이 %u 아래 %d 기준 %d\n", ask[k], g[k].leftSideBearing, g[k].advanceWidth, g[k].rightSideBearing, g[k].topSideBearing, g[k].advanceHeight, g[k].bottomSideBearing, g[k].verticalOriginY);
  for (const char *tag : {"head", "cmap", "glyf", "zzzz"}) { const void *p; UINT32 n = 0; void *ctx; face->TryGetFontTable(*(UINT32 *)tag, &p, &n, &ctx, &yes); unsigned sum = 0; for (UINT32 k = 0; yes && k < n; k++) sum = sum * 31 + ((BYTE *)p)[k]; printf("표 %s %d %u %x\n", tag, yes, n, sum); if (yes) face->ReleaseFontTable(ctx); }

  UINT32 files = 0; face->GetFiles(&files, NULL); IDWriteFontFile *file = NULL; UINT32 one = 1; face->GetFiles(&one, &file);
  DWRITE_FONT_FILE_TYPE ft; DWRITE_FONT_FACE_TYPE kind; UINT32 many; BOOL ok; file->Analyze(&ok, &ft, &kind, &many);
  printf("파일 %u개 됨 %d 종류 %d 얼굴 %d %u개\n", files, ok, ft, kind, many);
  IDWriteFontFace *again = NULL; printf("파일에서 얼굴 %lx", f->CreateFontFace(kind, 1, &file, 0, DWRITE_FONT_SIMULATIONS_NONE, &again)); printf(" 글자 %u개\n", again->GetGlyphCount());

  float adv[] = {20, 22, 24}; DWRITE_GLYPH_OFFSET off[] = {{0, 0}, {1, 3}, {0, 0}};
  for (int left = 0; left < 2; left++) {
    Sink k; k.area = 0; k.l = k.t = 1e9; k.r = k.b = -1e9; k.figures = 0;
    HRESULT h = face->GetGlyphRunOutline(32, id, adv, off, 3, FALSE, left, &k);
    printf("테두리 %lx 조각 %d 넓이(50점) %d 상자 %d,%d,%d,%d\n", h, k.figures, whole(k.area / 100), whole(k.l), whole(k.t), whole(k.r), whole(k.b));
  }
  DWRITE_GLYPH_RUN run = {face, 40, 3, id, adv, off, FALSE, 0};
  DWRITE_MATRIX turn = {0, 1, -1, 0, 5, 7};
  for (int k = 0; k < 3; k += 2) { // 번지지 않는 그림(k = 1)은 Wine 9.0이 끝나지 않아 견줄 수 없다
    IDWriteGlyphRunAnalysis *a = NULL; RECT r = {0}, no = {0};
    HRESULT h = f->CreateGlyphRunAnalysis(&run, 1, k == 2 ? &turn : NULL, k == 1 ? DWRITE_RENDERING_MODE_ALIASED : DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL, DWRITE_MEASURING_MODE_NATURAL, 10, 50, &a);
    DWRITE_TEXTURE_TYPE type = k == 1 ? DWRITE_TEXTURE_ALIASED_1x1 : DWRITE_TEXTURE_CLEARTYPE_3x1, other = k == 1 ? DWRITE_TEXTURE_CLEARTYPE_3x1 : DWRITE_TEXTURE_ALIASED_1x1;
    a->GetAlphaTextureBounds(type, &r); a->GetAlphaTextureBounds(other, &no);
    int each = k == 1 ? 1 : 3, w = r.right - r.left, high = r.bottom - r.top; BYTE *b = new BYTE[w * high * each + 1]; long sum = 0;
    HRESULT h2 = a->CreateAlphaTexture(type, &r, b, w * high * each), h3 = a->CreateAlphaTexture(type, &r, b, 3);
    for (int q = 0; q < w * high * each; q++) sum += b[q];
    // 번진 가장자리와 농담은 구현마다 다르다. 4점 단위의 자리와, 칠한 넓이가 테두리의 넓이와 맞는지만 적는다
    printf("그림 %lx %lx %lx 반대쪽 %d 자리 %ld,%ld,%ld,%ld 칠 %s\n", h, h2, h3, IsRectEmpty(&no), (r.left + 2) >> 2, (r.top + 2) >> 2, (r.right + 1) >> 2, (r.bottom + 1) >> 2, sum / 255 / each > 300 && sum / 255 / each < 1500 ? "맞음" : "틀림");
    delete[] b;
  }

  IDWriteGdiInterop *gdi = NULL; f->GetGdiInterop(&gdi);
  LOGFONTW lf = {}; lstrcpyW(lf.lfFaceName, L"Tahoma"); lf.lfHeight = -20; lf.lfWeight = 700; IDWriteFont *back = NULL;
  printf("LOGFONT에서 %lx", gdi->CreateFontFromLOGFONT(&lf, &back)); if (back) printf(" 굵기 %d", back->GetWeight()); puts("");
  LOGFONTW to; memset(&to, 9, sizeof to); BOOL sys; if (back) { gdi->ConvertFontToLOGFONT(back, &to, &sys); printf("LOGFONT로 높이 %ld 굵기 %ld 기울임 %d\n", to.lfHeight, to.lfWeight, !!to.lfItalic); }
  IDWriteBitmapRenderTarget *t = NULL; HDC dc = CreateCompatibleDC(0); IDWriteRenderingParams *p = NULL; f->CreateRenderingParams(&p);
  gdi->CreateBitmapRenderTarget(dc, 100, 60, &t); SIZE z; t->GetSize(&z); printf("그림판 %ld %ld 배율 %d\n", z.cx, z.cy, (int)t->GetPixelsPerDip());
  PatBlt(t->GetMemoryDC(), 0, 0, 100, 60, WHITENESS); RECT r; HRESULT h = t->DrawGlyphRun(10, 50, DWRITE_MEASURING_MODE_NATURAL, &run, p, RGB(255, 0, 0), &r);
  int red = 0, white = 0; for (int y = 0; y < 60; y++) for (int x = 0; x < 100; x++) { COLORREF q = GetPixel(t->GetMemoryDC(), x, y); red += q == RGB(255, 0, 0); white += q == RGB(255, 255, 255); }
  printf("그리기 %lx 빨강 %s 하양 %s\n", h, red > 200 ? "있음" : "없음", white > 3000 ? "있음" : "없음");
  t->Resize(30, 20); t->GetSize(&z); printf("줄인 그림판 %ld %ld\n", z.cx, z.cy);
}
int main() {
  data = TRUE_FONT; size = sizeof TRUE_FONT; puts("== 트루타입"); look();
  data = CFF_FONT; size = sizeof CFF_FONT; puts("== 포스트스크립트"); look();
}
