// ws2_32.dll(소켓) 가운데 글자와 숫자를 바꾸는 일, 이름 찾기의 답 꾸리기, 창으로 소식 보내기. wsock32.dll도 이것이 대신한다.
// 잇고 보내고 받는 일은 본체의 가짜 인터넷(core/src/win/net.rs)이 한다.
#include "win.h"
// from kernel32.dll
void *K HeapAlloc(void *, u32, u32);
int K HeapFree(void *, u32, void *);
void K SetLastError(u32);
u32 K GetLastError(void);
u32 K TlsAlloc(void);
void *K TlsGetValue(u32);
int K TlsSetValue(u32, void *);
int K MultiByteToWideChar(u32, u32, const char *, int, wch *, int);
int K WideCharToMultiByte(u32, u32, const wch *, int, char *, int, void *, void *);
u32 K CreateEventW(void *, int, int, const wch *);
int K SetEvent(u32);
int K ResetEvent(u32);
int K CloseHandle(u32);
u32 K WaitForMultipleObjectsEx(u32, const uptr *, int, u32, int);
u32 K CreateThread(void *, u32, void *, void *, u32, u32 *);
u32 K GetModuleHandleW(const wch *);
u32 K GetProcAddress(u32, const char *);
u32 K GetTickCount(void);
void K EnterCriticalSection(void *);
void K LeaveCriticalSection(void *);
void K InitializeCriticalSection(void *);
u32 K ZhLook(const char *);
u32 K ZhNetWait(void);
u32 K ZhSocket(int, int);
// from ws2_32.dll
u32 K accept(u32, void *, int *);
int K connect(u32, const void *, int);
int K WSAEventSelect(u32, u32, u32);
int K WSAEnumNetworkEvents(u32, u32, u32 *);

typedef struct { u16 family, port; u32 ip; u8 rest[8]; } Addr;
#define SWAP(v) ((u16)((u16)(v) << 8 | (u16)(v) >> 8))
static void *grab(u32 n) { return HeapAlloc(NULL, 8, n); }
static void drop(void *p) { if (p) HeapFree(NULL, 0, p); }
static u32 len(const char *s) { u32 n = 0; while (s[n]) n++; return n; }
static int same(const char *a, const char *b) { for (;; a++, b++) { int x = *a >= 'A' && *a <= 'Z' ? *a + 32 : *a; if (x != *b) return 0; if (!x) return 1; } }
static int fail(u32 e) { SetLastError(e); return -1; }

// ---- 시작과 끝, 숫자 순서 ----
static u32 begun; // WSAStartup을 부른 수. 부르기 전에는 아무것도 되지 않는다
static int early(void) { return begun ? 0 : (SetLastError(10093), 1); }
int API WSAStartup(u16 v, u8 *p) {
  if (!(u8)v) return 10092;
  memset(p, 0, 400);
  *(u16 *)p = (u8)v > 2 || (u8)v == 2 && v >> 8 > 2 ? 0x202 : v; *(u16 *)(p + 2) = 0x202;
  u8 *say = p + PICK(4, 16), *room = p + PICK(390, 4); // 64비트에서는 글자가 수들 뒤에 온다
  memcpy(say, "WinSock 2.0", 12); memcpy(say + 257, "Running", 8);
  if ((u8)v == 1) *(u16 *)room = 32767, *(u16 *)(room + 2) = 65467;
  begun++; return 0;
}
int API WSACleanup(void) { if (early()) return -1; begun--; return 0; }
iptr API socket(int af, int type, int pr) { return early() ? -1 : (int)ZhSocket(af, type); }
u32 API WSAGetLastError(void) { return GetLastError(); }
void API WSASetLastError(u32 e) { SetLastError(e); }
u32 API htons(u32 v) { return SWAP(v); }
u32 API ntohs(u32 v) { return SWAP(v); }
u32 API htonl(u32 v) { return __builtin_bswap32(v); }
u32 API ntohl(u32 v) { return __builtin_bswap32(v); }
int API __WSAFDIsSet(u32 s, const struct { u32 n; uptr s[1]; } *set) { for (u32 i = 0; i < set->n; i++) if (set->s[i] == s) return 1; return 0; }

// ---- 주소를 글자로, 글자를 주소로 ----
/** 1.2.3.4뿐 아니라 1.2, 0x7f.1, 016843009 같은 옛 표기도 읽는다. 읽은 칸 수를 돌려준다(0 = 주소가 아니다) */
static int parse(const char *s, u32 *ip) {
  u32 v[4], n = 0;
  for (;;) {
    u32 base = 10, x = 0; int any = 0;
    if (*s == '0') { any = 1; s++; base = 8; if (*s == 'x' || *s == 'X') s++, base = 16, any = 0; }
    for (;; s++) { u32 d = *s >= '0' && *s <= '9' ? *s - '0' : (*s | 32) >= 'a' && (*s | 32) <= 'f' ? (*s | 32) - 'a' + 10 : 99; if (d >= base) break; x = x * base + d; any = 1; }
    if (!any || n == 4) return 0;
    v[n++] = x;
    if (*s != '.') break; s++;
  }
  if (*s && *s != ' ' && *s != '\t' && *s != '\r' && *s != '\n') return 0;
  u32 r = 0; for (u32 i = 0; i + 1 < n; i++) { if (v[i] > 255) return 0; r |= v[i] << (24 - 8 * i); }
  if (n > 1 && v[n - 1] >> (40 - 8 * n)) return 0;
  *ip = __builtin_bswap32(r | v[n - 1]); return n;
}
static int plain(const char *t) { const char *s = t; for (int dots = 0;; s++) { if (!*s) return dots == 3; if (*s == '.') dots++; else if (*s < '0' || *s > '9' || *s == '0' && s[1] >= '0' && s[1] <= '9' && (s == t || s[-1] == '.')) return 0; } }
static char *num(char *p, u32 v) { char t[12]; int n = 0; do t[n++] = '0' + v % 10; while (v /= 10); while (n) *p++ = t[--n]; *p = 0; return p; }
static char *spell(char *p, u32 ip) { for (int i = 0; i < 4; i++) { p = num(p, ip >> 8 * i & 255); if (i < 3) *p++ = '.'; } *p = 0; return p; }

/** 스레드마다 하나씩 두는 답 자리 */
#ifdef _WIN64
typedef struct { char *name, **alias, *proto; u16 port; } Serv; // 64비트에서만 차례가 다르다
#else
typedef struct { char *name, **alias; u16 port; char *proto; } Serv;
#endif
typedef struct { char dots[16]; struct { char *name, **alias; short type, n; char **list; } host; char *none[1], *list[2]; u32 ip; char name[260]; Serv serv; struct { char *name, **alias; short n; } proto; } Desk;
static u32 slot;
static Desk *desk(void) { Desk *d = TlsGetValue(slot); if (!d) TlsSetValue(slot, d = grab(sizeof *d)); return d; }
u32 API inet_addr(const char *s) { u32 ip; if (!s) return -1; if (*s == ' ' && !s[1]) return 0; return parse(s, &ip) ? ip : (u32)-1; }
char *API inet_ntoa(u32 ip) { Desk *d = desk(); spell(d->dots, ip); return d->dots; }
int API inet_pton(int af, const char *s, u32 *to) { u32 ip; if (af != 2) return af == 23 ? 0 : fail(10047); if (!plain(s) || parse(s, &ip) != 4) return 0; *to = ip; return 1; }
const char *API inet_ntop(int af, const u32 *ip, char *to, u32 n) { char t[16]; if (af != 2) { SetLastError(10047); return NULL; } u32 k = spell(t, *ip) - t + 1; if (n < k) { SetLastError(87); return NULL; } memcpy(to, t, k); return to; }
int API InetPtonW(int af, const wch *s, u32 *to) { char t[64]; if (!WideCharToMultiByte(0, 0, s, -1, t, 64, NULL, NULL)) return 0; return inet_pton(af, t, to); }
const wch *API InetNtopW(int af, const u32 *ip, wch *to, u32 n) { char t[16]; if (!inet_ntop(af, ip, t, 16)) return NULL; if (n < len(t) + 1) { SetLastError(87); return NULL; } MultiByteToWideChar(0, 0, t, -1, to, n); return to; }
static u32 full(char *t, const Addr *a) { char *p = spell(t, a->ip); if (a->port) { *p++ = ':'; p = num(p, SWAP(a->port)); } return p - t + 1; }
int API WSAAddressToStringA(const Addr *a, u32 n, void *i, char *to, u32 *cap) { char t[24]; u32 k = full(t, a); if (*cap < k) { *cap = k; return fail(10014); } memcpy(to, t, k); *cap = k; return 0; }
int API WSAAddressToStringW(const Addr *a, u32 n, void *i, wch *to, u32 *cap) { char t[24]; u32 k = full(t, a); if (*cap < k) { *cap = k; return fail(10014); } for (u32 j = 0; j < k; j++) to[j] = t[j]; *cap = k; return 0; }
int API WSAStringToAddressA(const char *s, int af, void *i, Addr *a, int *n) {
  char t[64]; u32 k = 0, ip, port = 0; while (s[k] && s[k] != ':' && k < 63) t[k] = s[k], k++; t[k] = 0;
  if (*n < 16) { *n = 16; return fail(10014); }
  if (af != 2 || !parse(t, &ip)) return fail(10022);
  if (s[k] == ':') for (k++; s[k]; k++) { if (s[k] < '0' || s[k] > '9') return fail(10022); port = port * 10 + s[k] - '0'; }
  *a = (Addr){2, SWAP(port), ip}; *n = 16; return 0;
}
int API WSAStringToAddressW(const wch *s, int af, void *i, Addr *a, int *n) { char t[64]; if (!WideCharToMultiByte(0, 0, s, -1, t, 64, NULL, NULL)) return fail(10022); return WSAStringToAddressA(t, af, i, a, n); }

// ---- 이름 찾기 ----
static const char ME[] = "zero-hour";
int API gethostname(char *to, int n) { if (!to || n < (int)sizeof ME) return fail(10014); memcpy(to, ME, sizeof ME); return 0; }
int API GetHostNameW(wch *to, int n) { if (!to || n < (int)sizeof ME) return fail(10014); for (u32 i = 0; i < sizeof ME; i++) to[i] = ME[i]; return 0; }
static void *host(const char *name, u32 ip) {
  Desk *d = desk(); u32 n = len(name); if (n > 259) n = 259;
  memmove(d->name, name, n); d->name[n] = 0; d->ip = ip; d->none[0] = NULL; d->list[0] = (char *)&d->ip; d->list[1] = NULL;
  d->host.name = d->name; d->host.alias = d->none; d->host.type = 2; d->host.n = 4; d->host.list = d->list; return &d->host;
}
void *API gethostbyname(const char *s) {
  u32 ip; if (early()) return NULL; if (!s || !*s) s = ME;
  if (!parse(s, &ip) && !(ip = ZhLook(s))) { SetLastError(11001); return NULL; }
  else if (!parse(s, &ip)) ip = __builtin_bswap32(ip);
  return host(s, ip);
}
void *API gethostbyaddr(const u32 *ip, int n, int af) {
  if (af != 2 || n < 4) { SetLastError(10047); return NULL; }
  if ((u8)*ip == 127) return host("localhost", *ip); if (*ip == 0x0a00a8c0) return host(ME, *ip);
  SetLastError(11004); return NULL;
}
static const struct { const char *name; u16 port; u8 udp; } SERV[] = {{"echo", 7}, {"echo", 7, 1}, {"ftp-data", 20}, {"ftp", 21}, {"ssh", 22}, {"telnet", 23}, {"smtp", 25}, {"time", 37}, {"domain", 53}, {"domain", 53, 1}, {"tftp", 69, 1}, {"gopher", 70}, {"finger", 79}, {"http", 80}, {"pop3", 110}, {"nntp", 119}, {"ntp", 123, 1}, {"imap", 143}, {"snmp", 161, 1}, {"irc", 194}, {"ldap", 389}, {"https", 443}, {"https", 443, 1}, {"microsoft-ds", 445}, {"syslog", 514, 1}, {"nntps", 563}, {"ldaps", 636}, {"ftps", 990}, {"telnets", 992}, {"imaps", 993}, {"pop3s", 995}};
static void *serv(int i) { Desk *d = desk(); d->none[0] = NULL; d->serv.name = (char *)SERV[i].name; d->serv.alias = d->none; d->serv.port = SWAP(SERV[i].port); d->serv.proto = SERV[i].udp ? "udp" : "tcp"; return &d->serv; }
void *API getservbyname(const char *s, const char *p) { for (int i = 0; i < countof(SERV); i++) if (same(s, SERV[i].name) && (!p || same(p, SERV[i].udp ? "udp" : "tcp"))) return serv(i); SetLastError(11004); return NULL; }
void *API getservbyport(int port, const char *p) { for (int i = 0; i < countof(SERV); i++) if (SWAP(port) == SERV[i].port && (!p || same(p, SERV[i].udp ? "udp" : "tcp"))) return serv(i); SetLastError(11004); return NULL; }
static const struct { const char *name; int n; } PROTO[] = {{"ip", 0}, {"icmp", 1}, {"tcp", 6}, {"udp", 17}};
static void *proto(int i) { Desk *d = desk(); d->none[0] = NULL; d->proto.name = (char *)PROTO[i].name; d->proto.alias = d->none; d->proto.n = PROTO[i].n; return &d->proto; }
void *API getprotobyname(const char *s) { for (int i = 0; i < 4; i++) if (same(s, PROTO[i].name)) return proto(i); SetLastError(11004); return NULL; }
void *API getprotobynumber(int n) { for (int i = 0; i < 4; i++) if (PROTO[i].n == n) return proto(i); SetLastError(11004); return NULL; }

typedef struct Info { int flags, family, type, proto; uptr n; void *name; Addr *addr; struct Info *next; } Info;
/** getaddrinfo의 답은 한 덩어리로 만든다. 놓을 때도 덩어리째 놓는다 */
static int info(const char *s, const char *port, const Info *want, Info **out, int wide) {
  u32 ip = 0, p = 0; Info w = {0}; *out = NULL; if (early()) return 10093;
  if (want) w = *want;
  if (!s && !port) return SetLastError(11001), 11001;
  if (w.family && w.family != 2) return SetLastError(11001), 11001;
  if (port) {
    const char *q = port; while (*q >= '0' && *q <= '9') p = p * 10 + *q++ - '0';
    if (*q) { int i = 0; if (w.flags & 8) return SetLastError(11001), 11001; while (i < countof(SERV) && !(same(port, SERV[i].name) && (!w.type || (w.type == 2) == SERV[i].udp))) i++; if (i == countof(SERV)) return SetLastError(10109), 10109; p = SERV[i].port; if (!w.type) w.type = SERV[i].udp ? 2 : 1; }
  }
  if (!s) ip = w.flags & 1 ? 0 : 0x0100007f;
  else if (!parse(s, &ip)) { if (w.flags & 4 || !(ip = ZhLook(*s ? s : ME))) return SetLastError(11001), 11001; ip = __builtin_bswap32(ip); }
  u32 n = w.flags & 2 && s ? len(s) + 1 : 0; Info *r = grab(sizeof(Info) + sizeof(Addr) + n * 2);
  *r = (Info){0, 2, w.type, w.proto, 16, NULL, (Addr *)(r + 1)}; *r->addr = (Addr){2, SWAP(p), ip};
  if (n) { r->name = r->addr + 1; if (wide) MultiByteToWideChar(0, 0, s, -1, r->name, n); else memcpy(r->name, s, n); }
  *out = r; return 0;
}
int API getaddrinfo(const char *s, const char *port, const Info *want, Info **out) { return info(s, port, want, out, 0); }
int API GetAddrInfoW(const wch *s, const wch *port, const Info *want, Info **out) { char a[260], b[40]; if (s) WideCharToMultiByte(0, 0, s, -1, a, 260, NULL, NULL); if (port) WideCharToMultiByte(0, 0, port, -1, b, 40, NULL, NULL); return info(s ? a : NULL, port ? b : NULL, want, out, 1); }
void API freeaddrinfo(Info *p) { while (p) { Info *n = p->next; drop(p); p = n; } }
void API FreeAddrInfoW(Info *p) { freeaddrinfo(p); }
static int names(const Addr *a, int n, char *h, char *s, u32 fl) {
  if (n < 16) return fail(10014), 10014; if (a->family != 2) return SetLastError(10047), 10047;
  spell(h, a->ip);
  if (!(fl & 2)) { if ((u8)a->ip == 127 || a->ip == 0x0a00a8c0) memcpy(h, ME, sizeof ME); else if (fl & 4) return SetLastError(11001), 11001; }
  num(s, SWAP(a->port)); if (!(fl & 8)) for (int i = 0; i < countof(SERV); i++) if (SERV[i].port == SWAP(a->port) && SERV[i].udp == !!(fl & 16)) { memcpy(s, SERV[i].name, len(SERV[i].name) + 1); break; }
  return 0;
}
int API getnameinfo(const Addr *a, int n, char *h, u32 hn, char *s, u32 sn, int fl) { char x[32], y[32]; int r = names(a, n, x, y, fl); if (r) return r; if (h && hn) { if (hn <= len(x)) return SetLastError(122), 122; memcpy(h, x, len(x) + 1); } if (s && sn) { if (sn <= len(y)) return SetLastError(122), 122; memcpy(s, y, len(y) + 1); } return 0; }
int API GetNameInfoW(const Addr *a, int n, wch *h, u32 hn, wch *s, u32 sn, int fl) { char x[32], y[32]; int r = names(a, n, x, y, fl); if (r) return r; if (h && hn) { if (hn <= len(x)) return SetLastError(122), 122; MultiByteToWideChar(0, 0, x, -1, h, hn); } if (s && sn) { if (sn <= len(y)) return SetLastError(122), 122; MultiByteToWideChar(0, 0, y, -1, s, sn); } return 0; }

// ---- 다른 이름의 같은 일 ----
iptr API WSASocketW(int af, int type, int pr, void *i, u32 g, u32 f) { return socket(af, type, pr); }
iptr API WSASocketA(int af, int type, int pr, void *i, u32 g, u32 f) { return socket(af, type, pr); }
iptr API WSAAccept(u32 s, void *a, int *n, void *pick, u32 arg) { return (int)accept(s, a, n); }
int API WSAConnect(u32 s, const void *a, int n, void *x, void *y, void *q, void *g) { return connect(s, a, n); }
u32 API WSACreateEvent(void) { return CreateEventW(NULL, 1, 0, NULL); }
int API WSACloseEvent(u32 e) { return CloseHandle(e); }
int API WSASetEvent(u32 e) { return SetEvent(e); }
int API WSAResetEvent(u32 e) { return ResetEvent(e); }
/** 말 없는 서버가 끊는 때처럼 시간이 지나야 생기는 일이 있어서, 그때마다 깨어 다시 본다 */
u32 API WSAWaitForMultipleEvents(u32 n, const uptr *e, int all, u32 ms, int alert) {
  u32 from = GetTickCount();
  for (;;) {
    u32 used = GetTickCount() - from, left = ms == -1 ? -1 : used < ms ? ms - used : 0, next = ZhNetWait(), t = next < left ? next : left;
    u32 r = WaitForMultipleObjectsEx(n, e, all, t, alert);
    if (r != 258 || t == left) return r;
  }
}
int API WSACancelBlockingCall(void) { return fail(10022); }
int API WSAIsBlocking(void) { return 0; }

// ---- 소식을 창 메시지로 받기 ----
// 진짜는 윈도우가 메시지를 보낸다. 여기서는 심부름 스레드 하나가 모든 소켓의 소식을 기다렸다 보낸다.
typedef struct Post { struct Post *next; u32 s, wnd, msg, mask; } Post;
static Post *posts; static uptr bell; static Crit lock[1];
static int (STD *send_to)(u32, u32, u32, u32);
static int (STD *exists)(u32);
static int courier_ready(void) {
  if (send_to) return 1;
  u32 u = GetModuleHandleW((wch[]){'u', 's', 'e', 'r', '3', '2', 0}); if (!u) return 0;
  exists = (void *)GetProcAddress(u, "IsWindow"); send_to = (void *)GetProcAddress(u, "PostMessageW"); return send_to != NULL;
}
static u32 STD courier(void *arg) {
  for (;;) {
    WaitForMultipleObjectsEx(1, &bell, 0, ZhNetWait(), 0); ZhNetWait();
    EnterCriticalSection(lock);
    for (Post **p = &posts; *p;) {
      Post *o = *p; u32 ev[11];
      if (WSAEnumNetworkEvents(o->s, 0, ev)) { *p = o->next; drop(o); continue; } // 닫힌 소켓
      static const u8 ORDER[] = {4, 3, 1, 0, 2, 5}; // 이어짐, 받을 연결, 쓸 수 있음, 읽을 것, 끝남
      for (int i = 0; i < 6; i++) { u32 b = 1 << ORDER[i]; if (ev[0] & b & o->mask) send_to(o->wnd, o->msg, o->s, b | ev[1 + ORDER[i]] << 16); }
      p = &o->next;
    }
    LeaveCriticalSection(lock);
  }
}
int API WSAAsyncSelect(u32 s, u32 wnd, u32 msg, u32 mask) {
  if (!courier_ready() || mask && !exists(wnd)) return fail(10022);
  EnterCriticalSection(lock);
  if (!bell) { bell = CreateEventW(NULL, 0, 0, NULL); CloseHandle(CreateThread(NULL, 0x10000, courier, NULL, 0, NULL)); }
  Post **p = &posts; while (*p && (*p)->s != s) p = &(*p)->next;
  int r = WSAEventSelect(s, mask ? bell : 0, mask);
  if (r || !mask) { if (*p) { Post *o = *p; *p = o->next; drop(o); } }
  else { if (!*p) *p = grab(sizeof(Post)); Post *n = (*p)->next; **p = (Post){n, s, wnd, msg, mask}; SetEvent(bell); }
  LeaveCriticalSection(lock);
  return r;
}
/** 이름 찾기의 답을 받는 쪽 버퍼에 한 덩어리로 꾸린다 */
static u32 later(u32 wnd, u32 msg, void *h, u8 *to, int cap) {
  static u32 task = 0x100; struct { char *name, **alias; short type, n; char **list; } *a = h, *b = (void *)to;
  if (!courier_ready()) { SetLastError(10022); return 0; }
  u32 err = GetLastError(), n = 0;
  if (h) { n = sizeof *b + 4 * sizeof(char *) + len(a->name) + 1; if ((int)n > cap) err = 10055; else { err = 0; char **l = (char **)(b + 1); l[0] = NULL; l[1] = (char *)(l + 3); l[2] = NULL; *(u32 *)l[1] = *(u32 *)a->list[0]; b->name = (char *)(l + 4); memcpy(b->name, a->name, len(a->name) + 1); b->alias = l; b->type = 2; b->n = 4; b->list = l + 1; } }
  send_to(wnd, msg, ++task, n | err << 16); return task;
}
u32 API WSAAsyncGetHostByName(u32 wnd, u32 msg, const char *s, u8 *to, int cap) { return later(wnd, msg, gethostbyname(s), to, cap); }
u32 API WSAAsyncGetHostByAddr(u32 wnd, u32 msg, const u32 *ip, int n, int af, u8 *to, int cap) { return later(wnd, msg, gethostbyaddr(ip, n, af), to, cap); }
int API WSACancelAsyncRequest(u32 t) { return fail(10022); }

int API DllMain(u32 h, u32 why, void *r) { if (why == 1) { slot = TlsAlloc(); InitializeCriticalSection(lock); } else if (why == 3) drop(TlsGetValue(slot)); return 1; }
