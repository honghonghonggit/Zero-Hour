// COM, 오토메이션 값, GDI+. 진짜(Wine)와 같은 답을 하는지 출력으로 비교한다.
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <olectl.h>
#include <stdio.h>

static const char *show(VARIANT *v) {
  static char b[300]; char t[200] = "";
  switch (v->vt) {
    case VT_I2: sprintf(b, "I2 %d", v->iVal); break; case VT_I4: case VT_INT: sprintf(b, "%d %ld", v->vt, v->lVal); break; case VT_UI4: case VT_UINT: sprintf(b, "%d %lu", v->vt, v->ulVal); break;
    case VT_R4: sprintf(b, "R4 %.7g", v->fltVal); break; case VT_R8: sprintf(b, "R8 %.15g", v->dblVal); break; case VT_DATE: sprintf(b, "DATE %.10g", v->date); break;
    case VT_CY: sprintf(b, "CY %I64d", v->cyVal.int64); break; case VT_BOOL: sprintf(b, "BOOL %d", v->boolVal); break; case VT_UI1: sprintf(b, "UI1 %d", v->bVal); break; case VT_I1: sprintf(b, "I1 %d", v->cVal); break;
    case VT_UI2: sprintf(b, "UI2 %d", v->uiVal); break; case VT_I8: sprintf(b, "I8 %I64d", v->llVal); break; case VT_UI8: sprintf(b, "UI8 %I64u", v->ullVal); break; case VT_ERROR: sprintf(b, "ERR %lx", v->scode); break;
    case VT_BSTR: WideCharToMultiByte(0, 0, v->bstrVal, -1, t, 200, 0, 0); sprintf(b, "BSTR \"%s\" %d", t, SysStringLen(v->bstrVal)); break;
    default: sprintf(b, "vt %d", v->vt);
  }
  return b;
}
static void values(void) {
  VARIANT in[24]; int n = 0; const WCHAR *S[] = {L"12", L" -7.5 ", L"abc", L"1e3", L"True", L"70000", L"1/2/2024", L"", L"3.5000"};
#define PUT(t, f, x) VariantInit(&in[n]); in[n].vt = t; in[n++].f = x;
  PUT(VT_I2, iVal, -300) PUT(VT_I4, lVal, 123456) PUT(VT_R8, dblVal, 2.5) PUT(VT_R8, dblVal, 3.5) PUT(VT_R8, dblVal, -1234567.891) PUT(VT_R4, fltVal, 0.1f) PUT(VT_BOOL, boolVal, -1) PUT(VT_UI1, bVal, 200) PUT(VT_DATE, date, 45000.75) PUT(VT_CY, cyVal.int64, 123450000) PUT(VT_UI4, ulVal, 4000000000u) PUT(VT_I8, llVal, -5000000000ll)
  for (int i = 0; i < 9; i++) { PUT(VT_BSTR, bstrVal, SysAllocString(S[i])) }
  static const VARTYPE TO[] = {VT_I2, VT_I4, VT_R4, VT_R8, VT_BSTR, VT_BOOL, VT_UI1, VT_I1, VT_UI2, VT_UI4, VT_I8, VT_CY, VT_INT};
  for (int i = 0; i < n; i++) for (int k = 0; k < 13; k++) { VARIANT o; VariantInit(&o); HRESULT e = VariantChangeType(&o, &in[i], 0, TO[k]); printf("%d>%d %lx %s\n", i, TO[k], e, e ? "" : show(&o)); VariantClear(&o); }
  VARIANT a, r; VariantInit(&r); long x = 77; a.vt = VT_I4 | VT_BYREF; a.plVal = &x; printf("%lx %s\n", VariantCopyInd(&r, &a), show(&r));
  VARIANT c; VariantInit(&c); printf("%lx %s", VariantCopy(&c, &in[12]), show(&c)); printf(" %d\n", c.bstrVal != in[12].bstrVal);
  for (int i = 0; i < 6; i++) for (int k = 0; k < 6; k++) printf("%ld ", VarCmp(&in[i], &in[k], 0x409, 0)); puts("");
  VariantInit(&r); printf("%lx %s\n", VarAdd(&in[1], &in[1], &r), show(&r)); printf("%lx %s\n", VarMul(&in[2], &in[3], &r), show(&r)); printf("%lx %s\n", VarDiv(&in[3], &in[2], &r), show(&r));
  printf("%lx %lx %lx\n", VarBstrCmp(NULL, SysAllocString(L""), 0x409, 0), VarBstrCmp(in[12].bstrVal, in[14].bstrVal, 0x409, 0), VarBstrCmp(in[14].bstrVal, in[12].bstrVal, 0x409, 0));
}
static void arrays(void) {
  SAFEARRAYBOUND b[2] = {{3, 1}, {2, 0}}; SAFEARRAY *a = SafeArrayCreate(VT_I4, 2, b), *c; long at[2], l, u, v; VARTYPE t; void *p;
  for (at[0] = 1; at[0] < 4; at[0]++) for (at[1] = 0; at[1] < 2; at[1]++) { v = at[0] * 10 + at[1]; printf("%lx ", SafeArrayPutElement(a, at, &v)); }
  SafeArrayAccessData(a, &p); for (int i = 0; i < 6; i++) printf("%d ", ((int *)p)[i]); printf("잠금 %ld ", a->cLocks); SafeArrayUnaccessData(a);
  for (int i = 1; i < 3; i++) { SafeArrayGetLBound(a, i, &l); SafeArrayGetUBound(a, i, &u); printf("%ld~%ld ", l, u); }
  SafeArrayGetVartype(a, &t); printf("%d %d %d %x\n", t, SafeArrayGetDim(a), SafeArrayGetElemsize(a), a->fFeatures);
  at[0] = 9; printf("%lx %lx\n", SafeArrayGetElement(a, at, &v), SafeArrayGetLBound(a, 5, &l)); SafeArrayCopy(a, &c); at[0] = 2; at[1] = 1; SafeArrayGetElement(c, at, &v); printf("%ld\n", v);
  SAFEARRAYBOUND nb = {4, 0}; printf("%lx ", SafeArrayRedim(a, &nb)); SafeArrayAccessData(a, &p); for (int i = 0; i < 12; i++) printf("%d ", ((int *)p)[i]); printf("%lx ", SafeArrayDestroy(a)); SafeArrayUnaccessData(a); printf("%lx %lx\n", SafeArrayDestroy(a), SafeArrayDestroy(c));
  a = SafeArrayCreateVector(VT_BSTR, 0, 2); at[0] = 1; BSTR s = SysAllocString(L"hello"), q; SafeArrayPutElement(a, at, s); SafeArrayGetElement(a, at, &q); printf("%x %S %d\n", a->fFeatures, q, q != s); SafeArrayDestroy(a);
}
static void dates(void) {
  SYSTEMTIME s = {2024, 2, 0, 29, 13, 45, 30}; double d; WCHAR *w[] = {L"3/4/2025", L"2025-03-04 5:06:07", L"11:30 PM", L"junk"}; BSTR b;
  printf("%d ", SystemTimeToVariantTime(&s, &d)); printf("%.8f\n", d); double T[] = {0, 1.25, -1.25, 45000.5, 2958465.99, -109205};
  for (int i = 0; i < 6; i++) { int r = VariantTimeToSystemTime(T[i], &s); printf("%d %d-%d-%d %d:%d:%d %d\n", r, s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, s.wDayOfWeek); }
  for (int i = 0; i < 4; i++) { HRESULT e = VarDateFromStr(w[i], 0x409, 0, &d); printf("%lx %.6f\n", e, e ? 0 : d); }
  for (int i = 0; i < 4; i++) { VarBstrFromDate(T[i], 0x409, 0, &b); printf("%S\n", b); }
}
static void streams(void) {
  IStream *s, *c; ULARGE_INTEGER at; LARGE_INTEGER z = {0}; ULONG n; char b[20] = ""; STATSTG st; HGLOBAL h; GUID g; LPOLESTR o; WCHAR w[50]; IMalloc *m; IUnknown *u;
  printf("%lx ", CreateStreamOnHGlobal(NULL, TRUE, &s)); IStream_Write(s, "hello world", 11, &n); printf("%lu ", n); z.QuadPart = -5; n = IStream_Seek(s, z, 2, &at); printf("%lx %I64u ", n, at.QuadPart); IStream_Read(s, b, 20, &n); printf("%s %lu ", b, n);
  IStream_Stat(s, &st, 1); printf("%lu %I64u ", st.type, st.cbSize.QuadPart); z.QuadPart = -50; printf("%lx ", IStream_Seek(s, z, 0, 0)); GetHGlobalFromStream(s, &h); printf("%.5s ", (char *)GlobalLock(h)); IStream_Clone(s, &c); z.QuadPart = 0; IStream_Seek(c, z, 0, 0); memset(b, 0, 20); IStream_Read(c, b, 4, &n); printf("%s\n", b); IStream_Release(c);
  printf("%lx %lx\n", IStream_QueryInterface(s, &IID_IUnknown, (void **)&u), IStream_QueryInterface(s, &IID_IStorage, (void **)&u)); 
  printf("%lx ", CLSIDFromString(L"{00021401-0000-0000-C000-000000000046}", &g)); printf("%lx ", g.Data1); StringFromCLSID(&g, &o); printf("%S ", o); CoTaskMemFree(o); printf("%d %S ", StringFromGUID2(&g, w, 50), w); printf("%lx %lx\n", CLSIDFromString(L"{zz}", &g), IIDFromString(L"{00000000-0000-0000-C000-000000000046}", &g));
  CoGetMalloc(1, &m); void *p = IMalloc_Alloc(m, 100); printf("%d %lu\n", p != 0, IMalloc_GetSize(m, p)); IMalloc_Free(m, p);
}
// ---- 프로그램이 스스로 등록한 물건 ----
typedef struct { IClassFactoryVtbl *v; int refs; } F;
static HRESULT WINAPI f_q(IClassFactory *t, REFIID g, void **o) { *o = t; return IsEqualGUID(g, &IID_IUnknown) || IsEqualGUID(g, &IID_IClassFactory) ? 0 : E_NOINTERFACE; }
static ULONG WINAPI f_a(IClassFactory *t) { return ++((F *)t)->refs; } static ULONG WINAPI f_r(IClassFactory *t) { return --((F *)t)->refs; }
static HRESULT WINAPI f_c(IClassFactory *t, IUnknown *u, REFIID g, void **o) { puts("만들기"); *o = t; return 0; } static HRESULT WINAPI f_l(IClassFactory *t, BOOL b) { return 0; }
static void classes(void) {
  static IClassFactoryVtbl v = {f_q, f_a, f_r, f_c, f_l}; F f = {&v, 1}; GUID g = {0x12345678, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}}; DWORD id; void *o;
  printf("%lx ", CoCreateInstance(&g, 0, CLSCTX_INPROC_SERVER, &IID_IUnknown, &o)); printf("%lx\n", CoRegisterClassObject(&g, (IUnknown *)&f, CLSCTX_INPROC_SERVER, REGCLS_MULTIPLEUSE, &id)); printf("%lx\n", CoCreateInstance(&g, 0, CLSCTX_INPROC_SERVER, &IID_IUnknown, &o)); printf("%lx\n", CoRevokeClassObject(id));
}
int main(void) { setvbuf(stdout, 0, _IOFBF, 65536); CoInitialize(NULL); values(); arrays(); dates(); streams(); classes(); CoUninitialize(); return 0; }
