// crypt32.dll 가운데 암호와 글자 바꾸기. 인증서는 본체(win/refuse.rs)가 "없다"고 답한다.
#include "win.h"
#include "crypt.h"
void *K HeapAlloc(void *, u32, u32);
void *K HeapReAlloc(void *, u32, void *, u32);
int K HeapFree(void *, u32, void *);
void *K LocalAlloc(u32, u32);
void K SetLastError(u32);
void K ZhRandom(void *, u32);
// from advapi32.dll
int K CryptImportKey(u32, const u8 *, u32, u32, u32, uptr *);
int K CryptGetUserKey(u32, u32, uptr *);
int K CryptExportKey(u32, u32, u32, u32, u8 *, u32 *);
int K CryptDestroyKey(u32);
u32 K SystemFunction040(u8 *, u32, u32);
u32 K SystemFunction041(u8 *, u32, u32);
static void *grab(u32 n) { return HeapAlloc(NULL, 8, n); }
static void drop(void *p) { if (p) HeapFree(NULL, 0, p); }
static int fail(u32 e) { SetLastError(e); return 0; }

// ---- 글자로 바꾸고 되돌리기 ----
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/", HEX[] = "0123456789abcdef";
static const struct { u32 kind; const char *top, *end; } HEAD[] = {{0, "-----BEGIN CERTIFICATE-----", "-----END CERTIFICATE-----"}, {3, "-----BEGIN NEW CERTIFICATE REQUEST-----", "-----END NEW CERTIFICATE REQUEST-----"}, {9, "-----BEGIN X509 CRL-----", "-----END X509 CRL-----"}};
typedef struct { u8 *out; u32 n, wide; } Pen;
static void pen(Pen *p, char c) { if (p->out) { if (p->wide) ((wch *)p->out)[p->n] = c; else p->out[p->n] = c; } p->n++; }
static void pens(Pen *p, const char *s) { while (*s) pen(p, *s++); }
static void line(Pen *p, u32 fl) { if (fl & 0x40000000) return; if (!(fl & 0x80000000)) pen(p, '\r'); pen(p, '\n'); }
static int spell(const u8 *b, u32 n, u32 fl, Pen *p) {
  u32 kind = fl & 0x0fffffff;
  switch (kind) {
    case 2: for (u32 i = 0; i < n; i++) if (p->out) p->out[p->n++] = b[i]; else p->n++; return 1;
    case 0: case 1: case 3: case 9: {
      const char *top = NULL, *end = NULL; for (u32 i = 0; i < countof(HEAD); i++) if (HEAD[i].kind == kind) top = HEAD[i].top, end = HEAD[i].end; u32 nl = fl & 0x40000000 && top ? fl & ~0x40000000 | 0x80000000 : fl; if (top) pens(p, top), line(p, nl);
      for (u32 i = 0, col = 0; i < n; i += 3) { u32 k = n - i, v = b[i] << 16 | (k > 1 ? b[i + 1] << 8 : 0) | (k > 2 ? b[i + 2] : 0); if (col == 64) line(p, fl), col = 0; pen(p, B64[v >> 18]); pen(p, B64[v >> 12 & 63]); pen(p, k > 1 ? B64[v >> 6 & 63] : '='); pen(p, k > 2 ? B64[v & 63] : '='); col += 4; } line(p, fl); if (top) pens(p, end), line(p, nl); return 1;
    }
    case 12: for (u32 i = 0; i < n; i++) pen(p, HEX[b[i] >> 4]), pen(p, HEX[b[i] & 15]); line(p, fl); return 1;
    case 4: case 5: case 10: case 11:
      for (u32 i = 0; i < n; i += 16) {
        u32 k = n - i < 16 ? n - i : 16; if (kind & 10 && kind > 5) { for (int d = 12; d >= 0; d -= 4) pen(p, HEX[i >> d & 15]); pen(p, '\t'); }
        for (u32 j = 0; j < (kind == 5 || kind == 11 ? 16 : k); j++) { if (j < k) pen(p, HEX[b[i + j] >> 4]), pen(p, HEX[b[i + j] & 15]); else pen(p, ' '), pen(p, ' '); if (j < 15 && (j + 1 < k || kind == 5 || kind == 11)) pen(p, ' '); if (j == 7 && (k > 8 || kind == 5 || kind == 11)) pen(p, ' '); }
        if (kind == 5 || kind == 11) { pens(p, "   "); for (u32 j = 0; j < k; j++) pen(p, b[i + j] >= 32 && b[i + j] < 127 ? b[i + j] : '.'); } if (fl & 0x40000000 && i + 16 < n) pen(p, ' '); line(p, fl);
      } return 1;
  }
  return 0;
}
static int to_text(const u8 *b, u32 n, u32 fl, u8 *out, u32 *cap, u32 wide) {
  if (!b || !cap) return fail(87); Pen p = {NULL, 0, wide}; if (!spell(b, n, fl, &p)) return fail(87); u32 raw = (fl & 255) == 2, need = p.n + !raw; if (!out) { *cap = need; return 1; } if (*cap < need) { *cap = need; return fail(234); }
  p.out = out; p.n = 0; spell(b, n, fl, &p); *cap = p.n; if (!raw) pen(&p, 0); return 1;
}
int API CryptBinaryToStringA(const u8 *b, u32 n, u32 fl, u8 *out, u32 *cap) { return to_text(b, n, fl, out, cap, 0); }
int API CryptBinaryToStringW(const u8 *b, u32 n, u32 fl, u8 *out, u32 *cap) { return to_text(b, n, fl, out, cap, 1); }

static int blank(int c) { return c == ' ' || c >= 9 && c <= 13; }
static int from64(const char *s, u32 n, u8 *out, u32 *got) {
  u32 v = 0, bits = 0, k = 0, pad = 0, all = 0;
  for (u32 i = 0; i < n; i++) { u8 c = s[i]; if (blank(c)) continue; if (c == '=') { pad++; all++; continue; } if (pad) return 0; int d = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; if (d < 0) return 0; v = v << 6 | d; bits += 6; all++; if (bits >= 8) { bits -= 8; if (out) out[k] = v >> bits; k++; } }
  if ((all & 3) == 1 || pad > 2 || pad && all & 3) return 0; *got = k; return 1;
}
static int digit(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static int from_hex(const char *s, u32 n, u8 *out, u32 *got) { u32 k = 0; for (u32 i = 0; i < n;) { if (blank(s[i])) { i++; continue; } if (i + 1 >= n) return 0; int a = digit(s[i]), b = digit(s[i + 1]); if (a < 0 || b < 0) return 0; if (out) out[k] = a << 4 | b; k++; i += 2; } *got = k; return 1; }
static int from_addr(const char *s, u32 n, int text, int addr, u8 *out, u32 *got) { // 자리, 바이트, 글자 순서로 적힌 것
  u32 k = 0; for (u32 i = 0; i < n;) { while (i < n && blank(s[i])) i++; if (i == n) break; if (addr) { u32 from = i; while (i < n && digit(s[i]) >= 0) i++; if (i - from < 4) return 0; } u32 j = 0; while (j < 16 && i < n) { while (i < n && (s[i] == ' ' || s[i] == '\t')) i++; if (i + 1 >= n || digit(s[i]) < 0 || digit(s[i + 1]) < 0) break; if (out) out[k] = digit(s[i]) << 4 | digit(s[i + 1]); k++; i += 2; j++; } if (!j) return 0; if (text) while (i < n && s[i] != '\n') i++; else while (i < n && blank(s[i]) && s[i] != '\n') i++; if (i < n && s[i] != '\n') return 0; } *got = k; return k > 0;
}
static int at(const char *s, u32 n, u32 i, const char *t) { u32 k = 0; while (t[k]) { if (i + k >= n || s[i + k] != t[k]) return 0; k++; } return 1; }
static int from_text(const char *s, u32 n, u32 fl, u8 *out, u32 *cap, u32 *skip, u32 *how) {
  static const u8 ANY[] = {0, 1}, ALL[] = {0, 1, 2}, H[] = {11, 10, 4, 12, 5}; const u8 *t; u8 one = fl; u32 k = 1; if (fl == 6) t = ANY, k = 2; else if (fl == 7) t = ALL, k = 3; else if (fl == 8) t = H, k = 5; else if (fl <= 12) t = &one; else return fail(87);
  for (u32 i = 0; i < k; i++) {
    u32 got = 0, from = 0, ok = 0, kind = t[i]; const char *end = "-----END ";
    if (kind == 0 || kind == 3 || kind == 9) { for (u32 a = 0; a < n && !ok; a++) if (at(s, n, a, "-----BEGIN ")) { from = a; u32 b = a + 11; while (b < n && !at(s, n, b, "-----")) b++; b += 5; u32 e = b; while (e < n && !at(s, n, e, end)) e++; if (e < n) ok = from64(s + b, e - b, NULL, &got) ? b : 0; if (ok) { n = e; if (out && *cap >= got) from64(s + b, e - b, out, &got); } break; } }
    else if (kind == 1) { ok = from64(s, n, NULL, &got); if (ok && out && *cap >= got) from64(s, n, out, &got); }
    else if (kind == 2) { ok = 1; got = n; if (out && *cap >= n) memcpy(out, s, n); }
    else if (kind == 4 || kind == 12) { ok = from_hex(s, n, NULL, &got); if (ok && out && *cap >= got) from_hex(s, n, out, &got); }
    else if (kind == 5 || kind == 10 || kind == 11) { int x = kind != 10, d = kind != 5; ok = from_addr(s, n, x, d, NULL, &got); if (ok && out && *cap >= got) from_addr(s, n, x, d, out, &got); }
    if (ok) { if (how) *how = kind; if (skip) *skip = from; u32 c = *cap; *cap = got; return out && c < got ? fail(234) : 1; }
  }
  return fail(13);
}
int API CryptStringToBinaryA(const char *s, u32 n, u32 fl, u8 *out, u32 *cap, u32 *skip, u32 *how) { if (!s) return fail(87); u32 k = 0; while ((!n || k < n) && s[k]) k++; return from_text(s, k, fl, out, cap, skip, how); }
int API CryptStringToBinaryW(const wch *s, u32 n, u32 fl, u8 *out, u32 *cap, u32 *skip, u32 *how) { if (!s) return fail(87); u32 k = 0; while ((!n || k < n) && s[k]) k++; char *a = grab(k + 1); for (u32 i = 0; i < k; i++) a[i] = s[i] < 128 ? s[i] : '?'; int r = from_text(a, k, fl, out, cap, skip, how); HeapFree(NULL, 0, a); return r; }

void *API CryptMemAlloc(u32 n) { return HeapAlloc(NULL, 0, n); }
void *API CryptMemRealloc(void *p, u32 n) { return HeapReAlloc(NULL, 0, p, n); }
void API CryptMemFree(void *p) { drop(p); }

// ---- DER ----
typedef struct { u32 n; u8 *p; } Blob;
typedef struct { const char *oid; Blob par; } AlgId;
typedef struct { AlgId alg; Blob key; u32 unused; } PubInfo;
typedef struct { u32 ver; AlgId alg; Blob key; void *attr; } PrivInfo;
/** 다음 조각의 속을 out에 담고 조각의 끝을 돌려준다. 모양이 틀리면 NULL */
static const u8 *peel(const u8 *p, const u8 *end, u32 tag, Blob *out) { if (!p || p + 2 > end || *p != tag) return NULL; u32 n = p[1]; p += 2; if (n & 128) { u32 k = n & 127; n = 0; if (!k || k > 4 || p + k > end) return NULL; while (k--) n = n << 8 | *p++; } if (n > (u32)(end - p)) return NULL; out->n = n; out->p = (u8 *)p; return p + n; }
static u32 oid_text(Blob b, char *o) { u32 k = 0, v = 0; for (u32 i = 0; i < b.n; i++) { v = v << 7 | b.p[i] & 127; if (b.p[i] & 128) continue; u32 parts[2] = {v}, m = 1; if (!k) { parts[0] = v < 80 ? v / 40 : 2; parts[1] = v - 40 * parts[0]; m = 2; } for (u32 j = 0; j < m; j++) { char t[12]; int d = 0; u32 x = parts[j]; do t[d++] = '0' + x % 10; while (x /= 10); if (k) { if (o) o[k] = '.'; k++; } while (d--) { if (o) o[k] = t[d]; k++; } } v = 0; } if (o) o[k] = 0; return k + 1; }
static u32 kind_of(const char *t) { if ((u32)t < 0x10000) return (u32)t; static const struct { const char *s; u32 v; } N[] = {{"1.2.840.113549.1.1.1", 19}}; for (int i = 0; t[i] == N[0].s[i]; i++) if (!t[i]) return 19; return 0; }
/** 큰 자리부터인 수를 크기 n의 아래 자리부터로 */
static int little(u8 *d, Blob s, u32 n) { while (s.n && !*s.p) s.p++, s.n--; if (s.n > n) return 0; memset(d, 0, n); for (u32 i = 0; i < s.n; i++) d[i] = s.p[s.n - 1 - i]; return 1; }
static const u8 *alg_id(const u8 *p, const u8 *end, Blob *oid, Blob *par) { Blob b; const u8 *r = peel(p, end, 0x30, &b); if (!r) return NULL; const u8 *q = peel(b.p, b.p + b.n, 6, oid); if (!q) return NULL; par->p = (u8 *)q; par->n = b.p + b.n - q; return r; }
/** out이 NULL이면 필요한 크기만. 못 읽으면 0 */
static u32 decode(u32 kind, const u8 *in, u32 n, u8 *out) {
  const u8 *end = in + n; Blob b, v, oid, par;
  if (kind == 8) { const u8 *p; if (!peel(in, end, 0x30, &b) || !(p = alg_id(b.p, b.p + b.n, &oid, &par)) || !peel(p, b.p + b.n, 3, &v) || !v.n) return 0; u32 no = oid_text(oid, NULL), need = sizeof(PubInfo) + no + par.n + v.n; if (out) { PubInfo *i = (void *)out; u8 *q = out + sizeof *i; i->alg.oid = (char *)q; oid_text(oid, (char *)q); q += no; i->alg.par.n = par.n; i->alg.par.p = q; memcpy(q, par.p, par.n); q += par.n; i->key.n = v.n - 1; i->key.p = q; i->unused = v.p[0]; memcpy(q, v.p + 1, v.n - 1); } return need; }
  if (kind == 19 || kind == 72) { const u8 *p; Blob e; if (!peel(in, end, 0x30, &b) || !(p = peel(b.p, b.p + b.n, 2, &v)) || !peel(p, b.p + b.n, 2, &e)) return 0; while (v.n && !*v.p) v.p++, v.n--; u32 nb = v.n + 7 & ~7, x = 0; if (kind == 72) { u32 need = 24 + e.n + v.n; if (out) { u32 h[6] = {0x31415352, 8 * v.n, e.n, v.n}; memcpy(out, h, 24); memcpy(out + 24, e.p, e.n); memcpy(out + 24 + e.n, v.p, v.n); } return need; } if (!little((u8 *)&x, e, 4)) return 0; if (out) { u32 h[5] = {0x206, RSA_KEYX, 0x31415352, 8 * nb, x}; memcpy(out, h, 20); little(out + 20, v, nb); } return 20 + nb; }
  if (kind == 43) { const u8 *p; Blob f[9]; if (!peel(in, end, 0x30, &b)) return 0; p = b.p; for (int i = 0; i < 9; i++) if (!(p = peel(p, b.p + b.n, 2, f + i))) return 0; Blob m = f[1]; while (m.n && !*m.p) m.p++, m.n--; u32 nb = m.n + 7 & ~7, h = nb / 2, x; if (!little((u8 *)&x, f[2], 4)) return 0; if (out) { u32 t[5] = {0x207, RSA_KEYX, 0x32415352, 8 * nb, x}; memcpy(out, t, 20); u8 *q = out + 20; little(q, m, nb); q += nb; for (int i = 0; i < 5; i++, q += h) if (!little(q, f[4 + i], h)) return 0; little(q, f[3], nb); } return 20 + nb / 2 * 9; }
  if (kind == 44) { const u8 *p; if (!peel(in, end, 0x30, &b) || !(p = peel(b.p, b.p + b.n, 2, &v)) || !(p = alg_id(p, b.p + b.n, &oid, &par)) || !peel(p, b.p + b.n, 4, &v)) return 0; u32 no = oid_text(oid, NULL); if (out) { PrivInfo *i = (void *)out; u8 *q = out + sizeof *i; memset(i, 0, sizeof *i); i->alg.oid = (char *)q; oid_text(oid, (char *)q); q += no; i->alg.par.n = par.n; i->alg.par.p = q; memcpy(q, par.p, par.n); q += par.n; i->key.n = v.n; i->key.p = q; memcpy(q, v.p, v.n); } return sizeof(PrivInfo) + no + par.n + v.n; }
  if (kind == 25 || kind == 24) { u32 tag = kind == 25 ? 4 : 3; if (!peel(in, end, tag, &v)) return 0; if (out) { Blob *o = (void *)out; o->n = v.n; o->p = out + sizeof *o; memcpy(o->p, v.p, v.n); } return sizeof(Blob) + v.n; } // 바이트열
  return 0;
}
static int known(u32 kind) { return kind == 8 || kind == 19 || kind == 43 || kind == 44 || kind == 72 || kind == 25; }
int API CryptDecodeObjectEx(u32 enc, const char *type, const u8 *in, u32 n, u32 fl, void *par, void *out, u32 *cap) {
  u32 kind = kind_of(type); if (!known(kind)) return fail(2); u32 need = decode(kind, in, n, NULL); if (!need) return fail(0x8009310B); if (fl & 0x8000) { u8 *p = LocalAlloc(0x40, need); decode(kind, in, n, p); *(void **)out = p; *cap = need; return 1; } u32 c = *cap; *cap = need; if (!out) return 1; if (c < need) return fail(234); decode(kind, in, n, out); return 1;
}
int API CryptDecodeObject(u32 enc, const char *type, const u8 *in, u32 n, u32 fl, void *out, u32 *cap) { return CryptDecodeObjectEx(enc, type, in, n, fl & ~0x8000, NULL, out, cap); }
// 뒤에서부터 적는다. 속의 길이를 알아야 겉을 적을 수 있기 때문이다
typedef struct { u8 *p; u32 at; } Rear;
static void raw(Rear *r, const void *b, u32 n) { r->at -= n; memcpy(r->p + r->at, b, n); }
static void wrap(Rear *r, u32 tag, u32 end) { u32 n = end - r->at; u8 h[6]; u32 k = 0; if (n < 128) h[k++] = n; else { u8 t[4]; u32 m = 0; for (u32 v = n; v; v >>= 8) t[m++] = v; h[k++] = 128 | m; while (m--) h[k++] = t[m]; } raw(r, h, k); u8 b = tag; raw(r, &b, 1); }
static void number(Rear *r, const u8 *le, u32 n) { while (n > 1 && !le[n - 1]) n--; u32 end = r->at; for (u32 i = 0; i < n; i++) raw(r, le + i, 1); if (le[n - 1] & 128) raw(r, "", 1); wrap(r, 2, end); }
static void write_oid(Rear *r, const char *s) { u32 v[20], k = 0; do { v[k] = 0; while (*s >= '0' && *s <= '9') v[k] = v[k] * 10 + *s++ - '0'; k++; } while (*s++ == '.' && k < 20); u32 end = r->at; v[1] += 40 * v[0]; while (k-- > 1) { u32 x = v[k], more = 0; do { u8 b = x & 127 | more; raw(r, &b, 1); more = 128; } while (x >>= 7); } wrap(r, 6, end); }
int API CryptEncodeObjectEx(u32 enc, const char *type, const void *in, u32 fl, void *par, void *out, u32 *cap) {
  u32 kind = kind_of(type); if (kind != 8 && kind != 19 && kind != 25) return fail(2); const PubInfo *i = in; const u32 *w = in; const Blob *o = in; u32 room = 100 + (kind == 8 ? i->key.n + i->alg.par.n : kind == 25 ? o->n : w[3] / 8); Rear r = {grab(room), room}; u32 end = room;
  if (kind == 8) { raw(&r, i->key.p, i->key.n); u8 z = i->unused; raw(&r, &z, 1); wrap(&r, 3, end); u32 mid = r.at; raw(&r, i->alg.par.p, i->alg.par.n); write_oid(&r, i->alg.oid); wrap(&r, 0x30, mid); wrap(&r, 0x30, end); } else if (kind == 25) { raw(&r, o->p, o->n); wrap(&r, 4, end); } else { number(&r, (u8 *)(w + 4), 4); number(&r, (u8 *)(w + 5), w[3] / 8); wrap(&r, 0x30, end); }
  u32 n = end - r.at, ok = 1, c = *cap; *cap = n; if (fl & 0x8000) { u8 *p = LocalAlloc(0x40, n); memcpy(p, r.p + r.at, n); *(void **)out = p; } else if (out) { if (c < n) ok = fail(234); else memcpy(out, r.p + r.at, n); } HeapFree(NULL, 0, r.p); return ok;
}
int API CryptEncodeObject(u32 enc, const char *type, const void *in, u8 *out, u32 *cap) { return CryptEncodeObjectEx(enc, type, in, 0, NULL, out, cap); }
static const char RSA_OID[] = "1.2.840.113549.1.1.1";
int API CryptExportPublicKeyInfoEx(u32 prov, u32 which, u32 enc, const char *oid, u32 fl, void *aux, PubInfo *out, u32 *cap) {
  uptr key; u32 n = 0; if (!CryptGetUserKey(prov, which, &key)) return 0; CryptExportKey(key, 0, 6, 0, NULL, &n); u8 *b = grab(n); CryptExportKey(key, 0, 6, 0, b, &n); CryptDestroyKey(key); u32 m = 0; CryptEncodeObject(enc, (char *)19, b, NULL, &m); u32 need = sizeof *out + sizeof RSA_OID + 2 + m, c = *cap; *cap = need; int ok = 1;
  if (out) { if (c < need) ok = fail(234); else { u8 *q = (u8 *)(out + 1); out->alg.oid = (char *)q; memcpy(q, RSA_OID, sizeof RSA_OID); q += sizeof RSA_OID; out->alg.par.n = 2; out->alg.par.p = q; q[0] = 5; q[1] = 0; q += 2; out->key.p = q; out->key.n = m; out->unused = 0; CryptEncodeObject(enc, (char *)19, b, q, &m); } } HeapFree(NULL, 0, b); return ok;
}
int API CryptExportPublicKeyInfo(u32 prov, u32 which, u32 enc, PubInfo *out, u32 *cap) { return CryptExportPublicKeyInfoEx(prov, which, enc, NULL, 0, NULL, out, cap); }
int API CryptImportPublicKeyInfoEx(u32 prov, u32 enc, const PubInfo *i, u32 alg, u32 fl, void *aux, uptr *key) { u32 n = decode(19, i->key.p, i->key.n, NULL); if (!n) return fail(0x8009310B); u32 *b = grab(n); decode(19, i->key.p, i->key.n, (u8 *)b); if (alg) b[1] = alg; int ok = CryptImportKey(prov, (u8 *)b, n, 0, 0, key); HeapFree(NULL, 0, b); return ok; }
int API CryptImportPublicKeyInfo(u32 prov, u32 enc, const PubInfo *i, uptr *key) { return CryptImportPublicKeyInfoEx(prov, enc, i, 0, 0, NULL, key); }

// ---- 사용자만 풀 수 있게 지키기(DPAPI) ----
// 앞 스무 바이트는 윈도우의 것과 같다. 그 뒤는 소금 16, 검사값 32, 설명의 길이, 잠근 것(설명과 내용)이다.
static const u8 FRONT[20] = {1, 0, 0, 0, 0xd0, 0x8c, 0x9d, 0xdf, 1, 0x15, 0xd1, 0x11, 0x8c, 0x7a, 0, 0xc0, 0x4f, 0xc2, 0x97, 0xeb};
static void user_key(u8 *key, const u8 *salt, const Blob *more) { static const char WHO[] = "ZERO-HOUR\\visitor"; Mac m; ZcMacInit(&m, SHA256, WHO, sizeof WHO); ZcHashAdd(&m.in, salt, 16); if (more && more->p) ZcHashAdd(&m.in, more->p, more->n); ZcMacEnd(&m, key); }
int API CryptProtectData(const Blob *in, const wch *desc, const Blob *more, void *r, void *ui, u32 fl, Blob *out) {
  u32 nd = 0; if (desc) while (desc[nd]) nd++; nd = 2 * nd + 2; u32 body = (nd + in->n) / 16 * 16 + 16, all = 20 + 16 + 32 + 4 + body; u8 *p = LocalAlloc(0x40, all), key[32]; memcpy(p, FRONT, 20); ZhRandom(p + 20, 16); user_key(key, p + 20, more); memcpy(p + 68, &nd, 4); u8 *b = p + 72; if (desc) memcpy(b, desc, nd); memcpy(b + nd, in->p, in->n); u32 pad = body - nd - in->n; memset(b + body - pad, pad, pad);
  Mac m; ZcMacInit(&m, SHA256, key, 32); ZcHashAdd(&m.in, b, body); ZcMacEnd(&m, p + 36); Cipher c; ZcCipherInit(&c, AES256, key, 32, 0); memcpy(c.iv, p + 36, 16); ZcCrypt(&c, b, body, 0); ZcTell(0, &c, b, body); out->n = all; out->p = p; return 1;
}
int API CryptUnprotectData(const Blob *in, wch **desc, const Blob *more, void *r, void *ui, u32 fl, Blob *out) {
  if (!in || in->n < 88 || in->n - 72 & 15) return fail(13); for (int i = 0; i < 20; i++) if (in->p[i] != FRONT[i]) return fail(13); u32 body = in->n - 72, nd = *(u32 *)(in->p + 68); u8 key[32], t[32], *b = grab(body); user_key(key, in->p + 20, more); memcpy(b, in->p + 72, body); Cipher c; ZcCipherInit(&c, AES256, key, 32, 0); memcpy(c.iv, in->p + 36, 16); ZcCrypt(&c, b, body, 1);
  Mac m; ZcMacInit(&m, SHA256, key, 32); ZcHashAdd(&m.in, b, body); ZcMacEnd(&m, t); int bad = 0; for (int i = 0; i < 32; i++) bad |= t[i] ^ in->p[36 + i]; u32 pad = b[body - 1]; if (bad || nd + pad > body) { HeapFree(NULL, 0, b); return fail(13); }
  ZcTell(1, &c, b, body); if (desc) { *desc = LocalAlloc(0x40, nd); memcpy(*desc, b, nd); } out->n = body - nd - pad; out->p = LocalAlloc(0x40, out->n + 1); memcpy(out->p, b + nd, out->n); HeapFree(NULL, 0, b); return 1;
}
int API CryptProtectMemory(u8 *p, u32 n, u32 fl) { return n & 15 ? fail(87) : !SystemFunction040(p, n, fl); }
int API CryptUnprotectMemory(u8 *p, u32 n, u32 fl) { return n & 15 ? fail(87) : !SystemFunction041(p, n, fl); }
int API DllMain(u32 h, u32 why, void *r) { return 1; }
