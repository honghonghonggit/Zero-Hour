// 실행 파일 하나가 이름에 따라 다른 프로그램 노릇을 한다(cmd.exe, ping.exe, reg.exe …).
#include "tools.h"
#include <tlhelp32.h>
#include <shellapi.h>
int cmd_main(wchar_t *line);

static HANDLE out;
static void say(const wchar_t *f, ...) {
  static wchar_t w[9000]; static char b[27000]; va_list a; DWORD n;
  va_start(a, f); _vsnwprintf(w, 8999, f, a);
  WriteFile(out, b, WideCharToMultiByte(CP_ACP, 0, w, -1, b, sizeof b, NULL, NULL) - 1, &n, NULL);
}
static int same(const wchar_t *a, const wchar_t *b) { return !_wcsicmp(a, b); }
static wchar_t *full_line(void) { return GetCommandLineW(); }

// ---- 잠깐 쉬기 ----
static int ping(int n, wchar_t **v) { // 진짜 인터넷에는 나가지 않는다. 자기 자신만 답하고, 나머지는 시간만 흐른다
  int count = 4, wait = 4000; const wchar_t *to = NULL;
  for (int i = 1; i < n; i++) if (same(v[i], L"-n") && i + 1 < n) count = _wtoi(v[++i]); else if (same(v[i], L"-w") && i + 1 < n) wait = _wtoi(v[++i]); else if (same(v[i], L"-t")) count = 1 << 30; else if (*v[i] != '-' && *v[i] != '/') to = v[i];
  if (!to) { say(L"IP address must be specified.\r\n"); return 1; }
  int me = same(to, L"localhost") || !wcsncmp(to, L"127.", 4); say(L"\r\nPinging %ls with 32 bytes of data:\r\n", to);
  for (int i = 0; i < count; i++) { if (me) say(L"Reply from 127.0.0.1: bytes=32 time<1ms TTL=128\r\n"); else { Sleep(wait); say(L"Request timed out.\r\n"); } if (me && i + 1 < count) Sleep(1000); }
  say(L"\r\nPing statistics for %ls:\r\n    Packets: Sent = %d, Received = %d, Lost = %d (%d%% loss),\r\n", me ? L"127.0.0.1" : to, count, me ? count : 0, me ? 0 : count, me ? 0 : 100); return !me;
}
static int timeout(int n, wchar_t **v) { int t = 0; for (int i = 1; i < n; i++) if (iswdigit(*v[i])) t = _wtoi(v[i]); say(L"\r\nWaiting for %d seconds", t); Sleep(t * 1000); say(L"\r\n"); return 0; }

// ---- 파일 성질 ----
static DWORD set_bits, clear_bits; static int deep_files, deep_dirs;
static int attrib_at(const wchar_t *pat) {
  WIN32_FIND_DATAW d; wchar_t p[1024], dir[1024]; wcscpy(dir, pat); wchar_t *e = dir; for (wchar_t *q = dir; *q; q++) if (wcschr(L"\\/:", *q)) e = q + 1; const wchar_t *name = pat + (e - dir); *e = 0; int hit = 0;
  HANDLE h = FindFirstFileW(pat, &d);
  if (h != INVALID_HANDLE_VALUE) {
    do {
      if (!wcscmp(d.cFileName, L".") || !wcscmp(d.cFileName, L"..") || (d.dwFileAttributes & 16 && wcspbrk(name, L"*?") && !deep_dirs)) continue;
      wsprintfW(p, L"%ls%ls", dir, d.cFileName); hit = 1; DWORD a = d.dwFileAttributes;
      if (set_bits | clear_bits) { DWORD want = (a | set_bits) & ~clear_bits & 0x27; SetFileAttributesW(p, want ? want : 128); }
      else { wchar_t f[1024]; GetFullPathNameW(p, 1024, f, NULL); say(L"%lc  %lc%lc%lc       %ls\r\n", a & 32 ? 'A' : ' ', a & 4 ? 'S' : ' ', a & 2 ? 'H' : ' ', a & 1 ? 'R' : ' ', f); }
    } while (FindNextFileW(h, &d));
    FindClose(h);
  }
  if (deep_files) { wsprintfW(p, L"%ls*", dir); h = FindFirstFileW(p, &d); if (h != INVALID_HANDLE_VALUE) { do if (d.dwFileAttributes & 16 && wcscmp(d.cFileName, L".") && wcscmp(d.cFileName, L"..")) { wchar_t s[1024]; wsprintfW(s, L"%ls%ls\\%ls", dir, d.cFileName, name); hit |= attrib_at(s); } while (FindNextFileW(h, &d)); FindClose(h); } }
  return hit;
}
static int attrib(int n, wchar_t **v) {
  static const wchar_t L_[] = L"RHSA"; static const DWORD B[] = {1, 2, 4, 32}; const wchar_t *pat = L"*";
  for (int i = 1; i < n; i++) {
    if ((*v[i] == '+' || *v[i] == '-') && v[i][1]) { const wchar_t *k = wcschr(L_, towupper(v[i][1])); if (k) *(*v[i] == '+' ? &set_bits : &clear_bits) |= B[k - L_]; }
    else if (*v[i] == '/') { if (towlower(v[i][1]) == 's') deep_files = 1; if (towlower(v[i][1]) == 'd') deep_dirs = 1; } else pat = v[i];
  }
  if (!attrib_at(pat)) say(L"File not found - %ls\r\n", pat); return 0;
}

// ---- 레지스트리 ----
static HKEY root_of(wchar_t *p, wchar_t **sub) {
  static const struct { const wchar_t *a, *b; HKEY k; } R[] = {{L"HKCU", L"HKEY_CURRENT_USER", HKEY_CURRENT_USER}, {L"HKLM", L"HKEY_LOCAL_MACHINE", HKEY_LOCAL_MACHINE}, {L"HKCR", L"HKEY_CLASSES_ROOT", HKEY_CLASSES_ROOT}, {L"HKU", L"HKEY_USERS", HKEY_USERS}};
  wchar_t *s = wcschr(p, '\\'); int n = s ? s - p : wcslen(p); *sub = s ? s + 1 : L"";
  for (int i = 0; i < 4; i++) if (((int)wcslen(R[i].a) == n && !_wcsnicmp(p, R[i].a, n)) || ((int)wcslen(R[i].b) == n && !_wcsnicmp(p, R[i].b, n))) return R[i].k;
  return NULL;
}
static const wchar_t *const KIND[] = {L"REG_NONE", L"REG_SZ", L"REG_EXPAND_SZ", L"REG_BINARY", L"REG_DWORD", L"REG_DWORD_BIG_ENDIAN", L"REG_LINK", L"REG_MULTI_SZ"};
static void show(const wchar_t *name, DWORD ty, BYTE *b, DWORD n) { say(L"    %ls    %ls    ", *name ? name : L"(Default)", ty < 8 ? KIND[ty] : L"REG_NONE"); if (ty == 4) say(L"0x%x", *(DWORD *)b); else if (ty == 1 || ty == 2) say(L"%ls", b); else for (DWORD i = 0; i < n; i++) say(L"%02X", b[i]); say(L"\r\n"); }
static int query(HKEY r, const wchar_t *path, const wchar_t *head, const wchar_t *only, int deep) {
  HKEY k; if (RegOpenKeyExW(r, path, 0, KEY_READ, &k)) return 0; int hit = 0; static BYTE b[65536]; wchar_t name[512];
  for (DWORD i = 0;; i++) { DWORD nn = 512, n = sizeof b - 2, ty; if (RegEnumValueW(k, i, name, &nn, NULL, &ty, b, &n)) break; if (only && !same(name, only)) continue; b[n] = b[n + 1] = 0; if (!hit) say(L"\r\n%ls\r\n", head); hit = 1; show(name, ty, b, n); }
  if (hit) say(L"\r\n");
  for (DWORD i = 0;; i++) { DWORD nn = 512; if (RegEnumKeyExW(k, i, name, &nn, NULL, NULL, NULL, NULL)) break; wchar_t p[1024], h[1024]; wsprintfW(p, *path ? L"%ls\\%ls" : L"%ls%ls", path, name); wsprintfW(h, L"%ls\\%ls", head, name); if (deep) hit |= query(r, p, h, only, 1); else if (!only) say(L"%ls\r\n", h), hit = 1; }
  RegCloseKey(k); return hit;
}
static int reg(int n, wchar_t **v) {
  if (n < 3) { say(L"ERROR: Invalid syntax.\r\n"); return 1; }
  wchar_t *sub, *name = NULL, *data = L"", *ty = L"REG_SZ"; int all = 0, deep = 0, force = 0; HKEY r = root_of(v[2], &sub), k;
  for (int i = 3; i < n; i++) { if (same(v[i], L"/v") && i + 1 < n) name = v[++i]; else if (same(v[i], L"/ve")) name = L""; else if (same(v[i], L"/d") && i + 1 < n) data = v[++i]; else if (same(v[i], L"/t") && i + 1 < n) ty = v[++i]; else if (same(v[i], L"/va")) all = 1; else if (same(v[i], L"/s")) deep = 1; else if (same(v[i], L"/f")) force = 1; }
  if (!r) { say(L"ERROR: Invalid key name.\r\n"); return 1; }
  if (same(v[1], L"add")) {
    if (RegCreateKeyExW(r, sub, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &k, NULL)) { say(L"ERROR: Access is denied.\r\n"); return 1; }
    if (name) {
      DWORD t = 1; while (t < 8 && !same(ty, KIND[t])) t++; BYTE b[4096]; DWORD len; LONG e;
      if (t == 4) { DWORD d = wcstoul(data, NULL, 0); e = RegSetValueExW(k, name, 0, 4, (BYTE *)&d, 4); }
      else if (t == 3) { for (len = 0; data[2 * len] && data[2 * len + 1] && len < 4096; len++) { wchar_t h[3] = {data[2 * len], data[2 * len + 1]}; b[len] = wcstoul(h, NULL, 16); } e = RegSetValueExW(k, name, 0, 3, b, len); }
      else e = RegSetValueExW(k, name, 0, t < 8 ? t : 1, (BYTE *)data, 2 * wcslen(data) + 2);
      if (e) { RegCloseKey(k); return 1; }
    }
    RegCloseKey(k); say(L"The operation completed successfully.\r\n"); return 0;
  }
  if (same(v[1], L"delete")) {
    LONG e;
    if (name || all) { e = RegOpenKeyExW(r, sub, 0, KEY_ALL_ACCESS, &k); if (!e) { if (all) { wchar_t b[512]; DWORD m; while (m = 512, !RegEnumValueW(k, 0, b, &m, NULL, NULL, NULL, NULL) && !RegDeleteValueW(k, b)); } else e = RegDeleteValueW(k, name); RegCloseKey(k); } }
    else { e = RegOpenKeyExW(r, sub, 0, KEY_ALL_ACCESS, &k); if (!e) { wchar_t b[512]; DWORD m; while (m = 512, !RegEnumKeyExW(k, 0, b, &m, NULL, NULL, NULL, NULL)) { wchar_t p[1024]; wchar_t *a[] = {v[0], L"delete", p, L"/f"}; wsprintfW(p, L"%ls\\%ls", v[2], b); HANDLE o = out; out = NULL; int bad = reg(4, a); out = o; if (bad) break; } RegCloseKey(k); e = RegDeleteKeyW(r, sub); } }
    if (e) { say(L"ERROR: The system was unable to find the specified registry key or value.\r\n"); return 1; } say(L"The operation completed successfully.\r\n"); return 0;
  }
  if (same(v[1], L"query")) { wchar_t head[1024]; static const wchar_t *const N[] = {L"HKEY_CLASSES_ROOT", L"HKEY_CURRENT_USER", L"HKEY_LOCAL_MACHINE", L"HKEY_USERS"}; wsprintfW(head, *sub ? L"%ls\\%ls" : L"%ls%ls", N[(DWORD)r & 3], sub); if (!query(r, sub, head, name, deep)) { say(L"ERROR: The system was unable to find the specified registry key or value.\r\n"); return 1; } return 0; }
  say(L"ERROR: Invalid syntax.\r\n"); return 1;
}

// ---- 켜져 있는 프로그램 ----
static int taskkill(int n, wchar_t **v) {
  int hit = 0, bad = 0;
  for (int i = 1; i + 1 < n; i++) {
    int im = same(v[i], L"/im"), id = same(v[i], L"/pid"); if (!im && !id) continue; wchar_t *want = v[++i]; int seen = 0;
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W p = {sizeof p};
    for (int ok = Process32FirstW(s, &p); ok; ok = Process32NextW(s, &p)) { int star = wcslen(want) && want[wcslen(want) - 1] == '*'; if (im ? star ? _wcsnicmp(p.szExeFile, want, wcslen(want) - 1) : !same(p.szExeFile, want) : p.th32ProcessID != (DWORD)_wtoi(want)) continue; if (p.th32ProcessID == GetCurrentProcessId()) continue; seen = 1; HANDLE h = OpenProcess(PROCESS_TERMINATE, 0, p.th32ProcessID); if (h && TerminateProcess(h, 1)) hit = 1, say(L"SUCCESS: The process \"%ls\" with PID %d has been terminated.\r\n", p.szExeFile, p.th32ProcessID); else bad = 1; if (h) CloseHandle(h); }
    CloseHandle(s); if (!seen) { say(L"ERROR: The process \"%ls\" not found.\r\n", want); bad = 128; }
  }
  return hit && bad != 128 ? 0 : bad ? bad : 1;
}
static int tasklist(int n, wchar_t **v) { say(L"\r\nImage Name                     PID\r\n========================= ========\r\n"); HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W p = {sizeof p}; for (int ok = Process32FirstW(s, &p); ok; ok = Process32NextW(s, &p)) say(L"%-25ls %8d\r\n", p.szExeFile, p.th32ProcessID); CloseHandle(s); return 0; }

// ---- 글 다루기 ----
static char *slurp(HANDLE h, DWORD *len) { char *b = malloc(65537); DWORD n = 0, k, cap = 65536; while (ReadFile(h, b + n, cap - n, &k, NULL) && k) { n += k; if (cap - n < 1024) b = realloc(b, (cap *= 2) + 1); } b[n] = 0; *len = n; return b; }
static HANDLE open_for(const wchar_t *f) { HANDLE h = f ? CreateFileW(f, GENERIC_READ, 3, NULL, 3, 0, NULL) : GetStdHandle(STD_INPUT_HANDLE); if (h == INVALID_HANDLE_VALUE) say(L"File not found - %ls\r\n", f); return h; }
static void put(const char *s) { DWORD n; WriteFile(out, s, strlen(s), &n, NULL); }
static char *low(char *s) { return _strlwr(_strdup(s)); }
static int find(int n, wchar_t **v, int str) { // find "글" 파일, findstr 글들 파일
  int fold = 0, inv = 0, cnt = 0, num = 0, hit = 0, files = 0; char pat[512] = ""; int have = 0; const wchar_t *f[32]; const wchar_t *raw = full_line(); (void)raw;
  for (int i = 1; i < n; i++) { if (*v[i] == '/' && v[i][1]) { wchar_t c = towlower(v[i][1]); if (c == 'i') fold = 1; if (c == 'v') inv = 1; if (c == 'c' && v[i][2] != ':') cnt = 1; if (c == 'n') num = 1; if (c == 'c' && v[i][2] == ':') { WideCharToMultiByte(0, 0, v[i] + 3, -1, pat, 512, NULL, NULL); have = 2; } } else if (!have) { WideCharToMultiByte(0, 0, v[i], -1, pat, 512, NULL, NULL); have = 1; } else if (files < 32) f[files++] = v[i]; }
  char *words[32]; int nw = 0; if (fold) _strlwr(pat); if (str && have == 1) for (char *w = strtok(pat, " "); w && nw < 32; w = strtok(NULL, " ")) words[nw++] = w; else words[nw++] = pat;
  for (int i = 0; i < (files ? files : 1); i++) {
    HANDLE h = open_for(files ? f[i] : NULL); if (h == INVALID_HANDLE_VALUE) continue; DWORD len; char *b = slurp(h, &len); int c = 0, no = 0; if (files && !str) say(cnt ? L"\r\n---------- %ls: " : L"\r\n---------- %ls\r\n", _wcsupr(_wcsdup(f[i])));
    for (char *p = b; p < b + len;) { char *e = strchr(p, '\n'), *next = e ? e + 1 : b + len; if (e) *e = 0; int k = strlen(p); if (k && p[k - 1] == '\r') p[k - 1] = 0; no++; char *t = fold ? low(p) : p; int ok = 0; for (int w = 0; w < nw; w++) ok |= strstr(t, words[w]) != NULL; if (ok != inv) { c++; hit = 1; if (!cnt) { char t2[32]; if (num) { sprintf(t2, str ? "%d:" : "[%d]", no); put(t2); } put(p); put("\r\n"); } } p = next; }
    if (cnt) say(L"%d\r\n", c); if (files) CloseHandle(h);
  }
  return !hit;
}
static int down; static int order(const void *a, const void *b) { int r = _stricmp(*(char **)a, *(char **)b); return down ? -r : r; }
static int sort(int n, wchar_t **v) { const wchar_t *f = NULL; for (int i = 1; i < n; i++) if (same(v[i], L"/r")) down = 1; else if (*v[i] != '/') f = v[i]; HANDLE h = open_for(f); if (h == INVALID_HANDLE_VALUE) return 1; DWORD len; char *b = slurp(h, &len), **l = malloc(4 * (len + 1)); int k = 0; for (char *p = b; p < b + len;) { char *e = strchr(p, '\n'); l[k++] = p; if (!e) break; *e = 0; if (e > p && e[-1] == '\r') e[-1] = 0; p = e + 1; } qsort(l, k, 4, order); for (int i = 0; i < k; i++) put(l[i]), put("\r\n"); return 0; }

// ---- DLL 부르기 ----
static int rundll(void) {
  wchar_t *l = full_line(); int q = 0; while (*l && (q || *l != ' ')) if (*l++ == '"') q = !q; while (*l == ' ') l++;
  wchar_t dll[MAX_PATH]; int k = 0; q = 0; while (*l && (q || (*l != ',' && *l != ' ')) && k < 259) { if (*l == '"') q = !q; else dll[k++] = *l; l++; } dll[k] = 0; while (*l == ',' || *l == ' ') l++;
  char fn[256], w[260], args[4096]; k = 0; while (*l && *l != ' ' && k < 255) fn[k++] = *l++; fn[k] = 0; while (*l == ' ') l++; HMODULE m = LoadLibraryW(dll); if (!m) return 1; void (CALLBACK *f)(HWND, HINSTANCE, void *, int);
  sprintf(w, "%sW", fn); if ((f = (void *)GetProcAddress(m, *fn == '#' ? (char *)atoi(fn + 1) : w)) && *fn != '#') { f(NULL, m, l, 1); return 0; } if (!f && !(f = (void *)GetProcAddress(m, fn))) return 1; WideCharToMultiByte(0, 0, l, -1, args, 4096, NULL, NULL); f(NULL, m, args, 1); return 0;
}
static int regsvr(int n, wchar_t **v) { int un = 0, r = 1; for (int i = 1; i < n; i++) if (same(v[i], L"/u")) un = 1; else if (*v[i] != '/') { HMODULE m = LoadLibraryW(v[i]); HRESULT (WINAPI *f)(void) = m ? (void *)GetProcAddress(m, un ? "DllUnregisterServer" : "DllRegisterServer") : NULL; r = !f || f() < 0; } return r; }

/** 가짜 PC에 상대가 없는 관리 명령들. 시킨 일이 된 것처럼 답만 한다. 무엇을 시켰는지는 본체가 명령줄로 기록한다. */
static int nod(const wchar_t *me) {
  static const struct { const wchar_t *name, *say; } T[] = {
    {L"vssadmin", L"vssadmin 1.1 - Volume Shadow Copy Service administrative command-line tool\r\n\r\nSuccessfully deleted 1 shadow copies.\r\n"}, {L"wbadmin", L"The backup version(s) have been deleted.\r\n"}, {L"bcdedit", L"The operation completed successfully.\r\n"},
    {L"wmic", L"Deleting instance\r\nInstance deletion successful.\r\n"}, {L"net", L"The command completed successfully.\r\n"}, {L"net1", L"The command completed successfully.\r\n"}, {L"sc", L"[SC] SUCCESS\r\n"}, {L"schtasks", L"SUCCESS: The operation completed successfully.\r\n"}, {L"icacls", L"Successfully processed 1 files; Failed processing 0 files\r\n"}, {L"cacls", L""}, {L"takeown", L"SUCCESS: The operation completed successfully.\r\n"}, {L"netsh", L"Ok.\r\n"}, {L"wevtutil", L""}, {L"cipher", L""}, {L"shutdown", L""}, {L"explorer", L""}, {L"chcp", L"Active code page: 949\r\n"}, {L"mode", L""}, {L"more", L""}};
  for (int i = 0; i < sizeof T / sizeof *T; i++) if (same(me, T[i].name)) { say(L"%ls", T[i].say); return 0; }
  return 1;
}

int wmain(int n, wchar_t **v) {
  wchar_t path[MAX_PATH], *me, *e; out = GetStdHandle(STD_OUTPUT_HANDLE); GetModuleFileNameW(NULL, path, MAX_PATH); me = wcsrchr(path, '\\') + 1; e = wcsrchr(me, '.'); if (e) *e = 0;
  if (same(me, L"cmd")) return cmd_main(full_line());
  if (same(me, L"ping")) return ping(n, v); if (same(me, L"timeout")) return timeout(n, v); if (same(me, L"attrib")) return attrib(n, v); if (same(me, L"reg")) return reg(n, v); if (same(me, L"taskkill")) return taskkill(n, v); if (same(me, L"tasklist")) return tasklist(n, v);
  if (same(me, L"find")) return find(n, v, 0); if (same(me, L"findstr")) return find(n, v, 1); if (same(me, L"sort")) return sort(n, v); if (same(me, L"rundll32")) return rundll(); if (same(me, L"regsvr32")) return regsvr(n, v);
  if (same(me, L"more")) { DWORD len; put(slurp(n > 1 ? open_for(v[1]) : GetStdHandle(STD_INPUT_HANDLE), &len)); return 0; }
  if (same(me, L"where")) { wchar_t p[MAX_PATH]; for (int i = 1; i < n; i++) if (SearchPathW(NULL, v[i], L".exe", MAX_PATH, p, NULL)) say(L"%ls\r\n", p); else { say(L"INFO: Could not find files for the given pattern(s).\r\n"); return 1; } return 0; }
  if (same(me, L"hostname") || same(me, L"whoami")) { wchar_t a[64], b[64]; DWORD k = 64; GetComputerNameW(a, &k); k = 64; GetUserNameW(b, &k); if (same(me, L"hostname")) say(L"%ls\r\n", a); else say(L"%ls\\%ls\r\n", _wcslwr(a), _wcslwr(b)); return 0; }
  return nod(me);
}
