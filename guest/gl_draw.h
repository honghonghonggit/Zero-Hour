// 꼭짓점 하나가 화면의 점이 되기까지: 옮기기, 빛, 그림 자리, 자르기, 면 버리기
#pragma once
static void flush_spots(void);
static u32 pack_mask(const u8 *m) { return (m[2] ? 0xff : 0) | (m[1] ? 0xff00 : 0) | (m[0] ? 0xff0000 : 0) | (m[3] ? 0xff000000u : 0); }
static Tex *live_tex(void) { // 지금 입힐 그림. 다 갖춰지지 않았으면 입히지 않는 것과 같다
  int i = ON(T2) ? 1 : ON(T1) ? 0 : -1; if (i < 0) return NULL;
  Tex *t = C->s.tex.bound[i]; if (!t) t = &C->blank[i];
  if (!t->lv[0].px) return NULL;
  if (t->min >= 0x2700) for (int k = 1, w = t->lv[0].w, h = t->lv[0].h; w > 1 || h > 1; k++) { w = w > 1 ? w / 2 : 1; h = h > 1 ? h / 2 : 1; if (k > 13 || !t->lv[k].px || t->lv[k].w != w || t->lv[k].h != h) return NULL; }
  return t;
}
static int job(Job *j) {
  State *s = &C->s; Surface *f = C->to; if (!f || !f->color) return 0;
  memset(j, 0, sizeof *j);
  j->color = (u32)f->color; j->depth = (u32)f->depth; j->w = f->w; j->h = f->h; j->x1 = f->w; j->y1 = f->h;
  if (s->on[S_SCISSOR]) { int t = f->h - s->sci.y - s->sci.h; if (s->sci.x > 0) j->x0 = s->sci.x; if (t > 0) j->y0 = t; if (s->sci.x + s->sci.w < j->x1) j->x1 = s->sci.x + s->sci.w; if (t + s->sci.h < j->y1) j->y1 = t + s->sci.h; }
  if (j->x0 >= j->x1 || j->y0 >= j->y1 || !s->col.draw) return 0;
  j->cmask = pack_mask(s->col.mask); j->zfunc = s->depth.func & 7;
  if (s->on[S_DEPTH]) j->flags |= J_DEPTH | (s->depth.write ? J_ZWRITE : 0);
  if (s->on[S_STENCIL]) { j->flags |= J_STENCIL; j->sfunc = s->sten.func & 7; j->sref = s->sten.ref; j->smask = s->sten.mask; j->swrite = s->sten.write; j->sfail = s->sten.fail; j->szfail = s->sten.zfail; j->spass = s->sten.pass; }
  if (s->on[S_ALPHA_TEST]) { j->flags |= J_ALPHA; j->afunc = s->col.afunc & 7; j->aref = s->col.aref; }
  if (s->on[S_BLEND]) { j->flags |= J_BLEND; j->src = s->col.src | s->col.src_a << 16; j->dst = s->col.dst | s->col.dst_a << 16; j->logic = s->col.eq << 8 | s->col.eq_a << 12; }
  if (s->on[S_LOGIC]) { j->flags |= J_LOGIC; j->logic |= s->col.logic & 15; }
  if (s->on[S_FOG]) { j->flags |= J_FOG; memcpy(j->fog_col, s->fog.col, 16); }
  Tex *t = live_tex();
  if (t) {
    j->flags |= J_TEX; j->env = s->tex.mode; memcpy(j->env_col, s->tex.col, 16); j->base = t->base; j->wrap_s = t->wrap_s; j->wrap_t = t->wrap_t; j->min = t->min; j->mag = t->mag; memcpy(j->border, t->border, 16);
    int k = 0; while (k < 14 && t->lv[k].px && (k == 0 || t->min >= 0x2700)) j->lv[k] = t->lv[k], k++; j->levels = k;
  }
  return 1;
}
static void flush_spots(void) {
  int n = C->sn; C->sn = 0; if (!n) return;
  Job j; if (!job(&j)) return;
  j.kind = C->skind; j.n = n; j.spots = (u32)C->spots;
  if (j.kind == 2) { j.size = C->s.point.size; if (ON(POINT_SMOOTH)) j.flags |= J_ROUND; }
  if (j.kind == 1) { j.size = C->s.line.width; j.pattern = 0xffff; if (ON(LINE_STIPPLE)) j.pattern = C->s.line.pattern | 0x10000, j.factor = C->s.line.factor; }
  if (j.kind == 0 && ON(POLY_STIPPLE)) { j.flags |= J_STIPPLE; j.stipple = (u32)C->s.stipple; }
  ZhGl(&j);
}
static float fog_at(float z) {
  float d = absf(z), f;
  if (C->s.fog.mode == 0x2601) f = C->s.fog.end == C->s.fog.start ? 0 : (C->s.fog.end - d) / (C->s.fog.end - C->s.fog.start);
  else { d *= C->s.fog.density; if (C->s.fog.mode == 0x801) d *= d; f = powf_(2.7182818f, -d); }
  return clamp(f);
}
static void window(const float *c, float *x, float *y, float *z, float *iw) {
  float k = 1 / (c[3] == 0 ? 1e-20f : c[3]);
  *x = (c[0] * k + 1) * 0.5f * C->s.view.w + C->s.view.x; *y = (c[1] * k + 1) * 0.5f * C->s.view.h + C->s.view.y;
  *z = c[2] * k * (C->s.view.far - C->s.view.near) * 0.5f + (C->s.view.far + C->s.view.near) * 0.5f; *iw = k;
}
static void hit_z(float z) { C->hit = 1; if (z < C->zmin) C->zmin = z; if (z > C->zmax) C->zmax = z; }
static void fb_put(float v) { if (C->fb_at < C->fb_n) C->fb[C->fb_at] = v; C->fb_at++; }
static void fb_vertex(const Vtx *v) {
  float x, y, z, k; window(v->clip, &x, &y, &z, &k); fb_put(x); fb_put(y); u32 t = C->fb_type;
  if (t != 0x600) fb_put(z); if (t == 0x604) fb_put(k ? 1 / k : 0); if (t >= 0x602) for (int i = 0; i < 4; i++) fb_put(v->col[i]); if (t >= 0x603) for (int i = 0; i < 4; i++) fb_put(v->tex[i]);
}
static void spot(const Vtx *v, const float *col, float dz) {
  Spot *s = &C->spots[C->sn++]; float y; window(v->clip, &s->x, &y, &s->z, &s->iw);
  s->y = C->to->h - y; s->z += dz; s->r = col[0]; s->g = col[1]; s->b = col[2]; s->a = col[3]; s->s = v->tex[0]; s->t = v->tex[1]; s->q = v->tex[3]; s->fog = v->fog;
}
static void kind(u32 k, int need) { if (C->sn && (C->skind != k || C->sn + need > (int)countof(C->spots))) flush_spots(); C->skind = k; }
// 재질의 색이 glColor를 따라가게 해 두었을 때
static void follow(Mat *m, int side, const float *c) {
  if (C->s.light.cm_face != BOTH && C->s.light.cm_face != (side ? BACK : FRONT)) return;
  u32 k = C->s.light.cm_mode; if (k == 0x1600) memcpy(m->emit, c, 16); if (k == 0x1200 || k == 0x1602) memcpy(m->amb, c, 16); if (k == 0x1201 || k == 0x1602) memcpy(m->dif, c, 16); if (k == 0x1202) memcpy(m->spec, c, 16);
}
// 빛을 받은 색. 앞면(0)과 뒷면(1)의 재질이 다를 수 있다
static void lit(const float *eye, const float *n0, const float *plain, int side, float *out) {
  State *s = &C->s; Mat m = s->light.m[side]; float n[3] = {n0[0], n0[1], n0[2]}; if (side) n[0] = -n[0], n[1] = -n[1], n[2] = -n[2];
  if (s->on[S_COLOR_MATERIAL]) follow(&m, side, plain);
  float c[3]; for (int i = 0; i < 3; i++) c[i] = m.emit[i] + m.amb[i] * s->light.amb[i];
  for (int l = 0; l < 8; l++) if (s->on[S_L0 + l]) {
    const Light *g = &s->light.l[l]; float d[3], att = 1;
    if (g->pos[3] == 0) { memcpy(d, g->pos, 12); unit(d); }
    else {
      float w = 1 / g->pos[3]; for (int i = 0; i < 3; i++) d[i] = g->pos[i] * w - eye[i];
      float r = root(dot3(d, d)); if (r > 0) d[0] /= r, d[1] /= r, d[2] /= r; att = 1 / (g->k[0] + g->k[1] * r + g->k[2] * r * r);
      if (g->cut != 180) { float t[3] = {-d[0], -d[1], -d[2]}, u[3]; memcpy(u, g->dir, 12); unit(u); float k = dot3(t, u); if (k < g->coscut) continue; att *= g->spot ? powf_(k, g->spot) : 1; }
    }
    float nd = dot3(n, d), sp = 0;
    if (nd > 0) { float h[3] = {d[0], d[1], d[2] + 1}; if (s->light.viewer) { float v[3] = {-eye[0], -eye[1], -eye[2]}; unit(v); h[0] = d[0] + v[0]; h[1] = d[1] + v[1]; h[2] = d[2] + v[2]; } unit(h); float nh = dot3(n, h); sp = nh > 0 ? m.shine ? powf_(nh, m.shine) : 1 : 0; } else nd = 0;
    for (int i = 0; i < 3; i++) c[i] += att * (m.amb[i] * g->amb[i] + nd * m.dif[i] * g->dif[i] + sp * m.spec[i] * g->spec[i]);
  }
  for (int i = 0; i < 3; i++) out[i] = clamp(c[i]); out[3] = clamp(m.dif[3]);
}
static float backs[4][4]; // 뒷면 색. 면의 방향을 안 뒤에 앞면 색과 둘 중에서 고른다
static void make(Vtx *v, float *back, const float *obj) {
  State *s = &C->s; fresh();
  apply(v->clip, C->mvp, obj); apply(v->eye, C->mv[C->mvi], obj);
  int gen = s->on[S_GEN_S] | s->on[S_GEN_T] | s->on[S_GEN_R] | s->on[S_GEN_Q]; float n[3] = {0};
  if (s->on[S_LIGHTING] || gen) { const float *o = s->cur.nor; for (int r = 0; r < 3; r++) n[r] = C->nrm[r] * o[0] + C->nrm[4 + r] * o[1] + C->nrm[8 + r] * o[2]; if (s->on[S_NORMALIZE]) unit(n); }
  if (s->on[S_LIGHTING]) { float e[3], w = v->eye[3] ? 1 / v->eye[3] : 1; for (int i = 0; i < 3; i++) e[i] = v->eye[i] * w; lit(e, n, s->cur.col, 0, v->col); if (s->light.two) lit(e, n, s->cur.col, 1, back); else memcpy(back, v->col, 16); }
  else { for (int i = 0; i < 4; i++) v->col[i] = clamp(s->cur.col[i]); memcpy(back, v->col, 16); }
  float t[4]; memcpy(t, s->cur.tex, 16);
  if (gen) {
    float u[3], r[3], m = 0; int ball = 0; for (int i = 0; i < 4; i++) ball |= s->on[S_GEN_S + i] && s->tex.gen[i].mode == 0x2402;
    if (ball) { memcpy(u, v->eye, 12); unit(u); float k = 2 * dot3(n, u); for (int i = 0; i < 3; i++) r[i] = u[i] - n[i] * k; m = 2 * root(r[0] * r[0] + r[1] * r[1] + (r[2] + 1) * (r[2] + 1)); if (m == 0) m = 1; }
    for (int i = 0; i < 4; i++) if (s->on[S_GEN_S + i]) { const Gen *g = &s->tex.gen[i]; if (g->mode == 0x2402) t[i] = i < 2 ? r[i] / m + 0.5f : 0; else { const float *a = g->mode == 0x2401 ? g->obj : g->eye, *b = g->mode == 0x2401 ? obj : v->eye; t[i] = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]; } }
  }
  apply(v->tex, C->tx[C->txi], t);
  v->fog = s->on[S_FOG] ? fog_at(v->eye[2]) : 1; v->edge = s->cur.edge;
}
// 보이는 상자(와 사용자가 정한 평면)까지의 거리. 음수면 바깥이다
static float dist(const Vtx *v, int p) {
  const float *c = v->clip;
  switch (p) { case 0: return c[3] + c[0]; case 1: return c[3] - c[0]; case 2: return c[3] + c[1]; case 3: return c[3] - c[1]; case 4: return c[3] + c[2]; case 5: return c[3] - c[2]; }
  const float *e = C->s.xf.plane[p - 6]; return e[0] * v->eye[0] + e[1] * v->eye[1] + e[2] * v->eye[2] + e[3] * v->eye[3];
}
static u32 outside(const Vtx *v) { u32 m = 0; for (int p = 0; p < 12; p++) if ((p < 6 || C->s.on[S_CLIP0 + p - 6]) && dist(v, p) < 0) m |= 1 << p; return m; }
static void mix(Vtx *d, const Vtx *a, const Vtx *b, float k) { const float *x = (const float *)a, *y = (const float *)b; float *z = (float *)d; for (int i = 0; i < 17; i++) z[i] = x[i] + (y[i] - x[i]) * k; }
static void a_point(const Vtx *v) {
  if (outside(v)) return;
  if (C->render == 0x1C02) { float x, y, z, k; window(v->clip, &x, &y, &z, &k); hit_z(z); return; }
  if (C->render == 0x1C01) { fb_put(0x701); fb_vertex(v); return; }
  if (!C->to) return; kind(2, 1); spot(v, v->col, 0);
}
static void a_line(const Vtx *a, const Vtx *b, const float *flat, float dz) {
  u32 x = outside(a), y = outside(b); if (x & y) return;
  float t0 = 0, t1 = 1; Vtx p = *a, q = *b;
  if (x | y) {
    for (int i = 0; i < 12; i++) if ((x | y) >> i & 1) { float m = dist(a, i), n = dist(b, i), t = m / (m - n); if (m < 0) { if (t > t0) t0 = t; } else if (t < t1) t1 = t; }
    if (t0 >= t1) return; if (t0 > 0) mix(&p, a, b, t0); if (t1 < 1) mix(&q, a, b, t1);
  }
  if (C->render == 0x1C02) { float u, v, z, k; window(p.clip, &u, &v, &z, &k); hit_z(z); window(q.clip, &u, &v, &z, &k); hit_z(z); return; }
  if (C->render == 0x1C01) { fb_put(0x702); fb_vertex(&p); fb_vertex(&q); return; }
  if (!C->to) return; kind(1, 2); spot(&p, flat ? flat : p.col, dz); spot(&q, flat ? flat : q.col, dz);
}
/** 볼록한 면 하나. v는 n개, back은 뒷면 색. provoke는 한 가지 색으로 칠할 때 색을 정하는 꼭짓점 */
static void a_face(const Vtx *in, float (*back)[4], int n, int provoke) {
  State *s = &C->s; Vtx a[24], b[24], *v = a, *o = b; u32 all = ~0u, any = 0;
  for (int i = 0; i < n; i++) { u32 m = outside(&in[i]); all &= m; any |= m; }
  if (all) return;
  // 앞뒤는 화면에서 도는 방향으로 정한다. w가 음수인 점이 있어도 맞게, 나누지 않고 셈한다
  float area = 0; for (int i = 1; i + 1 < n; i++) { const float *p = in[0].clip, *q = in[i].clip, *r = in[i + 1].clip; area += p[0] * (q[1] * r[3] - q[3] * r[1]) - p[1] * (q[0] * r[3] - q[3] * r[0]) + p[3] * (q[0] * r[1] - q[1] * r[0]); }
  if (area == 0 && s->poly.front == 0x1B02 && s->poly.back == 0x1B02 && !C->render) return;
  int rear = (area < 0) != (s->poly.face == 0x900);
  if (s->on[S_CULL] && (s->poly.cull == BOTH || s->poly.cull == (rear ? BACK : FRONT))) return;
  for (int i = 0; i < n; i++) { a[i] = in[i]; if (rear) memcpy(a[i].col, back[i], 16); }
  float flat[4]; memcpy(flat, a[provoke].col, 16); if (s->light.shade == 0x1D00) for (int i = 0; i < n; i++) memcpy(a[i].col, flat, 16);
  if (any) for (int p = 0; p < 12; p++) if (any >> p & 1) {
    int k = 0; float d0 = dist(&v[0], p), first = d0;
    for (int i = 0; i < n; i++) {
      float d1 = i + 1 < n ? dist(&v[i + 1], p) : first; const Vtx *x = &v[i], *y = &v[i + 1 < n ? i + 1 : 0];
      if (d0 >= 0) { o[k++] = *x; if (d1 < 0) { mix(&o[k], x, y, d0 / (d0 - d1)); o[k++].edge = 0; } }
      else if (d1 >= 0) { mix(&o[k], y, x, d1 / (d1 - d0)); o[k++].edge = x->edge; }
      d0 = d1; if (k > 21) break;
    }
    Vtx *t = v; v = o; o = t; n = k; if (n < 3) return;
  }
  if (C->render == 0x1C02) { for (int i = 0; i < n; i++) { float x, y, z, k; window(v[i].clip, &x, &y, &z, &k); hit_z(z); } return; }
  if (C->render == 0x1C01) { fb_put(0x703); fb_put(n); for (int i = 0; i < n; i++) fb_vertex(&v[i]); return; }
  if (!C->to) return;
  u32 mode = rear ? s->poly.back : s->poly.front; float dz = 0;
  if (s->on[mode == 0x1B02 ? S_OFF_FILL : mode == 0x1B01 ? S_OFF_LINE : S_OFF_POINT]) { // 겹친 면이 얼룩지지 않게 기울기만큼 밀어 둔다
    float x[3], y[3], z[3], k; for (int i = 0; i < 3; i++) window(v[i].clip, &x[i], &y[i], &z[i], &k);
    float ex = x[1] - x[0], ey = y[1] - y[0], ez = z[1] - z[0], fx = x[2] - x[0], fy = y[2] - y[0], fz = z[2] - z[0], c = ex * fy - ey * fx, m = 0;
    if (c) { float gx = absf((ez * fy - fz * ey) / c), gy = absf((fz * ex - ez * fx) / c); m = gx > gy ? gx : gy; }
    dz = m * s->poly.factor + s->poly.units / 16777216.0f;
  }
  if (mode == 0x1B02) { for (int i = 1; i + 1 < n; i++) { kind(0, 3); spot(&v[0], v[0].col, dz); spot(&v[i], v[i].col, dz); spot(&v[i + 1], v[i + 1].col, dz); } }
  else if (mode == 0x1B01) { for (int i = 0; i < n; i++) if (v[i].edge) { const Vtx *w = &v[i + 1 < n ? i + 1 : 0]; kind(1, 2); spot(&v[i], v[i].col, dz); spot(w, w->col, dz); } }
  else for (int i = 0; i < n; i++) if (v[i].edge) { kind(2, 1); spot(&v[i], v[i].col, dz); }
}
static void tri(int a, int b, int c, int prov, u32 edges) {
  Vtx t[3] = {C->v[a], C->v[b], C->v[c]}; float k[3][4]; memcpy(k[0], backs[a], 16); memcpy(k[1], backs[b], 16); memcpy(k[2], backs[c], 16);
  if (edges != 8) for (int i = 0; i < 3; i++) t[i].edge = t[i].edge && edges >> i & 1; a_face(t, k, 3, prov);
}
static void quad(int a, int b, int c, int d, int prov) { Vtx t[4] = {C->v[a], C->v[b], C->v[c], C->v[d]}; float k[4][4]; memcpy(k[0], backs[a], 16); memcpy(k[1], backs[b], 16); memcpy(k[2], backs[c], 16); memcpy(k[3], backs[d], 16); a_face(t, k, 4, prov); }
static void keep(int i, const Vtx *v, const float *b) { C->v[i] = *v; memcpy(backs[i], b, 16); }
static void vertex(float x, float y, float z, float w) {
  float obj[4] = {x, y, z, w}, back[4]; Vtx v; if (C->prim == OUTSIDE) return; make(&v, back, obj);
  int n = C->n++, flat = C->s.light.shade == 0x1D00;
  switch (C->prim) {
    case POINTS: a_point(&v); break;
    case LINES: if (n & 1) a_line(&C->v[0], &v, flat ? v.col : NULL, 0); else keep(0, &v, back); break;
    case LINE_LOOP: if (!n) C->first = v; // 아래로 이어진다
    case LINE_STRIP: if (n) a_line(&C->v[0], &v, flat ? v.col : NULL, 0); keep(0, &v, back); break;
    case TRIS: keep(n % 3, &v, back); if (n % 3 == 2) tri(0, 1, 2, 2, 8); break;
    case TRI_STRIP: { int i = n < 2 ? n : 2; keep(i, &v, back); if (n >= 2) { v.edge = 1; C->v[0].edge = C->v[1].edge = C->v[2].edge = 1; if (n & 1) tri(1, 0, 2, 2, 7); else tri(0, 1, 2, 2, 7); C->v[0] = C->v[1]; memcpy(backs[0], backs[1], 16); C->v[1] = C->v[2]; memcpy(backs[1], backs[2], 16); } break; }
    case TRI_FAN: keep(n < 2 ? n : 2, &v, back); if (n >= 2) { C->v[0].edge = C->v[1].edge = C->v[2].edge = 1; tri(0, 1, 2, 2, 7); C->v[1] = C->v[2]; memcpy(backs[1], backs[2], 16); } break;
    case POLYGON: // 면 전체의 바깥 모서리만 모서리로 친다
      if (n >= 3) { tri(0, 1, 2, 0, n == 3 ? 3 : 2); C->v[1] = C->v[2]; memcpy(backs[1], backs[2], 16); }
      keep(n < 2 ? n : 2, &v, back); break;
    case QUADS: keep(n & 3, &v, back); if ((n & 3) == 3) quad(0, 1, 2, 3, 3); break;
    case QUAD_STRIP: keep(n < 4 ? n : 2 + (n & 1), &v, back); if (n >= 3 && n & 1) { for (int i = 0; i < 4; i++) C->v[i].edge = 1; quad(0, 1, 3, 2, 2); C->v[0] = C->v[2]; C->v[1] = C->v[3]; memcpy(backs[0], backs[2], 16); memcpy(backs[1], backs[3], 16); } break;
  }
}
static void finish_prim(void) {
  if (C->prim == LINE_LOOP && C->n > 1) a_line(&C->v[0], &C->first, C->s.light.shade == 0x1D00 ? C->first.col : NULL, 0);
  if (C->prim == POLYGON && C->n >= 3) tri(0, 1, 2, 0, C->n == 3 ? 7 : 6);
  C->prim = OUTSIDE; flush_spots();
}
