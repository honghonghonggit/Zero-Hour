// advapi32.dll 가운데 옛 암호 함수(Crypt…). 레지스트리와 나머지는 본체(win/advapi.rs)에 있고, 여기 없는 이름은 저절로 그쪽으로 간다.
#include "win.h"
#include "crypt.h"
void *K HeapAlloc(void *, u32, u32);
int K HeapFree(void *, u32, void *);
void K SetLastError(u32);
u32 K GetLastError(void);
u32 K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, const char *, int *);
int K MultiByteToWideChar(u32, u32, const char *, int, wch *, int);
void K ZhRandom(void *, u32);
static void *grab(u32 n) { return HeapAlloc(NULL, 8, n); }
static void drop(void *p) { if (p) HeapFree(NULL, 0, p); }
static int fail(u32 e) { SetLastError(e); return 0; }
enum { BAD_UID = 0x80090001, BAD_HASH, BAD_KEY, BAD_LEN, BAD_DATA, BAD_SIG, BAD_VER, BAD_ALG, BAD_FLAGS, BAD_TYPE, BAD_STATE, HASH_DONE, NO_KEY, BAD_SET = 0x80090016 };

typedef struct Box { struct Box *next; wch name[128]; Rsa *k[2]; } Box; // 이름 붙은 열쇠 상자
static Box *boxes;
typedef struct { u32 magic, count, type, verify, bits; Box *box; wch name[128]; } Prov;
typedef struct { u32 magic; Prov *p; u32 alg, flags, eff, bits, salt; Cipher c; Rsa *rsa; int own; } Key;
typedef struct { u32 magic; Prov *p; u32 alg, done, inner; Hash h; Mac m; Key *key; u8 val[64]; u32 size; } HashObj;
#define PROV 0x56505031
#define KEY 0x59454b32
#define HSH 0x48534832
#define GET(T, o, h, m, e) T *o = (T *)(h); if (!o) return fail(87); if ( (u32)o < 0x10000 || o->magic != m) return fail(e)
static u32 hash_len(u32 a) { return a == MD4 || a == MD5 ? 16 : a == SHA1 ? 20 : a == SHA256 ? 32 : a == SHA384 ? 48 : a == SHA512 ? 64 : a == SSL3 ? 36 : 0; }
static u32 key_len(u32 a) { return a == AES128 ? 16 : a == AES192 ? 24 : a == AES256 ? 32 : a == DES ? 8 : a == DES3 ? 24 : a == DES3_112 ? 16 : 0; }
static int samew(const wch *a, const wch *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static int has(const wch *s, const wch *t) { for (; *s; s++) { int i = 0; while (t[i] && s[i] == t[i]) i++; if (!t[i]) return 1; } return 0; }
static const wch BASE[] = L"Microsoft Base Cryptographic Provider v1.0", STRONG[] = L"Microsoft Strong Cryptographic Provider", ENH[] = L"Microsoft Enhanced Cryptographic Provider v1.0", AESP[] = L"Microsoft Enhanced RSA and AES Cryptographic Provider", CHAN[] = L"Microsoft RSA SChannel Cryptographic Provider";
static const struct { u32 type; const wch *name; } PROVS[] = {{1, BASE}, {1, STRONG}, {1, ENH}, {24, AESP}, {24, L"Microsoft Enhanced RSA and AES Cryptographic Provider (Prototype)"}, {12, CHAN}};

int API CryptAcquireContextW(Prov **out, const wch *box, const wch *prov, u32 type, u32 fl) {
  if (!type || type > 999) return fail(0x80090014);
  const wch *name = prov && *prov ? prov : type == 24 ? AESP : type == 12 ? CHAN : STRONG; int known = 0, right = 0;
  for (u32 i = 0; i < countof(PROVS); i++) if (samew(PROVS[i].name, name)) known = 1, right |= PROVS[i].type == type;
  if (type != 1 && type != 24 && type != 12) return fail(0x80090017); if (!known) return fail(0x80090019); if (!right) return fail(0x8009001B);
  if (fl & 0xf0000000 && box && *box && !(fl & 0x18)) return fail(BAD_FLAGS);
  Prov *p = grab(sizeof *p); p->magic = PROV; p->count = 1; p->type = type; p->verify = fl >> 28 == 15; p->bits = name[10] == 'B' && name[11] == 'a' ? 40 : 128; for (int i = 0; i < 127 && name[i]; i++) p->name[i] = name[i];
  if (!p->verify) {
    const wch *want = box && *box ? box : L"visitor"; Box **b = &boxes; while (*b && !samew((*b)->name, want)) b = &(*b)->next;
    if (fl & 0x10) { drop(p); if (!*b) return fail(BAD_SET); Box *d = *b; *b = d->next; drop(d->k[0]); drop(d->k[1]); drop(d); if (out) *out = NULL; return 1; }
    if (fl & 8) { if (*b) { drop(p); return fail(0x8009000F); } *b = grab(sizeof(Box)); for (int i = 0; i < 127 && want[i]; i++) (*b)->name[i] = want[i]; } else if (!*b) { drop(p); return fail(BAD_SET); }
    p->box = *b;
  } else p->box = grab(sizeof(Box));
  *out = p; return 1;
}
static wch *wide(const char *s) { if (!s) return NULL; int n = MultiByteToWideChar(0, 0, s, -1, NULL, 0); wch *w = grab(2 * n + 2); MultiByteToWideChar(0, 0, s, -1, w, n); return w; }
int API CryptAcquireContextA(Prov **out, const char *box, const char *prov, u32 type, u32 fl) { wch *b = wide(box), *p = wide(prov); int r = CryptAcquireContextW(out, b, p, type, fl); u32 e = GetLastError(); drop(b); drop(p); SetLastError(e); return r; }
int API CryptContextAddRef(Prov *h, u32 *r, u32 fl) { GET(Prov, p, h, PROV, BAD_UID); p->count++; return 1; }
int API CryptReleaseContext(Prov *h, u32 fl) { GET(Prov, p, h, PROV, BAD_UID); if (!--p->count) { p->magic = 0; if (p->verify) { drop(p->box->k[0]); drop(p->box->k[1]); drop(p->box); } drop(p); } return 1; }
int API CryptGenRandom(Prov *h, u32 n, void *b) { GET(Prov, p, h, PROV, BAD_UID); ZhRandom(b, n); return 1; }
static int give(void *out, u32 *n, const void *v, u32 k) { u32 cap = *n; *n = k; if (!out) return 1; if (cap < k) return fail(234); memcpy(out, v, k); return 1; }
int API CryptEnumProvidersW(u32 i, u32 *r, u32 fl, u32 *type, wch *name, u32 *n) { if (i >= countof(PROVS)) return fail(259); *type = PROVS[i].type; u32 k = 0; while (PROVS[i].name[k]) k++; return give(name, n, PROVS[i].name, 2 * k + 2); }
int API CryptEnumProvidersA(u32 i, u32 *r, u32 fl, u32 *type, char *name, u32 *n) { if (i >= countof(PROVS)) return fail(259); *type = PROVS[i].type; char b[100]; u32 k = 0; do b[k] = PROVS[i].name[k]; while (b[k++]); return give(name, n, b, k); }
int API CryptGetDefaultProviderW(u32 type, u32 *r, u32 fl, wch *name, u32 *n) { const wch *s = type == 24 ? AESP : type == 12 ? CHAN : STRONG; u32 k = 0; while (s[k]) k++; return give(name, n, s, 2 * k + 2); }
int API CryptGetDefaultProviderA(u32 type, u32 *r, u32 fl, char *name, u32 *n) { const wch *s = type == 24 ? AESP : type == 12 ? CHAN : STRONG; char b[100]; u32 k = 0; do b[k] = s[k]; while (b[k++]); return give(name, n, b, k); }
int API CryptSetProvParam(Prov *h, u32 what, const void *v, u32 fl) { GET(Prov, p, h, PROV, BAD_UID); return 1; }
int API CryptGetProvParam(Prov *h, u32 what, u8 *out, u32 *n, u32 fl) {
  GET(Prov, p, h, PROV, BAD_UID); static u32 at; u32 v; char b[128]; u32 k = 0;
  static const struct { u32 alg, def, lo, hi; const char *s, *l; } A[] = {{RC2, 128, 40, 128, "RC2", "RSA Data Security's RC2"}, {RC4, 128, 40, 128, "RC4", "RSA Data Security's RC4"}, {DES, 56, 56, 56, "DES", "Data Encryption Standard (DES)"}, {DES3_112, 112, 112, 112, "3DES TWO KEY", "Two Key Triple DES"}, {DES3, 168, 168, 168, "3DES", "Three Key Triple DES"}, {SHA1, 160, 160, 160, "SHA-1", "Secure Hash Algorithm (SHA-1)"}, {MD4, 128, 128, 128, "MD4", "Message Digest 4 (MD4)"}, {MD5, 128, 128, 128, "MD5", "Message Digest 5 (MD5)"}, {HMAC, 0, 0, 0, "HMAC", "Hugo's MAC (HMAC)"}, {RSA_SIGN, 1024, 384, 16384, "RSA_SIGN", "RSA Signature"}, {RSA_KEYX, 1024, 384, 16384, "RSA_KEYX", "RSA Key Exchange"}, {AES128, 128, 128, 128, "AES 128", "Advanced Encryption Standard (AES-128)"}, {AES192, 192, 192, 192, "AES 192", "Advanced Encryption Standard (AES-192)"}, {AES256, 256, 256, 256, "AES 256", "Advanced Encryption Standard (AES-256)"}, {SHA256, 256, 256, 256, "SHA-256", "Secure Hash Algorithm (SHA-256)"}, {SHA384, 384, 384, 384, "SHA-384", "Secure Hash Algorithm (SHA-384)"}, {SHA512, 512, 512, 512, "SHA-512", "Secure Hash Algorithm (SHA-512)"}};
  switch (what) {
    case 1: case 22: { if (fl & 1) at = 0; if (at >= (p->type == 24 ? countof(A) : 11)) return fail(259); u32 x[32] = {0}; x[0] = A[at].alg; x[1] = A[at].def; const char *s = A[at].s, *l = A[at].l; u32 ns = 0, nl = 0; while (s[ns++]); while (l[nl++]); if (what == 1) { x[2] = ns; memcpy(x + 3, s, ns); k = 32; } else { x[2] = A[at].lo; x[3] = A[at].hi; x[5] = ns; memcpy(x + 6, s, ns); x[11] = nl; memcpy(x + 12, l, nl); k = 88; } if (out && *n < k) { *n = k; return fail(234); } if (out) at++; return give(out, n, x, k); }
    case 3: v = 2; break; case 4: do b[k] = p->name[k]; while (b[k++]); return give(out, n, b, k); case 5: v = 0x200; break; case 6: case 36: do b[k] = p->box->name[k]; while (b[k++]); return give(out, n, b, k); case 16: v = p->type; break; case 17: v = 3; break;
    default: return fail(BAD_TYPE);
  }
  return give(out, n, &v, 4);
}

// ---- 해시 ----
int API CryptCreateHash(Prov *h, u32 alg, Key *key, u32 fl, HashObj **out) {
  GET(Prov, p, h, PROV, BAD_UID); if (!hash_len(alg) && alg != HMAC || alg == SSL3) return fail(BAD_ALG); if (alg >= SHA256 && p->type != 24) return fail(BAD_ALG);
  if (alg == HMAC && (!key || key->magic != KEY || key->rsa)) return fail(BAD_KEY); HashObj *o = grab(sizeof *o); o->magic = HSH; o->p = p; o->alg = alg; o->key = key; if (alg != HMAC) ZcHashInit(&o->h, alg); *out = o; return 1;
}
int API CryptDestroyHash(HashObj *h) { GET(HashObj, o, h, HSH, BAD_HASH); o->magic = 0; drop(o); return 1; }
int API CryptDuplicateHash(HashObj *h, u32 *r, u32 fl, HashObj **out) { GET(HashObj, o, h, HSH, BAD_HASH); *out = grab(sizeof *o); memcpy(*out, o, sizeof *o); return 1; }
int API CryptHashData(HashObj *h, const void *b, u32 n, u32 fl) { GET(HashObj, o, h, HSH, BAD_HASH); if (fl & ~1) return fail(BAD_FLAGS); if (o->done) return fail(BAD_STATE); if (o->alg == HMAC && !o->inner) return fail(BAD_STATE); ZcHashAdd(o->alg == HMAC ? &o->m.in : &o->h, b, n); return 1; }
int API CryptHashSessionKey(HashObj *h, Key *k, u32 fl) { GET(HashObj, o, h, HSH, BAD_HASH); GET(Key, key, k, KEY, BAD_KEY); return CryptHashData(o, key->c.key, key->c.nkey, 0); }
static void settle(HashObj *o) { if (o->done) return; if (o->alg == HMAC) { ZcMacEnd(&o->m, o->val); o->size = hash_len(o->inner); } else { ZcHashEnd(&o->h, o->val); o->size = hash_len(o->alg); } o->done = 1; }
int API CryptGetHashParam(HashObj *h, u32 what, u8 *out, u32 *n, u32 fl) {
  GET(HashObj, o, h, HSH, BAD_HASH); u32 len = hash_len(o->alg == HMAC ? o->inner : o->alg);
  if (what == 1) return give(out, n, &o->alg, 4); if (what == 4) return give(out, n, &len, 4); if (what != 2) return fail(BAD_TYPE);
  if (!out) { *n = len; return 1; } if (*n < len) { *n = len; return fail(234); } settle(o); return give(out, n, o->val, len);
}
int API CryptSetHashParam(HashObj *h, u32 what, const u32 *v, u32 fl) {
  GET(HashObj, o, h, HSH, BAD_HASH);
  if (what == 5 && o->alg == HMAC) { o->inner = v[0]; if (!hash_len(o->inner)) return fail(BAD_ALG); ZcMacInit(&o->m, o->inner, o->key->c.key, o->key->c.nkey); return 1; }
  if (what == 2) { if (o->done) return fail(BAD_STATE); o->size = hash_len(o->alg == HMAC ? o->inner : o->alg); memcpy(o->val, v, o->size); o->done = 1; return 1; } return fail(BAD_TYPE);
}

// ---- 열쇠 ----
static Key *new_key(Prov *p, u32 alg, u32 fl) { Key *k = grab(sizeof *k); k->magic = KEY; k->p = p; k->alg = alg; k->flags = fl; k->own = 1; return k; }
static void set_sym(Key *k, const u8 *b, u32 n) { // 40비트 열쇠에는 0으로 채운 소금이 붙는다
  u8 t[64] = {0}; memcpy(t, b, n); k->bits = 8 * n; u32 all = n; if (n == 5 && (k->alg == RC4 || k->alg == RC2) && !(k->flags & 0x10)) k->salt = 11, all = 16; u32 eff = k->alg == RC2 ? k->eff ? k->eff : k->p->bits == 40 ? 40 : 8 * n : 0; u32 mode = k->c.block ? k->c.mode : CBC; u8 iv[16]; memcpy(iv, k->c.iv, 16);
  ZcCipherInit(&k->c, k->alg, t, all, eff); k->c.mode = mode; memcpy(k->c.iv, iv, 16);
}
static int size_of(Prov *p, u32 alg, u32 fl) { // 만들 열쇠의 바이트 수. 0이면 모르는 암호, -1이면 크기가 틀림
  u32 b = fl >> 16, k = key_len(alg); if (alg >= AES128 && alg <= AES256 && p->type != 24) return 0; if (k) return b && b != 8 * k && !(alg == DES && b == 56) && !(alg == DES3 && b == 168) && !(alg == DES3_112 && b == 112) ? -1 : k; if (alg != RC4 && alg != RC2) return 0; if (!b) b = p->bits; return b < 40 || b > 128 || b & 7 ? -1 : b / 8;
}
static void odd(u8 *b, u32 n) { for (u32 i = 0; i < n; i++) { u8 p = b[i] >> 1; p ^= p >> 4; p ^= p >> 2; p ^= p >> 1; b[i] = b[i] & 254 | ~p & 1; } }
int API CryptGenKey(Prov *h, u32 alg, u32 fl, Key **out) {
  GET(Prov, p, h, PROV, BAD_UID);
  if (alg == 1 || alg == 2 || alg == RSA_KEYX || alg == RSA_SIGN) { u32 bits = fl >> 16; if (!bits) bits = p->bits == 40 ? 512 : 1024; if (bits < 384 || bits > 16384 || bits & 7) return fail(BAD_FLAGS); bits &= ~63; int i = alg == 2 || alg == RSA_SIGN; Rsa *r = ZcRsaMake(bits); drop(p->box->k[i]); p->box->k[i] = r; Key *k = new_key(p, i ? RSA_SIGN : RSA_KEYX, fl); k->rsa = r; k->own = 0; k->bits = bits; *out = k; return 1; }
  int n = size_of(p, alg, fl); if (!n) return fail(BAD_ALG); if (n < 0) return fail(BAD_FLAGS); u8 b[32]; ZhRandom(b, n); if (alg == DES || alg == DES3 || alg == DES3_112) odd(b, n); Key *k = new_key(p, alg, fl); set_sym(k, b, n); *out = k; return 1;
}
int API CryptDeriveKey(Prov *h, u32 alg, HashObj *hash, u32 fl, Key **out) {
  GET(Prov, p, h, PROV, BAD_UID); GET(HashObj, o, hash, HSH, BAD_HASH); int n = size_of(p, alg, fl); if (!n) return fail(BAD_ALG); if (n < 0) return fail(BAD_FLAGS);
  settle(o); u8 v[128]; u32 a = o->alg == HMAC ? o->inner : o->alg; memcpy(v, o->val, o->size); int sha2 = a >= SHA256; // 해시가 짧거나 AES·3DES를 SHA-2가 아닌 것으로 만들 때는 두 벌로 늘린다
  if (o->size < (u32)n || !sha2 && ((alg >= AES128 && alg <= AES256) || alg == DES3)) { u8 x[64], y[64]; for (u32 i = 0; i < 64; i++) { u8 b = i < o->size ? o->val[i] : 0; x[i] = b ^ 0x36; y[i] = b ^ 0x5c; } Hash q; ZcHashInit(&q, a); ZcHashAdd(&q, x, 64); ZcHashEnd(&q, v); ZcHashInit(&q, a); ZcHashAdd(&q, y, 64); ZcHashEnd(&q, v + o->size); }
  Key *k = new_key(p, alg, fl); set_sym(k, v, n); *out = k; return 1;
}
int API CryptDestroyKey(Key *h) { GET(Key, k, h, KEY, BAD_KEY); k->magic = 0; if (k->own) drop(k->rsa); drop(k); return 1; }
int API CryptDuplicateKey(Key *h, u32 *r, u32 fl, Key **out) { GET(Key, k, h, KEY, BAD_KEY); Key *d = grab(sizeof *d); memcpy(d, k, sizeof *d); if (k->rsa && k->own) d->rsa = ZcRsaNew(k->rsa->bits, k->rsa->v, k->rsa->e, k->rsa->priv); *out = d; return 1; }
int API CryptGetUserKey(Prov *h, u32 which, Key **out) { GET(Prov, p, h, PROV, BAD_UID); if (which != 1 && which != 2 || !p->box->k[which - 1]) return fail(NO_KEY); Key *k = new_key(p, which == 2 ? RSA_SIGN : RSA_KEYX, 1); k->rsa = p->box->k[which - 1]; k->own = 0; k->bits = k->rsa->bits; *out = k; return 1; }
int API CryptSetKeyParam(Key *h, u32 what, const u8 *v, u32 fl) {
  GET(Key, k, h, KEY, BAD_KEY); u32 n = *(u32 *)v;
  switch (what) {
    case 1: memcpy(k->c.iv, v, k->c.block == 16 ? 16 : 8); k->c.fresh = 1; return 1; case 3: return n == 1 ? 1 : fail(BAD_DATA); case 4: if (n < 1 || n > 4 || n == OFB) return fail(n == OFB ? BAD_ALG : BAD_DATA); k->c.mode = n; k->c.fresh = 1; return 1; case 5: k->c.feed = n; return 1; case 6: return 1;
    case 19: if (k->alg != RC2 || !n || n > 1024) return fail(BAD_DATA); { k->eff = n; u8 b[32]; memcpy(b, k->c.key, 32); set_sym(k, b, k->bits / 8); } return 1; case 2: case 10: return 1;
  } return fail(BAD_TYPE);
}
int API CryptGetKeyParam(Key *h, u32 what, u8 *out, u32 *n, u32 fl) {
  GET(Key, k, h, KEY, BAD_KEY); u32 v;
  switch (what) { case 1: return give(out, n, k->c.iv, k->c.block == 16 ? 16 : 8); case 3: v = 1; break; case 4: v = k->c.mode; break; case 5: v = k->c.feed; break; case 6: v = 0xffffffff; break; case 7: v = k->alg; break; case 8: v = k->rsa ? k->bits : k->alg == RC4 ? 0 : 8 * k->c.block; break; case 9: v = k->alg == DES3 ? 192 : k->alg == DES ? 64 : k->bits; break; case 19: v = k->eff ? k->eff : k->bits; break; case 2: case 10: { static u8 zero[16]; return give(out, n, zero, k->salt); } default: return fail(BAD_TYPE); }
  return give(out, n, &v, 4);
}
// 덩어리의 머리: 종류 1, 판 1, 빈칸 2, 암호 4. 그 뒤는 종류마다 다르다
int API CryptExportKey(Key *h, Key *with, u32 type, u32 fl, u8 *out, u32 *n) {
  GET(Key, k, h, KEY, BAD_KEY); u32 need, head[5] = {type | 0x200, k->alg};
  if (type == 6 || type == 7) { if (!k->rsa) return fail(BAD_KEY); Rsa *r = k->rsa; if (type == 7 && (!r->priv || !(k->flags & 1))) return fail(r->priv ? 0x8009000B : BAD_KEY); u32 nb = r->bits / 8, body = type == 7 ? nb / 2 * 9 : nb; head[2] = type == 7 ? 0x32415352 : 0x31415352; head[3] = r->bits; head[4] = r->e; need = 20 + body; u32 cap = *n; *n = need; if (!out) return 1; if (cap < need) return fail(234); memcpy(out, head, 20); memcpy(out + 20, r->v, body); return 1; }
  if (k->rsa) return fail(BAD_KEY); if (type == 8 || type == 1) { if (type == 8 && !(k->flags & 1)) return fail(0x8009000B);
    u32 kn = k->bits / 8; if (type == 8) { need = 12 + kn; u32 cap = *n; *n = need; if (!out) return 1; if (cap < need) return fail(234); head[2] = kn; memcpy(out, head, 12); memcpy(out + 12, k->c.key, kn); return 1; }
    GET(Key, w, with, KEY, 0x80090003); if (!w->rsa) return fail(BAD_KEY); u32 nb = w->rsa->bits / 8; need = 12 + nb; u32 cap = *n; *n = need; if (!out) return 1; if (cap < need) return fail(234);
    head[2] = RSA_KEYX; u8 *t = grab(nb); ZcPad(fl & 0x40 ? 4 : 1, SHA1, k->c.key, kn, NULL, 0, t, nb); memcpy(out, head, 12); for (u32 i = 0; i < nb; i++) out[12 + i] = t[nb - 1 - i]; drop(t); 
    ZcRsaPublic(w->rsa, out + 12); ZcTellRsa(0, w->rsa, out + 12, nb); return 1; }
  return fail(BAD_TYPE);
}
static int rsa_open(const Rsa *r, u32 oaep, u8 *b, u8 *out) { u32 nb = r->bits / 8; ZcRsaPrivate(r, b); u8 *t = grab(nb); for (u32 i = 0; i < nb; i++) t[i] = b[nb - 1 - i]; int k = ZcUnpad(oaep ? 4 : 1, SHA1, NULL, 0, t, nb, out); drop(t); return k; }
int API CryptImportKey(Prov *h, const u8 *b, u32 n, Key *with, u32 fl, Key **out) {
  GET(Prov, p, h, PROV, BAD_UID); const u32 *w = (u32 *)b; if (n < 8) return fail(BAD_DATA); if (b[1] != 2) return fail(BAD_VER);
  if (b[0] == 6 || b[0] == 7) { u32 pr = b[0] == 7; if (n < 20 || w[2] != (pr ? 0x32415352 : 0x31415352) || w[3] > 16384 || n < 20 + (pr ? w[3] / 16 * 9 : w[3] / 8)) return fail(BAD_DATA); Key *k = new_key(p, w[1] == RSA_SIGN ? RSA_SIGN : RSA_KEYX, fl | !pr); k->rsa = ZcRsaNew(w[3], b + 20, w[4], pr); k->bits = w[3]; if (pr) { Rsa **s = &p->box->k[w[1] == RSA_SIGN]; drop(*s); *s = k->rsa; k->own = 0; } *out = k; return 1; }
  if (b[0] == 8) { if (n < 12 || n < 12 + w[2] || w[2] > 32) return fail(BAD_DATA); if (w[1] >= AES128 && w[1] <= AES256 && p->type != 24 || !(key_len(w[1]) || w[1] == RC4 || w[1] == RC2)) return fail(BAD_ALG); if (key_len(w[1]) && key_len(w[1]) != w[2]) return fail(BAD_DATA); Key *k = new_key(p, w[1], fl); set_sym(k, b + 12, w[2]); *out = k; return 1; }
  if (b[0] == 1) {
    Rsa *r = NULL; if (with) { GET(Key, x, with, KEY, BAD_KEY); r = x->rsa; } else r = p->box->k[0]; if (!r || !r->priv) return fail(NO_KEY); u32 nb = r->bits / 8; if (n < 12 + nb) return fail(BAD_DATA); u8 *t = grab(2 * nb); memcpy(t, b + 12, nb); int k = rsa_open(r, fl & 0x40, t, t + nb); if (k < 0 || k > 32) { drop(t); return fail(BAD_DATA); }
    Key *o = new_key(p, w[1], fl); set_sym(o, t + nb, k); drop(t); *out = o; return 1;
  }
  return fail(BAD_TYPE);
}

// ---- 잠그고 풀기 ----
int API CryptEncrypt(Key *h, HashObj *hash, int last, u32 fl, u8 *b, u32 *n, u32 cap) {
  GET(Key, k, h, KEY, BAD_KEY); u32 len = *n; if (hash && b) CryptHashData(hash, b, len, 0);
  if (k->rsa) { u32 nb = k->rsa->bits / 8, oaep = fl & 0x40; if (!b) { *n = nb; return 1; } if (cap < nb) { *n = nb; return fail(234); } if (len + (oaep ? 42 : 11) > nb) return fail(BAD_LEN); u8 *t = grab(nb); ZcPad(oaep ? 4 : 1, SHA1, b, len, NULL, 0, t, nb); for (u32 i = 0; i < nb; i++) b[i] = t[nb - 1 - i]; drop(t); ZcRsaPublic(k->rsa, b); *n = nb; ZcTellRsa(0, k->rsa, b, nb); return 1; }
  if (k->alg == RC4) { if (b) { if (cap < len) { return fail(234); } ZcCrypt(&k->c, b, len, 0); ZcTell(0, &k->c, b, len); if (last) { u8 t[32]; memcpy(t, k->c.key, 32); u32 m = k->c.nkey; ZcCipherInit(&k->c, RC4, t, m, 0); } } return 1; }
  u32 z = k->c.block, full = last ? (len / z + 1) * z : len; if (!last && len % z) { if (!b) { *n = (len / z + 1) * z; return 1; } return fail(BAD_DATA); }
  if (!b) { *n = full; return 1; } if (cap < full) { *n = full; return fail(234); } if (last) memset(b + len, full - len, full - len);
  ZcCrypt(&k->c, b, full, 0); ZcTell(0, &k->c, b, full); if (last) k->c.fresh = 1; *n = full; return 1;
}
int API CryptDecrypt(Key *h, HashObj *hash, int last, u32 fl, u8 *b, u32 *n) {
  GET(Key, k, h, KEY, BAD_KEY); u32 len = *n;
  if (k->rsa) { u32 nb = k->rsa->bits / 8; if (len != nb) return fail(BAD_LEN); if (!k->rsa->priv) return fail(BAD_KEY); u8 *t = grab(nb); int r = rsa_open(k->rsa, fl & 0x40, b, t); if (r >= 0) memcpy(b, t, r); drop(t); if (r < 0) return fail(BAD_DATA); *n = r; ZcTellRsa(1, k->rsa, b, r); return 1; }
  if (k->alg == RC4) { ZcCrypt(&k->c, b, len, 1); ZcTell(1, &k->c, b, len); if (last) { u8 t[32]; memcpy(t, k->c.key, 32); u32 m = k->c.nkey; ZcCipherInit(&k->c, RC4, t, m, 0); } }
  else { u32 z = k->c.block; if (len % z || last && !len) return fail(BAD_LEN); ZcCrypt(&k->c, b, len, 1); if (last) { k->c.fresh = 1; u32 p = b[len - 1], bad = !p || p > z; for (u32 i = 0; !bad && i < p; i++) bad = b[len - 1 - i] != p; if (bad) return fail(BAD_DATA); *n = len -= p; } ZcTell(1, &k->c, b, len); }
  if (hash) CryptHashData(hash, b, *n, 0); return 1;
}
int API CryptSignHashW(HashObj *h, u32 which, const wch *d, u32 fl, u8 *sig, u32 *n) {
  GET(HashObj, o, h, HSH, BAD_HASH); if (which != 1 && which != 2) return fail(BAD_ALG); Rsa *r = o->p->box->k[which - 1]; if (!r || !r->priv) return fail(NO_KEY); u32 nb = r->bits / 8, cap = *n; *n = nb; if (!sig) return 1; if (cap < nb) return fail(234);
  settle(o); u8 *t = grab(nb); ZcPad(2, fl & 1 ? 0 : o->alg, o->val, o->size, NULL, 0, t, nb); for (u32 i = 0; i < nb; i++) sig[i] = t[nb - 1 - i]; drop(t); ZcRsaPrivate(r, sig); return 1;
}
int API CryptSignHashA(HashObj *h, u32 which, const char *d, u32 fl, u8 *sig, u32 *n) { return CryptSignHashW(h, which, NULL, fl, sig, n); }
int API CryptVerifySignatureW(HashObj *h, const u8 *sig, u32 n, Key *key, const wch *d, u32 fl) { GET(HashObj, o, h, HSH, BAD_HASH); GET(Key, k, key, KEY, BAD_KEY); if (!k->rsa) return fail(BAD_KEY); u32 nb = k->rsa->bits / 8; if (n != nb) return fail(BAD_SIG); settle(o); u8 *t = grab(2 * nb); memcpy(t, sig, nb); ZcRsaPublic(k->rsa, t); for (u32 i = 0; i < nb; i++) t[nb + i] = t[nb - 1 - i]; int r = ZcUnpad(2, fl & 1 ? 0 : o->alg, o->val, o->size, t + nb, nb, t); drop(t); return r < 0 ? fail(BAD_SIG) : 1; }
int API CryptVerifySignatureA(HashObj *h, const u8 *sig, u32 n, Key *key, const char *d, u32 fl) { return CryptVerifySignatureW(h, sig, n, key, NULL, fl); }

// RtlEncryptMemory와 RtlDecryptMemory의 본이름. 메모리에 잠깐 두는 값을 가린다
static u32 veil(u8 *p, u32 n, int dec) { if (n & 7) return 0xC000000D; static u8 key[24]; if (!key[0]) ZhRandom(key, 24), key[0] |= 1; Cipher c; ZcCipherInit(&c, DES3, key, 24, 0); c.mode = ECB; ZcCrypt(&c, p, n, dec); return 0; }
u32 API SystemFunction040(u8 *p, u32 n, u32 fl) { return veil(p, n, 0); }
u32 API SystemFunction041(u8 *p, u32 n, u32 fl) { return veil(p, n, 1); }
// RtlGenRandom의 본이름
int API SystemFunction036(void *p, u32 n) { ZhRandom(p, n); return 1; }
int API DllMain(u32 h, u32 why, void *r) { return 1; }
#include "adv_acl.h"
#include "adv_lsa.h"
