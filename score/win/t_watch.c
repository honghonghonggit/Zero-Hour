// 폴더에 생긴 일을 알려 주는 함수들: FindFirstChangeNotification과 ReadDirectoryChangesW
#include <windows.h>
#include <stdio.h>
static WCHAR root[MAX_PATH];
static WCHAR *at(const WCHAR *n) { static WCHAR b[4][MAX_PATH]; static int i; i = (i + 1) % 4; wcscpy(b[i], root); wcscat(b[i], L"\\"); wcscat(b[i], n); return b[i]; }
static void put(const WCHAR *n, const char *s) { HANDLE f = CreateFileW(at(n), GENERIC_WRITE, 7, 0, OPEN_ALWAYS, 0, 0); DWORD w; SetFilePointer(f, 0, 0, FILE_END); WriteFile(f, s, strlen(s), &w, 0); CloseHandle(f); }
static void show(const char *t, void *b, DWORD n) {
  printf("%s:", t); int last = -1; if (!n) { puts(" 0"); return; } WCHAR was[200] = L"";
  for (BYTE *p = b;;) { FILE_NOTIFY_INFORMATION *i = (void *)p; WCHAR nm[200]; memcpy(nm, i->FileName, i->FileNameLength); nm[i->FileNameLength / 2] = 0;
    if (i->Action != last || wcscmp(nm, was)) printf(" %lu=%ls", i->Action, nm); last = i->Action; wcscpy(was, nm); if (!i->NextEntryOffset) break; if (i->NextEntryOffset % 4) printf(" 어긋남"); p += i->NextEntryOffset; } puts("");
}
static DWORD CALLBACK later(void *p) { Sleep(100); put(L"late.txt", ""); return 0; }
int main(void) {
  SetConsoleOutputCP(65001); GetTempPathW(MAX_PATH, root); wcscat(root, L"zh_watch");
  WIN32_FIND_DATAW fd; CreateDirectoryW(root, 0); 
  printf("%d", FindFirstChangeNotificationW(at(L"없음"), 0, 1) == INVALID_HANDLE_VALUE); printf(" %d\n", (int)GetLastError());
  printf("%d", FindFirstChangeNotificationW(root, 0, 0) == INVALID_HANDLE_VALUE); printf(" %d\n", (int)GetLastError());
  HANDLE a = FindFirstChangeNotificationW(root, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME), w = FindFirstChangeNotificationW(root, FALSE, FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE);
  printf("처음 %lx %lx\n", WaitForSingleObject(a, 0), WaitForSingleObject(w, 50));
  put(L"a.txt", ""); printf("만듦 %lx", WaitForSingleObject(a, 1000)); printf(" 그대로 %lx", WaitForSingleObject(a, 0)); printf(" 다시 %d %lx\n", FindNextChangeNotification(a), WaitForSingleObject(a, 50));
  put(L"a.txt", "hello"); printf("씀 %lx 이름 %lx\n", WaitForSingleObject(w, 1000), WaitForSingleObject(a, 50));
  MoveFileW(at(L"a.txt"), at(L"b.txt")); printf("이름 %lx\n", WaitForSingleObject(a, 1000)); FindNextChangeNotification(a);
  DeleteFileW(at(L"b.txt")); printf("지움 %lx\n", WaitForSingleObject(a, 1000));
  printf("닫음 %d %d\n", FindCloseChangeNotification(a), FindCloseChangeNotification(w));

  HANDLE d = CreateFileW(root, FILE_LIST_DIRECTORY, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, 0);
  OVERLAPPED o = {0}; o.hEvent = CreateEventW(0, TRUE, FALSE, 0); DWORD b[512], n = 9;
  printf("걸기 %d", ReadDirectoryChangesW(d, b, sizeof b, TRUE, 0x1b, &n, &o, 0)); printf(" 아직 %lx", WaitForSingleObject(o.hEvent, 30)); printf(" %d", GetOverlappedResult(d, &o, &n, FALSE)); printf(" %d\n", (int)GetLastError());
  CreateDirectoryW(at(L"sub"), 0); printf("알림 %lx %d\n", WaitForSingleObject(o.hEvent, 1000), GetOverlappedResult(d, &o, &n, FALSE)); show("폴더", b, n);
  put(L"sub\\c.txt", ""); Sleep(20); ResetEvent(o.hEvent); ReadDirectoryChangesW(d, b, sizeof b, TRUE, 0x1b, &n, &o, 0); WaitForSingleObject(o.hEvent, 1000); GetOverlappedResult(d, &o, &n, FALSE); show("쌓였던 것", b, n);
  ReadDirectoryChangesW(d, b, sizeof b, TRUE, 0x1b, &n, &o, 0); printf("그만 %d", CancelIo(d)); printf(" %d", GetOverlappedResult(d, &o, &n, TRUE)); printf(" %d\n", (int)GetLastError()); CloseHandle(d);
  DeleteFileW(at(L"sub\\c.txt")); RemoveDirectoryW(at(L"sub"));

  d = CreateFileW(root, FILE_LIST_DIRECTORY, 7, 0, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, 0);
  HANDLE t = CreateThread(0, 0, later, 0, 0, 0); n = 0; printf("기다려 받기 %d\n", ReadDirectoryChangesW(d, b, sizeof b, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, &n, 0, 0)); show("늦게", b, n); WaitForSingleObject(t, 1000);
  DeleteFileW(at(L"late.txt")); ReadDirectoryChangesW(d, b, sizeof b, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, &n, 0, 0); show("지움", b, n);
  printf("%d", ReadDirectoryChangesW(0, b, sizeof b, FALSE, 1, &n, 0, 0)); printf(" %d\n", (int)GetLastError()); CloseHandle(d);
  printf("%d\n", RemoveDirectoryW(root)); printf("%d %d\n", FindNextChangeNotification((HANDLE)0x1234), FindCloseChangeNotification((HANDLE)0x1234));
}
