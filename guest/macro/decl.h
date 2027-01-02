// Declare로 적은 윈도우 함수를 바로 부른다. 값을 32비트 낱말로 펴서 스택에 쌓고, 부른 뒤 바뀐 것을 되돌려 놓는다.
#ifdef _WIN32
static NOINLINE u32 raw_call(void *fn, const u32 *w, int n, double *fp) {
  u32 r; if (fp) __asm__ volatile("movl %%esp, %%edi\n 1: testl %%ecx, %%ecx\n jz 2f\n decl %%ecx\n pushl (%%esi,%%ecx,4)\n jmp 1b\n 2: call *%%eax\n movl %%edi, %%esp\n fstpl %2" : "=a"(r), "+c"(n), "=m"(*fp) : "a"(fn), "S"(w) : "edx", "edi", "memory", "cc");
  else __asm__ volatile("movl %%esp, %%edi\n 1: testl %%ecx, %%ecx\n jz 2f\n decl %%ecx\n pushl (%%esi,%%ecx,4)\n jmp 1b\n 2: call *%%eax\n movl %%edi, %%esp" : "=a"(r), "+c"(n) : "a"(fn), "S"(w) : "edx", "edi", "memory", "cc");
  return r;
}
typedef struct { u8 *p; u32 n; Ref r; Ty ty; int how, at; u32 ptr; Str *s; } Back; // how: 1 값 하나, 2 배열의 여기부터, 3 글자(값으로), 4 글자(자리로), 5 묶음
static V win_call(Proc *p, N *args) {
  if (!p->fp) {
    Str *lib = p->lib; HMODULE h = LoadLibraryW(wide(lib)); if (!h) verr_f(53, "File not found: %s", lib); char b[200]; u32 k; u8 *s = w_ansi(p->alias, &k); snprintf(b, 200, "%s", (char *)s); free(s); p->fp = b[0] == '#' ? GetProcAddress(h, (char *)(uintptr_t)atoi(b + 1)) : GetProcAddress(h, b);
    if (!p->fp) { char z[260]; snprintf(z, 260, "Can't find DLL entry point %s in %s", b, name_of(lib)); missing_(str8(z)); verr_s(453, str8(z)); } if (!p->bound) { for (u32 i = 0; i < p->npar; i++) fix_ty(p->in, &p->loc[i].ty); p->bound = 1; }
  }
  u32 w[80]; int n = 0, nb = 0, hangul = 0, plain = 1; void *fn = p->fp; Back bk[40]; u32 i = 0; for (N *a = args; a; a = a->next, i++) {
    if (i >= p->npar || n > 76 || nb > 38) verr(450); Var *v = &p->loc[i]; N *x = a; int val = v->byval; if (x->t == E_BYVAL) val = 1, x = x->a; Ref r; int have = 0; if (x->t == E_MISS) { r.hold = INT(0); val = 1; } else have = ref(x, &r); V cur = have ? val1(&r) : r.hold; int t = v->ty.vt == VT_VAR || v->ty.arr ? vt(cur) : v->ty.vt; Back *k = &bk[nb]; memset(k, 0, sizeof *k);
    if (is_arr(cur) && !have) have = 0; if (t == VT_EMPTY || t == VT_NULL) t = VT_I4, cur = INT(0); if (cur == NOTHING) cur = INT(0), t = VT_I4;
    if (is_arr(cur) || (have && !val && r.hold != UNDEF && is_arr(r.hold) && t != VT_BSTR)) { // 배열의 한 칸을 넘기면 그 뒤가 쭉 이어져 있어야 한다
      Obj *o = O(is_arr(cur) ? cur : r.hold); u32 at = is_arr(cur) ? 0 : (u32)(r.p - o->el); Bin b = {0}; for (u32 j = at; j < o->len; j++) pack1(&b, o->el[j], &ARRP(o)->ty, M_MEM, 0); bput(&b, "\0\0\0\0\0\0\0", 8); k->p = b.p; k->n = b.n - 8; k->r.hold = VO(o); k->ptr = at; k->how = 2; nb++; plain = 0; w[n++] = (u32)(uintptr_t)b.p; continue; }
    if (t == VT_REC) { Bin b = {0}; Ty q = {VT_REC}; q.rec = O(cur)->u.host.p; pack(&b, cur, &q, M_MEM, 0); k->p = b.p; k->n = b.n; k->ty = q; k->r.hold = cur; k->how = 5; nb++; plain = 0; w[n++] = (u32)(uintptr_t)b.p; continue; }
    if (t == VT_BSTR) { u32 m; Str *s = cs(cur); u8 *q = w_ansi(s, &m), *big = more(m + 1024); memcpy(big, q, m); free(q); k->p = big; k->n = m; k->r = r; k->how = have ? val ? 3 : 4 : 0; k->ptr = (u32)(uintptr_t)big; if (val && s->s) { k->at = n + 1; k->s = s; for (u32 j = 0; j < s->len; j++) if (chars(s)[j] > 127) hangul = 1; } else plain = 0; if (val && !s->s) w[n++] = 0; else w[n++] = val ? (u32)(uintptr_t)big : (u32)(uintptr_t)&k->ptr; nb++; continue; }
    u8 o[8] = {0}; num_bytes(cur, t, o); u32 q[2]; memcpy(q, o, 8); if (val) { if (t == VT_I2) q[0] = (i32)(int16_t)q[0]; if (t == VT_BOOL) q[0] = (i32)(int16_t)q[0]; w[n++] = q[0]; if (wsz(t) == 8) w[n++] = q[1]; continue; }
    k->p = more(16); memcpy(k->p, o, 8); k->n = wsz(t); k->ty.vt = t; k->r = r; k->how = have ? 1 : 0; nb++; w[n++] = (u32)(uintptr_t)k->p;
  }
  if (i < p->npar) verr(449); 
  if (hangul && plain && p->alias->len < 190) { // 가짜 PC의 옛 프로그램 쪽은 1252라 한글이 깨진다. 글자만 넘기는 …A 함수는 짝인 …W로 부른다
    char b[200]; u32 k; u8 *s = w_ansi(p->alias, &k); snprintf(b, 200, "%s", (char *)s); free(s); k = (u32)strlen(b); void *f = 0; if (k > 2 && b[k - 1] == 'A' && strncmp(b, "lstr", 4)) { b[k - 1] = 'W'; HMODULE h = GetModuleHandleW(wide(p->lib)); if (!h) h = LoadLibraryW(wide(p->lib)); f = (void *)GetProcAddress(h, b); }
    if (f) { fn = f; for (int j = 0; j < nb; j++) if (bk[j].s) { Back *q = &bk[j]; free(q->p); q->n = q->s->len; q->p = more(q->n * 2 + 1024); memcpy(q->p, chars(q->s), q->n * 2); w[q->at - 1] = (u32)(uintptr_t)q->p; } } else hangul = 0;
  } else hangul = 0;
  double fp = 0; int fl = p->ret.vt == VT_R8 || p->ret.vt == VT_R4; Doing was = g_doing; SetLastError(0); u32 r = raw_call(fn, w, n, fl ? &fp : 0); g_err.dll = GetLastError(); g_doing = was;
  for (int j = 0; j < nb; j++) { Back *k = &bk[j]; switch (k->how) { case 1: { V v = bytes_num(k->p, k->ty.vt); store(&k->r, v, 0); break; } case 2: { Obj *o = O(k->r.hold); Un u = {k->p, k->n}; for (u32 e = k->ptr; e < o->len; e++) o->el[e] = unpack1(&u, o->el[e], &ARRP(o)->ty, M_MEM, 0); break; } case 3: if (hangul) { store(&k->r, VS(str16((u16 *)k->p, k->n)), 0); break; } case 4: { const u8 *s = k->how == 4 && k->ptr != (u32)(uintptr_t)k->p ? (u8 *)(uintptr_t)k->ptr : k->p; Str *t = ansi_w(s, k->how == 4 && s != k->p ? (u32)strlen((char *)s) : k->n); store(&k->r, VS(t), 0); break; } case 5: { Un u = {k->p, k->n}; unpack(&u, k->r.hold, &k->ty, M_MEM, 0); break; } } if (!(k->how == 5)) free(k->p); else free(k->p); }
  if (!p->kind) return UNDEF; switch (p->ret.vt) { case VT_R8: return DBL(fp); case VT_R4: return mk_sgl(fp); case VT_BSTR: return r ? VS(ansi_w((u8 *)(uintptr_t)r, (u32)strlen((char *)(uintptr_t)r))) : VS(a_empty); case VT_I2: return I2((int16_t)r); case VT_BOOL: return BOOL(r & 0xffff); case VT_UI1: return UI1(r); } return INT(r);
}
/// AddressOf: 윈도우가 부를 수 있는 작은 기계어 조각을 만들어 매크로의 프로시저로 잇는다
static u32 __cdecl enter_cb(Proc *p, u32 *w) { V a[16]; int n = p->npar < 16 ? p->npar : 16; for (int i = 0; i < n; i++) a[i] = INT(w[i]); Try t; t.up = g_try; t.fr = g_fr; g_try = &t; volatile u32 r = 0; if (!__builtin_setjmp(t.jb)) { if (!p->bound) bind(p); V v = call_v(p, p->in->cls ? 0 : home(p->in), a, n); r = v == UNDEF ? 0 : (u32)cl(v); } g_try = t.up; return r; }
u32 callback(Proc *p) { if (p->fp) return (u32)(uintptr_t)p->fp; u8 *c = VirtualAlloc(0, 4096, MEM_COMMIT, PAGE_EXECUTE_READWRITE); u8 k[] = {0x55, 0x89, 0xe5, 0x8d, 0x45, 8, 0x50, 0x68, 0, 0, 0, 0, 0xb8, 0, 0, 0, 0, 0xff, 0xd0, 0x89, 0xec, 0x5d, 0xc2, p->npar * 4, 0}; void *f = (void *)enter_cb; memcpy(k + 8, &p, 4); memcpy(k + 13, &f, 4); memcpy(c, k, sizeof k); p->fp = c; return (u32)(uintptr_t)c; }
#else
static V win_call(Proc *p, N *args) { verr_f(53, "File not found: %s", p->lib); }
u32 callback(Proc *p) { return 0; }
#endif
// 변수의 자리를 숫자로 달라는 것. 값을 우리 틀로 담고 있어 진짜 자리를 줄 수 없다
B_(f_varptr) { missing_(str8("VarPtr")); verr(5); } B_(f_strptr) { if (is_str(a[0]) && !S(a[0])->len) return INT(0); missing_(str8("StrPtr")); verr(5); }
