// 소리 장치 목록(MMDeviceEnumerator). 윈도우에는 언제나 있는 물건이라, 못 만들면 프로그램이 통째로 멈추기도 한다.
// 이 PC에는 스피커도 마이크도 꽂혀 있지 않으므로 "목록은 있는데 비어 있다"고 답한다.
static const Guid AUDIO = {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
static const Guid AUDIO_FACE = {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}}, AUDIO_LIST = {0x0bd7a1be, 0x7a1a, 0x44db, {0x83, 0x97, 0xcc, 0x53, 0x92, 0x38, 0x7b, 0x5e}};
enum { NO_DEVICE = 0x80070490 };
static u32 STD audio_drop(Obj *o) { if (--o->refs) return o->refs; release(o); return 0; }
static u32 audio_same(Obj *o, const Guid *g, const Guid *mine, void **p) { if (!guid_eq(g, &UNKNOWN_) && !guid_eq(g, mine)) { *p = NULL; return NO_FACE; } o->refs++; *p = o; return 0; }
static u32 STD list_face(Obj *o, const Guid *g, void **p) { return audio_same(o, g, &AUDIO_LIST, p); }
static u32 STD list_count(Obj *o, u32 *n) { *n = 0; return 0; }
static u32 STD list_item(Obj *o, u32 i, void **p) { *p = NULL; return BAD_ARG; }
static void *NO_ITEMS[] = {list_face, com_add, audio_drop, list_count, list_item};
static u32 STD audio_face(Obj *o, const Guid *g, void **p) { return audio_same(o, g, &AUDIO_FACE, p); }
static u32 STD audio_all(Obj *o, u32 way, u32 state, void **p) { Obj *l = alloc(sizeof *l); l->vt = NO_ITEMS; l->refs = 1; *p = l; return 0; }
static u32 STD audio_main(Obj *o, u32 way, u32 role, void **p) { *p = NULL; return NO_DEVICE; }
static u32 STD audio_find(Obj *o, const wch *id, void **p) { *p = NULL; return NO_DEVICE; }
static u32 STD audio_tell(Obj *o, void *to) { return 0; } // 꽂히고 빠지는 일이 없으니 알릴 것도 없다
static void *AUDIO_VT[] = {audio_face, com_add, audio_drop, audio_all, audio_main, audio_find, audio_tell, audio_tell};
static u32 audio_new(const Guid *face, void **o) { Obj *a = alloc(sizeof *a); a->vt = AUDIO_VT; a->refs = 1; u32 e = audio_face(a, face, o); audio_drop(a); return e; }
