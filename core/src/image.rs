//! 그림 파일 읽기: PNG, JPEG, GIF, BMP, ICO.
//! GDI+와 OleLoadPicture가 쓴다. 결과는 언제나 위에서 아래로, 점마다 0xAARRGGBB(투명도를 곱하지 않은 값)다.
//! 망가진 파일은 None으로 답한다. 무엇이 와도 멈추면 안 된다(파일 내용은 믿을 수 없다).

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Kind {
    Gif,
    Png,
    Jpeg,
    Bmp,
    Ico,
}
pub struct Image {
    pub w: usize,
    pub h: usize,
    pub kind: Kind,
    pub alpha: bool,
    pub px: Vec<u32>,
}
/// 한 장이 이보다 크면 읽지 않는다. 머리글의 크기만 부풀린 파일이 메모리를 다 쓰지 못하게 한다.
const MOST: usize = 64 << 20;

fn room(w: usize, h: usize) -> Option<usize> {
    w.checked_mul(h).filter(|n| (1..=MOST).contains(n))
}
pub fn decode(b: &[u8]) -> Option<Image> {
    match b {
        [0x89, b'P', b'N', b'G', ..] => png(b),
        [0xff, 0xd8, ..] => Jpeg::default().read(b),
        [b'G', b'I', b'F', b'8', ..] => gif(b),
        [b'B', b'M', ..] => dib(b.get(14..)?, le32(b, 10).map(|o| (o as usize).wrapping_sub(14)), Kind::Bmp),
        [0, 0, 1 | 2, 0, ..] => ico(b),
        _ => None,
    }
}
fn le16(b: &[u8], i: usize) -> Option<u32> {
    Some(u16::from_le_bytes(b.get(i..i + 2)?.try_into().ok()?) as u32)
}
fn le32(b: &[u8], i: usize) -> Option<u32> {
    Some(u32::from_le_bytes(b.get(i..i + 4)?.try_into().ok()?))
}
fn be16(b: &[u8], i: usize) -> Option<usize> {
    Some(u16::from_be_bytes(b.get(i..i + 2)?.try_into().ok()?) as usize)
}
fn be32(b: &[u8], i: usize) -> Option<usize> {
    Some(u32::from_be_bytes(b.get(i..i + 4)?.try_into().ok()?) as usize)
}
fn rgb(r: u8, g: u8, b: u8) -> u32 {
    0xff00_0000 | (r as u32) << 16 | (g as u32) << 8 | b as u32
}

// ---- 압축 풀기(deflate) ----

struct Bits<'a> {
    b: &'a [u8],
    i: usize,
    v: u32,
    n: u32,
}
impl Bits<'_> {
    fn take(&mut self, n: u32) -> Option<u32> {
        while self.n < n {
            self.v |= (*self.b.get(self.i)? as u32) << self.n;
            self.i += 1;
            self.n += 8;
        }
        let r = self.v & ((1u32 << n) - 1);
        self.v >>= n;
        self.n -= n;
        Some(r)
    }
}
/// 길이별 개수와 기호 차례만 가진 허프만 표
struct Codes {
    count: [u16; 16],
    symbol: Vec<u16>,
}
impl Codes {
    fn new(lens: &[u8]) -> Codes {
        let mut count = [0u16; 16];
        lens.iter().for_each(|l| count[*l as usize] += 1);
        count[0] = 0;
        let mut symbol = vec![];
        for n in 1..16 {
            symbol.extend(lens.iter().enumerate().filter(|(_, l)| **l == n).map(|(i, _)| i as u16));
        }
        Codes { count, symbol }
    }
    fn next(&self, b: &mut Bits) -> Option<u16> {
        let (mut code, mut first, mut at) = (0i32, 0i32, 0i32);
        for n in 1..16 {
            code |= b.take(1)? as i32;
            let c = self.count[n] as i32;
            if code - first < c {
                return self.symbol.get((at + code - first) as usize).copied();
            }
            at += c;
            first = (first + c) << 1;
            code <<= 1;
        }
        None
    }
}
fn inflate(src: &[u8], most: usize) -> Option<Vec<u8>> {
    const LEN: [(u16, u8); 29] = [
        (3, 0), (4, 0), (5, 0), (6, 0), (7, 0), (8, 0), (9, 0), (10, 0), (11, 1), (13, 1), (15, 1), (17, 1), (19, 2), (23, 2), (27, 2), (31, 2), (35, 3), (43, 3), (51, 3), (59, 3),
        (67, 4), (83, 4), (99, 4), (115, 4), (131, 5), (163, 5), (195, 5), (227, 5), (258, 0),
    ];
    let mut b = Bits { b: src, i: 0, v: 0, n: 0 };
    let mut out = vec![];
    loop {
        let last = b.take(1)?;
        let (lit, dist) = match b.take(2)? {
            0 => {
                (b.v, b.n) = (0, 0);
                let n = le16(src, b.i)? as usize;
                out.extend_from_slice(src.get(b.i + 4..b.i + 4 + n)?);
                b.i += 4 + n;
                if last == 1 || out.len() >= most {
                    return Some(out);
                }
                continue;
            }
            1 => {
                let l: Vec<u8> = (0..288).map(|i| if i < 144 { 8 } else if i < 256 { 9 } else if i < 280 { 7 } else { 8 }).collect();
                (Codes::new(&l), Codes::new(&[5; 30]))
            }
            2 => {
                let (nl, nd, nc) = (b.take(5)? as usize + 257, b.take(5)? as usize + 1, b.take(4)? as usize + 4);
                let mut c = [0u8; 19];
                for i in [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15].into_iter().take(nc) {
                    c[i] = b.take(3)? as u8;
                }
                let c = Codes::new(&c);
                let mut l: Vec<u8> = vec![];
                while l.len() < nl + nd {
                    let (v, n) = match c.next(&mut b)? {
                        16 => (*l.last()?, 3 + b.take(2)?),
                        17 => (0, 3 + b.take(3)?),
                        18 => (0, 11 + b.take(7)?),
                        v => (v as u8, 1),
                    };
                    l.extend(std::iter::repeat_n(v, n as usize));
                }
                (Codes::new(&l[..nl]), Codes::new(l.get(nl..nl + nd)?))
            }
            _ => return None,
        };
        loop {
            match lit.next(&mut b)? {
                v @ 0..=255 => out.push(v as u8),
                256 => break,
                v => {
                    let (base, extra) = *LEN.get(v as usize - 257)?;
                    let n = base as usize + b.take(extra as u32)? as usize;
                    let d = dist.next(&mut b)? as u32;
                    if d > 29 {
                        return None;
                    }
                    let e = (d / 2).saturating_sub(1);
                    let far = if d < 4 { d + 1 } else { ((2 + (d & 1)) << e) + 1 + b.take(e)? } as usize;
                    let from = out.len().checked_sub(far)?;
                    for i in from..from + n {
                        out.push(out[i]);
                    }
                }
            }
            if out.len() > most + 258 {
                return Some(out);
            }
        }
        if last == 1 {
            return Some(out);
        }
    }
}

// ---- PNG ----

fn png(b: &[u8]) -> Option<Image> {
    let (mut i, mut data, mut pal, mut clear) = (8, vec![], vec![], vec![]);
    let (w, h, depth, color, lace) = (be32(b, 16)?, be32(b, 20)?, *b.get(24)? as usize, *b.get(25)?, *b.get(28)?);
    let n = room(w, h)?;
    while let Some(len) = be32(b, i) {
        let Some(body) = b.get(i + 8..(i + 8).saturating_add(len)) else { break };
        match &b[i + 4..i + 8] {
            b"IDAT" => data.extend_from_slice(body),
            b"PLTE" => pal = body.chunks_exact(3).map(|c| rgb(c[0], c[1], c[2])).collect(),
            b"tRNS" => clear = body.to_vec(),
            b"IEND" => break,
            _ => {}
        }
        i += 12 + len;
    }
    let ch = match color {
        0 | 3 => 1,
        2 => 3,
        4 => 2,
        6 => 4,
        _ => return None,
    };
    if !matches!(depth, 1 | 2 | 4 | 8 | 16) || depth < 8 && ch > 1 {
        return None;
    }
    if color == 3 {
        pal.iter_mut().zip(&clear).for_each(|(p, a)| *p = *p & 0xff_ffff | (*a as u32) << 24);
    }
    let raw = inflate(data.get(2..)?, n.checked_mul(ch * depth / 8 + 1)? + 8 * h)?;
    let mut px = vec![0u32; n];
    let (bpp, mut at) = ((ch * depth).div_ceil(8), 0);
    // 일곱 번에 나눠 담은 것(interlace)은 (시작, 건너뛰기)만 다른 작은 그림 일곱 장이다
    let passes: &[(usize, usize, usize, usize)] = if lace == 1 { &[(0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2)] } else { &[(0, 0, 1, 1)] };
    for &(x0, y0, dx, dy) in passes {
        if x0 >= w || y0 >= h {
            continue;
        }
        let (pw, ph) = ((w - x0).div_ceil(dx), (h - y0).div_ceil(dy));
        let row = (pw * ch * depth).div_ceil(8);
        let mut up = vec![0u8; row];
        for y in 0..ph {
            let Some(line) = raw.get(at..at + 1 + row) else { return if y > 0 || dx < 8 { Some(Image { w, h, kind: Kind::Png, alpha: true, px }) } else { None } };
            let (how, mut cur) = (line[0], line[1..].to_vec());
            at += 1 + row;
            for i in 0..row {
                let a = if i >= bpp { cur[i - bpp] } else { 0 };
                let (u, c) = (up[i], if i >= bpp { up[i - bpp] } else { 0 });
                let add = match how {
                    1 => a,
                    2 => u,
                    3 => ((a as u16 + u as u16) / 2) as u8,
                    4 => {
                        let p = a as i32 + u as i32 - c as i32;
                        let (pa, pb, pc) = ((p - a as i32).abs(), (p - u as i32).abs(), (p - c as i32).abs());
                        if pa <= pb && pa <= pc { a } else if pb <= pc { u } else { c }
                    }
                    _ => 0,
                };
                cur[i] = cur[i].wrapping_add(add);
            }
            for x in 0..pw {
                let s = |k: usize| -> u32 {
                    let i = x * ch + k;
                    match depth {
                        8 => cur[i] as u32,
                        16 => (cur[2 * i] as u32) << 8 | cur[2 * i + 1] as u32,
                        _ => cur[i * depth / 8] as u32 >> (8 - depth - i * depth % 8) & ((1 << depth) - 1),
                    }
                };
                let full = (1u32 << depth) - 1;
                let v = |k: usize| (s(k) * 255 / full) as u8;
                let key = |k: usize| be16(&clear, 2 * k).map(|v| v as u32);
                px[(y0 + y * dy) * w + x0 + x * dx] = match color {
                    0 => if key(0) == Some(s(0)) { 0 } else { rgb(v(0), v(0), v(0)) },
                    2 => if key(0) == Some(s(0)) && key(1) == Some(s(1)) && key(2) == Some(s(2)) { 0 } else { rgb(v(0), v(1), v(2)) },
                    3 => pal.get(s(0) as usize).copied().unwrap_or(0xff00_0000),
                    4 => rgb(v(0), v(0), v(0)) & 0xff_ffff | (v(1) as u32) << 24,
                    _ => rgb(v(0), v(1), v(2)) & 0xff_ffff | (v(3) as u32) << 24,
                };
            }
            up = cur;
        }
    }
    Some(Image { w, h, kind: Kind::Png, alpha: color >= 4 || !clear.is_empty(), px })
}

// ---- GIF: 첫 장만 ----

fn gif(b: &[u8]) -> Option<Image> {
    let (w, h, f) = (le16(b, 6)? as usize, le16(b, 8)? as usize, *b.get(10)?);
    let mut px = vec![0u32; room(w, h)?];
    let colors = |at: usize, f: u8| -> Option<Vec<u32>> { Some(b.get(at..at + (6 << (f & 7)))?.chunks_exact(3).map(|c| rgb(c[0], c[1], c[2])).collect()) };
    let (mut i, mut pal, mut key) = (13, vec![], None);
    if f & 0x80 != 0 {
        pal = colors(i, f)?;
        i += pal.len() * 3;
    }
    loop {
        match *b.get(i)? {
            0x21 => {
                if b.get(i + 1) == Some(&0xf9) && b.get(i + 3)? & 1 != 0 {
                    key = b.get(i + 6).copied();
                }
                i += 2;
                while *b.get(i)? != 0 {
                    i += 1 + b[i] as usize;
                }
                i += 1;
            }
            0x2c => break,
            _ => return None,
        }
    }
    let (x0, y0, iw, ih, f) = (le16(b, i + 1)? as usize, le16(b, i + 3)? as usize, le16(b, i + 5)? as usize, le16(b, i + 7)? as usize, *b.get(i + 9)?);
    room(iw, ih)?;
    i += 10;
    if f & 0x80 != 0 {
        pal = colors(i, f)?;
        i += pal.len() * 3;
    }
    let min = *b.get(i)? as u32;
    if !(1..=8).contains(&min) {
        return None;
    }
    i += 1;
    let mut data = vec![];
    while let Some(n @ 1..) = b.get(i).map(|n| *n as usize) {
        data.extend_from_slice(&b[i + 1..(i + 1 + n).min(b.len())]);
        i += 1 + n;
    }
    // LZW: 표의 칸은 (앞 칸, 끝 글자, 길이)
    let mut bits = Bits { b: &data, i: 0, v: 0, n: 0 };
    let mut table: Vec<(u16, u8, u16)> = vec![];
    let (clear, mut size, mut last, mut out) = (1u32 << min, min + 1, None::<u32>, Vec::with_capacity(iw * ih));
    let fresh = |t: &mut Vec<(u16, u8, u16)>| {
        t.clear();
        t.extend((0..clear + 2).map(|c| (0, c as u8, 1)));
    };
    fresh(&mut table);
    let mut word = vec![];
    while out.len() < iw * ih {
        let Some(c) = bits.take(size) else { break };
        if c == clear {
            fresh(&mut table);
            (size, last) = (min + 1, None);
            continue;
        }
        if c == clear + 1 {
            break;
        }
        let spell = |t: &[(u16, u8, u16)], mut c: u32, w: &mut Vec<u8>| {
            w.clear();
            loop {
                let (p, v, n) = t[c as usize];
                w.push(v);
                if n == 1 {
                    break;
                }
                c = p as u32;
            }
            w.reverse();
        };
        let known = (c as usize) < table.len();
        let Some(p) = last else {
            if !known {
                return None;
            }
            out.push(c as u8);
            last = Some(c);
            continue;
        };
        spell(&table, if known { c } else { p }, &mut word);
        if !known {
            if c as usize != table.len() {
                return None;
            }
            word.push(word[0]);
        }
        if table.len() < 4096 {
            table.push((p as u16, word[0], table[p as usize].2 + 1));
            if table.len() == 1 << size && size < 12 {
                size += 1;
            }
        }
        out.extend_from_slice(&word);
        last = Some(c);
    }
    let order: Vec<usize> = if f & 0x40 != 0 { [(0, 8), (4, 8), (2, 4), (1, 2)].iter().flat_map(|(s, d)| (*s..ih).step_by(*d)).collect() } else { (0..ih).collect() };
    for (n, y) in order.into_iter().enumerate() {
        for x in 0..iw {
            let Some(c) = out.get(n * iw + x) else { break };
            if Some(*c) != key && x0 + x < w && y0 + y < h {
                px[(y0 + y) * w + x0 + x] = pal.get(*c as usize).copied().unwrap_or(0xff00_0000);
            }
        }
    }
    let alpha = px.iter().any(|p| p >> 24 == 0);
    Some(Image { w, h, kind: Kind::Gif, alpha, px })
}

// ---- BMP와 ICO ----

/// BITMAPINFOHEADER에서 시작하는 그림. bits는 점들이 시작하는 자리(모르면 색표 바로 뒤)
fn dib(b: &[u8], bits: Option<usize>, kind: Kind) -> Option<Image> {
    let head = le32(b, 0)? as usize;
    if head == 12 {
        return None;
    }
    let (w, raw, bpp, comp, used) = (le32(b, 4)? as i32, le32(b, 8)? as i32, le16(b, 14)? as usize, le32(b, 16)?, le32(b, 32)? as usize);
    let h = raw.unsigned_abs() as usize / if kind == Kind::Ico { 2 } else { 1 };
    let w = usize::try_from(w).ok()?;
    let n = room(w, h)?;
    if !matches!(bpp, 1 | 4 | 8 | 16 | 24 | 32) {
        return None;
    }
    let masks = if comp == 3 && head == 40 { 12 } else { 0 };
    let colors = if bpp <= 8 { if used == 0 || used > 256 { 1 << bpp } else { used } } else { 0 };
    let pal: Vec<u32> = (0..colors).map(|i| le32(b, head + masks + 4 * i).map(|c| c | 0xff00_0000)).collect::<Option<_>>()?;
    let at = bits.unwrap_or(head + masks + 4 * colors);
    let mut px = vec![0u32; n];
    if comp == 1 || comp == 2 {
        // 같은 색이 이어지는 만큼을 세어 담은 것(RLE8, RLE4)
        let (mut i, mut x, mut y) = (at, 0, 0);
        let mut set = |x: usize, y: usize, c: u8| {
            if x < w && y < h {
                px[(h - 1 - y) * w + x] = pal.get(c as usize).copied().unwrap_or(0xff00_0000);
            }
        };
        let four = |v: u8, k: usize| if comp == 1 { v } else if k % 2 == 0 { v >> 4 } else { v & 15 };
        while let (Some(&n), Some(&v)) = (b.get(i), b.get(i + 1)) {
            i += 2;
            match (n, v) {
                (0, 0) => (x, y) = (0, y + 1),
                (0, 1) => break,
                (0, 2) => {
                    x += *b.get(i)? as usize;
                    y += *b.get(i + 1)? as usize;
                    i += 2;
                }
                (0, n) => {
                    for k in 0..n as usize {
                        set(x, y, four(*b.get(i + if comp == 1 { k } else { k / 2 })?, k));
                        x += 1;
                    }
                    let bytes = if comp == 1 { n as usize } else { (n as usize).div_ceil(2) };
                    i += bytes.next_multiple_of(2);
                }
                (n, v) => {
                    for k in 0..n as usize {
                        set(x, y, four(v, k));
                        x += 1;
                    }
                }
            }
            if y >= h {
                break;
            }
        }
        return Some(Image { w, h, kind, alpha: false, px });
    }
    let mask = |i: usize, d: u32| if comp == 3 { le32(b, 40 + 4 * i).unwrap_or(0) } else { d };
    let (mr, mg, mb) = if bpp == 16 { (mask(0, 0x7c00), mask(1, 0x3e0), mask(2, 0x1f)) } else { (mask(0, 0xff_0000), mask(1, 0xff00), mask(2, 0xff)) };
    let part = |v: u32, m: u32| if m == 0 { 0 } else { ((v & m) as u64 * 255 / m as u64) as u8 };
    let row = (w * bpp).div_ceil(32) * 4;
    let mut seen = 0;
    for y in 0..h {
        let line = b.get(at + y * row..)?;
        let line = &line[..row.min(line.len())];
        for x in 0..w {
            let c = match bpp {
                32 => {
                    let v = le32(line, 4 * x)?;
                    seen |= v >> 24;
                    rgb(part(v, mr), part(v, mg), part(v, mb)) & 0xff_ffff | v & 0xff00_0000
                }
                24 => {
                    let c = line.get(3 * x..3 * x + 3)?;
                    rgb(c[2], c[1], c[0])
                }
                16 => {
                    let v = le16(line, 2 * x)?;
                    rgb(part(v, mr), part(v, mg), part(v, mb))
                }
                _ => {
                    let i = *line.get(x * bpp / 8)? as usize >> (8 - bpp - x * bpp % 8) & ((1 << bpp) - 1);
                    pal.get(i).copied().unwrap_or(0xff00_0000)
                }
            };
            px[if raw < 0 { y } else { h - 1 - y } * w + x] = c;
        }
    }
    // BMP의 넷째 바이트는 대개 쓰지 않는 칸이다. ICO에서만 투명도로 본다.
    let deep = kind == Kind::Ico && bpp == 32 && seen != 0;
    if bpp == 32 && !deep {
        px.iter_mut().for_each(|p| *p |= 0xff00_0000);
    }
    if kind == Kind::Ico && !deep {
        let (from, line) = (at + row * h, w.div_ceil(32) * 4);
        for (i, p) in px.iter_mut().enumerate() {
            let (x, y) = (i % w, h - 1 - i / w);
            if b.get(from + y * line + x / 8).is_some_and(|v| v >> (7 - x % 8) & 1 == 1) {
                *p = 0;
            }
        }
    }
    Some(Image { w, h, kind, alpha: kind == Kind::Ico, px })
}
/// 여러 크기 가운데 가장 크고 색이 많은 것을 고른다
fn ico(b: &[u8]) -> Option<Image> {
    let n = le16(b, 4)? as usize;
    let side = |v: u8| if v == 0 { 256 } else { v as u32 };
    let best = (0..n).filter_map(|i| b.get(6 + 16 * i..22 + 16 * i)).max_by_key(|e| (side(e[0]), le16(e, 6)))?;
    let (len, at) = (le32(best, 8)? as usize, le32(best, 12)? as usize);
    let one = b.get(at..at.checked_add(len)?.min(b.len()))?;
    if one.starts_with(b"\x89PNG") { png(one).map(|p| Image { kind: Kind::Ico, ..p }) } else { dib(one, None, Kind::Ico) }
}

// ---- JPEG: 순서대로 담은 것과 점점 또렷해지는 것(progressive) ----

#[derive(Default, Clone)]
struct Part {
    id: u8,
    h: usize,
    v: usize,
    q: usize,
    dc: usize,
    ac: usize,
    /// 가로세로로 놓인 8×8 칸의 수(저장된 만큼)
    bw: usize,
    bh: usize,
    coef: Vec<i16>,
    pred: i32,
}
#[derive(Default)]
struct Jpeg {
    w: usize,
    h: usize,
    q: [Vec<u16>; 4],
    huff: [Option<Box<Lens>>; 8],
    parts: Vec<Part>,
    progressive: bool,
    restart: usize,
    eob: u32,
    adobe: Option<u8>,
}
struct Lens {
    /// 길이별로 (첫 부호, 첫 기호의 자리, 개수)
    by: [(i32, usize, i32); 17],
    sym: Vec<u8>,
}
struct Flow<'a> {
    b: &'a [u8],
    i: usize,
    v: u32,
    n: u32,
}
impl Flow<'_> {
    fn bit(&mut self) -> i32 {
        if self.n == 0 {
            let c = self.b.get(self.i).copied().unwrap_or(0);
            if c == 0xff && self.b.get(self.i + 1).is_some_and(|n| *n != 0) {
                self.v = 0; // 표지를 만났다. 남은 자리는 0으로 본다
            } else {
                self.v = c as u32;
                self.i += if c == 0xff { 2 } else { 1 };
            }
            self.n = 8;
        }
        self.n -= 1;
        (self.v >> self.n & 1) as i32
    }
    fn bits(&mut self, n: u32) -> i32 {
        (0..n).fold(0, |a, _| a << 1 | self.bit())
    }
    /// 부호가 있는 값: 첫 비트가 0이면 음수다
    fn signed(&mut self, n: u32) -> i32 {
        if n == 0 {
            return 0;
        }
        let v = self.bits(n);
        if v < 1 << (n - 1) { v - (1 << n) + 1 } else { v }
    }
    fn code(&mut self, t: &Lens) -> Option<u8> {
        let mut c = 0;
        for n in 1..17 {
            c = c << 1 | self.bit();
            let (first, at, count) = t.by[n];
            if c - first < count {
                return t.sym.get(at + (c - first) as usize).copied();
            }
        }
        None
    }
}
const ZIG: [u8; 64] = [
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46,
    53, 60, 61, 54, 47, 55, 62, 63,
];
impl Jpeg {
    fn read(mut self, b: &[u8]) -> Option<Image> {
        let mut i = 2;
        while let Some(&m) = b.get(i + 1) {
            if b[i] != 0xff || m == 0xff || m == 0 {
                i += 1;
                continue;
            }
            if m == 0xd9 {
                break;
            }
            if (0xd0..=0xd8).contains(&m) || m == 1 {
                i += 2;
                continue;
            }
            let len = be16(b, i + 2)?;
            let Some(s) = b.get(i + 4..(i + 2 + len).min(b.len())) else { break };
            i += 2 + len;
            match m {
                0xdb => {
                    let mut k = 0;
                    while let Some(&t) = s.get(k) {
                        let wide = t >> 4 != 0;
                        self.q[t as usize & 3] = vec![0; 64];
                        for z in 0..64 {
                            self.q[t as usize & 3][ZIG[z] as usize] = if wide { be16(s, k + 1 + 2 * z)? as u16 } else { *s.get(k + 1 + z)? as u16 };
                        }
                        k += if wide { 129 } else { 65 };
                    }
                }
                0xc4 => {
                    let mut k = 0;
                    while let Some(&t) = s.get(k) {
                        let counts = s.get(k + 1..k + 17)?;
                        let total: usize = counts.iter().map(|c| *c as usize).sum();
                        let (mut by, mut code, mut at) = ([(0, 0, 0); 17], 0i32, 0);
                        for n in 1..17 {
                            let c = counts[n - 1] as i32;
                            by[n] = (code, at, c);
                            code = (code + c) << 1;
                            at += c as usize;
                        }
                        self.huff[(t >> 4 & 1) as usize * 4 + (t as usize & 3)] = Some(Box::new(Lens { by, sym: s.get(k + 17..k + 17 + total)?.to_vec() }));
                        k += 17 + total;
                    }
                }
                0xc0..=0xc2 => {
                    self.progressive = m == 0xc2;
                    (self.h, self.w) = (be16(s, 1)?, be16(s, 3)?);
                    room(self.w, self.h)?;
                    if s[0] != 8 {
                        return None;
                    }
                    for c in s.get(6..)?.chunks_exact(3).take(s[5] as usize) {
                        let (h, v) = (c[1] as usize >> 4, c[1] as usize & 15);
                        if !(1..=4).contains(&h) || !(1..=4).contains(&v) {
                            return None;
                        }
                        self.parts.push(Part { id: c[0], h, v, q: c[2] as usize & 3, ..Default::default() });
                    }
                    let (mh, mv) = self.most()?;
                    let (mx, my) = (self.w.div_ceil(8 * mh), self.h.div_ceil(8 * mv));
                    for p in &mut self.parts {
                        (p.bw, p.bh) = (mx * p.h, my * p.v);
                        p.coef = vec![0; p.bw * p.bh * 64];
                    }
                }
                0xc3 | 0xc5..=0xcf => return None,
                0xdd => self.restart = be16(s, 0)?,
                0xee if s.starts_with(b"Adobe") => self.adobe = s.get(11).copied(),
                0xda => i = self.scan(b, s, i)?,
                _ => {}
            }
        }
        self.finish()
    }
    fn most(&self) -> Option<(usize, usize)> {
        Some((self.parts.iter().map(|p| p.h).max()?, self.parts.iter().map(|p| p.v).max()?))
    }
    fn scan(&mut self, b: &[u8], s: &[u8], from: usize) -> Option<usize> {
        let n = *s.first()? as usize;
        let mut on = vec![];
        for c in s.get(1..1 + 2 * n)?.chunks_exact(2) {
            let i = self.parts.iter().position(|p| p.id == c[0])?;
            (self.parts[i].dc, self.parts[i].ac) = (c[1] as usize >> 4 & 3, 4 + (c[1] as usize & 3));
            on.push(i);
        }
        let (ss, se, a) = (*s.get(1 + 2 * n)? as usize, *s.get(2 + 2 * n)? as usize, *s.get(3 + 2 * n)?);
        let (ss, se, hi, lo) = if self.progressive { (ss, se.min(63), a as u32 >> 4, a as u32 & 15) } else { (0, 63, 0, 0) };
        let (mh, mv) = self.most()?;
        let mut f = Flow { b, i: from, v: 0, n: 0 };
        // 한 색만 담은 훑기는 그 색의 실제 크기만큼만, 여러 색이면 묶음(MCU) 단위로 간다
        let single = on.len() == 1;
        let (cols, rows) = if single {
            let p = &self.parts[on[0]];
            ((self.w * p.h).div_ceil(8 * mh), (self.h * p.v).div_ceil(8 * mv))
        } else {
            (self.w.div_ceil(8 * mh), self.h.div_ceil(8 * mv))
        };
        self.eob = 0;
        self.parts.iter_mut().for_each(|p| p.pred = 0);
        for m in 0..cols * rows {
            if self.restart > 0 && m > 0 && m % self.restart == 0 {
                f.n = 0;
                while f.i + 1 < b.len() && !(b[f.i] == 0xff && (0xd0..=0xd7).contains(&b[f.i + 1])) {
                    if b[f.i] == 0xff && b[f.i + 1] != 0 && b[f.i + 1] != 0xff {
                        return Some(f.i);
                    }
                    f.i += 1;
                }
                f.i += 2;
                self.eob = 0;
                self.parts.iter_mut().for_each(|p| p.pred = 0);
            }
            let (mx, my) = (m % cols, m / cols);
            for &c in &on {
                let (h, v) = if single { (1, 1) } else { (self.parts[c].h, self.parts[c].v) };
                for k in 0..h * v {
                    let at = ((my * v + k / h) * self.parts[c].bw + mx * h + k % h) * 64;
                    if self.block(&mut f, c, at, ss, se, hi, lo).is_none() {
                        return Some(f.i); // 망가진 곳부터는 지금까지 읽은 것으로 그린다
                    }
                }
            }
        }
        Some(f.i)
    }
    fn block(&mut self, f: &mut Flow, c: usize, at: usize, ss: usize, se: usize, hi: u32, lo: u32) -> Option<()> {
        let p = &mut self.parts[c];
        let z = p.coef.get_mut(at..at + 64)?;
        let mut k = ss;
        if ss == 0 {
            if hi == 0 {
                let t = f.code(self.huff[p.dc].as_ref()?)? as u32;
                p.pred += f.signed(t.min(16));
                z[0] = (p.pred << lo) as i16;
            } else if f.bit() == 1 {
                z[0] |= 1 << lo;
            }
            k = 1;
        }
        if se == 0 {
            return Some(());
        }
        let ac = self.huff[p.ac].as_ref()?;
        if hi == 0 {
            if self.eob > 0 {
                self.eob -= 1;
                return Some(());
            }
            while k <= se {
                let rs = f.code(ac)?;
                let (r, s) = (rs as usize >> 4, rs as u32 & 15);
                if s == 0 {
                    if r < 15 {
                        self.eob = (1 << r) - 1 + if r > 0 { f.bits(r as u32) as u32 } else { 0 };
                        break;
                    }
                    k += 16;
                    continue;
                }
                k += r;
                if k > 63 {
                    return None;
                }
                z[ZIG[k] as usize] = (f.signed(s) << lo) as i16;
                k += 1;
            }
            return Some(());
        }
        // 이미 아는 값의 다음 자릿수를 덧붙이는 훑기
        let bit = 1i16 << lo;
        let refine = |f: &mut Flow, v: &mut i16| {
            if f.bit() == 1 && *v & bit == 0 {
                *v += if *v > 0 { bit } else { -bit };
            }
        };
        if self.eob == 0 {
            while k <= se {
                let rs = f.code(ac)?;
                let (mut r, s) = (rs as i32 >> 4, rs & 15);
                let mut new = 0;
                if s == 0 {
                    if r < 15 {
                        self.eob = (1 << r) + if r > 0 { f.bits(r as u32) as u32 } else { 0 };
                        break;
                    }
                } else {
                    new = if f.bit() == 1 { bit } else { -bit };
                }
                while k <= se {
                    let v = &mut z[ZIG[k] as usize];
                    k += 1;
                    if *v != 0 {
                        refine(f, v);
                    } else {
                        if r == 0 {
                            *v = new;
                            break;
                        }
                        r -= 1;
                    }
                }
            }
        }
        if self.eob > 0 {
            while k <= se {
                let v = &mut z[ZIG[k] as usize];
                if *v != 0 {
                    refine(f, v);
                }
                k += 1;
            }
            self.eob -= 1;
        }
        Some(())
    }
    fn finish(self) -> Option<Image> {
        let (mh, mv) = self.most()?;
        let (w, h) = (self.w, self.h);
        // 코사인 표: c[u][x] = 배율 × cos((2x+1)uπ/16). 결과가 기계마다 같도록 정수로 만든다(12비트).
        const COS: [i32; 32] = {
            let q = [4096, 4017, 3784, 3406, 2896, 2276, 1567, 799, 0];
            let mut t = [0; 32];
            let mut i = 0;
            while i < 32 {
                t[i] = if i <= 8 { q[i] } else if i <= 16 { -q[16 - i] } else if i <= 24 { -q[i - 16] } else { q[32 - i] };
                i += 1;
            }
            t
        };
        let c = |u: usize, x: usize| if u == 0 { 2896 } else { COS[(2 * x + 1) * u % 32] };
        let mut planes = vec![];
        for p in &self.parts {
            let (q, stride) = (&self.q[p.q], p.bw * 8);
            if q.is_empty() {
                return None;
            }
            let mut out = vec![0u8; stride * p.bh * 8];
            for (n, z) in p.coef.chunks_exact(64).enumerate() {
                let (bx, by) = (n % p.bw * 8, n / p.bw * 8);
                let mut t = [0i64; 64];
                for v in 0..8 {
                    let row: [i64; 8] = std::array::from_fn(|u| z[v * 8 + u] as i64 * q[v * 8 + u] as i64);
                    if row == [0; 8] {
                        continue;
                    }
                    for x in 0..8 {
                        t[v * 8 + x] = (0..8).map(|u| row[u] * c(u, x) as i64).sum();
                    }
                }
                for x in 0..8 {
                    for y in 0..8 {
                        let s: i64 = (0..8).map(|v| t[v * 8 + x] * c(v, y) as i64).sum();
                        out[(by + y) * stride + bx + x] = (((s + (1 << 25)) >> 26) + 128).clamp(0, 255) as u8;
                    }
                }
            }
            planes.push((out, stride));
        }
        let mut px = Vec::with_capacity(w * h);
        let direct = self.adobe == Some(0) || self.parts.iter().map(|p| p.id).eq(*b"RGB");
        for y in 0..h {
            for x in 0..w {
                let at = |i: usize| {
                    let (p, (d, s)) = (&self.parts[i], &planes[i]);
                    // 반으로 줄여 담은 색은 이웃과 섞어 되돌린다(안 그러면 경계가 계단처럼 보인다)
                    if p.h * 2 == mh && p.v * 2 == mv || p.h * 2 == mh && p.v == mv {
                        let (x0, dx) = (x / 2, if x % 2 == 0 { -1 } else { 1 });
                        let (y0, dy) = if p.v == mv { (y, 0) } else { (y / 2, if y % 2 == 0 { -1 } else { 1 }) };
                        let (xm, ym) = ((w * p.h).div_ceil(mh) as i32 - 1, (h * p.v).div_ceil(mv) as i32 - 1);
                        let g = |x: i32, y: i32| d[y.clamp(0, ym) as usize * s + x.clamp(0, xm) as usize] as i32;
                        let (x0, y0) = (x0 as i32, y0 as i32);
                        if dy == 0 { (3 * g(x0, y0) + g(x0 + dx, y0) + 2) / 4 } else { (9 * g(x0, y0) + 3 * g(x0 + dx, y0) + 3 * g(x0, y0 + dy) + g(x0 + dx, y0 + dy) + 8) / 16 }
                    } else {
                        d[y * p.v / mv * s + x * p.h / mh] as i32
                    }
                };
                let byte = |v: i32| v.clamp(0, 255) as u8;
                let color = |y: i32, cb: i32, cr: i32| {
                    let (cb, cr) = (cb - 128, cr - 128);
                    (byte(y + ((91881 * cr + 32768) >> 16)), byte(y - ((22554 * cb + 46802 * cr + 32768) >> 16)), byte(y + ((116130 * cb + 32768) >> 16)))
                };
                px.push(match self.parts.len() {
                    1 => rgb(at(0) as u8, at(0) as u8, at(0) as u8),
                    3 => {
                        let (r, g, b) = if direct { (at(0) as u8, at(1) as u8, at(2) as u8) } else { color(at(0), at(1), at(2)) };
                        rgb(r, g, b)
                    }
                    4 => {
                        // 인쇄용 색(CMYK). 거의 모든 파일이 뒤집힌 값을 담는다
                        let (c, m, y) = if self.adobe == Some(2) { color(at(0), at(1), at(2)) } else { (at(0) as u8, at(1) as u8, at(2) as u8) };
                        let k = at(3) as u32;
                        rgb((c as u32 * k / 255) as u8, (m as u32 * k / 255) as u8, (y as u32 * k / 255) as u8)
                    }
                    _ => return None,
                });
            }
        }
        Some(Image { w, h, kind: Kind::Jpeg, alpha: false, px })
    }
}
