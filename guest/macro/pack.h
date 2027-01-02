// 오피스 파일에서 매크로의 글을 꺼낸다. 세 겹을 벗긴다:
//   1) .xlsm은 ZIP이고 그 안에 vbaProject.bin이 있다. .xls는 파일 전체가 2)의 모양이다
//   2) vbaProject.bin은 작은 디스크처럼 생긴 파일(OLE 복합 파일)이고, 그 안의 VBA/dir에 모듈의 목록이 있다
//   3) dir과 모듈의 글은 저마다 압축되어 있다(MS-OVBA 2.4.1)
// 남이 만든 파일을 읽으므로 모든 길이와 자리를 믿지 않고 견준다.
typedef struct { const u8 *p; u32 n; } Blob;
typedef struct { Str *name; u16 *s; u32 n; int cls; } Part; // cls: 표준 모듈이 아니라 클래스, 시트, 폼인가
typedef struct { Part *m; u32 n; int cp; Str *name; } Project;
static inline u32 g16(Blob b, u32 i) { return i + 2 <= b.n && i + 2 > i ? b.p[i] | b.p[i + 1] << 8 : 0; }
static inline u32 g32(Blob b, u32 i) { return g16(b, i) | g16(b, i + 2) << 16; }
static Blob part_of(Blob b, u32 at, u32 n) { if (at > b.n) return (Blob){0}; return (Blob){b.p + at, n < b.n - at ? n : b.n - at}; }

// ---- DEFLATE ----
typedef struct { Blob in; u32 at, bits, nb; u8 *o; u32 n, cap; int bad; } Inf;
typedef struct { u16 count[16], sym[288]; } Huf;
static u32 ibits(Inf *z, u32 k) { while (z->nb < k) { if (z->at >= z->in.n) { z->bad = 1; return 0; } z->bits |= (u32)z->in.p[z->at++] << z->nb; z->nb += 8; } u32 v = z->bits & ((1u << k) - 1); z->bits >>= k; z->nb -= k; return v; }
static void iput(Inf *z, u32 c) { if (z->n == z->cap) { if (z->cap > 64u << 20) { z->bad = 1; return; } z->o = grow(z->o, z->cap = z->cap ? z->cap * 2 : 65536); } z->o[z->n++] = c; }
static void huf(Huf *h, const u8 *len, int n) { u16 at[16]; memset(h->count, 0, sizeof h->count); for (int i = 0; i < n; i++) h->count[len[i]]++; h->count[0] = 0; at[1] = 0; for (int i = 1; i < 15; i++) at[i + 1] = at[i] + h->count[i]; for (int i = 0; i < n; i++) if (len[i]) h->sym[at[len[i]]++] = i; }
static int isym(Inf *z, Huf *h) { int code = 0, first = 0, idx = 0; for (int l = 1; l < 16 && !z->bad; l++) { code |= ibits(z, 1); int c = h->count[l]; if (code - c < first) return h->sym[idx + code - first]; idx += c; first = (first + c) << 1; code <<= 1; } z->bad = 1; return 0; }
static u8 *inflate(Blob in, u32 *n) {
  static const u16 LB[] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, DB[] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const u8 LX[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0}, ORD[] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
  Inf z = {in}; int last = 0;
  while (!last && !z.bad) {
    last = ibits(&z, 1); int type = ibits(&z, 2); Huf L, D; u8 len[320];
    if (type == 0) { z.bits = z.nb = 0; u32 k = g16(in, z.at); z.at += 4; for (; k-- && !z.bad; z.at++) if (z.at >= in.n) z.bad = 1; else iput(&z, in.p[z.at]); continue; }
    if (type == 1) { for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8; huf(&L, len, 288); memset(len, 5, 30); huf(&D, len, 30); }
    else if (type == 2) {
      int nl = ibits(&z, 5) + 257, nd = ibits(&z, 5) + 1, nc = ibits(&z, 4) + 4; u8 cl[19] = {0}; for (int i = 0; i < nc; i++) cl[ORD[i]] = ibits(&z, 3); Huf C; huf(&C, cl, 19);
      for (int i = 0; i < nl + nd && !z.bad;) { int s = isym(&z, &C); if (s < 16) { len[i++] = s; continue; } int k = s == 16 ? 3 + ibits(&z, 2) : s == 17 ? 3 + ibits(&z, 3) : 11 + ibits(&z, 7), v = s == 16 && i ? len[i - 1] : 0; if (i + k > nl + nd) { z.bad = 1; break; } while (k--) len[i++] = v; }
      if (z.bad || nl > 286) break; huf(&L, len, nl); huf(&D, len + nl, nd);
    } else { z.bad = 1; break; }
    for (;;) {
      int s = isym(&z, &L); if (z.bad || s == 256) break; if (s < 256) { iput(&z, s); continue; } if ((s -= 257) > 28) { z.bad = 1; break; }
      u32 k = LB[s] + ibits(&z, LX[s]); int d = isym(&z, &D); if (d > 29) { z.bad = 1; break; } u32 back_ = DB[d] + ibits(&z, d < 4 ? 0 : d / 2 - 1); if (back_ > z.n) { z.bad = 1; break; } while (k-- && !z.bad) iput(&z, z.o[z.n - back_]);
    }
  }
  if (z.bad && !z.n) { free(z.o); return 0; } *n = z.n; return z.o;
}
/// ZIP 안에서 이름이 tail로 끝나는 첫 파일. 목차는 파일의 맨 뒤에 있다
static Blob unzip(Blob z, const char *tail) {
  u32 e = z.n < 22 ? 0 : z.n - 22, tl = (u32)strlen(tail); while (e && g32(z, e) != 0x06054b50) e--;
  u32 n = g16(z, e + 10), at = g32(z, e + 16);
  for (; n-- && g32(z, at) == 0x02014b50; at += 46 + g16(z, at + 28) + g16(z, at + 30) + g16(z, at + 32)) {
    Blob nm = part_of(z, at + 46, g16(z, at + 28)); u32 k = 0; if (nm.n < tl) continue; while (k < tl && (nm.p[nm.n - tl + k] | 32) == (tail[k] | 32)) k++; if (k < tl) continue;
    u32 lo = g32(z, at + 42); Blob d = part_of(z, lo + 30 + g16(z, lo + 26) + g16(z, lo + 28), g32(z, at + 20)); if (!g16(z, at + 10)) return d;
    u32 m = 0; u8 *o = inflate(d, &m); return (Blob){o, m};
  }
  return (Blob){0};
}

// ---- OLE 복합 파일 ----
typedef struct { Blob f; u32 ss, *fat, fatn, *mini, minin; Blob dir, small; } Ole;
static Blob chain(Ole *o, u32 at, u32 size) { // 이어진 조각들을 한 덩이로
  u8 *b = 0; u32 n = 0, cap = 0, seen = 0;
  for (; at < o->fatn && seen++ < o->fatn && n < size; at = o->fat[at]) { Blob s = part_of(o->f, (at + 1) * o->ss, o->ss); if (!s.n) break; if (n + o->ss > cap) b = grow(b, cap = (n + o->ss) * 2); memcpy(b + n, s.p, s.n); n += s.n; }
  return (Blob){b, n < size ? n : size};
}
static int ole_open(Ole *o, Blob f) {
  memset(o, 0, sizeof *o); o->f = f; if (f.n < 512 || g32(f, 0) != 0xe011cfd0 || g32(f, 4) != 0xe11ab1a1) return 0;
  u32 sh = g16(f, 30); if (sh != 9 && sh != 12) return 0; o->ss = 1u << sh;
  u32 nf = g32(f, 44), per = o->ss / 4, di = g32(f, 68), *list = 0, ln = 0, lc = 0; if (nf > f.n / o->ss + 1) return 0;
#define ADD_(v) do { if (ln == lc) list = grow(list, (lc = lc ? lc * 2 : 128) * 4); list[ln++] = (v); } while (0)
  for (int i = 0; i < 109 && ln < nf; i++) ADD_(g32(f, 76 + 4 * i));
  for (u32 guard = 0; di < 0xfffffff0u && ln < nf && guard < f.n / o->ss; guard++) { Blob s = part_of(f, (di + 1) * o->ss, o->ss); for (u32 i = 0; i < per - 1 && ln < nf; i++) ADD_(g32(s, 4 * i)); di = g32(s, 4 * (per - 1)); }
  o->fat = more((size_t)ln * o->ss); for (u32 k = 0; k < ln; k++) { Blob s = part_of(f, list[k] < 0xfffffff0u ? (list[k] + 1) * o->ss : ~0u, o->ss); for (u32 i = 0; i < per; i++) o->fat[o->fatn++] = s.n ? g32(s, 4 * i) : ~0u; } free(list);
  o->dir = chain(o, g32(f, 48), ~0u); Blob m = chain(o, g32(f, 60), ~0u); o->minin = m.n / 4; o->mini = (u32 *)m.p; o->small = chain(o, g32(o->dir, 116), g32(o->dir, 120)); return o->dir.n >= 128;
}
static Blob ole_read(Ole *o, u32 id) {
  u32 at = g32(o->dir, id * 128 + 116), size = g32(o->dir, id * 128 + 120); if (size >= 4096) return chain(o, at, size);
  u8 *b = more(size + 64); u32 n = 0; for (u32 k = 0; at < o->minin && n < size && k < o->minin; k++, at = o->mini[at]) { Blob s = part_of(o->small, at * 64, 64); if (!s.n) break; memcpy(b + n, s.p, s.n); n += s.n; } return (Blob){b, n < size ? n : size};
}
static int ole_is(Ole *o, u32 id, const u16 *s, u32 n) { Blob d = o->dir; u32 k = g16(d, id * 128 + 64) / 2; if (!k || k - 1 != n) return 0; for (u32 i = 0; i < n; i++) { u32 a = g16(d, id * 128 + i * 2), b = s[i]; if (a - 'A' < 26u) a += 32; if (b - 'A' < 26u) b += 32; if (a != b) return 0; } return 1; }
/// 폴더 id 바로 아래의 이름들을 차례로 훑는다. 목차는 나무로 되어 있다
static u32 ole_find(Ole *o, u32 id, const u16 *s, u32 n) {
  u32 st[256], k = 0, seen = 0, all = o->dir.n / 128; st[k++] = g32(o->dir, id * 128 + 76);
  while (k && seen++ < all) { u32 x = st[--k]; if (x >= all) { seen--; continue; } if (ole_is(o, x, s, n)) return x; if (k < 254) st[k++] = g32(o->dir, x * 128 + 68), st[k++] = g32(o->dir, x * 128 + 72); }
  return ~0u;
}
static u32 ole_find8(Ole *o, u32 id, const char *s) { u16 b[32]; u32 n = 0; for (; s[n]; n++) b[n] = s[n]; return ole_find(o, id, b, n); }

// ---- 모듈의 글 ----
static Blob unvba(Blob c) {
  u8 *o = 0; u32 n = 0, cap = 0, at = 1; if (!c.n || c.p[0] != 1) return (Blob){0};
  while (at + 2 <= c.n) {
    u32 h = g16(c, at), end = at + (h & 4095) + 3, start = n; at += 2; if (end > c.n) end = c.n; if (n + 4096 > cap) o = grow(o, cap = (n + 4096) * 2);
    if (!(h >> 15)) { for (u32 i = 0; i < 4096 && at < c.n; i++) o[n++] = c.p[at++]; continue; }
    while (at < end) for (u32 fl = c.p[at++], b = 0; b < 8 && at < end; b++) {
      if (!(fl >> b & 1)) { if (n - start >= 4096) return (Blob){o, n}; o[n++] = c.p[at++]; continue; }
      u32 t = g16(c, at), d = n - start, k = 4; at += 2; while (1u << k < d) k++; u32 len = (t & (0xffffu >> k)) + 3, back_ = (t >> (16 - k)) + 1; if (back_ > d) return (Blob){o, n}; while (len-- && n - start < 4096) { o[n] = o[n - back_]; n++; }
    }
  }
  return (Blob){o, n};
}
static u16 *to16(Blob b, int cp, u32 *n);
static int load_project(Blob f, Project *pr) {
  memset(pr, 0, sizeof *pr); Ole o; if (g32(f, 0) == 0x04034b50) f = unzip(f, "vbaProject.bin"); if (!ole_open(&o, f)) return 0;
  // 프로젝트가 든 폴더의 이름은 프로그램마다 다르다(_VBA_PROJECT_CUR, Macros). VBA라는 폴더와 그 안의 dir을 찾는다
  u32 vba = ~0u, dir = ~0u; for (u32 i = 0; i < o.dir.n / 128 && dir == ~0u; i++) if (o.dir.p[i * 128 + 66] == 1 && ole_is(&o, i, (const u16[]){'V', 'B', 'A'}, 3)) vba = i, dir = ole_find8(&o, i, "dir");
  if (dir == ~0u) return 0;
  Blob d = unvba(ole_read(&o, dir)); pr->cp = 1252; Blob nm = {0}, st = {0}, un = {0}, us = {0}; u32 off = 0;
  for (u32 at = 0; at + 6 <= d.n;) {
    u32 id = g16(d, at), len = g32(d, at + 2); Blob v = part_of(d, at + 6, len);
    if (id == 9) len = 6; // 판 번호 기록은 적힌 길이가 거짓이다
    if (id == 3) pr->cp = g16(v, 0); else if (id == 4) { u32 n; u16 *s = to16(v, pr->cp, &n); pr->name = str16(s, n); } else if (id == 0x19) nm = v; else if (id == 0x47) un = v; else if (id == 0x1a) st = v; else if (id == 0x32) us = v; else if (id == 0x31) off = g32(v, 0);
    else if (id == 0x21 || id == 0x22) {
      u32 n = un.n / 2, k = us.n / 2; u16 *name = n ? (u16 *)un.p : to16(nm, pr->cp, &n), *s = k ? (u16 *)us.p : to16(st, pr->cp, &k); u32 e = ole_find(&o, vba, s, k); Blob raw = e == ~0u ? (Blob){0} : ole_read(&o, e), t = unvba(part_of(raw, off, ~0u));
      Part *p = (pr->m = grow(pr->m, (pr->n + 1) * sizeof *p)) + pr->n++; p->name = str16(name, n); pin(p->name); p->s = to16(t, pr->cp, &p->n); p->cls = id == 0x22; nm = st = un = us = (Blob){0}; off = 0;
    }
    if (len > d.n - at - 6) break; at += 6 + len;
  }
  return pr->n > 0;
}
