// DirectSound: 거절하는 답, 자물쇠의 두 조각, 재생 위치, 자리 알림, 끝나는 때.
// 창 없이 정한 우선순위, 재생 중에 바꾼 알림 자리는 뺐다. Wine은 받아 주지만 설명서에는 안 된다고 되어 있다.
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
#include <stdio.h>
static void hr(const char *n, HRESULT r) { printf("%s %08lx\n", n, (unsigned long)r); }
static int near_(int a, int b, int d) { return a >= b - d && a <= b + d; }
static BOOL CALLBACK first(GUID *g, const char *n, const char *f, void *a) { if (!g) printf("첫 장치: %s [%s]\n", n, f); ++*(int *)a; return TRUE; }
int main(void) {
  SetConsoleOutputCP(65001);
  int n = 0; hr("enum", DirectSoundEnumerateA(first, &n)); printf("장치가 둘 이상: %d\n", n >= 2);
  hr("enum0", DirectSoundEnumerateA(NULL, NULL));
  IDirectSound8 *d = NULL; IDirectSound *od;
  hr("create null", DirectSoundCreate8(NULL, NULL, NULL));
  hr("create", DirectSoundCreate(NULL, &od, NULL));
  GUID zero = {0}; IDirectSound *oz; hr("create zero", DirectSoundCreate(&zero, &oz, NULL)); IDirectSound_Release(oz); zero.Data1 = 5; hr("create unknown", DirectSoundCreate(&zero, &oz, NULL));
  void *p; hr("8 from old", IDirectSound_QueryInterface(od, &IID_IDirectSound8, &p)); printf("release %lu\n", IDirectSound_Release(od));
  hr("create8", DirectSoundCreate8(NULL, &d, NULL));
  hr("twice", IDirectSound8_Initialize(d, NULL));
  DSCAPS dc = {0}; hr("caps size0", IDirectSound8_GetCaps(d, &dc)); dc.dwSize = sizeof dc; hr("caps", IDirectSound8_GetCaps(d, &dc));
  WAVEFORMATEX f = {WAVE_FORMAT_PCM, 2, 22050, 88200, 4, 16, 0};
  DSBUFFERDESC q = {sizeof q, DSBCAPS_CTRLVOLUME | DSBCAPS_CTRLPAN | DSBCAPS_CTRLFREQUENCY | DSBCAPS_CTRLPOSITIONNOTIFY | DSBCAPS_GETCURRENTPOSITION2, 44100, 0, &f};
  IDirectSoundBuffer *b = NULL, *b2 = NULL, *pr = NULL;
  HWND w = CreateWindowA("STATIC", "t", 0, 0, 0, 10, 10, 0, 0, 0, 0);
  hr("level", IDirectSound8_SetCooperativeLevel(d, w, DSSCL_PRIORITY));
  DSBUFFERDESC pq = {sizeof pq, DSBCAPS_PRIMARYBUFFER}; hr("primary", IDirectSound8_CreateSoundBuffer(d, &pq, &pr, NULL));
  f.nSamplesPerSec = 44100; f.nAvgBytesPerSec = 176400; hr("setformat", IDirectSoundBuffer_SetFormat(pr, &f));
  WAVEFORMATEX g; DWORD k; hr("getformat", IDirectSoundBuffer_GetFormat(pr, &g, sizeof g, &k)); printf("%d %lu %d\n", g.nChannels, g.nSamplesPerSec, g.wBitsPerSample);
  hr("primary play once", IDirectSoundBuffer_Play(pr, 0, 0, 0)); hr("primary loop", IDirectSoundBuffer_Play(pr, 0, 0, DSBPLAY_LOOPING));
  hr("primary seek", IDirectSoundBuffer_SetCurrentPosition(pr, 0)); hr("primary lock", IDirectSoundBuffer_Lock(pr, 0, 16, &p, &k, NULL, NULL, 0));
  IDirectSoundBuffer_Release(pr);
  f.nSamplesPerSec = 22050; f.nAvgBytesPerSec = 88200;
  DSBUFFERDESC none = {sizeof q, 0, 1000}; hr("no format", IDirectSound8_CreateSoundBuffer(d, &none, &b, NULL)); printf("%d\n", b != NULL);
  hr("null", IDirectSound8_CreateSoundBuffer(d, NULL, &b, NULL));
  hr("buffer", IDirectSound8_CreateSoundBuffer(d, &q, &b, NULL));
  hr("setformat 2nd", IDirectSoundBuffer_SetFormat(b, &f));
  DSBCAPS bc = {sizeof bc}; hr("bcaps", IDirectSoundBuffer_GetCaps(b, &bc)); printf("%lu %lx\n", bc.dwBufferBytes, bc.dwFlags & 0x1f1);
  LONG v; DWORD u;
  IDirectSoundBuffer_GetVolume(b, &v); printf("vol %ld\n", v); hr("vol+", IDirectSoundBuffer_SetVolume(b, 1)); hr("vol-", IDirectSoundBuffer_SetVolume(b, -10001)); hr("vol", IDirectSoundBuffer_SetVolume(b, -700)); IDirectSoundBuffer_GetVolume(b, &v); printf("vol %ld\n", v);
  hr("pan", IDirectSoundBuffer_SetPan(b, 10001)); hr("pan", IDirectSoundBuffer_SetPan(b, -44)); IDirectSoundBuffer_GetPan(b, &v); printf("pan %ld\n", v);
  hr("freq", IDirectSoundBuffer_SetFrequency(b, 99)); hr("freq", IDirectSoundBuffer_SetFrequency(b, 200001)); hr("freq", IDirectSoundBuffer_SetFrequency(b, 11025)); IDirectSoundBuffer_GetFrequency(b, &u); printf("freq %lu\n", u);
  hr("freq0", IDirectSoundBuffer_SetFrequency(b, 0)); IDirectSoundBuffer_GetFrequency(b, &u); printf("freq %lu\n", u);
  void *a1, *a2; DWORD n1, n2;
  hr("lock", IDirectSoundBuffer_Lock(b, 40000, 10000, &a1, &n1, &a2, &n2, 0)); printf("%lu %lu %d\n", n1, n2, a2 == (char *)a1 - 40000);
  memset(a1, 0, n1); memset(a2, 0, n2); hr("unlock", IDirectSoundBuffer_Unlock(b, a1, n1, a2, n2));
  hr("lock out", IDirectSoundBuffer_Lock(b, 44100, 4, &a1, &n1, &a2, &n2, 0)); hr("lock big", IDirectSoundBuffer_Lock(b, 0, 44101, &a1, &n1, &a2, &n2, 0));
  hr("lock all", IDirectSoundBuffer_Lock(b, 0, 0, &a1, &n1, &a2, &n2, DSBLOCK_ENTIREBUFFER)); printf("%lu %lu %d\n", n1, n2, a2 == NULL); memset(a1, 0, n1); IDirectSoundBuffer_Unlock(b, a1, n1, a2, n2);
  hr("seek", IDirectSoundBuffer_SetCurrentPosition(b, 44100)); hr("seek", IDirectSoundBuffer_SetCurrentPosition(b, 4410)); DWORD at, wr; IDirectSoundBuffer_GetCurrentPosition(b, &at, &wr); printf("at %lu\n", at); IDirectSoundBuffer_SetCurrentPosition(b, 0);
  IDirectSoundNotify *no; hr("notify", IDirectSoundBuffer_QueryInterface(b, &IID_IDirectSoundNotify, (void **)&no));
  HANDLE e[3] = {CreateEvent(0, 0, 0, 0), CreateEvent(0, 0, 0, 0), CreateEvent(0, 0, 0, 0)};
  DSBPOSITIONNOTIFY m[3] = {{22050, e[0]}, {44098, e[1]}, {DSBPN_OFFSETSTOP, e[2]}};
  hr("set", IDirectSoundNotify_SetNotificationPositions(no, 3, m)); 
  hr("play", IDirectSoundBuffer_Play(b, 0, 0, DSBPLAY_LOOPING)); IDirectSoundBuffer_GetStatus(b, &u); printf("status %lx\n", u);
  DWORD t0 = GetTickCount(); int order[4]; for (int i = 0; i < 4; i++) order[i] = WaitForMultipleObjects(2, e, 0, 3000);
  DWORD t = GetTickCount() - t0; printf("알림 %d %d %d %d, 반 초씩 두 바퀴쯤: %d\n", order[0], order[1], order[2], order[3], near_(t, 1000, 160));
  hr("stop", IDirectSoundBuffer_Stop(b)); printf("멈춤 알림 %lu\n", WaitForSingleObject(e[2], 1000)); IDirectSoundBuffer_GetStatus(b, &u); printf("status %lx\n", u);
  IDirectSoundBuffer_SetCurrentPosition(b, 22048); ResetEvent(e[0]); ResetEvent(e[1]); hr("play once", IDirectSoundBuffer_Play(b, 0, 0, 0)); t0 = GetTickCount(); printf("끝 알림 %lu", WaitForSingleObject(e[2], 3000)); t = GetTickCount() - t0; printf(" 제때 %d\n", near_(t, 250, 160));
  Sleep(30); IDirectSoundBuffer_GetStatus(b, &u); IDirectSoundBuffer_GetCurrentPosition(b, &at, &wr); printf("status %lx at %lu\n", u, at);
  IDirectSoundNotify_Release(no);
  hr("copy", IDirectSound8_DuplicateSoundBuffer(d, b, &b2)); IDirectSoundBuffer_Lock(b, 0, 4, &a1, &n1, NULL, NULL, 0); IDirectSoundBuffer_Lock(b2, 0, 4, &a2, &n2, NULL, NULL, 0); printf("같은 자료 %d\n", a1 == a2);
  hr("3d on 2d", IDirectSoundBuffer_QueryInterface(b2, &IID_IDirectSound3DBuffer, &p));
  IDirectSoundBuffer_Release(b2);
  f.nChannels = 1; f.nBlockAlign = 2; f.nAvgBytesPerSec = 44100; q.dwFlags = DSBCAPS_CTRL3D; hr("3d", IDirectSound8_CreateSoundBuffer(d, &q, &b2, NULL));
  hr("vol none", IDirectSoundBuffer_SetVolume(b2, -1)); hr("pan none", IDirectSoundBuffer_SetPan(b2, 0)); hr("freq none", IDirectSoundBuffer_SetFrequency(b2, 0));
  IDirectSound3DBuffer *b3; hr("3d face", IDirectSoundBuffer_QueryInterface(b2, &IID_IDirectSound3DBuffer, (void **)&b3));
  DS3DBUFFER bb = {sizeof bb}; hr("all", IDirectSound3DBuffer_GetAllParameters(b3, &bb)); printf("%lu %lu %g %g %lu %ld\n", bb.dwInsideConeAngle, bb.dwOutsideConeAngle, bb.flMinDistance, bb.flMaxDistance, bb.dwMode, bb.lConeOutsideVolume);
  IDirectSound3DBuffer_SetPosition(b3, 1, 2, 3, DS3D_IMMEDIATE); D3DVECTOR o; IDirectSound3DBuffer_GetPosition(b3, &o); printf("%g %g %g\n", o.x, o.y, o.z); IDirectSound3DBuffer_Release(b3);
  pq.dwFlags |= DSBCAPS_CTRL3D; hr("primary 3d", IDirectSound8_CreateSoundBuffer(d, &pq, &pr, NULL)); IDirectSound3DListener *l; hr("ear", IDirectSoundBuffer_QueryInterface(pr, &IID_IDirectSound3DListener, (void **)&l));
  DS3DLISTENER ls = {sizeof ls}; IDirectSound3DListener_GetAllParameters(l, &ls); printf("%g %g %g %g %g\n", ls.vOrientFront.z, ls.vOrientTop.y, ls.flDistanceFactor, ls.flRolloffFactor, ls.flDopplerFactor);
  IDirectSound3DListener_Release(l); IDirectSoundBuffer_Release(pr); printf("left %lu\n", IDirectSoundBuffer_Release(b)); IDirectSoundBuffer_Release(b2);
  CoInitialize(NULL); IDirectSound *cd; hr("co", CoCreateInstance(&CLSID_DirectSound, NULL, CLSCTX_INPROC_SERVER, &IID_IDirectSound, (void **)&cd)); DWORD sc; hr("not ready", IDirectSound_GetSpeakerConfig(cd, &sc)); hr("init", IDirectSound_Initialize(cd, NULL)); hr("ready", IDirectSound_GetSpeakerConfig(cd, &sc));
  return 0;
}
