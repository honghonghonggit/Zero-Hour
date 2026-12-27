// 예외: 잘못된 주소, 0으로 나누기, 직접 던지기, 처리기 순서, C++ 예외
#include <windows.h>
#include <stdio.h>
#include <setjmp.h>
#include <stdexcept>
#include <string>
#include <vector>
#include <memory>
static jmp_buf out;
static int step;
typedef EXCEPTION_DISPOSITION (*Handler)(EXCEPTION_RECORD *, void *, CONTEXT *, void *);
struct Frame { Frame *prev; Handler h; };
#ifdef _WIN64 // 처리기 고리가 없으므로, 고치는 일도 먼저 보는 처리기가 한다
#define PUSH(fr)
#define POP(fr)
#define Eax Rax
#define Ecx Rcx
#define AX "rax"
#else
#define PUSH(fr) __asm__ volatile("movl %%fs:0, %0; movl %1, %%fs:0" : "=&r"((fr).prev) : "r"(&(fr)) : "memory")
#define POP(fr) __asm__ volatile("movl %0, %%fs:0" : : "r"((fr).prev) : "memory")
#define AX "eax"
#endif
static EXCEPTION_DISPOSITION fix(EXCEPTION_RECORD *r, void *f, CONTEXT *c, void *d) {
  printf("  처리기 %08lx 표시%lx 인자%lu", r->ExceptionCode, r->ExceptionFlags & 6, r->NumberParameters);
  if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) printf(" %lx %lx", (long)r->ExceptionInformation[0], (long)r->ExceptionInformation[1]);
  printf("\n");
  if (r->ExceptionFlags & 6) return ExceptionContinueSearch;
  if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && step == 1) { c->Eax = (size_t)&step; return ExceptionContinueExecution; }
  if (r->ExceptionCode == EXCEPTION_INT_DIVIDE_BY_ZERO) { c->Ecx = 5; return ExceptionContinueExecution; }
  if (r->ExceptionCode == 0xE0001234) return ExceptionContinueExecution;
  return ExceptionContinueSearch;
}
static LONG CALLBACK first(EXCEPTION_POINTERS *p) {
  if (p->ExceptionRecord->ExceptionCode >> 28 == 0xC || p->ExceptionRecord->ExceptionCode >> 28 == 0xE) printf("  먼저 봄 %08lx\n", p->ExceptionRecord->ExceptionCode);
#ifdef _WIN64
  if (fix(p->ExceptionRecord, NULL, p->ContextRecord, NULL) == ExceptionContinueExecution) return EXCEPTION_CONTINUE_EXECUTION;
#endif
  return EXCEPTION_CONTINUE_SEARCH;
}
static LONG WINAPI last(EXCEPTION_POINTERS *p) { printf("  마지막 %08lx\n", p->ExceptionRecord->ExceptionCode); longjmp(out, 9); }
struct Noisy { int n; Noisy(int n) : n(n) { printf("  만듦 %d\n", n); } ~Noisy() { printf("  치움 %d\n", n); } };
static int deep(int n) { Noisy x(n); if (!n) throw std::runtime_error("바닥"); return deep(n - 1) + 1; }
int main() {
  void *v = AddVectoredExceptionHandler(1, first);
  Frame f; f.h = fix; PUSH(f);
  step = 1; int got;
  __asm__ volatile("movl $0x10, %%eax; movl (%%" AX "), %0" : "=r"(got) : : "eax");
  printf("고쳐서 이어 감 %d\n", got);
  int q, r;
  __asm__ volatile("movl $100, %%eax; xorl %%edx, %%edx; xorl %%ecx, %%ecx; divl %%ecx" : "=a"(q), "=d"(r) : : "ecx");
  printf("나누기 %d %d\n", q, r);
  ULONG_PTR a[2] = {11, 22}; RaiseException(0xE0001234, 0, 2, a); printf("던지고 이어 감\n");
  SetUnhandledExceptionFilter(last);
  step = 2; int j = setjmp(out);
  if (!j) *(volatile int *)4 = 1; else printf("빠져나옴 %d\n", j);
  POP(f); RemoveVectoredExceptionHandler(v);
  try { deep(3); } catch (const std::logic_error &) { printf("아님\n"); } catch (const std::exception &e) { printf("받음 %s\n", e.what()); }
  try { try { throw 5; } catch (int &x) { x++; throw; } } catch (int x) { printf("다시 %d\n", x); }
  try { throw std::string("글자"); } catch (...) { printf("아무거나\n"); }
  try { std::vector<int> z; z.at(3); } catch (std::out_of_range &) { printf("범위\n"); }
  auto p = std::make_shared<Noisy>(77); auto s = p; printf("%ld\n", p.use_count());
  printf("끝 %d\n", std::uncaught_exceptions());
}
