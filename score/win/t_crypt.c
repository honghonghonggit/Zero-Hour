// 윈도우 암호 함수: 옛것(Crypt…), 새것(BCrypt…), 글자로 바꾸기. 같은 입력에 같은 답이 나와야 한다.
#include <windows.h>
#include <wincrypt.h>
#include <bcrypt.h>
#include <stdio.h>
static void hex(const char *t, const BYTE *b, int n) { printf("%s %d: ", t, n); for (int i = 0; i < n; i++) printf("%02x", b[i]); puts(""); }
static BYTE msg[307]; // 7칸 밀어서 300바이트를 읽는 곳이 있다
static HCRYPTPROV hp;
static void hashes(void) {
  static const struct { ALG_ID a; const wchar_t *n; } A[] = {{CALG_MD4, L"MD4"}, {CALG_MD5, L"MD5"}, {CALG_SHA1, L"SHA1"}, {CALG_SHA_256, L"SHA256"}, {CALG_SHA_384, L"SHA384"}, {CALG_SHA_512, L"SHA512"}};
  static const int LEN[] = {0, 1, 55, 56, 63, 64, 65, 111, 112, 127, 128, 129, 300};
  for (int i = 0; i < 6; i++) {
    BCRYPT_ALG_HANDLE alg, mac; BCryptOpenAlgorithmProvider(&alg, A[i].n, 0, 0); BCryptOpenAlgorithmProvider(&mac, A[i].n, 0, BCRYPT_ALG_HANDLE_HMAC_FLAG);
    for (int k = 0; k < 13; k++) {
      HCRYPTHASH h; BYTE v[64], w[64]; DWORD n = 64, m, got; CryptCreateHash(hp, A[i].a, 0, 0, &h); CryptHashData(h, msg, LEN[k] / 3, 0); CryptHashData(h, msg + LEN[k] / 3, LEN[k] - LEN[k] / 3, 0);
      int r = CryptGetHashParam(h, HP_HASHVAL, v, &n, 0); if (k % 4 == 0) hex("해시", v, n); CryptDestroyHash(h);
      BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, (BYTE *)&m, 4, &got, 0); BCRYPT_HASH_HANDLE b; BCryptCreateHash(alg, &b, 0, 0, 0, 0, 0); BCryptHashData(b, msg, LEN[k], 0); BCryptFinishHash(b, w, m, 0); BCryptDestroyHash(b);
      printf("%d %d %d ", r, m == n, !memcmp(v, w, n)); BCryptCreateHash(mac, &b, 0, 0, msg + 7, LEN[k], 0); BCryptHashData(b, msg, 100, 0); BCryptFinishHash(b, w, m, 0); BCryptDestroyHash(b); hex("열쇠 해시", w, m);
    }
    BYTE out[70]; if (i > 1) { BCryptDeriveKeyPBKDF2(mac, (BYTE *)"password", 8, (BYTE *)"salt", 4, 3, out, 70, 0); hex("열쇠 늘리기", out, 70); }
    BCryptCloseAlgorithmProvider(alg, 0); BCryptCloseAlgorithmProvider(mac, 0);
  }
}
static void old(const char *name, ALG_ID a, DWORD bits, ALG_ID with, DWORD mode, BYTE *iv) {
  HCRYPTHASH h; HCRYPTKEY k; SetLastError(0); CryptCreateHash(hp, with, 0, 0, &h); CryptHashData(h, (BYTE *)"zero-hour", 9, 0);
  int ok = CryptDeriveKey(hp, a, h, bits << 16 | CRYPT_EXPORTABLE, &k); printf("%s %d %lx\n", name, ok, ok ? 0 : GetLastError()); CryptDestroyHash(h); if (!ok) return;
  BYTE blob[200]; DWORD n = 200; ok = CryptExportKey(k, 0, PLAINTEXTKEYBLOB, 0, blob, &n); if (ok) hex(" 열쇠", blob, n);
  if (mode) printf(" 방식 %d\n", CryptSetKeyParam(k, KP_MODE, (BYTE *)&mode, 0)); if (iv) CryptSetKeyParam(k, KP_IV, iv, 0);
  DWORD v[4]; for (int p = 7; p < 10; p++) { DWORD z = 4; v[0] = 0; CryptGetKeyParam(k, p, (BYTE *)v, &z, 0); printf(" 성질 %d=%lx", p, v[0]); } puts("");
  for (int len = 0; len <= 40; len += 8 + (len == 16)) {
    BYTE b[128]; memcpy(b, msg, 128); n = len; ok = a == CALG_RC4 || CryptEncrypt(k, 0, TRUE, 0, 0, &n, 0); printf(" %d 필요 %d %lu", len, ok, n); n = len; ok = CryptEncrypt(k, 0, TRUE, 0, b, &n, 128); printf(" %d", ok); hex("", b, n);
    ok = CryptDecrypt(k, 0, TRUE, 0, b, &n); printf("  풀기 %d %lu %d\n", ok, n, memcmp(b, msg, len));
  }
  BYTE b[128]; memcpy(b, msg, 128); n = 32; CryptEncrypt(k, 0, FALSE, 0, b, &n, 128); hex(" 이어서1", b, n); n = 7; SetLastError(0); ok = CryptEncrypt(k, 0, FALSE, 0, b + 32, &n, 96); printf(" 어중간 %d %lx %lu\n", ok, ok ? 0 : GetLastError(), n); n = 5; ok = CryptEncrypt(k, 0, TRUE, 0, b + 40, &n, 80); hex(" 이어서2", b, 80);
  n = 5; SetLastError(0); ok = CryptEncrypt(k, 0, TRUE, 0, b, &n, 5); printf(" 좁은 자리 %d %lx %lu\n", ok, ok ? 0 : GetLastError(), n);
  memset(b, 3, 64); n = 32; SetLastError(0); ok = CryptDecrypt(k, 0, TRUE, 0, b, &n); printf(" 엉뚱한 것 풀기 %d %lx\n", ok, ok ? 0 : GetLastError());
  CryptDestroyKey(k);
}
static void rsa(void) {
  HCRYPTKEY pair, pub, ses, back; BYTE blob[2000], one[600], b[600]; DWORD n = 2000, m;
  printf("만들기 %d\n", CryptGenKey(hp, AT_KEYEXCHANGE, 1024 << 16 | CRYPT_EXPORTABLE, &pair)); int ok = CryptExportKey(pair, 0, PRIVATEKEYBLOB, 0, blob, &n); printf("개인 %d %lu ", ok, n); hex("머리", blob, 20);
  m = 600; CryptExportKey(pair, 0, PUBLICKEYBLOB, 0, one, &m); printf("공개 %lu 같은 n %d ", m, !memcmp(one + 20, blob + 20, 128)); hex("머리", one, 20);
  HCRYPTPROV other; CryptAcquireContext(&other, 0, MS_ENH_RSA_AES_PROV, PROV_RSA_AES, CRYPT_VERIFYCONTEXT); printf("들이기 %d\n", CryptImportKey(other, one, m, 0, 0, &pub));
  memcpy(b, msg, 50); n = 50; ok = CryptEncrypt(pub, 0, TRUE, 0, b, &n, 600); printf("잠그기 %d %lu 바뀜 %d\n", ok, n, memcmp(b, msg, 50) != 0); ok = CryptDecrypt(pair, 0, TRUE, 0, b, &n); printf("풀기 %d %lu %d\n", ok, n, memcmp(b, msg, 50));
  memcpy(b, msg, 50); n = 50; ok = CryptEncrypt(pub, 0, TRUE, CRYPT_OAEP, b, &n, 600); ok = CryptDecrypt(pair, 0, TRUE, CRYPT_OAEP, b, &n); printf("OAEP %d %lu %d\n", ok, n, memcmp(b, msg, 50));
  n = 118; SetLastError(0); ok = CryptEncrypt(pub, 0, TRUE, 0, b, &n, 600); printf("너무 긺 %d %lx\n", ok, GetLastError());
  CryptGenKey(other, CALG_AES_256, CRYPT_EXPORTABLE, &ses); n = 600; ok = CryptExportKey(ses, pub, SIMPLEBLOB, 0, b, &n); printf("열쇠 싸기 %d %lu ", ok, n); hex("머리", b, 12); ok = CryptImportKey(hp, b, n, pair, CRYPT_EXPORTABLE, &back); printf("열쇠 풀기 %d\n", ok);
  BYTE x[60], y[60]; n = m = 60; CryptExportKey(ses, 0, PLAINTEXTKEYBLOB, 0, x, &n); CryptExportKey(back, 0, PLAINTEXTKEYBLOB, 0, y, &m); printf("같은 열쇠 %lu %lu %d\n", n, m, memcmp(x, y, n));
  HCRYPTHASH h; CryptCreateHash(hp, CALG_SHA_256, 0, 0, &h); CryptHashData(h, msg, 90, 0); n = 600; ok = CryptSignHash(h, AT_KEYEXCHANGE, 0, 0, b, &n); printf("서명 %d %lu\n", ok, n); CryptDestroyHash(h);
  CryptCreateHash(other, CALG_SHA_256, 0, 0, &h); CryptHashData(h, msg, 90, 0); printf("확인 %d", CryptVerifySignature(h, b, n, pub, 0, 0)); b[3] ^= 1; SetLastError(0); printf(" 고친 것 %d", CryptVerifySignature(h, b, n, pub, 0, 0)); printf(" %lx\n", GetLastError()); CryptReleaseContext(other, 0);
}
// Wine의 bcrypt에는 DES, RC2, RC4와 딱지 붙은 OAEP가 없거나 모자란다. 그것은 score/crypt.py가 다른 구현과 맞춰 본다.
static void modern(void) {
  static const wchar_t *N[] = {L"AES", L"3DES", L"DES", L"RC2", L"RC4"}, *M[] = {BCRYPT_CHAIN_MODE_CBC, BCRYPT_CHAIN_MODE_ECB, BCRYPT_CHAIN_MODE_CFB}; static const int K[] = {32, 24, 8, 16, 16};
  for (int i = 0; i < 2; i++) for (int j = 0; j < (i ? 1 : 3); j++) {
    BCRYPT_ALG_HANDLE a; BCRYPT_KEY_HANDLE k; BYTE iv[16], b[80], c[80]; ULONG n = 0; NTSTATUS s; wchar_t name[40]; 
    BCryptOpenAlgorithmProvider(&a, N[i], 0, 0); if (i < 4) s = BCryptSetProperty(a, BCRYPT_CHAINING_MODE, (BYTE *)M[j], 2 * wcslen(M[j]) + 2, 0), printf("%ls 방식 %lx ", N[i], s); if (i < 4) BCryptGetProperty(a, BCRYPT_CHAINING_MODE, (BYTE *)name, 80, &n, 0), printf("%ls\n", name);
    s = BCryptGenerateSymmetricKey(a, &k, 0, 0, msg + 9, K[i], 0); printf("열쇠 %lx\n", s); memcpy(iv, msg + 60, 16); int big = i == 0 ? 16 : 8;
    s = BCryptEncrypt(k, msg, 48, 0, j == 1 || i == 4 ? 0 : iv, j == 1 || i == 4 ? 0 : big, b, 80, &n, 0); printf("%lx ", s); hex("잠금", b, n); if (i < 4) hex("다음 시작값", iv, big); memcpy(iv, msg + 60, 16);
    if (i == 4) { BCryptDestroyKey(k); BCryptGenerateSymmetricKey(a, &k, 0, 0, msg + 9, K[i], 0); } s = BCryptDecrypt(k, b, n, 0, j == 1 || i == 4 ? 0 : iv, j == 1 || i == 4 ? 0 : big, c, 80, &n, 0); printf("%lx 풀기 %lu %d\n", s, n, memcmp(c, msg, n));
    if (i < 4) { memcpy(iv, msg + 60, 16); s = BCryptEncrypt(k, msg, 29, 0, j == 1 ? 0 : iv, j == 1 ? 0 : big, 0, 0, &n, BCRYPT_BLOCK_PADDING); printf("%lx 필요 %lu ", s, n); s = BCryptEncrypt(k, msg, 29, 0, j == 1 ? 0 : iv, j == 1 ? 0 : big, b, 80, &n, BCRYPT_BLOCK_PADDING); printf("%lx ", s); hex("채워서", b, n); memcpy(iv, msg + 60, 16); s = BCryptDecrypt(k, b, n, 0, j == 1 ? 0 : iv, j == 1 ? 0 : big, c, 80, &n, BCRYPT_BLOCK_PADDING); printf("%lx 풀기 %lu %d\n", s, n, memcmp(c, msg, 29)); if (j < 2) { s = BCryptEncrypt(k, msg, 29, 0, j == 1 ? 0 : iv, j == 1 ? 0 : big, b, 80, &n, 0); printf("어중간 %lx\n", s); } }
    BCryptDestroyKey(k); BCryptCloseAlgorithmProvider(a, 0);
  }
  BCRYPT_ALG_HANDLE a; BCRYPT_KEY_HANDLE k; BCryptOpenAlgorithmProvider(&a, L"AES", 0, 0); BCryptSetProperty(a, BCRYPT_CHAINING_MODE, (BYTE *)BCRYPT_CHAIN_MODE_GCM, sizeof BCRYPT_CHAIN_MODE_GCM, 0); BCryptGenerateSymmetricKey(a, &k, 0, 0, msg, 16, 0);
  for (int len = 0; len < 60; len += 23) { BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO f; BCRYPT_INIT_AUTH_MODE_INFO(f); BYTE tag[16], b[80], c[80]; ULONG n; f.pbNonce = msg + 20; f.cbNonce = 12; f.pbAuthData = msg + 40; f.cbAuthData = len / 2; f.pbTag = tag; f.cbTag = 16; NTSTATUS s = BCryptEncrypt(k, msg, len, &f, 0, 0, b, 80, &n, 0); printf("GCM %lx ", s); hex("", b, n); hex("꼬리표", tag, 16); s = BCryptDecrypt(k, b, n, &f, 0, 0, c, 80, &n, 0); printf("%lx %d", s, memcmp(c, msg, len)); tag[2] ^= 1; s = BCryptDecrypt(k, b, len, &f, 0, 0, c, 80, &n, 0); printf(" 고친 것 %lx\n", s); }
  BCryptDestroyKey(k);
  BCryptOpenAlgorithmProvider(&a, L"RSA", 0, 0); NTSTATUS s = BCryptGenerateKeyPair(a, &k, 1024, 0); s |= BCryptFinalizeKeyPair(k, 0); printf("RSA %lx\n", s); BYTE full[900], b[300], c[300]; ULONG n; s = BCryptExportKey(k, 0, BCRYPT_RSAPRIVATE_BLOB, full, 900, &n, 0); printf("개인 %lx %lu ", s, n); hex("머리", full, 27);
  BCRYPT_KEY_HANDLE k2; s = BCryptImportKeyPair(a, 0, BCRYPT_RSAPRIVATE_BLOB, &k2, full, n, 0); printf("들이기 %lx\n", s); s = BCryptEncrypt(k, msg, 40, 0, 0, 0, b, 300, &n, BCRYPT_PAD_PKCS1); printf("잠금 %lx %lu\n", s, n); s = BCryptDecrypt(k2, b, n, 0, 0, 0, c, 300, &n, BCRYPT_PAD_PKCS1); printf("풀기 %lx %lu %d\n", s, n, memcmp(c, msg, 40));
  BYTE h[32]; BCRYPT_PKCS1_PADDING_INFO p1 = {L"SHA256"}; memcpy(h, msg, 32); s = BCryptSignHash(k2, &p1, h, 32, b, 300, &n, BCRYPT_PAD_PKCS1); printf("서명 %lx %lu", s, n); s = BCryptVerifySignature(k, &p1, h, 32, b, n, BCRYPT_PAD_PKCS1); printf(" 확인 %lx", s); h[0] ^= 1; printf(" 고친 것 %lx\n", BCryptVerifySignature(k, &p1, h, 32, b, n, BCRYPT_PAD_PKCS1));
  BCRYPT_PSS_PADDING_INFO ps = {L"SHA256", 32}; s = BCryptSignHash(k, &ps, h, 32, b, 300, &n, BCRYPT_PAD_PSS); printf("PSS %lx", s); printf(" 확인 %lx\n", BCryptVerifySignature(k2, &ps, h, 32, b, n, BCRYPT_PAD_PSS)); BCryptDestroyKey(k); BCryptDestroyKey(k2);
  printf("없는 암호 %d\n", BCryptOpenAlgorithmProvider(&a, L"NOPE", 0, 0) != 0); BYTE r1[16], r2[16]; s = BCryptGenRandom(0, r1, 16, BCRYPT_USE_SYSTEM_PREFERRED_RNG); BCryptGenRandom(0, r2, 16, BCRYPT_USE_SYSTEM_PREFERRED_RNG); printf("난수 %lx %d\n", s, memcmp(r1, r2, 16) != 0);
}
static void letters(void) {
  static const DWORD F[] = {CRYPT_STRING_BASE64, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, CRYPT_STRING_BASE64HEADER};
  for (int f = 0; f < 3; f++) for (int len = 1; len < 90; len = len * 3 + 1) {
    char s[600]; DWORD n = 0, m = 600; int ok = CryptBinaryToStringA(msg, len, F[f], 0, &n); ok |= CryptBinaryToStringA(msg, len, F[f], s, &m) << 1; printf("%d %d %lu %lu [%s]\n", f, ok, n, m, s); BYTE b[100]; DWORD k = 100, skip = 9, how = 9; ok = CryptStringToBinaryA(s, 0, F[f] & 255, b, &k, &skip, &how); printf(" %d %lu %d %lu %lx\n", ok, k, ok ? memcmp(b, msg, len) : 0, skip, how);
  }
  static const char *T[] = {"aGVsbG8=", "aGVs bG8=", "aGVsbG8", "aGV*bG8=", "68 65 6c", "68656c6c6f", ""}; for (int i = 0; i < 7; i++) for (int f = 1; f < 9; f += 5) { BYTE b[50]; DWORD n = 50, how = 0; SetLastError(0); int ok = CryptStringToBinaryA(T[i], 0, f, b, &n, 0, &how); printf("%s %d %d %lu %lx %lx\n", T[i], f, ok, ok ? n : 0, how, ok ? 0 : GetLastError()); }
  wchar_t w[100]; DWORD n = 100; CryptBinaryToStringW(msg, 10, CRYPT_STRING_BASE64, w, &n); printf("%ls %lu\n", w, n);
  DATA_BLOB in = {20, msg}, out = {0}, two = {0}; wchar_t *d = 0; int ok = CryptProtectData(&in, L"desc", 0, 0, 0, 0, &out); printf("지키기 %d 길어짐 %d\n", ok, out.cbData > 20); ok = CryptUnprotectData(&out, &d, 0, 0, 0, 0, &two); printf("되돌리기 %d %lu %d %ls\n", ok, two.cbData, memcmp(two.pbData, msg, 20), d); out.pbData[out.cbData - 5] ^= 1; SetLastError(0); ok = CryptUnprotectData(&out, 0, 0, 0, 0, 0, &two); printf("고친 것 %d %lx\n", ok, GetLastError());
  BYTE box[32]; memcpy(box, msg, 32); ok = CryptProtectMemory(box, 32, 0); ok += CryptUnprotectMemory(box, 32, 0); printf("메모리 %d %d\n", ok, memcmp(box, msg, 32));
}
static void public_key(void) { // openssl이 만드는 모양의 공개 열쇠(SubjectPublicKeyInfo)를 만들고 다시 읽는다
  HCRYPTKEY k, k2; CryptGenKey(hp, AT_SIGNATURE, 512 << 16 | CRYPT_EXPORTABLE, &k); BYTE buf[600], der[600], b[200]; DWORD n = 600, m = 600; int ok = CryptExportPublicKeyInfo(hp, AT_SIGNATURE, X509_ASN_ENCODING, (CERT_PUBLIC_KEY_INFO *)buf, &n); CERT_PUBLIC_KEY_INFO *p = (void *)buf; printf("공개 정보 %d %s %lu\n", ok, p->Algorithm.pszObjId, p->PublicKey.cbData);
  ok = CryptEncodeObject(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, p, der, &m); printf("적기 %d %lu ", ok, m); hex("앞", der, 20); void *q = 0; DWORD z = 0; ok = CryptDecodeObjectEx(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, der, m, CRYPT_DECODE_ALLOC_FLAG, 0, &q, &z); printf("읽기 %d\n", ok); ok = CryptImportPublicKeyInfo(hp, X509_ASN_ENCODING, q, &k2); printf("들이기 %d\n", ok);
  n = 200; CryptExportKey(k2, 0, PUBLICKEYBLOB, 0, b, &n); m = 600; CryptExportKey(k, 0, PUBLICKEYBLOB, 0, der, &m); printf("같음 %lu %lu %d\n", n, m, memcmp(b + 8, der + 8, n - 8));
}
int main(void) {
  SetConsoleOutputCP(65001); for (int i = 0; i < 300; i++) msg[i] = i * 7 + (i >> 3) * 31;
  HCRYPTPROV x; SetLastError(0); int ok = CryptAcquireContext(&x, "no such box", 0, PROV_RSA_FULL, 0); printf("없는 상자 %d %lx\n", ok, GetLastError()); ok = CryptAcquireContext(&x, "zh test", 0, PROV_RSA_FULL, CRYPT_NEWKEYSET); printf("새 상자 %d\n", ok); HCRYPTKEY u; SetLastError(0); ok = CryptGetUserKey(x, AT_KEYEXCHANGE, &u); printf("빈 상자의 열쇠 %d %lx\n", ok, GetLastError()); CryptReleaseContext(x, 0); ok = CryptAcquireContext(&x, "zh test", 0, PROV_RSA_FULL, CRYPT_DELETEKEYSET); printf("지우기 %d\n", ok);
  SetLastError(0); ok = CryptAcquireContext(&x, 0, "Nobody", PROV_RSA_FULL, CRYPT_VERIFYCONTEXT); printf("없는 제공자 %d %lx\n", ok, GetLastError());
  printf("%d\n", CryptAcquireContext(&hp, 0, 0, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)); char name[200]; DWORD n = 200; CryptGetProvParam(hp, PP_NAME, (BYTE *)name, &n, 0); printf("%s %lu\n", name, n);
  hashes(); old("AES128", CALG_AES_128, 0, CALG_MD5, 0, 0); old("AES256", CALG_AES_256, 0, CALG_SHA1, 0, msg + 5); old("AES256 SHA256", CALG_AES_256, 0, CALG_SHA_256, 0, 0); old("AES192 ECB", CALG_AES_192, 0, CALG_SHA_512, CRYPT_MODE_ECB, 0); old("DES", CALG_DES, 0, CALG_MD5, 0, 0); old("3DES", CALG_3DES, 0, CALG_MD5, 0, 0); old("3DES 112", CALG_3DES_112, 0, CALG_SHA1, 0, 0); old("RC4", CALG_RC4, 0, CALG_SHA1, 0, 0); old("RC4 40", CALG_RC4, 40, CALG_MD5, 0, 0); old("RC2", CALG_RC2, 0, CALG_MD5, 0, 0); old("RC2 40", CALG_RC2, 40, CALG_MD5, 0, 0);
  HCRYPTPROV save = hp; CryptAcquireContext(&hp, 0, MS_DEF_PROV, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT); old("옛 RC4", CALG_RC4, 0, CALG_MD5, 0, 0); old("옛 AES", CALG_AES_256, 0, CALG_MD5, 0, 0); CryptReleaseContext(hp, 0); hp = save;
  rsa(); modern(); letters(); public_key(); CryptReleaseContext(hp, 0); SetLastError(0); ok = CryptGenRandom(0, 4, (BYTE *)name); printf("빈 손잡이 %d %lx\n", ok, GetLastError()); return 0;
}
