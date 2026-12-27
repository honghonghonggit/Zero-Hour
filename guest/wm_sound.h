// 스피커(waveOut)와 소리 파일(mmio). 소리는 나지 않지만, 진짜 스피커처럼 재생 시간만큼 걸려서 버퍼를 비우고 다 썼다고 알린다.
// 게임은 이 알림으로 다음 소리를 만들기 때문에, 장치가 없다고 답하거나 바로 다 썼다고 답하면 멈추거나 끝없이 돈다.
#pragma once
u32 K CreateThread(void *, u32, void *, void *, u32, u32 *);
u32 K CreateEventW(void *, int, int, const wch *);
u32 K WaitForSingleObject(u32, u32);
void K DeleteCriticalSection(void *);
int K CloseHandle(u32);
u32 K SetFilePointer(u32, int, int *, u32);
int K DeleteFileW(const wch *);
int K MoveFileW(const wch *, const wch *);
u32 K GetTempPathW(u32, wch *);

typedef struct Hdr { u8 *data; u32 size, recorded; uptr user; u32 flags, loops; struct Hdr *next; uptr own; } Hdr;
typedef struct { u16 tag, ch; u32 rate, bytes; u16 align, bits; } Fmt;
enum { DONE = 1, READY = 2, LOOP = 4, LOOP_END = 8, QUEUED = 16 };
enum { OK = 0, BAD_DEVICE = 2, BAD_HANDLE = 5, NOMEM = 7, BAD_PARAM = 11, BAD_FORMAT = 32, STILL_PLAYING = 33, UNPREPARED = 34 };
typedef struct Out {
  u32 magic, rate, align, how; uptr cb, arg; u32 wake, thread, volume;
  u32 since;            // 이때부터 재생해 왔다(밀리초)
  u32 base, end;        // 그때까지 재생한 양과, 맨 앞 버퍼가 끝나는 자리(바이트)
  u32 total;            // 되감은(Reset) 뒤로 다 재생한 양
  int paused, quit; u32 left;
  Hdr *head, *tail, *loop;
  Crit lock[1];
} Out;
#define OUT 0x3154554f

static u32 say(Out *o, u32 msg, u32 p) {
  static u32 (STD *post)(u32, u32, u32, u32), (STD *post_thread)(u32, u32, u32, u32);
  switch (o->how) {
    case 0x10000: if (!post) post = (void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "PostMessageA"); if (post) post(o->cb, msg, (u32)o, p); break;
    case 0x20000: if (!post_thread) post_thread = (void *)GetProcAddress(GetModuleHandleW(L"user32.dll"), "PostThreadMessageA"); if (post_thread) post_thread(o->cb, msg, (u32)o, p); break;
    case 0x30000: ((void (STD *)(u32, u32, uptr, uptr, uptr))o->cb)((u32)o, msg, o->arg, p, 0); break;
    case 0x50000: SetEvent(o->cb); break;
  }
  return OK;
}
static u32 played(Out *o) { // 지금까지 재생한 바이트. 맨 앞 버퍼보다 앞서가지는 않는다
  if (o->paused || !o->head) return o->base;
  u32 ms = GetTickCount() - o->since, n = o->base + ms / 1000 * o->rate + ms % 1000 * o->rate / 1000;
  return n > o->end ? o->end : n;
}
static u32 speaker(Out *o) {
  while (!o->quit) {
    u32 wait = ~0u; Hdr *over = NULL;
    EnterCriticalSection(o->lock);
    if (o->head && !o->paused) {
      u32 at = played(o);
      if (at >= o->end) {
        Hdr *h = o->head; o->base = at; o->since = GetTickCount();
        if (h->flags & LOOP && o->loop != h) o->loop = h, o->left = h->loops;
        if (h->flags & LOOP_END && o->loop && o->left > 1) { o->left--; o->head = o->loop; } // 되풀이: 앞의 버퍼로 돌아간다
        else { o->head = h->next; if (h->flags & LOOP_END) o->loop = NULL; if (!o->head) o->tail = NULL; over = h; }
        if (o->head) o->end = o->base + o->head->size;
        wait = 0;
      } else { u32 left = o->end - at; wait = left / o->rate * 1000 + (left % o->rate * 1000 + o->rate - 1) / o->rate; if (!wait) wait = 1; }
    }
    LeaveCriticalSection(o->lock);
    if (over) { over->flags = over->flags & ~QUEUED | DONE; say(o, 0x3BD, (u32)over); }
    if (wait) WaitForSingleObject(o->wake, wait);
  }
  return 0;
}
static Out *out_of(Out *o) { return (u32)o > 0x10000 && o->magic == OUT ? o : NULL; }

u32 API waveOutGetNumDevs(void) { return 1; }
static const wch SPEAKER[] = L"Speakers (Zero-Hour)";
static u32 caps(u8 *c, u32 n, int w) {
  u32 k = w ? 64 : 32, b[14 + 2] = {0}; u8 t[84]; memset(t, 0, sizeof t);
  *(u16 *)t = 1; *(u16 *)(t + 2) = 100; *(u32 *)(t + 4) = 0x100;
  for (int i = 0; SPEAKER[i]; i++) if (w) ((wch *)(t + 8))[i] = SPEAKER[i]; else t[8 + i] = SPEAKER[i];
  u32 *e = (u32 *)(t + 8 + k); e[0] = 0xfffff; e[1] = 2; e[2] = 0x2c; // 흔한 꼴은 모두, 두 줄(스테레오), 소리 크기 조절
  memcpy(c, t, n < 20 + k ? n : 20 + k); return OK;
}
u32 API waveOutGetDevCapsW(u32 id, void *c, u32 n) { return id && id != ~0u && !out_of((Out *)id) ? BAD_DEVICE : !c ? BAD_PARAM : caps(c, n, 1); }
u32 API waveOutGetDevCapsA(u32 id, void *c, u32 n) { return id && id != ~0u && !out_of((Out *)id) ? BAD_DEVICE : !c ? BAD_PARAM : caps(c, n, 0); }
u32 API waveOutOpen(Out **out, u32 id, const Fmt *f, uptr cb, uptr arg, u32 flags) {
  if (id && id != ~0u) return BAD_DEVICE;
  if (!f) return BAD_PARAM;
  int plain = f->tag == 1 && (f->bits == 8 || f->bits == 16 || f->bits == 24 || f->bits == 32) || f->tag == 3 && f->bits == 32 || f->tag == 0xfffe;
  if (!plain || !f->ch || f->ch > 8 || f->rate < 1000 || f->rate > 384000) return BAD_FORMAT;
  if (flags & 1) return OK; // 열 수 있는지만 묻는다
  if (!out) return BAD_PARAM;
  Out *o = alloc(sizeof *o); InitializeCriticalSection(o->lock);
  o->magic = OUT; o->align = f->align ? f->align : f->ch * f->bits / 8; o->rate = f->rate * o->align; o->cb = cb; o->arg = arg; o->how = flags & 0x70000; o->volume = ~0u;
  o->wake = CreateEventW(NULL, 0, 0, NULL); *out = o; o->thread = CreateThread(NULL, 0, speaker, o, 0, NULL);
  return say(o, 0x3BB, 0);
}
u32 API waveOutClose(Out *h) {
  Out *o = out_of(h); if (!o) return BAD_HANDLE; if (o->head) return STILL_PLAYING;
  o->quit = 1; SetEvent(o->wake); WaitForSingleObject(o->thread, 1000); CloseHandle(o->thread); CloseHandle(o->wake); o->magic = 0; say(o, 0x3BC, 0); DeleteCriticalSection(o->lock); release(o); return OK;
}
u32 API waveOutPrepareHeader(Out *h, Hdr *b, u32 n) { if (!out_of(h)) return BAD_HANDLE; if (!b || n < 16) return BAD_PARAM; b->flags |= READY; b->flags &= ~(DONE | QUEUED); return OK; }
u32 API waveOutUnprepareHeader(Out *h, Hdr *b, u32 n) { if (!out_of(h)) return BAD_HANDLE; if (!b || n < 16) return BAD_PARAM; if (b->flags & QUEUED) return STILL_PLAYING; b->flags &= ~READY; b->flags |= DONE; return OK; }
u32 API waveOutWrite(Out *h, Hdr *b, u32 n) {
  Out *o = out_of(h); if (!o) return BAD_HANDLE; if (!b) return BAD_PARAM; if (!(b->flags & READY)) return UNPREPARED; if (b->flags & QUEUED) return STILL_PLAYING;
  EnterCriticalSection(o->lock);
  b->flags = b->flags & ~DONE | QUEUED; b->next = NULL;
  if (o->tail) o->tail->next = b; else { o->head = b; o->since = GetTickCount(); o->end = o->base + b->size; }
  o->tail = b;
  LeaveCriticalSection(o->lock); SetEvent(o->wake); return OK;
}
u32 API waveOutPause(Out *h) { Out *o = out_of(h); if (!o) return BAD_HANDLE; EnterCriticalSection(o->lock); if (!o->paused) { o->base = played(o); o->paused = 1; } LeaveCriticalSection(o->lock); return OK; }
u32 API waveOutRestart(Out *h) { Out *o = out_of(h); if (!o) return BAD_HANDLE; EnterCriticalSection(o->lock); if (o->paused) { o->paused = 0; o->since = GetTickCount(); } LeaveCriticalSection(o->lock); SetEvent(o->wake); return OK; }
u32 API waveOutReset(Out *h) {
  Out *o = out_of(h); if (!o) return BAD_HANDLE;
  EnterCriticalSection(o->lock); Hdr *q = o->head; o->head = o->tail = o->loop = NULL; o->base = o->end = 0; o->paused = 0; LeaveCriticalSection(o->lock);
  while (q) { Hdr *n = q->next; q->flags = q->flags & ~QUEUED | DONE; say(o, 0x3BD, (u32)q); q = n; } // 남은 버퍼도 모두 돌려준다
  return OK;
}
u32 API waveOutBreakLoop(Out *h) { Out *o = out_of(h); if (!o) return BAD_HANDLE; o->left = 1; return OK; }
u32 API waveOutGetPosition(Out *h, u32 *t, u32 n) {
  Out *o = out_of(h); if (!o) return BAD_HANDLE; if (!t || n < 8) return BAD_PARAM;
  EnterCriticalSection(o->lock); u32 b = played(o); LeaveCriticalSection(o->lock);
  if (t[0] == 4) t[1] = b; else if (t[0] == 1) t[1] = b / o->rate * 1000 + b % o->rate * 1000 / o->rate; else t[0] = 2, t[1] = b / o->align;
  return OK;
}
static u32 volume = ~0u;
u32 API waveOutGetVolume(Out *h, u32 *v) { Out *o = out_of(h); if (!v) return BAD_PARAM; *v = o ? o->volume : volume; return OK; }
u32 API waveOutSetVolume(Out *h, u32 v) { Out *o = out_of(h); if (o) o->volume = v; else volume = v; return OK; }
u32 API waveOutGetID(Out *h, u32 *id) { if (!out_of(h)) return BAD_HANDLE; *id = 0; return OK; }
u32 API waveOutGetPitch(Out *h, u32 *v) { return 8; }
u32 API waveOutSetPitch(Out *h, u32 v) { return 8; }
u32 API waveOutGetPlaybackRate(Out *h, u32 *v) { return 8; }
u32 API waveOutSetPlaybackRate(Out *h, u32 v) { return 8; }
u32 API waveOutMessage(Out *h, u32 m, u32 a, u32 b) { return 8; }
static const wch *why_not(u32 e) {
  switch (e) {
    case 0: return L"The specified command was carried out.";
    case 1: return L"Undefined external error.";
    case 2: return L"A device ID has been used that is out of range for your system.";
    case 4: return L"The specified device is already in use.  Wait until it is free, and then try again.";
    case 5: return L"The specified device handle is invalid.";
    case 6: return L"There is no driver installed on your system.";
    case 7: return L"There is not enough memory available for this task.  Quit one or more applications to increase available memory, and then try again.";
    case 8: return L"This function is not supported.  Use the Capabilities function to determine which functions and messages the driver supports.";
    case 11: return L"An invalid parameter was passed to a system function.";
    case 32: return L"The specified format is not supported or cannot be translated.  Use the Capabilities function to determine the supported formats.";
    case 33: return L"Cannot perform this operation while media data is still playing.  Reset the device, or wait until the data is finished playing.";
    case 34: return L"The wave header was not prepared.  Use the Prepare function to prepare the header, and then try again.";
  }
  return NULL;
}
u32 API waveOutGetErrorTextW(u32 e, wch *b, u32 n) { const wch *s = why_not(e); if (!b) return BAD_PARAM; if (!n) return OK; u32 i = 0; if (s) for (; s[i] && i < n - 1; i++) b[i] = s[i]; b[i] = 0; return s ? OK : 9; }
u32 API waveOutGetErrorTextA(u32 e, char *b, u32 n) { const wch *s = why_not(e); if (!b) return BAD_PARAM; if (!n) return OK; u32 i = 0; if (s) for (; s[i] && i < n - 1; i++) b[i] = s[i]; b[i] = 0; return s ? OK : 9; }
u32 API waveInGetErrorTextW(u32 e, wch *b, u32 n) { return waveOutGetErrorTextW(e, b, n); }
u32 API waveInGetErrorTextA(u32 e, char *b, u32 n) { return waveOutGetErrorTextA(e, b, n); }

// ---- mmio: 조각(chunk)으로 된 소리 파일을 읽고 쓴다 ----

typedef struct __attribute__((packed)) { u32 flags, fcc; void *proc; u32 error; uptr task; int size; u8 *buf, *next, *end_read, *end_write; int buf_at, at; u32 info[3], z1, z2; uptr h; } Io; // MMIOINFO와 같다. 이 머리글의 구조체는 64비트에서도 빈칸 없이 붙는다
typedef struct { u32 id, size, type, at, flags; } Chunk;
typedef struct { Io i; u32 file; int fsize, room, grows; u8 *mem; } Mm; // 파일을 통째로 메모리에 올려 두고, 쓴 것은 닫거나 비울 때 파일로 보낸다
enum { E_MEM = 258, E_OPEN = 259, E_CLOSE, E_READ, E_WRITE, E_SEEK, E_CHUNK = 265, E_NOBUF = 266 };
static int same_name(u32 a, const char *b) { return a == *(const u32 *)b; }
static u32 mm_open(const wch *name, Io *info, u32 flags) {
  if (flags & 0x100) { return 0; }
  if (flags & 0x200) return name && DeleteFileW(name) ? 1 : 0; // MMIO_DELETE는 참 거짓으로 답한다
  Mm *m = alloc(sizeof *m); m->i.flags = flags;
  u32 fcc = info ? info->fcc : 0, how = flags & 3;
  if (info && !name && (same_name(fcc, "MEM ") || !fcc && info->buf)) {
    m->mem = info->buf; m->room = info->size; m->fsize = flags & 0x1000 || !info->buf ? 0 : info->size; m->grows = info->info[0];
    if (!m->mem && m->room) { m->mem = alloc(m->room); m->i.info[1] = 1; }
    m->i.fcc = *(const u32 *)"MEM "; m->file = 0;
  } else {
    if (info && info->info[0] && !name) m->file = info->info[0];
    else m->file = CreateFileW(name, how == 0 ? 0x80000000 : 0xC0000000, 3, NULL, flags & 0x1000 ? 2 : 3, 0x80, 0);
    if (m->file == ~0u) { if (info) info->error = E_OPEN; release(m); return 0; }
    m->fsize = flags & 0x1000 ? 0 : (int)SetFilePointer(m->file, 0, NULL, 2); m->room = m->fsize + 4096; m->mem = alloc(m->room); m->i.info[1] = 1; m->grows = 65536;
    SetFilePointer(m->file, 0, NULL, 0); u32 got; if (m->fsize > 0) ReadFile(m->file, m->mem, m->fsize, &got, NULL);
    m->i.fcc = *(const u32 *)"DOS ";
  }
  m->i.h = (u32)m; if (info) info->error = 0;
  return (u32)m;
}
u32 API mmioOpenW(const wch *n, Io *i, u32 f) { return mm_open(n, i, f); }
u32 API mmioOpenA(const char *n, Io *i, u32 f) { wch *w = wide(n); u32 r = mm_open(w, i, f); release(w); return r; }
int API mmioRead(Mm *m, void *p, int n) { if (!m || n < 0) return -1; int left = m->fsize - m->i.at; if (n > left) n = left < 0 ? 0 : left; memcpy(p, m->mem + m->i.at, n); m->i.at += n; return n; }
static int mm_room(Mm *m, int want) { if (want <= m->room) return 1; if (!m->grows) return 0; int n = want + m->grows; u8 *b = alloc(n); memcpy(b, m->mem, m->fsize); if (m->i.info[1]) release(m->mem); m->mem = b; m->room = n; m->i.info[1] = 1; return 1; }
int API mmioWrite(Mm *m, const void *p, int n) { if (!m || !(m->i.flags & 3)) return -1; if (!mm_room(m, m->i.at + n)) return -1; memcpy(m->mem + m->i.at, p, n); m->i.at += n; if (m->i.at > m->fsize) m->fsize = m->i.at; m->i.flags |= 0x10000000; return n; }
int API mmioSeek(Mm *m, int to, int from) { if (!m) return -1; int at = to + (from == 1 ? m->i.at : from == 2 ? m->fsize : 0); if (at < 0 || at > m->fsize && !(m->i.flags & 3)) return -1; return m->i.at = at; }
u32 API mmioFlush(Mm *m, u32 f) { if (!m) return 5; if (m->file && m->i.flags & 0x10000000) { u32 put; SetFilePointer(m->file, 0, NULL, 0); WriteFile(m->file, m->mem, m->fsize, &put, NULL); m->i.flags &= ~0x10000000; } return 0; }
u32 API mmioClose(Mm *m, u32 f) { if (!m) return 5; mmioFlush(m, 0); if (m->file && !(f & 0x10)) CloseHandle(m->file); if (m->i.info[1]) release(m->mem); release(m); return 0; }
// 버퍼를 직접 만지려는 프로그램에는 남은 파일 전부를 버퍼라고 내준다
u32 API mmioGetInfo(Mm *m, Io *i, u32 f) { if (!m || !i) return 5; *i = m->i; i->size = m->room; i->buf = m->mem; i->buf_at = 0; i->next = m->mem + m->i.at; i->end_read = m->mem + m->fsize; i->end_write = m->i.flags & 3 ? m->mem + m->room : m->mem; return 0; }
u32 API mmioSetInfo(Mm *m, const Io *i, u32 f) { if (!m || !i) return 5; m->i.at = i->next - m->mem; if (i->flags & 0x10000000) { m->i.flags |= 0x10000000; if (m->i.at > m->fsize) m->fsize = m->i.at; } return 0; }
u32 API mmioAdvance(Mm *m, Io *i, u32 how) { if (!m) return 5; mmioSetInfo(m, i, 0); if (how == 1) mm_room(m, m->i.at + 1); return mmioGetInfo(m, i, 0); }
u32 API mmioSetBuffer(Mm *m, u8 *b, int n, u32 f) { return m ? 0 : 5; }
u32 API mmioInstallIOProcA(u32 fcc, void *f, u32 fl) { return (u32)f; }
u32 API mmioInstallIOProcW(u32 fcc, void *f, u32 fl) { return (u32)f; }
u32 API mmioSendMessage(Mm *m, u32 msg, int a, int b) { return m ? 0 : 5; }
u32 API mmioRenameW(const wch *a, const wch *b, const Io *i, u32 f) { return MoveFileW(a, b) ? 0 : 257; }
u32 API mmioRenameA(const char *a, const char *b, const Io *i, u32 f) { wch *x = wide(a), *y = wide(b); u32 r = mmioRenameW(x, y, i, f); release(x); release(y); return r; }
static u32 four(const wch *w, const char *a, u32 up) { u8 c[4]; int i = 0; for (; i < 4 && (w ? w[i] : a[i]); i++) { c[i] = w ? w[i] : a[i]; if (up & 0x10 && c[i] >= 'a' && c[i] <= 'z') c[i] -= 32; } for (; i < 4; i++) c[i] = ' '; return *(u32 *)c; }
u32 API mmioStringToFOURCCW(const wch *s, u32 f) { return four(s, NULL, f); }
u32 API mmioStringToFOURCCA(const char *s, u32 f) { return four(NULL, s, f); }
u32 API mmioDescend(Mm *m, Chunk *c, const Chunk *par, u32 f) {
  if (!m || !c) return 5;
  static const char RIFF[] = "RIFF", LIST[] = "LIST";
  u32 want = f & 0x20 ? *(const u32 *)RIFF : f & 0x40 ? *(const u32 *)LIST : f & 0x10 ? c->id : 0, type = f & 0x60 ? c->type : 0; int start = m->i.at;
  for (;;) {
    if (par && m->i.at >= (int)(par->at + par->size)) break;
    u32 h[2]; if (mmioRead(m, h, 8) != 8) break;
    c->id = h[0]; c->size = h[1]; c->at = m->i.at; c->type = 0; c->flags = 0;
    int box = same_name(h[0], RIFF) || same_name(h[0], LIST);
    if (box && mmioRead(m, &c->type, 4) != 4) break;
    if (!want || want == c->id && (!(f & 0x60) || c->type == type)) return 0;
    m->i.at = c->at + (c->size + 1 & ~1);
  }
  return m->i.at = start, E_CHUNK;
}
u32 API mmioAscend(Mm *m, Chunk *c, u32 f) {
  if (!m || !c) return 5;
  if (c->flags & 0x10000000) { u32 real = m->i.at - c->at; if (real & 1) { u8 z = 0; mmioWrite(m, &z, 1); } if (real != c->size) { int at = m->i.at; m->i.at = c->at - 4; mmioWrite(m, &real, 4); m->i.at = at; c->size = real; } c->flags = 0; return 0; }
  m->i.at = c->at + (c->size + 1 & ~1); return 0;
}
u32 API mmioCreateChunk(Mm *m, Chunk *c, u32 f) {
  if (!m || !c) return 5;
  if (f & 0x20) c->id = *(const u32 *)"RIFF"; if (f & 0x40) c->id = *(const u32 *)"LIST";
  c->at = m->i.at + 8; c->flags = 0x10000000; int n = f & 0x60 ? 12 : 8;
  return mmioWrite(m, c, n) == n ? 0 : E_WRITE;
}

// ---- 악기 장치(MIDI)와 조이스틱은 꽂혀 있지 않다 ----

#define NONE(name, code, ...) u32 API name(__VA_ARGS__) { return code; }
NONE(midiInGetNumDevs, 0, void) NONE(midiInGetDevCapsA, 2, u32 i, void *c, u32 n) NONE(midiInGetDevCapsW, 2, u32 i, void *c, u32 n) NONE(midiInOpen, 2, uptr *h, u32 i, u32 a, u32 b, u32 f)
NONE(midiInClose, 5, u32 h) NONE(midiInStart, 5, u32 h) NONE(midiInStop, 5, u32 h) NONE(midiInReset, 5, u32 h) NONE(midiInAddBuffer, 5, u32 h, void *b, u32 n) NONE(midiInPrepareHeader, 5, u32 h, void *b, u32 n) NONE(midiInUnprepareHeader, 5, u32 h, void *b, u32 n)
NONE(midiOutClose, 5, u32 h) NONE(midiOutReset, 5, u32 h) NONE(midiOutShortMsg, 5, u32 h, u32 m) NONE(midiOutLongMsg, 5, u32 h, void *b, u32 n) NONE(midiOutPrepareHeader, 5, u32 h, void *b, u32 n) NONE(midiOutUnprepareHeader, 5, u32 h, void *b, u32 n) NONE(midiOutGetVolume, 5, u32 h, u32 *v)
NONE(midiStreamClose, 5, u32 h) NONE(midiStreamOut, 5, u32 h, void *b, u32 n) NONE(midiStreamPause, 5, u32 h) NONE(midiStreamRestart, 5, u32 h) NONE(midiStreamStop, 5, u32 h) NONE(midiStreamProperty, 5, u32 h, void *b, u32 f) NONE(midiStreamPosition, 5, u32 h, void *t, u32 n) NONE(midiStreamOpen, 2, uptr *h, u32 *id, u32 n, u32 cb, u32 arg, u32 f)
NONE(joySetCapture, 167, u32 w, u32 id, u32 ms, int c) NONE(joyReleaseCapture, 0, u32 id) NONE(joyGetThreshold, 167, u32 id, u32 *v) NONE(joySetThreshold, 167, u32 id, u32 v) NONE(joyConfigChanged, 0, u32 f)
NONE(auxGetNumDevs, 0, void) NONE(auxGetDevCapsA, 2, u32 i, void *c, u32 n) NONE(auxGetDevCapsW, 2, u32 i, void *c, u32 n) NONE(auxGetVolume, 2, u32 i, u32 *v) NONE(auxSetVolume, 2, u32 i, u32 v)
