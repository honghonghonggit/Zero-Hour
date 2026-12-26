// 가짜 인터넷 점검. 바깥 주소(.example)로 나가는 갖가지 방법을 쓰고, 무엇을 받았는지 적는다. 진짜 컴퓨터에서 돌려도 아무 데도 닿지 않는다.
// 정답은 fake.txt. 만들고 견주기: python3 score/net/run.py
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wininet.h>
#include <urlmon.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <stdio.h>
#define E WSAGetLastError()
static SOCKET dial(const char *name, int port) { struct hostent *h = gethostbyname(name); if (!h) { printf("%s 없음 %d\n", name, E); return -1; } struct sockaddr_in a = {AF_INET, htons(port), *(struct in_addr *)h->h_addr_list[0]}; SOCKET s = socket(AF_INET, SOCK_STREAM, 0); int r = connect(s, (void *)&a, sizeof a); printf("%s:%d %s %d\n", name, port, inet_ntoa(a.sin_addr), r); return s; }
static void say(SOCKET s, const char *t) { char b[600]; if (t) send(s, t, strlen(t), 0); int n = recv(s, b, 599, 0); b[n < 0 ? 0 : n] = 0; if (n > 70) strcpy(b + 60, "...\n"); printf("%d %s", n, n > 0 ? b : "\n"); }
int main(void) {
  WSADATA d; WSAStartup(0x202, &d); setvbuf(stdout, NULL, _IONBF, 0); char b[600]; DWORD n;
  SOCKET s = dial("www.a.example", 80); say(s, "GET / HTTP/1.0\r\n\r\n"); while ((n = recv(s, b, 600, 0)) && n != -1); printf("끝 %lu\n", n); closesocket(s);
  s = dial("mail.example", 25); say(s, NULL); say(s, "EHLO me\r\n"); say(s, "AUTH LOGIN\r\n"); say(s, "aWQ=\r\n"); say(s, "cHc=\r\n"); say(s, "MAIL FROM:<a@b.example>\r\n"); say(s, "DATA\r\n"); say(s, "Subject: x\r\n\r\nbody\r\n.\r\n"); say(s, "QUIT\r\n"); say(s, NULL); closesocket(s);
  s = dial("quiet.example", 4444); send(s, "beacon", 6, 0); n = GetTickCount(); say(s, NULL); printf("기다린 초 %lu\n", (GetTickCount() - n + 500) / 1000); closesocket(s);
  dial("single", 80); s = dial("192.168.0.77", 445); printf("%d\n", E);
  // 이름을 묻는 편지를 손수 써서 보낸다
  s = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = {AF_INET, htons(53)}; a.sin_addr.s_addr = inet_addr("8.8.8.8"); static const char q[] = "\x12\x34\x01\0\0\1\0\0\0\0\0\0\1c\7example\0\0\1\0\1"; sendto(s, q, sizeof q - 1, 0, (void *)&a, sizeof a); n = recv(s, b, 600, 0); printf("DNS %lu %d.%d\n", n, (unsigned char)b[n - 4], (unsigned char)b[n - 3]); closesocket(s);
  // 막지 않는 연결
  struct hostent *h = gethostbyname("www.a.example"); a.sin_port = htons(80); a.sin_addr = *(struct in_addr *)h->h_addr_list[0]; s = socket(AF_INET, SOCK_STREAM, 0); u_long on = 1; ioctlsocket(s, FIONBIO, &on); printf("%d", connect(s, (void *)&a, sizeof a)); printf(" %d\n", E); fd_set w, x; FD_ZERO(&w); FD_SET(s, &w); struct timeval t = {30, 0}; printf("%d\n", select(0, NULL, &w, NULL, &t)); closesocket(s);
  a.sin_addr.s_addr = inet_addr("10.0.0.9"); s = socket(AF_INET, SOCK_STREAM, 0); ioctlsocket(s, FIONBIO, &on); connect(s, (void *)&a, sizeof a); FD_ZERO(&w); FD_SET(s, &w); x = w; n = GetTickCount(); printf("%d", select(0, NULL, &w, &x, &t)); printf(" %d %d %lu초\n", FD_ISSET(s, &w), FD_ISSET(s, &x), (GetTickCount() - n + 500) / 1000); closesocket(s);
  // 웹 함수
  HINTERNET i = InternetOpenA("t", 0, NULL, NULL, 0), u = InternetOpenUrlA(i, "https://secure.example/x", NULL, 0, 0, 0); n = 0; InternetReadFile(u, b, 599, &n); b[n] = 0; printf("%lu %.30s\n", n, b); InternetCloseHandle(u);
  u = InternetConnectA(i, "files.example", 21, "me", "pw", INTERNET_SERVICE_FTP, 0, 0); FILE *f = fopen("up.txt", "w"); fputs("to upload", f); fclose(f); printf("올림 %d\n", FtpPutFileA(u, "up.txt", "store.txt", 2, 0)); InternetCloseHandle(u); InternetCloseHandle(i);
  printf("%lx\n", URLDownloadToFileA(NULL, "http://dl.example/a.exe", "down.bin", 0, NULL)); f = fopen("down.bin", "rb"); n = f ? fread(b, 1, 599, f) : 0; printf("%lu\n", n); if (f) fclose(f); DeleteFileA("down.bin"); DeleteFileA("up.txt");
  HANDLE p = IcmpCreateFile(); printf("%lu\n", IcmpSendEcho(p, inet_addr("8.8.8.8"), "abcd", 4, NULL, b, 600, 1000)); IcmpCloseHandle(p); printf("끝\n"); return 0;
}
