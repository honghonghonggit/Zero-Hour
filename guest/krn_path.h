// 경로를 다루는 새 함수들(PathCch…). 윈도우 8부터 있고 파이썬 3.9 이후가 쓴다. shlwapi의 옛 함수와 달리 칸 크기를 받고 260자를 넘는 경로도 다룬다.
#pragma once
#define BAD_ARG 0x80070057u
#define TOO_SMALL 0x8007007Au
#define TOO_LONG 0x800700CEu
#define CCH_MAX 0x8000u
#define LONG_OK 1u

static int is_letter(wch c) { c |= 32; return c >= 'a' && c <= 'z'; }
static int lowercase(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int begins(const wch *s, const char *t) { for (; *t; s++, t++) if (lowercase(*s) != lowercase(*t)) return 0; return 1; }
static int is_volume(const wch *s) { // Volume{8-4-4-4-12}
  if (!begins(s, "Volume{")) return 0;
  for (int i = 0; i < 36; i++) { wch c = s[7 + i]; if (i == 8 || i == 13 || i == 18 || i == 23 ? c != '-' : !(c >= '0' && c <= '9' || (c | 32) >= 'a' && (c | 32) <= 'f')) return 0; }
  return s[43] == '}';
}
/** 뿌리(드라이브, 서버와 공유 이름)가 끝나는 자리. 뿌리가 없으면 NULL */
static const wch *root_end(const wch *p) {
  if (begins(p, "\\\\?\\")) {
    if (begins(p + 4, "UNC\\")) p += 8;
    else if (is_letter(p[4]) && p[5] == ':') return p[6] == '\\' ? p + 7 : p + 6;
    else if (is_volume(p + 4)) return p[48] == '\\' ? p + 49 : p + 48;
    else return NULL;
  } else if (p[0] == '\\' && p[1] == '\\') p += 2;
  else if (p[0] == '\\') return p + 1;
  else return is_letter(p[0]) && p[1] == ':' ? p[2] == '\\' ? p + 3 : p + 2 : NULL;
  for (int i = 0; i < 2; i++) { while (*p && *p != '\\') p++; if (*p == '\\') p++; else break; } // 서버\공유\ 까지가 뿌리
  return p;
}
int API PathIsUNCEx(const wch *p, const wch **server) { const wch *s = begins(p, "\\\\?\\UNC\\") ? p + 8 : p[0] == '\\' && p[1] == '\\' && p[2] != '?' ? p + 2 : NULL; if (server) *server = s; return s != NULL; }
u32 API PathCchSkipRoot(const wch *p, const wch **end) { if (!p || !*p || !end) return BAD_ARG; const wch *e = root_end(p); if (!e) return BAD_ARG; *end = e; return 0; }
int API PathCchIsRoot(const wch *p) {
  if (!p || !*p) return 0;
  const wch *e = root_end(p); if (!e || *e) return 0;
  const wch *v;
  if (PathIsUNCEx(p, &v)) { while (*v && *v != '\\') v++; if (!*v) return 1; for (e = v + 1; *e && *e != '\\';) e++; return e != v + 1 && !*e; }
  return e[-1] == '\\' || lenw(p) > 1 && p[lenw(p) - 1] == '\\';
}
u32 API PathCchAddBackslashEx(wch *p, u32 cap, wch **end, uptr *left) {
  if (!p) return BAD_ARG; u32 n = lenw(p), had = n && p[n - 1] == '\\';
  if (n >= cap) return BAD_ARG;
  if (!n) had = 1; // 빈 경로에는 붙이지 않는다
  if (!had) { if (n + 1 >= cap) return TOO_SMALL; p[n++] = '\\'; p[n] = 0; }
  if (end) *end = p + n; if (left) *left = cap - n;
  return had;
}
u32 API PathCchAddBackslash(wch *p, u32 cap) { return PathCchAddBackslashEx(p, cap, NULL, NULL); }
u32 API PathCchRemoveBackslashEx(wch *p, u32 cap, wch **end, uptr *left) {
  if (!p || !cap || cap > CCH_MAX) return BAD_ARG; u32 n = lenw(p); if (n >= cap) return BAD_ARG;
  const wch *r = *p ? root_end(p) : NULL; int cut = n && p[n - 1] == '\\' && (PathIsUNCEx(p, NULL) ? n > 2 : !(r && !*r && r[-1] == '\\'));
  if (cut) p[--n] = 0;
  if (end) *end = p + n; if (left) *left = cap - n;
  return !cut;
}
u32 API PathCchRemoveBackslash(wch *p, u32 cap) { return PathCchRemoveBackslashEx(p, cap, NULL, NULL); }
u32 API PathCchFindExtension(const wch *p, u32 cap, const wch **ext) {
  if (!p || !cap || cap > CCH_MAX) return BAD_ARG; const wch *dot = NULL, *s = p;
  for (; *s; s++) { if ((u32)(s - p) + 1 >= cap) return BAD_ARG; if (*s == '\\' || *s == ' ') dot = NULL; else if (*s == '.') dot = s; }
  *ext = dot ? dot : s; return 0;
}
static int bad_ext(const wch *e) { if (!e) return 1; if (*e == '.') e++; for (; *e; e++) if (*e == '.' || *e == '\\' || *e == ' ') return 1; return 0; }
static u32 put_ext(wch *at, u32 left, const wch *e) { if (!*e || *e == '.' && !e[1]) return 0; int dot = *e != '.'; u32 n = lenw(e); if (n + dot + 1 > left) return TOO_SMALL; if (dot) *at++ = '.'; memcpy(at, e, 2 * n + 2); return 0; }
u32 API PathCchAddExtension(wch *p, u32 cap, const wch *e) { const wch *x; if (!p || cap > CCH_MAX || bad_ext(e)) return BAD_ARG; u32 r = PathCchFindExtension(p, cap, &x); if (r) return r; return *x ? 1 : put_ext((wch *)x, cap - (x - p), e); }
u32 API PathCchRemoveExtension(wch *p, u32 cap) { const wch *x; u32 r = PathCchFindExtension(p, cap, &x); if (r) return r; int had = *x != 0; *(wch *)x = 0; return !had; }
u32 API PathCchRenameExtension(wch *p, u32 cap, const wch *e) { const wch *x; if (bad_ext(e)) return BAD_ARG; u32 r = PathCchFindExtension(p, cap, &x); if (r) return r; *(wch *)x = 0; return put_ext((wch *)x, cap - (x - p), e); }
u32 API PathCchRemoveFileSpec(wch *p, u32 cap) {
  if (!p || !cap || cap > CCH_MAX) return BAD_ARG; u32 n = lenw(p); if (n >= cap) return BAD_ARG;
  const wch *r = *p ? root_end(p) : NULL; u32 stop = r ? r - p : 0, was = n;
  if (PathIsUNCEx(p, NULL) && stop && p[stop - 1] == '\\' && n > stop) stop--;
  while (n > stop && p[n - 1] != '\\') n--;
  if (n > stop && p[n - 1] == '\\') n--;
  if (n == stop && PathIsUNCEx(p, NULL) && n > 2 && p[n - 1] == '\\') n--;
  p[n] = 0; return n == was;
}
u32 API PathCchStripToRoot(wch *p, u32 cap) { if (!p || !*p || !cap || cap > CCH_MAX) return BAD_ARG; const wch *r = root_end(p); if (!r) return BAD_ARG; u32 k = r - p; if (k >= cap) return BAD_ARG; if (PathIsUNCEx(p, NULL) && k > 2 && p[k - 1] == '\\') k--; if (!p[k]) return 1; p[k] = 0; return 0; }
u32 API PathCchStripPrefix(wch *p, u32 cap) {
  if (!p || !cap || cap > CCH_MAX) return BAD_ARG;
  if (begins(p, "\\\\?\\UNC\\")) { u32 n = lenw(p + 8); if (cap < n + 3) return BAD_ARG; memmove(p + 2, p + 8, 2 * n + 2); return 0; }
  if (begins(p, "\\\\?\\") && is_letter(p[4]) && p[5] == ':') { u32 n = lenw(p + 4); if (cap < n + 1) return BAD_ARG; memmove(p, p + 4, 2 * n + 2); return 0; }
  return 1;
}
/** 점과 점점을 풀어 out에 적는다. 뿌리 위로는 올라가지 않는다 */
static u32 tidy_path(const wch *in, u32 flags, wch *out, u32 *len) {
  const wch *r = *in ? root_end(in) : NULL; u32 n = 0, base;
  // 서버 경로는 \\\\까지만 붙박이고, \가 없는 C:는 이름의 일부로 친다
  const wch *v; base = r && PathIsUNCEx(in, &v) ? v - in : r && r[-1] == '\\' ? r - in : 0;
  memcpy(out, in, 2 * (n = base)); in += base;
  while (*in) {
    const wch *e = in; while (*e && *e != '\\') e++;
    u32 k = e - in;
    if (k == 1 && in[0] == '.') { if (!*e && n > base && out[n - 1] == '\\') n--; }
    else if (k == 2 && in[0] == '.' && in[1] == '.') { if (n > base) { if (out[n - 1] == '\\') n--; while (n > base && out[n - 1] != '\\') n--; if (!n && *e) out[n++] = '\\'; } if (!*e && n > base && out[n - 1] == '\\') n--; }
    else { memcpy(out + n, in, 2 * k); n += k; if (*e) out[n++] = '\\'; }
    in = *e ? e + 1 : e;
  }
  while (n > 1 && out[n - 1] == '.' && n > base && !(n > 1 && out[n - 2] == '*')) n--; // 이름 끝의 점은 버린다
  if (!n) out[n++] = '\\';
  out[n] = 0; *len = n;
  if (n < 260 && !PathCchStripPrefix(out, 260)) *len = lenw(out); // 짧은 경로에는 \\?\가 필요 없다
  if (*len == 2 && is_letter(out[0]) && out[1] == ':') out[2] = '\\', out[3] = 0, *len = 3;
  return 0;
}
u32 API PathAllocCanonicalize(const wch *in, u32 flags, wch **out) {
  extern void *K LocalAlloc(u32, u32);
  if (!in || !out) return BAD_ARG; *out = NULL;
  u32 n = lenw(in), k; if (n + 1 > (flags & LONG_OK ? CCH_MAX : 260)) return TOO_LONG;
  *out = LocalAlloc(0, 2 * n + 16); tidy_path(in, flags, *out, &k);
  if (k + 1 > 260 && !(flags & LONG_OK)) return TOO_LONG;
  return 0;
}
u32 API PathCchCanonicalizeEx(wch *out, u32 cap, const wch *in, u32 flags) {
  wch *b; if (!cap) return BAD_ARG; u32 r = PathAllocCanonicalize(in, flags, &b); if (r) { *out = 0; release(b); return r; }
  u32 n = lenw(b); if (n >= cap) { *out = 0; r = cap >= 260 && !(flags & LONG_OK) ? TOO_LONG : TOO_SMALL; } else memcpy(out, b, 2 * n + 2);
  release(b); return r;
}
u32 API PathCchCanonicalize(wch *out, u32 cap, const wch *in) { return PathCchCanonicalizeEx(out, cap, in, 0); }
u32 API PathAllocCombine(const wch *a, const wch *b, u32 flags, wch **out) {
  if (!a && !b || !out) { if (out) *out = NULL; return BAD_ARG; }
  if (!a || !b) return PathAllocCanonicalize(a ? a : b, flags, out);
  u32 n = lenw(a), k = lenw(b); wch *t = HeapAlloc(NULL, 0, 2 * (n + k) + 8);
  const wch *r = *a ? root_end(a) : NULL;
  
  if (b[0] == '\\' && b[1] != '\\') { // \로 시작하면 앞의 뿌리만 물려받고, 물려받을 뿌리가 없으면 그 \를 뺀다
    if (r) { u32 z = r - a; memcpy(t, a, 2 * z); if (t[z - 1] == '\\') z--; memcpy(t + z, b, 2 * k + 2); }
    else { memcpy(t, a, 2 * n + 2); if (n && t[n - 1] == '\\') n--; memcpy(t + n, n ? b : b + 1, 2 * k + 2); }
  }
  else if (*b && root_end(b)) memcpy(t, b, 2 * k + 2);
  else { memcpy(t, a, 2 * n + 2); if (n && k && t[n - 1] != '\\') t[n++] = '\\'; memcpy(t + n, b, 2 * k + 2); }
  u32 e = PathAllocCanonicalize(t, flags, out); release(t);
  if (!e && !k && (*out)[1] == ':' && a[n - 1] == ':') (*out)[2] = 0; // 붙일 것이 없으면 C:는 C:로 남는다
  return e;
}
u32 API PathCchCombineEx(wch *out, u32 cap, const wch *a, const wch *b, u32 flags) {
  wch *t; if (!out || !cap || cap > CCH_MAX) return BAD_ARG; u32 r = PathAllocCombine(a, b, flags, &t); if (r) { *out = 0; return r; }
  u32 n = lenw(t); if (n >= cap) { *out = 0; r = TOO_SMALL; } else memcpy(out, t, 2 * n + 2);
  release(t); return r;
}
u32 API PathCchCombine(wch *out, u32 cap, const wch *a, const wch *b) { return PathCchCombineEx(out, cap, a, b, 0); }
u32 API PathCchAppendEx(wch *p, u32 cap, const wch *more, u32 flags) {
  if (!p || !cap) return BAD_ARG;
  if (more && more[0] == '\\' && more[1] != '\\') while (*more == '\\') more++; // 붙이기에서는 앞의 \를 뿌리로 보지 않는다
  wch *t; u32 r = PathAllocCombine(p, more, flags, &t); if (r) return r;
  u32 n = lenw(t); if (n >= cap) r = TOO_SMALL; else memcpy(p, t, 2 * n + 2);
  release(t); return r;
}
u32 API PathCchAppend(wch *p, u32 cap, const wch *more) { return PathCchAppendEx(p, cap, more, 0); }
