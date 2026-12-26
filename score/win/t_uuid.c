// UUID와 RPC 주소 글자
#include <windows.h>
#include <rpc.h>
#include <stdio.h>
int main(void) {
  UUID u, v, z; RPC_STATUS st; char *s; WCHAR *w;
  static const char *in[] = {"00112233-4455-6677-8899-aabbccddeeff", "00112233-4455-6677-8899-AABBCCDDEEFF", "00112233-4455-6677-8899-aabbccddeef", "00112233-4455-6677-8899-aabbccddeeff0", "0011223344556677-8899-aabbccddeeff", "zz112233-4455-6677-8899-aabbccddeeff", "", "ffffffff-ffff-ffff-ffff-ffffffffffff", "{00112233-4455-6677-8899-aabbccddeeff}"};
  for (int i = 0; i < 9; i++) {
    memset(&u, 0, 16);
    st = UuidFromStringA((BYTE *)in[i], &u);
    printf("%d %ld", i, st);
    if (!st) { UuidToStringA(&u, (BYTE **)&s); printf(" %s %08lx %04x %u", s, u.Data1, u.Data2, UuidHash(&u, &st)); printf(" free %ld %d", RpcStringFreeA((BYTE **)&s), s == 0); }
    puts("");
  }
  UuidCreateNil(&z);
  printf("nil %d %d\n", UuidIsNil(&z, &st), UuidIsNil(&u, &st));
  UuidFromStringA((BYTE *)in[0], &u); UuidFromStringA((BYTE *)in[7], &v);
  printf("cmp %d %d %d %d\n", UuidCompare(&u, &v, &st), UuidCompare(&v, &u, &st), UuidCompare(&u, &u, &st), UuidEqual(&u, &v, &st));
  st = UuidCreate(&u); printf("create %ld ver %x var %x\n", st, u.Data3 >> 12, u.Data4[0] >> 6);
  UuidCreateSequential(&u); UuidCreateSequential(&v); printf("seq ver %x %x same %d\n", u.Data3 >> 12, v.Data3 >> 12, UuidEqual(&u, &v, &st));
  UuidToStringW(&z, (unsigned short **)&w); printf("%ls\n", w); RpcStringFreeW((unsigned short **)&w);
  static const char *b[][5] = {{0, "ncalrpc", "", "port", 0}, {"00112233-4455-6677-8899-aabbccddeeff", "ncacn_ip_tcp", "host", "135", 0}, {0, "ncacn_np", "host", 0, 0}, {0, "ncacn_np", "host", "ep", "a=b"}, {0, "ncacn_np", 0, 0, 0}};
  for (int i = 0; i < 5; i++) {
    st = RpcStringBindingComposeA((BYTE *)b[i][0], (BYTE *)b[i][1], (BYTE *)b[i][2], (BYTE *)b[i][3], (BYTE *)b[i][4], (BYTE **)&s);
    printf("compose %ld %s\n", st, s);
    char *o[5] = {0};
    st = RpcStringBindingParseA((BYTE *)s, (BYTE **)o, (BYTE **)o + 1, (BYTE **)o + 2, (BYTE **)o + 3, (BYTE **)o + 4);
    printf("parse %ld", st);
    for (int k = 0; k < 5; k++) printf(" [%s]", o[k] ? o[k] : "NULL");
    puts("");
  }
  return 0;
}
