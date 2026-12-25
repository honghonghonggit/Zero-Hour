// 셸이 보는 폴더 구조, 파일 정보, 드물게 쓰는 창·그림 함수. 진짜(Wine)와 출력으로 비교한다.
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
#include <shlwapi.h>
#include <mmsystem.h>
#include <stdio.h>
static WCHAR W[MAX_PATH]; static char A[MAX_PATH];
static int CALLBACK prop(HWND h, LPSTR n, HANDLE v, ULONG_PTR p) { if (*n != '_') printf("%s=%d/%d ", n, (int)v, (int)p); return 1; }
static LONG beats; static void CALLBACK beat(UINT id, UINT m, DWORD_PTR u, DWORD_PTR a, DWORD_PTR b) { InterlockedIncrement(&beats); if (u != 7) puts("틀린 값"); }
static void folder(const WCHAR *at) {
  IShellFolder *top, *f; ITEMIDLIST *id, *one; IEnumIDList *e; ULONG n, a = SFGAO_FOLDER | SFGAO_FILESYSTEM; STRRET s;
  printf("%lx ", SHGetDesktopFolder(&top)); printf("%lx ", SHParseDisplayName(at, 0, (void *)&id, a, &a)); printf("%lx ", a & 0x60000000); printf("%d ", SHGetPathFromIDListA((void *)id, A)); puts(strrchr(A, '\\'));
  printf("%lx\n", IShellFolder_BindToObject(top, (void *)id, 0, &IID_IShellFolder, (void **)&f)); printf("%lx\n", IShellFolder_EnumObjects(f, 0, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS, &e));
  char seen[20][300]; int k = 0;
  while (IEnumIDList_Next(e, 1, (void *)&one, &n) == S_OK) {
    a = SFGAO_FOLDER | SFGAO_FILESYSTEM | SFGAO_READONLY; IShellFolder_GetAttributesOf(f, 1, (void *)&one, &a); IShellFolder_GetDisplayNameOf(f, (void *)one, SHGDN_INFOLDER | SHGDN_FORPARSING, &s); StrRetToBufA(&s, (void *)one, A, 260);
    IShellFolder_GetDisplayNameOf(f, (void *)one, SHGDN_FORPARSING, &s); StrRetToBufW(&s, (void *)one, W, 260);
    ITEMIDLIST *full = (void *)ILCombine((void *)id, (void *)one); WCHAR p[260]; SHGetPathFromIDListW((void *)full, p);
    sprintf(seen[k++], "%s %lx %d %d %d %d", A, a & 0x60040000, !lstrcmpiW(p, W), ILIsParent((void *)id, (void *)full, 1), ILIsEqual(ILFindLastID((void *)full), (void *)one), ILGetSize((void *)full) == ILGetSize((void *)id) + ILGetSize((void *)one) - 2); ILFree((void *)full); ILFree((void *)one);
  }
  for (int i = 0; i < k; i++) for (int j = i + 1; j < k; j++) if (strcmp(seen[i], seen[j]) > 0) { char t[300]; strcpy(t, seen[i]); strcpy(seen[i], seen[j]); strcpy(seen[j], t); }
  for (int i = 0; i < k; i++) puts(seen[i]);
  IEnumIDList_Release(e); IShellFolder *up; const ITEMIDLIST *last; printf("%lx ", SHBindToParent((void *)id, &IID_IShellFolder, (void **)&up, (void *)&last)); IShellFolder_GetDisplayNameOf(up, (void *)last, 0, &s); StrRetToBufA(&s, (void *)last, A, 260); puts(A); IShellFolder_Release(up);
  printf("%d ", ILRemoveLastID((void *)id)); printf("%lx\n", SHParseDisplayName(L"C:\\no\\such", 0, (void *)&one, 0, 0)); ILFree((void *)id); IShellFolder_Release(f); IShellFolder_Release(top);
}
static void info(void) {
  SHFILEINFOA i; HANDLE h = CreateFileA("d\\b.xyz", GENERIC_WRITE, 0, 0, 2, 0, 0); CloseHandle(h);
  const char *v[] = {"d\\a.txt", "d", "d\\b.xyz", "d\\none"}; for (int k = 0; k < 4; k++) { memset(&i, 0, sizeof i); DWORD r = SHGetFileInfoA(v[k], 0, &i, sizeof i, SHGFI_DISPLAYNAME | SHGFI_ATTRIBUTES); printf("%d %s %lx\n", r != 0, i.szDisplayName, r ? i.dwAttributes & 0x60000000 : 0); }
  memset(&i, 0, sizeof i); DWORD r = SHGetFileInfoA("d\\a.txt", 0, &i, sizeof i, SHGFI_SYSICONINDEX | SHGFI_SMALLICON), r2 = SHGetFileInfoA("d", 0, &i, sizeof i, SHGFI_SYSICONINDEX | SHGFI_SMALLICON); printf("목록 %d %d\n", r != 0, r == r2);
  printf("%d ", SHGetFileInfoA("d\\a.txt", 0, &i, sizeof i, SHGFI_ICON) != 0); ICONINFO c; BITMAP b; GetIconInfo(i.hIcon, &c); GetObject(c.hbmColor, sizeof b, &b); printf("%ld %ld\n", b.bmWidth, b.bmHeight);
  GetModuleFileNameA(0, A, 260); printf("%u ", ExtractIconExA(A, -1, 0, 0, 0)); HICON big = 0; printf("%u %d ", ExtractIconExA("C:\\windows\\system32\\shell32.dll", 3, &big, 0, 1), big != 0); printf("%d\n", (int)ExtractIconA(0, "nofile.exe", 0));
  int id[] = {CSIDL_DESKTOP, CSIDL_DRIVES, CSIDL_APPDATA, CSIDL_WINDOWS}; for (int k = 0; k < 4; k++) { ITEMIDLIST *p; printf("%lx ", SHGetSpecialFolderLocation(0, id[k], (void *)&p)); printf("%d ", SHGetPathFromIDListA((void *)p, A)); CoTaskMemFree(p); } puts("");
  WCHAR *kp; GUID win = {0xf38bf404, 0x1d43, 0x42f2, {0x93, 0x05, 0x67, 0xde, 0x0b, 0x28, 0xfc, 0x23}}; printf("%lx ", SHGetKnownFolderPath(&win, 0, 0, &kp)); CharUpperW(kp); printf("%S\n", kp); GUID none = {1}; printf("%lx\n", SHGetKnownFolderPath(&none, 0, 0, &kp));
}
static void links(void) { // 바로 가기를 만들고, 파일로 적고, 새 물건으로 다시 읽는다
  IShellLinkA *l; IPersistFile *f; IShellLinkW *w; WCHAR p[260]; int i; WORD k;
  printf("%lx ", CoCreateInstance(&CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, &IID_IShellLinkA, (void **)&l)); GetFullPathNameA("d\\a.txt", 260, A, 0); IShellLinkA_SetPath(l, A); IShellLinkA_SetArguments(l, "-x \"y z\""); IShellLinkA_SetDescription(l, "about"); IShellLinkA_SetIconLocation(l, "C:\\i.ico", 3); IShellLinkA_SetHotkey(l, 0x641); IShellLinkA_SetWorkingDirectory(l, "C:\\w");
  GetFullPathNameW(L"d\\l.lnk", 260, p, 0); IShellLinkA_QueryInterface(l, &IID_IPersistFile, (void **)&f); printf("%lx ", IPersistFile_Save(f, p, TRUE)); IPersistFile_Release(f); printf("%lu\n", IShellLinkA_Release(l));
  CoCreateInstance(&CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&w); IShellLinkW_QueryInterface(w, &IID_IPersistFile, (void **)&f); printf("%lx ", IPersistFile_Load(f, p, 0)); IPersistFile_Release(f);
  IShellLinkW_GetPath(w, W, 260, 0, 0); printf("%S ", wcsrchr(W, '\\')); IShellLinkW_GetArguments(w, W, 260); printf("%S ", W); IShellLinkW_GetDescription(w, W, 260); printf("%S ", W); IShellLinkW_GetIconLocation(w, W, 260, &i); printf("%S %d ", W, i); IShellLinkW_GetHotkey(w, &k); IShellLinkW_GetWorkingDirectory(w, W, 260); printf("%x %S %lu\n", k, W, IShellLinkW_Release(w)); DeleteFileW(p);
}
static void rest(void) {
  HWND w = CreateWindowA("STATIC", "x", 0, 0, 0, 10, 10, 0, 0, 0, 0); SetPropA(w, "one", (HANDLE)1); printf("%d ", EnumPropsExA(w, prop, 5)); puts("");
  long k[] = {0x1e0001, 0x1c0001, 0x3b0001, 0x14b0001, 0x2a0001}; for (int i = 0; i < 5; i++) { char t[40]; int n = GetKeyNameTextA(k[i], t, 40); if (i != 4) printf("%d %s ", n > 0, i < 1 ? t : ""); } puts("");
  UINT_PTR lo, hi; LPARAM l = PackDDElParam(WM_DDE_ACK, 0x12345, 0x678); int ok = UnpackDDElParam(WM_DDE_ACK, l, &lo, &hi); printf("%d %x %x\n", ok, (int)lo, (int)hi); FreeDDElParam(WM_DDE_ACK, l);
  HDC d = CreateCompatibleDC(0); int bi[10] = {40, 40, -40, 1 | 32 << 16}; DWORD *px; SelectObject(d, CreateDIBSection(0, (void *)bi, 0, (void **)&px, 0, 0));
  TRIVERTEX v[] = {{0, 0, 0, 0, 0, 0}, {32, 10, 0xff00, 0x8000, 0, 0}, {20, 40, 0, 0, 0xff00, 0}}; GRADIENT_RECT r = {0, 1}; HMODULE m = LoadLibraryA("msimg32.dll"); BOOL (WINAPI *gf)(HDC, void *, ULONG, void *, ULONG, ULONG) = (void *)GetProcAddress(m, "GradientFill");
  printf("%d ", gf(d, v, 2, &r, 1, GRADIENT_FILL_RECT_H)); for (int x = 0; x < 40; x += 8) printf("%06x ", (int)(px[x] & 0xf8f8f8)); printf("%d ", gf(d, v, 2, &r, 1, GRADIENT_FILL_RECT_V)); for (int y = 0; y < 12; y += 3) printf("%06x ", (int)(px[y * 40] & 0xf8f8f8)); puts("");
  memset(px, 0, 6400); POINT q[] = {{2, 2}, {12, 2}, {2, 12}}; HDC s = CreateCompatibleDC(0); DWORD *sx; bi[1] = 10; bi[2] = -10; SelectObject(s, CreateDIBSection(0, (void *)bi, 0, (void **)&sx, 0, 0)); for (int i = 0; i < 100; i++) sx[i] = i; printf("%d ", PlgBlt(d, q, s, 0, 0, 10, 10, 0, 0, 0)); GdiFlush(); printf("%lu %lu %lu\n", px[2 * 40 + 2], px[5 * 40 + 6], px[11 * 40 + 11]);
  POINT pv[] = {{3, 3}, {20, 3}, {20, 20}, {3, 20}}; BYTE pt[] = {PT_MOVETO, PT_LINETO, PT_LINETO, PT_LINETO | PT_CLOSEFIGURE}; memset(px, 0, 6400); SelectObject(d, GetStockObject(WHITE_PEN)); printf("%d ", PolyDraw(d, pv, pt, 4)); GdiFlush(); int n = 0; for (int i = 0; i < 1600; i++) n += (px[i] & 0xffffff) != 0; printf("%d ", n);
  BeginPath(d); Rectangle(d, 5, 5, 15, 25); EndPath(d); HRGN g = PathToRegion(d); RECT b; GetRgnBox(g, &b); printf("%ld %ld %ld %ld\n", b.left, b.top, b.right, b.bottom);
  UINT id = timeSetEvent(20, 0, beat, 7, TIME_PERIODIC); Sleep(500); UINT e = timeKillEvent(id); LONG had = beats; Sleep(100); printf("%d %u %d %d\n", id != 0, e, had > 10, beats <= had + 1); beats = 0; timeSetEvent(20, 0, beat, 7, TIME_ONESHOT); Sleep(200); printf("%ld\n", beats);
  HKEY key; RegCreateKeyA(HKEY_CURRENT_USER, "Software\\ZhT", &key); printf("%ld ", RegSetValueA(key, "sub", REG_SZ, "hello", 5)); LONG c = 260; printf("%ld ", RegQueryValueA(key, "sub", A, &c)); printf("%s %ld\n", A, c); RegDeleteKeyA(key, "sub"); RegDeleteKeyA(HKEY_CURRENT_USER, "Software\\ZhT");
}
int main(void) {
  setvbuf(stdout, 0, _IOFBF, 65536); CoInitialize(0); CreateDirectoryA("d", 0); CreateDirectoryA("d\\sub", 0); HANDLE h = CreateFileA("d\\a.txt", GENERIC_WRITE, 0, 0, 2, 0, 0); CloseHandle(h); h = CreateFileA("d\\ro.dat", GENERIC_WRITE, 0, 0, 2, FILE_ATTRIBUTE_READONLY, 0); CloseHandle(h);
  GetFullPathNameW(L"d", 260, W, 0); WCHAR at[260]; lstrcpyW(at, W); folder(at); info(); links(); rest();
  SetFileAttributesA("d\\ro.dat", 0); const char *v[] = {"d\\a.txt", "d\\ro.dat", "d\\b.xyz"}; for (int i = 0; i < 3; i++) DeleteFileA(v[i]); RemoveDirectoryA("d\\sub"); RemoveDirectoryA("d"); return 0;
}
