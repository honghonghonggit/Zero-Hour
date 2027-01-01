//! .NET의 메모리. 물건은 한 번 놓이면 움직이지 않는다. 그래서 그 주소를 윈도우 함수에 그대로 넘겨도 된다.
//!
//! 64KB 덩어리를 같은 크기의 칸으로 나눠 쓴다. 빈 칸은 첫 4바이트(형 번호)가 0이고, 다음 4바이트가 그다음 빈 칸을 가리킨다.
//! 정리할 때는 스택에 있는 수를 모두 "주소일지도 모른다"고 보고, 물건 속은 형에 적힌 칸만 따라간다.
use super::compile::{CHARS, ITEMS, LEN};
use super::run::*;
use super::types::*;
use crate::cpu::{Kind, Trace, ESP};
use crate::mem::{self, Mem};
use crate::win::sched::TState;
use crate::win::Kernel;
use std::collections::BTreeMap;
use std::rc::Rc;

const SIZES: [u32; 30] = [16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384, 448, 512, 640, 768, 1024, 1280, 1536, 2048, 2720, 4096, 5456, 6552, 8192];
const BLOCK: u32 = 0x10000;
/// 이만큼 새로 만들 때마다 정리한다(살아남은 것이 더 많으면 그만큼)
const LIMIT: u64 = 8 << 20;
/// 물건을 놓기 시작하는 자리
const FIRST: u32 = 0x2000_0000;

#[derive(Clone)]
pub struct Heap {
    free: [u32; SIZES.len()],
    /// 아직 한 번도 쓰지 않은 구간
    fresh: [(u32, u32); SIZES.len()],
    /// 덩어리의 시작 → (칸 크기, 덩어리 크기). 큰 물건은 칸 크기가 0이고 덩어리 하나를 혼자 쓴다
    blocks: Rc<BTreeMap<u32, (u32, u32)>>,
    seg: (u32, u32),
    next: u32,
    pub since: u64,
    pub limit: u64,
    pub live: u64,
    pub runs: u32,
}
impl Default for Heap {
    fn default() -> Self {
        Heap { free: Default::default(), fresh: Default::default(), blocks: Rc::default(), seg: (0, 0), next: FIRST, since: 0, limit: LIMIT, live: 0, runs: 0 }
    }
}

fn reserve(m: &mut Mem, k: &mut Kernel, from: u32, n: u32) -> Option<u32> {
    let a = m.find_free(from, n).or_else(|| m.find_free(0x0800_0000, n))?;
    m.map(a, n, mem::R | mem::W);
    Rc::make_mut(&mut k.blocks).insert(a, n);
    Some(a)
}

impl<T: Trace> Run<'_, T> {
    /// n바이트짜리 물건을 만든다. 속은 0이다.
    pub fn alloc(&mut self, t: Tid, n: u32) -> Go<u32> {
        self.clr.heap.since += n as u64 + 16;
        let i = SIZES.partition_point(|s| *s < n);
        let a = if i == SIZES.len() {
            self.large(n)?
        } else {
            let size = SIZES[i];
            let h = &mut self.clr.heap;
            if h.free[i] != 0 {
                let a = h.free[i];
                h.free[i] = self.m.load(a + 4, 4)? as u32;
                self.fill(a, 0, size)?;
                a
            } else {
                if h.fresh[i].0 + size > h.fresh[i].1 {
                    self.grow(i)?;
                }
                let f = &mut self.clr.heap.fresh[i];
                f.0 += size;
                f.0 - size
            }
        };
        self.st(a, t as u64, 4)?;
        Ok(a)
    }
    fn grow(&mut self, i: usize) -> Go<()> {
        if self.clr.heap.seg.0 == self.clr.heap.seg.1 {
            let a = reserve(self.m, self.k, FIRST, 1 << 20).ok_or(Halt::Raise("Memory", vec![]))?;
            self.clr.heap.seg = (a, a + (1 << 20));
        }
        let h = &mut self.clr.heap;
        let a = h.seg.0;
        h.seg.0 += BLOCK;
        h.fresh[i] = (a, a + BLOCK / SIZES[i] * SIZES[i]);
        Rc::make_mut(&mut h.blocks).insert(a, (SIZES[i], BLOCK));
        Ok(())
    }
    fn large(&mut self, n: u32) -> Go<u32> {
        if n > 0x7000_0000 {
            return Err(Halt::Raise("Memory", vec![]));
        }
        let n = n.next_multiple_of(BLOCK);
        let a = reserve(self.m, self.k, self.clr.heap.next, n).ok_or(Halt::Raise("Memory", vec![]))?;
        self.clr.heap.next = a + n;
        Rc::make_mut(&mut self.clr.heap.blocks).insert(a, (0, n));
        Ok(a)
    }

    pub fn new_array(&mut self, t: Tid, n: u32) -> Go<u32> {
        if (n as i32) < 0 {
            return Err(Halt::Raise("Overflow", vec![]));
        }
        let Shape::Sz(e) = self.clr.w.t(t).shape else { return Err("배열이 아닌 형".to_string().into()) };
        let size = self.clr.types().room(e)?.0;
        let all = (size as u64 * n as u64).saturating_add(ITEMS as u64);
        if all > 0x7000_0000 {
            return Err(Halt::Raise("Memory", vec![]));
        }
        let a = self.alloc(t, all as u32)?;
        self.st(a + LEN, n as u64, 4)?;
        Ok(a)
    }
    /// 여러 차원 배열. 재료가 차원의 두 배면 (시작, 길이)가 번갈아 온다.
    pub fn new_md(&mut self, t: Tid, v: &[u64]) -> Go<u32> {
        let Shape::Md(e, rank) = self.clr.w.t(t).shape else {
            // 1차원 배열을 이 방법으로 만드는 언어도 있다
            return self.new_array(t, v[0] as u32);
        };
        let r = rank as usize;
        let dims: Vec<(u32, u32)> = if v.len() == 2 * r { v.chunks(2).map(|c| (c[1] as u32, c[0] as u32)).collect() } else { v.iter().map(|n| (*n as u32, 0)).collect() };
        if dims.iter().any(|d| (d.0 as i32) < 0) {
            return Err(Halt::Raise("Overflow", vec![]));
        }
        let size = self.clr.types().room(e)?.0;
        let n = dims.iter().fold(1u64, |a, d| a.saturating_mul(d.0 as u64));
        let all = n.saturating_mul(size as u64).saturating_add((ITEMS + 8 * rank) as u64);
        if all > 0x7000_0000 {
            return Err(Halt::Raise("Memory", vec![]));
        }
        let a = self.alloc(t, all as u32)?;
        self.st(a + LEN, n, 4)?;
        for (i, d) in dims.iter().enumerate() {
            self.st(a + ITEMS + 8 * i as u32, d.0 as u64 | (d.1 as u64) << 32, 8)?;
        }
        Ok(a)
    }
    pub fn new_text(&mut self, n: u32) -> Go<u32> {
        let t = self.clr.w.known.string;
        let a = self.alloc(t, CHARS + 2 * n + 2)?;
        self.st(a + LEN, n as u64, 4)?;
        Ok(a)
    }
    pub fn text16(&mut self, s: &[u16]) -> Go<u32> {
        let a = self.new_text(s.len() as u32)?;
        let b: Vec<u8> = s.iter().flat_map(|c| c.to_le_bytes()).collect();
        self.m.write_bytes(a + CHARS, &b)?;
        if T::ON {
            for i in (0..b.len() as u32).step_by(128) {
                self.t.mem(true, a + CHARS + i, (b.len() as u32 - i).min(128));
            }
        }
        Ok(a)
    }
    pub fn text(&mut self, s: &str) -> Go<u32> {
        let v: Vec<u16> = s.encode_utf16().collect();
        self.text16(&v)
    }
    /// 본체가 직접 바꿔 적은 글자의 내력. from에 있던 a바이트짜리 n개가 to의 b바이트짜리 k개가 됐다.
    pub fn carry(&mut self, from: u32, a: u32, n: u32, to: u32, b: u32, k: u32) {
        if !T::ON || n == 0 || k == 0 {
            return;
        }
        if n == k {
            for i in 0..n {
                self.t.insn(self.eip(), Kind::Mix);
                self.t.mem(false, from + a * i, a);
                self.t.mem(true, to + b * i, b);
            }
            self.t.insn(self.eip(), Kind::Mix);
            return;
        }
        // 글자 수가 달라졌다면 어느 글자가 어디로 갔는지 모르므로 모두가 모두의 재료라고 적는다
        self.t.insn(self.eip(), Kind::Mix);
        for (def, at, all) in [(false, from, a * n), (true, to, b * k)] {
            for i in (0..all).step_by(128) {
                self.t.mem(def, at + i, (all - i).min(128));
            }
        }
        self.t.insn(self.eip(), Kind::Mix);
    }
    pub fn read16(&self, o: u32) -> Go<Vec<u16>> {
        if o == 0 {
            return Ok(vec![]);
        }
        let n = self.m.load(o + LEN, 4)? as u32;
        Ok(self.m.read_bytes(o + CHARS, 2 * n)?.chunks(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect())
    }
    pub fn read_text(&self, o: u32) -> Go<String> {
        Ok(String::from_utf16_lossy(&self.read16(o)?))
    }
    /// 코드에 적힌 글자. 같은 글자는 늘 같은 물건이다.
    pub fn literal(&mut self, asm: u32, i: u32) -> Go<u32> {
        if let Some(o) = self.clr.strs.get(&(asm, i)) {
            return Ok(*o);
        }
        let s = self.clr.w.asms[asm as usize].m.text(i);
        let o = self.intern(&s)?;
        // 코드에 적힌 글자도 실행 파일에 박혀 있던 값이다. "비밀번호"를 열쇠로 쓰는 프로그램이 많다
        let a = &self.clr.w.asms[asm as usize];
        if let (true, Some(at)) = (T::ON, a.m.text_at(i)) {
            let (from, n) = (a.base + at, 2 * s.len() as u32);
            for i in (0..n).step_by(128) {
                self.t.insn(self.eip(), Kind::Move);
                self.t.mem(false, from + i, (n - i).min(128));
                self.t.mem(true, o + CHARS + i, (n - i).min(128));
            }
            self.t.insn(self.eip(), Kind::Mix);
        }
        Rc::make_mut(&mut self.clr.strs).insert((asm, i), o);
        Ok(o)
    }
    pub fn intern(&mut self, s: &[u16]) -> Go<u32> {
        if let Some(o) = self.clr.pool.get(s) {
            return Ok(*o);
        }
        let o = self.text16(s)?;
        Rc::make_mut(&mut self.clr.pool).insert(s.to_vec(), o);
        Ok(o)
    }
    /// 이 스레드만의 정적 필드들이 있는 자리
    pub fn locals(&mut self) -> Go<u32> {
        let at = self.k.teb + super::TEB_LOCALS;
        let v = self.m.load(at, 4)? as u32;
        if v != 0 {
            return Ok(v);
        }
        let a = reserve(self.m, self.k, 0x0a00_0000, super::LOCALS).ok_or(Halt::Raise("Memory", vec![]))?;
        self.m.store(at, a as u64, 4)?;
        Ok(a)
    }

    // ---- 정리 ----

    /// 많이 만들었으면 정리한다. 물건을 만드는 명령의 첫머리에서만 부른다. 그때는 모든 값이 틀 안에 있다.
    pub fn sweep_if_due(&mut self) -> Go<()> {
        if self.clr.heap.since >= self.clr.heap.limit {
            self.collect()?;
        }
        self.bury()
    }
    /// 죽은 물건의 마무리(finalizer)를 부른다. 진짜는 스레드가 따로 있지만 여기서는 이 스레드가 잠깐 맡는다.
    pub fn bury(&mut self) -> Go<()> {
        if self.clr.dying.is_empty() || self.clr.burying {
            return Ok(());
        }
        self.clr.burying = true;
        let rt = self.clr.w.known.rt;
        let m = self.clr.types().method_named(rt, "Bury")?;
        Err(Halt::First(m, vec![]))
    }
    pub fn collect(&mut self) -> Go<()> {
        let w = self.clr.w.clone();
        let clr = &mut *self.clr;
        let mut g = Mark { b: clr.heap.blocks.iter().map(|(a, (s, n))| (*a, *s, *n, vec![0u64; if *s == 0 { 1 } else { (n / s) as usize / 64 + 1 }])).collect(), todo: vec![] };
        // 스택과 레지스터. 수인지 주소인지 모르므로 가리키는 물건이 있으면 살린다
        for (i, t) in self.k.threads.iter().enumerate() {
            if t.proc != self.k.proc || t.state == TState::Dead {
                continue;
            }
            let r = if i == self.k.cur { &self.c.r } else { &t.cpu.r };
            r.iter().for_each(|v| g.maybe(self.m, *v as u32));
            let top = t.stack.0 + t.stack.1;
            let from = (r[ESP] as u32).clamp(t.stack.0, top) & !3;
            g.range(self.m, from, top - from);
            let own = self.m.load(t.teb + super::TEB_LOCALS, 4)? as u32;
            if own != 0 {
                g.range(self.m, own, super::LOCALS);
            }
        }
        for t in &w.rooted {
            let t = w.t(*t);
            for r in &t.static_refs {
                g.maybe(self.m, self.m.load(t.statics + r, 4)? as u32);
            }
        }
        let held = clr.strs.values().chain(clr.pool.values()).copied();
        let held = held.chain(clr.handles.iter().filter(|h| h.0 > 1).map(|h| h.1)).chain(clr.thunks.iter().map(|t| t.0)).chain(clr.dying.iter().copied()).chain(clr.locks.keys().copied()).collect::<Vec<_>>();
        held.into_iter().for_each(|o| g.maybe(self.m, o));
        g.run(self.m, &w)?;
        // 마무리가 있는데 죽은 것은 한 번 살려서 마무리를 부른다. 약한 손잡이는 그보다 먼저 끊긴다
        let weak = |g: &Mark, h: &(u8, u32), kind: u8| h.0 == kind && h.1 != 0 && !g.alive(h.1);
        if clr.handles.iter().any(|h| weak(&g, h, 0)) {
            Rc::make_mut(&mut clr.handles).iter_mut().filter(|h| weak(&g, h, 0)).for_each(|h| h.1 = 0);
        }
        let dead: Vec<u32> = clr.finals.iter().copied().filter(|o| !g.alive(*o)).collect();
        if !dead.is_empty() {
            Rc::make_mut(&mut clr.finals).retain(|o| g.alive(*o));
            dead.iter().for_each(|o| g.maybe(self.m, *o));
            g.run(self.m, &w)?;
            Rc::make_mut(&mut clr.dying).extend(dead);
        }
        if clr.handles.iter().any(|h| weak(&g, h, 1)) {
            Rc::make_mut(&mut clr.handles).iter_mut().filter(|h| weak(&g, h, 1)).for_each(|h| h.1 = 0);
        }
        // 표시되지 않은 칸을 빈 칸으로 잇는다
        let h = &mut clr.heap;
        h.free = Default::default();
        let mut live = 0u64;
        for (a, size, n, bits) in g.b.iter().rev() {
            if *size == 0 {
                if bits[0] & 1 == 0 {
                    self.m.unmap(*a, *n);
                    Rc::make_mut(&mut h.blocks).remove(a);
                    Rc::make_mut(&mut self.k.blocks).remove(a);
                    h.next = h.next.min(*a);
                } else {
                    live += *n as u64;
                }
                continue;
            }
            let c = SIZES.iter().position(|s| s == size).unwrap();
            let end = if h.fresh[c].1 > *a && h.fresh[c].1 <= a + n { h.fresh[c].0 } else { a + n / size * size };
            for i in (0..(end - a) / size).rev() {
                let p = a + i * size;
                if bits[i as usize / 64] >> (i % 64) & 1 != 0 {
                    live += *size as u64;
                    continue;
                }
                let link = (h.free[c] as u64) << 32;
                if self.m.load(p, 8)? != link {
                    self.m.store(p, link, 8)?;
                }
                h.free[c] = p;
            }
        }
        (h.since, h.live, h.limit) = (0, live, live.max(LIMIT));
        h.runs += 1;
        Ok(())
    }
}

struct Mark {
    /// (시작, 칸 크기, 덩어리 크기, 표시)
    b: Vec<(u32, u32, u32, Vec<u64>)>,
    todo: Vec<u32>,
}
impl Mark {
    fn find(&self, a: u32) -> Option<(usize, u32)> {
        let i = self.b.partition_point(|b| b.0 <= a).checked_sub(1)?;
        let (s, size, n, _) = &self.b[i];
        (a - s < *n).then(|| (i, if *size == 0 { 0 } else { (a - s) / size }))
    }
    fn alive(&self, a: u32) -> bool {
        self.find(a).is_none_or(|(i, c)| self.b[i].3.get(c as usize / 64).is_some_and(|w| w >> (c % 64) & 1 != 0))
    }
    fn maybe(&mut self, m: &Mem, a: u32) {
        if a < 0x10000 {
            return;
        }
        let Some((i, c)) = self.find(a) else { return };
        let b = &mut self.b[i];
        let p = b.0 + c * b.1;
        let Some(w) = b.3.get_mut(c as usize / 64) else { return };
        if *w >> (c % 64) & 1 == 0 && m.load(p, 4).is_ok_and(|t| t != 0) {
            *w |= 1 << (c % 64);
            self.todo.push(p);
        }
    }
    fn range(&mut self, m: &Mem, a: u32, n: u32) {
        let b = m.read_bytes(a, n).unwrap_or_default();
        for c in b.chunks_exact(4) {
            self.maybe(m, u32::from_le_bytes(c.try_into().unwrap()));
        }
    }
    fn run(&mut self, m: &Mem, w: &Types) -> Go<()> {
        while let Some(o) = self.todo.pop() {
            let t = w.t(m.load(o, 4)? as Tid);
            let (e, at) = match t.shape {
                Shape::Sz(e) => (e, o + ITEMS),
                Shape::Md(e, r) => (e, o + ITEMS + 8 * r),
                _ => {
                    for r in t.refs.iter() {
                        self.maybe(m, m.load(o + 8 + r, 4)? as u32);
                    }
                    continue;
                }
            };
            let n = m.load(o + LEN, 4)? as u32;
            let e = w.t(e);
            if e.rep == Rep::Obj {
                self.range(m, at, 4 * n);
            } else if e.rep == Rep::Vt && !e.refs.is_empty() {
                for i in 0..n {
                    for r in e.refs.iter() {
                        self.maybe(m, m.load(at + i * e.size + r, 4)? as u32);
                    }
                }
            }
        }
        Ok(())
    }
}
