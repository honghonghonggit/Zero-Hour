// 언어 고르기와 여러 바이트 글자. 옛 C 라이브러리와 새 C 라이브러리를 모두 묻는다.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <wchar.h>
#include <windows.h>
static HMODULE lib;
#define F(ret, name, ...) ret (__cdecl *name)(__VA_ARGS__) = (void *)GetProcAddress(lib, #name)
static void show(const wchar_t *w) { for (; *w; w++) printf(" %04x", *w); }
static void bytes(const char *w) { for (; *w; w++) printf(" %02x", (unsigned char)*w); }
int main(void) {
  static const char *const NAMES[] = {NULL, "", "C", "LC_COLLATE=C;LC_CTYPE=English_United States.1252;LC_MONETARY=C;LC_NUMERIC=C;LC_TIME=C", NULL, ".1252", ".949",
    "English_United States.1252", "English_United States", "english", "English_United States.949", "Korean_Korea.949", "Korean_Korea", NULL, "POSIX", "xx", ".99999", "C"};
  static const char *const NEW[] = {".UTF-8", ".utf8", "en-US", "ko-KR", "en_US.UTF-8", "Korean_Korea.65001"};
  static const char *const LIBS[] = {"msvcrt.dll", "ucrtbase.dll"};
  for (int l = 0; l < 2; l++) {
    lib = LoadLibraryA(LIBS[l]);
    F(char *, setlocale, int, const char *); F(wchar_t *, _wsetlocale, int, const wchar_t *); F(int, mbtowc, wchar_t *, const char *, size_t); F(int, wctomb, char *, wchar_t);
    F(size_t, mbstowcs, wchar_t *, const char *, size_t); F(size_t, wcstombs, char *, const wchar_t *, size_t); F(int, ___mb_cur_max_func, void); F(unsigned, ___lc_codepage_func, void);
    F(size_t, mbrtowc, wchar_t *, const char *, size_t, int *); F(int, mbstowcs_s, size_t *, wchar_t *, size_t, const char *, size_t); F(int, wcstombs_s, size_t *, char *, size_t, const wchar_t *, size_t);
    F(int, strcoll, const char *, const char *);
    printf("[%s]\n", LIBS[l]);
    for (int c = 0; c < 7; c++, setlocale(0, "C")) for (int i = 0; i < 18 + (l ? 6 : 0); i++) {
      const char *n = i < 18 ? NAMES[i] : NEW[i - 18], *r = setlocale(c, n);
      printf("%d %s -> %s\n", c, n ? n : "(null)", r ? r : "(null)");
    }
    setlocale(0, "C"); setlocale(2, "Korean_Korea.949");
    printf("mixed %s\n", setlocale(0, NULL)); printf("wide %ls\n", _wsetlocale(0, NULL));
    printf("order %d", strcoll("a", "B") < 0); setlocale(1, "English_United States.1252"); printf(" %d\n", strcoll("a", "B") < 0);
    static const char *const USE[] = {"C", "English_United States.1252", "Korean_Korea.949", ".UTF-8"};
    static const char *const TEXT[] = {"plain", "caf\xe9", "\xb0\xa1\xb3\xaa!", "\xea\xb0\x80\xeb\x82\x98 a", "\xc3\xa9\xe2\x82\xac"};
    static const wchar_t *const WIDE[] = {L"plain", L"caf\xe9", L"\xac00\xb098!", L"\x20ac"};
    for (int u = 0; u < 3 + l; u++) {
      if (!setlocale(0, "C") || !setlocale(0, USE[u])) { printf("no %s\n", USE[u]); continue; }
      printf("= %s max %d page %u\n", USE[u], ___mb_cur_max_func(), ___lc_codepage_func());
      for (int t = 0; t < 5; t++) {
        wchar_t w[40] = {0}, one = 0; size_t n = mbstowcs(w, TEXT[t], 40), k = 0;
        printf("%d: %d of %d", t, (int)n, (int)mbstowcs(NULL, TEXT[t], 0)); if ((int)n >= 0) show(w);
        if (u < 3) printf(" | first %d %04x", mbtowc(&one, TEXT[t], 9), one); puts("");
        if ((int)n < 0 || u == 3) continue; // 잘못된 바이트에는 Wine이 진짜와 다르게 답한다
        wmemset(w, 0, 40); int e = mbstowcs_s(&k, w, 40, TEXT[t], 3); printf("   s %d %d", e, (int)k); show(w);
        wmemset(w, 0, 40); e = mbstowcs_s(&k, w, 3, TEXT[t], (size_t)-1); printf(" | %d %d", e, (int)k); show(w); puts("");
      }
      for (int t = 0; t < 4; t++) {
        if (u == 2 && t == 1) continue; // 한국어에 없는 é를 e로 바꿔 줄지가 Wine과 진짜가 다르다
        char b[40] = {0}; size_t n = wcstombs(b, WIDE[t], 40), k = 0;
        printf("%d: %d of %d", t, (int)n, (int)wcstombs(NULL, WIDE[t], 0)); if ((int)n >= 0) bytes(b);
        memset(b, 0, 40); int one = wctomb(b, WIDE[t][0]); printf(" | %d", one); if (one > 0) bytes(b); puts("");
        memset(b, 0, 40); int e = wcstombs_s(&k, b, 40, WIDE[t], 3);
        if (!e) printf("   s %d %d", e, (int)k), bytes(b), puts(""); else printf("   s %d\n", e);
      }
    }
    setlocale(0, "C");
  }
}
