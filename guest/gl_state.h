// 상태 바꾸기: 켜고 끄기, 행렬, 빛, 재질, 안개, 견주기, 보관했다 되돌리기
#pragma once
static int sw(u32 e) { if (e >= 0x4000 && e < 0x4008) return S_L0 + e - 0x4000; for (int i = 0; i < SWITCH_N; i++) if (SW[i].name == e) return i; return -1; }
static void flip(u32 e, int v) {
  int i = sw(e); if (i < 0) { err(E_ENUM); return; }
  if (i == S_COLOR_MATERIAL && !v && C->s.on[i]) follow(&C->s.light.m[0], 0, C->s.cur.col), follow(&C->s.light.m[1], 1, C->s.cur.col);
  C->s.on[i] = v;
}
void API glEnable(u32 e) { REC(glEnable, 1); flip(e, 1); }
void API glDisable(u32 e) { REC(glDisable, 1); flip(e, 0); }
u8 API glIsEnabled(u32 e) { if (e >= 0x8074 && e <= 0x8079) { static const u8 at[] = {0, 1, 2, 3, 4, 5}; return C->c.a[at[e - 0x8074]].on; } int i = sw(e); if (i < 0) { err(E_ENUM); return 0; } return C->s.on[i]; }

// ---- 행렬 ----
void API glMatrixMode(u32 m) { REC(glMatrixMode, 1); if (m < 0x1700 || m > 0x1702) { err(E_ENUM); return; } C->s.xf.mode = m; }
void API glLoadIdentity(void) { REC(glLoadIdentity, 0); unity(*top()); C->dirty = 1; }
void API glLoadMatrixf(const float *m) { RECP(glLoadMatrixf, 1, 0, m, 64); memcpy(*top(), m, 64); C->dirty = 1; }
void API glMultMatrixf(const float *m) { RECP(glMultMatrixf, 1, 0, m, 64); M4 *t = top(); mul(*t, *t, m); C->dirty = 1; }
void API glLoadMatrixd(const double *m) { M4 f; for (int i = 0; i < 16; i++) f[i] = m[i]; glLoadMatrixf(f); }
void API glMultMatrixd(const double *m) { M4 f; for (int i = 0; i < 16; i++) f[i] = m[i]; glMultMatrixf(f); }
void API glPushMatrix(void) {
  REC(glPushMatrix, 0); int *i = C->s.xf.mode == 0x1700 ? &C->mvi : C->s.xf.mode == 0x1701 ? &C->pji : &C->txi;
  if (*i + 1 >= (C->s.xf.mode == 0x1700 ? 32 : 8)) { err(E_OVER); return; } M4 *t = top(); memcpy(t + 1, t, sizeof(M4)); ++*i;
}
void API glPopMatrix(void) { REC(glPopMatrix, 0); int *i = C->s.xf.mode == 0x1700 ? &C->mvi : C->s.xf.mode == 0x1701 ? &C->pji : &C->txi; if (!*i) { err(E_UNDER); return; } --*i; C->dirty = 1; }
void API glTranslatef(float x, float y, float z) { M4 m; unity(m); m[12] = x; m[13] = y; m[14] = z; glMultMatrixf(m); }
void API glScalef(float x, float y, float z) { M4 m; unity(m); m[0] = x; m[5] = y; m[10] = z; glMultMatrixf(m); }
void API glRotatef(float a, float x, float y, float z) {
  float v[3] = {x, y, z}; if (dot3(v, v) == 0) return; unit(v); x = v[0]; y = v[1]; z = v[2]; a *= 0.017453292519943295f; float c = cosf_(a), s = sinf_(a), k = 1 - c;
  M4 m = {x * x * k + c, y * x * k + z * s, x * z * k - y * s, 0, x * y * k - z * s, y * y * k + c, y * z * k + x * s, 0, x * z * k + y * s, y * z * k - x * s, z * z * k + c, 0, 0, 0, 0, 1}; glMultMatrixf(m);
}
void API glTranslated(double x, double y, double z) { glTranslatef(x, y, z); }
void API glScaled(double x, double y, double z) { glScalef(x, y, z); }
void API glRotated(double a, double x, double y, double z) { glRotatef(a, x, y, z); }
void API glOrtho(double l, double r, double b, double t, double n, double f) { if (l == r || b == t || n == f) { err(E_VALUE); return; } M4 m = {2 / (r - l), 0, 0, 0, 0, 2 / (t - b), 0, 0, 0, 0, -2 / (f - n), 0, -(r + l) / (r - l), -(t + b) / (t - b), -(f + n) / (f - n), 1}; glMultMatrixf(m); }
void API glFrustum(double l, double r, double b, double t, double n, double f) { if (l == r || b == t || n == f || n <= 0 || f <= 0) { err(E_VALUE); return; } M4 m = {2 * n / (r - l), 0, 0, 0, 0, 2 * n / (t - b), 0, 0, (r + l) / (r - l), (t + b) / (t - b), -(f + n) / (f - n), -1, 0, 0, -2 * f * n / (f - n), 0}; glMultMatrixf(m); }
static void size_check(void);
void API glViewport(int x, int y, int w, int h) { REC(glViewport, 4); size_check(); if (w < 0 || h < 0) { err(E_VALUE); return; } C->s.view.x = x; C->s.view.y = y; C->s.view.w = w; C->s.view.h = h; }
void OP depth_range(float n, float f) { C->s.view.near = clamp(n); C->s.view.far = clamp(f); }
void API glDepthRange(double n, double f) { float a[2] = {n, f}; if (C->rec && record(depth_range, 2, (u32 *)a, -1, NULL, 0)) return; depth_range(n, f); }
static void plane(float *d, const float *e) { M4 inv; if (!invert(inv, C->mv[C->mvi])) unity(inv); for (int i = 0; i < 4; i++) d[i] = e[0] * inv[i * 4] + e[1] * inv[i * 4 + 1] + e[2] * inv[i * 4 + 2] + e[3] * inv[i * 4 + 3]; }
void OP clip_plane(u32 p, const float *e) { RECP(clip_plane, 2, 1, e, 16); p -= 0x3000; if (p > 5) { err(E_ENUM); return; } plane(C->s.xf.plane[p], e); }
void API glClipPlane(u32 p, const double *e) { float f[4]; for (int i = 0; i < 4; i++) f[i] = e[i]; clip_plane(p, f); }
void API glGetClipPlane(u32 p, double *e) { p -= 0x3000; if (p < 6) for (int i = 0; i < 4; i++) e[i] = C->s.xf.plane[p][i]; else err(E_ENUM); }

// ---- 하나만 바꾸는 것 ----
#define ONE(name, n, args, body) void API name args { REC(name, n); body; }
ONE(glAlphaFunc, 2, (u32 f, float r), if (f - 0x200 > 7) err(E_ENUM); else { C->s.col.afunc = f; C->s.col.aref = clamp(r); })
static int factor_ok(u32 f, int src) { return f < 2 || f >= 0x300 && f <= 0x307 || src && f == 0x308 || f >= 0x8001 && f <= 0x8004; }
static void blend(u32 s, u32 d, u32 sa, u32 da) { if (!factor_ok(s, 1) || !factor_ok(d, 0) || !factor_ok(sa, 1) || !factor_ok(da, 0)) err(E_ENUM); else { C->s.col.src = s; C->s.col.dst = d; C->s.col.src_a = sa; C->s.col.dst_a = da; } }
ONE(glBlendFunc, 2, (u32 s, u32 d), blend(s, d, s, d))
// 1.1 뒤에 나온 섞기 방식. 이름으로 물어봐야(wglGetProcAddress) 얻을 수 있다. 더하기, 작은 것, 큰 것, 빼기, 거꾸로 빼기
static int equation(u32 e) { return e == 0x8006 ? 0 : e == 0x8007 ? 1 : e == 0x8008 ? 2 : e == 0x800A ? 3 : e == 0x800B ? 4 : -1; }
static const u16 EQUATION[] = {0x8006, 0x8007, 0x8008, 0x800A, 0x800B};
ONE(glBlendFuncSeparate, 4, (u32 s, u32 d, u32 sa, u32 da), blend(s, d, sa, da))
ONE(glBlendEquationSeparate, 2, (u32 e, u32 a), if (equation(e) < 0 || equation(a) < 0) err(E_ENUM); else { C->s.col.eq = equation(e); C->s.col.eq_a = equation(a); })
ONE(glBlendEquation, 1, (u32 e), if (equation(e) < 0) err(E_ENUM); else C->s.col.eq = C->s.col.eq_a = equation(e))
ONE(glClearColor, 4, (float r, float g, float b, float a), set4(C->s.col.clear, clamp(r), clamp(g), clamp(b), clamp(a)))
ONE(glClearIndex, 1, (float i), )
ONE(glClearStencil, 1, (int s), C->s.sten.clear = s & 255)
ONE(glClearAccum, 4, (float r, float g, float b, float a), )
ONE(glColorMask, 4, (u8 r, u8 g, u8 b, u8 a), C->s.col.mask[0] = r; C->s.col.mask[1] = g; C->s.col.mask[2] = b; C->s.col.mask[3] = a)
ONE(glIndexMask, 1, (u32 m), )
ONE(glCullFace, 1, (u32 f), if (f != FRONT && f != BACK && f != BOTH) err(E_ENUM); else C->s.poly.cull = f)
ONE(glFrontFace, 1, (u32 f), if (f != 0x900 && f != 0x901) err(E_ENUM); else C->s.poly.face = f)
ONE(glDepthFunc, 1, (u32 f), if (f - 0x200 > 7) err(E_ENUM); else C->s.depth.func = f)
ONE(glDepthMask, 1, (u8 w), C->s.depth.write = w)
void OP clear_depth(float d) { C->s.depth.clear = clamp(d); }
void API glClearDepth(double d) { float f = d; if (C->rec && record(clear_depth, 1, (u32 *)&f, -1, NULL, 0)) return; clear_depth(f); }
ONE(glStencilFunc, 3, (u32 f, int r, u32 m), if (f - 0x200 > 7) err(E_ENUM); else { C->s.sten.func = f; C->s.sten.ref = r < 0 ? 0 : r > 255 ? 255 : r; C->s.sten.mask = m; })
ONE(glStencilMask, 1, (u32 m), C->s.sten.write = m)
ONE(glStencilOp, 3, (u32 a, u32 b, u32 c), C->s.sten.fail = a; C->s.sten.zfail = b; C->s.sten.pass = c)
ONE(glHint, 2, (u32 t, u32 m), if (t - 0xC50 > 4) err(E_ENUM); else C->s.hint[t - 0xC50] = m)
ONE(glLogicOp, 1, (u32 o), if (o - 0x1500 > 15) err(E_ENUM); else C->s.col.logic = o)
ONE(glLineWidth, 1, (float w), if (w <= 0) err(E_VALUE); else C->s.line.width = w)
ONE(glLineStipple, 2, (int f, u32 p), C->s.line.factor = f < 1 ? 1 : f > 256 ? 256 : f; C->s.line.pattern = p & 0xffff)
ONE(glPointSize, 1, (float s), if (s <= 0) err(E_VALUE); else C->s.point.size = s)
ONE(glPolygonMode, 2, (u32 f, u32 m), if (m < 0x1B00 || m > 0x1B02) err(E_ENUM); else { if (f != BACK) C->s.poly.front = m; if (f != FRONT) C->s.poly.back = m; })
ONE(glPolygonOffset, 2, (float f, float u), C->s.poly.factor = f; C->s.poly.units = u)
ONE(glScissor, 4, (int x, int y, int w, int h), if (w < 0 || h < 0) err(E_VALUE); else { C->s.sci.x = x; C->s.sci.y = y; C->s.sci.w = w; C->s.sci.h = h; })
ONE(glShadeModel, 1, (u32 m), if (m != 0x1D00 && m != 0x1D01) err(E_ENUM); else C->s.light.shade = m)
ONE(glDrawBuffer, 1, (u32 b), C->s.col.draw = b)
ONE(glReadBuffer, 1, (u32 b), C->s.pix.read = b)
ONE(glColorMaterial, 2, (u32 f, u32 m), C->s.light.cm_face = f; C->s.light.cm_mode = m)
ONE(glPixelZoom, 2, (float x, float y), C->s.pix.zoom[0] = x; C->s.pix.zoom[1] = y)
ONE(glPassThrough, 1, (float v), if (C->render == 0x1C01) { fb_put(0x700); fb_put(v); })
void OP poly_stipple(const u32 *p) { RECP(poly_stipple, 1, 0, p, 128); memcpy(C->s.stipple, p, 128); }
static void unbits(u8 *d, const u8 *p, int w, int h) { // 한 비트짜리 그림을 줄 맞춤 없이, 높은 비트가 왼쪽이 되게
  const Store *s = &C->c.unpack; int step = stride(s, w, F_INDEX, T_BITMAP), o = (w + 7) / 8;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int q = x + s->skip; if (p[(y + s->skip_rows) * step + q / 8] >> (s->lsb ? q & 7 : 7 - (q & 7)) & 1) d[y * o + x / 8] |= 128 >> (x & 7); }
}
void API glPolygonStipple(const u8 *p) { u8 b[128]; memset(b, 0, 128); unbits(b, p, 32, 32); poly_stipple((u32 *)b); }
void API glGetPolygonStipple(u8 *p) { memcpy(p, C->s.stipple, 128); }

// ---- 여러 꼴로 받는 것. 정수로 받은 색은 -1부터 1까지로 옮긴다 ----
static float unit_i(int v) { return (2.0 * v + 1) / 4294967295.0; }
#define FROM_I(cond) float f[4]; for (int i = 0; i < n; i++) f[i] = (cond) ? unit_i(p[i]) : p[i];
static int light_n(u32 e) { return e >= 0x1200 && e <= 0x1203 ? 4 : e == 0x1204 ? 3 : e >= 0x1205 && e <= 0x1209 ? 1 : 0; }
void API glLightfv(u32 l, u32 e, const float *p) {
  int n = light_n(e); RECP(glLightfv, 3, 2, p, 4 * n); l -= 0x4000; if (l > 7 || !n) { err(E_ENUM); return; } Light *g = &C->s.light.l[l];
  switch (e) {
    case 0x1200: memcpy(g->amb, p, 16); break; case 0x1201: memcpy(g->dif, p, 16); break; case 0x1202: memcpy(g->spec, p, 16); break;
    case 0x1203: apply(g->pos, C->mv[C->mvi], p); break; case 0x1204: { float v[4] = {p[0], p[1], p[2], 0}; apply(g->dir, C->mv[C->mvi], v); break; }
    case 0x1205: if (*p < 0 || *p > 128) err(E_VALUE); else g->spot = *p; break; case 0x1206: if (*p < 0 || *p > 90 && *p != 180) err(E_VALUE); else g->cut = *p, g->coscut = cosf_(*p * 0.017453292f); break; default: if (*p < 0) err(E_VALUE); else g->k[e - 0x1207] = *p;
  }
}
void API glLightf(u32 l, u32 e, float v) { if (e < 0x1205) { err(E_ENUM); return; } glLightfv(l, e, &v); }
void API glLighti(u32 l, u32 e, int v) { glLightf(l, e, v); }
void API glLightiv(u32 l, u32 e, const int *p) { int n = light_n(e); FROM_I(e < 0x1203) glLightfv(l, e, f); }
static const float *light_at(u32 l, u32 e) { Light *g = &C->s.light.l[l - 0x4000 & 7]; switch (e) { case 0x1200: return g->amb; case 0x1201: return g->dif; case 0x1202: return g->spec; case 0x1203: return g->pos; case 0x1204: return g->dir; case 0x1205: return &g->spot; case 0x1206: return &g->cut; } return &g->k[e - 0x1207]; }
static int whole(float v) { return v < 0 ? (int)(v - 0.5f) : (int)(v + 0.5f); }
static int color_i(float v) { return v >= 1 ? 0x7fffffff : v <= -1 ? 0x80000000 : (int)((v * 4294967295.0 - 1) / 2); }
#define GIVE_I(cond) for (int i = 0; i < n; i++) p[i] = (cond) ? color_i(f[i]) : whole(f[i]);
void API glGetLightfv(u32 l, u32 e, float *p) { int n = light_n(e); if (!n) { err(E_ENUM); return; } memcpy(p, light_at(l, e), 4 * n); }
void API glGetLightiv(u32 l, u32 e, int *p) { int n = light_n(e); if (!n) { err(E_ENUM); return; } const float *f = light_at(l, e); GIVE_I(e < 0x1203) }
static int model_n(u32 e) { return e == 0xB53 ? 4 : e == 0xB51 || e == 0xB52 ? 1 : 0; }
void API glLightModelfv(u32 e, const float *p) { int n = model_n(e); RECP(glLightModelfv, 2, 1, p, 4 * n); if (!n) err(E_ENUM); else if (n == 4) memcpy(C->s.light.amb, p, 16); else if (e == 0xB51) C->s.light.viewer = *p != 0; else C->s.light.two = *p != 0; }
void API glLightModelf(u32 e, float v) { if (e == 0xB53) err(E_ENUM); else glLightModelfv(e, &v); }
void API glLightModeli(u32 e, int v) { glLightModelf(e, v); }
void API glLightModeliv(u32 e, const int *p) { int n = model_n(e); FROM_I(n == 4) glLightModelfv(e, f); }
static int mat_n(u32 e) { return e == 0x1600 || e >= 0x1200 && e <= 0x1202 || e == 0x1602 ? 4 : e == 0x1601 ? 1 : e == 0x1603 ? 3 : 0; }
static float *mat_at(Mat *m, u32 e) { return e == 0x1200 || e == 0x1602 ? m->amb : e == 0x1201 ? m->dif : e == 0x1202 ? m->spec : e == 0x1600 ? m->emit : &m->shine; }
void API glMaterialfv(u32 f, u32 e, const float *p) {
  int n = mat_n(e); RECP(glMaterialfv, 3, 2, p, 4 * n); if (!n || f != FRONT && f != BACK && f != BOTH) { err(E_ENUM); return; } if (e == 0x1603) return; if (n == 1 && (*p < 0 || *p > 128)) { err(E_VALUE); return; }
  for (int s = 0; s < 2; s++) if (f == BOTH || f == (s ? BACK : FRONT)) { memcpy(mat_at(&C->s.light.m[s], e), p, 4 * n); if (e == 0x1602) memcpy(C->s.light.m[s].dif, p, 16); }
}
void API glMaterialf(u32 f, u32 e, float v) { if (e != 0x1601) err(E_ENUM); else glMaterialfv(f, e, &v); }
void API glMateriali(u32 f, u32 e, int v) { glMaterialf(f, e, v); }
void API glMaterialiv(u32 s, u32 e, const int *p) { int n = mat_n(e); FROM_I(n == 4) glMaterialfv(s, e, f); }
static Mat *mat_now(u32 f) { static Mat m; int s = f == BACK; m = C->s.light.m[s]; if (ON(COLOR_MATERIAL)) follow(&m, s, C->s.cur.col); return &m; }
void API glGetMaterialfv(u32 f, u32 e, float *p) { int n = mat_n(e); if (n != 4 && n != 1 || e == 0x1602) { err(E_ENUM); return; } memcpy(p, mat_at(mat_now(f), e), 4 * n); }
void API glGetMaterialiv(u32 s, u32 e, int *p) { int n = mat_n(e); if (n != 4 && n != 1 || e == 0x1602) { err(E_ENUM); return; } const float *f = mat_at(mat_now(s), e); GIVE_I(n == 4) }
static int fog_n(u32 e) { return e == 0xB66 ? 4 : e >= 0xB61 && e <= 0xB65 ? 1 : 0; }
void API glFogfv(u32 e, const float *p) {
  int n = fog_n(e); RECP(glFogfv, 2, 1, p, 4 * n);
  switch (e) { case 0xB61: C->s.fog.index = *p; break; case 0xB62: if (*p < 0) err(E_VALUE); else C->s.fog.density = *p; break; case 0xB63: C->s.fog.start = *p; break; case 0xB64: C->s.fog.end = *p; break; case 0xB65: C->s.fog.mode = (u32)*p; break; case 0xB66: for (int i = 0; i < 4; i++) C->s.fog.col[i] = clamp(p[i]); break; default: err(E_ENUM); }
}
void API glFogf(u32 e, float v) { if (e == 0xB66) err(E_ENUM); else glFogfv(e, &v); }
void API glFogi(u32 e, int v) { glFogf(e, v); }
void API glFogiv(u32 e, const int *p) { int n = fog_n(e); FROM_I(n == 4) glFogfv(e, f); }
void API glTexEnvfv(u32 t, u32 e, const float *p) {
  RECP(glTexEnvfv, 3, 2, p, e == 0x2201 ? 16 : 4); if (t != 0x2300) { err(E_ENUM); return; }
  if (e == 0x2201) for (int i = 0; i < 4; i++) C->s.tex.col[i] = clamp(p[i]); else if (e == 0x2200) { u32 m = (u32)*p; if (m != 0x2100 && m != 0x2101 && m != 0xBE2 && m != 0x1E01) err(E_ENUM); else C->s.tex.mode = m; } else err(E_ENUM);
}
void API glTexEnvf(u32 t, u32 e, float v) { if (e != 0x2200) err(E_ENUM); else glTexEnvfv(t, e, &v); }
void API glTexEnvi(u32 t, u32 e, int v) { glTexEnvf(t, e, v); }
void API glTexEnviv(u32 t, u32 e, const int *p) { int n = e == 0x2201 ? 4 : 1; FROM_I(n == 4) glTexEnvfv(t, e, f); }
void API glGetTexEnvfv(u32 t, u32 e, float *p) { if (e == 0x2201) memcpy(p, C->s.tex.col, 16); else if (e == 0x2200) *p = C->s.tex.mode; else err(E_ENUM); }
void API glGetTexEnviv(u32 t, u32 e, int *p) { if (e == 0x2201) for (int i = 0; i < 4; i++) p[i] = color_i(C->s.tex.col[i]); else if (e == 0x2200) *p = C->s.tex.mode; else err(E_ENUM); }
void API glTexGenfv(u32 c, u32 e, const float *p) {
  RECP(glTexGenfv, 3, 2, p, e == 0x2500 ? 4 : 16); c -= 0x2000; if (c > 3) { err(E_ENUM); return; } Gen *g = &C->s.tex.gen[c];
  if (e == 0x2500) { u32 m = (u32)*p; if (m < 0x2400 || m > 0x2402 || m == 0x2402 && c > 1) err(E_ENUM); else g->mode = m; } else if (e == 0x2501) memcpy(g->obj, p, 16); else if (e == 0x2502) plane(g->eye, p); else err(E_ENUM);
}
void API glTexGenf(u32 c, u32 e, float v) { if (e != 0x2500) err(E_ENUM); else glTexGenfv(c, e, &v); }
void API glTexGend(u32 c, u32 e, double v) { glTexGenf(c, e, v); }
void API glTexGeni(u32 c, u32 e, int v) { glTexGenf(c, e, v); }
void API glTexGeniv(u32 c, u32 e, const int *p) { float f[4]; for (int i = 0; i < (e == 0x2500 ? 1 : 4); i++) f[i] = p[i]; glTexGenfv(c, e, f); }
void API glTexGendv(u32 c, u32 e, const double *p) { float f[4]; for (int i = 0; i < (e == 0x2500 ? 1 : 4); i++) f[i] = p[i]; glTexGenfv(c, e, f); }
#define GET_GEN(name, T) void API name(u32 c, u32 e, T *p) { Gen *g = &C->s.tex.gen[c - 0x2000 & 3]; if (e == 0x2500) *p = g->mode; else for (int i = 0; i < 4; i++) p[i] = e == 0x2501 ? g->obj[i] : g->eye[i]; }
GET_GEN(glGetTexGenfv, float) GET_GEN(glGetTexGeniv, int) GET_GEN(glGetTexGendv, double)
void API glPixelTransferf(u32 e, float v) {
  REC(glPixelTransferf, 2);
  switch (e) { case 0xD10: C->s.pix.map_color = v != 0; break; case 0xD11: break; case 0xD12: C->s.pix.shift = v; break; case 0xD13: C->s.pix.offset = v; break; case 0xD1E: C->s.pix.dscale = v; break; case 0xD1F: C->s.pix.dbias = v; break; default: { int i = e - 0xD14; if (i < 0 || i > 9) err(E_ENUM); else if (i & 1) C->s.pix.bias[i / 2] = v; else C->s.pix.scale[i / 2] = v; } }
}
void API glPixelTransferi(u32 e, int v) { glPixelTransferf(e, v); }
void API glPixelMapfv(u32 m, int n, const float *p) { if (n < 1 || n > 256) { err(E_VALUE); return; } RECP(glPixelMapfv, 3, 2, p, 4 * n); m -= 0xC70; if (m > 9) { err(E_ENUM); return; } C->pmap_n[m] = n; memcpy(C->pmap[m], p, 4 * n); }
void API glPixelMapuiv(u32 m, int n, const u32 *p) { float f[256]; for (int i = 0; i < n && i < 256; i++) f[i] = m < 0xC72 ? p[i] : p[i] / 4294967295.0; glPixelMapfv(m, n, f); }
void API glPixelMapusv(u32 m, int n, const u16 *p) { float f[256]; for (int i = 0; i < n && i < 256; i++) f[i] = m < 0xC72 ? p[i] : p[i] / 65535.0f; glPixelMapfv(m, n, f); }
void API glGetPixelMapfv(u32 m, float *p) { m -= 0xC70; if (m < 10) memcpy(p, C->pmap[m], 4 * C->pmap_n[m]); else err(E_ENUM); }
void API glGetPixelMapuiv(u32 m, u32 *p) { u32 k = m - 0xC70; if (k < 10) for (int i = 0; i < C->pmap_n[k]; i++) p[i] = k < 2 ? C->pmap[k][i] : C->pmap[k][i] * 4294967295.0; }
void API glGetPixelMapusv(u32 m, u16 *p) { u32 k = m - 0xC70; if (k < 10) for (int i = 0; i < C->pmap_n[k]; i++) p[i] = k < 2 ? C->pmap[k][i] : C->pmap[k][i] * 65535; }
void API glPixelStorei(u32 e, int v) { // 목록에 적히지 않는다
  Store *s = e >= 0xD00 ? &C->c.pack : &C->c.unpack; u32 k = e - (e >= 0xD00 ? 0xD00 : 0xCF0); if (k > 5) { err(E_ENUM); return; } if (v < 0 || k == 5 && v != 1 && v != 2 && v != 4 && v != 8) { err(E_VALUE); return; }
  ((int *)s)[k] = k < 2 ? v != 0 : v;
}
void API glPixelStoref(u32 e, float v) { glPixelStorei(e, whole(v)); }

// ---- 보관했다 되돌리기 ----
void API glPushAttrib(u32 m) { REC(glPushAttrib, 1); if (C->depth >= 16) { err(E_OVER); return; } void *p = alloc(sizeof *C->stack[0]); C->stack[C->depth] = p; C->stack[C->depth]->s = C->s; C->stack[C->depth++]->mask = m; }
void API glPopAttrib(void) {
  REC(glPopAttrib, 0); if (!C->depth) { err(E_UNDER); return; } State *o = &C->stack[--C->depth]->s, *s = &C->s; u32 m = C->stack[C->depth]->mask;
  for (int i = 0; i < SWITCH_N; i++) if (m & (0x2000 | SW[i].group)) s->on[i] = o->on[i];
  #define BACK_TO(bit, f) if (m & bit) s->f = o->f;
  BACK_TO(1, cur) BACK_TO(2, point) BACK_TO(4, line) BACK_TO(8, poly) if (m & 16) memcpy(s->stipple, o->stipple, 128); BACK_TO(32, pix) BACK_TO(64, light) BACK_TO(128, fog) BACK_TO(256, depth) BACK_TO(1024, sten) BACK_TO(2048, view) BACK_TO(4096, xf) BACK_TO(0x4000, col)
  if (m & 0x8000) memcpy(s->hint, o->hint, sizeof s->hint); BACK_TO(0x10000, eval) BACK_TO(0x20000, list_base) BACK_TO(0x80000, sci)
  if (m & 0x40000) { s->tex = o->tex; for (int i = 0; i < 2; i++) if (s->tex.bound[i] && s->tex.bound[i]->dead) s->tex.bound[i] = NULL; }
  release(C->stack[C->depth]);
}
void API glPushClientAttrib(u32 m) { if (C->cdepth >= 16) { err(E_OVER); return; } C->cstack[C->cdepth] = alloc(sizeof *C->cstack[0]); C->cstack[C->cdepth]->c = C->c; C->cstack[C->cdepth++]->mask = m; }
void API glPopClientAttrib(void) { if (!C->cdepth) { err(E_UNDER); return; } Client *o = &C->cstack[--C->cdepth]->c; u32 m = C->cstack[C->cdepth]->mask; if (m & 1) C->c.pack = o->pack, C->c.unpack = o->unpack; if (m & 2) memcpy(C->c.a, o->a, sizeof o->a); release(o); }
