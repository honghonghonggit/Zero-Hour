// 투명하게 겹치기와 색 번지기. 속은 모두 gdi32에 있다.
#include "guigdi.h"
// from gdi32.dll
int K GdiGradientFill(u32, const void *, u32, const void *, u32, u32);
int API AlphaBlend(u32 d, int x, int y, int w, int h, u32 s, int sx, int sy, int sw, int sh, u32 f) { return GdiAlphaBlend(d, x, y, w, h, s, sx, sy, sw, sh, f); }
int API TransparentBlt(u32 d, int x, int y, int w, int h, u32 s, int sx, int sy, int sw, int sh, u32 c) { return GdiTransparentBlt(d, x, y, w, h, s, sx, sy, sw, sh, c); }
int API GradientFill(u32 d, const void *v, u32 n, const void *m, u32 k, u32 f) { return GdiGradientFill(d, v, n, m, k, f); }
int API DllMain(void *h, u32 why, void *r) { return 1; }
