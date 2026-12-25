// 파일 만들기, 읽기, 이름 바꾸기, 뒤지기
#include <stdio.h>
#include <windows.h>
static void show(const char *w, int ok) { DWORD e = GetLastError(); printf("%s %d %lu\n", w, !!ok, ok ? 0 : e); }
static int by(const void *a, const void *b) { return strcmp((char *)a, (char *)b); }
int main(void) {
  char b[300], full[MAX_PATH]; DWORD n;
  show("mkdir", CreateDirectoryA("t_dir", 0)); show("mkdir again", CreateDirectoryA("t_dir", 0)); show("mkdir deep", CreateDirectoryA("no\\such", 0));
  HANDLE h = CreateFileA("t_dir\\a.txt", GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0); show("create", h != INVALID_HANDLE_VALUE);
  show("write", WriteFile(h, "0123456789", 10, &n, 0)); printf("%lu %lu\n", n, SetFilePointer(h, 4, 0, FILE_BEGIN)); WriteFile(h, "ABC", 3, &n, 0);
  printf("size %lu pos %lu\n", GetFileSize(h, 0), SetFilePointer(h, 0, 0, FILE_CURRENT)); show("read on write handle", ReadFile(h, b, 5, &n, 0)); show("close", CloseHandle(h));
  show("create again", CreateFileA("t_dir\\a.txt", GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0) != INVALID_HANDLE_VALUE); show("open missing", CreateFileA("t_dir\\zz", GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0) != INVALID_HANDLE_VALUE);
  h = CreateFileA("t_dir/a.txt", GENERIC_READ | GENERIC_WRITE, 0, 0, OPEN_ALWAYS, 0, 0); printf("err %lu\n", GetLastError()); ReadFile(h, b, 300, &n, 0); b[n] = 0; printf("%lu %s\n", n, b);
  show("read at end", ReadFile(h, b, 300, &n, 0)); printf("%lu\n", n); SetFilePointer(h, 20, 0, FILE_BEGIN); WriteFile(h, "!", 1, &n, 0); printf("%lu\n", GetFileSize(h, 0)); SetFilePointer(h, 6, 0, 0); SetEndOfFile(h); printf("%lu\n", GetFileSize(h, 0)); CloseHandle(h);
  show("copy", CopyFileA("t_dir\\a.txt", "t_dir\\b.txt", TRUE)); show("copy exists", CopyFileA("t_dir\\a.txt", "t_dir\\b.txt", TRUE)); show("move exists", MoveFileA("t_dir\\a.txt", "t_dir\\b.txt")); show("move", MoveFileA("t_dir\\a.txt", "t_dir\\C.dat")); show("move missing", MoveFileA("t_dir\\a.txt", "x"));
  WIN32_FIND_DATAA d; char names[10][64]; int k = 0; h = FindFirstFileA("t_dir\\*", &d); do sprintf(names[k++], "%s %lu %d", d.cFileName, d.dwFileAttributes & 16 ? 0 : d.nFileSizeLow, !!(d.dwFileAttributes & 16)); while (FindNextFileA(h, &d)); printf("end %lu\n", GetLastError()); FindClose(h);
  qsort(names, k, 64, by); for (int i = 0; i < k; i++) puts(names[i]);
  show("find none", FindFirstFileA("t_dir\\*.zip", &d) != INVALID_HANDLE_VALUE); h = FindFirstFileA("t_dir\\?.DAT", &d); puts(d.cFileName); FindClose(h);
  printf("%lx %lx\n", GetFileAttributesA("t_dir\\c.dat") & 0x31, GetFileAttributesA("nope")); SetFileAttributesA("t_dir\\c.dat", FILE_ATTRIBUTE_READONLY); show("delete readonly", DeleteFileA("t_dir\\c.dat")); SetFileAttributesA("t_dir\\c.dat", FILE_ATTRIBUTE_NORMAL);
  show("rmdir full", RemoveDirectoryA("t_dir")); show("delete", DeleteFileA("t_dir\\c.dat")); show("delete", DeleteFileA("t_dir\\b.txt")); show("delete again", DeleteFileA("t_dir\\b.txt")); show("rmdir", RemoveDirectoryA("t_dir"));
  char *part; GetFullPathNameA("a\\..\\.\\q.txt", MAX_PATH, full, &part); puts(part); GetFullPathNameA("C:\\x\\..\\y\\z", MAX_PATH, full, &part); puts(full);
  FILE *f = fopen("t.txt", "w"); fprintf(f, "line1\nline %d\n", 2); fputs("last", f); fclose(f); f = fopen("t.txt", "r"); while (fgets(b, 300, f)) printf("[%s]", b); printf("%d\n", !!feof(f)); fclose(f);
  f = fopen("t.txt", "rb"); fseek(f, 0, SEEK_END); printf("%ld ", ftell(f)); fseek(f, 5, SEEK_SET); n = fread(b, 1, 6, f); for (DWORD i = 0; i < n; i++) printf("%02x", b[i]); puts(""); fclose(f); f = fopen("t.txt", "ab"); fputs("++", f); fclose(f); f = fopen("t.txt", "rb"); printf("%d\n", (int)fread(b, 1, 300, f)); fclose(f); printf("%d %d\n", remove("t.txt"), !fopen("t.txt", "r"));
  wchar_t wp[] = L"t_\xc0ac\xc9c4.txt"; h = CreateFileW(wp, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); show("wide", h != INVALID_HANDLE_VALUE); CloseHandle(h); WIN32_FIND_DATAW w; h = FindFirstFileW(L"t_*.txt", &w); printf("%d\n", !wcscmp(w.cFileName, wp)); FindClose(h); show("wide del", DeleteFileW(wp));
  return 0;
}
