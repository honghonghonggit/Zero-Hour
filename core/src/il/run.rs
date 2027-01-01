//! .NET 명령을 하나씩 돌린다. 값은 모두 가짜 PC의 메모리에 있다.
//!
//! 틀의 자리는 EBP, 쓰고 있는 스택의 끝은 ESP, 다음 명령의 번호는 ESI에 둔다. 그래서 스레드를 바꾸거나 되감을 때
//! x86 프로그램과 다르게 다룰 것이 없다.
use super::compile::{self, *};
use super::types::*;
use super::Clr;
use crate::cpu::{Cpu, Kind, Trace, EBP, ESI, ESP};
use crate::mem::{Fault, Mem};
use crate::win::{Event, Kernel, Origin, Out, Stop};
use std::rc::Rc;

/// 틀의 표시: 형의 준비(정적 생성자)로 불렀다
pub const CCTOR: u32 = 1;
/// 끝나면 부른 명령을 처음부터 다시 한다
pub const RETRY: u32 = 2;
/// 네이티브 코드가 부른 자리(메서드 번호는 0)
pub const BRIDGE: u32 = 4;
pub use super::icall::BOXED;

/// 명령이 평소대로 끝나지 못한 이유
pub enum Halt {
    Throw(u32),
    /// 예외를 만드는 함수(Zh.Rt의 메서드)를 부른다
    Raise(&'static str, Vec<u64>),
    Mem(Fault),
    Stop(Stop),
    /// 이 메서드를 부른다. 돌려주는 값은 지금 명령의 결과가 된다
    Call(Mid, Vec<u64>),
    /// 이 메서드를 부르고 나서 지금 명령을 다시 한다
    First(Mid, Vec<u64>),
    /// 지금 명령을 끝냈고 다음에 할 일도 이미 정했다
    Moved,
}
impl From<Fault> for Halt {
    fn from(f: Fault) -> Self {
        Halt::Mem(f)
    }
}
impl From<Stop> for Halt {
    fn from(s: Stop) -> Self {
        match s {
            Stop::Fault(f) => Halt::Mem(f),
            s => Halt::Stop(s),
        }
    }
}
/// 우리에게 없는 것을 쓰려 했다
impl From<String> for Halt {
    fn from(s: String) -> Self {
        Halt::Stop(Stop::Missing(s))
    }
}
pub type Go<T> = Result<T, Halt>;

pub struct Run<'a, T: Trace> {
    pub c: &'a mut Cpu,
    pub m: &'a mut Mem,
    pub k: &'a mut Kernel,
    pub t: &'a mut T,
    pub clr: Box<Clr>,
    pub n: u64,
    pub fp: u32,
    pub pc: usize,
    pub body: Rc<Body>,
    pub events: Vec<Event>,
    pub outs: Vec<Out>,
    /// 방금 만든 값의 출처
    pub born: Origin,
}

fn f(v: u64) -> f64 {
    f64::from_bits(v)
}
fn s(v: u32) -> f32 {
    f32::from_bits(v)
}

impl<T: Trace> Run<'_, T> {
    // ---- 메모리 ----

    #[inline(always)]
    pub fn ld(&mut self, a: u32, n: u32) -> Go<u64> {
        if T::ON {
            self.t.mem(false, a, n);
        }
        Ok(self.m.load(a, n)?)
    }
    #[inline(always)]
    pub fn st(&mut self, a: u32, v: u64, n: u32) -> Go<()> {
        if T::ON {
            self.t.mem(true, a, n);
        }
        Ok(self.m.store(a, v, n)?)
    }
    #[inline(always)]
    pub fn g4(&mut self, off: u32) -> Go<u32> {
        Ok(self.ld(self.fp.wrapping_add(off), 4)? as u32)
    }
    #[inline(always)]
    fn g8(&mut self, off: u32) -> Go<u64> {
        self.ld(self.fp.wrapping_add(off), 8)
    }
    #[inline(always)]
    fn s4(&mut self, off: u32, v: u32) -> Go<()> {
        self.st(self.fp.wrapping_add(off), v as u64, 4)
    }
    #[inline(always)]
    fn s8(&mut self, off: u32, v: u64) -> Go<()> {
        self.st(self.fp.wrapping_add(off), v, 8)
    }
    /// 주소가 든 칸
    #[inline(always)]
    fn at(&mut self, off: u32) -> Go<u32> {
        // 64비트에서도 가짜 PC의 메모리는 4GB라 아래 절반이면 된다.
        // 어디를 읽을지 고른 값은 내용이 아니므로 따로 적는다. 섞어 적으면 반복문의 번호까지 재료가 된다
        let a = self.fp.wrapping_add(off);
        if T::ON {
            self.t.place(a, 4);
        }
        Ok(self.m.load(a, 4)? as u32)
    }
    /// 둘째 재료: 칸이거나 명령에 적힌 수
    #[inline(always)]
    fn c4(&mut self, o: &Op) -> Go<u32> {
        if o.x & IMM != 0 { Ok(o.v as u32) } else { self.g4(o.c) }
    }
    #[inline(always)]
    fn c8(&mut self, o: &Op) -> Go<u64> {
        if o.x & IMM != 0 { Ok(o.v) } else { self.g8(o.c) }
    }
    /// 겹쳐도 되는 옮기기
    pub fn copy(&mut self, to: u32, from: u32, n: u32) -> Go<()> {
        if n == 0 || to == from {
            return Ok(());
        }
        if T::ON {
            // 기록 한 줄은 255바이트까지다. 덩어리마다 옮기기 한 번으로 적는다
            let mut parts: Vec<u32> = (0..n).step_by(128).collect();
            if to > from {
                parts.reverse();
            }
            for i in parts {
                let l = (n - i).min(128);
                self.t.insn(self.eip(), Kind::Move);
                self.t.mem(false, from + i, l);
                self.t.mem(true, to + i, l);
            }
            // 같은 명령이 뒤이어 적는 다른 값에 방금 옮긴 것이 딸려 가지 않게 줄을 바꾼다
            self.t.insn(self.eip(), Kind::Mix);
        }
        let b = self.m.read_bytes(from, n)?;
        self.m.write_bytes(to, &b)?;
        Ok(())
    }
    pub fn fill(&mut self, a: u32, v: u8, n: u32) -> Go<()> {
        if T::ON {
            for i in (0..n).step_by(128) {
                self.t.mem(true, a + i, (n - i).min(128));
            }
        }
        if v == 0 && n <= 128 && n % 8 == 0 && a % 8 == 0 {
            for i in (0..n).step_by(8) {
                self.m.store(a + i, 0, 8)?;
            }
            return Ok(());
        }
        self.m.write_bytes(a, &vec![v; n as usize])?;
        Ok(())
    }
    /// 스레드마다 따로인 정적 필드 i의 자리
    pub fn local_place(&mut self, i: u32, t: Tid, n: u32) -> Go<u32> {
        let p = self.locals()? + 8 * i;
        if n <= 8 {
            return Ok(p);
        }
        // 큰 묶음은 상자에 담아 둔다
        let mut b = self.m.load(p, 4)? as u32;
        if b == 0 {
            b = self.alloc(t, 8 + n)?;
            self.m.store(p, b as u64, 4)?;
        }
        Ok(b + 8)
    }
    pub fn eip(&self) -> u32 {
        self.body.code + self.body.ops.get(self.pc).map_or(0, |o| o.il)
    }
    /// 레지스터에 지금 자리를 적는다.
    pub fn sync(&mut self) {
        self.c.r[EBP] = self.fp as u64;
        self.c.r[ESI] = self.pc as u64;
        self.c.eip = self.eip();
    }
    pub fn sp(&self) -> u32 {
        self.c.r[ESP] as u32
    }

    // ---- 물건 ----

    /// 물건의 형. 비어 있으면 예외
    #[inline(always)]
    pub fn type_of(&mut self, o: u32) -> Go<Tid> {
        if o == 0 {
            return Err(Halt::Raise("Null", vec![]));
        }
        Ok(self.m.load(o, 4)? as Tid)
    }
    /// 배열의 i번째 칸의 주소
    #[inline(always)]
    fn item(&mut self, o: &Op) -> Go<u32> {
        let a = self.at(o.b)?;
        let i = if o.x & IMM != 0 { (o.v >> 32) as u32 } else { self.at(o.c)? };
        if a == 0 {
            return Err(Halt::Raise("Null", vec![]));
        }
        if i >= self.m.load(a + LEN, 4)? as u32 {
            return Err(Halt::Raise("Index", vec![]));
        }
        Ok(a.wrapping_add(ITEMS).wrapping_add(i.wrapping_mul(o.v as u32)))
    }
    /// 좁은 칸에서 읽은 값을 4바이트로 늘린다.
    #[inline(always)]
    fn widen(v: u64, r: Rep) -> u64 {
        match r {
            Rep::I1 => v as i8 as i32 as u32 as u64,
            Rep::I2 => v as i16 as i32 as u32 as u64,
            _ => v,
        }
    }
    /// 값을 물건으로 싼다. from은 값이 있는 주소
    pub fn boxed(&mut self, t: Tid, from: u32) -> Go<u32> {
        let ty = self.clr.w.types[t as usize].clone();
        if ty.rep == Rep::Obj {
            return Ok(self.ld(from, 4)? as u32);
        }
        if self.clr.w.nullable(t) {
            let (e, v) = (ty.args[0], ty.fields[1].off);
            return if self.ld(from, 1)? == 0 { Ok(0) } else { self.boxed(e, from + v) };
        }
        let n = self.clr.types().room(t)?.0;
        let o = self.alloc(t, 8 + n)?;
        if n <= 8 && n.is_power_of_two() {
            let v = self.ld(from, n)?;
            self.st(o + 8, v, n)?;
        } else {
            self.copy(o + 8, from, n)?;
        }
        Ok(o)
    }
    /// 싸인 값의 형이 t와 맞는가. 열거형과 그 바탕 정수는 서로 풀린다.
    fn unbox(&mut self, o: u32, t: Tid) -> Go<u32> {
        let have = self.type_of(o)?;
        if have != t {
            let w = &self.clr.w;
            let base = |t: Tid| if let Shape::Enum(b) = w.t(t).shape { b } else { t };
            if base(have) != base(t) {
                return Err(Halt::Raise("Cast", vec![have as u64, t as u64]));
            }
        }
        Ok(o + 8)
    }
    pub fn is(&mut self, have: Tid, want: Tid) -> bool {
        if have == want {
            return true;
        }
        let want = if self.clr.w.nullable(want) { self.clr.w.t(want).args[0] } else { want };
        self.clr.w.fast(have, want).unwrap_or_else(|| self.clr.types().casts_to(have, want))
    }

    // ---- 돌리기 ----

    /// lim까지, 또는 네이티브 코드로 나갈 때까지 돌린다.
    pub fn go(&mut self, lim: u64) -> Result<(), Stop> {
        while self.n < lim && self.c.il == 1 {
            if T::ON {
                self.t.tick(self.n);
            }
            let o = self.body.ops[self.pc];
            match self.step(&o) {
                Ok(()) => self.pc += 1,
                Err(Halt::Moved) => {}
                Err(h) => self.halt(h)?,
            }
            self.n += 1;
            if self.k.resched {
                break;
            }
        }
        Ok(())
    }
    pub fn halt(&mut self, h: Halt) -> Result<(), Stop> {
        let mut h = h;
        // 예외를 만들다 또 다른 일이 생길 수 있어 가라앉을 때까지 되풀이한다
        for _ in 0..8 {
            let r = match h {
                Halt::Moved => return Ok(()),
                Halt::Stop(Stop::Missing(s)) => {
                    let id = s.clone();
                    if !self.clr.lacked.contains(&id) {
                        Rc::make_mut(&mut self.clr.lacked).insert(id);
                        let (n, ms, proc) = (self.n, self.k.ms(self.n), self.k.proc as u32);
                        self.events.push(Event { n, ms, kind: "못함", proc, path: s.clone(), detail: ".NET 예외로 알림".into(), from: self.eip(), buf: 0, len: 0, off: 0, file: 0 });
                    }
                    self.text(&s).and_then(|o| self.raise("Missing", &[o as u64]))
                }
                Halt::Stop(s) => return Err(s),
                Halt::Mem(f) if f.addr < 0x10000 => self.raise("Null", &[]),
                Halt::Mem(f) => self.raise("Access", &[f.addr as u64]),
                Halt::Raise(name, v) => self.raise(name, &v),
                Halt::Throw(o) => self.throw(o, true),
                Halt::Call(m, v) => self.push(m, &v, 0),
                Halt::First(m, v) => self.push(m, &v, RETRY),
            };
            match r {
                Ok(()) => return Ok(()),
                Err(e) => h = e,
            }
        }
        Err(Stop::Crash("예외를 알리다가 예외가 되풀이됐어요".into()))
    }

    #[inline(always)]
    fn step(&mut self, o: &Op) -> Go<()> {
        if T::ON {
            let kind = match o.k {
                K::And4 | K::Or4 | K::Xor4 | K::And8 | K::Or8 | K::Xor8 => Kind::Bits,
                // 부호를 늘리거나 소수로 바꾸면 한 바이트가 여러 바이트에 번진다
                K::Get | K::LdElem if matches!(rep(o.x & 0xff), Rep::I1 | Rep::I2) => Kind::Mix,
                K::Conv if !plain(o.x) => Kind::Mix,
                K::Mov4 | K::Mov8 | K::Ld4 | K::Ld8 | K::LdU1 | K::LdU2 | K::St1 | K::St2 | K::St4 | K::St8 | K::Get | K::Put | K::LdElem | K::StElem | K::StrCh | K::Conv | K::Ret => Kind::Move,
                _ => Kind::Mix,
            };
            self.t.insn(self.body.code + o.il, kind);
        }
        macro_rules! op4 {
            ($f:expr) => {{
                let (a, b) = (self.g4(o.b)?, self.c4(o)?);
                self.s4(o.a, $f(a, b))
            }};
        }
        macro_rules! op8 {
            ($f:expr) => {{
                let (a, b) = (self.g8(o.b)?, self.c8(o)?);
                self.s8(o.a, $f(a, b))
            }};
        }
        macro_rules! opf {
            ($f:expr) => {{
                let (a, b) = (f(self.g8(o.b)?), f(self.g8(o.c)?));
                self.s8(o.a, f64::to_bits($f(a, b)))
            }};
        }
        macro_rules! ops {
            ($f:expr) => {{
                let (a, b) = (s(self.g4(o.b)?), s(self.g4(o.c)?));
                self.s4(o.a, f32::to_bits($f(a, b)))
            }};
        }
        match o.k {
            K::Mov4 => {
                let v = self.g4(o.b)?;
                self.s4(o.a, v)
            }
            K::Mov8 => {
                let v = self.g8(o.b)?;
                self.s8(o.a, v)
            }
            K::MovN => self.copy(self.fp + o.a, self.fp + o.b, o.v as u32),
            K::Set4 => self.s4(o.a, o.v as u32),
            K::Set8 => self.s8(o.a, o.v),
            K::Zero => self.fill(self.fp + o.a, 0, o.v as u32),
            K::Lea => {
                let v = self.fp + o.b;
                if self.clr.w.ptr == 8 { self.s8(o.a, v as u64) } else { self.s4(o.a, v) }
            }
            K::Add4 => op4!(u32::wrapping_add),
            K::Sub4 => op4!(u32::wrapping_sub),
            K::Mul4 => op4!(u32::wrapping_mul),
            K::And4 => op4!(|a, b| a & b),
            K::Or4 => op4!(|a, b| a | b),
            K::Xor4 => op4!(|a, b| a ^ b),
            K::Shl4 => op4!(|a: u32, b: u32| a << (b & 31)),
            K::Shr4 => op4!(|a: u32, b: u32| (a as i32 >> (b & 31)) as u32),
            K::Ushr4 => op4!(|a: u32, b: u32| a >> (b & 31)),
            K::Div4 => {
                let (a, b) = (self.g4(o.b)?, self.c4(o)?);
                if b == 0 {
                    return Err(Halt::Raise("Divide", vec![]));
                }
                if o.x & 1 == 0 && a == 1 << 31 && b == u32::MAX {
                    return Err(Halt::Raise("Overflow", vec![]));
                }
                self.s4(o.a, match o.x & 3 {
                    0 => (a as i32 / b as i32) as u32,
                    1 => a / b,
                    2 => (a as i32 % b as i32) as u32,
                    _ => a % b,
                })
            }
            K::Add8 => op8!(u64::wrapping_add),
            K::Sub8 => op8!(u64::wrapping_sub),
            K::Mul8 => op8!(u64::wrapping_mul),
            K::And8 => op8!(|a, b| a & b),
            K::Or8 => op8!(|a, b| a | b),
            K::Xor8 => op8!(|a, b| a ^ b),
            K::Shl8 | K::Shr8 | K::Ushr8 => {
                let (a, b) = (self.g8(o.b)?, self.c4(o)? & 63);
                self.s8(o.a, match o.k {
                    K::Shl8 => a << b,
                    K::Shr8 => (a as i64 >> b) as u64,
                    _ => a >> b,
                })
            }
            K::Div8 => {
                let (a, b) = (self.g8(o.b)?, self.c8(o)?);
                if b == 0 {
                    return Err(Halt::Raise("Divide", vec![]));
                }
                if o.x & 1 == 0 && a == 1 << 63 && b == u64::MAX {
                    return Err(Halt::Raise("Overflow", vec![]));
                }
                self.s8(o.a, match o.x & 3 {
                    0 => (a as i64 / b as i64) as u64,
                    1 => a / b,
                    2 => (a as i64 % b as i64) as u64,
                    _ => a % b,
                })
            }
            K::Ovf => {
                let long = o.x & 8 != 0;
                let (a, b) = if long { (self.g8(o.b)?, self.g8(o.c)?) } else { (self.g4(o.b)? as u64, self.g4(o.c)? as u64) };
                let v = match (o.x & 7, long) {
                    (0, false) => (a as i32).checked_add(b as i32).map(|v| v as u32 as u64),
                    (1, false) => (a as u32).checked_add(b as u32).map(|v| v as u64),
                    (2, false) => (a as i32).checked_mul(b as i32).map(|v| v as u32 as u64),
                    (3, false) => (a as u32).checked_mul(b as u32).map(|v| v as u64),
                    (4, false) => (a as i32).checked_sub(b as i32).map(|v| v as u32 as u64),
                    (_, false) => (a as u32).checked_sub(b as u32).map(|v| v as u64),
                    (0, _) => (a as i64).checked_add(b as i64).map(|v| v as u64),
                    (1, _) => a.checked_add(b),
                    (2, _) => (a as i64).checked_mul(b as i64).map(|v| v as u64),
                    (3, _) => a.checked_mul(b),
                    (4, _) => (a as i64).checked_sub(b as i64).map(|v| v as u64),
                    _ => a.checked_sub(b),
                };
                let v = v.ok_or(Halt::Raise("Overflow", vec![]))?;
                if long { self.s8(o.a, v) } else { self.s4(o.a, v as u32) }
            }
            K::AddF => opf!(|a, b| a + b),
            K::SubF => opf!(|a, b| a - b),
            K::MulF => opf!(|a, b| a * b),
            K::DivF => opf!(|a, b| a / b),
            K::RemF => opf!(|a: f64, b: f64| a % b),
            K::AddS => ops!(|a, b| a + b),
            K::SubS => ops!(|a, b| a - b),
            K::MulS => ops!(|a, b| a * b),
            K::DivS => ops!(|a, b| a / b),
            K::RemS => ops!(|a: f32, b: f32| a % b),
            K::Un => match o.x {
                1 | 5 => {
                    let v = self.g8(o.b)?;
                    self.s8(o.a, if o.x == 1 { v.wrapping_neg() } else { !v })
                }
                2 => {
                    let v = self.g8(o.b)?;
                    self.s8(o.a, v ^ 1 << 63)
                }
                3 => {
                    let v = self.g4(o.b)?;
                    self.s4(o.a, v ^ 1 << 31)
                }
                x => {
                    let v = self.g4(o.b)?;
                    self.s4(o.a, if x == 0 { v.wrapping_neg() } else { !v })
                }
            },
            K::Cmp4 | K::Br4 => {
                let (a, b) = (self.g4(o.b)?, self.c4(o)?);
                self.decide(o, cmp(o.x, a as i32 as i64, b as i32 as i64, a as u64, b as u64))
            }
            K::Cmp8 | K::Br8 => {
                let (a, b) = (self.g8(o.b)?, self.c8(o)?);
                self.decide(o, cmp(o.x, a as i64, b as i64, a, b))
            }
            K::CmpF | K::BrF => {
                let (a, b) = (f(self.g8(o.b)?), f(self.g8(o.c)?));
                self.decide(o, cmpf(o.x, a, b))
            }
            K::CmpS | K::BrS => {
                let (a, b) = (s(self.g4(o.b)?), s(self.g4(o.c)?));
                self.decide(o, cmpf(o.x, a as f64, b as f64))
            }
            K::Jmp => {
                self.pc = o.a as usize;
                Err(Halt::Moved)
            }
            K::Switch => {
                let v = self.g4(o.b)? as usize;
                if let Some(t) = self.body.tables[o.v as usize].get(v) {
                    self.pc = *t as usize;
                    return Err(Halt::Moved);
                }
                Ok(())
            }
            K::Conv | K::ConvOvf => {
                let (from, to) = reps(o.x);
                if T::ON && matches!(to, Rep::I1 | Rep::U1 | Rep::I2 | Rep::U2) && !matches!(from, Rep::R4 | Rep::R8) {
                    // 잘라 내고 남는 바이트만 재료다
                    self.t.mem(false, self.fp + o.b, self.clr.w.rep_size(to));
                    let v = if matches!(from, Rep::I8 | Rep::U8) { self.m.load(self.fp + o.b, 8)? } else { self.m.load(self.fp + o.b, 4)? };
                    let v = if o.k == K::Conv { convert(from, to, v) } else { checked(from, to, v).ok_or(Halt::Raise("Overflow", vec![]))? };
                    return self.s4(o.a, v as u32);
                }
                let v = if matches!(from, Rep::I8 | Rep::U8 | Rep::R8) { self.g8(o.b)? } else { self.g4(o.b)? as u64 };
                let v = if o.k == K::Conv { convert(from, to, v) } else { checked(from, to, v).ok_or(Halt::Raise("Overflow", vec![]))? };
                if matches!(to, Rep::I8 | Rep::U8 | Rep::R8) { self.s8(o.a, v) } else { self.s4(o.a, v as u32) }
            }
            K::LdI1 => {
                let p = self.at(o.b)?;
                let v = self.ld(p.wrapping_add(o.c), 1)?;
                self.s4(o.a, v as i8 as i32 as u32)
            }
            K::LdU1 => {
                let p = self.at(o.b)?;
                let v = self.ld(p.wrapping_add(o.c), 1)?;
                self.s4(o.a, v as u32)
            }
            K::LdI2 => {
                let p = self.at(o.b)?;
                let v = self.ld(p.wrapping_add(o.c), 2)?;
                self.s4(o.a, v as i16 as i32 as u32)
            }
            K::LdU2 => {
                let p = self.at(o.b)?;
                let v = self.ld(p.wrapping_add(o.c), 2)?;
                self.s4(o.a, v as u32)
            }
            K::Ld4 => {
                let p = self.at(o.b)?;
                let v = self.ld(p.wrapping_add(o.c), 4)?;
                self.s4(o.a, v as u32)
            }
            K::Ld8 => {
                let p = self.at(o.b)?;
                let v = self.ld(p.wrapping_add(o.c), 8)?;
                self.s8(o.a, v)
            }
            K::LdN => {
                let p = self.at(o.b)?;
                self.copy(self.fp + o.a, p.wrapping_add(o.c), o.v as u32)
            }
            K::St1 | K::St2 | K::St4 => {
                let p = self.at(o.b)?;
                let v = self.c4(o)?;
                self.st(p.wrapping_add(o.a), v as u64, match o.k {
                    K::St1 => 1,
                    K::St2 => 2,
                    _ => 4,
                })
            }
            K::St8 => {
                let p = self.at(o.b)?;
                let v = self.c8(o)?;
                self.st(p.wrapping_add(o.a), v, 8)
            }
            K::StN => {
                let p = self.at(o.b)?;
                self.copy(p.wrapping_add(o.a), self.fp + o.c, o.v as u32)
            }
            K::Get => {
                let (r, a) = (rep(o.x), o.v as u32);
                match r {
                    Rep::Vt => self.copy(self.fp + o.a, a, o.b),
                    _ => {
                        let v = Self::widen(self.ld(a, o.b)?, r);
                        if o.b == 8 { self.s8(o.a, v) } else { self.s4(o.a, v as u32) }
                    }
                }
            }
            K::Put => match rep(o.x) {
                Rep::Vt => self.copy(o.v as u32, self.fp + o.b, o.a),
                _ => {
                    let v = if o.a == 8 { self.g8(o.b)? } else { self.g4(o.b)? as u64 };
                    self.st(o.v as u32, v, o.a)
                }
            },
            K::LdElem => {
                let a = self.item(o)?;
                let n = o.v as u32;
                let v = Self::widen(self.ld(a, n)?, rep(o.x & 0xff));
                if n == 8 { self.s8(o.a, v) } else { self.s4(o.a, v as u32) }
            }
            K::LdElemN => {
                let a = self.item(o)?;
                self.copy(self.fp + o.a, a, o.v as u32)
            }
            K::LdElemA => {
                let a = self.item(o)?;
                if self.clr.w.ptr == 8 { self.s8(o.a, a as u64) } else { self.s4(o.a, a) }
            }
            K::StElem | K::StElemN | K::StElemRef => {
                // 이 명령만 배열이 a, 순서가 b, 값이 c에 있다
                let i = Op { a: 0, b: o.a, c: o.b, ..*o };
                let a = self.item(&i)?;
                let n = o.v as u32;
                match o.k {
                    K::StElem => {
                        let v = if n == 8 { self.g8(o.c)? } else { self.g4(o.c)? as u64 };
                        self.st(a, v, n)
                    }
                    K::StElemN => self.copy(a, self.fp + o.c, n),
                    _ => {
                        let v = self.g4(o.c)?;
                        if v != 0 {
                            let arr = self.m.load(self.fp + o.a, 4)? as u32;
                            let (t, have) = (self.type_of(arr)?, self.type_of(v)?);
                            if let Shape::Sz(e) = self.clr.w.t(t).shape {
                                if e != have && e != self.clr.w.known.object && !self.is(have, e) {
                                    return Err(Halt::Raise("Store", vec![]));
                                }
                            }
                        }
                        self.st(a, v as u64, 4)
                    }
                }
            }
            K::LdLen => {
                let a = self.at(o.b)?;
                if a == 0 {
                    return Err(Halt::Raise("Null", vec![]));
                }
                let v = self.ld(a + LEN, 4)?;
                self.s4(o.a, v as u32)
            }
            K::StrCh => {
                let (a, i) = (self.at(o.b)?, self.at(o.c)?);
                if a == 0 {
                    return Err(Halt::Raise("Null", vec![]));
                }
                if i >= self.m.load(a + LEN, 4)? as u32 {
                    return Err(Halt::Raise("Index", vec![]));
                }
                let v = self.ld(a + CHARS + 2 * i, 2)?;
                self.s4(o.a, v as u32)
            }
            K::New => {
                self.sweep_if_due()?;
                let t = o.v as Tid;
                let ty = self.clr.w.t(t);
                if ty.flags & 0x80 != 0 {
                    return Err(Halt::Raise("Abstract", vec![t as u64]));
                }
                let n = 8 + ty.size;
                let end = ty.finalizer.is_some();
                let v = self.alloc(t, n)?;
                if end {
                    Rc::make_mut(&mut self.clr.finals).push(v);
                }
                self.s4(o.a, v)
            }
            K::NewArr => {
                let n = self.g4(o.b)?;
                if n as i32 > 1 << 14 {
                    self.clr.heap.since += n as u64;
                }
                self.sweep_if_due()?;
                let v = self.new_array(o.v as Tid, n)?;
                self.s4(o.a, v)
            }
            K::NewMd => {
                self.sweep_if_due()?;
                let v = self.args(o.c)?;
                let a = self.new_md(o.v as Tid, &v)?;
                self.s4(o.a, a)
            }
            K::MdAddr => {
                let a = self.g4(o.b)?;
                let v = self.args(o.c)?;
                let t = self.type_of(a)?;
                let rank = if let Shape::Md(_, r) = self.clr.w.t(t).shape { r } else { 1 };
                let mut at = 0u32;
                for (i, x) in v.iter().enumerate() {
                    let (len, low) = (self.m.load(a + ITEMS + 8 * i as u32, 4)? as u32, self.m.load(a + ITEMS + 4 + 8 * i as u32, 4)? as u32);
                    let x = (*x as u32).wrapping_sub(low);
                    if x >= len {
                        return Err(Halt::Raise("Index", vec![]));
                    }
                    at = at.wrapping_mul(len).wrapping_add(x);
                }
                let p = a + ITEMS + 8 * rank + at.wrapping_mul(o.v as u32);
                if self.clr.w.ptr == 8 { self.s8(o.a, p as u64) } else { self.s4(o.a, p) }
            }
            K::Box => {
                self.sweep_if_due()?;
                let p = if o.x == 1 { self.at(o.b)? } else { self.fp + o.b };
                let v = self.boxed(o.v as Tid, p)?;
                self.s4(o.a, v)
            }
            K::Unbox => {
                let b = self.g4(o.b)?;
                let v = self.unbox(b, o.v as Tid)?;
                if self.clr.w.ptr == 8 { self.s8(o.a, v as u64) } else { self.s4(o.a, v) }
            }
            K::UnboxAny => {
                let t = o.v as Tid;
                let b = self.at(o.b)?;
                let ty = self.clr.w.types[t as usize].clone();
                let to = self.fp + o.a;
                if self.clr.w.nullable(t) {
                    let e = ty.args[0];
                    self.fill(to, 0, compile::round(ty.size))?;
                    if b != 0 {
                        let p = self.unbox(b, e)?;
                        self.st(to, 1, 1)?;
                        let n = self.clr.types().room(e)?.0;
                        self.copy(to + ty.fields[1].off, p, n)?;
                    }
                    return Ok(());
                }
                let p = self.unbox(b, t)?;
                if ty.rep == Rep::Vt {
                    return self.copy(to, p, ty.size);
                }
                let n = self.clr.w.rep_size(ty.rep);
                let v = Self::widen(self.ld(p, n)?, ty.rep);
                if n == 8 { self.s8(o.a, v) } else { self.s4(o.a, v as u32) }
            }
            K::IsInst | K::Cast => {
                let v = self.g4(o.b)?;
                if v != 0 {
                    let have = self.type_of(v)?;
                    if !self.is(have, o.v as Tid) {
                        if o.k == K::Cast {
                            return Err(Halt::Raise("Cast", vec![have as u64, o.v & 0xffff_ffff]));
                        }
                        return self.s4(o.a, 0);
                    }
                }
                self.s4(o.a, v)
            }
            K::Str => {
                let v = self.literal((o.v >> 32) as u32, o.v as u32)?;
                self.s4(o.a, v)
            }
            K::LdVirtFtn => {
                let p = self.g4(o.b)?;
                let t = self.type_of(p)?;
                let m = self.clr.types().target(t, o.v as Mid)?;
                if self.clr.w.ptr == 8 { self.s8(o.a, m as u64) } else { self.s4(o.a, m) }
            }
            K::NewDel => {
                self.sweep_if_due()?;
                let (this, m) = (self.g4(o.b)?, self.g4(o.c)?);
                let v = self.new_delegate(o.v as Tid, this, m)?;
                self.s4(o.a, v)
            }
            K::Call => self.call(o.v as Mid, o.c, 0, None),
            K::CallV => {
                let c = self.body.calls[o.c as usize].args[0];
                let at = match c.from {
                    Src::Slot(at) => at,
                    Src::Imm(_) => return Err(Halt::Raise("Null", vec![])), // 물건 자리에 놓이는 상수는 null뿐이다
                    Src::Addr(_) => return Err("가상 메서드의 this가 칸이 아님".to_string().into()),
                };
                let this = self.g4(at)?;
                let t = self.type_of(this)?;
                let m = o.v as Mid;
                let real = match self.clr.w.known_target(t, m) {
                    Some(r) => r,
                    None => self.clr.types().target(t, m)?,
                };
                // 싸인 값의 메서드는 값이 있는 주소를 받는다
                let inside = self.clr.w.t(self.clr.w.m(real).ty).rep != Rep::Obj;
                self.call(real, o.c, 0, inside.then_some(this + 8))
            }
            K::CallI => {
                let m = self.g4(o.b)?;
                self.call(m, o.c, 0, None)
            }
            K::Icall => self.icall(o),
            K::Ret => self.ret(o),
            K::Init => self.init(o.v as Tid),
            K::Throw => {
                let v = self.g4(o.b)?;
                if v == 0 {
                    return Err(Halt::Raise("Null", vec![]));
                }
                Err(Halt::Throw(v))
            }
            K::Rethrow => {
                let r = self.body.regions[o.x as usize].rec;
                let v = self.g4(r)?;
                self.throw(v, false)?;
                Err(Halt::Moved)
            }
            K::Leave => self.leave(o.v as usize),
            K::EndFinally => self.end_finally(o.x as usize),
            K::EndFilter => self.end_filter(o),
            K::InitObj => {
                let p = self.at(o.b)?;
                self.fill(p, 0, o.v as u32)
            }
            K::LocAlloc => {
                let n = self.g4(o.b)?.next_multiple_of(16);
                let sp = self.sp().wrapping_sub(n);
                if sp < self.floor() || n > 0x10_0000 {
                    return self.overflow();
                }
                self.c.r[ESP] = sp as u64;
                self.fill(sp, 0, n)?;
                if self.clr.w.ptr == 8 { self.s8(o.a, sp as u64) } else { self.s4(o.a, sp) }
            }
            K::CpBlk => {
                let (a, b, n) = (self.at(o.a)?, self.at(o.b)?, self.g4(o.c)?);
                self.copy(a, b, n)
            }
            K::InitBlk => {
                let (a, b, n) = (self.at(o.a)?, self.g4(o.b)?, self.g4(o.c)?);
                self.fill(a, b as u8, n)
            }
            K::Many => self.many(o),
            K::Later => self.later(o),
            K::Local => {
                let p = self.local_place(o.v as u32, (o.v >> 32) as u32, o.c)?;
                if self.clr.w.ptr == 8 { self.s8(o.a, p as u64) } else { self.s4(o.a, p) }
            }
            K::ChkFinite => {
                let v = if o.x == 1 { s(self.g4(o.b)?) as f64 } else { f(self.g8(o.b)?) };
                if v.is_finite() { Ok(()) } else { Err(Halt::Raise("Finite", vec![])) }
            }
            K::Fail => Err(self.body.fails.get(o.v as usize).cloned().unwrap_or_else(|| "메서드의 끝을 넘어감".into()).into()),
        }
    }
    #[inline(always)]
    fn decide(&mut self, o: &Op, v: bool) -> Go<()> {
        if matches!(o.k, K::Cmp4 | K::Cmp8 | K::CmpF | K::CmpS) {
            return self.s4(o.a, v as u32);
        }
        if v {
            self.pc = o.a as usize;
            return Err(Halt::Moved);
        }
        Ok(())
    }
    /// 부르는 정보에 적힌 재료들의 값(8바이트까지)
    pub fn args(&mut self, i: u32) -> Go<Vec<u64>> {
        let b = self.body.clone();
        b.calls[i as usize].args.iter().map(|a| match a.from {
            Src::Imm(v) => Ok(v),
            Src::Addr(x) => Ok((self.fp + x) as u64),
            Src::Slot(x) => if a.size > 4 { self.g8(x) } else { Ok(self.g4(x)? as u64) },
        }).collect()
    }
}

fn rep(x: u16) -> Rep {
    const ALL: [Rep; 16] = [Rep::Void, Rep::I1, Rep::U1, Rep::I2, Rep::U2, Rep::I4, Rep::U4, Rep::I8, Rep::U8, Rep::R4, Rep::R8, Rep::Obj, Rep::Nat, Rep::UNat, Rep::Ptr, Rep::Vt];
    ALL[x as usize & 15]
}
/// 바이트가 제자리에 그대로 남는 바꾸기인가
fn plain(x: u16) -> bool {
    let (a, b) = reps(x);
    !matches!(a, Rep::R4 | Rep::R8) && (matches!(b, Rep::U1 | Rep::U2 | Rep::I4 | Rep::U4) || matches!(b, Rep::I8 | Rep::U8) && matches!(a, Rep::I8 | Rep::U8 | Rep::U4))
}
fn reps(x: u16) -> (Rep, Rep) {
    (rep(x >> 8), rep(x & 0xff))
}
#[inline(always)]
fn cmp(how: u16, a: i64, b: i64, ua: u64, ub: u64) -> bool {
    match how & 15 {
        EQ => ua == ub,
        NE => ua != ub,
        LT => a < b,
        LE => a <= b,
        GT => a > b,
        GE => a >= b,
        LTU => ua < ub,
        LEU => ua <= ub,
        GTU => ua > ub,
        _ => ua >= ub,
    }
}
fn cmpf(how: u16, a: f64, b: f64) -> bool {
    let odd = a.is_nan() || b.is_nan();
    match how & 15 {
        EQ => a == b,
        NE => a != b,
        LT => a < b,
        LE => a <= b,
        GT => a > b,
        GE => a >= b,
        LTU => odd || a < b,
        LEU => odd || a <= b,
        GTU => odd || a > b,
        _ => odd || a >= b,
    }
}

/// 수의 모양을 바꾼다. 실수가 정수에 담기지 않으면 x86처럼 맨 위 비트만 켜진 수가 된다.
pub fn convert(from: Rep, to: Rep, v: u64) -> u64 {
    let real = match from {
        Rep::R8 => Some(f(v)),
        Rep::R4 => Some(s(v as u32) as f64),
        _ => None,
    };
    if let Some(d) = real {
        let small = || if d > -2147483649.0 && d < 2147483648.0 { d as i32 as u32 } else { 1 << 31 };
        let big = || if (-9223372036854775808.0..9223372036854775808.0).contains(&d) { d as i64 as u64 } else { 1 << 63 };
        return match to {
            Rep::R8 => d.to_bits(),
            Rep::R4 => if from == Rep::R4 { v } else { (d as f32).to_bits() as u64 },
            Rep::I8 => big(),
            Rep::U8 => if d >= 9223372036854775808.0 { ((d - 9223372036854775808.0) as i64 as u64) ^ 1 << 63 } else { big() },
            Rep::U4 => big() as u32 as u64,
            _ => convert(Rep::I4, to, small() as u64),
        };
    }
    let wide = match from {
        Rep::I8 | Rep::U8 => v,
        Rep::U4 => v as u32 as u64,
        _ => v as u32 as i32 as i64 as u64,
    };
    match to {
        Rep::I1 => v as i8 as i32 as u32 as u64,
        Rep::U1 => v as u8 as u64,
        Rep::I2 => v as i16 as i32 as u32 as u64,
        Rep::U2 => v as u16 as u64,
        Rep::I4 | Rep::U4 | Rep::Obj => v as u32 as u64,
        Rep::R8 => (if from == Rep::U8 { wide as f64 } else { wide as i64 as f64 }).to_bits(),
        Rep::R4 => (if from == Rep::U8 { wide as f32 } else { wide as i64 as f32 }).to_bits() as u64,
        _ => wide,
    }
}
/// 넘치면 None
fn checked(from: Rep, to: Rep, v: u64) -> Option<u64> {
    let (lo, hi): (i128, i128) = match to {
        Rep::I1 => (-128, 127),
        Rep::U1 => (0, 255),
        Rep::I2 => (-32768, 32767),
        Rep::U2 => (0, 65535),
        Rep::I4 => (i32::MIN as i128, i32::MAX as i128),
        Rep::U4 => (0, u32::MAX as i128),
        Rep::I8 => (i64::MIN as i128, i64::MAX as i128),
        _ => (0, u64::MAX as i128),
    };
    let x = match from {
        Rep::R8 | Rep::R4 => {
            let d = if from == Rep::R4 { s(v as u32) as f64 } else { f(v) };
            if !d.is_finite() || d.abs() > 1e30 {
                return None;
            }
            d as i128
        }
        Rep::I8 => v as i64 as i128,
        Rep::U8 => v as i128,
        Rep::U4 => v as u32 as i128,
        _ => v as u32 as i32 as i128,
    };
    (lo..=hi).contains(&x).then_some(if matches!(to, Rep::I8 | Rep::U8) { x as u64 } else { x as u32 as u64 })
}
