//! 3차원 그림의 점 칠하기. guest/opengl32.c가 꼭짓점을 화면 자리까지 옮겨 주면, 여기서 그 사이의 점들을 채운다.
//! 점마다 할 일(깊이 견주기, 그림 입히기, 섞기)이 많아 가짜 CPU로 돌리면 너무 느려서 이 부분만 본체가 맡는다.
use super::*;

const DEPTH: u32 = 1;
const ZWRITE: u32 = 2;
const BLEND: u32 = 4;
const ALPHA: u32 = 8;
const TEX: u32 = 16;
const FOG: u32 = 32;
const STENCIL: u32 = 64;
const LOGIC: u32 = 128;
const STIPPLE: u32 = 256;
const ROUND: u32 = 512;

/// 꼭짓점 하나의 값: x, y, z, 1/w, 빨강, 초록, 파랑, 투명, s, t, q, 안개
type Spot = [f32; 12];
type Col = [f32; 4];

#[derive(Clone, Copy, Default)]
struct Level {
    w: i32,
    h: i32,
    at: u32,
}
/// guest/gl_def.h의 Job과 차례가 같다
struct Job {
    color: u32,
    depth: u32,
    w: i32,
    clip: [i32; 4],
    kind: u32,
    n: u32,
    spots: u32,
    flags: u32,
    zfunc: u32,
    afunc: u32,
    aref: f32,
    src: u32,
    dst: u32,
    cmask: u32,
    logic: u32,
    st: [u32; 7],
    env: u32,
    base: u32,
    wrap: [u32; 2],
    min: u32,
    mag: u32,
    env_col: Col,
    fog_col: Col,
    border: Col,
    size: f32,
    pattern: u32,
    factor: u32,
    stipple: u32,
    image: [i32; 2],
    zoom: [f32; 2],
    bits: u32,
    lv: Vec<Level>,
}
impl Job {
    fn new(v: &[u32]) -> Job {
        let f = |i: usize| f32::from_bits(v[i]);
        let c = |i: usize| [f(i), f(i + 1), f(i + 2), f(i + 3)];
        let levels = (v[32] as usize).min(14);
        Job {
            color: v[0], depth: v[1], w: v[2] as i32, clip: [v[4] as i32, v[5] as i32, v[6] as i32, v[7] as i32],
            kind: v[8], n: v[9], spots: v[10], flags: v[11], zfunc: v[12], afunc: v[13], aref: f(14), src: v[15], dst: v[16], cmask: v[17], logic: v[18],
            st: v[19..26].try_into().unwrap(), env: v[26], base: v[27], wrap: [v[28], v[29]], min: v[30], mag: v[31], env_col: c(33), fog_col: c(37), border: c(41),
            size: f(45), pattern: v[46], factor: v[47], stipple: v[48], image: [v[49] as i32, v[50] as i32], zoom: [f(51), f(52)], bits: v[53],
            lv: (0..levels).map(|i| Level { w: v[54 + 3 * i] as i32, h: v[55 + 3 * i] as i32, at: v[56 + 3 * i] }).collect(),
        }
    }
}

/// 이번 일이 닿을 수 있는 네모만 꺼내 와서 칠하고, 바뀐 줄만 돌려놓는다
struct Board {
    x0: i32,
    y0: i32,
    x1: i32,
    y1: i32,
    color: Vec<u32>,
    depth: Vec<u32>,
    /// 줄마다 바뀐 자리의 처음과 끝: 색, 깊이
    hot: Vec<[(i32, i32); 2]>,
}
const COLD: (i32, i32) = (i32::MAX, i32::MIN);

fn words(b: Vec<u8>) -> Vec<u32> {
    b.chunks_exact(4).map(|c| u32::from_le_bytes(c.try_into().unwrap())).collect()
}
impl Board {
    fn open(x: &Ctx, j: &Job, b: [i32; 4]) -> Result<Option<Board>, Stop> {
        let (x0, y0, x1, y1) = (b[0].max(j.clip[0]), b[1].max(j.clip[1]), b[2].min(j.clip[2]), b[3].min(j.clip[3]));
        if x0 >= x1 || y0 >= y1 {
            return Ok(None);
        }
        let deep = j.kind == 3 || j.flags & (DEPTH | STENCIL) != 0;
        let n = 4 * (x1 - x0) as u32;
        let (mut color, mut depth) = (vec![], vec![]);
        for y in y0..y1 {
            let o = 4 * (y * j.w + x0) as u32;
            color.extend(words(x.m.read_bytes(j.color.wrapping_add(o), n)?));
            if deep {
                depth.extend(words(x.m.read_bytes(j.depth.wrapping_add(o), n)?));
            }
        }
        Ok(Some(Board { x0, y0, x1, y1, color, depth, hot: vec![[COLD; 2]; (y1 - y0) as usize] }))
    }
    fn close(self, x: &mut Ctx, j: &Job) -> Result<(), Stop> {
        let w = (self.x1 - self.x0) as usize;
        for (r, hot) in self.hot.iter().enumerate() {
            for (k, (from, base)) in [(&self.color, j.color), (&self.depth, j.depth)].into_iter().enumerate() {
                let (a, b) = hot[k];
                if a > b {
                    continue;
                }
                let row = &from[r * w + (a - self.x0) as usize..=r * w + (b - self.x0) as usize];
                let bytes: Vec<u8> = row.iter().flat_map(|v| v.to_le_bytes()).collect();
                x.put(base.wrapping_add(4 * ((self.y0 + r as i32) * j.w + a) as u32), &bytes, Origin::Other)?;
            }
        }
        Ok(())
    }
    fn mark(&mut self, y: i32, k: usize, x: i32) {
        let h = &mut self.hot[(y - self.y0) as usize][k];
        *h = (h.0.min(x), h.1.max(x));
    }
}

fn split(v: u32) -> Col {
    [(v >> 16 & 255) as f32 / 255.0, (v >> 8 & 255) as f32 / 255.0, (v & 255) as f32 / 255.0, (v >> 24) as f32 / 255.0]
}
fn join(c: Col) -> u32 {
    let b = |v: f32| (v.clamp(0.0, 1.0) * 255.0 + 0.5) as u32;
    b(c[3]) << 24 | b(c[0]) << 16 | b(c[1]) << 8 | b(c[2])
}
/// 견주는 방법 여덟 가지: 늘 아니다, 작다, 같다, 작거나 같다, 크다, 다르다, 크거나 같다, 늘 맞다
fn passes<T: PartialOrd>(f: u32, a: T, b: T) -> bool {
    match f {
        0 => false,
        1 => a < b,
        2 => a == b,
        3 => a <= b,
        4 => a > b,
        5 => a != b,
        6 => a >= b,
        _ => true,
    }
}
fn stencil_op(op: u32, v: u32, r: u32) -> u32 {
    match op {
        0 => 0,
        0x1E01 => r,
        0x1E02 => (v + 1).min(255),
        0x1E03 => v.saturating_sub(1),
        0x150A => !v & 255,
        _ => v,
    }
}
fn factor(f: u32, s: Col, d: Col) -> Col {
    match f {
        0 => [0.0; 4],
        0x300 => s,
        0x301 => s.map(|v| 1.0 - v),
        0x302 => [s[3]; 4],
        0x303 => [1.0 - s[3]; 4],
        0x304 => [d[3]; 4],
        0x305 => [1.0 - d[3]; 4],
        0x306 => d,
        0x307 => d.map(|v| 1.0 - v),
        0x308 => {
            let v = s[3].min(1.0 - d[3]);
            [v, v, v, 1.0]
        }
        _ => [1.0; 4],
    }
}
fn logic(op: u32, s: u32, d: u32) -> u32 {
    match op {
        0 => 0,
        1 => s & d,
        2 => s & !d,
        3 => s,
        4 => !s & d,
        5 => d,
        6 => s ^ d,
        7 => s | d,
        8 => !(s | d),
        9 => !(s ^ d),
        10 => !d,
        11 => s | !d,
        12 => !s,
        13 => !s | d,
        14 => !(s & d),
        _ => !0,
    }
}

struct Painter<'a, 'b> {
    j: &'a Job,
    x: &'a Ctx<'b>,
    b: Board,
}
impl Painter<'_, '_> {
    /// 입힐 그림의 점 하나. 테두리 밖은 정한 색이다.
    fn texel(&self, l: Level, s: i32, t: i32) -> Result<Col, Stop> {
        let wrap = |v: i32, n: i32, mode: u32| match mode {
            0x2901 => Some(v.rem_euclid(n)),
            0x812F => Some(v.clamp(0, n - 1)),
            0x8370 => Some(if v.div_euclid(n) & 1 == 1 { n - 1 - v.rem_euclid(n) } else { v.rem_euclid(n) }),
            _ if v < 0 || v >= n => None,
            _ => Some(v),
        };
        let (Some(a), Some(b)) = (wrap(s, l.w, self.j.wrap[0]), wrap(t, l.h, self.j.wrap[1])) else { return Ok(self.j.border) };
        Ok(split(self.x.m.word(l.at.wrapping_add(4 * (b * l.w + a) as u32))?))
    }
    fn sample(&self, l: Level, mut s: f32, mut t: f32, smooth: bool) -> Result<Col, Stop> {
        // 잘라 쓰기(CLAMP)는 자리를 먼저 0과 1 사이로 맞춘다
        if self.j.wrap[0] == 0x2900 { s = s.clamp(0.0, 1.0) }
        if self.j.wrap[1] == 0x2900 { t = t.clamp(0.0, 1.0) }
        let (u, v) = (s * l.w as f32, t * l.h as f32);
        if !smooth {
            let edge = |v: f32, n: i32, m: u32| if m == 0x2900 { (v.floor() as i32).min(n - 1) } else { v.floor() as i32 };
            return self.texel(l, edge(u, l.w, self.j.wrap[0]), edge(v, l.h, self.j.wrap[1]));
        }
        let (u, v) = (u - 0.5, v - 0.5);
        let (i, k) = (u.floor(), v.floor());
        let (a, b) = (u - i, v - k);
        let (i, k) = (i as i32, k as i32);
        let c = [self.texel(l, i, k)?, self.texel(l, i + 1, k)?, self.texel(l, i, k + 1)?, self.texel(l, i + 1, k + 1)?];
        let w = [(1.0 - a) * (1.0 - b), a * (1.0 - b), (1.0 - a) * b, a * b];
        Ok(std::array::from_fn(|n| c[0][n] * w[0] + c[1][n] * w[1] + c[2][n] * w[2] + c[3][n] * w[3]))
    }
    /// lod는 그림이 얼마나 줄어 보이는지(두 배 줄 때마다 1)
    fn texture(&self, s: f32, t: f32, lod: f32) -> Result<Col, Stop> {
        let (j, last) = (self.j, self.j.lv.len() - 1);
        // 크게 볼 때는 부드럽게, 작게 볼 때는 거칠게 정해 둔 경우에는 갈아타는 자리가 0.5다
        let turn = if j.mag == 0x2601 && matches!(j.min, 0x2700 | 0x2702) { 0.5 } else { 0.0 };
        if lod <= turn {
            return self.sample(j.lv[0], s, t, j.mag == 0x2601);
        }
        let smooth = j.min & 1 == 1;
        match j.min {
            0x2700 | 0x2701 => {
                let l = if lod <= 0.5 { 0 } else { ((lod + 0.5).ceil() as usize - 1).min(last) };
                self.sample(j.lv[l], s, t, smooth)
            }
            0x2702 | 0x2703 => {
                let l = (lod as usize).min(last);
                let a = self.sample(j.lv[l], s, t, smooth)?;
                if l == last {
                    return Ok(a);
                }
                let (b, f) = (self.sample(j.lv[l + 1], s, t, smooth)?, lod - l as f32);
                Ok(std::array::from_fn(|i| a[i] + (b[i] - a[i]) * f))
            }
            _ => self.sample(j.lv[0], s, t, smooth),
        }
    }
    /// 원래 색에 그림을 입힌다
    fn dress(&self, c: Col, t: Col) -> Col {
        let (rgb, alpha) = (self.j.base != 0x1906, !matches!(self.j.base, 0x1907 | 0x1909));
        let e = self.j.env_col;
        let mix = |i: usize| match self.j.env {
            0x1E01 => t[i],
            0x2101 => c[i] + (t[i] - c[i]) * if alpha { t[3] } else { 1.0 },
            0xBE2 => c[i] + (e[i] - c[i]) * t[i],
            _ => c[i] * t[i],
        };
        let a = match self.j.env {
            _ if !alpha => c[3],
            0x1E01 => t[3],
            0x2101 => c[3],
            0xBE2 if self.j.base == 0x8049 => c[3] + (e[3] - c[3]) * t[3],
            _ => c[3] * t[3],
        };
        if rgb { [mix(0), mix(1), mix(2), a] } else { [c[0], c[1], c[2], a] }
    }
    /// 점 하나를 견주고 섞어서 칠한다
    fn dot(&mut self, x: i32, y: i32, z: f32, c: Col, tex: Option<(f32, f32, f32)>, fog: f32) -> Result<(), Stop> {
        let j = self.j;
        let i = ((y - self.b.y0) * (self.b.x1 - self.b.x0) + x - self.b.x0) as usize;
        let z = (z.clamp(0.0, 1.0) as f64 * 16777215.0) as u32;
        // 그림을 입혀도 투명 견주기가 없으면 깊이에서 떨어질 점은 그림을 읽지 않아도 된다
        let early = j.flags & (STENCIL | ALPHA) == 0;
        if early && j.flags & DEPTH != 0 && !passes(j.zfunc, z, self.b.depth[i] >> 8) {
            return Ok(());
        }
        let mut c = c;
        if let Some((s, t, lod)) = tex {
            c = self.dress(c, self.texture(s, t, lod)?);
        }
        if j.flags & FOG != 0 {
            for k in 0..3 {
                c[k] = c[k] * fog + j.fog_col[k] * (1.0 - fog);
            }
        }
        if j.flags & ALPHA != 0 && !passes(j.afunc, c[3], j.aref) {
            return Ok(());
        }
        if j.flags & (STENCIL | DEPTH) != 0 {
            let old = self.b.depth[i];
            let (mut new, mut ok) = (old, true);
            let deep = j.flags & DEPTH == 0 || passes(j.zfunc, z, old >> 8);
            if j.flags & STENCIL != 0 {
                let [f, r, m, w, fail, zfail, pass] = j.st;
                ok = passes(f, r & m & 255, old & m & 255);
                let v = stencil_op(if !ok { fail } else if !deep { zfail } else { pass }, old & 255, r);
                new = new & !(w & 255) | v & w & 255;
            }
            ok &= deep;
            if ok && j.flags & ZWRITE != 0 {
                new = new & 255 | z << 8;
            }
            if new != old {
                self.b.depth[i] = new;
                self.b.mark(y, 1, x);
            }
            if !ok {
                return Ok(());
            }
        }
        let old = self.b.color[i];
        let mut out = join(c);
        if j.flags & LOGIC != 0 {
            out = logic(j.logic & 15, out, old);
        } else if j.flags & BLEND != 0 {
            let (s, d) = (c.map(|v| v.clamp(0.0, 1.0)), split(old));
            // 아래 16비트는 색, 위 16비트는 투명한 정도에 쓰는 방식이다
            let pick = |f: u32| {
                let c = factor(f & 0xffff, s, d);
                if f & 0xffff == f >> 16 { c } else { [c[0], c[1], c[2], factor(f >> 16, s, d)[3]] }
            };
            let (a, b) = (pick(j.src), pick(j.dst));
            out = join(std::array::from_fn(|k| match j.logic >> if k < 3 { 8 } else { 12 } & 15 {
                1 => s[k].min(d[k]),
                2 => s[k].max(d[k]),
                3 => s[k] * a[k] - d[k] * b[k],
                4 => d[k] * b[k] - s[k] * a[k],
                _ => s[k] * a[k] + d[k] * b[k],
            }));
        }
        let new = old & !j.cmask | out & j.cmask;
        if new != old {
            self.b.color[i] = new;
            self.b.mark(y, 0, x);
        }
        Ok(())
    }
    /// 1/w로 나눠 둔 값들에서 그 자리의 진짜 값을 되찾는다
    fn at(&self, v: &Spot, dx: &Spot, dy: &Spot) -> (Col, Option<(f32, f32, f32)>, f32) {
        let w = 1.0 / v[3];
        let c = [v[4] * w, v[5] * w, v[6] * w, v[7] * w];
        let tex = (self.j.flags & TEX != 0).then(|| {
            let q = 1.0 / if v[10] == 0.0 { 1.0 } else { v[10] };
            let (s, t, l) = (v[8] * q, v[9] * q, self.j.lv[0]);
            let slope = |d: &Spot| (((d[8] - s * d[10]) * q * l.w as f32).powi(2) + ((d[9] - t * d[10]) * q * l.h as f32).powi(2)).max(1e-20);
            (s, t, 0.5 * slope(dx).max(slope(dy)).log2())
        });
        (c, tex, v[11] * w)
    }
    fn triangle(&mut self, p: [Spot; 3], holes: Option<&[u8]>) -> Result<(), Stop> {
        let [a, b, c] = p;
        let area = (b[0] - a[0]) as f64 * (c[1] - a[1]) as f64 - (b[1] - a[1]) as f64 * (c[0] - a[0]) as f64;
        if area == 0.0 || !area.is_finite() {
            return Ok(());
        }
        // x, y로 한 칸 갈 때마다 값이 얼마나 바뀌나
        let (e1, e2): (Spot, Spot) = (std::array::from_fn(|i| b[i] - a[i]), std::array::from_fn(|i| c[i] - a[i]));
        let k = 1.0 / area;
        let dx: Spot = std::array::from_fn(|i| ((e1[i] as f64 * e2[1] as f64 - e2[i] as f64 * e1[1] as f64) * k) as f32);
        let dy: Spot = std::array::from_fn(|i| ((e2[i] as f64 * e1[0] as f64 - e1[i] as f64 * e2[0] as f64) * k) as f32);
        let top = p.iter().map(|v| v[1]).fold(f32::MAX, f32::min);
        let bot = p.iter().map(|v| v[1]).fold(f32::MIN, f32::max);
        for y in ((top - 0.5).ceil() as i32).max(self.b.y0)..((bot - 0.5).ceil() as i32).min(self.b.y1) {
            let cy = y as f32 + 0.5;
            // 이 줄이 세모의 변들과 만나는 자리. 맞붙은 세모와 겹치거나 틈이 나지 않게 왼쪽 끝은 넣고 오른쪽 끝은 뺀다.
            let (mut l, mut r) = (f64::MAX, f64::MIN);
            for (u, v) in [(&a, &b), (&b, &c), (&c, &a)] {
                let (u, v) = if u[1] <= v[1] { (u, v) } else { (v, u) };
                if u[1] <= cy && cy < v[1] {
                    let at = u[0] as f64 + (cy - u[1]) as f64 * (v[0] - u[0]) as f64 / (v[1] - u[1]) as f64;
                    l = l.min(at);
                    r = r.max(at);
                }
            }
            if l >= r {
                continue;
            }
            let (from, to) = (((l - 0.5).ceil() as i32).max(self.b.x0), ((r - 0.5).ceil() as i32).min(self.b.x1));
            let start: Spot = std::array::from_fn(|i| a[i] + dy[i] * (cy - a[1]) + dx[i] * (from as f32 + 0.5 - a[0]));
            for x in from..to {
                if let Some(h) = holes {
                    // 구멍 무늬는 창의 왼쪽 아래에서 센다
                    let row = (self.x_height() - 1 - y).rem_euclid(32) as usize;
                    if h[row * 4 + (x as usize & 31) / 8] >> (7 - (x & 7)) & 1 == 0 {
                        continue;
                    }
                }
                let step = (x - from) as f32;
                let v: Spot = std::array::from_fn(|i| start[i] + dx[i] * step);
                if self.j.flags & DEPTH != 0 && self.j.flags & (STENCIL | ALPHA) == 0 {
                    // 가려진 점은 색을 셈하지도 않는다
                    let i = ((y - self.b.y0) * (self.b.x1 - self.b.x0) + x - self.b.x0) as usize;
                    if !passes(self.j.zfunc, (v[2].clamp(0.0, 1.0) as f64 * 16777215.0) as u32, self.b.depth[i] >> 8) {
                        continue;
                    }
                }
                let (c, tex, fog) = self.at(&v, &dx, &dy);
                self.dot(x, y, v[2], c, tex, fog)?;
            }
        }
        Ok(())
    }
    fn x_height(&self) -> i32 {
        self.j.image[1]
    }
    fn inside(&self, x: i32, y: i32) -> bool {
        x >= self.b.x0 && x < self.b.x1 && y >= self.b.y0 && y < self.b.y1
    }
    fn line(&mut self, a: Spot, b: Spot, count: &mut u32) -> Result<(), Stop> {
        let (dx, dy) = (b[0] - a[0], b[1] - a[1]);
        let wide = dx.abs() >= dy.abs();
        let m = if wide { 0 } else { 1 };
        let len = b[m] - a[m];
        if len == 0.0 || !len.is_finite() {
            return Ok(());
        }
        let (step, none) = (len.signum() as i32, [0.0; 12]);
        // 마지막 점은 빼서 이어진 선이 겹치지 않게 한다
        let (from, to) = if step > 0 { ((a[m] - 0.5).ceil() as i32, (b[m] - 0.5).ceil() as i32) } else { ((a[m] - 0.5).floor() as i32, (b[m] - 0.5).floor() as i32) };
        let thick = (self.j.size + 0.5).max(1.0) as i32;
        let limit = [self.b.x0, self.b.y0, self.b.x1, self.b.y1];
        let mut at = from;
        // 화면 밖의 긴 구간은 건너뛴다
        let skip = if step > 0 { limit[m] - at } else { at - (limit[m + 2] - 1) }.max(0).min((to - from) * step);
        at += skip * step;
        *count += skip.max(0) as u32;
        while at != to && if step > 0 { at < limit[m + 2] } else { at >= limit[m] } {
            let on = self.j.pattern & 0x10000 == 0 || self.j.pattern >> (*count / self.j.factor.max(1) & 15) & 1 == 1;
            *count += 1;
            if on {
                let f = (at as f32 + 0.5 - a[m]) / len;
                let v: Spot = std::array::from_fn(|i| a[i] + (b[i] - a[i]) * f);
                let (c, tex, fog) = self.at(&v, &none, &none);
                let side = (v[1 - m] - (thick - 1) as f32 / 2.0).floor() as i32;
                for k in side..side + thick {
                    let (x, y) = if m == 0 { (at, k) } else { (k, at) };
                    if self.inside(x, y) {
                        self.dot(x, y, v[2], c, tex, fog)?;
                    }
                }
            }
            at += step;
        }
        Ok(())
    }
    fn point(&mut self, p: Spot) -> Result<(), Stop> {
        let n = (self.j.size + 0.5).max(1.0) as i32;
        let (l, t) = ((p[0] - (n - 1) as f32 / 2.0).floor() as i32, (p[1] - (n - 1) as f32 / 2.0).floor() as i32);
        let none = [0.0; 12];
        let (c, tex, fog) = self.at(&p, &none, &none);
        for y in t..t + n {
            for x in l..l + n {
                let r = (x as f32 + 0.5 - p[0]).powi(2) + (y as f32 + 0.5 - p[1]).powi(2);
                if self.inside(x, y) && (self.j.flags & ROUND == 0 || n < 3 || r <= (self.j.size / 2.0).powi(2)) {
                    self.dot(x, y, p[2], c, tex, fog)?;
                }
            }
        }
        Ok(())
    }
}

/// 바탕을 한 가지 색, 깊이로 지운다
fn clear(x: &mut Ctx, j: &Job) -> Result<(), Stop> {
    let Some(mut b) = Board::open(x, j, j.clip)? else { return Ok(()) };
    let ends = (b.x0, b.x1 - 1);
    if j.flags & 1 != 0 {
        b.color.iter_mut().for_each(|v| *v = *v & !j.cmask | j.pattern & j.cmask);
        b.hot.iter_mut().for_each(|h| h[0] = ends);
    }
    if j.flags & 6 != 0 {
        let keep = if j.flags & 2 != 0 { 0 } else { !255 } | if j.flags & 4 != 0 { !j.st[3] & 255 } else { 255 };
        b.depth.iter_mut().for_each(|v| *v = *v & keep | j.factor & !keep);
        b.hot.iter_mut().for_each(|h| h[1] = ends);
    }
    b.close(x, j)
}

pub fn paint(x: &mut Ctx) -> R {
    let at = x.a(0)?;
    let mut j = Job::new(&words(x.m.read_bytes(at, 4 * 96)?));
    let height = x.m.read(at + 12, 4)? as i32;
    if j.w <= 0 || j.w > 8192 || height <= 0 || height > 8192 || j.clip[0] < 0 || j.clip[1] < 0 || j.clip[2] > j.w || j.clip[3] > height || j.lv.iter().any(|l| l.w <= 0 || l.h <= 0) || j.flags & TEX != 0 && j.lv.is_empty() && j.kind != 3 {
        return Ok(0);
    }
    if j.kind == 3 {
        clear(x, &j)?;
        return Ok(0);
    }
    let raw = words(x.m.read_bytes(j.spots, 48 * j.n.min(4096))?);
    let mut spots: Vec<Spot> = raw.chunks_exact(12).map(|c| std::array::from_fn(|i| f32::from_bits(c[i]))).collect();
    if spots.is_empty() || spots.iter().any(|s| !s[0].is_finite() || !s[1].is_finite()) {
        return Ok(0);
    }
    if j.kind >= 4 {
        return image(x, &j, spots[0]);
    }
    // 색과 그림 자리는 1/w를 곱해 두어야 화면에서 곧게 이어진다
    for s in &mut spots {
        let k = s[3];
        s[4..].iter_mut().for_each(|v| *v *= k);
    }
    let pad = if j.kind == 0 { 1.0 } else { j.size / 2.0 + 2.0 };
    let low = |i: usize| spots.iter().map(|s| s[i]).fold(f32::MAX, f32::min) - pad;
    let high = |i: usize| spots.iter().map(|s| s[i]).fold(f32::MIN, f32::max) + pad;
    let area = [low(0) as i32, low(1) as i32, high(0) as i32 + 1, high(1) as i32 + 1];
    let Some(b) = Board::open(x, &j, area)? else { return Ok(0) };
    let holes = if j.flags & STIPPLE != 0 { Some(x.m.read_bytes(j.stipple, 128)?) } else { None };
    j.image[1] = height;
    let mut p = Painter { j: &j, x: &*x, b };
    match j.kind {
        0 => {
            for t in spots.chunks_exact(3) {
                p.triangle([t[0], t[1], t[2]], holes.as_deref())?;
            }
        }
        1 => {
            let mut count = 0;
            for (i, l) in spots.chunks_exact(2).enumerate() {
                if i > 0 && spots[2 * i - 1][..2] != l[0][..2] {
                    count = 0; // 이어지지 않은 선은 점선 무늬를 처음부터 센다
                }
                p.line(l[0], l[1], &mut count)?;
            }
        }
        _ => {
            for s in &spots {
                p.point(*s)?;
            }
        }
    }
    let b = p.b;
    b.close(x, &j)?;
    Ok(0)
}
/// 그림이나 한 비트짜리 무늬를 화면에 바로 붙인다. 첫 줄이 맨 아래다.
fn image(x: &mut Ctx, j: &Job, s: Spot) -> R {
    let ([w, h], [zx, zy]) = (j.image, j.zoom);
    if w <= 0 || h <= 0 || w > 8192 || h > 8192 || zx == 0.0 || zy == 0.0 || !zx.is_finite() || !zy.is_finite() {
        return Ok(0);
    }
    let (ex, ey) = (s[0] + w as f32 * zx, s[1] - h as f32 * zy);
    let edge = |v: f32| (v - 0.5).ceil() as i32;
    let area = [edge(s[0].min(ex)), edge(s[1].min(ey)), edge(s[0].max(ex)), edge(s[1].max(ey))];
    let Some(b) = Board::open(x, j, area)? else { return Ok(0) };
    let step = ((w + 7) / 8) as u32;
    let data = x.m.read_bytes(j.bits, if j.kind == 4 { 4 * (w * h) as u32 } else { step * h as u32 })?;
    let mut p = Painter { j, x: &*x, b };
    let tex = (j.flags & TEX != 0).then_some((s[8], s[9], 0.0));
    for y in p.b.y0..p.b.y1 {
        let v = (((s[1] - (y as f32 + 0.5)) / zy) as i32).clamp(0, h - 1);
        for q in p.b.x0..p.b.x1 {
            let u = (((q as f32 + 0.5 - s[0]) / zx) as i32).clamp(0, w - 1);
            let c = if j.kind == 4 {
                let o = 4 * (v * w + u) as usize;
                split(u32::from_le_bytes(data[o..o + 4].try_into().unwrap()))
            } else if data[(v as u32 * step) as usize + u as usize / 8] >> (7 - (u & 7)) & 1 == 1 {
                [s[4], s[5], s[6], s[7]]
            } else {
                continue;
            };
            p.dot(q, y, s[2], c, tex, s[11])?;
        }
    }
    let b = p.b;
    b.close(x, j)?;
    Ok(0)
}
