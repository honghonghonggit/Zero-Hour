// 대화상자의 틀을 메모리에 짓는 도우미. 리소스 파일 없이 자리와 글자만 적으면 된다.
#pragma once
typedef struct { int cls; const wch *text; u32 style; int x, y, w, h, id; } It; // cls: 0x80 단추, 81 글상자, 82 글, 83 목록, 84 막대, 85 콤보. 다른 종류는 이름의 주소
enum { BTN = 0x80, EDT, TXT, LST, SCR, CMB };
static u16 *put_str(u16 *p, const wch *s) { while ((*p++ = *s++)); return p; }
/** 다 쓰면 release한다. 단위는 대화상자 단위 */
static void *dlg_make(const wch *title, u32 style, int w, int h, const It *v, int n) {
  u16 *b = alloc(512 + n * 400), *p = b; *(u32 *)p = style | 0x40; p += 4; *p++ = n; *p++ = 0; *p++ = 0; *p++ = w; *p++ = h; *p++ = 0; *p++ = 0; p = put_str(p, title); *p++ = 8; p = put_str(p, L"MS Shell Dlg");
  for (int i = 0; i < n; i++) { p = (u16 *)(((u32)p + 3) & ~3); *(u32 *)p = v[i].style | 0x50000000; p[2] = v[i].cls == EDT || v[i].cls == LST ? 0x200 : 0; p[3] = 0; p += 4; *p++ = v[i].x; *p++ = v[i].y; *p++ = v[i].w; *p++ = v[i].h; *p++ = v[i].id; if (v[i].cls >> 16) p = put_str(p, (wch *)v[i].cls); else { *p++ = 0xffff; *p++ = v[i].cls; } p = put_str(p, v[i].text ? v[i].text : L""); *p++ = 0; }
  return b;
}
static int dlg_run(const wch *title, int w, int h, const It *v, int n, u32 owner, void *proc, u32 param) { void *t = dlg_make(title, 0x80c80880, w, h, v, n); int r = DialogBoxIndirectParamW(0, t, owner, proc, param); release(t); return r; }
