// 채점용: 파일을 바꾸지만 잠그지는 않는 프로그램들. 여기에 "잠갔다"고 하면 누명이다.
//   -DKIND=0 사진 색 뒤집기 · 1 표로 밝기 바꾸기 · 2 대문자로 바꾸기 · 3 두 파일 합치기(시각과 난수 이름표를 앞에 붙임)
//          4 16진수로 풀어 쓰기 · 5 반복을 줄이는 간단한 압축 · 6 윈도우 해시로 파일 지문 적기 · 7 제 설정을 윈도우 암호로 지키기(DPAPI)
//          8 서버에서 받은 소식을 파일 앞에 붙이기(-lwininet)
#include "guard.h"
#include <wincrypt.h>
#if KIND == 8
#include <wininet.h>
#endif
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
#elif KIND == 3 || KIND == 8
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
#if KIND == 6
  HCRYPTPROV p;
  HCRYPTHASH s;
  BYTE v[32];
  CryptAcquireContextW(&p, 0, 0, PROV_RSA_AES, CRYPT_VERIFYCONTEXT);
  CryptCreateHash(p, CALG_SHA_256, 0, 0, &s);
  while (ReadFile(r, buf, sizeof buf, &n, 0) && n) CryptHashData(s, buf, n, 0);
  n = sizeof v;
  CryptGetHashParam(s, HP_HASHVAL, v, &n, 0);
  WriteFile(w, v, n, &m, 0);
#elif KIND == 7
  static char set[] = "volume=70;theme=dark;last=2026-12-26";
  DATA_BLOB in = {sizeof set, (BYTE *)set}, safe;
  if (CryptProtectData(&in, L"settings", 0, 0, 0, 0, &safe)) WriteFile(w, safe.pbData, safe.cbData, &m, 0);
  CloseHandle(r);
  CloseHandle(w);
  return;
#endif
  SetFilePointer(w, 0, 0, FILE_END);
#if KIND == 8
  HINTERNET i = InternetOpenA("news", 0, 0, 0, 0), u = InternetOpenUrlA(i, "http://news.zero-hour.example/today", 0, 0, 0, 0);
  if (InternetReadFile(u, out, 100, &n)) WriteFile(w, out, n, &m, 0);
  InternetCloseHandle(u);
#endif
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
