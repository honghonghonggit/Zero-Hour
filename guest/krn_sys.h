// kernel32의 나머지: 프로그램 꼬리표(매니페스트), 메모리 훑기, 나라 정보, 직렬 포트와 테이프, 옛 파일 함수
#pragma once
u32 K SetFilePointer(void *, int, int *, u32);
int K GetComputerNameExW(u32, wch *, u32 *);
int K GetVolumeNameForVolumeMountPointW(const wch *, wch *, u32);
int K TerminateProcess(void *, u32);

static int lost(u32 e) { SetLastError(e); return 0; }

// ---- 꼬리표(활성화 문맥). 어느 판의 DLL을 쓸지 적은 것인데, 가짜 PC에는 판이 하나뿐이라 고를 일이 없다 ----

typedef struct { u32 magic, ref; } ActCtx;
#define ACT 0x31435441
static ActCtx *act_new(void) { ActCtx *a = alloc(sizeof *a); a->magic = ACT; a->ref = 1; return a; }
void *API CreateActCtxW(const u32 *d) { if (!d || d[0] < 16) { SetLastError(87); return (void *)-1; } return act_new(); }
void *API CreateActCtxA(const u32 *d) { return CreateActCtxW(d); }
void API AddRefActCtx(ActCtx *a) { if ((int)a > 0 && a->magic == ACT) a->ref++; }
void API ReleaseActCtx(ActCtx *a) { if ((int)a > 0 && a->magic == ACT && !--a->ref) { a->magic = 0; release(a); } }
int API ActivateActCtx(void *a, uptr *cookie) { if (!cookie) return lost(87); *cookie = 0x10000001; return 1; }
int API DeactivateActCtx(u32 flags, uptr cookie) { return 1; }
int API ZombifyActCtx(void *a) { return 1; }
int API GetCurrentActCtx(void **out) { if (!out) return lost(87); *out = NULL; return 1; }
int API QueryActCtxW(u32 flags, void *a, void *sub, u32 class, void *out, u32 n, u32 *need) {
  if (class != 1 && class != 5) return lost(1168); // 기본 정보와 실행 권한만. 나머지는 "적힌 것이 없다"
  u32 size = class == 1 ? PICK(8, 16) : 12;
  if (need) *need = size;
  if (n < size) return lost(122);
  memset(out, 0, size);
  if (class == 5) *(u32 *)out = 1; // 부른 사람의 권한 그대로
  return 1;
}
// 비주얼 C++ 2005와 2008의 C 라이브러리는 자기 이름이 꼬리표에 적혀 있는지 여기로 물어보고, 없으면 오류 창을 띄우고 끝낸다.
typedef struct { u32 size, ver; const void *data; u32 len; const void *global; u32 glen; const void *base; u32 total; void *ctx; u32 roster; } Found; // ACTCTX_SECTION_KEYED_DATA
static int find_act(u32 kind, const wch *name, Found *out) {
  if (!out || out->size < PICK(36, 64) || !name) return lost(87);
  if (kind != 2 || !GetModuleHandleW(name)) return lost(14007); // ERROR_SXS_KEY_NOT_FOUND
  static const struct { u32 size, flags, total, paths, off; } data = {20, 2, 0, 0, 0};
  u32 n = out->size;
  memset(&out->ver, 0, n - 4);
  out->ver = 1; out->data = out->base = &data; out->len = out->total = sizeof data; out->roster = 1;
  return 1;
}
int API FindActCtxSectionStringW(u32 flags, const void *ext, u32 kind, const wch *name, Found *out) { return find_act(kind, name, out); }
int API FindActCtxSectionStringA(u32 flags, const void *ext, u32 kind, const char *name, Found *out) { wch *w = widen(name, -1); int r = find_act(kind, w, out); release(w); return r; }
int API FindActCtxSectionGuid(u32 flags, const void *ext, u32 kind, const void *g, u32 *out) { return lost(14007); }

// ---- 메모리와 프로그램 ----

int API HeapWalk(void *h, void *entry) { return lost(259); } // 더 볼 조각이 없다
u32 API GetProcessHeaps(u32 n, void **out) { if (n) out[0] = (void *)0x300000; return 1; }
int API IsProcessInJob(void *p, void *job, int *out) { *out = 0; return 1; }
void API RaiseFailFastException(Rec *r, Context *c, u32 flags) { TerminateProcess((void *)-1, r ? r->code : 0xC0000602); }

// ---- 디스크, 컴퓨터 이름, 나라 ----

int API GetVolumePathNamesForVolumeNameW(const wch *vol, wch *out, u32 cap, u32 *need) {
  wch mine[64];
  if (!GetVolumeNameForVolumeMountPointW(L"C:\\", mine, 64)) return 0;
  for (u32 i = 0; mine[i] || vol[i]; i++) if (mine[i] != vol[i]) return lost(2);
  if (need) *need = 5;
  if (cap < 5) return lost(234);
  memcpy(out, L"C:\\\0", 10);
  return 1;
}
int API GetVolumePathNamesForVolumeNameA(const char *vol, char *out, u32 cap, u32 *need) {
  wch *w = widen(vol, -1), b[8]; int r = GetVolumePathNamesForVolumeNameW(w, b, cap < 8 ? cap : 8, need); release(w);
  if (r) narrow(out, b, 5);
  return r;
}
int API GetComputerNameExA(u32 kind, char *out, u32 *n) {
  wch b[64]; u32 k = 64;
  if (!GetComputerNameExW(kind, b, &k)) return 0;
  if (*n <= k) { *n = k + 1; return lost(234); }
  narrow(out, b, k + 1); *n = k;
  return 1;
}
int API SetComputerNameExW(u32 kind, const wch *n) { return lost(5); }
int API SetComputerNameExA(u32 kind, const char *n) { return lost(5); }
u32 API GetUserGeoID(u32 class) { return class == 16 ? 244 : 39070; } // 미국. 화면에 쓸 말과 맞춘다
int API SetUserGeoID(u32 id) { return 1; }
int API GetGeoInfoW(u32 id, u32 type, wch *out, int cap, u32 lang) {
  static const wch *const V[] = {0, 0, 0, 0, L"US", L"USA", L"0409", L"en-US", L"United States", L"United States of America", 0, 0, L"840"};
  if (id != 244 || type >= countof(V) || !V[type]) return lost(87);
  int n = lenw(V[type]) + 1;
  if (!cap) return n;
  if (cap < n) return lost(122);
  memcpy(out, V[type], 2 * n);
  return n;
}
int API GetGeoInfoA(u32 id, u32 type, char *out, int cap, u32 lang) {
  wch b[64]; int n = GetGeoInfoW(id, type, b, 64, lang);
  if (n && cap) { if (cap < n) return lost(122); narrow(out, b, n); }
  return n;
}
int API EnumSystemGeoID(u32 class, u32 parent, int (STD *f)(u32)) { if (!f) return lost(87); if (class == 16) f(244); return 1; }

typedef struct { u32 digits, zero, group; void *dot, *comma; u32 minus; } NumFmt; // NUMBERFMT
int API GetNumberFormatW(u32 loc, u32 fl, const wch *v, const u32 *fmt, wch *out, int cap);
int API GetCurrencyFormatW(u32 lang, u32 flags, const wch *v, const void *fmt, wch *o, int cap);
static int narrow_out(char *out, int cap, const wch *b, int n) { if (n && cap) { if (cap < n) return lost(122); narrow(out, b, n); } return n; }
int API GetNumberFormatA(u32 lang, u32 fl, const char *v, const NumFmt *fmt, char *out, int cap) {
  NumFmt f; wch b[128], *w = widen(v, -1), *d = NULL, *t = NULL;
  if (fmt) { f = *fmt; f.dot = d = widen(fmt->dot, -1); f.comma = t = widen(fmt->comma, -1); }
  int n = narrow_out(out, cap, b, GetNumberFormatW(lang, fl, w, fmt ? (u32 *)&f : NULL, b, 128));
  release(w); release(d); release(t);
  return n;
}
int API GetCurrencyFormatA(u32 lang, u32 fl, const char *v, const void *fmt, char *out, int cap) {
  wch b[128], *w = widen(v, -1); int n = narrow_out(out, cap, b, GetCurrencyFormatW(lang, fl, w, NULL, b, 128)); release(w); return n;
}

// ---- 직렬 포트와 테이프. 꽂힌 것이 없으니 그런 손잡이가 있을 수 없다 ----

#define NO_PORT(name, ...) int API name(__VA_ARGS__) { return lost(6); }
NO_PORT(SetCommState, void *h, void *d) NO_PORT(GetCommState, void *h, void *d) NO_PORT(SetCommTimeouts, void *h, void *t) NO_PORT(GetCommTimeouts, void *h, void *t)
NO_PORT(SetCommBreak, void *h) NO_PORT(ClearCommBreak, void *h) NO_PORT(ClearCommError, void *h, u32 *e, void *s) NO_PORT(SetCommMask, void *h, u32 m) NO_PORT(GetCommMask, void *h, u32 *m)
NO_PORT(GetCommModemStatus, void *h, u32 *s) NO_PORT(EscapeCommFunction, void *h, u32 f) NO_PORT(PurgeComm, void *h, u32 f) NO_PORT(WaitCommEvent, void *h, u32 *e, void *o) NO_PORT(TransmitCommChar, void *h, u32 c)
NO_PORT(SetupComm, void *h, u32 i, u32 o) NO_PORT(GetCommProperties, void *h, void *p) NO_PORT(GetCommConfig, void *h, void *c, u32 *n) NO_PORT(SetCommConfig, void *h, void *c, u32 n)
int API GetDefaultCommConfigW(const wch *n, void *c, u32 *k) { return lost(87); }
int API GetDefaultCommConfigA(const char *n, void *c, u32 *k) { return lost(87); }
#define NO_TAPE(name, ...) u32 API name(__VA_ARGS__) { return 6; }
NO_TAPE(PrepareTape, void *h, u32 o, int i) NO_TAPE(EraseTape, void *h, u32 t, int i) NO_TAPE(CreateTapePartition, void *h, u32 m, u32 c, u32 s) NO_TAPE(WriteTapemark, void *h, u32 t, u32 c, int i)
NO_TAPE(GetTapeStatus, void *h) NO_TAPE(GetTapeParameters, void *h, u32 o, u32 *n, void *p) NO_TAPE(SetTapeParameters, void *h, u32 o, void *p) NO_TAPE(GetTapePosition, void *h, u32 t, u32 *p, u32 *a, u32 *b) NO_TAPE(SetTapePosition, void *h, u32 m, u32 p, u32 a, u32 b, int i)
static const char *skip_num(const char *s, u32 *v) { u32 n = 0; while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0'; *v = n; return s; }
// "COM1: baud=9600 parity=N data=8 stop=1"이나 "9600,n,8,1"을 설정값으로 바꾼다. 포트가 없어도 글자는 읽을 수 있다
int API BuildCommDCBA(const char *s, u32 *dcb) {
  u8 *b = (u8 *)dcb; int at = 0; u32 v;
  for (const char *c = s; *c; c++) if (*c == ':') { s = c + 1; break; }
  for (; *s; at++) {
    while (*s == ' ' || *s == ',') s++;
    if (!*s) break;
    int key = at;
    for (const char *c = s; *c && *c != ' ' && *c != ','; c++) if (*c == '=') { key = (*s | 32) == 'b' ? 0 : (*s | 32) == 'p' ? 1 : (*s | 32) == 'd' ? 2 : (*s | 32) == 's' ? 3 : 9; s = c + 1; break; }
    if (key == 1) { u8 p = *s | 32; b[19] = p == 'o' ? 1 : p == 'e' ? 2 : p == 'm' ? 3 : p == 's' ? 4 : 0; }
    else { const char *e = skip_num(s, &v); if (key == 0) dcb[1] = v; if (key == 2) b[18] = v; if (key == 3) b[20] = v == 2 ? 2 : *e == '.' ? 1 : 0; }
    while (*s && *s != ' ' && *s != ',') s++;
  }
  dcb[2] |= 1;
  return 1;
}
int API BuildCommDCBW(const wch *s, u32 *dcb) { char b[128]; u32 n = lenw(s) + 1; if (n > 128) return lost(87); narrow(b, s, n); return BuildCommDCBA(b, dcb); }

// ---- 16비트 시절의 파일 함수 ----

u32 API _lread(void *h, void *p, u32 n) { u32 got; return ReadFile(h, p, n, &got, NULL) ? got : ~0u; }
u32 API _lwrite(void *h, const void *p, u32 n) { u32 put; return WriteFile(h, p, n, &put, NULL) ? put : ~0u; }
u32 API _hread(void *h, void *p, u32 n) { return _lread(h, p, n); }
u32 API _hwrite(void *h, const void *p, u32 n) { return _lwrite(h, p, n); }
u32 API _llseek(void *h, int at, u32 from) { return SetFilePointer(h, at, NULL, from); }
