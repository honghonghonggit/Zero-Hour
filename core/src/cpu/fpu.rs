//! 부동소수점(x87). 80비트 대신 64비트로 계산한다. 마지막 몇 비트는 진짜 CPU와 다를 수 있다.
use super::decode::{Arg, Insn};
use super::exec::Run;
use super::*;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct St {
    v: f64,
    /// 64비트 정수로 읽은 값. fild/fistp로 8바이트를 옮기는 프로그램이 있어서 원본을 지킨다.
    raw: Option<i64>,
    full: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Fpu {
    st: [St; 8],
    top: u32,
    pub cw: u32,
    cc: u32, // C0=1 C1=2 C2=4 C3=8
}

const E: St = St { v: 0.0, raw: None, full: false };

impl Fpu {
    pub fn new() -> Self {
        Fpu { st: [E; 8], top: 0, cw: 0x27f, cc: 0 }
    }
    pub fn feed(&self, f: &mut impl FnMut(u32)) {
        for s in &self.st {
            let b = s.v.to_bits();
            f(b as u32);
            f((b >> 32) as u32);
            f(s.full as u32 | (s.raw.is_some() as u32) << 1);
        }
        f(self.top | self.cw << 8 | self.cc << 24);
    }
    fn sw(&self) -> u32 {
        let c = self.cc;
        (c & 7) << 8 | self.top << 11 | (c >> 3 & 1) << 14
    }
    fn set_sw(&mut self, w: u32) {
        self.top = w >> 11 & 7;
        self.cc = w >> 8 & 7 | (w >> 14 & 1) << 3;
    }
    /// FXSAVE 모양의 앞 160바이트
    pub fn save(&self) -> [u8; 512] {
        let mut b = [0; 512];
        b[0..2].copy_from_slice(&(self.cw as u16).to_le_bytes());
        b[2..4].copy_from_slice(&(self.sw() as u16).to_le_bytes());
        b[4] = (0..8).fold(0, |a, k| a | (self.st[k].full as u8) << k);
        for k in 0..8 {
            let (lo, se) = to80(self.st[(self.top as usize + k) & 7].v);
            b[32 + 16 * k..40 + 16 * k].copy_from_slice(&lo.to_le_bytes());
            b[40 + 16 * k..42 + 16 * k].copy_from_slice(&se.to_le_bytes());
        }
        b
    }
    pub fn load(&mut self, b: &[u8]) {
        self.cw = u16::from_le_bytes([b[0], b[1]]) as u32;
        self.set_sw(u16::from_le_bytes([b[2], b[3]]) as u32);
        for k in 0..8 {
            let p = (self.top as usize + k) & 7;
            let lo = u64::from_le_bytes(b[32 + 16 * k..40 + 16 * k].try_into().unwrap());
            let v = from80(lo, u16::from_le_bytes([b[40 + 16 * k], b[41 + 16 * k]]));
            self.st[p] = St { v, raw: None, full: b[4] >> p & 1 == 1 };
        }
    }
    fn round(&self, v: f64) -> f64 {
        match self.cw >> 10 & 3 {
            0 => v.round_ties_even(),
            1 => v.floor(),
            2 => v.ceil(),
            _ => v.trunc(),
        }
    }
    fn prec(&self, v: f64) -> f64 {
        if self.cw >> 8 & 3 == 0 {
            v as f32 as f64
        } else {
            v
        }
    }
}

fn from80(lo: u64, se: u16) -> f64 {
    let sign = if se & 0x8000 != 0 { -1.0 } else { 1.0 };
    let e = (se & 0x7fff) as i32;
    if e == 0x7fff {
        return if lo << 1 == 0 { sign * f64::INFINITY } else { f64::NAN };
    }
    if lo == 0 {
        return sign * 0.0;
    }
    let (a, b) = ((e - 16383 - 63) / 2, (e - 16383 - 63) - (e - 16383 - 63) / 2);
    sign * (lo as f64) * 2f64.powi(a) * 2f64.powi(b)
}
fn to80(v: f64) -> (u64, u16) {
    let b = v.to_bits();
    let s = ((b >> 63) as u16) << 15;
    let (e, m) = ((b >> 52 & 0x7ff) as i32, b & ((1 << 52) - 1));
    match e {
        0 if m == 0 => (0, s),
        0 => {
            let k = m.leading_zeros();
            (m << k, s | (16383 - 1022 + 11 - k as i32) as u16)
        }
        0x7ff => (1 << 63 | m << 11, s | 0x7fff),
        _ => (1 << 63 | m << 11, s | (e - 1023 + 16383) as u16),
    }
}

impl<T: Trace> Run<'_, T> {
    fn slot(&self, n: u32) -> usize {
        ((self.c.fpu.top + n) & 7) as usize
    }
    fn fget(&mut self, n: u32) -> St {
        let p = self.slot(n);
        if T::ON {
            self.t.reg(false, LOC_FPU + p as u32 * 8, 8);
        }
        let s = self.c.fpu.st[p];
        if s.full {
            s
        } else {
            St { v: f64::NAN, raw: None, full: true }
        }
    }
    fn fset(&mut self, n: u32, v: f64) {
        let v = self.c.fpu.prec(v);
        self.fput(n, St { v, raw: None, full: true });
    }
    fn fput(&mut self, n: u32, s: St) {
        let p = self.slot(n);
        if T::ON {
            self.t.reg(true, LOC_FPU + p as u32 * 8, 8);
        }
        self.c.fpu.st[p] = s;
    }
    fn fpush(&mut self, s: St) {
        self.c.fpu.top = (self.c.fpu.top + 7) & 7;
        self.fput(0, s);
    }
    fn fpushv(&mut self, v: f64) {
        self.fpush(St { v, raw: None, full: true });
    }
    fn fpop(&mut self) {
        let p = self.slot(0);
        self.c.fpu.st[p].full = false;
        self.c.fpu.top = (self.c.fpu.top + 1) & 7;
    }
    fn fcmp(&mut self, a: f64, b: f64) {
        self.c.fpu.cc = match a.partial_cmp(&b) {
            None => 1 | 4 | 8,
            Some(std::cmp::Ordering::Less) => 1,
            Some(std::cmp::Ordering::Equal) => 8,
            _ => 0,
        };
    }
    fn fcomi(&mut self, a: f64, b: f64) {
        let f = match a.partial_cmp(&b) {
            None => ZF | PF | CF,
            Some(std::cmp::Ordering::Less) => CF,
            Some(std::cmp::Ordering::Equal) => ZF,
            _ => 0,
        };
        if T::ON {
            self.t.reg(true, LOC_FLAGS, 1);
        }
        self.c.fl = self.c.fl & !(ZF | PF | CF | OF | SF | AF) | f;
    }
    fn rm64(&mut self, a: u32) -> Result<u64, Trap> {
        Ok(self.rm(a, 4)? as u64 | (self.rm(a.wrapping_add(4), 4)? as u64) << 32)
    }
    fn wm64(&mut self, a: u32, v: u64) -> Result<(), Trap> {
        self.m.write(a.wrapping_add(7), self.m.read(a.wrapping_add(7), 1)?, 1)?; // 반만 써지지 않게 미리 확인
        self.wm(a, v as u32, 4)?;
        self.wm(a.wrapping_add(4), (v >> 32) as u32, 4)
    }
}

fn arith(op: u32, a: f64, b: f64) -> f64 {
    match op {
        0 => a + b,
        1 => a * b,
        4 => a - b,
        5 => b - a,
        6 => a / b,
        _ => b / a,
    }
}

pub fn exec<T: Trace>(x: &mut Run<T>, i: &Insn) -> Result<(), Trap> {
    let (grp, md) = (i.ext >> 8, i.ext & 255);
    let op = md >> 3 & 7;
    if i.a == Arg::Mem {
        let a = x.ea(i);
        match (grp, op) {
            (0 | 2 | 4 | 6, _) => {
                let b = match grp {
                    0 => f32::from_bits(x.rm(a, 4)?) as f64,
                    2 => x.rm(a, 4)? as i32 as f64,
                    4 => f64::from_bits(x.rm64(a)?),
                    _ => x.rm(a, 2)? as i16 as f64,
                };
                let s = x.fget(0).v;
                match op {
                    2 | 3 => {
                        x.fcmp(s, b);
                        if op == 3 {
                            x.fpop();
                        }
                    }
                    _ => x.fset(0, arith(op, s, b)),
                }
            }
            (1, 0) => {
                let v = f32::from_bits(x.rm(a, 4)?) as f64;
                x.fpushv(v);
            }
            (5, 0) => {
                let v = f64::from_bits(x.rm64(a)?);
                x.fpushv(v);
            }
            (1, 2 | 3) => {
                let v = x.fget(0).v as f32;
                x.wm(a, v.to_bits(), 4)?;
                if op == 3 {
                    x.fpop();
                }
            }
            (5, 2 | 3) => {
                let v = x.fget(0).v;
                x.wm64(a, v.to_bits())?;
                if op == 3 {
                    x.fpop();
                }
            }
            (3, 0) => {
                let v = x.rm(a, 4)? as i32 as f64;
                x.fpushv(v);
            }
            (7, 0) => {
                let v = x.rm(a, 2)? as i16 as f64;
                x.fpushv(v);
            }
            // 십진수 열여덟 자리로 읽고 쓴다(fbld, fbstp). 델파이의 돈 형식이 쓴다.
            (7, 4) => {
                let (lo, hi) = (x.rm64(a)?, x.rm(a.wrapping_add(8), 2)?);
                let digits = |v: u64, n: u32| (0..n).rev().fold(0i64, |s, i| s * 10 + (v >> (4 * i) & 15) as i64);
                let v = digits(hi as u64 & 0xff, 2) * 10i64.pow(16) + digits(lo, 16);
                let neg = hi & 0x8000 != 0;
                // 정수에는 -0이 없으므로 부호는 실수 쪽에서 붙인다
                x.fpush(St { v: if neg { -(v as f64) } else { v as f64 }, raw: Some(if neg { -v } else { v }), full: true });
            }
            (7, 6) => {
                let s = x.fget(0);
                let f = x.c.fpu.round(s.v);
                let v = s.raw.unwrap_or(if f.abs() < 1e18 { f as i64 } else { i64::MIN });
                if v.unsigned_abs() < 10u64.pow(18) {
                    let (mut n, mut b) = (v.unsigned_abs(), [0u8; 10]);
                    for d in b.iter_mut().take(9) {
                        *d = (n % 10 | n / 10 % 10 << 4) as u8;
                        n /= 100;
                    }
                    b[9] = if f.is_sign_negative() { 0x80 } else { 0 };
                    x.wm64(a, u64::from_le_bytes(b[..8].try_into().unwrap()))?;
                    x.wm(a.wrapping_add(8), u16::from_le_bytes([b[8], b[9]]) as u32, 2)?;
                } else {
                    // 열여덟 자리를 넘으면 CPU는 "값이 없음" 표시를 적는다
                    x.wm64(a, 0xc000_0000_0000_0000)?;
                    x.wm(a.wrapping_add(8), 0xffff, 2)?;
                }
                x.fpop();
            }
            (7, 5) => {
                let v = x.rm64(a)? as i64;
                x.fpush(St { v: v as f64, raw: Some(v), full: true });
            }
            // 정수로 저장. 1번(fisttp)은 늘 버림이다.
            (3 | 7, 1 | 2 | 3) | (5, 1) | (7, 7) => {
                let s = x.fget(0);
                let v = if op == 1 { s.v.trunc() } else { x.c.fpu.round(s.v) };
                let (bits, wide) = match (grp, op) {
                    (3, _) => (32, false),
                    (5, 1) | (7, 7) => (64, true),
                    _ => (16, false),
                };
                let lim = 2f64.powi(bits - 1);
                let n = if v >= -lim && v < lim { v as i64 } else { i64::MIN >> (64 - bits) };
                if wide {
                    x.wm64(a, s.raw.unwrap_or(n) as u64)?;
                } else {
                    x.wm(a, n as u32 & if bits == 16 { 0xffff } else { u32::MAX }, bits as u32 / 8)?;
                }
                if op != 2 {
                    x.fpop();
                }
            }
            (3, 5) => {
                let lo = x.rm64(a)?;
                let se = x.rm(a.wrapping_add(8), 2)? as u16;
                x.fpushv(from80(lo, se));
            }
            (3, 7) => {
                let s = x.fget(0);
                let (lo, se) = match s.raw {
                    Some(0) | None => to80(s.v),
                    Some(r) => {
                        let u = r.unsigned_abs();
                        let k = u.leading_zeros();
                        (u << k, (16383 + 63 - k as i32) as u16 | if r < 0 { 0x8000 } else { 0 })
                    }
                };
                x.wm(a.wrapping_add(8), se as u32, 2)?;
                x.wm64(a, lo)?;
                x.fpop();
            }
            (1, 5) => x.c.fpu.cw = x.rm(a, 2)?,
            (1, 7) => {
                let v = x.c.fpu.cw;
                x.wm(a, v, 2)?;
            }
            (5, 7) => {
                let v = x.c.fpu.sw();
                x.wm(a, v, 2)?;
            }
            (1, 6) => {
                let mut tag = 0;
                for k in 0..8 {
                    if !x.c.fpu.st[k].full {
                        tag |= 3 << (2 * k);
                    }
                }
                let v = [x.c.fpu.cw | 0xffff0000, x.c.fpu.sw() | 0xffff0000, tag | 0xffff0000, 0, 0, 0, 0];
                for (k, v) in v.iter().enumerate() {
                    x.wm(a.wrapping_add(4 * k as u32), *v, 4)?;
                }
            }
            (1, 4) => {
                let cw = x.rm(a, 2)?;
                let sw = x.rm(a.wrapping_add(4), 2)?;
                let tag = x.rm(a.wrapping_add(8), 2)?;
                x.c.fpu.cw = cw;
                x.c.fpu.set_sw(sw);
                for k in 0..8 {
                    x.c.fpu.st[k].full = tag >> (2 * k) & 3 != 3;
                }
            }
            _ => return Err(Trap::Unknown),
        }
        return Ok(());
    }
    let n = md & 7;
    match (grp, op) {
        (0, 2 | 3) | (4, 2 | 3) | (5, 4 | 5) => {
            let (a, b) = (x.fget(0).v, x.fget(n).v);
            x.fcmp(a, b);
            if op & 1 == 1 {
                x.fpop();
            }
        }
        (0, _) => {
            let (a, b) = (x.fget(0).v, x.fget(n).v);
            x.fset(0, arith(op, a, b));
        }
        (6, 3) if n == 1 => {
            let (a, b) = (x.fget(0).v, x.fget(1).v);
            x.fcmp(a, b);
            x.fpop();
            x.fpop();
        }
        (2, 5) if n == 1 => {
            let (a, b) = (x.fget(0).v, x.fget(1).v);
            x.fcmp(a, b);
            x.fpop();
            x.fpop();
        }
        // 받는 쪽이 st(n)이면 빼기와 나누기의 방향 비트가 뒤집혀 있다.
        (4 | 6, 0 | 1 | 4..=7) => {
            let (a, b) = (x.fget(n).v, x.fget(0).v);
            let op = if op >= 4 { op ^ 1 } else { op };
            x.fset(n, arith(op, a, b));
            if grp == 6 {
                x.fpop();
            }
        }
        (1, 0) => {
            let v = x.fget(n);
            x.fpush(v);
        }
        (1, 1) => {
            let (a, b) = (x.fget(0), x.fget(n));
            x.fput(0, b);
            x.fput(n, a);
        }
        (5, 2 | 3) => {
            let v = x.fget(0);
            x.fput(n, v);
            if op == 3 {
                x.fpop();
            }
        }
        (5, 0) => {
            let p = x.slot(n);
            x.c.fpu.st[p].full = false;
        }
        (2 | 3, 0..=3) => {
            let f = x.c.fl;
            let c = match op {
                0 => f & CF != 0,
                1 => f & ZF != 0,
                2 => f & (CF | ZF) != 0,
                _ => f & PF != 0,
            };
            if c == (grp == 2) {
                let v = x.fget(n);
                x.fput(0, v);
            }
        }
        (3 | 7, 5 | 6) => {
            let (a, b) = (x.fget(0).v, x.fget(n).v);
            x.fcomi(a, b);
            if grp == 7 {
                x.fpop();
            }
        }
        (3, 4) => match n {
            2 => x.c.fpu.cc = 0,
            3 => x.c.fpu = Fpu { cw: 0x37f, ..Fpu::new() },
            _ => {}
        },
        (7, 4) if n == 0 => {
            if T::ON {
                x.t.reg(true, 0, 2);
            }
            let v = x.c.fpu.sw();
            x.set(0, v, 2);
        }
        (1, 2) if n == 0 => {}
        (1, 4) => {
            let v = x.fget(0).v;
            match n {
                0 => x.fset(0, -v),
                1 => x.fset(0, v.abs()),
                4 => x.fcmp(v, 0.0),
                5 => {
                    let empty = !x.c.fpu.st[x.slot(0)].full;
                    let k = match v.classify() {
                        _ if empty => 9,
                        std::num::FpCategory::Nan => 1,
                        std::num::FpCategory::Infinite => 5,
                        std::num::FpCategory::Zero => 8,
                        _ => 4,
                    };
                    x.c.fpu.cc = k | if v.is_sign_negative() { 2 } else { 0 };
                }
                _ => return Err(Trap::Unknown),
            }
        }
        (1, 5) if n < 7 => {
            use std::f64::consts::*;
            x.fpushv([1.0, LOG2_10, LOG2_E, PI, LOG10_2, LN_2, 0.0][n as usize]);
        }
        (1, 6 | 7) => {
            let a = x.fget(0).v;
            match md & 15 {
                0 => x.fset(0, (a * std::f64::consts::LN_2).exp_m1()),
                1 | 9 => {
                    let y = x.fget(1).v;
                    let l = if md & 15 == 1 { a.log2() } else { a.ln_1p() / std::f64::consts::LN_2 };
                    x.fset(1, y * l);
                    x.fpop();
                }
                2 => {
                    x.fset(0, a.tan());
                    x.fpushv(1.0);
                }
                3 => {
                    let y = x.fget(1).v;
                    x.fset(1, y.atan2(a));
                    x.fpop();
                }
                4 => {
                    let e = if a == 0.0 { f64::NEG_INFINITY } else { ilogb(a) as f64 };
                    x.fset(0, e);
                    x.fpushv(if a == 0.0 { a } else { a / 2f64.powi(ilogb(a)) });
                }
                5 | 8 => {
                    let b = x.fget(1).v;
                    let mut q = a / b;
                    q = if md & 15 == 8 { q.trunc() } else { q.round_ties_even() };
                    let r = if md & 15 == 8 { a % b } else { a - q * b };
                    x.fset(0, r);
                    let q = q.abs() as u64;
                    x.c.fpu.cc = ((q >> 2 & 1) | (q & 1) << 1 | (q >> 1 & 1) << 3) as u32;
                }
                6 => x.c.fpu.top = (x.c.fpu.top + 7) & 7,
                7 => x.c.fpu.top = (x.c.fpu.top + 1) & 7,
                10 => x.fset(0, a.sqrt()),
                11 => {
                    x.fset(0, a.sin());
                    x.fpushv(a.cos());
                }
                12 => {
                    let v = x.c.fpu.round(a);
                    x.fset(0, v);
                }
                13 => {
                    let k = x.fget(1).v.trunc().clamp(-5000.0, 5000.0) as i32;
                    x.fset(0, a * 2f64.powi(k / 2) * 2f64.powi(k - k / 2));
                }
                14 => x.fset(0, a.sin()),
                _ => x.fset(0, a.cos()),
            }
            if matches!(md & 15, 2 | 11 | 14 | 15) {
                x.c.fpu.cc &= !4;
            }
        }
        _ => return Err(Trap::Unknown),
    }
    Ok(())
}

fn ilogb(v: f64) -> i32 {
    let e = (v.to_bits() >> 52 & 0x7ff) as i32;
    if e == 0 {
        ilogb(v * 2f64.powi(64)) - 64
    } else {
        e - 1023
    }
}
