// 셸로 열기: 프로그램은 켜고, 글은 메모장으로, 인터넷 주소는 기록만 한다.
int K CreateProcessW(const wch *, wch *, void *, void *, int, u32, void *, const wch *, u32 *, u32 *);
u32 K SearchPathW(const wch *, const wch *, const wch *, u32, wch *, wch **);
u32 K GetEnvironmentVariableW(const wch *, wch *, u32);
u32 K ExpandEnvironmentStringsW(const wch *, wch *, u32);
void K ZhSurf(const wch *);              // 인터넷 주소를 열려고 했다
void K ZhElevate(void);                   // 다음 것은 관리자 권한으로 켠다
void K ZhNoOpen(const wch *);            // 열어 줄 프로그램이 없다

static int tails(const wch *s, const wch *e) { int n = lenw(s), k = lenw(e); return n >= k && !lstrcmpiW(s + n - k, e); }
static int starts(const wch *s, const wch *p) { for (; *p; s++, p++) if ((*s | 32) != (*p | 32)) return 0; return 1; }
static int one_of(const wch *s, const wch *const *v) { for (; *v; v++) if (tails(s, *v)) return 1; return 0; }
/** 열 파일의 온전한 이름. 폴더를 안 적었으면 dir, 지금 폴더, 시스템 폴더, Path에서 찾는다 */
static int locate_file(const wch *f, const wch *dir, wch *o) {
  static const wch *const ext[] = {NULL, L".exe", L".com", L".bat", L".cmd"}; wch t[600];
  for (int i = 0; i < 5; i++) {
    put_text(t, f, 500); if (i) { int n = lenw(t); put_text(t + n, ext[i], 8); }
    if (dir && *dir && SearchPathW(dir, t, NULL, 520, o, NULL) && attr_of(o) != ~0u) return 1;
    if (SearchPathW(NULL, t, NULL, 520, o, NULL) && attr_of(o) != ~0u) return 1;
    if (attr_of(t) != ~0u) { put_text(o, t, 520); return 1; }
  }
  return 0;
}
static const wch *const RUNS[] = {L".exe", L".com", L".scr", L".pif", L".bat", L".cmd", NULL}, *const TEXTS[] = {L".txt", L".log", L".ini", L".inf", L".md", L".csv", L".xml", L".json", NULL};
/** 32보다 크면 성공. 켠 프로그램의 손잡이는 *proc에 */
static u32 open_it(const wch *verb, const wch *file, const wch *args, const wch *dir, int show, u32 *proc) {
  wch f[600], path[600]; u32 si[17] = {68}, pi[4]; if (proc) *proc = 0;
  put_text(f, file ? file : L"", 600); int n = lenw(f);
  if (n > 1 && f[0] == '"' && f[n - 1] == '"') { f[n - 1] = 0; for (int i = 0; i < n; i++) f[i] = f[i + 1]; }
  if (!*f) return 2;
  for (int i = 1; f[i]; i++) if (f[i] == ':' && f[i + 1] == '/' && f[i + 2] == '/' || starts(f, L"mailto:")) { ZhSurf(f); return 42; }
  if (starts(f, L"www.")) { ZhSurf(f); return 42; }
  if (verb && *verb && lstrcmpiW(verb, L"open") && lstrcmpiW(verb, L"runas") && lstrcmpiW(verb, L"edit") && lstrcmpiW(verb, L"explore")) { SetLastError(1155); return 31; }
  if (!locate_file(f, dir, path)) { ZhNoOpen(f); SetLastError(2); return 2; }
  if (attr_of(path) & 16) return 42; // 폴더 창은 띄우지 않는다
  int note = one_of(path, TEXTS);
  if (!note && !one_of(path, RUNS)) { ZhNoOpen(path); SetLastError(1155); return 31; }
  int k = lenw(path) + (args ? lenw(args) : 0) + 24; wch *line = alloc(2 * k), *p = line;
  if (note) { put_text(p, L"notepad.exe ", 13); p += 12; put_text(p, path, 600); }
  else { *p++ = '"'; put_text(p, path, 600); p += lenw(path); *p++ = '"'; *p = 0; if (args && *args) { *p++ = ' '; put_text(p, args, lenw(args) + 1); } }
  si[11] = 1; si[12] = show;
  if (verb && !lstrcmpiW(verb, L"runas")) ZhElevate();
  int ok = CreateProcessW(note ? L"C:\\Windows\\System32\\notepad.exe" : path, line, NULL, NULL, 0, 0, NULL, dir && *dir && attr_of(dir) != ~0u ? dir : NULL, si, pi);
  release(line);
  if (!ok) { u32 e = GetLastError(); return e == 2 || e == 3 || e == 5 ? e : e == 193 ? 11 : 8; }
  CloseHandle(pi[1]); if (proc) *proc = pi[0]; else CloseHandle(pi[0]);
  return 42;
}
u32 API ShellExecuteW(u32 h, const wch *verb, const wch *file, const wch *args, const wch *dir, int show) { return open_it(verb, file, args, dir, show, NULL); }
u32 API ShellExecuteA(u32 h, const char *verb, const char *file, const char *args, const char *dir, int show) {
  wch *v = verb ? wide(verb) : NULL, *f = file ? wide(file) : NULL, *a = args ? wide(args) : NULL, *d = dir ? wide(dir) : NULL;
  u32 r = open_it(v, f, a, d, show, NULL); release(v); release(f); release(a); release(d); return r;
}
// SHELLEXECUTEINFO: 1 fMask, 3 동사, 4 파일, 5 인자, 6 폴더, 7 보이기, 8 결과, 14 프로그램 손잡이
int API ShellExecuteExW(u32 *s) { u32 h, keep = s[1] & 0x40; s[8] = open_it((wch *)s[3], (wch *)s[4], (wch *)s[5], (wch *)s[6], s[7], &h); if (keep) s[14] = h; else if (h) CloseHandle(h); return s[8] > 32; }
int API ShellExecuteExA(u32 *s) { u32 t[15]; memcpy(t, s, 60); for (int i = 3; i < 7; i++) t[i] = s[i] ? (u32)wide((char *)s[i]) : 0; int r = ShellExecuteExW(t); s[8] = t[8]; if (s[1] & 0x40) s[14] = t[14]; for (int i = 3; i < 7; i++) release((void *)t[i]); return r; }
int API ShellExecuteEx(u32 *s) { return ShellExecuteExA(s); }
u32 API FindExecutableW(const wch *file, const wch *dir, wch *out) { wch p[600]; if (!locate_file(file, dir, p)) return 2; if (one_of(p, RUNS)) put_text(out, p, 260); else if (one_of(p, TEXTS)) put_text(out, L"C:\\Windows\\System32\\notepad.exe", 260); else return 31; return 42; }
u32 API FindExecutableA(const char *file, const char *dir, char *out) { wch o[600], *f = wide(file), *d = dir ? wide(dir) : NULL; u32 r = FindExecutableW(f, d, o); if (r > 32) { char *t = narrow(o); int i = 0; do out[i] = t[i]; while (t[i++]); release(t); } release(f); release(d); return r; }
