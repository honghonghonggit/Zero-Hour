// 64비트에서만 쓴다. 공용 부품의 메시지와 알림이 어떤 모양의 구조체를 들고 다니는지(글자의 뜻은 shape.h).
#define LVITEM "dddddpddpdddpp"
#define TVITEM "dpddpddddp"
#define BUTTON "dddpp"
#define TOOL "#dppddddpppp"
#define KEEP(to, p) memcpy(to, p, MIN(p[0], sizeof(to)))
#define FULL(g) (g)->full
#define RAW u64
static const char *item_note; // 목록과 링크는 마우스 알림에도 자기 모양을 붙인다. 보내기 직전에 정해 둔다
#define NOTE_AS(s) (item_note = s)
static const char *note_shape(int code) {
  switch (code) {
    case -12: return "Hdpddddpdpd12";
    case -113: case -155: case -412: case -550: case -722: return "Hdd";
    case -150: case -177: case -151: case -178: case -105: case -175: case -106: case -176: return "H|" LVITEM;
    case -152: case -179: return "Hd|dppddd";
    case -157: case -158: return "Hdpdddp";
    case -403: case -404: case -410: case -411: case -452: case -453: case -459: case -460: return "H|" TVITEM;
    case -413: case -414: return "Hpdpp";
    case -520: return "Hpd20pdp"; case -530: return "Hpd40pdp"; // 글자 자리가 80글자다. A는 80바이트, W는 160바이트
    case -700: case -701: case -702: case -703: case -704: case -706: case -707: case -710: case -715: case -720: return "Hd|" BUTTON "dpdddd";
    case -713: return "Hddd"; case -718: case -719: return "Hpddp";
    case -746: case -747: case -749: return "Hd8"; case -759: return "Hd5";
  }
  if (code <= -100 && code > -200) return "Hdddddddp";
  if (code <= -300 && code > -330) return "HddI";
  if (code <= -400 && code > -500) return "Hd|" TVITEM "|" TVITEM "dd";
  return code < 0 && code > -20 ? "Hppdd" : "H";
}
static u32 note(u32 to, uptr id, u32 *n, int bare) {
  const char *s = item_note ? item_note : bare ? "H" : note_shape(n[2]); item_note = NULL;
  return send_wide(s, to, 0x4e, id, n);
}
/** 메시지 m이 들고 오는 구조체의 모양. 구조체가 없으면 NULL */
static const char *shape_of(Proc f, u32 m, u32 b);
static u32 say(u32 h, u32 m, uptr a, u32 b) {
  const char *s = m == 0x4e ? note_shape(((u32 *)b)[2]) : shape_of(NULL, m, b);
  return s && b ? send_wide(s, h, m, a, (u32 *)b) : SendMessageW(h, m, a, b);
}
static u32 STD bar_proc(u32, u32, u32, u32);
static uptr bar_buttons(Proc f, u32 h, u32 m, uptr a, uptr b) { // 단추 여러 개가 늘어서 온다
  u32 k = a, *n = alloc(20 * k + 4); u8 *w = (u8 *)(u32)b;
  for (u32 i = 0; i < k; i++) to_thin(BUTTON, w + 32 * i, n + 5 * i);
  uptr r = f(h, m, a, (u32)n); release(n); return r;
}
static uptr door(Proc f, u32 h, u32 m, uptr a, uptr b) { if (f == (Proc)bar_proc && (m == 0x414 || m == 0x444)) return bar_buttons(f, h, m, a, b); const char *s = shape_of(f, m, b); return s ? with_thin(s, f, h, m, a, b) : f(h, m, a, b); }
#define DOOR(f) f##_64
#define MAKE_DOOR(f) static u32 STD f(u32, u32, u32, u32); static uptr STD f##_64(u32 h, u32 m, uptr a, uptr b) { return door((Proc)f, h, m, a, b); }
static u32 STD tip_proc(u32, u32, u32, u32);
static u32 STD rebar_proc(u32, u32, u32, u32);
static u32 STD comboex_proc(u32, u32, u32, u32);
static u32 STD lv_proc(u32, u32, u32, u32);
static const char *shape_of(Proc f, u32 m, u32 b) {
  if (m == 0x4e) { // 자식이 보낸 알림 가운데 안에서 읽는 것만
    int code = b ? ((Notify *)b)->code : 0;
    return f == (Proc)bar_proc && (code == -520 || code == -530) || f == (Proc)lv_proc && code <= -300 && code > -330 ? note_shape(code) : NULL;
  }
  switch (m) { // 번호가 겹치지 않는 부품들
    case 0x1005: case 0x104b: case 0x1006: case 0x104c: case 0x1007: case 0x104d: case 0x102b: case 0x102d: case 0x1073: case 0x102e: case 0x1074: return LVITEM;
    case 0x100d: case 0x1053: return "dppddd";
    case 0x1019: case 0x105f: case 0x101a: case 0x1060: case 0x101b: case 0x1061: return "dddpdddd";
    case 0x110c: case 0x113e: case 0x110d: case 0x113f: return TVITEM "?";
    case 0x1100: case 0x1132: return "pp|" TVITEM "?";
    case 0x1111: return "dddp"; case 0x1115: return "ppp";
    case 0x1201: case 0x120a: case 0x1203: case 0x120b: case 0x1204: case 0x120c: return HDITEM;
    case 0x1205: return "pp";
    case 0x1305: case 0x133c: case 0x1306: case 0x133d: case 0x1307: case 0x133e: return "dddpddp";
  }
  if (f == (Proc)bar_proc) switch (m - 0x400) {
    case 19: return "pp"; case 21: case 67: case 23: return BUTTON; case 46: return "ppppd";
    case 63: case 64: case 65: case 66: return "#ddddppd";
  }
  if (f == (Proc)tip_proc) switch (m) {
    case 0x404: case 0x432: case 0x409: case 0x436: case 0x40c: case 0x439: case 0x405: case 0x433: case 0x406: case 0x434: case 0x408: case 0x435:
    case 0x40f: case 0x43b: case 0x40e: case 0x43a: case 0x40b: case 0x438: case 0x411: return TOOL;
  }
  if (f == (Proc)rebar_proc) switch (m) {
    case 0x401: case 0x40a: case 0x406: case 0x40b: case 0x405: case 0x41c: case 0x41d: return "#ddddpddpdddpdddddpdddddd";
    case 0x403: case 0x404: return "#dp";
  }
  if (f == (Proc)comboex_proc) switch (m) { case 0x401: case 0x40b: case 0x404: case 0x40d: return "dppdddddp"; }
  return NULL;
}
MAKE_DOOR(bar_proc)
MAKE_DOOR(tab_proc)
MAKE_DOOR(head_proc)
MAKE_DOOR(tip_proc)
MAKE_DOOR(rebar_proc)
MAKE_DOOR(lv_proc)
MAKE_DOOR(tv_proc)
MAKE_DOOR(comboex_proc)
