// INF 읽기와 INF대로 설치하기
#include <windows.h>
#include <setupapi.h>
#include <stdio.h>
static const char TEXT[] =
"; first comment\r\n[Version]\r\nSignature = \"$Chicago$\"\r\nClass=Test ; tail\r\nProvider=%Me%\r\n\r\n"
"[DestinationDirs]\r\nDefaultDestDir = 24,zh_inf\\out\r\nCopy2=24,zh_inf\\two\r\nDel = 24,zh_inf\\out\r\nRen=24,zh_inf\\out\r\n"
"[SourceDisksNames]\r\n1 = \"disk\",,,\r\n2=\"other\",\"\",,sub\r\n[SourceDisksFiles]\r\na.txt=1\r\nb.txt=2\r\nc.txt=1\r\n"
"[Default]\r\nCopyFiles=Copy1,Copy2,@c.txt\r\nDelFiles=Del\r\nRenFiles=Ren\r\nAddReg=Add,Add2\r\nDelReg=Rem\r\nUpdateInis=Ini\r\n"
"[Copy1]\r\na.txt\r\nnew.txt,b.txt,,0\r\n[Copy2]\r\na.txt\r\n[Del]\r\nold.txt\r\nnothere.txt\r\n[Ren]\r\nafter.txt,before.txt\r\n"
"[Add]\r\nHKCU,Software\\ZhInf,,,\"default value\"\r\nHKCU,Software\\ZhInf,Str,0,\"a, b \"\"q\"\"\"\r\nHKCU,Software\\ZhInf,Num,0x10001,0x1234\r\nHKCU,Software\\ZhInf,Bin,1,01,02,ff\r\nHKCU,Software\\ZhInf,Multi,0x10000,one,two,\"three 3\"\r\nHKCU,Software\\ZhInf,Exp,0x20000,\"%%SystemRoot%%\\x\"\r\n"
"HKCU,Software\\ZhInf\\Key,,0x10\r\nHKCU,Software\\ZhInf,Dir,,\"%24%\\zh\"\r\nHKCU,Software\\ZhInf,Str,2,\"no clobber\"\r\nHKCU,Software\\ZhInf,Dw4,0x10001,78,56,34,12\r\nHKCU,Software\\ZhInf,None,0x20,\"x\"\r\n"
"[Add2]\r\nHKCU,Software\\ZhInf,Multi,0x10008,two,four\r\nHKR,Rel,V,,rel\r\n"
"[Rem]\r\nHKCU,Software\\ZhInf,Gone\r\nHKCU,Software\\ZhInf\\GoneKey\r\n"
"[Ini]\r\n%24%\\zh_inf\\s.ini,Sec,,\"k=v\"\r\n%24%\\zh_inf\\s.ini,Sec,\"old=1\",\"new=2\"\r\n"
"[Lines]\r\nkey = one, two ,  \"three, 3\" ,, five\r\nnokey\r\nx,y,z\r\nlong = a, \\\r\n   b, c \\ ; note\r\n , d\r\nempty=\r\npct = %Me%,%%,%Nope%,100%,%24%\\q\r\nnum = 12,0x1f,-5,abc,,010\r\nhex = 1,a,FF,100\r\nKEY = second\r\nq=\"a\"\"b\"\r\nspace key = v v\r\nm=a,b,,c\r\n\"quo=ted\"=1\r\n"
"[Empty]\r\n[lines]\r\nmore=1\r\n[Strings]\r\nMe = \"Zero Hour\"\r\n";
static char dir[300];
static void put(const char *n, const char *t) { char p[400]; sprintf(p, "%s\\%s", dir, n); FILE *f = fopen(p, "wb"); fputs(t, f); fclose(f); }
static void get(const char *n) { char p[400], b[200]; sprintf(p, "%s\\%s", dir, n); FILE *f = fopen(p, "rb"); if (!f) { printf("%s none\n", n); return; } int k = fread(b, 1, 199, f); b[k] = 0; fclose(f); for (int i = 0; i < k; i++) if (b[i] < 32) b[i] = '~'; printf("%s [%s]\n", n, b); }
static const char *tail(const char *p) { const char *q = p ? strstr(p, "zh_inf") : 0; return q ? q : p ? p : "NULL"; }
static UINT CALLBACK say(PVOID c, UINT n, UINT_PTR a, UINT_PTR b) {
  if (n >= SPFILENOTIFY_STARTDELETE && n <= SPFILENOTIFY_COPYERROR) { FILEPATHS_A *p = (void *)a; printf("say %u [%s] [%s] %u %u\n", n, tail(p->Target), tail(p->Source), p->Win32Error, n == 5 || n == 8 || n == 11 ? (UINT)b : 0); return n == 7 || n == 10 || n == 13 ? FILEOP_SKIP : FILEOP_DOIT; }
  if (n == 14) { SOURCE_MEDIA_A *m = (void *)a; printf("media [%s] [%s] [%s] [%s]\n", m->Tagfile ? m->Tagfile : "NULL", m->Description ? m->Description : "NULL", tail(m->SourcePath), m->SourceFile); return FILEOP_DOIT; }
  printf("say %u %u\n", n, n == 1 ? 0 : (UINT)a); return 1;
}
int main(void) {
  char p[400], b[600]; UINT row = 9; INFCONTEXT c, d; DWORD need; int v;
  strcpy(dir, "C:\\zh_inf"); CreateDirectoryA(dir, 0); sprintf(p, "%s\\t.inf", dir); put("t.inf", TEXT);
  HINF f = SetupOpenInfFileA(p, 0, INF_STYLE_WIN4, &row); printf("open %d row %u\n", f != INVALID_HANDLE_VALUE, row);
  for (int i = 0; SetupEnumInfSectionsA(f, i, b, 600, &need); i++) printf("%d %s %lu %ld\n", i, b, need, SetupGetLineCountA(f, b));
  SetLastError(0); printf("count none %ld %lx\n", SetupGetLineCountA(f, "NoSuch"), GetLastError());
  SetLastError(0); printf("find none %d %lx\n", SetupFindFirstLineA(f, "NoSuch", 0, &c), GetLastError());
  SetLastError(0); printf("find nokey %d %lx\n", SetupFindFirstLineA(f, "Lines", "zzz", &c), GetLastError());
  SetLastError(0); printf("find empty %d %lx\n", SetupFindFirstLineA(f, "Empty", 0, &c), GetLastError());
  for (int ok = SetupFindFirstLineA(f, "Lines", 0, &c); ok; ok = SetupFindNextLine(&c, &c)) {
    int n = SetupGetFieldCount(&c); printf("line %u n %d:", c.Line, n);
    for (int i = 0; i <= n + 1; i++) { SetLastError(0); if (SetupGetStringFieldA(&c, i, b, 600, &need)) printf(" <%s>%lu", b, need); else printf(" !"); }
    if (SetupGetLineTextA(&c, 0, 0, 0, b, 600, &need)) printf(" | %s %lu", b, need); puts("");
  }
  SetupFindFirstLineA(f, "Lines", "num", &c);
  for (int i = 0; i < 8; i++) { v = 77; SetLastError(0); int r = SetupGetIntField(&c, i, &v); printf("int %d %d %d %lx\n", i, r, v, r || i == 7 ? 0 : GetLastError()); }
  SetupFindFirstLineA(f, "Lines", "hex", &c); BYTE x[8];
  printf("bin %d\n", SetupGetBinaryField(&c, 1, x, 8, &need)); SetLastError(0); printf("bin size %d %lu\n", SetupGetBinaryField(&c, 2, 0, 0, &need), need);
  SetupFindFirstLineA(f, "Lines", "m", &c); printf("multi %d", SetupGetMultiSzFieldA(&c, 1, b, 600, &need)); printf(" %lu %s|%s|\n", need, b, b + 2);
  SetLastError(0); printf("small %d", SetupGetStringFieldA(&c, 1, b, 1, &need)); printf(" %lu %lx\n", need, GetLastError());
  printf("match"); for (int ok = SetupFindFirstLineA(f, "Lines", "Key", &c); ok; ok = SetupFindNextMatchLineA(&c, "key", &c)) printf(" %u", c.Line); puts("");
  printf("index %d %u", SetupGetLineByIndexA(f, "Lines", 3, &c), c.Line); SetLastError(0); printf(" %d %lx\n", SetupGetLineByIndexA(f, "Lines", 99, &c), GetLastError());
  printf("path %d %s\n", SetupGetTargetPathA(f, 0, "Copy2", b, 600, &need), b); printf("path %d %s\n", SetupGetTargetPathA(f, 0, "Nope", b, 600, &need), b);
  // 설치
  CreateDirectoryA("C:\\zh_inf\\sub", 0); CreateDirectoryA("C:\\zh_inf\\out", 0);
  put("a.txt", "A"); put("sub\\b.txt", "B"); put("c.txt", "C"); put("out\\old.txt", "O"); put("out\\before.txt", "BF"); put("s.ini", "[Sec]\r\nold=1\r\nkeep=3\r\n");
  HKEY h, rel; RegCreateKeyA(HKEY_CURRENT_USER, "Software\\ZhInf\\GoneKey", &h); RegCloseKey(h); RegCreateKeyA(HKEY_CURRENT_USER, "Software\\ZhInf", &h); RegSetValueExA(h, "Gone", 0, 1, (BYTE *)"g", 2);
  RegCreateKeyA(HKEY_CURRENT_USER, "Software\\ZhInf\\Root", &rel);
  printf("install %d\n", SetupInstallFromInfSectionA(0, f, "Default", SPINST_ALL & ~SPINST_LOGCONFIG & ~SPINST_REGSVR, rel, 0, 0, say, 0, 0, 0));
  get("out\\a.txt"); get("out\\new.txt"); get("two\\a.txt"); get("out\\c.txt"); get("out\\old.txt"); get("out\\before.txt"); get("out\\after.txt");
  GetPrivateProfileStringA("Sec", "k", "-", b, 99, "C:\\zh_inf\\s.ini"); printf("ini k=%s", b); GetPrivateProfileStringA("Sec", "old", "-", b, 99, "C:\\zh_inf\\s.ini");  GetPrivateProfileStringA("Sec", "new", "-", b, 99, "C:\\zh_inf\\s.ini"); printf(" new=%s\n", b);
  static const char *names[] = {"", "Str", "Num", "Bin", "Multi", "Exp", "Dir", "Dw4", "None", "Gone"};
  for (int i = 0; i < 10; i++) { DWORD t = 0, n = sizeof b; memset(b, 0, n); LONG e = RegQueryValueExA(h, names[i], 0, &t, (BYTE *)b, &n); printf("%s %ld", names[i], e); if (!e) { printf(" t%lu n%lu ", t, n); for (DWORD k = 0; k < n; k++) printf(b[k] > 31 && b[k] < 127 ? "%c" : "~%02x", (BYTE)b[k]); } puts(""); }
  printf("key %ld", RegOpenKeyA(h, "Key", &rel)); printf(" gone %ld", RegOpenKeyA(h, "GoneKey", &rel)); printf(" rel %ld\n", RegOpenKeyA(h, "Root\\Rel", &rel));
  SetupCloseInfFile(f);
  // 틀린 파일들
  static const char *bad[] = {"a=1\r\n", "[x\r\na=1\r\n", "[Version]\r\nSignature=\"nope\"\r\n", "", "[Version]\r\nSignature=\"$Windows NT$\"\r\n[a]\r\nb=\"open\r\n"};
  for (int i = 0; i < 5; i++) { put("bad.inf", bad[i]); row = 99; SetLastError(0); f = SetupOpenInfFileA("C:\\zh_inf\\bad.inf", 0, INF_STYLE_WIN4, &row); printf("bad %d %d %lx %u\n", i, f != INVALID_HANDLE_VALUE, f == INVALID_HANDLE_VALUE ? GetLastError() : 0, row); if (f != INVALID_HANDLE_VALUE) SetupCloseInfFile(f); }
  SetLastError(0); f = SetupOpenInfFileA("C:\\zh_inf\\none.inf", 0, INF_STYLE_WIN4, &row); printf("none %d %lu\n", f != INVALID_HANDLE_VALUE, GetLastError());
  // 직접 세운 줄
  HSPFILEQ q = SetupOpenFileQueue();
  SetupQueueCopyA(q, "C:\\zh_inf", 0, "a.txt", 0, 0, "C:\\zh_inf\\q\\deep", "z.txt", 0); SetupQueueCopyA(q, "C:\\zh_inf", 0, "missing.txt", 0, 0, "C:\\zh_inf\\q", 0, 0); SetupQueueDeleteA(q, "C:\\zh_inf\\out", "a.txt"); SetupQueueRenameA(q, "C:\\zh_inf\\out", "c.txt", "C:\\zh_inf\\two", "cc.txt");
  printf("commit %d\n", SetupCommitFileQueueA(0, q, say, 0)); SetupCloseFileQueue(q);
  get("q\\deep\\z.txt"); get("out\\a.txt"); get("two\\cc.txt"); 
  return 0;
}
