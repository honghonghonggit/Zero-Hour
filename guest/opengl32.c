// 3차원 그림(OpenGL 1.1). 진짜 윈도우에 그래픽 드라이버가 없을 때 쓰이는 "GDI Generic"과 같은 자리다.
// 셈은 여기서 하고, 점을 칠하는 일만 본체(core/src/win/gl.rs)에 맡긴다.
#include "guikern.h"
#include "guigdi.h"
#undef API
#define API __declspec(dllexport) __stdcall __attribute__((noinline)) // 목록에 적을 때 자기 인자가 놓인 자리를 읽으므로 남의 몸에 합쳐지면 안 된다
#define OP __stdcall __attribute__((noinline, used))
#include "gl_def.h"
#include "gl_draw.h"
#include "gl_pix.h"
#include "gl_list.h"
#include "gl_state.h"
#include "gl_calls.h"
#include "gl_win.h"
int API DllMain(u32 h, u32 why, void *r) { if (why == 1) start(&none), none.magic = 0; return 1; }
