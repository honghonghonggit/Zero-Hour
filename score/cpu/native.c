// 진짜 CPU로 답을 만든다. 문제 파일을 읽어 코드를 그대로 실행하고, 끝난 뒤의 레지스터와 메모리를 적는다.
// gcc -m32 -O1 -no-pie native.c -o native && ./native cases.bin answers.bin (64비트는 -m64)
#define _GNU_SOURCE
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

struct Case { uint32_t len; uint8_t code[60]; uint64_t r[16], fl; uint8_t win[256], vec[320]; };
struct Ans { uint32_t fault, taken; uint64_t r[16], fl; uint8_t win[256], vec[320]; };

uint64_t g_r[16], g_fl;
uint32_t g_taken;
uintptr_t g_host, g_go;
static uint8_t stk[4096];
uintptr_t g_tmp;
uint8_t g_v[320] __attribute__((aligned(16)));
#define EACH(op) op(0) op(1) op(2) op(3) op(4) op(5) op(6) op(7)
#define LD(n) " movups g_v+16*" #n ",%xmm" #n "\n movq g_v+256+8*" #n ",%mm" #n "\n"
#define ST(n) " movups %xmm" #n ",g_v+16*" #n "\n movq %mm" #n ",g_v+256+8*" #n "\n"
static sigjmp_buf jb;
static void on_sig(int s) { siglongjmp(jb, s); }

void run_case(void);
extern char exit0[], exit1[];
#ifdef __x86_64__
#define MORE(op) op(8) op(9) op(10) op(11) op(12) op(13) op(14) op(15)
#define LX(n) " movups g_v+16*" #n ",%xmm" #n "\n"
#define SX(n) " movups %xmm" #n ",g_v+16*" #n "\n"
#define LR(n) " mov g_r+8*" #n ",%r" #n "\n"
#define SR(n) " mov %r" #n ",g_r+8*" #n "\n"
__asm__(
  ".globl run_case\nrun_case:\n push %rbx\n push %rbp\n push %r12\n push %r13\n push %r14\n push %r15\n mov %rsp, g_host\n mov g_tmp, %rsp\n"
  EACH(LD) MORE(LX) " emms\n fninit\n pushq g_fl\n popfq\n"
  " mov g_r+0,%rax\n mov g_r+8,%rcx\n mov g_r+16,%rdx\n mov g_r+24,%rbx\n mov g_r+40,%rbp\n mov g_r+48,%rsi\n mov g_r+56,%rdi\n"
  MORE(LR) " mov g_r+32,%rsp\n jmp *g_go\n"
  ".globl exit1\nexit1:\n movl $1, g_taken\n"
  ".globl exit0\nexit0:\n mov %rax,g_r+0\n mov %rcx,g_r+8\n mov %rdx,g_r+16\n mov %rbx,g_r+24\n mov %rsp,g_r+32\n mov %rbp,g_r+40\n mov %rsi,g_r+48\n mov %rdi,g_r+56\n"
  MORE(SR) EACH(ST) MORE(SX) " emms\n mov g_tmp,%rsp\n pushfq\n popq g_fl\n cld\n mov g_host,%rsp\n pop %r15\n pop %r14\n pop %r13\n pop %r12\n pop %rbp\n pop %rbx\n ret\n");
#else
__asm__(
  ".globl run_case\nrun_case:\n pusha\n mov %esp, g_host\n mov g_tmp, %esp\n"
  EACH(LD) " emms\n fninit\n fldcw cw53\n pushl g_fl\n popf\n"
  " mov g_r+0,%eax\n mov g_r+8,%ecx\n mov g_r+16,%edx\n mov g_r+24,%ebx\n mov g_r+40,%ebp\n mov g_r+48,%esi\n mov g_r+56,%edi\n mov g_r+32,%esp\n jmp *g_go\n"
  ".globl exit1\nexit1:\n movl $1, g_taken\n"
  ".globl exit0\nexit0:\n mov %eax,g_r+0\n mov %ecx,g_r+8\n mov %edx,g_r+16\n mov %ebx,g_r+24\n mov %esp,g_r+32\n mov %ebp,g_r+40\n mov %esi,g_r+48\n mov %edi,g_r+56\n"
  EACH(ST) " emms\n mov g_tmp,%esp\n pushf\n popl g_fl\n cld\n mov g_host,%esp\n popa\n ret\n"
  "cw53: .word 0x27f\n");
#endif

int main(int c, char **v) {
  uint8_t *data = mmap((void *)0x10000000, 4096, 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  uint8_t *code = mmap((void *)0x20000000, 4096, 7, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
  stack_t ss = {.ss_sp = malloc(65536), .ss_size = 65536};
  sigaltstack(&ss, 0);
  struct sigaction sa = {.sa_handler = on_sig, .sa_flags = SA_ONSTACK | SA_NODEFER};
  int sig[] = {SIGFPE, SIGILL, SIGSEGV, SIGBUS, SIGTRAP};
  for (int i = 0; i < 5; i++) sigaction(sig[i], &sa, 0);
  FILE *f = fopen(v[1], "rb"), *o = fopen(v[2], "wb");
  static struct Case k; static struct Ans a;
  g_tmp = (uintptr_t)(stk + 4000);
  g_go = (uintptr_t)code;
  while (fread(&k, sizeof k, 1, f) == 1) {
    memcpy(code, k.code, k.len);
    uint8_t *p = code + k.len;
    *p = 0xe9; *(int32_t *)(p + 1) = (int32_t)(exit0 - (char *)(p + 5)); p += 5;
    *p = 0xe9; *(int32_t *)(p + 1) = (int32_t)(exit1 - (char *)(p + 5));
    memset(data, 0, 4096); memcpy(data + 0x800, k.win, 256);
    memcpy(g_r, k.r, 128); g_fl = k.fl | 0x202; g_taken = 0; memcpy(g_v, k.vec, 320);
    memset(&a, 0, sizeof a);
    int s = sigsetjmp(jb, 1);
    if (!s) run_case(); else a.fault = s;
    a.taken = g_taken; memcpy(a.r, g_r, 128); a.fl = g_fl; memcpy(a.win, data + 0x800, 256); memcpy(a.vec, g_v, 320);
    fwrite(&a, sizeof a, 1, o);
  }
  fclose(o);
  return 0;
}
