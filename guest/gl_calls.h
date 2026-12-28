// 꼭짓점, 배열, 그림, 붙이기, 곡면, 고르기, 물어보기
#pragma once
void API glBegin(u32 m) { REC(glBegin, 1); if (m > POLYGON) { err(E_ENUM); return; } if (C->prim != OUTSIDE) { err(E_OP); return; } C->prim = m; C->n = 0; }
void API glEnd(void) { REC(glEnd, 0); if (C->prim == OUTSIDE) { err(E_OP); return; } finish_prim(); }
void API glVertex4f(float x, float y, float z, float w) { REC(glVertex4f, 4); vertex(x, y, z, w); }
void API glVertex3f(float x, float y, float z) { REC(glVertex3f, 3); vertex(x, y, z, 1); }
void API glVertex2f(float x, float y) { REC(glVertex2f, 2); vertex(x, y, 0, 1); }
void API glColor4f(float r, float g, float b, float a) { REC(glColor4f, 4); set4(C->s.cur.col, r, g, b, a); }
void API glNormal3f(float x, float y, float z) { REC(glNormal3f, 3); C->s.cur.nor[0] = x; C->s.cur.nor[1] = y; C->s.cur.nor[2] = z; }
void API glTexCoord4f(float s, float t, float r, float q) { REC(glTexCoord4f, 4); set4(C->s.cur.tex, s, t, r, q); }
void API glEdgeFlag(u8 e) { REC(glEdgeFlag, 1); C->s.cur.edge = e; }
void API glEdgeFlagv(const u8 *e) { glEdgeFlag(*e); }
void API glIndexf(float i) { REC(glIndexf, 1); C->s.cur.index = i; }
void OP raster(float x, float y, float z, float w) {
  REC(raster, 4); float o[4] = {x, y, z, w}, back[4]; Vtx v; make(&v, back, o);
  if (!(C->s.cur.ras.ok = !outside(&v))) return; float k, *p = C->s.cur.ras.win; window(v.clip, p, p + 1, p + 2, &k); p[3] = v.clip[3];
  memcpy(C->s.cur.ras.col, v.col, 16); memcpy(C->s.cur.ras.tex, v.tex, 16); C->s.cur.ras.dist = absf(v.eye[2]);
}
// 같은 일을 하는 이름들: 자료형 넷과 가리키는 것
#define KINDS(_) _(d, double) _(i, int) _(s, i16)
#define VERT(k, T) \
  void API glVertex2##k(T x, T y) { glVertex2f(x, y); } void API glVertex3##k(T x, T y, T z) { glVertex3f(x, y, z); } void API glVertex4##k(T x, T y, T z, T w) { glVertex4f(x, y, z, w); } \
  void API glTexCoord1##k(T s) { glTexCoord4f(s, 0, 0, 1); } void API glTexCoord2##k(T s, T t) { glTexCoord4f(s, t, 0, 1); } void API glTexCoord3##k(T s, T t, T r) { glTexCoord4f(s, t, r, 1); } void API glTexCoord4##k(T s, T t, T r, T q) { glTexCoord4f(s, t, r, q); } \
  void API glRasterPos2##k(T x, T y) { raster(x, y, 0, 1); } void API glRasterPos3##k(T x, T y, T z) { raster(x, y, z, 1); } void API glRasterPos4##k(T x, T y, T z, T w) { raster(x, y, z, w); } void API glIndex##k(T i) { glIndexf(i); }
KINDS(VERT)
void API glTexCoord1f(float s) { glTexCoord4f(s, 0, 0, 1); }
void API glTexCoord2f(float s, float t) { glTexCoord4f(s, t, 0, 1); }
void API glTexCoord3f(float s, float t, float r) { glTexCoord4f(s, t, r, 1); }
void API glRasterPos2f(float x, float y) { raster(x, y, 0, 1); }
void API glRasterPos3f(float x, float y, float z) { raster(x, y, z, 1); }
void API glRasterPos4f(float x, float y, float z, float w) { raster(x, y, z, w); }
#define POINTED(k, T) \
  void API glVertex2##k##v(const T *p) { glVertex2f(p[0], p[1]); } void API glVertex3##k##v(const T *p) { glVertex3f(p[0], p[1], p[2]); } void API glVertex4##k##v(const T *p) { glVertex4f(p[0], p[1], p[2], p[3]); } \
  void API glTexCoord1##k##v(const T *p) { glTexCoord4f(p[0], 0, 0, 1); } void API glTexCoord2##k##v(const T *p) { glTexCoord4f(p[0], p[1], 0, 1); } void API glTexCoord3##k##v(const T *p) { glTexCoord4f(p[0], p[1], p[2], 1); } void API glTexCoord4##k##v(const T *p) { glTexCoord4f(p[0], p[1], p[2], p[3]); } \
  void API glRasterPos2##k##v(const T *p) { raster(p[0], p[1], 0, 1); } void API glRasterPos3##k##v(const T *p) { raster(p[0], p[1], p[2], 1); } void API glRasterPos4##k##v(const T *p) { raster(p[0], p[1], p[2], p[3]); } void API glIndex##k##v(const T *p) { glIndexf(*p); } \
  void API glRect##k##v(const T *a, const T *b) { rect(a[0], a[1], b[0], b[1]); } void API glRect##k(T a, T b, T c, T d) { rect(a, b, c, d); }
static void rect(float a, float b, float c, float d) { glBegin(QUADS); glVertex2f(a, b); glVertex2f(c, b); glVertex2f(c, d); glVertex2f(a, d); glEnd(); }
KINDS(POINTED) POINTED(f, float)
void API glIndexub(u8 i) { glIndexf(i); }
void API glIndexubv(const u8 *i) { glIndexf(*i); }
#define CB(v) ((2 * (v) + 1) / 255.0f)
#define CS(v) ((2 * (v) + 1) / 65535.0f)
#define CI(v) ((2.0 * (v) + 1) / 4294967295.0)
#define CUB(v) ((v) / 255.0f)
#define CUS(v) ((v) / 65535.0f)
#define CUI(v) ((v) / 4294967295.0)
#define CF(v) (v)
#define COLOR(k, T, Q) void API glColor3##k(T r, T g, T b) { glColor4f(Q(r), Q(g), Q(b), 1); } void API glColor3##k##v(const T *p) { glColor4f(Q(p[0]), Q(p[1]), Q(p[2]), 1); } void API glColor4##k##v(const T *p) { glColor4f(Q(p[0]), Q(p[1]), Q(p[2]), Q(p[3])); }
#define COLOR4(k, T, Q) COLOR(k, T, Q) void API glColor4##k(T r, T g, T b, T a) { glColor4f(Q(r), Q(g), Q(b), Q(a)); }
COLOR(f, float, CF) COLOR4(d, double, CF) COLOR4(b, i8, CB) COLOR4(s, i16, CS) COLOR4(i, int, CI) COLOR4(ub, u8, CUB) COLOR4(us, u16, CUS) COLOR4(ui, u32, CUI)
#define NORMAL(k, T, Q) void API glNormal3##k(T x, T y, T z) { glNormal3f(Q(x), Q(y), Q(z)); } void API glNormal3##k##v(const T *p) { glNormal3f(Q(p[0]), Q(p[1]), Q(p[2])); }
NORMAL(d, double, CF) NORMAL(b, i8, CB) NORMAL(s, i16, CS) NORMAL(i, int, CI)
void API glNormal3fv(const float *p) { glNormal3f(p[0], p[1], p[2]); }

// ---- 꼭짓점 배열 ----
#define ARRAY(i, sz, t, st, p) do { Arr *a = &C->c.a[i]; a->size = sz; a->type = t; a->step = (st) ? (st) : (sz) * bytes_of(t); a->p = p; } while (0)
void API glVertexPointer(int n, u32 t, int st, const void *p) { if (n < 2 || n > 4 || st < 0) err(E_VALUE); else ARRAY(0, n, t, st, p); }
void API glNormalPointer(u32 t, int st, const void *p) { if (st < 0) err(E_VALUE); else ARRAY(1, 3, t, st, p); }
void API glColorPointer(int n, u32 t, int st, const void *p) { if (n < 3 || n > 4 || st < 0) err(E_VALUE); else ARRAY(2, n, t, st, p); }
void API glIndexPointer(u32 t, int st, const void *p) { ARRAY(3, 1, t, st, p); }
void API glTexCoordPointer(int n, u32 t, int st, const void *p) { if (n < 1 || n > 4 || st < 0) err(E_VALUE); else ARRAY(4, n, t, st, p); }
void API glEdgeFlagPointer(int st, const void *p) { ARRAY(5, 1, T_UBYTE, st, p); }
static void client(u32 e, int v) { static const u8 at[] = {0, 1, 2, 3, 4, 5}; e -= 0x8074; if (e > 5) err(E_ENUM); else C->c.a[at[e]].on = v; }
void API glEnableClientState(u32 e) { client(e, 1); }
void API glDisableClientState(u32 e) { client(e, 0); }
void API glGetPointerv(u32 e, const void **p) { static const u32 n[] = {0x808E, 0x808F, 0x8090, 0x8091, 0x8092, 0x8093}; for (int i = 0; i < 6; i++) if (n[i] == e) { *p = C->c.a[i].p; return; } if (e == 0xDF0) *p = C->fb; else if (e == 0xDF3) *p = C->sel; else err(E_ENUM); }
static int fetch(int which, int i, float *v, int color) {
  const Arr *a = &C->c.a[which]; if (!a->on || !a->p) return 0; const u8 *p = a->p + i * a->step; int b = bytes_of(a->type);
  if (a->type == T_FLOAT) { memcpy(v, p, 4 * a->size); return 1; }
  for (int k = 0; k < a->size; k++, p += b) v[k] = a->type == T_DOUBLE ? *(double *)p : color ? one_part(p, a->type, 0) : a->type == T_UBYTE ? *p : a->type == T_BYTE ? *(i8 *)p : a->type == T_SHORT ? *(i16 *)p : a->type == T_USHORT ? *(u16 *)p : a->type == T_INT ? *(int *)p : *(u32 *)p;
  return 1;
}
void API glArrayElement(int i) {
  float v[4] = {0, 0, 0, 1};
  if (fetch(5, i, v, 0)) glEdgeFlag(v[0] != 0); v[0] = 0; if (fetch(4, i, v, 0)) glTexCoord4f(v[0], v[1], v[2], v[3]); set4(v, 0, 0, 0, 1); if (fetch(2, i, v, 1)) glColor4f(v[0], v[1], v[2], v[3]); if (fetch(1, i, v, 1)) glNormal3f(v[0], v[1], v[2]);
  set4(v, 0, 0, 0, 1); if (fetch(0, i, v, 0)) { if (C->c.a[0].size < 4) glVertex3f(v[0], v[1], v[2]); else glVertex4f(v[0], v[1], v[2], v[3]); }
}
void API glDrawArrays(u32 m, int first, int n) { if (m > POLYGON) { err(E_ENUM); return; } if (n < 0) { err(E_VALUE); return; } if (!n) return; glBegin(m); for (int i = 0; i < n; i++) glArrayElement(first + i); glEnd(); }
void API glDrawElements(u32 m, int n, u32 t, const void *p) { if (m > POLYGON || t != T_UBYTE && t != T_USHORT && t != T_UINT) { err(E_ENUM); return; } if (n < 0) { err(E_VALUE); return; } if (!n) return; glBegin(m); for (int i = 0; i < n; i++) glArrayElement(t == T_UBYTE ? ((u8 *)p)[i] : t == T_USHORT ? ((u16 *)p)[i] : ((u32 *)p)[i]); glEnd(); }
void API glInterleavedArrays(u32 f, int st, const void *v) {
  // 그림 자리 수, 색 수, 색 꼴, 법선, 꼭짓점 수
  static const u8 F[14][5] = {{0, 0, 0, 0, 2}, {0, 0, 0, 0, 3}, {0, 4, 1, 0, 2}, {0, 4, 1, 0, 3}, {0, 3, 0, 0, 3}, {0, 0, 0, 1, 3}, {0, 4, 0, 1, 3}, {2, 0, 0, 0, 3}, {4, 0, 0, 0, 4}, {2, 4, 1, 0, 3}, {2, 3, 0, 0, 3}, {2, 0, 0, 1, 3}, {2, 4, 0, 1, 3}, {4, 4, 0, 1, 4}};
  f -= 0x2A20; if (f > 13) { err(E_ENUM); return; } const u8 *k = F[f], *p = v; int size = 4 * (k[0] + (k[2] ? 1 : k[1]) + 3 * k[3] + k[4]); if (!st) st = size;
  C->c.a[5].on = C->c.a[3].on = 0; if (C->c.a[4].on = k[0] != 0) ARRAY(4, k[0], T_FLOAT, st, p); p += 4 * k[0]; if (C->c.a[2].on = k[1] != 0) ARRAY(2, k[1], k[2] ? T_UBYTE : T_FLOAT, st, p); p += 4 * (k[2] ? 1 : k[1]); if (C->c.a[1].on = k[3]) ARRAY(1, 3, T_FLOAT, st, p); p += 12 * k[3]; C->c.a[0].on = 1; ARRAY(0, k[4], T_FLOAT, st, p);
}

// ---- 입힐 그림 ----
static Tex *find_tex(u32 n) { for (Tex *t = C->sh ? C->sh->tex : NULL; t; t = t->next) if (t->name == n && !t->dead) return t; return NULL; }
static Tex *add_tex(u32 n) { Tex *t = alloc(sizeof *t); t->name = n; fresh_tex(t, 0); t->next = C->sh->tex; C->sh->tex = t; return t; }
void API glGenTextures(int n, u32 *p) { if (n < 0 || !C->sh) { err(E_VALUE); return; } for (int i = 0; i < n; i++) { while (find_tex(++C->sh->last_tex)); p[i] = C->sh->last_tex; add_tex(p[i]); } }
void API glBindTexture(u32 target, u32 n) {
  REC(glBindTexture, 2); int i = target == TEX2D; if (!i && target != TEX1D) { err(E_ENUM); return; } if (!n || !C->sh) { C->s.tex.bound[i] = NULL; return; }
  Tex *t = find_tex(n); if (!t) t = add_tex(n); if (t->target && t->target != target) { err(E_OP); return; } t->target = target; C->s.tex.bound[i] = t;
}
void API glDeleteTextures(int n, const u32 *p) { // 보관해 둔 상태가 아직 가리킬 수 있어서 이름표는 남기고 그림만 버린다
  for (int i = 0; i < n; i++) { Tex *t = p[i] ? find_tex(p[i]) : NULL; if (!t) continue; for (int k = 0; k < 14; k++) release(t->lv[k].px), t->lv[k].px = NULL; t->dead = 1; for (int k = 0; k < 2; k++) if (C->s.tex.bound[k] == t) C->s.tex.bound[k] = NULL; }
}
u8 API glIsTexture(u32 n) { Tex *t = find_tex(n); return t && t->target; }
u8 API glAreTexturesResident(int n, const u32 *p, u8 *r) { return 1; }
void API glPrioritizeTextures(int n, const u32 *p, const float *v) { for (int i = 0; i < n; i++) { Tex *t = find_tex(p[i]); if (t) t->prio = clamp(v[i]); } }
void API glTexParameterfv(u32 target, u32 e, const float *p) {
  RECP(glTexParameterfv, 3, 2, p, e == 0x1004 ? 16 : 4); Tex *t = bound(target); u32 v = (u32)*p; if (!t) { err(E_ENUM); return; }
  switch (e) { case 0x2800: t->mag = v; break; case 0x2801: t->min = v; break; case 0x2802: t->wrap_s = v; break; case 0x2803: t->wrap_t = v; break; case 0x1004: for (int i = 0; i < 4; i++) t->border[i] = clamp(p[i]); break; case 0x8066: t->prio = clamp(*p); break; default: err(E_ENUM); }
}
void API glTexParameterf(u32 t, u32 e, float v) { if (e == 0x1004) err(E_ENUM); else glTexParameterfv(t, e, &v); }
void API glTexParameteri(u32 t, u32 e, int v) { glTexParameterf(t, e, v); }
void API glTexParameteriv(u32 t, u32 e, const int *p) { int n = e == 0x1004 ? 4 : 1; FROM_I(n == 4) glTexParameterfv(t, e, f); }
void API glGetTexParameterfv(u32 target, u32 e, float *p) { Tex *t = bound(target); if (!t) { err(E_ENUM); return; } switch (e) { case 0x2800: *p = t->mag; break; case 0x2801: *p = t->min; break; case 0x2802: *p = t->wrap_s; break; case 0x2803: *p = t->wrap_t; break; case 0x1004: memcpy(p, t->border, 16); break; case 0x8066: *p = t->prio; break; case 0x8067: *p = 1; break; default: err(E_ENUM); } }
void API glGetTexParameteriv(u32 target, u32 e, int *p) { float f[4] = {0}; glGetTexParameterfv(target, e, f); int n = e == 0x1004 ? 4 : 1; GIVE_I(n == 4 || e == 0x8066) }
void OP image_done(u32 target, int lv, int inside, int w, int h, int border, const u32 *px) { Store s = C->c.unpack; C->c.unpack = (Store){.align = 4}; image(target, lv, inside, w, h, border, F_BGRA, T_UBYTE, (const u8 *)px); C->c.unpack = s; }
static int size_ok(int w, int h) { return w >= 0 && h >= 0 && w <= 2050 && h <= 2050; }
void API glTexImage2D(u32 target, int lv, int inside, int w, int h, int border, u32 f, u32 t, const void *p) {
  if (!C->rec || !size_ok(w, h)) { image(target, lv, inside, w, h, border, f, t, p); return; }
  u32 *d = p ? unpack(p, w, h, f, t) : NULL, a[7] = {target, lv, inside, w, h, border}; if (!record(image_done, 7, a, 6, d, 4 * w * h)) image(target, lv, inside, w, h, border, f, t, p); release(d); // 적을 때의 꼴로 미리 푼다
}
void API glTexImage1D(u32 target, int lv, int inside, int w, int border, u32 f, u32 t, const void *p) {
  if (!C->rec || !size_ok(w, 1)) { image(target, lv, inside, w, 1, border, f, t, p); return; }
  u32 *d = p ? unpack(p, w, 1, f, t) : NULL, a[7] = {target, lv, inside, w, 1, border}; if (!record(image_done, 7, a, 6, d, 4 * w)) image(target, lv, inside, w, 1, border, f, t, p); release(d);
}
void OP sub_done(u32 target, int lv, int x, int y, int w, int h, const u32 *px) { sub_image(target, lv, x, y, w, h, px); }
void API glTexSubImage2D(u32 target, int lv, int x, int y, int w, int h, u32 f, u32 t, const void *p) {
  if (!size_ok(w, h)) { err(E_VALUE); return; } if (!parts(f) || !bytes_of(t) && t != T_BITMAP) { err(E_ENUM); return; }
  u32 *d = unpack(p, w, h, f, t), a[7] = {target, lv, x, y, w, h}; if (!C->rec || !record(sub_done, 7, a, 6, d, 4 * w * h)) sub_image(target, lv, x, y, w, h, d); release(d);
}
void API glTexSubImage1D(u32 target, int lv, int x, int w, u32 f, u32 t, const void *p) { glTexSubImage2D(target, lv, x, 0, w, 1, f, t, p); }
void API glCopyTexImage2D(u32 target, int lv, u32 inside, int x, int y, int w, int h, int border) { REC(glCopyTexImage2D, 8); if (!size_ok(w, h)) { err(E_VALUE); return; } u32 *d = grab(x, y, w, h); image_done(target, lv, inside, w, h, border, d); release(d); }
void API glCopyTexImage1D(u32 target, int lv, u32 inside, int x, int y, int w, int border) { REC(glCopyTexImage1D, 7); if (!size_ok(w, 1)) { err(E_VALUE); return; } u32 *d = grab(x, y, w, 1); image_done(target, lv, inside, w, 1, border, d); release(d); }
void API glCopyTexSubImage2D(u32 target, int lv, int ox, int oy, int x, int y, int w, int h) { REC(glCopyTexSubImage2D, 8); if (!size_ok(w, h)) { err(E_VALUE); return; } u32 *d = grab(x, y, w, h); sub_image(target, lv, ox, oy, w, h, d); release(d); }
void API glCopyTexSubImage1D(u32 target, int lv, int ox, int x, int y, int w) { REC(glCopyTexSubImage1D, 6); if (!size_ok(w, 1)) { err(E_VALUE); return; } u32 *d = grab(x, y, w, 1); sub_image(target, lv, ox, 0, w, 1, d); release(d); }
void API glGetTexImage(u32 target, int lv, u32 f, u32 t, void *v) {
  Tex *x = bound(target); if (!x || !parts(f) || !bytes_of(t)) { err(E_ENUM); return; } if (lv < 0 || lv > 13) { err(E_VALUE); return; } Level *l = &x->lv[lv]; if (!l->px) return;
  const Store *s = &C->c.pack; int step = stride(s, l->w, f, t), size = (packed(t) ? 1 : parts(f)) * bytes_of(t); u8 *p = (u8 *)v + s->skip_rows * step + s->skip * size;
  for (int j = 0; j < l->h; j++) for (int i = 0; i < l->w; i++) { float c[4]; split(l->px[j * l->w + i], c); if (x->base == F_LUM || x->base == F_LUMA || x->base == F_INTENSITY) c[1] = c[2] = 0; if (x->base == F_INTENSITY) c[3] = 1; pack_pixel(p + j * step + i * size, f, t, c); }
}
void API glGetTexLevelParameteriv(u32 target, int lv, u32 e, int *p) {
  Tex *t = bound(target); if (!t) { if (target == 0x8063 || target == 0x8064) *p = 256; else err(E_ENUM); return; } if (lv < 0 || lv > 13) { err(E_VALUE); return; } Level *l = &t->lv[lv]; u32 b = l->px ? t->base : 0;
  switch (e) { case 0x1000: *p = l->w; break; case 0x1001: *p = l->h; break; case 0x1003: *p = l->px ? t->inside : 1; break; case 0x1005: *p = 0; break; case 0x805C: case 0x805D: case 0x805E: *p = b == F_RGB || b == F_RGBA ? 8 : 0; break; case 0x805F: *p = b == F_RGBA || b == F_ALPHA || b == F_LUMA ? 8 : 0; break; case 0x8060: *p = b == F_LUM || b == F_LUMA ? 8 : 0; break; case 0x8061: *p = b == F_INTENSITY ? 8 : 0; break; default: err(E_ENUM); }
}
void API glGetTexLevelParameterfv(u32 t, int l, u32 e, float *p) { int v = 0; glGetTexLevelParameteriv(t, l, e, &v); *p = v; }

// ---- 화면에 바로 붙이기 ----
void OP draw_done(int w, int h, const u32 *px) { if (C->render == 0x1C02) { if (C->s.cur.ras.ok) hit_z(C->s.cur.ras.win[2]); return; } if (!C->render) stamp(w, h, px, NULL, 0, 0, C->s.pix.zoom[0], C->s.pix.zoom[1], C->s.cur.ras.col); }
void API glDrawPixels(int w, int h, u32 f, u32 t, const void *p) {
  if (w < 0 || h < 0) { err(E_VALUE); return; } if (!parts(f) || t != T_BITMAP && !bytes_of(t)) { err(E_ENUM); return; } if (!w || !h) return;
  if (f == F_DEPTH || f == F_STENCIL) {
    if (!C->s.cur.ras.ok) return; const Store *s = &C->c.unpack; int step = stride(s, w, f, t), b = bytes_of(t); const u8 *q = (const u8 *)p + s->skip_rows * step + s->skip * b; float *z = alloc(4 * w * h);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { const u8 *o = q + j * step + i * b; z[j * w + i] = f == F_DEPTH ? one_part(o, t, s->swap) * C->s.pix.dscale + C->s.pix.dbias : t == T_FLOAT ? *(float *)o : b == 1 ? *o : b == 2 ? *(u16 *)o : *(u32 *)o; }
    blit_depth(C->s.cur.ras.win[0], C->s.cur.ras.win[1], w, h, z, f); release(z); return;
  }
  u32 *d = unpack(p, w, h, f, t), a[3] = {w, h}; if (!C->rec || !record(draw_done, 3, a, 2, d, 4 * w * h)) draw_done(w, h, d); release(d);
}
void API glCopyPixels(int x, int y, int w, int h, u32 t) { REC(glCopyPixels, 5); if (w <= 0 || h <= 0 || t != 0x1800) return; u32 *d = grab(x, y, w, h); draw_done(w, h, d); release(d); }
void API glReadPixels(int x, int y, int w, int h, u32 f, u32 t, void *p) { read_pixels(x, y, w, h, f, t, p); }
void OP bitmap_done(int w, int h, float ox, float oy, float mx, float my, const u8 *bits) {
  if (!C->s.cur.ras.ok) return; if (w && h && bits && !C->render) stamp(w, h, NULL, bits, -ox, -oy, 1, 1, C->s.cur.ras.col); if (C->render == 0x1C02) hit_z(C->s.cur.ras.win[2]);
  C->s.cur.ras.win[0] += mx; C->s.cur.ras.win[1] += my;
}
void API glBitmap(int w, int h, float ox, float oy, float mx, float my, const u8 *p) {
  if (w < 0 || h < 0) { err(E_VALUE); return; } int n = (w + 7) / 8 * h; u8 *b = NULL; if (n && p) b = alloc(n + 4), unbits(b, p, w, h);
  u32 a[7]; memcpy(a, ARGS, 24); if (!C->rec || !record(bitmap_done, 7, a, 6, b, n)) bitmap_done(w, h, ox, oy, mx, my, b); release(b);
}
static void show(int);
void API glClear(u32 m) {
  REC(glClear, 1); if (m & ~0x4700) { err(E_VALUE); return; } size_check(); Job j; if (C->render) return; State *s = &C->s; u32 d = s->col.draw; if (!d) s->col.draw = 1; int ok = job(&j); s->col.draw = d; if (!ok) return;
  if (d && m & 0x4000) j.flags = 1, j.pattern = bgra(s->col.clear); else j.flags = 0;
  if (m & 0x100 && s->depth.write) j.flags |= 2, j.factor = (u32)(s->depth.clear * 16777215.0 + 0.5) << 8;
  if (m & 0x400) j.flags |= 4, j.factor |= s->sten.clear, j.swrite = s->sten.write; j.kind = 3; if (j.flags) ZhGl(&j);
}
void API glAccum(u32 op, float v) { err(E_OP); } // 쌓아 두는 그림판은 고를 수 있는 꼴에 없다

// ---- 곡선과 곡면 ----
static const u8 MAPN[9] = {4, 1, 3, 1, 2, 3, 4, 3, 4};
static void map_set(Map *m, int n, float u1, float u2, int ou, float v1, float v2, int ov, const float *p) { release(m->p); *m = (Map){ou, ov, u1, u2, v1, v2, alloc(4 * n * ou * ov)}; memcpy(m->p, p, 4 * n * ou * ov); }
void OP map1(u32 t, float a, float b, int o, const float *p) { map_set(&C->m1[t - 0xD90], MAPN[t - 0xD90], a, b, o, 0, 1, 1, p); }
void OP map2(u32 t, float a, float b, int o, float c, float d, int q, const float *p) { map_set(&C->m2[t - 0xDB0], MAPN[t - 0xDB0], a, b, o, c, d, q, p); }
#define MAPS(k, T) \
void API glMap1##k(u32 t, T a, T b, int st, int o, const T *p) { \
  if (t - 0xD90 > 8) { err(E_ENUM); return; } int n = MAPN[t - 0xD90]; if (a == b || o < 1 || o > 30 || st < n) { err(E_VALUE); return; } float f[120]; for (int i = 0; i < o; i++) for (int c = 0; c < n; c++) f[i * n + c] = p[i * st + c]; \
  u32 r[5] = {t}; float x = a, y = b; memcpy(r + 1, &x, 4); memcpy(r + 2, &y, 4); r[3] = o; if (!C->rec || !record(map1, 5, r, 4, f, 4 * n * o)) map1(t, a, b, o, f); } \
void API glMap2##k(u32 t, T a, T b, int us, int uo, T c, T d, int vs, int vo, const T *p) { \
  if (t - 0xDB0 > 8) { err(E_ENUM); return; } int n = MAPN[t - 0xDB0]; if (a == b || c == d || uo < 1 || uo > 30 || vo < 1 || vo > 30 || us < n || vs < n) { err(E_VALUE); return; } \
  float *f = alloc(4 * n * uo * vo), x[4] = {a, b, c, d}; for (int i = 0; i < uo; i++) for (int j = 0; j < vo; j++) for (int e = 0; e < n; e++) f[(i * vo + j) * n + e] = p[i * us + j * vs + e]; \
  u32 r[8] = {t}; memcpy(r + 1, x, 8); r[3] = uo; memcpy(r + 4, x + 2, 8); r[6] = vo; if (!C->rec || !record(map2, 8, r, 7, f, 4 * n * uo * vo)) map2(t, a, b, uo, c, d, vo, f); release(f); }
MAPS(f, float) MAPS(d, double)
static void bend(const float *p, int n, int o, int st, float t, float *v, float *d) { // 드 카스텔조: 이웃을 거듭 섞는다. d는 기울기
  float w[30][4]; for (int i = 0; i < o; i++) memcpy(w[i], p + i * st, 4 * n);
  if (d) memset(d, 0, 16); for (int k = o - 1; k > 0; k--) { if (k == 1 && d) for (int c = 0; c < n; c++) d[c] = (w[1][c] - w[0][c]) * (o - 1); for (int i = 0; i < k; i++) for (int c = 0; c < n; c++) w[i][c] += (w[i + 1][c] - w[i][c]) * t; }
  memcpy(v, w[0], 4 * n);
}
static void surface(const Map *m, int n, float u, float v, float *o, float *du, float *dv) {
  float a[30][4], b[30][4]; u = (u - m->u1) / (m->u2 - m->u1); v = (v - m->v1) / (m->v2 - m->v1);
  for (int i = 0; i < m->order_u; i++) bend(m->p + i * m->order_v * n, n, m->order_v, n, v, a[i], dv ? b[i] : NULL);
  bend(a[0], n, m->order_u, 4, u, o, du); if (dv) bend(b[0], n, m->order_u, 4, u, dv, NULL);
}
static void curve(int two, float u, float v) {
  float o[4]; State keep_s; memcpy(&keep_s.cur, &C->s.cur, sizeof keep_s.cur); u8 *on = C->s.on + (two ? S_M2C : S_M1C); Map *m = two ? C->m2 : C->m1;
  #define AT(i) (on[i] && m[i].p && (two ? (surface(&m[i], MAPN[i], u, v, o, NULL, NULL), 1) : (bend(m[i].p, MAPN[i], m[i].order_u, MAPN[i], (u - m[i].u1) / (m[i].u2 - m[i].u1), o, NULL), 1)))
  if (AT(0)) memcpy(C->s.cur.col, o, 16); if (AT(2)) memcpy(C->s.cur.nor, o, 12);
  for (int i = 6; i >= 3; i--) if (AT(i)) { set4(C->s.cur.tex, o[0], i > 3 ? o[1] : 0, i > 4 ? o[2] : 0, i > 5 ? o[3] : 1); break; }
  int i = on[8] && m[8].p ? 8 : on[7] && m[7].p ? 7 : -1;
  if (i > 0) {
    if (two && ON(AUTO_NORMAL)) { float a[4], b[4]; surface(&m[i], MAPN[i], u, v, o, a, b); float *n = C->s.cur.nor; if (i == 8) for (int k = 0; k < 3; k++) a[k] = a[k] * o[3] - a[3] * o[k], b[k] = b[k] * o[3] - b[3] * o[k]; n[0] = a[1] * b[2] - a[2] * b[1]; n[1] = a[2] * b[0] - a[0] * b[2]; n[2] = a[0] * b[1] - a[1] * b[0]; unit(n); }
    else AT(i); vertex(o[0], o[1], o[2], i == 8 ? o[3] : 1);
  }
  memcpy(&C->s.cur, &keep_s.cur, sizeof keep_s.cur);
}
void API glEvalCoord1f(float u) { REC(glEvalCoord1f, 1); curve(0, u, 0); }
void API glEvalCoord2f(float u, float v) { REC(glEvalCoord2f, 2); curve(1, u, v); }
void API glEvalCoord1d(double u) { glEvalCoord1f(u); }
void API glEvalCoord2d(double u, double v) { glEvalCoord2f(u, v); }
void API glEvalCoord1fv(const float *p) { glEvalCoord1f(*p); }
void API glEvalCoord2fv(const float *p) { glEvalCoord2f(p[0], p[1]); }
void API glEvalCoord1dv(const double *p) { glEvalCoord1f(*p); }
void API glEvalCoord2dv(const double *p) { glEvalCoord2f(p[0], p[1]); }
void API glMapGrid1f(int n, float a, float b) { REC(glMapGrid1f, 3); if (n < 1) { err(E_VALUE); return; } C->s.eval.n1 = n; C->s.eval.g1[0] = a; C->s.eval.g1[1] = b; }
void API glMapGrid2f(int un, float a, float b, int vn, float c, float d) { REC(glMapGrid2f, 6); if (un < 1 || vn < 1) { err(E_VALUE); return; } C->s.eval.un = un; C->s.eval.u1 = a; C->s.eval.u2 = b; C->s.eval.vn = vn; C->s.eval.v1 = c; C->s.eval.v2 = d; }
void API glMapGrid1d(int n, double a, double b) { glMapGrid1f(n, a, b); }
void API glMapGrid2d(int un, double a, double b, int vn, double c, double d) { glMapGrid2f(un, a, b, vn, c, d); }
static float grid(int i, int n, float a, float b) { return i == n ? b : a + i * (b - a) / n; }
#define GU(i) grid(i, C->s.eval.un, C->s.eval.u1, C->s.eval.u2)
#define GV(j) grid(j, C->s.eval.vn, C->s.eval.v1, C->s.eval.v2)
void API glEvalPoint1(int i) { REC(glEvalPoint1, 1); curve(0, grid(i, C->s.eval.n1, C->s.eval.g1[0], C->s.eval.g1[1]), 0); }
void API glEvalPoint2(int i, int j) { REC(glEvalPoint2, 2); curve(1, GU(i), GV(j)); }
void API glEvalMesh1(u32 m, int a, int b) { REC(glEvalMesh1, 3); if (m != 0x1B00 && m != 0x1B01) { err(E_ENUM); return; } C->prim = m == 0x1B00 ? POINTS : LINE_STRIP; C->n = 0; for (int i = a; i <= b; i++) curve(0, grid(i, C->s.eval.n1, C->s.eval.g1[0], C->s.eval.g1[1]), 0); finish_prim(); }
void API glEvalMesh2(u32 m, int a, int b, int c, int d) {
  REC(glEvalMesh2, 5); if (m == 0x1B02) { for (int j = c; j < d; j++) { C->prim = QUAD_STRIP; C->n = 0; for (int i = a; i <= b; i++) curve(1, GU(i), GV(j)), curve(1, GU(i), GV(j + 1)); finish_prim(); } return; }
  if (m == 0x1B00) { C->prim = POINTS; C->n = 0; for (int j = c; j <= d; j++) for (int i = a; i <= b; i++) curve(1, GU(i), GV(j)); finish_prim(); return; } if (m != 0x1B01) { err(E_ENUM); return; }
  for (int j = c; j <= d; j++) { C->prim = LINE_STRIP; C->n = 0; for (int i = a; i <= b; i++) curve(1, GU(i), GV(j)); finish_prim(); } for (int i = a; i <= b; i++) { C->prim = LINE_STRIP; C->n = 0; for (int j = c; j <= d; j++) curve(1, GU(i), GV(j)); finish_prim(); }
}
#define GET_MAP(name, T, R) void API name(u32 t, u32 q, T *p) { int two = t >= 0xDB0; u32 i = t - (two ? 0xDB0 : 0xD90); if (i > 8) { err(E_ENUM); return; } Map *m = two ? &C->m2[i] : &C->m1[i]; if (q == 0xA00) for (int k = 0; m->p && k < MAPN[i] * m->order_u * m->order_v; k++) p[k] = R(m->p[k]); else if (q == 0xA01) { p[0] = m->order_u; if (two) p[1] = m->order_v; } else if (q == 0xA02) { p[0] = R(m->u1); p[1] = R(m->u2); if (two) p[2] = R(m->v1), p[3] = R(m->v2); } else err(E_ENUM); }
GET_MAP(glGetMapfv, float, ) GET_MAP(glGetMapdv, double, ) GET_MAP(glGetMapiv, int, whole)

// ---- 마우스가 가리키는 것 고르기, 좌표만 돌려받기 ----
static void sel_put(u32 v) { if (C->sel_at < C->sel_n) C->sel[C->sel_at] = v; C->sel_at++; }
static u32 z32(float z) { return z >= 1 ? ~0u : (u32)(clamp(z) * 4294967295.0); }
static void hit_out(void) { if (!C->hit) return; C->hit = 0; sel_put(C->name_n); sel_put(z32(C->zmin)); sel_put(z32(C->zmax)); for (int i = 0; i < C->name_n; i++) sel_put(C->names[i]); C->hits++; C->zmin = 1; C->zmax = 0; }
void API glSelectBuffer(int n, u32 *p) { C->sel = p; C->sel_n = n; C->sel_at = 0; }
void API glFeedbackBuffer(int n, u32 t, float *p) { C->fb = p; C->fb_n = n; C->fb_type = t; C->fb_at = 0; }
int API glRenderMode(u32 m) {
  int r = 0; if (m < 0x1C00 || m > 0x1C02) { err(E_ENUM); return 0; } if (C->render == 0x1C02) { hit_out(); r = C->sel_at > C->sel_n ? -1 : C->hits; } if (C->render == 0x1C01) r = C->fb_at > C->fb_n ? -1 : C->fb_at;
  if (m == 0x1C02 && !C->sel || m == 0x1C01 && !C->fb) { err(E_OP); return r; } C->render = m == 0x1C00 ? 0 : m; C->sel_at = C->fb_at = C->hits = C->hit = C->name_n = 0; C->zmin = 1; C->zmax = 0; return r;
}
void API glInitNames(void) { REC(glInitNames, 0); if (C->render != 0x1C02) return; hit_out(); C->name_n = 0; }
void API glLoadName(u32 n) { REC(glLoadName, 1); if (C->render != 0x1C02) return; if (!C->name_n) { err(E_OP); return; } hit_out(); C->names[C->name_n - 1] = n; }
void API glPushName(u32 n) { REC(glPushName, 1); if (C->render != 0x1C02) return; if (C->name_n >= 64) { err(E_OVER); return; } hit_out(); C->names[C->name_n++] = n; }
void API glPopName(void) { REC(glPopName, 0); if (C->render != 0x1C02) return; if (!C->name_n) { err(E_UNDER); return; } hit_out(); C->name_n--; }

// ---- 물어보기 ----
u32 API glGetError(void) { if (C->prim != OUTSIDE) return 0; u32 e = C->err; C->err = 0; return e; }
const char *API glGetString(u32 e) { if (!C->magic) return NULL; switch (e) { case 0x1F00: return "Microsoft Corporation"; case 0x1F01: return "GDI Generic"; case 0x1F02: return "1.1.0"; case 0x1F03: return "GL_WIN_swap_hint GL_EXT_bgra GL_EXT_paletted_texture GL_EXT_blend_minmax GL_EXT_blend_subtract GL_EXT_blend_func_separate GL_EXT_blend_equation_separate GL_ARB_texture_non_power_of_two GL_ARB_multitexture"; } err(E_ENUM); return NULL; }
/** 값 하나를 double들로. 돌려주는 것은 개수, 색처럼 정수로 바꿀 때 늘려야 하는 값이면 256을 더한다 */
static int get(u32 e, double *v) {
  State *s = &C->s; int i = sw(e);
  #define N1(x) { v[0] = (x); return 1; }
  #define NN(n, p, f) { for (int k = 0; k < n; k++) v[k] = (p)[k]; return n | f; }
  #define N2(a, b) { v[0] = a; v[1] = b; return 2; }
  if (e >= 0x8074 && e <= 0x8079) N1(glIsEnabled(e)) if (i >= 0) N1(s->on[i])
  if (e >= 0xD00 && e <= 0xD05) N1(((int *)&C->c.pack)[e - 0xD00]) if (e >= 0xCF0 && e <= 0xCF5) N1(((int *)&C->c.unpack)[e - 0xCF0]) if (e >= 0xC50 && e <= 0xC54) N1(s->hint[e - 0xC50]) if (e >= 0xD14 && e <= 0xD1B) N1(e & 1 ? s->pix.bias[(e - 0xD14) / 2] : s->pix.scale[(e - 0xD14) / 2]) if (e >= 0xCB0 && e <= 0xCB9) N1(C->pmap_n[e - 0xCB0])
  switch (e) {
    case 0xB00: NN(4, s->cur.col, 256) case 0xB01: N1(s->cur.index) case 0xB02: NN(3, s->cur.nor, 256) case 0xB03: NN(4, s->cur.tex, 0) case 0xB04: NN(4, s->cur.ras.col, 256) case 0xB06: NN(4, s->cur.ras.tex, 0) case 0xB07: NN(4, s->cur.ras.win, 0) case 0xB08: N1(s->cur.ras.ok) case 0xB09: N1(s->cur.ras.dist)
    case 0xB11: N1(s->point.size) case 0xB12: N2(1, 64) case 0xB13: N1(1) case 0xB21: N1(s->line.width) case 0xB22: N2(1, 64) case 0xB23: N1(1) case 0xB25: N1(s->line.pattern) case 0xB26: N1(s->line.factor)
    case 0xB30: N1(C->rec ? C->rec_mode : 0) case 0xB31: N1(64) case 0xB32: N1(s->list_base) case 0xB33: N1(C->rec ? C->rec->name : 0)
    case 0xB40: N2(s->poly.front, s->poly.back) case 0xB43: N1(s->cur.edge) case 0xB45: N1(s->poly.cull) case 0xB46: N1(s->poly.face)
    case 0xB51: N1(s->light.viewer) case 0xB52: N1(s->light.two) case 0xB53: NN(4, s->light.amb, 256) case 0xB54: N1(s->light.shade) case 0xB55: N1(s->light.cm_face) case 0xB56: N1(s->light.cm_mode)
    case 0xB61: N1(s->fog.index) case 0xB62: N1(s->fog.density) case 0xB63: N1(s->fog.start) case 0xB64: N1(s->fog.end) case 0xB65: N1(s->fog.mode) case 0xB66: NN(4, s->fog.col, 256)
    case 0xB70: v[0] = s->view.near; v[1] = s->view.far; return 2 | 256; case 0xB72: N1(s->depth.write) case 0xB73: v[0] = s->depth.clear; return 1 | 256; case 0xB74: N1(s->depth.func)
    case 0xB91: N1(s->sten.clear) case 0xB92: N1(s->sten.func) case 0xB93: N1(s->sten.mask) case 0xB94: N1(s->sten.fail) case 0xB95: N1(s->sten.zfail) case 0xB96: N1(s->sten.pass) case 0xB97: N1(s->sten.ref) case 0xB98: N1(s->sten.write)
    case 0xBA0: N1(s->xf.mode) case 0xBA2: { int r[4] = {s->view.x, s->view.y, s->view.w, s->view.h}; NN(4, r, 0) } case 0xBA3: N1(C->mvi + 1) case 0xBA4: N1(C->pji + 1) case 0xBA5: N1(C->txi + 1) case 0xBA6: NN(16, C->mv[C->mvi], 0) case 0xBA7: NN(16, C->pj[C->pji], 0) case 0xBA8: NN(16, C->tx[C->txi], 0)
    case 0xBB0: N1(C->depth) case 0xBB1: N1(C->cdepth) case 0xBC1: N1(s->col.afunc) case 0xBC2: v[0] = s->col.aref; return 1 | 256; case 0x8009: N1(EQUATION[s->col.eq]) case 0x883D: N1(EQUATION[s->col.eq_a]) case 0x80C9: N1(s->col.src) case 0x80C8: N1(s->col.dst) case 0x80CB: N1(s->col.src_a) case 0x80CA: N1(s->col.dst_a) case 0xBE0: N1(s->col.dst) case 0xBE1: N1(s->col.src) case 0xBF0: N1(s->col.logic) case 0xC00: N1(0) case 0xC01: N1(s->col.draw) case 0xC02: N1(s->pix.read)
    case 0xC10: { int r[4] = {s->sci.x, s->sci.y, s->sci.w, s->sci.h}; NN(4, r, 0) } case 0xC20: N1(0) case 0xC21: N1(~0u) case 0xC22: NN(4, s->col.clear, 256) case 0xC23: NN(4, s->col.mask, 0) case 0xC30: N1(0) case 0xC31: N1(1) case 0xC32: N1(C->to ? C->to->fmt <= 4 : 1) case 0xC33: N1(0) case 0xC40: N1(C->render ? C->render : 0x1C00)
    case 0xD10: N1(s->pix.map_color) case 0xD11: N1(0) case 0xD12: N1(s->pix.shift) case 0xD13: N1(s->pix.offset) case 0xD16: N1(s->pix.zoom[0]) case 0xD17: N1(s->pix.zoom[1]) case 0xD1E: N1(s->pix.dscale) case 0xD1F: N1(s->pix.dbias)
    case 0xD30: N1(30) case 0xD31: N1(8) case 0xD32: N1(6) case 0xD33: N1(1024) case 0x84E0: case 0x84E1: N1(0x84C0) case 0x84E2: N1(1) case 0xD34: N1(256) case 0xD35: N1(16) case 0xD36: N1(32) case 0xD37: N1(64) case 0xD38: case 0xD39: N1(8) case 0xD3A: N2(2048, 2048) case 0xD3B: N1(16) case 0xD50: N1(4) case 0xD51: N1(0) case 0xD52: case 0xD53: case 0xD54: N1(8) case 0xD55: N1(C->to && C->to->fmt & 1 ? 0 : 8) case 0xD56: N1(24) case 0xD57: N1(8) case 0xD58: case 0xD59: case 0xD5A: case 0xD5B: N1(0)
    case 0xD70: N1(C->name_n) case 0xDD0: N2(s->eval.g1[0], s->eval.g1[1]) case 0xDD1: N1(s->eval.n1) case 0xDD2: v[2] = s->eval.v1; v[3] = s->eval.v2; v[0] = s->eval.u1; v[1] = s->eval.u2; return 4; case 0xDD3: N2(s->eval.un, s->eval.vn) case 0xDF1: N1(C->fb_n) case 0xDF2: N1(C->fb_type) case 0xDF4: N1(C->sel_n)
    case 0x2A00: N1(s->poly.units) case 0x8038: N1(s->poly.factor) case 0x8068: case 0x8069: { Tex *t = s->tex.bound[e - 0x8068]; N1(t ? t->name : 0) }
    case 0x807A: case 0x8081: case 0x8088: N1(C->c.a[e == 0x807A ? 0 : e == 0x8081 ? 2 : 4].size) case 0x807B: N1(C->c.a[0].type) case 0x807C: N1(C->c.a[0].step) case 0x807E: N1(C->c.a[1].type) case 0x807F: N1(C->c.a[1].step) case 0x8082: N1(C->c.a[2].type) case 0x8083: N1(C->c.a[2].step) case 0x8089: N1(C->c.a[4].type) case 0x808A: N1(C->c.a[4].step)
  }
  err(E_ENUM); return 0;
}
void API glGetFloatv(u32 e, float *p) { double v[16]; int n = get(e, v) & 255; for (int i = 0; i < n; i++) p[i] = v[i]; }
void API glGetDoublev(u32 e, double *p) { double v[16]; int n = get(e, v) & 255; for (int i = 0; i < n; i++) p[i] = v[i]; }
void API glGetIntegerv(u32 e, int *p) { double v[16]; int n = get(e, v), c = n & 256; n &= 255; for (int i = 0; i < n; i++) p[i] = c ? color_i(v[i]) : v[i] > 2147483647.0 ? (int)(u32)v[i] : (int)(v[i] < 0 ? v[i] - 0.5 : v[i] + 0.5); }
void API glGetBooleanv(u32 e, u8 *p) { double v[16]; int n = get(e, v) & 255; for (int i = 0; i < n; i++) p[i] = v[i] != 0; }
void API glFlush(void) { flush_spots(); show(0); }
void API glFinish(void) { flush_spots(); show(0); }
void API glDebugEntry(u32 a, u32 b) {}
