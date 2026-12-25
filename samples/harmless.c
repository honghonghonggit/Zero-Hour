// 채점용: 파일을 바꾸지만 잠그지는 않는 프로그램들. 여기에 "잠갔다"고 하면 누명이다.
//   -DKIND=0 사진 색 뒤집기 · 1 표로 밝기 바꾸기 · 2 대문자로 바꾸기 · 3 두 파일 합치기(시각과 난수 이름표를 앞에 붙임)
//          4 16진수로 풀어 쓰기 · 5 반복을 줄이는 간단한 압축
#include "guard.h"
#include <wincrypt.h>
static unsigned char buf[4096], out[16384], lut[256];
__attribute__((noinline)) DWORD change(DWORD n) {
  DWORD m = 0;
  for (DWORD i = 0; i < n; i++) {
#if KIND == 0
    out[m++] = 255 - buf[i];
#elif KIND == 1
    out[m++] = lut[buf[i]];
#elif KIND == 2
    out[m++] = buf[i] >= 'a' && buf[i] <= 'z' ? buf[i] - 32 : buf[i];
#elif KIND == 3
    out[m++] = buf[i];
#elif KIND == 4
    out[m++] = "0123456789abcdef"[buf[i] >> 4], out[m++] = "0123456789abcdef"[buf[i] & 15];
#else
    unsigned char r = 1;
    while (r < 255 && i + 1 < n && buf[i + 1] == buf[i]) r++, i++;
    out[m++] = r, out[m++] = buf[i];
#endif
  }
  return m;
}
static void one(const WCHAR *from, const WCHAR *to) {
  HANDLE r = CreateFileW(from, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0), w = CreateFileW(to, GENERIC_WRITE, 0, 0, OPEN_ALWAYS, 0, 0);
  DWORD n, m;
  SetFilePointer(w, 0, 0, FILE_END);
#if KIND == 3
  HCRYPTPROV h;
  struct { DWORD tick, id[4]; } tag = {GetTickCount()};
  CryptAcquireContextW(&h, 0, 0, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT);
  CryptGenRandom(h, 16, (BYTE *)tag.id);
  WriteFile(w, &tag, sizeof tag, &m, 0);
#endif
  while (ReadFile(r, buf, sizeof buf, &n, 0) && n) WriteFile(w, out, change(n), &m, 0);
  CloseHandle(r);
  CloseHandle(w);
}
int WINAPI WinMain(HINSTANCE a, HINSTANCE b, LPSTR c, int d) {
  need_fake_pc();
  for (int i = 0; i < 256; i++) lut[i] = i * i / 255;
  one(HOME L"Photos\\a.bin", HOME L"Desktop\\out.bin");
  one(HOME L"Documents\\b.txt", HOME L"Desktop\\out.bin");
  return 0;
}
