//! 부동소수점 계산기(x87). 셈은 f80.rs가 하고, 여기서는 여덟 칸짜리 쌓기 자리와 명령을 다룬다.
use super::decode::{Arg, Insn};
use super::exec::Run;
use super::f80::{self, Mode, F80, IE};
use super::*;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct St {
    v: F80,
    full: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Fpu {
    st: [St; 8],
    top: u32,
    pub cw: u32,
    cc: u32, // C0=1 C1=2 C2=4 C3=8
    /// 지금까지 생긴 예외 표시(상태 단어의 아래 일곱 비트). "딱 떨어지지 않음"은 적지 않는다.
    ex: u32,
}

const E: St = St { v: f80::ZERO, full: false };
const STACK: u32 = 0x40;

impl Fpu {
    pub fn new() -> Self {
        Fpu { st: [E; 8], top: 0, cw: 0x27f, cc: 0, ex: 0 }
    }
    pub fn feed(&self, f: &mut impl FnMut(u32)) {
        for s in &self.st {
            f(s.v.m as u32);
            f((s.v.m >> 32) as u32);
            f(s.v.se as u32 | (s.full as u32) << 16);
        }
        f(self.top | self.cw << 8 | self.cc << 24);
        f(self.ex);
    }
    /// 막아 두지 않은 예외가 기다리고 있나
    pub fn pending(&self) -> u32 {
        self.ex & !self.cw & 0x3f
    }
    pub fn stack_fault(&self) -> bool {
        self.ex & STACK != 0
    }
    fn sw(&self) -> u32 {
        let c = self.cc;
        self.ex | (self.pending() != 0) as u32 * 0x8080 | (c & 7) << 8 | self.top << 11 | (c >> 3 & 1) << 14
    }
    fn set_sw(&mut self, w: u32) {
        self.top = w >> 11 & 7;
        self.cc = w >> 8 & 7 | (w >> 14 & 1) << 3;
        self.ex = w & 0x7f;
    }
    fn mode(&self) -> Mode {
        Mode { bits: [24, 64, 53, 64][(self.cw >> 8 & 3) as usize], rc: self.cw >> 10 & 3 }
    }
    /// FXSAVE 모양의 앞 160바이트
    pub fn save(&self) -> [u8; 512] {
        let mut b = [0; 512];
        b[0..2].copy_from_slice(&(self.cw as u16).to_le_bytes());
        b[2..4].copy_from_slice(&(self.sw() as u16).to_le_bytes());
        b[4] = (0..8).fold(0, |a, k| a | (self.st[k].full as u8) << k);
        for k in 0..8 {
            let v = self.st[(self.top as usize + k) & 7].v;
            b[32 + 16 * k..40 + 16 * k].copy_from_slice(&v.m.to_le_bytes());
            b[40 + 16 * k..42 + 16 * k].copy_from_slice(&v.se.to_le_bytes());
        }
        b
    }
    /// 맨 위의 값을 꺼낸다. .NET이 네이티브 함수의 실수 답을 받을 때 쓴다.
    pub fn pop(&mut self) -> f64 {
        let s = &mut self.st[self.top as usize & 7];
        s.full = false;
        self.top = (self.top + 1) & 7;
        s.v.to_f64(0, &mut 0)
    }
    pub fn push(&mut self, v: f64) {
        self.top = (self.top + 7) & 7;
        self.st[self.top as usize] = St { v: F80::from_f64(v), full: true };
    }
    pub fn load(&mut self, b: &[u8]) {
        self.cw = u16::from_le_bytes([b[0], b[1]]) as u32;
        self.set_sw(u16::from_le_bytes([b[2], b[3]]) as u32);
        for k in 0..8 {
            let p = (self.top as usize + k) & 7;
            let m = u64::from_le_bytes(b[32 + 16 * k..40 + 16 * k].try_into().unwrap());
            let se = u16::from_le_bytes([b[40 + 16 * k], b[41 + 16 * k]]);
            self.st[p] = St { v: F80 { m, se }, full: b[4] >> p & 1 == 1 };
        }
    }
}

impl<T: Trace, const L: bool> Run<'_, T, L> {
    fn slot(&self, n: u32) -> usize {
        ((self.c.fpu.top + n) & 7) as usize
    }
    fn fget(&mut self, n: u32) -> F80 {
        let p = self.slot(n);
        if T::ON {
            self.t.reg(false, LOC_FPU + p as u32 * 8, 8);
        }
        let s = self.c.fpu.st[p];
        if s.full {
            s.v
        } else {
            self.c.fpu.ex |= IE | STACK;
            self.c.fpu.cc &= !2;
            f80::NAN
        }
    }
    fn fput(&mut self, n: u32, v: F80) {
        let p = self.slot(n);
        if T::ON {
            self.t.reg(true, LOC_FPU + p as u32 * 8, 8);
        }
        self.c.fpu.st[p] = St { v, full: true };
    }
    fn fpush(&mut self, v: F80) {
        self.c.fpu.top = (self.c.fpu.top + 7) & 7;
        let over = self.c.fpu.st[self.c.fpu.top as usize].full;
        if over {
            self.c.fpu.ex |= IE | STACK;
            self.c.fpu.cc |= 2;
        }
        self.fput(0, if over { f80::NAN } else { v });
    }
    fn fpop(&mut self) {
        let p = self.slot(0);
        self.c.fpu.st[p].full = false;
        self.c.fpu.top = (self.c.fpu.top + 1) & 7;
    }
    /// 비교. quiet면 조용한 NaN에는 예외를 적지 않는다(fucom).
    fn forder(&mut self, a: F80, b: F80, quiet: bool) -> Option<std::cmp::Ordering> {
        let r = a.cmp(b);
        if r.is_none() && !(quiet && [a, b].iter().all(|v| !v.is_nan() || v.m >> 62 == 3)) {
            self.c.fpu.ex |= IE;
        }
        r
    }
    fn fcmp(&mut self, a: F80, b: F80, quiet: bool) {
        self.c.fpu.cc = match self.forder(a, b, quiet) {
            None => 1 | 4 | 8,
            Some(std::cmp::Ordering::Less) => 1,
            Some(std::cmp::Ordering::Equal) => 8,
            _ => 0,
        };
    }
    fn fcomi(&mut self, a: F80, b: F80, quiet: bool) {
        let f = match self.forder(a, b, quiet) {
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
        self.rm(a, 8)
    }
    fn wm64(&mut self, a: u32, v: u64) -> Result<(), Trap> {
        self.wm(a, v, 8)
    }
    fn arith(&mut self, op: u32, a: F80, b: F80) -> F80 {
        let (md, ex) = (self.c.fpu.mode(), &mut self.c.fpu.ex);
        match op {
            0 => f80::add(a, b, md, ex),
            1 => f80::mul(a, b, md, ex),
            4 => f80::sub(a, b, md, ex),
            5 => f80::sub(b, a, md, ex),
            6 => f80::div(a, b, md, ex),
            _ => f80::div(b, a, md, ex),
        }
    }
    /// 메모리의 4바이트, 8바이트 실수. 신호를 내는 NaN은 조용한 것으로 바꾸고 표시를 남긴다.
    fn from_float(&mut self, bits: u64, wide: bool) -> F80 {
        let (v, sig) = if wide {
            (f64::from_bits(bits), bits << 1 > 0x7ff << 53 && bits >> 51 & 1 == 0)
        } else {
            // f32에서 f64로 넓히는 것은 늘 정확하지만 NaN의 자릿수는 손으로 옮긴다
            let b = bits as u32;
            if b << 1 > 0xff << 24 {
                (f64::from_bits((b as u64 >> 31) << 63 | 0x7ff << 52 | (b as u64 & 0x7f_ffff) << 29), b >> 22 & 1 == 0)
            } else {
                (f32::from_bits(b) as f64, false)
            }
        };
        if sig {
            self.c.fpu.ex |= IE;
        }
        F80::from_f64(v)
    }
    fn env(&mut self, a: u32) -> Result<(), Trap> {
        let mut tag = 0;
        for k in 0..8 {
            let s = self.c.fpu.st[k];
            tag |= (if !s.full { 3 } else if s.v.is_zero() { 1 } else if s.v.is_nan() || s.v.is_inf() || s.v.denormal() { 2 } else { 0 }) << (2 * k);
        }
        let v = [self.c.fpu.cw | 0xffff0000, self.c.fpu.sw() | 0xffff0000, tag | 0xffff0000, 0, 0, 0, 0xffff0000];
        for (k, v) in v.iter().enumerate() {
            self.wm(a.wrapping_add(4 * k as u32), *v as u64, 4)?;
        }
        Ok(())
    }
    fn set_env(&mut self, a: u32) -> Result<(), Trap> {
        let cw = self.rm(a, 2)? as u32;
        let sw = self.rm(a.wrapping_add(4), 2)? as u32;
        let tag = self.rm(a.wrapping_add(8), 2)? as u32;
        self.c.fpu.cw = cw;
        self.c.fpu.set_sw(sw);
        for k in 0..8 {
            self.c.fpu.st[k].full = tag >> (2 * k) & 3 != 3;
        }
        Ok(())
    }
    fn store80(&mut self, a: u32, v: F80) -> Result<(), Trap> {
        self.wm(a.wrapping_add(8), v.se as u64, 2)?;
        self.wm64(a, v.m)
    }
    fn load80(&mut self, a: u32) -> Result<F80, Trap> {
        Ok(F80 { m: self.rm64(a)?, se: self.rm(a.wrapping_add(8), 2)? as u16 })
    }
}

pub fn exec<T: Trace, const L: bool>(x: &mut Run<T, L>, i: &Insn) -> Result<(), Trap> {
    let (grp, md) = (i.ext >> 8, i.ext & 255);
    let op = md >> 3 & 7;
    let mem = i.a == Arg::Mem;
    // 막아 두지 않은 예외는 다음 계산 명령에서 터진다. 상태를 보거나 비우는 명령은 기다리지 않는다.
    if x.c.fpu.pending() != 0 && !matches!((mem, grp, op), (true, 1, 6 | 7) | (true, 5, 6 | 7) | (false, 7, 4) | (false, 3, 4)) {
        return Err(Trap::Float);
    }
    let rc = x.c.fpu.cw >> 10 & 3;
    if mem {
        let a = x.ea(i);
        match (grp, op) {
            (0 | 2 | 4 | 6, _) => {
                let b = match grp {
                    0 => x.rm(a, 4)? as u64,
                    2 => x.rm(a, 4)? as i32 as u64,
                    4 => x.rm64(a)?,
                    _ => x.rm(a, 2)? as i16 as u64,
                };
                let b = if grp & 2 == 2 { F80::from_i64(b as i64) } else { x.from_float(b, grp == 4) };
                let s = x.fget(0);
                match op {
                    2 | 3 => {
                        x.fcmp(s, b, false);
                        if op == 3 {
                            x.fpop();
                        }
                    }
                    _ => {
                        let v = x.arith(op, s, b);
                        x.fput(0, v);
                    }
                }
            }
            (1, 0) => {
                let v = x.rm(a, 4)? as u64;
                let v = x.from_float(v, false);
                x.fpush(v);
            }
            (5, 0) => {
                let v = x.rm64(a)?;
                let v = x.from_float(v, true);
                x.fpush(v);
            }
            (1, 2 | 3) => {
                let v = x.fget(0);
                let v = v.to_f32(rc, &mut x.c.fpu.ex);
                x.wm(a, v as u64, 4)?;
                if op == 3 {
                    x.fpop();
                }
            }
            (5, 2 | 3) => {
                let v = x.fget(0);
                let v = v.to_f64(rc, &mut x.c.fpu.ex);
                x.wm64(a, v.to_bits())?;
                if op == 3 {
                    x.fpop();
                }
            }
            (3, 0) => {
                let v = x.rm(a, 4)? as i32;
                x.fpush(F80::from_i64(v as i64));
            }
            (7, 0) => {
                let v = x.rm(a, 2)? as i16;
                x.fpush(F80::from_i64(v as i64));
            }
            // 십진수 열여덟 자리로 읽고 쓴다(fbld, fbstp). 델파이의 돈 형식이 쓴다.
            (7, 4) => {
                let (lo, hi) = (x.rm64(a)?, x.rm(a.wrapping_add(8), 2)?);
                let digits = |v: u64, n: u32| (0..n).rev().fold(0i64, |s, i| s * 10 + (v >> (4 * i) & 15) as i64);
                let v = F80::from_i64(digits(hi as u64 & 0xff, 2) * 10i64.pow(16) + digits(lo, 16));
                x.fpush(if hi & 0x8000 != 0 { v.minus() } else { v });
            }
            (7, 6) => {
                let s = x.fget(0);
                match s.to_int(rc, 64).filter(|v| v.unsigned_abs() < 10u64.pow(18)) {
                    Some(v) => {
                        let (mut n, mut b) = (v.unsigned_abs(), [0u8; 10]);
                        for d in b.iter_mut().take(9) {
                            *d = (n % 10 | n / 10 % 10 << 4) as u8;
                            n /= 100;
                        }
                        b[9] = if s.neg() { 0x80 } else { 0 };
                        x.wm64(a, u64::from_le_bytes(b[..8].try_into().unwrap()))?;
                        x.wm(a.wrapping_add(8), u16::from_le_bytes([b[8], b[9]]) as u64, 2)?;
                    }
                    None => {
                        // 열여덟 자리를 넘으면 CPU는 "값이 없음" 표시를 적는다
                        x.c.fpu.ex |= IE;
                        x.wm64(a, 0xc000_0000_0000_0000)?;
                        x.wm(a.wrapping_add(8), 0xffff, 2)?;
                    }
                }
                x.fpop();
            }
            (7, 5) => {
                let v = x.rm64(a)? as i64;
                x.fpush(F80::from_i64(v));
            }
            // 정수로 저장. 1번(fisttp)은 늘 버림이다.
            (3 | 7, 1 | 2 | 3) | (5, 1) | (7, 7) => {
                let s = x.fget(0);
                let bits = match (grp, op) {
                    (3, _) => 32,
                    (5, 1) | (7, 7) => 64,
                    _ => 16,
                };
                let n = s.to_int(if op == 1 { 3 } else { rc }, bits).unwrap_or_else(|| {
                    x.c.fpu.ex |= IE;
                    i64::MIN >> (64 - bits)
                });
                if bits == 64 {
                    x.wm64(a, n as u64)?;
                } else {
                    x.wm(a, n as u64 & if bits == 16 { 0xffff } else { 0xffff_ffff }, bits / 8)?;
                }
                if op != 2 {
                    x.fpop();
                }
            }
            (3, 5) => {
                let v = x.load80(a)?;
                x.fpush(v);
            }
            (3, 7) => {
                let v = x.fget(0);
                x.store80(a, v)?;
                x.fpop();
            }
            (1, 5) => x.c.fpu.cw = x.rm(a, 2)? as u32 & 0x1f7f | 0x40,
            (1, 7) => {
                let v = x.c.fpu.cw;
                x.wm(a, v as u64, 2)?;
            }
            (5, 7) => {
                let v = x.c.fpu.sw();
                x.wm(a, v as u64, 2)?;
            }
            (1, 6) => {
                x.env(a)?;
                x.c.fpu.cw |= 0x3f; // 적어 둔 뒤에는 예외를 모두 막는다
            }
            (1, 4) => x.set_env(a)?,
            // 계산기 전체를 적고 비우기(fnsave), 되돌리기(frstor)
            (5, 6) => {
                x.env(a)?;
                for n in 0..8 {
                    let v = x.c.fpu.st[x.slot(n)].v;
                    x.store80(a.wrapping_add(28 + 10 * n), v)?;
                }
                x.c.fpu = Fpu { cw: 0x37f, ..Fpu::new() };
            }
            (5, 4) => {
                x.set_env(a)?;
                for n in 0..8 {
                    let v = x.load80(a.wrapping_add(28 + 10 * n))?;
                    let p = x.slot(n);
                    x.c.fpu.st[p].v = v;
                }
            }
            _ => return Err(Trap::Unknown),
        }
        return Ok(());
    }
    let n = md & 7;
    match (grp, op) {
        (0, 2 | 3) | (4, 2 | 3) | (5, 4 | 5) => {
            let (a, b) = (x.fget(0), x.fget(n));
            x.fcmp(a, b, grp == 5);
            if op & 1 == 1 {
                x.fpop();
            }
        }
        (0, _) => {
            let (a, b) = (x.fget(0), x.fget(n));
            let v = x.arith(op, a, b);
            x.fput(0, v);
        }
        (6, 3) | (2, 5) if n == 1 => {
            let (a, b) = (x.fget(0), x.fget(1));
            x.fcmp(a, b, grp == 2);
            x.fpop();
            x.fpop();
        }
        // 받는 쪽이 st(n)이면 빼기와 나누기의 방향 비트가 뒤집혀 있다.
        (4 | 6, 0 | 1 | 4..=7) => {
            let (a, b) = (x.fget(n), x.fget(0));
            let op = if op >= 4 { op ^ 1 } else { op };
            let v = x.arith(op, a, b);
            x.fput(n, v);
            if grp == 6 {
                x.fpop();
            }
        }
        (1, 0) => {
            let v = x.fget(n);
            x.fpush(v);
        }
        (1, 1) | (5 | 7, 1) => {
            let (a, b) = (x.fget(0), x.fget(n));
            x.fput(0, b);
            x.fput(n, a);
        }
        (5, 2 | 3) | (7, 2 | 3) | (1, 3) => {
            let v = x.fget(0);
            x.fput(n, v);
            if op == 3 || grp == 7 {
                x.fpop();
            }
        }
        // ffree, 그리고 문서에 없지만 오래된 컴파일러가 쓰는 ffreep
        (5 | 7, 0) => {
            let p = x.slot(n);
            x.c.fpu.st[p].full = false;
            if grp == 7 {
                x.fpop();
            }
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
            let (a, b) = (x.fget(0), x.fget(n));
            x.fcomi(a, b, op == 5);
            if grp == 7 {
                x.fpop();
            }
        }
        (3, 4) => match n {
            2 => x.c.fpu.ex = 0,
            3 => x.c.fpu = Fpu { cw: 0x37f, ..Fpu::new() },
            _ => {}
        },
        (7, 4) if n == 0 => {
            if T::ON {
                x.t.reg(true, 0, 2);
            }
            let v = x.c.fpu.sw();
            x.set(0, v as u64, 2);
        }
        (1, 2) if n == 0 => {}
        (1, 4) => {
            // fxam은 빈 자리를 봐도 되는 명령이라 먼저 가른다
            if n == 5 {
                let s = x.c.fpu.st[x.slot(0)];
                let k = match s.v {
                    _ if !s.full => 9,
                    v if v.is_nan() => (v.se & 0x7fff == 0x7fff && v.m >> 63 == 1) as u32,
                    v if v.is_inf() => 5,
                    v if v.is_zero() => 8,
                    v if v.denormal() => 12,
                    _ => 4,
                };
                x.c.fpu.cc = k | if s.v.neg() { 2 } else { 0 };
                return Ok(());
            }
            let v = x.fget(0);
            match n {
                0 => x.fput(0, v.minus()),
                1 => x.fput(0, v.abs()),
                4 => x.fcmp(v, f80::ZERO, false),
                _ => return Err(Trap::Unknown),
            }
        }
        (1, 5) if n < 7 => {
            let v = f80::constant(n, x.c.fpu.mode());
            x.fpush(v);
        }
        (1, 6 | 7) => {
            let (mode, k) = (x.c.fpu.mode(), md & 15);
            match k {
                6 => {
                    x.c.fpu.top = (x.c.fpu.top + 7) & 7;
                    return Ok(());
                }
                7 => {
                    x.c.fpu.top = (x.c.fpu.top + 1) & 7;
                    return Ok(());
                }
                _ => {}
            }
            let a = x.fget(0);
            let b = if matches!(k, 1 | 3 | 5 | 8 | 9 | 13) { x.fget(1) } else { a };
            let ex = &mut x.c.fpu.ex;
            match k {
                0 => {
                    let v = f80::exp2m1(a, mode, ex);
                    x.fput(0, v);
                }
                1 | 3 | 9 => {
                    let v = match k {
                        1 => f80::y_log2(b, a, mode, ex),
                        3 => f80::atan2(b, a, mode, ex),
                        _ => f80::y_log2p1(b, a, mode, ex),
                    };
                    x.fput(1, v);
                    x.fpop();
                }
                // 각도가 2^63 이상이면 C2를 켜고 그대로 둔다. 프로그램이 줄여서 다시 부른다.
                2 | 11 | 14 | 15 => {
                    let v = if k == 2 { f80::tan(a, mode, ex).map(|v| (v, f80::ONE)) } else { f80::sin_cos(a, mode, ex) };
                    x.c.fpu.cc = x.c.fpu.cc & !4 | (v.is_none() as u32) << 2;
                    match (v, k) {
                        (None, _) => {}
                        (Some((_, c)), 15) => x.fput(0, c),
                        (Some((s, _)), 14) => x.fput(0, s),
                        (Some((s, c)), _) => {
                            x.fput(0, s);
                            x.fpush(if s.is_nan() { s } else { c });
                        }
                    }
                }
                4 => {
                    let (e, m) = f80::extract(a, ex);
                    x.fput(0, e);
                    x.fpush(m);
                }
                5 | 8 => {
                    let (r, q) = f80::rem(a, b, k == 5, ex);
                    x.fput(0, r);
                    x.c.fpu.cc = if q == 8 { 4 } else { q >> 2 & 1 | (q & 1) << 1 | (q >> 1 & 1) << 3 };
                }
                10 => {
                    let v = f80::sqrt(a, mode, ex);
                    x.fput(0, v);
                }
                12 => {
                    let v = if a.is_nan() { f80::sqrt(a, mode, ex) } else { a.round(rc) };
                    x.fput(0, v);
                }
                _ => {
                    let v = f80::scale(a, b, mode, ex);
                    x.fput(0, v);
                }
            }
        }
        _ => return Err(Trap::Unknown),
    }
    Ok(())
}
