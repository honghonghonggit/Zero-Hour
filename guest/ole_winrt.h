// WinRT의 문턱. 윈도우 8부터 있는 새 부품들(알림, 카메라, 공유)은 이름으로 공장을 불러 만드는데, 가짜 PC에는 그 부품이
// 하나도 없다. 그래도 문자열과 준비 함수는 제대로 된다: 프로그램은 먼저 준비하고, 공장이 없다는 답(등록 안 됨)을 받으면 옛 길로 간다.

#define NO_CLASS 0x80040154u
// 앞에서 셈이 0이면 프로그램이 준 자리를 빌려 쓴 것(참조)이라 지우지 않는다. 글은 text가 가리킨다
typedef struct { u32 refs, len; const wch *text; wch own[]; } Hstr;

u32 API RoInitialize(u32 kind) { (void)kind; return 0; } // CoInitializeEx와 같다. 준비할 것이 없다
void API RoUninitialize(void) {}
u32 API RoGetActivationFactory(Hstr *name, const Guid *id, void **out) { (void)name, (void)id; if (!out) return 0x80070057; *out = NULL; return NO_CLASS; }
u32 API RoActivateInstance(Hstr *name, void **out) { (void)name; if (!out) return 0x80070057; *out = NULL; return NO_CLASS; }
u32 API RoRegisterActivationFactories(Hstr **names, void **make, u32 n, uptr *cookie) { (void)names, (void)make, (void)n; if (cookie) *cookie = 1; return 0; }
void API RoRevokeActivationFactories(uptr cookie) { (void)cookie; }
u32 API RoGetApartmentIdentifier(u64 *id) { *id = GetCurrentThreadId(); return 0; }
u32 API RoRegisterForApartmentShutdown(void *back, u64 *id, uptr *cookie) { (void)back; if (id) *id = GetCurrentThreadId(); if (cookie) *cookie = 1; return 0; }
u32 API RoUnregisterForApartmentShutdown(uptr cookie) { (void)cookie; return 0; }
int API RoOriginateError(u32 hr, Hstr *s) { (void)s; return hr >> 31; }
int API RoOriginateErrorW(u32 hr, u32 n, const wch *s) { (void)n, (void)s; return hr >> 31; }
int API RoOriginateLanguageException(u32 hr, Hstr *s, void *e) { (void)s, (void)e; return hr >> 31; }
int API RoTransformError(u32 was, u32 now, Hstr *s) { (void)s; return was != now; }
u32 API GetRestrictedErrorInfo(void **out) { *out = NULL; return 1; }
u32 API SetRestrictedErrorInfo(void *e) { (void)e; return 0; }

static Hstr *hstr(const wch *s, u32 n) { Hstr *h = alloc(sizeof *h + (n + 1) * 2); if (h) { h->refs = 1; h->len = n; h->text = h->own; if (s) memcpy(h->own, s, n * 2); } return h; }
// 빈 글은 늘 NULL이다. 프로그램은 NULL도 멀쩡한 문자열로 다룬다
u32 API WindowsCreateString(const wch *s, u32 n, Hstr **out) { if (!out) return 0x80070057; *out = NULL; if (!n) return 0; if (!s) return 0x80004003; return (*out = hstr(s, n)) ? 0 : 0x8007000e; }
u32 API WindowsCreateStringReference(const wch *s, u32 n, Hstr *head, Hstr **out) { if (!out || !head) return 0x80070057; *out = NULL; if (!n) return 0; if (!s) return 0x80004003; if (s[n]) return 0x80000017; head->refs = 0; head->len = n; head->text = s; *out = head; return 0; }
u32 API WindowsDeleteString(Hstr *h) { if (h && h->refs && !--h->refs) release(h); return 0; }
u32 API WindowsDuplicateString(Hstr *h, Hstr **out) { if (!out) return 0x80070057; if (h && !h->refs) return (*out = hstr(h->text, h->len)) ? 0 : 0x8007000e; if (h) h->refs++; *out = h; return 0; }
u32 API WindowsGetStringLen(Hstr *h) { return h ? h->len : 0; }
const wch *API WindowsGetStringRawBuffer(Hstr *h, u32 *n) { if (n) *n = h ? h->len : 0; return h ? h->text : L""; }
int API WindowsIsStringEmpty(Hstr *h) { return !h || !h->len; }
u32 API WindowsStringHasEmbeddedNull(Hstr *h, int *yes) { *yes = 0; for (u32 i = 0; h && i < h->len; i++) if (!h->text[i]) *yes = 1; return 0; }
u32 API WindowsCompareStringOrdinal(Hstr *a, Hstr *b, int *out) {
  u32 n = WindowsGetStringLen(a), m = WindowsGetStringLen(b), i = 0; while (i < n && i < m && a->text[i] == b->text[i]) i++;
  *out = i < n && i < m ? (a->text[i] < b->text[i] ? -1 : 1) : n < m ? -1 : n > m; return 0;
}
u32 API WindowsConcatString(Hstr *a, Hstr *b, Hstr **out) {
  u32 n = WindowsGetStringLen(a), m = WindowsGetStringLen(b); *out = NULL; if (!(n + m)) return 0;
  if (!(*out = hstr(NULL, n + m))) return 0x8007000e;
  if (n) memcpy((*out)->own, a->text, n * 2); if (m) memcpy((*out)->own + n, b->text, m * 2); return 0;
}
u32 API WindowsSubstringWithSpecifiedLength(Hstr *h, u32 at, u32 n, Hstr **out) { if (at + n < at || at + n > WindowsGetStringLen(h)) return 0x8000000b; return WindowsCreateString(h ? h->text + at : NULL, n, out); }
u32 API WindowsSubstring(Hstr *h, u32 at, Hstr **out) { u32 n = WindowsGetStringLen(h); return at > n ? 0x8000000b : WindowsSubstringWithSpecifiedLength(h, at, n - at, out); }
// 글을 바로 써 넣을 자리를 먼저 받고 나중에 문자열로 삼는 길. 손잡이와 문자열이 같은 물건이다
u32 API WindowsPreallocateStringBuffer(u32 n, wch **text, Hstr **out) { Hstr *h = hstr(NULL, n); if (!h) return 0x8007000e; *text = h->own; *out = h; return 0; }
u32 API WindowsPromoteStringBuffer(Hstr *h, Hstr **out) { if (h && !h->len) { release(h); h = NULL; } *out = h; return 0; }
u32 API WindowsDeleteStringBuffer(Hstr *h) { return WindowsDeleteString(h); }
