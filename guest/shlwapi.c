// 경로와 글자를 다루는 작은 함수들
#include "guikern.h"
#include "gui.h"
#include "print.h"
// from advapi32.dll
u32 K RegOpenKeyExW(u32, const wch *, u32, u32, uptr *);
u32 K RegCreateKeyExW(u32, const wch *, u32, void *, u32, u32, void *, uptr *, u32 *);
u32 K RegQueryValueExW(u32, const wch *, u32 *, u32 *, void *, u32 *);
u32 K RegSetValueExW(u32, const wch *, u32, u32, const void *, u32);
u32 K RegSetValueExA(u32, const char *, u32, u32, const void *, u32);
u32 K RegDeleteValueW(u32, const wch *);
u32 K RegDeleteKeyW(u32, const wch *);
u32 K RegEnumKeyExW(u32, u32, wch *, u32 *, void *, void *, void *, void *);
u32 K RegEnumValueW(u32, u32, wch *, u32 *, u32 *, u32 *, void *, u32 *);
u32 K RegQueryInfoKeyW(u32, void *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, u32 *, void *, void *);
u32 K RegCloseKey(u32);
// from kernel32.dll
int K SetFileAttributesW(const wch *, u32);
u32 K GetModuleFileNameW(u32, wch *, u32);
u32 K ExpandEnvironmentStringsW(const wch *, wch *, u32);
void *K LocalAlloc(u32, u32);

static int sl(wch c) { return c == '\\'; }
static int drive(const wch *p) { return (low(p[0]) >= 'a' && low(p[0]) <= 'z') && p[1] == ':'; }
/** A 함수는 W로 바꿔 부르고 결과를 되돌려 적는다. 같은 자리에 고쳐 쓰는 함수들 */
#define INPLACE(ret, name) ret API name##A(char *s) { wch *w = wide(s), t[1024]; put_text(t, w, 1024); release(w); ret r = (ret)name##W(t); WideCharToMultiByte(0, 0, t, -1, s, 1024, NULL, NULL); return r; }
#define ASK(ret, name) ret API name##A(const char *s) { wch *w = wide(s); ret r = name##W(w); release(w); return r; }
#define ASK2(ret, name) ret API name##A(const char *s, const char *t) { wch *w = wide(s), *v = wide(t); ret r = name##W(w, v); release(w); release(v); return r; }

wch *API PathFindFileNameW(const wch *p) { const wch *b = p; for (; *p; p++) if ((*p == '\\' || *p == '/' || *p == ':') && p[1] && p[1] != '\\' && p[1] != '/') b = p + 1; return (wch *)b; }
char *API PathFindFileNameA(const char *p) { const char *b = p; for (; *p; p++) if ((*p == '\\' || *p == '/' || *p == ':') && p[1] && p[1] != '\\' && p[1] != '/') b = p + 1; return (char *)b; }
wch *API PathFindExtensionW(const wch *p) { const wch *d = NULL; for (; *p; p++) if (*p == '\\' || *p == ' ') d = NULL; else if (*p == '.') d = p; return (wch *)(d ? d : p); }
char *API PathFindExtensionA(const char *p) { const char *d = NULL; for (; *p; p++) if (*p == '\\' || *p == ' ') d = NULL; else if (*p == '.') d = p; return (char *)(d ? d : p); }
void API PathRemoveExtensionW(wch *p) { *PathFindExtensionW(p) = 0; }
void API PathRemoveExtensionA(char *p) { *PathFindExtensionA(p) = 0; }
int API PathAddExtensionW(wch *p, const wch *e) { if (*PathFindExtensionW(p)) return 0; int n = lenw(p); if (!e) e = L".exe"; if (n + lenw(e) >= 260) return 0; put_text(p + n, e, 260 - n); return 1; }
int API PathRenameExtensionW(wch *p, const wch *e) { PathRemoveExtensionW(p); int n = lenw(p); if (n + lenw(e) >= 260) return 0; put_text(p + n, e, 260 - n); return 1; }
int API PathFileExistsW(const wch *p) { return p && GetFileAttributesW(p) != ~0u; }
ASK(int, PathFileExists)
int API PathIsDirectoryW(const wch *p) { u32 a = p ? GetFileAttributesW(p) : ~0u; return a != ~0u && a & 16 ? 16 : 0; }
ASK(int, PathIsDirectory)
int API PathIsDirectoryEmptyW(const wch *p) { wch q[270]; u32 d[160]; put_text(q, p, 260); int n = lenw(q); put_text(q + n, L"\\*", 4); u32 h = FindFirstFileW(q, d); if (h == ~0u) return 0; int any = 0; do { wch *s = (wch *)(d + 11); if (!(s[0] == '.' && (!s[1] || s[1] == '.' && !s[2]))) any = 1; } while (!any && FindNextFileW(h, d)); FindClose(h); return !any; }
int API PathIsUNCW(const wch *p) { return p && p[0] == '\\' && p[1] == '\\'; }
ASK(int, PathIsUNC)
int API PathIsNetworkPathW(const wch *p) { return PathIsUNCW(p); }
int API PathIsUNCServerW(const wch *p) { if (!PathIsUNCW(p)) return 0; for (p += 2; *p; p++) if (*p == '\\') return 0; return 1; }
int API PathIsUNCServerShareW(const wch *p) { int n = 0; if (!PathIsUNCW(p)) return 0; for (p += 2; *p; p++) n += *p == '\\'; return n == 1; }
int API PathIsRelativeW(const wch *p) { return !p || !*p || !(sl(*p) || drive(p)); }
ASK(int, PathIsRelative)
int API PathIsRootW(const wch *p) { return p && (p[0] == '\\' && !p[1] || drive(p) && p[2] == '\\' && !p[3]); }
ASK(int, PathIsRoot)
int API PathIsFileSpecW(const wch *p) { for (; *p; p++) if (*p == '\\' || *p == ':') return 0; return 1; }
int API PathIsURLW(const wch *p) { int n = 0; while (p && (low(p[n]) >= 'a' && low(p[n]) <= 'z' || p[n] == '+' || p[n] == '-')) n++; return n > 1 && p[n] == ':'; }
ASK(int, PathIsURL)
int API PathIsPrefixW(const wch *a, const wch *b) { for (; *a; a++, b++) if (low(*a) != low(*b)) return 0; return !*b || *b == '\\' || a[-1] == '\\'; }
int API PathIsSameRootW(const wch *a, const wch *b) { return drive(a) && drive(b) && low(*a) == low(*b); }
int API PathGetDriveNumberW(const wch *p) { return p && drive(p) ? low(*p) - 'a' : -1; }
ASK(int, PathGetDriveNumber)
wch *API PathBuildRootW(wch *p, int d) { if (d < 0 || d > 25) return p; p[0] = 'A' + d; p[1] = ':'; p[2] = '\\'; p[3] = 0; return p; }
int API PathStripToRootW(wch *p) { if (drive(p)) { p[2] = '\\'; p[3] = 0; return 1; } if (*p == '\\') { p[1] = 0; return 1; } *p = 0; return 0; }
wch *API PathSkipRootW(const wch *p) { return drive(p) && p[2] == '\\' ? (wch *)p + 3 : NULL; }
void API PathStripPathW(wch *p) { wch *f = PathFindFileNameW(p); if (f != p) { int i = 0; while ((p[i] = f[i])) i++; } }
void API PathStripPathA(char *p) { char *f = PathFindFileNameA(p); if (f != p) { int i = 0; while ((p[i] = f[i])) i++; } }
int API PathRemoveFileSpecW(wch *p) { wch *c = p, *s = p; if (*s == '\\') c = ++s; if (*s == '\\') c = ++s; for (; *s; s++) if (*s == '\\') c = s; else if (*s == ':') { c = ++s; if (*s == '\\') c++; if (!*s) break; } if (*c) { *c = 0; return 1; } return 0; }
INPLACE(int, PathRemoveFileSpec)
wch *API PathAddBackslashW(wch *p) { int n = lenw(p); if (n >= 259) return NULL; if (n && p[n - 1] != '\\') { p[n++] = '\\'; p[n] = 0; } return p + n; }
char *API PathAddBackslashA(char *p) { int n = lena(p); if (n >= 259) return NULL; if (n && p[n - 1] != '\\') { p[n++] = '\\'; p[n] = 0; } return p + n; }
wch *API PathRemoveBackslashW(wch *p) { int n = lenw(p); if (n && p[n - 1] == '\\' && !PathIsRootW(p)) p[--n] = 0; return n ? p + n - 1 : p; }
void API PathRemoveBlanksW(wch *p) { int i = 0, n; while (p[i] == ' ') i++; for (n = 0; (p[n] = p[i + n]); n++); while (n && p[n - 1] == ' ') p[--n] = 0; }
void API PathQuoteSpacesW(wch *p) { int n = lenw(p), sp = 0; for (int i = 0; i < n; i++) sp |= p[i] == ' '; if (!sp || n + 3 > 260) return; memmove(p + 1, p, 2 * n); p[0] = p[n + 1] = '"'; p[n + 2] = 0; }
int API PathUnquoteSpacesW(wch *p) { int n = lenw(p); if (n < 2 || *p != '"' || p[n - 1] != '"') return 0; memmove(p, p + 1, 2 * (n - 2)); p[n - 2] = 0; return 1; }
int API PathCanonicalizeW(wch *d, const wch *s) {
  wch o[1024]; int n = 0, root = drive(s) ? 3 : *s == '\\' ? 1 : 0; for (int i = 0; i < root && s[i]; i++) o[n++] = s[i]; if (n == 2) o[n++] = '\\'; s += MIN(root, (int)lenw(s));
  while (*s) { const wch *e = s; while (*e && *e != '\\') e++; int k = e - s; if (k == 1 && *s == '.') { } else if (k == 2 && s[0] == '.' && s[1] == '.') { if (n > root) { n--; while (n > root && o[n - 1] != '\\') n--; if (n > root && 0) n--; } } else { for (int i = 0; i < k && n < 1000; i++) o[n++] = s[i]; if (*e) o[n++] = '\\'; } s = *e ? e + 1 : e; }
  o[n] = 0; if (!n) { o[0] = '\\'; o[1] = 0; } put_text(d, o, 260); return 1;
}
wch *API PathCombineW(wch *d, const wch *a, const wch *b) { wch t[1024]; if (!d) return NULL; if (!a && !b) { *d = 0; return NULL; } if (!b || !*b) put_text(t, a ? a : L"", 600); else if (!a || !*a || drive(b) || PathIsUNCW(b)) put_text(t, b, 600); else { put_text(t, a, 600); if (*b == '\\') { PathStripToRootW(t); b++; } int n = lenw(t); if (n && t[n - 1] != '\\') t[n++] = '\\'; put_text(t + n, b, 400); } PathCanonicalizeW(d, t); return d; }
char *API PathCombineA(char *d, const char *a, const char *b) { wch *x = wide(a), *y = wide(b), t[260]; wch *r = PathCombineW(t, x, y); WideCharToMultiByte(0, 0, t, -1, d, 260, NULL, NULL); release(x); release(y); return r ? d : NULL; }
int API PathAppendW(wch *p, const wch *m) { while (*m == '\\') m++; return PathCombineW(p, p, m) != NULL; }
int API PathAppendA(char *p, const char *m) { while (*m == '\\') m++; return PathCombineA(p, p, m) != NULL; }
wch *API PathFindNextComponentW(const wch *p) { if (!p || !*p) return NULL; while (*p && *p != '\\') p++; if (*p) { p++; if (*p == '\\') p++; } return (wch *)p; }
wch *API PathGetArgsW(const wch *p) { int q = 0; for (; *p; p++) if (*p == '"') q ^= 1; else if (*p == ' ' && !q) return (wch *)p + 1; return (wch *)p; }
void API PathRemoveArgsW(wch *p) { wch *a = PathGetArgsW(p); if (*a) a[-1] = 0; }
u32 API PathGetCharTypeW(wch c) { return c < 32 || c == '<' || c == '>' || c == '"' || c == '|' || c == '/' ? 0 : c == '*' || c == '?' ? 4 : c == '\\' || c == ':' ? 8 : 3; }
static int wild(const wch *p, const wch *e, const wch *s) { for (; p < e; p++, s++) { if (*p == '*') { while (p < e && *p == '*') p++; if (p == e) return 1; for (; *s; s++) if (wild(p, e, s)) return 1; return 0; } if (!*s || *p != '?' && low(*p) != low(*s)) return 0; } return !*s; }
int API PathMatchSpecW(const wch *s, const wch *p) { if (same(p, L"*.*")) return 1; while (*p) { while (*p == ' ') p++; const wch *e = p; while (*e && *e != ';') e++; if (wild(p, e, s)) return 1; p = *e ? e + 1 : e; } return 0; }
ASK2(int, PathMatchSpec)
int API PathCompactPathExW(wch *d, const wch *s, u32 n, u32 f) { int k = lenw(s); if (k < (int)n) { put_text(d, s, n); return 1; } const wch *b = PathFindFileNameW(s); int bl = lenw(b) + 1; if (n < 8) { put_text(d, b, n); return 1; } if (bl + 4 >= (int)n) { put_text(d, L"...\\", 5); put_text(d + 4, b, n - 7); put_text(d + lenw(d), L"...", 4); return 1; } int h = n - bl - 4; put_text(d, s, h + 1); put_text(d + h, L"...\\", 5); put_text(d + h + 4, b, n - h - 4); return 1; }
int API PathCompactPathW(u32 dc, wch *p, u32 w) { int n = w / 6; if ((int)lenw(p) > n) { wch t[260]; PathCompactPathExW(t, p, MIN(n, 259), 0); put_text(p, t, 260); } return 1; }
void API PathSetDlgItemPathW(u32 h, int id, const wch *p) { SetDlgItemTextW(h, id, p); }
int API PathSearchAndQualifyW(const wch *p, wch *d, u32 n) { return GetFullPathNameW(p, n, d, NULL) != 0; }
/** 모두 큰 글자로 된 이름만 첫 글자 말고는 작게 */
int API PathMakePrettyW(wch *p) { for (wch *q = p; *q; q++) if (*q >= 'a' && *q <= 'z') return 0; if (*p) for (p++; *p; p++) *p = low(*p); return 1; }
void API PathUndecorateW(wch *p) {}
int API PathCommonPrefixW(const wch *a, const wch *b, wch *d) { int i = 0, k = 0; for (; a[i] && low(a[i]) == low(b[i]); i++) if (a[i] == '\\') k = i; if ((!a[i] || a[i] == '\\') && (!b[i] || b[i] == '\\')) k = i; if (k == 2) k = 3; if (d) put_text(d, a, k + 1); return k; }
int API PathRelativePathToW(wch *d, const wch *f, u32 fa, const wch *t, u32 ta) { wch a[260]; put_text(a, f, 260); if (!(fa & 16)) PathRemoveFileSpecW(a); int k = PathCommonPrefixW(a, t, NULL); if (!k) return 0; int n = 0; const wch *p = a + k; if (*p == '\\') p++; if (!*p) { d[n++] = '.'; } while (*p) { if (n) d[n++] = '\\'; d[n++] = '.'; d[n++] = '.'; while (*p && *p != '\\') p++; if (*p) p++; } t += k; if (*t && *t != '\\') d[n++] = '\\'; put_text(d + n, t, 260 - n); return 1; }
int API PathIsContentTypeW(const wch *p, const wch *t) { return 0; }
int API PathIsExe(const wch *p) { return same(PathFindExtensionW(p), L".exe"); }

// ---- 글자 ----

static int cmpn(const wch *a, const wch *b, int n, int fold) { for (; n > 0; n--, a++, b++) { wch x = fold ? low(*a) : *a, y = fold ? low(*b) : *b; if (x != y) return x < y ? -1 : 1; if (!x) return 0; } return 0; }
static int cmpna(const u8 *a, const u8 *b, int n, int fold) { for (; n > 0; n--, a++, b++) { int x = fold ? low(*a) : *a, y = fold ? low(*b) : *b; if (x != y) return x < y ? -1 : 1; if (!x) return 0; } return 0; }
int API StrCmpW(const wch *a, const wch *b) { return lstrcmpW(a, b); }
int API StrCmpIW(const wch *a, const wch *b) { return lstrcmpiW(a, b); }
int API StrCmpCW(const wch *a, const wch *b) { return cmpn(a, b, 1 << 30, 0); }
int API StrCmpICW(const wch *a, const wch *b) { return cmpn(a, b, 1 << 30, 1); }
int API StrCmpCA(const u8 *a, const u8 *b) { return cmpna(a, b, 1 << 30, 0); }
int API StrCmpICA(const u8 *a, const u8 *b) { return cmpna(a, b, 1 << 30, 1); }
int API StrCmpNW(const wch *a, const wch *b, int n) { return cmpn(a, b, n, 0); }
int API StrCmpNIW(const wch *a, const wch *b, int n) { return cmpn(a, b, n, 1); }
int API StrCmpNA(const u8 *a, const u8 *b, int n) { return cmpna(a, b, n, 0); }
int API StrCmpNIA(const u8 *a, const u8 *b, int n) { return cmpna(a, b, n, 1); }
int API StrCmpNICW(const wch *a, const wch *b, int n) { return cmpn(a, b, n, 1); }
int API StrIsIntlEqualW(int cs, const wch *a, const wch *b, int n) { return !cmpn(a, b, n, !cs); }
static int dig(wch c) { return c >= '0' && c <= '9'; }
int API StrCmpLogicalW(const wch *a, const wch *b) { while (*a && *b) { if (dig(*a) && dig(*b)) { while (*a == '0' && dig(a[1])) a++; while (*b == '0' && dig(b[1])) b++; int x = 0, y = 0; while (dig(a[x])) x++; while (dig(b[y])) y++; if (x != y) return x < y ? -1 : 1; for (int i = 0; i < x; i++) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1; a += x; b += y; continue; } if (dig(*a) != dig(*b)) return dig(*a) ? -1 : 1; if (low(*a) != low(*b)) return low(*a) < low(*b) ? -1 : 1; a++; b++; } return *a ? 1 : *b ? -1 : 0; }
wch *API StrChrW(const wch *s, wch c) { for (; s && *s; s++) if (*s == c) return (wch *)s; return NULL; }
wch *API StrChrIW(const wch *s, wch c) { for (; s && *s; s++) if (low(*s) == low(c)) return (wch *)s; return NULL; }
char *API StrChrA(const char *s, u16 c) { for (; s && *s; s++) if ((u8)*s == (u8)c) return (char *)s; return NULL; }
char *API StrChrIA(const char *s, u16 c) { for (; s && *s; s++) if (low((u8)*s) == low((u8)c)) return (char *)s; return NULL; }
wch *API StrRChrW(const wch *s, const wch *e, wch c) { const wch *r = NULL; if (!e) e = s + lenw(s); for (; s < e; s++) if (*s == c) r = s; return (wch *)r; }
char *API StrRChrA(const char *s, const char *e, u16 c) { const char *r = NULL; if (!e) e = s + lena(s); for (; s < e; s++) if ((u8)*s == (u8)c) r = s; return (char *)r; }
wch *API StrStrW(const wch *s, const wch *t) { int n = lenw(t); for (; *s; s++) if (!cmpn(s, t, n, 0)) return (wch *)s; return NULL; }
wch *API StrStrIW(const wch *s, const wch *t) { int n = lenw(t); for (; *s; s++) if (!cmpn(s, t, n, 1)) return (wch *)s; return NULL; }
char *API StrStrA(const char *s, const char *t) { int n = lena(t); for (; *s; s++) if (!cmpna((u8 *)s, (u8 *)t, n, 0)) return (char *)s; return NULL; }
char *API StrStrIA(const char *s, const char *t) { int n = lena(t); for (; *s; s++) if (!cmpna((u8 *)s, (u8 *)t, n, 1)) return (char *)s; return NULL; }
wch *API StrPBrkW(const wch *s, const wch *t) { for (; *s; s++) if (StrChrW(t, *s)) return (wch *)s; return NULL; }
int API StrSpnW(const wch *s, const wch *t) { int n = 0; while (s[n] && StrChrW(t, s[n])) n++; return n; }
int API StrCSpnW(const wch *s, const wch *t) { int n = 0; while (s[n] && !StrChrW(t, s[n])) n++; return n; }
wch *API StrCpyW(wch *d, const wch *s) { int i = 0; while ((d[i] = s[i])) i++; return d; }
wch *API StrCpyNW(wch *d, const wch *s, int n) { put_text(d, s, n); return d; }
wch *API StrCatW(wch *d, const wch *s) { StrCpyW(d + lenw(d), s); return d; }
wch *API StrCatBuffW(wch *d, const wch *s, int n) { int k = lenw(d); if (k < n) put_text(d + k, s, n - k); return d; }
wch *API StrNCatW(wch *d, const wch *s, int n) { int k = lenw(d); put_text(d + k, s, n); return d; }
u32 API StrCatChainW(wch *d, u32 n, u32 at, const wch *s) { if (at == ~0u) at = lenw(d); while (at + 1 < n && *s) d[at++] = *s++; if (at < n) d[at] = 0; return at; }
wch *API StrDupW(const wch *s) { int n = lenw(s) * 2 + 2; wch *p = LocalAlloc(0x40, n); if (p) memcpy(p, s, n); return p; }
char *API StrDupA(const char *s) { int n = lena(s) + 1; char *p = LocalAlloc(0x40, n); if (p) memcpy(p, s, n); return p; }
u32 API SHStrDupW(const wch *s, wch **o) { *o = s ? StrDupW(s) : NULL; return s ? 0 : 0x80070057; }
int API StrTrimW(wch *s, const wch *t) { int i = StrSpnW(s, t), n = lenw(s), o = n; memmove(s, s + i, 2 * (n - i) + 2); n -= i; while (n && StrChrW(t, s[n - 1])) s[--n] = 0; return n != o; }
int API StrTrimA(char *s, const char *t) { int i = 0, n = lena(s), o = n; while (s[i] && StrChrA(t, s[i])) i++; memmove(s, s + i, n - i + 1); n -= i; while (n && StrChrA(t, s[n - 1])) s[--n] = 0; return n != o; }
int API StrToIntW(const wch *s) { int v = 0, g = *s == '-'; if (g) s++; for (; dig(*s); s++) v = v * 10 + *s - '0'; return g ? -v : v; }
int API StrToIntA(const char *s) { int v = 0, g = *s == '-'; if (g) s++; for (; dig(*s); s++) v = v * 10 + *s - '0'; return g ? -v : v; }
int API StrToInt64ExW(const wch *s, u32 f, i64 *o) { while (*s == ' ' || *s == '\t') s++; int g = *s == '-'; if (*s == '-' || *s == '+') s++; i64 v = 0; if (f & 1 && s[0] == '0' && low(s[1]) == 'x') { s += 2; if (!dig(*s) && !(low(*s) >= 'a' && low(*s) <= 'f')) return 0; for (;; s++) { int d = dig(*s) ? *s - '0' : low(*s) >= 'a' && low(*s) <= 'f' ? low(*s) - 'a' + 10 : -1; if (d < 0) break; v = v * 16 + d; } *o = v; return 1; } if (!dig(*s)) return 0; for (; dig(*s); s++) v = v * 10 + *s - '0'; *o = g ? -v : v; return 1; }
int API StrToIntExW(const wch *s, u32 f, int *o) { i64 v; if (!StrToInt64ExW(s, f, &v)) return 0; *o = v; return 1; }
int API StrToIntExA(const char *s, u32 f, int *o) { wch *w = wide(s); int r = StrToIntExW(w, f, o); release(w); return r; }
int API ChrCmpIW(wch a, wch b) { return low(a) != low(b); }
int API IntlStrEqWorkerW(int cs, const wch *a, const wch *b, int n) { return !cmpn(a, b, n, !cs); }
static int say(wch *d, int cap, const wch *f, ...) { va_list v; va_start(v, f); Out o = {.w = d, .cap = cap - 1}; format_text(&o, f, 1, v); va_end(v); int n = MIN(o.n, cap - 1); d[n] = 0; return n; }
wch *API StrFormatByteSizeW(i64 v, wch *d, u32 cap) { static const wch *const U[] = {L"KB", L"MB", L"GB", L"TB", L"PB"}; if (v < 1024) { say(d, cap, L"%d bytes", (int)v); return d; } int k = 0; u32 w = 0, r; u64 x = v; while (x >= 1024 * 1024 && k < 4) { x >>= 10; k++; } w = x >> 10; r = x & 1023; if (w < 10) say(d, cap, L"%d.%02d %s", w, r * 100 / 1024, U[k]); else if (w < 100) say(d, cap, L"%d.%d %s", w, r * 10 / 1024, U[k]); else say(d, cap, L"%d %s", w, U[k]); return d; }
wch *API StrFormatKBSizeW(i64 v, wch *d, u32 cap) { u32 k = (v + 1023) >> 10; if (k >= 1000000) say(d, cap, L"%d,%03d,%03d KB", k / 1000000, k / 1000 % 1000, k % 1000); else if (k >= 1000) say(d, cap, L"%d,%03d KB", k / 1000, k % 1000); else say(d, cap, L"%d KB", k); return d; }
u32 API StrFormatByteSizeEx(u64 v, u32 f, wch *d, u32 cap) { StrFormatByteSizeW(v, d, cap); return 0; }
char *API StrFormatByteSizeA(u32 v, char *d, u32 cap) { wch w[64]; StrFormatByteSizeW(v, w, 64); WideCharToMultiByte(0, 0, w, -1, d, cap, NULL, NULL); return d; }
char *API StrFormatByteSize64A(i64 v, char *d, u32 cap) { wch w[64]; StrFormatByteSizeW(v, w, 64); WideCharToMultiByte(0, 0, w, -1, d, cap, NULL, NULL); return d; }
static int digits_of(u32 v) { int n = 1; while (v /= 10) n++; return n; }
/** digits는 보여 줄 숫자의 개수. 넘치는 아랫자리는 0으로 적는다 */
int API StrFromTimeIntervalW(wch *d, u32 cap, u32 ms, int digits) {
  static const wch *const U[] = {L"hr", L"min", L"sec"}; u32 s = (ms + 500) / 1000, v[3] = {s / 3600, s / 60 % 60, s % 60}; wch t[80] = {0}; int n = 0, from = v[0] ? 0 : v[1] ? 1 : 2;
  for (int i = from; i < 3 && digits > 0; i++) { int k = digits_of(v[i]); u32 x = v[i], cut = 1; for (int j = k; j > digits; j--) cut *= 10; n += say(t + n, 80 - n, L" %d %s", x / cut * cut, U[i]); digits -= k; }
  if (d && cap) put_text(d, t, cap); return n;
}
int X wnsprintfW(wch *d, int cap, const wch *f, ...) { va_list v; va_start(v, f); Out o = {.w = d, .cap = cap - 1}; format_text(&o, f, 1, v); va_end(v); int n = MIN(o.n, cap - 1); d[n] = 0; return o.n >= cap ? -1 : n; }
int API wvnsprintfW(wch *d, int cap, const wch *f, va_list v) { Out o = {.w = d, .cap = cap - 1}; format_text(&o, f, 1, v); int n = MIN(o.n, cap - 1); d[n] = 0; return o.n >= cap ? -1 : n; }
int X wnsprintfA(char *d, int cap, const char *f, ...) { va_list v; va_start(v, f); Out o = {.b = d, .cap = cap - 1}; format_text(&o, f, 0, v); va_end(v); int n = MIN(o.n, cap - 1); d[n] = 0; return o.n >= cap ? -1 : n; }
int API wvnsprintfA(char *d, int cap, const char *f, va_list v) { Out o = {.b = d, .cap = cap - 1}; format_text(&o, f, 0, v); int n = MIN(o.n, cap - 1); d[n] = 0; return o.n >= cap ? -1 : n; }
int API SHLoadIndirectString(const wch *s, wch *d, u32 n, void *r) { if (*s == '@') { wch p[260]; int i = 0; s++; while (s[i] && s[i] != ',' && i < 259) p[i] = s[i], i++; p[i] = 0; if (!s[i]) return 0x80004005; int id = StrToIntW(s + i + 1); u32 m = LoadLibraryW(p); return m && LoadStringW(m, id < 0 ? -id : id, d, n) ? 0 : 0x80004005; } put_text(d, s, n); return 0; }
u32 API SHUnicodeToAnsi(const wch *s, char *d, int n) { return WideCharToMultiByte(0, 0, s, -1, d, n, NULL, NULL); }
u32 API SHAnsiToUnicode(const char *s, wch *d, int n) { return MultiByteToWideChar(0, 0, s, -1, d, n); }

// ---- 레지스트리 ----

u32 API SHGetValueW(u32 r, const wch *k, const wch *v, u32 *ty, void *d, u32 *n) { uptr h; u32 e = RegOpenKeyExW(r, k, 0, 0x20019, &h); if (e) return e; e = RegQueryValueExW(h, v, NULL, ty, d, n); RegCloseKey(h); return e; }
u32 API SHSetValueW(u32 r, const wch *k, const wch *v, u32 ty, const void *d, u32 n) { uptr h; u32 e = RegCreateKeyExW(r, k, 0, NULL, 0, 0xf003f, NULL, &h, NULL); if (e) return e; e = RegSetValueExW(h, v, 0, ty, d, n); RegCloseKey(h); return e; }
u32 API SHDeleteValueW(u32 r, const wch *k, const wch *v) { uptr h; u32 e = RegOpenKeyExW(r, k, 0, 0xf003f, &h); if (e) return e; e = RegDeleteValueW(h, v); RegCloseKey(h); return e; }
u32 API SHSetValueA(u32 r, const char *k, const char *v, u32 ty, const void *d, u32 n) { wch *a = wide(k); uptr h = r; u32 e = 0; if (a && *a) e = RegCreateKeyExW(r, a, 0, NULL, 0, 2, NULL, &h, NULL); release(a); if (e) return e; e = RegSetValueExA(h, v, 0, ty, d, n); if (h != r) RegCloseKey(h); return e; }
u32 API SHDeleteKeyW(u32 r, const wch *k) { uptr h; u32 e = RegOpenKeyExW(r, k, 0, 0xf003f, &h); if (e) return e; wch n[260]; for (;;) { u32 c = 260; if (RegEnumKeyExW(h, 0, n, &c, NULL, NULL, NULL, NULL)) break; if ((e = SHDeleteKeyW(h, n))) break; } RegCloseKey(h); return e ? e : RegDeleteKeyW(r, k); }
u32 API SHQueryInfoKeyW(u32, u32 *, u32 *, u32 *, u32 *);
u32 API SHDeleteEmptyKeyW(u32 r, const wch *k) { uptr h; u32 n = 0, e = RegOpenKeyExW(r, k, 0, 0x20019, &h); if (e) return e; SHQueryInfoKeyW(h, &n, NULL, NULL, NULL); RegCloseKey(h); return n ? 1020 : RegDeleteKeyW(r, k); } // 안에 다른 열쇠가 있으면 지우지 않는다
u32 API SHQueryValueExW(u32 h, const wch *v, u32 *x, u32 *ty, void *d, u32 *n) { return RegQueryValueExW(h, v, x, ty, d, n); }
u32 API SHQueryInfoKeyW(u32 h, u32 *a, u32 *b, u32 *c, u32 *d) { return RegQueryInfoKeyW(h, NULL, NULL, NULL, a, b, NULL, c, d, NULL, NULL, NULL); }
u32 API SHEnumKeyExW(u32 h, u32 i, wch *n, u32 *c) { return RegEnumKeyExW(h, i, n, c, NULL, NULL, NULL, NULL); }
u32 API SHEnumValueW(u32 h, u32 i, wch *n, u32 *c, u32 *t, void *d, u32 *k) { return RegEnumValueW(h, i, n, c, NULL, t, d, k); }
u32 API SHCopyKeyW(u32 s, const wch *k, u32 d, u32 r) { uptr h = s; u32 e = 0; if (k && (e = RegOpenKeyExW(s, k, 0, 0x20019, &h))) return e; wch n[260]; for (u32 i = 0;; i++) { u32 c = 260, t, z = 65536; u8 *b = alloc(z); e = RegEnumValueW(h, i, n, &c, NULL, &t, b, &z); if (!e) RegSetValueExW(d, n, 0, t, b, z); release(b); if (e) break; } for (u32 i = 0;; i++) { u32 c = 260; uptr q; if (RegEnumKeyExW(h, i, n, &c, NULL, NULL, NULL, NULL)) break; if (!RegCreateKeyExW(d, n, 0, NULL, 0, 0xf003f, NULL, &q, NULL)) { SHCopyKeyW(h, n, q, 0); RegCloseKey(q); } } if (k) RegCloseKey(h); return 0; }
u32 API SHRegGetValueW(u32 h, const wch *k, const wch *v, u32 f, u32 *t, void *d, u32 *n) { return SHGetValueW(h, k, v, t, d, n); }
int API AssocIsDangerous(const wch *s) { return 0; }
u32 API SHAutoComplete(u32 h, u32 f) { return 0; }
void *API SHLockShared(void *h, u32 p) { return GlobalLock(h); }
int API SHUnlockShared(void *p) { return 1; }
u32 API ColorHLSToRGB(u16 h, u16 l, u16 s) { int c = MulDiv(240 - (l < 120 ? 120 - l : l - 120) * 2, s, 240), k = h / 40 % 6, f = h % 40, x = MulDiv(c, k & 1 ? 40 - f : f, 40), m = l - c / 2, t[3] = {0, x, c}; static const u8 R[] = {2, 1, 0, 0, 1, 2}, G[] = {1, 2, 2, 1, 0, 0}, B[] = {0, 0, 1, 2, 2, 1}; int r = MulDiv(t[R[k]] + m, 255, 240), g = MulDiv(t[G[k]] + m, 255, 240), b = MulDiv(t[B[k]] + m, 255, 240); return (r & 255) | (g & 255) << 8 | (b & 255) << 16; }
void API ColorRGBToHLS(u32 v, u16 *h, u16 *l, u16 *s) { int r = v & 255, g = v >> 8 & 255, b = v >> 16 & 255, hi = MAX(r, MAX(g, b)), lo = MIN(r, MIN(g, b)), d = hi - lo, t = hi + lo; *l = (t * 240 + 255) / 510; if (!d) { *h = 160; *s = 0; return; } *s = *l <= 120 ? (d * 240 + t / 2) / t : (d * 240 + (510 - t) / 2) / (510 - t); int q = r == hi ? (g - b) * 40 / d : g == hi ? 80 + (b - r) * 40 / d : 160 + (r - g) * 40 / d; *h = (q + 240) % 240; }
u32 API UrlCreateFromPathW(const wch *p, wch *u, u32 *n, u32 f) { // 빈칸과 주소에 못 쓰는 글자는 %와 숫자로
  static const wch H[] = L"0123456789ABCDEF"; wch *t = alloc(6 * lenw(p) + 40); if (PathIsURLW(p)) { u32 l = lenw(p); if (l + 1 > *n) { release(t); *n = l + 1; return 0x80004003; } put_text(u, p, *n); *n = l; release(t); return 1; }
  int k = say(t, 20, L"file:"); if (p[1] == ':' ) k += say(t + k, 10, L"///"); for (; *p; p++) { wch c = *p; if (c == '\\') t[k++] = '/'; else if (c <= 32 || c == '%' || c == '#' || c == '<' || c == '>' || c == '"' || c == '^' || c == '`' || c == '{' || c == '|' || c == '}' || c == '?' || c > 126 && c < 256) t[k++] = '%', t[k++] = H[c >> 4 & 15], t[k++] = H[c & 15]; else t[k++] = c; } t[k] = 0;
  if ((u32)k + 1 > *n) { *n = k + 1; release(t); return 0x80004003; } put_text(u, t, *n); *n = k; release(t); return 0;
}
static int hex_of(wch c) { return c >= '0' && c <= '9' ? c - '0' : low(c) >= 'a' && low(c) <= 'f' ? low(c) - 'a' + 10 : -1; }
u32 API PathCreateFromUrlW(const wch *u, wch *p, u32 *n, u32 f) {
  if (cmpn(u, L"file:", 5, 1)) return 0x80070057; u += 5; int bars = 0; while (u[bars] == '/' || u[bars] == '\\') bars++; wch *t = alloc(2 * lenw(u) + 8); int k = 0; u += bars; if (bars == 2 || bars > 3) t[k++] = '\\', t[k++] = '\\'; else if (bars && u[1] != ':' && u[1] != '|') t[k++] = '\\';
  for (; *u; u++) { if (*u == '%' && hex_of(u[1]) >= 0 && hex_of(u[2]) >= 0) t[k++] = hex_of(u[1]) << 4 | hex_of(u[2]), u += 2; else t[k++] = *u == '/' ? '\\' : *u; } if (t[1] == '|') t[1] = ':';
  if ((u32)k + 1 > *n) { *n = k + 1; release(t); return 0x80004003; } put_text(p, t, *n); *n = k; release(t); return 0;
}
u32 API HashData(const u8 *s, u32 n, u8 *d, u32 k) { for (u32 i = 0; i < k; i++) d[i] = i; for (u32 i = 0; i < n; i++) for (u32 j = 0; j < k; j++) d[j] = (d[j] ^ s[i]) * 167 + j; return 0; }
u32 API DllGetVersion(u32 *p) { p[1] = 6; p[2] = 0; if (p[0] >= 20) { p[3] = 2900; p[4] = 2; } return 0; }
// ---- COM 도우미 ----

/** 이 물건의 어느 얼굴인지 표에서 찾는다. 표는 [이름표 주소][물건 안 자리]의 줄이고 이름표가 0이면 끝 */
u32 API QISearch(void *me, const struct { const void *g; int at; } *t, const u32 *g, void **o) {
  static const u32 UNK[4] = {0, 0, 0xc0, 0x46000000};
  if (!o) return 0x80004003;
  for (int i = 0; t[i].g; i++) if (!memcmp(t[i].g, g, 16) || !i && !memcmp(UNK, g, 16)) { *o = (u8 *)me + t[i].at; ((u32 (STD *)(void *))(*(void ***)*o)[1])(*o); return 0; }
  *o = NULL; return 0x80004002;
}
void *API SHCreateMemStream(const void *p, u32 n) {
  void *(STD *make)(void *, int, void **) = (void *)GetProcAddress(LoadLibraryW(L"ole32.dll"), "CreateStreamOnHGlobal"); void *s = NULL, *h = GlobalAlloc(2, n);
  if (p) memcpy(h, p, n);
  if (make) make(h, 1, &s);
  return s;
}
/** 셸이 이름을 돌려주는 세 가지 꼴(따로 잡은 글, 항목 안의 자리, 그 자리에 적은 글)을 한 글로 */
typedef struct { u32 kind; union { wch *s; u32 at; char c[260]; }; } StrRet;
u32 API StrRetToBufW(StrRet *r, const u8 *item, wch *o, u32 n) {
  if (r->kind == 0) { put_text(o, r->s, n); release(r->s); return 0; }
  wch *w = wide(r->kind == 1 ? (char *)item + r->at : r->c); put_text(o, w, n); release(w); return 0;
}
u32 API StrRetToBufA(StrRet *r, const u8 *item, char *o, u32 n) { wch t[300]; u32 e = StrRetToBufW(r, item, t, 300); WideCharToMultiByte(0, 0, t, -1, o, n, NULL, NULL); return e; }
u32 API StrRetToStrW(StrRet *r, const u8 *item, wch **o) { wch t[300]; u32 e = StrRetToBufW(r, item, t, 300); *o = copy_of(t); return e; }
u32 API StrRetToStrA(StrRet *r, const u8 *item, char **o) { wch t[300]; u32 e = StrRetToBufW(r, item, t, 300); *o = narrow(t); return e; }

int API DllMain(u32 h, u32 why, void *r) { return 1; }
void API PathRemoveBlanksA(char *s) { int i = 0, n; while (s[i] == ' ') i++; for (n = 0; (s[n] = s[i + n]); n++); while (n && s[n - 1] == ' ') s[--n] = 0; }
u32 API SHDeleteKeyA(u32 r, const char *k) { wch *w = wide(k); u32 e = SHDeleteKeyW(r, w); release(w); return e; }
u32 API SHGetValueA(u32 r, const char *k, const char *v, u32 *ty, u8 *d, u32 *n) { wch *a = wide(k), *b = wide(v); u32 t, z = 0, e = SHGetValueW(r, a, b, &t, NULL, &z); if (!e) { u8 *p = alloc(z + 2); SHGetValueW(r, a, b, &t, p, &z); int str = t == 1 || t == 2; char *s = str ? narrow((wch *)p) : (char *)p; u32 k2 = str ? lena(s) + 1 : z; if (ty) *ty = t; if (n) { if (d && *n < k2) e = 234; else if (d) memcpy(d, s, k2); *n = k2; } if (str) release(s); release(p); } release(a); release(b); return e; }
/** 어떤 윈도우인가: NT 계열, 2000 이후, XP 이후, 프로 판만 맞다고 한다 */
u32 API IsOS(u32 what) { return what == 1 || what == 7 || what == 18 || what == 20; }

// ---- 폴더 꾸미기, 아이콘 자리, 찾기 ----

int API PathStripToRootA(char *p) { int root = p[0] && p[1] == ':' ? 3 : *p == '\\' ? 1 : 0; if (root == 3) p[2] = '\\'; p[root] = 0; return root != 0; }
/** "C:\a.dll,3"을 파일과 번호로 가른다 */
int API PathParseIconLocationW(wch *p) { int n = 0, neg = 0; wch *c = NULL; for (wch *q = p; *q; q++) if (*q == ',') c = q; if (c) { *c++ = 0; while (*c == ' ') c++; if (*c == '-') neg = 1, c++; for (; *c >= '0' && *c <= '9'; c++) n = n * 10 + *c - '0'; } PathUnquoteSpacesW(p); PathRemoveBlanksW(p); return neg ? -n : n; }
int API PathIsSystemFolderW(const wch *p, u32 a) { if (p) a = GetFileAttributesW(p); return a != ~0u && a & 0x10 && a & 5; }
int API PathMakeSystemFolderW(const wch *p) { u32 a = GetFileAttributesW(p); return a != ~0u && a & 0x10 && SetFileAttributesW(p, a & ~2 | 4); }
int API PathUnmakeSystemFolderW(const wch *p) { u32 a = GetFileAttributesW(p); return a != ~0u && a & 0x10 && SetFileAttributesW(p, a & ~4); }
#include "shl_url.h"
#include "shl_rest.h"
