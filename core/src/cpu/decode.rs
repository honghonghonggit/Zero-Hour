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
    Bt, Bts, Btr, Btc, Bsf, Bsr,
    Push, Pop, Pusha, Popa, Pushf, Popf, PushSeg, PopSeg, MovFromSeg, MovToSeg,
    Jcc, Jmp, JmpInd, Call, CallInd, Ret, Leave, Enter, Loop, Loope, Loopne, Jecxz,
    Movs, Cmps, Stos, Lods, Scas,
    Cbw, Cwd, Clc, Stc, Cmc, Cld, Std, Lahf, Sahf, Salc, Xlat,
    Daa, Das, Aaa, Aas, Aam, Aad,
    Nop, Int3, Int, Cpuid, Rdtsc, Hlt, Fpu, Fwait, Sse, SseState,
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
}
pub const NOREG: u8 = 8;

impl Insn {
    pub const EMPTY: Insn = Insn {
        eip: 0, disp: 0, imm: 0, ext: 0, op: Op::Empty, a: Arg::None, b: Arg::None, ra: 0, rb: 0,
        size: 4, len: 0, base: NOREG, index: NOREG, scale: 0, fs: false, rep: 0, ssize: 0,
    };
}

struct D<'a> {
    m: &'a Mem,
    p: u32,
    i: Insn,
    reg: u8,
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
    fn imm(&mut self, size: u8) -> Result<u32, Trap> {
        let v = self.m.read(self.p, size as u32)?;
        self.p = self.p.wrapping_add(size as u32);
        Ok(v)
    }
    /// ModRM을 읽고 r/m 쪽이 레지스터인지 메모리인지 돌려준다.
    fn modrm(&mut self) -> Result<(Arg, u8), Trap> {
        let b = self.u8()? as u8;
        let (md, rm) = (b >> 6, b & 7);
        self.reg = b >> 3 & 7;
        if md == 3 {
            return Ok((Arg::Reg, rm));
        }
        // 16비트 주소는 번호만 있는 꼴(fs:[2Ch] 같은 것)만 푼다. 볼랜드 컴파일러가 스레드 저장소를 이렇게 읽는다.
        if self.short {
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
            if s >> 3 & 7 != 4 {
                self.i.index = s >> 3 & 7;
                self.i.scale = s >> 6;
            }
            base = s & 7;
        }
        if base == 5 && md == 0 {
            self.i.disp = self.imm(4)?;
        } else {
            self.i.base = base;
            match md {
                1 => self.i.disp = self.s8()?,
                2 => self.i.disp = self.imm(4)?,
                _ => {}
            }
        }
        Ok((Arg::Mem, 0))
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

pub fn decode(m: &Mem, eip: u32) -> Result<Insn, Trap> {
    // 첫 자리에 심긴 코드가 있으면 그것을 따르고, 옮겨 간 첫 명령 다음(+5)으로 돌아오면 원래 함수다.
    if (API_BASE..API_END).contains(&eip) && (eip % 16 != 0 || m.read(eip, 1).map_or(true, |b| b == 0xb8)) {
        return Ok(Insn { eip, op: Op::Api, imm: (eip - API_BASE) / 16, len: 1, ..Insn::EMPTY });
    }
    // 실행 권한이 없는 곳으로 뛰면 진짜 윈도우처럼 막는다.
    if m.prot(eip).map_or(true, |p| p & X == 0) {
        return Err(Trap::Mem(crate::mem::Fault { addr: eip, write: false }));
    }
    let mut d = D { m, p: eip, i: Insn { eip, ..Insn::EMPTY }, reg: 0, short: false };
    let mut big: u8 = 4;
    let mut lock = false;
    let o = loop {
        if d.p.wrapping_sub(eip) > 14 {
            return Err(Trap::Unknown);
        }
        match d.u8()? {
            0x66 => big = 2,
            0xf2 => d.i.rep = 2,
            0xf3 => d.i.rep = 1,
            0xf0 => lock = true,
            0x64 => d.i.fs = true,
            0x26 | 0x2e | 0x36 | 0x3e => {}
            0x67 => d.short = true,
            // GS는 32비트 프로그램이 거의 쓰지 않는다.
            0x65 => return Err(Trap::Unknown),
            o => break o,
        }
    };
    let _ = lock; // 명령 하나가 통째로 실행되므로 lock은 저절로 지켜진다.
    let w: u8 = if o & 1 == 1 { big } else { 1 };
    d.i.size = big;
    let low = (o & 7) as u8;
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
            d.a((Arg::Reg, low));
        }
        0x50..=0x57 => {
            d.i.op = Op::Push;
            d.b((Arg::Reg, low));
        }
        0x58..=0x5f => {
            d.i.op = Op::Pop;
            d.a((Arg::Reg, low));
        }
        0x60 => d.i.op = Op::Pusha,
        0x61 => d.i.op = Op::Popa,
        0x68 | 0x6a => {
            d.i.op = Op::Push;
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
            d.i.op = ALU[d.reg as usize];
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
            d.i.ext = d.reg as u32;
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
            let x = d.modrm()?;
            if d.reg != 0 {
                return Err(Trap::Unknown);
            }
            d.a(x);
        }
        0x90 => d.i.op = Op::Nop,
        0x91..=0x97 => {
            d.i.op = Op::Xchg;
            d.a((Arg::Reg, 0));
            d.b((Arg::Reg, low));
        }
        0x98 => d.i.op = Op::Cbw,
        0x99 => d.i.op = Op::Cwd,
        0x9b => d.i.op = Op::Fwait,
        0x9c => d.i.op = Op::Pushf,
        0x9d => d.i.op = Op::Popf,
        0x9e => d.i.op = Op::Sahf,
        0x9f => d.i.op = Op::Lahf,
        0xa0..=0xa3 => {
            d.i.op = Op::Mov;
            d.i.size = w;
            d.i.disp = if std::mem::take(&mut d.short) { d.imm(2)? } else { d.imm(4)? };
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
            d.a((Arg::Reg, low));
            let v = d.imm(d.i.size)?;
            d.bimm(v);
        }
        0xc0 | 0xc1 | 0xd0..=0xd3 => {
            let x = d.modrm()?;
            d.i.op = SHF[d.reg as usize];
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
            if d.reg != 0 {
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
        0xc9 => d.i.op = Op::Leave,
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
            d.i.op = [Op::Loopne, Op::Loope, Op::Loop, Op::Jecxz][low as usize];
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
            d.i.op = [Op::Test, Op::Test, Op::Not, Op::Neg, Op::Mul, Op::Imul, Op::Div, Op::Idiv][d.reg as usize];
            d.a(x);
            if d.reg < 2 {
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
            match (d.reg, o) {
                (0, _) => d.i.op = Op::Inc,
                (1, _) => d.i.op = Op::Dec,
                (2, 0xff) => d.i.op = Op::CallInd,
                (4, 0xff) => d.i.op = Op::JmpInd,
                (6, 0xff) => d.i.op = Op::Push,
                _ => return Err(Trap::Unknown),
            }
            if d.reg == 6 {
                d.b(x);
            } else {
                d.a(x);
            }
        }
        0x0f => two(&mut d, big)?,
        _ => return Err(Trap::Unknown),
    }
    // 주소 칸이 없는 명령(문자열, 반복)에 붙은 67은 레지스터를 반만 쓰라는 뜻인데, 아직 만들지 않았다.
    if d.short {
        return Err(Trap::Unknown);
    }
    d.i.len = d.p.wrapping_sub(eip) as u8;
    // 분기는 미리 도착할 주소로 바꿔 둔다.
    if matches!(d.i.op, Op::Jcc | Op::Jmp | Op::Call | Op::Loop | Op::Loope | Op::Loopne | Op::Jecxz) {
        d.i.imm = d.p.wrapping_add(d.i.imm);
    }
    Ok(d.i)
}

fn two(d: &mut D, big: u8) -> Result<(), Trap> {
    let o = d.u8()?;
    let w: u8 = if o & 1 == 1 { big } else { 1 };
    let pre = match (d.i.rep, big) {
        (1, _) => 2,
        (2, _) => 3,
        (_, 2) => 1,
        _ => 0,
    };
    if super::sse::known(pre, o) {
        d.i.op = Op::Sse;
        d.i.ext = pre << 8 | o;
        if o != 0x77 {
            let x = d.modrm()?;
            d.a(x);
            d.i.rb = d.reg;
            if super::sse::has_imm(o) {
                d.i.imm = d.u8()?;
            }
        }
        return Ok(());
    }
    match o {
        0x0b => return Err(Trap::Unknown),
        0x18..=0x1f | 0x0d => {
            d.modrm()?;
            d.i.op = Op::Nop;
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
            if d.reg < 4 {
                return Err(Trap::Unknown);
            }
            d.i.op = [Op::Bt, Op::Bts, Op::Btr, Op::Btc][d.reg as usize - 4];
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
            d.i.ext = d.reg as u32;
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
            if d.reg != 1 || x.0 != Arg::Mem {
                return Err(Trap::Unknown);
            }
            d.i.op = Op::Cmpxchg8b;
            d.a(x);
        }
        0xc8..=0xcf => {
            d.i.op = Op::Bswap;
            d.a((Arg::Reg, (o & 7) as u8));
        }
        _ => return Err(Trap::Unknown),
    }
    Ok(())
}
