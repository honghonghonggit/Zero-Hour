// 보안 정책(LSA). 이 PC와 사용자의 보안 번호를 묻는 길이다. 도메인에 든 적이 없는 집 컴퓨터로 답한다.
#pragma once
int K GetComputerNameW(wch *, u32 *);
// from ntdll.dll
u32 K RtlNtStatusToDosError(u32);
// from advapi32.dll
int K LookupAccountSidW(const wch *, void *, wch *, u32 *, wch *, u32 *, u32 *);
int K GetUserNameW(wch *, u32 *);
// from kernel32.dll
typedef struct { u16 len, cap; wch *p; } LStr;
#define LSA_NEW(n) LocalAlloc(0x40, n)

u32 API LsaOpenPolicy(const LStr *who, void *attr, u32 want, u32 *h) { if (!h) return 0xC000000D; if (want & 0x20 || want & 0x7f8 & ~0x20) if (!(want & 0x2000000)) return *h = 0, 0xC0000022; *h = 0x0a0a0001; return 0; } // 고치겠다는 부탁은 거절한다
u32 API LsaClose(u32 h) { return 0; }
u32 API LsaFreeMemory(void *p) { LocalFree(p); return 0; }
u32 API LsaNtStatusToWinError(u32 s) { return RtlNtStatusToDosError(s); }
static wch *lsa_str(LStr *o, const wch *s, wch *at) { u32 n = 0; while (s[n]) n++; memcpy(at, s, 2 * n + 2); o->p = at; o->len = 2 * n; o->cap = 2 * n + 2; return at + n + 1; }
u32 API LsaQueryInformationPolicy(u32 h, u32 kind, u8 **o) {
  static const u32 PC[] = {0x401, 0x05000000, 21, 23112, 8230, 4645}; // 이 PC의 번호. 사용자의 번호에서 끝자리를 뺀 것
  u8 *b = LSA_NEW(256); wch name[64]; u32 n = 64; *o = b;
  if (kind == 3) { lsa_str((LStr *)b, L"WORKGROUP", (wch *)(b + 64)); return 0; } // 도메인 대신 작업 그룹, 번호는 없다
  if (kind == 5 || kind == 14) { GetComputerNameW(name, &n); lsa_str((LStr *)b, name, (wch *)(b + 64)); memcpy(b + 32, PC, 24); *(void **)(b + 8) = b + 32; return 0; }
  if (kind == 12) { wch *w = lsa_str((LStr *)b, L"WORKGROUP", (wch *)(b + 64)); lsa_str((LStr *)(b + 8), L"", w); lsa_str((LStr *)(b + 16), L"", w); return 0; } // 이름, DNS 이름, 숲 이름, 번호, 보안 번호
  if (kind == 6) { *(u32 *)b = 2; return 0; } // 서버 구실: 주인
  LocalFree(b); *o = NULL;
  return kind > 14 ? 0xC000000D : 0xC0000022;
}
u32 API LsaLookupSids(u32 h, u32 n, void **sids, u8 **doms, u8 **names) {
  u8 *d = LSA_NEW(12 + n * (12 + 520)), *r = LSA_NEW(n * (16 + 520)); u32 hit = 0, k = 0;
  *doms = d; *names = r; *(void **)(d + 4) = d + 12;
  for (u32 i = 0; i < n; i++) {
    wch a[260] = L"", b[260] = L""; u32 na = 260, nb = 260, use = 8, ok = LookupAccountSidW(NULL, sids[i], a, &na, b, &nb, &use); u8 *e = r + 16 * i;
    *(u32 *)e = ok ? use : 8; lsa_str((LStr *)(e + 4), a, (wch *)(r + 16 * n + 520 * i)); *(int *)(e + 12) = -1;
    if (!ok) continue;
    hit++; *(u32 *)(e + 12) = k; lsa_str((LStr *)(d + 12 + 12 * k), b, (wch *)(d + 12 + 12 * n + 520 * k)); k++; // 그 이름이 속한 곳
  }
  *(u32 *)d = k; *(u32 *)(d + 8) = 32;
  return hit == n ? 0 : hit ? 0x107 : 0xC0000073;
}
u32 API LsaEnumerateAccountRights(u32 h, void *sid, void **o, u32 *n) { *o = NULL; *n = 0; return 0xC0000034; }
u32 API LsaEnumerateAccountsWithUserRight(u32 h, void *right, void **o, u32 *n) { *o = NULL; *n = 0; return 0xC0000022; }
u32 API LsaEnumerateTrustedDomains(u32 h, u32 *ctx, void **o, u32 most, u32 *n) { *o = NULL; *n = 0; return 0x8000001A; }
u32 API LsaEnumerateTrustedDomainsEx(u32 h, u32 *ctx, void **o, u32 most, u32 *n) { return LsaEnumerateTrustedDomains(h, ctx, o, most, n); }
u32 API LsaAddAccountRights(u32 h, void *sid, void *rights, u32 n) { return 0xC0000022; }
u32 API LsaRemoveAccountRights(u32 h, void *sid, u8 all, void *rights, u32 n) { return 0xC0000022; }
u32 API LsaRetrievePrivateData(u32 h, const LStr *key, void **o) { *o = NULL; return 0xC0000034; } // 저장된 비밀번호를 훔칠 때도 묻는 곳. 아무것도 없다
u32 API LsaStorePrivateData(u32 h, const LStr *key, const LStr *data) { return 0xC0000022; }
u32 API LsaSetInformationPolicy(u32 h, u32 kind, void *p) { return 0xC0000022; }

/** 이름으로 보안 번호 찾기. 앞에 "PC이름\\"이 붙어 있어도 된다 */
int API LookupAccountNameW(const wch *pc, const wch *name, u8 *sid, u32 *ns, wch *dom, u32 *nd, u32 *use) {
  static const struct { const wch *name, *dom; u32 use, sid[7]; } A[] = {
    {NULL, NULL, 1, {0x501, 0x05000000, 21, 23112, 8230, 4645, 1000}}, {L"Everyone", L"", 5, {0x101, 0x01000000, 0}}, {L"SYSTEM", L"NT AUTHORITY", 5, {0x101, 0x05000000, 18}},
    {L"Administrators", L"BUILTIN", 4, {0x201, 0x05000000, 32, 544}}, {L"Users", L"BUILTIN", 4, {0x201, 0x05000000, 32, 545}}, {L"Guests", L"BUILTIN", 4, {0x201, 0x05000000, 32, 546}}};
  wch me[64], host[64]; u32 n = 64, m = 64; GetUserNameW(me, &n); GetComputerNameW(host, &m);
  for (const wch *q = name; *q; q++) if (*q == '\\') name = q + 1;
  for (u32 i = 0; i < countof(A); i++) {
    const wch *a = A[i].name ? A[i].name : me, *d = A[i].dom ? A[i].dom : host, *q = name;
    for (; *q && (*q | 32) == (*a | 32); q++, a++);
    if (*q || *a) continue;
    u32 z = 8 + 4 * (A[i].sid[0] >> 8), k = 0, small; while (d[k]) k++;
    small = *ns < z || *nd <= k;
    if (!small) { memcpy(sid, A[i].sid, z); memcpy(dom, d, 2 * k + 2); }
    *ns = z; *nd = small ? k + 1 : k; if (use) *use = A[i].use;
    return small ? fail(122) : 1;
  }
  return fail(1332); // 그런 이름이 없다
}
