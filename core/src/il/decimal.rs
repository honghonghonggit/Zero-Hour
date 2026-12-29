//! decimal. 96비트 정수와 소수점 자리(0~28)로 된 십진수다. 넘치는 자리는 짝수 쪽으로 반올림한다.
use std::cmp::Ordering;

const TOP: u128 = 1 << 96;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Dec {
    pub neg: bool,
    pub m: u128,
    pub scale: u32,
}
/// 0으로 나눔과 넘침
#[derive(Debug, PartialEq)]
pub enum Bad {
    Big,
    Zero,
}

/// 곱하거나 자리를 맞추는 동안 잠깐 쓰는 256비트 정수(아래 자리부터)
#[derive(Clone, Copy, PartialEq)]
struct Wide([u64; 4]);
impl Wide {
    fn of(v: u128) -> Wide {
        Wide([v as u64, (v >> 64) as u64, 0, 0])
    }
    fn times(self, k: u64, mut carry: u64) -> Wide {
        Wide(self.0.map(|x| {
            let v = x as u128 * k as u128 + carry as u128;
            carry = (v >> 64) as u64;
            v as u64
        }))
    }
    fn tens(self, n: u32) -> Wide {
        (0..n).fold(self, |w, _| w.times(10, 0))
    }
    fn mul(a: u128, b: u128) -> Wide {
        let (lo, hi) = (Wide::of(a).times(b as u64, 0), Wide::of(a).times((b >> 64) as u64, 0));
        lo.add(Wide([0, hi.0[0], hi.0[1], hi.0[2]]))
    }
    fn add(self, o: Wide) -> Wide {
        let mut c = 0;
        Wide(std::array::from_fn(|i| {
            let v = self.0[i] as u128 + o.0[i] as u128 + c;
            c = v >> 64;
            v as u64
        }))
    }
    fn sub(self, o: Wide) -> Wide {
        let mut c = false;
        Wide(std::array::from_fn(|i| {
            let (a, x) = self.0[i].overflowing_sub(o.0[i]);
            let (a, y) = a.overflowing_sub(c as u64);
            c = x || y;
            a
        }))
    }
    fn cmp(self, o: Wide) -> Ordering {
        self.0.iter().rev().cmp(o.0.iter().rev())
    }
    fn ten(self) -> (Wide, u64) {
        let mut r = 0u64;
        let mut w = self;
        for x in w.0.iter_mut().rev() {
            let v = (r as u128) << 64 | *x as u128;
            (*x, r) = ((v / 10) as u64, (v % 10) as u64);
        }
        (w, r)
    }
    fn small(self) -> Option<u128> {
        (self.0[3] == 0 && self.0[2] == 0 && self.0[1] >> 32 == 0).then_some(self.0[0] as u128 | (self.0[1] as u128) << 64)
    }
}

/// 96비트와 28자리에 들어갈 때까지 끝자리를 덜어 낸다.
fn fit(neg: bool, w: Wide, scale: u32) -> Result<Dec, Bad> {
    let (mut w, mut scale, mut last, mut rest) = (w, scale, 0, false);
    loop {
        if scale <= 28 {
            if let Some(m) = w.small() {
                let up = last > 5 || last == 5 && (rest || m & 1 != 0);
                if m + (up as u128) < TOP {
                    return Ok(Dec { neg, m: m + up as u128, scale });
                }
            }
        }
        if scale == 0 {
            return Err(Bad::Big);
        }
        rest |= last != 0;
        (w, last) = w.ten();
        scale -= 1;
    }
}

impl Dec {
    pub fn from_bits(flags: u32, hi: u32, lo: u32, mid: u32) -> Dec {
        Dec { neg: flags >> 31 != 0, m: lo as u128 | (mid as u128) << 32 | (hi as u128) << 64, scale: flags >> 16 & 255 }
    }
    /// 메모리에 놓이는 순서: 표시, 위, 아래, 가운데
    pub fn bits(self) -> [u32; 4] {
        [(self.neg as u32) << 31 | self.scale << 16, (self.m >> 64) as u32, self.m as u32, (self.m >> 32) as u32]
    }
    fn align(self, o: Dec) -> (Wide, Wide, u32) {
        let s = self.scale.max(o.scale);
        (Wide::of(self.m).tens(s - self.scale), Wide::of(o.m).tens(s - o.scale), s)
    }
    pub fn order(self, o: Dec) -> Ordering {
        if self.m == 0 && o.m == 0 {
            return Ordering::Equal;
        }
        if self.neg != o.neg && self.m != 0 && o.m != 0 || self.m == 0 || o.m == 0 {
            let sign = |d: Dec| if d.m == 0 { 0 } else if d.neg { -1 } else { 1 };
            return sign(self).cmp(&sign(o));
        }
        let (a, b, _) = self.align(o);
        if self.neg { b.cmp(a) } else { a.cmp(b) }
    }
    pub fn add(self, o: Dec) -> Result<Dec, Bad> {
        let (a, b, s) = self.align(o);
        if self.neg == o.neg {
            return fit(self.neg, a.add(b), s);
        }
        if a.cmp(b).is_ge() { fit(self.neg, a.sub(b), s) } else { fit(o.neg, b.sub(a), s) }
    }
    pub fn mul(self, o: Dec) -> Result<Dec, Bad> {
        fit(self.neg != o.neg, Wide::mul(self.m, o.m), self.scale + o.scale)
    }
    pub fn div(self, o: Dec) -> Result<Dec, Bad> {
        if o.m == 0 {
            return Err(Bad::Zero);
        }
        let ideal = self.scale as i32 - o.scale as i32;
        let (mut q, mut r, mut s) = (self.m / o.m, self.m % o.m, ideal);
        while s < 0 || r != 0 && s < 28 {
            let next = q * 10 + r * 10 / o.m;
            if next >= TOP {
                if s < 0 {
                    return Err(Bad::Big);
                }
                break;
            }
            (q, r, s) = (next, r * 10 % o.m, s + 1);
        }
        if 2 * r > o.m || 2 * r == o.m && q & 1 != 0 {
            q += 1;
            if q == TOP {
                if s == 0 {
                    return Err(Bad::Big);
                }
                (q, s) = (q / 10 + 1, s - 1);
            }
        }
        // 나누느라 늘린 자리 가운데 0뿐인 것은 도로 줄인다
        while s > ideal.max(0) && q % 10 == 0 {
            (q, s) = (q / 10, s - 1);
        }
        // 0이 아닌 것을 나눠 0이 되면 자리도 남지 않는다
        if q == 0 && self.m != 0 {
            s = 0;
        }
        Ok(Dec { neg: self.neg != o.neg, m: q, scale: s as u32 })
    }
    pub fn rem(self, o: Dec) -> Result<Dec, Bad> {
        if o.m == 0 {
            return Err(Bad::Zero);
        }
        // 나누는 수보다 작으면 소수점 자리까지 그대로 돌려준다
        if (Dec { neg: false, ..self }).order(Dec { neg: false, ..o }).is_lt() {
            return Ok(self);
        }
        let (mut a, b, s) = self.align(o);
        // 위에서부터 한 비트씩 빼 나간다
        let mut k = 0;
        let mut d = b;
        while d.0[3] >> 62 == 0 && d.cmp(a).is_lt() {
            d = d.add(d);
            k += 1;
        }
        for _ in 0..=k {
            if a.cmp(d).is_ge() {
                a = a.sub(d);
            }
            let mut c = 0;
            d.0.iter_mut().rev().for_each(|x| (*x, c) = (*x >> 1 | c << 63, *x & 1));
        }
        fit(self.neg, a, s)
    }
    /// 방식: 0 짝수로 1 0에서 멀리 2 버림 3 내림 4 올림
    pub fn round(self, places: u32, how: u32) -> Dec {
        if self.scale <= places {
            return self;
        }
        let p = 10u128.pow(self.scale - places);
        let (q, r) = (self.m / p, self.m % p);
        let up = match how {
            0 => 2 * r > p || 2 * r == p && q & 1 != 0,
            1 => 2 * r >= p,
            2 => false,
            3 => self.neg && r != 0,
            _ => !self.neg && r != 0,
        };
        Dec { m: q + up as u128, scale: places, ..self }
    }
    /// 숫자 줄에서 만든다. places는 소수점 아래 자릿수(음수면 뒤에 0이 그만큼 더 있다)
    pub fn parse(d: &[u8], places: i32, neg: bool) -> Option<Dec> {
        let (mut m, mut n) = (0u128, places);
        let mut at = 0;
        while at < d.len() {
            let next = m * 10 + (d[at] - b'0') as u128;
            if next >= TOP {
                break;
            }
            m = next;
            at += 1;
        }
        n -= (d.len() - at) as i32;
        if at < d.len() && (d[at] > b'5' || d[at] == b'5' && (m & 1 != 0 || d[at + 1..].iter().any(|c| *c != b'0'))) {
            m += 1;
            if m == TOP {
                (m, n) = (m / 10 + 1, n - 1);
            }
        }
        while n < 0 {
            if m == 0 {
                n = 0;
                break;
            }
            m = Some(m * 10).filter(|m| *m < TOP)?;
            n += 1;
        }
        if n > 28 {
            let mut x = fit(neg, Wide::of(m), n as u32).ok()?;
            x.neg &= x.m != 0;
            return Some(x);
        }
        Some(Dec { neg, m, scale: n as u32 })
    }
    pub fn real(self) -> f64 {
        let v = self.m as f64 / format!("1e{}", self.scale).parse::<f64>().unwrap();
        if self.neg { -v } else { v }
    }
}
