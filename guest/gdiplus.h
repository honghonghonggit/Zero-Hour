// GDI+의 바탕: 점을 읽고 쓰는 법, 자리 바꿈(행렬), 길(path), 가장자리를 부드럽게 칠하는 법
#pragma once
#include "com.h"
#include "guigdi.h"
enum { OK, GENERIC, BAD_PARAM, NO_MEM, BUSY, SMALL_BUF, NOT_DONE, WIN32_ERR, WRONG_STATE, ABORTED, NO_FILE, OVERFLOWED, DENIED, UNKNOWN_IMAGE, NO_FAMILY, NO_STYLE, NOT_TRUETYPE, BAD_VERSION, NOT_STARTED, NO_PROPERTY };
enum { F1 = 0x30101, F4 = 0x30402, F8 = 0x30803, F16_555 = 0x21005, F16_565 = 0x21006, F24 = 0x21808, F32 = 0x22009, FARGB = 0x26200a, FPARGB = 0xe200b };
typedef struct { float x, y; } P;
typedef struct { float x, y, w, h; } R;
typedef struct { float m[6]; } M;

static double sqrt_(double v) { __asm__("fsqrt" : "+t"(v)); return v; }
static double sin_(double v) { __asm__("fsin" : "+t"(v)); return v; }
static double cos_(double v) { __asm__("fcos" : "+t"(v)); return v; }
static double atan_(double y, double x) { double r; __asm__("fpatan" : "=t"(r) : "0"(x), "u"(y) : "st(1)"); return r; }
#define PI 3.14159265358979323846
static int floor_(double v) { int i = (int)v; return i > v ? i - 1 : i; }
static int ceil_(double v) { return -floor_(-v); }
static int near(double v) { return floor_(v + 0.5); }
static float abs_(float v) { return v < 0 ? -v : v; }

// ---- 자리 바꿈: x' = x·m0 + y·m2 + m4, y' = x·m1 + y·m3 + m5 ----

static const M SAME = {{1, 0, 0, 1, 0, 0}};
static M then(const M *a, const M *b) { // a를 하고 나서 b
  const float *p = a->m, *q = b->m;
  return (M){{p[0] * q[0] + p[1] * q[2], p[0] * q[1] + p[1] * q[3], p[2] * q[0] + p[3] * q[2], p[2] * q[1] + p[3] * q[3], p[4] * q[0] + p[5] * q[2] + q[4], p[4] * q[1] + p[5] * q[3] + q[5]}};
}
static void mix(M *a, M b, int append) { *a = append ? then(a, &b) : then(&b, a); }
static P at(const M *a, float x, float y) { const float *m = a->m; return (P){x * m[0] + y * m[2] + m[4], x * m[1] + y * m[3] + m[5]}; }
static int back(const M *a, M *o) {
  const float *m = a->m; double d = (double)m[0] * m[3] - (double)m[1] * m[2];
  if (d == 0) return 0;
  *o = (M){{m[3] / d, -m[1] / d, -m[2] / d, m[0] / d, (m[2] * m[5] - m[3] * m[4]) / d, (m[1] * m[4] - m[0] * m[5]) / d}};
  return 1;
}
static M turn(float deg) { float r = deg * PI / 180, s = sin_(r), c = cos_(r); return (M){{c, s, -s, c, 0, 0}}; }

// ---- 그림 ----

typedef struct { int type, w, h, stride, own; u32 fmt; u8 *px; u32 *pal; int npal; u32 raw; float dpix, dpiy; u32 lock_fmt; int lock[4]; u8 *lock_px; int lock_stride, lock_mode; } Img;
static int bits_of(u32 f) { return f >> 8 & 255; }
static u32 blend_out(u32 c) { u32 a = c >> 24; if (a == 255 || !a) return a ? c : 0; return a << 24 | MIN((c >> 16 & 255) * 255 / a, 255) << 16 | MIN((c >> 8 & 255) * 255 / a, 255) << 8 | MIN((c & 255) * 255 / a, 255); }
static u32 blend_in(u32 c) { u32 a = c >> 24; if (a == 255) return c; return a << 24 | (c >> 16 & 255) * a / 255 << 16 | (c >> 8 & 255) * a / 255 << 8 | (c & 255) * a / 255; }
static u32 px_read(const u8 *row, int x, u32 f, const u32 *pal) {
  switch (f) {
    case FARGB: return ((u32 *)row)[x];
    case FPARGB: return blend_out(((u32 *)row)[x]);
    case F32: return ((u32 *)row)[x] | 0xff000000;
    case F24: return 0xff000000 | row[3 * x + 2] << 16 | row[3 * x + 1] << 8 | row[3 * x];
    case F16_565: { u32 v = ((u16 *)row)[x], r = v >> 11, g = v >> 5 & 63, b = v & 31; return 0xff000000 | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | b << 3 | b >> 2; }
    case F16_555: { u32 v = ((u16 *)row)[x], r = v >> 10 & 31, g = v >> 5 & 31, b = v & 31; return 0xff000000 | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | b << 3 | b >> 2; }
    case F8: return pal ? pal[row[x]] : 0xff000000 | row[x] * 0x10101;
    case F4: { u32 i = row[x / 2] >> (x & 1 ? 0 : 4) & 15; return pal ? pal[i] : 0xff000000 | i * 0x111111; }
    case F1: { u32 i = row[x / 8] >> (7 - (x & 7)) & 1; return pal ? pal[i] : i ? 0xffffffff : 0xff000000; }
  }
  return 0;
}
static u32 nearest(const u32 *pal, int n, u32 c) {
  u32 best = 0, d = ~0u;
  for (int i = 0; i < n; i++) { int r = (int)(pal[i] >> 16 & 255) - (int)(c >> 16 & 255), g = (int)(pal[i] >> 8 & 255) - (int)(c >> 8 & 255), b = (int)(pal[i] & 255) - (int)(c & 255); u32 e = r * r + g * g + b * b; if (e < d) { d = e; best = i; } }
  return best;
}
static void px_write(u8 *row, int x, u32 f, u32 c, const u32 *pal, int npal) {
  switch (f) {
    case FARGB: ((u32 *)row)[x] = c; break;
    case FPARGB: ((u32 *)row)[x] = blend_in(c); break;
    case F32: ((u32 *)row)[x] = blend_in(c) & 0xffffff | 0xff000000; break;
    case F24: c = blend_in(c); row[3 * x] = c; row[3 * x + 1] = c >> 8; row[3 * x + 2] = c >> 16; break;
    case F16_565: ((u16 *)row)[x] = (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31); break;
    case F16_555: ((u16 *)row)[x] = (c >> 19 & 31) << 10 | (c >> 11 & 31) << 5 | (c >> 3 & 31); break;
    case F8: row[x] = pal ? nearest(pal, npal, c) : ((c >> 16 & 255) * 77 + (c >> 8 & 255) * 151 + (c & 255) * 28) >> 8; break;
    case F4: { u32 i = pal ? nearest(pal, npal, c) : (c >> 12 & 15); int s = x & 1 ? 0 : 4; row[x / 2] = row[x / 2] & ~(15 << s) | i << s; break; }
    case F1: { u32 i = pal ? nearest(pal, npal, c) : (c >> 8 & 255) > 127, m = 0x80 >> (x & 7); row[x / 8] = i ? row[x / 8] | m : row[x / 8] & ~m; break; }
  }
}
static u32 img_get(const Img *p, int x, int y) { return px_read(p->px + y * p->stride, x, p->fmt, p->pal); }
static Img *img_new(int w, int h, u32 fmt, u8 *px, int stride) {
  if (w <= 0 || h <= 0 || !bits_of(fmt) || w > 30000 || h > 30000) return NULL;
  Img *p = alloc(sizeof *p);
  p->type = 1; p->w = w; p->h = h; p->fmt = fmt; p->dpix = p->dpiy = 96; p->raw = 0xb96b3caa; // MemoryBMP
  p->stride = px ? stride : (w * bits_of(fmt) + 31) / 32 * 4;
  if (px) p->px = px; else { p->px = alloc(p->stride * h + 4); p->own = 1; }
  if (!p->px) { release(p); return NULL; }
  return p;
}
static void img_free(Img *p) { if (p->own) release(p->px); release(p->pal); release(p->lock_px); release(p); }

// ---- 길 ----

typedef struct { P *v; u8 *t; int n, cap, fill, open; } Path; // t: 0 시작, 1 직선, 3 곡선, 0x80 닫음
static void path_add(Path *p, float x, float y, int t) {
  if (p->n == p->cap) { p->cap = p->cap ? 2 * p->cap : 16; p->v = resize(p->v, 8 * p->cap); p->t = resize(p->t, p->cap); }
  p->v[p->n] = (P){x, y}; p->t[p->n++] = t;
}
/** 이어 그리는 중이면 앞의 점과 직선으로 잇고, 아니면 새로 시작한다 */
static void path_to(Path *p, float x, float y) { if (p->open && p->n && p->v[p->n - 1].x == x && p->v[p->n - 1].y == y) return; path_add(p, x, y, p->open ? 1 : 0); p->open = 1; }
static void path_close(Path *p) { if (p->n) p->t[p->n - 1] |= 0x80; p->open = 0; }
static void path_curve(Path *p, float a, float b, float c, float d, float e, float f) { path_add(p, a, b, 3); path_add(p, c, d, 3); path_add(p, e, f, 3); }
static void path_rect(Path *p, float x, float y, float w, float h) { p->open = 0; path_to(p, x, y); path_to(p, x + w, y); path_to(p, x + w, y + h); path_to(p, x, y + h); path_close(p); }
static void path_arc(Path *p, float x, float y, float w, float h, float from, float sweep) {
  float cx = x + w / 2, cy = y + h / 2, rx = w / 2, ry = h / 2;
  if (sweep > 360) sweep = 360;
  if (sweep < -360) sweep = -360;
  int n = ceil_(abs_(sweep) / 90 - 0.0001); if (n < 1) n = 1;
  double a = from * PI / 180, d = sweep * PI / 180 / n, k = 4.0 / 3 * sin_(d / 4) / cos_(d / 4);
  path_to(p, cx + rx * cos_(a), cy + ry * sin_(a));
  for (int i = 0; i < n; i++, a += d) {
    double c = cos_(a), s = sin_(a), e = cos_(a + d), f = sin_(a + d);
    path_curve(p, cx + rx * (c - k * s), cy + ry * (s + k * c), cx + rx * (e + k * f), cy + ry * (f - k * e), cx + rx * e, cy + ry * f);
  }
}
static void path_free(Path *p) { release(p->v); release(p->t); }
/** 곡선을 직선들로 쪼개고 자리를 바꾼다. 결과의 t는 0(시작), 1(이음), 0x80(닫음)뿐이다. */
static Path flatten(const Path *p, const M *m) {
  Path o = {0};
  for (int i = 0; i < p->n; i++) {
    int k = p->t[i] & 7;
    if (k == 3 && i && i + 2 < p->n + 0) {
      P a = at(m, p->v[i - 1].x, p->v[i - 1].y), b = at(m, p->v[i].x, p->v[i].y), c = at(m, p->v[i + 1].x, p->v[i + 1].y), d = at(m, p->v[i + 2].x, p->v[i + 2].y);
      float len = abs_(b.x - a.x) + abs_(b.y - a.y) + abs_(c.x - b.x) + abs_(c.y - b.y) + abs_(d.x - c.x) + abs_(d.y - c.y);
      int n = (int)(sqrt_(len) * 1.2) + 2; if (n > 64) n = 64;
      for (int j = 1; j <= n; j++) { float t = (float)j / n, u = 1 - t, q = u * u * u, r = 3 * u * u * t, s = 3 * u * t * t, w = t * t * t; path_add(&o, a.x * q + b.x * r + c.x * s + d.x * w, a.y * q + b.y * r + c.y * s + d.y * w, 1); }
      i += 2;
    } else { P a = at(m, p->v[i].x, p->v[i].y); path_add(&o, a.x, a.y, k ? 1 : 0); }
    if (p->t[i] & 0x80) o.t[o.n - 1] |= 0x80;
  }
  return o;
}

// ---- 칠하기: 줄마다 변과 만나는 곳을 구해, 점이 덮인 정도(0~256)를 센다 ----

typedef struct { float x0, y0, x1, y1; int way; } Side;
typedef struct { float x; int way; } Hit;
typedef void (*Span)(void *arg, int y, int l, int r, const u16 *cover);
/** 점의 가운데가 (정수, 정수)라는 GDI+의 약속 때문에, 부르는 쪽이 필요하면 0.5를 더해 넘긴다. */
static void raster(const Path *p, int winding, int smooth, Rect lim, Span f, void *arg) {
  Side *s = alloc(sizeof *s * (p->n + 1)); int n = 0, top = lim.b, bot = lim.t;
  for (int i = 0, from = 0; i < p->n; i++) {
    int end = i + 1 == p->n || !(p->t[i + 1] & 7);
    P a = p->v[i], b = p->v[end ? from : i + 1];
    if (end) from = i + 1;
    if (a.y == b.y) continue;
    s[n++] = a.y < b.y ? (Side){a.x, a.y, b.x, b.y, 1} : (Side){b.x, b.y, a.x, a.y, -1};
    top = MIN(top, floor_(s[n - 1].y0)); bot = MAX(bot, ceil_(s[n - 1].y1));
  }
  int w = lim.r - lim.l, sub = smooth ? 4 : 1;
  top = MAX(top, lim.t); bot = MIN(bot, lim.b);
  if (w > 0 && top < bot && n) {
    Hit *h = alloc(sizeof *h * (n + 1)); u16 *cov = alloc(2 * (w + 2));
    for (int y = top; y < bot; y++) {
      int l = w, r = 0;
      for (int k = 0; k < sub; k++) {
        float c = y + (k + 0.5f) / sub; int m = 0;
        for (int i = 0; i < n; i++) if (s[i].y0 <= c && c < s[i].y1) {
          float x = s[i].x0 + (c - s[i].y0) * (s[i].x1 - s[i].x0) / (s[i].y1 - s[i].y0); int j = m++;
          for (; j && h[j - 1].x > x; j--) h[j] = h[j - 1];
          h[j] = (Hit){x, s[i].way};
        }
        for (int i = 0, in = 0; i + 1 < m; i++) {
          in += winding ? h[i].way : 1;
          if (winding ? !in : !(in & 1)) continue;
          float a = h[i].x - lim.l, b = h[i + 1].x - lim.l;
          if (a < 0) a = 0;
          if (b > w) b = w;
          if (a >= b) continue;
          if (!smooth) { int u = ceil_(a - 0.5), v = ceil_(b - 0.5); for (int x = u; x < v; x++) cov[x] = 256; if (u < v) { l = MIN(l, u); r = MAX(r, v); } continue; }
          int u = (int)(a * 64), v = (int)(b * 64), p0 = u >> 6, p1 = v >> 6;
          if (p0 == p1) cov[p0] += v - u; else { cov[p0] += 64 - (u & 63); for (int x = p0 + 1; x < p1; x++) cov[x] += 64; cov[p1] += v & 63; }
          l = MIN(l, p0); r = MAX(r, p1 + 1);
        }
      }
      r = MIN(r, w);
      if (l < r) { f(arg, y, lim.l + l, lim.l + r, cov + l); memset(cov + l, 0, 2 * (r - l + 1)); }
    }
    release(h); release(cov);
  }
  release(s);
}
/** 변의 방향에 상관없이 겹쳐 칠해도 되도록, 조각을 늘 같은 방향으로 돌려 넣는다 */
static void piece(Path *o, const P *v, int n) {
  float a = 0;
  for (int i = 0; i < n; i++) { P p = v[i], q = v[(i + 1) % n]; a += p.x * q.y - q.x * p.y; }
  for (int i = 0; i < n; i++) { P p = v[a < 0 ? n - 1 - i : i]; path_add(o, p.x, p.y, i ? 1 : 0); }
  if (n) o->t[o->n - 1] |= 0x80;
}
typedef struct { float w; int from, to, join, dash; float dashes[16]; int ndash; float off; } Line;
static void dot(Path *o, P c, float r) { P v[16]; int n = r < 2 ? 8 : 16; for (int i = 0; i < n; i++) { double a = 2 * PI * i / n; v[i] = (P){c.x + r * cos_(a), c.y + r * sin_(a)}; } piece(o, v, n); }
static void bar(Path *o, P a, P b, float r, float head, float tail) {
  float dx = b.x - a.x, dy = b.y - a.y, l = sqrt_(dx * dx + dy * dy);
  if (l == 0) { if (head + tail == 0) return; dx = 1; dy = 0; } else { dx /= l; dy /= l; }
  P v[4] = {{a.x - dx * head - dy * r, a.y - dy * head + dx * r}, {b.x + dx * tail - dy * r, b.y + dy * tail + dx * r}, {b.x + dx * tail + dy * r, b.y + dy * tail - dx * r}, {a.x - dx * head + dy * r, a.y - dy * head - dx * r}};
  piece(o, v, 4);
}
static void corner(Path *o, P a, P b, P c, float r, int join) {
  float ux = b.x - a.x, uy = b.y - a.y, vx = c.x - b.x, vy = c.y - b.y, u = sqrt_(ux * ux + uy * uy), v = sqrt_(vx * vx + vy * vy);
  if (u == 0 || v == 0) return;
  ux /= u; uy /= u; vx /= v; vy /= v;
  float z = ux * vy - uy * vx, d = ux * vx + uy * vy, s = z > 0 ? -1 : 1;
  if (abs_(z) < 0.02f && d > 0) return;
  if (r < 0.75f) { // 가는 선이 크게 꺾이는 곳은 모서리 점을 통째로 넣어야 그 점이 빠지지 않는다
    P w[4] = {{b.x - r, b.y - r}, {b.x + r, b.y - r}, {b.x + r, b.y + r}, {b.x - r, b.y + r}};
    if (abs_(z) > 0.5f) piece(o, w, 4);
    return;
  }
  if (join == 2) { dot(o, b, r); return; }
  P q[4] = {b, {b.x - uy * r * s, b.y + ux * r * s}, {0}, {b.x - vy * r * s, b.y + vx * r * s}};
  int n = 3;
  if (join == 0 || join == 3) { float k = 1 + d; if (k > 0.02f) { q[2] = (P){b.x + (-uy - vy) * r * s / k, b.y + (ux + vx) * r * s / k}; n = 4; } }
  if (n == 3) q[2] = q[3];
  piece(o, q, n);
}
/** 선을 두께가 있는 조각들로. p는 이미 직선만 있는 길 */
static Path widen(const Path *p, const Line *s, int smooth) {
  Path o = {0}; float r = s->w / 2;
  for (int i = 0; i < p->n;) {
    int k = i;
    while (k + 1 < p->n && (p->t[k + 1] & 7)) k++;
    int n = k - i + 1, closed = p->t[k] >> 7; const P *v = p->v + i;
    float head = s->from == 1 ? r : 0, tail = s->to == 1 ? r : 0;
    if (!smooth && r <= 0.75f && !closed) head = tail = 0.5f; // 가는 선은 끝점까지 찍힌다
    int m = closed ? n : n - 1;
    if (s->ndash) {
      int j = 0; float left = s->dashes[0] * s->w - s->off;
      for (int e = 0; e < m; e++) {
        P a = v[e], b = v[(e + 1) % n]; float dx = b.x - a.x, dy = b.y - a.y, l = sqrt_(dx * dx + dy * dy), t = 0;
        while (t < l) { float z = MIN(left, l - t); if (!(j & 1)) bar(&o, (P){a.x + dx * t / l, a.y + dy * t / l}, (P){a.x + dx * (t + z) / l, a.y + dy * (t + z) / l}, r, 0, 0); t += z; left -= z; if (left <= 0.001f) { j = (j + 1) % (s->ndash << (s->ndash & 1)); left = MAX(s->dashes[j % s->ndash] * s->w, 0.5f); } }
      }
    } else for (int e = 0; e < m; e++) {
      bar(&o, v[e], v[(e + 1) % n], r, !closed && !e ? head : 0, !closed && e == m - 1 ? tail : 0);
      if (closed || e + 1 < m) corner(&o, v[e], v[(e + 1) % n], v[(e + 2) % n], r, s->join);
    }
    if (n == 1 && !closed) bar(&o, v[0], v[0], r, r, r);
    if (!closed && n > 1) { if (s->from == 2) dot(&o, v[0], r); if (s->to == 2) dot(&o, v[n - 1], r); }
    i = k + 1;
  }
  return o;
}
