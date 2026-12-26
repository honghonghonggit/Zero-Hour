//! 80비트 실수. 진짜 계산기(x87)와 같은 자리에서 같은 방식으로 반올림한다.
//! 더하기, 빼기, 곱하기, 나누기, 제곱근은 끝자리까지 같고, 사인이나 로그는 128비트로 셈해 한 번 반올림한다.

/// 값은 m / 2^63 * 2^(e-16383). m의 맨 앞 비트가 정수 자리다(메모리의 열 바이트와 같은 모양).
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct F80 {
    pub m: u64,
    pub se: u16,
}

pub const IE: u32 = 1;
pub const ZE: u32 = 4;
pub const OE: u32 = 8;
pub const UE: u32 = 16;

/// 반올림 방식: 자릿수(24, 53, 64)와 방향(0 가까운 짝수, 1 아래, 2 위, 3 버림). 생긴 예외는 ex에 쌓는다.
#[derive(Clone, Copy)]
pub struct Mode {
    pub bits: u32,
    pub rc: u32,
}
pub const FULL: Mode = Mode { bits: 64, rc: 0 };

const TOP: u64 = 1 << 63;
const BIAS: i32 = 16383;
pub const NAN: F80 = F80 { m: 0xc000_0000_0000_0000, se: 0xffff };
pub const ONE: F80 = F80 { m: TOP, se: 0x3fff };
pub const ZERO: F80 = F80 { m: 0, se: 0 };

#[derive(Clone, Copy, PartialEq)]
enum Class {
    Zero,
    Num,
    Inf,
    Nan,
}

impl F80 {
    pub fn neg(self) -> bool {
        self.se & 0x8000 != 0
    }
    fn class(self) -> Class {
        match self.se & 0x7fff {
            0x7fff if self.m == TOP => Class::Inf,
            0x7fff => Class::Nan,
            0 if self.m == 0 => Class::Zero,
            // 정수 자리가 0인 이상한 모양은 진짜 CPU도 값으로 치지 않는다
            e if e != 0 && self.m & TOP == 0 => Class::Nan,
            _ => Class::Num,
        }
    }
    pub fn is_nan(self) -> bool {
        self.class() == Class::Nan
    }
    pub fn is_inf(self) -> bool {
        self.class() == Class::Inf
    }
    pub fn is_zero(self) -> bool {
        self.class() == Class::Zero
    }
    pub fn denormal(self) -> bool {
        self.se & 0x7fff == 0 && self.m != 0
    }
    pub fn minus(self) -> F80 {
        F80 { se: self.se ^ 0x8000, ..self }
    }
    pub fn abs(self) -> F80 {
        F80 { se: self.se & 0x7fff, ..self }
    }
    fn inf(s: bool) -> F80 {
        F80 { m: TOP, se: 0x7fff | (s as u16) << 15 }
    }
    fn zero(s: bool) -> F80 {
        F80 { m: 0, se: (s as u16) << 15 }
    }
    /// 맨 앞 비트가 1이 되게 밀어 둔 (지수, 자릿수). 0이 아닌 수에만 쓴다.
    fn parts(self) -> (i32, u64) {
        let e = ((self.se & 0x7fff) as i32).max(1) - BIAS;
        let k = self.m.leading_zeros();
        (e - k as i32, self.m << k)
    }
    pub fn from_f64(v: f64) -> F80 {
        let b = v.to_bits();
        let s = ((b >> 63) as u16) << 15;
        let (e, m) = ((b >> 52 & 0x7ff) as u16, b << 11 & !TOP);
        match e {
            0 if m == 0 => F80 { m: 0, se: s },
            0 => {
                let k = m.leading_zeros() as u16;
                F80 { m: m << k, se: s | (15361 - k) }
            }
            0x7ff => F80 { m: m | TOP | if m != 0 { 1 << 62 } else { 0 }, se: s | 0x7fff },
            _ => F80 { m: m | TOP, se: s | (e + 15360) },
        }
    }
    pub fn from_i64(v: i64) -> F80 {
        if v == 0 {
            return ZERO;
        }
        let (u, k) = (v.unsigned_abs(), v.unsigned_abs().leading_zeros());
        F80 { m: u << k, se: (BIAS + 63 - k as i32) as u16 | ((v < 0) as u16) << 15 }
    }
    /// 64비트 실수로 딱 떨어지는 보통 크기의 값
    #[inline]
    fn exact(self) -> Option<f64> {
        let e = (self.se & 0x7fff).wrapping_sub(15360);
        if self.m & 0x7ff == 0 && e.wrapping_sub(1) < 0x7fe && self.m & TOP != 0 {
            Some(f64::from_bits((self.se as u64 >> 15) << 63 | (e as u64) << 52 | (self.m << 1 >> 12)))
        } else {
            None
        }
    }
    /// 다른 크기의 실수로. bits는 자릿수, emin은 가장 작은 보통 수의 지수. 돌려주는 것은 (지수 칸, 정수 자리를 뺀 자릿수)
    fn pack(self, bits: u32, emin: i32, rc: u32, ex: &mut u32) -> (u64, u64) {
        let (e, m) = self.parts();
        let emax = 1 - emin;
        let drop = 64 - bits + if e < emin { (emin - e).min(70) as u32 } else { 0 };
        let (mut v, up) = if drop >= 65 { (0, round_up(0, 1, 2, self.neg(), rc)) } else if drop == 64 { (0, round_up(0, m, 64, self.neg(), rc)) } else { (m >> drop, round_up(m >> drop, m & ((1 << drop) - 1), drop, self.neg(), rc)) };
        if e < emin && (drop >= 64 || m & ((1u64 << drop) - 1) != 0) {
            *ex |= UE;
        }
        v += up as u64;
        let mut e = e.max(emin);
        if v >> bits != 0 {
            v >>= 1;
            e += 1;
        }
        if e > emax {
            *ex |= OE;
            let max = matches!((rc, self.neg()), (3, _) | (1, false) | (2, true));
            return if max { ((emax - emin + 1) as u64, (1 << (bits - 1)) - 1) } else { ((emax - emin + 2) as u64, 0) };
        }
        if v >> (bits - 1) == 0 {
            (0, v)
        } else {
            ((e - emin + 1) as u64, v & !(1 << (bits - 1)))
        }
    }
    pub fn to_f64(self, rc: u32, ex: &mut u32) -> f64 {
        if let Some(v) = self.exact() {
            return v;
        }
        let s = (self.se as u64 >> 15) << 63;
        f64::from_bits(match self.class() {
            Class::Zero => s,
            Class::Inf => s | 0x7ff << 52,
            Class::Nan if self.m & TOP == 0 => 0xfff8 << 48,
            Class::Nan => s | 0xfff << 51 | self.m << 1 >> 12,
            Class::Num => {
                let (e, m) = self.pack(53, -1022, rc, ex);
                s | e << 52 | m
            }
        })
    }
    pub fn to_f32(self, rc: u32, ex: &mut u32) -> u32 {
        let s = (self.se as u32 >> 15) << 31;
        match self.class() {
            Class::Zero => s,
            Class::Inf => s | 0xff << 23,
            Class::Nan if self.m & TOP == 0 => 0xffc0_0000,
            Class::Nan => s | 0x1ff << 22 | (self.m << 1 >> 41) as u32,
            Class::Num => {
                let (e, m) = self.pack(24, -126, rc, ex);
                s | (e as u32) << 23 | m as u32
            }
        }
    }
    /// 정수 값으로 반올림
    pub fn round(self, rc: u32) -> F80 {
        if self.class() != Class::Num {
            return self;
        }
        let (e, m) = self.parts();
        if e >= 63 {
            return self;
        }
        let drop = 63 - e;
        let (v, up) = match drop {
            65.. => (0, round_up(0, 1, 2, self.neg(), rc)),
            64 => (0, round_up(0, m, 64, self.neg(), rc)),
            _ => (m >> drop, round_up(m >> drop, m & ((1 << drop) - 1), drop as u32, self.neg(), rc)),
        };
        let v = v + up as u64;
        if v == 0 {
            return F80::zero(self.neg());
        }
        let k = v.leading_zeros();
        F80 { m: v << k, se: (BIAS + 63 - k as i32) as u16 | self.se & 0x8000 }
    }
    /// 정수로. 담을 수 없으면 None
    pub fn to_int(self, rc: u32, bits: u32) -> Option<i64> {
        let r = self.round(rc);
        match r.class() {
            Class::Zero => return Some(0),
            Class::Num => {}
            _ => return None,
        }
        let (e, m) = r.parts();
        if e > 63 {
            return None;
        }
        let v = m >> (63 - e);
        let lim = 1u64 << (bits - 1);
        if r.neg() {
            (v <= lim).then(|| (v as i64).wrapping_neg())
        } else {
            (v < lim).then_some(v as i64)
        }
    }
    pub fn cmp(self, o: F80) -> Option<std::cmp::Ordering> {
        use std::cmp::Ordering::*;
        if self.is_nan() || o.is_nan() {
            return None;
        }
        if self.is_zero() && o.is_zero() {
            return Some(Equal);
        }
        let key = |v: F80| {
            if v.is_zero() {
                return 0i128;
            }
            let k = ((v.se as i128 & 0x7fff).max(1) << 64) + v.m as i128;
            if v.neg() {
                -k
            } else {
                k
            }
        };
        Some(key(self).cmp(&key(o)))
    }
}

/// 버린 부분(rest, 폭 w비트)을 보고 하나 올릴지 정한다
#[inline]
fn round_up(keep: u64, rest: u64, w: u32, neg: bool, rc: u32) -> bool {
    if rest == 0 || w == 0 {
        return false;
    }
    match rc {
        0 => {
            let half = 1u64 << (w - 1);
            rest > half || rest == half && keep & 1 == 1
        }
        1 => neg,
        2 => !neg,
        _ => false,
    }
}

/// 맨 앞 비트가 127번에 있는 자릿수를 반올림해 담는다. 정확히 떨어지지 않은 나머지가 있으면 m의 맨 끝 비트를 1로 해서 넘긴다.
#[inline]
fn pack(s: bool, mut e: i32, m: u128, md: Mode, ex: &mut u32) -> F80 {
    let low = e < 1 - BIAS;
    let mut drop = 128 - md.bits;
    if low {
        // 너무 작은 수는 자릿수를 잃으며 0에 가까워진다
        drop += (1 - BIAS - e).min(66) as u32;
    }
    let (v, rest) = if drop >= 128 { (0, 1u128.max(m >> 1) | 1) } else { (m >> drop, m << (128 - drop)) };
    let half = 1u128 << 127;
    let up = rest != 0
        && match md.rc {
            0 if drop > 128 => false,
            0 if drop == 128 => m > half,
            0 => rest > half || rest == half && v & 1 == 1,
            1 => s,
            2 => !s,
            _ => false,
        };
    if low && rest != 0 {
        *ex |= UE;
    }
    let mut v = v + up as u128;
    let sign = (s as u16) << 15;
    if low {
        let v = (v << (64 - md.bits)) as u64;
        return F80 { m: v, se: sign | (v >> 63) as u16 };
    }
    if v >> md.bits != 0 {
        v >>= 1;
        e += 1;
    }
    if e > BIAS {
        *ex |= OE;
        return if matches!((md.rc, s), (3, _) | (1, false) | (2, true)) { F80 { m: (u64::MAX >> (64 - md.bits)) << (64 - md.bits), se: sign | 0x7ffe } } else { F80::inf(s) };
    }
    F80 { m: (v as u64) << (64 - md.bits), se: sign | (e + BIAS) as u16 }
}
fn norm(s: bool, e: i32, m: u128, md: Mode, ex: &mut u32) -> F80 {
    let k = m.leading_zeros();
    pack(s, e - k as i32, m << k, md, ex)
}
/// 둘 중 하나가 숫자가 아닐 때의 답. 둘 다 그러면 자릿수가 큰 쪽이 이긴다(진짜 CPU의 규칙).
fn nan2(a: F80, b: F80, ex: &mut u32) -> F80 {
    let odd = |v: F80| v.is_nan() && v.m & TOP == 0;
    if odd(a) || odd(b) {
        *ex |= IE;
        return NAN;
    }
    let sig = |v: F80| v.is_nan() && v.m >> 62 & 1 == 0;
    if sig(a) || sig(b) {
        *ex |= IE;
    }
    let q = |v: F80| F80 { m: v.m | 3 << 62, ..v };
    match (a.is_nan(), b.is_nan()) {
        (true, false) => q(a),
        (false, true) => q(b),
        _ if sig(a) && !sig(b) => q(b),
        _ if sig(b) && !sig(a) => q(a),
        _ if a.m > b.m || a.m == b.m && !a.neg() => q(a),
        _ => q(b),
    }
}
fn invalid(ex: &mut u32) -> F80 {
    *ex |= IE;
    NAN
}

/// 흔한 경우의 지름길: 53비트로 맞춰 둔 계산기에서 64비트 실수끼리 셈하면 답이 보통 실수 계산과 같다.
#[inline]
fn quick(a: F80, b: F80, md: Mode, f: impl Fn(f64, f64) -> f64) -> Option<F80> {
    if md.bits != 53 || md.rc != 0 {
        return None;
    }
    let r = f(a.exact()?, b.exact()?);
    (r.abs() < f64::MAX && r.abs() > 4e-308).then(|| F80::from_f64(r))
}

pub fn add(a: F80, b: F80, md: Mode, ex: &mut u32) -> F80 {
    if let Some(r) = quick(a, b, md, |a, b| a + b) {
        return r;
    }
    use Class::*;
    match (a.class(), b.class()) {
        (Nan, _) | (_, Nan) => return nan2(a, b, ex),
        (Inf, Inf) if a.neg() != b.neg() => return invalid(ex),
        (Inf, _) => return a,
        (_, Inf) => return b,
        (Zero, Zero) => return F80::zero(if a.neg() == b.neg() { a.neg() } else { md.rc == 1 }),
        (Zero, _) => return again(b, md, ex),
        (_, Zero) => return again(a, md, ex),
        _ => {}
    }
    let ((ea, ma), (eb, mb)) = (a.parts(), b.parts());
    let (hi, lo) = if (ea, ma) >= (eb, mb) { ((a.neg(), ea, ma), (b.neg(), eb, mb)) } else { ((b.neg(), eb, mb), (a.neg(), ea, ma)) };
    let d = (hi.1 - lo.1) as u32;
    let (h, l) = ((hi.2 as u128) << 63, (lo.2 as u128) << 63);
    let l = if d > 126 { 1 } else { l >> d | (l << 1 << (127 - d) != 0) as u128 };
    let m = if hi.0 == lo.0 { h + l } else { h - l };
    if m == 0 {
        return F80::zero(md.rc == 1);
    }
    norm(hi.0, hi.1 + 1, m, md, ex)
}
/// 자릿수만 다시 맞춘다
pub fn again(a: F80, md: Mode, ex: &mut u32) -> F80 {
    if a.class() != Class::Num || md.bits == 64 && !a.denormal() {
        return a;
    }
    let (e, m) = a.parts();
    pack(a.neg(), e, (m as u128) << 64, md, ex)
}
pub fn sub(a: F80, b: F80, md: Mode, ex: &mut u32) -> F80 {
    if b.is_nan() {
        return nan2(a, b, ex);
    }
    add(a, b.minus(), md, ex)
}
pub fn mul(a: F80, b: F80, md: Mode, ex: &mut u32) -> F80 {
    if let Some(r) = quick(a, b, md, |a, b| a * b) {
        return r;
    }
    use Class::*;
    let s = a.neg() != b.neg();
    match (a.class(), b.class()) {
        (Nan, _) | (_, Nan) => return nan2(a, b, ex),
        (Inf, Zero) | (Zero, Inf) => return invalid(ex),
        (Inf, _) | (_, Inf) => return F80::inf(s),
        (Zero, _) | (_, Zero) => return F80::zero(s),
        _ => {}
    }
    let ((ea, ma), (eb, mb)) = (a.parts(), b.parts());
    norm(s, ea + eb + 1, ma as u128 * mb as u128, md, ex)
}
/// 128비트 몫과 나머지가 있었는지. n < d * 2^64
fn long_div(n: u128, d: u64) -> u128 {
    let (q, r) = (n / d as u128, n % d as u128);
    let low = r << 64;
    let (q2, r2) = (low / d as u128, low % d as u128);
    q << 64 | q2 | (r2 != 0) as u128
}
pub fn div(a: F80, b: F80, md: Mode, ex: &mut u32) -> F80 {
    if let Some(r) = quick(a, b, md, |a, b| a / b) {
        return r;
    }
    use Class::*;
    let s = a.neg() != b.neg();
    match (a.class(), b.class()) {
        (Nan, _) | (_, Nan) => return nan2(a, b, ex),
        (Inf, Inf) | (Zero, Zero) => return invalid(ex),
        (Inf, _) => return F80::inf(s),
        (_, Zero) => {
            *ex |= ZE;
            return F80::inf(s);
        }
        (Zero, _) | (_, Inf) => return F80::zero(s),
        _ => {}
    }
    let ((ea, ma), (eb, mb)) = (a.parts(), b.parts());
    // 앞쪽 몫이 64비트를 넘지 않게 한 자리 내려서 나눈다
    norm(s, ea - eb, long_div((ma as u128) << 63, mb), md, ex)
}
pub fn sqrt(a: F80, md: Mode, ex: &mut u32) -> F80 {
    match a.class() {
        Class::Nan => return nan2(a, a, ex),
        Class::Zero => return a,
        _ if a.neg() => return invalid(ex),
        Class::Inf => return a,
        _ => {}
    }
    let (e, m) = a.parts();
    // 지수가 홀수면 한 자리 올려서 짝수로 만든다. n은 126번 또는 127번 비트에서 시작한다.
    let n = (m as u128) << if e & 1 == 0 { 63 } else { 64 };
    let mut q = ((n as f64).sqrt() as u128).min(u64::MAX as u128);
    for _ in 0..3 {
        q = (q + n / q) >> 1;
    }
    while q * q > n {
        q -= 1;
    }
    while q < u64::MAX as u128 && (q + 1) * (q + 1) <= n {
        q += 1;
    }
    let r = n - q * q;
    // 나머지가 몫보다 크면 절반을 넘은 것이다. 딱 절반인 경우는 없다.
    let low = if r == 0 { 0 } else if r > q { 3u128 << 62 } else { 1 << 62 };
    norm(false, e.div_euclid(2), q << 64 | low, md, ex)
}

/// 나머지. 몫을 0쪽으로 버리거나(fprem) 가까운 짝수로 맞춘다(fprem1). 몫의 아래 세 비트를 함께 돌려준다.
/// 두 수의 크기가 2^64배 넘게 다르면 진짜 CPU처럼 일부만 줄이고 8을 돌려준다(프로그램이 되풀이해서 부른다).
pub fn rem(a: F80, b: F80, near: bool, ex: &mut u32) -> (F80, u32) {
    use Class::*;
    match (a.class(), b.class()) {
        (Nan, _) | (_, Nan) => return (nan2(a, b, ex), 0),
        (Inf, _) | (_, Zero) => return (invalid(ex), 0),
        (Zero, _) | (_, Inf) => return (a, 0),
        _ => {}
    }
    let ((ea, ma), (mut eb, mb)) = (a.parts(), b.parts());
    let mut d = ea - eb;
    if d < -1 {
        return (a, 0);
    }
    let part = d >= 64;
    if part {
        let n = d & 31 | 32;
        eb += d - n;
        d = n;
    }
    let near = near && !part;
    // 두 배로 키운 채 셈해서 절반과 견줄 수 있게 한다
    let mb2 = (mb as u128) << 1;
    let (mut r, mut q) = (ma as u128, 0u32);
    if d >= 0 {
        r = ma as u128;
        q = (r >= mb as u128) as u32;
        r %= mb as u128;
        let mut left = d as u32;
        while left > 0 {
            let k = left.min(32);
            let t = r << k;
            q = (((q as u64) << k) as u32).wrapping_add((t / mb as u128) as u32);
            r = t % mb as u128;
            left -= k;
        }
        r <<= 1;
    }
    // 이제 r은 지수 eb - 1 자리에 있다
    let mut s = a.neg();
    if near && (r > mb as u128 || r == mb as u128 && q & 1 == 1) {
        r = mb2 - r;
        s = !s;
        q = q.wrapping_add(1);
    }
    let q = if part { 8 } else { q & 7 };
    if r == 0 {
        return (F80::zero(a.neg()), q);
    }
    (norm(s, eb - 1 + 64, r, FULL, ex), q)
}
/// 2의 거듭제곱을 곱한다
pub fn scale(a: F80, b: F80, md: Mode, ex: &mut u32) -> F80 {
    use Class::*;
    match (a.class(), b.class()) {
        (Nan, _) | (_, Nan) => return nan2(a, b, ex),
        (Zero, Inf) if !b.neg() => return invalid(ex),
        (Inf, Inf) if b.neg() => return invalid(ex),
        (Zero | Inf, _) => return a,
        (_, Inf) => return if b.neg() { F80::zero(a.neg()) } else { F80::inf(a.neg()) },
        _ => {}
    }
    let n = b.to_int(3, 32).unwrap_or(if b.neg() { -100_000 } else { 100_000 }).clamp(-100_000, 100_000) as i32;
    let (e, m) = a.parts();
    pack(a.neg(), e + n, (m as u128) << 64, Mode { bits: 64, rc: md.rc }, ex)
}
/// (지수, 1과 2 사이의 자릿수)
pub fn extract(a: F80, ex: &mut u32) -> (F80, F80) {
    match a.class() {
        Class::Nan => return (nan2(a, a, ex), nan2(a, a, ex)),
        Class::Inf => return (F80::inf(false), a),
        Class::Zero => {
            *ex |= ZE;
            return (F80::inf(true), a);
        }
        _ => {}
    }
    let (e, m) = a.parts();
    (F80::from_i64(e as i64), F80 { m, se: 0x3fff | a.se & 0x8000 })
}

// ---- 사인, 로그 같은 함수. 128비트로 셈해서 마지막에 한 번 반올림한다. ----

/// 값은 m / 2^127 * 2^e. 0이면 m이 0.
#[derive(Clone, Copy)]
struct Wide {
    s: bool,
    e: i32,
    m: u128,
}
/// 두 128비트 곱의 위쪽 절반
fn high(a: u128, b: u128) -> u128 {
    let (ah, al, bh, bl) = (a >> 64, a as u64 as u128, b >> 64, b as u64 as u128);
    let (x, y, z) = (ah * bl, al * bh, al * bl >> 64);
    let mid = (x as u64 as u128) + (y as u64 as u128) + z;
    ah * bh + (x >> 64) + (y >> 64) + (mid >> 64)
}
impl Wide {
    const ZERO: Wide = Wide { s: false, e: 0, m: 0 };
    fn of(v: F80) -> Wide {
        if v.m == 0 {
            return Wide { s: v.neg(), ..Wide::ZERO };
        }
        let (e, m) = v.parts();
        Wide { s: v.neg(), e, m: (m as u128) << 64 }
    }
    fn fix(s: bool, e: i32, m: u128) -> Wide {
        let k = m.leading_zeros();
        if m == 0 {
            Wide { s, ..Wide::ZERO }
        } else {
            Wide { s, e: e - k as i32, m: m << k }
        }
    }
    fn mul(self, o: Wide) -> Wide {
        Wide::fix(self.s != o.s, self.e + o.e + 1, high(self.m, o.m))
    }
    fn minus(self) -> Wide {
        Wide { s: !self.s, ..self }
    }
    fn add(self, o: Wide) -> Wide {
        if self.m == 0 {
            return o;
        }
        if o.m == 0 {
            return self;
        }
        let (h, l) = if (self.e, self.m) >= (o.e, o.m) { (self, o) } else { (o, self) };
        let d = (h.e - l.e) as u32;
        let (a, b) = (h.m >> 1, if d > 126 { 0 } else { l.m >> 1 >> d });
        Wide::fix(h.s, h.e + 1, if h.s == l.s { a + b } else { a - b })
    }
    fn div(self, o: Wide) -> Wide {
        if self.m == 0 {
            return self;
        }
        // 한 비트씩 나눈다. 자릿수 120개면 충분하다.
        let (mut r, mut q) = (self.m, 0u128);
        let mut e = self.e - o.e;
        if r < o.m {
            e -= 1;
            r = (r << 1).wrapping_sub(o.m);
        } else {
            r -= o.m;
        }
        q |= 1;
        for _ in 0..119 {
            let c = r >> 127 == 1;
            r <<= 1;
            q <<= 1;
            if c || r >= o.m {
                r = r.wrapping_sub(o.m);
                q |= 1;
            }
        }
        Wide { s: self.s != o.s, e, m: q << 8 }
    }
    /// 소수점 아래 128비트 고정 소수(1보다 작을 때만)
    fn frac(self) -> u128 {
        match -1 - self.e {
            k @ 0..=127 => self.m >> k,
            _ => 0,
        }
    }
    fn pack(self, md: Mode, ex: &mut u32) -> F80 {
        if self.m == 0 {
            return F80::zero(self.s);
        }
        // 이 함수들의 답은 딱 떨어지는 일이 없으므로 끝에 나머지가 있는 것으로 친다
        pack(self.s, self.e, self.m | 1, md, ex)
    }
}
// 급수의 계수. 소수점 아래 128비트. SIN은 1/3!, 1/5!, …, COS는 1/2!, 1/4!, …, EXP는 1/2!, 1/3!, …, ODD는 1/3, 1/5, …, ATAN8은 atan(i/8).
const SIN: [u128; 14] = [0x2aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab, 0x02222222222222222222222222222222, 0x000d00d00d00d00d00d00d00d00d00d0, 0x00002e3bc74aad8e671f5583911ca003, 0x0000006b99159fd5138e3f9d1f92e0df, 0x00000000b092309d43684be51c198e92, 0x0000000000d73f9f399dc0f88ec32b58, 0x000000000000ca963b81856a53593029, 0x0000000000000097a4da340a0ab92651, 0x00000000000000005c6e3bdb73d5c630, 0x0000000000000000002ec368262c7034, 0x0000000000000000000013f3ccdd1660, 0x00000000000000000000000746ac70b7, 0x000000000000000000000000024b3f31];
const COS: [u128; 14] = [0x80000000000000000000000000000000, 0x0aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab, 0x005b05b05b05b05b05b05b05b05b05b0, 0x0001a01a01a01a01a01a01a01a01a01a, 0x0000049f93edde27d71cbbc05b4fa99a, 0x00000008f76c77fc6c4bdaa26d4c3d68, 0x000000000c9cba54603e4e905d6f8a2f, 0x00000000000d73f9f399dc0f88ec32b6, 0x0000000000000b413c31dcbecbbdd802, 0x0000000000000007950ae900808941ea, 0x000000000000000004338e5b6dfe14a5, 0x00000000000000000001f2cf01972f57, 0x0000000000000000000000c4742fe352, 0x00000000000000000000000042862899];
const EXP: [u128; 29] = [0x80000000000000000000000000000000, 0x2aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab, 0x0aaaaaaaaaaaaaaaaaaaaaaaaaaaaaab, 0x02222222222222222222222222222222, 0x005b05b05b05b05b05b05b05b05b05b0, 0x000d00d00d00d00d00d00d00d00d00d0, 0x0001a01a01a01a01a01a01a01a01a01a, 0x00002e3bc74aad8e671f5583911ca003, 0x0000049f93edde27d71cbbc05b4fa99a, 0x0000006b99159fd5138e3f9d1f92e0df, 0x00000008f76c77fc6c4bdaa26d4c3d68, 0x00000000b092309d43684be51c198e92, 0x000000000c9cba54603e4e905d6f8a2f, 0x0000000000d73f9f399dc0f88ec32b58, 0x00000000000d73f9f399dc0f88ec32b6, 0x000000000000ca963b81856a53593029, 0x0000000000000b413c31dcbecbbdd802, 0x0000000000000097a4da340a0ab92651, 0x0000000000000007950ae900808941ea, 0x00000000000000005c6e3bdb73d5c630, 0x000000000000000004338e5b6dfe14a5, 0x0000000000000000002ec368262c7034, 0x00000000000000000001f2cf01972f57, 0x0000000000000000000013f3ccdd1660, 0x0000000000000000000000c4742fe352, 0x00000000000000000000000746ac70b7, 0x00000000000000000000000042862899, 0x000000000000000000000000024b3f31, 0x0000000000000000000000000013932c];
const ODD: [u128; 23] = [0x55555555555555555555555555555555, 0x33333333333333333333333333333333, 0x24924924924924924924924924924925, 0x1c71c71c71c71c71c71c71c71c71c71c, 0x1745d1745d1745d1745d1745d1745d17, 0x13b13b13b13b13b13b13b13b13b13b14, 0x11111111111111111111111111111111, 0x0f0f0f0f0f0f0f0f0f0f0f0f0f0f0f0f, 0x0d79435e50d79435e50d79435e50d794, 0x0c30c30c30c30c30c30c30c30c30c30c, 0x0b21642c8590b21642c8590b21642c86, 0x0a3d70a3d70a3d70a3d70a3d70a3d70a, 0x097b425ed097b425ed097b425ed097b4, 0x08d3dcb08d3dcb08d3dcb08d3dcb08d4, 0x08421084210842108421084210842108, 0x07c1f07c1f07c1f07c1f07c1f07c1f08, 0x07507507507507507507507507507507, 0x06eb3e45306eb3e45306eb3e45306eb4, 0x06906906906906906906906906906907, 0x063e7063e7063e7063e7063e7063e706, 0x05f417d05f417d05f417d05f417d05f4, 0x05b05b05b05b05b05b05b05b05b05b06, 0x0572620ae4c415c9882b9310572620ae];
const ATAN8: [u128; 9] = [0x00000000000000000000000000000000, 0x1fd5ba9aac2f6dc65912f313e7d111df, 0x3eb6ebf25901bac55b71e7bd7de885f9, 0x5bd86507937bc239c55190916e7f2242, 0x76b19c1586ed3da2b7f222f65e1d4682, 0x8f005d5ef7f59f9b5c835e1665c43748, 0xa4bc7d1934f7092419a87f2a457dac9f, 0xb8053e2bc2319e73cb2da55210a4443d, 0xc90fdaa22168c234c4c6628b80dc1cd1];
const PI: Wide = Wide { s: false, e: 1, m: 0xc90fdaa22168c234c4c6628b80dc1cd1 };
const PI_2: Wide = Wide { s: false, e: 0, m: 0xc90fdaa22168c234c4c6628b80dc1cd1 };
const LN2: Wide = Wide { s: false, e: -1, m: 0xb17217f7d1cf79abc9e3b39803f2f6af };
const LOG2E: Wide = Wide { s: false, e: 0, m: 0xb8aa3b295c17f0bbbe87fed0691d3e89 };
const TWO_LOG2E: Wide = Wide { s: false, e: 1, m: 0xb8aa3b295c17f0bbbe87fed0691d3e89 };
const L2T: Wide = Wide { s: false, e: 1, m: 0xd49a784bcd1b8afe492bf6ff4dafdb4d };
const LG2: Wide = Wide { s: false, e: -2, m: 0x9a209a84fbcff7988f8959ac0b7c9178 };

/// 원주율의 절반을 66비트로 자른 것 × 2^65. 진짜 CPU도 이 값으로 각도를 줄인다.
const HALF_PI_66: u128 = 0x3243f6a8885a308d3;
const W1: Wide = Wide { s: false, e: 0, m: 1 << 127 };

/// 1 - z(c0 - z(c1 - …)). z와 계수는 소수점 아래 128비트. 1에서 뺄 값을 돌려준다.
fn series(z: u128, c: &[u128]) -> u128 {
    c.iter().rev().fold(0, |s, k| high(z, k - s))
}
fn one_minus(v: u128) -> Wide {
    if v == 0 {
        W1
    } else {
        Wide::fix(false, -1, v.wrapping_neg())
    }
}
fn sin_w(r: Wide) -> Wide {
    let z = r.mul(r).frac();
    r.mul(one_minus(series(z, &SIN)))
}
fn cos_w(r: Wide) -> Wide {
    one_minus(series(r.mul(r).frac(), &COS))
}
/// 각도를 ±45도 안으로. (나머지, 사분면). 2^63 이상이면 None
fn reduce(a: F80) -> Option<(Wide, u32)> {
    let (e, m) = a.parts();
    if e >= 63 {
        return None;
    }
    let w = Wide::of(a);
    if e < -1 {
        return Some((w, 0));
    }
    // m * 2^(e-63)을 HALF_PI_66 * 2^-65로 나눈다. 같은 자리로 맞추면 m * 2^(e+2)
    let (mut r, mut q) = (m as u128, 0u32);
    let mut left = (e + 2) as u32;
    while left > 0 {
        let k = left.min(60);
        r <<= k;
        let t = r / HALF_PI_66;
        q = (((q as u64) << k) as u32).wrapping_add(t as u32);
        r -= t * HALF_PI_66;
        left -= k;
    }
    let mut s = a.neg();
    if r > HALF_PI_66 / 2 {
        r = HALF_PI_66 - r;
        q = q.wrapping_add(1);
        s = !s;
    }
    Some((Wide::fix(s, 127 - 65, r), if a.neg() { q.wrapping_neg() } else { q } & 3))
}
fn quad(r: Wide, q: u32) -> Wide {
    let v = if q & 1 == 1 { cos_w(r) } else { sin_w(r) };
    if q & 2 == 2 {
        v.minus()
    } else {
        v
    }
}
/// 사인과 코사인. 각도가 너무 크면 None(CPU는 C2를 켜고 아무것도 하지 않는다)
pub fn sin_cos(a: F80, md: Mode, ex: &mut u32) -> Option<(F80, F80)> {
    match a.class() {
        Class::Nan => return Some((nan2(a, a, ex), nan2(a, a, ex))),
        Class::Inf => return Some((invalid(ex), NAN)),
        Class::Zero => return Some((a, ONE)),
        _ => {}
    }
    let md = Mode { bits: 64, ..md };
    let (r, q) = reduce(a)?;
    Some((quad(r, q).pack(md, ex), quad(r, q + 1).pack(md, ex)))
}
pub fn tan(a: F80, md: Mode, ex: &mut u32) -> Option<F80> {
    match a.class() {
        Class::Nan => return Some(nan2(a, a, ex)),
        Class::Inf => return Some(invalid(ex)),
        Class::Zero => return Some(a),
        _ => {}
    }
    let (r, q) = reduce(a)?;
    Some(quad(r, q).div(quad(r, q + 1)).pack(Mode { bits: 64, ..md }, ex))
}
/// atan2(y, x)
pub fn atan2(y: F80, x: F80, md: Mode, ex: &mut u32) -> F80 {
    use Class::*;
    if y.is_nan() || x.is_nan() {
        return nan2(x, y, ex);
    }
    let md = Mode { bits: 64, ..md };
    let sign = |w: Wide| Wide { s: y.neg(), ..w };
    let quarter = |n: i32| Wide { e: PI.e - 2 + n, ..PI }; // 45도 × 2^n
    match (y.class(), x.class()) {
        (Zero, _) if !x.neg() => return y,
        (Zero, _) => return sign(PI).pack(md, ex),
        (Inf, Inf) if x.neg() => return sign(quarter(0).add(quarter(1))).pack(md, ex),
        (Inf, Inf) => return sign(quarter(0)).pack(md, ex),
        (Inf, _) | (_, Zero) => return sign(PI_2).pack(md, ex),
        (_, Inf) if x.neg() => return sign(PI).pack(md, ex),
        (_, Inf) => return F80::zero(y.neg()),
        _ => {}
    }
    let (b, a) = (Wide::of(y.abs()), Wide::of(x.abs()));
    let swap = (b.e, b.m) > (a.e, a.m);
    let t = if swap { a.div(b) } else { b.div(a) };
    // 가장 가까운 i/8을 빼면 남는 각도가 1/16보다 작아 급수가 금방 끝난다
    let i = if t.e < -4 { 0 } else { (t.m >> (123 - t.e)) as u32 + 1 >> 1 };
    let (mut r, mut base) = (t, Wide::ZERO);
    if i > 0 {
        let c = Wide::fix(false, 124, i as u128);
        r = t.add(c.minus()).div(W1.add(t.mul(c)));
        base = Wide::fix(false, -1, ATAN8[i as usize]);
    }
    let z = r.mul(r).frac();
    let mut v = base.add(r.mul(one_minus(series(z, &ODD))));
    if swap {
        v = PI_2.add(v.minus());
    }
    if x.neg() {
        v = PI.add(v.minus());
    }
    // y가 x보다 아주 작으면 몫 그대로다. 딱 떨어지는 몫은 반올림 표시를 남기지 않는다.
    if t.e < -64 && !swap && !x.neg() {
        return div(y.abs(), x.abs(), md, ex).signed(y.neg());
    }
    sign(v).pack(md, ex)
}
impl F80 {
    fn signed(self, s: bool) -> F80 {
        F80 { se: self.se & 0x7fff | (s as u16) << 15, ..self }
    }
}
/// 2^a - 1. |a| <= 1에서만 뜻이 있다
pub fn exp2m1(a: F80, md: Mode, ex: &mut u32) -> F80 {
    match a.class() {
        Class::Nan => return nan2(a, a, ex),
        Class::Zero => return a,
        Class::Inf => return if a.neg() { ONE.minus() } else { a },
        _ => {}
    }
    if a.abs() == ONE {
        return if a.neg() { F80 { m: TOP, se: 0xbffe } } else { ONE };
    }
    let (e, _) = a.parts();
    if e >= 0 {
        return a; // 진짜 CPU도 정해 두지 않은 값. 그대로 둔다
    }
    let y = Wide::of(a).mul(LN2);
    let f = Wide { s: false, ..y }.frac();
    let r = if a.neg() {
        y.mul(one_minus(series(f, &EXP)))
    } else {
        // 1 + f(c0 + f(c1 + …)). 합이 1을 넘지 않는다.
        let v = EXP.iter().rev().fold(0, |s, k| high(f, k + s));
        y.mul(W1.add(Wide::fix(false, -1, v)))
    };
    r.pack(Mode { bits: 64, ..md }, ex)
}
/// log2(1 + s로 나타낸 값). s = (f - 1) / (f + 1)
fn log2_of(s: Wide) -> Wide {
    let z = s.mul(s).frac();
    let v = ODD.iter().rev().fold(0, |t, k| high(z, k + t));
    s.mul(W1.add(Wide::fix(false, -1, v))).mul(TWO_LOG2E)
}
/// y * log2(x)
pub fn y_log2(y: F80, x: F80, md: Mode, ex: &mut u32) -> F80 {
    use Class::*;
    let md = Mode { bits: 64, ..md };
    if y.is_nan() || x.is_nan() {
        return nan2(x, y, ex);
    }
    let s = y.neg();
    match (y.class(), x.class()) {
        (Zero, Zero) => return invalid(ex),
        (_, Zero) => {
            if y.class() != Inf {
                *ex |= ZE;
            }
            return F80::inf(!s);
        }
        _ if x.neg() => return invalid(ex),
        (Zero, Inf) => return invalid(ex),
        (_, Inf) => return F80::inf(s),
        (Inf, _) => return if x == ONE { invalid(ex) } else { F80::inf(s != (x.cmp(ONE) == Some(std::cmp::Ordering::Less))) },
        _ => {}
    }
    let (mut e, m) = x.parts();
    if m == TOP {
        // 2의 거듭제곱은 딱 떨어진다
        return mul(y, F80::from_i64(e as i64), md, ex);
    }
    if y.is_zero() {
        return F80::zero(s != (e < 0));
    }
    // 자릿수를 루트 2로 나눠 1 근처로 모은다
    let mut f = Wide { s: false, e: 0, m: (m as u128) << 64 };
    if m > 0xb504_f333_f9de_6484 {
        f.e = -1;
        e += 1;
    }
    let l = log2_of(f.add(W1.minus()).div(f.add(W1)));
    let k = Wide::of(F80::from_i64(e as i64));
    k.add(l).mul(Wide::of(y)).pack(md, ex)
}
/// y * log2(x + 1)
pub fn y_log2p1(y: F80, x: F80, md: Mode, ex: &mut u32) -> F80 {
    use Class::*;
    let md = Mode { bits: 64, ..md };
    if y.is_nan() || x.is_nan() {
        return nan2(x, y, ex);
    }
    let s = x.neg() != y.neg();
    match (y.class(), x.class()) {
        (Zero, Inf) | (Inf, Zero) => return invalid(ex),
        (Zero, _) | (_, Zero) => return F80::zero(s),
        (Inf, _) => return F80::inf(s),
        (_, Inf) => return if x.neg() { invalid(ex) } else { F80::inf(s) },
        _ => {}
    }
    if x.neg() && x.parts().0 >= 0 {
        return invalid(ex);
    }
    if x.parts().0 >= -1 {
        // 정해진 범위(약 ±0.29) 밖이지만 진짜 CPU도 그럴듯한 답을 낸다
        return y_log2(y, add(x, ONE, md, ex), md, ex);
    }
    let w = Wide::of(x);
    let two = Wide { e: 1, ..W1 };
    log2_of(w.div(two.add(w))).mul(Wide::of(y)).pack(md, ex)
}
/// fldpi 같은 명령이 올리는 상수. 1, log2(10), log2(e), π, log10(2), ln(2), 0
pub fn constant(n: u32, md: Mode) -> F80 {
    let k = [L2T, LOG2E, PI, LG2, LN2];
    match n {
        0 => ONE,
        1..=5 => k[n as usize - 1].pack(Mode { bits: 64, ..md }, &mut 0),
        _ => ZERO,
    }
}
