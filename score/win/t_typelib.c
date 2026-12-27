// 형 설명서(.tlb)를 읽고, 레지스트리에 올렸다 내리고, 설명만 보고 이름으로 함수를 불러 본다.
#define COBJMACROS
#define _WIN32_WINNT 0x601
#include <windows.h>
#include <oleauto.h>
#include <stdio.h>
#include "typelib_dump.h"
#ifdef _WIN64
#define SYM ""
#else
#define SYM "_"
#endif
__asm__(".section .rdata\n" SYM "tlb: .incbin \"t_typelib.tlb\"\n" SYM "tlb_end:\n.text");
extern const char tlb[], tlb_end[];

// ---- 부를 물건 ----
typedef struct Shape { const void *vt; int refs; long items[4]; int tint; BSTR name; } Shape;
static const IID SHAPE = {0x5a480002, 0, 0x4000, {0x80, 0, 0, 0, 0, 0, 0, 1}};
static ITypeInfo *type;
#define S __stdcall
static HRESULT S ask(Shape *s, REFIID g, void **o) { if (IsEqualGUID(g, &SHAPE) || IsEqualGUID(g, &IID_IUnknown) || IsEqualGUID(g, &IID_IDispatch)) { *o = s; s->refs++; return 0; } *o = 0; return E_NOINTERFACE; }
static ULONG S add(Shape *s) { return ++s->refs; }
static ULONG S rel(Shape *s) { return --s->refs; }
static HRESULT S cnt(Shape *s, UINT *n) { *n = 1; return 0; }
static HRESULT S inf(Shape *s, UINT i, LCID l, ITypeInfo **o) { *o = type; ITypeInfo_AddRef(type); return 0; }
static HRESULT S ids(Shape *s, REFIID g, LPOLESTR *n, UINT k, LCID l, DISPID *o) { return DispGetIDsOfNames(type, n, k, o); }
static HRESULT S inv(Shape *s, DISPID id, REFIID g, LCID l, WORD f, DISPPARAMS *p, VARIANT *r, EXCEPINFO *e, UINT *a) { return DispInvoke(s, type, id, f, p, r, e, a); }
static HRESULT S Add(Shape *s, long a, short b, long *r) { *r = a + b; return 0; }
static HRESULT S getName(Shape *s, BSTR *r) { *r = SysAllocString(s->name); return 0; }
static HRESULT S putName(Shape *s, BSTR n) { SysFreeString(s->name); s->name = SysAllocString(n); return 0; }
static HRESULT S Mix(Shape *s, double d, float f, VARIANT v, VARIANT_BOOL b, long n, double *r) { printf("  Mix %g %g ", d, f); val(&v); printf(" %d %ld\n", b, n); *r = d + f + n; return 0; }
static HRESULT S Fail(Shape *s, long code) {
  ICreateErrorInfo *c; IErrorInfo *e; if (code == 5) { CreateErrorInfo(&c); ICreateErrorInfo_SetDescription(c, L"on purpose"); ICreateErrorInfo_SetSource(c, L"Shape"); ICreateErrorInfo_QueryInterface(c, &IID_IErrorInfo, (void **)&e); SetErrorInfo(0, e); IErrorInfo_Release(e); ICreateErrorInfo_Release(c); }
  return code ? 0x80040200 + code : S_FALSE;
}
static HRESULT S Swap(Shape *s, long *a, BSTR *t) { *a = -*a; SysFreeString(*t); *t = SysAllocString(L"changed"); return 0; }
static HRESULT S Opt(Shape *s, long a, VARIANT o, VARIANT *r) { printf("  Opt %ld ", a); val(&o); puts(""); V_VT(r) = VT_R8; V_R8(r) = a / 2.0; return 0; }
static HRESULT S getTint(Shape *s, int *c) { *c = s->tint; return 0; }
static HRESULT S putTint(Shape *s, int c) { s->tint = c; return 0; }
static HRESULT S Self(Shape *s, Shape **o) { *o = s; s->refs++; return 0; }
static HRESULT S getItem(Shape *s, long i, long *v) { *v = s->items[i & 3]; return 0; }
static HRESULT S putItem(Shape *s, long i, long v) { s->items[i & 3] = v; return 0; }
static HRESULT S Money(Shape *s, CY c, DATE d, BSTR t, BSTR *r) { WCHAR b[99]; wsprintfW(b, L"%d %d %ls", (int)c.int64, (int)(d * 100), t); *r = SysAllocString(b); return 0; }
static const void *VT[] = {ask, add, rel, cnt, inf, ids, inv, Add, getName, putName, Mix, Fail, Swap, Opt, getTint, putTint, Self, getItem, putItem, Money};

static VARIANT I(long n) { VARIANT v; V_VT(&v) = VT_I4; V_I4(&v) = n; return v; }
static VARIANT D(double n) { VARIANT v; V_VT(&v) = VT_R8; V_R8(&v) = n; return v; }
static VARIANT T(const WCHAR *s) { VARIANT v; V_VT(&v) = VT_BSTR; V_BSTR(&v) = SysAllocString(s); return v; }
static VARIANT B(int n) { VARIANT v; V_VT(&v) = VT_BOOL; V_BOOL(&v) = n ? -1 : 0; return v; }
static VARIANT N(void) { VARIANT v; V_VT(&v) = VT_ERROR; V_ERROR(&v) = DISP_E_PARAMNOTFOUND; return v; }
static void call(IDispatch *d, const char *what, const WCHAR *name, int flags, int named, int n, ...) {
  VARIANT a[9], r; EXCEPINFO e; UINT bad = 99; DISPID id, put = DISPID_PROPERTYPUT; va_list l; va_start(l, n); for (int i = n; i--;) a[i] = va_arg(l, VARIANT); va_end(l); // 인자는 거꾸로 담는다
  memset(&e, 0, sizeof e); VariantInit(&r); HRESULT h = IDispatch_GetIDsOfNames(d, &IID_NULL, (LPOLESTR *)&name, 1, 0x409, &id); if (h) { printf("%s 이름 %x\n", what, (int)h); return; }
  DISPPARAMS p = {a, named ? &put : 0, n, named}; h = IDispatch_Invoke(d, id, &IID_NULL, 0x409, flags, &p, &r, &e, &bad);
  printf("%s: %x ", what, (int)h); val(&r); if (h == DISP_E_EXCEPTION) printf(" 오류 %x \"%ls\" \"%ls\"", (int)e.scode, e.bstrSource ? e.bstrSource : L"-", e.bstrDescription ? e.bstrDescription : L"-"); puts(""); fflush(stdout);
  if (V_VT(&r) != VT_DISPATCH) VariantClear(&r); else IDispatch_Release(V_DISPATCH(&r)); for (int i = 0; i < n; i++) if (!(V_VT(a + i) & VT_BYREF)) VariantClear(a + i);
}
static void key(const char *path) {
  char b[300]; LONG n = 300; HKEY k; LONG r = RegQueryValueA(HKEY_CLASSES_ROOT, path, b, &n); printf("%s = %ld %s\n", path, r, r ? "" : b);
  if (!r && !RegOpenKeyA(HKEY_CLASSES_ROOT, path, &k)) { DWORD m = 300; if (!RegQueryValueExA(k, "Version", 0, 0, (BYTE *)b, &m)) printf("  Version %s\n", b); RegCloseKey(k); }
}
static double S sum(int a, double b, short c) { return a + b + c; }
static float __cdecl half(float x) { return x / 2; }
static LONGLONG S big(LONGLONG x) { return x * 3; }

int main(void) {
  char out[1 << 16]; setvbuf(stdout, out, _IOFBF, sizeof out);
  ITypeLib *l, *m; DWORD k; HRESULT h; CoInitialize(0);
  HANDLE f = CreateFileW(L"t.tlb", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); WriteFile(f, tlb, tlb_end - tlb, &k, 0); CloseHandle(f);
  f = CreateFileW(L"bad.tlb", GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); WriteFile(f, "hello there, not a type library", 31, &k, 0); CloseHandle(f);
  printf("%x\n", (int)LoadTypeLib(L"none.tlb", &l)); printf("%x\n", (int)LoadTypeLib(L"bad.tlb", &l));
  h = LoadTypeLib(L"t.tlb", &l); printf("%x\n", (int)h); if (h) return 1;
  LoadTypeLib(L"t.tlb", &m); printf("같은 것 %d\n", l == m); ITypeLib_Release(m);
  dump(l); fflush(stdout);
  // 이름 찾기
  WCHAR w[40] = L"IShape"; BOOL is; ITypeLib_IsName(l, w, 0, &is); printf("%d %ls\n", is, w); wcscpy(w, L"nothing"); ITypeLib_IsName(l, w, 0, &is); printf("%d\n", is);
  ITypeInfo *t[4]; MEMBERID id[4]; USHORT c = 4; wcscpy(w, L"IShape"); h = ITypeLib_FindName(l, w, 0, t, id, &c); printf("찾기 %x %d %d\n", (int)h, c, (int)id[0]); for (int i = 0; i < c; i++) ITypeInfo_Release(t[i]);
  h = ITypeLib_GetTypeInfoOfGuid(l, &SHAPE, &type); printf("%x\n", (int)h);
  LPOLESTR names[] = {L"mix", L"v", L"N", L"zzz"}; DISPID di[4]; h = ITypeInfo_GetIDsOfNames(type, names, 4, di); printf("%x %d %d %d %d\n", (int)h, (int)di[0], (int)di[1], (int)di[2], (int)di[3]);
  h = ITypeInfo_GetIDsOfNames(type, names, 3, di); printf("%x\n", (int)h); names[0] = L"nope"; h = ITypeInfo_GetIDsOfNames(type, names, 1, di); printf("%x %d\n", (int)h, (int)di[0]);

  // 이름으로 부르기
  Shape s = {VT, 1, {10, 20, 30, 40}, 2, SysAllocString(L"circle")}; IDispatch *d = (IDispatch *)&s; long n = 7; BSTR str = SysAllocString(L"before"); VARIANT ra, rb;
  call(d, "Add", L"Add", 1, 0, 2, I(40), I(2)); call(d, "Add 글자", L"add", 1, 0, 2, T(L"40"), D(2.6)); call(d, "Add 못 바꿈", L"Add", 1, 0, 2, T(L"abc"), I(1));
  call(d, "Add 적음", L"Add", 1, 0, 1, I(1)); call(d, "Add 많음", L"Add", 1, 0, 4, I(1), I(2), I(3), I(4)); call(d, "Add 넘침", L"Add", 1, 0, 2, I(1), I(70000));
  call(d, "Name", L"Name", 2, 0, 0); call(d, "Name=", L"Name", 4, 1, 1, T(L"box")); call(d, "Name", L"NAME", 3, 0, 0); call(d, "Name=수", L"Name", 4, 1, 1, I(55)); call(d, "Name", L"Name", 2, 0, 0);
  call(d, "Mix", L"Mix", 1, 0, 5, I(1), D(2.5), T(L"text"), B(1), I(3)); call(d, "Mix 기본값", L"Mix", 1, 0, 4, I(1), I(2), I(9), I(1)); call(d, "Mix 빈칸", L"Mix", 1, 0, 5, I(1), I(2), I(9), I(0), N());
  call(d, "Fail 0", L"Fail", 1, 0, 1, I(0)); call(d, "Fail 3", L"Fail", 1, 0, 1, I(3)); call(d, "Fail 5", L"Fail", 1, 0, 1, I(5));
  V_VT(&ra) = VT_BYREF | VT_I4; V_I4REF(&ra) = &n; V_VT(&rb) = VT_BYREF | VT_BSTR; V_BSTRREF(&rb) = &str; call(d, "Swap", L"Swap", 1, 0, 2, ra, rb); printf("  %ld %ls\n", n, str); call(d, "Swap 값", L"Swap", 1, 0, 2, I(1), T(L"x"));
  call(d, "Opt", L"Opt", 1, 0, 2, I(5), I(6)); call(d, "Opt 없이", L"Opt", 1, 0, 1, I(5));
  call(d, "Tint", L"Tint", 2, 0, 0); call(d, "Tint=", L"Tint", 4, 1, 1, I(40)); call(d, "Tint", L"Tint", 2, 0, 0);
  call(d, "Item", L"Item", 2, 0, 1, I(1)); call(d, "Item=", L"Item", 4, 1, 2, I(1), I(99)); call(d, "Item", L"Item", 2, 0, 1, I(1));
  call(d, "Money", L"Money", 1, 0, 3, D(12.34), I(3), T(L"won")); call(d, "Money 기본", L"Money", 1, 0, 2, I(5), D(1.5)); call(d, "종류 틀림", L"Fail", 2, 0, 1, I(0));
  { VARIANT r; DISPPARAMS p = {0}; VariantInit(&r); h = IDispatch_Invoke(d, 8, &IID_NULL, 0, 2, &p, &r, 0, 0); printf("Self %x %d %d 수 %d\n", (int)h, V_VT(&r), V_DISPATCH(&r) == d, s.refs); VariantClear(&r); printf("%x\n", (int)IDispatch_Invoke(d, 77, &IID_NULL, 0, 1, &p, &r, 0, 0)); }

  // 함수 주소로 부르기
  VARTYPE vt[] = {VT_I4, VT_R8, VT_I2}; VARIANT a0 = I(3), a1 = D(0.25), a2, r, *pa[] = {&a0, &a1, &a2}; V_VT(&a2) = VT_I2; V_I2(&a2) = -1;
  h = DispCallFunc(0, (ULONG_PTR)sum, CC_STDCALL, VT_R8, 3, vt, pa, &r); printf("%x %g\n", (int)h, V_R8(&r));
  VARTYPE v4[] = {VT_R4}; V_VT(&a0) = VT_R4; V_R4(&a0) = 5; h = DispCallFunc(0, (ULONG_PTR)half, CC_CDECL, VT_R4, 1, v4, pa, &r); if (sizeof(void *) == 4) printf("%x %g\n", (int)h, V_R4(&r)); // 64비트 Wine은 작은 소수 결과를 0으로 돌려준다(부르는 약속과 다르다)
  VARTYPE v8[] = {VT_I8}; V_VT(&a0) = VT_I8; V_I8(&a0) = 5000000000ll; h = DispCallFunc(0, (ULONG_PTR)big, CC_STDCALL, VT_I8, 1, v8, pa, &r); printf("%x %I64d\n", (int)h, V_I8(&r));
  IUnknown *std; h = CreateStdDispatch(0, &s, type, &std); printf("%x\n", (int)h); IDispatch *sd; h = IUnknown_QueryInterface(std, &IID_IDispatch, (void **)&sd); printf("%x\n", (int)h); call(sd, "Std Add", L"Add", 1, 0, 2, I(1), I(2)); IDispatch_Release(sd); IUnknown_Release(std);

  // 레지스트리
  static const GUID LID = {0x5a480001, 0, 0x4000, {0x80, 0, 0, 0, 0, 0, 0, 1}}; BSTR path; WCHAR full[MAX_PATH]; GetFullPathNameW(L"t.tlb", MAX_PATH, full, 0);
#define L_ "TypeLib\\{5A480001-0000-4000-8000-000000000001}"
#define I_ "Interface\\{5A480002-0000-4000-8000-000000000001}"
  printf("%x\n", (int)QueryPathOfRegTypeLib(&LID, 2, 5, 0, &path)); printf("%x\n", (int)LoadRegTypeLib(&LID, 2, 5, 0, &m));
  printf("등록 %x\n", (int)RegisterTypeLib(l, full, 0)); key(L_ "\\2.5"); key(L_ "\\2.5\\FLAGS"); key(I_); key(I_ "\\ProxyStubClsid32"); key(I_ "\\TypeLib"); key("Interface\\{5A480003-0000-4000-8000-000000000001}"); key("Interface\\{5A480004-0000-4000-8000-000000000001}\\ProxyStubClsid32");
  h = QueryPathOfRegTypeLib(&LID, 2, 5, 0, &path); printf("%x %d\n", (int)h, h ? 0 : !wcsicmp(path, full)); printf("%x\n", (int)QueryPathOfRegTypeLib(&LID, 2, 3, 0x409, &path)); printf("%x\n", (int)QueryPathOfRegTypeLib(&LID, 2, 9, 0, &path)); printf("%x\n", (int)QueryPathOfRegTypeLib(&LID, 3, 0, 0, &path));
  h = LoadRegTypeLib(&LID, 2, 5, 0, &m); printf("%x\n", (int)h); if (!h) { printf("%d\n", ITypeLib_GetTypeInfoCount(m)); ITypeLib_Release(m); }
  printf("내림 %x\n", (int)UnRegisterTypeLib(&LID, 2, 5, 0, sizeof(void *) == 8 ? SYS_WIN64 : SYS_WIN32)); key(L_ "\\2.5"); key(I_ "\\TypeLib");
  printf("%x\n", (int)ITypeInfo_Release(type)); ITypeLib_Release(l); return 0;
}
