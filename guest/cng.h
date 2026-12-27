// 새 암호 함수(BCrypt…). 손잡이는 모두 아래 물건을 가리킨다.
typedef struct Obj {
  u32 magic, alg, kind; // kind: 해시 1, 덩어리·흐름 암호 2, RSA 3, 난수 4, 열쇠 늘리기 5
  u32 mac, nkey, end; u8 *key; // HMAC이면 열쇠
  Hash h; Mac m; Cipher c; Rsa *rsa;
  u32 mode, bits, reuse;
  struct { u8 h[16], y[16], j[16]; u32 na, nc; } g; // GCM으로 이어 붙이는 중간값
} Obj;
typedef struct { u32 size, ver; u8 *nonce; u32 nn; u8 *aad; u32 na; u8 *tag; u32 nt; u8 *mac; u32 nm, caad; u64 cdata; u32 flags; } Auth;
enum { OK = 0, BAD_HANDLE = 0xC0000008, BAD_ARG = 0xC000000D, SMALL = 0xC0000023, NO_SUPPORT = 0xC00000BB, BAD_SIZE = 0xC0000206, BAD_TAG = 0xC000A002, NOT_FOUND = 0xC0000225, BAD_DATA = 0xC000003E, BAD_SIGN = 0xC000A000 };
#define ALG 0x474c4131
#define KEY 0x59454b31
#define HSH 0x48534831
#define GET(o, h, m) Obj *o = (Obj *)(h); if (!o || (u32)o < 0x10000 || o->magic != m) return BAD_HANDLE

static int eqw(const wch *a, const wch *b) { if (!a || !b) return 0; while (*a && *a == *b) a++, b++; return *a == *b; }
static u32 lenw(const wch *s) { u32 n = 0; while (s[n]) n++; return n; }
static const struct { const wch *name; u32 kind, alg, bits; } LIST[] = {{L"AES", 2, AES, 128}, {L"3DES", 2, DES3, 192}, {L"3DES_112", 2, DES3_112, 128}, {L"DES", 2, DES, 64}, {L"RC2", 2, RC2, 128}, {L"RC4", 2, RC4, 128}, {L"MD4", 1, MD4}, {L"MD5", 1, MD5}, {L"SHA1", 1, SHA1}, {L"SHA256", 1, SHA256}, {L"SHA384", 1, SHA384}, {L"SHA512", 1, SHA512}, {L"RSA", 3, RSA_KEYX}, {L"RSA_SIGN", 3, RSA_SIGN}, {L"RNG", 4}, {L"FIPS186DSARNG", 4}, {L"DUALECRNG", 4}, {L"PBKDF2", 5}};
static u32 hash_by_name(const wch *n) { for (u32 i = 0; i < countof(LIST); i++) if (LIST[i].kind == 1 && eqw(LIST[i].name, n)) return LIST[i].alg; return 0; }
static u32 hash_len(u32 alg) { Hash h; return ZcHashInit(&h, alg) ? h.size : 0; }
static u32 block_of(u32 alg) { return alg == AES ? 16 : alg == RC4 ? 1 : 8; }
static Obj *pseudo(u32 h) { // 윈도우 10의 미리 열린 손잡이

  static const struct { u16 h; u8 i, mac, mode; } T[] = {{0x21, 7}, {0x31, 8}, {0x41, 9}, {0x51, 10}, {0x61, 11}, {0x81, 14}, {0x91, 7, 1}, {0xa1, 8, 1}, {0xb1, 9, 1}, {0xc1, 10, 1}, {0xd1, 11, 1}, {0xe1, 12}, {0x1a1, 0, 0, CBC}, {0x1b1, 0, 0, ECB}, {0x1e1, 0, 0, GCM}, {0x331, 17}};
  static Obj got[countof(T)]; for (u32 i = 0; i < countof(T); i++) if (T[i].h == h) { Obj *o = got + i; o->magic = ALG; o->alg = LIST[T[i].i].alg; o->kind = LIST[T[i].i].kind; o->mac = T[i].mac; o->mode = T[i].mode ? T[i].mode : CBC; return o; }
  return NULL;
}
#define ALGO(o, h) Obj *o = (u32)(h) < 0x1000 ? pseudo((u32)(h)) : (Obj *)(h); if (!o || o->magic != ALG) return BAD_HANDLE

u32 API BCryptOpenAlgorithmProvider(Obj **out, const wch *id, const wch *impl, u32 fl) {
  if (!out || !id) return BAD_ARG;
  for (u32 i = 0; i < countof(LIST); i++) if (eqw(LIST[i].name, id)) { if (fl & 8 && LIST[i].kind != 1) return NO_SUPPORT; Obj *o = grab(sizeof *o); o->magic = ALG; o->alg = LIST[i].alg; o->kind = LIST[i].kind; o->mac = !!(fl & 8); o->mode = CBC; o->reuse = !!(fl & 0x20); *out = o; return OK; }
  *out = NULL; return NOT_FOUND;
}
u32 API BCryptCloseAlgorithmProvider(Obj *h, u32 fl) { ALGO(o, h); if (h == o) { o->magic = 0; drop(o); } return OK; }
u32 API BCryptGenRandom(void *h, void *p, u32 n, u32 fl) { if (!h && !(fl & 2)) return BAD_HANDLE; if (!p) return n ? BAD_ARG : OK; ZhRandom(p, n); return OK; }
u32 API BCryptGetFipsAlgorithmMode(u8 *p) { *p = 0; return OK; }
void API BCryptFreeBuffer(void *p) { drop(p); }
u32 API BCryptEnumAlgorithms(u32 ops, u32 *n, void **out, u32 fl) { typedef struct { const wch *name; u32 cls, fl; } Id; Id *v = grab(sizeof(Id) * countof(LIST)); u32 k = 0; static const u8 OP[] = {0, 2, 1, 4, 32, 64}; for (u32 i = 0; i < countof(LIST); i++) { u32 op = LIST[i].kind == 3 ? 4 | 16 : OP[LIST[i].kind]; if (!ops || ops & op) v[k++] = (Id){LIST[i].name, LIST[i].kind == 1 ? 2 : LIST[i].kind == 2 ? 1 : LIST[i].kind == 3 ? 3 : LIST[i].kind == 4 ? 6 : 7}; } *n = k; *out = v; return OK; }

static const wch *const MODE[] = {L"", L"ChainingModeCBC", L"ChainingModeECB", L"", L"ChainingModeCFB", L"", L"ChainingModeGCM", L"ChainingModeCCM"};
static Obj *any(void *h) { if ((u32)h < 0x1000) return pseudo((u32)h); Obj *o = h; return o->magic == ALG || o->magic == KEY || o->magic == HSH ? o : NULL; }
u32 API BCryptGetProperty(void *h, const wch *name, u8 *out, u32 cap, u32 *got, u32 fl) {
  Obj *o = any(h); if (!o || !name) return o ? BAD_ARG : BAD_HANDLE; u32 v[6], n = 4; const void *p = v; u32 hl = o->kind == 1 ? hash_len(o->alg) : 0;
  if (eqw(name, L"ObjectLength")) v[0] = o->kind == 1 ? 480 : o->kind == 2 ? 654 : 0;
  else if (eqw(name, L"HashDigestLength") && hl) v[0] = hl;
  else if (eqw(name, L"HashBlockLength") && hl) v[0] = hl > 32 ? 128 : 64;
  else if (eqw(name, L"BlockLength") && (o->kind == 2 || o->kind == 3)) v[0] = o->kind == 3 ? o->bits / 8 : block_of(o->alg);
  else if ((eqw(name, L"KeyLength") || eqw(name, L"KeyStrength")) && o->magic == KEY) v[0] = o->bits;
  else if (eqw(name, L"KeyLengths") && o->kind > 1) { v[0] = o->alg == AES ? 128 : o->alg == RC4 ? 8 : o->alg == RC2 ? 16 : o->kind == 3 ? 512 : o->alg == DES3 ? 192 : o->alg == DES ? 64 : 128; v[1] = o->alg == AES ? 256 : o->alg == RC4 ? 512 : o->alg == RC2 ? 128 : o->kind == 3 ? 16384 : v[0]; v[2] = o->alg == AES || o->kind == 3 ? 64 : v[1] > v[0] ? 8 : 0; n = 12; }
  else if (eqw(name, L"BlockSizeList") && o->kind == 2) v[0] = block_of(o->alg);
  else if (eqw(name, L"AuthTagLength") && o->mode >= GCM) { v[0] = o->mode == GCM ? 12 : 4; v[1] = 16; v[2] = o->mode == GCM ? 1 : 2; n = 12; }
  else if (eqw(name, L"MessageBlockLength") && o->kind == 2) v[0] = o->mode == CFB ? o->c.feed == 128 ? 16 : 1 : block_of(o->alg);
  else if (eqw(name, L"ChainingMode") && o->kind == 2) { p = o->alg == RC4 ? L"ChainingModeN/A" : MODE[o->mode]; n = 2 * lenw(p) + 2; }
  else if (eqw(name, L"AlgorithmName")) { for (u32 i = 0; i < countof(LIST); i++) if (LIST[i].alg == o->alg && LIST[i].kind == o->kind) { p = LIST[i].name; break; } n = 2 * lenw(p) + 2; }
  else return NO_SUPPORT;
  if (got) *got = n; if (!out) return OK; if (cap < n) return SMALL; memcpy(out, p, n); return OK;
}
u32 API BCryptSetProperty(void *h, const wch *name, const u8 *in, u32 n, u32 fl) {
  Obj *o = any(h); if (!o || (u32)h < 0x1000) return o ? 0xC0000022 : BAD_HANDLE;
  if (eqw(name, L"ChainingMode") && o->kind == 2) { for (u32 i = 1; i < countof(MODE); i++) if (*MODE[i] && eqw((wch *)in, MODE[i])) { if (i >= GCM && o->alg != AES) return NO_SUPPORT; o->mode = o->c.mode = i; return OK; } return NO_SUPPORT; }
  if (eqw(name, L"MessageBlockLength")) { o->c.feed = *(u32 *)in == 16 ? 128 : 8; return OK; }
  if (eqw(name, L"IV") && o->magic == KEY) { memcpy(o->c.iv, in, n < 16 ? n : 16); o->c.fresh = 1; return OK; }
  if (eqw(name, L"EffectiveKeyLength") || eqw(name, L"KeyLength")) { o->bits = *(u32 *)in; return OK; }
  return NO_SUPPORT;
}

// ---- 해시 ----
static void hash_reset(Obj *o) { if (o->mac) ZcMacInit(&o->m, o->alg, o->key, o->nkey); else ZcHashInit(&o->h, o->alg); o->end = 0; }
u32 API BCryptCreateHash(Obj *a, Obj **out, void *mem, u32 nmem, const u8 *key, u32 nkey, u32 fl) { ALGO(p, a); if (p->kind != 1 || !out) return BAD_ARG; if (mem && nmem && nmem < 480) return SMALL; Obj *o = grab(sizeof *o); o->magic = HSH; o->kind = 1; o->alg = p->alg; o->mac = p->mac; o->reuse = p->reuse || fl & 0x20; if (nkey) { o->key = grab(nkey); memcpy(o->key, key, nkey); o->nkey = nkey; } hash_reset(o); *out = o; return OK; }
u32 API BCryptHashData(Obj *h, const void *p, u32 n, u32 fl) { GET(o, h, HSH); if (o->end) return BAD_HANDLE; ZcHashAdd(o->mac ? &o->m.in : &o->h, p, n); return OK; }
u32 API BCryptFinishHash(Obj *h, u8 *out, u32 n, u32 fl) { GET(o, h, HSH); if (o->end) return BAD_HANDLE; if (n != hash_len(o->alg) || !out) return BAD_ARG; if (o->mac) ZcMacEnd(&o->m, out); else ZcHashEnd(&o->h, out); o->end = 1; if (o->reuse) hash_reset(o); return OK; }
u32 API BCryptDuplicateHash(Obj *h, Obj **out, void *mem, u32 n, u32 fl) { GET(o, h, HSH); Obj *d = grab(sizeof *d); memcpy(d, o, sizeof *d); if (o->nkey) { d->key = grab(o->nkey); memcpy(d->key, o->key, o->nkey); } *out = d; return OK; }
u32 API BCryptDestroyHash(Obj *h) { GET(o, h, HSH); o->magic = 0; drop(o->key); drop(o); return OK; }
u32 API BCryptHash(Obj *a, const u8 *key, u32 nkey, const u8 *in, u32 n, u8 *out, u32 cap) { ALGO(p, a); if (p->kind != 1) return BAD_ARG; if (cap != hash_len(p->alg)) return BAD_ARG; if (p->mac) { Mac m; ZcMacInit(&m, p->alg, key, nkey); ZcHashAdd(&m.in, in, n); ZcMacEnd(&m, out); } else { Hash h; ZcHashInit(&h, p->alg); ZcHashAdd(&h, in, n); ZcHashEnd(&h, out); } return OK; }
u32 API BCryptDeriveKeyPBKDF2(Obj *a, const u8 *pw, u32 np, const u8 *salt, u32 ns, u64 count, u8 *out, u32 n, u32 fl) { ALGO(p, a); if (p->kind != 1 || !p->mac || !count || !n) return BAD_ARG; ZcPbkdf2(p->alg, pw, np, salt, ns, (u32)count, 0, out, n); return OK; }

// ---- 열쇠 ----
static Obj *new_key(const Obj *p) { Obj *o = grab(sizeof *o); o->magic = KEY; o->kind = p->kind; o->alg = p->alg; o->mode = p->mode; return o; }
static u32 sym_key(Obj *p, Obj **out, const u8 *key, u32 n) {
  if (p->kind != 2) return p->kind == 5 ? NO_SUPPORT : BAD_ARG; u32 lo = p->alg == AES ? 16 : p->alg == DES ? 8 : p->alg == DES3 ? 24 : p->alg == DES3_112 ? 16 : p->alg == RC2 ? 2 : 1, hi = p->alg == AES ? 32 : p->alg == RC4 ? 64 : p->alg == RC2 ? 16 : lo;
  if (n < lo) return BAD_ARG; if (n > hi) n = hi; if (p->alg == AES) n &= ~7;
  Obj *o = new_key(p); u32 feed = p->c.feed; ZcCipherInit(&o->c, p->alg, key, n, 0); o->c.mode = p->mode; if (feed) o->c.feed = feed; o->bits = 8 * n; *out = o; return OK;
}
u32 API BCryptGenerateSymmetricKey(Obj *a, Obj **out, void *mem, u32 nmem, const u8 *key, u32 n, u32 fl) { ALGO(p, a); if (mem && nmem && nmem < 654) return SMALL; return sym_key(p, out, key, n); }
u32 API BCryptDestroyKey(Obj *h) { GET(o, h, KEY); o->magic = 0; drop(o->rsa); drop(o); return OK; }
u32 API BCryptDuplicateKey(Obj *h, Obj **out, void *mem, u32 n, u32 fl) { GET(o, h, KEY); if (o->kind != 2) return NO_SUPPORT; Obj *d = grab(sizeof *d); memcpy(d, o, sizeof *d); *out = d; return OK; }
u32 API BCryptImportKey(Obj *a, Obj *with, const wch *type, Obj **out, void *mem, u32 nmem, const u8 *b, u32 n, u32 fl) { ALGO(p, a); const u32 *w = (u32 *)b; if (eqw(type, L"KeyDataBlob")) { if (n < 12 || w[0] != 0x4d42444b || n < 12 + w[2]) return BAD_ARG; return sym_key(p, out, b + 12, w[2]); } return NO_SUPPORT; }
u32 API BCryptGenerateKeyPair(Obj *a, Obj **out, u32 bits, u32 fl) { ALGO(p, a); if (p->kind != 3) return NO_SUPPORT; if (bits < 512 || bits > 16384 || bits & 63) return BAD_ARG; Obj *o = new_key(p); o->bits = bits; *out = o; return OK; }
u32 API BCryptFinalizeKeyPair(Obj *h, u32 fl) { GET(o, h, KEY); if (o->kind != 3 || o->rsa) return BAD_HANDLE; o->rsa = ZcRsaMake(o->bits); return OK; }
static void rev(u8 *d, const u8 *s, u32 n) { for (u32 i = 0; i < n; i++) d[i] = s[n - 1 - i]; }
// 큰 자리부터 적는 덩어리: 표식, 비트, e의 길이, n의 길이, p의 길이, q의 길이
u32 API BCryptExportKey(Obj *h, Obj *with, const wch *type, u8 *out, u32 cap, u32 *got, u32 fl) {
  GET(o, h, KEY); u32 need, *w = (u32 *)out; if (with) return NO_SUPPORT;
  if (o->kind == 2) { if (!eqw(type, L"KeyDataBlob")) return NO_SUPPORT; need = 12 + o->c.nkey; *got = need; if (!out) return OK; if (cap < need) return SMALL; w[0] = 0x4d42444b; w[1] = 1; w[2] = o->c.nkey; memcpy(out + 12, o->c.key, o->c.nkey); return OK; }
  if (!o->rsa) return BAD_HANDLE; Rsa *r = o->rsa; u32 nb = RSA_BYTES(r), hb = nb / 2, full = eqw(type, L"RSAFULLPRIVATEBLOB"), priv = full || eqw(type, L"RSAPRIVATEBLOB"), le = 0;
  if (eqw(type, L"CAPIPUBLICBLOB") || eqw(type, L"CAPIPRIVATEBLOB")) { int pr = type[5] == 'R'; if (type[4] == 'P' && type[5] == 'R') pr = 1; need = 20 + (pr ? nb / 2 * 9 : nb); if (pr && !r->priv) return NO_SUPPORT; *got = need; if (!out) return OK; if (cap < need) return SMALL; w[0] = pr ? 0x207 : 0x206; w[1] = RSA_KEYX; w[2] = pr ? 0x32415352 : 0x31415352; w[3] = r->bits; w[4] = r->e; memcpy(out + 20, r->v, need - 20); return OK; }
  if (!priv && !eqw(type, L"RSAPUBLICBLOB") && !eqw(type, L"PUBLICBLOB")) return NO_SUPPORT; if (priv && !r->priv) return NO_SUPPORT;
  for (u32 e = r->e; e; e >>= 8) le++; need = 24 + le + nb + (priv ? nb : 0) + (full ? 3 * hb + nb : 0); *got = need; if (!out) return OK; if (cap < need) return SMALL;
  w[0] = full ? 0x33415352 : priv ? 0x32415352 : 0x31415352; w[1] = r->bits; w[2] = le; w[3] = nb; w[4] = w[5] = priv ? hb : 0; u8 *q = out + 24, *v = (u8 *)r->v; rev(q, (u8 *)&r->e, le); q += le; rev(q, v, nb); q += nb; v += nb;
  if (priv) { rev(q, v, hb); rev(q + hb, v + hb, hb); q += nb; } if (full) { for (int i = 2; i < 5; i++, q += hb) rev(q, v + i * hb, hb); rev(q, v + 5 * hb, nb); }
  return OK;
}
// p와 q만 있을 때 나머지를 셈한다.
/** e의 역수를 m에 대해: (1 + k·m)이 e로 나누어떨어지는 k를 찾아 나눈다. e가 작아서 이것으로 넉넉하다 */
static void unpower(u32 *r, u32 e, const u32 *m, u32 n) {
  u32 t = 0; for (int i = 32 * n - 1; i >= 0; i--) t = ((u64)t * 2 + (m[i / 32] >> (i & 31) & 1)) % e;
  i64 a = t, b = e, x = 1, y = 0; while (a > 1 && b) { i64 q = 0, c = a, z; while (c >= b) { i64 s = b; int k = 0; while (s * 2 <= c) s *= 2, k++; c -= s; q += 1ll << k; } a = b; b = c; z = x - q * y; x = y; y = z; } // a = 1일 때 x가 t의 역수
  if (x < 0) x += e; u32 k = e - (u32)x; u64 c = 1; u32 *w = grab(4 * n + 4); for (u32 i = 0; i < n; i++) { c += (u64)m[i] * k; w[i] = c; c >>= 32; } w[n] = c;
  u32 left = 0; for (int i = n; i >= 0; i--) { u32 q = 0; for (int j = 31; j >= 0; j--) { u64 v = (u64)left * 2 + (w[i] >> j & 1); if (v >= e) v -= e, q |= 1u << j; left = v; } if (i < (int)n) r[i] = q; } drop(w);
}
static Rsa *from_primes(u32 bits, const u8 *n, u32 e, const u8 *p, const u8 *q) {
  u32 nb = bits / 8, hb = nb / 2, hw = hb / 4; Rsa *r = grab(sizeof *r + nb / 2 * 9); r->bits = bits; r->e = e; r->priv = 1; u8 *v = (u8 *)r->v; rev(v, n, nb); rev(v + nb, p, hb); rev(v + nb + hb, q, hb); u32 *P = (u32 *)(v + nb), *Q = P + hw, *a = grab(12 * nb), *z = a + hw, *phi = z + hw;
  memcpy(a, P, hb); a[0]--; memcpy(z, Q, hb); z[0]--; unpower(Q + hw, e, a, hw); unpower(Q + 2 * hw, e, z, hw); // dp, dq
  for (u32 i = 0; i < hw; i++) { u64 c = 0; for (u32 j = 0; j < hw; j++) { c += (u64)a[i] * z[j] + phi[i + j]; phi[i + j] = c; c >>= 32; } phi[i + hw] = c; } unpower(Q + 4 * hw, e, phi, 2 * hw); // d
  a[0]--; rem(z, Q, hw, P, hw); power(Q + 3 * hw, z, a, hw, P, hw); drop(a); return r; // q의 역수는 q^(p-2) mod p
}
u32 API BCryptImportKeyPair(Obj *a, Obj *with, const wch *type, Obj **out, const u8 *b, u32 n, u32 fl) {
  ALGO(p, a); if (p->kind != 3) return NO_SUPPORT; const u32 *w = (u32 *)b; Rsa *r;
  if (eqw(type, L"CAPIPUBLICBLOB") || eqw(type, L"CAPIPRIVATEBLOB") || eqw(type, L"LEGACY_RSAPUBLIC_BLOB") || eqw(type, L"LEGACY_RSAPRIVATE_BLOB")) { u32 pr = b[0] == 7; if (n < 20 || n < 20 + (pr ? w[3] / 16 * 9 : w[3] / 8)) return BAD_ARG; r = ZcRsaNew(w[3], b + 20, w[4], pr); }
  else if (n > 24 && (w[0] == 0x31415352 || w[0] == 0x32415352 || w[0] == 0x33415352)) {
    u32 nb = w[3], full = w[0] == 0x33415352, priv = w[0] != 0x31415352, e = 0; if (n < 24 + w[2] + nb + (priv ? w[4] + w[5] : 0) || w[2] > 4 || nb & 7) return BAD_ARG; const u8 *q = b + 24; for (u32 i = 0; i < w[2]; i++) e = e << 8 | *q++;
    if (priv) r = from_primes(8 * nb, q, e, q + nb, q + nb + nb / 2); else { u8 *t = grab(nb); rev(t, q, nb); r = ZcRsaNew(8 * nb, t, e, 0); drop(t); }
  } else return NO_SUPPORT;
  Obj *o = new_key(p); o->rsa = r; o->bits = r->bits; *out = o; return OK;
}

// ---- 잠그고 풀기 ----
static void ghash(Obj *o, const u8 *p, u32 n) {
  while (n) {
    u32 k = n < 16 ? n : 16, z[4] = {0}, v[4]; for (u32 i = 0; i < k; i++) o->g.y[i] ^= p[i]; for (int i = 0; i < 4; i++) v[i] = SWAP(((u32 *)o->g.h)[i]);
    for (int i = 0; i < 128; i++) { u32 m = -(o->g.y[i / 8] >> (7 - (i & 7)) & 1); for (int j = 0; j < 4; j++) z[j] ^= v[j] & m; u32 low = -(v[3] & 1); for (int j = 3; j; j--) v[j] = v[j] >> 1 | v[j - 1] << 31; v[0] = v[0] >> 1 ^ (low & 0xe1000000); }
    for (int i = 0; i < 4; i++) ((u32 *)o->g.y)[i] = SWAP(z[i]); p += k; n -= k;
  }
}
static void ctr(Obj *o, u8 *p, u32 n, u8 *c, int wide) { while (n) { for (int i = 15; i >= wide && !++c[i]; i--); u8 t[16]; memcpy(t, c, 16); block(&o->c, t, 0); u32 k = n < 16 ? n : 16; xor_in(p, t, k); p += k; n -= k; } }
static u32 gcm(Obj *o, u8 *d, u32 n, Auth *a, int dec) {
  int more = a->flags & 1 && a->flags & 2, first = !(a->flags & 1) || !a->mac || !(o->g.na | o->g.nc | o->reuse);
  if (first) { memset(&o->g, 0, sizeof o->g); block(&o->c, o->g.h, 0); if (a->nn == 12) { memcpy(o->g.j, a->nonce, 12); o->g.j[15] = 1; } else { ghash(o, a->nonce, a->nn); u32 z[4] = {0, 0, 0, SWAP(8 * a->nn)}; ghash(o, (u8 *)z, 16); memcpy(o->g.j, o->g.y, 16); memset(o->g.y, 0, 16); } memcpy(o->c.now, o->g.j, 16); o->reuse = 1; }
  if (a->na && a->aad) { ghash(o, a->aad, a->na); o->g.na += a->na; }
  if (dec) ghash(o, d, n); ctr(o, d, n, o->c.now, 12); if (!dec) ghash(o, d, n); o->g.nc += n; if (more) return OK;
  u32 z[4] = {0, SWAP(8 * o->g.na), 0, SWAP(8 * o->g.nc)}; ghash(o, (u8 *)z, 16); u8 t[16]; memcpy(t, o->g.j, 16); block(&o->c, t, 0); xor_in(t, o->g.y, 16); o->reuse = o->g.na = o->g.nc = 0;
  if (!dec) { memcpy(a->tag, t, a->nt < 16 ? a->nt : 16); return OK; } int bad = 0; for (u32 i = 0; i < a->nt; i++) bad |= t[i] ^ a->tag[i]; return bad ? BAD_TAG : OK;
}
static u32 ccm(Obj *o, u8 *d, u32 n, Auth *a, int dec) {
  u32 L = 15 - a->nn; u8 c[16] = {0}, y[16] = {0}, s[16]; c[0] = L - 1; memcpy(c + 1, a->nonce, a->nn); memcpy(s, c, 16); block(&o->c, s, 0); if (dec) ctr(o, d, n, c, a->nn + 1);
  y[0] = (a->na ? 64 : 0) | (a->nt - 2) / 2 << 3 | (L - 1); memcpy(y + 1, a->nonce, a->nn); for (u32 i = 0; i < 4 && i < L; i++) y[15 - i] = n >> 8 * i; block(&o->c, y, 0);
  if (a->na) { y[0] ^= a->na >> 8; y[1] ^= a->na; u32 at = 2; for (u32 i = 0; i < a->na; i++) { y[at++] ^= a->aad[i]; if (at == 16) { block(&o->c, y, 0); at = 0; } } if (at) block(&o->c, y, 0); }
  for (u32 i = 0; i < n; i += 16) { xor_in(y, d + i, n - i < 16 ? n - i : 16); block(&o->c, y, 0); } if (!dec) ctr(o, d, n, c, a->nn + 1); xor_in(y, s, 16);
  if (!dec) { memcpy(a->tag, y, a->nt); return OK; } int bad = 0; for (u32 i = 0; i < a->nt; i++) bad |= y[i] ^ a->tag[i]; return bad ? BAD_TAG : OK;
}
typedef struct { const wch *hash; const u8 *label; u32 nl; } Oaep;
typedef struct { const wch *hash; u32 salt; } Pss; // PKCS1은 앞 칸만 쓴다
static u32 pad_of(u32 fl, void *info, u32 *how, u32 *alg, const u8 **label, u32 *nl) { *how = fl & 2 ? 1 : fl & 4 ? 4 : 0; *alg = SHA1; *label = NULL; *nl = 0; if (*how == 4) { Oaep *i = info; if (!i || !(*alg = hash_by_name(i->hash))) return BAD_ARG; *label = i->label; *nl = i->nl; } return OK; }
static u32 crypt(Obj *h, const u8 *in, u32 n, void *info, u8 *iv, u32 niv, u8 *out, u32 cap, u32 *got, u32 fl, int dec) {
  GET(o, h, KEY); u32 zero; if (!got) got = &zero;
  if (o->kind == 3) {
    if (!o->rsa) return BAD_HANDLE; Rsa *r = o->rsa; u32 nb = RSA_BYTES(r), how, alg, nl, e; const u8 *l; if ((e = pad_of(fl, info, &how, &alg, &l, &nl))) return e;
    if (!dec) { *got = nb; if (!out) return OK; if (cap < nb) return SMALL; u8 *t = grab(nb); if (how == 0 && n != nb || !ZcPad(how, alg, in, n, l, nl, t, nb)) { drop(t); return BAD_ARG; } rev(out, t, nb); drop(t); ZcRsaPublic(r, out); u8 *q = grab(nb); rev(q, out, nb); memcpy(out, q, nb); drop(q); ZcTellRsa(0, r, out, nb); return OK; }
    if (!r->priv) return BAD_ARG; if (n != nb) return BAD_ARG; if (!out) { *got = nb; return OK; } u8 *t = grab(2 * nb); rev(t, in, nb); ZcRsaPrivate(r, t); rev(t + nb, t, nb); int k = ZcUnpad(how, alg, l, nl, t + nb, nb, t); if (k >= 0) { *got = k; if (cap >= (u32)k) memcpy(out, t, k); } drop(t); if (k >= 0 && cap >= (u32)k) ZcTellRsa(1, r, out, k); return k < 0 ? BAD_ARG : cap < (u32)k ? SMALL : OK;
  }
  if (o->kind != 2) return BAD_HANDLE; u32 b = o->c.block;
  if (o->mode >= GCM) { Auth *a = info; if (!a || a->size != sizeof *a && a->size < 56) return BAD_ARG; *got = n; if (!out && n) return OK; if (cap < n) return SMALL; if (out != in) memmove(out, in, n); u32 e = o->mode == GCM ? gcm(o, out, n, a, dec) : ccm(o, out, n, a, dec); if (e == BAD_TAG && n) memset(out, 0, n); if (!e) ZcTell(dec, &o->c, out, n); return e; }
  u32 pad = fl & 1, full = !dec && pad ? (n / b + 1) * b : n; if (o->alg == RC4) full = n; else if (!(pad && !dec) && n % b && o->mode != CFB) return BAD_SIZE;
  *got = full; if (!out) return OK; if (iv && niv < b && o->alg != RC4 && o->mode != ECB) return BAD_ARG; if (cap < (dec && pad ? n : full)) if (!(dec && pad)) return SMALL;
  u8 *t = grab(full + 16); memcpy(t, in, n); if (full > n) memset(t + n, full - n, full - n); if (iv && o->mode != ECB) memcpy(o->c.iv, iv, b); else if (o->alg != RC4) memset(o->c.iv, 0, 16); o->c.fresh = 1; ZcCrypt(&o->c, t, full, dec);
  if (iv && o->mode != ECB && o->alg != RC4) memcpy(iv, o->c.now, b);
  if (dec && pad && n) { u32 k = t[n - 1], bad = !k || k > b; for (u32 i = 0; !bad && i < k; i++) bad = t[n - 1 - i] != k; if (bad) { drop(t); return BAD_DATA; } full = n - k; *got = full; if (cap < full) { drop(t); return SMALL; } }
  memcpy(out, t, full); drop(t); ZcTell(dec, &o->c, out, full); return OK;
}
u32 API BCryptEncrypt(Obj *h, const u8 *in, u32 n, void *info, u8 *iv, u32 niv, u8 *out, u32 cap, u32 *got, u32 fl) { return crypt(h, in, n, info, iv, niv, out, cap, got, fl, 0); }
u32 API BCryptDecrypt(Obj *h, const u8 *in, u32 n, void *info, u8 *iv, u32 niv, u8 *out, u32 cap, u32 *got, u32 fl) { return crypt(h, in, n, info, iv, niv, out, cap, got, fl, 1); }
u32 API BCryptSignHash(Obj *h, void *info, const u8 *in, u32 n, u8 *out, u32 cap, u32 *got, u32 fl) {
  GET(o, h, KEY); if (o->kind != 3 || !o->rsa || !o->rsa->priv) return NO_SUPPORT; u32 nb = RSA_BYTES(o->rsa); *got = nb; if (!out) return OK; if (cap < nb) return SMALL; Pss *i = info; u32 alg = i && i->hash ? hash_by_name(i->hash) : 0; u8 *t = grab(nb);
  int ok = fl & 8 ? ZcPad(8, alg, in, n, NULL, i->salt, t, nb) : ZcPad(2, alg, in, n, NULL, 0, t, nb); if (ok) { u8 *q = grab(nb); rev(q, t, nb); ZcRsaPrivate(o->rsa, q); rev(out, q, nb); drop(q); } drop(t); return ok ? OK : BAD_ARG;
}
u32 API BCryptVerifySignature(Obj *h, void *info, const u8 *in, u32 n, const u8 *sig, u32 ns, u32 fl) { GET(o, h, KEY); if (o->kind != 3 || !o->rsa) return NO_SUPPORT; u32 nb = RSA_BYTES(o->rsa); Pss *i = info; u32 alg = i && i->hash ? hash_by_name(i->hash) : 0; if (ns != nb) return BAD_SIGN; u8 *t = grab(2 * nb); rev(t, sig, nb); ZcRsaPublic(o->rsa, t); rev(t + nb, t, nb); int r = ZcUnpad(fl & 8 ? 8 : 2, alg, in, n, t + nb, nb, t); drop(t); return r < 0 ? BAD_SIGN : OK; }
