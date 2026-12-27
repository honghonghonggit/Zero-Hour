// ntdll의 글자, 숫자, 주소, 압축, 비트맵 도우미
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
typedef struct { USHORT len, cap; void *p; } Str;
static HMODULE nt;
#define F(ret, name, ...) ret (WINAPI *name)(__VA_ARGS__) = (void *)GetProcAddress(nt, #name)
#define FC(ret, name, ...) ret (*name)(__VA_ARGS__) = (void *)GetProcAddress(nt, #name)
static Str U(const WCHAR *s) { Str r = {2 * lstrlenW(s), 2 * lstrlenW(s) + 2, (void *)s}; return r; }
static Str A(const char *s) { Str r = {lstrlenA(s), lstrlenA(s) + 1, (void *)s}; return r; }
static void words(void) {
  F(LONG, RtlAppendUnicodeToString, Str *, const WCHAR *); F(LONG, RtlAppendUnicodeStringToString, Str *, Str *); F(void, RtlCopyUnicodeString, Str *, Str *);
  F(BOOLEAN, RtlCreateUnicodeStringFromAsciiz, Str *, const char *); F(void, RtlFreeUnicodeString, Str *); F(LONG, RtlDuplicateUnicodeString, int, Str *, Str *);
  F(LONG, RtlUpcaseUnicodeString, Str *, Str *, BOOLEAN); F(LONG, RtlDowncaseUnicodeString, Str *, Str *, BOOLEAN); F(LONG, RtlHashUnicodeString, Str *, BOOLEAN, ULONG, ULONG *);
  F(LONG, RtlFindCharInUnicodeString, int, Str *, Str *, USHORT *); F(LONG, RtlCompareString, Str *, Str *, BOOLEAN); F(BOOLEAN, RtlEqualString, Str *, Str *, BOOLEAN); F(BOOLEAN, RtlPrefixString, Str *, Str *, BOOLEAN);
  WCHAR b[16]; Str d = {0, 24, b}, s = U(L"World"), e; ULONG h; USHORT at;
  long r1 = RtlAppendUnicodeToString(&d, L"Hello "), r2 = RtlAppendUnicodeStringToString(&d, &s), r3 = RtlAppendUnicodeToString(&d, L"!!");
  printf("append %lx %lx %lx %ls %d\n", r1, r2, r3, b, d.len);
  d.cap = 6; RtlCopyUnicodeString(&d, &s); printf("copy %d %.3ls\n", d.len, b);
  printf("asciiz %d", RtlCreateUnicodeStringFromAsciiz(&e, "abC\xe9z")); printf(" %d %d\n", e.len, e.cap);
  d.cap = 32; RtlUpcaseUnicodeString(&d, &e, 0); printf("up %d %x %x\n", d.len, b[2], b[3]);
  RtlDowncaseUnicodeString(&d, &d, 0); printf("down %x %x\n", b[2], b[3]); RtlFreeUnicodeString(&e); printf("free %p\n", e.p);
  for (int i = 0; i < 4; i++) { memset(&e, 0x55, sizeof e); long r = RtlDuplicateUnicodeString(i, &s, &e); printf("dup %d %lx", i, r); if (!r) printf(" %d %d", e.len, e.cap); puts(""); }
  RtlHashUnicodeString(&s, 0, 1, &h); printf("hash %lx", h); RtlHashUnicodeString(&s, 1, 0, &h); printf(" %lx\n", h);
  Str p = U(L"C:\\a\\b.c"), set = U(L"\\:"); for (int i = 0; i < 4; i++) { long r = RtlFindCharInUnicodeString(i, &p, &set, &at); printf("find %d %lx %d\n", i, r, at); }
  Str x = A("Abc"), y = A("aBCd"); printf("cmp %d %d %d %d\n", RtlCompareString(&x, &y, 0) < 0, RtlCompareString(&x, &y, 1), RtlEqualString(&x, &y, 1), RtlPrefixString(&x, &y, 1));
}
static void numbers(void) {
  F(LONG, RtlIntegerToChar, ULONG, ULONG, ULONG, char *); F(LONG, RtlLargeIntegerToChar, ULONGLONG *, ULONG, ULONG, char *); F(LONG, RtlIntegerToUnicodeString, ULONG, ULONG, Str *);
  F(LONG, RtlCharToInteger, const char *, ULONG, ULONG *); F(LONG, RtlUnicodeStringToInteger, Str *, ULONG, ULONG *); F(LONG, RtlStringFromGUID, GUID *, Str *); F(LONG, RtlGUIDFromString, Str *, GUID *);
  F(LONG, RtlConvertSidToUnicodeString, Str *, void *, BOOLEAN); F(void, RtlFreeUnicodeString, Str *);
  char b[80]; WCHAR w[80]; Str d = {0, sizeof w, w}; ULONG v; static const ULONG B[] = {0, 2, 8, 10, 16, 7};
  for (int i = 0; i < 6; i++) { memset(b, '#', 80); long r = RtlIntegerToChar(0xdeadbeef, B[i], 40, b); printf("int %lu %lx", B[i], r); if (!r) printf(" %s", b); r = RtlIntegerToUnicodeString(12345, B[i], &d); printf(" %lx", r); if (!r) printf(" %ls %d", w, d.len); puts(""); }
  ULONGLONG big = 1234567890123456789ull; RtlLargeIntegerToChar(&big, 10, 80, b); printf("%s", b); memset(b, '#', 8); printf(" %lx %.4s\n", RtlIntegerToChar(1234, 10, 4, b), b);
  static const char *in[] = {"123", " -45x", "0x1F", "0b101", "0o17", "0X1f", "+7", "", "ff", "99999999999"};
  for (int i = 0; i < 10; i++) for (int k = 0; k < 5; k += 1) { v = 0; long r = RtlCharToInteger(in[i], B[k], &v); if (r || v) printf("[%s]%lu %lx %lx; ", in[i], B[k], r, v); }
  Str s = U(L"0x10 "); long r = RtlUnicodeStringToInteger(&s, 0, &v); printf("\nustr %lx %lu\n", r, v);
  GUID g = {0x12345678, 0x9abc, 0xdef0, {1, 2, 3, 4, 5, 6, 7, 0xab}}, h; Str o; RtlStringFromGUID(&g, &o); printf("%ls %d %d", (WCHAR *)o.p, o.len, o.cap); memset(&h, 0, 16); r = RtlGUIDFromString(&o, &h); printf(" %lx %d\n", r, !memcmp(&g, &h, 16));
  BYTE sid[] = {1, 2, 0, 0, 0, 0, 0, 5, 32, 0, 0, 0, 32, 2, 0, 0}; r = RtlConvertSidToUnicodeString(&o, sid, 1); printf("%lx %ls %d\n", r, (WCHAR *)o.p, o.len); d.cap = 4; printf("%lx\n", RtlConvertSidToUnicodeString(&d, sid, 0));
}
static void hosts(void) {
  F(char *, RtlIpv4AddressToStringA, void *, char *); F(char *, RtlIpv6AddressToStringA, void *, char *); F(LONG, RtlIpv4AddressToStringExA, void *, USHORT, char *, ULONG *); F(LONG, RtlIpv6AddressToStringExA, void *, ULONG, USHORT, char *, ULONG *);
  F(LONG, RtlIpv4StringToAddressA, const char *, BOOLEAN, const char **, void *); F(LONG, RtlIpv6StringToAddressA, const char *, const char **, void *); F(LONG, RtlIpv6StringToAddressExA, const char *, void *, ULONG *, USHORT *); F(LONG, RtlIpv4StringToAddressExA, const char *, BOOLEAN, void *, USHORT *);
  BYTE a[16] = {192, 168, 0, 255}, z[16]; char b[90]; const char *e; ULONG n, sc; USHORT po;
  char *q = RtlIpv4AddressToStringA(a, b); printf("%s %d\n", b, (int)(q - b));
  n = 90; long r = RtlIpv4AddressToStringExA(a, htons(80), b, &n); printf("%lx %s %lu\n", r, b, n); n = 3; r = RtlIpv4AddressToStringExA(a, 0, b, &n); printf("%lx %lu\n", r, n);
  static const char *v6[] = {"::", "::1", "1::", "fe80::1:2:3", "2001:db8:0:0:1:0:0:1", "1:2:3:4:5:6:7:8", "::ffff:1.2.3.4", "::1.2.3.4", "1:0:0:0:0:0:0:0", "1:2:3", "1::2::3", "12345::", "::g", "1:2:3:4:5:6:1.2.3.4", "0:0:0:1:0:0:0:0", ":1", "1:2:3:4:5:6:7:8:9"};
  for (int i = 0; i < 17; i++) { memset(z, 0, 16); r = RtlIpv6StringToAddressA(v6[i], &e, z); printf("%s %lx", v6[i], r); if (!r) { q = RtlIpv6AddressToStringA(z, b); printf(" %s %d [%s]", b, (int)(q - b), e); } puts(""); }
  static const char *v4[] = {"1.2.3.4", "1.2.3", "1.2", "0x7f.1", "010.1.1.1", "256.1.1.1", "1.2.3.4.5", "1.2.3.4x", "", "4294967295", "1.2.3.", "a.b"};
  for (int i = 0; i < 12; i++) for (int k = 0; k < 2; k++) { memset(z, 0, 4); r = RtlIpv4StringToAddressA(v4[i], k, &e, z); printf("%s/%d %lx", v4[i], k, r); if (!r) printf(" %d.%d.%d.%d [%s]", z[0], z[1], z[2], z[3], e); printf("; "); }
  puts("");
  r = RtlIpv6StringToAddressExA("[fe80::1%5]:443", z, &sc, &po); printf("%lx %lu %d\n", r, sc, ntohs(po)); n = 90; r = RtlIpv6AddressToStringExA(z, sc, po, b, &n); printf("%lx %s %lu\n", r, b, n);
  r = RtlIpv4StringToAddressExA("10.0.0.1:8080", 1, z, &po); printf("%lx %d\n", r, ntohs(po)); r = RtlIpv4StringToAddressExA("10.0.0.1:", 1, z, &po); printf("%lx\n", r);
}
static void zip(void) {
  F(LONG, RtlDecompressBuffer, USHORT, BYTE *, ULONG, const BYTE *, ULONG, ULONG *); F(LONG, RtlDecompressFragment, USHORT, BYTE *, ULONG, const BYTE *, ULONG, ULONG, ULONG *, void *); F(LONG, RtlCompressBuffer, USHORT, const BYTE *, ULONG, BYTE *, ULONG, ULONG, ULONG *, void *); F(LONG, RtlGetCompressionWorkSpaceSize, USHORT, ULONG *, ULONG *); F(DWORD, RtlComputeCrc32, DWORD, const BYTE *, INT);
  static const BYTE one[] = {0x0b, 0xb0, 0x40, 'W', 'i', 'n', 'e', '!', ' ', 3, 0x18, 'x', 'y', 'z'}, raw[] = {4, 0x30, 'p', 'l', 'a', 'i', 'n', 0, 0};
  static BYTE o[20000], in[12000], mid[20000]; ULONG n; memset(o, '.', 64);
  long r = RtlDecompressBuffer(2, o, 64, one, 14, &n); printf("unzip %lx %lu %.24s\n", r, n, o); memset(o, '.', 64);
  r = RtlDecompressBuffer(2, o, 64, raw, sizeof raw, &n); printf("raw %lx %lu %.8s\n", r, n, o); r = RtlDecompressBuffer(2, o, 3, raw, sizeof raw, &n); printf("cut %lx %lu\n", r, n);
  r = RtlDecompressFragment(2, o, 64, one, 14, 3, &n, mid); printf("part %lx %lu %.4s\n", r, n, o);
  printf("bad %lx %lx %lx\n", RtlDecompressBuffer(0, o, 64, one, 14, &n), RtlDecompressBuffer(1, o, 64, one, 14, &n), RtlDecompressBuffer(9, o, 64, one, 14, &n));
  for (int i = 0; i < 12000; i++) in[i] = i % 97 * (i / 500) + (i * i >> 7);
  ULONG a, f; RtlGetCompressionWorkSpaceSize(2, &a, &f); void *w = malloc(a);
  r = RtlCompressBuffer(2, in, 12000, mid, 20000, 4096, &n, w); printf("zip %lx", r); r = RtlDecompressBuffer(2, o, 20000, mid, n, &n); printf(" back %lx %lu %d\n", r, n, memcmp(in, o, 12000));
  printf("crc %08lx %08lx\n", RtlComputeCrc32(0, (BYTE *)"123456789", 9), RtlComputeCrc32(0x1234, in, 100));
}
static void bits(void) {
  typedef struct { ULONG n; ULONG *b; } M; F(void, RtlInitializeBitMap, M *, ULONG *, ULONG); F(void, RtlSetBits, M *, ULONG, ULONG); F(void, RtlClearBits, M *, ULONG, ULONG); F(ULONG, RtlFindClearBitsAndSet, M *, ULONG, ULONG); F(ULONG, RtlFindSetBits, M *, ULONG, ULONG); F(ULONG, RtlNumberOfSetBits, M *); F(BOOLEAN, RtlAreBitsSet, M *, ULONG, ULONG); F(BOOLEAN, RtlAreBitsClear, M *, ULONG, ULONG);
  ULONG b[4] = {0}; M m; RtlInitializeBitMap(&m, b, 100); RtlSetBits(&m, 3, 40); RtlClearBits(&m, 10, 2);
  printf("bits %08lx %08lx n %lu set %d %d clear %d", b[0], b[1], RtlNumberOfSetBits(&m), RtlAreBitsSet(&m, 12, 31), RtlAreBitsSet(&m, 9, 2), RtlAreBitsClear(&m, 50, 50));
  printf(" find %ld %ld %ld %ld\n", RtlFindClearBitsAndSet(&m, 2, 0), RtlFindClearBitsAndSet(&m, 5, 0), RtlFindSetBits(&m, 30, 0), RtlFindSetBits(&m, 60, 0));
  F(SIZE_T, RtlCompareMemory, void *, void *, SIZE_T); F(SIZE_T, RtlCompareMemoryUlong, void *, SIZE_T, ULONG); F(void, RtlFillMemoryUlong, void *, SIZE_T, ULONG); ULONG x[4]; RtlFillMemoryUlong(x, 14, 0x01020304); x[3] = 9; printf("mem %d %d\n", (int)RtlCompareMemory("abcd", "abxd", 4), (int)RtlCompareMemoryUlong(x, 16, 0x01020304));
}
static void utf(void) {
  F(LONG, RtlUnicodeToUTF8N, char *, ULONG, ULONG *, const WCHAR *, ULONG); F(LONG, RtlUTF8ToUnicodeN, WCHAR *, ULONG, ULONG *, const char *, ULONG);
  static const WCHAR w[] = {'a', 0xe9, 0xac00, 0xd83d, 0xde00, 0xd800, 'z'}; BYTE b[40]; WCHAR o[20]; ULONG n; long r = RtlUnicodeToUTF8N((char *)b, 40, &n, w, sizeof w); printf("utf %lx %lu:", r, n); for (ULONG i = 0; i < n; i++) printf(" %02x", b[i]);
  r = RtlUnicodeToUTF8N((char *)b, 5, &n, w, sizeof w); printf(" cut %lx %lu\n", r, n);
  static const char s[] = "a\xc3\xa9\xea\xb0\x80\xf0\x9f\x98\x80\xff\xe2\x82z\xc0\x80"; r = RtlUTF8ToUnicodeN(o, 40, &n, s, sizeof s - 1); printf("%lx %lu:", r, n); for (ULONG i = 0; i < n / 2; i++) printf(" %x", o[i]); puts("");
}
static void crt(void) {
  FC(int, _snprintf, char *, size_t, const char *, ...); FC(int, _wcsicmp, const WCHAR *, const WCHAR *); FC(char *, strstr, const char *, const char *); FC(int, _snwprintf, WCHAR *, size_t, const WCHAR *, ...); FC(void, qsort, void *, size_t, size_t, void *);
  char b[60]; WCHAR w[60]; _snprintf(b, 60, "%05d|%-4s|%x", 42, "ab", 255); _snwprintf(w, 60, L"%s-%d", L"wide", 7); printf("%s %ls %d %s\n", b, w, _wcsicmp(L"ABC", L"abc"), strstr("find me", "me"));
}
// 한 줄 목록: 쌓은 차례의 거꾸로 나오고, 한꺼번에 비울 수 있다
static void stack(void) {
  static __declspec(align(16)) SLIST_HEADER h; static struct __declspec(align(16)) { SLIST_ENTRY e; int n; } v[5]; InitializeSListHead(&h);
  printf("slist %d %d", !InterlockedPopEntrySList(&h), QueryDepthSList(&h));
  for (int i = 0; i < 5; i++) { void *was = InterlockedPushEntrySList(&h, &v[i].e); v[i].n = i; printf(" %d", was == (i ? &v[i - 1] : 0)); }
  for (int i = 0; i < 2; i++) printf(" pop %d", ((int *)InterlockedPopEntrySList(&h) - (int *)v) / (int)(sizeof *v / 4));
  printf(" depth %d", QueryDepthSList(&h)); int n = 0; for (SLIST_ENTRY *e = InterlockedFlushSList(&h); e; e = e->Next) n++; printf(" flush %d depth %d\n", n, QueryDepthSList(&h));
}
int main(void) { stack(); nt = GetModuleHandleA("ntdll.dll"); words(); numbers(); hosts(); zip(); bits(); utf(); crt(); }
