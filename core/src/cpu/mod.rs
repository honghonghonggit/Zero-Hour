//! x86 CPU. 해독(decode) → 실행(exec)으로 나누고, 해독 결과는 주소별로 담아 둔다.
//!
//! 32비트와 64비트가 계산을 함께 쓴다. 레지스터는 늘 64비트이고, 32비트 프로그램에서는 위쪽 절반이 0이다.
//! 다른 것은 주소 계산, 스택의 칸 크기, 앞머리 바이트의 뜻뿐이다.
pub mod decode;
pub mod disasm;
mod names;
pub mod exec;
pub mod f80;
pub mod fpu;
pub mod sse;
pub mod sse4;

use crate::mem::{Fault, Mem};
use crate::win::{Origin, Out};
use decode::{Insn, Op};

pub const EAX: usize = 0;
pub const ECX: usize = 1;
pub const EDX: usize = 2;
pub const EBX: usize = 3;
pub const ESP: usize = 4;
pub const EBP: usize = 5;
pub const ESI: usize = 6;
pub const EDI: usize = 7;

pub const CF: u32 = 1;
pub const PF: u32 = 4;
pub const AF: u32 = 16;
pub const ZF: u32 = 64;
pub const SF: u32 = 128;
pub const DF: u32 = 1024;
pub const AC: u32 = 1 << 18;
pub const ID: u32 = 1 << 21;
pub const OF: u32 = 2048;
pub const ARITH: u32 = CF | PF | AF | ZF | SF | OF;

#[derive(Clone, Debug, PartialEq)]
pub struct Cpu {
    pub r: [u64; 16],
    /// 지금 명령의 자리. 64비트 프로그램에서도 아래 32비트만 적는다(far 참고).
    pub eip: u32,
    pub fl: u32,
    /// 스레드 정보(TEB)의 자리. 32비트는 fs, 64비트는 gs가 가리킨다.
    pub fs: u32,
    /// 지금 도는 것이 기계어인가(0) .NET의 코드인가(1). 2~4는 그 사이를 건너는 중이다(il/mod.rs)
    pub il: u8,
    /// 64비트로 도는 중인가
    pub long: bool,
    /// 가짜 PC의 메모리는 4GB라서 64비트 프로그램도 그 안에 산다. 하지만 "0x1_4000_0000에만 올려 달라"고 적힌 exe가 있다.
    /// 그런 exe는 아래 32비트 자리에 올리고, 위쪽 32비트가 이 값인 주소를 같은 자리로 읽는다. 없으면 0
    pub far: u32,
    /// 그 exe가 놓인 자리: 시작과 크기
    pub image: (u32, u32),
    pub fpu: fpu::Fpu,
    /// XMM 레지스터
    pub x: [[u8; 16]; 16],
    pub mm: [u64; 8],
    pub mxcsr: u32,
}

/// 명령 하나를 실행한다.
#[inline(always)]
pub fn step<T: Trace>(c: &mut Cpu, m: &mut Mem, t: &mut T, i: &Insn) -> Result<(), Trap> {
    if c.long { exec::Run::<T, true> { c, m, t }.step(i) } else { exec::Run::<T, false> { c, m, t }.step(i) }
}

impl Cpu {
    pub fn new() -> Self {
        Cpu { r: [0; 16], eip: 0, fl: 0x202, fs: 0, long: false, far: 0, image: (0, 0), fpu: fpu::Fpu::new(), x: [[0; 16]; 16], mm: [0; 8], mxcsr: 0x1f80, il: 0 }
    }
    /// 메모리 자리를 프로그램이 아는 온전한 주소로 바꾼다.
    #[inline(always)]
    pub fn full(&self, a: u32) -> u64 {
        if a.wrapping_sub(self.image.0) < self.image.1 { (self.far as u64) << 32 | a as u64 } else { a as u64 }
    }
    /// 프로그램이 쓴 주소를 메모리 자리로 바꾼다. 4GB 밖이면 늘 비어 있는 맨 끝 쪽을 가리켜 오류가 나게 한다.
    #[inline(always)]
    pub fn near(&self, a: u64) -> u32 {
        let h = (a >> 32) as u32;
        if h == 0 || h == self.far { a as u32 } else { a as u32 | 0xffff_f000 }
    }
    // ---- 부르는 약속. 윈도우 함수를 대신하는 쪽은 이것만 쓰면 32비트와 64비트를 가리지 않아도 된다 ----

    /// 돌아갈 주소
    pub fn ret(&self, m: &Mem) -> Result<u32, Fault> {
        let sp = self.near(self.r[ESP]);
        if self.long { Ok(self.near(m.load(sp, 8)?)) } else { m.read(sp, 4) }
    }
    /// i번째 인자의 아래 32비트. 64비트에서는 앞의 넷이 rcx, rdx, r8, r9에 있고 나머지는 빈 네 칸 다음의 스택에 있다.
    pub fn arg(&self, m: &Mem, i: u32) -> Result<u32, Fault> {
        Ok(self.arg64(m, i)? as u32)
    }
    pub fn arg64(&self, m: &Mem, i: u32) -> Result<u64, Fault> {
        let sp = self.near(self.r[ESP]);
        if !self.long {
            return m.load(sp.wrapping_add(4 + 4 * i), 4);
        }
        match i {
            0..=3 => Ok(self.r[[ECX, EDX, 8, 9][i as usize]]),
            _ => m.load(sp.wrapping_add(8 + 8 * i), 8),
        }
    }
    /// 함수에서 돌아간다. 32비트는 불린 쪽이 인자를 치우고, 64비트는 부른 쪽이 치운다.
    pub fn back(&mut self, m: &Mem, args: u32) -> Result<(), Fault> {
        self.eip = self.ret(m)?;
        self.r[ESP] = if self.long { self.r[ESP].wrapping_add(8) } else { (self.r[ESP] as u32).wrapping_add(4 + 4 * args) as u64 };
        Ok(())
    }
    /// 돌려주는 값. 64비트에서는 exe 안의 주소면 위쪽을 붙이고, 아니면 부호를 늘린다(손잡이와 -1이 그래야 한다).
    pub fn answer(&mut self, v: u32) {
        self.r[EAX] = match self.long {
            false => v as u64,
            _ if self.full(v) != v as u64 => self.full(v),
            _ => v as i32 as i64 as u64,
        };
    }
    /// 32비트로 본 레지스터 하나. 윈도우 함수들은 이것이면 된다.
    pub fn r32(&self, i: usize) -> u32 {
        self.r[i] as u32
    }
}

/// 명령 하나가 끝나지 못한 이유.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Trap {
    /// 윈도우 함수 자리에 들어왔다. 번호는 함수 표의 순서.
    Api(u32),
    Mem(Fault),
    Divide,
    /// 계산기(x87)에서 막아 두지 않은 예외
    Float,
    Unknown,
    Break,
    Int(u8),
    Halt,
    /// 프로그램이 쓴 적이 있는 쪽에서 처음 실행하는 명령. 오류가 아니라, 포장이 풀리는 순간인지 보라는 신호다. 다시 물으면 명령을 준다.
    Look,
}
impl From<Fault> for Trap {
    fn from(f: Fault) -> Self {
        Trap::Mem(f)
    }
}

/// 해독해 둔 명령. 주소의 아래 비트로 칸을 고르는 단순한 표다.
#[derive(Clone)]
pub struct Cache {
    v: Vec<Insn>,
}
const CN: usize = 1 << 14;

impl Cache {
    pub fn new() -> Self {
        Cache { v: vec![Insn::EMPTY; CN] }
    }
    pub fn clear(&mut self) {
        self.v.fill(Insn::EMPTY);
    }
    /// 코드가 고쳐졌다. 명령은 길어야 15바이트라 그 앞에서 시작한 것만 버리면 된다.
    pub fn forget(&mut self, addr: u32, len: u32) {
        for i in 0..len + 14 {
            let a = addr.wrapping_sub(14).wrapping_add(i);
            let e = &mut self.v[a as usize & (CN - 1)];
            if e.eip == a {
                *e = Insn::EMPTY;
            }
        }
    }
    #[inline(always)]
    pub fn get(&mut self, eip: u32, mem: &mut Mem, long: bool) -> Result<&Insn, Trap> {
        let k = eip as usize & (CN - 1);
        if self.v[k].eip != eip || self.v[k].op == Op::Empty {
            let mut i = decode::decode(mem, eip, long)?;
            mem.mark_code(eip);
            mem.mark_code(eip.wrapping_add(i.len as u32 - 1));
            // 프로그램 정보(PEB)를 찾아가는 첫걸음은 이런 명령뿐이다. 분석 중인지 확인하러 가는지 살피게(win/probe.rs) 표시해 둔다
            if i.op == decode::Op::Mov && i.fs && i.a == decode::Arg::Reg && (i.base != decode::NOREG || i.index != decode::NOREG || matches!((long, i.disp), (false, 0x18 | 0x30) | (true, 0x30 | 0x60))) {
                i.op = decode::Op::Peb;
            }
            self.v[k] = i;
            if mem.wrote(eip) {
                return Err(Trap::Look);
            }
        }
        Ok(&self.v[k])
    }
}

/// 값의 출처를 좇을 때 쓰는 기록 장치. 평소에는 `Off`라서 비용이 없다.
pub trait Trace {
    const ON: bool;
    fn insn(&mut self, eip: u32, kind: Kind);
    fn reg(&mut self, def: bool, loc: u32, size: u32);
    fn mem(&mut self, def: bool, addr: u32, size: u32);
    /// 메모리 주소를 고르는 데 쓴 레지스터
    fn addr(&mut self, _loc: u32, _size: u32) {}
    /// 메모리에 둔 주소나 칸 번호를 읽었다(.NET은 지역 변수까지 모두 메모리에 산다)
    #[inline(always)]
    fn place(&mut self, _addr: u32, _size: u32) {}
    fn tick(&mut self, _n: u64) {}
    /// 지금부터 기록한다. 어느 프로그램의 메모리에서 시작하는가
    fn begin(&mut self, _space: u32) {}
    /// 여기서부터 다른 스레드가 돈다. 다른 프로그램의 스레드일 수도 있다
    fn switch(&mut self, _from: usize, _to: usize, _space: u32) {}
    /// 윈도우 함수 하나가 메모리와 EAX에 남긴 것
    fn api(&mut self, _id: u32, _outs: Vec<Out>, _ret: Origin) {}
}

#[derive(Clone, Copy, PartialEq, Debug)]
#[repr(u8)]
pub enum Kind {
    /// 결과의 모든 바이트가 재료의 모든 바이트에 기댄다.
    Mix,
    /// i번째 바이트가 i번째 바이트에만 기댄다(옮기기).
    Move,
    /// 자리별 연산(xor, and, or). i번째끼리만 섞인다.
    Bits,
}

pub struct Off;
impl Trace for Off {
    const ON: bool = false;
    #[inline(always)]
    fn insn(&mut self, _: u32, _: Kind) {}
    #[inline(always)]
    fn reg(&mut self, _: bool, _: u32, _: u32) {}
    #[inline(always)]
    fn mem(&mut self, _: bool, _: u32, _: u32) {}
}

/// 레지스터를 바이트 단위로 센 자리. 범용 0..128, 플래그 128, 임시 136..152, FPU와 MMX 152..216, XMM 216..472, XMM용 임시 472..504.
pub const LOC_FLAGS: u32 = 128;
pub const LOC_TMP: u32 = 136;
pub const LOC_FPU: u32 = 152;
pub const LOC_X: u32 = 216;
pub const LOCS: usize = 504;

/// 윈도우 함수가 놓인 주소. 여기로 뛰어들면 에뮬레이터가 대신 처리한다.
pub const API_BASE: u32 = 0x7a00_0000;
pub const API_END: u32 = 0x7a10_0000;
