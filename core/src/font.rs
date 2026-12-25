//! TrueType 글꼴에서 글자 하나를 원하는 크기의 농담(0~255)으로 그린다. 힌팅은 하지 않는다.

pub struct Font {
    b: &'static [u8],
    glyf: usize,
    loca: usize,
    hmtx: usize,
    cmap: usize,
    long: bool,
    metrics: usize,
    count: usize,
    pub em: f32,
    pub ascent: f32,
    pub descent: f32,
}
pub struct Glyph {
    /// 다음 글자까지의 거리(1/64 픽셀)
    pub adv: i32,
    /// 기준선 위의 시작 자리에서 그림 왼쪽 위까지
    pub left: i32,
    pub top: i32,
    pub w: i32,
    pub h: i32,
    pub cover: Vec<u8>,
}
type P = (f32, f32);

const UI: &[u8] = include_bytes!("../assets/fonts/ui.ttf");
const BOLD: &[u8] = include_bytes!("../assets/fonts/bold.ttf");
const MONO: &[u8] = include_bytes!("../assets/fonts/mono.ttf");

/// 0 보통, 1 굵게, 2 고정폭
pub fn face(i: u32) -> Font {
    Font::new([UI, BOLD, MONO][i.min(2) as usize])
}

impl Font {
    fn u16(&self, a: usize) -> usize {
        self.b.get(a..a + 2).map_or(0, |b| u16::from_be_bytes([b[0], b[1]]) as usize)
    }
    fn i16(&self, a: usize) -> i32 {
        self.u16(a) as u16 as i16 as i32
    }
    fn u32(&self, a: usize) -> usize {
        self.u16(a) << 16 | self.u16(a + 2)
    }
    fn new(b: &'static [u8]) -> Font {
        let mut f = Font { b, glyf: 0, loca: 0, hmtx: 0, cmap: 0, long: false, metrics: 0, count: 0, em: 0.0, ascent: 0.0, descent: 0.0 };
        let find = |f: &Font, t: &[u8]| (0..f.u16(4)).map(|i| 12 + 16 * i).find(|r| &b[*r..r + 4] == t).map_or(0, |r| f.u32(r + 8));
        let (head, hhea, maxp, cmap) = (find(&f, b"head"), find(&f, b"hhea"), find(&f, b"maxp"), find(&f, b"cmap"));
        (f.glyf, f.loca, f.hmtx) = (find(&f, b"glyf"), find(&f, b"loca"), find(&f, b"hmtx"));
        f.long = f.u16(head + 50) == 1;
        f.em = f.u16(head + 18) as f32;
        (f.ascent, f.descent) = (f.i16(hhea + 4) as f32, -f.i16(hhea + 6) as f32);
        f.metrics = f.u16(hhea + 34);
        f.count = f.u16(maxp + 4);
        // 유니코드 표 가운데 형식 4
        f.cmap = (0..f.u16(cmap + 2)).map(|i| cmap + f.u32(cmap + 8 + 8 * i)).find(|t| f.u16(*t) == 4).unwrap_or(0);
        f
    }
    pub fn index(&self, c: u32) -> usize {
        if c > 0xffff || self.cmap == 0 {
            return 0;
        }
        let (t, c) = (self.cmap, c as usize);
        let n = self.u16(t + 6) / 2;
        let (end, start) = (t + 14, t + 16 + 2 * n);
        // 끝 번호가 순서대로라 반씩 줄여 찾는다
        let (mut lo, mut hi) = (0, n);
        while lo < hi {
            let mid = (lo + hi) / 2;
            if self.u16(end + 2 * mid) < c { lo = mid + 1 } else { hi = mid }
        }
        if lo >= n || self.u16(start + 2 * lo) > c {
            return 0;
        }
        let (delta, range) = (self.u16(start + 2 * n + 2 * lo), start + 4 * n + 2 * lo);
        let g = match self.u16(range) {
            0 => c,
            r => match self.u16(range + r + 2 * (c - self.u16(start + 2 * lo))) {
                0 => return 0,
                g => g,
            },
        };
        (g + delta) & 0xffff
    }
    fn outline(&self, g: usize, m: [f32; 6], deep: u32, out: &mut Vec<(P, P)>) {
        if g >= self.count || deep > 4 {
            return;
        }
        let at = |i: usize| if self.long { self.u32(self.loca + 4 * i) } else { 2 * self.u16(self.loca + 2 * i) };
        if at(g) == at(g + 1) {
            return;
        }
        let p = self.glyf + at(g);
        let n = self.i16(p);
        let go = |x: f32, y: f32| (m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5]);
        if n < 0 {
            // 다른 글자를 모아 만든 글자
            let mut q = p + 10;
            loop {
                let (fl, sub) = (self.u16(q), self.u16(q + 2));
                q += 4;
                let (dx, dy);
                if fl & 1 != 0 {
                    (dx, dy) = (self.i16(q) as f32, self.i16(q + 2) as f32);
                    q += 4;
                } else {
                    (dx, dy) = (self.b[q] as i8 as f32, self.b[q + 1] as i8 as f32);
                    q += 2;
                }
                let f = |a: usize| self.i16(a) as f32 / 16384.0;
                let mut k = [1.0, 0.0, 0.0, 1.0];
                if fl & 8 != 0 {
                    (k[0], k[3]) = (f(q), f(q));
                    q += 2;
                } else if fl & 0x40 != 0 {
                    (k[0], k[3]) = (f(q), f(q + 2));
                    q += 4;
                } else if fl & 0x80 != 0 {
                    k = [f(q), f(q + 2), f(q + 4), f(q + 6)];
                    q += 8;
                }
                let o = go(dx, dy);
                let mul = |a: f32, b: f32| (m[0] * a + m[2] * b, m[1] * a + m[3] * b);
                let (a, b) = (mul(k[0], k[1]), mul(k[2], k[3]));
                self.outline(sub, [a.0, a.1, b.0, b.1, o.0, o.1], deep + 1, out);
                if fl & 0x20 == 0 {
                    return;
                }
            }
        }
        let n = n as usize;
        let ends: Vec<usize> = (0..n).map(|i| self.u16(p + 10 + 2 * i)).collect();
        let total = ends.last().map_or(0, |e| e + 1);
        let mut q = p + 10 + 2 * n;
        q += 2 + self.u16(q);
        let mut fl = vec![];
        while fl.len() < total {
            let f = self.b[q];
            q += 1;
            fl.push(f);
            if f & 8 != 0 {
                fl.extend(std::iter::repeat_n(f, self.b[q] as usize));
                q += 1;
            }
        }
        let mut axis = |short: u8, same: u8| {
            let mut v = 0;
            fl.iter().take(total).map(|f| {
                if f & short != 0 {
                    v += if f & same != 0 { self.b[q] as i32 } else { -(self.b[q] as i32) };
                    q += 1;
                } else if f & same == 0 {
                    v += self.i16(q);
                    q += 2;
                }
                v as f32
            }).collect::<Vec<f32>>()
        };
        let xs = axis(2, 16);
        let ys = axis(4, 32);
        let mut from = 0;
        for e in ends {
            let k = e + 1 - from;
            if k >= 2 {
                let pt = |i: usize| (go(xs[from + i % k], ys[from + i % k]), fl[from + i % k] & 1 != 0);
                let mid = |a: P, b: P| ((a.0 + b.0) / 2.0, (a.1 + b.1) / 2.0);
                // 곡선 위의 점에서 시작한다
                let s = (0..k).find(|i| pt(*i).1);
                let (first, base) = s.map_or_else(|| (mid(pt(0).0, pt(k - 1).0), 0), |i| (pt(i).0, i + 1));
                let (mut cur, mut ctrl): (P, Option<P>) = (first, None);
                for i in 0..if s.is_some() { k - 1 } else { k } {
                    let (v, on) = pt(base + i);
                    match (ctrl, on) {
                        (None, true) => {
                            out.push((cur, v));
                            cur = v;
                        }
                        (None, false) => ctrl = Some(v),
                        (Some(c), true) => {
                            curve(cur, c, v, out);
                            (cur, ctrl) = (v, None);
                        }
                        (Some(c), false) => {
                            let h = mid(c, v);
                            curve(cur, c, h, out);
                            (cur, ctrl) = (h, Some(v));
                        }
                    }
                }
                match ctrl {
                    Some(c) => curve(cur, c, first, out),
                    None => out.push((cur, first)),
                }
            }
            from = e + 1;
        }
    }
    /// px: 글자 크기, sx: 가로로 줄이는 비율
    pub fn glyph(&self, c: u32, px: f32, sx: f32) -> Option<Glyph> {
        let g = self.index(c);
        if g == 0 {
            return None;
        }
        let s = px / self.em;
        let adv = self.u16(self.hmtx + 4 * g.min(self.metrics - 1)) as f32 * s * sx;
        let mut e = vec![];
        self.outline(g, [s * sx, 0.0, 0.0, -s, 0.0, 0.0], 0, &mut e);
        let (mut x0, mut y0, mut x1, mut y1) = (f32::MAX, f32::MAX, f32::MIN, f32::MIN);
        for (a, b) in &e {
            for p in [a, b] {
                (x0, y0, x1, y1) = (x0.min(p.0), y0.min(p.1), x1.max(p.0), y1.max(p.1));
            }
        }
        let adv = (adv * 64.0).round() as i32;
        if e.is_empty() {
            return Some(Glyph { adv, left: 0, top: 0, w: 0, h: 0, cover: vec![] });
        }
        let (left, top) = (x0.floor() as i32, y0.floor() as i32);
        let (w, h) = ((x1.ceil() as i32 - left).clamp(1, 1000), (y1.ceil() as i32 - top).clamp(1, 1000));
        Some(Glyph { adv, left, top, w, h, cover: fill(&e, left as f32, top as f32, w as usize, h as usize) })
    }
}

fn curve(a: P, c: P, b: P, out: &mut Vec<(P, P)>) {
    let far = (a.0 - 2.0 * c.0 + b.0).abs().max((a.1 - 2.0 * c.1 + b.1).abs());
    let n = (1.0 + (far * 3.0).sqrt()).min(16.0) as usize;
    let mut from = a;
    for i in 1..=n {
        let t = i as f32 / n as f32;
        let k = 1.0 - t;
        let p = (k * k * a.0 + 2.0 * k * t * c.0 + t * t * b.0, k * k * a.1 + 2.0 * k * t * c.1 + t * t * b.1);
        out.push((from, p));
        from = p;
    }
}

/// 선분마다 지나간 칸에 덮은 넓이의 변화를 적고, 왼쪽부터 더해 농담을 얻는다.
fn fill(e: &[(P, P)], ox: f32, oy: f32, w: usize, h: usize) -> Vec<u8> {
    let mut acc = vec![0f32; w * h + 2];
    for (a, b) in e {
        let (dir, a, b) = if a.1 < b.1 { (1.0, a, b) } else { (-1.0, b, a) };
        if a.1 == b.1 {
            continue;
        }
        let slope = (b.0 - a.0) / (b.1 - a.1);
        let (y0, y1) = (a.1 - oy, b.1 - oy);
        let mut x = a.0 - ox;
        for y in y0.max(0.0) as usize..(y1.ceil() as usize).min(h) {
            let dy = (y as f32 + 1.0).min(y1) - (y as f32).max(y0);
            let next = x + slope * dy;
            let d = dy * dir;
            let (l, r) = if x < next { (x, next) } else { (next, x) };
            let (l, r) = (l.clamp(0.0, w as f32), r.clamp(0.0, w as f32));
            let (li, ri) = (l.floor(), r.ceil());
            let at = y * w + li as usize;
            if ri <= li + 1.0 {
                let m = d * (0.5 * (l + r) - li);
                acc[at] += d - m;
                acc[at + 1] += m;
            } else {
                let s = 1.0 / (r - l);
                let f = l - li;
                let a0 = 0.5 * s * (1.0 - f) * (1.0 - f);
                let g = r - ri + 1.0;
                let am = 0.5 * s * g * g;
                acc[at] += d * a0;
                let n = (ri - li) as usize;
                if n == 2 {
                    acc[at + 1] += d * (1.0 - a0 - am);
                } else {
                    let a1 = s * (1.5 - f);
                    acc[at + 1] += d * (a1 - a0);
                    for k in 2..n - 1 {
                        acc[at + k] += d * s;
                    }
                    let a2 = a1 + (n as f32 - 3.0) * s;
                    acc[at + n - 1] += d * (1.0 - a2 - am);
                }
                acc[at + n] += d * am;
            }
            x = next;
        }
    }
    let mut out = Vec::with_capacity(w * h);
    let mut s = 0.0;
    for v in &acc[..w * h] {
        s += v;
        out.push((f32::abs(s).min(1.0) * 255.0 + 0.5) as u8);
    }
    out
}

