//! 글꼴 파일(TrueType와 OpenType)에서 글자 하나를 원하는 크기의 농담(0~255)이나 테두리로 꺼낸다. 힌팅은 하지 않는다.
//! 우리 글꼴뿐 아니라 프로그램이 들고 온 글꼴도 읽는다. 그 파일은 가짜 PC의 메모리에 있고 망가져 있을 수 있으니, 벗어난 자리는 0으로 읽는다.
use crate::mem::Mem;

#[derive(Clone, Copy)]
pub enum Src<'a> {
    Own(&'static [u8]),
    /// 가짜 PC의 메모리: 시작 주소와 길이
    Guest(&'a Mem, u32, u32),
}
pub struct Font<'a> {
    b: Src<'a>,
    /// 표들이 적힌 자리(글꼴 여러 개가 든 파일이면 0이 아니다)
    dir: usize,
    glyf: usize,
    loca: usize,
    hmtx: usize,
    cmap: usize,
    /// 글자 표의 형식(0, 4, 6, 12)과, 그림 문자 글꼴인지
    kind: usize,
    pub symbol: bool,
    long: bool,
    metrics: usize,
    pub count: usize,
    cff: Option<Cff>,
    pub em: f32,
    pub ascent: f32,
    pub descent: f32,
}
/// CFF(포스트스크립트 테두리)의 목록들이 놓인 자리
#[derive(Default)]
struct Cff {
    chars: Index,
    global: Index,
    /// 글자 묶음마다의 작은 함수들. 묶음이 하나뿐인 글꼴이 대부분이다
    local: Vec<Index>,
    select: usize,
}
#[derive(Default, Clone, Copy)]
struct Index {
    count: usize,
    off: usize,
    size: usize,
    end: usize,
}
/// 테두리 한 토막. 앞 토막이 끝난 자리에서 잇는다
#[derive(Clone, Copy)]
pub enum Seg {
    Move(P),
    Line(P),
    Quad(P, P),
    Cubic(P, P, P),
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
pub type P = (f32, f32);

const UI: &[u8] = include_bytes!("../assets/fonts/ui.ttf");
const BOLD: &[u8] = include_bytes!("../assets/fonts/bold.ttf");
const MONO: &[u8] = include_bytes!("../assets/fonts/mono.ttf");

/// 0 보통, 1 굵게, 2 고정폭
pub fn face(i: u32) -> Font<'static> {
    Font::new(Src::Own(file(i)), 0).unwrap()
}
pub fn file(i: u32) -> &'static [u8] {
    [UI, BOLD, MONO][i.min(2) as usize]
}

impl<'a> Font<'a> {
    fn u8(&self, a: usize) -> u8 {
        match self.b {
            Src::Own(b) => b.get(a).copied().unwrap_or(0),
            Src::Guest(m, at, n) => if a < n as usize { m.read8(at.wrapping_add(a as u32)).unwrap_or(0) } else { 0 },
        }
    }
    pub fn u16(&self, a: usize) -> usize {
        (self.u8(a) as usize) << 8 | self.u8(a.wrapping_add(1)) as usize
    }
    fn i16(&self, a: usize) -> i32 {
        self.u16(a) as u16 as i16 as i32
    }
    fn u32(&self, a: usize) -> usize {
        self.u16(a) << 16 | self.u16(a.wrapping_add(2))
    }
    /// 이름표(head, name 등)가 있는 자리. 없으면 0
    pub fn table(&self, t: &[u8; 4]) -> usize {
        (0..self.u16(self.dir + 4)).map(|i| self.dir + 12 + 16 * i).find(|r| (0..4).all(|k| self.u8(r + k) == t[k])).map_or(0, |r| self.u32(r + 8))
    }
    /// 파일 하나에 글꼴이 몇 개 들었나
    pub fn faces(b: Src<'a>) -> usize {
        let f = Font::bare(b, 0);
        if f.u32(0) == 0x74746366 { f.u32(8).min(64) } else { 1 }
    }
    fn bare(b: Src<'a>, dir: usize) -> Font<'a> {
        Font { b, dir, glyf: 0, loca: 0, hmtx: 0, cmap: 0, kind: 0, symbol: false, long: false, metrics: 0, count: 0, cff: None, em: 0.0, ascent: 0.0, descent: 0.0 }
    }
    pub fn new(b: Src<'a>, i: usize) -> Option<Font<'a>> {
        let mut f = Font::bare(b, 0);
        if f.u32(0) == 0x74746366 {
            f.dir = f.u32(12 + 4 * i);
        }
        if ![0x10000, 0x4f54544f, 0x74727565].contains(&f.u32(f.dir)) {
            return None;
        }
        let (head, hhea, maxp, cmap) = (f.table(b"head"), f.table(b"hhea"), f.table(b"maxp"), f.table(b"cmap"));
        (f.glyf, f.loca, f.hmtx) = (f.table(b"glyf"), f.table(b"loca"), f.table(b"hmtx"));
        if head == 0 || hhea == 0 || maxp == 0 || f.hmtx == 0 {
            return None;
        }
        f.long = f.u16(head + 50) == 1;
        f.em = f.u16(head + 18).max(16) as f32;
        (f.ascent, f.descent) = (f.i16(hhea + 4) as f32, -f.i16(hhea + 6) as f32);
        f.metrics = f.u16(hhea + 34).max(1);
        f.count = f.u16(maxp + 4);
        if f.glyf == 0 {
            f.cff = Some(f.open_cff(f.table(b"CFF "))?);
        }
        // 글자 표 여러 개 가운데 가장 넓은 유니코드 표를 고른다. 그림 문자 글꼴(3, 0)은 0xf000부터 번호를 매긴다
        let mut best = 0;
        for i in 0..f.u16(cmap + 2) {
            let r = cmap + 4 + 8 * i;
            let (who, enc, t) = (f.u16(r), f.u16(r + 2), cmap + f.u32(r + 4));
            let kind = f.u16(t);
            let rank = match (who, enc, kind) {
                (3, 10, 12) | (0, 4 | 6, 12) => 5,
                (3, 1, 4 | 12) => 4,
                (0, _, 4 | 12) => 3,
                (3, 0, 4) => 2,
                (_, _, 0 | 4 | 6 | 12) => 1,
                _ => 0,
            };
            if rank > best {
                (best, f.cmap, f.kind, f.symbol) = (rank, t, kind, who == 3 && enc == 0);
            }
        }
        Some(f)
    }
    /// 이 글꼴의 이름(번호 1: 집안 이름, 2: 굵기와 기울기, 4: 전체 이름)
    pub fn name(&self, id: usize) -> Option<String> {
        let t = self.table(b"name");
        if t == 0 {
            return None;
        }
        let text = t + self.u16(t + 4);
        let r = |i: usize| t + 6 + 12 * i;
        let of = |who: usize, lang: usize| (0..self.u16(t + 2)).find(|i| self.u16(r(*i)) == who && self.u16(r(*i) + 6) == id && (lang == 0 || self.u16(r(*i) + 4) == lang));
        let i = of(3, 0x409).or(of(3, 0)).or(of(0, 0)).or(of(1, 0))?;
        let (who, n, at) = (self.u16(r(i)), self.u16(r(i) + 8), text + self.u16(r(i) + 10));
        Some(if who == 1 {
            (0..n).map(|k| self.u8(at + k) as char).collect()
        } else {
            char::decode_utf16((0..n / 2).map(|k| self.u16(at + 2 * k) as u16)).map(|c| c.unwrap_or('?')).collect()
        })
    }
    pub fn index(&self, c: u32) -> usize {
        let g = self.lookup(c as usize);
        if g == 0 && self.symbol && c < 0x100 { self.lookup(0xf000 + c as usize) } else { g }
    }
    fn lookup(&self, c: usize) -> usize {
        let t = self.cmap;
        match self.kind {
            _ if t == 0 => return 0,
            0 => return if c < 256 { self.u8(t + 6 + c) as usize } else { 0 },
            6 => {
                let k = c.wrapping_sub(self.u16(t + 6));
                return if k < self.u16(t + 8) { self.u16(t + 10 + 2 * k) } else { 0 };
            }
            12 => {
                let (mut lo, mut hi) = (0, self.u32(t + 12));
                while lo < hi {
                    let mid = (lo + hi) / 2;
                    if self.u32(t + 16 + 12 * mid + 4) < c { lo = mid + 1 } else { hi = mid }
                }
                let r = t + 16 + 12 * lo;
                return if lo < self.u32(t + 12) && self.u32(r) <= c { self.u32(r + 8) + c - self.u32(r) } else { 0 };
            }
            _ => {}
        }
        if c > 0xffff {
            return 0;
        }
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
    /// 다음 글자까지의 거리(글꼴 단위)
    pub fn advance(&self, g: usize) -> usize {
        self.u16(self.hmtx + 4 * g.min(self.metrics - 1))
    }
    fn outline(&self, g: usize, m: [f32; 6], deep: u32, out: &mut Vec<Seg>) {
        if g >= self.count || deep > 4 || out.len() > 50_000 {
            return;
        }
        if let Some(c) = &self.cff {
            Script { f: self, c, local: self.group(c, g), m, stack: vec![], stems: 0, at: (0.0, 0.0), out, open: false, wide: false, left: 200_000 }.run(c.chars, g, 0);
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
                    (dx, dy) = (self.u8(q) as i8 as f32, self.u8(q + 1) as i8 as f32);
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
                if fl & 0x20 == 0 || out.len() > 50_000 {
                    return;
                }
            }
        }
        let n = n as usize;
        let ends: Vec<usize> = (0..n).map(|i| self.u16(p + 10 + 2 * i)).collect();
        let total = ends.last().map_or(0, |e| e + 1);
        if ends.windows(2).any(|w| w[0] >= w[1]) {
            return; // 망가진 글자
        }
        let mut q = p + 10 + 2 * n;
        q += 2 + self.u16(q);
        let mut fl = vec![];
        while fl.len() < total {
            let f = self.u8(q);
            q += 1;
            fl.push(f);
            if f & 8 != 0 {
                fl.extend(std::iter::repeat_n(f, self.u8(q) as usize));
                q += 1;
            }
        }
        let mut axis = |short: u8, same: u8| {
            let mut v = 0;
            fl.iter().take(total).map(|f| {
                if f & short != 0 {
                    v += if f & same != 0 { self.u8(q) as i32 } else { -(self.u8(q) as i32) };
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
                out.push(Seg::Move(first));
                let mut ctrl: Option<P> = None;
                for i in 0..if s.is_some() { k - 1 } else { k } {
                    let (v, on) = pt(base + i);
                    match (ctrl, on) {
                        (None, true) => out.push(Seg::Line(v)),
                        (None, false) => ctrl = Some(v),
                        (Some(c), true) => {
                            out.push(Seg::Quad(c, v));
                            ctrl = None;
                        }
                        (Some(c), false) => {
                            out.push(Seg::Quad(c, mid(c, v)));
                            ctrl = Some(v);
                        }
                    }
                }
                out.push(ctrl.map_or(Seg::Line(first), |c| Seg::Quad(c, first)));
            }
            from = e + 1;
        }
    }
    /// px: 글자 크기, sx: 가로로 줄이는 비율
    pub fn glyph(&self, c: u32, px: f32, sx: f32) -> Option<Glyph> {
        match self.index(c) {
            0 => None,
            g => Some(self.draw(g, [px * sx, 0.0, 0.0, px])),
        }
    }
    /// 글자 하나의 테두리. m은 글자 크기까지 곱한 2x2 변환이고 y는 위가 +다
    pub fn shape(&self, g: usize, m: [f32; 4]) -> Vec<Seg> {
        let mut v = vec![];
        self.outline(g, [m[0] / self.em, m[1] / self.em, m[2] / self.em, m[3] / self.em, 0.0, 0.0], 0, &mut v);
        v
    }
    pub fn draw(&self, g: usize, m: [f32; 4]) -> Glyph {
        let adv = (self.advance(g) as f32 * (1.0 / self.em) * m[0] * 64.0).round() as i32;
        let e = flat(&self.shape(g, [m[0], -m[1], m[2], -m[3]]));
        let (mut x0, mut y0, mut x1, mut y1) = (f32::MAX, f32::MAX, f32::MIN, f32::MIN);
        for (a, b) in &e {
            for p in [a, b] {
                (x0, y0, x1, y1) = (x0.min(p.0), y0.min(p.1), x1.max(p.0), y1.max(p.1));
            }
        }
        if e.is_empty() {
            return Glyph { adv, left: 0, top: 0, w: 0, h: 0, cover: vec![] };
        }
        // 점의 자리는 1/64칸까지만 뜻이 있다. 셈의 끝자리 때문에 빈 줄이 하나 더 생기지 않게 한다
        let near = |v: f32| (v * 64.0).round() / 64.0;
        let (left, top) = (near(x0).floor() as i32, near(y0).floor() as i32);
        let (w, h) = ((near(x1).ceil() as i32 - left).clamp(1, 2000), (near(y1).ceil() as i32 - top).clamp(1, 2000));
        Glyph { adv, left, top, w, h, cover: fill(&e, left as f32, top as f32, w as usize, h as usize) }
    }

    // ---- CFF ----

    fn index_at(&self, at: usize) -> Index {
        let count = self.u16(at);
        if count == 0 {
            return Index { end: at + 2, ..Default::default() };
        }
        let mut x = Index { count, off: at + 3, size: (self.u8(at + 2) as usize).clamp(1, 4), end: 0 };
        x.end = self.entry(&x, count - 1).1;
        x
    }
    /// 목록의 i번째가 놓인 자리
    fn entry(&self, x: &Index, i: usize) -> (usize, usize) {
        if i >= x.count {
            return (0, 0);
        }
        let o = |i: usize| (0..x.size).fold(0, |v, k| v << 8 | self.u8(x.off + i * x.size + k) as usize);
        let base = x.off + (x.count + 1) * x.size - 1;
        (base + o(i), base + o(i + 1))
    }
    /// 설정 목록에서 한 항목의 숫자들
    fn dict(&self, (mut p, end): (usize, usize), key: u16) -> Vec<f32> {
        let mut v = vec![];
        while p < end {
            let b = self.u8(p) as u16;
            p += 1;
            match b {
                0..=21 => {
                    let k = if b == 12 { p += 1; 0xc00 | self.u8(p - 1) as u16 } else { b };
                    if k == key {
                        return v;
                    }
                    v.clear();
                }
                28 => { v.push(self.i16(p) as f32); p += 2 }
                29 => { v.push(self.u32(p) as u32 as i32 as f32); p += 4 }
                30 => {
                    let mut t = String::new();
                    'r: while p < end {
                        let b = self.u8(p);
                        p += 1;
                        for n in [b >> 4, b & 15] {
                            match n {
                                0..=9 => t.push((b'0' + n) as char),
                                10 => t.push('.'),
                                11 => t.push('E'),
                                12 => t.push_str("E-"),
                                14 => t.push('-'),
                                _ => break 'r,
                            }
                        }
                    }
                    v.push(t.parse().unwrap_or(0.0));
                }
                32..=246 => v.push(b as f32 - 139.0),
                247..=250 => { v.push((b as f32 - 247.0) * 256.0 + self.u8(p) as f32 + 108.0); p += 1 }
                251..=254 => { v.push(-(b as f32 - 251.0) * 256.0 - self.u8(p) as f32 - 108.0); p += 1 }
                _ => {}
            }
        }
        vec![]
    }
    fn open_cff(&self, at: usize) -> Option<Cff> {
        if at == 0 {
            return None;
        }
        let names = self.index_at(at + self.u8(at + 2) as usize);
        let tops = self.index_at(names.end);
        let global = self.index_at(self.index_at(tops.end).end);
        let top = self.entry(&tops, 0);
        let one = |d, k| self.dict(d, k).first().map(|v| *v as usize);
        let private = |d| match self.dict(d, 18)[..] {
            [n, o, ..] => {
                let p = at + o as usize;
                one((p, p + n as usize), 19).map_or(Index::default(), |s| self.index_at(p + s))
            }
            _ => Index::default(),
        };
        let chars = self.index_at(at + one(top, 17)?);
        Some(match one(top, 0xc24) {
            Some(fd) => {
                let fd = self.index_at(at + fd);
                Cff { chars, global, local: (0..fd.count.min(256)).map(|i| private(self.entry(&fd, i))).collect(), select: at + one(top, 0xc25)? }
            }
            None => Cff { chars, global, local: vec![private(top)], select: 0 },
        })
    }
    /// 글자가 속한 묶음의 작은 함수들
    fn group(&self, c: &Cff, g: usize) -> Index {
        let s = c.select;
        let i = match self.u8(s) {
            _ if s == 0 => 0,
            0 => self.u8(s + 1 + g) as usize,
            _ => (0..self.u16(s + 1)).map(|i| s + 3 + 3 * i).find(|r| self.u16(r + 3) > g).map_or(0, |r| self.u8(r + 2) as usize),
        };
        c.local.get(i).copied().unwrap_or_default()
    }
}

/// CFF의 글자는 작은 그리기 프로그램(Type 2 charstring)이다. 그것을 돌려 테두리를 얻는다.
struct Script<'a, 'b> {
    f: &'a Font<'b>,
    c: &'a Cff,
    local: Index,
    m: [f32; 6],
    stack: Vec<f32>,
    stems: usize,
    at: P,
    out: &'a mut Vec<Seg>,
    open: bool,
    /// 맨 앞에 끼어 있을 수 있는 폭 값을 이미 걸렀나
    wide: bool,
    /// 망가진 글꼴이 끝없이 돌지 못하게 한다
    left: u32,
}
impl Script<'_, '_> {
    fn step(&mut self, dx: f32, dy: f32) -> P {
        self.at = (self.at.0 + dx, self.at.1 + dy);
        let (m, (x, y)) = (self.m, self.at);
        (m[0] * x + m[2] * y + m[4], m[1] * x + m[3] * y + m[5])
    }
    fn start(&mut self, dx: f32, dy: f32) {
        let p = self.step(dx, dy);
        self.out.push(Seg::Move(p));
        self.open = true;
    }
    fn line(&mut self, dx: f32, dy: f32) {
        let p = self.step(dx, dy);
        self.out.push(Seg::Line(p));
    }
    fn bend(&mut self, v: [f32; 6]) {
        let (a, b, c) = (self.step(v[0], v[1]), self.step(v[2], v[3]), self.step(v[4], v[5]));
        self.out.push(Seg::Cubic(a, b, c));
    }
    /// 폭 값은 첫 명령의 인자 앞에 하나 더 붙어 있다
    fn width(&mut self, more: bool) {
        if !self.wide && more && !self.stack.is_empty() {
            self.stack.remove(0);
        }
        self.wide = true;
    }
    /// 글자가 끝났으면 false
    fn run(&mut self, list: Index, i: usize, deep: u32) -> bool {
        let (mut p, end) = self.f.entry(&list, i);
        while p < end && self.left > 0 {
            self.left -= 1;
            let b = self.f.u8(p);
            p += 1;
            match b {
                28 => { self.stack.push(self.f.i16(p) as f32); p += 2 }
                32..=246 => self.stack.push(b as f32 - 139.0),
                247..=250 => { self.stack.push((b as f32 - 247.0) * 256.0 + self.f.u8(p) as f32 + 108.0); p += 1 }
                251..=254 => { self.stack.push(-(b as f32 - 251.0) * 256.0 - self.f.u8(p) as f32 - 108.0); p += 1 }
                255 => { self.stack.push(self.f.u32(p) as u32 as i32 as f32 / 65536.0); p += 4 }
                10 | 29 => {
                    let l = if b == 10 { self.local } else { self.c.global };
                    let bias = if l.count < 1240 { 107 } else if l.count < 33900 { 1131 } else { 32768 };
                    let n = self.stack.pop().unwrap_or(0.0) as i32 + bias;
                    if deep > 10 || n < 0 || !self.run(l, n as usize, deep + 1) {
                        return false;
                    }
                }
                11 => return true,
                14 => {
                    return false;
                }
                1 | 3 | 18 | 23 | 19 | 20 => {
                    self.width(self.stack.len() % 2 == 1);
                    self.stems += self.stack.len() / 2;
                    self.stack.clear();
                    if b == 19 || b == 20 {
                        p += self.stems.div_ceil(8);
                    }
                }
                _ => {
                    match b {
                        21 => self.width(self.stack.len() > 2),
                        4 | 22 => self.width(self.stack.len() > 1),
                        _ => {}
                    }
                    let v = std::mem::take(&mut self.stack);
                    let g = |i: usize| v.get(i).copied().unwrap_or(0.0);
                    if !self.open && !matches!(b, 21 | 22 | 4) {
                        continue;
                    }
                    let n = v.len();
                    let six = |i: usize| [g(i), g(i + 1), g(i + 2), g(i + 3), g(i + 4), g(i + 5)];
                    match b {
                        21 => self.start(g(0), g(1)),
                        22 => self.start(g(0), 0.0),
                        4 => self.start(0.0, g(0)),
                        5 => (0..n / 2).for_each(|i| self.line(g(2 * i), g(2 * i + 1))),
                        6 | 7 => (0..n).for_each(|i| if (i % 2 == 0) == (b == 6) { self.line(g(i), 0.0) } else { self.line(0.0, g(i)) }),
                        8 => (0..n / 6).for_each(|i| self.bend(six(6 * i))),
                        24 => {
                            let k = n.saturating_sub(2) / 6;
                            (0..k).for_each(|i| self.bend(six(6 * i)));
                            self.line(g(6 * k), g(6 * k + 1));
                        }
                        25 => {
                            let k = n.saturating_sub(6) / 2;
                            (0..k).for_each(|i| self.line(g(2 * i), g(2 * i + 1)));
                            self.bend(six(2 * k));
                        }
                        26 | 27 => {
                            let o = n % 4;
                            for i in 0..n / 4 {
                                let (q, x) = (o + 4 * i, if i == 0 && o > 0 { g(0) } else { 0.0 });
                                self.bend(if b == 26 { [x, g(q), g(q + 1), g(q + 2), 0.0, g(q + 3)] } else { [g(q), x, g(q + 1), g(q + 2), g(q + 3), 0.0] });
                            }
                        }
                        30 | 31 => {
                            for i in 0..n / 4 {
                                let (q, z) = (4 * i, if i + 1 == n / 4 && n % 4 > 0 { g(n - 1) } else { 0.0 });
                                self.bend(if (b == 31) == (i % 2 == 0) { [g(q), 0.0, g(q + 1), g(q + 2), z, g(q + 3)] } else { [0.0, g(q), g(q + 1), g(q + 2), g(q + 3), z] });
                            }
                        }
                        12 => {
                            let k = self.f.u8(p);
                            p += 1;
                            match k {
                                34 => { // hflex
                                    self.bend([g(0), 0.0, g(1), g(2), g(3), 0.0]);
                                    self.bend([g(4), 0.0, g(5), -g(2), g(6), 0.0]);
                                }
                                35 => (0..2).for_each(|i| self.bend(six(6 * i))),
                                36 => { // hflex1
                                    self.bend([g(0), g(1), g(2), g(3), g(4), 0.0]);
                                    self.bend([g(5), 0.0, g(6), g(7), g(8), -(g(1) + g(3) + g(7))]);
                                }
                                37 => { // flex1: 마지막 값은 더 많이 움직인 쪽의 것이다
                                    let (dx, dy) = (g(0) + g(2) + g(4) + g(6) + g(8), g(1) + g(3) + g(5) + g(7) + g(9));
                                    self.bend(six(0));
                                    let e = if dx.abs() > dy.abs() { (g(10), -dy) } else { (-dx, g(10)) };
                                    self.bend([g(6), g(7), g(8), g(9), e.0, e.1]);
                                }
                                _ => {}
                            }
                        }
                        _ => {}
                    }
                }
            }
        }
        true
    }
}

/// 곡선을 짧은 선분으로 편다. 끊긴 테두리는 처음 자리로 이어 닫는다
fn flat(v: &[Seg]) -> Vec<(P, P)> {
    let mut out = vec![];
    let (mut cur, mut first) = ((0.0, 0.0), (0.0, 0.0));
    for s in v {
        match *s {
            Seg::Move(p) => {
                if cur != first {
                    out.push((cur, first));
                }
                (cur, first) = (p, p);
            }
            Seg::Line(p) => {
                out.push((cur, p));
                cur = p;
            }
            Seg::Quad(c, p) => {
                curve(cur, c, p, &mut out);
                cur = p;
            }
            Seg::Cubic(a, b, p) => {
                let at = |t: f32| {
                    let k = 1.0 - t;
                    let w = [k * k * k, 3.0 * k * k * t, 3.0 * k * t * t, t * t * t];
                    (w[0] * cur.0 + w[1] * a.0 + w[2] * b.0 + w[3] * p.0, w[0] * cur.1 + w[1] * a.1 + w[2] * b.1 + w[3] * p.1)
                };
                let mut from = cur;
                for i in 1..=8 {
                    let q = if i == 8 { p } else { at(i as f32 / 8.0) };
                    out.push((from, q));
                    from = q;
                }
                cur = p;
            }
        }
    }
    if cur != first {
        out.push((cur, first));
    }
    out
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

