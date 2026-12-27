// 다이렉트사운드. 옛 게임과 재생기가 소리를 내는 길이다. 소리는 나지 않지만 재생 위치는 시각에 맞춰 나아가고,
// 정해 둔 자리를 지나면 이벤트를 울린다. 프로그램은 이 둘을 보고 다음 소리를 채우므로, 여기까지 맞으면 진짜처럼 움직인다.
#include "com.h"
u32 K CreateThread(void *, u32, void *, void *, u32, u32 *);
u32 K CreateEventW(void *, int, int, const wch *);
u32 K WaitForSingleObject(u32, u32);
int K SetEvent(u32);
u32 K GetTickCount(void);
void K DeleteCriticalSection(void *);
// from user32.dll
int K IsWindow(u32);

typedef struct { u16 tag, ch; u32 rate, bytes; u16 align, bits, extra; } Fmt;
typedef struct { u32 size, flags, bytes, zero; Fmt *fmt; Guid how3d; } Desc;
typedef struct { u32 at; uptr event; } Mark;
typedef struct { u8 *mem; u32 size, refs; } Data; // 복제한 버퍼끼리는 소리 자료를 함께 쓴다
typedef struct { u32 size; float pos[3], vel[3]; u32 in, out; float cone[3]; int outside; float near, far; u32 mode; } Place;
typedef struct { u32 size; float pos[3], vel[3], front[3], top[3], distance, rolloff, doppler; } Ear;
typedef struct { Obj o; u32 level, speakers; int eight, ready; struct Buf *primary; Ear ear; } Dev;
/** 물건 하나가 여러 얼굴(인터페이스)을 갖는다. 얼굴마다 함수 표와 주인을 가리키는 칸이 있고, 세는 수는 주인의 것 하나다. */
typedef struct { void **vt; struct Buf *own; } Face;
typedef struct Buf {
  Obj o; Face notify, where, ear; Dev *dev; Data *d; Fmt f; u32 flags, freq; int vol, pan, on, loop;
  u32 since, from;      // 재생을 시작한 시각과 그때의 자리
  Mark *marks; u32 nmarks; u32 wake; int quit; Place at; Crit lock[1];
} Buf;
enum { CONTROL = 0x8878001e, BAD_CALL = 0x88780032, NEED_LEVEL = 0x88780046, BAD_FMT = 0x88780064, NO_DRIVER = 0x88780078, AGAIN = 0x88780082, NOT_READY = 0x887800aa, TOO_SMALL = 0x887800b4, NO_FX = 0x887800dc, NO_AGGREGATE = 0x80040110 };
enum { PRIMARY = 1, CTRL3D = 0x10, CTRLFREQ = 0x20, CTRLPAN = 0x40, CTRLVOL = 0x80, CTRLNOTIFY = 0x100, HARDWARE = 4, SOFTWARE = 8 };
#define STOPPED ~0u /* 멈출 때 울리라는 자리 */
#define G(a, b, c, ...) ((Guid){a, b, c, {__VA_ARGS__}})
#define OLD(n) G(n, 0x4981, 0x11ce, 0xa5, 0x21, 0, 0x20, 0xaf, 0x0b, 0xe5, 0x60)
#define LATER(n) G(n, 0x89cd, 0x11d0, 0xaf, 0x08, 0, 0xa0, 0xc9, 0x25, 0xcd, 0x16)
static const Guid UNKNOWN = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}}, FACTORY = {1, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}},
  DEVICE = OLD(0x279afa83), EAR = OLD(0x279afa84), BUFFER = OLD(0x279afa85), WHERE = OLD(0x279afa86), NOTIFY = LATER(0xb0210783),
  DEVICE8 = G(0xc50a7e93, 0xf395, 0x4834, 0x9e, 0xf6, 0x7f, 0xa9, 0x9d, 0xe5, 0x09, 0x66), BUFFER8 = G(0x6825a449, 0x7524, 0x4d82, 0x92, 0x0f, 0x50, 0xe3, 0x6a, 0xb3, 0xab, 0x1e),
  CLASS = G(0x47d4d946, 0x62e8, 0x11cf, 0x93, 0xbc, 0x44, 0x45, 0x53, 0x54, 0, 0), CLASS8 = G(0x3901cc3f, 0x84b5, 0x4fa4, 0xba, 0x35, 0xaa, 0x81, 0x72, 0xb8, 0xa0, 0x9b),
  SPEAKER = G(0x5a48e001, 0x5a48, 0x4f55, 0x80, 0x52, 0, 0x5a, 0x45, 0x52, 0x4f, 1);
static int is(const Guid *g, const Guid *want) { return !memcmp(g, want, 16); }
/** 기본 스피커, 기본 통화용 스피커, 우리 스피커 말고는 없는 장치다. */
static int known(const Guid *g) { static const u8 tail[8] = {0xaa, 0xf1, 0x4d, 0xda, 0x8f, 0x2b, 0x5c, 3}; static const Guid none; return !g || is(g, &none) || is(g, &SPEAKER) || (g->a | 2) == 0xdef00002 && g->b == 0x9c6d && !memcmp(g->d, tail, 8); }

// ---- 재생 위치 ----

static u32 pace(Buf *b) { return b->freq * b->f.align; } // 1초에 지나가는 바이트
static u64 passed(Buf *b) { return (u64)(GetTickCount() - b->since) * b->freq / 1000 * b->f.align; }
/** 지금 자리. 되풀이하지 않는 소리가 끝났으면 멈추고 처음으로 돌아간다. */
static u32 now_at(Buf *b) {
  if (!b->on) return b->from;
  u64 p = b->from + passed(b);
  if (p >= b->d->size) { if (b->loop) p %= b->d->size; else { b->on = 0; b->from = 0; if (b->nmarks) SetEvent(b->wake); return 0; } }
  return (u32)p;
}
static void ring(Buf *b, u32 at) { for (u32 i = 0; i < b->nmarks; i++) if (b->marks[i].at == at) SetEvent(b->marks[i].event); }
/** 자리를 지켜보다 이벤트를 울리는 스레드. 자리를 정해 둔 버퍼에만 있다. */
static u32 watch(Buf *b) {
  u32 last = 0; int was = 0;
  for (;;) {
    u32 wait = ~0u;
    EnterCriticalSection(b->lock);
    if (b->quit) { LeaveCriticalSection(b->lock); break; }
    u32 size = b->d->size, start = b->from; int fresh = b->on && !was; if (fresh) last = start;
    u32 at = now_at(b);
    if (b->on || was) {
      u32 end = b->on ? at : size; // 끝까지 가서 멈췄으면 남은 자리를 모두 지난 것이다
      if (b->on || !b->from) for (u32 i = 0; i < b->nmarks; i++) {
        u32 m = b->marks[i].at; if (m == STOPPED) continue;
        if (fresh ? m == last : last <= end ? m > last && m <= end : m > last || m <= end) SetEvent(b->marks[i].event);
      }
      last = at;
    }
    if (was && !b->on) ring(b, STOPPED);
    was = b->on;
    if (b->on) { // 다음 자리까지 남은 시간만큼 잔다
      u32 left = size - at;
      for (u32 i = 0; i < b->nmarks; i++) { u32 m = b->marks[i].at, d; if (m == STOPPED) continue; d = m > at ? m - at : size - at + m; if (d < left) left = d; }
      wait = (u32)((u64)left * 1000 / pace(b)) + 1;
    }
    LeaveCriticalSection(b->lock);
    WaitForSingleObject(b->wake, wait);
  }
  CloseHandle(b->wake); DeleteCriticalSection(b->lock); release(b);
  return 0;
}

// ---- 버퍼 ----

static void set_fmt(Buf *b, const Fmt *f) { memcpy(&b->f, f, f->tag == 1 ? 16 : 18); if (f->tag == 1) b->f.extra = 0; if (!b->f.align) b->f.align = 1; b->freq = f->rate; }
static u32 STD b_ask(Buf *b, const Guid *g, void **o) {
  if (!g || !o) return BAD_ARG;
  *o = NULL;
  if (is(g, &UNKNOWN) || is(g, &BUFFER) || is(g, &BUFFER8) && !(b->flags & PRIMARY)) *o = b;
  else if (is(g, &NOTIFY) && b->flags & CTRLNOTIFY) *o = &b->notify;
  else if (is(g, &WHERE) && b->flags & CTRL3D && !(b->flags & PRIMARY)) *o = &b->where;
  else if (is(g, &EAR) && b->flags & CTRL3D && b->flags & PRIMARY) *o = &b->ear;
  if (!*o) return NO_FACE;
  b->o.refs++; return 0;
}
static u32 STD b_drop(Buf *b) {
  if (--b->o.refs) return b->o.refs;
  if (b->dev && b->dev->primary == b) b->dev->primary = NULL;
  Data *d = b->d; // 지켜보던 스레드가 있으면 그것이 마저 치운다. 자료는 스레드가 물러난 뒤에 비워야 한다
  if (b->wake) { u32 wake = b->wake; EnterCriticalSection(b->lock); b->quit = 1; LeaveCriticalSection(b->lock); SetEvent(wake); }
  else { DeleteCriticalSection(b->lock); release(b); }
  if (!--d->refs) { release(d->mem); release(d); }
  return 0;
}
static u32 STD b_caps(Buf *b, u32 *c) { if (!c || c[0] < 20) return BAD_ARG; c[1] = b->flags | (b->flags & (HARDWARE | PRIMARY) ? 0 : SOFTWARE); c[2] = b->d->size; c[3] = b->flags & PRIMARY ? 0 : 4549; c[4] = 0; return 0; }
static u32 STD b_where(Buf *b, u32 *play, u32 *write) {
  EnterCriticalSection(b->lock);
  u32 p = now_at(b); p -= p % b->f.align;
  // 스피커가 미리 가져간 만큼(10밀리초)은 고쳐 써도 늦다
  u32 w = b->on ? (p + b->freq / 100 * b->f.align) % b->d->size : p;
  LeaveCriticalSection(b->lock);
  if (play) *play = p; if (write) *write = w;
  return 0;
}
static u32 STD b_format(Buf *b, void *f, u32 n, u32 *wrote) {
  u32 all = 18; if (!f) { if (!wrote) return BAD_ARG; *wrote = all; return 0; }
  if (n > all) n = all; memcpy(f, &b->f, n); if (wrote) *wrote = n; return 0;
}
static u32 STD b_getvol(Buf *b, int *v) { if (!(b->flags & CTRLVOL)) return CONTROL; if (!v) return BAD_ARG; *v = b->vol; return 0; }
static u32 STD b_getpan(Buf *b, int *v) { if (!(b->flags & CTRLPAN)) return CONTROL; if (!v) return BAD_ARG; *v = b->pan; return 0; }
static u32 STD b_getfreq(Buf *b, u32 *v) { if (!(b->flags & CTRLFREQ) && !(b->flags & PRIMARY)) return CONTROL; if (!v) return BAD_ARG; *v = b->freq; return 0; }
static u32 STD b_status(Buf *b, u32 *s) { if (!s) return BAD_ARG; EnterCriticalSection(b->lock); now_at(b); *s = b->on ? 1 | (b->loop ? 4 : 0) : 0; LeaveCriticalSection(b->lock); return 0; }
static u32 STD b_init(Buf *b, void *d, void *desc) { return AGAIN; }
static u32 STD b_lock(Buf *b, u32 at, u32 n, void **p1, u32 *n1, void **p2, u32 *n2, u32 how) {
  if (!p1 || !n1) return BAD_ARG;
  *p1 = NULL; *n1 = 0; if (p2) *p2 = NULL; if (n2) *n2 = 0;
  if (b->flags & PRIMARY && b->dev->level < 4) return NEED_LEVEL;
  u32 size = b->d->size;
  if (how & 1) b_where(b, NULL, &at);
  if (how & 2) n = size;
  if (at >= size || n > size) return BAD_ARG;
  u32 first = n > size - at ? size - at : n;
  *p1 = b->d->mem + at; *n1 = first;
  if (n > first && p2) { *p2 = b->d->mem; if (n2) *n2 = n - first; }
  return 0;
}
static u32 STD b_unlock(Buf *b, void *p1, u32 n1, void *p2, u32 n2) { u8 *m = b->d->mem; return p1 && ((u8 *)p1 < m || (u8 *)p1 >= m + b->d->size) || p2 && p2 != m ? BAD_ARG : 0; }
static u32 STD b_play(Buf *b, u32 zero, u32 priority, u32 flags) {
  if (b->flags & PRIMARY && !(flags & 1)) return BAD_ARG; // 바탕이 되는 버퍼는 늘 되풀이한다
  EnterCriticalSection(b->lock);
  now_at(b); if (!b->on) { b->since = GetTickCount(); b->on = 1; } b->loop = flags & 1;
  LeaveCriticalSection(b->lock);
  if (b->wake) SetEvent(b->wake);
  return 0;
}
static u32 STD b_stop(Buf *b) {
  EnterCriticalSection(b->lock); u32 at = now_at(b); int was = b->on; if (was) { b->on = 0; b->from = at - at % b->f.align; } LeaveCriticalSection(b->lock);
  if (was && b->wake) SetEvent(b->wake);
  return 0;
}
static u32 STD b_seek(Buf *b, u32 at) {
  if (b->flags & PRIMARY) return BAD_CALL; if (at >= b->d->size) return BAD_ARG;
  EnterCriticalSection(b->lock); b->from = at - at % b->f.align; b->since = GetTickCount(); LeaveCriticalSection(b->lock);
  if (b->wake) SetEvent(b->wake);
  return 0;
}
static u32 STD b_setfmt(Buf *b, const Fmt *f) {
  if (!(b->flags & PRIMARY)) return BAD_CALL; if (b->dev->level < 2) return NEED_LEVEL; if (!f) return BAD_ARG;
  if (!f->ch || !f->rate || !f->align) return BAD_FMT;
  EnterCriticalSection(b->lock); b->from = now_at(b); b->since = GetTickCount(); set_fmt(b, f); LeaveCriticalSection(b->lock); return 0;
}
static u32 STD b_setvol(Buf *b, int v) { if (!(b->flags & CTRLVOL)) return CONTROL; if (v > 0 || v < -10000) return BAD_ARG; b->vol = v; return 0; }
static u32 STD b_setpan(Buf *b, int v) { if (!(b->flags & CTRLPAN) || b->flags & PRIMARY) return CONTROL; if (v > 10000 || v < -10000) return BAD_ARG; b->pan = v; return 0; }
static u32 STD b_setfreq(Buf *b, u32 v) {
  if (b->flags & PRIMARY || !(b->flags & CTRLFREQ)) return CONTROL; if (!v) v = b->f.rate; if (v < 100 || v > 200000) return BAD_ARG;
  EnterCriticalSection(b->lock); b->from = now_at(b); b->since = GetTickCount(); b->freq = v; LeaveCriticalSection(b->lock); // 빠르기가 바뀌면 여기서부터 다시 잰다
  if (b->wake) SetEvent(b->wake);
  return 0;
}
static u32 STD b_restore(Buf *b) { return 0; }
static u32 STD b_fx(Buf *b, u32 n, void *d, u32 *r) { if (r) for (u32 i = 0; i < n; i++) r[i] = 4; return n ? NO_FX : 0; }
static u32 STD b_acquire(Buf *b, u32 f, u32 n, u32 *r) { return n ? NO_FX : 0; }
static u32 STD b_path(Buf *b, const Guid *o, u32 i, const Guid *f, void **to) { if (to) *to = NULL; return 0x88781161; }
static void *BUF[] = {b_ask, com_add, b_drop, b_caps, b_where, b_format, b_getvol, b_getpan, b_getfreq, b_status, b_init, b_lock, b_play, b_seek, b_setfmt, b_setvol, b_setpan, b_setfreq, b_stop, b_unlock, b_restore, b_fx, b_acquire, b_path};

// ---- 버퍼의 다른 얼굴: 자리 알림, 소리가 나는 자리, 듣는 자리 ----

static u32 STD f_ask(Face *f, const Guid *g, void **o) { return b_ask(f->own, g, o); }
static u32 STD f_add(Face *f) { return ++f->own->o.refs; }
static u32 STD f_drop(Face *f) { return b_drop(f->own); }
static u32 STD n_set(Face *f, u32 n, const Mark *m) {
  Buf *b = f->own; if (n && !m) return BAD_ARG;
  for (u32 i = 0; i < n; i++) if (m[i].at != STOPPED && m[i].at >= b->d->size) return BAD_ARG;
  EnterCriticalSection(b->lock);
  if (b->on) { LeaveCriticalSection(b->lock); return BAD_CALL; } // 재생 중에는 바꾸지 못한다
  release(b->marks); b->marks = NULL; if (b->nmarks = n) { b->marks = alloc(n * sizeof *m); memcpy(b->marks, m, n * sizeof *m); }
  int first = n && !b->wake; if (first) b->wake = CreateEventW(NULL, 0, 0, NULL);
  LeaveCriticalSection(b->lock);
  if (first) CloseHandle(CreateThread(NULL, 0, watch, b, 0, NULL));
  return 0;
}
static void *NOTE[] = {f_ask, f_add, f_drop, n_set};

#define P f->own->at
#define V3(name, to) static u32 STD g_##name(Face *f, float *v) { if (!v) return BAD_ARG; memcpy(v, to, 12); return 0; } \
  static u32 STD s_##name(Face *f, float x, float y, float z, u32 when) { to[0] = x; to[1] = y; to[2] = z; return 0; }
#define V1(name, T, to, ok) static u32 STD g_##name(Face *f, T *v) { if (!v) return BAD_ARG; *v = to; return 0; } static u32 STD s_##name(Face *f, T v, u32 when) { if (!(ok)) return BAD_ARG; to = v; return 0; }
V3(pos, P.pos) V3(vel, P.vel) V3(cone, P.cone)
V1(outside, int, P.outside, v <= 0 && v >= -10000) V1(near, float, P.near, v > 0) V1(far, float, P.far, v > 0) V1(mode, u32, P.mode, v < 3)
static u32 STD g_place(Face *f, Place *p) { if (!p || p->size < 64) return BAD_ARG; *p = P; return 0; }
static u32 STD s_place(Face *f, const Place *p, u32 when) { if (!p || p->size < 64) return BAD_ARG; P = *p; P.size = 64; return 0; }
static u32 STD g_angle(Face *f, u32 *in, u32 *out) { if (!in || !out) return BAD_ARG; *in = P.in; *out = P.out; return 0; }
static u32 STD s_angle(Face *f, u32 in, u32 out, u32 when) { if (in > 360 || out > 360 || out < in) return BAD_ARG; P.in = in; P.out = out; return 0; }
static void *PLACE[] = {f_ask, f_add, f_drop, g_place, g_angle, g_cone, g_outside, g_far, g_near, g_mode, g_pos, g_vel, s_place, s_angle, s_cone, s_outside, s_far, s_near, s_mode, s_pos, s_vel};

#define E f->own->dev->ear
V3(epos, E.pos) V3(evel, E.vel)
V1(distance, float, E.distance, v > 0) V1(doppler, float, E.doppler, v >= 0 && v <= 10) V1(rolloff, float, E.rolloff, v >= 0 && v <= 10)
static u32 STD g_ear(Face *f, Ear *p) { if (!p || p->size < 64) return BAD_ARG; *p = E; return 0; }
static u32 STD s_ear(Face *f, const Ear *p, u32 when) { if (!p || p->size < 64) return BAD_ARG; E = *p; E.size = 64; return 0; }
static u32 STD g_face(Face *f, float *front, float *top) { if (!front || !top) return BAD_ARG; memcpy(front, E.front, 12); memcpy(top, E.top, 12); return 0; }
static u32 STD s_face(Face *f, float a, float b, float c, float d, float e, float g, u32 when) { float *v = E.front; v[0] = a; v[1] = b; v[2] = c; v = E.top; v[0] = d; v[1] = e; v[2] = g; return 0; }
static u32 STD e_commit(Face *f) { return 0; }
static void *HEAR[] = {f_ask, f_add, f_drop, g_ear, g_distance, g_doppler, g_face, g_epos, g_rolloff, g_evel, s_ear, s_distance, s_doppler, s_face, s_epos, s_rolloff, s_evel, e_commit};
#undef P
#undef E

// ---- 장치 ----

static Buf *new_buf(Dev *d, u32 flags, Data *data, const Fmt *f) {
  Buf *b = alloc(sizeof *b);
  b->o = (Obj){BUF, 1}; b->dev = d; b->flags = flags; b->d = data; data->refs++;
  b->notify = (Face){NOTE, b}; b->where = (Face){PLACE, b}; b->ear = (Face){HEAR, b};
  b->at = (Place){64, {0}, {0}, 360, 360, {0, 0, 1}, 0, 1, 1000000000, 0};
  InitializeCriticalSection(b->lock); set_fmt(b, f);
  return b;
}
static Data *new_data(u32 n, int middle) { Data *d = alloc(sizeof *d); d->mem = alloc(d->size = n); memset(d->mem, middle, n); return d; }
static u32 STD d_ask(Dev *d, const Guid *g, void **o) {
  if (!g || !o) return BAD_ARG;
  if (is(g, &UNKNOWN) || is(g, &DEVICE) || is(g, &DEVICE8) && d->eight) { *o = d; d->o.refs++; return 0; }
  *o = NULL; return NO_FACE;
}
static u32 STD d_drop(Dev *d) { if (--d->o.refs) return d->o.refs; return 0; } // 남은 버퍼가 가리킬 수 있어서 자리는 비우지 않는다
static u32 STD d_buffer(Dev *d, const Desc *q, Buf **o, void *outer) {
  if (!d->ready) return NOT_READY; if (!q || !o) return BAD_ARG; *o = NULL;
  if (outer) return NO_AGGREGATE; if (q->size != sizeof(Desc) - sizeof(Guid) && q->size != sizeof(Desc)) return BAD_ARG;
  if (!d->level) return NEED_LEVEL;
  if ((q->flags & (HARDWARE | SOFTWARE)) == (HARDWARE | SOFTWARE)) return BAD_ARG;
  if (q->flags & PRIMARY) {
    static const Fmt usual = {1, 2, 22050, 44100, 2, 8, 0};
    if (q->bytes || q->fmt) return BAD_ARG; // 바탕 버퍼의 크기와 모양은 장치가 정한다
    if (d->primary) { d->primary->o.refs++; *o = d->primary; return 0; }
    *o = d->primary = new_buf(d, q->flags, new_data(32768, 0x80), &usual); return 0;
  }
  const Fmt *f = q->fmt;
  if (!f || q->bytes < 4 || q->bytes > 0xfffffff || q->flags & CTRL3D && q->flags & CTRLPAN) return BAD_ARG;
  if (!f->ch || !f->rate || !f->align || f->tag == 1 && (f->bits != 8 && f->bits != 16 && f->bits != 24 && f->bits != 32 || f->align != f->ch * f->bits / 8)) return BAD_ARG;
  if (f->tag != 1 && f->tag != 3 && f->tag != 0xfffe) return BAD_FMT; // 압축한 소리는 받지 않는다
  if (q->flags & HARDWARE) return BAD_CALL;
  u32 n = q->bytes; n += (f->align - n % f->align) % f->align;
  *o = new_buf(d, q->flags, new_data(n, f->bits == 8 ? 0x80 : 0), f);
  return 0;
}
static u32 STD d_caps(Dev *d, u32 *c) {
  if (!d->ready) return NOT_READY; if (!c || c[0] < 96) return BAD_ARG;
  memset(c + 1, 0, 92); c[1] = 0xf5f; c[2] = 100; c[3] = 200000; c[4] = 1; // 스테레오와 모노, 8비트와 16비트, 100~200000헤르츠
  return 0;
}
static u32 STD d_copy(Dev *d, Buf *from, Buf **o) {
  if (!d->ready) return NOT_READY; if (!from || !o) return BAD_ARG; *o = NULL;
  if (from->flags & PRIMARY) return BAD_CALL;
  Buf *b = *o = new_buf(d, from->flags & ~CTRLNOTIFY, from->d, &from->f); b->freq = from->freq; b->vol = from->vol; b->pan = from->pan; b->at = from->at;
  return 0;
}
static u32 STD d_level(Dev *d, u32 wnd, u32 level) { if (!d->ready) return NOT_READY; if (level < 1 || level > 4 || !IsWindow(wnd)) return BAD_ARG; d->level = level; return 0; }
static u32 STD d_compact(Dev *d) { return !d->ready ? NOT_READY : d->level < 2 ? NEED_LEVEL : 0; }
static u32 STD d_getspk(Dev *d, u32 *s) { if (!d->ready) return NOT_READY; if (!s) return BAD_ARG; *s = d->speakers; return 0; }
static u32 STD d_setspk(Dev *d, u32 s) { if (!d->ready) return NOT_READY; d->speakers = s; return 0; }
static u32 STD d_init(Dev *d, const Guid *g) { if (d->ready) return AGAIN; if (!known(g)) return BAD_ARG; d->ready = 1; return 0; }
static u32 STD d_certified(Dev *d, u32 *v) { if (!d->ready) return NOT_READY; if (!v) return BAD_ARG; *v = 1; return 0; }
static void *DEV[] = {d_ask, com_add, d_drop, d_buffer, d_caps, d_copy, d_level, d_compact, d_getspk, d_setspk, d_init, d_certified};
static Dev *new_dev(int eight) {
  Dev *d = alloc(sizeof *d); d->o = (Obj){DEV, 1}; d->eight = eight; d->speakers = 0x140004; // 스테레오, 벌어진 각도 20도
  d->ear = (Ear){64, {0}, {0}, {0, 0, 1}, {0, 1, 0}, 1, 1, 1};
  return d;
}
static u32 make(const Guid *g, void **o, void *outer, int eight) {
  if (!o) return BAD_ARG; *o = NULL;
  if (outer) return NO_AGGREGATE; if (!known(g)) return BAD_ARG;
  Dev *d = *o = new_dev(eight); d->ready = 1; return 0;
}
u32 API DirectSoundCreate(const Guid *g, void **o, void *outer) { return make(g, o, outer, 0); }
u32 API DirectSoundCreate8(const Guid *g, void **o, void *outer) { return make(g, o, outer, 1); }
static u32 each(void *cb, void *arg, int wide) {
  static const wch L_FIRST[] = L"Primary Sound Driver", L_NAME[] = L"Speakers (Zero-Hour)", L_FILE[] = L"{0.0.0.00000000}.{5a48e001-5a48-4f55-8052-005a45524f01}";
  if (!cb) return BAD_ARG;
  int (STD *f)(const Guid *, const void *, const void *, void *) = cb;
  if (wide) { if (f(NULL, L_FIRST, L"", arg)) f(&SPEAKER, L_NAME, L_FILE, arg); }
  else if (f(NULL, "Primary Sound Driver", "", arg)) f(&SPEAKER, "Speakers (Zero-Hour)", "{0.0.0.00000000}.{5a48e001-5a48-4f55-8052-005a45524f01}", arg);
  return 0;
}
u32 API DirectSoundEnumerateA(void *cb, void *arg) { return each(cb, arg, 0); }
u32 API DirectSoundEnumerateW(void *cb, void *arg) { return each(cb, arg, 1); }
// 이 PC에는 마이크가 없다.
u32 API DirectSoundCaptureCreate(const Guid *g, void **o, void *outer) { if (!o) return BAD_ARG; *o = NULL; return NO_DRIVER; }
u32 API DirectSoundCaptureCreate8(const Guid *g, void **o, void *outer) { return DirectSoundCaptureCreate(g, o, outer); }
u32 API DirectSoundCaptureEnumerateA(void *cb, void *arg) { return cb ? 0 : BAD_ARG; }
u32 API DirectSoundCaptureEnumerateW(void *cb, void *arg) { return cb ? 0 : BAD_ARG; }
u32 API DirectSoundFullDuplexCreate(void *a, void *b, void *c, void *d, u32 e, u32 f, void **o, void **x, void **y, void *outer) { return NO_DRIVER; }
u32 API GetDeviceID(const Guid *g, Guid *o) {
  if (!g || !o) return BAD_ARG;
  if (!known(g)) { if ((g->a | 2) == 0xdef00003) return NO_DRIVER; *o = *g; return 0; }
  *o = SPEAKER; return 0;
}

// ---- 등록된 물건으로 만들기(CoCreateInstance) ----

static u32 STD c_ask(Obj *c, const Guid *g, void **o) { if (is(g, &UNKNOWN) || is(g, &FACTORY)) { *o = c; return 0; } *o = NULL; return NO_FACE; }
static u32 STD c_same(Obj *c) { return 1; }
static u32 STD c_hold(Obj *c, int on) { return 0; }
static u32 STD c_make(Obj *c, void *outer, const Guid *g, void **o);
static void *FAC[] = {c_ask, c_same, c_same, c_make, c_hold};
static Obj facs[2] = {{FAC, 1}, {FAC, 1}};
static u32 STD c_make(Obj *c, void *outer, const Guid *g, void **o) { if (outer) return NO_AGGREGATE; Dev *d = new_dev(c == &facs[1]); u32 r = d_ask(d, g, o); d->o.refs--; return r; }
u32 API DllGetClassObject(const Guid *cls, const Guid *g, void **o) { int e = is(cls, &CLASS8); if (!e && !is(cls, &CLASS)) { *o = NULL; return 0x80040111; } return c_ask(&facs[e], g, o); }
u32 API DllCanUnloadNow(void) { return S_FALSE; }
int API DllMain(void *h, u32 why, void *r) { return 1; }
