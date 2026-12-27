// 권한 표(SID, ACL, 보안 설명서, SDDL)와 kernel32의 나머지를 Wine과 견준다.
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#include <windows.h>
#ifdef _WIN64
#define WIDE(q) (q).Rsp
#else
#define WIDE(q) (q).Ebp
#endif
#include <aclapi.h>
#include <sddl.h>
#include <stdio.h>
#include <tlhelp32.h>

static void show(const char *t, PSID s) { char *p; if (ConvertSidToStringSidA(s, &p)) { printf("%s %s 길이 %lu\n", t, p, GetLengthSid(s)); LocalFree(p); } else printf("%s 오류 %lu\n", t, GetLastError()); }
static void acl(const char *t, PACL a) {
  ACL_SIZE_INFORMATION z; if (!a) { printf("%s 없음\n", t); return; }
  printf("%s 맞음 %d 정보 %d", t, IsValidAcl(a), GetAclInformation(a, &z, sizeof z, AclSizeInformation)); printf(" 줄 %lu 쓴 %lu\n", z.AceCount, z.AclBytesInUse);
  for (DWORD i = 0; i < z.AceCount; i++) { ACCESS_ALLOWED_ACE *e; GetAce(a, i, (void **)&e); printf("  %d %x %d %lx ", e->Header.AceType, e->Header.AceFlags, e->Header.AceSize, e->Mask); show("", &e->SidStart); }
}
static void sddl(const char *s) {
  PSECURITY_DESCRIPTOR d; ULONG n; char *o; BOOL ok = ConvertStringSecurityDescriptorToSecurityDescriptorA(s, 1, &d, &n);
  if (!ok) { printf("SDDL %s 못 읽음\n", s); return; }
  SECURITY_DESCRIPTOR_CONTROL c; DWORD r; GetSecurityDescriptorControl(d, &c, &r);
  printf("SDDL %s 설정 %x 길이 %lu\n", s, c, GetSecurityDescriptorLength(d));
  BOOL has, def; PACL a = NULL; if (GetSecurityDescriptorDacl(d, &has, &a, &def)) { printf(" 목록 %d\n", has); if (has) acl("  D", a); }
  if (ConvertSecurityDescriptorToStringSecurityDescriptorA(d, 1, 15, &o, NULL)) { printf(" 되돌림 %s\n", o); LocalFree(o); }
  LocalFree(d);
}
int main(void) {
  char buf[600]; DWORD n; PSID s; BOOL b;
  static const char *S[] = {"S-1-1-0", "S-1-5-18", "S-1-5-32-544", "WD", "BA", "SY", "AU", "S-1-5-21-1-2-3-500", "S-1-16-12288", "S-2-1-0", "하하", "S-1-5-", "S-1-0x5-32"};
  for (int i = 0; i < 13; i++) { if (ConvertStringSidToSidA(S[i], &s)) { show(S[i], s); LocalFree(s); } else printf("%s 못 읽음 %lu\n", S[i], GetLastError()); }
  for (int i = 1; i < 38; i++) { n = sizeof buf; if (i == 8 || i == 21 || i == 7 || i == 2) continue; if (CreateWellKnownSid(i, NULL, buf, &n)) { printf("잘 알려진 %d ", i); show("", buf); printf(" 맞나 %d %d\n", IsWellKnownSid(buf, i), IsWellKnownSid(buf, 1)); } }
  n = 4; b = CreateWellKnownSid(26, NULL, buf, &n); printf("좁음 %d %lu %lu\n", b, GetLastError(), n);
  SID_IDENTIFIER_AUTHORITY nt = {SECURITY_NT_AUTHORITY}; InitializeSid(buf, &nt, 2); *GetSidSubAuthority(buf, 0) = 32; *GetSidSubAuthority(buf, 1) = 545; show("만든 것", buf);
  PSID all, adm; ConvertStringSidToSidA("S-1-1-0", &all); ConvertStringSidToSidA("S-1-5-32-544", &adm); printf("같은 무리 %d %d\n", EqualPrefixSid(buf, adm), EqualPrefixSid(all, adm));

  char room[256]; PACL a = (PACL)room; printf("목록 %d\n", InitializeAcl(a, 200, ACL_REVISION)); printf("작음 %d ", InitializeAcl((PACL)buf, 4, 2)); printf("%lu\n", GetLastError());
  AddAccessAllowedAce(a, 2, GENERIC_ALL, all); AddAccessDeniedAce(a, 2, 0x1234, adm); AddAccessAllowedAceEx(a, 2, 3, 0x1f01ff, buf); acl("셋", a);
  ACCESS_ALLOWED_ACE *e; GetAce(a, 1, (void **)&e); memcpy(buf, e, e->Header.AceSize); printf("더함 %d\n", AddAce(a, 2, MAXDWORD, buf, e->Header.AceSize)); DeleteAce(a, 1); acl("고친 뒤", a);
  // Wine은 줄을 끼워 넣을 자리를 무시하고 끝에 붙여서, 끼워 넣기는 견주지 않는다
  int k = 0; while (AddAccessAllowedAce(a, 2, 1, adm)) k++; printf("넘침 %d개 뒤 %lu\n", k, GetLastError()); printf("없는 줄 %d\n", GetAce(a, 99, (void **)&e));

  SECURITY_DESCRIPTOR d; InitializeSecurityDescriptor(&d, 1); SetSecurityDescriptorDacl(&d, TRUE, a, FALSE); SetSecurityDescriptorOwner(&d, adm, TRUE); SetSecurityDescriptorGroup(&d, all, FALSE); printf("설명서 %x 길이 %lu 맞음 %d\n", d.Control, GetSecurityDescriptorLength(&d), IsValidSecurityDescriptor(&d));
  n = 0; b = MakeSelfRelativeSD(&d, NULL, &n); printf("이을 길이 %d %lu %lu\n", b, n, GetLastError()); SECURITY_DESCRIPTOR_RELATIVE *r = malloc(n); printf("이음 %d", MakeSelfRelativeSD(&d, r, &n)); printf(" %x 자리 %d %d %d %d\n", r->Control, r->Owner != 0, r->Group != 0, r->Sacl != 0, r->Dacl != 0);
  PSID o; BOOL def; GetSecurityDescriptorOwner(r, &o, &def); show("주인", o); printf("기본 %d\n", def);
  DWORD z[5] = {0}; b = MakeAbsoluteSD(r, NULL, &z[0], NULL, &z[1], NULL, &z[2], NULL, &z[3], NULL, &z[4]); printf("풀 길이 %d %lu %lu %lu %lu\n", b, z[1], z[2], z[3], z[4]);

  sddl("D:(A;;GA;;;WD)"); sddl("O:BAG:SYD:P(D;;GA;;;AN)(A;OICI;FA;;;BA)(A;;0x1f;;;AU)"); sddl("D:AI(A;;GRGX;;;S-1-5-21-1-2-3-4)"); sddl("D:(엉터리)"); sddl("D:");
  EXPLICIT_ACCESSA x[2]; BuildExplicitAccessWithNameA(&x[0], "EVERYONE", GENERIC_READ, GRANT_ACCESS, 0); BuildExplicitAccessWithNameA(&x[1], "Administrators", GENERIC_ALL, DENY_ACCESS, 3); x[1].Trustee.TrusteeForm = TRUSTEE_IS_SID; x[1].Trustee.ptstrName = (char *)adm;
  PACL made; DWORD rc = SetEntriesInAclA(1, x, NULL, &made); printf("쉽게 만들기 %lu\n", rc); if (!rc) acl("만든 목록", made);
  GENERIC_MAPPING m = {1, 2, 4, 7}; DWORD v = GENERIC_READ | GENERIC_EXECUTE | 0x100; MapGenericMask(&v, &m); printf("풀이 %lx %d %d\n", v, AreAllAccessesGranted(7, 3), AreAnyAccessesGranted(4, 3));

  static wchar_t w[64]; char t[64]; printf("나라 %d ", GetGeoInfoA(244, GEO_ISO2, t, 64, 0)); printf("%s ", t); GetGeoInfoW(244, GEO_ISO3, w, 64, 0); printf("%ls\n", w);
  printf("수 %d ", GetNumberFormatA(0x409, 0, "-1234567.891", NULL, t, 64)); printf("%s 돈 %d ", t, GetCurrencyFormatA(0x409, 0, "1234.5", NULL, t, 64)); printf("%s\n", t);
  DCB c = {sizeof c}; b = BuildCommDCBA("COM1: baud=9600 parity=E data=7 stop=2", &c); printf("포트 %d %lu %d %d %d ", b, c.BaudRate, c.ByteSize, c.Parity, c.StopBits); b = BuildCommDCBA("19200,n,8,1", &c); printf("%d %lu %d %d %d\n", b, c.BaudRate, c.ByteSize, c.Parity, c.StopBits); printf("상태 %d\n", GetCommState(INVALID_HANDLE_VALUE, &c));
  CONTEXT q; RtlCaptureContext(&q); printf("레지스터 %d %d\n", (q.ContextFlags & 7) == 7, WIDE(q) > (DWORD_PTR)&q - 0x400);
  HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, 0); MODULEENTRY32 me = {sizeof me}; int seen = 0; b = Module32First(h, &me); printf("첫 부품 %d %d %d\n", b, me.modBaseAddr == (BYTE *)GetModuleHandleA(NULL), me.hModule == GetModuleHandleA(NULL)); for (; b; b = Module32Next(h, &me)) seen |= !lstrcmpiA(me.szModule, "kernel32.dll") | (!lstrcmpiA(me.szModule, "advapi32.dll")) << 1; printf("찾음 %d %lu\n", seen, GetLastError());
  int f = _lcreat("C:\\Zero-Hour\\t.bin", 0); printf("씀 %u ", _lwrite(f, "abcdef", 6)); printf("%ld ", _llseek(f, 2, 0)); _lclose(f); f = _lopen("C:\\Zero-Hour\\t.bin", 0); memset(buf, 0, 9); printf("읽음 %u %s\n", _lread(f, buf, 9), buf); _lclose(f);
  return 0;
}
