// 메시지 보내기와 받기, 마우스와 글쇠, 타이머, 갈고리(hook)

// ---- 창 함수 부르기. 한 글자 체계(A)와 두 글자 체계(W) 사이를 옮긴다 ----

static uptr raw_call(u32 p, u32 h, u32 m, uptr a, uptr b) {
  uptr r = p ? ((Proc)p)(h, m, a, b) : 0;
  return p >= 0x70000000 ? WIDE(r) : r; // 우리 DLL의 창 함수는 u32로 답한다
}
enum { T_NO, T_IN, T_OUT, T_LEN, T_CREATE, T_CHAR, T_LINE, T_ITEM, T_ITEMLEN };
static int text_kind(Wnd *w, u32 m) {
  switch (m) {
    case 0xc: case 0x1b: return T_IN;
    case 0xd: return T_OUT;
    case 0xe: return T_LEN;
    case 1: case 0x81: return T_CREATE;
    case 0x102: case 0x103: case 0x106: case 0x107: return T_CHAR;
    case 0xc2: return T_IN; // EM_REPLACESEL
    case 0xc4: return T_LINE;
  }
  if (m >= 0x180 && m < 0x1b4) {
    if (w->style & 0x30 && !(w->style & 0x40)) return T_NO; // 주인이 그리는 목록은 글자가 아니라 값이다
    if (m == 0x180 || m == 0x181 || m == 0x18c || m == 0x18f || m == 0x1a2 || m == 0x18d || m == 0x196) return T_IN;
    if (m == 0x189) return T_ITEM;
    if (m == 0x18a) return T_ITEMLEN;
  }
  if (m >= 0x140 && m < 0x165) {
    if (w->style & 0x30 && !(w->style & 0x200)) return T_NO;
    if (m == 0x143 || m == 0x14a || m == 0x14c || m == 0x158 || m == 0x14d || m == 0x145) return T_IN;
    if (m == 0x148) return T_ITEM;
    if (m == 0x149) return T_ITEMLEN;
  }
  return T_NO;
}
/** from과 to는 두 글자 체계인가 */
static uptr convert_call(Wnd *w, u32 p, int from, int to, u32 h, u32 m, uptr a, uptr b) {
  int k = from == to ? T_NO : text_kind(w, m);
  uptr r;
  switch (k) {
    case T_IN: { void *t = to ? (void *)wide((char *)b) : (void *)narrow((wch *)b); r = raw_call(p, h, m, a, (u32)t); release(t); return r; }
    case T_OUT: {
      u32 n = a * 2 + 2; char *t = alloc(n);
      r = raw_call(p, h, m, to ? a : n, (u32)t);
      if (a) { if (to) { int k2 = WideCharToMultiByte(0, 0, (wch *)t, r, (char *)b, a - 1, NULL, NULL); if (!k2 && r) k2 = a - 1; ((char *)b)[k2] = 0; r = k2; } else { int k2 = MultiByteToWideChar(0, 0, t, r, (wch *)b, a - 1); if (!k2 && r) k2 = a - 1; ((wch *)b)[k2] = 0; r = k2; } }
      release(t); return r; }
    case T_CREATE: {
      Create c = *(Create *)b;
      c.name = c.name && *(u16 *)c.name != 0xffff ? to ? (void *)wide(c.name) : (void *)narrow(c.name) : c.name;
      void *cls = c.cls = IS_ID(c.cls) ? c.cls : to ? (void *)wide(c.cls) : (void *)narrow(c.cls);
      const void *nm = c.name;
      r = raw_call(p, h, m, a, (u32)&c);
      if (nm && nm != ((Create *)b)->name) release((void *)nm);
      free_id(cls); return r; }
    case T_CHAR: { wch u = a; char c[4] = {a}; if (to) MultiByteToWideChar(0, 0, c, 1, &u, 1); else { WideCharToMultiByte(0, 0, &u, 1, c, 2, NULL, NULL); u = (u8)c[0]; } return raw_call(p, h, m, u, b); }
    case T_LINE: {
      u32 n = *(u16 *)b; u16 *t = alloc(2 * n + 4); *t = n;
      r = raw_call(p, h, m, a, (u32)t);
      if (to) r = WideCharToMultiByte(0, 0, t, r, (char *)b, n, NULL, NULL); else r = MultiByteToWideChar(0, 0, (char *)t, r, (wch *)b, n);
      release(t); return r; }
    case T_ITEM: {
      int n = raw_call(p, h, m + 1, a, 0); if (n < 0) return n;
      void *t = alloc(2 * n + 4);
      r = raw_call(p, h, m, a, (u32)t);
      if ((int)r >= 0) { if (to) { r = WideCharToMultiByte(0, 0, t, r + 1, (char *)b, 2 * n + 2, NULL, NULL) - 1; } else r = MultiByteToWideChar(0, 0, t, r + 1, (wch *)b, n + 1) - 1; }
      release(t); return r; }
  }
  return raw_call(p, h, m, a, b);
}
static uptr call_wnd(Wnd *w, u32 m, uptr a, uptr b, int ansi) {
  if (hooks) { struct { uptr l, w; u32 m; uptr h; } s = {b, a, m, w->h}; call_hooks(4, 0, 0, (u32)&s); }
  u32 h = w->h; uptr r = convert_call(w, w->proc, !ansi, w->uni, h, m, a, b);
  if (hooks) { struct { uptr r, l, w; u32 m; uptr h; } s = {r, b, a, m, h}; call_hooks(12, 0, 0, (u32)&s); }
  return r;
}
static uptr call_proc(u32 p, u32 h, u32 m, uptr a, uptr b, int uni) {
  int u = uni; p = proc_in(p, &u);
  Wnd *w = W(h);
  return w ? convert_call(w, p, uni, u, h, m, a, b) : raw_call(p, h, m, a, b);
}
uptr API (CallWindowProcW)(u32 p, u32 h, u32 m, uptr a, uptr b) { return call_proc(p, h, m, a, b, 1); }
uptr API CallWindowProcA(u32 p, u32 h, u32 m, uptr a, uptr b) { return call_proc(p, h, m, a, b, 0); }

// ---- 보내기 ----

static void push_sent(Queue *q, Sent *s) { ENTER; Sent **p = &q->sent; while (*p) p = &(*p)->next; s->next = NULL; *p = s; LEAVE; ZhPoke(q->tid); }
static int run_sent(Queue *q) {
  int n = 0;
  for (;;) {
    ENTER; Sent *s = q->sent; if (s) q->sent = s->next; LEAVE;
    if (!s) return n;
    n++;
    Sent *was = q->now; q->now = s;
    Wnd *w = W(s->m.h);
    uptr r = w ? call_wnd(w, s->m.m, s->m.w, s->m.l, s->ansi) : 0;
    q->now = was;
    if (s->notify) { if (s->back) ((void (STD *)(u32, u32, uptr, uptr))s->back)(s->m.h, s->m.m, s->data, r); release(s); }
    else if (!s->done) { s->result = r; s->done = 1; ZhPoke(s->from); }
  }
}
static uptr send(u32 h, u32 m, uptr a, uptr b, int ansi, u32 timeout, int *ok) {
  if (ok) *ok = 1;
  if (h == 0xffff || h == TOPMOST) { // 모두에게
    u32 l[256]; int n = 0;
    for (Wnd *w = desk->child; w && n < 256; w = w->next) l[n++] = w->h;
    while (n--) if (W(l[n])) send(l[n], m, a, b, ansi, timeout, NULL);
    return 1;
  }
  Wnd *w = WE(h);
  if (!w) { if (ok) *ok = 0; return 0; }
  u32 me = fs_get(TID);
  if (!w->tid) return w->pid && (m == 0xd || m == 0xe) ? call_wnd(w, m, a, b, ansi) : 0; // 바탕 창. 탐색기의 창은 제목만 알려 준다
  if (w->tid == me) return call_wnd(w, m, a, b, ansi);
  Sent s = {NULL, {h, m, a, b}, ansi, me};
  push_sent(queue_of(w->tid), &s);
  Queue *q = mine();
  u32 end = ZhMs() + timeout;
  while (!s.done) {
    run_sent(q);
    if (s.done) break;
    int left = timeout == TOPMOST ? -1 : (int)(end - ZhMs());
    if (timeout != TOPMOST && left <= 0) { ENTER; for (Sent **p = &queue_of(w->tid)->sent; *p; p = &(*p)->next) if (*p == &s) { *p = s.next; break; } LEAVE; if (ok) *ok = 0; return 0; }
    if (!W(h)) { if (ok) *ok = 0; return 0; }
    ZhInput(NULL, left, 0);
  }
  return s.result;
}
uptr API (SendMessageW)(u32 h, u32 m, uptr a, uptr b) { return send(h, m, a, b, 0, TOPMOST, NULL); }
uptr API (SendMessageA)(u32 h, u32 m, uptr a, uptr b) { return send(h, m, a, b, 1, TOPMOST, NULL); }
u32 API SendMessageTimeoutW(u32 h, u32 m, uptr a, uptr b, u32 f, u32 t, uptr *r) { int ok; uptr v = send(h, m, a, b, 0, t, &ok); if (r) *r = v; return ok; }
u32 API SendMessageTimeoutA(u32 h, u32 m, uptr a, uptr b, u32 f, u32 t, uptr *r) { int ok; uptr v = send(h, m, a, b, 1, t, &ok); if (r) *r = v; return ok; }
static int notify(u32 h, u32 m, uptr a, uptr b, void *back, uptr data, int ansi) {
  WND(w, h, 0);
  if (w->tid == fs_get(TID)) { uptr r = call_wnd(w, m, a, b, ansi); if (back) ((void (STD *)(u32, u32, uptr, uptr))back)(h, m, data, r); return 1; }
  Sent *s = alloc(sizeof *s); *s = (Sent){NULL, {h, m, a, b}, ansi, fs_get(TID), 0, 0, 1, NULL, data};
  push_sent(queue_of(w->tid), s); return 1;
}
int API SendNotifyMessageW(u32 h, u32 m, uptr a, uptr b) { return h == 0xffff ? send(h, m, a, b, 0, 1000, NULL), 1 : notify(h, m, a, b, NULL, 0, 0); }
int API SendNotifyMessageA(u32 h, u32 m, uptr a, uptr b) { return h == 0xffff ? send(h, m, a, b, 1, 1000, NULL), 1 : notify(h, m, a, b, NULL, 0, 1); }
int API SendMessageCallbackW(u32 h, u32 m, uptr a, uptr b, void *f, uptr d) { return notify(h, m, a, b, f, d, 0); }
int API ReplyMessage(uptr r) { Sent *s = mine()->now; if (!s || s->notify || s->done) return 0; s->result = r; s->done = 1; ZhPoke(s->from); return 1; }
int API InSendMessage(void) { return mine()->now != NULL; }
u32 API InSendMessageEx(void *p) { Sent *s = mine()->now; return !s ? 0 : s->notify ? 2 : s->done ? 9 : 1; }

static int post(u32 tid, u32 h, u32 m, uptr a, uptr b) {
  Queue *q = queue_of(tid);
  ENTER;
  if (q->np >= 10000) { LEAVE; return 0; }
  if (q->np == q->cap) q->post = resize(q->post, (q->cap += 32) * sizeof(Msg));
  q->post[q->np++] = (Msg){h, m, a, b, ZhMs(), mouse};
  LEAVE;
  if (tid != fs_get(TID)) ZhPoke(tid);
  return 1;
}
int API PostMessageW(u32 h, u32 m, uptr a, uptr b) {
  if (!h) return post(fs_get(TID), 0, m, a, b);
  if (h == 0xffff) { for (Wnd *w = desk->child; w; w = w->next) post(w->tid, w->h, m, a, b); return 1; }
  WND(w, h, 0);
  return post(w->tid, h, m, a, b);
}
int API PostMessageA(u32 h, u32 m, uptr a, uptr b) { Wnd *w = W(h); if (w && w->uni && text_kind(w, m) == T_CHAR) { wch u = a; char c = a; MultiByteToWideChar(0, 0, &c, 1, &u, 1); a = u; } return PostMessageW(h, m, a, b); }
int API PostThreadMessageW(u32 t, u32 m, uptr a, uptr b) { return post(t, 0, m, a, b); }
int API PostThreadMessageA(u32 t, u32 m, uptr a, uptr b) { return post(t, 0, m, a, b); }
void API PostQuitMessage(int c) { Queue *q = mine(); q->quit = 1; q->code = c; }

// ---- 활성 창과 초점 ----

static void set_front(Wnd *w) { front = HW(w); present(); }
static void set_active(Wnd *w, int click) {
  if (!w || w == desk || is_child(w) || w->style & S_OFF) return;
  Queue *q = mine();
  if (w->tid != q->tid) { front = w->h; unlink_wnd(w); link_wnd(w, 0); post(w->tid, w->h, 0x8000 + 0x3f01, click, 0); present(); return; }
  u32 h = w->h, old = q->active;
  if (old == h && front == h) { goto raise; }
  if (hooks && call_hooks(5, 5, h, 0)) return;
  if (old && old != h && W(old)) { SendMessageW(old, 0x86, 0, h); if (W(old)) SendMessageW(old, 6, PACK(0, !!(W(old)->style & S_MIN)), h); }
  if (W(h) != w) return;
  int newapp = !front || !W(front);
  q->active = h; front = h;
  if (newapp) { ZhFront(1); SendMessageW(h, 0x1c, 1, 0); }
  if (W(h) != w) return;
raise:;
  Wnd *top = w->parent->child; while (top && top != w && (!(top->style & S_VIS) || top->owner == w)) top = top->next;
  if (top != w) { Pos p = {h, 0, 0, 0, 0, 0, 0x13}; change_pos(w, &p); }
  if (old != h && W(h) == w) {
    SendMessageW(h, 0x86, 1, old);
    if (W(h) == w) SendMessageW(h, 6, PACK(click ? 2 : 1, !!(w->style & S_MIN)), old);
    if (W(h) == w && (!q->focus || (q->focus != h && !IsChild(h, q->focus))) && q->active == h && !(w->style & S_MIN)) SetFocus(h);
  }
  present();
}
u32 API SetActiveWindow(u32 h) { WND(w, h, 0); u32 o = mine()->active; set_active(w, 0); return o; }
u32 API GetActiveWindow(void) { return mine()->active; }
u32 API GetForegroundWindow(void) { return front; }
int API SetForegroundWindow(u32 h) { WND(w, h, 0); set_active(top_of(w), 0); return 1; }
int API BringWindowToTop(u32 h) { return SetWindowPos(h, 0, 0, 0, 0, 0, 3); }
void API SwitchToThisWindow(u32 h, int f) { Wnd *w = W(h); if (w && w->style & S_MIN) ShowWindow(h, 9); SetForegroundWindow(h); }
int API AllowSetForegroundWindow(u32 p) { return 1; }
int API LockSetForegroundWindow(u32 p) { return 1; }
int API AttachThreadInput(u32 a, u32 b, int on) { return 1; }
u32 API SetFocus(u32 h) {
  Queue *q = mine();
  u32 old = q->focus;
  if (h) {
    WND(w, h, 0);
    for (Wnd *p = w; p && p != desk; p = p->parent) if (p->style & S_OFF || p->style & S_MIN) return 0;
    Wnd *t = top_of(w);
    if (t->h != q->active && t->tid == q->tid) { set_active(t, 0); if (!W(h)) return 0; }
  }
  if (old == h || q->focus == h) return old;
  old = q->focus;
  if (hooks && call_hooks(5, 9, h, old)) return 0;
  q->focus = h;
  if (old && W(old)) SendMessageW(old, 8, h, 0);
  if (h && q->focus == h && W(h)) SendMessageW(h, 7, old, 0);
  return old;
}
u32 API GetFocus(void) { return mine()->focus; }
u32 API GetCapture(void) { return mine()->capture; }
u32 API SetCapture(u32 h) { Queue *q = mine(); u32 o = q->capture; if (h && !W(h)) return 0; q->capture = h; if (o && W(o)) SendMessageW(o, 0x215, 0, h); return o; }
int API ReleaseCapture(void) { SetCapture(0); return 1; }
typedef struct { u32 size, flags; uptr active, focus, capture, menu, moving, caret; Rect rc; } GuiInfo;
int API GetGUIThreadInfo(u32 t, GuiInfo *p) { Queue *q = t ? queue_of(t) : front && W(front) ? queue_of(W(front)->tid) : mine(); p->flags = 0; p->active = q->active; p->focus = q->focus; p->capture = q->capture; memset(&p->menu, 0, sizeof *p - ((u8 *)&p->menu - (u8 *)p)); return 1; }

// ---- 타이머 ----

static u32 add_timer(u32 h, u32 id, u32 ms, u32 proc, int sys) {
  static u32 next = 0x7fff;
  if (ms < 10) ms = 10;
  if (h && !W(h)) return 0;
  Timer *t = timers;
  for (; t; t = t->next) if (t->h == h && t->id == id && t->sys == sys && (h || id)) break;
  if (!t) { t = alloc(sizeof *t); t->next = timers; timers = t; if (!h) id = next--; }
  *t = (Timer){t->next, h, id, ms, ZhMs() + ms, proc, h ? W(h)->tid : fs_get(TID), sys};
  return h && !id ? 1 : id;
}
u32 API SetTimer(u32 h, u32 id, u32 ms, void *f) { return add_timer(h, id, ms, (u32)f, 0); }
u32 API SetSystemTimer(u32 h, u32 id, u32 ms, void *f) { return add_timer(h, id, ms, (u32)f, 1); }
static int kill(u32 h, u32 id, int sys) { for (Timer **p = &timers; *p; p = &(*p)->next) if ((*p)->h == h && (*p)->id == id && (*p)->sys == sys) { Timer *t = *p; *p = t->next; release(t); return 1; } return 0; }
int API KillTimer(u32 h, u32 id) { return kill(h, id, 0); }

// ---- 갈고리 ----

static uptr run_hook(Hook *k, int code, uptr a, uptr b) { return k ? ((uptr (STD *)(int, uptr, uptr))k->proc)(code, a, b) : 0; }
static u32 call_hooks(int kind, int code, uptr a, uptr b) {
  u32 me = fs_get(TID);
  for (Hook *k = hooks; k; k = k->next) if (k->kind == kind && (!k->tid || k->tid == me)) {
    Queue *q = mine();
    if (q->hookn >= 16) return 0;
    q->hooks[q->hookn++] = (u32)k;
    u32 r = run_hook(k, code, a, b);
    q->hookn--;
    return r;
  }
  return 0;
}
u32 API SetWindowsHookExW(int kind, u32 f, u32 inst, u32 tid) { Hook *k = alloc(sizeof *k); *k = (Hook){hooks, kind, f, tid}; hooks = k; return (u32)k; }
u32 API SetWindowsHookExA(int kind, u32 f, u32 inst, u32 tid) { return SetWindowsHookExW(kind, f, inst, tid); }
u32 API SetWindowsHookW(int kind, u32 f) { return SetWindowsHookExW(kind, f, 0, fs_get(TID)); }
int API UnhookWindowsHookEx(u32 h) { for (Hook **p = &hooks; *p; p = &(*p)->next) if ((u32)*p == h) { *p = (*p)->next; return 1; } return 0; }
uptr API CallNextHookEx(u32 h, int code, uptr a, uptr b) {
  Queue *q = mine();
  if (!q->hookn) return 0;
  Hook *me = (Hook *)q->hooks[q->hookn - 1];
  for (Hook *k = me->next; k; k = k->next) if (k->kind == me->kind && (!k->tid || k->tid == q->tid)) { q->hooks[q->hookn - 1] = (u32)k; uptr r = run_hook(k, code, a, b); q->hooks[q->hookn - 1] = (u32)me; return r; }
  return 0;
}
u32 API SetWinEventHook(u32 a, u32 b, u32 c, void *d, u32 e, u32 f, u32 g) { return 0; }
int API UnhookWinEvent(u32 h) { return 1; }
void API NotifyWinEvent(u32 e, u32 h, int o, int c) {}
int API CallMsgFilterW(Msg *m, int code) { return call_hooks(-1, code, 0, (u32)m) || call_hooks(6, code, 0, (u32)m); }
int API CallMsgFilterA(Msg *m, int code) { return CallMsgFilterW(m, code); }

// ---- 바깥에서 들어온 마우스와 글쇠 ----

static u32 buttons(void) { return (keys[1] >> 7) | (keys[2] >> 7) << 1 | (keys[16] >> 7) << 2 | (keys[17] >> 7) << 3 | (keys[4] >> 7) << 4; }
static void hover_to(Queue *q, Wnd *w) {
  if (q->track && q->track != HW(w)) { post(q->tid, q->track, 0x2a3, 0, 0); q->track = 0; q->hoverat = 0; }
  if (q->track && q->hover) q->hoverat = ZhMs() + 400;
}
/** 날것 하나를 어느 창의 무슨 메시지인지 정해서 q->ready에 넣는다 */
/** 사용자가 다른 프로그램으로 옮겨 가거나(on이 0) 이 프로그램으로 돌아왔다 */
static void switch_app(Queue *q, int on) {
  if (on) {
    Wnd *w = W(last_front); u32 f = last_focus; last_front = last_focus = 0;
    if (front || !w) return;
    set_active(w, 0);
    if (W(f) && q->active == w->h) SetFocus(f);
    return;
  }
  Wnd *w = W(front);
  if (!w) return;
  u32 h = w->h; last_front = h; last_focus = q->focus; front = 0; q->active = 0;
  SendMessageW(h, 0x86, 0, 0);
  if (W(h)) SendMessageW(h, 6, 0, 0);
  if (W(h)) SendMessageW(h, 0x1c, 0, 0);
  if (q->focus) { u32 f = q->focus; q->focus = 0; if (W(f)) SendMessageW(f, 8, 0, 0); }
  present();
}
static u32 touched; // 사람이 마지막으로 마우스나 글쇠를 만진 때
static void cook(Queue *q, Raw r) {
  if (r.m != 0x1c) touched = ZhMs();
  if (r.m == 0x1c) { switch_app(q, r.w); return; }
  if (r.m >= 0x100 && r.m <= 0x109) {
    u32 vk = r.w & 255, sys = 0, bits = 1 | r.l & 0x1ff0000;
    Wnd *f = W(q->focus ? q->focus : q->active);
    if (r.m == 0x102) { if (f) { q->ready = (Msg){f->h, 0x102, r.w, 1, ZhMs(), mouse}; q->has = 1; } return; }
    int down = r.m == 0x100;
    int gen = vk == 0xa0 || vk == 0xa1 ? 16 : vk == 0xa2 || vk == 0xa3 ? 17 : vk == 0xa4 || vk == 0xa5 ? 18 : vk;
    int was = keys[gen] & 0x80;
    if (down && !was) keys[gen] ^= 1;
    keys[gen] = keys[gen] & 1 | (down ? 0x80 : 0);
    if (gen != vk) keys[vk] = keys[gen]; else if (gen >= 16 && gen <= 18) keys[0xa0 + (gen - 16) * 2] = keys[gen];
    if (keys[18] & 0x80 && !(keys[17] & 0x80)) sys = 1, bits |= 1 << 29;
    if (gen == 18 || gen == 0x79 && !(keys[16] & 0x80)) sys = gen == 0x79 || down || !(keys[17] & 0x80);
    static int alone; // Alt만 눌렀다 떼면 메뉴로 간다
    if (down) alone = gen == 18;
    if (was) bits |= 1u << 30;
    if (!down) bits |= 3u << 30;
    if (!f) return;
    q->ready = (Msg){f->h, (down ? 0x100 : 0x101) + (sys ? 4 : 0), gen, bits, ZhMs(), mouse}; q->has = 1;
    if (!down && gen == 18 && !alone) q->ready.m = 0x105, q->ready.w = 18, q->ready.l |= 0x2000;
    return;
  }
  if (r.m < 0x200 || r.m > 0x20e) return;
  int wheel = r.m == 0x20a || r.m == 0x20e;
  mouse = (Pt){LO(r.l), HI(r.l)};
  u32 m = r.m;
  static const u8 vk[] = {0, 1, 1, 0, 2, 2, 0, 4, 4};
  if (m >= 0x201 && m <= 0x208 && m % 3 != 2) { int v = vk[m - 0x200]; if (v) keys[v] = (m - 0x200) % 3 == 1 ? 0x80 | (keys[v] ^ 1) & 1 : keys[v] & 1; }
  int ht = 1; Wnd *w;
  int down = m == 0x201 || m == 0x204 || m == 0x207;
  if (wheel) {
    w = at_point(mouse, &ht); // 요즘 윈도우처럼 커서 아래 창을 굴린다
    if (!w || w->tid != q->tid) w = W(q->focus);
    if (w) { q->ready = (Msg){w->h, m, r.w & 0xffff0000 | buttons(), PACK(mouse.x, mouse.y), ZhMs(), mouse}; q->has = 1; }
    return;
  }
  w = q->capture ? W(q->capture) : at_point(mouse, &ht);
  if (!w) { hover_to(q, NULL); return; }
  if (w->tid != q->tid) return;
  if (!q->capture && top_of(w)->style & S_OFF) { // 대화상자에 막힌 창
    if (down) { MessageBeep(0); Wnd *t = top_of(w); for (Wnd *o = desk->child; o; o = o->next) if (o->owner == t && o->style & S_VIS && !(o->style & S_OFF)) { set_active(o, 0); break; } }
    SendMessageW(w->h, 0x20, w->h, PACK(-2, m));
    return;
  }
  if (!q->capture) {
    if (down) {
      Wnd *t = top_of(w);
      if (t->h != q->active || front != t->h) { int a = SendMessageW(w->h, 0x21, t->h, PACK(ht, m)); if (a != 3 && a != 4) set_active(t, 1); if (a == 2 || a == 4) return; if (!W(w->h)) return; }
      if (is_child(w)) for (Wnd *p = w; is_child(p) && !(p->ex & E_NONOTIFY); p = p->parent) { Pt at = {mouse.x - p->parent->cli.l, mouse.y - p->parent->cli.t}; SendMessageW(p->parent->h, 0x210, m, PACK(at.x, at.y)); }
    }
    SendMessageW(w->h, 0x20, w->h, PACK(ht, m));
  }
  hover_to(q, w);
  if (down) {
    u32 now = ZhMs(); int dx = mouse.x - click_at.x, dy = mouse.y - click_at.y;
    int two = last_click == w && click_msg == m && now - click_time < 500 && dx < 4 && dx > -4 && dy < 4 && dy > -4;
    last_click = two ? NULL : w; click_time = now; click_msg = m; click_at = mouse;
    if (two && (w->cls->style & 8 || ht != 1)) m += 2;
  }
  if (ht == 1 || q->capture) q->ready = (Msg){w->h, m, buttons(), PACK(mouse.x - w->cli.l, mouse.y - w->cli.t), ZhMs(), mouse};
  else q->ready = (Msg){w->h, m - 0x160, ht, PACK(mouse.x, mouse.y), ZhMs(), mouse};
  q->has = 1;
}
/** 바깥 입력을 가져온다. 다른 스레드의 창 것이면 그쪽에 넘긴다 */
static int fetch(Queue *q, int wait) {
  Raw r;
  if (!ZhInput(&r, wait, 1)) return 0;
  Queue *to = q;
  if (r.m < 0x200) { Wnd *w = W(front ? front : last_front); if (w) to = queue_of(w->tid); }
  else { Pt p = {LO(r.l), HI(r.l)}; int any = 0; for (Queue *k = queues; k; k = k->next) if (k->capture) { to = k; any = 1; } if (!any) { Wnd *w = hit(desk, p.x, p.y, 1); if (w) to = queue_of(w->tid); } }
  if (to->nr == 64) return 1;
  if (r.m == 0x200 && to->nr && to->raw[to->nr - 1].m == 0x200) to->raw[to->nr - 1] = r; else to->raw[to->nr++] = r;
  if (to != q) ZhPoke(to->tid);
  return 1;
}
static int wanted(const Msg *m, u32 h, u32 lo, u32 hi) {
  if (h == TOPMOST ? m->h : h && m->h != h && !IsChild(h, m->h)) return 0;
  return !(lo | hi) || (m->m >= lo && m->m <= hi);
}
static Wnd *to_paint(Wnd *p, u32 tid, u32 h) {
  for (Wnd *w = p->child; w; w = w->next) {
    if (!(w->style & S_VIS)) continue;
    if (w->tid == tid && (!h || w->h == h || IsChild(h, w->h))) {
      if (w->ncdirty) { w->ncdirty = 0; SendMessageW(w->h, 0x85, 1, 0); return to_paint(p, tid, h); }
      if (w->updh && w->upd->n && w->h != frozen) return w;
    }
    Wnd *c = to_paint(w, tid, h);
    if (c) return c;
  }
  return NULL;
}
static int peek(Queue *q, Msg *m, u32 h, u32 lo, u32 hi, int take) {
  static u32 busy;
  run_sent(q);
  for (int i = 0; i < q->np; i++) if (wanted(&q->post[i], h, lo, hi)) {
    *m = q->post[i];
    if (m->m == 0x8000 + 0x3f01) { ENTER; q->np--; memmove(q->post + i, q->post + i + 1, (q->np - i) * sizeof(Msg)); LEAVE; Wnd *w = W(m->h); if (w) { front = 0; set_active(w, m->w); } i--; continue; }
    if (take) { ENTER; q->np--; memmove(q->post + i, q->post + i + 1, (q->np - i) * sizeof(Msg)); LEAVE; }
    return 1;
  }
  if (q->quit) { *m = (Msg){0, 0x12, q->code, 0, ZhMs(), mouse}; if (take) q->quit = 0; return 1; }
  while (fetch(q, 0));
  for (;;) {
    while (!q->has && q->nr) { Raw r = q->raw[0]; q->nr--; memmove(q->raw, q->raw + 1, q->nr * sizeof(Raw)); cook(q, r); }
    if (!q->has) break;
    if (!W(q->ready.h)) { q->has = 0; continue; }
    if (!wanted(&q->ready, h, lo, hi)) break;
    *m = q->ready;
    if (take) q->has = 0;
    if (hooks) { if (m->m < 0x200 ? call_hooks(2, take ? 0 : 3, m->w, m->l) : 0) { q->has = 0; continue; } if (m->m >= 0x200 || m->m < 0x100) { struct { Pt at; uptr h; u32 where; uptr more; } s = {m->pt, m->h, 1, 0}; if (call_hooks(7, take ? 0 : 3, m->m, (u32)&s)) { q->has = 0; continue; } } }
    return 1;
  }
  if (q->np) for (int i = 0; i < q->np; i++) if (wanted(&q->post[i], h, lo, hi)) return peek(q, m, h, lo, hi, take);
  if (!(lo | hi) || (lo <= 0xf && hi >= 0xf)) { Wnd *w = to_paint(desk, q->tid, h == TOPMOST ? 0 : h); if (w) { *m = (Msg){w->h, 0xf, 0, 0, ZhMs(), mouse}; return 1; } }
  u32 now = ZhMs();
  if (q->track && q->hoverat && (int)(now - q->hoverat) >= 0) { q->hoverat = 0; Wnd *w = W(q->track); if (w) { *m = (Msg){w->h, 0x2a1, buttons(), PACK(mouse.x - w->cli.l, mouse.y - w->cli.t), now, mouse}; if (wanted(m, h, lo, hi)) return 1; } }
  for (Timer *t = timers; t; t = t->next) if (t->tid == q->tid && (int)(now - t->due) >= 0) {
    Msg k = {t->h, t->sys ? 0x118 : 0x113, t->id, t->proc, now, mouse};
    if (!wanted(&k, h, lo, hi)) continue;
    if (take) { t->due = now + t->ms; Timer **p = &timers; while (*p != t) p = &(*p)->next; *p = t->next; t->next = NULL; while (*p) p = &(*p)->next; *p = t; } // 차례를 맨 뒤로
    *m = k;
    return 1;
  }
  return 0;
}
/** 다음 타이머까지 남은 시간(ms). 없으면 -1 */
static int next_due(Queue *q) {
  int best = -1; u32 now = ZhMs();
  for (Timer *t = timers; t; t = t->next) if (t->tid == q->tid) { int d = MAX(0, (int)(t->due - now)); if (best < 0 || d < best) best = d; }
  if (q->track && q->hoverat) { int d = MAX(0, (int)(q->hoverat - now)); if (best < 0 || d < best) best = d; }
  return best;
}
static void wait_input(Queue *q) { if (!q->sent && !q->np && !q->nr && !q->has) ZhInput(NULL, next_due(q), 2); }
int API GetMessageW(Msg *m, u32 h, u32 lo, u32 hi) {
  Queue *q = mine();
  if (h && h != TOPMOST && !W(h)) { SetLastError(1400); return -1; }
  while (!peek(q, m, h, lo, hi, 1)) { if (q->np || q->nr || q->has) { Sleep(1); if (q->has && !wanted(&q->ready, h, lo, hi) && !q->np) ZhInput(NULL, 20, 0); } else wait_input(q); }
  q->last = *m;
  if (hooks) call_hooks(3, 0, 1, (u32)m);
  return m->m != 0x12;
}
static void msg_to_a(Msg *m) { Wnd *w = W(m->h); if (w && text_kind(w, m->m) == T_CHAR) { char c[4] = {0}; wch u = m->w; WideCharToMultiByte(0, 0, &u, 1, c, 2, NULL, NULL); m->w = (u8)c[0]; } }
int API GetMessageA(Msg *m, u32 h, u32 lo, u32 hi) { int r = GetMessageW(m, h, lo, hi); if (r > 0) msg_to_a(m); return r; }
int API PeekMessageW(Msg *m, u32 h, u32 lo, u32 hi, u32 f) {
  Queue *q = mine();
  if (!peek(q, m, h, lo, hi, f & 1)) return 0;
  if (f & 1) q->last = *m;
  if (hooks) call_hooks(3, 0, f & 1, (u32)m);
  return 1;
}
int API PeekMessageA(Msg *m, u32 h, u32 lo, u32 hi, u32 f) { int r = PeekMessageW(m, h, lo, hi, f); if (r) msg_to_a(m); return r; }
int API WaitMessage(void) { Queue *q = mine(); Msg m; while (!peek(q, &m, 0, 0, 0, 0)) wait_input(q); return 1; }
u32 API GetQueueStatus(u32 f) { Queue *q = mine(); Msg m; while (fetch(q, 0)); u32 s = (q->np ? 8 : 0) | (q->nr || q->has ? 7 : 0) | (to_paint(desk, q->tid, 0) ? 0x20 : 0) | (q->sent ? 0x40 : 0); if (!next_due(q)) s |= 0x10; s &= f; return s | s << 16; }
int API GetInputState(void) { return (GetQueueStatus(7) & 7) != 0; }
u32 API MsgWaitForMultipleObjects(u32 n, const uptr *h, int all, u32 ms, u32 mask) {
  Queue *q = mine(); Msg m; u32 end = ZhMs() + ms;
  for (;;) {
    if (GetQueueStatus(mask) >> 16) return n;
    if (n) { u32 r = WaitForMultipleObjects(n, h, all, 0); if (r != 0x102) return r; }
    int left = ms == TOPMOST ? 0x7fffffff : (int)(end - ZhMs());
    if (left <= 0) return 0x102;
    int d = next_due(q); if (d >= 0 && d < left) left = d;
    if (n && left > 20) left = 20;
    ZhInput(NULL, left == 0x7fffffff ? -1 : MAX(1, left), 2);
  }
}
u32 API MsgWaitForMultipleObjectsEx(u32 n, const uptr *h, u32 ms, u32 mask, u32 f) { return MsgWaitForMultipleObjects(n, h, f & 1, ms, mask); }
u32 API WaitForInputIdle(u32 p, u32 ms) { return 0; }

static wch key_char(u32 vk) { // 미국 자판
  int sh = keys[16] >> 7, cap = keys[20] & 1, ctrl = keys[17] >> 7;
  static const char top[] = ")!@#$%^&*(", o1[] = ";=,-./`", o2[] = ":+<_>?~", p1[] = "[\\]'", p2[] = "{|}\"";
  if (vk >= 'A' && vk <= 'Z') return ctrl ? vk - 64 : vk + (sh ^ cap ? 0 : 32);
  if (ctrl) return vk == 13 ? 10 : vk == 8 ? 127 : vk == 27 ? 27 : vk == 0xdb ? 27 : vk == 0xdc ? 28 : vk == 0xdd ? 29 : vk == 32 ? 32 : 0;
  if (vk >= '0' && vk <= '9') return sh ? top[vk - '0'] : vk;
  if (vk >= 0x60 && vk <= 0x69) return vk - 0x30;
  switch (vk) { case 8: case 9: case 13: case 27: case 32: return vk; case 0x6a: return '*'; case 0x6b: return '+'; case 0x6d: return '-'; case 0x6e: return '.'; case 0x6f: return '/'; }
  if (vk >= 0xba && vk <= 0xc0) return sh ? o2[vk - 0xba] : o1[vk - 0xba];
  if (vk >= 0xdb && vk <= 0xde) return sh ? p2[vk - 0xdb] : p1[vk - 0xdb];
  return 0;
}
int API TranslateMessage(const Msg *m) {
  if (m->m != 0x100 && m->m != 0x104) return m->m == 0x101 || m->m == 0x105;
  if (m->l & 1 << 25) return 1; // 바깥에서 글자를 따로 준다(한글처럼)
  wch c = key_char(m->w);
  if (c) { Queue *q = queue_of(fs_get(TID)); post(q->tid, m->h, m->m == 0x100 ? 0x102 : 0x106, c, m->l); ENTER; Msg t = q->post[q->np - 1]; memmove(q->post + 1, q->post, (q->np - 1) * sizeof(Msg)); q->post[0] = t; LEAVE; }
  return 1;
}
static uptr dispatch(const Msg *m, int ansi) {
  if ((m->m == 0x113 || m->m == 0x118) && m->l) return ((Proc)m->l)(m->h, m->m, m->w, ZhMs());
  Wnd *w = W(m->h);
  return w ? call_wnd(w, m->m, m->w, m->l, ansi) : 0;
}
uptr API (DispatchMessageW)(const Msg *m) { return dispatch(m, 0); }
uptr API DispatchMessageA(const Msg *m) { return dispatch(m, 1); }
u32 API GetMessagePos(void) { Pt p = mine()->last.pt; return PACK(p.x, p.y); }
int API GetMessageTime(void) { return mine()->last.time; }
u32 API GetMessageExtraInfo(void) { return 0; }
u32 API SetMessageExtraInfo(u32 v) { return 0; }
i16 API GetKeyState(int k) { k &= 255; return (keys[k] & 0x80 ? 0x8000 : 0) | keys[k] & 1; }
i16 API GetAsyncKeyState(int k) { while (fetch(mine(), 0)); return keys[k & 255] & 0x80 ? 0x8000 : 0; }
int API GetKeyboardState(u8 *p) { memcpy(p, keys, 256); return 1; }
int API SetKeyboardState(const u8 *p) { memcpy(keys, p, 256); return 1; }
int API GetCursorPos(Pt *p) { u32 at = ZhAsked(1, __builtin_return_address(0), 0); *p = at ? (Pt){LO(at), HI(at)} : mouse; return 1; }
int API SetCursorPos(int x, int y) { mouse = (Pt){x, y}; return 1; }
int API GetCursorInfo(struct { u32 size, flags; uptr shape; Pt at; } *p) { p->flags = 1; p->shape = cursor_now; p->at = mouse; return 1; }
int API TrackMouseEvent(Track *p) {
  Queue *q = mine();
  if (p->flags & 0x40000000) { p->flags = (q->hover ? 1 : 0) | (q->track ? 2 : 0); p->h = q->track; return 1; }
  if (p->flags & 0x80000000) { if (q->track == p->h) { q->track = 0; q->hoverat = 0; } return 1; }
  int c; Wnd *w = at_point(mouse, &c);
  if (HW(w) != p->h && q->capture != p->h) { if (p->flags & 2) PostMessageW(p->h, 0x2a3, 0, 0); return 1; }
  q->track = p->h; q->hover = p->flags & 1; q->hoverat = p->flags & 1 ? ZhMs() + (p->wait && p->wait != TOPMOST ? p->wait : 400) : 0;
  return 1;
}
int API DragDetect(u32 h, Pt p) {
  SetCapture(h); Msg m;
  while (GetMessageW(&m, 0, 0, 0)) { if (m.m == 0x202 || GetCapture() != h) { ReleaseCapture(); return 0; } if (m.m == 0x200) { int dx = m.pt.x - p.x, dy = m.pt.y - p.y; if (dx > 4 || dx < -4 || dy > 4 || dy < -4) { ReleaseCapture(); return 1; } } else DispatchMessageW(&m); }
  return 0;
}
u32 API MapVirtualKeyW(u32 c, u32 t) {
  static const char rows[] = "\0\0331234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
  if (t == 2) return c >= 'A' && c <= 'Z' || c >= '0' && c <= '9' ? c : key_char(c);
  if (t == 0) { if (c >= 0x70 && c <= 0x79) return 0x3b + c - 0x70; switch (c) { case 0x10: return 0x2a; case 0x11: return 0x1d; case 0x12: return 0x38; case 0x25: return 0x4b; case 0x26: return 0x48; case 0x27: return 0x4d; case 0x28: return 0x50; case 0x2e: return 0x53; case 0x2d: return 0x52; case 0x21: return 0x49; case 0x22: return 0x51; case 0x23: return 0x4f; case 0x24: return 0x47; } for (u32 i = 1; i < sizeof rows - 1; i++) { char r = rows[i]; if (r >= 'a' && r <= 'z') r -= 32; if (r && (u32)r == c) return i; } return 0; }
  if (c >= 0x3b && c <= 0x44) return 0x70 + c - 0x3b;
  if (c == 0x2a || c == 0x36) return 16; if (c == 0x1d) return 17; if (c == 0x38) return 18;
  if (c < sizeof rows - 1) { char r = rows[c]; if (r >= 'a' && r <= 'z') return r - 32; if (r >= '0' && r <= '9' || r == 8 || r == 9 || r == 13 || r == 27 || r == 32) return r; static const char o[] = ";=,-./`"; for (int i = 0; i < 7; i++) if (r == o[i]) return 0xba + i; static const char p[] = "[\\]'"; for (int i = 0; i < 4; i++) if (r == p[i]) return 0xdb + i; }
  return 0;
}
u32 API MapVirtualKeyA(u32 c, u32 t) { return MapVirtualKeyW(c, t); }
u32 API MapVirtualKeyExW(u32 c, u32 t, u32 l) { return MapVirtualKeyW(c, t); }
u32 API MapVirtualKeyExA(u32 c, u32 t, u32 l) { return MapVirtualKeyW(c, t); }
int API ToUnicode(u32 vk, u32 sc, const u8 *st, wch *b, int n, u32 f) { u8 t[256]; if (st) { memcpy(t, keys, 256); memcpy(keys, st, 256); } wch c = key_char(vk); if (st) memcpy(keys, t, 256); if (!c || !n) return 0; b[0] = c; if (n > 1) b[1] = 0; return 1; }
int API ToUnicodeEx(u32 vk, u32 sc, const u8 *st, wch *b, int n, u32 f, u32 l) { return ToUnicode(vk, sc, st, b, n, f); }
int API ToAscii(u32 vk, u32 sc, const u8 *st, u16 *b, u32 f) { wch c[2]; int r = ToUnicode(vk, sc, st, c, 2, f); if (r) *b = c[0]; return r; }
int API ToAsciiEx(u32 vk, u32 sc, const u8 *st, u16 *b, u32 f, u32 l) { return ToAscii(vk, sc, st, b, f); }
i16 API VkKeyScanW(wch c) { for (int sh = 0; sh < 2; sh++) { u8 s = keys[16], k = keys[20], ct = keys[17]; keys[16] = sh ? 0x80 : 0; keys[20] = keys[17] = 0; int r = -1; for (int v = 8; v < 0xe0 && r < 0; v++) if (key_char(v) == c && !(v >= 0x60 && v <= 0x6f)) r = v | sh << 8; keys[16] = s; keys[20] = k; keys[17] = ct; if (r >= 0) return r; } return -1; }
i16 API VkKeyScanA(char c) { return VkKeyScanW((u8)c); }
i16 API VkKeyScanExA(char c, u32 l) { return VkKeyScanA(c); }
i16 API VkKeyScanExW(wch c, u32 l) { return VkKeyScanW(c); }
int API GetKeyNameTextW(int l, wch *p, int n) {
  int vk = MapVirtualKeyW(l >> 16 & 255, 1); const wch *s = NULL; wch t[4] = {0};
  if (l >> 24 & 1) switch (l >> 16 & 255) { case 0x4b: s = L"Left"; break; case 0x48: s = L"Up"; break; case 0x4d: s = L"Right"; break; case 0x50: s = L"Down"; break; case 0x53: s = L"Delete"; break; case 0x52: s = L"Insert"; break; case 0x47: s = L"Home"; break; case 0x4f: s = L"End"; break; case 0x49: s = L"Page Up"; break; case 0x51: s = L"Page Down"; }
  if (!s) switch (vk) { case 8: s = L"Backspace"; break; case 9: s = L"Tab"; break; case 13: s = L"Enter"; break; case 16: s = L"Shift"; break; case 17: s = L"Ctrl"; break; case 18: s = L"Alt"; break; case 27: s = L"Esc"; break; case 32: s = L"Space"; break; }
  if (!s && vk >= 0x70 && vk < 0x7c) { int k = vk - 0x6f; t[0] = 'F'; if (k < 10) t[1] = '0' + k; else { t[1] = '1'; t[2] = '0' + k - 10; } s = t; }
  if (!s) { t[0] = MapVirtualKeyW(vk, 2); s = t; }
  put_text(p, s, n); return lenw(p);
}
u32 API GetKeyboardLayout(u32 t) { return 0x04090409; }
int API GetKeyboardLayoutList(int n, uptr *p) { if (p && n) p[0] = 0x04090409; return 1; }
int API GetKeyboardLayoutNameA(char *p) { memcpy(p, "00000409", 9); return 1; }
int API GetKeyboardLayoutNameW(wch *p) { put_text(p, L"00000409", 9); return 1; }
u32 API ActivateKeyboardLayout(u32 l, u32 f) { return 0x04090409; }
u32 API LoadKeyboardLayoutA(const char *n, u32 f) { return 0x04090409; }
u32 API LoadKeyboardLayoutW(const wch *n, u32 f) { return 0x04090409; }
int API GetKeyboardType(int t) { return t == 0 ? 4 : t == 1 ? 0 : 12; }
/** 프로그램이 스스로 만들어 넣는 입력. 남의 PC를 조종하는 흔한 방법이라 바깥에서 사건으로 볼 수 있다 */
static void inject(u32 m, u32 w, u32 l) { Queue *q = front && W(front) ? queue_of(W(front)->tid) : mine(); if (q->nr < 64) q->raw[q->nr++] = (Raw){m, w, l}; if (q != mine()) ZhPoke(q->tid); }
void API keybd_event(u8 vk, u8 sc, u32 f, u32 x) { inject(f & 2 ? 0x101 : 0x100, vk, 0); }
void API mouse_event(u32 f, int dx, int dy, u32 d, u32 x) {
  Pt p = mouse;
  if (f & 1) p = f & 0x8000 ? (Pt){dx * SCREEN_W / 65536, dy * SCREEN_H / 65536} : (Pt){p.x + dx, p.y + dy};
  u32 l = PACK(p.x, p.y);
  if (f & 1) inject(0x200, 0, l);
  if (f & 2) inject(0x201, 0, l); if (f & 4) inject(0x202, 0, l); if (f & 8) inject(0x204, 0, l); if (f & 16) inject(0x205, 0, l); if (f & 0x800) inject(0x20a, d << 16, l);
}
u32 API SendInput(u32 n, const u8 *at, int size) { for (u32 i = 0; i < n; i++, at += PICK(28, 40)) { u32 kind = *(u32 *)at; const u32 *p = (u32 *)(at + sizeof(void *)); if (kind == 0) mouse_event(p[3], p[0], p[1], p[2], 0); else if (kind == 1) { if (p[1] & 4) { if (!(p[1] & 2)) inject(0x102, p[0] >> 16, 0); } else keybd_event(p[0], 0, p[1], 0); } } return n; }
int API BlockInput(int b) { return 1; }
int API GetLastInputInfo(u32 *p) { p[1] = ZhAsked(2, __builtin_return_address(0), (wch *)touched); return 1; }
u32 API GetDoubleClickTime(void) { return 500; }
int API SetDoubleClickTime(u32 t) { return 1; }
int API SwapMouseButton(int s) { return 0; }
int API RegisterHotKey(u32 h, int id, u32 m, u32 vk) { return 1; }
int API UnregisterHotKey(u32 h, int id) { return 1; }
