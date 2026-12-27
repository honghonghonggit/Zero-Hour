//! 0F 38과 0F 3A로 시작하는 명령들(SSSE3, SSE4.1, SSE4.2). 요즘 64비트 프로그램은 이것들이 있다고 치고 만들어지기도 한다.
//! 명령 번호(ext)는 표 << 12 | 앞머리 << 8 | 세 번째 바이트다. 표는 38이 1, 3A가 2. 앞머리는 sse.rs와 같다.
use super::decode::{Arg, Insn};
use super::exec::Run;
use super::sse::*;
use super::*;

/// 여기서 처리하는 명령인가
pub fn known(ext: u32) -> bool {
    let (table, pre, o) = (ext >> 12, ext >> 8 & 15, ext & 255);
    let mmx = pre == 0 && matches!((table, o), (1, 0..=0x0b | 0x1c..=0x1e) | (2, 0x0f));
    mmx || pre == 1
        && match table {
            1 => matches!(o, 0..=0x0b | 0x10 | 0x14 | 0x15 | 0x17 | 0x1c..=0x1e | 0x20..=0x25 | 0x28..=0x2b | 0x30..=0x35 | 0x37..=0x41),
            _ => matches!(o, 0x08..=0x0f | 0x14..=0x17 | 0x20..=0x22 | 0x40..=0x42 | 0x60..=0x63),
        }
}

fn i8s(v: &V) -> [i8; 16] {
    v.map(|b| b as i8)
}
fn i16s(v: &V) -> [i16; 8] {
    u16s(v).map(|x| x as i16)
}
fn i32s(v: &V) -> [i32; 4] {
    u32s(v).map(|x| x as i32)
}
fn zip8(a: &V, b: &V, f: impl Fn(u8, u8) -> u8) -> V {
    std::array::from_fn(|k| f(a[k], b[k]))
}
fn zip16(a: &V, b: &V, f: impl Fn(i16, i16) -> i16) -> V {
    let (a, b) = (i16s(a), i16s(b));
    p16(std::array::from_fn(|k| f(a[k], b[k]) as u16))
}
fn zip32(a: &V, b: &V, f: impl Fn(i32, i32) -> i32) -> V {
    let (a, b) = (i32s(a), i32s(b));
    p32(std::array::from_fn(|k| f(a[k], b[k]) as u32))
}
fn clamp16(v: i32) -> i16 {
    v.clamp(-32768, 32767) as i16
}
/// 이웃 둘씩 더하거나 뺀다. n은 한 레지스터에 든 16비트 칸의 수(MMX면 4)
fn pairs16(a: &V, b: &V, n: usize, f: impl Fn(i32, i32) -> i16) -> V {
    let (a, b) = (i16s(a), i16s(b));
    let at = |k: usize| if k < n { a[k] as i32 } else { b[k - n] as i32 };
    p16(std::array::from_fn(|k| if k < n { f(at(2 * k), at(2 * k + 1)) as u16 } else { 0 }))
}
fn pairs32(a: &V, b: &V, n: usize, f: impl Fn(i32, i32) -> i32) -> V {
    let (a, b) = (i32s(a), i32s(b));
    let at = |k: usize| if k < n { a[k] } else { b[k - n] };
    p32(std::array::from_fn(|k| if k < n { f(at(2 * k), at(2 * k + 1)) as u32 } else { 0 }))
}
/// from바이트짜리 수들을 to바이트로 늘린다.
fn widen(b: &V, from: usize, to: usize, sign: bool) -> V {
    let mut r = [0; 16];
    for k in 0..16 / to {
        let v = &b[k * from..(k + 1) * from];
        r[k * to..k * to + from].copy_from_slice(v);
        if sign && v[from - 1] >> 7 == 1 {
            r[k * to + from..(k + 1) * to].fill(0xff);
        }
    }
    r
}

/// 글자열 비교(PCMPxSTRx). 견준 결과(비트 하나가 글자 하나)와 깃발을 돌려준다.
fn text(a: &V, b: &V, la: usize, lb: usize, imm: u32) -> (u32, u32) {
    let wide = imm & 1 == 1;
    let n = if wide { 8 } else { 16 };
    let get = |v: &V, k: usize| match imm & 3 {
        0 => v[k] as i32,
        1 => u16s(v)[k] as i32,
        2 => v[k] as i8 as i32,
        _ => i16s(v)[k] as i32,
    };
    let (x, y): (Vec<i32>, Vec<i32>) = ((0..n).map(|k| get(a, k)).collect(), (0..n).map(|k| get(b, k)).collect());
    let mut r = 0u32;
    for j in 0..n {
        let hit = match imm >> 2 & 3 {
            0 => j < lb && x[..la].contains(&y[j]), // 이 가운데 하나인가
            1 => j < lb && (0..la / 2).any(|k| x[2 * k] <= y[j] && y[j] <= x[2 * k + 1]), // 어느 범위에 드는가
            2 => (j >= la && j >= lb) || j < la && j < lb && x[j] == y[j], // 자리마다 같은가
            _ => (0..n - j).all(|k| k >= la || j + k < lb && x[k] == y[j + k]), // 여기서부터 시작하는가
        };
        r |= (hit as u32) << j;
    }
    let all = (1u32 << n) - 1;
    match imm >> 4 & 3 {
        1 => r ^= all,
        3 => r ^= (1u32 << lb) - 1,
        _ => {}
    }
    let f = |on: bool, bit: u32| if on { bit } else { 0 };
    (r & all, f(r & all != 0, CF) | f(lb < n, ZF) | f(la < n, SF) | f(r & 1 == 1, OF))
}

pub fn exec<T: Trace, const B: bool>(x: &mut Run<T, B>, i: &Insn) -> Result<(), Trap> {
    let (table, pre, o) = (i.ext >> 12, i.ext >> 8 & 15, i.ext & 255);
    let mem = i.a == Arg::Mem;
    let (d, s) = (i.rb as usize & 15, i.ra as usize & 15);
    let ea = if mem { x.ea(i) } else { 0 };
    let word: usize = if i.size == 8 { 8 } else { 4 };
    let reg = |r: usize| if pre == 0 { L::Reg(LOC_FPU + 8 * (r as u32 & 7)) } else { L::Reg(LOC_X + 16 * r as u32) };
    let gl = |r: usize| L::Reg(8 * r as u32);

    // 칸 하나를 꺼내 일반 레지스터나 메모리에 둔다.
    if table == 2 && matches!(o, 0x14..=0x17) {
        let n = [1, 2, word, 4][o as usize & 3];
        let at = i.imm as usize % (16 / n) * n;
        let mut b = [0; 8];
        b[..n].copy_from_slice(&x.c.x[d][at..at + n]);
        let v = u64::from_le_bytes(b);
        if mem {
            x.m.store(ea, v, n as u32)?;
        } else {
            x.c.r[s] = v;
        }
        if T::ON {
            x.all(i, &[(reg(d), 16)], &[if mem { (L::Mem(ea), n as u32) } else { (gl(s), if B { 8 } else { 4 }) }]);
        }
        return Ok(());
    }
    // 두 번째 재료. 메모리에서 읽는 크기는 명령마다 다르다.
    let n = match (table, o) {
        _ if pre == 0 => 8,
        (1, 0x20 | 0x23 | 0x25 | 0x30 | 0x33 | 0x35) => 8,
        (1, 0x21 | 0x24 | 0x31 | 0x34) => 4,
        (1, 0x22 | 0x32) => 2,
        (2, 0x0a | 0x21) => 4,
        (2, 0x0b) => 8,
        (2, 0x20) => 1,
        (2, 0x22) => word,
        _ => 16,
    };
    let from_gpr = table == 2 && matches!(o, 0x20 | 0x22) && !mem;
    let strings = table == 2 && o >= 0x60;
    let mut b: V = [0; 16];
    if from_gpr {
        b[..8].copy_from_slice(&x.c.r[s].to_le_bytes());
    } else if !mem {
        b = if pre == 0 { p64([x.c.mm[s & 7], 0]) } else { x.c.x[s] };
    } else if n == 16 {
        if !strings {
            aligned(ea, false)?;
        }
        b = x.vload(ea, 16)?;
    } else {
        b[..8].copy_from_slice(&x.m.load(ea, n as u32)?.to_le_bytes());
    }
    let a: V = if pre == 0 { p64([x.c.mm[d & 7], 0]) } else { x.c.x[d] };
    let lanes = if pre == 0 { 4 } else { 8 }; // 한 레지스터에 든 16비트 칸의 수
    let imm = i.imm & 255;
    let src = if from_gpr { (gl(s), n as u32) } else if mem { (L::Mem(ea), n as u32) } else { (reg(s), if pre == 0 { 8 } else { 16 }) };
    let old = (reg(d), if pre == 0 { 8 } else { 16 });

    if strings {
        let count = |v: u64| {
            let v = if word == 8 { v as i64 } else { v as i32 as i64 };
            v.unsigned_abs().min(if imm & 1 == 1 { 8 } else { 16 }) as usize
        };
        let zero = |v: &V| if imm & 1 == 1 { u16s(v).iter().position(|c| *c == 0).unwrap_or(8) } else { v.iter().position(|c| *c == 0).unwrap_or(16) };
        let (la, lb) = if o < 0x62 { (count(x.c.r[EAX]), count(x.c.r[EDX])) } else { (zero(&a), zero(&b)) };
        let (r, f) = text(&a, &b, la, lb, imm);
        let n = if imm & 1 == 1 { 8 } else { 16 };
        let to = if o & 1 == 1 {
            x.c.r[ECX] = if r == 0 { n } else if imm & 0x40 != 0 { 31 - r.leading_zeros() } else { r.trailing_zeros() } as u64;
            (gl(ECX), if B { 8 } else { 4 })
        } else {
            let size = 16 / n as usize;
            x.c.x[0] = if imm & 0x40 == 0 { p32([r, 0, 0, 0]) } else { std::array::from_fn(|k| if r >> (k / size) & 1 == 1 { 0xff } else { 0 }) };
            (L::Reg(LOC_X), 16)
        };
        x.fl(CF | PF | AF | ZF | SF | OF, f);
        if T::ON {
            let (p, q) = ((gl(EAX), 4), (gl(EDX), 4));
            x.all(i, &if o < 0x62 { vec![old, src, p, q] } else { vec![old, src] }, &[to]);
        }
        return Ok(());
    }
    if table == 1 && o == 0x17 {
        let (a, b) = (u128::from_le_bytes(a), u128::from_le_bytes(b));
        x.fl(CF | PF | AF | ZF | SF | OF, if a & b == 0 { ZF } else { 0 } | if !a & b == 0 { CF } else { 0 });
        if T::ON {
            x.all(i, &[old, src], &[]);
        }
        return Ok(());
    }
    let r: V = if table == 1 {
        match o {
            0x00 => zip8(&a, &b, |_, k| if k >> 7 == 1 { 0 } else { a[k as usize & (2 * lanes - 1)] }),
            0x01 => pairs16(&a, &b, lanes, |p, q| (p + q) as i16),
            0x02 => pairs32(&a, &b, lanes / 2, |p, q| p.wrapping_add(q)),
            0x03 => pairs16(&a, &b, lanes, |p, q| clamp16(p + q)),
            0x04 => p16(std::array::from_fn(|k| clamp16(a[2 * k] as i32 * b[2 * k] as i8 as i32 + a[2 * k + 1] as i32 * b[2 * k + 1] as i8 as i32) as u16)),
            0x05 => pairs16(&a, &b, lanes, |p, q| (p - q) as i16),
            0x06 => pairs32(&a, &b, lanes / 2, |p, q| p.wrapping_sub(q)),
            0x07 => pairs16(&a, &b, lanes, |p, q| clamp16(p - q)),
            0x08 => zip8(&a, &b, |p, q| (p as i8).wrapping_mul((q as i8).signum()) as u8),
            0x09 => zip16(&a, &b, |p, q| p.wrapping_mul(q.signum())),
            0x0a => zip32(&a, &b, |p, q| p.wrapping_mul(q.signum())),
            0x0b => zip16(&a, &b, |p, q| ((p as i32 * q as i32 >> 14) + 1 >> 1) as i16),
            0x10 => std::array::from_fn(|k| if x.c.x[0][k] >> 7 == 1 { b[k] } else { a[k] }),
            0x14 => std::array::from_fn(|k| if x.c.x[0][k | 3] >> 7 == 1 { b[k] } else { a[k] }),
            0x15 => std::array::from_fn(|k| if x.c.x[0][k | 7] >> 7 == 1 { b[k] } else { a[k] }),
            0x1c => i8s(&b).map(|v| v.unsigned_abs()),
            0x1d => zip16(&a, &b, |_, q| q.wrapping_abs()),
            0x1e => zip32(&a, &b, |_, q| q.wrapping_abs()),
            0x20..=0x25 | 0x30..=0x35 => {
                let (from, to) = [(1, 2), (1, 4), (1, 8), (2, 4), (2, 8), (4, 8)][o as usize & 7];
                widen(&b, from, to, o < 0x30)
            }
            0x28 => p64([0, 2].map(|k| (i32s(&a)[k] as i64 * i32s(&b)[k] as i64) as u64)),
            0x29 => p64([0, 1].map(|k| if u64s(&a)[k] == u64s(&b)[k] { u64::MAX } else { 0 })),
            0x2a if !mem => return Err(Trap::Unknown),
            0x2a => b,
            0x2b => {
                let v = [i32s(&a), i32s(&b)].concat();
                p16(std::array::from_fn(|k| v[k].clamp(0, 65535) as u16))
            }
            0x37 => p64([0, 1].map(|k| if u64s(&a)[k] as i64 > u64s(&b)[k] as i64 { u64::MAX } else { 0 })),
            0x38 => zip8(&a, &b, |p, q| (p as i8).min(q as i8) as u8),
            0x39 => zip32(&a, &b, |p, q| p.min(q)),
            0x3a => zip16(&a, &b, |p, q| (p as u16).min(q as u16) as i16),
            0x3b => zip32(&a, &b, |p, q| (p as u32).min(q as u32) as i32),
            0x3c => zip8(&a, &b, |p, q| (p as i8).max(q as i8) as u8),
            0x3d => zip32(&a, &b, |p, q| p.max(q)),
            0x3e => zip16(&a, &b, |p, q| (p as u16).max(q as u16) as i16),
            0x3f => zip32(&a, &b, |p, q| (p as u32).max(q as u32) as i32),
            0x40 => zip32(&a, &b, |p, q| p.wrapping_mul(q)),
            _ => {
                let v = u16s(&b);
                let k = (0..8).min_by_key(|k| v[*k]).unwrap();
                p16([v[k], k as u16, 0, 0, 0, 0, 0, 0])
            }
        }
    } else {
        // 올림 방식: 숫자의 셋째 비트가 켜져 있으면 지금 CPU에 정해 둔 것을 따른다.
        let way = if imm & 4 != 0 { x.c.mxcsr >> 13 & 3 } else { imm & 3 };
        let round = |v: f64| match way {
            0 => v.round_ties_even(),
            1 => v.floor(),
            2 => v.ceil(),
            _ => v.trunc(),
        };
        let r32 = |v: u32| if f32::from_bits(v).is_nan() { v | 0x40_0000 } else { (round(f32::from_bits(v) as f64) as f32).to_bits() };
        let r64 = |v: u64| if f64::from_bits(v).is_nan() { v | 1 << 51 } else { round(f64::from_bits(v)).to_bits() };
        match o {
            0x08 => p32(u32s(&b).map(r32)),
            0x09 => p64(u64s(&b).map(r64)),
            0x0a => {
                let mut v = u32s(&a);
                v[0] = r32(u32s(&b)[0]);
                p32(v)
            }
            0x0b => p64([r64(u64s(&b)[0]), u64s(&a)[1]]),
            0x0c => std::array::from_fn(|k| if imm >> (k / 4) & 1 == 1 { b[k] } else { a[k] }),
            0x0d => std::array::from_fn(|k| if imm >> (k / 8) & 1 == 1 { b[k] } else { a[k] }),
            0x0e => std::array::from_fn(|k| if imm >> (k / 2) & 1 == 1 { b[k] } else { a[k] }),
            0x0f => {
                let w = 2 * lanes; // 두 레지스터를 이어 붙이고 imm바이트만큼 밀어낸다
                let at = |k: usize| if k < w { b[k] } else if k < 2 * w { a[k - w] } else { 0 };
                std::array::from_fn(|k| if k < w { at(k + imm as usize) } else { 0 })
            }
            0x20 => {
                let mut v = a;
                v[imm as usize & 15] = b[0];
                v
            }
            0x21 => {
                let mut v = u32s(&a);
                v[imm as usize >> 4 & 3] = if mem { u32s(&b)[0] } else { u32s(&b)[imm as usize >> 6] };
                (0..4).filter(|k| imm >> k & 1 == 1).for_each(|k| v[k] = 0);
                p32(v)
            }
            0x22 => {
                let (mut v, at) = (a, imm as usize % (16 / word) * word);
                v[at..at + word].copy_from_slice(&b[..word]);
                v
            }
            0x40 => {
                let (p, q) = (u32s(&a), u32s(&b));
                let t: [u32; 4] = std::array::from_fn(|k| if imm >> (4 + k) & 1 == 1 { op32(0x59, p[k], q[k]) } else { 0 });
                // 칸마다 더하는 순서가 다르다. 숫자가 아닌 값(NaN)이 여럿일 때 어느 것이 남는지가 이 순서로 정해진다.
                let sum = |k: usize| op32(0x58, op32(0x58, t[k ^ 1], t[k]), op32(0x58, t[k ^ 3], t[k ^ 2]));
                p32(std::array::from_fn(|k| if imm >> k & 1 == 1 { sum(k) } else { 0 }))
            }
            0x41 => {
                let (p, q) = (u64s(&a), u64s(&b));
                let t: [u64; 2] = std::array::from_fn(|k| if imm >> (4 + k) & 1 == 1 { op64(0x59, p[k], q[k]) } else { 0 });
                p64(std::array::from_fn(|k| if imm >> k & 1 == 1 { op64(0x58, t[k], t[k ^ 1]) } else { 0 }))
            }
            _ => {
                let (p, q) = ((imm as usize >> 2 & 1) * 4, (imm as usize & 3) * 4);
                p16(std::array::from_fn(|j| (0..4).map(|k| a[p + j + k].abs_diff(b[q + k]) as u16).sum()))
            }
        }
    };
    if pre == 0 {
        x.c.mm[d & 7] = u64s(&r)[0];
    } else {
        x.c.x[d] = r;
    }
    if T::ON {
        // 섞는 틀을 xmm0에서 받는 것들
        let blend = (L::Reg(LOC_X), 16);
        let whole = table == 1 && matches!(o, 0x1c..=0x35 | 0x41) && !matches!(o, 0x28 | 0x29 | 0x2b) || table == 2 && matches!(o, 8 | 9);
        let kind: &[_] = if whole { &[src] } else if table == 1 && matches!(o, 0x10 | 0x14 | 0x15) { &[old, src, blend] } else { &[old, src] };
        x.all(i, kind, &[old]);
    }
    Ok(())
}
