// 그리기를 적어 두었다가 한꺼번에 다시 부르는 목록(glNewList). 함수 주소와 인자를 그대로 적고, 가리키던 자료는 베껴 둔다.
#pragma once
#define ARGS ((u32 *)__builtin_frame_address(0) + 2)
/** 적는 중이면 적는다. 적기만 하고 실행하지 않을 때 1. ptr은 자료를 가리키는 인자의 차례(없으면 -1) */
static int __attribute__((noinline)) record(void *fn, int n, const u32 *a, int ptr, const void *data, u32 size) {
  if (C->nest) return 0; // 목록을 되풀이하는 중에 불린 것은 다시 적지 않는다
  List *l = C->rec; u32 need = l->n + n + 2;
  if (need > l->room) { l->room = need * 2 + 64; l->code = resize(l->code, 4 * l->room); }
  u32 *p = l->code + l->n; p[0] = (u32)fn; p[1] = n | (ptr + 1) << 8; for (int i = 0; i < n; i++) p[2 + i] = a[i];
  if (ptr >= 0) { void *c = data ? alloc(size + 4) : NULL; if (c) memcpy(c, data, size); p[2 + ptr] = (u32)c; }
  l->n = need; return C->rec_mode == 0x1300;
}
#define REC(fn, n) do { if (C->rec && record(fn, n, ARGS, -1, NULL, 0)) return; } while (0)
#define RECP(fn, n, at, p, size) do { if (C->rec && record(fn, n, ARGS, at, p, size)) return; } while (0)
static void call(void *fn, int n, const u32 *a) { // 인자를 거꾸로 쌓고 부른다. 불린 쪽이 스택을 치운다
#ifdef _WIN64
  ((void (OP *)(uptr, uptr, uptr, uptr, uptr, uptr, uptr, uptr, uptr, uptr))fn)(a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
#else
  __asm__ volatile("test %%ecx,%%ecx\n jz 2f\n1: pushl -4(%%esi,%%ecx,4)\n dec %%ecx\n jnz 1b\n2: call *%%eax" : "+a"(fn), "+c"(n) : "S"(a) : "edx", "memory", "cc");
#endif
}
static List *find_list(u32 n) { for (List *l = C->sh ? C->sh->list : NULL; l; l = l->next) if (l->name == n) return l; return NULL; }
static void wipe(List *l) { for (u32 i = 0; i < l->n; i += 2 + (l->code[i + 1] & 255)) { int p = l->code[i + 1] >> 8; if (p) release((void *)l->code[i + 1 + p]); } release(l->code); l->code = NULL; l->n = l->room = 0; }
static void drop_list(u32 n) { if (!C->sh) return; for (List **p = &C->sh->list; *p; p = &(*p)->next) if ((*p)->name == n) { List *l = *p; *p = l->next; wipe(l); release(l); return; } }
static void play(u32 n) {
  List *l = find_list(n); if (!l || C->nest > 64) return; C->nest++;
  for (u32 i = 0; i < l->n; i += 2 + (l->code[i + 1] & 255)) call((void *)l->code[i], l->code[i + 1] & 255, l->code + i + 2);
  C->nest--;
}
void API glCallList(u32 n) { REC(glCallList, 1); play(n); }
void OP call_names(int n, const u32 *p) { u32 b = C->s.list_base; for (int i = 0; i < n; i++) play(b + p[i]); }
void API glCallLists(int n, u32 t, const void *v) {
  if (n <= 0) return; const u8 *p = v; u32 *l = alloc(4 * n);
  for (int i = 0; i < n; i++) switch (t) {
    case T_BYTE: l[i] = ((i8 *)p)[i]; break; case T_UBYTE: l[i] = p[i]; break; case T_SHORT: l[i] = ((i16 *)p)[i]; break; case T_USHORT: l[i] = ((u16 *)p)[i]; break; case T_INT: case T_UINT: l[i] = ((u32 *)p)[i]; break; case T_FLOAT: l[i] = (int)((float *)p)[i]; break;
    case T_2B: l[i] = p[2 * i] << 8 | p[2 * i + 1]; break; case T_3B: l[i] = p[3 * i] << 16 | p[3 * i + 1] << 8 | p[3 * i + 2]; break; case T_4B: l[i] = p[4 * i] << 24 | p[4 * i + 1] << 16 | p[4 * i + 2] << 8 | p[4 * i + 3]; break;
  }
  u32 a[2] = {n, (u32)l}; if (!C->rec || !record(call_names, 2, a, 1, l, 4 * n)) call_names(n, l); release(l);
}
void API glNewList(u32 n, u32 mode) {
  if (!n) { err(E_VALUE); return; } if (mode != 0x1300 && mode != 0x1301) { err(E_ENUM); return; } if (C->rec || !C->sh) { err(E_OP); return; }
  C->rec = alloc(sizeof(List)); C->rec->name = n; C->rec_mode = mode;
}
void API glEndList(void) { List *l = C->rec; if (!l) { err(E_OP); return; } C->rec = NULL; drop_list(l->name); l->next = C->sh->list; C->sh->list = l; }
u32 API glGenLists(int n) {
  if (n <= 0 || !C->sh) return 0; u32 m = 1; for (List *l = C->sh->list; l; l = l->next) if (l->name >= m) m = l->name + 1;
  for (int i = n - 1; i >= 0; i--) { List *l = alloc(sizeof *l); l->name = m + i; l->next = C->sh->list; C->sh->list = l; } return m;
}
void API glDeleteLists(u32 l, int n) { for (int i = 0; i < n; i++) drop_list(l + i); }
u8 API glIsList(u32 l) { return find_list(l) != NULL; }
void API glListBase(u32 b) { REC(glListBase, 1); C->s.list_base = b; }
