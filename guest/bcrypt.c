// bcrypt.dll. 앞쪽은 해시와 암호의 계산, 뒤쪽은 그것을 부르는 새 암호 함수(BCrypt…)다. 옛 함수(Crypt…)는 advapi32.c에 있다.
#include "win.h"
#define ZC
#include "crypt.h"
#include "crypt_tab.h"
void *K HeapAlloc(void *, u32, u32);
int K HeapFree(void *, u32, void *);
u32 K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, const char *, int *);
void K ZhCrypt(u32, const void *, u32, const void *, u32); // 무엇을, 어떤 열쇠로, 어디를 잠그거나 풀었는지 본체에 알린다
void K ZhRandom(void *, u32);
u32 K ZhRsa(u32, void *);
static void *grab(u32 n) { return HeapAlloc(NULL, 8, n); }
static void drop(void *p) { if (p) HeapFree(NULL, 0, p); }
#define ROL(x, n) ((x) << (n) | (x) >> (32 - (n)))
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
#define ROR64(x, n) ((x) >> (n) | (x) << (64 - (n)))
#define SWAP(x) __builtin_bswap32(x)

// ---- 해시 ----
static void md5(u32 *h, const u32 *m) {
  static const u8 R[] = {7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21};
  u32 a = h[0], b = h[1], c = h[2], d = h[3];
  for (int i = 0; i < 64; i++) {
    u32 f, g;
    if (i < 16) f = b & c | ~b & d, g = i; else if (i < 32) f = d & b | ~d & c, g = 5 * i + 1 & 15; else if (i < 48) f = b ^ c ^ d, g = 3 * i + 5 & 15; else f = c ^ (b | ~d), g = 7 * i & 15;
    f += a + K5[i] + m[g]; a = d; d = c; c = b; int r = R[i / 16 * 4 + (i & 3)]; b += ROL(f, r);
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d;
}
static void md4(u32 *h, const u32 *m) {
  static const u8 R[] = {3, 7, 11, 19, 3, 5, 9, 13, 3, 9, 11, 15}, G[] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};
  u32 a = h[0], b = h[1], c = h[2], d = h[3];
  for (int i = 0; i < 48; i++) {
    u32 f = i < 16 ? (b & c | ~b & d) + m[i] : i < 32 ? (b & c | b & d | c & d) + m[(i & 3) * 4 + (i - 16) / 4] + 0x5a827999 : (b ^ c ^ d) + m[G[i - 32]] + 0x6ed9eba1;
    f += a; a = d; d = c; c = b; int r = R[i / 16 * 4 + (i & 3)]; b = ROL(f, r);
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d;
}
static void sha1(u32 *h, const u32 *m) {
  u32 w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
  for (int i = 0; i < 80; i++) {
    u32 x; if (i < 16) x = SWAP(m[i]); else { x = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]; x = ROL(x, 1); } w[i] = x;
    u32 f = i < 20 ? (b & c | ~b & d) + 0x5a827999 : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1 : i < 60 ? (b & c | b & d | c & d) + 0x8f1bbcdc : (b ^ c ^ d) + 0xca62c1d6;
    f += ROL(a, 5) + e + x; e = d; d = c; c = ROL(b, 30); b = a; a = f;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
static void sha256(u32 *h, const u32 *m) {
  u32 w[64], s[8]; for (int i = 0; i < 8; i++) s[i] = h[i];
  for (int i = 0; i < 64; i++) {
    if (i < 16) w[i] = SWAP(m[i]); else { u32 x = w[i - 15], y = w[i - 2]; w[i] = w[i - 16] + (ROR(x, 7) ^ ROR(x, 18) ^ x >> 3) + w[i - 7] + (ROR(y, 17) ^ ROR(y, 19) ^ y >> 10); }
    u32 a = s[0], e = s[4], t = s[7] + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + (e & s[5] ^ ~e & s[6]) + K256[i] + w[i], u = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + (a & s[1] ^ a & s[2] ^ s[1] & s[2]);
    for (int j = 7; j; j--) s[j] = s[j - 1]; s[4] += t; s[0] = t + u;
  }
  for (int i = 0; i < 8; i++) h[i] += s[i];
}
static u64 swap64(u64 x) { return (u64)SWAP((u32)x) << 32 | SWAP((u32)(x >> 32)); }
static void sha512(u64 *h, const u64 *m) {
  u64 w[80], s[8]; for (int i = 0; i < 8; i++) s[i] = h[i];
  for (int i = 0; i < 80; i++) {
    if (i < 16) w[i] = swap64(m[i]); else { u64 x = w[i - 15], y = w[i - 2]; w[i] = w[i - 16] + (ROR64(x, 1) ^ ROR64(x, 8) ^ x >> 7) + w[i - 7] + (ROR64(y, 19) ^ ROR64(y, 61) ^ y >> 6); }
    u64 a = s[0], e = s[4], t = s[7] + (ROR64(e, 14) ^ ROR64(e, 18) ^ ROR64(e, 41)) + (e & s[5] ^ ~e & s[6]) + K512[i] + w[i], u = (ROR64(a, 28) ^ ROR64(a, 34) ^ ROR64(a, 39)) + (a & s[1] ^ a & s[2] ^ s[1] & s[2]);
    for (int j = 7; j; j--) s[j] = s[j - 1]; s[4] += t; s[0] = t + u;
  }
  for (int i = 0; i < 8; i++) h[i] += s[i];
}
int API ZcHashInit(Hash *h, u32 alg) {
  static const u32 A[] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
  memset(h, 0, sizeof *h); h->alg = alg; h->block = 64;
  switch (alg) {
    case MD4: case MD5: h->size = 16; memcpy(h->s.w, A, 16); return 1;
    case SHA1: h->size = 20; memcpy(h->s.w, A, 20); return 1;
    case SHA256: h->size = 32; memcpy(h->s.w, H256, 32); return 1;
    case SHA384: case SHA512: h->size = alg == SHA384 ? 48 : 64; h->block = 128; memcpy(h->s.q, alg == SHA384 ? H384 : H512, 64); return 1;
  }
  return 0;
}
static void press(Hash *h) { const void *b = h->buf; switch (h->alg) { case MD4: md4(h->s.w, b); break; case MD5: md5(h->s.w, b); break; case SHA1: sha1(h->s.w, b); break; case SHA256: sha256(h->s.w, b); break; default: sha512(h->s.q, b); } h->n = 0; }
void API ZcHashAdd(Hash *h, const void *p, u32 n) { const u8 *s = p; h->total += n; while (n) { u32 k = h->block - h->n; if (k > n) k = n; memcpy(h->buf + h->n, s, k); h->n += k; s += k; n -= k; if (h->n == h->block) press(h); } }
void API ZcHashEnd(Hash *h, void *out) {
  u64 bits = h->total * 8; u32 end = h->block - 8, big = h->alg != MD4 && h->alg != MD5;
  h->buf[h->n++] = 0x80;
  if (h->n > h->block - (h->block == 128 ? 16 : 8)) { memset(h->buf + h->n, 0, h->block - h->n); press(h); }
  memset(h->buf + h->n, 0, h->block - h->n); if (big) bits = swap64(bits); memcpy(h->buf + end, &bits, 8); press(h);
  if (h->block == 128) for (int i = 0; i < 8; i++) h->s.q[i] = swap64(h->s.q[i]); else if (big) for (int i = 0; i < 8; i++) h->s.w[i] = SWAP(h->s.w[i]);
  memcpy(out, &h->s, h->size);
}
void API ZcMacInit(Mac *m, u32 alg, const void *key, u32 n) {
  u8 k[128] = {0}, t[64]; ZcHashInit(&m->in, alg); u32 b = m->in.block;
  if (n > b) { Hash h; ZcHashInit(&h, alg); ZcHashAdd(&h, key, n); ZcHashEnd(&h, t); memcpy(k, t, h.size); } else memcpy(k, key, n);
  for (u32 i = 0; i < b; i++) k[i] ^= 0x36; ZcHashAdd(&m->in, k, b);
  for (u32 i = 0; i < b; i++) k[i] ^= 0x36 ^ 0x5c; ZcHashInit(&m->out, alg); ZcHashAdd(&m->out, k, b);
}
void API ZcMacEnd(Mac *m, void *out) { u8 t[64]; ZcHashEnd(&m->in, t); ZcHashAdd(&m->out, t, m->in.size); ZcHashEnd(&m->out, out); }
int API ZcPbkdf2(u32 alg, const void *pw, u32 np, const void *salt, u32 ns, u32 count, u32 lo, u8 *out, u32 n) {
  Mac base; ZcMacInit(&base, alg, pw, np); u32 size = base.in.size;
  for (u32 i = 1; n; i++) {
    u8 u[64], t[64]; u32 be = SWAP(i), k = n < size ? n : size; Mac m = base; ZcHashAdd(&m.in, salt, ns); ZcHashAdd(&m.in, &be, 4); ZcMacEnd(&m, u); memcpy(t, u, size);
    for (u32 c = 1; c < count; c++) { m = base; ZcHashAdd(&m.in, u, size); ZcMacEnd(&m, u); for (u32 j = 0; j < size / 4; j++) ((u32 *)t)[j] ^= ((u32 *)u)[j]; }
    memcpy(out, t, k); out += k; n -= k;
  }
  return 1;
}

// ---- 덩어리 암호 ----
static u32 sub_word(u32 x) { return SBOX[x & 255] | SBOX[x >> 8 & 255] << 8 | SBOX[x >> 16 & 255] << 16 | SBOX[x >> 24] << 24; }
static void aes_key(Cipher *c, const u8 *key, u32 n) {
  u32 k = n / 4, r = 1; c->rounds = k + 6; u32 all = 4 * (c->rounds + 1), *w = c->ek; memcpy(w, key, n);
  for (u32 i = k; i < all; i++) { u32 t = w[i - 1]; if (i % k == 0) { t = sub_word(ROR(t, 8)) ^ r; r = r << 1 ^ (r & 128 ? 0x11b : 0); } else if (k > 6 && i % k == 4) t = sub_word(t); w[i] = w[i - k] ^ t; }
  for (u32 i = 0; i < all; i++) { u32 t = w[(c->rounds - i / 4) * 4 + (i & 3)]; if (i > 3 && i < all - 4) { t = sub_word(t); t = TD[t & 255] ^ ROL(TD[t >> 8 & 255], 8) ^ ROL(TD[t >> 16 & 255], 16) ^ ROL(TD[t >> 24], 24); } c->dk[i] = t; }
}
static void aes_block(const Cipher *c, u32 *b, int dec) {
  const u32 *k = dec ? c->dk : c->ek, *T = dec ? TD : TE; const u8 *S = dec ? INV : SBOX; int d = dec ? 3 : 1; u32 s[4], t[4];
  for (int i = 0; i < 4; i++) s[i] = b[i] ^ k[i];
  for (u32 r = 1; r < c->rounds; r++) { k += 4; for (int i = 0; i < 4; i++) { u32 x = T[s[i] & 255], y = T[s[i + d & 3] >> 8 & 255], z = T[s[i + 2 & 3] >> 16 & 255], v = T[s[i + 4 - d & 3] >> 24]; t[i] = x ^ ROL(y, 8) ^ ROL(z, 16) ^ ROL(v, 24) ^ k[i]; } for (int i = 0; i < 4; i++) s[i] = t[i]; }
  k += 4;
  for (int i = 0; i < 4; i++) b[i] = (S[s[i] & 255] | S[s[i + d & 3] >> 8 & 255] << 8 | S[s[i + 2 & 3] >> 16 & 255] << 16 | S[s[i + 4 - d & 3] >> 24] << 24) ^ k[i];
}
static void des_key(u32 *o, const u8 *key) { // 한 바퀴에 여섯 비트씩 여덟 개
  u8 b[56], t[56]; int sh = 0;
  for (int i = 0; i < 56; i++) b[i] = key[(PC1[i] - 1) / 8] >> (7 - (PC1[i] - 1) % 8) & 1;
  for (int r = 0; r < 16; r++) {
    sh += r == 0 || r == 1 || r == 8 || r == 15 ? 1 : 2;
    for (int i = 0; i < 28; i++) t[i] = b[(i + sh) % 28], t[i + 28] = b[28 + (i + sh) % 28];
    u32 v[2] = {0, 0}; for (int i = 0; i < 48; i++) v[i / 24] = v[i / 24] << 1 | t[PC2[i] - 1];
    o[2 * r] = v[0]; o[2 * r + 1] = v[1];
  }
}
static u32 des_mix(u32 r, const u32 *k) {
  u32 a = ROR(r, 1), out = 0; // 여섯 비트씩, 이웃한 묶음과 두 비트를 겹쳐 읽는다
  for (int i = 0; i < 8; i++) { int at = 26 - 4 * i & 31; u32 six = ROR(a, at) & 63; six ^= k[i / 4] >> (18 - 6 * (i & 3)) & 63; out |= SP[64 * i + six]; }
  return out;
}
static void des_one(const u32 *k, u32 *l, u32 *r, int dec) { for (int i = 0; i < 16; i++) { u32 t = *l ^ des_mix(*r, k + 2 * (dec ? 15 - i : i)); *l = *r; *r = t; } u32 t = *l; *l = *r; *r = t; }
static void des_block(const Cipher *c, u8 *b, int dec) {
  u32 l = 0, r = 0; // 처음 자리 바꾸기
  for (int i = 0; i < 32; i++) { int y = 7 - (i & 7), x = i >> 3; l = l << 1 | b[y] >> (6 - 2 * x) & 1; r = r << 1 | b[y] >> (7 - 2 * x) & 1; }
  int three = c->nkey > 8; for (int j = 0; j < (three ? 3 : 1); j++) { int w = dec ? (three ? 2 - j : 0) : j; des_one(c->ek + 32 * w, &l, &r, dec ^ (w == 1)); }
  memset(b, 0, 8); for (int i = 0; i < 32; i++) { int y = 7 - (i & 7), x = i >> 3; b[y] |= (l >> (31 - i) & 1) << (6 - 2 * x) | (r >> (31 - i) & 1) << (7 - 2 * x); }
}
static void rc2_key(Cipher *c, const u8 *key, u32 n, u32 bits) { u8 l[128]; u32 t8 = (bits + 7) / 8, tm = 255 >> (8 * t8 - bits); memcpy(l, key, n); for (u32 i = n; i < 128; i++) l[i] = PITAB[l[i - 1] + l[i - n] & 255]; l[128 - t8] = PITAB[l[128 - t8] & tm]; for (int i = 127 - t8; i >= 0; i--) l[i] = PITAB[l[i + 1] ^ l[i + t8]]; memcpy(c->rc2, l, 128); }
static void rc2_block(const Cipher *c, u16 *r, int dec) {
  static const u8 S[] = {1, 2, 3, 5}; const u16 *k = c->rc2;
  if (!dec) for (int i = 0; i < 16; i++) { for (int j = 0; j < 4; j++) { u16 t = r[j] + k[4 * i + j] + (r[j + 3 & 3] & r[j + 2 & 3]) + (~r[j + 3 & 3] & r[j + 1 & 3]); r[j] = t << S[j] | t >> (16 - S[j]); } if (i == 4 || i == 10) for (int j = 0; j < 4; j++) r[j] += k[r[j + 3 & 3] & 63]; }
  else for (int i = 15; i >= 0; i--) { if (i == 4 || i == 10) for (int j = 3; j >= 0; j--) r[j] -= k[r[j + 3 & 3] & 63]; for (int j = 3; j >= 0; j--) { u16 t = r[j] >> S[j] | r[j] << (16 - S[j]); r[j] = t - k[4 * i + j] - (r[j + 3 & 3] & r[j + 2 & 3]) - (~r[j + 3 & 3] & r[j + 1 & 3]); } }
}
void API ZcCipherInit(Cipher *c, u32 alg, const void *key, u32 n, u32 bits) {
  memset(c, 0, sizeof *c); c->alg = alg; c->mode = CBC; c->nkey = n; c->feed = 8; c->fresh = 1; memcpy(c->key, key, n < 32 ? n : 32);
  switch (alg) {
    case AES: case AES128: case AES192: case AES256: c->block = 16; aes_key(c, key, n); break;
    case DES: case DES3: case DES3_112: c->block = 8; for (u32 i = 0; i < (n > 8 ? 3 : 1); i++) des_key(c->ek + 32 * i, (const u8 *)key + (8 * i < n ? 8 * i : 0)); break;
    case RC2: c->block = 8; rc2_key(c, key, n, bits ? bits : 8 * n); break;
    case RC4: c->block = 1; for (int i = 0; i < 256; i++) c->rc4.s[i] = i; for (int i = 0, j = 0; i < 256; i++) { u8 t = c->rc4.s[i]; j = j + t + ((const u8 *)key)[i % n] & 255; c->rc4.s[i] = c->rc4.s[j]; c->rc4.s[j] = t; }
  }
}
static void block(const Cipher *c, u8 *b, int dec) { if (c->block == 16) aes_block(c, (u32 *)b, dec); else if (c->alg == RC2) rc2_block(c, (u16 *)b, dec); else des_block(c, b, dec); }
static void xor_in(u8 *d, const u8 *s, u32 n) { for (u32 i = 0; i < n / 4; i++) ((u32 *)d)[i] ^= ((const u32 *)s)[i]; for (u32 i = n & ~3; i < n; i++) d[i] ^= s[i]; }
/** p의 n바이트를 그 자리에서 잠그거나 푼다. 덩어리 암호면 n은 덩어리의 배수여야 한다. now에 이어지는 값이 남는다 */
void API ZcCrypt(Cipher *c, u8 *p, u32 n, int dec) {
  u32 b = c->block; u8 t[16];
  if (c->alg == RC4) { u8 *s = c->rc4.s, i = c->rc4.i, j = c->rc4.j; while (n--) { u8 x = s[++i], y = s[j += x]; s[i] = y; s[j] = x; *p++ ^= s[(u8)(x + y)]; } c->rc4.i = i; c->rc4.j = j; return; }
  if (c->fresh) { memcpy(c->now, c->iv, 16); c->fresh = 0; }
  if (c->mode == CFB || c->mode == OFB) { u32 f = c->feed == 8 ? 1 : b; for (u32 at = 0; at < n; at += f, p += f) { u32 k = n - at < f ? n - at : f; memcpy(t, c->now, b); block(c, t, 0); u8 was[16], pad[16]; memcpy(was, p, k); memcpy(pad, t, 16); for (u32 i = 0; i < k; i++) p[i] ^= t[i]; for (u32 i = 0; i + f < b; i++) c->now[i] = c->now[i + f]; memcpy(c->now + b - f, c->mode == OFB ? pad : dec ? was : p, k); } return; }
  for (; n >= b; n -= b, p += b) {
    if (c->mode == ECB) block(c, p, dec);
    else if (!dec) { xor_in(p, c->now, b); block(c, p, 0); memcpy(c->now, p, b); }
    else { memcpy(t, p, b); block(c, p, 1); xor_in(p, c->now, b); memcpy(c->now, t, b); }
  }
}
/** kind: 0 잠금, 1 풀기 */
void API ZcTell(u32 kind, const Cipher *c, const void *p, u32 n) { if (n) ZhCrypt(kind | c->mode << 4 | c->alg << 16, c->key, c->nkey, p, n); }
void API ZcTellRsa(u32 kind, const Rsa *r, const void *p, u32 n) { ZhCrypt(kind | RSA_KEYX << 16, r->priv && kind & 1 ? r->v + RSA_WORDS(r) : r->v, RSA_BYTES(r), p, n); }

// ---- RSA ----
static u32 add_n(u32 *a, const u32 *b, u32 n) { u64 c = 0; for (u32 i = 0; i < n; i++) { c += (u64)a[i] + b[i]; a[i] = c; c >>= 32; } return c; }
static u32 sub_n(u32 *a, const u32 *b, u32 n) { i64 c = 0; for (u32 i = 0; i < n; i++) { c += (i64)a[i] - b[i]; a[i] = c; c >>= 32; } return -(int)c; }
static int less(const u32 *a, const u32 *b, u32 n) { while (n--) if (a[n] != b[n]) return a[n] < b[n]; return 0; }
/** r = a·b/2^(32n) mod m */
static void mont(u32 *r, const u32 *a, const u32 *b, const u32 *m, u32 n, u32 inv, u32 *t) {
  memset(t, 0, 4 * n + 8);
  for (u32 i = 0; i < n; i++) {
    u64 c = 0; u32 x = a[i]; for (u32 j = 0; j < n; j++) { c += (u64)x * b[j] + t[j]; t[j] = c; c >>= 32; } c += t[n]; t[n] = c; t[n + 1] = c >> 32;
    u32 q = t[0] * inv; c = (u64)q * m[0] + t[0] >> 32; for (u32 j = 1; j < n; j++) { c += (u64)q * m[j] + t[j]; t[j - 1] = c; c >>= 32; } c += t[n]; t[n - 1] = c; t[n] = t[n + 1] + (u32)(c >> 32);
  }
  if (t[n] || !less(t, m, n)) sub_n(t, m, n); memcpy(r, t, 4 * n);
}
/** x(k칸)를 m으로 나눈 나머지 */
static void rem(u32 *r, const u32 *x, u32 k, const u32 *m, u32 n) { memset(r, 0, 4 * n); for (int i = 32 * k - 1; i >= 0; i--) { u32 over = r[n - 1] >> 31; for (u32 j = n - 1; j; j--) r[j] = r[j] << 1 | r[j - 1] >> 31; r[0] = r[0] << 1 | x[i / 32] >> (i & 31) & 1; if (over || !less(r, m, n)) sub_n(r, m, n); } }
static void power(u32 *r, const u32 *x, const u32 *e, u32 ne, const u32 *m, u32 n) {
  u32 inv = 1; for (int i = 0; i < 5; i++) inv *= 2 - m[0] * inv; inv = -inv;
  u32 *w = grab(4 * (17 * n + 2)), *t = w + 16 * n, *one = grab(4 * (2 * n + 1)); one[2 * n] = 1;
  u32 *sq = grab(4 * n); rem(sq, one, 2 * n + 1, m, n); // R² mod m
  memset(one, 0, 4 * n); one[0] = 1; mont(w, sq, one, m, n, inv, t); mont(w + n, x, sq, m, n, inv, t);
  for (int i = 2; i < 16; i++) mont(w + i * n, w + (i - 1) * n, w + n, m, n, inv, t);
  memcpy(r, w, 4 * n); int top = 8 * ne - 1; while (top > 0 && !(e[top / 8] >> (top % 8 * 4) & 15)) top--;
  for (int i = top; i >= 0; i--) { if (i != top) for (int k = 0; k < 4; k++) mont(r, r, r, m, n, inv, t); u32 d = e[i / 8] >> (i % 8 * 4) & 15; if (d) mont(r, r, w + d * n, m, n, inv, t); }
  mont(r, r, one, m, n, inv, t); drop(w); drop(one); drop(sq);
}
Rsa *API ZcRsaNew(u32 bits, const void *v, u32 e, u32 priv) { u32 n = priv ? bits / 16 * 9 : bits / 8; Rsa *r = grab(sizeof *r + n); r->bits = bits; r->e = e; r->priv = priv; memcpy(r->v, v, n); return r; }
Rsa *API ZcRsaMake(u32 bits) { Rsa *r = grab(sizeof *r + bits / 16 * 9); r->bits = bits; r->e = 65537; r->priv = 1; ZhRsa(bits, r->v); return r; }
void API ZcRsaPublic(const Rsa *r, u8 *b) { u32 n = RSA_WORDS(r), *t = grab(4 * n); rem(t, (u32 *)b, n, r->v, n); power((u32 *)b, t, &r->e, 1, r->v, n); drop(t); }
void API ZcRsaPrivate(const Rsa *r, u8 *b) { // 나머지 정리로 반씩 계산한다
  u32 n = RSA_WORDS(r), h = n / 2; const u32 *p = r->v + n, *q = p + h, *dp = q + h, *dq = dp + h, *qi = dq + h; u32 *x = grab(4 * 6 * h + 16), *m1 = x + h, *m2 = m1 + h, *w = m2 + h;
  rem(x, (u32 *)b, n, p, h); power(m1, x, dp, h, p, h); rem(x, (u32 *)b, n, q, h); power(m2, x, dq, h, q, h);
  rem(x, m2, h, p, h); if (sub_n(m1, x, h)) add_n(m1, p, h);
  memset(w, 0, 4 * n); for (u32 i = 0; i < h; i++) { u64 c = 0; for (u32 j = 0; j < h; j++) { c += (u64)m1[i] * qi[j] + w[i + j]; w[i + j] = c; c >>= 32; } w[i + h] = c; } rem(x, w, n, p, h);
  memset(w, 0, 4 * n); memcpy(w, m2, 4 * h); for (u32 i = 0; i < h; i++) { u64 c = 0; for (u32 j = 0; j < h; j++) { c += (u64)x[i] * q[j] + w[i + j]; w[i + j] = c; c >>= 32; } for (u32 j = i + h; c && j < n; j++) { c += w[j]; w[j] = c; c >>= 32; } }
  memcpy(b, w, 4 * n); drop(x);
}
static void mgf(u32 alg, const u8 *seed, u32 ns, u8 *b, u32 n) { for (u32 i = 0; n; i++) { u8 d[64]; Hash h; u32 be = SWAP(i); ZcHashInit(&h, alg); ZcHashAdd(&h, seed, ns); ZcHashAdd(&h, &be, 4); ZcHashEnd(&h, d); u32 k = n < h.size ? n : h.size; xor_in(b, d, k); b += k; n -= k; } }
// DigestInfo의 머리말
static const u8 *prefix(u32 alg, u32 *n) {
  static const u8 M5[] = {0x30, 0x20, 0x30, 0x0c, 6, 8, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 2, 5, 5, 0, 4, 16}, S1[] = {0x30, 0x21, 0x30, 9, 6, 5, 0x2b, 0x0e, 3, 2, 0x1a, 5, 0, 4, 20};
  static u8 S2[] = {0x30, 0x31, 0x30, 0x0d, 6, 9, 0x60, 0x86, 0x48, 1, 0x65, 3, 4, 2, 1, 5, 0, 4, 32};
  if (alg == MD5) { *n = sizeof M5; return M5; } if (alg == SHA1) { *n = sizeof S1; return S1; }
  if (alg == SHA256 || alg == SHA384 || alg == SHA512) { u32 z = alg == SHA256 ? 32 : alg == SHA384 ? 48 : 64; S2[1] = z + 17; S2[14] = alg == SHA256 ? 1 : alg == SHA384 ? 2 : 3; S2[18] = z; *n = sizeof S2; return S2; }
  *n = 0; return NULL;
}
/** 크기 n의 덩어리 out을 채운다(큰 자리부터). how: 0 그대로, 1 잠글 때의 PKCS1, 2 서명의 PKCS1, 4 OAEP, 8 PSS */
int API ZcPad(u32 how, u32 alg, const u8 *in, u32 len, const u8 *label, u32 nl, u8 *out, u32 n) {
  if (how == 0) { if (len > n) return 0; memset(out, 0, n - len); memcpy(out + n - len, in, len); return 1; }
  if (how == 1) { if (len + 11 > n) return 0; ZhRandom(out, n - len); for (u32 i = 2; i < n - len; i++) if (!out[i]) out[i] = i | 1; out[0] = 0; out[1] = 2; out[n - len - 1] = 0; memcpy(out + n - len, in, len); return 1; }
  if (how == 2) { u32 k; const u8 *p = prefix(alg, &k); if (len + k + 11 > n) return 0; memset(out, 255, n); out[0] = 0; out[1] = 1; out[n - len - k - 1] = 0; memcpy(out + n - len - k, p, k); memcpy(out + n - len, in, len); return 1; }
  Hash h; ZcHashInit(&h, alg); u32 z = h.size;
  if (how == 4) { if (len + 2 * z + 2 > n) return 0; memset(out, 0, n); u8 *seed = out + 1, *db = seed + z; ZhRandom(seed, z); ZcHashAdd(&h, label, nl); ZcHashEnd(&h, db); out[n - len - 1] = 1; memcpy(out + n - len, in, len); mgf(alg, seed, z, db, n - z - 1); mgf(alg, db, n - z - 1, seed, z); return 1; }
  if (n < z + nl + 2) return 0; // PSS. nl은 소금의 길이
  u8 zero[8] = {0}, salt[64], *mh = out + n - z - 1; ZhRandom(salt, nl); ZcHashAdd(&h, zero, 8); ZcHashAdd(&h, in, len); ZcHashAdd(&h, salt, nl); memset(out, 0, n); ZcHashEnd(&h, mh); out[n - z - nl - 2] = 1; memcpy(mh - nl, salt, nl); mgf(alg, mh, z, out, n - z - 1); out[0] &= 127; out[n - 1] = 0xbc; return 1;
}
/** 벗긴 길이. 틀렸으면 -1. how 2와 8은 in의 해시와 맞는지 보고 0 */
int API ZcUnpad(u32 how, u32 alg, const u8 *label, u32 nl, u8 *b, u32 n, u8 *out) {
  if (how == 0) { memcpy(out, b, n); return n; }
  if (how == 1) { if (b[0] || b[1] != 2) return -1; u32 i = 2; while (i < n && b[i]) i++; if (i == n || i < 10) return -1; memcpy(out, b + i + 1, n - i - 1); return n - i - 1; }
  if (how == 2) { u8 *want = grab(n); int ok = ZcPad(2, alg, label, nl, NULL, 0, want, n); for (u32 i = 0; i < n; i++) ok &= want[i] == b[i]; drop(want); return ok ? 0 : -1; }
  Hash h; ZcHashInit(&h, alg); u32 z = h.size; u8 d[64];
  if (how == 4) { u8 *seed = b + 1, *db = seed + z; mgf(alg, db, n - z - 1, seed, z); mgf(alg, seed, z, db, n - z - 1); ZcHashAdd(&h, label, nl); ZcHashEnd(&h, d); int bad = b[0]; for (u32 i = 0; i < z; i++) bad |= d[i] ^ db[i]; u32 i = 2 * z + 1; while (i < n && !b[i]) i++; if (bad || i >= n || b[i] != 1) return -1; memcpy(out, b + i + 1, n - i - 1); return n - i - 1; }
  if (b[n - 1] != 0xbc) return -1;
  u8 zero[8] = {0}, *mh = b + n - z - 1; mgf(alg, mh, z, b, n - z - 1); b[0] &= 127; u32 i = 0; while (i < n - z - 1 && !b[i]) i++; if (b[i] != 1) return -1; i++; ZcHashAdd(&h, zero, 8); ZcHashAdd(&h, label, nl); ZcHashAdd(&h, b + i, n - z - 1 - i); ZcHashEnd(&h, d); for (u32 k = 0; k < z; k++) if (d[k] != mh[k]) return -1; return 0;
}

#include "cng.h"
int API DllMain(u32 h, u32 why, void *r) { return 1; }
