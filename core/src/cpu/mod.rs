//! 32비트 x86 CPU. 해독(decode) → 실행(exec)으로 나누고, 해독 결과는 주소별로 담아 둔다.
pub mod decode;
pub mod disasm;
pub mod exec;
pub mod f80;
pub mod fpu;
pub mod sse;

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
pub const OF: u32 = 2048;
pub const ARITH: u32 = CF | PF | AF | ZF | SF | OF;

#[derive(Clone, Debug, PartialEq)]
pub struct Cpu {
    pub r: [u32; 8],
    pub eip: u32,
    pub fl: u32,
    pub fs: u32,
    pub fpu: fpu::Fpu,
    /// XMM 레지스터
    pub x: [[u8; 16]; 8],
    pub mm: [u64; 8],
    pub mxcsr: u32,
}

impl Cpu {
    pub fn new() -> Self {
        Cpu { r: [0; 8], eip: 0, fl: 0x202, fs: 0, fpu: fpu::Fpu::new(), x: [[0; 16]; 8], mm: [0; 8], mxcsr: 0x1f80 }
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
    pub fn get(&mut self, eip: u32, mem: &mut Mem) -> Result<&Insn, Trap> {
        let k = eip as usize & (CN - 1);
        if self.v[k].eip != eip || self.v[k].op == Op::Empty {
            let i = decode::decode(mem, eip)?;
            mem.mark_code(eip);
            mem.mark_code(eip.wrapping_add(i.len as u32 - 1));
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

/// 레지스터를 바이트 단위로 센 자리. 범용 0..32, 플래그 32, FPU와 MMX 40..104, XMM 104..232, XMM용 임시 232..264.
pub const LOC_FLAGS: u32 = 32;
pub const LOC_FPU: u32 = 40;
pub const LOC_X: u32 = 104;
pub const LOCS: usize = 264;

/// 윈도우 함수가 놓인 주소. 여기로 뛰어들면 에뮬레이터가 대신 처리한다.
pub const API_BASE: u32 = 0x7a00_0000;
pub const API_END: u32 = 0x7a10_0000;
