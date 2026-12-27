// 다른 프로그램 켜기: system, _popen, _spawn…, _exec…
// 인자는 빈칸 하나로 이어 붙이기만 한다. 빈칸이 든 인자에 따옴표를 씌우는 것은 부르는 쪽의 일이다(진짜 msvcrt도 그렇다).
int K WaitForSingleObject(void *, u32);
int K GetExitCodeProcess(void *, u32 *);
int K SetHandleInformation(void *, u32, u32);
u32 K GetEnvironmentVariableW(const wch *, wch *, u32);
u32 K SearchPathW(const wch *, const wch *, const wch *, u32, wch *, wch **);

static wch *w_of(const char *s) { int n = strlen(s) + 1; wch *w = malloc(2 * n); while (n--) w[n] = (u8)s[n]; return w; }
// 켜고 나서 how에 따라: 0 기다린다, 1과 3 놓아둔다, 2 내가 물러난다, 4 콘솔과 떼어 놓는다
static int launch(int how, const wch *app, wch *line, void *env, void **std) {
  struct { u32 size; void *skip[3]; u32 pos[7], flags; u16 show, n; void *room, *std[3]; } si = {sizeof si}; Made pi; u32 code = 0;
  if (std) { si.flags = 0x100; for (int i = 0; i < 3; i++) si.std[i] = std[i]; }
  fflush(NULL);
  if (!CreateProcessW(app, line, NULL, NULL, 1, (env ? 0x400 : 0) | (how == 4 ? 8 : 0), env, NULL, &si, &pi)) return fail();
  CloseHandle((void *)pi.thread);
  if (how == 2) _exit(0);
  if (how == 1 || how == 3) return pi.proc;
  if (how == 4) { CloseHandle((void *)pi.proc); return 0; }
  WaitForSingleObject((void *)pi.proc, ~0u); GetExitCodeProcess((void *)pi.proc, &code); CloseHandle((void *)pi.proc);
  return code;
}
static wch *shell(wch *room) { if (!GetEnvironmentVariableW(L"ComSpec", room, 260)) wcscpy(room, L"C:\\Windows\\System32\\cmd.exe"); return room; }
static wch *through(const wch *c) { wch *l = malloc(2 * wcslen(c) + 32); wcscpy(l, L"cmd /c "); wcscat(l, c); return l; }
X int _wsystem(const wch *c) { wch sh[260], *l; if (!c) return 1; shell(sh); l = through(c); int r = launch(0, sh, l, NULL, NULL); free(l); return r; }
X int system(const char *c) { wch *w; if (!c) return 1; w = w_of(c); int r = _wsystem(w); free(w); return r; }

// _popen: 통로 한쪽을 파일처럼 열어 주고, _pclose가 끝나기를 기다린다
static struct { FILE *f; void *h; } piped[32];
X FILE *_wpopen(const wch *c, const wch *m) {
  void *r, *w, *std[3] = {GetStdHandle(-10), GetStdHandle(-11), GetStdHandle(-12)}; struct { u32 size; void *sd; int inherit; } sa = {sizeof sa, NULL, 1}; wch sh[260]; int out = *m == 'w', k = 0;
  while (k < 32 && piped[k].f) k++;
  if (k == 32 || !CreatePipe(&r, &w, &sa, 0)) return NULL;
  void *mine = out ? w : r, *his = out ? r : w;
  SetHandleInformation(mine, 1, 0); std[out ? 0 : 1] = his;
  wch *l = through(c); int h = launch(1, shell(sh), l, NULL, std); free(l); CloseHandle(his);
  if (h == -1) { CloseHandle(mine); return NULL; }
  piped[k].f = _wfdopen(_open_osfhandle(mine, m[1] == 'b' ? 0x8000 : 0x4000), m); piped[k].h = (void *)h;
  return piped[k].f;
}
X FILE *_popen(const char *c, const char *m) { wch *a = w_of(c), *b = w_of(m); FILE *f = _wpopen(a, b); free(a); free(b); return f; }
X int _pclose(FILE *f) {
  for (int k = 0; f && k < 32; k++) if (piped[k].f == f) {
    u32 code = -1; fclose(f); WaitForSingleObject(piped[k].h, ~0u); GetExitCodeProcess(piped[k].h, &code); CloseHandle(piped[k].h); piped[k].f = NULL; return code;
  }
  return -1;
}

// 인자 목록을 한 줄로, 환경 목록을 한 덩어리로
static wch *joined(const void *const *v, int wide, int zero) {
  u32 n = 2; for (int i = 0; v[i]; i++) n += (wide ? wcslen(v[i]) : strlen(v[i])) + 1;
  wch *o = malloc(2 * n), *p = o;
  for (int i = 0; v[i]; i++) { if (i && !zero) *p++ = ' '; for (int j = 0;; j++) { wch c = wide ? ((wch *)v[i])[j] : ((u8 *)v[i])[j]; if (!c) break; *p++ = c; } if (zero) *p++ = 0; }
  if (zero && p == o) *p++ = 0;
  *p = 0; return o;
}
static int start(int how, const void *file, const void *const *argv, const void *const *env, int wide, int path) {
  wch found[260], *name = wide ? _wcsdup(file) : w_of(file), *app = name; int r;
  static const wch *const ext[] = {L".com", L".exe", L".bat", L".cmd"};
  wch *dot = wcsrchr(name, '.'), *dir = wcspbrk(name, L"\\/:"); int bare = !dot || wcspbrk(dot, L"\\/"), hit = 0;
  for (int i = -1; i < 4 && !hit; i++) {
    if (i < 0 ? bare : !bare) continue;
    if (path && !dir) hit = SearchPathW(NULL, name, i < 0 ? NULL : ext[i], 260, found, NULL) != 0;
    else { wcscpy(found, name); if (i >= 0) wcscat(found, ext[i]); hit = GetFileAttributesW(found) != ~0u; }
  }
  if (hit) app = found;
  else { free(name); *_errno() = 2; return -1; }
  wch *line = joined(argv, wide, 0), *block = env ? joined(env, wide, 1) : NULL;
  r = launch(how, app, line, block, NULL);
  free(line); free(block); free(name); return r;
}
// …l로 끝나는 것은 인자를 늘어놓고, …v는 목록으로 준다. e는 환경, p는 Path에서 찾기
static const void *const *env_after(const void *const *v) { while (*v) v++; return (void *)v[1]; }
#define FAMILY(w, T, W) \
  X int w##spawnl(int m, const T *f, const T *a, ...) { return start(m, f, (void *)&a, NULL, W, 0); } \
  X int w##spawnlp(int m, const T *f, const T *a, ...) { return start(m, f, (void *)&a, NULL, W, 1); } \
  X int w##spawnle(int m, const T *f, const T *a, ...) { return start(m, f, (void *)&a, env_after((void *)&a), W, 0); } \
  X int w##spawnlpe(int m, const T *f, const T *a, ...) { return start(m, f, (void *)&a, env_after((void *)&a), W, 1); } \
  X int w##spawnv(int m, const T *f, const void *a) { return start(m, f, a, NULL, W, 0); } \
  X int w##spawnvp(int m, const T *f, const void *a) { return start(m, f, a, NULL, W, 1); } \
  X int w##spawnve(int m, const T *f, const void *a, const void *e) { return start(m, f, a, e, W, 0); } \
  X int w##spawnvpe(int m, const T *f, const void *a, const void *e) { return start(m, f, a, e, W, 1); } \
  X int w##execl(const T *f, const T *a, ...) { return start(2, f, (void *)&a, NULL, W, 0); } \
  X int w##execlp(const T *f, const T *a, ...) { return start(2, f, (void *)&a, NULL, W, 1); } \
  X int w##execle(const T *f, const T *a, ...) { return start(2, f, (void *)&a, env_after((void *)&a), W, 0); } \
  X int w##execlpe(const T *f, const T *a, ...) { return start(2, f, (void *)&a, env_after((void *)&a), W, 1); } \
  X int w##execv(const T *f, const void *a) { return start(2, f, a, NULL, W, 0); } \
  X int w##execvp(const T *f, const void *a) { return start(2, f, a, NULL, W, 1); } \
  X int w##execve(const T *f, const void *a, const void *e) { return start(2, f, a, e, W, 0); } \
  X int w##execvpe(const T *f, const void *a, const void *e) { return start(2, f, a, e, W, 1); }
FAMILY(_, char, 0)
FAMILY(_w, wch, 1)
X int _cwait(int *st, int h, int a) { u32 c; if (h == -1 || !h || WaitForSingleObject((void *)h, ~0u)) { *_errno() = 10; return -1; } GetExitCodeProcess((void *)h, &c); if (st) *st = c; CloseHandle((void *)h); return h; }
