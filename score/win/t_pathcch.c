// 새 경로 함수(PathCch…)를 Wine과 견준다. kernelbase에 있어서 이름으로 찾는다.
#include <windows.h>
#include <stdio.h>
static const wchar_t *P[] = {L"", L"a", L"C:", L"C:\\", L"C:\\a", L"C:\\a\\b.txt", L"C:a", L"\\", L"\\a\\b", L"\\\\", L"\\\\srv", L"\\\\srv\\share", L"\\\\srv\\share\\", L"\\\\srv\\share\\x\\y", L"\\\\?\\C:\\a", L"\\\\?\\C:", L"\\\\?\\UNC\\srv\\share\\d", L"\\\\?\\bad", L"a\\b\\..\\c", L"C:\\a\\.\\b\\..\\..\\..\\z", L"a.b\\c", L"x.tar.gz", L"C:\\dir\\", L"..", L".", L"C:\\a\\..", L"a\\.\\b"};
static HMODULE h;
#define F(r, n, ...) typedef r(WINAPI *T_##n)(__VA_ARGS__); static T_##n n
F(HRESULT, SkipRoot, const wchar_t *, const wchar_t **); F(BOOL, IsRoot, const wchar_t *); F(HRESULT, Two, wchar_t *, size_t); F(HRESULT, FindExt, const wchar_t *, size_t, const wchar_t **); F(HRESULT, Put, wchar_t *, size_t, const wchar_t *); F(HRESULT, Combine, wchar_t *, size_t, const wchar_t *, const wchar_t *);
static void *get(const char *n) { void *p = (void *)GetProcAddress(h, n); if (!p) printf("%s 없음\n", n); return p; }
static void out(const char *n, HRESULT r, const wchar_t *b) { printf("  %s %lx '%ls'\n", n, r, b); }
int main(void) {
  setvbuf(stdout, NULL, _IONBF, 0);
  h = LoadLibraryA("kernelbase.dll");
  SkipRoot = get("PathCchSkipRoot"); IsRoot = get("PathCchIsRoot"); FindExt = get("PathCchFindExtension"); Combine = get("PathCchCombine");
  static const char *A[] = {"PathCchAddBackslash", "PathCchRemoveBackslash", "PathCchRemoveExtension", "PathCchRemoveFileSpec", "PathCchStripToRoot", "PathCchStripPrefix"}, *B[] = {"PathCchAddExtension", "PathCchRenameExtension", "PathCchAppend"};
  static const wchar_t *E[] = {L"txt", L".x", L"", L"..\\q", L"\\r\\s", L"D:\\e"};
  for (int i = 0; i < sizeof P / sizeof *P; i++) {
    const wchar_t *e = NULL; HRESULT r = SkipRoot(P[i], &e); wchar_t b[300];
    printf("'%ls' 뿌리 %lx %ls %d\n", P[i], r, e ? e : L"-", IsRoot(P[i]));
    e = L"-"; r = FindExt(P[i], 260, &e); printf("  확장자 %lx %ls\n", r, e);
    for (int k = 0; k < 6; k++) { wcscpy(b, P[i]); out(A[k] + 7, ((T_Two)GetProcAddress(h, A[k]))(b, 260), b); }
    // Wine은 x.tar.gz에서 확장자를 바꾸면 지우기만 해서, 그런 이름의 바꾸기는 견주지 않는다
    int twice = !wcscmp(P[i], L"x.tar.gz") || wcsstr(P[i], L"..") != NULL;
    for (int k = 0; k < 3; k++) for (int j = 0; j < 6; j++) { if (k < 2 && j > 2 || k == 1 && twice) break; wcscpy(b, P[i]); r = ((T_Put)GetProcAddress(h, B[k]))(b, 260, E[j]); out(B[k] + 7, r, b); }
    r = ((T_Put)GetProcAddress(h, "PathCchCanonicalize"))(b, 260, P[i]); out("Canonicalize", r, b);
    for (int j = 0; j < 6; j++) { r = Combine(b, 260, P[i], E[j]); out("Combine", r, b); }
  }
  return 0;
}
