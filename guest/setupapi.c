// 설치를 맡는 함수들. INF 파일을 읽어 파일을 옮기고 레지스트리를 채운다.
// 진짜 장치 드라이버는 다루지 않는다. 장치를 물으면 하나도 없다고 답한다(본체의 misc.rs).
#include "guikern.h"
#include "gui.h"
// from kernel32.dll
int K CreateDirectoryW(const wch *, void *);
int K SetFileAttributesW(const wch *, u32);
int K CopyFileW(const wch *, const wch *, int);
int K DeleteFileW(const wch *);
int K MoveFileExW(const wch *, const wch *, u32);
int K WritePrivateProfileStringW(const wch *, const wch *, const wch *, const wch *);
// from advapi32.dll
u32 K RegOpenKeyExW(u32, const wch *, u32, u32, uptr *);
u32 K RegCreateKeyExW(u32, const wch *, u32, void *, u32, u32, void *, uptr *, u32 *);
u32 K RegQueryValueExW(u32, const wch *, u32 *, u32 *, void *, u32 *);
u32 K RegSetValueExW(u32, const wch *, u32, u32, const void *, u32);
u32 K RegDeleteValueW(u32, const wch *);
u32 K RegCloseKey(u32);
// from shlwapi.dll
u32 K SHDeleteKeyW(u32, const wch *);
// from shell32.dll
int K SHGetFolderPathW(u32, int, u32, u32, wch *);
int K IsUserAnAdmin(void);
// from kernel32.dll

int __stdcall DllMain(void *h, u32 why, void *r) { return 1; }

#include "inf_read.h"
#include "inf_ask.h"
#include "inf_do.h"

int API IsUserAdmin(void) { return IsUserAnAdmin(); }
void *API MyMalloc(u32 n) { return alloc(n); }
void *API MyRealloc(void *p, u32 n) { return resize(p, n); }
void API MyFree(void *p) { release(p); }
/** 장치 종류의 레지스트리 자리. 종류를 안 주면 종류들이 모여 있는 곳 */
u32 API SetupDiOpenClassRegKeyExW(const u8 *g, u32 access, u32 flags, const wch *machine, void *x) {
  static const char hex[] = "0123456789ABCDEF";
  wch b[200]; uptr h; u32 e;
  put_text(b, flags & 2 ? L"System\\CurrentControlSet\\Control\\DeviceClasses" : L"System\\CurrentControlSet\\Control\\Class", 200);
  if (g) {
    static const u8 ORDER[] = {3, 2, 1, 0, 5, 4, 7, 6, 8, 9, 10, 11, 12, 13, 14, 15};
    wch *p = b + lenw(b); *p++ = '\\'; *p++ = '{';
    for (int i = 0; i < 16; i++) { if (i == 4 || i == 6 || i == 8 || i == 10) *p++ = '-'; *p++ = hex[g[ORDER[i]] >> 4]; *p++ = hex[g[ORDER[i]] & 15]; }
    *p++ = '}'; *p = 0;
  }
  if ((e = RegOpenKeyExW(0x80000002, b, 0, access, &h))) { SetLastError(g ? 0xE0000206 : e); return NOPE; }
  return h;
}
u32 API SetupDiOpenClassRegKeyExA(const u8 *g, u32 access, u32 flags, const char *machine, void *x) { return SetupDiOpenClassRegKeyExW(g, access, flags, NULL, x); }
u32 API SetupDiOpenClassRegKey(const u8 *g, u32 access) { return SetupDiOpenClassRegKeyExW(g, access, 1, NULL, NULL); }
/** 압축된 파일이면 풀면서 옮기는 함수. 압축되지 않은 파일만 다룬다 */
u32 API SetupDecompressOrCopyFileW(const wch *from, const wch *to, u32 *kind) { return copy_one(from, to, 0); }
u32 API SetupDecompressOrCopyFileA(const char *from, const char *to, u32 *kind) { wch *a = wide(from), *b = wide(to); u32 r = copy_one(a, b, 0); release(a); release(b); return r; }
int API SetupPromptReboot(Queue *q, u32 owner, int scan) { return 0; }
int API SetupGetNonInteractiveMode(void) { return 0; }
int API SetupSetNonInteractiveMode(int on) { return 0; }
int API SetupOpenLog(int erase) { return 1; }
void API SetupCloseLog(void) {}
int API SetupLogErrorA(const char *s, u32 k) { return 1; }
int API SetupLogErrorW(const wch *s, u32 k) { return 1; }
