// 소켓: 같은 컴퓨터 안(127.0.0.1)에서 잇고 보내고 받기, 글자와 주소 바꾸기, 창으로 소식 받기, 웹 함수(제 안의 작은 서버에 물음)
#define _WIN32_WINNT 0x600
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <wininet.h>
#include <stdio.h>
#define E WSAGetLastError()
static struct sockaddr_in at(const char *ip, int port) { struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons(port); a.sin_addr.s_addr = inet_addr(ip); return a; }
static int port_of(SOCKET s) { struct sockaddr_in a; int n = sizeof a; getsockname(s, (void *)&a, &n); return ntohs(a.sin_port); }
static SOCKET serve(int *port) { SOCKET s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = at("127.0.0.1", 0); int r = bind(s, (void *)&a, sizeof a); r |= listen(s, 5); *port = port_of(s); if (r) printf("서버 실패 %d\n", E); return s; }
static SOCKET dial(int port) { SOCKET s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a = at("127.0.0.1", port); if (connect(s, (void *)&a, sizeof a)) printf("연결 실패 %d\n", E); return s; }
static DWORD WINAPI echo(void *p) { SOCKET s = accept((SOCKET)p, NULL, NULL); char b[256]; int n, all = 0; while ((n = recv(s, b, sizeof b, 0)) > 0) { all += n; for (int i = 0; i < n; i++) b[i] ^= 0x20; send(s, b, n, 0); } shutdown(s, SD_SEND); closesocket(s); return all; }

static void words(void) {
  static const char *A[] = {"1.2.3.4", "255.255.255.255", "1.2", "0x7f.1", "010.1.1.1", "256.1.1.1", "abc", "", "1.2.3.4.5", "1.2.3.4 x", "1.2.3.", "16909060", "1.2.3.4x"};
  for (int i = 0; i < 13; i++) { struct in_addr v = {0}; printf("%s: %08lx %d %08lx\n", A[i], inet_addr(A[i]), inet_pton(AF_INET, A[i], &v), v.s_addr); }
  struct in_addr v; v.s_addr = 0x0100a8c0; char b[32]; wchar_t w[32]; printf("%s %s %d %x %x %lx\n", inet_ntoa(v), inet_ntop(AF_INET, &v, b, 32), inet_ntop(AF_INET, &v, b, 5) == NULL, htons(0x1234), ntohs(0x5678), htonl(0x12345678));
  struct sockaddr_in a = at("10.20.30.40", 8080); DWORD n = 32; int r = WSAAddressToStringA((void *)&a, sizeof a, NULL, b, &n); printf("%d %s %lu\n", r, b, n); n = 5; r = WSAAddressToStringA((void *)&a, sizeof a, NULL, b, &n); printf("%d %d %lu\n", r, E, n);
  int k = sizeof a; r = WSAStringToAddressW(L"9.8.7.6:54", AF_INET, NULL, (void *)&a, &k); printf("%d %s %d\n", r, inet_ntoa(a.sin_addr), ntohs(a.sin_port));
  struct servent *s = getservbyname("http", "tcp"); printf("%s %d %s\n", s->s_name, ntohs(s->s_port), s->s_proto); s = getservbyport(htons(25), NULL); printf("%s\n", s->s_name); SetLastError(0); printf("%d", getservbyname("nosuch", NULL) == NULL); printf(" %d\n", E);
  struct protoent *p = getprotobyname("udp"); printf("%s %d\n", p->p_name, p->p_proto);
}
static void names(void) {
  struct hostent *h = gethostbyname("127.0.0.1"); printf("%s %d %d %s\n", h->h_name, h->h_addrtype, h->h_length, inet_ntoa(*(struct in_addr *)h->h_addr_list[0]));
  h = gethostbyname("localhost"); printf("%s %s\n", h->h_name, inet_ntoa(*(struct in_addr *)h->h_addr_list[0]));
  struct addrinfo w = {0}, *r; w.ai_family = AF_INET; w.ai_socktype = SOCK_STREAM; w.ai_flags = AI_CANONNAME;
  int e = getaddrinfo("127.0.0.1", "80", &w, &r); printf("%d %d %d %s %d\n", e, r->ai_family, r->ai_socktype, inet_ntoa(((struct sockaddr_in *)r->ai_addr)->sin_addr), ntohs(((struct sockaddr_in *)r->ai_addr)->sin_port)); freeaddrinfo(r);
  w.ai_flags = AI_PASSIVE; e = getaddrinfo(NULL, "http", &w, &r); printf("%d %s %d\n", e, inet_ntoa(((struct sockaddr_in *)r->ai_addr)->sin_addr), ntohs(((struct sockaddr_in *)r->ai_addr)->sin_port)); freeaddrinfo(r);
  w.ai_flags = AI_NUMERICHOST; printf("%d\n", getaddrinfo("localhosty", "80", &w, &r)); printf("%d\n", getaddrinfo(NULL, NULL, &w, &r));
  struct sockaddr_in a = at("127.0.0.1", 80); char x[64], y[64]; e = getnameinfo((void *)&a, sizeof a, x, 64, y, 64, NI_NUMERICHOST | NI_NUMERICSERV); printf("%d %s %s\n", e, x, y);
}
static void tcp(void) {
  int port; SOCKET l = serve(&port); HANDLE t = CreateThread(NULL, 0, echo, (void *)l, 0, NULL);
  SOCKET s = dial(port); struct sockaddr_in a; int n = sizeof a; getpeername(s, (void *)&a, &n); printf("%d %s %d\n", ntohs(a.sin_port) == port, inet_ntoa(a.sin_addr), n);
  char b[256] = {0}; printf("%d\n", send(s, "Hello Net", 9, 0)); n = recv(s, b, 4, 0); int k = 0; while (n < 9 && (k = recv(s, b + n, 9 - n, 0)) > 0) n += k; printf("%d %s\n", n, b);
  WSABUF v[2] = {{3, "abc"}, {4, "defg"}}; DWORD d = 0; printf("%d", WSASend(s, v, 2, &d, 0, NULL, NULL)); printf(" %lu\n", d); n = recv(s, b, 7, MSG_WAITALL); b[n] = 0; printf("%d %s\n", n, b);
  shutdown(s, SD_SEND); printf("%d\n", recv(s, b, 9, 0)); printf("%d %d\n", send(s, "x", 1, 0), E); WaitForSingleObject(t, INFINITE); GetExitCodeThread(t, &d); printf("받은 바이트 %lu\n", d); closesocket(s); printf("%d %d\n", closesocket(s), E); closesocket(l);
  s = socket(AF_INET, SOCK_STREAM, 0); a = at("127.0.0.1", port); printf("%d", connect(s, (void *)&a, sizeof a)); printf(" %d\n", E); int v2 = 0; n = 4; getsockopt(s, SOL_SOCKET, SO_TYPE, (void *)&v2, &n); printf("%d\n", v2); closesocket(s);
}
static void wait(void) {
  int port; SOCKET l = serve(&port), s = socket(AF_INET, SOCK_STREAM, 0); u_long on = 1; ioctlsocket(l, FIONBIO, &on); printf("%d", (int)accept(l, NULL, NULL)); printf(" %d\n", E);
  ioctlsocket(s, FIONBIO, &on); struct sockaddr_in a = at("127.0.0.1", port); printf("%d", connect(s, (void *)&a, sizeof a)); printf(" %d\n", E);
  fd_set r, w; struct timeval t = {2, 0}; FD_ZERO(&r); FD_ZERO(&w); FD_SET(l, &r); FD_SET(s, &w); int n = select(0, &r, NULL, NULL, &t); printf("%d %d\n", n, FD_ISSET(l, &r)); n = select(0, NULL, &w, NULL, &t); printf("%d %d\n", n, FD_ISSET(s, &w));
  SOCKET c = accept(l, NULL, NULL); char b[8]; printf("%d", recv(s, b, 8, 0)); printf(" %d\n", E); t.tv_sec = 0; t.tv_usec = 50000; FD_ZERO(&r); FD_SET(s, &r); printf("%d %d\n", select(0, &r, NULL, NULL, &t), FD_ISSET(s, &r));
  send(c, "12345", 5, 0); WSAPOLLFD p = {s, POLLRDNORM}; printf("%d %x\n", WSAPoll(&p, 1, 2000), p.revents); u_long k = 0; ioctlsocket(s, FIONREAD, &k); printf("%lu %d %d\n", k, recv(s, b, 8, MSG_PEEK), recv(s, b, 8, 0)); closesocket(c); FD_ZERO(&r); FD_SET(s, &r); t.tv_sec = 2; printf("%d %d\n", select(0, &r, NULL, NULL, &t), recv(s, b, 8, 0)); closesocket(s);
  // 받을 때 기다리는 시간
  s = dial(port); on = 0; ioctlsocket(l, FIONBIO, &on); c = accept(l, NULL, NULL); DWORD ms = 80; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (void *)&ms, 4); printf("%d", recv(s, b, 8, 0)); printf(" %d\n", E); closesocket(s); closesocket(c); closesocket(l);
}
static void udp(void) {
  SOCKET x = socket(AF_INET, SOCK_DGRAM, 0), y = socket(AF_INET, SOCK_DGRAM, 0); struct sockaddr_in a = at("127.0.0.1", 0), f; bind(x, (void *)&a, sizeof a); a.sin_port = htons(port_of(x)); char b[32] = {0}; int n = sizeof f;
  printf("%d %d\n", sendto(y, "one", 3, 0, (void *)&a, sizeof a), sendto(y, "second", 6, 0, (void *)&a, sizeof a)); printf("%d ", recvfrom(x, b, 32, 0, (void *)&f, &n)); printf("%s %s %d\n", b, inet_ntoa(f.sin_addr), ntohs(f.sin_port) == port_of(y)); printf("%d", recvfrom(x, b, 3, 0, NULL, NULL)); printf(" %d %.3s\n", E, b);
  SOCKET z = socket(AF_INET, SOCK_DGRAM, 0); printf("%d", bind(z, (void *)&a, sizeof a)); printf(" %d\n", E); closesocket(x); closesocket(y); closesocket(z);
}
static void events(void) {
  int port; SOCKET l = serve(&port); WSAEVENT e = WSACreateEvent(); WSANETWORKEVENTS v; WSAEventSelect(l, e, FD_ACCEPT); SOCKET s = dial(port); printf("%lu\n", WSAWaitForMultipleEvents(1, &e, FALSE, 2000, FALSE)); WSAEnumNetworkEvents(l, e, &v); printf("%lx %d %lu\n", v.lNetworkEvents, v.iErrorCode[FD_ACCEPT_BIT], WaitForSingleObject(e, 0));
  SOCKET c = accept(l, NULL, NULL); WSAEventSelect(s, e, FD_READ | FD_CLOSE); send(c, "hey", 3, 0); WSAWaitForMultipleEvents(1, &e, FALSE, 2000, FALSE); WSAEnumNetworkEvents(s, e, &v); printf("%lx\n", v.lNetworkEvents); char b[8]; printf("%d\n", recv(s, b, 8, 0)); closesocket(c); printf("%lu\n", WSAWaitForMultipleEvents(1, &e, FALSE, 2000, FALSE)); WSAEnumNetworkEvents(s, e, &v); printf("%lx\n", v.lNetworkEvents); WSACloseEvent(e); closesocket(s);
  // 겹친 읽기: 먼저 부탁해 두고 나중에 온다
  s = dial(port); WSAEventSelect(l, NULL, 0); u_long off = 0; ioctlsocket(l, FIONBIO, &off); c = accept(l, NULL, NULL); ioctlsocket(c, FIONBIO, &off); OVERLAPPED o = {0}; o.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL); WSABUF w = {8, b}; DWORD n = 0, f = 0; printf("%d", WSARecv(s, &w, 1, NULL, &f, &o, NULL)); printf(" %d %lu\n", E, WaitForSingleObject(o.hEvent, 0)); send(c, "late", 4, 0); printf("%lu %d %lu %.4s\n", WaitForSingleObject(o.hEvent, 2000), WSAGetOverlappedResult(s, &o, &n, TRUE, &f), n, b); closesocket(s); closesocket(c); closesocket(l);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  static int left = 1;
  if (m == WM_USER) { int ev = WSAGETSELECTEVENT(l); if (ev == FD_CONNECT) printf("창: 이어짐 %d\n", WSAGETSELECTERROR(l)); if (ev == FD_READ) { char b[32] = {0}; int n = recv(w, b, 31, 0); if (n > 0) printf("창: %d %s\n", n, b); closesocket(w); PostQuitMessage(0); } return 0; }
  return DefWindowProcW(h, m, w, l);
}
static void window(void) {
  WNDCLASSW c = {0}; c.lpfnWndProc = proc; c.lpszClassName = L"net"; RegisterClassW(&c); HWND h = CreateWindowW(L"net", L"", 0, 0, 0, 9, 9, HWND_MESSAGE, NULL, NULL, NULL); int port; SOCKET l = serve(&port), s = socket(AF_INET, SOCK_STREAM, 0);
  printf("%d\n", WSAAsyncSelect(s, h, WM_USER, FD_CONNECT | FD_READ | FD_CLOSE)); struct sockaddr_in a = at("127.0.0.1", port); printf("%d", connect(s, (void *)&a, sizeof a)); printf(" %d\n", E); SOCKET p = accept(l, NULL, NULL); send(p, "to window", 9, 0); MSG m; while (GetMessageW(&m, NULL, 0, 0) > 0) DispatchMessageW(&m); closesocket(p); closesocket(l);
}
static DWORD WINAPI web(void *p) {
  for (int k = 0; k < 4; k++) {
    SOCKET s = accept((SOCKET)p, NULL, NULL); char b[4096]; int n = 0, r, want = 0; char *e = NULL;
    while (!e && (r = recv(s, b + n, sizeof b - 1 - n, 0)) > 0) { n += r; b[n] = 0; e = strstr(b, "\r\n\r\n"); }
    if (e) { char *l = strstr(b, "Content-Length: "); if (l) want = atoi(l + 16); while (b + n < e + 4 + want && (r = recv(s, b + n, sizeof b - 1 - n, 0)) > 0) n += r; b[n] = 0; char *q = strstr(b, "X-Own"); printf("서버: %.*s | %.*s | %s\n", (int)(strchr(b, '\r') - b), b, q ? (int)(strchr(q, '\r') - q) : 0, q ? q : "", e + 4); }
    const char *a = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nX-Thing: seven\r\nContent-Length: 11\r\nConnection: close\r\n\r\nhello world"; send(s, a, strlen(a), 0); shutdown(s, SD_SEND); recv(s, b, 1, 0); closesocket(s);
  }
  return 0;
}
static void pages(void) {
  int port; SOCKET l = serve(&port); HANDLE t = CreateThread(NULL, 0, web, (void *)l, 0, NULL); char u[100], b[200]; DWORD n, v; sprintf(u, "http://127.0.0.1:%d/a/b.txt?q=1", port);
  HINTERNET i = InternetOpenA("tester", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0), h = InternetOpenUrlA(i, u, "X-Own: one\r\n", -1, INTERNET_FLAG_RELOAD, 0); printf("%d\n", h != NULL);
  n = 4; HttpQueryInfoA(h, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &v, &n, NULL); printf("%lu %lu\n", v, n); n = 200; HttpQueryInfoA(h, HTTP_QUERY_CONTENT_TYPE, b, &n, NULL); printf("%s %lu\n", b, n); strcpy(b, "x-thing"); n = 200; HttpQueryInfoA(h, HTTP_QUERY_CUSTOM, b, &n, NULL); printf("%s %lu\n", b, n); n = 3; printf("%d", HttpQueryInfoA(h, HTTP_QUERY_CONTENT_TYPE, b, &n, NULL)); printf(" %lu %lu\n", GetLastError(), n); n = 200; printf("%d", HttpQueryInfoA(h, HTTP_QUERY_ETAG, b, &n, NULL)); printf(" %lu\n", GetLastError());
  int all = 0; memset(b, 0, 200); while (InternetReadFile(h, b + all, 5, &n) && n) all += n; printf("%d %s\n", all, b); InternetCloseHandle(h);
  HINTERNET c = InternetConnectW(i, L"127.0.0.1", port, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0); h = HttpOpenRequestW(c, L"POST", L"up.php", NULL, NULL, NULL, INTERNET_FLAG_RELOAD, 0); printf("%d\n", HttpSendRequestW(h, L"X-Own: two\r\nContent-Type: text/plain\r\n", -1, "body text", 9)); n = 0; InternetQueryDataAvailable(h, &n, 0, 0); printf("%lu\n", n); InternetCloseHandle(h);
  printf("%d\n", InternetReadFile(c, b, 1, &n)); InternetCloseHandle(c); InternetCloseHandle(i); 
  // winhttp.h는 wininet.h와 함께 넣을 수 없어서 함수를 손으로 찾는다
  HMODULE d = LoadLibraryA("winhttp.dll"); void *(WINAPI *op)(LPCWSTR, DWORD, LPCWSTR, LPCWSTR, DWORD) = (void *)GetProcAddress(d, "WinHttpOpen"); void *(WINAPI *co)(void *, LPCWSTR, WORD, DWORD) = (void *)GetProcAddress(d, "WinHttpConnect"); void *(WINAPI *rq)(void *, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, void *, DWORD) = (void *)GetProcAddress(d, "WinHttpOpenRequest"); BOOL (WINAPI *sd)(void *, LPCWSTR, DWORD, const void *, DWORD, DWORD, DWORD_PTR) = (void *)GetProcAddress(d, "WinHttpSendRequest"); BOOL (WINAPI *rr)(void *, void *) = (void *)GetProcAddress(d, "WinHttpReceiveResponse"); BOOL (WINAPI *wr)(void *, const void *, DWORD, DWORD *) = (void *)GetProcAddress(d, "WinHttpWriteData"); BOOL (WINAPI *rd)(void *, void *, DWORD, DWORD *) = (void *)GetProcAddress(d, "WinHttpReadData"); BOOL (WINAPI *qh)(void *, DWORD, LPCWSTR, void *, DWORD *, DWORD *) = (void *)GetProcAddress(d, "WinHttpQueryHeaders"); BOOL (WINAPI *cl)(void *) = (void *)GetProcAddress(d, "WinHttpCloseHandle");
  for (int k = 0; k < 2; k++) { void *s = op(L"t", 1, NULL, NULL, 0), *o = co(s, L"127.0.0.1", port, 0), *r = rq(o, k ? L"PUT" : NULL, L"/w", NULL, NULL, NULL, 0); int q = sd(r, L"X-Own: three", -1, k ? "12" : NULL, k ? 2 : 0, k ? 5 : 0, 0); if (k) q += wr(r, "345", 3, &n) * 10; q += rr(r, NULL) * 100; printf("%d", q); wchar_t w[64]; n = 128; qh(r, 19, NULL, w, &n, NULL); printf(" %ls %lu", w, n); n = 0; printf(" %d", qh(r, 22, NULL, NULL, &n, NULL)); printf(" %lu", GetLastError()); memset(b, 0, 200); rd(r, b, 200, &n); printf(" %lu %s\n", n, b); cl(r); cl(o); cl(s); }
  WaitForSingleObject(t, 3000); closesocket(l);
}
static void urls(void) {
  static const wchar_t *U[] = {L"http://user:pw@www.a.example:81/x/y.php?q=1#z", L"https://a.example", L"ftp://f.example/up", L"nothing", L"http://b.example?x"};
  for (int i = 0; i < 5; i++) { wchar_t h[99], us[99], pw[99], p[99], x[99]; URL_COMPONENTSW c = {sizeof c}; c.lpszHostName = h; c.lpszUserName = us; c.lpszPassword = pw; c.lpszUrlPath = p; c.lpszExtraInfo = x; c.dwHostNameLength = c.dwUserNameLength = c.dwPasswordLength = c.dwUrlPathLength = c.dwExtraInfoLength = 99; *h = *us = *pw = *p = *x = 0; int r = InternetCrackUrlW(U[i], 0, 0, &c); if (!r) printf("실패 %lu\n", GetLastError()); else printf("%d %d %ls/%lu %ls %ls %ls/%lu %ls/%lu\n", c.nScheme, c.nPort, h, c.dwHostNameLength, us, pw, p, c.dwUrlPathLength, x, c.dwExtraInfoLength); }
  URL_COMPONENTSW c = {sizeof c}; c.dwHostNameLength = c.dwUrlPathLength = c.dwSchemeLength = 1; InternetCrackUrlW(U[0], 0, 0, &c); printf("%ld %lu %ld %lu %lu\n", (long)(c.lpszHostName - U[0]), c.dwHostNameLength, (long)(c.lpszUrlPath - U[0]), c.dwUrlPathLength, c.dwSchemeLength); wchar_t h[4]; URL_COMPONENTSW d = {sizeof d}; d.lpszHostName = h; d.dwHostNameLength = 4; printf("%d", InternetCrackUrlW(U[0], 0, 0, &d)); printf(" %lu\n", GetLastError());
}
int main(void) {
  WSADATA d; setvbuf(stdout, NULL, _IONBF, 0); printf("%d", socket(AF_INET, SOCK_STREAM, 0) == INVALID_SOCKET); printf(" %d\n", WSAStartup(MAKEWORD(2, 2), &d)); printf("%x %x %s\n", d.wVersion, d.wHighVersion, d.szDescription);
  words(); names(); tcp(); wait(); udp(); events(); window(); pages(); urls(); printf("%d\n", WSACleanup());
}
