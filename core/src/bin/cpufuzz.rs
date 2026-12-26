//! 무작위 명령을 만들어 진짜 CPU의 답과 비교한다.
//! cpufuzz gen <개수> <씨앗> cases.bin → score/cpu/native → cpufuzz check cases.bin answers.bin
use std::collections::BTreeMap;
use zero_hour::cpu::{decode::*, exec::Run, *};
use zero_hour::mem::*;

const DATA: u32 = 0x1000_0000;
const CODE: u32 = 0x2000_0000;
const CASE: usize = 4 + 60 + 32 + 4 + 256 + VEC;
const ANS: usize = 8 + 32 + 4 + 256 + VEC;
/// XMM 여덟 개와 MMX 여덟 개
const VEC: usize = 128 + 64;

struct Rng(u64);
impl Rng {
    fn n(&mut self) -> u32 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 >> 16) as u32
    }
    fn below(&mut self, k: u32) -> u32 {
        self.n() % k
    }
    /// 경계값이 자주 나오게 섞은 난수
    fn val(&mut self) -> u32 {
        match self.below(6) {
            0 => self.below(5).wrapping_sub(2),
            1 => [0x7fff_ffff, 0x8000_0000, 0x7fff, 0x8000, 0x7f, 0x80, 0xffff, 0xff][self.below(8) as usize],
            2 => 1 << self.below(32),
            _ => self.n(),
        }
    }
}

struct Case {
    code: Vec<u8>,
    r: [u32; 8],
    fl: u32,
    win: Vec<u8>,
    vec: Vec<u8>,
}

/// 실수로도 정수로도 그럴듯한 16바이트
fn lane(g: &mut Rng) -> Vec<u8> {
    let mut v = vec![];
    match g.below(4) {
        0 => (0..2).for_each(|_| v.extend(real(g).to_le_bytes())),
        1 => (0..4).for_each(|_| v.extend((real(g) as f32).to_le_bytes())),
        2 => (0..4).for_each(|_| v.extend(g.val().to_le_bytes())),
        _ => (0..16).for_each(|_| v.push(g.n() as u8)),
    }
    v
}
fn real(g: &mut Rng) -> f64 {
    match g.below(8) {
        0 => [0.0, -0.0, f64::INFINITY, f64::NEG_INFINITY, f64::NAN, 1e300, -1e-300, 2147483648.0][g.below(8) as usize],
        1 => g.below(9) as f64 / 2.0 - 2.0,
        _ => g.val() as i32 as f64 / 16.0,
    }
}
fn vectors(g: &mut Rng) -> Vec<u8> {
    let mut v: Vec<u8> = (0..12).flat_map(|_| lane(g)).collect();
    if g.below(3) == 0 {
        v[8..16].fill(0); // 미는 횟수로 쓰일 만한 작은 수
        v[1..8].fill(0);
    }
    v
}
/// SSE, SSE2, MMX 명령
fn sse_op(g: &mut Rng) -> Vec<u8> {
    loop {
        let (pre, o) = (g.below(4), 0x10 + g.below(0xf0));
        // rcp와 rsqrt는 어림값이라 CPU마다 답이 다르다. 비교하지 않는다.
        if sse::known(pre, o) && !matches!(o, 0x52 | 0x53 | 0xf7 | 0x77) {
            let mut v = [vec![], vec![0x66], vec![0xf3], vec![0xf2]][pre as usize].clone();
            v.extend([0x0f, o as u8]);
            return v;
        }
    }
}

/// 한 바이트 명령과 0F 명령 가운데 여기서 시험할 것
fn opcode(g: &mut Rng) -> Vec<u8> {
    let one: Vec<u8> = (0..=0xffu32)
        .filter(|o| match o {
            0x00..=0x3f => o & 7 < 6 || matches!(o, 0x27 | 0x2f | 0x37 | 0x3f),
            0x40..=0x5f | 0x60 | 0x61 | 0x68..=0x7f | 0x80..=0x8b | 0x8d | 0x8f..=0x99 | 0x9c..=0xb9 | 0xba..=0xc1 => true,
            0xc6..=0xc7 | 0xc9 | 0xd0..=0xd7 | 0xe0..=0xe3 | 0xf5..=0xf9 | 0xfc..=0xff => true,
            _ => false,
        })
        .map(|o| o as u8)
        .collect();
    const TWO: [u8; 27] = [
        0xa3, 0xab, 0xb3, 0xbb, 0xba, 0xa4, 0xa5, 0xac, 0xad, 0xaf, 0xb0, 0xb1, 0xc0, 0xc1, 0xb6, 0xb7, 0xbe, 0xbf,
        0xbc, 0xbd, 0xc7, 0xc8, 0xc9, 0xca, 0xcb, 0xcd, 0xcf,
    ];
    let mut v = vec![];
    if g.below(4) == 0 {
        v.push(0x66);
    }
    match g.below(4) {
        0 => {
            v.push(0x0f);
            v.push(match g.below(4) {
                0 => 0x40 + g.below(16) as u8,
                1 => 0x90 + g.below(16) as u8,
                _ => TWO[g.below(27) as usize],
            });
        }
        _ => {
            let o = one[g.below(one.len() as u32) as usize];
            if matches!(o, 0xa4..=0xa7 | 0xaa..=0xaf) && g.below(2) == 0 {
                v.push(0xf2 + g.below(2) as u8);
            }
            v.push(o);
        }
    }
    v
}

/// 열 바이트 실수 두 개로 한 번 셈하고 열 바이트로 내려놓는다. 자릿수와 반올림 방향도 무작위다.
const F80_OP: usize = 18;
fn f80_case(g: &mut Rng) -> Case {
    // fldcw [0x..890], fld tbyte [0x..820], fld tbyte [0x..830]
    let mut c = vec![0xd9, 0x2d, 0x90, 8, 0, 0x10, 0xdb, 0x2d, 0x20, 8, 0, 0x10, 0xdb, 0x2d, 0x30, 8, 0, 0x10];
    let calc = g.below(3) > 0;
    let op: [u8; 2] = if calc {
        match g.below(8) {
            0..=4 => [[0xd8, 0xdc, 0xde][g.below(3) as usize], 0xc1 + 8 * [0, 1, 4, 5, 6, 7][g.below(6) as usize]],
            5 => [0xd9, 0xfa],
            6 => [0xd9, [0xfc, 0xfd, 0xf4, 0xe4, 0xe5][g.below(5) as usize]],
            _ => [0xd9, [0xf5, 0xf8][g.below(2) as usize]],
        }
    } else {
        [0xd9, [0xf0, 0xf1, 0xf2, 0xf3, 0xf9, 0xfb, 0xfe, 0xff][g.below(8) as usize]]
    };
    c.extend(op);
    // fnstsw ax. 딱 떨어지지 않음, 아주 작은 입력, C1(올림 방향)은 우리가 적지 않으므로 지운다.
    let mask = if matches!(op, [0xd9, 0xe5 | 0xf5 | 0xf8]) { 0xff5du16 } else if calc { 0xfd5d } else { 0xfc45 };
    c.extend([0xdf, 0xe0, 0x66, 0x25, mask as u8, (mask >> 8) as u8]);
    // 결과를 열 바이트, 8바이트, 4바이트, 정수로 내려놓는다
    c.extend([0xdd, 0x15, 0x50, 8, 0, 0x10, 0xd9, 0x15, 0x58, 8, 0, 0x10, 0xdb, 0x3d, 0x40, 8, 0, 0x10]);
    if !calc {
        c.truncate(c.len() - 18);
        c.extend([0xdb, 0x3d, 0x40, 8, 0, 0x10]);
    }
    let mut win = vec![0u8; 256];
    let near = g.below(4) == 0;
    let mut last = 0u16;
    for at in [0x20, 0x30] {
        let m = 1 << 63 | match g.below(5) {
            0 => 0,
            1 => (g.n() as u64) << 32,
            2 => ((g.n() as u64) << 32 | g.n() as u64) & !0x7ff,
            _ => (g.n() as u64) << 32 | g.n() as u64,
        };
        let e = if near && at == 0x30 { last.wrapping_add(g.below(4) as u16).wrapping_sub(2) & 0x7fff } else { match g.below(8) {
            0 if calc => g.below(0x7fff) as u16,
            1 => 0x3fff - g.below(80) as u16,
            2 => 0x3fff + g.below(62) as u16,
            _ => 0x3fff - 6 + g.below(10) as u16,
        } };
        // 정해진 범위 밖의 답은 CPU마다 달라도 되는 명령이 있다: 2^x-1은 1보다 작을 때, log2(x+1)은 0.29보다 작을 때만
        let e = match op {
            [0xd9, 0xf0] => 0x3ffe - g.below(70) as u16,
            [0xd9, 0xf9] => 0x3ffc - g.below(70) as u16,
            _ => e,
        };
        last = e;
        let (m, e) = match g.below(40) {
            0 => (0, 0),
            1 if !matches!(op, [0xd9, 0xf0 | 0xf9]) => (1 << 63, 0x7fff),
            2 => (3 << 62 | m, 0x7fff),
            3 if calc => (m & !(1 << 63) | 1, 0),
            4 if op != [0xd9, 0xf9] => (1 << 63, 0x3fff),
            5 if calc => ((1 << 63 | m) & !(1 << 62) | 1, 0x7fff),
            _ => (m, e),
        };
        win[at..at + 8].copy_from_slice(&(m | if e != 0 { 1 << 63 } else { 0 }).to_le_bytes());
        win[at + 8..at + 10].copy_from_slice(&(e | (g.below(3) == 0) as u16 * 0x8000).to_le_bytes());
    }
    let cw = 0x37fu16 & !0x300 | [0x200, 0x300, 0x200, 0][g.below(4) as usize] | if calc { [0, 0, 0x400, 0x800, 0xc00][g.below(5) as usize] } else { 0 };
    win[0x90..0x92].copy_from_slice(&cw.to_le_bytes());
    Case { code: c, r: [1, 2, 3, 4, DATA + 0x8e0, 5, 6, 7], fl: g.n() & ARITH, win, vec: vectors(g) }
}
/// 사인이나 로그는 진짜 CPU도 마지막 자리가 하나쯤 어긋난다고 밝혀 두었다. 그만큼은 같은 것으로 친다.
fn close(a: &[u8], b: &[u8]) -> bool {
    let v = |x: &[u8]| (u16::from_le_bytes([x[8], x[9]]) as i128 * (1 << 63)) + (u64::from_le_bytes(x[..8].try_into().unwrap()) & !(1 << 63)) as i128;
    (v(a) - v(b)).abs() <= 1
}

fn fpu_case(g: &mut Rng) -> Case {
    if g.below(2) == 0 {
        return f80_case(g);
    }
    // 값 두 개를 올리고, 계산하고, 결과를 메모리와 AX에 내려놓는다.
    let mut c = vec![0xdd, 0x05, 0x20, 8, 0, 0x10, 0xdd, 0x05, 0x28, 8, 0, 0x10];
    let pop = [0xdd, 0x1d, 0x40, 8, 0, 0x10];
    let mut cmp = false;
    match g.below(12) {
        0..=3 => c.extend([[0xd8, 0xdc, 0xde][g.below(3) as usize], 0xc1 + 8 * [0, 1, 4, 5, 6, 7][g.below(6) as usize]]),
        4 => c.extend([0xd9, [0xe0, 0xe1, 0xfa, 0xfc][g.below(4) as usize]]),
        5 => {
            c.extend([0xda, 0xe9, 0xdf, 0xe0]);
            cmp = true
        }
        6 => {
            c.extend([[0xdb, 0xdf][g.below(2) as usize], 0xe9 + 8 * g.below(2) as u8]);
            cmp = true
        }
        7 => {
            c.extend([[0xdb, 0xdf][g.below(2) as usize], 0x05, 0x30, 8, 0, 0x10]);
        }
        8 => {
            c.extend([[0xdb, 0xdf][g.below(2) as usize], 0x1d, 0x48, 8, 0, 0x10]);
        }
        9 => c.extend([0xdf, 0x2d, 0x30, 8, 0, 0x10, 0xdf, 0x3d, 0x50, 8, 0, 0x10]),
        10 => c.extend([0xdb, 0x3d, 0x60, 8, 0, 0x10, 0xdb, 0x2d, 0x60, 8, 0, 0x10]),
        _ => c.extend([0xda + g.below(2) as u8, 0xc1 + 8 * g.below(4) as u8]),
    }
    if !cmp {
        c.extend(pop);
    }
    let mut win: Vec<u8> = (0..256).map(|_| g.n() as u8).collect();
    for at in [0x20, 0x28] {
        let v = match g.below(4) {
            0 => g.below(100) as f64 - 50.0,
            1 => g.val() as i32 as f64 / 8.0,
            _ => f64::from_bits((g.n() as u64) << 32 | g.n() as u64),
        };
        let v = if v.is_finite() && v.abs() < 1e100 && v.abs() > 1e-100 { v } else { 2.5 };
        win[at..at + 8].copy_from_slice(&v.to_le_bytes());
    }
    Case { code: c, r: [1, 2, 3, 4, DATA + 0x8e0, 5, 6, 7], fl: g.n() & ARITH, win, vec: vectors(g) }
}

fn gen(g: &mut Rng) -> Option<Case> {
    if g.below(8) == 0 {
        return Some(fpu_case(g));
    }
    let mut code = if g.below(3) == 0 { sse_op(g) } else { opcode(g) };
    let op = code.len() - 1;
    if code[op] >> 4 == 7 && code[op.saturating_sub(1)] != 0x0f || code[op] >> 2 == 0x38 {
        if code[0] == 0x66 {
            return None;
        }
        code.push(5);
    } else {
        for _ in 0..12 {
            code.push(g.n() as u8);
        }
    }
    let mut r = [0u32; 8];
    for x in &mut r {
        *x = g.val();
    }
    r[4] = DATA + 0x8b0;
    let mut m = Mem::new();
    m.map(CODE, 4096, R | W | X);
    m.write_bytes(CODE, &code).unwrap();
    let i = decode::decode(&m, CODE).ok()?;
    if matches!(i.op, Op::CallInd | Op::JmpInd) {
        return None;
    }
    code.truncate(i.len as usize);
    let want = DATA + 0x820 + if i.op == Op::Sse && g.below(8) > 0 { g.below(5) * 16 } else { g.below(0x60) };
    if matches!(i.op, Op::Movs | Op::Cmps | Op::Stos | Op::Lods | Op::Scas) {
        r[6] = DATA + 0x820 + g.below(0x20);
        r[7] = DATA + 0x860 + g.below(0x20);
        r[1] = g.below(6);
    } else if i.op == Op::Xlat {
        r[3] = DATA + 0x800;
        r[0] &= 0xffff_ff7f;
    } else if i.op == Op::Leave {
        r[5] = want;
    } else if i.op == Op::Lea {
    } else if i.a == Arg::Mem || i.b == Arg::Mem {
        if i.base == NOREG && i.index == NOREG {
            // 주소가 통째로 박힌 꼴: 명령 바이트를 고친다.
            let k = code.windows(4).position(|w| w == i.disp.to_le_bytes())?;
            code[k..k + 4].copy_from_slice(&want.to_le_bytes());
        } else {
            let e = |r: &[u32; 8]| {
                let mut a = i.disp;
                if i.base != NOREG {
                    a = a.wrapping_add(r[i.base as usize]);
                }
                if i.index != NOREG {
                    a = a.wrapping_add(r[i.index as usize] << i.scale);
                }
                a
            };
            if i.index != NOREG {
                r[i.index as usize] &= 0xff;
            }
            let k = if i.base != NOREG { i.base } else { i.index };
            if k == 4 {
                // esp가 바탕이면 다른 쪽을 맞춘다.
                let k = code.windows(4).position(|w| w == i.disp.to_le_bytes())?;
                let d = i.disp.wrapping_add(want.wrapping_sub(e(&r)));
                code[k..k + 4].copy_from_slice(&d.to_le_bytes());
            } else {
                let d = want.wrapping_sub(e(&r));
                r[k as usize] = r[k as usize].wrapping_add(if i.base != NOREG { d } else { d >> i.scale });
                if !(DATA + 0x810..DATA + 0x890).contains(&e(&r)) {
                    return None;
                }
            }
            // bt [mem], reg는 멀리 있는 비트를 고를 수 있다.
            if matches!(i.op, Op::Bt | Op::Bts | Op::Btr | Op::Btc) && i.b == Arg::Reg {
                if i.rb == i.base || i.rb == i.index {
                    return None;
                }
                r[i.rb as usize] = g.below(128).wrapping_sub(64);
            }
        }
    }
    if i.op == Op::Cmpxchg && g.below(2) == 0 && i.a == Arg::Reg && i.ra != 4 {
        r[0] = r[i.ra as usize];
    }
    if matches!(i.op, Op::Div | Op::Idiv) && g.below(4) > 0 {
        r[2] = if i.op == Op::Div { g.below(4) } else { ((r[0] as i32) >> 31) as u32 };
    }
    // esp를 엉뚱한 곳으로 옮기는 명령은 뒤처리가 안 되므로 뺀다(진짜 CPU 쪽 사정).
    let fl = g.n() & (ARITH | if g.below(4) == 0 { DF } else { 0 });
    let mut win: Vec<u8> = (0..256).map(|_| if g.below(3) == 0 { g.val() as u8 } else { g.n() as u8 }).collect();
    if i.op == Op::Popf {
        // 한 걸음 실행(TF)이나 정렬 검사(AC)가 켜지면 진짜 CPU 쪽 시험틀이 무너진다.
        win[0xb0..0xb4].copy_from_slice(&(g.n() & (ARITH | DF) | 2).to_le_bytes());
    }
    let vec = vectors(g);
    if i.op == Op::Sse && g.below(2) == 0 {
        let b: Vec<u8> = (0..8).flat_map(|_| lane(g)).collect();
        win[0x20..0xa0].copy_from_slice(&b);
    }
    Some(Case { code, r, fl, win, vec })
}

/// 인텔 설명서가 "정해져 있지 않다"고 한 플래그는 비교에서 뺀다.
fn undefined(i: &Insn, cl: u32) -> u32 {
    let n = if i.b == Arg::Imm { i.imm } else { cl } & 31;
    let bits = i.size as u32 * 8;
    match i.op {
        Op::Mul | Op::Imul | Op::Imul2 => SF | ZF | AF | PF,
        Op::Div | Op::Idiv => ARITH,
        Op::And | Op::Or | Op::Xor | Op::Test => AF,
        Op::Shl | Op::Shr | Op::Sar | Op::Sal => match n {
            0 => 0,
            1 => AF,
            n if n >= bits && i.op != Op::Sar => AF | OF | CF,
            _ => AF | OF,
        },
        Op::Rol | Op::Ror | Op::Rcl | Op::Rcr if n != 1 => OF,
        Op::Shld | Op::Shrd => {
            let n = if i.ext == 256 { cl } else { i.ext } & 31;
            match n {
                0 => 0,
                1 => AF,
                n if n > bits => ARITH,
                _ => AF | OF,
            }
        }
        Op::Bsf | Op::Bsr => ARITH & !ZF,
        Op::Bt | Op::Bts | Op::Btr | Op::Btc => ARITH & !CF & !ZF,
        Op::Daa | Op::Das => OF,
        Op::Aaa | Op::Aas => OF | SF | ZF | PF,
        Op::Aam | Op::Aad => OF | AF | CF,
        _ => 0,
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    if a[1] == "gen" {
        let (n, mut g) = (a[2].parse::<usize>().unwrap(), Rng(a[3].parse::<u64>().unwrap() * 0x9E37_79B9 + 1));
        let mut out = vec![];
        let mut k = 0;
        while k < n {
            let Some(c) = gen(&mut g) else { continue };
            out.extend((c.code.len() as u32).to_le_bytes());
            let mut b = c.code.clone();
            b.resize(60, 0x90);
            out.extend(b);
            for x in c.r.iter().chain([&c.fl]) {
                out.extend(x.to_le_bytes());
            }
            out.extend(c.win);
            out.extend(c.vec);
            k += 1;
        }
        std::fs::write(&a[4], out).unwrap();
        return;
    }
    let (cs, ans) = (std::fs::read(&a[2]).unwrap(), std::fs::read(&a[3]).unwrap());
    let u = |b: &[u8], o: usize| u32::from_le_bytes(b[o..o + 4].try_into().unwrap());
    let mut m = Mem::new();
    m.map(CODE, 4096, R | W | X);
    m.map(DATA, 4096, R | W);
    let mut stat: BTreeMap<String, (u32, u32)> = BTreeMap::new();
    let mut shown = 0;
    for (c, w) in cs.chunks(CASE).zip(ans.chunks(ANS)) {
        let len = u(c, 0);
        m.write_bytes(CODE, &[0x90; 80]).unwrap();
        m.write_bytes(CODE, &c[4..4 + len as usize]).unwrap();
        m.write_bytes(DATA, &[0; 4096]).unwrap();
        m.write_bytes(DATA + 0x800, &c[100..356]).unwrap();
        let mut p = Cpu::new();
        for k in 0..8 {
            p.r[k] = u(c, 64 + 4 * k);
        }
        p.fl = u(c, 96) | 0x202;
        p.eip = CODE;
        for k in 0..8 {
            p.x[k].copy_from_slice(&c[356 + 16 * k..372 + 16 * k]);
            p.mm[k] = u64::from_le_bytes(c[484 + 8 * k..492 + 8 * k].try_into().unwrap());
        }
        let first = decode::decode(&m, CODE).unwrap();
        let mut fault = 0;
        let mut skip = 0;
        let mut host = false;
        for _ in 0..64 {
            if p.eip >= CODE + len {
                break;
            }
            let i = decode::decode(&m, p.eip).unwrap();
            skip = undefined(&i, p.r[1]);
            if let Err(t) = (Run { c: &mut p, m: &mut m, t: &mut Off }).step(&i) {
                // 비교용 32비트 프로세스는 이 높은 자리에 자기 스택과 라이브러리를 둔다. 자리가 매번 바뀌어
                // 드물게 진짜로 읽히므로 비교할 수 없다.
                host = matches!(&t, Trap::Mem(f) if f.addr >= 0xf000_0000);
                fault = match t {
                    Trap::Divide => 8,
                    Trap::Unknown => 4,
                    _ => 11,
                };
                break;
            }
        }
        // 16비트 shld/shrd에서 횟수가 16을 넘으면 결과 자체가 정해져 있지 않다.
        let n = if first.ext == 256 { u(c, 68) } else { first.ext } & 31;
        if matches!(first.op, Op::Shld | Op::Shrd) && first.size == 2 && n > 16 {
            continue;
        }
        if host {
            continue;
        }
        let name = if len > 11 && first.op == Op::Fpu {
            if c[5] == 0x2d { format!("F80 {:02x}{:02x}", c[4 + F80_OP], c[5 + F80_OP]) } else { "Fpu".to_string() }
        } else {
            match first.op {
                Op::Sse => format!("Sse{:03x}", first.ext),
                o => format!("{o:?}{}", first.size * 8),
            }
        };
        let e = stat.entry(name).or_default();
        let good = if u(w, 0) != 0 || fault != 0 {
            u(w, 0) == fault
        } else {
            let regs = (0..8).all(|k| p.r[k] == u(w, 8 + 4 * k));
            let fl = (p.fl ^ u(w, 40)) & (ARITH | DF) & !skip == 0;
            let mut ours = m.read_bytes(DATA + 0x800, 256).unwrap();
            let rough = c[4] == 0xd9 && c[5] == 0x2d && c[4 + F80_OP] == 0xd9 && matches!(c[5 + F80_OP], 0xf0..=0xf3 | 0xf9 | 0xfb | 0xfe | 0xff);
            if rough && close(&ours[0x40..0x4a], &w[44 + 0x40..44 + 0x4a]) {
                ours[0x40..0x4a].copy_from_slice(&w[44 + 0x40..44 + 0x4a]);
            }
            let mem = ours == w[44..300];
            let taken = p.eip == CODE + len + 5;
            let xmm = (0..8).all(|k| p.x[k] == w[300 + 16 * k..316 + 16 * k]);
            let mmx = first.op == Op::Fpu || (0..8).all(|k| p.mm[k].to_le_bytes() == w[428 + 8 * k..436 + 8 * k]);
            regs && fl && mem && xmm && mmx && taken == (u(w, 4) == 1)
        };
        if good {
            e.0 += 1;
        } else {
            e.1 += 1;
            shown += 1;
            if shown <= 12 {
                println!("다름: {} {:x?} 횟수(cl)={}", disasm::text(&first), &c[4..4 + len as usize], u(c, 68) & 255);
                if first.op == Op::Sse {
                    for k in [first.ra as usize & 7, first.rb as usize & 7] {
                        println!("  xmm{k} 전 {:02x?}\n     우리 {:02x?}\n     진짜 {:02x?}", &c[356 + 16 * k..372 + 16 * k], p.x[k], &w[300 + 16 * k..316 + 16 * k]);
                    }
                }
                if c[5] == 0x2d {
                    println!("  넣은 값 {:02x?} {:02x?}", &c[132..142], &c[148..158]);
                }
                println!("  시작 {:x?} fl={:x}", (0..8).map(|k| u(c, 64 + 4 * k)).collect::<Vec<_>>(), u(c, 96));
                println!("  우리 {:x?} fl={:x} 오류={fault} eip+{}", p.r, p.fl, p.eip - CODE);
                println!("  진짜 {:x?} fl={:x} 오류={} 뜀={}", (0..8).map(|k| u(w, 8 + 4 * k)).collect::<Vec<_>>(), u(w, 40), u(w, 0), u(w, 4));
                let g = m.read_bytes(DATA + 0x800, 256).unwrap();
                for k in (0..256).filter(|k| g[*k] != w[44 + k]).take(8) {
                    print!("  [{k:x}] {:02x}/{:02x}", g[k], w[44 + k]);
                }
                println!();
            }
        }
    }
    let (ok, bad) = stat.values().fold((0, 0), |a, b| (a.0 + b.0, a.1 + b.1));
    println!("{{\"명령 종류\":{},\"같음\":{ok},\"다름\":{bad}}}", stat.len());
    for (k, v) in stat.iter().filter(|x| x.1 .1 > 0) {
        println!("  {k}: 같음 {} 다름 {}", v.0, v.1);
    }
    std::process::exit((bad > 0) as i32);
}
