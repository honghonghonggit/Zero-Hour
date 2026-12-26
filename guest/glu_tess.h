// 다각형을 세모로 나누기(gluTess*). 구멍이 있거나 선이 서로 엇갈려도 정한 감기 규칙대로 안쪽만 남긴다.
#pragma once
typedef struct { double c[3], x, y; void *data; } Pin;
typedef struct { int at, n; } Ring;
typedef struct {
  Pin *pin; int n, room; Ring *ring; int rings, ring_room; u8 poly, contour, only_edge, flag; double nor[3], tol; u32 rule; void *user;
  void *cb[7], *cbd[7]; // 시작, 꼭짓점, 끝, 오류, 모서리, 합치기. 뒤의 것은 사용자 값을 함께 넘기는 꼴
} Tess;
Tess *API gluNewTess(void) { Tess *t = alloc(sizeof *t); t->rule = 100130; t->flag = 2; return t; }
void API gluDeleteTess(Tess *t) { if (!t) return; release(t->pin); release(t->ring); release(t); }
void API gluTessCallback(Tess *t, u32 w, void *f) { if (w >= 100100 && w <= 100105) t->cb[w - 100100] = f; else if (w >= 100106 && w <= 100111) t->cbd[w - 100106] = f; else if (t->cb[3]) ((void (STD *)(u32))t->cb[3])(100900); }
void API gluTessNormal(Tess *t, double x, double y, double z) { t->nor[0] = x; t->nor[1] = y; t->nor[2] = z; }
void API gluTessProperty(Tess *t, u32 w, double v) { if (w == 100140) t->rule = (u32)v; else if (w == 100141) t->only_edge = v != 0; else if (w == 100142) t->tol = v; }
void API gluGetTessProperty(Tess *t, u32 w, double *v) { *v = w == 100140 ? t->rule : w == 100141 ? t->only_edge : t->tol; }
#define CALL1(i, a) do { if (t->cbd[i]) ((void (STD *)(u32, void *))t->cbd[i])((u32)(a), t->user); else if (t->cb[i]) ((void (STD *)(u32))t->cb[i])((u32)(a)); } while (0)
static void t_err(Tess *t, u32 e) { CALL1(3, e); }
static void t_end(Tess *t) { if (t->cbd[2]) ((void (STD *)(void *))t->cbd[2])(t->user); else if (t->cb[2]) ((void (STD *)(void))t->cb[2])(); }
static void t_edge(Tess *t, int on) { if (!t->cb[4] && !t->cbd[4] || t->flag == on) return; t->flag = on; CALL1(4, on); }
void API gluTessBeginPolygon(Tess *t, void *user) { t->n = t->rings = 0; t->poly = 1; t->contour = 0; t->user = user; t->flag = 2; }
void API gluTessBeginContour(Tess *t) { if (!t->poly) { t_err(t, 100151); t->poly = 1; } if (t->rings >= t->ring_room) t->ring = resize(t->ring, sizeof(Ring) * (t->ring_room = t->ring_room * 2 + 8)); t->ring[t->rings++] = (Ring){t->n, 0}; t->contour = 1; }
static int add_pin(Tess *t, const double *c, void *d) { if (t->n >= t->room) t->pin = resize(t->pin, sizeof(Pin) * (t->room = t->room * 2 + 64)); Pin *p = &t->pin[t->n]; memcpy(p->c, c, 24); p->data = d; return t->n++; }
void API gluTessVertex(Tess *t, const double *c, void *d) { if (!t->contour) { t_err(t, 100152); gluTessBeginContour(t); } add_pin(t, c, d); t->ring[t->rings - 1].n++; }
void API gluTessEndContour(Tess *t) { if (!t->contour) { t_err(t, 100154); return; } t->contour = 0; }

static double side(const Pin *a, const Pin *b, const Pin *c) { return (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x); }
static int filled(Tess *t, int w) { switch (t->rule) { case 100130: return w & 1; case 100131: return w != 0; case 100132: return w > 0; case 100133: return w < 0; case 100134: return w > 1 || w < -1; } return 0; }
static int cross_seg(const Pin *a, const Pin *b, const Pin *c, const Pin *d) { double p = side(a, b, c), q = side(a, b, d), r = side(c, d, a), s = side(c, d, b); return (p > 0 && q < 0 || p < 0 && q > 0) && (r > 0 && s < 0 || r < 0 && s > 0); }
static double ring_area(const Pin *p, const int *v, int n) { double a = 0; for (int i = 0, j = n - 1; i < n; j = i++) a += p[v[j]].x * p[v[i]].y - p[v[i]].x * p[v[j]].y; return a / 2; }
/** 점을 감는 횟수. skip번 고리는 빼고 센다 */
static int winding(Tess *t, double x, double y, int skip) {
  int w = 0; for (int r = 0; r < t->rings; r++) if (r != skip) for (int i = 0, n = t->ring[r].n; i < n; i++) { Pin *a = &t->pin[t->ring[r].at + i], *b = &t->pin[t->ring[r].at + (i + 1) % n]; if ((a->y <= y) != (b->y <= y) && (x - a->x) * (b->y - a->y) * (b->y > a->y ? 1 : -1) < (y - a->y) * (b->x - a->x) * (b->y > a->y ? 1 : -1)) w += b->y > a->y ? 1 : -1; } return w;
}
static int inside(const Pin *a, const Pin *b, const Pin *c, const Pin *p) { return side(a, b, p) >= 0 && side(b, c, p) >= 0 && side(c, a, p) >= 0; }
static int twin(const Pin *a, const Pin *b) { return a->x == b->x && a->y == b->y; }
/** 귀 자르기: 튀어나온 모서리를 하나씩 떼어 낸다. v는 시계 반대로 도는 꼭짓점들 */
static void ears(Tess *t, int *v, int n) {
  Pin *p = t->pin; CALL1(0, 4); int tries = 0, i = 0;
  while (n > 2) {
    int a = v[(i + n - 1) % n], b = v[i % n], c = v[(i + 1) % n], ok = n == 3; double s = side(&p[a], &p[b], &p[c]);
    if (!ok && s > 0) { ok = 1; for (int k = 0; k < n && ok; k++) { int q = v[k]; if (q == a || q == b || q == c || twin(&p[q], &p[a]) || twin(&p[q], &p[b]) || twin(&p[q], &p[c])) continue; if (inside(&p[a], &p[b], &p[c], &p[q])) ok = 0; } }
    if (s == 0 && n > 3 || ok || tries > n) {
      if (s > 0) { int e = n == 3; t_edge(t, 1); CALL1(1, p[a].data); CALL1(1, p[b].data); t_edge(t, e); CALL1(1, p[c].data); }
      i %= n; for (int k = i; k + 1 < n; k++) v[k] = v[k + 1]; n--; tries = 0; if (i > 0) i--; continue;
    }
    i++; tries++;
  }
  t_end(t);
}
/** 고리들이 서로 엇갈리지 않을 때: 바깥 고리마다 안의 구멍을 다리로 이어 하나로 만든 뒤 귀를 자른다 */
static void nested(Tess *t) {
  int R = t->rings, *kind = alloc(4 * R + 4), *v = alloc(8 * (t->n + 2 * R + 4)), *h = alloc(4 * t->n + 4), *in_ = alloc(4 * R + 4); double *area = alloc(8 * R + 8);
  for (int r = 0; r < R; r++) { Ring g = t->ring[r]; if (g.n < 3) continue; for (int i = 0; i < g.n; i++) h[i] = g.at + i; area[r] = ring_area(t->pin, h, g.n); if (area[r] == 0) continue; int w = winding(t, t->pin[g.at].x, t->pin[g.at].y, r), a = filled(t, w), b = filled(t, w + (area[r] > 0 ? 1 : -1)); kind[r] = b && !a ? 1 : a && !b ? 2 : 0; }
  if (t->only_edge) { for (int r = 0; r < R; r++) if (kind[r]) { Ring g = t->ring[r]; int fwd = (area[r] > 0) == (kind[r] == 1); CALL1(0, 2); for (int i = 0; i < g.n; i++) CALL1(1, t->pin[g.at + (fwd ? i : g.n - 1 - i)].data); t_end(t); } goto done; }
  for (int r = 0; r < R; r++) in_[r] = -1;
  for (int r = 0; r < R; r++) if (kind[r] == 2) { // 구멍을 품은 가장 작은 바깥 고리
    Pin *q = &t->pin[t->ring[r].at]; double best = 0;
    for (int o = 0; o < R; o++) if (kind[o] == 1) { Ring g = t->ring[o]; Ring *all = t->ring; int cnt = t->rings; t->ring = &g; t->rings = 1; int w = winding(t, q->x, q->y, -1); t->ring = all; t->rings = cnt; if (w && (in_[r] < 0 || mag(area[o]) < best)) in_[r] = o, best = mag(area[o]); }
  }
  for (int o = 0; o < R; o++) if (kind[o] == 1) {
    Ring g = t->ring[o]; int n = 0; for (int i = 0; i < g.n; i++) v[n++] = g.at + (area[o] > 0 ? i : g.n - 1 - i);
    for (;;) { // 오른쪽 끝이 가장 먼 구멍부터
      int best = -1, bi = 0; for (int r = 0; r < R; r++) if (kind[r] == 2 && in_[r] == o) { Ring e = t->ring[r]; for (int i = 0; i < e.n; i++) if (best < 0 || t->pin[e.at + i].x > t->pin[t->ring[best].at + bi].x) best = r, bi = i; } if (best < 0) break;
      in_[best] = -1; Ring e = t->ring[best]; Pin *m = &t->pin[e.at + bi]; int pick = -1; double low = 0;
      for (int k = 0; k < n; k++) { // 다른 선에 막히지 않고 보이는 가장 가까운 꼭짓점
        Pin *q = &t->pin[v[k]]; double d = (q->x - m->x) * (q->x - m->x) + (q->y - m->y) * (q->y - m->y); if (pick >= 0 && d >= low) continue; int ok = 1; Pin *a = &t->pin[v[(k + n - 1) % n]], *b = &t->pin[v[(k + 1) % n]];
        int cone = side(a, q, b) >= 0 ? side(a, q, m) >= 0 && side(q, b, m) >= 0 : side(a, q, m) >= 0 || side(q, b, m) >= 0; if (!cone) continue;
        for (int j = 0; j < n && ok; j++) if (cross_seg(m, q, &t->pin[v[j]], &t->pin[v[(j + 1) % n]])) ok = 0; for (int r = 0; r < R && ok; r++) if (kind[r] == 2) for (int j = 0; j < t->ring[r].n && ok; j++) if (cross_seg(m, q, &t->pin[t->ring[r].at + j], &t->pin[t->ring[r].at + (j + 1) % t->ring[r].n])) ok = 0;
        if (ok) pick = k, low = d;
      }
      if (pick < 0) continue; int add = e.n + 2; for (int k = n - 1; k > pick; k--) v[k + add] = v[k]; int cw = area[best] < 0; for (int i = 0; i <= e.n; i++) v[pick + 1 + i] = e.at + (bi + (cw ? i : e.n * 2 - i)) % e.n; v[pick + add] = v[pick]; n += add;
    }
    ears(t, v, n);
  }
done: release(kind); release(v); release(h); release(in_); release(area);
}
typedef struct { int a, b, w; double x0, x1; } Cut;
/** 선이 엇갈릴 때: 높이마다 띠로 잘라 띠 안의 사다리꼴을 낸다. 새로 생기는 꼭짓점은 프로그램의 합치기 함수가 만든다 */
static void strips(Tess *t) {
  if (!t->cb[5] && !t->cbd[5]) { t_err(t, 100156); return; }
  int E = t->n, m = 0, room = 0; double *ys = NULL; Cut *c = alloc(sizeof(Cut) * (E + 1)); int *ea = alloc(4 * E + 4), *eb = alloc(4 * E + 4), e = 0;
  #define LEVEL(v) do { if (m >= room) ys = resize(ys, 8 * (room = room * 2 + 64)); ys[m++] = v; } while (0)
  for (int r = 0; r < t->rings; r++) for (int i = 0; i < t->ring[r].n; i++) ea[e] = t->ring[r].at + i, eb[e++] = t->ring[r].at + (i + 1) % t->ring[r].n;
  for (int i = 0; i < t->n; i++) LEVEL(t->pin[i].y);
  for (int i = 0; i < e; i++) for (int j = i + 1; j < e; j++) { Pin *a = &t->pin[ea[i]], *b = &t->pin[eb[i]], *p = &t->pin[ea[j]], *q = &t->pin[eb[j]]; if (cross_seg(a, b, p, q)) { double u = side(p, q, a), v = side(p, q, b); LEVEL(a->y + (b->y - a->y) * u / (u - v)); } }
  for (int i = 1; i < m; i++) { double y = ys[i]; int j = i; while (j && ys[j - 1] > y) ys[j] = ys[j - 1], j--; ys[j] = y; }
  CALL1(0, 4);
  for (int l = 0; l + 1 < m; l++) {
    double y0 = ys[l], y1 = ys[l + 1], mid = (y0 + y1) / 2; if (y1 <= y0) continue; int n = 0, w = 0;
    for (int i = 0; i < e; i++) { Pin *a = &t->pin[ea[i]], *b = &t->pin[eb[i]]; if ((a->y <= mid) == (b->y <= mid)) continue; double k = (b->x - a->x) / (b->y - a->y); Cut z = {ea[i], eb[i], b->y > a->y ? -1 : 1, a->x + (y0 - a->y) * k, a->x + (y1 - a->y) * k}; int j = n++; while (j && c[j - 1].x0 + c[j - 1].x1 > z.x0 + z.x1) c[j] = c[j - 1], j--; c[j] = z; }
    int left = -1; for (int i = 0; i < n; i++) {
      int was = filled(t, w); w -= c[i].w; int now = filled(t, w); if (!was && now) left = i; if (!(was && !now) || left < 0) continue;
      void *d[4]; for (int k = 0; k < 4; k++) { // 왼아래, 오른아래, 오른위, 왼위
        Cut *z = &c[k == 1 || k == 2 ? i : left]; double y = k < 2 ? y0 : y1; Pin *a = &t->pin[z->a], *b = &t->pin[z->b]; if (a->y == y) { d[k] = a->data; continue; } if (b->y == y) { d[k] = b->data; continue; }
        double f = (y - a->y) / (b->y - a->y), at[3]; for (int q = 0; q < 3; q++) at[q] = a->c[q] + (b->c[q] - a->c[q]) * f; void *src[4] = {a->data, b->data, NULL, NULL}; float wt[4] = {1 - f, f, 0, 0}; d[k] = NULL;
        if (t->cbd[5]) ((void (STD *)(double *, void **, float *, void **, void *))t->cbd[5])(at, src, wt, &d[k], t->user); else ((void (STD *)(double *, void **, float *, void **))t->cb[5])(at, src, wt, &d[k]);
      }
      t_edge(t, 1); if (c[i].x0 > c[left].x0) { CALL1(1, d[0]); CALL1(1, d[1]); CALL1(1, d[2]); } if (c[i].x1 > c[left].x1) { CALL1(1, d[0]); CALL1(1, d[2]); CALL1(1, d[3]); }
    }
  }
  t_end(t); release(ys); release(c); release(ea); release(eb);
}
void API gluTessEndPolygon(Tess *t) {
  if (!t->poly) { t_err(t, 100153); return; } t->poly = 0; double n[3] = {t->nor[0], t->nor[1], t->nor[2]}; Pin *p = t->pin;
  if (!n[0] && !n[1] && !n[2]) { for (int r = 0; r < t->rings; r++) for (int i = 0, k = t->ring[r].n; i < k; i++) { double *a = p[t->ring[r].at + i].c, *b = p[t->ring[r].at + (i + 1) % k].c; n[0] += (a[1] - b[1]) * (a[2] + b[2]); n[1] += (a[2] - b[2]) * (a[0] + b[0]); n[2] += (a[0] - b[0]) * (a[1] + b[1]); } }
  int k = mag(n[0]) > mag(n[1]) ? mag(n[0]) > mag(n[2]) ? 0 : 2 : mag(n[1]) > mag(n[2]) ? 1 : 2, u = (k + 1) % 3, v = (k + 2) % 3; double s = n[k] < 0 ? -1 : 1; // 가장 넓게 보이는 쪽으로 눌러 평면으로 만든다
  for (int i = 0; i < t->n; i++) p[i].x = p[i].c[u] * s, p[i].y = p[i].c[v];
  int bad = 0, e = 0, *ea = alloc(8 * t->n + 8), *eb = ea + t->n; for (int r = 0; r < t->rings; r++) for (int i = 0; i < t->ring[r].n; i++) ea[e] = t->ring[r].at + i, eb[e++] = t->ring[r].at + (i + 1) % t->ring[r].n;
  for (int i = 0; i < e && !bad; i++) for (int j = i + 1; j < e; j++) if (cross_seg(&p[ea[i]], &p[eb[i]], &p[ea[j]], &p[eb[j]])) { bad = 1; break; } release(ea);
  if (bad) strips(t); else nested(t); t->n = t->rings = 0;
}
// 옛 이름들
void API gluBeginPolygon(Tess *t) { gluTessBeginPolygon(t, NULL); gluTessBeginContour(t); }
void API gluNextContour(Tess *t, u32 k) { gluTessEndContour(t); gluTessBeginContour(t); }
void API gluEndPolygon(Tess *t) { gluTessEndContour(t); gluTessEndPolygon(t); }
