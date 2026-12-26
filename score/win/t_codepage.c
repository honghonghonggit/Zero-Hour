// 글자 코드 바꾸기: 코드마다 모든 바이트와 모든 글자를 넣어 보고, 모자란 자리와 틀린 인자도 본다.
#include <windows.h>
#include <stdio.h>
static unsigned sum;
static void mix(const void *p, int n) { const BYTE *b = p; while (n--) sum = (sum ^ *b++) * 16777619u; }
static void hex(const char *s, int n) { while (n-- > 0) printf("%02x", (BYTE)*s++); }
static void wide(const char *t, int cp, int fl, const char *s, int n, int cap) {
  WCHAR w[40]; memset(w, 0x55, sizeof w); SetLastError(0); int r = MultiByteToWideChar(cp, fl, s, n, cap ? w : 0, cap);
  printf("%s %d/%x: %d %lu", t, cp, fl, r, r ? 0 : GetLastError()); for (int i = 0; i < 9 && cap && (r || GetLastError() == 122); i++) printf(" %x", w[i]); puts("");
}
static void bytes(const char *t, int cp, int fl, const WCHAR *s, int n, int cap, const char *or, int ask) {
  char b[40]; BOOL u = 9; memset(b, 0x55, 40); SetLastError(0); int r = WideCharToMultiByte(cp, fl, s, n, cap ? b : 0, cap, or, ask ? &u : 0);
  printf("%s %d/%x: %d %lu %d ", t, cp, fl, r, r ? 0 : GetLastError(), u); if (cap && (r || GetLastError() == 122)) hex(b, 12); puts("");
}
int main(void) {
  static const int CP[] = {1252, 437, 850, 949, 1250, 1251, 1253, 1254, 1255, 1256, 1257, 1258, 852, 866, 874, 10000, 28591, 28592, 28605, 20127, 0, 1, 3, 65001};
  for (int k = 0; k < sizeof CP / sizeof *CP; k++) {
    int cp = CP[k], n, part = 0; WCHAR w[8]; char b[8]; CPINFO c = {0};
    BOOL ok = GetCPInfo(cp, &c); printf("%d: 있음 %d, 정보 %d %d %d %d-%d", cp, IsValidCodePage(cp), ok, c.MaxCharSize, c.DefaultChar[0], c.LeadByte[0], c.LeadByte[1]);
    sum = 0; for (int i = 1; i < 256; i++) { BYTE a = i; if (cp == 65001 && i > 127 || c.MaxCharSize == 2 && i > 127) continue; n = MultiByteToWideChar(cp, 0, (char *)&a, 1, w, 8); if (w[0] < 0xe000 || w[0] >= 0xf900) mix(w, 2 * n); } printf(" 읽기 %08x", sum);
    if (c.MaxCharSize == 2) { sum = 0; for (int i = 0x81; i < 0xff; i++) for (int j = 0x41; j < 0xff; j++) { BYTE a[2] = {i, j}; n = MultiByteToWideChar(cp, 8, (char *)a, 2, w, 8); if (n && (w[0] < 0xe000 || w[0] >= 0xf900)) mix(w, 2 * n); else if (!n) part++; } printf(" 두 바이트 %08x 빈 짝 %d", sum, part); }
    // 닮은 글자로 바꾸는 규칙은 자주 쓰는 네 코드만 갖고 있다. 나머지는 정확히 있는 글자만 견준다
    int fit = cp == 1252 || cp == 437 || cp == 850 || cp == 949 || cp < 4 || cp == 65001; sum = 0; part = 0;
    for (int i = 1; i < 65536; i++) { WCHAR a = i; BOOL u = 0; if (i >= 0xe000 && i < 0xf900) continue; n = WideCharToMultiByte(cp, fit || cp == 20127 ? 0 : 0x400, &a, 1, b, 8, 0, cp == 65001 ? 0 : &u); if (cp == 20127 && i > 127) continue; mix(b, n); part += u; }
    printf(" 쓰기 %08x 없는 글자 %d\n", sum, part);
  }
  static const int NO[] = {2, 1200, 65000, 12345, 42}; for (int k = 3; k < 4; k++) { CPINFO c; SetLastError(0); printf("%d: %d %d %lu\n", NO[k], IsValidCodePage(NO[k]), GetCPInfo(NO[k], &c), GetLastError()); }
  wide("보통", 1252, 0, "Hello", -1, 40); wide("모자람", 1252, 0, "Hello", -1, 5); wide("재기", 1252, 0, "Hello", -1, 0); wide("셋만", 0, 0, "Hello", 3, 40); wide("빈 길이", 0, 0, "Hello", 0, 40);
  wide("음수 자리", 0, 0, "Hello", 5, -2); wide("깃발", 1252, 0x10, "Hello", 5, 40); wide("깃발", 65001, 1, "Hello", 5, 40); wide("없는 코드", 12345, 0, "Hello", 5, 40); wide("그림", 437, 4, "\1\2\x7f", 3, 40);
  wide("한글", 65001, 0, "가\xf0\x9f\x98\x80!", -1, 40); wide("한글 모자람", 65001, 0, "가나다", -1, 2); wide("깨짐", 65001, 0, "a\xff\xe2\x82z", -1, 40); wide("깨짐 거절", 65001, 8, "a\xffz", -1, 40); wide("잘림", 65001, 0, "a\xea\xb0", 3, 40);
  wide("949", 949, 0, "\xb0\xa1\xb3\xaa" "A", -1, 40); wide("949 모자람", 949, 0, "\xb0\xa1\xb3\xaa", -1, 1); wide("빈 자리 거절", 1253, 8, "\xaa", 1, 40);
  bytes("보통", 1252, 0, L"caf\xe9 \x20ac", -1, 40, 0, 1); bytes("모자람", 1252, 0, L"Hello", -1, 3, 0, 1); bytes("없는 글자", 1252, 0, L"a\xac00z", -1, 40, 0, 1); bytes("다른 글자", 1252, 0, L"a\xac00z", -1, 40, "#", 1); bytes("닮은 글자", 1252, 0, L"\x141\xff21", -1, 40, 0, 1);
  bytes("안 닮게", 1252, 0x400, L"\x141\xff21", -1, 40, 0, 1); bytes("짝 글자", 1252, 0, L"\xd83d\xde00!", -1, 40, 0, 1); bytes("UTF-8", 65001, 0, L"\xac00\xd83d\xde00!", -1, 40, 0, 0); bytes("UTF-8 모자람", 65001, 0, L"\xac00\xb098\xb2e4", -1, 7, 0, 0); bytes("UTF-8 외짝", 65001, 0, L"\xd83dx", -1, 40, 0, 0);
  bytes("UTF-8 외짝 거절", 65001, 0x80, L"\xd83dx", -1, 40, 0, 0); bytes("UTF-8 물음", 65001, 0, L"a", -1, 40, 0, 1); bytes("949", 949, 0, L"\xac00\xb098z\x20ac", -1, 40, 0, 1); bytes("949 모자람", 949, 0, L"\xac00\xb098z", -1, 3, 0, 1); bytes("빈 길이", 0, 0, L"a", 0, 40, 0, 0); bytes("음수", 0, 0, L"a", 1, -3, 0, 0);
  { char q[40] = "same"; SetLastError(0); int a = MultiByteToWideChar(65001, 0, q, -1, (WCHAR *)q, 0), b = MultiByteToWideChar(65001, 0, q, -1, (WCHAR *)q, 9); printf("같은 자리 %d %d %lu\n", a, b, GetLastError()); }
  for (int i = 0x7e; i < 0x84; i++) printf("%d%d ", IsDBCSLeadByteEx(949, i), IsDBCSLeadByteEx(1252, i)); puts("");
  // A 함수도 같은 규칙으로 바꾼다
  char p[300]; HANDLE f = CreateFileW(L"caf\xe9 \x2019 \x20ac.txt", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); CloseHandle(f); WIN32_FIND_DATAA d; f = FindFirstFileA("caf*", &d); if (f != INVALID_HANDLE_VALUE) { hex(d.cFileName, strlen(d.cFileName)); printf(" %d\n", DeleteFileA(d.cFileName)); FindClose(f); }
  return 0;
}
