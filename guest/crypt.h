// 암호 기능의 약속. 계산은 모두 bcrypt.dll에 있고 advapi32와 crypt32가 가져다 쓴다.
// 진짜 x86 명령으로 계산해야 범인 찾기가 파일과 열쇠가 섞이는 과정을 그대로 따라갈 수 있다. 본체는 결과를 알릴 뿐 대신 계산하지 않는다.
#pragma once
enum { MD4 = 0x8002, MD5, SHA1, SSL3 = 0x8008, HMAC, SHA256 = 0x800c, SHA384, SHA512 };
enum { DES = 0x6601, RC2, DES3 = 0x6603, DES3_112 = 0x6609, AES128 = 0x660e, AES192, AES256, AES, RC4 = 0x6801, RSA_SIGN = 0x2400, RSA_KEYX = 0xa400 };
enum { CBC = 1, ECB, OFB, CFB, CTS, GCM, CCM };
typedef struct { u32 alg, block, size; u64 total; u32 n; u8 buf[128]; union { u32 w[8]; u64 q[8]; } s; } Hash;
typedef struct { Hash in, out; } Mac;
// 덩어리 암호와 RC4의 상태. ek, dk는 AES와 DES, rc2와 rc4는 이름 그대로
typedef struct { u32 alg, mode, block, nkey, rounds, feed; u8 key[32], iv[16], now[16]; u32 fresh; union { struct { u32 ek[100], dk[100]; }; u16 rc2[64]; struct { u8 s[256], i, j; } rc4; }; } Cipher;
/** 큰 수는 아래 자리부터. 열쇠가 가진 것: n, 그리고 개인 열쇠면 p q dp dq qi d. 순서와 크기는 윈도우의 PRIVATEKEYBLOB과 같다 */
typedef struct { u32 bits, e, priv; u32 v[1]; } Rsa;
#define RSA_N(r) ((r)->v)
#define RSA_WORDS(r) ((r)->bits / 32)
#define RSA_BYTES(r) ((r)->bits / 8)
#ifndef ZC
#define ZC
// from bcrypt.dll
int K ZcHashInit(Hash *, u32);
void K ZcHashAdd(Hash *, const void *, u32);
void K ZcHashEnd(Hash *, void *);
void K ZcMacInit(Mac *, u32, const void *, u32);
void K ZcMacEnd(Mac *, void *);
void K ZcCipherInit(Cipher *, u32, const void *, u32, u32);
void K ZcCrypt(Cipher *, u8 *, u32, int);
Rsa *K ZcRsaNew(u32, const void *, u32, u32);
Rsa *K ZcRsaMake(u32);
void K ZcRsaPublic(const Rsa *, u8 *);
void K ZcRsaPrivate(const Rsa *, u8 *);
int K ZcPad(u32, u32, const u8 *, u32, const u8 *, u32, u8 *, u32);
int K ZcUnpad(u32, u32, const u8 *, u32, u8 *, u32, u8 *);
int K ZcPbkdf2(u32, const void *, u32, const void *, u32, u32, u32, u8 *, u32);
void K ZcTell(u32, const Cipher *, const void *, u32);
void K ZcTellRsa(u32, const Rsa *, const void *, u32);
// from kernel32.dll
#endif
