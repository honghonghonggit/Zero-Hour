use super::{Trap, API_BASE, API_END};
use crate::mem::{Mem, X};

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
#[repr(u8)]
#[rustfmt::skip]
pub enum Op {
    Empty, Api, Unknown,
    Add, Or, Adc, Sbb, And, Sub, Xor, Cmp,
    Rol, Ror, Rcl, Rcr, Shl, Shr, Sal, Sar,
    Test, Mov, Lea, Xchg, Inc, Dec, Not, Neg, Mul, Imul, Div, Idiv, Imul2,
    Shld, Shrd, Movzx, Movsx, Setcc, Cmov, Bswap, Cmpxchg, Cmpxchg8b, Xadd,
    Bt, Bts, Btr, Btc, Bsf, Bsr, Popcnt, Crc32,
    Push, Pop, Pusha, Popa, Pushf, Popf, PushSeg, PopSeg, MovFromSeg, MovToSeg,
    Jcc, Jmp, JmpInd, Call, CallInd, Ret, Leave, Enter, Loop, Loope, Loopne, Jecxz,
    Movs, Cmps, Stos, Lods, Scas, MovAbs,
    Cbw, Cwd, Clc, Stc, Cmc, Cld, Std, Lahf, Sahf, Salc, Xlat,
    Daa, Das, Aaa, Aas, Aam, Aad,
    Nop, Int3, Int, Cpuid, Rdtsc, Peb, Table, Hlt, Fpu, Fwait, Sse, Sse4, SseState,
}

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
#[repr(u8)]
pub enum Arg {
    None,
    Reg,
    Mem,
    Imm,
}

/// 해독이 끝난 명령 하나. a가 받는 쪽, b가 주는 쪽이다.
#[derive(Clone, Copy, Debug)]
pub struct Insn {
    pub eip: u32,
    pub disp: u32,
    pub imm: u32,
    /// 세 번째 값(imul r, r/m, imm · shld의 횟수), FPU 명령 번호, 조건 번호
    pub ext: u32,
    pub op: Op,
    pub a: Arg,
    pub b: Arg,
    pub ra: u8,
    pub rb: u8,
    pub size: u8,
    pub len: u8,
    pub base: u8,
    pub index: u8,
    pub scale: u8,
    pub fs: bool,
    pub rep: u8,
    /// movzx/movsx의 원본 크기
    pub ssize: u8,
    /// disp가 온전한 주소의 아래 32비트다(다음 명령을 기준으로 적힌 주소를 미리 풀어 둔 것). 64비트에만 있다.
    pub rip: bool,
    /// 64비트에서 주소를 32비트로 계산하라는 표시(67)
    pub half: bool,
}
pub const NOREG: u8 = 255;
/// AH, CH, DH, BH의 번호. 64비트에서는 같은 자리 번호가 SPL..DIL을 뜻할 수 있어서 따로 둔다.
pub const HIGH: u8 = 16;

impl Insn {
    pub const EMPTY: Insn = Insn {
        eip: 0, disp: 0, imm: 0, ext: 0, op: Op::Empty, a: Arg::None, b: Arg::None, ra: 0, rb: 0,
        size: 4, len: 0, base: NOREG, index: NOREG, scale: 0, fs: false, rep: 0, ssize: 0,
        rip: false, half: false,
    };
}

struct D<'a> {
    m: &'a Mem,
    p: u32,
    i: Insn,
    reg: u8,
    /// 가운데 칸이 레지스터가 아니라 명령의 갈래를 뜻할 때의 값(0..8)
    sub: u8,
    long: bool,
    /// 64비트 앞머리: 1은 r/m이나 바탕, 2는 곱하는 쪽, 4는 가운데 칸을 뒤쪽 여덟 개로, 8은 64비트 크기로
    rex: u8,
    /// 67 접두사: 주소가 16비트. 풀어 쓴 뒤에는 false로 되돌린다
    short: bool,
}

impl D<'_> {
    fn u8(&mut self) -> Result<u32, Trap> {
        let v = self.m.read(self.p, 1)?;
        self.p = self.p.wrapping_add(1);
        Ok(v)
    }
    fn s8(&mut self) -> Result<u32, Trap> {
        Ok(self.u8()? as u8 as i8 as u32)
    }
    /// 명령에 박힌 값. 64비트 명령도 32비트만 적고 부호를 늘려 쓴다.
    fn imm(&mut self, size: u8) -> Result<u32, Trap> {
        let size = size.min(4);
        let v = self.m.read(self.p, size as u32)?;
        self.p = self.p.wrapping_add(size as u32);
        Ok(v)
    }
    /// ModRM을 읽고 r/m 쪽이 레지스터인지 메모리인지 돌려준다.
    fn modrm(&mut self) -> Result<(Arg, u8), Trap> {
        let b = self.u8()? as u8;
        let (md, rm) = (b >> 6, b & 7);
        self.sub = b >> 3 & 7;
        self.reg = self.sub | (self.rex & 4) << 1;
        let more = (self.rex & 1) << 3;
        if md == 3 {
            return Ok((Arg::Reg, rm | more));
        }
        // 16비트 주소는 번호만 있는 꼴(fs:[2Ch] 같은 것)만 푼다. 볼랜드 컴파일러가 스레드 저장소를 이렇게 읽는다.
        if self.short && !self.long {
            if (md, rm) != (0, 6) {
                return Err(Trap::Unknown);
            }
            self.short = false;
            self.i.disp = self.imm(2)?;
            return Ok((Arg::Mem, 0));
        }
        let mut base = rm;
        if rm == 4 {
            let s = self.u8()? as u8;
            let index = s >> 3 & 7 | (self.rex & 2) << 2;
            if index != 4 {
                self.i.index = index;
                self.i.scale = s >> 6;
            }
            base = s & 7;
        }
        if base == 5 && md == 0 {
            self.i.disp = self.imm(4)?;
            self.i.rip = self.long && rm == 5; // 명령의 끝을 알아야 풀 수 있어서 맨 뒤에서 더한다
        } else {
            self.i.base = base | more;
            match md {
                1 => self.i.disp = self.s8()?,
                2 => self.i.disp = self.imm(4)?,
                _ => {}
            }
        }
        Ok((Arg::Mem, 0))
    }
    /// 명령 번호에 붙은 레지스터
    fn low(&self, o: u32) -> (Arg, u8) {
        (Arg::Reg, (o & 7) as u8 | (self.rex & 1) << 3)
    }
    fn a(&mut self, x: (Arg, u8)) {
        (self.i.a, self.i.ra) = x;
    }
    fn b(&mut self, x: (Arg, u8)) {
        (self.i.b, self.i.rb) = x;
    }
    fn bimm(&mut self, v: u32) {
        self.i.b = Arg::Imm;
        self.i.imm = v;
    }
}

const ALU: [Op; 8] = [Op::Add, Op::Or, Op::Adc, Op::Sbb, Op::And, Op::Sub, Op::Xor, Op::Cmp];
const SHF: [Op; 8] = [Op::Rol, Op::Ror, Op::Rcl, Op::Rcr, Op::Shl, Op::Shr, Op::Sal, Op::Sar];

pub fn decode(m: &Mem, eip: u32, long: bool) -> Result<Insn, Trap> {
    // 첫 자리에 심긴 코드가 있으면 그것을 따르고, 옮겨 간 첫 명령 다음(+5)으로 돌아오면 원래 함수다.
    if (API_BASE..API_END).contains(&eip) && (eip % 16 != 0 || m.read(eip, 1).map_or(true, |b| b == 0xb8)) {
        return Ok(Insn { eip, op: Op::Api, imm: (eip - API_BASE) / 16, len: 1, ..Insn::EMPTY });
    }
    // 실행 권한이 없는 곳으로 뛰면 진짜 윈도우처럼 막는다.
    if m.prot(eip).map_or(true, |p| p & X == 0) {
        return Err(Trap::Mem(crate::mem::Fault { addr: eip, write: false }));
    }
    let mut d = D { m, p: eip, i: Insn { eip, ..Insn::EMPTY }, reg: 0, sub: 0, long, rex: 0, short: false };
    let mut half = false;
    let mut lock = false;
    let o = loop {
        if d.p.wrapping_sub(eip) > 14 {
            return Err(Trap::Unknown);
        }
        let o = d.u8()?;
        if long && o >> 4 == 4 {
            d.rex = o as u8;
            continue;
        }
        let rex = std::mem::take(&mut d.rex); // 앞머리 뒤에 다른 앞머리가 오면 무시된다
        match o {
            0x66 => half = true,
            0xf2 => d.i.rep = 2,
            0xf3 => d.i.rep = 1,
            0xf0 => lock = true,
            // 스레드 정보는 32비트에서 fs, 64비트에서 gs로 본다. 나머지 하나는 32비트에서 거의 쓰지 않고 64비트에서 0이다.
            0x64 => d.i.fs = !long,
            0x65 if long => d.i.fs = true,
            0x26 | 0x2e | 0x36 | 0x3e => {}
            0x67 => d.short = true,
            0x65 => return Err(Trap::Unknown),
            o => {
                d.rex = rex;
                break o;
            }
        }
    };
    let big: u8 = if d.rex & 8 != 0 { 8 } else if half { 2 } else { 4 };
    // 스택에 넣고 빼는 명령은 64비트가 기본이다
    let slot = if d.rex & 8 != 0 { 8 } else if half { 2 } else if long { 8 } else { 4 };
    if long && matches!(o, 0x06 | 0x07 | 0x0e | 0x16 | 0x17 | 0x1e | 0x1f | 0x27 | 0x2f | 0x37 | 0x3f | 0x60 | 0x61 | 0x82 | 0xd4..=0xd6) {
        return Err(Trap::Unknown); // 64비트에서 없어진 명령
    }
    let _ = lock; // 명령 하나가 통째로 실행되므로 lock은 저절로 지켜진다.
    let w: u8 = if o & 1 == 1 { big } else { 1 };
    d.i.size = big;
    match o {
        0x00..=0x3f if o & 7 < 6 => {
            d.i.op = ALU[(o >> 3) as usize];
            d.i.size = w;
            match o & 7 {
                0 | 1 => {
                    let x = d.modrm()?;
                    d.a(x);
                    d.b((Arg::Reg, d.reg));
                }
                2 | 3 => {
                    let x = d.modrm()?;
                    d.b(x);
                    d.a((Arg::Reg, d.reg));
                }
                _ => {
                    d.a((Arg::Reg, 0));
                    let v = d.imm(w)?;
                    d.bimm(v);
                }
            }
        }
        0x06 | 0x0e | 0x16 | 0x1e => (d.i.op, d.i.ext) = (Op::PushSeg, o >> 3),
        0x07 | 0x17 | 0x1f => (d.i.op, d.i.ext) = (Op::PopSeg, o >> 3),
        0x27 => d.i.op = Op::Daa,
        0x2f => d.i.op = Op::Das,
        0x37 => d.i.op = Op::Aaa,
        0x3f => d.i.op = Op::Aas,
        0x40..=0x4f => {
            d.i.op = if o < 0x48 { Op::Inc } else { Op::Dec };
            d.a(d.low(o));
        }
        0x50..=0x57 => {
            d.i.op = Op::Push;
            d.i.size = slot;
            d.b(d.low(o));
        }
        0x58..=0x5f => {
            d.i.op = Op::Pop;
            d.i.size = slot;
            d.a(d.low(o));
        }
        0x60 => d.i.op = Op::Pusha,
        0x61 => d.i.op = Op::Popa,
        // 짧은 값을 부호를 살려 넓힌다(movsxd)
        0x63 if long => {
            d.i.op = Op::Movsx;
            d.i.ssize = 4;
            let x = d.modrm()?;
            d.b(x);
            d.a((Arg::Reg, d.reg));
        }
        0x68 | 0x6a => {
            d.i.op = Op::Push;
            d.i.size = slot;
            let v = if o == 0x68 { d.imm(big)? } else { d.s8()? };
            d.bimm(v);
        }
        0x69 | 0x6b => {
            d.i.op = Op::Imul2;
            let x = d.modrm()?;
            d.a((Arg::Reg, d.reg));
            d.b(x);
            d.i.imm = if o == 0x69 { d.imm(big)? } else { d.s8()? };
            d.i.ext = 1;
        }
        0x70..=0x7f => {
            d.i.op = Op::Jcc;
            d.i.ext = o & 15;
            d.i.imm = d.s8()?;
        }
        0x80..=0x83 => {
            let x = d.modrm()?;
            d.i.op = ALU[d.sub as usize];
            d.i.size = w;
            d.a(x);
            let v = if o == 0x81 { d.imm(w)? } else { d.s8()? };
            d.bimm(v);
        }
        0x84 | 0x85 | 0x86 | 0x87 | 0x88 | 0x89 => {
            d.i.op = [Op::Test, Op::Xchg, Op::Mov][(o as usize - 0x84) / 2];
            d.i.size = w;
            let x = d.modrm()?;
            d.a(x);
            d.b((Arg::Reg, d.reg));
        }
        0x8a | 0x8b => {
            d.i.op = Op::Mov;
            d.i.size = w;
            let x = d.modrm()?;
            d.b(x);
            d.a((Arg::Reg, d.reg));
        }
        0x8c | 0x8e => {
            d.i.op = if o == 0x8c { Op::MovFromSeg } else { Op::MovToSeg };
            let x = d.modrm()?;
            d.a(x);
            d.i.ext = d.sub as u32;
            if x.0 == Arg::Mem {
                d.i.size = 2;
            }
        }
        0x8d => {
            d.i.op = Op::Lea;
            let x = d.modrm()?;
            if x.0 != Arg::Mem {
                return Err(Trap::Unknown);
            }
            d.b(x);
            d.a((Arg::Reg, d.reg));
        }
        0x8f => {
            d.i.op = Op::Pop;
            d.i.size = slot;
            let x = d.modrm()?;
            if d.sub != 0 {
                return Err(Trap::Unknown);
            }
            d.a(x);
        }
        0x90 if d.rex & 1 == 0 => d.i.op = Op::Nop,
        0x90..=0x97 => {
            d.i.op = Op::Xchg;
            d.a((Arg::Reg, 0));
            d.b(d.low(o));
        }
        0x98 => d.i.op = Op::Cbw,
        0x99 => d.i.op = Op::Cwd,
        0x9b => d.i.op = Op::Fwait,
        0x9c => (d.i.op, d.i.size) = (Op::Pushf, slot),
        0x9d => (d.i.op, d.i.size) = (Op::Popf, slot),
        0x9e => d.i.op = Op::Sahf,
        0x9f => d.i.op = Op::Lahf,
        0xa0..=0xa3 => {
            d.i.op = Op::Mov;
            d.i.size = w;
            d.i.disp = if !long && std::mem::take(&mut d.short) { d.imm(2)? } else { d.imm(4)? };
            // 64비트에서는 여덟 바이트 주소가 통째로 적혀 있다. exe가 놓인 자리면 위쪽은 다시 붙일 수 있다.
            if long && !d.short && d.imm(4)? != 0 {
                d.i.base = NOREG;
                d.i.rip = true;
                d.i.disp = d.i.disp.wrapping_sub(d.p);
            }
            if o < 0xa2 {
                d.a((Arg::Reg, 0));
                d.b((Arg::Mem, 0));
            } else {
                d.a((Arg::Mem, 0));
                d.b((Arg::Reg, 0));
            }
        }
        0xa4..=0xa7 | 0xaa..=0xaf => {
            d.i.size = w;
            d.i.op = match o & !1 {
                0xa4 => Op::Movs,
                0xa6 => Op::Cmps,
                0xaa => Op::Stos,
                0xac => Op::Lods,
                _ => Op::Scas,
            };
        }
        0xa8 | 0xa9 => {
            d.i.op = Op::Test;
            d.i.size = w;
            d.a((Arg::Reg, 0));
            let v = d.imm(w)?;
            d.bimm(v);
        }
        0xb0..=0xbf => {
            d.i.op = Op::Mov;
            d.i.size = if o < 0xb8 { 1 } else { big };
            d.a(d.low(o));
            let v = d.imm(d.i.size)?;
            d.bimm(v);
            if d.i.size == 8 {
                d.i.op = Op::MovAbs;
                d.i.disp = d.imm(4)?; // 위쪽 32비트
            }
        }
        0xc0 | 0xc1 | 0xd0..=0xd3 => {
            let x = d.modrm()?;
            d.i.op = SHF[d.sub as usize];
            d.i.size = w;
            d.a(x);
            match o {
                0xc0 | 0xc1 => {
                    let v = d.u8()?;
                    d.bimm(v);
                }
                0xd0 | 0xd1 => d.bimm(1),
                _ => d.b((Arg::Reg, 1)),
            }
        }
        0xc2 | 0xc3 => {
            d.i.op = Op::Ret;
            if o == 0xc2 {
                d.i.imm = d.imm(2)?;
            }
        }
        0xc6 | 0xc7 => {
            d.i.op = Op::Mov;
            d.i.size = w;
            let x = d.modrm()?;
            if d.sub != 0 {
                return Err(Trap::Unknown);
            }
            d.a(x);
            let v = d.imm(w)?;
            d.bimm(v);
        }
        0xc8 => {
            d.i.op = Op::Enter;
            d.i.imm = d.imm(2)?;
            d.i.ext = d.u8()?;
        }
        0xc9 => (d.i.op, d.i.size) = (Op::Leave, slot),
        0xcc => d.i.op = Op::Int3,
        0xcd => {
            d.i.op = Op::Int;
            d.i.imm = d.u8()?;
        }
        0xd4 | 0xd5 => {
            d.i.op = if o == 0xd4 { Op::Aam } else { Op::Aad };
            d.i.imm = d.u8()?;
        }
        0xd6 => d.i.op = Op::Salc,
        0xd7 => d.i.op = Op::Xlat,
        0xd8..=0xdf => {
            d.i.op = Op::Fpu;
            let md = d.m.read(d.p, 1)?;
            let x = d.modrm()?;
            d.a(x);
            d.i.ext = (o & 7) << 8 | md;
        }
        0xe0..=0xe3 => {
            d.i.op = [Op::Loopne, Op::Loope, Op::Loop, Op::Jecxz][(o & 3) as usize];
            d.i.imm = d.s8()?;
        }
        0xe8 => {
            d.i.op = Op::Call;
            d.i.imm = d.imm(4)?;
        }
        0xe9 | 0xeb => {
            d.i.op = Op::Jmp;
            d.i.imm = if o == 0xe9 { d.imm(4)? } else { d.s8()? };
        }
        0xf4 => d.i.op = Op::Hlt,
        0xf5 => d.i.op = Op::Cmc,
        0xf6 | 0xf7 => {
            let x = d.modrm()?;
            d.i.size = w;
            d.i.op = [Op::Test, Op::Test, Op::Not, Op::Neg, Op::Mul, Op::Imul, Op::Div, Op::Idiv][d.sub as usize];
            d.a(x);
            if d.sub < 2 {
                let v = d.imm(w)?;
                d.bimm(v);
            }
        }
        0xf8 => d.i.op = Op::Clc,
        0xf9 => d.i.op = Op::Stc,
        0xfc => d.i.op = Op::Cld,
        0xfd => d.i.op = Op::Std,
        0xfe | 0xff => {
            let x = d.modrm()?;
            d.i.size = w;
            match (d.sub, o) {
                (0, _) => d.i.op = Op::Inc,
                (1, _) => d.i.op = Op::Dec,
                (2, 0xff) => d.i.op = Op::CallInd,
                (4, 0xff) => d.i.op = Op::JmpInd,
                (6, 0xff) => (d.i.op, d.i.size) = (Op::Push, slot),
                _ => return Err(Trap::Unknown),
            }
            if d.sub == 6 {
                d.b(x);
            } else {
                d.a(x);
            }
        }
        0x0f => two(&mut d, big, half)?,
        _ => return Err(Trap::Unknown),
    }
    // 주소 칸이 없는 명령(문자열, 반복)에 붙은 67은 레지스터를 반만 쓰라는 뜻인데, 아직 만들지 않았다.
    if d.short {
        if !long || matches!(d.i.op, Op::Movs | Op::Cmps | Op::Stos | Op::Lods | Op::Scas | Op::Loop | Op::Loope | Op::Loopne) {
            return Err(Trap::Unknown);
        }
        d.i.half = true;
    }
    // 앞머리가 없으면 한 바이트 레지스터 4..7번은 AH, CH, DH, BH다.
    if d.rex == 0 && !matches!(d.i.op, Op::Sse | Op::Sse4 | Op::SseState | Op::Fpu) {
        let high = |a: Arg, r: &mut u8, size: u8| {
            if a == Arg::Reg && size == 1 && *r >= 4 {
                *r += HIGH - 4;
            }
        };
        if matches!(d.i.op, Op::Movzx | Op::Movsx | Op::Crc32) {
            high(d.i.b, &mut d.i.rb, d.i.ssize);
        } else {
            high(d.i.a, &mut d.i.ra, d.i.size);
            high(d.i.b, &mut d.i.rb, d.i.size);
        }
    }
    if d.i.rip {
        d.i.disp = d.i.disp.wrapping_add(d.p);
    }
    d.i.len = d.p.wrapping_sub(eip) as u8;
    // 분기는 미리 도착할 주소로 바꿔 둔다.
    if matches!(d.i.op, Op::Jcc | Op::Jmp | Op::Call | Op::Loop | Op::Loope | Op::Loopne | Op::Jecxz) {
        d.i.imm = d.p.wrapping_add(d.i.imm);
    }
    Ok(d.i)
}

fn two(d: &mut D, big: u8, half: bool) -> Result<(), Trap> {
    let o = d.u8()?;
    let w: u8 = if o & 1 == 1 { big } else { 1 };
    let pre = match (d.i.rep, half) {
        (1, _) => 2,
        (2, _) => 3,
        (_, true) => 1,
        _ => 0,
    };
    if super::sse::known(pre, o) {
        d.i.op = Op::Sse;
        d.i.ext = pre << 8 | o;
        if o != 0x77 {
            let x = d.modrm()?;
            d.a(x);
            d.i.rb = if matches!(o, 0x71..=0x73) { d.sub } else { d.reg };
            if super::sse::has_imm(o) {
                d.i.imm = d.u8()?;
            }
        }
        return Ok(());
    }
    match o {
        0x0b => return Err(Trap::Unknown),
        0x38 | 0x3a => {
            let n = d.u8()?;
            if o == 0x38 && pre == 3 && n | 1 == 0xf1 {
                d.i.op = Op::Crc32;
                d.i.ssize = if n == 0xf0 { 1 } else { big };
                let x = d.modrm()?;
                d.b(x);
                d.a((Arg::Reg, d.reg));
                d.i.size = big.max(4);
                return Ok(());
            }
            d.i.ext = (o >> 1 & 1) + 1 << 12 | pre << 8 | n;
            if !super::sse4::known(d.i.ext) {
                return Err(Trap::Unknown);
            }
            d.i.op = Op::Sse4;
            let x = d.modrm()?;
            d.a(x);
            d.i.rb = d.reg;
            if o == 0x3a {
                d.i.imm = d.u8()?;
            }
        }
        0xb8 if pre == 2 => {
            d.i.op = Op::Popcnt;
            let x = d.modrm()?;
            d.b(x);
            d.a((Arg::Reg, d.reg));
        }
        0x18..=0x1f | 0x0d => {
            d.modrm()?;
            d.i.op = Op::Nop;
        }
        // 윈도우 속 표의 자리를 묻는 명령: sldt, str, sgdt, sidt, smsw. 나머지는 윈도우만 쓴다
        0x00 | 0x01 => {
            let x = d.modrm()?;
            let k = o << 3 | d.sub as u32;
            if !(matches!(k, 0 | 1 | 12) || matches!(k, 8 | 9) && x.0 == Arg::Mem) {
                return Err(Trap::Unknown);
            }
            (d.i.op, d.i.ext, d.i.size) = (Op::Table, k, if x.0 == Arg::Mem { 2 } else { big });
            d.a(x);
        }
        0x31 => d.i.op = Op::Rdtsc,
        0x40..=0x4f => {
            d.i.op = Op::Cmov;
            d.i.ext = o & 15;
            let x = d.modrm()?;
            d.b(x);
            d.a((Arg::Reg, d.reg));
        }
        0x80..=0x8f => {
            d.i.op = Op::Jcc;
            d.i.ext = o & 15;
            d.i.imm = d.imm(4)?;
        }
        0x90..=0x9f => {
            d.i.op = Op::Setcc;
            d.i.ext = o & 15;
            d.i.size = 1;
            let x = d.modrm()?;
            d.a(x);
        }
        0xa0 | 0xa8 => (d.i.op, d.i.ext) = (Op::PushSeg, 4 + (o >> 3 & 1)),
        0xa1 | 0xa9 => (d.i.op, d.i.ext) = (Op::PopSeg, 4 + (o >> 3 & 1)),
        0xa2 => d.i.op = Op::Cpuid,
        0xa3 | 0xab | 0xb3 | 0xbb => {
            d.i.op = [Op::Bt, Op::Bts, Op::Btr, Op::Btc][(o >> 3 & 3) as usize];
            let x = d.modrm()?;
            d.a(x);
            d.b((Arg::Reg, d.reg));
        }
        0xba => {
            let x = d.modrm()?;
            if d.sub < 4 {
                return Err(Trap::Unknown);
            }
            d.i.op = [Op::Bt, Op::Bts, Op::Btr, Op::Btc][d.sub as usize - 4];
            d.a(x);
            let v = d.u8()?;
            d.bimm(v);
        }
        0xa4 | 0xa5 | 0xac | 0xad => {
            d.i.op = if o < 0xa8 { Op::Shld } else { Op::Shrd };
            let x = d.modrm()?;
            d.a(x);
            d.b((Arg::Reg, d.reg));
            d.i.ext = 256; // 횟수를 CL에서 읽는다는 표시
            if o & 1 == 0 {
                d.i.ext = d.u8()?;
            }
        }
        0xae => {
            d.i.op = Op::SseState;
            let x = d.modrm()?;
            d.a(x);
            d.i.ext = d.sub as u32;
        }
        0xaf => {
            d.i.op = Op::Imul2;
            let x = d.modrm()?;
            d.a((Arg::Reg, d.reg));
            d.b(x);
        }
        0xb0 | 0xb1 | 0xc0 | 0xc1 => {
            d.i.op = if o < 0xc0 { Op::Cmpxchg } else { Op::Xadd };
            d.i.size = w;
            let x = d.modrm()?;
            d.a(x);
            d.b((Arg::Reg, d.reg));
        }
        0xb6 | 0xb7 | 0xbe | 0xbf => {
            d.i.op = if o < 0xb8 { Op::Movzx } else { Op::Movsx };
            d.i.ssize = if o & 1 == 1 { 2 } else { 1 };
            let x = d.modrm()?;
            d.b(x);
            d.a((Arg::Reg, d.reg));
        }
        0xbc | 0xbd => {
            d.i.op = if o == 0xbc { Op::Bsf } else { Op::Bsr };
            let x = d.modrm()?;
            d.b(x);
            d.a((Arg::Reg, d.reg));
        }
        0xc7 => {
            let x = d.modrm()?;
            if d.sub != 1 || x.0 != Arg::Mem {
                return Err(Trap::Unknown);
            }
            d.i.op = Op::Cmpxchg8b;
            d.a(x);
        }
        0xc8..=0xcf => {
            d.i.op = Op::Bswap;
            d.a(d.low(o));
        }
        _ => return Err(Trap::Unknown),
    }
    Ok(())
}
