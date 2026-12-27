// shlwapi의 나머지: A판들, 사용자와 컴퓨터를 함께 보는 레지스트리, 바이트 흐름, 스레드
#pragma once
#include "com.h"
// from user32.dll
int K MessageBoxExW(u32, const wch *, const wch *, u32, u16);
u32 K RegisterWindowMessageW(const wch *);
u32 K SendMessageTimeoutW(u32, u32, u32, u32, u32, u32, uptr *);
u32 K GetParent(u32);
int K IsChild(u32, u32);
u32 K GetMenuItemID(u32, int);
int K GetMenuItemCount(u32);
int K LoadStringW(u32, u32, wch *, int);
// from advapi32.dll
u32 K RegQueryValueExA(u32, const char *, u32 *, u32 *, void *, u32 *);
u32 K RegEnumValueA(u32, u32, char *, u32 *, u32 *, u32 *, void *, u32 *);
u32 K RegEnumKeyExA(u32, u32, char *, u32 *, void *, void *, void *, void *);
// from kernel32.dll
u32 K CreateThread(void *, u32, void *, void *, u32, u32 *);
u32 K CreateEventW(void *, int, int, const wch *);
int K SetEvent(u32);
u32 K WaitForSingleObject(u32, u32);
u32 K SearchPathW(const wch *, const wch *, const wch *, u32, wch *, wch **);
u32 K GetEnvironmentVariableW(const wch *, wch *, u32);
void *K LocalFree(void *);
u32 K TlsAlloc(void);
void *K TlsGetValue(u32);
int K TlsSetValue(u32, void *);
int K GetDateFormatW(u32, u32, const void *, const wch *, wch *, int);
int K GetTimeFormatW(u32, u32, const void *, const wch *, wch *, int);
int K FileTimeToSystemTime(const void *, void *);
int K FileTimeToLocalFileTime(const void *, void *);
int K FlushFileBuffers(u32);
u32 K SetFilePointer(u32, int, int *, u32);
int K SetEndOfFile(u32);
int K FormatMessageW(u32, const void *, u32, u32, wch *, u32, void *);

// ---- 경로 ----
#define WA(v) wch *w##v = wide(v)
#define FREE1(v) release(w##v)
static void put_back(char *s, const wch *t, int n) { WideCharToMultiByte(0, 0, t, -1, s, n, NULL, NULL); }
static wch *open_w(const char *s) { wch *w = wide(s), *t = alloc(2100); put_text(t, w, 1040); release(w); return t; }
int API PathAddExtensionA(char *p, const char *e) { wch *t = open_w(p); WA(e); int r = PathAddExtensionW(t, e ? we : NULL); if (r) put_back(p, t, 260); release(t); FREE1(e); return r; }
int API PathRenameExtensionA(char *p, const char *e) { wch *t = open_w(p); WA(e); int r = PathRenameExtensionW(t, we); if (r) put_back(p, t, 260); release(t); FREE1(e); return r; }
char *API PathBuildRootA(char *p, int d) { wch t[8]; PathBuildRootW(t, d); if (d >= 0 && d < 26) put_back(p, t, 8); return p; }
int API PathCanonicalizeA(char *d, const char *s) { wch t[600] = {0}; WA(s); int r = PathCanonicalizeW(t, ws); put_back(d, t, 260); FREE1(s); return r; }
int API PathCommonPrefixA(const char *a, const char *b, char *o) { wch t[600] = {0}; WA(a); WA(b); int r = PathCommonPrefixW(wa, wb, t); if (o) put_back(o, t, 260); FREE1(a); FREE1(b); return r; }
int API PathCompactPathA(u32 dc, char *p, u32 dx) { wch *t = open_w(p); int r = PathCompactPathW(dc, t, dx); put_back(p, t, 260); release(t); return r; }
int API PathCompactPathExA(char *d, const char *s, u32 n, u32 f) { wch t[600]; WA(s); int r = PathCompactPathExW(t, ws, n, f); if (r) put_back(d, t, n); FREE1(s); return r; }
char *API PathFindNextComponentA(const char *p) { WA(p); const wch *r = PathFindNextComponentW(wp); int i = r ? r - wp : -1; FREE1(p); return i < 0 ? NULL : (char *)p + i; }
char *API PathGetArgsA(const char *p) { WA(p); const wch *r = PathGetArgsW(wp); int i = r - wp; FREE1(p); return (char *)p + i; }
char *API PathSkipRootA(const char *p) { WA(p); const wch *r = PathSkipRootW(wp); int i = r ? r - wp : -1; FREE1(p); return i < 0 ? NULL : (char *)p + i; }
u32 API PathGetCharTypeA(u8 c) { return PathGetCharTypeW(c); }
int API PathIsLFNFileSpecW(const wch *p) { int n = 0, e = 0, dot = 0; for (; *p; p++) { if (*p == ' ') return 1; if (*p == '.') { if (dot) return 1; dot = 1; } else if (dot) { if (++e > 3) return 1; } else if (++n > 8) return 1; } return 0; }
ASK(int, PathIsDirectoryEmpty) ASK(int, PathIsFileSpec) ASK(int, PathIsLFNFileSpec) ASK(int, PathIsNetworkPath) ASK(int, PathIsUNCServer) ASK(int, PathIsUNCServerShare) ASK2(int, PathIsPrefix) ASK2(int, PathIsSameRoot) ASK2(int, PathIsContentType) ASK(int, PathMakeSystemFolder) ASK(int, PathUnmakeSystemFolder)
int API PathIsSystemFolderA(const char *p, u32 a) { WA(p); int r = PathIsSystemFolderW(wp, a); FREE1(p); return r; }
int API PathMatchSpecExW(const wch *p, const wch *s, u32 f) { if (!(f & 1)) return !PathMatchSpecW(p, s); wch *t = copy_of(s); int hit = 0; for (wch *a = t; *a && !hit;) { wch *e = a; while (*e && *e != ';') e++; wch end = *e; *e = 0; while (*a == ' ' && !(f & 0x10000)) a++; hit = PathMatchSpecW(p, a); a = end ? e + 1 : e; } release(t); return !hit; }
int API PathMatchSpecExA(const char *p, const char *s, u32 f) { WA(p); WA(s); int r = PathMatchSpecExW(wp, ws, f); FREE1(p); FREE1(s); return r; }
#define EDIT(ret, name) ret API name##A(char *p) { wch *t = open_w(p); ret r = (ret)(u32)name##W(t); put_back(p, t, lena(p) + 1); release(t); return r; }
#define EDITV(name) void API name##A(char *p) { wch *t = open_w(p); name##W(t); put_back(p, t, 260); release(t); }
EDIT(int, PathMakePretty) EDIT(int, PathParseIconLocation) EDITV(PathQuoteSpaces) EDITV(PathUnquoteSpaces) EDITV(PathRemoveArgs) EDITV(PathUndecorate)
char *API PathRemoveBackslashA(char *p) { int n = lena(p); if (!n) return p; char *e = p + n - 1; if (*e != '\\') return e; if (!PathIsRootA(p)) *e = 0; return e; }
int API PathRelativePathToA(char *d, const char *f, u32 fa, const char *t, u32 ta) { wch o[600] = {0}; WA(f); WA(t); int r = PathRelativePathToW(o, wf, fa, wt, ta); put_back(d, o, 260); FREE1(f); FREE1(t); return r; }
int API PathSearchAndQualifyA(const char *p, char *o, u32 n) { wch t[600] = {0}; WA(p); int r = PathSearchAndQualifyW(wp, t, 600); put_back(o, t, n); FREE1(p); return r; }
int API PathSetDlgItemPathA(u32 h, int id, const char *p) { WA(p); PathSetDlgItemPathW(h, id, wp); FREE1(p); return 1; }
const wch *API PathFindSuffixArrayW(const wch *p, const wch *const *v, int n) { int l = lenw(p); for (int i = 0; i < n; i++) { int k = lenw(v[i]); if (k <= l && !cmpn(p + l - k, v[i], k, 0)) return v[i]; } return NULL; }
const char *API PathFindSuffixArrayA(const char *p, const char *const *v, int n) { int l = lena(p); for (int i = 0; i < n; i++) { int k = lena(v[i]); if (k <= l && !cmpna((u8 *)p + l - k, (u8 *)v[i], k, 0)) return v[i]; } return NULL; }
int API PathFindOnPathW(wch *p, const wch *const *dirs) { wch t[600]; for (; dirs && *dirs; dirs++) if (PathCombineW(t, *dirs, p) && PathFileExistsW(t)) { put_text(p, t, 260); return 1; } if (!SearchPathW(NULL, p, NULL, 600, t, NULL)) return 0; put_text(p, t, 260); return 1; }
int API PathFindOnPathA(char *p, const char *const *dirs) { wch *t = open_w(p), *d[17]; int n = 0; while (dirs && dirs[n] && n < 16) d[n] = wide(dirs[n]), n++; d[n] = NULL; int r = PathFindOnPathW(t, (const wch **)d); if (r) put_back(p, t, 260); release(t); while (n) release(d[--n]); return r; }
int API PathUnExpandEnvStringsW(const wch *p, wch *o, u32 n) { // 긴 폴더 이름을 %이름%으로 되돌린다
  static const wch *const V[] = {L"ALLUSERSPROFILE", L"APPDATA", L"ProgramFiles", L"SystemRoot", L"USERPROFILE", L"SystemDrive"}; wch v[300]; int best = -1, len = 0; for (int i = 0; i < 6; i++) { int k = GetEnvironmentVariableW(V[i], v, 300); if (k > len && k < 300 && !cmpn(p, v, k, 1) && (!p[k] || p[k] == '\\')) best = i, len = k; }
  if (best < 0 || lenw(V[best]) + 3 + lenw(p + len) > n) return 0; say(o, n, L"%%%s%%%s", V[best], p + len); return 1;
}
int API PathUnExpandEnvStringsA(const char *p, char *o, u32 n) { wch t[600]; WA(p); int r = PathUnExpandEnvStringsW(wp, t, 600); if (r) put_back(o, t, n); FREE1(p); return r; }

// ---- 글자 ----
int API ChrCmpIA(u16 a, u16 b) { return low(a) != low(b); }
int API IsCharSpaceA(char c) { return c == ' ' || c >= 9 && c <= 13; }
int API IsCharSpaceW(wch c) { return c == ' ' || c >= 9 && c <= 13 || c == 0xa0; }
int API IntlStrEqWorkerA(int cs, const char *a, const char *b, int n) { return !cmpna((u8 *)a, (u8 *)b, n, !cs); }
int API StrIsIntlEqualA(int cs, const char *a, const char *b, int n) { return !cmpna((u8 *)a, (u8 *)b, n, !cs); }
int API StrCmpNCA(const char *a, const char *b, int n) { return cmpna((u8 *)a, (u8 *)b, n, 0); }
int API StrCmpNCW(const wch *a, const wch *b, int n) { return cmpn(a, b, n, 0); }
int API StrCmpNICA(const char *a, const char *b, int n) { return cmpna((u8 *)a, (u8 *)b, n, 1); }
char *API StrCatBuffA(char *d, const char *s, int n) { int k = lena(d); while (k < n - 1 && *s) d[k++] = *s++; if (n > 0) d[k < n ? k : n - 1] = 0; return d; }
char *API StrNCatA(char *d, const char *s, int n) { char *r = d; d += lena(d); while (n-- > 1 && *s) *d++ = *s++; *d = 0; return r; }
wch *API StrChrNW(const wch *s, wch c, u32 n) { for (; n && *s; s++, n--) if (*s == c) return (wch *)s; return NULL; }
wch *API StrChrNIW(const wch *s, wch c, u32 n) { for (; n && *s; s++, n--) if (low(*s) == low(c)) return (wch *)s; return NULL; }
wch *API StrStrNW(const wch *s, const wch *f, u32 n) { int k = lenw(f); for (; n >= (u32)k && *s; s++, n--) if (!cmpn(s, f, k, 0)) return (wch *)s; return NULL; }
wch *API StrStrNIW(const wch *s, const wch *f, u32 n) { int k = lenw(f); for (; n >= (u32)k && *s; s++, n--) if (!cmpn(s, f, k, 1)) return (wch *)s; return NULL; }
wch *API StrRChrIW(const wch *s, const wch *e, wch c) { wch *r = NULL; if (!e) e = s + lenw(s); for (; s < e && *s; s++) if (low(*s) == low(c)) r = (wch *)s; return r; }
char *API StrRChrIA(const char *s, const char *e, u16 c) { char *r = NULL; if (!e) e = s + lena(s); for (; s < e && *s; s++) if (low((u8)*s) == low(c & 255)) r = (char *)s; return r; }
wch *API StrRStrIW(const wch *s, const wch *e, const wch *f) { int k = lenw(f); wch *r = NULL; if (!e) e = s + lenw(s); if (k) for (; s < e && *s; s++) if (!cmpn(s, f, k, 1)) r = (wch *)s; return r; }
char *API StrRStrIA(const char *s, const char *e, const char *f) { int k = lena(f); char *r = NULL; if (!e) e = s + lena(s); if (k) for (; s < e && *s; s++) if (!cmpna((u8 *)s, (u8 *)f, k, 1)) r = (char *)s; return r; }
static int has(const char *v, char c, int fold) { for (; *v; v++) if (fold ? low((u8)*v) == low((u8)c) : *v == c) return 1; return 0; }
char *API StrPBrkA(const char *s, const char *v) { for (; *s; s++) if (has(v, *s, 0)) return (char *)s; return NULL; }
int API StrSpnA(const char *s, const char *v) { int n = 0; while (s[n] && has(v, s[n], 0)) n++; return n; }
int API StrCSpnA(const char *s, const char *v) { int n = 0; while (s[n] && !has(v, s[n], 0)) n++; return n; }
int API StrCSpnIA(const char *s, const char *v) { int n = 0; while (s[n] && !has(v, s[n], 1)) n++; return n; }
int API StrCSpnIW(const wch *s, const wch *v) { int n = 0; while (s[n] && !StrChrIW(v, s[n])) n++; return n; }
int API StrToInt64ExA(const char *s, u32 f, i64 *o) { WA(s); int r = StrToInt64ExW(ws, f, o); FREE1(s); return r; }
char *API StrFormatKBSizeA(i64 v, char *d, u32 n) { wch t[64]; if (!StrFormatKBSizeW(v, t, 64)) return NULL; put_back(d, t, n); return d; }
int API StrFromTimeIntervalA(char *d, u32 n, u32 ms, int k) { wch t[128]; int r = StrFromTimeIntervalW(t, 128, ms, k); if (d && n) put_back(d, t, n); return r; }
u32 API SHStrDupA(const char *s, wch **o) { if (!s) { *o = NULL; return 0x80070057; } WA(s); u32 r = SHStrDupW(ws, o); FREE1(s); return r; }
int API SHAnsiToAnsi(const char *s, char *d, int n) { int i = 0; for (; i < n - 1 && s[i]; i++) d[i] = s[i]; d[i] = 0; return s[i] ? 0 : i + 1; }
int API SHUnicodeToUnicode(const wch *s, wch *d, int n) { int i = 0; for (; i < n - 1 && s[i]; i++) d[i] = s[i]; d[i] = 0; return s[i] ? 0 : i + 1; }
wch API SHStripMneumonicW(wch *s) { wch key = *s, *d = s; for (; *s; s++) { if (*s == '&' && s[1]) { s++; if (*s != '&') key = *s; } *d++ = *s; } *d = 0; return key; }
char API SHStripMneumonicA(char *s) { char key = *s, *d = s; for (; *s; s++) { if (*s == '&' && s[1]) { s++; if (*s != '&') key = *s; } *d++ = *s; } *d = 0; return key; }
u32 API StrRetToBSTR(StrRet *r, const u8 *item, wch **o) { wch t[300]; u32 e = StrRetToBufW(r, item, t, 300); wch *(STD *mk)(const wch *) = (void *)GetProcAddress(LoadLibraryW(L"oleaut32.dll"), "SysAllocString"); *o = mk ? mk(t) : NULL; return e; }
int API SHFormatDateTimeW(const void *ft, u32 *f, wch *o, u32 n) { u8 l[8], st[16]; u32 fl = f ? *f : 0x300; FileTimeToLocalFileTime(ft, l); FileTimeToSystemTime(l, st); int k = 0; if (fl & 6) k = GetDateFormatW(0x400, fl & 4 ? 2 : 1, st, NULL, o, n); if (fl & 0x300) { if (k && (u32)k + 1 < n) o[k - 1] = ' ', o[k] = 0; k += GetTimeFormatW(0x400, fl & 0x200 ? 0 : 2, st, NULL, o + k, n - k); } return k; }
int API SHFormatDateTimeA(const void *ft, u32 *f, char *o, u32 n) { wch t[128]; int k = SHFormatDateTimeW(ft, f, t, 128); put_back(o, t, n); return k; }

// ---- 레지스트리 ----
u32 API SHDeleteValueA(u32 r, const char *k, const char *v) { WA(k); WA(v); u32 e = SHDeleteValueW(r, wk, wv); FREE1(k); FREE1(v); return e; }
u32 API SHDeleteOrphanKeyW(u32 r, const wch *k) { uptr h; u32 a = 1, b = 1, e = RegOpenKeyExW(r, k, 0, 0x20019, &h); if (e) return e; SHQueryInfoKeyW(h, &a, NULL, &b, NULL); RegCloseKey(h); return a || b ? 145 : RegDeleteKeyW(r, k); }
u32 API SHDeleteOrphanKeyA(u32 r, const char *k) { WA(k); u32 e = SHDeleteOrphanKeyW(r, wk); FREE1(k); return e; }
u32 API SHDeleteEmptyKeyA(u32 r, const char *k) { WA(k); u32 e = SHDeleteEmptyKeyW(r, wk); FREE1(k); return e; }
u32 API SHCopyKeyA(u32 s, const char *k, u32 d, u32 r) { WA(k); u32 e = SHCopyKeyW(s, wk, d, r); FREE1(k); return e; }
u32 API SHEnumKeyExA(u32 h, u32 i, char *n, u32 *c) { return RegEnumKeyExA(h, i, n, c, NULL, NULL, NULL, NULL); }
u32 API SHEnumValueA(u32 h, u32 i, char *n, u32 *c, u32 *t, void *d, u32 *k) { return RegEnumValueA(h, i, n, c, NULL, t, d, k); }
u32 API SHQueryValueExA(u32 h, const char *v, u32 *x, u32 *t, void *d, u32 *n) { return RegQueryValueExA(h, v, x, t, d, n); }
u32 API SHQueryInfoKeyA(u32 h, u32 *a, u32 *b, u32 *c, u32 *d) { return SHQueryInfoKeyW(h, a, b, c, d); }
u32 API SHRegDuplicateHKey(u32 h) { uptr r = 0; return RegOpenKeyExW(h, NULL, 0, 0x2000000, &r) ? 0 : r; }
u32 API SHRegGetValueA(u32 h, const char *k, const char *v, u32 f, u32 *t, void *d, u32 *n) { return SHGetValueA(h, k, v, t, d, n); }
u32 API SHRegGetPathW(u32 h, const wch *k, const wch *v, wch *p, u32 f) { u32 t, n = 520; wch b[262] = {0}; u32 e = SHGetValueW(h, k, v, &t, b, &n); if (e) return e; if (t == 2) ExpandEnvironmentStringsW(b, p, 260); else put_text(p, b, 260); return 0; }
u32 API SHRegGetPathA(u32 h, const char *k, const char *v, char *p, u32 f) { wch t[262]; WA(k); WA(v); u32 e = SHRegGetPathW(h, wk, wv, t, f); if (!e) put_back(p, t, 260); FREE1(k); FREE1(v); return e; }
u32 API SHRegSetPathW(u32 h, const wch *k, const wch *v, const wch *p, u32 f) { wch t[262]; int un = PathUnExpandEnvStringsW(p, t, 260); return SHSetValueW(h, k, v, un ? 2 : 1, un ? t : p, 2 * lenw(un ? t : p) + 2); }
u32 API SHRegSetPathA(u32 h, const char *k, const char *v, const char *p, u32 f) { WA(k); WA(v); WA(p); u32 e = SHRegSetPathW(h, wk, wv, wp, f); FREE1(k); FREE1(v); FREE1(p); return e; }
u32 API SHRegGetIntW(u32 h, const wch *v, int def) { wch b[64]; u32 t, n = 126; if (RegQueryValueExW(h, v, NULL, &t, b, &n)) return def; if (t == 4) return *(u32 *)b; b[63] = 0; return StrToIntW(b); }
// 사용자 것을 먼저, 없으면 컴퓨터 것을 보는 열쇠(HUSKEY)
typedef struct { uptr user, machine; } Both;
u32 API SHRegOpenUSKeyW(const wch *p, u32 sam, Both *rel, Both **o, int hk) { Both *b = alloc(sizeof *b); if (!hk) RegOpenKeyExW(rel ? rel->user : 0x80000001, p, 0, sam, &b->user); u32 e = RegOpenKeyExW(rel ? rel->machine : 0x80000002, p, 0, sam, &b->machine); if (!b->user && !b->machine) { release(b); *o = NULL; return e; } *o = b; return 0; }
u32 API SHRegCreateUSKeyW(const wch *p, u32 sam, Both *rel, Both **o, u32 f) { Both *b = alloc(sizeof *b); u32 e = 0; if (f & 1) e = RegCreateKeyExW(rel ? rel->user : 0x80000001, p, 0, NULL, 0, sam, NULL, &b->user, NULL); if (f & 4) e = RegCreateKeyExW(rel ? rel->machine : 0x80000002, p, 0, NULL, 0, sam, NULL, &b->machine, NULL); if (e) { release(b); b = NULL; } *o = b; return e; }
u32 API SHRegCloseUSKey(Both *b) { if (!b) return 87; if (b->user) RegCloseKey(b->user); if (b->machine) RegCloseKey(b->machine); release(b); return 0; }
u32 API SHRegQueryUSValueW(Both *b, const wch *v, u32 *t, void *d, u32 *n, int hk, void *def, u32 nd) { u32 e = 2, cap = n ? *n : 0; if (b && b->user && !hk) e = RegQueryValueExW(b->user, v, NULL, t, d, n); if (e && b && b->machine) { if (n) *n = cap; e = RegQueryValueExW(b->machine, v, NULL, t, d, n); } if (e && def && d && nd <= cap) { memcpy(d, def, nd); *n = nd; e = 0; } return e; }
u32 API SHRegQueryUSValueA(Both *b, const char *v, u32 *t, void *d, u32 *n, int hk, void *def, u32 nd) { u32 e = 2, cap = n ? *n : 0; if (b && b->user && !hk) e = RegQueryValueExA(b->user, v, NULL, t, d, n); if (e && b && b->machine) { if (n) *n = cap; e = RegQueryValueExA(b->machine, v, NULL, t, d, n); } if (e && def && d && nd <= cap) { memcpy(d, def, nd); *n = nd; e = 0; } return e; }
u32 API SHRegGetUSValueW(const wch *k, const wch *v, u32 *t, void *d, u32 *n, int hk, void *def, u32 nd) { Both *b; SHRegOpenUSKeyW(k, 0x20019, NULL, &b, hk); u32 e = SHRegQueryUSValueW(b, v, t, d, n, hk, def, nd); if (b) SHRegCloseUSKey(b); return e; }
u32 API SHRegGetUSValueA(const char *k, const char *v, u32 *t, void *d, u32 *n, int hk, void *def, u32 nd) { Both *b; WA(k); SHRegOpenUSKeyW(wk, 0x20019, NULL, &b, hk); FREE1(k); u32 e = SHRegQueryUSValueA(b, v, t, d, n, hk, def, nd); if (b) SHRegCloseUSKey(b); return e; }
int API SHRegGetBoolUSValueW(const wch *k, const wch *v, int hk, int def) { u32 t = 0, n = 20; wch b[12] = {0}; if (SHRegGetUSValueW(k, v, &t, b, &n, hk, NULL, 0)) return def; if (t == 1) { if (!StrCmpIW(b, L"YES") || !StrCmpIW(b, L"TRUE")) return 1; if (!StrCmpIW(b, L"NO") || !StrCmpIW(b, L"FALSE")) return 0; return def; } return *(u32 *)b != 0; }
int API SHRegGetBoolUSValueA(const char *k, const char *v, int hk, int def) { WA(k); WA(v); int r = SHRegGetBoolUSValueW(wk, wv, hk, def); FREE1(k); FREE1(v); return r; }
u32 API SHRegWriteUSValueW(Both *b, const wch *v, u32 t, const void *d, u32 n, u32 f) { u32 e = 0, k; if (!b) return 87; if (b->user && f & 3 && (f & 2 || RegQueryValueExW(b->user, v, NULL, NULL, NULL, NULL))) e = RegSetValueExW(b->user, v, 0, t, d, n); if (b->machine && f & 12 && (f & 8 || RegQueryValueExW(b->machine, v, NULL, NULL, NULL, NULL))) e = RegSetValueExW(b->machine, v, 0, t, d, n); return e; }
u32 API SHRegWriteUSValueA(Both *b, const char *v, u32 t, const void *d, u32 n, u32 f) { u32 e = 0; if (!b) return 87; if (b->user && f & 3 && (f & 2 || RegQueryValueExA(b->user, v, NULL, NULL, NULL, NULL))) e = RegSetValueExA(b->user, v, 0, t, d, n); if (b->machine && f & 12 && (f & 8 || RegQueryValueExA(b->machine, v, NULL, NULL, NULL, NULL))) e = RegSetValueExA(b->machine, v, 0, t, d, n); return e; }
u32 API SHRegSetUSValueW(const wch *k, const wch *v, u32 t, const void *d, u32 n, u32 f) { Both *b; if (!f) f = 6; u32 e = SHRegCreateUSKeyW(k, 0xf003f, NULL, &b, (f & 3 ? 1 : 0) | (f & 12 ? 4 : 0)); if (e) return e; e = SHRegWriteUSValueW(b, v, t, d, n, f); SHRegCloseUSKey(b); return e; }
u32 API SHRegSetUSValueA(const char *k, const char *v, u32 t, const void *d, u32 n, u32 f) { Both *b; if (!f) f = 6; WA(k); u32 e = SHRegCreateUSKeyW(wk, 0xf003f, NULL, &b, (f & 3 ? 1 : 0) | (f & 12 ? 4 : 0)); FREE1(k); if (e) return e; e = SHRegWriteUSValueA(b, v, t, d, n, f); SHRegCloseUSKey(b); return e; }
static u32 one_of(Both *b, u32 f) { return !b ? 0 : f == 1 ? b->user : f == 2 ? b->machine : b->user ? b->user : b->machine; } // 0 있는 것, 1 사용자, 2 컴퓨터
u32 API SHRegDeleteUSValueW(Both *b, const wch *v, u32 f) { u32 e = 2; if (b && b->user && f & 3) e = RegDeleteValueW(b->user, v); if (b && b->machine && f & 12) e = RegDeleteValueW(b->machine, v); return e; }
u32 API SHRegDeleteUSValueA(Both *b, const char *v, u32 f) { WA(v); u32 e = SHRegDeleteUSValueW(b, wv, f); FREE1(v); return e; }
u32 API SHRegDeleteEmptyUSKeyW(Both *b, const wch *k, u32 f) { u32 e = 2; if (b && b->user && f & 3) e = SHDeleteEmptyKeyW(b->user, k); if (b && b->machine && f & 12) e = SHDeleteEmptyKeyW(b->machine, k); return e; }
u32 API SHRegDeleteEmptyUSKeyA(Both *b, const char *k, u32 f) { WA(k); u32 e = SHRegDeleteEmptyUSKeyW(b, wk, f); FREE1(k); return e; }
u32 API SHRegEnumUSKeyW(Both *b, u32 i, wch *n, u32 *c, u32 f) { return SHEnumKeyExW(one_of(b, f), i, n, c); }
u32 API SHRegEnumUSKeyA(Both *b, u32 i, char *n, u32 *c, u32 f) { return SHEnumKeyExA(one_of(b, f), i, n, c); }
u32 API SHRegEnumUSValueW(Both *b, u32 i, wch *n, u32 *c, u32 *t, void *d, u32 *k, u32 f) { return SHEnumValueW(one_of(b, f), i, n, c, t, d, k); }
u32 API SHRegEnumUSValueA(Both *b, u32 i, char *n, u32 *c, u32 *t, void *d, u32 *k, u32 f) { return SHEnumValueA(one_of(b, f), i, n, c, t, d, k); }
u32 API SHRegQueryInfoUSKeyW(Both *b, u32 *a, u32 *c, u32 *d, u32 *e, u32 f) { return SHQueryInfoKeyW(one_of(b, f), a, c, d, e); }
u32 API SHRegQueryInfoUSKeyA(Both *b, u32 *a, u32 *c, u32 *d, u32 *e, u32 f) { return SHQueryInfoKeyW(one_of(b, f), a, c, d, e); }
u32 API SHRegOpenUSKeyA(const char *p, u32 sam, Both *rel, Both **o, int hk) { WA(p); u32 e = SHRegOpenUSKeyW(wp, sam, rel, o, hk); FREE1(p); return e; }
u32 API SHRegCreateUSKeyA(const char *p, u32 sam, Both *rel, Both **o, u32 f) { WA(p); u32 e = SHRegCreateUSKeyW(wp, sam, rel, o, f); FREE1(p); return e; }

// ---- 파일 종류에 이어진 프로그램 ----
/** 1 명령, 2 실행 파일, 3 문서 종류 이름, 4 프로그램 이름, 13 내용의 종류 */
u32 API AssocQueryStringW(u32 f, int s, const wch *a, const wch *x, wch *o, u32 *n) {
  if (!n || !a) return 0x80070057; wch id[260], key[600], v[600] = {0}; u32 z = 520; const u32 none = 0x80070483, CR = 0x80000000; put_text(id, a, 260);
  if (*a == '.') { if (s == 13) { if (SHGetValueW(CR, a, L"Content Type", NULL, v, &z)) return none; goto out; } if (SHGetValueW(CR, a, NULL, NULL, id, &z) || !*id) return none; }
  if (s == 3) { z = 1190; if (SHGetValueW(CR, id, NULL, NULL, v, &z)) return none; }
  else if (s == 1 || s == 2 || s == 4) { say(key, 600, L"%s\\shell\\%s\\command", id, x ? x : L"open"); z = 1190; if (SHGetValueW(CR, key, NULL, NULL, v, &z)) return none; if (s != 1) { PathRemoveArgsW(v); PathUnquoteSpacesW(v); if (s == 4) { put_text(key, PathFindFileNameW(v), 600); put_text(v, key, 600); } } } else return none;
out:; u32 k = lenw(v) + 1; if (!o) { *n = k; return 1; } if (k > *n) { *n = k; if (!(f & 0x20)) return 0x80004003; put_text(o, v, *n); return 0x80004003; } put_text(o, v, *n); *n = k; return 0;
}
u32 API AssocQueryStringA(u32 f, int s, const char *a, const char *x, char *o, u32 *n) { wch t[700]; u32 k = 700; WA(a); wch *wx = x ? wide(x) : NULL; u32 e = AssocQueryStringW(f, s, wa, wx, t, &k); FREE1(a); release(wx); if (e) return e; if (!o || k > *n) { int no = !o; *n = k; return no ? 1 : 0x80004003; } put_back(o, t, *n); *n = k; return 0; }
u32 API AssocQueryStringByKeyW(u32 f, int s, u32 k, const wch *x, wch *o, u32 *n) { return 0x80070483; }
u32 API AssocQueryStringByKeyA(u32 f, int s, u32 k, const char *x, char *o, u32 *n) { return 0x80070483; }
u32 API AssocQueryKeyW(u32 f, int k, const wch *a, const wch *x, uptr *o) { return RegOpenKeyExW(0x80000000, a, 0, 0x20019, o) ? 0x80070002 : 0; }
u32 API AssocQueryKeyA(u32 f, int k, const char *a, const char *x, uptr *o) { WA(a); u32 e = AssocQueryKeyW(f, k, wa, NULL, o); FREE1(a); return e; }
u32 API AssocCreate(u32 a, u32 b, u32 c, u32 d, const Guid *iid, void **o) { *o = NULL; return 0x80040154; }
u32 API AssocGetPerceivedType(const wch *e, int *t, u32 *f, wch **s) { static const struct { const wch *e; int t; const wch *n; } P[] = {{L".txt", 1, L"text"}, {L".bmp", 2, L"image"}, {L".png", 2, L"image"}, {L".jpg", 2, L"image"}, {L".gif", 2, L"image"}, {L".wav", 3, L"audio"}, {L".mp3", 3, L"audio"}, {L".avi", 4, L"video"}, {L".zip", 5, L"compressed"}, {L".exe", 8, L"application"}, {L".htm", 1, L"text"}}; for (int i = 0; i < (int)countof(P); i++) if (!StrCmpIW(e, P[i].e)) { *t = P[i].t; if (f) *f = 2; if (s) SHStrDupW(P[i].n, s); return 0; } *t = 0; if (f) *f = 0; if (s) *s = NULL; return 0x80070002; }

// ---- 바이트 흐름 ----
u32 API IStream_Reset(void *s) { stream_seek(s, 0, 0); return 0; }
u32 API IStream_Read(void *s, void *d, u32 n) { u32 got = 0, r = CALL_(s, 3, d, n, &got); return r ? r : got == n ? 0 : FAILED_; }
u32 API IStream_Write(void *s, const void *d, u32 n) { u32 put = 0, r = CALL_(s, 4, d, n, &put); return r ? r : put == n ? 0 : FAILED_; }
u32 API IStream_Size(void *s, u64 *n) { u8 st[80]; memset(st, 0, 80); u32 r = CALL_(s, 12, st, 1); if (!r) *n = *(u64 *)(st + PICK(8, 16)); return r; }
u32 API IStream_Copy(void *a, void *b, u32 n) { u8 *t = alloc(65536); u32 r = 0; while (n && !r) { u32 k = MIN(n, 65536), got = stream_read(a, t, k); if (!got) { r = FAILED_; break; } r = IStream_Write(b, t, got); n -= got; } release(t); return r; }
u32 API IStream_WriteStr(void *s, const wch *p) { u16 n = lenw(p); u32 r = IStream_Write(s, &n, 2); return r ? r : IStream_Write(s, p, 2 * n); }
u32 API IStream_ReadStr(void *s, wch **o) { u16 n; *o = NULL; u32 r = IStream_Read(s, &n, 2); if (r) return r; wch *t = alloc(2 * n + 2); if (!(r = IStream_Read(s, t, 2 * n))) r = SHStrDupW(t, o); release(t); return r; }
typedef struct { Obj o; u32 h; int owns; } FileStream;
static u32 STD fs_qi(Obj *o, const Guid *g, void **out) { if (g->a == 0 || g->a == 0xc || g->a == 0x0c733a30) { o->refs++; *out = o; return 0; } *out = NULL; return NO_FACE; }
static u32 STD fs_release(FileStream *s) { if (--s->o.refs) return s->o.refs; CloseHandle(s->h); release(s); return 0; }
static u32 STD fs_read(FileStream *s, void *d, u32 n, u32 *got) { u32 k = 0; int ok = ReadFile(s->h, d, n, &k, NULL); if (got) *got = k; return ok ? k == n ? 0 : 1 : FAILED_; }
static u32 STD fs_write(FileStream *s, const void *d, u32 n, u32 *put) { u32 k = 0; int ok = WriteFile(s->h, d, n, &k, NULL); if (put) *put = k; return ok ? 0 : 0x80030005; }
static u32 STD fs_seek(FileStream *s, i64 to, u32 from, u64 *at) { u32 lo = (u32)to; int hi = to >> 32; u32 r = SetFilePointer(s->h, lo, &hi, from); if (at) *at = (u64)(u32)hi << 32 | r; return 0; }
static u32 STD fs_size(FileStream *s, u64 lo) { int z = 0; u32 was = SetFilePointer(s->h, 0, &z, 1); SetFilePointer(s->h, lo, NULL, 0); SetEndOfFile(s->h); SetFilePointer(s->h, was, NULL, 0); return 0; }
static u32 STD fs_copy(FileStream *s, void *to, u64 lo, u64 *r, u64 *w) { u8 *b = alloc(65536); u64 n = 0; u32 k; while (n < lo && !fs_read(s, b, (u32)MIN(lo - n, 65536), &k) | k) { if (!k) break; IStream_Write(to, b, k); n += k; } release(b); if (r) *r = n; if (w) *w = n; return 0; }
static u32 STD fs_commit(FileStream *s, u32 f) { FlushFileBuffers(s->h); return 0; }
static u32 STD fs_revert(FileStream *s) { return NOT_IMPL; }
static u32 STD fs_lock(FileStream *s, u64 a, u64 n, u32 e) { return NOT_IMPL; }
static u32 STD fs_stat(FileStream *s, u32 *st, u32 f) { memset(st, 0, PICK(72, 80)); st[PICK(1, 2)] = 2; st[PICK(2, 4)] = GetFileSize(s->h, NULL); return 0; }
static u32 STD fs_clone(FileStream *s, void **o) { *o = NULL; return NOT_IMPL; }
static void *FS[] = {fs_qi, com_add, fs_release, fs_read, fs_write, fs_seek, fs_size, fs_copy, fs_commit, fs_revert, fs_lock, fs_lock, fs_stat, fs_clone};
u32 API SHCreateStreamOnFileEx(const wch *p, u32 mode, u32 attr, int make, void *tmpl, void **o) {
  u32 acc = mode & 3, share = mode >> 4 & 7, how; *o = NULL; if (tmpl) return BAD_ARG;
  if ((mode >> 12 & 1) || mode & 0x1000) how = 2; else how = make ? 1 : 3;
  u32 h = CreateFileW(p, acc == 0 ? 0x80000000 : acc == 1 ? 0x40000000 : 0xC0000000, share == 1 ? 0 : share == 2 ? 1 : share == 3 ? 2 : 3, NULL, how, attr ? attr : 0x80, 0); if (h == ~0u) return 0x80070000 | GetLastError();
  FileStream *s = alloc(sizeof *s); s->o.vt = FS; s->o.refs = 1; s->h = h; *o = s; return 0;
}
u32 API SHCreateStreamOnFileW(const wch *p, u32 mode, void **o) { return mode & 0x4fff8f8c & ~0xf0 ? BAD_ARG : SHCreateStreamOnFileEx(p, mode, 0, 0, NULL, o); }
u32 API SHCreateStreamOnFileA(const char *p, u32 mode, void **o) { WA(p); u32 r = SHCreateStreamOnFileW(wp, mode, o); FREE1(p); return r; }
u32 API SHCreateStreamWrapper(void *a, void *b, u32 c, void **o) { *o = NULL; return NOT_IMPL; }
void *API SHOpenRegStream2W(u32 h, const wch *k, const wch *v, u32 mode) { u32 n = 0; u8 *b = NULL; if (!(mode & 0x1000) && !SHGetValueW(h, k, v, NULL, NULL, &n) && n) { b = alloc(n); SHGetValueW(h, k, v, NULL, b, &n); } else n = 0; void *s = SHCreateMemStream(b, n); release(b); return s; }
void *API SHOpenRegStreamW(u32 h, const wch *k, const wch *v, u32 m) { return SHOpenRegStream2W(h, k, v, m); }
void *API SHOpenRegStream2A(u32 h, const char *k, const char *v, u32 m) { WA(k); WA(v); void *s = SHOpenRegStream2W(h, wk, wv, m); FREE1(k); FREE1(v); return s; }
void *API SHOpenRegStreamA(u32 h, const char *k, const char *v, u32 m) { return SHOpenRegStream2A(h, k, v, m); }

// ---- 물건(COM) 도우미 ----
void API IUnknown_AtomicRelease(void **p) { void *o = *p; *p = NULL; com_drop(o); }
void API IUnknown_Set(void **d, void *s) { if (s) CALL_(s, 1); IUnknown_AtomicRelease(d); *d = s; }
static const Guid SITE = {0xfc4801a3, 0x2ba9, 0x11cf, {0xa2, 0x29, 0, 0xaa, 0, 0x3d, 0x73, 0x52}}, SERVICES_ = {0x6d5140c1, 0x7436, 0x11ce, {0x80, 0x34, 0, 0xaa, 0, 0x60, 0x09, 0xfa}}, OLEWIN = OLE_GUID(0x114);
u32 API IUnknown_SetSite(void *o, void *site) { void *s; if (!o) return FAILED_; u32 r = CALL_(o, 0, &SITE, &s); if (r) return r; r = CALL_(s, 3, site); com_drop(s); return r; }
u32 API IUnknown_GetSite(void *o, const Guid *g, void **out) { void *s; *out = NULL; if (!o) return FAILED_; u32 r = CALL_(o, 0, &SITE, &s); if (r) return r; r = CALL_(s, 4, g, out); com_drop(s); return r; }
u32 API IUnknown_GetWindow(void *o, uptr *h) { void *s; *h = 0; if (!o) return FAILED_; u32 r = CALL_(o, 0, &OLEWIN, &s); if (r) return r; r = CALL_(s, 3, h); com_drop(s); return r; }
u32 API IUnknown_QueryService(void *o, const Guid *sid, const Guid *iid, void **out) { void *s; *out = NULL; if (!o) return FAILED_; u32 r = CALL_(o, 0, &SERVICES_, &s); if (r) return r; r = CALL_(s, 3, sid, iid, out); com_drop(s); return r; }
u32 API ConnectToConnectionPoint(void *a, const Guid *g, int on, void *c, u32 *cookie, void **cp) { return FAILED_; }
u32 API SHPropertyBag_ReadStrAlloc(void *b, const wch *n, wch **o) { *o = NULL; return FAILED_; }
u32 API SHPropertyBag_WriteBSTR(void *b, const wch *n, const wch *v) { return FAILED_; }
u32 API SHGetViewStatePropertyBag(void *id, const wch *n, u32 f, const Guid *g, void **o) { *o = NULL; return 0x80070490; }
u32 API IStream_ReadPidl(void *s, void **o) { u32 n; *o = NULL; u32 r = IStream_Read(s, &n, 4); if (r || n < 2 || n > 65536) return r ? r : FAILED_; void *(STD *mk)(u32) = (void *)GetProcAddress(LoadLibraryW(L"ole32.dll"), "CoTaskMemAlloc"); if (!mk) return NO_MEMORY; *o = mk(n); return IStream_Read(s, *o, n); }
u32 API IStream_WritePidl(void *s, const u8 *p) { u32 n = 2; for (const u8 *q = p; *(u16 *)q; q += *(u16 *)q) n += *(u16 *)q; u32 r = IStream_Write(s, &n, 4); return r ? r : IStream_Write(s, p, n); }
u32 API SHSkipJunction(void *b, const Guid *g) { return 0; }

// ---- 스레드, 나눠 쓰는 메모리, 알림창 ----
typedef struct { u32 (STD *f)(void *); void *arg; u32 (STD *first)(void *); u32 ready; int com; } Go;
static u32 STD thread_go(Go *g) {
  Go me = *g; u32 (STD *init)(void *, u32) = NULL; void (STD *done)(void) = NULL; if (me.com) { u32 m = LoadLibraryW(L"ole32.dll"); init = (void *)GetProcAddress(m, "CoInitializeEx"); done = (void *)GetProcAddress(m, "CoUninitialize"); if (init) init(NULL, 2); }
  if (me.first) me.first(me.arg); if (me.ready) SetEvent(me.ready); release(g); u32 r = me.f ? me.f(me.arg) : 0; if (done) done(); return r;
}
int API SHCreateThreadWithHandle(void *f, void *p, u32 fl, void *cb, uptr *h) {
  Go *g = alloc(sizeof *g); u32 id, ready = cb ? CreateEventW(NULL, 1, 0, NULL) : 0; *g = (Go){f, p, cb, ready, fl & 8 ? 1 : 0}; u32 t = CreateThread(NULL, 0, thread_go, g, 0, &id); if (h) *h = t;
  if (!t) { release(g); if (fl & 1 && f) { ((u32 (STD *)(void *))f)(p); return 1; } return 0; } if (ready) { WaitForSingleObject(ready, ~0u); CloseHandle(ready); } if (!h) CloseHandle(t); return 1;
}
int API SHCreateThread(void *f, void *p, u32 fl, void *cb) { return SHCreateThreadWithHandle(f, p, fl, cb, NULL); }
static u32 ref_slot(void) { static u32 s = ~0u; if (s == ~0u) s = TlsAlloc(); return s; }
u32 API SHSetThreadRef(void *o) { TlsSetValue(ref_slot(), o); return 0; }
u32 API SHGetThreadRef(void **o) { *o = TlsGetValue(ref_slot()); if (!*o) return NO_FACE; CALL_(*o, 1); return 0; }
u32 API SHReleaseThreadRef(void) { return 0; }
typedef struct { Obj o; int *n; } Count;
static u32 STD ct_qi(Obj *o, const Guid *g, void **out) { if (g->a == 0) { o->refs++; *out = o; return 0; } *out = NULL; return NO_FACE; }
static u32 STD ct_add(Count *c) { return ++*c->n; }
static u32 STD ct_drop(Count *c) { int n = --*c->n; if (!n) release(c); return n; }
u32 API SHCreateThreadRef(int *n, void **o) { static void *vt[] = {ct_qi, ct_add, ct_drop}; Count *c = alloc(sizeof *c); c->o.vt = vt; c->n = n; *n = 1; *o = c; return 0; }
void *API SHAllocShared(const void *p, u32 n, u32 pid) { void *h = GlobalAlloc(0x42, n); if (h && p) { memcpy(GlobalLock(h), p, n); GlobalUnlock(h); } return h; }
int API SHFreeShared(void *h, u32 pid) { return !GlobalFree(h); }
int API SHMessageBoxCheckW(u32 h, const wch *t, const wch *c, u32 f, int def, const wch *v) { static const wch K_[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\DontShowMeThisDialogAgain"; if (!SHRegGetBoolUSValueW(K_, v, 0, 1)) return def; return MessageBoxExW(h, t, c, f, 0); }
int API SHMessageBoxCheckA(u32 h, const char *t, const char *c, u32 f, int def, const char *v) { WA(t); WA(c); WA(v); int r = SHMessageBoxCheckW(h, wt, wc, f, def, wv); FREE1(t); FREE1(c); FREE1(v); return r; }
/** 글(또는 자원 번호)에 %1, %2를 채워 알림창을 띄운다. 인자 수가 정해지지 않은 함수라 부른 쪽이 스택을 치운다 */
int __declspec(dllexport) ShellMessageBoxW(u32 inst, u32 h, const wch *t, const wch *c, u32 f, ...) { wch a[1024], b[256], o[2048] = {0}; if (!((u32)t >> 16)) LoadStringW(inst, (u32)t, a, 1024), t = a; if (c && !((u32)c >> 16)) LoadStringW(inst, (u32)c, b, 256), c = b; va_list v; va_start(v, f); FormatMessageW(0x400, t, 0, 0, o, 2048, &v); va_end(v); return MessageBoxExW(h, o, c, f, 0); }
int __declspec(dllexport) ShellMessageBoxA(u32 inst, u32 h, const char *t, const char *c, u32 f, ...) { wch a[1024], b[256]; if (!((u32)t >> 16)) LoadStringW(inst, (u32)t, a, 1024); else { WA(t); put_text(a, wt, 1024); FREE1(t); } if (!((u32)c >> 16)) { if (!c || !LoadStringW(inst, (u32)c, b, 256)) *b = 0; } else { WA(c); put_text(b, wc, 256); FREE1(c); } return MessageBoxExW(h, a, b, f, 0); }
u32 API SHSendMessageBroadcastW(u32 m, u32 w, u32 l) { uptr r = 0; SendMessageTimeoutW(0xffff, m, w, l, 2, 2000, &r); return r; }
u32 API SHSendMessageBroadcastA(u32 m, u32 w, u32 l) { return SHSendMessageBroadcastW(m, w, l); }
int API SHIsChildOrSelf(u32 p, u32 c) { return !(p == c || IsChild(p, c)); }
int API GetMenuPosFromID(u32 m, u32 id) { for (int i = GetMenuItemCount(m) - 1; i >= 0; i--) if (GetMenuItemID(m, i) == id) return i; return -1; }
u32 API GetAcceptLanguagesW(wch *d, u32 *n) { if (!d || !n || !*n) return FAILED_; if (*n < 6) return FAILED_; put_text(d, L"en-US", *n); *n = 5; return 0; }
u32 API GetAcceptLanguagesA(char *d, u32 *n) { wch t[16]; if (!d || !n || *n < 6) return FAILED_; u32 k = 16; GetAcceptLanguagesW(t, &k); put_back(d, t, *n); *n = 5; return 0; }
u32 API MLLoadLibraryW(const wch *n, u32 mod, u32 f) { return LoadLibraryW(n); }
u32 API MLLoadLibraryA(const char *n, u32 mod, u32 f) { WA(n); u32 r = LoadLibraryW(wn); FREE1(n); return r; }
int API MLFreeLibrary(u32 h) { return FreeLibrary(h); }
int API IsInternetESCEnabled(void) { return 0; }
int API SHIsLowMemoryMachine(u32 k) { return 0; }
u32 API WhichPlatform(void) { return 2; }
u32 API SHGetInverseCMAP(void *d, u32 n) { return FAILED_; }
u32 API SHCreateShellPalette(u32 dc) { return GetStockObject(15); }
u32 API ColorAdjustLuma(u32 c, int n, int scale) { u16 h, l, s; if (!n) return c; ColorRGBToHLS(c, &h, &l, &s); int v = scale ? n > 0 ? l + (240 - l) * n / 1000 : l * (n + 1000) / 1000 : l + n * 240 / 1000; return ColorHLSToRGB(h, v < 0 ? 0 : v > 240 ? 240 : v, s); }
u32 API SHRunIndirectRegClientCommand(u32 h, const wch *c) { return 0x80070002; }
int API SHRegisterValidateTemplate(const wch *p, int r) { return 0; }
u32 API DelayLoadFailureHook(const char *d, const char *f) { return 0; }
