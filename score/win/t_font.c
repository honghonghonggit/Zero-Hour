// 프로그램이 들고 온 글꼴: 메모리와 파일에서 올리기, 치수, 글자 번호, 테두리, 농담, 그리기, 내리기
#include <windows.h>
#include <stdio.h>
#include "font_data.h"
static HDC dc;
static unsigned sum(const void *p, unsigned n) { const unsigned char *b = p; unsigned s = 5381; while (n--) s = s * 33 + *b++; return s; }
static int CALLBACK each(const LOGFONTW *f, const TEXTMETRICW *t, DWORD type, LPARAM n) {
  const ENUMLOGFONTEXW *e = (const void *)f;
  printf("  목록 %ls 굵기 %ld 문자집합 %d 종류 %lu 높이 %ld\n", e->elfLogFont.lfFaceName, f->lfWeight, f->lfCharSet, type, t->tmHeight > 0 ? 1L : 0L);
  ++*(int *)n;
  return 1;
}
static void look(const wchar_t *name, const unsigned char *file, unsigned len) {
  HFONT f = CreateFontW(-20, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, NONANTIALIASED_QUALITY, 0, name), old = SelectObject(dc, f);
  wchar_t face[64]; TEXTMETRICW t; ABC abc[4]; INT w[4]; WORD g[6]; SIZE z;
  GetTextFaceW(dc, 64, face);
  GetTextMetricsW(dc, &t);
  printf("이름 %ls 높이 %ld 위 %ld 아래 %ld 안쪽 %ld 평균 %ld 굵기 %ld 기울임 %d 폭종류 %x\n", face, t.tmHeight, t.tmAscent, t.tmDescent, t.tmInternalLeading, t.tmAveCharWidth, t.tmWeight, t.tmItalic, t.tmPitchAndFamily & 7);
  GetCharABCWidthsW(dc, 'A', 'C', abc);
  for (int i = 0; i < 3; i++) printf("  %c: %d %u %d\n", 'A' + i, abc[i].abcA, abc[i].abcB, abc[i].abcC);
  GetCharWidth32W(dc, 'A', 'C', w); printf("  폭 %d %d %d\n", w[0], w[1], w[2]);
  GetGlyphIndicesW(dc, L"A BC\xac00?", 6, g, GGI_MARK_NONEXISTING_GLYPHS); printf("  번호 %d %d %d %d %d %d\n", g[0], g[1], g[2], g[3], g[4], g[5]);
  GetTextExtentPoint32W(dc, L"ABC A", 5, &z); printf("  길이 %ld %ld\n", z.cx, z.cy);
  GetTextExtentPointI(dc, g, 4, &z); printf("  번호로 잰 길이 %ld %ld\n", z.cx, z.cy);
  MAT2 same = {{0, 1}, {0, 0}, {0, 0}, {0, 1}}, twice = {{0, 2}, {0, 0}, {0, 0}, {0, 2}};
  static BYTE b[4096]; GLYPHMETRICS m;
  UINT kinds[] = {GGO_METRICS, GGO_BITMAP, GGO_GRAY2_BITMAP, GGO_GRAY4_BITMAP, GGO_GRAY8_BITMAP};
  for (int c = 'A'; c <= 'C'; c += 2) for (int i = 0; i < 5; i++) for (int k = 0; k < 2; k++) {
    memset(b, 0, sizeof b);
    DWORD need = GetGlyphOutlineW(dc, c, kinds[i], &m, 0, NULL, k ? &twice : &same), n = GetGlyphOutlineW(dc, c, kinds[i], &m, sizeof b, b, k ? &twice : &same);
    printf("  %c 모양 %u%s: %lu %lu 상자 %ux%u 자리 %ld,%ld 다음 %d,%d 합 %x\n", c, kinds[i], k ? " 두 배" : "", need, n, m.gmBlackBoxX, m.gmBlackBoxY, m.gmptGlyphOrigin.x, m.gmptGlyphOrigin.y, m.gmCellIncX, m.gmCellIncY, n && n < sizeof b ? sum(b, n) : 0);
  }
  DWORD n = GetGlyphOutlineW(dc, ' ', GGO_GRAY8_BITMAP, &m, 0, NULL, &same); printf("  빈칸 %lu 다음 %d\n", n, m.gmCellIncX);
  for (int c = 'A'; c <= 'C'; c++) {
    n = GetGlyphOutlineW(dc, c, GGO_NATIVE | GGO_UNHINTED, &m, sizeof b, b, &same);
    int parts = 0, area = 0;
    for (BYTE *p = b; p < b + n;) {
      TTPOLYGONHEADER *h = (void *)p;
      int fx = h->pfxStart.x.value, fy = h->pfxStart.y.value, x = fx, y = fy;
      for (BYTE *q = p + sizeof *h; q < p + h->cb;) {
        TTPOLYCURVE *k = (void *)q;
        int step = k->wType == TT_PRIM_LINE ? 1 : k->wType == TT_PRIM_QSPLINE ? 2 : 3;
        if (k->wType == TT_PRIM_LINE) for (int i = 0; i < k->cpfx; i += step) { int nx = k->apfx[i].x.value, ny = k->apfx[i].y.value; area += x * ny - nx * y; x = nx; y = ny; }
        else { x = k->apfx[k->cpfx - 1].x.value; y = k->apfx[k->cpfx - 1].y.value; }
        q += sizeof *k + (k->cpfx - 1) * sizeof(POINTFX);
      }
      area += x * fy - fx * y;
      parts++; p += h->cb;
    }
    printf("  %c 테두리 %d조각 넓이 %d\n", c, parts, c == 'B' ? 0 : area);
  }
  unsigned char *copy = malloc(len + 8);
  DWORD all = GetFontData(dc, 0, 0, NULL, 0), got = GetFontData(dc, 0, 0, copy, len);
  printf("  파일 %lu %lu %s\n", all, got, all == len && !memcmp(copy, file, len) ? "같음" : "다름");
  DWORD cmap = GetFontData(dc, 0x70616d63, 0, NULL, 0); got = GetFontData(dc, 0x70616d63, 4, copy, 20);
  printf("  cmap %lu %lu %x 없는 표 %lx\n", cmap, got, sum(copy, got), GetFontData(dc, 0x7a7a7a7a, 0, NULL, 0));
  static BYTE o[1024]; OUTLINETEXTMETRICW *q = (void *)o;
  n = GetOutlineTextMetricsW(dc, sizeof o, q);
  printf("  자세히 %d EM %u 위 %d 아래 %d 밑줄 %d %ls %ls\n", n > sizeof *q, q->otmEMSquare, q->otmAscent, q->otmDescent, q->otmsUnderscoreSize, (wchar_t *)(o + (size_t)q->otmpFamilyName), (wchar_t *)(o + (size_t)q->otmpFaceName));
  BITMAPINFO bi = {{sizeof bi.bmiHeader, 100, -30, 1, 32}}; DWORD *px;
  HBITMAP bm = CreateDIBSection(dc, &bi, 0, (void **)&px, 0, 0), ob = SelectObject(dc, bm);
  SetTextColor(dc, 0xffffff); SetBkMode(dc, TRANSPARENT);
  TextOutW(dc, 2, 3, L"AC A", 4); GdiFlush();
  int dots = 0; for (int i = 0; i < 3000; i++) dots += (px[i] & 0xffffff) == 0xffffff;
  unsigned s = 0; for (int i = 0; i < 3000; i++) s = s * 33 + ((px[i] & 0xffffff) != 0);
  printf("  그린 점 %d 합 %x\n", dots, s);
  memset(px, 0, 12000); WORD ids[2] = {2, 4}; ExtTextOutW(dc, 0, 0, ETO_GLYPH_INDEX, NULL, (wchar_t *)ids, 2, NULL); GdiFlush();
  s = 0; for (int i = 0; i < 3000; i++) s = s * 33 + ((px[i] & 0xffffff) != 0);
  printf("  번호로 그림 %x\n", s);
  SelectObject(dc, ob); DeleteObject(bm);
  SelectObject(dc, old); DeleteObject(f); free(copy);
  LOGFONTW lf = {0}; lf.lfCharSet = DEFAULT_CHARSET; wcscpy(lf.lfFaceName, name); int k = 0;
  EnumFontFamiliesExW(dc, &lf, (void *)each, (LPARAM)&k, 0);
  f = CreateFontW(25, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, name); old = SelectObject(dc, f);
  GetTextMetricsW(dc, &t); printf("  줄 높이로 만들기: %ld %ld %ld\n", t.tmHeight, t.tmAscent, t.tmDescent);
  DeleteObject(SelectObject(dc, old));
}
int main(void) {
  dc = CreateCompatibleDC(0);
  DWORD k = 0;
  HANDLE h = AddFontMemResourceEx((void *)TRUE_FONT, sizeof TRUE_FONT, NULL, &k);
  printf("메모리에서 %d %lu\n", h != 0, k);
  look(L"Zh Test True", TRUE_FONT, sizeof TRUE_FONT);
  printf("내리기 %d\n", RemoveFontMemResourceEx(h));
  wchar_t path[300]; GetTempPathW(260, path); wcscat(path, L"zh-test.otf");
  FILE *f = _wfopen(path, L"wb"); fwrite(CFF_FONT, 1, sizeof CFF_FONT, f); fclose(f);
  printf("파일에서 %d\n", AddFontResourceExW(path, FR_PRIVATE, 0));
  look(L"zh test cff", CFF_FONT, sizeof CFF_FONT);
  printf("파일 내리기 %d %d\n", RemoveFontResourceExW(path, FR_PRIVATE, 0), RemoveFontResourceExW(path, FR_PRIVATE, 0));
  k = 77; h = AddFontMemResourceEx("글꼴이 아님, 그냥 글자들입니다", 30, NULL, &k); printf("엉터리 %d\n", h != 0);
  printf("없는 파일 %d\n", AddFontResourceExW(L"C:\\nope.ttf", FR_PRIVATE, 0));
  DeleteFileW(path);
}
