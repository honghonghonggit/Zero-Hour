// 견본 2: 진짜로 착한 프로그램. 파일을 잔뜩 읽고 쓰지만 아무것도 망치지 않는다.
#include "guard.h"
static unsigned char buf[4096];
static void backup(const WCHAR *dir, const WCHAR *to) {
  WCHAR a[MAX_PATH], b[MAX_PATH];
  WIN32_FIND_DATAW f;
  lstrcpyW(a, dir);
  lstrcatW(a, L"*");
  HANDLE h = FindFirstFileW(a, &f);
  if (h == INVALID_HANDLE_VALUE) return;
  do {
    if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
    lstrcpyW(a, dir); lstrcatW(a, f.cFileName);
    lstrcpyW(b, to); lstrcatW(b, f.cFileName);
    HANDLE r = CreateFileW(a, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    HANDLE w = CreateFileW(b, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    DWORD n, m;
    while (ReadFile(r, buf, sizeof buf, &n, 0) && n) WriteFile(w, buf, n, &m, 0);
    CloseHandle(r);
    CloseHandle(w);
    Sleep(300);
  } while (FindNextFileW(h, &f));
  FindClose(h);
}
int WINAPI WinMain(HINSTANCE a, HINSTANCE b, LPSTR c, int d) {
  need_fake_pc();
  CreateDirectoryW(HOME L"Backup", 0);
  backup(HOME L"Photos\\", HOME L"Backup\\");
  backup(HOME L"Documents\\", HOME L"Backup\\");
  MessageBoxW(0, L"사진과 문서를 Backup 폴더에 복사했습니다.", L"사진 백업", MB_ICONINFORMATION);
  return 0;
}
