//! 해독한 명령을 실행한다. L이 참이면 64비트 프로그램이다.
use super::decode::{Arg, Insn, Op, HIGH, NOREG};
use super::*;

#[inline(always)]
fn mask(size: u32) -> u64 {
    u64::MAX >> (64 - 8 * size)
}
#[inline(always)]
/// 부호를 살려 64비트로 넓힌다.
fn sx(v: u64, size: u32) -> u64 {
    let k = 64 - 8 * size;
    ((v << k) as i64 >> k) as u64
}
/// 레지스터 번호를 바이트 자리로 바꾼다. AH는 1, CH는 9 …
#[inline(always)]
pub fn loc(r: u8) -> u32 {
    if r >= HIGH { (r - HIGH) as u32 * 8 + 1 } else { r as u32 * 8 }
}

pub struct Run<'a, T: Trace, const L: bool> {
    pub c: &'a mut Cpu,
    pub m: &'a mut Mem,
    pub t: &'a mut T,
}

impl<T: Trace, const L: bool> Run<'_, T, L> {
    /// 레지스터로 주고받는 온전한 한 칸의 크기
    pub const CELL: u32 = if L { 8 } else { 4 };
    /// 32비트 프로그램의 주소와 레지스터는 32비트에서 한 바퀴 돈다.
    #[inline(always)]
    fn wrap(v: u64) -> u64 {
        if L { v } else { v & 0xffff_ffff }
    }
    /// 문자열 명령처럼 레지스터를 한 걸음 옮긴다.
    #[inline(always)]
    fn slide(&mut self, r: usize, d: u64) {
        self.c.r[r] = Self::wrap(self.c.r[r].wrapping_add(d));
    }
    #[inline(always)]
    pub fn get(&self, r: u8, size: u32) -> u64 {
        let v = self.c.r[r as usize & 15];
        match size {
            4 => v & 0xffff_ffff,
            1 if r >= HIGH => v >> 8 & 255, // 번호의 아래 네 비트가 곧 AX, CX, DX, BX다
            1 => v & 255,
            2 => v & 0xffff,
            _ => v,
        }
    }
    #[inline(always)]
    pub fn set(&mut self, r: u8, v: u64, size: u32) {
        let x = &mut self.c.r[r as usize & 15];
        *x = match size {
            4 => v & 0xffff_ffff, // 64비트에서도 32비트 계산은 위쪽을 0으로 지운다
            2 => *x & !0xffff | v & 0xffff,
            1 if r >= HIGH => *x & !0xff00 | (v & 255) << 8,
            1 => *x & !255 | v & 255,
            _ => v,
        }
    }
    #[inline(always)]
    pub fn ea(&self, i: &Insn) -> u32 {
        if !L {
            let mut a = i.disp;
            if i.base != NOREG {
                a = a.wrapping_add(self.c.r[i.base as usize & 7] as u32);
            }
            if i.index != NOREG {
                a = a.wrapping_add((self.c.r[i.index as usize & 7] as u32) << i.scale);
            }
            if i.fs {
                a = a.wrapping_add(self.c.fs);
            }
            return a;
        }
        self.c.near(self.place(i).wrapping_add(if i.fs { self.c.fs as u64 } else { 0 }))
    }
    /// 64비트로 계산한 주소. lea는 이것을 그대로 가져간다.
    #[inline(always)]
    fn place(&self, i: &Insn) -> u64 {
        if i.rip {
            return self.c.full(i.disp);
        }
        let mut a = i.disp as i32 as i64 as u64;
        if i.base != NOREG {
            a = a.wrapping_add(self.c.r[i.base as usize & 15]);
        }
        if i.index != NOREG {
            a = a.wrapping_add(self.c.r[i.index as usize & 15] << i.scale);
        }
        if i.half { a & 0xffff_ffff } else { Self::wrap(a) }
    }
    #[inline(always)]
    fn rr(&mut self, r: u8, size: u32) -> u64 {
        if T::ON {
            self.t.reg(false, loc(r), size);
        }
        self.get(r, size)
    }
    #[inline(always)]
    fn wr(&mut self, r: u8, v: u64, size: u32) {
        if T::ON {
            self.t.reg(true, loc(r), if L && size == 4 { 8 } else { size });
        }
        self.set(r, v, size);
    }
    #[inline(always)]
    pub fn rm(&mut self, a: u32, size: u32) -> Result<u64, Trap> {
        if T::ON {
            self.t.mem(false, a, size);
        }
        Ok(self.m.load(a, size)?)
    }
    #[inline(always)]
    pub fn wm(&mut self, a: u32, v: u64, size: u32) -> Result<(), Trap> {
        if T::ON {
            self.t.mem(true, a, size);
        }
        Ok(self.m.store(a, v, size)?)
    }
    #[inline(always)]
    fn ra(&mut self, i: &Insn, size: u32) -> Result<u64, Trap> {
        if i.a == Arg::Reg {
            Ok(self.rr(i.ra, size))
        } else {
            let a = self.ea(i);
            self.rm(a, size)
        }
    }
    #[inline(always)]
    fn wa(&mut self, i: &Insn, v: u64, size: u32) -> Result<(), Trap> {
        if i.a == Arg::Reg {
            self.wr(i.ra, v, size);
            Ok(())
        } else {
            let a = self.ea(i);
            self.wm(a, v, size)
        }
    }
    #[inline(always)]
    fn rb(&mut self, i: &Insn, size: u32) -> Result<u64, Trap> {
        match i.b {
            Arg::Imm => Ok(i.imm as i32 as i64 as u64 & mask(size)),
            Arg::Reg => Ok(self.rr(i.rb, size)),
            _ => {
                let a = self.ea(i);
                self.rm(a, size)
            }
        }
    }
    #[inline(always)]
    fn kind(&mut self, i: &Insn, k: Kind) {
        if T::ON {
            self.t.insn(i.eip, k);
            if i.a == Arg::Mem || i.b == Arg::Mem && i.op != Op::Lea {
                for r in [i.base, i.index] {
                    if r != NOREG && r != ESP as u8 {
                        self.t.addr(r as u32 * 8, Self::CELL);
                    }
                }
            }
        }
    }
    #[inline(always)]
    fn use_fl(&mut self) {
        if T::ON {
            self.t.reg(false, LOC_FLAGS, 1);
        }
    }
    #[inline(always)]
    pub fn fl(&mut self, m: u32, v: u32) {
        if T::ON {
            self.t.reg(true, LOC_FLAGS, 1);
        }
        self.c.fl = self.c.fl & !m | v & m;
    }
    #[inline(always)]
    fn szp(v: u64, size: u32) -> u32 {
        let v = v & mask(size);
        (if v == 0 { ZF } else { 0 })
            | (if v >> (8 * size - 1) & 1 == 1 { SF } else { 0 })
            | (if (v as u8).count_ones() & 1 == 0 { PF } else { 0 })
    }
    #[inline(always)]
    fn add(&mut self, a: u64, b: u64, c: u64, size: u32) -> u64 {
        let v = a.wrapping_add(b).wrapping_add(c) & mask(size);
        // 돌아서 작아졌으면 넘친 것이다. 받아 온 1까지 더해 제자리로 온 경우도 넘친 것이다.
        let cf = (v < a || c != 0 && v == a) as u32;
        let of = (((a ^ v) & (b ^ v)) >> (8 * size - 1)) as u32 & 1;
        self.fl(ARITH, cf | (a ^ b ^ v) as u32 & AF | Self::szp(v, size) | of << 11);
        v
    }
    #[inline(always)]
    fn sub(&mut self, a: u64, b: u64, c: u64, size: u32) -> u64 {
        let v = a.wrapping_sub(b).wrapping_sub(c) & mask(size);
        let cf = (a < b || c != 0 && a == b) as u32;
        let of = (((a ^ b) & (a ^ v)) >> (8 * size - 1)) as u32 & 1;
        self.fl(ARITH, cf | (a ^ b ^ v) as u32 & AF | Self::szp(v, size) | of << 11);
        v
    }
    #[inline(always)]
    fn logic(&mut self, v: u64, size: u32) -> u64 {
        self.fl(ARITH, Self::szp(v, size));
        v
    }
    #[inline(always)]
    pub fn cond(&self, c: u32) -> bool {
        let f = self.c.fl;
        let sf_of = (f & SF != 0) != (f & OF != 0);
        (match c >> 1 {
            0 => f & OF != 0,
            1 => f & CF != 0,
            2 => f & ZF != 0,
            3 => f & (CF | ZF) != 0,
            4 => f & SF != 0,
            5 => f & PF != 0,
            6 => sf_of,
            _ => f & ZF != 0 || sf_of,
        }) != (c & 1 == 1)
    }
    #[inline(always)]
    pub fn push(&mut self, v: u64, size: u32) -> Result<(), Trap> {
        let a = Self::wrap(self.c.r[ESP].wrapping_sub(size as u64));
        self.wm(self.c.near(a), v, size)?;
        self.c.r[ESP] = a;
        Ok(())
    }
    #[inline(always)]
    fn pop(&mut self, size: u32) -> Result<u64, Trap> {
        let v = self.rm(self.c.near(self.c.r[ESP]), size)?;
        self.slide(ESP, size as u64);
        Ok(v)
    }

    /// 명령 하나를 실행한다. 실패하면 eip와 레지스터는 그 명령을 시작하기 전 그대로다.
    #[inline(always)]
    pub fn step(&mut self, i: &Insn) -> Result<(), Trap> {
        let s = i.size as u32;
        let next = i.eip.wrapping_add(i.len as u32);
        let mut to = next;
        match i.op {
            Op::Mov => {
                self.kind(i, Kind::Move);
                let v = self.rb(i, s)?;
                self.wa(i, v, s)?;
            }
            Op::Add | Op::Adc => {
                self.kind(i, Kind::Mix);
                let (a, b) = (self.ra(i, s)?, self.rb(i, s)?);
                let mut c = 0;
                if i.op == Op::Adc {
                    self.use_fl();
                    c = (self.c.fl & CF) as u64;
                }
                let old = self.c.fl;
                let v = self.add(a, b, c, s);
                self.wa(i, v, s).inspect_err(|_| self.c.fl = old)?;
            }
            Op::Sub | Op::Sbb => {
                self.kind(i, Kind::Mix);
                // 자기 자신을 빼면 무엇이었든 0이다. 출처가 끊기는 자리.
                let same = i.op == Op::Sub && i.a == Arg::Reg && i.b == Arg::Reg && i.ra == i.rb;
                let (a, b) = if same {
                    (self.get(i.ra, s), self.get(i.rb, s))
                } else {
                    (self.ra(i, s)?, self.rb(i, s)?)
                };
                let mut c = 0;
                if i.op == Op::Sbb {
                    self.use_fl();
                    c = (self.c.fl & CF) as u64;
                }
                let old = self.c.fl;
                let v = self.sub(a, b, c, s);
                self.wa(i, v, s).inspect_err(|_| self.c.fl = old)?;
            }
            Op::Cmp => {
                self.kind(i, Kind::Mix);
                let (a, b) = (self.ra(i, s)?, self.rb(i, s)?);
                self.sub(a, b, 0, s);
            }
            Op::And | Op::Or | Op::Xor => {
                self.kind(i, Kind::Bits);
                let same = i.op == Op::Xor && i.a == Arg::Reg && i.b == Arg::Reg && i.ra == i.rb;
                let (a, b) = if same {
                    (self.get(i.ra, s), self.get(i.rb, s))
                } else {
                    (self.ra(i, s)?, self.rb(i, s)?)
                };
                let v = match i.op {
                    Op::And => a & b,
                    Op::Or => a | b,
                    _ => a ^ b,
                };
                self.wa(i, v, s)?;
                self.logic(v, s);
            }
            Op::Test => {
                self.kind(i, Kind::Mix);
                let (a, b) = (self.ra(i, s)?, self.rb(i, s)?);
                self.logic(a & b, s);
            }
            Op::MovAbs => self.wr(i.ra, (i.disp as u64) << 32 | i.imm as u64, 8),
            Op::Lea => {
                self.kind(i, Kind::Mix);
                if T::ON {
                    // 주소 계산이지만 덧셈 대신 쓰는 일이 많아 재료로 친다.
                    for r in [i.base, i.index] {
                        if r != NOREG {
                            self.t.reg(false, r as u32 * 8, Self::CELL);
                        }
                    }
                }
                let v = self.place(i);
                self.wr(i.ra, v & mask(s), s);
            }
            Op::Push => {
                self.kind(i, Kind::Move);
                let v = self.rb(i, s)?;
                self.push(v, s)?;
            }
            Op::Pop => {
                self.kind(i, Kind::Move);
                let sp = self.c.r[ESP];
                let v = self.pop(s)?;
                // pop [esp+n]의 주소는 esp를 올린 뒤에 계산한다.
                self.wa(i, v, s).inspect_err(|_| self.c.r[ESP] = sp)?;
            }
            Op::Jcc => {
                if self.cond(i.ext) {
                    to = i.imm;
                }
            }
            Op::Jmp => to = i.imm,
            Op::JmpInd => to = self.quiet(i)?,
            Op::Call => {
                self.kind(i, Kind::Move);
                self.push(self.c.full(next), Self::CELL)?;
                to = i.imm;
            }
            Op::CallInd => {
                to = self.quiet(i)?;
                self.kind(i, Kind::Move);
                self.push(self.c.full(next), Self::CELL)?;
            }
            Op::Ret => {
                to = self.c.near(self.m.load(self.c.near(self.c.r[ESP]), Self::CELL)?);
                self.slide(ESP, (Self::CELL + i.imm) as u64);
            }
            Op::Leave => {
                self.kind(i, Kind::Move);
                let v = self.rm(self.c.near(self.c.r[EBP]), s)?;
                self.c.r[ESP] = Self::wrap(self.c.r[EBP].wrapping_add(s as u64));
                self.wr(EBP as u8, v, s);
            }
            Op::Inc | Op::Dec => {
                self.kind(i, Kind::Mix);
                let a = self.ra(i, s)?;
                let old = self.c.fl;
                let v = if i.op == Op::Inc { self.add(a, 1, 0, s) } else { self.sub(a, 1, 0, s) };
                self.c.fl = self.c.fl & !CF | old & CF;
                self.wa(i, v, s).inspect_err(|_| self.c.fl = old)?;
            }
            Op::Movzx => {
                self.kind(i, Kind::Move);
                let v = self.rb(i, i.ssize as u32)?;
                self.wr(i.ra, v, s);
            }
            Op::Movsx => {
                self.kind(i, Kind::Mix);
                let v = sx(self.rb(i, i.ssize as u32)?, i.ssize as u32);
                self.wr(i.ra, v & mask(s), s);
            }
            Op::Rol | Op::Ror | Op::Rcl | Op::Rcr | Op::Shl | Op::Shr | Op::Sal | Op::Sar => self.shift(i, s)?,
            Op::Movs | Op::Cmps | Op::Stos | Op::Lods | Op::Scas => {
                if !self.string(i, s)? {
                    to = i.eip; // 반복이 남았다. 한 바퀴를 명령 하나로 센다.
                }
            }
            _ => to = self.rare(i, s, next)?,
        }
        self.c.eip = to;
        Ok(())
    }

    /// 뛰어갈 주소는 값의 출처로 치지 않는다.
    fn quiet(&mut self, i: &Insn) -> Result<u32, Trap> {
        let v = if i.a == Arg::Reg { self.get(i.ra, Self::CELL) } else { self.m.load(self.ea(i), Self::CELL)? };
        Ok(self.c.near(v))
    }

    fn shift(&mut self, i: &Insn, s: u32) -> Result<(), Trap> {
        self.kind(i, Kind::Mix);
        let n = self.rb(i, 1)? as u32 & if s == 8 { 63 } else { 31 };
        let a = self.ra(i, s)?;
        if n == 0 {
            return self.wa(i, a, s); // 읽고 그대로 쓴다. 쓰기 금지 오류는 진짜 CPU도 난다.
        }
        let bits = 8 * s;
        let top = |v: u64| (v >> (bits - 1)) as u32 & 1;
        let m = mask(s);
        let (v, cf, of) = match i.op {
            Op::Rol | Op::Ror => {
                let k = n % bits;
                let v = match (i.op, k) {
                    (_, 0) => a,
                    (Op::Rol, _) => (a << k | a >> (bits - k)) & m,
                    _ => (a >> k | a << (bits - k)) & m,
                };
                if i.op == Op::Rol {
                    (v, v as u32 & 1, top(v) ^ v as u32 & 1)
                } else {
                    (v, top(v), top(v) ^ (v >> (bits - 2)) as u32 & 1)
                }
            }
            Op::Rcl | Op::Rcr => {
                self.use_fl();
                let w = bits + 1;
                let k = n % w;
                let x = a as u128 | (self.c.fl as u128 & 1) << bits;
                let wm = (1u128 << w) - 1;
                let y = match (i.op, k) {
                    (_, 0) => x,
                    (Op::Rcl, _) => (x << k | x >> (w - k)) & wm,
                    _ => (x >> k | x << (w - k)) & wm,
                };
                let (v, cf) = (y as u64 & m, (y >> bits) as u32 & 1);
                (v, cf, if i.op == Op::Rcl { top(v) ^ cf } else { top(v) ^ (v >> (bits - 2)) as u32 & 1 })
            }
            Op::Shl | Op::Sal => {
                // 마지막으로 밀려난 비트. 폭보다 많이 밀면 0이다.
                let cf = if n > bits { 0 } else { (a >> (bits - n)) as u32 & 1 };
                let v = a << n & m;
                (v, cf, top(v) ^ cf)
            }
            Op::Shr => (a >> n, (a >> (n - 1)) as u32 & 1, top(a)),
            _ => {
                let y = sx(a, s) as i64;
                ((y >> n) as u64 & m, (y >> (n - 1)) as u32 & 1, 0)
            }
        };
        self.wa(i, v, s)?;
        if matches!(i.op, Op::Rol | Op::Ror | Op::Rcl | Op::Rcr) {
            self.fl(CF | OF, cf | of << 11);
        } else {
            self.fl(ARITH & !AF, cf | of << 11 | Self::szp(v, s));
        }
        Ok(())
    }

    /// 한 바퀴를 실행한다. 다 끝났으면 true.
    fn string(&mut self, i: &Insn, s: u32) -> Result<bool, Trap> {
        if i.rep != 0 && self.c.r[ECX] == 0 {
            return Ok(true);
        }
        let step = if self.c.fl & DF != 0 { (s as u64).wrapping_neg() } else { s as u64 };
        let src = self.c.near(self.c.r[ESI]).wrapping_add(if i.fs { self.c.fs } else { 0 });
        let dst = self.c.near(self.c.r[EDI]);
        let (mut si, mut di, mut cmp) = (false, false, false);
        self.kind(i, if matches!(i.op, Op::Cmps | Op::Scas) { Kind::Mix } else { Kind::Move });
        if T::ON {
            if matches!(i.op, Op::Movs | Op::Lods) {
                self.t.addr(ESI as u32 * 8, Self::CELL);
            }
            if matches!(i.op, Op::Movs | Op::Stos) {
                self.t.addr(EDI as u32 * 8, Self::CELL);
            }
        }
        match i.op {
            Op::Movs => {
                let v = self.rm(src, s)?;
                self.wm(dst, v, s)?;
                (si, di) = (true, true);
            }
            Op::Stos => {
                let v = self.rr(0, s);
                self.wm(dst, v, s)?;
                di = true;
            }
            Op::Lods => {
                let v = self.rm(src, s)?;
                self.wr(0, v, s);
                si = true;
            }
            Op::Cmps => {
                let (a, b) = (self.rm(src, s)?, self.rm(dst, s)?);
                self.sub(a, b, 0, s);
                (si, di, cmp) = (true, true, true);
            }
            _ => {
                let (a, b) = (self.rr(0, s), self.rm(dst, s)?);
                self.sub(a, b, 0, s);
                (di, cmp) = (true, true);
            }
        }
        if si {
            self.slide(ESI, step);
        }
        if di {
            self.slide(EDI, step);
        }
        if i.rep == 0 {
            return Ok(true);
        }
        self.slide(ECX, u64::MAX);
        let z = self.c.fl & ZF != 0;
        Ok(self.c.r[ECX] == 0 || cmp && z != (i.rep == 1))
    }

    #[inline(never)]
    fn rare(&mut self, i: &Insn, s: u32, next: u32) -> Result<u32, Trap> {
        let mut to = next;
        let bits = 8 * s;
        match i.op {
            Op::Nop => {}
            Op::Fwait if self.c.fpu.pending() != 0 => return Err(Trap::Float),
            Op::Fwait => {}
            Op::Xchg => {
                // 두 방향의 옮기기로 나눠 적어야 출처가 뒤섞이지 않는다.
                let ad = if i.a == Arg::Mem { self.ea(i) } else { 0 };
                let a = if i.a == Arg::Reg { self.get(i.ra, s) } else { self.m.load(ad, s)? };
                let b = self.get(i.rb, s);
                if i.a == Arg::Mem {
                    self.m.store(ad, b, s)?;
                } else {
                    self.set(i.ra, b, s);
                }
                self.set(i.rb, a, s);
                if T::ON {
                    let e = i.eip;
                    self.t.insn(e, Kind::Move);
                    self.t.reg(false, loc(i.rb), s);
                    self.t.reg(true, LOC_TMP, s);
                    for to in [false, true] {
                        self.t.insn(e, Kind::Move);
                        if to {
                            self.t.reg(false, LOC_TMP, s);
                        }
                        if i.a == Arg::Reg {
                            self.t.reg(to, loc(i.ra), s);
                        } else {
                            self.t.mem(to, ad, s);
                        }
                        if !to {
                            self.t.reg(true, loc(i.rb), s);
                        }
                    }
                }
            }
            Op::Not => {
                self.kind(i, Kind::Bits);
                let a = self.ra(i, s)?;
                self.wa(i, !a & mask(s), s)?;
            }
            Op::Neg => {
                self.kind(i, Kind::Mix);
                let a = self.ra(i, s)?;
                self.wa(i, a.wrapping_neg() & mask(s), s)?;
                self.sub(0, a, 0, s);
            }
            Op::Mul | Op::Imul => {
                self.kind(i, Kind::Mix);
                let b = self.ra(i, s)?;
                let a = self.rr(0, s);
                let (v, over) = if i.op == Op::Mul {
                    let v = a as u128 * b as u128;
                    (v, v >> bits != 0)
                } else {
                    let v = sx(a, s) as i64 as i128 * sx(b, s) as i64 as i128;
                    (v as u128, v != sx(v as u64 & mask(s), s) as i64 as i128)
                };
                if s == 1 {
                    self.wr(0, v as u64 & 0xffff, 2);
                } else {
                    self.wr(0, v as u64 & mask(s), s);
                    self.wr(2, (v >> bits) as u64 & mask(s), s);
                }
                self.fl(CF | OF, if over { CF | OF } else { 0 });
            }
            Op::Imul2 => {
                self.kind(i, Kind::Mix);
                let (a, b);
                if i.ext == 1 {
                    let x = if i.b == Arg::Reg { self.rr(i.rb, s) } else { let e = self.ea(i); self.rm(e, s)? };
                    (a, b) = (x, i.imm as i32 as i64 as u64 & mask(s));
                } else {
                    (a, b) = (self.rr(i.ra, s), self.rb(i, s)?);
                }
                let v = sx(a, s) as i64 as i128 * sx(b, s) as i64 as i128;
                let lo = v as u64 & mask(s);
                self.wr(i.ra, lo, s);
                let over = v != sx(lo, s) as i64 as i128;
                self.fl(CF | OF, if over { CF | OF } else { 0 });
            }
            Op::Div | Op::Idiv => {
                self.kind(i, Kind::Mix);
                let b = self.ra(i, s)?;
                if b == 0 {
                    return Err(Trap::Divide);
                }
                let a = if s == 1 { self.rr(0, 2) as u128 } else { (self.rr(2, s) as u128) << bits | self.rr(0, s) as u128 };
                let (q, r) = if i.op == Op::Div {
                    // 큰 나눗셈은 느려서, 64비트에 들어가면 그 안에서 한다
                    let (q, r) = if a >> 64 == 0 { ((a as u64 / b) as u128, a as u64 % b) } else { (a / b as u128, (a % b as u128) as u64) };
                    if q > mask(s) as u128 {
                        return Err(Trap::Divide);
                    }
                    (q as u64, r)
                } else {
                    let k = 128 - 2 * bits;
                    let a = (a << k) as i128 >> k;
                    let b = sx(b, s) as i64 as i128;
                    let q = a.checked_div(b).ok_or(Trap::Divide)?;
                    let half = 1i128 << (bits - 1);
                    if q < -half || q >= half {
                        return Err(Trap::Divide);
                    }
                    (q as u64 & mask(s), (a % b) as u64 & mask(s))
                };
                if s == 1 {
                    self.wr(0, q | r << 8, 2);
                } else {
                    self.wr(0, q, s);
                    self.wr(2, r, s);
                }
            }
            Op::Shld | Op::Shrd => {
                self.kind(i, Kind::Mix);
                let n = if i.ext == 256 { self.rr(1, 1) as u32 } else { i.ext } & if s == 8 { 63 } else { 31 };
                let (a, b) = (self.ra(i, s)?, self.rb(i, s)?);
                if n == 0 {
                    self.wa(i, a, s)?;
                } else {
                    let (v, cf);
                    if i.op == Op::Shld {
                        let x = (a as u128) << bits | b as u128;
                        // 16비트에서 횟수가 16을 넘으면 결과가 정해져 있지 않다. 진짜 CPU처럼 한 번 더 돌린다.
                        let x = if s == 2 { x << 16 | a as u128 } else { x };
                        let w = if s == 2 { 48 } else { 2 * bits };
                        let y = x << (128 - w) << n;
                        v = (y >> (128 - bits)) as u64;
                        cf = (x << (128 - w) << (n - 1) >> 127) as u32;
                    } else {
                        let x = (b as u128) << bits | a as u128;
                        let x = if s == 2 { x | (a as u128) << 32 } else { x };
                        v = (x >> n) as u64 & mask(s);
                        cf = (x >> (n - 1)) as u32 & 1;
                    }
                    self.wa(i, v, s)?;
                    let of = ((v ^ a) >> (bits - 1)) as u32 & 1;
                    self.fl(ARITH & !AF, cf | of << 11 | Self::szp(v, s));
                }
            }
            Op::Table => {
                self.kind(i, Kind::Mix);
                if i.ext < 8 || i.ext == 12 {
                    self.wa(i, [0, 0x28, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x31][i.ext as usize], i.size as u32)?;
                } else {
                    // 크기 2바이트와 주소. 가상 PC가 아닌 윈도우에서 나올 법한 자리다
                    let (at, idt) = (self.ea(i), i.ext == 9);
                    self.wm(at, if idt { 0x7ff } else { 0x3ff }, 2)?;
                    let v = if L { 0xffff_f800_0000_0000 } else { 0 } | if idt { 0x8003_f400 } else { 0x8003_f000 };
                    self.wm(at.wrapping_add(2), v, if L { 8 } else { 4 })?;
                }
            }
            Op::Setcc => {
                self.kind(i, Kind::Mix);
                self.use_fl();
                let v = self.cond(i.ext) as u64;
                self.wa(i, v, 1)?;
            }
            Op::Cmov => {
                self.kind(i, Kind::Move);
                // 조건이 거짓이어도 메모리는 읽는다.
                let v = if i.b == Arg::Reg { self.get(i.rb, s) } else { self.m.load(self.ea(i), s)? };
                if self.cond(i.ext) {
                    let v2 = self.rb(i, s)?;
                    debug_assert_eq!(v, v2);
                    self.wr(i.ra, v2, s);
                } else if L && s == 4 {
                    // 옮기지 않아도 위쪽 절반은 지워진다
                    let v = self.get(i.ra, 4);
                    self.set(i.ra, v, 4);
                }
            }
            Op::Bswap => {
                // 바이트마다 따로 적어 자리바꿈을 그대로 남긴다.
                let n = if s == 2 { Self::CELL } else { s }; // 16비트의 답은 정해져 있지 않다. 진짜 CPU처럼 아래 두 바이트만 지운다
                let v = self.get(i.ra, n);
                if T::ON {
                    let r = loc(i.ra);
                    self.t.insn(i.eip, Kind::Move);
                    self.t.reg(false, r, n);
                    self.t.reg(true, LOC_TMP, n);
                    for k in 0..n {
                        self.t.insn(i.eip, Kind::Move);
                        self.t.reg(false, LOC_TMP + k, 1);
                        self.t.reg(true, r + n - 1 - k, 1);
                    }
                }
                self.set(i.ra, match s {
                    8 => v.swap_bytes(),
                    4 => (v as u32).swap_bytes() as u64,
                    _ => v & !0xffff,
                }, n);
            }
            Op::Xadd => {
                self.kind(i, Kind::Mix);
                let (a, b) = (self.ra(i, s)?, self.rb(i, s)?);
                let old = self.c.fl;
                let v = self.add(a, b, 0, s);
                if i.a == Arg::Mem {
                    self.wa(i, v, s).inspect_err(|_| self.c.fl = old)?;
                    self.wr(i.rb, a, s);
                } else {
                    self.wr(i.rb, a, s);
                    self.wa(i, v, s)?;
                }
            }
            Op::Cmpxchg => {
                self.kind(i, Kind::Mix);
                let d = self.ra(i, s)?;
                let a = self.get(0, s);
                let old = self.c.fl;
                self.sub(a, d, 0, s);
                if a == d {
                    let v = self.rb(i, s)?;
                    self.wa(i, v, s).inspect_err(|_| self.c.fl = old)?;
                } else {
                    // 다르면 읽은 값을 도로 쓴다. 레지스터면 쓰지 않아서 위쪽 절반도 그대로다(진짜 CPU가 그렇다).
                    if i.a == Arg::Mem {
                        self.wa(i, d, s).inspect_err(|_| self.c.fl = old)?;
                    }
                    self.wr(0, d, s);
                }
            }
            Op::Cmpxchg8b => {
                self.kind(i, Kind::Mix);
                let e = self.ea(i);
                // 64비트에서는 16바이트를 한꺼번에 바꾸는 cmpxchg16b도 있다. 그때는 자리가 16의 배수여야 한다.
                let n = if s == 8 { 8 } else { 4 };
                if n == 8 && e & 15 != 0 {
                    return Err(Trap::Mem(crate::mem::Fault { addr: u32::MAX, write: false }));
                }
                let (lo, hi) = (self.rm(e, n)?, self.rm(e.wrapping_add(n), n)?);
                if (lo, hi) == (self.get(0, n), self.get(2, n)) {
                    let (b, c) = (self.rr(3, n), self.rr(1, n));
                    self.wm(e.wrapping_add(n), c, n)?;
                    self.wm(e, b, n)?;
                    self.fl(ZF, ZF);
                } else {
                    self.wr(0, lo, n);
                    self.wr(2, hi, n);
                    self.fl(ZF, 0);
                }
            }
            Op::Bt | Op::Bts | Op::Btr | Op::Btc => {
                self.kind(i, Kind::Mix);
                let n = self.rb(i, if i.b == Arg::Imm { 4 } else { s })?;
                let k = n as u32 & (bits - 1);
                let v;
                let mut at = 0;
                if i.a == Arg::Mem {
                    at = self.ea(i);
                    if i.b == Arg::Reg {
                        // 레지스터로 준 번호는 워드 밖까지 갈 수 있다.
                        let d = ((sx(n, s) as i64 >> bits.trailing_zeros()) * s as i64) as u64;
                        at = if L && !i.half { self.c.near(self.c.full(at).wrapping_add(d)) } else { at.wrapping_add(d as u32) };
                    }
                    v = self.rm(at, s)?;
                } else {
                    v = self.rr(i.ra, s);
                }
                let nv = match i.op {
                    Op::Bts => v | 1 << k,
                    Op::Btr => v & !(1 << k),
                    _ => v ^ 1 << k,
                };
                if i.op != Op::Bt {
                    if i.a == Arg::Mem {
                        self.wm(at, nv, s)?;
                    } else {
                        self.wr(i.ra, nv, s);
                    }
                }
                self.fl(CF, (v >> k) as u32 & 1);
            }
            Op::Bsf | Op::Bsr => {
                self.kind(i, Kind::Mix);
                let v = self.rb(i, s)?;
                if v != 0 {
                    let r = if i.op == Op::Bsf { v.trailing_zeros() } else { 63 - v.leading_zeros() };
                    self.wr(i.ra, r as u64, s);
                }
                self.fl(ZF, if v == 0 { ZF } else { 0 });
            }
            Op::Popcnt => {
                self.kind(i, Kind::Mix);
                let v = self.rb(i, s)?;
                self.wr(i.ra, v.count_ones() as u64, s);
                self.fl(CF | PF | AF | ZF | SF | OF, if v == 0 { ZF } else { 0 });
            }
            Op::Crc32 => {
                self.kind(i, Kind::Mix);
                let n = i.ssize as u32;
                let (mut c, v) = (self.ra(i, 4)? as u32, self.rb(i, n)?);
                for k in 0..8 * n {
                    c = c >> 1 ^ if (c ^ (v >> k) as u32) & 1 == 1 { 0x82f6_3b78 } else { 0 };
                }
                self.wr(i.ra, c as u64, s);
            }
            Op::Pusha => {
                self.kind(i, Kind::Move);
                let sp = self.c.r32(ESP);
                for k in 0..8u32 {
                    self.m.write(sp.wrapping_sub(s * (k + 1)), if k == 4 { sp } else { self.c.r32(k as usize) }, s)?;
                    if T::ON {
                        self.t.insn(i.eip, Kind::Move);
                        self.t.reg(false, k * 8, s);
                        self.t.mem(true, sp.wrapping_sub(s * (k + 1)), s);
                    }
                }
                self.c.r[ESP] = sp.wrapping_sub(8 * s) as u64;
            }
            Op::Popa => {
                let sp = self.c.r32(ESP);
                let mut v = [0; 8];
                for k in 0..8 {
                    v[k] = self.m.read(sp.wrapping_add(s * (7 - k as u32)), s)?;
                }
                for k in (0..8u8).filter(|k| *k != 4) {
                    if T::ON {
                        self.t.insn(i.eip, Kind::Move);
                        self.t.mem(false, sp.wrapping_add(s * (7 - k as u32)), s);
                        self.t.reg(true, k as u32 * 8, s);
                    }
                    self.set(k, v[k as usize] as u64, s);
                }
                self.c.r[ESP] = sp.wrapping_add(8 * s) as u64;
            }
            Op::Pushf => {
                self.kind(i, Kind::Mix);
                self.use_fl();
                self.push((self.c.fl & (0xffff | AC | ID)) as u64, s)?;
            }
            Op::Popf => {
                self.kind(i, Kind::Mix);
                let v = self.pop(s)?;
                // AC와 ID는 하는 일이 없지만 적은 대로 남아야 한다. 이 두 칸을 뒤집어 보고 옛 CPU인지 가리는 프로그램이 있다.
                self.fl(if s == 2 { ARITH | DF } else { ARITH | DF | AC | ID }, v as u32);
            }
            Op::PushSeg => {
                self.kind(i, Kind::Move);
                self.push(seg(i.ext, L), s)?
            }
            Op::PopSeg => self.slide(ESP, s as u64),
            Op::MovFromSeg => {
                self.kind(i, Kind::Move);
                self.wa(i, seg(i.ext, L), s)?
            }
            Op::MovToSeg => {}
            Op::Enter => {
                if i.ext != 0 {
                    return Err(Trap::Unknown);
                }
                self.kind(i, Kind::Move);
                let v = self.rr(EBP as u8, Self::CELL);
                self.push(v, Self::CELL)?;
                self.c.r[EBP] = self.c.r[ESP];
                self.slide(ESP, (i.imm as u64).wrapping_neg());
            }
            Op::Loop | Op::Loope | Op::Loopne => {
                self.slide(ECX, u64::MAX);
                let c = self.c.r[ECX];
                let z = self.c.fl & ZF != 0;
                if c != 0 && (i.op == Op::Loop || z == (i.op == Op::Loope)) {
                    to = i.imm;
                }
            }
            Op::Jecxz => {
                if self.c.r[ECX] == 0 {
                    to = i.imm;
                }
            }
            Op::Cbw => {
                self.kind(i, Kind::Mix);
                let v = sx(self.rr(0, s / 2), s / 2);
                self.wr(0, v & mask(s), s);
            }
            Op::Cwd => {
                self.kind(i, Kind::Mix);
                let v = sx(self.rr(0, s), s);
                self.wr(2, (v as i64 >> 63) as u64 & mask(s), s);
            }
            Op::Clc => self.c.fl &= !CF,
            Op::Stc => self.c.fl |= CF,
            Op::Cmc => self.c.fl ^= CF,
            Op::Cld => self.c.fl &= !DF,
            Op::Std => self.c.fl |= DF,
            Op::Lahf => {
                self.kind(i, Kind::Mix);
                self.use_fl();
                self.wr(HIGH, (self.c.fl & 0xd5 | 2) as u64, 1);
            }
            Op::Sahf => {
                self.kind(i, Kind::Mix);
                let v = self.rr(HIGH, 1);
                self.fl(CF | PF | AF | ZF | SF, v as u32);
            }
            Op::Salc => {
                self.kind(i, Kind::Mix);
                self.use_fl();
                self.wr(0, if self.c.fl & CF != 0 { 255 } else { 0 }, 1);
            }
            Op::Xlat => {
                self.kind(i, Kind::Move);
                let base = if i.fs { self.c.fs } else { 0 };
                if T::ON {
                    self.t.addr(EBX as u32 * 8, Self::CELL);
                    self.t.addr(0, 1);
                }
                let at = Self::wrap(self.c.r[EBX].wrapping_add(self.c.r[EAX] & 255));
                let v = self.rm(self.c.near(at).wrapping_add(base), 1)?;
                self.wr(0, v, 1);
            }
            Op::Daa | Op::Das | Op::Aaa | Op::Aas | Op::Aam | Op::Aad => self.decimal(i)?,
            Op::Int3 => return Err(Trap::Break),
            Op::Int => return Err(Trap::Int(i.imm as u8)),
            Op::Hlt => return Err(Trap::Halt),
            Op::Cpuid => {
                self.kind(i, Kind::Mix);
                let v = match self.c.r32(EAX) {
                    0 => [1, u32::from_le_bytes(*b"Zero"), u32::from_le_bytes(*b"PC  "), u32::from_le_bytes(*b"Hour")],
                    // 있다고 말하는 것은 실제로 되는 것뿐이다: FPU, TSC, CX8, CMOV
                    // CLFLUSH, MMX, FXSAVE, SSE, SSE2, SSE3, SSSE3, SSE4.1, SSE4.2, POPCNT
                    x if x < 0x8000_0000 => [0x0f29, 8 << 8, 1 | 1 << 9 | 1 << 19 | 1 << 20 | 1 << 23 | if L { 1 << 13 } else { 0 }, 1 | 1 << 4 | 1 << 8 | 1 << 15 | 1 << 19 | 15 << 23],
                    // 64비트에서는 lahf, syscall, NX, 64비트 모드도 있다고 말한다(cmpxchg16b는 위에서)
                    0x8000_0000 if L => [0x8000_0001, 0, 0, 0],
                    0x8000_0001 if L => [0x0f29, 0, 1, 1 << 11 | 1 << 20 | 1 << 29],
                    _ => [0x8000_0000, 0, 0, 0],
                };
                for (r, v) in [(0u8, v[0]), (3, v[1]), (1, v[2]), (2, v[3])] {
                    self.wr(r, v as u64, 4);
                }
            }
            Op::Fpu => {
                self.kind(i, Kind::Mix);
                fpu::exec(self, i)?;
            }
            Op::Sse => sse::exec(self, i)?,
            Op::Sse4 => sse4::exec(self, i)?,
            Op::SseState => sse::state(self, i)?,
            // Api와 Rdtsc는 바깥(machine)이 처리한다.
            _ => return Err(Trap::Unknown),
        }
        Ok(to)
    }

    fn decimal(&mut self, i: &Insn) -> Result<(), Trap> {
        self.kind(i, Kind::Mix);
        let ax = self.rr(0, 2) as u32;
        let (al, ah) = (ax & 255, ax >> 8);
        let f = self.c.fl;
        let low = al & 15 > 9 || f & AF != 0;
        match i.op {
            Op::Daa | Op::Das => {
                let high = al > 0x99 || f & CF != 0;
                let d = if low { 6 } else { 0 } + if high { 0x60 } else { 0 };
                let v = if i.op == Op::Daa { al + d } else { al.wrapping_sub(d) } & 255;
                // das는 6을 뺄 때 생긴 빌림도 CF에 남긴다.
                let cf = high || i.op == Op::Das && low && al < 6;
                self.wr(0, v as u64, 1);
                self.fl(ARITH & !OF, Self::szp(v as u64, 1) | cf as u32 | if low { AF } else { 0 });
            }
            Op::Aaa | Op::Aas => {
                let v = match (low, i.op) {
                    (false, _) => ax,
                    (_, Op::Aaa) => ax.wrapping_add(0x106),
                    _ => ax.wrapping_sub(0x106),
                };
                self.wr(0, v as u64 & 0xff0f, 2);
                self.fl(CF | AF, if low { CF | AF } else { 0 });
            }
            Op::Aam => {
                if i.imm == 0 {
                    return Err(Trap::Divide);
                }
                let v = (al / i.imm) << 8 | al % i.imm;
                self.wr(0, v as u64, 2);
                self.fl(SF | ZF | PF, Self::szp(v as u64, 1));
            }
            _ => {
                let v = (al + ah * i.imm) & 255;
                self.wr(0, v as u64, 2);
                self.fl(SF | ZF | PF, Self::szp(v as u64, 1));
            }
        }
        Ok(())
    }
}

/// 윈도우 프로그램이 보는 세그먼트 값
fn seg(n: u32, long: bool) -> u64 {
    [0x2b, if long { 0x33 } else { 0x23 }, 0x2b, 0x2b, 0x53, 0x2b][n as usize % 6]
}
