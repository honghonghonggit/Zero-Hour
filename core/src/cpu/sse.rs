//! SSE, SSE2와 MMX. 128비트 레지스터에 작은 수 여러 개를 나란히 담아 한꺼번에 계산하는 명령들이다.
//! 명령 번호(ext)는 앞머리 << 8 | 두 번째 바이트다. 앞머리는 없음 0, 66은 1, F3은 2, F2는 3.
//! MMX 레지스터가 x87 레지스터와 같은 자리를 쓴다는 점은 흉내 내지 않는다(섞어 쓰는 프로그램이 없다시피 하다).
use super::decode::{Arg, Insn};
use super::exec::Run;
use super::*;
use crate::mem::Fault;

pub type V = [u8; 16];

/// 여기서 처리하는 0F 명령인가
pub fn known(pre: u32, o: u32) -> bool {
    match o {
        0x10 | 0x11 | 0x12 => true,
        0x16 => pre < 3,
        0x7c | 0x7d | 0xd0 => pre & 1 == 1, // SSE3
        0xf0 => pre == 3,
        0x13 | 0x17 | 0x14 | 0x15 | 0x28 | 0x29 | 0x2b | 0x2e | 0x2f | 0x50 | 0x54..=0x57 | 0xc6 => pre < 2,
        0x2a | 0x2c | 0x2d | 0x51 | 0x58..=0x5a | 0x5c..=0x5f | 0xc2 => true,
        0x52 | 0x53 => pre == 0 || pre == 2,
        0x5b => pre < 3,
        0x60..=0x6b | 0x6e | 0x71..=0x76 => pre < 2,
        0x6c | 0x6d => pre == 1,
        0x6f | 0x7f | 0x7e => pre < 3,
        0x70 => true,
        0x77 => pre == 0,
        0xc3 => pre == 0,
        0xc4 | 0xc5 => pre < 2,
        0xd6 | 0xe6 => pre > 0,
        0xff => false,
        0xd1..=0xfe => pre < 2,
        _ => false,
    }
}
/// 뒤에 한 바이트 숫자가 붙는가
pub fn has_imm(o: u32) -> bool {
    matches!(o, 0x70..=0x73 | 0xc2 | 0xc4..=0xc6)
}

#[derive(Clone, Copy)]
pub enum L {
    Reg(u32),
    Mem(u32),
}
/// 추적용 임시 자리 32바이트
const TMP: u32 = LOC_X + 256;

pub fn u16s(v: &V) -> [u16; 8] {
    std::array::from_fn(|i| u16::from_le_bytes([v[2 * i], v[2 * i + 1]]))
}
pub fn u32s(v: &V) -> [u32; 4] {
    std::array::from_fn(|i| u32::from_le_bytes(v[4 * i..4 * i + 4].try_into().unwrap()))
}
pub fn u64s(v: &V) -> [u64; 2] {
    std::array::from_fn(|i| u64::from_le_bytes(v[8 * i..8 * i + 8].try_into().unwrap()))
}
pub fn p16(v: [u16; 8]) -> V {
    let mut o = [0; 16];
    v.iter().enumerate().for_each(|(i, x)| o[2 * i..2 * i + 2].copy_from_slice(&x.to_le_bytes()));
    o
}
pub fn p32(v: [u32; 4]) -> V {
    let mut o = [0; 16];
    v.iter().enumerate().for_each(|(i, x)| o[4 * i..4 * i + 4].copy_from_slice(&x.to_le_bytes()));
    o
}
pub fn p64(v: [u64; 2]) -> V {
    let mut o = [0; 16];
    v.iter().enumerate().for_each(|(i, x)| o[8 * i..8 * i + 8].copy_from_slice(&x.to_le_bytes()));
    o
}

/// 숫자가 아닌 값(NaN)의 비트는 기계마다 다르게 나올 수 있어서 인텔의 규칙대로 직접 정한다.
fn nan32(a: f32, b: f32, r: f32) -> u32 {
    if a.is_nan() {
        a.to_bits() | 0x40_0000
    } else if b.is_nan() {
        b.to_bits() | 0x40_0000
    } else if r.is_nan() {
        0xffc0_0000
    } else {
        r.to_bits()
    }
}
fn nan64(a: f64, b: f64, r: f64) -> u64 {
    if a.is_nan() {
        a.to_bits() | 1 << 51
    } else if b.is_nan() {
        b.to_bits() | 1 << 51
    } else if r.is_nan() {
        0xfff8 << 48
    } else {
        r.to_bits()
    }
}
pub fn op32(o: u32, a: u32, b: u32) -> u32 {
    let (x, y) = (f32::from_bits(a), f32::from_bits(b));
    let r = match o {
        0x51 => return nan32(y, y, y.sqrt()),
        0x52 => return nan32(y, y, 1.0 / y.sqrt()),
        0x53 => return nan32(y, y, 1.0 / y),
        0x58 => x + y,
        0x59 => x * y,
        0x5c => x - y,
        0x5e => x / y,
        // 같거나 비교할 수 없으면 두 번째 값을 고른다.
        0x5d => return if x < y { a } else { b },
        _ => return if x > y { a } else { b },
    };
    nan32(x, y, r)
}
pub fn op64(o: u32, a: u64, b: u64) -> u64 {
    let (x, y) = (f64::from_bits(a), f64::from_bits(b));
    let r = match o {
        0x51 => return nan64(y, y, y.sqrt()),
        0x58 => x + y,
        0x59 => x * y,
        0x5c => x - y,
        0x5e => x / y,
        0x5d => return if x < y { a } else { b },
        _ => return if x > y { a } else { b },
    };
    nan64(x, y, r)
}
fn cmp(k: u32, a: f64, b: f64) -> bool {
    let r = match k & 3 {
        0 => a == b,
        1 => a < b,
        2 => a <= b,
        _ => a.is_nan() || b.is_nan(),
    };
    r != (k & 4 != 0)
}
fn to_f32(v: f64) -> u32 {
    if v.is_nan() {
        let b = v.to_bits();
        return (b >> 32) as u32 & 0x8000_0000 | 0x7fc0_0000 | (b >> 29) as u32 & 0x3f_ffff;
    }
    (v as f32).to_bits()
}
fn to_f64(b: u32) -> u64 {
    let v = f32::from_bits(b);
    if v.is_nan() {
        return ((b & 0x8000_0000) as u64) << 32 | 0x7ff8 << 48 | ((b & 0x3f_ffff) as u64) << 29;
    }
    (v as f64).to_bits()
}

/// 자리마다 따로 하는 정수 계산
fn lanes(o: u32, a: &V, b: &V) -> Option<V> {
    fn b8(a: &V, b: &V, f: impl Fn(u8, u8) -> u8) -> V {
        std::array::from_fn(|i| f(a[i], b[i]))
    }
    fn b16(a: &V, b: &V, f: impl Fn(u16, u16) -> u16) -> V {
        let (x, y) = (u16s(a), u16s(b));
        p16(std::array::from_fn(|i| f(x[i], y[i])))
    }
    fn b32(a: &V, b: &V, f: impl Fn(u32, u32) -> u32) -> V {
        let (x, y) = (u32s(a), u32s(b));
        p32(std::array::from_fn(|i| f(x[i], y[i])))
    }
    let t = |c: bool| if c { u32::MAX } else { 0 };
    let i = |v: u16| v as i16 as i32;
    Some(match o {
        0x64 => b8(a, b, |x, y| t(x as i8 > y as i8) as u8),
        0x65 => b16(a, b, |x, y| t(x as i16 > y as i16) as u16),
        0x66 => b32(a, b, |x, y| t(x as i32 > y as i32)),
        0x74 => b8(a, b, |x, y| t(x == y) as u8),
        0x75 => b16(a, b, |x, y| t(x == y) as u16),
        0x76 => b32(a, b, |x, y| t(x == y)),
        0xd5 => b16(a, b, |x, y| x.wrapping_mul(y)),
        0xe4 => b16(a, b, |x, y| (x as u32 * y as u32 >> 16) as u16),
        0xe5 => b16(a, b, |x, y| (i(x) * i(y) >> 16) as u16),
        0xd8 => b8(a, b, |x, y| x.saturating_sub(y)),
        0xd9 => b16(a, b, |x, y| x.saturating_sub(y)),
        0xda => b8(a, b, |x, y| x.min(y)),
        0xdc => b8(a, b, |x, y| x.saturating_add(y)),
        0xdd => b16(a, b, |x, y| x.saturating_add(y)),
        0xde => b8(a, b, |x, y| x.max(y)),
        0xe0 => b8(a, b, |x, y| (x as u16 + y as u16 + 1 >> 1) as u8),
        0xe3 => b16(a, b, |x, y| (x as u32 + y as u32 + 1 >> 1) as u16),
        0xe8 => b8(a, b, |x, y| (x as i8).saturating_sub(y as i8) as u8),
        0xe9 => b16(a, b, |x, y| (x as i16).saturating_sub(y as i16) as u16),
        0xea => b16(a, b, |x, y| (x as i16).min(y as i16) as u16),
        0xec => b8(a, b, |x, y| (x as i8).saturating_add(y as i8) as u8),
        0xed => b16(a, b, |x, y| (x as i16).saturating_add(y as i16) as u16),
        0xee => b16(a, b, |x, y| (x as i16).max(y as i16) as u16),
        0xf8 => b8(a, b, |x, y| x.wrapping_sub(y)),
        0xf9 => b16(a, b, |x, y| x.wrapping_sub(y)),
        0xfa => b32(a, b, |x, y| x.wrapping_sub(y)),
        0xfc => b8(a, b, |x, y| x.wrapping_add(y)),
        0xfd => b16(a, b, |x, y| x.wrapping_add(y)),
        0xfe => b32(a, b, |x, y| x.wrapping_add(y)),
        0xf5 => {
            let (x, y) = (u16s(a), u16s(b));
            p32(std::array::from_fn(|k| (i(x[2 * k]) * i(y[2 * k])).wrapping_add(i(x[2 * k + 1]) * i(y[2 * k + 1])) as u32))
        }
        0xfb | 0xd4 => {
            let (x, y) = (u64s(a), u64s(b));
            p64(std::array::from_fn(|k| if o == 0xd4 { x[k].wrapping_add(y[k]) } else { x[k].wrapping_sub(y[k]) }))
        }
        0xf4 => {
            let (x, y) = (u64s(a), u64s(b));
            p64(std::array::from_fn(|k| (x[k] & 0xffff_ffff) * (y[k] & 0xffff_ffff)))
        }
        0xf6 => {
            let s = |k: usize| (8 * k..8 * k + 8).map(|j| a[j].abs_diff(b[j]) as u64).sum();
            p64([s(0), s(1)])
        }
        _ => return None,
    })
}
/// 모든 칸을 같은 만큼 민다. kind는 명령 번호의 아래 두 자리에서 온다.
fn shift(o: u32, a: &V, n: u64) -> V {
    let n64 = n.min(64) as u32;
    match o {
        0xd1 => p16(u16s(a).map(|x| if n > 15 { 0 } else { x >> n })),
        0xe1 => p16(u16s(a).map(|x| (x as i16 >> n64.min(15)) as u16)),
        0xf1 => p16(u16s(a).map(|x| if n > 15 { 0 } else { x << n })),
        0xd2 => p32(u32s(a).map(|x| if n > 31 { 0 } else { x >> n })),
        0xe2 => p32(u32s(a).map(|x| (x as i32 >> n64.min(31)) as u32)),
        0xf2 => p32(u32s(a).map(|x| if n > 31 { 0 } else { x << n })),
        0xd3 => p64(u64s(a).map(|x| if n > 63 { 0 } else { x >> n })),
        _ => p64(u64s(a).map(|x| if n > 63 { 0 } else { x << n })),
    }
}
/// 여러 칸을 합치거나 자리를 바꾸는 명령의 "나온 바이트는 어디서 왔나" 표. 0..16은 받는 쪽, 16..32는 주는 쪽.
fn places(pre: u32, o: u32, imm: u32, w: usize) -> Option<[u8; 16]> {
    let half = w as u8 / 2;
    let mut v = [0u8; 16];
    let mut mix = |unit: u8, high: bool| {
        for i in 0..w as u8 {
            let k = i / unit;
            v[i as usize] = (if high { half } else { 0 }) + k / 2 * unit + i % unit + if k & 1 == 1 { 16 } else { 0 };
        }
        v
    };
    Some(match o {
        0x60..=0x62 => mix(1 << (o - 0x60), false),
        0x68..=0x6a => mix(1 << (o - 0x68), true),
        0x6c => mix(8, false),
        0x6d => mix(8, true),
        0x14 | 0x15 => mix(if pre == 1 { 8 } else { 4 }, o == 0x15),
        0x70 => {
            let pick = |k: u32| (imm >> (2 * k) & 3) as u8;
            for i in 0..w as u8 {
                v[i as usize] = 16
                    + match pre {
                        1 => pick(i as u32 / 4) * 4 + i % 4,
                        2 if i >= 8 => 8 + pick((i as u32 - 8) / 2) * 2 + i % 2, // pshufhw
                        2 => i,
                        3 if i >= 8 => i,
                        _ => pick(i as u32 / 2) * 2 + i % 2, // pshuflw, pshufw
                    };
            }
            v
        }
        0xc6 => {
            for i in 0..16u32 {
                v[i as usize] = if pre == 1 {
                    (imm >> (i / 8) & 1) * 8 + i % 8 + (i / 8) * 16
                } else {
                    (imm >> (i / 4 * 2) & 3) * 4 + i % 4 + (i / 8) * 16
                } as u8;
            }
            v
        }
        _ => return None,
    })
}

impl<T: Trace, const B: bool> Run<'_, T, B> {
    /// 추적 기록 한 줄. 재료들과 결과.
    fn tr(&mut self, i: &Insn, k: Kind, uses: &[(L, u32)], def: (L, u32), n: u32) {
        self.t.insn(i.eip, k);
        if i.a == Arg::Mem {
            for r in [i.base, i.index] {
                if r != super::decode::NOREG && r != ESP as u8 {
                    self.t.addr(r as u32 * 8, Self::CELL);
                }
            }
        }
        for (d, (l, off)) in uses.iter().map(|u| (false, *u)).chain([(true, def)]) {
            match l {
                L::Reg(b) => self.t.reg(d, b + off, n),
                L::Mem(a) => self.t.mem(d, a.wrapping_add(off), n),
            }
        }
    }
    /// n바이트를 네 바이트씩 같은 방식으로 기록한다.
    fn each(&mut self, i: &Insn, k: Kind, uses: &[L], def: L, n: u32, unit: u32) {
        for off in (0..n).step_by(unit as usize) {
            let u: Vec<(L, u32)> = uses.iter().map(|l| (*l, off)).collect();
            self.tr(i, k, &u, (def, off), unit.min(n));
        }
    }
    /// 전부가 전부에 기대는 명령
    pub fn all(&mut self, i: &Insn, uses: &[(L, u32)], defs: &[(L, u32)]) {
        self.t.insn(i.eip, Kind::Mix);
        for (d, (l, n)) in uses.iter().map(|u| (false, *u)).chain(defs.iter().map(|u| (true, *u))) {
            for off in (0..n).step_by(8) {
                let k = (n - off).min(8);
                match l {
                    L::Reg(b) => self.t.reg(d, b + off, k),
                    L::Mem(a) => self.t.mem(d, a.wrapping_add(off), k),
                }
            }
        }
    }
    pub fn vload(&self, a: u32, n: usize) -> Result<V, Trap> {
        let mut v = [0; 16];
        for k in (0..n).step_by(4) {
            let w = self.m.read(a.wrapping_add(k as u32), 4)?;
            v[k..k + 4].copy_from_slice(&w.to_le_bytes());
        }
        Ok(v)
    }
    fn vstore(&mut self, a: u32, b: &[u8]) -> Result<(), Trap> {
        if b.len() == 4 {
            return Ok(self.m.write(a, u32::from_le_bytes(b.try_into().unwrap()), 4)?);
        }
        Ok(self.m.write_bytes(a, b)?)
    }
    fn rnd(&self, v: f64) -> f64 {
        match self.c.mxcsr >> 13 & 3 {
            0 => v.round_ties_even(),
            1 => v.floor(),
            2 => v.ceil(),
            _ => v.trunc(),
        }
    }
    fn to_i64(&self, v: f64, cut: bool) -> u64 {
        let v = if cut { v.trunc() } else { self.rnd(v) };
        if v >= -9223372036854775808.0 && v < 9223372036854775808.0 { v as i64 as u64 } else { 1 << 63 }
    }
    fn to_i32(&self, v: f64, cut: bool) -> u32 {
        let v = if cut { v.trunc() } else { self.rnd(v) };
        if v >= -2147483648.0 && v < 2147483648.0 { v as i32 as u32 } else { 0x8000_0000 }
    }
}

pub fn aligned(a: u32, write: bool) -> Result<(), Trap> {
    // 진짜 CPU는 16의 배수가 아닌 주소를 거부하고, 윈도우는 그것을 -1번지 오류로 알린다.
    if a & 15 != 0 { Err(Trap::Mem(Fault { addr: u32::MAX, write })) } else { Ok(()) }
}

pub fn exec<T: Trace, const B: bool>(x: &mut Run<T, B>, i: &Insn) -> Result<(), Trap> {
    let (pre, o) = (i.ext >> 8, i.ext & 255);
    let mem = i.a == Arg::Mem;
    let (d, s) = (i.rb as usize & 15, i.ra as usize & 15); // d: 가운데 칸의 레지스터, s: 끝 칸
    let ea = if mem { x.ea(i) } else { 0 };
    let xl = |r: usize| L::Reg(LOC_X + 16 * r as u32);
    let ml = |r: usize| L::Reg(LOC_FPU + 8 * (r as u32 & 7));
    let gl = |r: usize| L::Reg(8 * r as u32);
    // 일반 레지스터와 주고받을 때의 크기. 64비트에서는 여덟 바이트일 수 있다.
    let word: u32 = if i.size == 8 { 8 } else { 4 };
    // 일반 레지스터에 쓰면 위쪽 절반까지 바뀐다
    let cell: u32 = if B { 8 } else { 4 };

    // 레지스터 하나를 통째로 바꾸고 윗부분은 0으로 채우는 읽기
    macro_rules! load {
        ($n:expr, $zero:expr) => {{
            let n = $n as usize;
            let v = if mem { x.vload(ea, n)? } else { x.c.x[s] };
            if T::ON {
                x.each(i, Kind::Move, &[if mem { L::Mem(ea) } else { xl(s) }], xl(d), n as u32, 4);
                if $zero && n < 16 {
                    x.t.insn(i.eip, Kind::Move);
                    x.t.reg(true, LOC_X + 16 * d as u32 + n as u32, 16 - n as u32);
                }
            }
            x.c.x[d][..n].copy_from_slice(&v[..n]);
            if $zero {
                x.c.x[d][n..].fill(0);
            }
        }};
    }
    macro_rules! store {
        ($n:expr) => {{
            let n = $n as usize;
            let v = x.c.x[d];
            if mem {
                x.vstore(ea, &v[..n])?;
            } else {
                x.c.x[s][..n].copy_from_slice(&v[..n]);
            }
            if T::ON {
                x.each(i, Kind::Move, &[xl(d)], if mem { L::Mem(ea) } else { xl(s) }, n as u32, 4);
            }
        }};
    }
    let scalar = [16, 16, 4, 8][pre as usize];
    match o {
        0x10 => load!(scalar, mem),
        0x11 => store!(scalar),
        // SSE3: 한 레지스터 안의 이웃끼리 계산하거나 한 칸을 두 칸으로 늘린다.
        0xf0 | 0x7c | 0x7d | 0xd0 | 0x12 | 0x16 if o > 0x16 || pre > 1 => {
            let n = if o == 0x12 && pre == 3 { 8 } else { 16 };
            if o == 0xf0 && !mem {
                return Err(Trap::Unknown);
            }
            if mem && n == 16 && o != 0xf0 {
                aligned(ea, false)?;
            }
            let (a, b) = (x.c.x[d], if mem { x.vload(ea, n)? } else { x.c.x[s] });
            let (p, q) = (u32s(&a), u32s(&b));
            let r = match (o, pre) {
                (0xf0, _) => b,
                (0x12, 3) => p64([u64s(&b)[0]; 2]),
                (0x12, _) => p32([q[0], q[0], q[2], q[2]]),
                (0x16, _) => p32([q[1], q[1], q[3], q[3]]),
                (0xd0, 1) => {
                    let (p, q) = (u64s(&a), u64s(&b));
                    p64([op64(0x5c, p[0], q[0]), op64(0x58, p[1], q[1])])
                }
                (0xd0, _) => p32(std::array::from_fn(|k| op32(if k % 2 == 0 { 0x5c } else { 0x58 }, p[k], q[k]))),
                (_, 1) => {
                    let f = |v: [u64; 2]| op64(if o == 0x7c { 0x58 } else { 0x5c }, v[0], v[1]);
                    p64([f(u64s(&a)), f(u64s(&b))])
                }
                _ => {
                    let f = |v: [u32; 4], k: usize| op32(if o == 0x7c { 0x58 } else { 0x5c }, v[k], v[k + 1]);
                    p32([f(p, 0), f(p, 2), f(q, 0), f(q, 2)])
                }
            };
            x.c.x[d] = r;
            if T::ON {
                let from = if mem { L::Mem(ea) } else { xl(s) };
                match o {
                    0xf0 => x.each(i, Kind::Move, &[from], xl(d), 16, 4),
                    0xd0 => x.each(i, Kind::Mix, &[xl(d), from], xl(d), 16, 4 << (pre & 1)),
                    0x12 | 0x16 => {
                        // 제 레지스터를 덮어쓰며 늘릴 수 있어서 바뀌지 않는 칸은 마지막에 적는다.
                        for k in if o == 0x12 { [3, 2, 1, 0] } else { [0, 1, 2, 3] } {
                            let at = if pre == 3 { k % 2 } else { k / 2 * 2 + (o == 0x16) as u32 };
                            x.tr(i, Kind::Move, &[(from, at * 4)], (xl(d), k * 4), 4);
                        }
                    }
                    _ => x.all(i, &[(xl(d), 16), (from, 16)], &[(xl(d), 16)]),
                }
            }
        }
        0x12 | 0x16 => {
            // 반쪽만 옮긴다. 레지스터끼리면 movhlps/movlhps.
            let (to, from) = match (o, mem) {
                (0x12, true) => (0, 0),
                (0x16, true) => (8, 0),
                (0x12, _) => (0, 8),
                _ => (8, 0),
            };
            if !mem && pre == 1 {
                return Err(Trap::Unknown);
            }
            let v = if mem { x.vload(ea, 8)? } else { x.c.x[s] };
            if T::ON {
                for k in [0, 4] {
                    x.tr(i, Kind::Move, &[(if mem { L::Mem(ea) } else { xl(s) }, from + k)], (xl(d), to + k), 4);
                }
            }
            x.c.x[d][to as usize..to as usize + 8].copy_from_slice(&v[from as usize..from as usize + 8]);
        }
        0x13 | 0x17 => {
            if !mem {
                return Err(Trap::Unknown);
            }
            let k = if o == 0x17 { 8 } else { 0 };
            let v = x.c.x[d];
            x.vstore(ea, &v[k..k + 8])?;
            if T::ON {
                for j in [0, 4] {
                    x.tr(i, Kind::Move, &[(xl(d), k as u32 + j)], (L::Mem(ea), j), 4);
                }
            }
        }
        0x28 => {
            if mem {
                aligned(ea, false)?;
            }
            load!(16, false)
        }
        0x29 | 0x2b | 0xe7 if o != 0xe7 || pre == 1 => {
            if mem {
                aligned(ea, true)?;
            } else if o != 0x29 {
                return Err(Trap::Unknown);
            }
            store!(16)
        }
        0x6f if pre > 0 => {
            if mem && pre == 1 {
                aligned(ea, false)?;
            }
            load!(16, false)
        }
        0x7f if pre > 0 => {
            if mem && pre == 1 {
                aligned(ea, true)?;
            }
            store!(16)
        }
        0x7e if pre == 2 => load!(8, true),
        0xd6 if pre == 1 => {
            store!(8);
            if !mem {
                x.c.x[s][8..].fill(0);
                if T::ON {
                    x.t.insn(i.eip, Kind::Move);
                    x.t.reg(true, LOC_X + 16 * s as u32 + 8, 8);
                }
            }
        }
        0xd6 => {
            // movq2dq, movdq2q
            if mem {
                return Err(Trap::Unknown);
            }
            if pre == 2 {
                x.c.x[d] = p64([x.c.mm[s & 7], 0]);
            } else {
                x.c.mm[d & 7] = u64s(&x.c.x[s])[0];
            }
            if T::ON {
                let (u, v) = if pre == 2 { (ml(s), xl(d)) } else { (xl(s), ml(d)) };
                x.each(i, Kind::Move, &[u], v, 8, 4);
                if pre == 2 {
                    x.t.insn(i.eip, Kind::Move);
                    x.t.reg(true, LOC_X + 16 * d as u32 + 8, 8);
                }
            }
        }
        // 일반 레지스터나 메모리와 네 바이트 주고받기
        0x6e => {
            let v = if mem { x.m.load(ea, word)? } else { x.get(s as u8, word) };
            let (to, n) = if pre == 1 { (xl(d), 16) } else { (ml(d), 8) };
            if T::ON {
                x.tr(i, Kind::Move, &[(if mem { L::Mem(ea) } else { gl(s) }, 0)], (to, 0), word);
                let L::Reg(b) = to else { unreachable!() };
                if n > word {
                    x.t.insn(i.eip, Kind::Move);
                    x.t.reg(true, b + word, n - word);
                }
            }
            if pre == 1 {
                x.c.x[d] = p64([v, 0]);
            } else {
                x.c.mm[d & 7] = v;
            }
        }
        0x7e => {
            let (v, from) = if pre == 1 { (u64s(&x.c.x[d])[0], xl(d)) } else { (x.c.mm[d & 7], ml(d)) };
            if mem {
                x.m.store(ea, v, word)?;
            } else {
                x.set(s as u8, v, word);
            }
            if T::ON {
                x.tr(i, Kind::Move, &[(from, 0)], (if mem { L::Mem(ea) } else { gl(s) }, 0), word);
                if !mem && cell > word {
                    x.t.insn(i.eip, Kind::Move);
                    x.t.reg(true, 8 * s as u32 + 4, 4);
                }
            }
        }
        0xc3 => {
            if !mem {
                return Err(Trap::Unknown);
            }
            x.m.store(ea, x.c.r[d], word)?;
            if T::ON {
                x.tr(i, Kind::Move, &[(gl(d), 0)], (L::Mem(ea), 0), word);
            }
        }
        0x6f => {
            let v = if mem { x.vload(ea, 8)? } else { p64([x.c.mm[s & 7], 0]) };
            x.c.mm[d & 7] = u64s(&v)[0];
            if T::ON {
                x.each(i, Kind::Move, &[if mem { L::Mem(ea) } else { ml(s) }], ml(d), 8, 4);
            }
        }
        0x7f | 0xe7 => {
            if o == 0xe7 && !mem {
                return Err(Trap::Unknown);
            }
            let v = x.c.mm[d & 7];
            if mem {
                x.vstore(ea, &v.to_le_bytes())?;
            } else {
                x.c.mm[s & 7] = v;
            }
            if T::ON {
                x.each(i, Kind::Move, &[ml(d)], if mem { L::Mem(ea) } else { ml(s) }, 8, 4);
            }
        }
        0x77 => {}
        0x50 | 0xd7 => {
            if mem {
                return Err(Trap::Unknown);
            }
            let (v, from, n) = if o == 0xd7 && pre == 0 { (p64([x.c.mm[s & 7], 0]), ml(s), 8) } else { (x.c.x[s], xl(s), 16) };
            let step = if o == 0xd7 { 1 } else if pre == 1 { 8 } else { 4 };
            let r = (0..n / step).fold(0, |a, k| a | (v[k * step + step - 1] as u32 >> 7) << k);
            x.c.r[d] = r as u64;
            if T::ON {
                x.all(i, &[(from, n as u32)], &[(gl(d), cell)]);
            }
        }
        0xc4 => {
            // pinsrw
            let w = if mem { x.m.load(ea, 2)? } else { x.c.r[s] } as u16;
            let from = if mem { L::Mem(ea) } else { gl(s) };
            let k = i.imm as usize & if pre == 1 { 7 } else { 3 };
            let to = if pre == 1 {
                x.c.x[d][2 * k..2 * k + 2].copy_from_slice(&w.to_le_bytes());
                xl(d)
            } else {
                x.c.mm[d & 7] = x.c.mm[d & 7] & !(0xffff << (16 * k)) | (w as u64) << (16 * k);
                ml(d)
            };
            if T::ON {
                x.tr(i, Kind::Move, &[(from, 0)], (to, 2 * k as u32), 2);
            }
        }
        0xc5 => {
            if mem {
                return Err(Trap::Unknown);
            }
            let k = i.imm as usize & if pre == 1 { 7 } else { 3 };
            let (v, from) = if pre == 1 { (u16s(&x.c.x[s])[k], xl(s)) } else { ((x.c.mm[s & 7] >> (16 * k)) as u16, ml(s)) };
            x.c.r[d] = v as u64;
            if T::ON {
                x.tr(i, Kind::Move, &[(from, 2 * k as u32)], (gl(d), 0), 2);
                x.t.insn(i.eip, Kind::Move);
                x.t.reg(true, 8 * d as u32 + 2, cell - 2);
            }
        }
        0xf7 => {
            // maskmovdqu: edi가 가리키는 곳에 고른 바이트만 쓴다
            if mem {
                return Err(Trap::Unknown);
            }
            let at = x.c.near(x.c.r[EDI]).wrapping_add(if i.fs { x.c.fs } else { 0 });
            let (v, m, n, from) = if pre == 1 { (x.c.x[d], x.c.x[s], 16, xl(d)) } else { (p64([x.c.mm[d & 7], 0]), p64([x.c.mm[s & 7], 0]), 8, ml(d)) };
            for k in (0..n).filter(|k| m[*k] >> 7 == 1) {
                x.m.write(at.wrapping_add(k as u32), v[k] as u32, 1)?;
                if T::ON {
                    x.tr(i, Kind::Move, &[(from, k as u32)], (L::Mem(at), k as u32), 1);
                }
            }
        }
        // ---- 실수 ----
        0x2a if pre >= 2 => {
            let v = if mem { x.m.load(ea, word)? } else { x.get(s as u8, word) };
            let v = if word == 8 { v as i64 } else { v as i32 as i64 };
            let n = if pre == 2 { 4 } else { 8 };
            if pre == 2 {
                x.c.x[d][..4].copy_from_slice(&(v as f32).to_bits().to_le_bytes());
            } else {
                x.c.x[d][..8].copy_from_slice(&(v as f64).to_bits().to_le_bytes());
            }
            if T::ON {
                x.all(i, &[(if mem { L::Mem(ea) } else { gl(s) }, word)], &[(xl(d), n)]);
            }
        }
        0x2a => {
            let v = u32s(&if mem { x.vload(ea, 8)? } else { p64([x.c.mm[s & 7], 0]) });
            if pre == 0 {
                for k in 0..2 {
                    x.c.x[d][4 * k..4 * k + 4].copy_from_slice(&(v[k] as i32 as f32).to_bits().to_le_bytes());
                }
            } else {
                x.c.x[d] = p64([(v[0] as i32 as f64).to_bits(), (v[1] as i32 as f64).to_bits()]);
            }
            if T::ON {
                x.all(i, &[(if mem { L::Mem(ea) } else { ml(s) }, 8)], &[(xl(d), if pre == 0 { 8 } else { 16 })]);
            }
        }
        0x2c | 0x2d => {
            let n = [8, 16, 4, 8][pre as usize];
            let v = if mem { x.vload(ea, n)? } else { x.c.x[s] };
            if mem && pre == 1 {
                aligned(ea, false)?;
            }
            let g = |k: usize| if pre == 0 || pre == 2 { f32::from_bits(u32s(&v)[k]) as f64 } else { f64::from_bits(u64s(&v)[k]) };
            let from = (if mem { L::Mem(ea) } else { xl(s) }, n as u32);
            if pre >= 2 {
                x.c.r[d] = if word == 8 { x.to_i64(g(0), o == 0x2c) } else { x.to_i32(g(0), o == 0x2c) as u64 };
            } else {
                x.c.mm[d & 7] = x.to_i32(g(0), o == 0x2c) as u64 | (x.to_i32(g(1), o == 0x2c) as u64) << 32;
            }
            if T::ON {
                x.all(i, &[from], &[if pre >= 2 { (gl(d), cell) } else { (ml(d), 8) }]);
            }
        }
        0x2e | 0x2f => {
            let n = if pre == 0 { 4 } else { 8 };
            let (a, b) = (x.c.x[d], if mem { x.vload(ea, n)? } else { x.c.x[s] });
            let g = |v: &V| if pre == 0 { f32::from_bits(u32s(v)[0]) as f64 } else { f64::from_bits(u64s(v)[0]) };
            let f = match g(&a).partial_cmp(&g(&b)) {
                None => ZF | PF | CF,
                Some(std::cmp::Ordering::Less) => CF,
                Some(std::cmp::Ordering::Equal) => ZF,
                _ => 0,
            };
            x.c.fl = x.c.fl & !ARITH | f;
            if T::ON {
                x.all(i, &[(xl(d), n as u32), (if mem { L::Mem(ea) } else { xl(s) }, n as u32)], &[(L::Reg(LOC_FLAGS), 1)]);
            }
        }
        0x51..=0x53 | 0x58 | 0x59 | 0x5c..=0x5f | 0xc2 => {
            let n = scalar;
            if mem && n == 16 {
                aligned(ea, false)?;
            }
            let (a, b) = (x.c.x[d], if mem { x.vload(ea, n)? } else { x.c.x[s] });
            let mut r = a;
            let wide = pre & 1 == 1;
            for k in (0..n).step_by(if wide { 8 } else { 4 }) {
                if wide {
                    let (p, q) = (u64s(&a)[k / 8], u64s(&b)[k / 8]);
                    let v = if o == 0xc2 {
                        if cmp(i.imm, f64::from_bits(p), f64::from_bits(q)) { u64::MAX } else { 0 }
                    } else {
                        op64(o, p, q)
                    };
                    r[k..k + 8].copy_from_slice(&v.to_le_bytes());
                } else {
                    let (p, q) = (u32s(&a)[k / 4], u32s(&b)[k / 4]);
                    let v = if o == 0xc2 {
                        if cmp(i.imm, f32::from_bits(p) as f64, f32::from_bits(q) as f64) { u32::MAX } else { 0 }
                    } else {
                        op32(o, p, q)
                    };
                    r[k..k + 4].copy_from_slice(&v.to_le_bytes());
                }
            }
            x.c.x[d] = r;
            if T::ON {
                x.each(i, Kind::Mix, &[xl(d), if mem { L::Mem(ea) } else { xl(s) }], xl(d), n as u32, if wide { 8 } else { 4 });
            }
        }
        0x5a | 0x5b | 0xe6 => {
            let n = match (o, pre) {
                (0x5a, 0 | 3) | (0xe6, 2) => 8,
                (0x5a, 2) => 4,
                _ => 16,
            };
            if mem && n == 16 {
                aligned(ea, false)?;
            }
            let b = if mem { x.vload(ea, n)? } else { x.c.x[s] };
            let (w, q) = (u32s(&b), u64s(&b));
            let mut r = x.c.x[d];
            let mut to = 16;
            match (o, pre) {
                (0x5a, 0) => r = p64([to_f64(w[0]), to_f64(w[1])]),
                (0x5a, 1) => r = p32([to_f32(f64::from_bits(q[0])), to_f32(f64::from_bits(q[1])), 0, 0]),
                (0x5a, 2) => {
                    r[..8].copy_from_slice(&to_f64(w[0]).to_le_bytes());
                    to = 8;
                }
                (0x5a, _) => {
                    r[..4].copy_from_slice(&to_f32(f64::from_bits(q[0])).to_le_bytes());
                    to = 4;
                }
                (0x5b, 0) => r = p32(w.map(|v| (v as i32 as f32).to_bits())),
                (0x5b, _) => r = p32(w.map(|v| x.to_i32(f32::from_bits(v) as f64, pre == 2))),
                (_, 2) => r = p64([(w[0] as i32 as f64).to_bits(), (w[1] as i32 as f64).to_bits()]),
                _ => r = p32([x.to_i32(f64::from_bits(q[0]), pre == 1), x.to_i32(f64::from_bits(q[1]), pre == 1), 0, 0]),
            }
            x.c.x[d] = r;
            if T::ON {
                x.all(i, &[(if mem { L::Mem(ea) } else { xl(s) }, n as u32)], &[(xl(d), to)]);
            }
        }
        // ---- 정수와 비트 ----
        _ => {
            // 실수용 and/or/xor(54~57)도 비트로는 똑같다. MMX는 앞 8바이트만 쓴다.
            let float = o < 0x60 || o == 0xc6;
            let xmm = float || pre > 0;
            let w = if xmm { 16 } else { 8 };
            let imm_shift = matches!(o, 0x71..=0x73);
            if mem && xmm && !imm_shift {
                if !(pre >= 2) || o == 0x70 {
                    aligned(ea, false)?;
                }
            }
            if mem && imm_shift {
                return Err(Trap::Unknown);
            }
            let rl = |r: usize| if xmm { xl(r) } else { ml(r) };
            let reg = |c: &Cpu, r: usize| if xmm { c.x[r] } else { p64([c.mm[r & 7], 0]) };
            // 71~73은 끝 칸이 받는 레지스터고 가운데 칸은 명령의 갈래다.
            let to = if imm_shift { s } else { d };
            let a = reg(x.c, to);
            // punpckl*은 MMX에서 메모리를 4바이트만 읽지만 8바이트를 읽어도 결과는 같다.
            let b = if imm_shift { p64([i.imm as u64, 0]) } else if mem { x.vload(ea, w)? } else { reg(x.c, s) };
            let from = if mem { L::Mem(ea) } else { rl(s) };
            let w32 = w as u32;
            let mut r;
            if let Some(tab) = places(pre, o, i.imm, w) {
                let get = |k: u8| if k < 16 { a[k as usize] } else { b[k as usize - 16] };
                r = [0; 16];
                (0..w).for_each(|k| r[k] = get(tab[k]));
                if T::ON {
                    x.each(i, Kind::Move, &[rl(to)], L::Reg(TMP), w32, 4);
                    x.each(i, Kind::Move, &[from], L::Reg(TMP + 16), w32, 4);
                    let mut k = 0;
                    while k < w {
                        let mut n = 1;
                        while n < 4 && k + n < w && tab[k + n] == tab[k] + n as u8 && k / 4 == (k + n) / 4 {
                            n += 1;
                        }
                        x.tr(i, Kind::Move, &[(L::Reg(TMP), tab[k] as u32)], (rl(to), k as u32), n as u32);
                        k += n;
                    }
                }
            } else if imm_shift && o == 0x73 && matches!(i.rb, 3 | 7) {
                if !xmm {
                    return Err(Trap::Unknown);
                }
                // 통째로 바이트 단위 밀기
                let n = (i.imm as usize).min(16);
                r = [0; 16];
                if i.rb == 3 {
                    r[..16 - n].copy_from_slice(&a[n..]);
                } else {
                    r[n..].copy_from_slice(&a[..16 - n]);
                }
                if T::ON {
                    x.each(i, Kind::Move, &[rl(to)], L::Reg(TMP), 16, 4);
                    for k in 0..16u32 {
                        let q = if i.rb == 3 { k as i32 + n as i32 } else { k as i32 - n as i32 };
                        if (0..16).contains(&q) {
                            x.tr(i, Kind::Move, &[(L::Reg(TMP), q as u32)], (rl(to), k), 1);
                        } else {
                            x.tr(i, Kind::Move, &[], (rl(to), k), 1);
                        }
                    }
                }
            } else if imm_shift || matches!(o, 0xd1..=0xd3 | 0xe1 | 0xe2 | 0xf1..=0xf3) {
                let kind = if imm_shift { [0xd0, 0, 0xe0, 0, 0xf0][(i.rb as usize).checked_sub(2).filter(|k| *k < 5).ok_or(Trap::Unknown)?] + (o - 0x70) } else { o };
                if !matches!(kind, 0xd1..=0xd3 | 0xe1 | 0xe2 | 0xf1..=0xf3) {
                    return Err(Trap::Unknown);
                }
                r = shift(kind, &a, u64s(&b)[0]);
                if T::ON {
                    let unit = if matches!(kind & 3, 3) { 8 } else { 4 };
                    if imm_shift {
                        x.each(i, Kind::Mix, &[rl(to)], rl(to), w32, unit);
                    } else {
                        x.all(i, &[(rl(to), w32), (from, 8)], &[(rl(to), w32)]);
                    }
                }
            } else if matches!(o, 0x54..=0x57 | 0xdb | 0xdf | 0xeb | 0xef) {
                r = std::array::from_fn(|k| match o {
                    0x54 | 0xdb => a[k] & b[k],
                    0x55 | 0xdf => !a[k] & b[k],
                    0x56 | 0xeb => a[k] | b[k],
                    _ => a[k] ^ b[k],
                });
                if T::ON {
                    let zero = !mem && s == d && matches!(o, 0x57 | 0xef | 0x55 | 0xdf);
                    let same = [rl(d), from];
                    x.each(i, Kind::Bits, if zero { &[] } else { &same }, rl(d), w32, 4);
                }
            } else if matches!(o, 0x63 | 0x67 | 0x6b) {
                // 넓은 수를 좁은 칸에 눌러 담기. 넘치면 끝값으로 막는다.
                r = [0; 16];
                let h = w / 2;
                for k in 0..w {
                    if o == 0x6b {
                        if k % 2 == 0 {
                            let v = if k < h { u32s(&a)[k / 2] } else { u32s(&b)[(k - h) / 2] } as i32;
                            r[k..k + 2].copy_from_slice(&(v.clamp(-32768, 32767) as i16).to_le_bytes());
                        }
                    } else {
                        let v = if k < h { u16s(&a)[k] } else { u16s(&b)[k - h] } as i16;
                        r[k] = if o == 0x63 { v.clamp(-128, 127) as i8 as u8 } else { v.clamp(0, 255) as u8 };
                    }
                }
                if T::ON {
                    x.each(i, Kind::Move, &[rl(to)], L::Reg(TMP), w32, 4);
                    x.each(i, Kind::Move, &[from], L::Reg(TMP + 16), w32, 4);
                    for k in 0..w32 / 2 {
                        let u = if k < w32 / 4 { TMP + 4 * k } else { TMP + 16 + 4 * (k - w32 / 4) };
                        x.t.insn(i.eip, Kind::Mix);
                        x.t.reg(false, u, 4);
                        let L::Reg(b) = rl(d) else { unreachable!() };
                        x.t.reg(true, b + 2 * k, 2);
                    }
                }
            } else {
                r = lanes(o, &a, &b).ok_or(Trap::Unknown)?;
                if T::ON {
                    let zero = !mem && s == d && matches!(o, 0x74..=0x76 | 0xf8..=0xfb | 0x64..=0x66);
                    let same = [rl(d), from];
                    x.each(i, Kind::Mix, if zero { &[] } else { &same }, rl(d), w32, if matches!(o, 0xd4 | 0xf4 | 0xf6 | 0xfb) { 8 } else { 4 });
                }
            }
            if xmm {
                x.c.x[to] = r;
            } else {
                x.c.mm[to & 7] = u64s(&r)[0];
            }
        }
    }
    Ok(())
}

/// 0F AE: 상태 저장과 장벽
pub fn state<T: Trace, const B: bool>(x: &mut Run<T, B>, i: &Insn) -> Result<(), Trap> {
    if i.a != Arg::Mem {
        return Ok(()); // lfence, mfence, sfence
    }
    let a = x.ea(i);
    match i.ext {
        2 => x.c.mxcsr = x.rm(a, 4)? as u32,
        3 => x.wm(a, x.c.mxcsr as u64, 4)?,
        7 => {}
        0 | 1 => {
            aligned(a, i.ext == 0)?;
            let regs = if B { 16 } else { 8 };
            let end = 160 + 16 * regs;
            if i.ext == 0 {
                let mut b = x.c.fpu.save();
                b[24..28].copy_from_slice(&x.c.mxcsr.to_le_bytes());
                b[28..32].copy_from_slice(&0xffffu32.to_le_bytes());
                for k in 0..regs {
                    b[160 + 16 * k..176 + 16 * k].copy_from_slice(&x.c.x[k]);
                }
                x.m.write_bytes(a, &b[..end])?;
                if T::ON {
                    for k in 0..regs as u32 {
                        x.each(i, Kind::Move, &[L::Reg(LOC_X + 16 * k)], L::Mem(a + 160 + 16 * k), 16, 4);
                    }
                }
            } else {
                let b = x.m.read_bytes(a, end as u32)?;
                x.c.fpu.load(&b);
                x.c.mxcsr = u32::from_le_bytes(b[24..28].try_into().unwrap());
                for k in 0..regs {
                    x.c.x[k].copy_from_slice(&b[160 + 16 * k..176 + 16 * k]);
                }
                if T::ON {
                    for k in 0..regs as u32 {
                        x.each(i, Kind::Move, &[L::Mem(a + 160 + 16 * k)], L::Reg(LOC_X + 16 * k), 16, 4);
                    }
                }
            }
        }
        _ => return Err(Trap::Unknown),
    }
    Ok(())
}
