// 누가 무엇을 해도 되는지 적는 표(SID, ACL, 보안 설명서)와 저장된 비밀번호. 가짜 PC는 이 표로 막지는 않지만, 만들고 읽고 고치는 것은 약속대로 된다.
#pragma once
void *K LocalAlloc(u32, u32);
void K Sleep(u32);

typedef struct { u8 rev, count, auth[6]; u32 sub[15]; } Sid;
typedef struct { u8 rev, z; u16 size, count, z2; } Acl;
typedef struct { u8 type, flags; u16 size; u32 mask; u32 sid[]; } Ace;
typedef struct { u8 rev, z; u16 ctl; u32 far[4]; } Sd;   // 이어 붙인 꼴. 네 자리는 여기서부터의 거리다
typedef struct { u8 rev, z; u16 ctl; void *at[4]; } SdAbs; // 풀어 놓은 꼴. 네 자리가 주소라서 64비트에서는 더 크다
enum { OWNER, GROUP, SACL, DACL };
#define SELF 0x8000
static u32 sid_len(const Sid *s) { return 8 + 4 * s->count; }
static int same(const void *a, const void *b, u32 n) { return !memcmp(a, b, n); }
static int sid_same(const Sid *a, const Sid *b) { return a->rev == b->rev && a->count == b->count && same(a, b, sid_len(a)); }

// ---- SID: 사람과 무리의 번호 ----

// 앞 글자는 SDDL의 두 글자 이름, 다음은 CreateWellKnownSid의 번호, 기관, 그리고 하위 번호들
static const struct { char s[3]; u8 id, auth, n; u32 sub[2]; } KNOWN[] = {
  {"", 0, 0, 1, {0}}, {"WD", 1, 1, 1, {0}}, {"", 2, 2, 1, {0}}, {"CO", 3, 3, 1, {0}}, {"CG", 4, 3, 1, {1}}, {"", 5, 3, 1, {2}}, {"", 6, 3, 1, {3}}, {"", 7, 5, 0, {0}},
  {"", 8, 5, 1, {1}}, {"NU", 9, 5, 1, {2}}, {"", 10, 5, 1, {3}}, {"IU", 11, 5, 1, {4}}, {"SU", 12, 5, 1, {6}}, {"AN", 13, 5, 1, {7}}, {"", 14, 5, 1, {8}}, {"ED", 15, 5, 1, {9}},
  {"PS", 16, 5, 1, {10}}, {"AU", 17, 5, 1, {11}}, {"RC", 18, 5, 1, {12}}, {"", 19, 5, 1, {13}}, {"", 20, 5, 1, {14}}, {"SY", 22, 5, 1, {18}}, {"LS", 23, 5, 1, {19}}, {"NS", 24, 5, 1, {20}},
  {"", 25, 5, 1, {32}}, {"BA", 26, 5, 2, {32, 544}}, {"BU", 27, 5, 2, {32, 545}}, {"BG", 28, 5, 2, {32, 546}}, {"PU", 29, 5, 2, {32, 547}}, {"AO", 30, 5, 2, {32, 548}}, {"SO", 31, 5, 2, {32, 549}},
  {"PO", 32, 5, 2, {32, 550}}, {"BO", 33, 5, 2, {32, 551}}, {"RE", 34, 5, 2, {32, 552}}, {"RU", 35, 5, 2, {32, 554}}, {"RD", 36, 5, 2, {32, 555}}, {"NO", 37, 5, 2, {32, 556}},
  {"", 65, 16, 1, {0}}, {"LW", 66, 16, 1, {4096}}, {"ME", 67, 16, 1, {8192}}, {"HI", 68, 16, 1, {12288}}, {"SI", 69, 16, 1, {16384}}, {"AC", 84, 15, 2, {2, 1}},
};
static u32 known_sid(int i, Sid *s) { memset(s, 0, 16); s->rev = 1; s->count = KNOWN[i].n; s->auth[5] = KNOWN[i].auth; for (int j = 0; j < KNOWN[i].n; j++) s->sub[j] = KNOWN[i].sub[j]; return sid_len(s); }
int API InitializeSid(Sid *s, const u8 *auth, u32 n) { if (n > 15) return fail(87); memset(s, 0, 8 + 4 * n); s->rev = 1; s->count = n; memcpy(s->auth, auth, 6); return 1; }
int API CreateWellKnownSid(u32 id, const Sid *domain, Sid *out, u32 *n) {
  for (u32 i = 0; i < countof(KNOWN); i++) if (KNOWN[i].id == id) {
    Sid s; u32 k = known_sid(i, &s), cap = *n; *n = k;
    if (!out || cap < k) return fail(122);
    memcpy(out, &s, k); return 1;
  }
  return fail(87);
}
int API IsWellKnownSid(const Sid *s, u32 id) { Sid k; for (u32 i = 0; i < countof(KNOWN); i++) if (KNOWN[i].id == id) { known_sid(i, &k); return sid_same(s, &k); } return 0; }
int API EqualPrefixSid(const Sid *a, const Sid *b) { return a->rev == b->rev && a->count == b->count && same(a, b, a->count ? sid_len(a) - 4 : 8); }
int API EqualDomainSid(const Sid *a, const Sid *b, int *eq) { *eq = EqualPrefixSid(a, b); return 1; }
int API GetWindowsAccountDomainSid(const Sid *s, Sid *out, u32 *n) {
  if (s->auth[5] != 5 || s->count < 4 || s->sub[0] != 21) return fail(1257);
  u32 cap = *n; *n = 24; if (!out || cap < 24) return fail(122);
  memcpy(out, s, 24); out->count = 4; return 1;
}

typedef struct { wch *p; u32 n; } Put; // p가 비면 길이만 센다
static void ch(Put *o, wch c) { if (o->p) o->p[o->n] = c; o->n++; }
static void str(Put *o, const char *s) { while (*s) ch(o, *s++); }
static void num(Put *o, u64 v, u32 base) { char b[24]; int n = 0; do { u32 d = (u32)v; if (v >> 32) { u64 q = 0; u32 r = 0; for (int i = 63; i >= 0; i--) { r = r * 2 + (u32)(v >> i & 1); if (r >= base) r -= base, q |= 1ull << i; } d = r; v = q; } else v = d / base, d %= base; b[n++] = d < 10 ? '0' + d : 'a' + d - 10; } while (v); while (n) ch(o, b[--n]); }
static void put_sid(Put *o, const Sid *s) {
  str(o, "S-"); num(o, s->rev, 10); ch(o, '-');
  u64 a = 0; for (int i = 0; i < 6; i++) a = a << 8 | s->auth[i];
  if (a >> 32) str(o, "0x"), num(o, a, 16); else num(o, a, 10);
  for (int i = 0; i < s->count; i++) ch(o, '-'), num(o, s->sub[i], 10);
}
int API ConvertSidToStringSidW(const Sid *s, wch **out) {
  if (!s || !out) return fail(87); if (s->rev != 1 || s->count > 15) return fail(1337);
  Put o = {0}; put_sid(&o, s); o.p = LocalAlloc(0, 2 * o.n + 2); *out = o.p; o.n = 0; put_sid(&o, s); ch(&o, 0); return 1;
}
static char *thin(const wch *w, u32 n) { char *a = LocalAlloc(0, n + 1); for (u32 i = 0; i < n; i++) a[i] = w[i]; a[n] = 0; return a; }
extern void *K LocalFree(void *);
int API ConvertSidToStringSidA(const Sid *s, char **out) { wch *w; if (!out) return fail(87); if (!ConvertSidToStringSidW(s, &w)) return 0; u32 n = 0; while (w[n]) n++; *out = thin(w, n); LocalFree(w); return 1; }
static int number(const wch **p, u32 *v) {
  const wch *s = *p; u32 n = 0, base = 10; if (s[0] == '0' && (s[1] | 32) == 'x') base = 16, s += 2;
  const wch *from = s;
  for (;; s++) { u32 c = *s, d = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 99; if (d >= base) break; n = n * base + d; }
  *p = s; *v = n; return s != from;
}
static const wch *get_sid(const wch *s, Sid *out) {
  u32 v; memset(out, 0, sizeof *out);
  if ((s[0] | 32) == 's' && s[1] == '-') {
    s += 2; if (!number(&s, &v) || v != 1 || *s++ != '-' || !number(&s, &v)) return NULL;
    out->rev = 1; for (int i = 0; i < 4; i++) out->auth[5 - i] = v >> 8 * i;
    while (*s == '-' && out->count < 15) { s++; if (!number(&s, &v)) return NULL; out->sub[out->count++] = v; }
    return out->count ? s : NULL;
  }
  for (u32 i = 0; i < countof(KNOWN); i++) if (KNOWN[i].s[0] && (s[0] & ~32) == KNOWN[i].s[0] && (s[1] & ~32) == KNOWN[i].s[1]) { known_sid(i, out); return s + 2; }
  return NULL;
}
int API ConvertStringSidToSidW(const wch *s, Sid **out) {
  Sid t; if (!s || !out) return fail(87); const wch *e = get_sid(s, &t); if (!e || *e) return fail(1337);
  *out = LocalAlloc(0, sid_len(&t)); memcpy(*out, &t, sid_len(&t)); return 1;
}
int API ConvertStringSidToSidA(const char *s, Sid **out) { if (!s) return fail(87); wch *w = wide(s); int r = ConvertStringSidToSidW(w, out); u32 e = GetLastError(); drop(w); if (!r) SetLastError(e); return r; }

// ---- ACL: 허락과 금지를 적은 줄(ACE)의 목록 ----

int API InitializeAcl(Acl *a, u32 n, u32 rev) { if (n < 8) return fail(122); if (rev < 2 || rev > 4 || n > 65532) return fail(87); a->rev = rev; a->z = 0; a->size = n & ~3; a->count = a->z2 = 0; return 1; }
static u8 *acl_end(Acl *a) { u8 *p = (u8 *)(a + 1), *e = (u8 *)a + a->size; for (int i = 0; i < a->count; i++) { if (p + 4 > e) return NULL; p += ((Ace *)p)->size; } return p <= e ? p : NULL; }
int API IsValidAcl(Acl *a) { return a && a->rev >= 2 && a->rev <= 4 && acl_end(a) != NULL; }
int API FindFirstFreeAce(Acl *a, void **out) { *out = NULL; if (!IsValidAcl(a)) return fail(1336); *out = acl_end(a); return 1; }
int API GetAce(Acl *a, u32 i, void **out) { if (i >= a->count) return fail(87); u8 *p = (u8 *)(a + 1); while (i--) p += ((Ace *)p)->size; *out = p; return 1; }
int API DeleteAce(Acl *a, u32 i) { Ace *e; if (!GetAce(a, i, (void **)&e)) return 0; u8 *end = acl_end(a), *next = (u8 *)e + e->size; memmove(e, next, end - next); a->count--; return 1; }
int API AddAce(Acl *a, u32 rev, u32 at, const void *list, u32 n) {
  u8 *end = acl_end(a), *to = (u8 *)(a + 1); u32 k = 0;
  for (u32 o = 0; o < n; k++) { u32 z = ((const Ace *)((const u8 *)list + o))->size; if (z < 4) return fail(87); o += z; }
  if (!end) return fail(1336); if (end + n > (u8 *)a + a->size) return fail(1344);
  for (u32 i = 0; i < at && i < a->count; i++) to += ((Ace *)to)->size;
  memmove(to + n, to, end - to); memcpy(to, list, n); a->count += k; if (rev > a->rev) a->rev = rev;
  return 1;
}
static int add_ace(Acl *a, u32 rev, u32 type, u32 flags, u32 mask, const Sid *s) {
  u8 *end = a ? acl_end(a) : NULL; if (!s || s->rev != 1) return fail(1337); if (!end) return fail(1336);
  u32 n = 8 + sid_len(s); if (end + n > (u8 *)a + a->size) return fail(1344);
  Ace *e = (Ace *)end; e->type = type; e->flags = flags; e->size = n; e->mask = mask; memcpy(e->sid, s, n - 8); a->count++; if (rev > a->rev) a->rev = rev;
  return 1;
}
int API AddAccessAllowedAce(Acl *a, u32 rev, u32 mask, const Sid *s) { return add_ace(a, rev, 0, 0, mask, s); }
int API AddAccessAllowedAceEx(Acl *a, u32 rev, u32 fl, u32 mask, const Sid *s) { return add_ace(a, rev, 0, fl, mask, s); }
int API AddAccessDeniedAce(Acl *a, u32 rev, u32 mask, const Sid *s) { return add_ace(a, rev, 1, 0, mask, s); }
int API AddAccessDeniedAceEx(Acl *a, u32 rev, u32 fl, u32 mask, const Sid *s) { return add_ace(a, rev, 1, fl, mask, s); }
int API AddAuditAccessAce(Acl *a, u32 rev, u32 mask, const Sid *s, int ok, int bad) { return add_ace(a, rev, 2, (ok ? 0x40 : 0) | (bad ? 0x80 : 0), mask, s); }
int API AddAuditAccessAceEx(Acl *a, u32 rev, u32 fl, u32 mask, const Sid *s, int ok, int bad) { return add_ace(a, rev, 2, fl | (ok ? 0x40 : 0) | (bad ? 0x80 : 0), mask, s); }
int API AddMandatoryAce(Acl *a, u32 rev, u32 fl, u32 policy, const Sid *s) { return add_ace(a, rev, 0x11, fl, policy, s); }
int API GetAclInformation(Acl *a, u32 *out, u32 n, u32 class) {
  if (class == 1) { if (n < 4) return fail(122); *out = a->rev; return 1; }
  if (class != 2) return fail(87); if (n < 12) return fail(122);
  u8 *e = acl_end(a); if (!e) return fail(1336);
  out[0] = a->count; out[1] = e - (u8 *)a; out[2] = a->size - out[1]; return 1;
}
int API SetAclInformation(Acl *a, const u32 *in, u32 n, u32 class) { if (class != 1 || n < 4) return fail(87); a->rev = *in; return 1; }
void API MapGenericMask(u32 *mask, const u32 *map) { static const u32 G[] = {1u << 31, 1 << 30, 1 << 29, 1 << 28}; u32 m = *mask; for (int i = 0; i < 4; i++) if (m & G[i]) m = m & ~G[i] | map[i]; *mask = m; }
int API AreAllAccessesGranted(u32 have, u32 want) { return !(want & ~have); }
int API AreAnyAccessesGranted(u32 have, u32 want) { return (want & have) != 0; }

// ---- 보안 설명서: 주인, 무리, 허락 목록, 감시 목록 ----

static void *sd_at(const Sd *d, int i) { return !(d->ctl & SELF) ? ((SdAbs *)d)->at[i] : d->far[i] ? (u8 *)d + d->far[i] : NULL; }
int API InitializeSecurityDescriptor(Sd *d, u32 rev) { if (rev != 1) return fail(1305); memset(d, 0, sizeof(SdAbs)); d->rev = 1; return 1; }
int API IsValidSecurityDescriptor(const Sd *d) { return d && d->rev == 1; }
static int sd_set(Sd *d, int i, void *v, int present, int def, u32 bit) {
  if (d->rev != 1) return fail(1305); if (d->ctl & SELF) return fail(1338);
  ((SdAbs *)d)->at[i] = present ? v : NULL; d->ctl = d->ctl & ~(bit | bit << 1) | (present && bit != 1 ? bit : 0) | (def ? bit == 1 ? 1 : bit << 1 : 0);
  return 1;
}
int API SetSecurityDescriptorDacl(Sd *d, int present, Acl *a, int def) { return sd_set(d, DACL, a, present, def, 4); }
int API SetSecurityDescriptorSacl(Sd *d, int present, Acl *a, int def) { return sd_set(d, SACL, a, present, def, 16); }
int API SetSecurityDescriptorOwner(Sd *d, Sid *s, int def) { if (d->ctl & SELF) return fail(1338); ((SdAbs *)d)->at[OWNER] = s; d->ctl = d->ctl & ~1 | !!def; return 1; }
int API SetSecurityDescriptorGroup(Sd *d, Sid *s, int def) { if (d->ctl & SELF) return fail(1338); ((SdAbs *)d)->at[GROUP] = s; d->ctl = d->ctl & ~2 | (def ? 2 : 0); return 1; }
int API SetSecurityDescriptorControl(Sd *d, u32 mask, u32 v) { if ((mask | v) & ~0x3f00) return fail(87); d->ctl = d->ctl & ~mask | v & mask; return 1; }
int API GetSecurityDescriptorControl(const Sd *d, u16 *ctl, u32 *rev) { *ctl = d->ctl; *rev = d->rev; return 1; }
int API GetSecurityDescriptorDacl(const Sd *d, int *present, Acl **a, int *def) { if (d->rev != 1) return fail(1305); *present = d->ctl >> 2 & 1; if (*present) { *a = sd_at(d, DACL); *def = d->ctl >> 3 & 1; } return 1; }
int API GetSecurityDescriptorSacl(const Sd *d, int *present, Acl **a, int *def) { if (d->rev != 1) return fail(1305); *present = d->ctl >> 4 & 1; if (*present) { *a = sd_at(d, SACL); *def = d->ctl >> 5 & 1; } return 1; }
int API GetSecurityDescriptorOwner(const Sd *d, Sid **s, int *def) { *s = sd_at(d, OWNER); if (def) *def = d->ctl & 1; return 1; }
int API GetSecurityDescriptorGroup(const Sd *d, Sid **s, int *def) { *s = sd_at(d, GROUP); if (def) *def = d->ctl >> 1 & 1; return 1; }
u32 API GetSecurityDescriptorRMControl(const Sd *d, u8 *v) { *v = 0; return 1168; }
static u32 part_len(const Sd *d, int i) { void *p = sd_at(d, i); return !p ? 0 : i < 2 ? sid_len(p) : ((Acl *)p)->size; }
static u32 flat_len(const Sd *d) { u32 n = sizeof *d; for (int i = 0; i < 4; i++) n += part_len(d, i) + 3 & ~3; return n; }
u32 API GetSecurityDescriptorLength(const Sd *d) { return flat_len(d) + (d->ctl & SELF ? 0 : sizeof(SdAbs) - sizeof(Sd)); }
int API MakeSelfRelativeSD(const Sd *d, Sd *out, u32 *n) {
  static const u8 ORDER[] = {2, 3, 0, 1}; // 윈도우가 이어 붙이는 차례
  u32 need = flat_len(d), cap = *n, at = sizeof *d;
  if (d->ctl & SELF) return fail(1305); *n = need; if (!out || cap < need) return fail(122);
  memset(out, 0, need); out->rev = 1; out->ctl = d->ctl | SELF;
  for (int k = 0; k < 4; k++) { int i = ORDER[k]; u32 z = part_len(d, i); if (!z) continue; memcpy((u8 *)out + at, sd_at(d, i), z); out->far[i] = at; at += z + 3 & ~3; }
  return 1;
}
int API MakeAbsoluteSD(const Sd *d, SdAbs *out, u32 *n, Acl *da, u32 *dn, Acl *sa, u32 *sn, Sid *o, u32 *on, Sid *g, u32 *gn) {
  void *to[] = {o, g, sa, da}; u32 *cap[] = {on, gn, sn, dn}; int small = !out || *n < sizeof *out;
  if (!(d->ctl & SELF)) return fail(1338);
  for (int i = 0; i < 4; i++) { u32 z = part_len(d, i); if (*cap[i] < z || z && !to[i]) small = 1; }
  *n = sizeof *out; for (int i = 0; i < 4; i++) { u32 z = part_len(d, i); if (small) *cap[i] = z; }
  if (small) return fail(122);
  out->rev = 1; out->z = 0; out->ctl = d->ctl & ~SELF;
  for (int i = 0; i < 4; i++) { u32 z = part_len(d, i); if (z) memcpy(to[i], sd_at(d, i), z); out->at[i] = z ? to[i] : NULL; *cap[i] = z; }
  return 1;
}

// ---- SDDL: 보안 설명서를 한 줄 글자로 적는 법. "D:(A;;GA;;;WD)"는 "모두에게 전부 허락" ----

typedef struct { char s[3]; u32 v; } Word;
static const Word RIGHTS[] = {{"GA", 1 << 28}, {"GR", 1u << 31}, {"GW", 1 << 30}, {"GX", 1 << 29}, {"RC", 0x20000}, {"SD", 0x10000}, {"WD", 0x40000}, {"WO", 0x80000}, {"FA", 0x1f01ff}, {"FR", 0x120089}, {"FW", 0x120116}, {"FX", 0x1200a0}, {"KA", 0xf003f}, {"KR", 0x20019}, {"KW", 0x20006}, {"KX", 0x20019},
  {"RP", 16}, {"WP", 32}, {"CC", 1}, {"DC", 2}, {"LC", 4}, {"SW", 8}, {"LO", 128}, {"DT", 64}, {"CR", 256}, {"NW", 1}, {"NR", 2}};
static const Word FLAGS[] = {{"OI", 1}, {"CI", 2}, {"NP", 4}, {"IO", 8}, {"ID", 16}, {"SA", 64}, {"FA", 128}};
static const Word TYPES[] = {{"A", 0}, {"D", 1}, {"AU", 2}, {"AL", 3}, {"ML", 0x11}};
static const wch *field(const wch *s, char *b, u32 cap) { u32 n = 0; while (*s == ' ') s++; for (; *s && *s != ';' && *s != ')'; s++) if (n < cap - 1 && *s != ' ') b[n++] = *s; b[n] = 0; return s; }
static int words(const char *s, const Word *w, int n, u32 *out) {
  for (*out = 0; *s; s += 2) { int i = 0; while (i < n && !(w[i].s[0] == (s[0] & ~32) && w[i].s[1] == (s[1] & ~32))) i++; if (i == n) return 0; *out |= w[i].v; if (!s[1]) break; }
  return 1;
}
static const wch *get_acl(const wch *s, Acl *a, u32 cap, u16 *ctl, int shift) {
  InitializeAcl(a, cap, 2);
  for (; *s && *s != '('; s++) { if (s[1] == ':') return s; if (*s == 'P') *ctl |= 0x1000 << shift; if (*s == 'A' && s[1] == 'I') *ctl |= 0x400 << shift, s++; else if (*s == 'A' && s[1] == 'R') *ctl |= 0x100 << shift, s++; }
  while (*s == '(') {
    char b[64]; u32 type, fl, mask, v; Sid who;
    s = field(s + 1, b, 64); if (*s++ != ';' || !words(b, TYPES, countof(TYPES), &type) || !b[0]) return NULL;
    s = field(s, b, 64); if (*s++ != ';' || !words(b, FLAGS, countof(FLAGS), &fl)) return NULL;
    const wch *t = s; while (*t == ' ') t++;
    if (*t >= '0' && *t <= '9') { if (!number(&t, &mask)) return NULL; s = t; } else { s = field(s, b, 64); if (!words(b, RIGHTS, countof(RIGHTS), &mask)) return NULL; }
    for (v = 0; v < 3; v++) { if (*s++ != ';') return NULL; if (v < 2) s = field(s, b, 64); }
    s = get_sid(s, &who); if (!s || *s++ != ')') return NULL;
    if (!add_ace(a, type == 0x11 ? 2 : 2, type, fl, mask, &who)) return NULL;
    while (*s == ' ') s++;
  }
  a->size = acl_end(a) - (u8 *)a;
  return s;
}
int API ConvertStringSecurityDescriptorToSecurityDescriptorW(const wch *s, u32 rev, Sd **out, u32 *n) {
  SdAbs d = {1}; Sid o, g; Acl *da = NULL, *sa = NULL; u32 e = 1336, len = 0;
  if (!s || !out) return fail(87); if (rev != 1) return fail(1305);
  while (s[len]) len++;
  while (s && *s) {
    u32 c = *s & ~32; if (c == 0) { s++; continue; } if (s[1] != ':') { s = NULL; break; } s += 2;
    if (c == 'O') { s = get_sid(s, &o); d.at[OWNER] = &o; e = 1337; }
    else if (c == 'G') { s = get_sid(s, &g); d.at[GROUP] = &g; e = 1337; }
    else if (c == 'D') { u32 z = 8 + 40 * len / 4 & ~3; s = get_acl(s, da = grab(z + 80), z + 80, &d.ctl, 0); d.at[DACL] = da; d.ctl |= 4; }
    else if (c == 'S') { u32 z = 8 + 40 * len / 4 & ~3; s = get_acl(s, sa = grab(z + 80), z + 80, &d.ctl, 1); d.at[SACL] = sa; d.ctl |= 16; }
    else s = NULL;
  }
  int ok = s != NULL;
  if (ok) { u32 z = flat_len((Sd *)&d); *out = LocalAlloc(0, z); MakeSelfRelativeSD((Sd *)&d, *out, &z); if (n) *n = z; }
  drop(da); drop(sa);
  return ok ? 1 : fail(e);
}
int API ConvertStringSecurityDescriptorToSecurityDescriptorA(const char *s, u32 rev, Sd **out, u32 *n) { if (!s) return fail(87); wch *w = wide(s); int r = ConvertStringSecurityDescriptorToSecurityDescriptorW(w, rev, out, n); u32 e = GetLastError(); drop(w); if (!r) SetLastError(e); return r; }
static void say_sid(Put *o, const Sid *s) { Sid k; for (u32 i = 0; i < countof(KNOWN); i++) if (KNOWN[i].s[0]) { known_sid(i, &k); if (sid_same(&k, s)) { str(o, KNOWN[i].s); return; } } put_sid(o, s); }
static void say_acl(Put *o, Acl *a, u32 ctl) {
  if (ctl & 0x1000) ch(o, 'P'); if (ctl & 0x100) str(o, "AR"); if (ctl & 0x400) str(o, "AI");
  Ace *e = (Ace *)(a + 1);
  for (int i = 0; i < a->count; i++, e = (Ace *)((u8 *)e + e->size)) {
    ch(o, '('); for (u32 j = 0; j < countof(TYPES); j++) if (TYPES[j].v == e->type) str(o, TYPES[j].s);
    ch(o, ';'); for (u32 j = 0; j < countof(FLAGS); j++) if (e->flags & FLAGS[j].v) str(o, FLAGS[j].s);
    ch(o, ';'); u32 j = 0; while (j < 16 && RIGHTS[j].v != e->mask) j++;
    if (j < 16) str(o, RIGHTS[j].s); else { u32 left = e->mask; for (j = 0; j < 25; j++) if (j < 8 || j > 15) left &= ~RIGHTS[j].v; if (left) str(o, "0x"), num(o, e->mask, 16); else for (u32 bit = 1; bit; bit <<= 1) for (j = 0; j < 25; j++) if ((j < 8 || j > 15) && e->mask & bit && RIGHTS[j].v == bit) str(o, RIGHTS[j].s); }
    str(o, ";;;"); say_sid(o, (Sid *)e->sid); ch(o, ')');
  }
}
static void say_sd(Put *o, const Sd *d, u32 what) {
  void *p;
  if (what & 1 && (p = sd_at(d, OWNER))) str(o, "O:"), say_sid(o, p);
  if (what & 2 && (p = sd_at(d, GROUP))) str(o, "G:"), say_sid(o, p);
  if (what & 4 && d->ctl & 4) { str(o, "D:"); if (p = sd_at(d, DACL)) say_acl(o, p, d->ctl); else str(o, "NO_ACCESS_CONTROL"); }
  if (what & 8 && d->ctl & 16) { str(o, "S:"); if (p = sd_at(d, SACL)) say_acl(o, p, d->ctl >> 1); }
}
int API ConvertSecurityDescriptorToStringSecurityDescriptorW(const Sd *d, u32 rev, u32 what, wch **out, u32 *n) {
  if (rev != 1) return fail(1305); Put o = {0}; say_sd(&o, d, what); *out = o.p = LocalAlloc(0, 2 * o.n + 2); if (n) *n = o.n + 1; o.n = 0; say_sd(&o, d, what); ch(&o, 0); return 1;
}
int API ConvertSecurityDescriptorToStringSecurityDescriptorA(const Sd *d, u32 rev, u32 what, char **out, u32 *n) { wch *w; u32 k; if (!ConvertSecurityDescriptorToStringSecurityDescriptorW(d, rev, what, &w, &k)) return 0; *out = thin(w, k - 1); if (n) *n = k; LocalFree(w); return 1; }

// ---- 허락 목록을 쉽게 고치는 함수(aclapi) ----

typedef struct { void *multi; u32 op, form, type; void *name; } Trustee; // form 0은 SID, 1은 이름
typedef struct { u32 mask, mode, inherit; Trustee who; } Access;
void API BuildTrusteeWithSidW(Trustee *t, Sid *s) { memset(t, 0, sizeof *t); t->name = s; }
void API BuildTrusteeWithSidA(Trustee *t, Sid *s) { BuildTrusteeWithSidW(t, s); }
void API BuildTrusteeWithNameW(Trustee *t, void *n) { memset(t, 0, sizeof *t); t->form = 1; t->name = n; }
void API BuildTrusteeWithNameA(Trustee *t, void *n) { BuildTrusteeWithNameW(t, n); }
void API BuildExplicitAccessWithNameW(Access *a, void *n, u32 mask, u32 mode, u32 inherit) { a->mask = mask; a->mode = mode; a->inherit = inherit; BuildTrusteeWithNameW(&a->who, n); }
void API BuildExplicitAccessWithNameA(Access *a, void *n, u32 mask, u32 mode, u32 inherit) { BuildExplicitAccessWithNameW(a, n, mask, mode, inherit); }
u32 API GetTrusteeFormW(Trustee *t) { return t->form; } u32 API GetTrusteeFormA(Trustee *t) { return t->form; }
u32 API GetTrusteeTypeW(Trustee *t) { return t->type; } u32 API GetTrusteeTypeA(Trustee *t) { return t->type; }
void *API GetTrusteeNameW(Trustee *t) { return t->form == 1 ? t->name : NULL; } void *API GetTrusteeNameA(Trustee *t) { return t->form == 1 ? t->name : NULL; }
static const Sid ME = {1, 5, {0, 0, 0, 0, 0, 5}, {21, 23112, 8230, 4645, 1000}};
static u32 lowc(u32 c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int name_is(const void *n, int w, const char *s) { for (;; s++) { u32 c; if (w) { c = *(const wch *)n; n = (const wch *)n + 1; } else { c = *(const u8 *)n; n = (const u8 *)n + 1; } if (lowc(c) != lowc((u8)*s)) return 0; if (!c) return 1; } }
static int who_sid(const Trustee *t, int w, Sid *out) {
  static const struct { const char *n; u8 id; } N[] = {{"Everyone", 1}, {"SYSTEM", 22}, {"Administrators", 26}, {"BUILTIN\\Administrators", 26}, {"Users", 27}, {"BUILTIN\\Users", 27}, {"Guests", 28}, {"CREATOR OWNER", 3}, {"Authenticated Users", 17}, {"NT AUTHORITY\\SYSTEM", 22}, {"INTERACTIVE", 11}, {"NETWORK", 9}};
  u32 n = sizeof *out;
  if (t->form == 0) { memcpy(out, t->name, sid_len(t->name)); return 1; }
  if (t->form != 1 || !t->name) return 0;
  if (name_is(t->name, w, "visitor") || name_is(t->name, w, "CURRENT_USER") || name_is(t->name, w, "ZERO-HOUR\\visitor")) { *out = ME; return 1; }
  for (u32 i = 0; i < countof(N); i++) if (name_is(t->name, w, N[i].n)) return CreateWellKnownSid(N[i].id, NULL, out, &n);
  return 0;
}
static u32 set_entries(u32 n, Access *e, int w, Acl *old, Acl **out) {
  u32 size = old ? old->size : 8, rc = 0; Sid s;
  *out = NULL; for (u32 i = 0; i < n; i++) if (!who_sid(&e[i].who, w, &s)) return 1332;
  Acl *a = LocalAlloc(0x40, size += 80 * n); InitializeAcl(a, size, 2);
  // 거절이 먼저, 그다음 허락, 끝에 옛 줄. 바꾸거나(2) 지우는(4) 사람의 옛 줄은 뺀다
  for (u32 pass = 0; pass < 2; pass++) for (u32 i = 0; i < n; i++) { u32 m = e[i].mode; who_sid(&e[i].who, w, &s); if (pass == 0 ? m == 3 : m == 1 || m == 2) add_ace(a, 2, m == 3, e[i].inherit & 0x1f, e[i].mask, &s); }
  Ace *o = old ? (Ace *)(old + 1) : NULL;
  for (int i = 0; old && i < old->count; i++, o = (Ace *)((u8 *)o + o->size)) { int gone = 0; for (u32 j = 0; j < n; j++) { who_sid(&e[j].who, w, &s); if ((e[j].mode == 2 || e[j].mode == 4) && o->type < 2 && sid_same((Sid *)o->sid, &s)) gone = 1; } if (!gone) AddAce(a, 2, ~0u, o, o->size); }
  a->size = acl_end(a) - (u8 *)a; *out = a;
  return rc;
}
u32 API SetEntriesInAclW(u32 n, Access *e, Acl *old, Acl **out) { return set_entries(n, e, 1, old, out); }
u32 API SetEntriesInAclA(u32 n, Access *e, Acl *old, Acl **out) { return set_entries(n, e, 0, old, out); }
u32 API GetExplicitEntriesFromAclW(Acl *a, u32 *n, Access **out) {
  *n = 0; *out = NULL; if (!a || !a->count) return 0;
  u32 z = a->count * sizeof(Access); Access *v = LocalAlloc(0x40, z + a->size); u8 *s = (u8 *)v + z; Ace *e = (Ace *)(a + 1);
  for (int i = 0; i < a->count; i++, e = (Ace *)((u8 *)e + e->size)) if (e->type < 2 && !(e->flags & 16)) { Access *t = v + (*n)++; memcpy(s, e->sid, e->size - 8); t->mask = e->mask; t->mode = e->type ? 3 : 1; t->inherit = e->flags; t->who.name = s; s += e->size - 8; }
  *out = v; return 0;
}
u32 API GetExplicitEntriesFromAclA(Acl *a, u32 *n, Access **out) { return GetExplicitEntriesFromAclW(a, n, out); }
static u32 effective(Acl *a, const Trustee *t, int w, u32 *mask) {
  Sid s, all; u32 yes = 0, no = 0; if (!who_sid(t, w, &s)) return 1332; known_sid(1, &all);
  Ace *e = (Ace *)(a + 1); for (int i = 0; i < a->count; i++, e = (Ace *)((u8 *)e + e->size)) if (e->type < 2 && !(e->flags & 8) && (sid_same((Sid *)e->sid, &s) || sid_same((Sid *)e->sid, &all))) { if (e->type) no |= e->mask & ~yes; else yes |= e->mask & ~no; }
  *mask = yes; return 0;
}
u32 API GetEffectiveRightsFromAclW(Acl *a, Trustee *t, u32 *mask) { return effective(a, t, 1, mask); }
u32 API GetEffectiveRightsFromAclA(Acl *a, Trustee *t, u32 *mask) { return effective(a, t, 0, mask); }

// ---- 신분증(토큰). 가짜 PC에는 한 사람뿐이라 베껴도 같은 사람이다 ----

int API DuplicateTokenEx(void *t, u32 access, void *sa, u32 level, u32 type, void **out) { if (!t) return fail(6); *out = t; return 1; }
int API DuplicateToken(void *t, u32 level, void **out) { return DuplicateTokenEx(t, 0, NULL, level, 2, out); }
int API IsTokenRestricted(void *t) { return 0; }
int API SetThreadToken(void *thread, void *t) { return 1; }
int API ImpersonateLoggedOnUser(void *t) { return t ? 1 : fail(6); }
int API ImpersonateNamedPipeClient(void *p) { return fail(1368); }
int API AllocateLocallyUniqueId(u32 *id) { static u32 last = 0x10000; id[0] = ++last; id[1] = 0; return 1; }
int API SetFileSecurityA(const char *f, u32 what, const Sd *d) { return fail(5); }
int API SetKernelObjectSecurity(void *h, u32 what, const Sd *d) { return 1; }

// ---- 저장된 비밀번호. 이 PC에는 저장해 둔 것이 없고, 저장하면 켜져 있는 동안만 기억한다 ----

typedef struct { u32 flags, type; void *target, *comment; u32 time[2], size; u8 *blob; u32 persist, attrs; void *attr, *alias, *user; } Cred;
typedef struct CredBox { struct CredBox *next; Cred c; } CredBox; // 글자는 모두 넓은 글자로 간직한다
static CredBox *creds;
static wch *copyw(const void *s, int w) { if (!s) return NULL; if (!w) return wide(s); u32 n = 0; while (((const wch *)s)[n]) n++; wch *d = grab(2 * n + 2); memcpy(d, s, 2 * n + 2); return d; }
static int lowsame(const wch *a, const wch *b) { while (*a && lowc(*a) == lowc(*b)) a++, b++; return *a == *b; }
static CredBox **cred_find(const wch *t, u32 type) { CredBox **p = &creds; while (*p && !((*p)->c.type == type && lowsame((*p)->c.target, t))) p = &(*p)->next; return p; }
static int cred_write(const Cred *c, int w) {
  if (!c || !c->target) return fail(87);
  CredBox *b = grab(sizeof *b); b->c = *c; b->c.target = copyw(c->target, w); b->c.comment = copyw(c->comment, w); b->c.user = copyw(c->user, w); b->c.alias = b->c.attr = NULL; b->c.attrs = 0; b->c.blob = grab(c->size + 1); memcpy(b->c.blob, c->blob, c->size);
  CredBox **old = cred_find(b->c.target, c->type); if (*old) { b->next = (*old)->next; *old = b; } else { b->next = creds; creds = b; }
  return 1;
}
// 돌려주는 것은 한 덩어리여야 한다. 받은 쪽이 CredFree 한 번으로 치우기 때문이다
static u32 cred_size(const Cred *c) { u32 n = sizeof *c + c->size + 16; void *const s[] = {c->target, c->comment, c->user}; for (int i = 0; i < 3; i++) if (s[i]) { u32 k = 0; while (((wch *)s[i])[k]) k++; n += 2 * k + 2; } return n; }
static u8 *cred_put(Cred *d, const Cred *c, u8 *p, int w) {
  *d = *c; void **s[] = {&d->target, &d->comment, &d->user};
  for (int i = 0; i < 3; i++) if (*s[i]) { wch *f = *s[i]; *s[i] = p; do { if (w) *(wch *)p = *f, p += 2; else *p++ = *f; } while (*f++); }
  p = (u8 *)((uptr)p + 3 & ~3); memcpy(p, c->blob, c->size); d->blob = p;
  return (u8 *)((uptr)p + c->size + 7 & ~7);
}
static int cred_read(const void *t, u32 type, Cred **out, int w) { wch *n = copyw(t, w); CredBox *b = n ? *cred_find(n, type) : NULL; drop(n); if (!b) return fail(1168); Cred *d = grab(cred_size(&b->c)); cred_put(d, &b->c, (u8 *)(d + 1), w); *out = d; return 1; }
static int cred_del(const void *t, u32 type, int w) { wch *n = copyw(t, w); CredBox **b = cred_find(n, type), *g = *b; drop(n); if (!g) return fail(1168); *b = g->next; return 1; }
static int cred_list(u32 *n, Cred ***out, int w) { u32 k = 0, z = 0; for (CredBox *b = creds; b; b = b->next) k++, z += cred_size(&b->c) + sizeof(void *); if (!k) return fail(1168); Cred **v = grab(z); u8 *p = (u8 *)(v + k); u32 i = 0; for (CredBox *b = creds; b; b = b->next) { v[i] = (Cred *)p; p = cred_put(v[i++], &b->c, p + sizeof(Cred), w); } *n = k; *out = v; return 1; }
int API CredWriteW(const Cred *c, u32 fl) { return cred_write(c, 1); } int API CredWriteA(const Cred *c, u32 fl) { return cred_write(c, 0); }
int API CredReadW(const wch *t, u32 type, u32 fl, Cred **o) { return cred_read(t, type, o, 1); } int API CredReadA(const char *t, u32 type, u32 fl, Cred **o) { return cred_read(t, type, o, 0); }
int API CredDeleteW(const wch *t, u32 type, u32 fl) { return cred_del(t, type, 1); } int API CredDeleteA(const char *t, u32 type, u32 fl) { return cred_del(t, type, 0); }
int API CredEnumerateW(const wch *f, u32 fl, u32 *n, Cred ***o) { return cred_list(n, o, 1); } int API CredEnumerateA(const char *f, u32 fl, u32 *n, Cred ***o) { return cred_list(n, o, 0); }
void API CredFree(void *p) { drop(p); }
int API CredGetSessionTypes(u32 n, u32 *v) { for (u32 i = 0; i < n; i++) v[i] = 2; return 1; }

// 레지스트리가 바뀌기를 기다린다. 바꾸는 쪽이 알려 주지 않으므로, 신호를 달라고 했으면 신호 없이 두고 직접 기다리면 계속 기다린다
u32 API RegNotifyChangeKeyValue(void *key, int deep, u32 what, void *event, int async) { if (!async) Sleep(~0u); return 0; }

// ---- 서비스와 성능 기록. 가짜 PC의 프로그램은 서비스로 시작된 적이 없다 ----

void *API RegisterServiceCtrlHandlerW(const wch *n, void *f) { fail(1063); return NULL; }
void *API RegisterServiceCtrlHandlerA(const char *n, void *f) { fail(1063); return NULL; }
void *API RegisterServiceCtrlHandlerExW(const wch *n, void *f, void *c) { fail(1063); return NULL; }
void *API RegisterServiceCtrlHandlerExA(const char *n, void *f, void *c) { fail(1063); return NULL; }
int API SetServiceStatus(void *h, void *s) { return fail(6); }
u32 API EventRegister(const void *id, void *cb, void *arg, u32 *h) { h[0] = 1; h[1] = 0; return 0; } // 기록을 보려는 사람이 없으니 받아 두기만 한다
u32 API EventUnregister(u64 h) { return 0; }
int API EventEnabled(u64 h, void *d) { return 0; }
int API EventProviderEnabled(u64 h, u32 level, u64 key) { return 0; }
u32 API EventWrite(u64 h, void *d, u32 n, void *v) { return 0; }
u32 API EventWriteTransfer(u64 h, void *d, void *a, void *r, u32 n, void *v) { return 0; }
u32 API EventWriteString(u64 h, u32 level, u64 key, const wch *s) { return 0; }
u32 API EventActivityIdControl(u32 what, void *id) { return 0; }
u32 API EventSetInformation(u64 h, u32 class, void *v, u32 n) { return 0; }
int API GetCurrentHwProfileW(u8 *p) { static const wch G[] = L"{5a484f55-5220-2026-1225-000000000001}", N[] = L"Undocked Profile"; memset(p, 0, 248); *(u32 *)p = 1; memcpy(p + 4, G, sizeof G); memcpy(p + 4 + 78, N, sizeof N); return 1; }
int API GetCurrentHwProfileA(u8 *p) { static const char G[] = "{5a484f55-5220-2026-1225-000000000001}", N[] = "Undocked Profile"; memset(p, 0, 124); *(u32 *)p = 1; memcpy(p + 4, G, sizeof G); memcpy(p + 4 + 39, N, sizeof N); return 1; }
// from advapi32.dll
u32 K RegOpenKeyExW(uptr, const wch *, u32, u32, uptr *);
u32 K RegEnumKeyExW(uptr, u32, wch *, u32 *, void *, void *, void *, void *);
u32 K RegEnumValueW(uptr, u32, wch *, u32 *, void *, void *, void *, void *);
u32 K RegDeleteKeyW(uptr, const wch *);
u32 K RegDeleteValueW(uptr, const wch *);
u32 K RegCloseKey(uptr);
/** 가지를 통째로 지운다. 이름을 주지 않으면 속만 비운다 */
u32 API RegDeleteTreeW(uptr key, const wch *sub) {
  uptr h = key; wch b[512]; u32 n, e;
  if (sub && (e = RegOpenKeyExW(key, sub, 0, 0xf003f, &h))) return e;
  while (n = 256, !(e = RegEnumKeyExW(h, 0, b, &n, NULL, NULL, NULL, NULL)) && !(e = RegDeleteTreeW(h, b)));
  if (e == 259) while (n = 512, !(e = RegEnumValueW(h, 0, b, &n, NULL, NULL, NULL, NULL)) && !(e = RegDeleteValueW(h, b)));
  if (sub) RegCloseKey(h);
  if (e != 259) return e;
  return sub ? RegDeleteKeyW(key, sub) : 0;
}
