// 글을 문자 체계별로 나누고 자리를 잡는 usp10.dll. 글꼴은 양쪽이 달라서 폭은 GDI가 잰 값과 같은지로 견준다.
#include <windows.h>
#include <usp10.h>
#include <stdio.h>
static HDC dc;
static void items(const WCHAR *s, int n, int how) {
  SCRIPT_ITEM it[60]; int c = 0; SCRIPT_CONTROL sc = {0}; SCRIPT_STATE ss = {0};
  if (how == 2) ss.uBidiLevel = 1;
  HRESULT h = ScriptItemize(s, n, 59, how ? &sc : 0, how ? &ss : 0, it, &c);
  printf("%d %lx %d:", how, h, c);
  for (int i = 0; !h && i <= c; i++) { SCRIPT_ANALYSIS *a = &it[i].a; printf(" [%d s%d %d%d%d%d%d%d lv%d]", it[i].iCharPos, a->eScript, a->fRTL, a->fLayoutRTL, a->fLinkBefore, a->fLinkAfter, a->fLogicalOrder, a->fNoGlyphIndex, a->s.uBidiLevel); }
  puts("");
}
static void breaks(const WCHAR *s) {
  SCRIPT_LOGATTR la[80]; SCRIPT_ANALYSIS a = {1}; int n = lstrlenW(s); printf("break %lx ", ScriptBreak(s, n, &a, la));
  for (int i = 0; i < n; i++) printf("%x", la[i].fSoftBreak | la[i].fWhiteSpace << 1 | la[i].fCharStop << 2 | la[i].fWordStop << 3); puts("");
}
static void shape(const WCHAR *s, int rtl) {
  int n = lstrlenW(s), ng = 0; WORD g[80], cl[80], w[80]; SCRIPT_VISATTR va[80]; SCRIPT_CACHE sc = 0; SCRIPT_ITEM it[20]; int k; ABC abc; int adv[80], x, sum = 0; GOFFSET off[80]; SIZE z;
  ScriptItemize(s, n, 19, 0, 0, it, &k); SCRIPT_ANALYSIS a = it[0].a; a.fRTL = rtl; a.s.uBidiLevel = rtl;
  printf("pend %lx %d\n", ScriptShape(0, &sc, s, n, 80, &a, g, cl, va, &ng), sc != 0);
  printf("small %lx\n", ScriptShape(dc, &sc, s, n, n - 1, &a, g, cl, va, &ng));
  printf("shape %lx %d", ScriptShape(dc, &sc, s, n, 80, &a, g, cl, va, &ng), ng);
  GetGlyphIndicesW(dc, s, n, w, 0);
  for (int i = 0; i < ng; i++) printf(" %d,%d:%d%d%d%d", cl[i], g[cl[i]] == w[i], va[i].uJustification, va[i].fClusterStart, va[i].fDiacritic, va[i].fZeroWidth); puts("");
  printf("place %lx", ScriptPlace(dc, &sc, g, ng, va, &a, adv, off, &abc)); for (int i = 0; i < ng; i++) sum += adv[i];
  GetTextExtentPoint32W(dc, s, n, &z); printf(" %d %d\n", sum == abc.abcA + (int)abc.abcB + abc.abcC, *s == 10 ? 0 : sum - z.cx);
  // 폭을 정해진 값으로 바꿔 넣어 셈만 견준다
  for (int i = 0; i < ng; i++) adv[i] = 7 + i % 3; sum = 0; for (int i = 0; i < ng; i++) sum += adv[i];
  for (int i = -1; i <= n; i++) for (int t = 0; t < 2; t++) { x = -99; ScriptCPtoX(i, t, n, ng, cl, va, adv, &a, &x); printf(" %d", x); } puts("");
  for (int i = -3; i < sum + (rtl ? 0 : 4); i += 2) { int c = -99, t = -9; ScriptXtoCP(i, n, ng, cl, va, adv, &a, &c, &t); printf(" %d/%d", c, t); } puts("");
  int dx[80]; printf("%lx", ScriptGetLogicalWidths(&a, n, ng, adv, cl, va, dx)); for (int i = 0; i < n; i++) printf(" %d", dx[i]); puts("");
  long hh = 0; TEXTMETRICW tm; GetTextMetricsW(dc, &tm); printf("%lx %d\n", ScriptCacheGetHeight(dc, &sc, &hh), hh == tm.tmHeight);
  SCRIPT_FONTPROPERTIES fp = {sizeof fp}; printf("%lx %d %d\n", ScriptGetFontProperties(dc, &sc, &fp), fp.wgDefault, fp.iKashidaWidth); fp.cBytes = 3; printf("%lx\n", ScriptGetFontProperties(dc, &sc, &fp));
  printf("%lx %d\n", ScriptFreeCache(&sc), sc == 0);
}
static void line(const WCHAR *s, int f, int want) {
  SCRIPT_STRING_ANALYSIS a = 0; int n = lstrlenW(s); HRESULT h = ScriptStringAnalyse(dc, s, n, n * 3 / 2 + 16, -1, f, want, 0, 0, 0, 0, 0, &a);
  printf("line %x %lx\n", f, h); if (h) return; SIZE z; GetTextExtentPoint32W(dc, s, n, &z); const SIZE *p = ScriptString_pSize(a);
  printf(" size %d %d fit %d", p->cx == z.cx, p->cy == z.cy, *ScriptString_pcOutChars(a) == n);
  UINT o[80]; printf(" %lx", ScriptStringGetOrder(a, o)); for (int i = 0; i < n; i++) printf(" %u", o[i]); puts("");
  int dx[80], x = -5, ok = 1, at = 0; printf(" w %lx %lx", ScriptStringGetLogicalWidths(a, dx), ScriptStringValidate(a));
  for (int i = 0; i < n; i++) { HRESULT r = ScriptStringCPtoX(a, i, 0, &x); if (r || x != at) ok = 0; at += dx[i]; int c = -9, t = -9; ScriptStringXtoCP(a, x + 1, &c, &t); if (c != i || t) ok = 0; } printf(" ok %d all %d", ok, at == z.cx);
  int c, t; ScriptStringXtoCP(a, -4, &c, &t); printf(" %d/%d", c, t); ScriptStringXtoCP(a, 30000, &c, &t); printf(" %d/%d %lx\n", c == n, t, ScriptStringCPtoX(a, n + 5, 0, &x));
  printf(" out %lx", ScriptStringOut(a, 3, 3, 0, 0, 2, 4, 0)); ScriptStringFree(&a); puts("");
}
/** 한 줄을 통째로 맡겨 그린 그림이 TextOut으로 그린 그림과 같은가. 농담이 한 단계쯤 다른 것은 같은 그림으로 친다 */
static int ink(int how, const WCHAR *s) {
  BITMAPINFO bi = {{40, 300, -40, 1, 32}}; DWORD *px; HDC m = CreateCompatibleDC(0); HBITMAP b = CreateDIBSection(m, &bi, 0, (void **)&px, 0, 0); SelectObject(m, b); int n = lstrlenW(s), sum = 0;
  if (how) { SCRIPT_STRING_ANALYSIS a; ScriptStringAnalyse(m, s, n, 100, -1, SSA_GLYPHS, 0, 0, 0, 0, 0, 0, &a); ScriptStringOut(a, 5, 5, 0, 0, 0, 0, 0); ScriptStringFree(&a); } else TextOutW(m, 5, 5, s, n);
  for (int i = 0; i < 12000; i++) sum = sum * 31 + ((px[i] & 0xff) < 100); DeleteDC(m); DeleteObject(b); return sum;
}
int main(void) {
  const SCRIPT_PROPERTIES **p; int n; dc = GetDC(0); printf("%lx\n", ScriptGetProperties(&p, &n)); printf("%d\n", n);
  for (int i = 0; i < n; i++) printf("%d %08lx %08lx\n", i, ((DWORD *)p[i])[0], ((DWORD *)p[i])[1]);
  static const WCHAR *T[] = {L"Hello world", L"abc 123 def", L"12:30, 4.5%", L"a\nb\r\n\tc", L"한국어 text 日本語 ひらがな カタカナ", L"(foo) [bar] \"q\" 'x' -", L"abc \x05d0\x05d1 12 \x05d2 xyz", L"\x0627\x0644 abc", L"é ü Ω Я",
    L"☺→■", L"a-b_c@d.com", L"漢字、。「」", L"  lead", L"tail  ", L"x (\x05d0\x05d1) y", L"\x05d0 1,234.5 \x05d1", L"\x05d0-5 +7", L"\x0627 12 \x0661\x0662", L"one\ttwo\t3", 0};
  for (int i = 0; T[i]; i++) for (int c = 0; c < 3; c++) { printf("%d ", i); items(T[i], lstrlenW(T[i]), c); }
  items(L"a\0b", 3, 0); items(L"", 0, 0); SCRIPT_ITEM it[3]; int c; printf("%lx %lx\n", ScriptItemize(L"a1b2c3", 6, 3, 0, 0, it, &c), ScriptItemize(L"a", 1, 1, 0, 0, it, &c));
  const WCHAR *C[] = {L"abc", L"12", L"\x05d0", L"a1\x05d0", L"가", L"ก", L" ", L".", L"é", L"अ"};
  for (int i = 0; i < 10; i++) { for (int f = 0; f < 8; f++) printf("%lx", ScriptIsComplex(C[i], lstrlenW(C[i]), f)); puts(""); }
  static const BYTE lv[][8] = {{0, 0, 0, 0, 0, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1, 1}, {0, 1, 1, 0, 1, 2, 1, 0}, {1, 2, 2, 1, 1, 2, 3, 3}, {2, 2, 1, 1, 0, 0, 3, 3}};
  for (int i = 0; i < 5; i++) { int v[8], l[8]; printf("layout %lx", ScriptLayout(8, lv[i], v, l)); for (int j = 0; j < 8; j++) printf(" %d/%d", v[j], l[j]); puts(""); } printf("%lx\n", ScriptLayout(8, lv[0], 0, 0));
  breaks(L"Hello big world"); breaks(L"a  b, c. (d) e"); breaks(L"well-known up-to-date"); breaks(L"line\nnext"); breaks(L"日本語です。漢字"); breaks(L"it's 3.14 and $5"); breaks(L"http://a.b/c?d=e"); breaks(L"tab\there");
  shape(L"Hello world", 0); shape(L"abc de", 1); shape(L"12345", 0); shape(L"\n", 0); shape(L"한글 글자", 0);
  line(L"Hello world", SSA_GLYPHS, 0); line(L"abc 123, def", SSA_GLYPHS | SSA_BREAK, 0); line(L"일이삼 one 2", SSA_GLYPHS | SSA_FALLBACK, 0); line(L"***", SSA_GLYPHS | SSA_PASSWORD, 0); line(L"clip me", SSA_GLYPHS | SSA_CLIP, 5000);
  printf("ink %d %d %d\n", ink(0, L"Hello world") == ink(1, L"Hello world"), ink(0, L"a(b) 12, x") == ink(1, L"a(b) 12, x"), ink(0, L"가나 ab") == ink(1, L"가나 ab"));
  SCRIPT_DIGITSUBSTITUTE d; SCRIPT_CONTROL sc = {0}; SCRIPT_STATE ss = {0}; printf("%lx ", ScriptRecordDigitSubstitution(0x409, &d)); printf("%x %x %x %x ", d.NationalDigitLanguage, d.TraditionalDigitLanguage, d.DigitSubstitute, d.dwReserved); printf("%lx %lx %x\n", ScriptApplyDigitSubstitution(&d, &sc, &ss), *(DWORD *)&sc, *(WORD *)&ss);
}
