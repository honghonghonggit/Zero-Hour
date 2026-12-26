// score/crypt.py가 돌리는 견본. Wine과 견줄 수 없는 암호의 답을 적어, 파이썬 cryptography와 맞춰 보게 한다.
#include <windows.h>
#include <wincrypt.h>
#include <bcrypt.h>
#include <stdio.h>
static BYTE msg[256];
static void hex(const char *t, const BYTE *b, int n) { printf("%s ", t); for (int i = 0; i < n; i++) printf("%02x", b[i]); puts(""); }
int main(void) {
  for (int i = 0; i < 256; i++) msg[i] = i * 7 + (i >> 3) * 31; hex("msg", msg, 256);
  static const struct { const wchar_t *alg; const wchar_t *mode; const char *name; int key, iv; } T[] = {{L"3DES", BCRYPT_CHAIN_MODE_ECB, "3des-ecb", 24, 0}, {L"DES", BCRYPT_CHAIN_MODE_CBC, "des-cbc", 8, 8}, {L"DES", BCRYPT_CHAIN_MODE_ECB, "des-ecb", 8, 0}, {L"RC2", BCRYPT_CHAIN_MODE_CBC, "rc2-cbc", 16, 8}, {L"RC4", 0, "rc4", 16, 0}, {L"AES", BCRYPT_CHAIN_MODE_CFB, "aes-cfb8", 24, 16}};
  for (int i = 0; i < 6; i++) { BCRYPT_ALG_HANDLE a; BCRYPT_KEY_HANDLE k; BYTE iv[16], b[100]; ULONG n; BCryptOpenAlgorithmProvider(&a, T[i].alg, 0, 0); if (T[i].mode) BCryptSetProperty(a, BCRYPT_CHAINING_MODE, (BYTE *)T[i].mode, 2 * wcslen(T[i].mode) + 2, 0); BCryptGenerateSymmetricKey(a, &k, 0, 0, msg + 100, T[i].key, 0); memcpy(iv, msg + 60, 16); BCryptEncrypt(k, msg, 48, 0, T[i].iv ? iv : 0, T[i].iv, b, 100, &n, 0); hex(T[i].name, b, n); }
  BCRYPT_ALG_HANDLE a; BCRYPT_KEY_HANDLE k; BCryptOpenAlgorithmProvider(&a, L"AES", 0, 0); BCryptSetProperty(a, BCRYPT_CHAINING_MODE, (BYTE *)BCRYPT_CHAIN_MODE_CCM, sizeof BCRYPT_CHAIN_MODE_CCM, 0); BCryptGenerateSymmetricKey(a, &k, 0, 0, msg, 16, 0);
  for (int len = 0; len < 50; len += 17) { BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO f; BCRYPT_INIT_AUTH_MODE_INFO(f); BYTE b[80]; ULONG n; f.pbNonce = msg + 20; f.cbNonce = 12; f.pbAuthData = msg + 40; f.cbAuthData = len; f.pbTag = b + len; f.cbTag = 16; BCryptEncrypt(k, msg, len, &f, 0, 0, b, len, &n, 0); hex("ccm", b, len + 16); }
  static const struct { const wchar_t *n; int k; } R[] = {{L"SHA1", 1024}, {L"SHA256", 1536}, {L"SHA512", 2048}}; BCryptOpenAlgorithmProvider(&a, L"RSA", 0, 0);
  for (int i = 0; i < 3; i++) {
    BYTE full[2000], b[300]; ULONG n; BCryptGenerateKeyPair(a, &k, R[i].k, 0); BCryptFinalizeKeyPair(k, 0); BCryptExportKey(k, 0, BCRYPT_RSAFULLPRIVATE_BLOB, full, 2000, &n, 0); hex("rsa", full, n);
    BCRYPT_OAEP_PADDING_INFO o = {R[i].n, (BYTE *)"label", 5}; BCryptEncrypt(k, msg, 40, &o, 0, 0, b, 300, &n, BCRYPT_PAD_OAEP); hex("oaep", b, n); BCryptEncrypt(k, msg, 40, 0, 0, 0, b, 300, &n, BCRYPT_PAD_PKCS1); hex("pkcs1", b, n);
    BCRYPT_PKCS1_PADDING_INFO p = {R[i].n}; int hn = i == 0 ? 20 : i == 1 ? 32 : 64; BCryptSignHash(k, &p, msg, hn, b, 300, &n, BCRYPT_PAD_PKCS1); hex("sign", b, n); BCRYPT_PSS_PADDING_INFO s = {R[i].n, 20}; BCryptSignHash(k, &s, msg, hn, b, 300, &n, BCRYPT_PAD_PSS); hex("pss", b, n);
  }
  HCRYPTPROV hp; HCRYPTKEY x, y; CryptAcquireContext(&hp, 0, 0, PROV_RSA_AES, CRYPT_VERIFYCONTEXT); BYTE blob[2000], der[2000]; DWORD n = 2000; CryptGenKey(hp, AT_KEYEXCHANGE, 1024 << 16 | 1, &x); CryptExportKey(x, 0, PRIVATEKEYBLOB, 0, blob, &n); hex("capi", blob, n); CryptGenKey(hp, CALG_AES_256, 1, &y); n = 2000; CryptExportKey(y, 0, PLAINTEXTKEYBLOB, 0, blob, &n); hex("key", blob + 12, 32); n = 2000; CryptExportKey(y, x, SIMPLEBLOB, 0, blob, &n); hex("wrapped", blob + 12, 128);
  BYTE info[600]; n = 600; CryptExportPublicKeyInfo(hp, AT_KEYEXCHANGE, X509_ASN_ENCODING, (void *)info, &n); n = 2000; CryptEncodeObject(X509_ASN_ENCODING, X509_PUBLIC_KEY_INFO, info, der, &n); hex("spki", der, n);
  static const struct { DWORD f; const char *n; } F[] = {{CRYPT_STRING_HEX, "hex"}, {CRYPT_STRING_HEXASCII, "hexascii"}, {CRYPT_STRING_HEXADDR, "hexaddr"}, {CRYPT_STRING_HEXASCIIADDR, "hexasciiaddr"}, {CRYPT_STRING_HEXRAW, "hexraw"}};
  for (int i = 0; i < 5; i++) { char s[600]; BYTE b[100]; DWORD m = 600, z = 100; CryptBinaryToStringA(msg, 43, F[i].f, s, &m); hex(F[i].n, (BYTE *)s, m); int ok = CryptStringToBinaryA(s, 0, F[i].f, b, &z, 0, 0); printf("back %d\n", ok && z == 43 && !memcmp(b, msg, 43)); z = 100; ok = CryptStringToBinaryA(s, 0, CRYPT_STRING_HEX_ANY, b, &z, 0, 0); printf("any %d\n", ok && z == 43 && !memcmp(b, msg, 43)); }
  return 0;
}
