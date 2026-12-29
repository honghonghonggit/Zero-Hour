//! 부르고 돌아오기, 형의 준비(정적 생성자), 예외.
use super::compile::{self, *};
use super::run::*;
use super::types::*;
use crate::cpu::{Kind, Trace, ESP};
use crate::win::{Ctx, Origin, Stop};
use std::rc::Rc;

/// 형이 준비된 정도. 이보다 큰 값이면 그 번호의 스레드가 준비하는 중이다
pub const DONE: u32 = 1;
pub const BROKEN: u32 = 2;

impl<T: Trace> Run<'_, T> {
    /// 메서드의 몸. 처음이면 옮긴다.
    pub fn body_of(&mut self, m: Mid) -> Rc<Body> {
        if let Some(b) = &self.clr.w.methods[m as usize].body {
            return b.clone();
        }
        let w = self.clr.types();
        let me = w.methods[m as usize].clone();
        let b = if me.flags & 0x2000 != 0 || me.impl_flags & 0x1003 != 0 {
            stub(w, m)
        } else {
            compile(w, m)
        };
        let b = b.unwrap_or_else(|e| Body::only(vec![Op { k: K::Fail, x: 0, a: 0, b: 0, c: 0, v: 0, il: 0 }], layout(w, m).map_or(4096, |l| l.1), vec![e]));
        let b = Rc::new(b);
        Rc::make_mut(&mut w.methods[m as usize]).body = Some(b.clone());
        b
    }
    /// 스택이 여기보다 내려가면 넘친 것이다.
    pub fn floor(&self) -> u32 {
        self.k.threads[self.k.cur].stack.0 + 0x4000
    }
    pub fn overflow<X>(&mut self) -> Go<X> {
        // 스택이 없어 관리 코드로는 아무것도 할 수 없다. 곧바로 적고 끝낸다
        let h = self.k.std[2];
        let mut x = Ctx { c: self.c, m: self.m, k: self.k, n: self.n, outs: vec![], ret_from: Origin::Other, events: vec![], wide: None };
        crate::win::kernel::scream(&mut x, h, b"\r\nProcess is terminated due to StackOverflowException.\r\n");
        let v = crate::win::process::exit(&mut x, 0xc000_00fd);
        self.events.append(&mut x.events);
        Err(v.err().unwrap_or(Stop::Block).into())
    }

    /// 틀을 새로 놓을 자리
    fn spot(&mut self, b: &Body) -> Go<u32> {
        let fp = self.sp().wrapping_sub(b.size);
        if fp < self.floor() || fp > self.sp() {
            return self.overflow();
        }
        Ok(fp)
    }
    /// 새 틀로 들어간다. 인자는 이미 놓여 있다.
    fn begin(&mut self, m: Mid, b: Rc<Body>, fp: u32, flags: u32) -> Go<()> {
        if super::LOG.load(std::sync::atomic::Ordering::Relaxed) {
            eprintln!("{} [{}] {fp:x} {}", self.n, self.k.cur, self.clr.types().full(m));
        }
        self.m.store(fp, self.fp as u64 | (self.pc as u64) << 32, 8)?;
        self.m.store(fp + 8, m as u64 | (flags as u64) << 32, 8)?;
        if T::ON {
            self.t.insn(self.eip(), Kind::Mix);
            self.t.mem(true, fp, 16);
        }
        let (lo, hi) = b.clear;
        if hi > lo {
            self.fill(fp + lo, 0, hi - lo)?;
        }
        self.c.r[ESP] = fp as u64;
        self.fp = fp;
        self.pc = 0;
        self.body = b;
        let me = self.clr.w.m(m);
        if me.flags & 0x2000 != 0 {
            return self.to_native(m);
        }
        Err(Halt::Moved)
    }

    /// 지금 명령에 적힌 재료로 메서드를 부른다. this가 있으면 첫 재료를 바꿔 넣는다.
    pub fn call(&mut self, m: Mid, info: u32, flags: u32, this: Option<u32>) -> Go<()> {
        if self.clr.w.m(m).is_invoke() {
            return self.invoke(m, info);
        }
        self.enter(m, info, flags, 0, 0, this)
    }
    /// skip개의 재료를 빼고, 나머지를 shift만큼 당겨 놓는다.
    fn enter(&mut self, m: Mid, info: u32, flags: u32, skip: usize, shift: u32, this: Option<u32>) -> Go<()> {
        let b = self.body_of(m);
        let fp = self.spot(&b)?;
        let from = self.body.clone();
        let wide = self.clr.w.ptr;
        for (i, a) in from.calls[info as usize].args.iter().enumerate().skip(skip) {
            let to = fp + a.to - shift;
            if T::ON {
                self.t.insn(self.eip(), Kind::Move);
            }
            if let (0, Some(v)) = (i, this) {
                self.st(to, v as u64, wide)?;
                continue;
            }
            match a.from {
                Src::Slot(s) => match a.size {
                    0..=4 => {
                        let v = self.ld(self.fp + s, 4)?;
                        self.st(to, v, 4)?;
                    }
                    5..=8 => {
                        let v = self.ld(self.fp + s, 8)?;
                        self.st(to, v, 8)?;
                    }
                    n => self.copy(to, self.fp + s, n)?,
                },
                Src::Imm(v) => self.st(to, v, if a.size > 4 { 8 } else { 4 })?,
                Src::Addr(x) => self.st(to, (self.fp + x) as u64, wide)?,
            }
        }
        if let (1, Some(v)) = (skip, this) {
            self.st(fp + HEAD, v as u64, wide)?;
        }
        self.begin(m, b, fp, flags)
    }
    /// 값들로 메서드를 부른다. 묶음(Vt)인 인자는 값 대신 주소로 받는다.
    pub fn push(&mut self, m: Mid, v: &[u64], flags: u32) -> Go<()> {
        if self.clr.w.m(m).is_invoke() {
            let d = v[0] as u32;
            if d == 0 {
                return Err(Halt::Raise("Null", vec![]));
            }
            let (this, to, list) = self.delegate(d)?;
            if list == 0 {
                let mut v = v.to_vec();
                match self.closed(m, to, this) {
                    Some(x) => v[0] = x as u64,
                    None => drop(v.remove(0)),
                }
                return self.push(to, &v, flags);
            }
        }
        let b = self.body_of(m);
        let fp = self.spot(&b)?;
        let (lay, _) = compile::layout(self.clr.types(), m)?;
        for (x, (to, t, n)) in v.iter().zip(&lay) {
            if *t != 0 && self.clr.w.t(*t).rep == Rep::Vt {
                self.copy(fp + to, *x as u32, *n)?;
            } else {
                self.st(fp + to, *x, if *n > 4 { 8 } else { 4 })?;
            }
        }
        self.begin(m, b, fp, flags)
    }

    // ---- 대리자(delegate) ----

    /// 대리자를 다른 스레드에서 부르기. 기다리고 알리는 일은 C#(AsyncResult)이 하고, 여기서는 인자를 싸고 푼다.
    pub fn later(&mut self, o: &Op) -> Go<()> {
        let m = o.v as Mid;
        let (lay, _) = compile::layout(self.clr.types(), m)?;
        let me = self.clr.w.methods[m as usize].clone();
        let t = self.clr.w.known.later;
        let (name, inst, args) = match o.x {
            0 => {
                let n = lay.len();
                let mut v = vec![];
                for (at, t, _) in &lay[1..n - 2] {
                    v.push(match self.clr.w.t(*t).shape {
                        Shape::Ref(e) => {
                            let p = self.g4(*at)?;
                            self.boxed(e, p)?
                        }
                        _ => self.boxed(*t, self.fp + at)?,
                    });
                }
                let a = self.list(self.clr.w.known.object, &v)?;
                let end = |i: usize| self.m.load(self.fp + lay[i].0, 4);
                ("Begin", vec![], vec![end(0)?, a, end(n - 2)?, end(n - 1)?])
            }
            1 => ("Wait", vec![], vec![self.g4(o.b)? as u64]),
            2 => {
                // ref 인자가 바뀐 것을 부른 쪽에 돌려준다. EndInvoke의 인자는 ref인 것만 모아 둔 것이다
                let list = self.g4(o.b)?;
                let b = self.clr.types().method_named(me.ty, "Invoke")?;
                let all = self.clr.w.m(b).params.clone();
                let refs = all.iter().enumerate().filter_map(|(i, t)| if let Shape::Ref(e) = self.clr.w.t(*t).shape { Some((i as u32, e)) } else { None }).collect::<Vec<_>>();
                for ((i, e), (at, ..)) in refs.into_iter().zip(&lay[1..]) {
                    let (v, p) = (self.m.load(list + ITEMS + 4 * i, 4)? as u32, self.g4(*at)?);
                    self.fit(v, e, p)?;
                }
                return Ok(());
            }
            _ => ("End", if me.ret == self.clr.w.known.void { vec![self.clr.w.known.object] } else { vec![me.ret] }, vec![self.g4(o.b)? as u64]),
        };
        let w = self.clr.types();
        let f = w.method_named(t, name)?;
        let f = if inst.is_empty() { f } else { w.method(t, w.m(f).row, &inst)? };
        Err(Halt::Call(f, args))
    }


    /// 대리자 속의 (물건, 메서드, 여럿이면 그 목록)
    pub fn delegate(&mut self, d: u32) -> Go<(u32, Mid, u32)> {
        let (a, b, c) = self.clr.del;
        Ok((self.m.load(d + a, 4)? as u32, self.m.load(d + b, 4)? as Mid, self.m.load(d + c, 4)? as u32))
    }
    pub fn new_delegate(&mut self, t: Tid, this: u32, m: Mid) -> Go<u32> {
        let n = self.clr.w.t(t).size;
        let d = self.alloc(t, 8 + n)?;
        let (a, b, c) = self.clr.del;
        if this != 0 && self.clr.w.m(m).is_invoke() {
            // 다른 대리자의 Invoke를 묶은 대리자. 속을 그대로 옮기면 한 번에 부른다
            let (this, to, list) = self.delegate(this)?;
            self.st(d + a, this as u64, 4)?;
            self.st(d + b, to as u64, self.clr.w.ptr)?;
            self.st(d + c, list as u64, 4)?;
            return Ok(d);
        }
        self.st(d + a, this as u64, 4)?;
        self.st(d + b, m as u64, self.clr.w.ptr)?;
        Ok(d)
    }
    /// 대리자의 Invoke(sig)로 to를 부를 때 첫 자리에 넣을 것. 없으면 첫 자리를 비우고 당긴다.
    fn closed(&self, sig: Mid, to: Mid, this: u32) -> Option<u32> {
        let (n, me) = (self.clr.w.m(sig).params.len(), self.clr.w.m(to));
        if me.fixed() {
            return (me.params.len() == n + 1).then_some(this);
        }
        if this == 0 && me.params.len() + 1 == n {
            return None; // 물건을 나중에 주는 대리자
        }
        Some(if self.clr.w.t(me.ty).rep != Rep::Obj { this + 8 } else { this })
    }
    fn invoke(&mut self, m: Mid, info: u32) -> Go<()> {
        let c = self.body.calls[info as usize].args[0];
        let d = match c.from {
            Src::Slot(at) => self.ld(self.fp + at, 4)? as u32,
            Src::Imm(v) => v as u32, // null을 바로 부른 것
            Src::Addr(_) => return Err("대리자가 칸이 아님".to_string().into()),
        };
        if d == 0 {
            return Err(Halt::Raise("Null", vec![]));
        }
        let (this, to, list) = self.delegate(d)?;
        if list != 0 {
            return self.enter(m, info, 0, 0, 0, None);
        }
        match self.closed(m, to, this) {
            Some(v) => self.enter(to, info, 0, 1, 0, Some(v)),
            None => self.enter(to, info, 0, 1, 8, None),
        }
    }
    /// 여럿을 묶은 대리자의 몸: 목록에서 다음 것을 같은 인자로 부른다. 자리는 stub이 정한다.
    pub fn many(&mut self, o: &Op) -> Go<()> {
        let d = self.m.load(self.fp + HEAD, 4)? as u32;
        let (.., list) = self.delegate(d)?;
        let i = self.m.load(self.fp + o.b, 4)? as u32;
        if i >= self.m.load(list + LEN, 4)? as u32 {
            self.pc = 2;
            return Err(Halt::Moved);
        }
        self.m.store(self.fp + o.b, i as u64 + 1, 4)?;
        let one = self.m.load(list + ITEMS + 4 * i, 4)? as u32;
        let (this, to, _) = self.delegate(one)?;
        let m = self.m.load(self.fp + 8, 4)? as Mid;
        match self.closed(m, to, this) {
            Some(v) => self.enter(to, 0, 0, 1, 0, Some(v)),
            None => self.enter(to, 0, 0, 1, 8, None),
        }
    }

    // ---- 돌아오기 ----

    /// 틀 하나의 (부른 쪽 틀, 부른 명령, 메서드, 표시)
    pub fn head(&self, fp: u32) -> Go<(u32, usize, Mid, u32)> {
        let (a, b) = (self.m.load(fp, 8)?, self.m.load(fp + 8, 8)?);
        Ok((a as u32, (a >> 32) as usize, b as Mid, (b >> 32) as u32))
    }
    pub fn ret(&mut self, o: &Op) -> Go<()> {
        self.back(self.fp + o.b, o.v as u32)
    }
    /// 지금 틀에서 돌아간다. 돌려줄 값은 at에 있다(크기 n).
    pub fn back(&mut self, at: u32, n: u32) -> Go<()> {
        let fp = self.fp;
        let (up, pc, me, flags) = self.head(fp)?;
        let size = self.body.size;
        if flags & CCTOR != 0 {
            let t = self.clr.w.m(me).ty;
            self.clr.set_ready(t, DONE);
        }
        let above = self.head(up)?.2;
        if above == 0 {
            return self.to_caller(up, me, at, n);
        }
        let b = self.body_of(above);
        if flags & (RETRY | CCTOR) == 0 {
            let o = &b.ops[pc];
            let (to, want) = match o.k {
                K::Many => (o.a, o.a),
                _ => (o.a, b.calls[o.c as usize].ret),
            };
            if flags & BOXED != 0 {
                let t = self.clr.w.m(me).ret;
                let v = if t == self.clr.w.known.void { 0 } else { self.boxed(t, at)? };
                self.st(up + to, v as u64, 4)?;
            } else if n > 0 && want > 0 {
                match n {
                    4 | 8 => {
                        let v = self.ld(at, n)?;
                        self.st(up + to, v, n)?;
                    }
                    _ => self.copy(up + to, at, n)?,
                }
            }
            self.pc = pc + 1;
        } else {
            self.pc = pc;
        }
        self.c.r[ESP] = (fp + size) as u64;
        self.fp = up;
        self.body = b;
        Err(Halt::Moved)
    }

    // ---- 형의 준비 ----

    /// 정적 필드를 쓰기 전에 정적 생성자를 부른다.
    pub fn init(&mut self, t: Tid) -> Go<()> {
        let me = self.k.tid();
        match self.clr.w.ready.get(t as usize).copied().unwrap_or(0) {
            DONE => Ok(()),
            BROKEN => {
                let name = self.type_name(t)?;
                Err(Halt::Raise("TypeInit", vec![name as u64, 0]))
            }
            0 => {
                let Some(c) = self.clr.w.t(t).cctor else { return Ok(()) };
                self.clr.set_ready(t, me);
                Err(Halt::First(c, vec![])).or_else(|h| self.first_cctor(h))
            }
            x if x == me => Ok(()),
            _ => {
                // 다른 스레드가 준비하는 중이다. 차례를 넘긴다
                self.k.turn = self.n + 1;
                self.k.resched = true;
                Err(Halt::Moved)
            }
        }
    }
    fn first_cctor(&mut self, h: Halt) -> Go<()> {
        match h {
            Halt::First(c, v) => self.push(c, &v, CCTOR | RETRY),
            h => Err(h),
        }
    }
    fn type_name(&mut self, t: Tid) -> Go<u32> {
        let s = self.clr.w.name(t);
        self.text(&s)
    }

    // ---- 예외 ----
    // 구역의 기록(rec): +0 예외 물건, +4와 +8 갈 곳, +12 하던 일

    /// 예외를 만들어 던지는 C# 함수를 부른다.
    pub fn raise(&mut self, name: &str, v: &[u64]) -> Go<()> {
        let rt = self.clr.w.known.rt;
        let m = self.clr.types().method_named(rt, name)?;
        self.push(m, v, RETRY)
    }
    /// 잡았던 예외를 다른 곳에서 다시 던진다. 지나온 길을 지우지 않고 이어 적는다.
    pub fn again(&mut self, e: u32) -> Go<()> {
        self.look(e, self.fp, self.pc, self.fp, self.pc, 0, true)
    }
    /// 예외 물건을 던진다. fresh면 지나온 길을 새로 적는다.
    pub fn throw(&mut self, e: u32, fresh: bool) -> Go<()> {
        if fresh {
            self.m.store(e + self.clr.trace_at, 0, 4)?;
        }
        self.look(e, self.fp, self.pc, self.fp, self.pc, 0, fresh)
    }
    /// 첫 번째 훑기: 받아 줄 곳을 찾는다. (f, pc)부터 바깥으로, 그 틀의 구역은 i번째부터.
    #[allow(clippy::too_many_arguments)]
    fn look(&mut self, e: u32, from: u32, from_pc: usize, f: u32, pc: usize, i: usize, fresh: bool) -> Go<()> {
        let (mut f, mut pc, mut i) = (f, pc, i);
        let t = self.type_of(e)?;
        loop {
            let (up, up_pc, m, flags) = self.head(f)?;
            if m == 0 {
                // 네이티브 코드가 부른 자리. 그 네이티브를 부른 관리 코드가 있으면 거기서 이어 찾는다
                if up == 0 {
                    return self.unhandled(e, from, from_pc);
                }
                (f, pc, i) = (up, 0, 0);
                continue;
            }
            let b = self.body_of(m);
            let il = b.ops.get(pc).map_or(0, |o| o.il);
            for (j, r) in b.regions.iter().enumerate().skip(i) {
                if r.kind == 1 && pc as u32 >= r.filter && (pc as u32) < r.go && self.m.load(f + r.rec + 12, 4)? != 0 {
                    // 거르는 코드에서 난 예외는 "안 받음"과 같다
                    return self.filtered(f, j, false);
                }
                if il < r.from || il >= r.to {
                    continue;
                }
                match r.kind {
                    0 if self.is(t, r.catch) => return self.found(e, from, from_pc, f, j, fresh),
                    1 => {
                        // 거르는 코드를 그 틀에서 돌린다. 던진 쪽의 틀은 아직 살아 있어야 하므로 스택의 끝은 그대로 둔다
                        self.m.store(f + r.rec, e as u64 | (from as u64) << 32, 8)?;
                        self.m.store(f + r.rec + 8, from_pc as u64 | (1 | (fresh as u64) << 1) << 32, 8)?;
                        self.m.store(f + b.temp, e as u64, 8)?;
                        (self.fp, self.pc) = (f, r.filter as usize);
                        self.body = b;
                        return Err(Halt::Moved);
                    }
                    _ => {}
                }
            }
            if flags & CCTOR != 0 {
                return self.found(e, from, from_pc, f, usize::MAX, fresh);
            }
            (f, pc, i) = (up, up_pc, 0);
        }
    }
    pub fn end_filter(&mut self, o: &Op) -> Go<()> {
        let v = self.m.load(self.fp + o.b, 4)? != 0;
        let b = self.body.clone();
        let j = b.regions.iter().position(|r| r.kind == 1 && self.pc as u32 >= r.filter && (self.pc as u32) < r.go).ok_or_else(|| "거르는 구역 밖의 endfilter".to_string())?;
        self.filtered(self.fp, j, v)
    }
    fn filtered(&mut self, f: u32, j: usize, yes: bool) -> Go<()> {
        let m = self.head(f)?.2;
        let b = self.body_of(m);
        let r = f + b.regions[j].rec;
        let (a, c) = (self.m.load(r, 8)?, self.m.load(r + 8, 8)?);
        self.m.store(r + 12, 0, 4)?;
        let (e, from, from_pc, fresh) = (a as u32, (a >> 32) as u32, c as u32 as usize, c >> 33 & 1 != 0);
        if yes {
            return self.found(e, from, from_pc, f, j, fresh);
        }
        // 이 틀에서 던진 자리: 던진 틀이면 그 명령, 아니면 안쪽을 부른 명령
        let mut pc = from_pc;
        let mut g = from;
        while g != f {
            let h = self.head(g)?;
            (g, pc) = (h.0, if h.2 == 0 { 0 } else { h.1 });
        }
        self.look(e, from, from_pc, f, pc, j + 1, fresh)
    }
    /// 받아 줄 곳을 찾았다. 지나온 길을 적고 두 번째 훑기를 시작한다.
    fn found(&mut self, e: u32, from: u32, from_pc: usize, f: u32, j: usize, fresh: bool) -> Go<()> {
        self.note(e, from, from_pc, f, fresh)?;
        // 던진 자리로 돌아가 거기서부터 마무리 구역을 돌린다
        let m = self.head(from)?.2;
        self.body = self.body_of(m);
        (self.fp, self.pc) = (from, from_pc);
        self.unwind(e, f, j, 0, from_pc)
    }
    /// 두 번째 훑기: 목표 틀까지 가며 finally를 돌린다. pc는 이 틀에서 예외가 난 명령, i는 다음에 볼 구역
    fn unwind(&mut self, e: u32, f: u32, j: usize, i: usize, pc: usize) -> Go<()> {
        let (mut i, mut pc) = (i, pc);
        loop {
            let b = self.body.clone();
            let il = b.ops.get(pc).map_or(0, |o| o.il);
            let end = if self.fp == f { j.min(b.regions.len()) } else { b.regions.len() };
            for x in i..end {
                let r = &b.regions[x];
                if r.kind >= 2 && il >= r.from && il < r.to {
                    self.m.store(self.fp + r.rec, e as u64 | (f as u64) << 32, 8)?;
                    self.m.store(self.fp + r.rec + 8, (j as u32) as u64 | (pc as u64 + 1) << 32, 8)?;
                    self.pc = r.go as usize;
                    return Err(Halt::Moved);
                }
            }
            if self.fp == f && j != usize::MAX {
                let r = &b.regions[j];
                self.m.store(self.fp + r.rec, e as u64, 8)?;
                self.m.store(self.fp + b.temp, e as u64, 8)?;
                self.pc = r.go as usize;
                return Err(Halt::Moved);
            }
            // 이 틀을 버린다
            let done = self.fp == f;
            let (mut up, mut up_pc, m, flags) = self.head(self.fp)?;
            if flags & CCTOR != 0 {
                let t = self.clr.w.m(m).ty;
                self.clr.set_ready(t, BROKEN);
            }
            let mut size = self.body.size;
            let mut fp = self.fp;
            let mut above = self.m.load(up + 8, 4)? as Mid;
            // 네이티브가 부른 자리면, 그 네이티브를 부른 관리 틀까지 사이를 모두 버린다
            while above == 0 {
                (fp, size) = (self.head(up)?.0, 0);
                (up, up_pc) = (fp, 0);
                above = self.head(up)?.2;
            }
            self.c.r[ESP] = (fp + size) as u64;
            self.fp = up;
            self.body = self.body_of(above);
            (pc, i) = (up_pc, 0);
            self.pc = pc;
            if done {
                let t = self.clr.w.m(m).ty;
                let name = self.type_name(t)?;
                return self.raise("TypeInit", &[name as u64, e as u64]);
            }
        }
    }
    /// 구역에서 나간다. 거쳐야 할 마무리 구역이 있으면 안쪽부터 돌린다.
    pub fn leave(&mut self, i: usize) -> Go<()> {
        self.step_out(i, 0)
    }
    fn step_out(&mut self, i: usize, at: usize) -> Go<()> {
        let b = self.body.clone();
        let (list, to) = &b.leaves[i];
        self.pc = match list.get(at) {
            None => *to as usize,
            Some(r) => {
                let r = &b.regions[*r as usize];
                self.m.store(self.fp + r.rec, (i as u64) << 32, 8)?;
                self.m.store(self.fp + r.rec + 8, at as u64, 8)?;
                r.go as usize
            }
        };
        Err(Halt::Moved)
    }
    pub fn end_finally(&mut self, i: usize) -> Go<()> {
        let r = self.fp + self.body.regions[i].rec;
        let (a, c) = (self.m.load(r, 8)?, self.m.load(r + 8, 8)?);
        self.m.store(r + 12, 0, 4)?;
        if c >> 32 == 0 {
            return self.step_out((a >> 32) as usize, c as usize + 1);
        }
        let j = if c as u32 == u32::MAX { usize::MAX } else { c as u32 as usize };
        self.unwind(a as u32, (a >> 32) as u32, j, i + 1, (c >> 32) as usize - 1)
    }
    fn unhandled(&mut self, e: u32, from: u32, from_pc: usize) -> Go<()> {
        self.note(e, from, from_pc, 0, true)?;
        self.raise("Unhandled", &[e as u64])
    }
    /// 예외가 지나온 길을 글로 적어 예외 물건에 덧붙인다.
    fn note(&mut self, e: u32, from: u32, from_pc: usize, to: u32, fresh: bool) -> Go<()> {
        let mut s = String::new();
        let (mut f, mut first) = (from, !fresh);
        let _ = from_pc;
        loop {
            let (up, _, m, _) = self.head(f)?;
            if m != 0 {
                let me = self.clr.w.m(m);
                // 예외를 만드는 우리 도우미는 진짜에는 없다. `throw;`이면 던진 틀은 이미 적혀 있다
                if me.ty != self.clr.w.known.rt && !std::mem::take(&mut first) {
                    if !s.is_empty() {
                        s += "\r\n";
                    }
                    s += &format!("   at {}", self.clr.types().full(m));
                }
            }
            if f == to || up == 0 {
                break;
            }
            f = up;
        }
        let at = e + self.clr.trace_at;
        let old = self.m.load(at, 4)? as u32;
        if old != 0 {
            let mut b = self.read_text(old)?;
            if !s.is_empty() {
                b += "\r\n";
            }
            s = b + &s;
        }
        let v = self.text(&s)?;
        self.m.store(at, v as u64, 4)?;
        Ok(())
    }
    /// 지금 스택의 메서드들(안쪽부터)
    pub fn walk(&mut self) -> Go<Vec<Mid>> {
        let mut v = vec![];
        let mut f = self.fp;
        while f != 0 {
            let h = self.head(f)?;
            if h.2 != 0 {
                v.push(h.2);
            }
            f = h.0;
        }
        Ok(v)
    }
}

/// 몸이 없는 메서드(윈도우 함수, 본체의 함수, 대리자의 Invoke)가 부를 때 쓸 틀
fn stub(w: &mut Types, m: Mid) -> Res<Body> {
    let (lay, end) = layout(w, m)?;
    let me = w.methods[m as usize].clone();
    let op = |k, a, b, v| Op { k, x: 0, a, b, c: 0, v, il: 0 };
    if me.impl_flags & 0x1000 != 0 {
        // 가상으로 부르거나 대리자로 부른 본체의 함수
        let n = if me.ret == w.known.void { 0 } else { w.room(me.ret)?.0 };
        let args = lay.iter().map(|(at, _, n)| Arg { from: Src::Slot(*at), size: (*n).max(4), to: *at }).collect();
        let mut b = Body::only(vec![op(K::Icall, end, 0, icall_op(w, m)), op(K::Ret, 0, end, if n == 0 { 0 } else { n.max(4) as u64 })], end + 8, vec![]);
        b.calls.push(CallInfo { args, ret: n });
        return Ok(b);
    }
    if me.impl_flags & 3 != 3 {
        // 인자 뒤에 네이티브로 넘길 임시 자리의 주소를 인자마다 한 칸, 그리고 결과를 둘 자리
        return Ok(Body::only(vec![op(K::Fail, 0, 0, u64::MAX)], end + 8 * lay.len() as u32 + 32, vec![]));
    }
    let last = lay.last().map_or(end, |l| l.0);
    let step = |x, a, b, c| Op { k: K::Later, x, a, b, c, v: m as u64, il: 0 };
    if &*me.name == "BeginInvoke" {
        let mut b = Body::only(vec![step(0, end, 0, 0), op(K::Ret, 0, end, 4)], end + 8, vec![]);
        b.calls.push(CallInfo { args: vec![], ret: 4 });
        return Ok(b);
    }
    if &*me.name == "EndInvoke" {
        let n = if me.ret == w.known.void { 0 } else { w.room(me.ret)?.0.max(4) };
        let mut b = Body::only(vec![step(1, end, last, 1), step(2, 0, end, 0), step(3, end, last, 0), op(K::Ret, 0, end, n as u64)], end + compile::round(n) + 8, vec![]);
        b.clear = (end, 8);
        b.calls.extend([CallInfo { args: vec![], ret: n }, CallInfo { args: vec![], ret: 4 }]);
        return Ok(b);
    }
    if &*me.name != "Invoke" {
        return Err(format!("대리자의 {}", me.name));
    }
    let n = if me.ret == w.known.void { 0 } else { w.room(me.ret)?.0 };
    let (i, r) = (end, end + 8);
    let args = lay.iter().map(|(at, t, n)| Arg { from: Src::Slot(*at), size: if *t == 0 { 4 } else { (*n).max(4) }, to: *at }).collect();
    let v = if n == 0 || w.t(me.ret).rep == Rep::Vt { n } else { n.max(4) };
    // 0: 다음 것을 부른다, 1: 되풀이, 2: 마지막 결과를 돌려준다
    let ops = vec![op(K::Many, if n > 0 { r } else { 0 }, i, 0), op(K::Jmp, 0, 0, 0), op(K::Ret, 0, r, v as u64)];
    let mut b = Body::only(ops, r + compile::round(n) + 8, vec![]);
    b.calls.push(CallInfo { args, ret: n });
    b.clear = (i, r + compile::round(n));
    Ok(b)
}
