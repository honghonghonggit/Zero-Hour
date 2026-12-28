// COM의 바탕: 이름표(GUID), 메모리, 바이트 흐름, 물건 만들기.
// 가짜 PC에는 윈도우가 갖고 있는 COM 물건이 없다. 프로그램이 스스로 등록한 것만 만들 수 있다.
#include "com.h"
// from advapi32.dll
u32 K RegOpenKeyExW(u32, const wch *, u32, u32, uptr *);
u32 K RegQueryValueExW(u32, const wch *, u32 *, u32 *, void *, u32 *);
u32 K RegCloseKey(u32);
// from kernel32.dll
void *K GlobalReAlloc(void *, u32, u32);

enum { NO_CLASS = 0x80040154, NOT_FOUND_ = 0x80030002, BAD_FUNC = 0x80030001 };

// ---- 이름표 ----

static wch hex(u32 v) { v &= 15; return v < 10 ? '0' + v : 'A' + v - 10; }
int API StringFromGUID2(const Guid *g, wch *s, int cap) {
  static const i8 AT[] = {3, 2, 1, 0, -1, 5, 4, -1, 7, 6, -1, 8, 9, -1, 10, 11, 12, 13, 14, 15};
  if (cap < 39) return 0;
  *s++ = '{';
  for (u32 i = 0; i < countof(AT); i++) if (AT[i] < 0) *s++ = '-'; else { u8 b = ((const u8 *)g)[AT[i]]; *s++ = hex(b >> 4); *s++ = hex(b); }
  *s++ = '}'; *s = 0;
  return 39;
}
u32 API StringFromCLSID(const Guid *g, wch **o) { *o = alloc(78); StringFromGUID2(g, *o, 39); return 0; }
u32 API StringFromIID(const Guid *g, wch **o) { return StringFromCLSID(g, o); }
static int nib(wch c) { return c >= '0' && c <= '9' ? c - '0' : low(c) >= 'a' && low(c) <= 'f' ? low(c) - 'a' + 10 : -1; }
static int parse(const wch *s, Guid *g) {
  static const i8 AT[] = {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15};
  if (*s++ != '{') return 0;
  for (int i = 0; i < 16; i++) {
    if ((i == 4 || i == 6 || i == 8 || i == 10) && *s++ != '-') return 0;
    int a = nib(s[0]), b = a < 0 ? -1 : nib(s[1]);
    if (b < 0) return 0;
    ((u8 *)g)[AT[i]] = a << 4 | b; s += 2;
  }
  return s[0] == '}' && !s[1];
}
static int reg_text(const wch *a, const wch *b, const wch *c, wch *o) {
  wch k[300]; int n = 0; uptr h; u32 cap = 520, t;
  for (const wch *p[] = {a, b, c}, **q = p; q < p + 3; q++) for (const wch *s = *q; *s && n < 299; s++) k[n++] = *s;
  k[n] = 0;
  if (RegOpenKeyExW(0x80000000, k, 0, 0x20019, &h)) return 0;
  u32 e = RegQueryValueExW(h, NULL, NULL, &t, o, &cap);
  RegCloseKey(h);
  return !e;
}
u32 API CLSIDFromProgID(const wch *s, Guid *g) { wch t[261]; memset(g, 0, 16); return reg_text(s, L"\\CLSID", L"", t) && parse(t, g) ? 0 : 0x800401f3; }
u32 API CLSIDFromProgIDEx(const wch *s, Guid *g) { return CLSIDFromProgID(s, g); }
u32 API ProgIDFromCLSID(const Guid *g, wch **o) { wch k[40], t[261]; *o = NULL; StringFromGUID2(g, k, 40); if (!reg_text(L"CLSID\\", k, L"\\ProgID", t)) return NO_CLASS; *o = copy_of(t); return 0; }
u32 API CLSIDFromString(const wch *s, Guid *g) { if (!s) { memset(g, 0, 16); return 0; } if (parse(s, g)) return 0; return *s == '{' ? 0x800401f3 : CLSIDFromProgID(s, g); }
u32 API IIDFromString(const wch *s, Guid *g) { if (!s) { memset(g, 0, 16); return 0; } return parse(s, g) ? 0 : BAD_ARG; }
int API IsEqualGUID(const Guid *a, const Guid *b) { return guid_eq(a, b); }

// ---- 메모리 ----

void *API CoTaskMemAlloc(u32 n) { return HeapAlloc(NULL, 0, n); }
void API CoTaskMemFree(void *p) { release(p); }
void *API CoTaskMemRealloc(void *p, u32 n) { if (!n && p) { release(p); return NULL; } return p ? HeapReAlloc(NULL, 0, p, n) : CoTaskMemAlloc(n); }
static u32 STD forever(void *o) { return 1; }
static u32 STD mem_ask(void *o, const Guid *g, void **r) { *r = NULL; if (!guid_eq(g, &OLE_GUID(0)) && !guid_eq(g, &OLE_GUID(2))) return NO_FACE; *r = o; return 0; }
static void *STD mem_new(void *o, u32 n) { return CoTaskMemAlloc(n); }
static void *STD mem_more(void *o, void *p, u32 n) { return CoTaskMemRealloc(p, n); }
static void STD mem_free(void *o, void *p) { release(p); }
static u32 STD mem_size(void *o, void *p) { return p ? GlobalSize(p) : ~0u; }
static int STD mem_mine(void *o, void *p) { return -1; }
static void STD mem_tidy(void *o) {}
static void *MEM_VT[] = {mem_ask, forever, forever, mem_new, mem_more, mem_free, mem_size, mem_mine, mem_tidy};
static void **the_malloc = MEM_VT;
u32 API CoGetMalloc(u32 k, void **o) { *o = &the_malloc; return 0; }

// ---- 메모리 위의 바이트 흐름 ----

typedef struct { Obj o; void *mem; u32 size, at; int own; } Flow;
static void *FLOW_VT[];
static Flow *flow(void *mem, u32 size, int own) { Flow *f = alloc(sizeof *f); f->o = (Obj){FLOW_VT, 1}; f->mem = mem; f->size = size; f->own = own; return f; }
static u32 STD flow_ask(Flow *f, const Guid *g, void **o) {
  static const Guid SEQ = {0x0c733a30, 0x2a1c, 0x11ce, {0xad, 0xe5, 0, 0xaa, 0, 0x44, 0x77, 0x3d}};
  *o = NULL;
  if (!guid_eq(g, &OLE_GUID(0)) && !guid_eq(g, &OLE_GUID(0xc)) && !guid_eq(g, &SEQ)) return NO_FACE;
  *o = f; f->o.refs++;
  return 0;
}
static u32 STD flow_drop(Flow *f) { if (--f->o.refs) return f->o.refs; if (f->own) GlobalFree(f->mem); release(f); return 0; }
static u32 STD flow_read(Flow *f, void *to, u32 n, u32 *got) {
  u32 left = f->at < f->size ? f->size - f->at : 0;
  if (n > left) n = left;
  if (n) memcpy(to, (u8 *)GlobalLock(f->mem) + f->at, n);
  f->at += n;
  if (got) *got = n;
  return 0;
}
static u32 STD flow_resize(Flow *f, u64 n) {
  if (n > 0x7fffffff) return 0x80030070;
  if (n > GlobalSize(f->mem)) { void *m = GlobalReAlloc(f->mem, (u32)n + (u32)n / 2 + 64, 0x42); if (!m) return 0x80030008; f->mem = m; }
  f->size = n;
  return 0;
}
static u32 STD flow_write(Flow *f, const void *b, u32 n, u32 *put) {
  if (put) *put = 0;
  if (f->at + n > f->size) { u32 e = flow_resize(f, (u64)f->at + n); if (e) return e; }
  if (n) memcpy((u8 *)GlobalLock(f->mem) + f->at, b, n);
  f->at += n;
  if (put) *put = n;
  return 0;
}
static u32 STD flow_seek(Flow *f, i64 to, u32 from, u64 *o) {
  if (from > 2) return 0x80030009;
  i64 at = to + (from == 1 ? f->at : from == 2 ? f->size : 0);
  if (at < 0 || at > 0x7fffffff) return 0x80030019;
  f->at = at;
  if (o) *o = at;
  return 0;
}
static u32 STD flow_copy(Flow *f, void *to, u64 n, u64 *r, u64 *w) {
  u32 left = f->at < f->size ? f->size - f->at : 0, done = 0;
  if (n < left) left = n;
  u32 e = CALL_(to, 4, (u8 *)GlobalLock(f->mem) + f->at, left, &done);
  f->at += left;
  if (r) *r = left;
  if (w) *w = done;
  return e;
}
static u32 STD flow_ok(Flow *f, u32 k) { return 0; }
static u32 STD flow_revert(Flow *f) { return 0; }
static u32 STD flow_lock(Flow *f, u64 a, u64 n, u32 k) { return BAD_FUNC; }
static u32 STD flow_stat(Flow *f, u32 *s, u32 k) { memset(s, 0, PICK(72, 80)); s[PICK(1, 2)] = 2; s[PICK(2, 4)] = f->size; return 0; } // 2 = 흐름
static u32 STD flow_clone(Flow *f, Flow **o) { Flow *c = flow(f->mem, f->size, 0); c->at = f->at; *o = c; return 0; }
static void *FLOW_VT[] = {flow_ask, com_add, flow_drop, flow_read, flow_write, flow_seek, flow_resize, flow_copy, flow_ok, flow_revert, flow_lock, flow_lock, flow_stat, flow_clone};
u32 API CreateStreamOnHGlobal(void *mem, int own, void **o) { u32 n = mem ? GlobalSize(mem) : 0; *o = flow(mem ? mem : GlobalAlloc(0x42, 64), n, own || !mem); return 0; }
u32 API GetHGlobalFromStream(Flow *f, void **o) { if (f->o.vt != FLOW_VT) return BAD_ARG; *o = f->mem; return 0; }

// ---- 물건 만들기 ----

typedef struct Factory { struct Factory *next; Guid g; void *f; } Factory;
static Factory *factories;
u32 API CoRegisterClassObject(const Guid *g, void *f, u32 where, u32 how, u32 *id) { Factory *n = alloc(sizeof *n); n->next = factories; n->g = *g; n->f = f; CALL_(f, 1); factories = n; *id = (u32)n; return 0; }
u32 API CoRevokeClassObject(u32 id) { for (Factory **p = &factories; *p; p = &(*p)->next) if ((u32)*p == id) { Factory *f = *p; *p = f->next; com_drop(f->f); release(f); return 0; } return BAD_ARG; }
u32 API CoResumeClassObjects(void) { return 0; }
u32 API CoSuspendClassObjects(void) { return 0; }
u32 API CoGetClassObject(const Guid *g, u32 where, void *server, const Guid *face, void **o) {
  *o = NULL;
  for (Factory *f = factories; f; f = f->next) if (guid_eq(g, &f->g)) return CALL_(f->f, 0, face, o);
  wch k[40], path[261];
  StringFromGUID2(g, k, 40);
  int sound = g->a == 0x47d4d946 || g->a == 0x3901cc3f; // DirectSound, DirectSound8
  int wic = g->a == 0xcacaf262 || g->a == 0x317d06e8; // 그림 읽기
  int own = !sound && !wic && !reg_text(L"CLSID\\", k, L"\\InprocServer32", path); // 등록된 적이 없으면 셸이 늘 가지고 있는 것인지 본다
  if (own && g->a != 0x21401 && g->a != 0x21400 && g->a != 0x56fdf344 && g->a != 0x4657278a && g->a != 0xbb2763) return NO_CLASS;
  if (own) memcpy(path, L"shell32.dll", 24);
  if (sound) memcpy(path, L"dsound.dll", 22);
  if (wic) memcpy(path, L"windowscodecs.dll", 36);
  u32 lib = LoadLibraryW(path), get = lib ? GetProcAddress(lib, "DllGetClassObject") : 0;
  return get ? ((u32 (STD *)())get)(g, face, o) : NO_CLASS;
}
static const Guid UNKNOWN_ = OLE_GUID(0);
#include "ole_audio.h"
#include "ole_winrt.h"
u32 API CoCreateInstance(const Guid *g, void *outer, u32 where, const Guid *face, void **o) {
  void *f; Guid make = OLE_GUID(1);
  if (!o) return BAD_POINTER;
  *o = NULL;
  if (guid_eq(g, &AUDIO)) return audio_new(face, o);
  u32 e = CoGetClassObject(g, where, NULL, &make, &f);
  if (e) return e;
  e = CALL_(f, 3, outer, face, o);
  com_drop(f);
  return e;
}
typedef struct { const Guid *g; void *p; u32 e; } Multi;
u32 API CoCreateInstanceEx(const Guid *g, void *outer, u32 where, void *server, u32 n, Multi *q) {
  Guid any = OLE_GUID(0); void *u; u32 ok = 0, e = CoCreateInstance(g, outer, where, &any, &u);
  for (u32 i = 0; i < n; i++) { q[i].p = NULL; q[i].e = e ? e : CALL_(u, 0, q[i].g, &q[i].p); ok += !q[i].e; }
  if (e) return e;
  com_drop(u);
  return ok == n ? 0 : ok ? 0x00080012 : NO_FACE;
}
// 물건을 다른 스레드로 넘기기. 스레드들이 한 주소 공간에 있으니 주소를 흐름에 적어 넘긴다.
u32 API CoMarshalInterThreadInterfaceInStream(const Guid *g, void *u, void **o) { void *p, *s; u32 e = CALL_(u, 0, g, &p); if (e) return e; CreateStreamOnHGlobal(NULL, 1, &s); CALL_(s, 4, &p, sizeof p, NULL); stream_seek(s, 0, 0); *o = s; return 0; }
u32 API CoGetInterfaceAndReleaseStream(void *s, const Guid *g, void **o) { void *p = NULL; stream_read(s, &p, sizeof p); com_drop(s); *o = NULL; if (!p) return FAILED_; u32 e = CALL_(p, 0, g, o); com_drop(p); return e; }
u32 API CoDisconnectObject(void *u, u32 r) { return 0; }
u32 API CoAllowSetForegroundWindow(void *u, void *r) { return 0; }
u32 API CoSetProxyBlanket(void *p, u32 a, u32 b, void *c, u32 d, u32 e, void *f, u32 g) { return 0; }
u32 API CoGetApartmentType(u32 *a, u32 *b) { *a = 3; *b = 0; return 0; }
u32 API CoGetCurrentProcess(void) { return GetCurrentThreadId(); }
u32 API CoWaitForMultipleHandles(u32 f, u32 ms, u32 n, const uptr *h, u32 *i) { *i = WaitForMultipleObjects(n, h, f & 1, ms); return *i == 0x102 ? 0x80010115 : 0; }
static void *error_info;
u32 API OleRun(void *u) { return 0; }

// ---- 속성 값, 메뉴, 저장소 ----

typedef struct { u16 vt, r[3]; union { void *p; struct { u32 n; void *v; } c; }; } Prop;
u32 API PropVariantClear(Prop *p) {
  if (!p) return 0;
  switch (p->vt) {
    case 8: if (p->p) release((u32 *)p->p - 1); break;
    case 30: case 31: case 72: case 71: release(p->p); break; // 글자와 GUID는 COM 메모리에 있다
    case 9: case 13: case 66: case 67: case 68: case 69: com_drop(p->p); break;
    case 65: release(p->c.v); break;
    default: if (p->vt & 0x1000) { if ((p->vt & 0xfff) == 30 || (p->vt & 0xfff) == 31) for (u32 i = 0; i < p->c.n; i++) release(((void **)p->c.v)[i]); release(p->c.v); }
  }
  memset(p, 0, sizeof *p);
  return 0;
}
u32 API PropVariantCopy(Prop *d, const Prop *s) { *d = *s; if ((s->vt == 31) && s->p) d->p = copy_of(s->p); else if (s->vt == 13 && s->p) CALL_(s->p, 1); return 0; }
u32 API FreePropVariantArray(u32 n, Prop *p) { while (n--) PropVariantClear(p++); return 0; }
void *API OleDuplicateData(void *h, u16 f, u32 k) { u32 n = GlobalSize(h); void *d = GlobalAlloc(k ? k : 2, n); if (d) memcpy(GlobalLock(d), GlobalLock(h), n); return d; }
/** 매체의 종류에 맞게 치운다. 1 메모리, 4 흐름, 8 저장소 */
void API ReleaseStgMedium(struct { u32 kind; void *v, *owner; } *m) { if (m->owner) com_drop(m->owner); else if (m->kind == 1) GlobalFree(m->v); else if (m->kind == 4 || m->kind == 8) com_drop(m->v); else if (m->kind == 2) release(m->v); m->kind = 0; m->owner = NULL; }
void *API OleCreateMenuDescriptor(u32 menu, void *w) { return GlobalAlloc(0x42, 32); }
u32 API OleSetMenuDescriptor(void *d, u32 a, u32 b, void *f, void *o) { return 0; }
u32 API OleDestroyMenuDescriptor(void *d) { GlobalFree(d); return 0; }
int API IsAccelerator(u32 a, int n, void *m, u16 *c) { return 0; }
u32 API OleTranslateAccelerator(void *f, void *i, void *m) { return S_FALSE; }
u32 API CreateILockBytesOnHGlobal(void *m, int own, void **o) { *o = NULL; return NOT_IMPL; }
u32 API StgCreateDocfileOnILockBytes(void *b, u32 m, u32 r, void **o) { *o = NULL; return NOT_IMPL; }
u32 API StgCreateStorageEx(const wch *n, u32 m, u32 f, u32 a, void *op, void *sd, const Guid *g, void **o) { *o = NULL; return NOT_IMPL; }
u32 API StgCreateDocfile(const wch *n, u32 m, u32 r, void **o) { *o = NULL; return NOT_IMPL; }
u32 API StgOpenStorageEx(const wch *n, u32 m, u32 f, u32 a, void *op, void *sd, const Guid *g, void **o) { *o = NULL; return NOT_FOUND_; }
u32 API StgIsStorageFile(const wch *n) { return GetFileAttributesW(n) == ~0u ? NOT_FOUND_ : S_FALSE; }
#include "ole_clip.h"
int API DllMain(void *h, u32 why, void *r) { return 1; }
