// 소리 파일을 조각내어 읽고 쓰는 함수(mmio)를 Wine과 견준다. 스피커는 Wine 쪽에 없으니, 있을 때만 약속대로 도는지 스스로 확인한다.
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
static volatile LONG calls[4];
static void CALLBACK cb(HWAVEOUT h, UINT m, DWORD_PTR a, DWORD_PTR p, DWORD_PTR q) { calls[m == WOM_OPEN ? 0 : m == WOM_CLOSE ? 1 : m == WOM_DONE ? 2 : 3]++; if (a) SetEvent((HANDLE)a); }
static void bad(const char *s) { printf("스피커 어긋남: %s\n", s); }
static void speaker(void) {
  WAVEFORMATEX f = {1, 2, 22050, 88200, 4, 16, 0}; HWAVEOUT h; if (!waveOutGetNumDevs()) return;
  if (waveOutOpen(NULL, WAVE_MAPPER, &f, 0, 0, WAVE_FORMAT_QUERY)) bad("물어보기"); f.nChannels = 0; if (waveOutOpen(NULL, 0, &f, 0, 0, WAVE_FORMAT_QUERY) != WAVERR_BADFORMAT) bad("엉터리 꼴"); f.nChannels = 2;
  HANDLE e = CreateEvent(NULL, FALSE, FALSE, NULL); if (waveOutOpen(&h, WAVE_MAPPER, &f, (DWORD_PTR)cb, (DWORD_PTR)e, CALLBACK_FUNCTION)) { bad("열기"); return; }
  WaitForSingleObject(e, 1000); static char room[3][8820]; WAVEHDR b[3] = {0}; DWORD t0 = GetTickCount();
  for (int i = 0; i < 3; i++) { b[i].lpData = room[i]; b[i].dwBufferLength = 8820; if (!i && waveOutWrite(h, b, sizeof *b) != WAVERR_UNPREPARED) bad("준비 안 한 버퍼"); waveOutPrepareHeader(h, b + i, sizeof *b); if (waveOutWrite(h, b + i, sizeof *b)) bad("쓰기"); }
  if (waveOutClose(h) != WAVERR_STILLPLAYING) bad("재생 중 닫기"); while (!(b[0].dwFlags & WHDR_DONE)) WaitForSingleObject(e, 2000);
  DWORD t1 = GetTickCount() - t0; if (t1 < 95 || t1 > 200) bad("버퍼 하나에 0.1초"); if (b[2].dwFlags & WHDR_DONE) bad("차례"); while (!(b[2].dwFlags & WHDR_DONE)) WaitForSingleObject(e, 2000); t1 = GetTickCount() - t0; if (t1 < 290 || t1 > 600) bad("셋에 0.3초");
  MMTIME p = {TIME_BYTES}; waveOutGetPosition(h, &p, sizeof p); if (p.wType == TIME_BYTES && p.u.cb != 26460) bad("재생한 양");
  waveOutPause(h); waveOutWrite(h, b, sizeof *b); Sleep(300); if (b[0].dwFlags & WHDR_DONE) bad("멈춤"); waveOutRestart(h); Sleep(300); if (!(b[0].dwFlags & WHDR_DONE)) bad("다시"); 
  b[1].dwBufferLength = 88200 / 10; b[1].dwFlags |= WHDR_BEGINLOOP | WHDR_ENDLOOP; b[1].dwLoops = 3; t0 = GetTickCount(); waveOutWrite(h, b + 1, sizeof *b); while (!(b[1].dwFlags & WHDR_DONE)) WaitForSingleObject(e, 2000); t1 = GetTickCount() - t0; if (t1 < 280 || t1 > 600) bad("되풀이");
  waveOutWrite(h, b, sizeof *b); waveOutReset(h); if (!(b[0].dwFlags & WHDR_DONE)) bad("되돌리기"); for (int i = 0; i < 3; i++) if (waveOutUnprepareHeader(h, b + i, sizeof *b)) bad("풀기"); if (waveOutClose(h)) bad("닫기"); if (waveOutPause(h) != MMSYSERR_INVALHANDLE) bad("닫은 뒤"); if (calls[0] != 1 || calls[1] != 1 || calls[2] < 6) bad("알림 수");
}
static void chunk(const char *t, MMRESULT r, MMCKINFO *c) { printf("%s %u '%.4s' %lu '%.4s' %lu\n", t, r, (char *)&c->ckid, c->cksize, c->fccType ? (char *)&c->fccType : "-", c->dwDataOffset); }
int main(void) {
  char t[200]; MMCKINFO r = {0}, c = {0}, d; HMMIO m = mmioOpenA("t.wav", NULL, MMIO_CREATE | MMIO_READWRITE | MMIO_ALLOCBUF); if (!m) { puts("못 엶"); return 1; }
  WAVEFORMATEX f = {1, 1, 8000, 8000, 1, 8, 0}; r.fccType = mmioFOURCC('W', 'A', 'V', 'E'); printf("만듦 %u ", mmioCreateChunk(m, &r, MMIO_CREATERIFF)); c.ckid = mmioFOURCC('f', 'm', 't', ' '); printf("%u ", mmioCreateChunk(m, &c, 0)); printf("%ld ", mmioWrite(m, (char *)&f, 16)); printf("%u\n", mmioAscend(m, &c, 0));
  c.ckid = mmioStringToFOURCCA("data", 0); mmioCreateChunk(m, &c, 0); mmioWrite(m, "abcde", 5); mmioAscend(m, &c, 0); c.ckid = mmioStringToFOURCCA("no", MMIO_TOUPPER); mmioCreateChunk(m, &c, 0); mmioWrite(m, "xy", 2); mmioAscend(m, &c, 0); printf("닫음 %u ", mmioAscend(m, &r, 0)); printf("자리 %ld\n", mmioSeek(m, 0, SEEK_CUR)); mmioClose(m, 0);
  HANDLE h = CreateFileA("t.wav", GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0); DWORD n; ReadFile(h, t, 200, &n, NULL); CloseHandle(h); printf("파일 %lu:", n); for (DWORD i = 0; i < n; i++) printf(" %02x", (BYTE)t[i]); puts("");
  m = mmioOpenA("t.wav", NULL, MMIO_READ); r.fccType = mmioFOURCC('W', 'A', 'V', 'E'); chunk("큰 조각", mmioDescend(m, &r, NULL, MMIO_FINDRIFF), &r); d.ckid = mmioFOURCC('d', 'a', 't', 'a'); chunk("소리", mmioDescend(m, &d, &r, MMIO_FINDCHUNK), &d); char b[9] = {0}; printf("읽음 %ld %s\n", mmioRead(m, b, d.cksize), b); mmioAscend(m, &d, 0); chunk("다음", mmioDescend(m, &d, &r, 0), &d); mmioAscend(m, &d, 0); printf("끝 %u\n", mmioDescend(m, &d, &r, 0)); mmioSeek(m, 12, SEEK_SET); d.ckid = mmioFOURCC('n', 'o', 'p', 'e'); printf("없는 것 %u 자리 %ld\n", mmioDescend(m, &d, &r, MMIO_FINDCHUNK), mmioSeek(m, 0, SEEK_CUR)); mmioClose(m, 0);
  MMIOINFO q = {0}; q.pchBuffer = t; q.cchBuffer = n; q.fccIOProc = FOURCC_MEM; m = mmioOpenA(NULL, &q, MMIO_READ); r.fccType = 0; chunk("메모리에서", mmioDescend(m, &r, NULL, 0), &r); printf("%ld ", mmioSeek(m, 5, SEEK_SET)); printf("%ld\n", mmioRead(m, b, 9)); mmioClose(m, 0); printf("없는 파일 %d\n", mmioOpenA("no.wav", NULL, MMIO_READ) != NULL);
  speaker(); waveOutGetErrorTextA(MMSYSERR_INVALHANDLE, t, 200); puts(t); puts("끝"); return 0;
}
