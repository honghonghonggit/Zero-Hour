// 소리와 시계. 되풀이해서 불러 주는 시계만 여기 있고, 나머지는 Rust 쪽(win/)에 있다.
#include "guikern.h"
// from kernel32.dll
int K CreateTimerQueueTimer(uptr *, u32, void *, void *, u32, u32, u32);
int K DeleteTimerQueueTimer(u32, u32, u32);
int K SetEvent(u32);
int K PulseEvent(u32);

typedef struct { u32 id, flags; uptr timer, arg; void *f; } Beat;
static Beat beats[16]; // 진짜도 한 프로그램에 16개까지만 준다
static void STD tick(Beat *b, u8 fired) {
  u32 id = b->id; if (!id) return;
  if (b->flags & 0x10) SetEvent((u32)b->f); else if (b->flags & 0x20) PulseEvent((u32)b->f); else ((void (STD *)(u32, u32, uptr, uptr, uptr))b->f)(id, 0, b->arg, 0, 0);
  if (!(b->flags & 1)) b->id = 0;
}
u32 API timeSetEvent(u32 ms, u32 near, void *f, uptr arg, u32 flags) {
  static u32 last;
  if (!ms || !f) return 0;
  for (int i = 0; i < 16; i++) if (!beats[i].id) {
    Beat *b = beats + i; *b = (Beat){(++last & 0xfff) << 4 | i, flags, 0, arg, f}; if (b->id < 16) b->id |= 0x10000;
    return CreateTimerQueueTimer(&b->timer, 0, tick, b, ms, flags & 1 ? ms : 0, 0) ? b->id : (b->id = 0);
  }
  return 0;
}
u32 API timeKillEvent(u32 id) { Beat *b = beats + (id & 15); if (!id || b->id != id) return 97; b->id = 0; DeleteTimerQueueTimer(0, b->timer, 0); return 0; }
#include "wm_sound.h"
int API DllMain(u32 h, u32 why, void *r) { return 1; }
