//! 스레드와 기다리기. 여러 스레드가 CPU 하나를 명령 수로 나눠 쓴다. 순서가 늘 같아서 되감아도 똑같이 돈다.
//!
//! 기다리는 함수는 "아직 안 됨"이면 `block`을 돌려주고 멈춘다. 깨어나면 같은 함수를 처음부터 다시 실행해
//! 조건을 한 번 더 확인한다. 그래서 기다림의 중간 상태를 따로 간직할 일이 거의 없다.
use super::*;
use crate::apis;
use crate::mem;
use std::rc::Rc;

/// 스레드 하나가 이어서 쓰는 명령 수. 5ms에 해당한다.
pub const TURN: u64 = 50_000;
/// 사람의 입력을 기다리는 열쇠
pub const INPUT: u64 = 1 << 40;
pub const OBJ: u64 = 1 << 32;
/// 메시지가 오기를 기다리는 스레드의 열쇠. 아래쪽은 스레드 번호
pub const POKE: u64 = 1 << 42;

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum TState {
    Run,
    Wait,
    Dead,
}
#[derive(Clone, Debug, PartialEq)]
pub struct Thread {
    pub id: u32,
    /// 어느 프로그램의 스레드인가
    pub proc: usize,
    /// 쉬는 동안의 레지스터. 돌고 있는 스레드의 것은 Machine이 쥐고 있다.
    pub cpu: Cpu,
    pub teb: u32,
    pub stack: (u32, u32),
    /// 처음 돌기 시작한 함수
    pub start: u32,
    pub state: TState,
    pub suspend: u32,
    /// 이 시각(ms)이 되면 깨어난다
    pub deadline: Option<u64>,
    pub keys: Vec<u64>,
    /// 시간이 다 돼서가 아니라 누가 깨워서 일어났다
    pub woken: bool,
    /// 조건 변수처럼 두 단계로 기다리는 함수의 단계
    pub phase: u32,
    pub exit: u32,
    pub obj: u32,
    pub prio: i32,
    /// 다른 스레드가 메시지를 보냈다고 알렸다(ZhPoke)
    pub poked: bool,
    /// 이 스레드에 맡긴 일(QueueUserAPC): 함수와 인자
    pub apc: Vec<(u32, [u64; 3])>,
}

impl Thread {
    pub fn new(proc: usize, id: u32, teb: u32, stack: (u32, u32), obj: u32) -> Self {
        Thread { id, proc, cpu: Cpu::new(), teb, stack, start: 0, state: TState::Run, suspend: 0, deadline: None, keys: vec![], woken: false, phase: 0, exit: 259, obj, prio: 0, poked: false, apc: vec![] }
    }
}

/// 기다릴 수 있는 것들. 손잡이 여럿이 하나를 가리킬 수 있다.
#[derive(Clone, Debug, PartialEq)]
pub enum Obj {
    Event { manual: bool, on: bool },
    Mutex { owner: u32, count: u32 },
    Sem { count: i32, max: i32 },
    Thread(u32),
    /// 프로그램 하나. 끝나면 신호가 온다
    Proc(usize),
    Timer { manual: bool, on: bool, at: Option<u64>, every: u32 },
}

impl Kernel {
    pub fn me(&mut self) -> &mut Thread {
        let c = self.cur;
        &mut self.threads[c]
    }
    /// 메모리 주소로 기다리는 열쇠. 같은 주소라도 프로그램마다 다른 곳이다.
    pub fn key(&self, a: u32) -> u64 {
        a as u64 | (self.proc as u64) << 44
    }
    pub fn tid(&self) -> u32 {
        self.threads[self.cur].id
    }
    /// 열쇠를 기다리는 스레드를 깨운다. 하나만 깨울 수도 있다.
    pub fn wake(&mut self, key: u64, one: bool) {
        for t in &mut self.threads {
            if t.state == TState::Wait && t.keys.contains(&key) {
                t.state = TState::Run;
                t.woken = true;
                self.resched = true;
                if one {
                    break;
                }
            }
        }
    }
    pub fn new_obj(&mut self, o: Obj) -> u32 {
        self.next_obj += 1;
        Rc::make_mut(&mut self.objs).insert(self.next_obj, o);
        self.next_obj
    }
    pub fn obj_of(&self, h: u32) -> Option<u32> {
        match self.hnd(h) {
            Some(Handle::Obj(o)) => Some(*o),
            _ => None,
        }
    }
    pub fn alive(&self) -> usize {
        self.threads.iter().filter(|t| t.state != TState::Dead).count()
    }
    /// 다음에 돌 스레드. 돌아가며 고른다.
    fn next(&self) -> Option<usize> {
        let n = self.threads.len();
        (1..=n).map(|i| (self.cur + i) % n).find(|i| self.threads[*i].state == TState::Run && self.threads[*i].suspend == 0)
    }
    /// 시간이 다 된 스레드와 타이머를 깨운다.
    pub fn expire(&mut self, now: u64) {
        for t in &mut self.threads {
            if t.state == TState::Wait && t.deadline.is_some_and(|d| d <= now) {
                t.state = TState::Run;
            }
        }
        if !self.timers {
            return;
        }
        let due: Vec<u32> = self.objs.iter().filter(|(_, o)| matches!(o, Obj::Timer { at: Some(a), .. } if *a <= now)).map(|x| *x.0).collect();
        for id in due {
            if let Some(Obj::Timer { on, at, every, .. }) = Rc::make_mut(&mut self.objs).get_mut(&id) {
                *on = true;
                *at = if *every > 0 { Some(now + *every as u64) } else { None };
            }
            self.wake(OBJ | id as u64, false);
        }
    }
    /// 모두가 기다릴 때, 가장 먼저 올 시각
    pub fn earliest(&self) -> Option<u64> {
        let t = self.threads.iter().filter(|t| t.state == TState::Wait && t.suspend == 0).filter_map(|t| t.deadline);
        // 아무도 기다리지 않는 타이머까지 세면 시계가 끝없이 돈다.
        let awaited = |id: &u32| self.threads.iter().any(|t| t.state == TState::Wait && t.keys.contains(&(OBJ | *id as u64)));
        let o = self.objs.iter().filter(|_| self.timers).filter_map(|(id, o)| if let Obj::Timer { at, .. } = o { at.filter(|_| awaited(id)) } else { None });
        t.chain(o).min()
    }
    /// 스레드를 바꾼다. 돌 수 있는 것이 없으면 false.
    pub fn switch(&mut self, cpu: &mut Cpu, n: u64) -> bool {
        let Some(i) = self.next() else { return false };
        if i != self.cur {
            self.threads[self.cur].cpu = cpu.clone();
            *cpu = self.threads[i].cpu.clone();
            self.cur = i;
            self.teb = self.threads[i].teb;
        }
        // 혼자여도 가끔은 돌아와 벽시계(process::clock)를 맞춘다. 그 시계만 보며 기다리는 프로그램이 있다
        self.turn = n + if self.alive() > 1 { self.slice } else { 4 * PER_MS };
        true
    }
    pub fn finish(&mut self, i: usize, code: u32) {
        let t = &mut self.threads[i];
        if t.state == TState::Dead {
            return;
        }
        (t.state, t.exit) = (TState::Dead, code);
        t.keys.clear();
        let (o, tid) = (t.obj, t.id);
        self.resched = true;
        self.wake(OBJ | o as u64, false);
        // 쥐고 있던 잠금은 버려진 것으로 풀린다.
        let held: Vec<u32> = self.objs.iter().filter(|(_, o)| matches!(o, Obj::Mutex { owner, .. } if *owner == tid)).map(|x| *x.0).collect();
        for id in held {
            Rc::make_mut(&mut self.objs).insert(id, Obj::Mutex { owner: 0, count: LEFT });
            self.wake(OBJ | id as u64, false);
        }
    }
}

impl Ctx<'_> {
    /// 이 스레드를 재운다. timeout은 처음 잠들 때의 것만 쓴다.
    pub fn block(&mut self, keys: Vec<u64>, timeout: u32) -> R {
        let now = self.ms();
        let t = self.k.me();
        if t.deadline.is_none() && timeout != INVALID {
            t.deadline = Some(now + timeout as u64);
        }
        t.keys = keys;
        t.woken = false;
        t.state = TState::Wait;
        Err(Stop::Block)
    }
    pub fn timed_out(&mut self) -> bool {
        let now = self.ms();
        self.k.me().deadline.is_some_and(|d| d <= now)
    }
}

/// 쥐고 있던 스레드가 놓지 않고 끝난 잠금
const LEFT: u32 = u32::MAX;
/// 신호가 왔는가. 왔으면 받아 간다(자동 이벤트는 꺼지고 세마포어는 줄어든다).
fn take(k: &mut Kernel, o: u32, really: bool) -> Option<bool> {
    let tid = k.tid();
    let v = k.objs.get(&o)?.clone();
    let (ok, new) = match v {
        Obj::Event { manual, on } => (on, Obj::Event { manual, on: on && manual }),
        Obj::Mutex { owner, count } => (owner == 0 || owner == tid, Obj::Mutex { owner: tid, count: if count == LEFT { 1 } else { count + 1 } }),
        Obj::Sem { count, max } => (count > 0, Obj::Sem { count: count - 1, max }),
        Obj::Thread(t) => return Some(k.threads.iter().find(|x| x.id == t).is_none_or(|x| x.state == TState::Dead)),
        Obj::Proc(i) => return Some(k.procs[i].exit.is_some()),
        Obj::Timer { manual, on, at, every } => (on, Obj::Timer { manual, on: on && manual, at, every }),
    };
    if ok && really {
        Rc::make_mut(&mut k.objs).insert(o, new);
    }
    Some(ok)
}

pub fn wait(x: &mut Ctx, handles: &[u32], all: bool, t: u32, alert: bool) -> R {
    if alert && !x.k.me().apc.is_empty() {
        return Ok(0xc0); // 맡은 일을 처리하고 온다. 부르는 쪽(kernel32.c)이 실행한다
    }
    let mut ids = vec![];
    for h in handles {
        match x.k.hnd(*h) {
            Some(Handle::Obj(o)) => ids.push(Some(*o)),
            // 파일이나 표준 입출력은 늘 준비된 것으로 본다.
            Some(_) => ids.push(None),
            None => {
                x.err(6);
                return Ok(INVALID);
            }
        }
    }
    let ready: Vec<bool> = ids.iter().map(|o| o.is_none_or(|o| take(x.k, o, false).unwrap_or(true))).collect();
    // 쥔 채로 끝난 스레드가 남긴 잠금이면 결과에 0x80을 더해 알린다.
    let left = |k: &Kernel, o: u32| if matches!(k.objs.get(&o), Some(Obj::Mutex { count: LEFT, .. })) { 0x80 } else { 0 };
    if all && !ready.is_empty() && ready.iter().all(|r| *r) {
        let v = ids.iter().flatten().map(|o| left(x.k, *o)).max().unwrap_or(0);
        for o in ids.iter().flatten() {
            take(x.k, *o, true);
        }
        return Ok(v);
    }
    if !all {
        if let Some(i) = ready.iter().position(|r| *r) {
            let v = ids[i].map_or(0, |o| left(x.k, o));
            if let Some(o) = ids[i] {
                take(x.k, o, true);
            }
            return Ok(v + i as u32);
        }
    }
    if t == 0 || x.timed_out() {
        return Ok(0x102);
    }
    let keys = ids.iter().flatten().map(|o| OBJ | *o as u64).collect();
    x.block(keys, t)
}

fn new_handle(x: &mut Ctx, name: u32, wide: bool, o: Obj) -> R {
    let mut key = String::new();
    if name != 0 {
        key = if wide { x.s::<true>(name)? } else { x.s::<false>(name)? };
    }
    x.err(0);
    if !key.is_empty() {
        if let Some(id) = x.k.names.get(&key).copied().filter(|i| x.k.objs.contains_key(i)) {
            x.err(183);
            let h = x.k.open(Handle::Obj(id));
            x.pass(h, x.a(0)?)?;
            return Ok(h);
        }
    }
    let id = x.k.new_obj(o);
    if !key.is_empty() {
        Rc::make_mut(&mut x.k.names).insert(key, id);
    }
    let h = x.k.open(Handle::Obj(id));
    x.pass(h, x.a(0)?)?;
    Ok(h)
}
fn open_named<const W: bool>(x: &mut Ctx) -> R {
    let key = x.s::<W>(x.a(2)?)?;
    match x.k.names.get(&key).copied() {
        Some(id) => Ok(x.k.open(Handle::Obj(id))),
        None => Ok(x.err(2)),
    }
}
fn set_event(x: &mut Ctx, v: bool) -> R {
    let h = x.a(0)?;
    Ok(if set_event_of(x, h, v) { TRUE } else { x.err(6) })
}
pub fn set_event_of(x: &mut Ctx, h: u32, v: bool) -> bool {
    let Some(id) = x.k.obj_of(h) else { return false };
    set_event_obj(x, id, v);
    true
}
/// 손잡이가 아니라 물건의 번호로. 다른 프로그램이 건 일을 대신 끝낼 때 쓴다.
pub fn set_event_obj(x: &mut Ctx, id: u32, v: bool) {
    if let Some(Obj::Event { on, .. }) = Rc::make_mut(&mut x.k.objs).get_mut(&id) {
        *on = v;
    }
    if v {
        x.k.wake(OBJ | id as u64, false);
    }
}
fn mutex(x: &mut Ctx, own: bool, name: u32, wide: bool) -> R {
    let o = if own { Obj::Mutex { owner: x.k.tid(), count: 1 } } else { Obj::Mutex { owner: 0, count: 0 } };
    new_handle(x, name, wide, o)
}
fn release_mutex(x: &mut Ctx) -> R {
    let (id, me) = (x.k.obj_of(x.a(0)?), x.k.tid());
    let Some(id) = id else { return Ok(x.err(6)) };
    if let Some(Obj::Mutex { owner, count }) = Rc::make_mut(&mut x.k.objs).get_mut(&id) {
        if *owner != me {
            return Ok(x.err(288));
        }
        *count -= 1;
        if *count == 0 {
            *owner = 0;
            x.k.wake(OBJ | id as u64, false);
        }
    }
    Ok(TRUE)
}
fn release_sem(x: &mut Ctx) -> R {
    let (n, prev) = (x.a(1)? as i32, x.a(2)?);
    let Some(id) = x.k.obj_of(x.a(0)?) else { return Ok(x.err(6)) };
    if let Some(Obj::Sem { count, max }) = Rc::make_mut(&mut x.k.objs).get_mut(&id) {
        let old = *count;
        if n <= 0 || old + n > *max {
            return Ok(x.err(298));
        }
        *count += n;
        if prev != 0 {
            x.put32(prev, old as u32)?;
        }
        x.k.wake(OBJ | id as u64, false);
    }
    Ok(TRUE)
}

pub fn create_thread(x: &mut Ctx, size: u32, f: u32, arg: u64, flags: u32) -> Result<Option<(u32, u32)>, Stop> {
    Ok(spawn(x, size, f, arg, flags)?.map(|(obj, id)| (x.k.open(Handle::Obj(obj)), id)))
}
/// 새 스레드의 자리: 스택, TEB, 스레드 저장소. 돌려주는 것은 기다릴 물건과 스레드 번호
pub fn spawn(x: &mut Ctx, size: u32, f: u32, arg: u64, flags: u32) -> Result<Option<(u32, u32)>, Stop> {
    let base = x.k.modules[0].base;
    let own = super::process::stack_size(|a| x.m.read(base + a, 4).ok());
    // 크기를 적지 않으면 실행 파일에 적힌 크기다. 보통의 1MB일 때는 자리를 아낀다. 더 크게 달라면 그만큼 준다
    let size = if own > 0x100000 && size <= own { own } else { size.clamp(0x40000, 0x400_0000).div_ceil(0x10000) * 0x10000 };
    let Some(stack) = x.m.find_free(0x0800_0000, size) else { return Ok(None) };
    x.m.map(stack, size, mem::R | mem::W);
    let room = x.k.pick((0x1000, 0x2000));
    x.k.next_teb -= room;
    let teb = x.k.next_teb;
    x.m.map(teb, room, mem::R | mem::W);
    x.k.next_tid += 4;
    let id = x.k.next_tid;
    let peb = x.ptr(x.k.teb + x.k.pick(shape::at::PEB))?;
    x.k.fill_teb(x.m, teb, (stack, size), id, peb);
    crate::pe::tls_room(x.m, x.k, teb);
    let start = x.k.starter;
    let mut cpu = x.k.new_cpu(teb);
    cpu.eip = start;
    // 되돌아갈 주소 자리와 인자 둘
    let sp = stack + size - 0x40;
    if x.k.long {
        (cpu.r[ECX], cpu.r[EDX]) = (x.k.widen(f), arg);
        cpu.r[ESP] = sp as u64 - 8; // 막 불린 것처럼 16의 배수에서 한 칸 내려온 자리
    } else {
        x.m.write(sp + 4, f, 4)?;
        x.m.write(sp + 8, arg as u32, 4)?;
        cpu.r[ESP] = sp as u64;
    }
    let obj = x.k.new_obj(Obj::Thread(id));
    x.k.threads.push(Thread { cpu, start: f, suspend: flags >> 2 & 1, ..Thread::new(x.k.proc, id, teb, (stack, size), obj) });
    x.k.turn = x.k.turn.min(x.n + x.k.slice);
    x.k.resched = true;
    Ok(Some((obj, id)))
}
/// 스레드에 일을 맡긴다. "불러도 되는 잠"(phase 7)에 들어 있으면 깨운다.
pub fn entrust(x: &mut Ctx, i: usize, f: u32, v: [u64; 3]) {
    x.k.threads[i].apc.push((f, v));
    if x.k.threads[i].phase == 7 {
        x.k.threads[i].state = TState::Run;
        x.k.resched = true;
    }
}
pub fn thread_of(x: &mut Ctx, h: u32) -> Option<usize> {
    if h == INVALID - 1 {
        return Some(x.k.cur);
    }
    let o = x.k.obj_of(h)?;
    x.k.threads.iter().position(|t| t.obj == o)
}
fn suspend(x: &mut Ctx, d: i32) -> R {
    let Some(i) = thread_of(x, x.a(0)?) else { x.err(6); return Ok(INVALID) };
    let t = &mut x.k.threads[i];
    let old = t.suspend;
    t.suspend = (old as i32 + d).max(0) as u32;
    x.k.resched = true;
    Ok(old)
}
fn terminate_thread(x: &mut Ctx) -> R {
    let Some(i) = thread_of(x, x.a(0)?) else { return Ok(x.err(6)) };
    let code = x.a(1)?;
    process::end_thread(x, i, code)?;
    if i == x.k.cur { Err(Stop::Block) } else { Ok(TRUE) }
}

// ---- 임계 구역. 모양은 진짜와 같다: 정보, 잠금 수, 겹친 수, 주인, 신호, 헛돌기 ----

fn cs_init(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    let b = x.k.laid("pddppp", &[INVALID, INVALID, 0, 0, 0, 0]);
    x.m.write_bytes(a, &b)?;
    Ok(TRUE)
}
/// 잠금 수, 겹친 수, 주인 칸의 자리
fn cs_at(x: &Ctx, a: u32) -> (u32, u32, u32) {
    let w = x.k.cell();
    (a + w, a + w + 4, a + w + 8)
}
fn cs_enter(x: &mut Ctx, try_only: bool) -> R {
    let a = x.a(0)?;
    let (lock, deep, who) = cs_at(x, a);
    let (me, owner) = (x.k.tid(), x.m.read(who, 4)?);
    if owner != 0 && owner != me && x.k.leaving {
        x.m.write(lock, u32::MAX, 4)?;
        x.m.write(deep, 0, 4)?;
    } else if owner != 0 && owner != me {
        return if try_only { Ok(FALSE) } else { x.block(vec![x.k.key(a)], INVALID) };
    }
    let n = x.m.read(deep, 4)?;
    x.m.write(lock, x.m.read(lock, 4)?.wrapping_add(1), 4)?;
    x.m.write(deep, n + 1, 4)?;
    x.m.write(who, me, 4)?;
    Ok(TRUE)
}
fn cs_leave(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    leave(x, a)?;
    Ok(0)
}
fn leave(x: &mut Ctx, a: u32) -> Result<(), Stop> {
    let (lock, deep, who) = cs_at(x, a);
    let n = x.m.read(deep, 4)?;
    if n == 0 {
        return Ok(());
    }
    x.m.write(lock, x.m.read(lock, 4)?.wrapping_sub(1), 4)?;
    x.m.write(deep, n - 1, 4)?;
    if n == 1 {
        x.m.write(who, 0, 4)?;
        if x.k.threads.len() > 1 {
            x.k.wake(x.k.key(a), true);
        }
    }
    Ok(())
}

// ---- 가벼운 잠금(SRW). 0은 빔, 1은 혼자 씀, 16의 배수는 함께 읽는 수 ----

fn srw(x: &mut Ctx, a: u32, shared: bool, try_only: bool) -> R {
    let v = x.m.read(a, 4)?;
    let ok = if shared { v & 1 == 0 } else { v == 0 };
    if ok || x.k.leaving && !try_only {
        x.m.write(a, if shared && v & 1 == 0 { v + 16 } else { 1 }, 4)?;
        return Ok(TRUE);
    }
    if try_only { Ok(FALSE) } else { x.block(vec![x.k.key(a)], INVALID) }
}
fn srw_leave(x: &mut Ctx, a: u32) -> R {
    let v = x.m.read(a, 4)?;
    let n = if v & 1 == 1 { 0 } else { v.saturating_sub(16) };
    x.m.write(a, n, 4)?;
    if n == 0 {
        x.k.wake(x.k.key(a), false);
    }
    Ok(0)
}
/// 조건 변수. 잠금을 놓고 자다가, 깨면 잠금을 다시 쥐고 돌아온다.
fn cond_sleep(x: &mut Ctx, cs: bool) -> R {
    let (cv, lock, t) = (x.a(0)?, x.a(1)?, x.a(2)?);
    let shared = !cs && x.a(3)? & 1 != 0;
    match x.k.me().phase {
        0 => {
            if cs {
                leave(x, lock)?;
            } else {
                srw_leave(x, lock)?;
            }
            x.k.me().phase = 1;
            return x.block(vec![x.k.key(cv)], t);
        }
        1 => {
            let ok = x.k.me().woken;
            x.k.me().phase = if ok { 2 } else { 3 };
        }
        _ => {}
    }
    // 잠금을 다시 쥔다. 여기서는 시간제한이 없다.
    x.k.me().deadline = None;
    if cs {
        let me = x.k.tid();
        let (count, deep, who) = cs_at(x, lock);
        let owner = x.m.read(who, 4)?;
        if owner != 0 && owner != me {
            return x.block(vec![x.k.key(lock)], INVALID);
        }
        x.m.write(count, x.m.read(count, 4)?.wrapping_add(1), 4)?;
        x.m.write(deep, x.m.read(deep, 4)? + 1, 4)?;
        x.m.write(who, me, 4)?;
    } else {
        srw(x, lock, shared, false)?;
    }
    if x.k.me().phase == 3 {
        x.err(1460);
        return Ok(FALSE);
    }
    Ok(TRUE)
}
fn wait_addr(x: &mut Ctx) -> R {
    let (a, b, n, t) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    if x.k.me().woken && x.k.me().phase == 1 {
        return Ok(TRUE);
    }
    if x.m.read_bytes(a, n)? != x.m.read_bytes(b, n)? {
        return Ok(TRUE);
    }
    if t == 0 || x.timed_out() {
        return Ok(x.err(1460));
    }
    x.k.me().phase = 1;
    x.block(vec![x.k.key(a)], t)
}
/// 한 번만 하는 준비. 0은 아직, 1은 하는 중, 2는 끝남(위쪽 비트에 맡긴 값).
fn once_begin(x: &mut Ctx) -> R {
    let (a, flags, pending, ctx) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let v = x.cell_at(a)?;
    match v & 3 {
        2 => {
            if ctx != 0 {
                x.put_cell(ctx, v & !3)?;
            }
            x.put32(pending, 0)?;
            Ok(TRUE)
        }
        _ if flags & 1 != 0 => {
            x.err(31);
            Ok(FALSE)
        }
        0 => {
            x.m.write(a, 1, 4)?;
            x.put32(pending, 1)?;
            Ok(TRUE)
        }
        _ => x.block(vec![x.k.key(a)], INVALID),
    }
}
fn once_end(x: &mut Ctx) -> R {
    let (a, flags, ctx) = (x.a(0)?, x.a(1)?, x.a64(2)?);
    x.m.store(a, if flags & 4 != 0 { 0 } else { ctx & !3 | 2 }, x.k.cell())?;
    x.k.wake(x.k.key(a), false);
    Ok(TRUE)
}

fn sleep(x: &mut Ctx, alert: bool) -> R {
    let t = x.a(0)?;
    if alert && !x.k.me().apc.is_empty() {
        return Ok(0xc0);
    }
    if x.timed_out() {
        return Ok(0);
    }
    if t == 0 {
        // 남은 차례를 양보한다.
        x.k.turn = x.k.turn.min(x.n);
        x.k.resched = true;
        return Ok(0);
    }
    x.block(vec![], t)
}
fn set_timer(x: &mut Ctx) -> R {
    let due = x.m.read(x.a(1)?, 4)? as u64 | (x.m.read(x.a(1)? + 4, 4)? as u64) << 32;
    let every = x.a(2)?;
    let now = x.ms();
    let when = if due >> 63 == 1 { now + due.wrapping_neg() / 10_000 } else { (due.saturating_sub(START) / 10_000).max(now) };
    let Some(id) = x.k.obj_of(x.a(0)?) else { return Ok(x.err(6)) };
    x.k.timers = true;
    if let Some(Obj::Timer { on, at, every: e, .. }) = Rc::make_mut(&mut x.k.objs).get_mut(&id) {
        (*on, *at, *e) = (false, Some(when), every);
    }
    Ok(TRUE)
}
fn times(x: &mut Ctx) -> R {
    for i in 1..3 {
        x.put(x.a(i)?, &if i == 1 { START } else { 0u64 }.to_le_bytes(), Origin::Clock)?;
    }
    let busy = x.n / 1000 * 1000 * 10_000 / PER_MS;
    x.put(x.a(3)?, &0u64.to_le_bytes(), Origin::Clock)?;
    x.put(x.a(4)?, &busy.to_le_bytes(), Origin::Clock)?;
    Ok(TRUE)
}
fn list(x: &Ctx, n: u32, p: u32) -> Result<Vec<u32>, Stop> {
    (0..n.min(64)).map(|i| x.ptr(p + x.k.cell() * i)).collect()
}

/// Ex 함수들은 맡은 일(APC)을 실행하려고 kernel32.c를 거쳐 들어온다. 그래서 이름 앞에 Zh가 붙는다.
pub const SCHED: &[Api] = apis! { "kernel32.dll";
    CreateThread 6 |x| {
        let (size, f, arg, flags, out) = (x.a(1)?, x.a(2)?, x.a64(3)?, x.a(4)?, x.a(5)?);
        let Some((h, id)) = create_thread(x, size, f, arg, flags)? else { return Ok(x.err(8)) };
        if out != 0 { x.put32(out, id)?; }
        Ok(h)
    };
    ExitThread 1 |x| { let c = x.a(0)?; process::end_thread(x, x.k.cur, c)?; Err(Stop::Block) };
    TerminateThread 2 terminate_thread;
    ResumeThread 1 |x| suspend(x, -1);
    SuspendThread 1 |x| suspend(x, 1);
    GetExitCodeThread 2 |x| { let Some(i) = thread_of(x, x.a(0)?) else { return Ok(x.err(6)) }; let c = x.k.threads[i].exit; x.put32(x.a(1)?, c)?; Ok(TRUE) };
    GetThreadId 1 |x| Ok(match thread_of(x, x.a(0)?) { Some(i) => x.k.threads[i].id, None => x.err(6) });
    // NtQueryInformationThread가 묻는 것: 프로그램 번호, 스레드 번호, TEB, 끝난 값, 시작 함수, 멈춘 횟수
    ZhThread 2 |x| {
        let Some(i) = thread_of(x, x.a(0)?) else { return Ok(x.err(6)) };
        let t = &x.k.threads[i];
        let code = if t.state == TState::Dead { t.exit } else { 259 };
        let v = [x.k.procs[t.proc].pid, t.id, t.teb, code, t.start, t.suspend];
        let to = x.a(1)?;
        x.lay(to, "pppppp", &v)?;
        Ok(TRUE)
    };
    // 신호의 종류와 지금 상태를 건드리지 않고 본다(NtQueryEvent, NtQuerySemaphore, NtQueryMutant)
    ZhPeek 2 |x| {
        let v = match x.k.obj_of(x.a(0)?).and_then(|o| x.k.objs.get(&o)) {
            Some(Obj::Event { manual, on }) => [!*manual as u32, *on as u32],
            Some(Obj::Sem { count, max }) => [*count as u32, *max as u32],
            Some(Obj::Mutex { owner, count }) => [1u32.wrapping_sub(*count), (*owner == x.k.tid()) as u32],
            _ => return Ok(x.err(6)),
        };
        let to = x.a(1)?;
        x.put32(to, v[0])?;
        x.put32(to + 4, v[1])?;
        Ok(TRUE)
    };
    // 한 프로그램의 스레드를 모두 멈추거나 다시 돌린다(NtSuspendProcess, NtResumeProcess)
    ZhFreeze 2 |x| {
        let (Some(p), on) = (process::of(x, x.a(0)?), x.a(1)? != 0) else { return Ok(x.err(6)) };
        for t in x.k.threads.iter_mut().filter(|t| t.proc == p) { t.suspend = if on { t.suspend + 1 } else { t.suspend.saturating_sub(1) }; }
        x.k.resched = true;
        Ok(TRUE)
    };
    GetCurrentThreadId 0 |x| Ok(x.k.tid());
    OpenThread 3 |x| { let id = x.a(2)?; match x.k.threads.iter().find(|t| t.id == id).map(|t| t.obj) { Some(o) => Ok(x.k.open(Handle::Obj(o))), None => Ok(x.err(87)) } };
    SetThreadPriority 2 |x| { let (Some(i), p) = (thread_of(x, x.a(0)?), x.a(1)? as i32) else { return Ok(x.err(6)) }; x.k.threads[i].prio = p; Ok(TRUE) };
    GetThreadPriority 1 |x| Ok(match thread_of(x, x.a(0)?) { Some(i) => x.k.threads[i].prio as u32, None => 0x7fff_ffff });
    SetThreadAffinityMask 2 |_| Ok(1);
    SwitchToThread 0 |x| { x.k.turn = x.k.turn.min(x.n); x.k.resched = true; Ok((x.k.alive() > 1) as u32) };
    ZhQueueApc 5 |x| { let (h, f, v) = (x.a(0)?, x.a(1)?, [x.a64(2)?, x.a64(3)?, x.a64(4)?]); let Some(i) = thread_of(x, h) else { return Ok(x.err(6)) }; entrust(x, i, f, v); Ok(TRUE) };
    ZhTakeApc 1 |x| { if x.k.me().apc.is_empty() { return Ok(FALSE); } let (f, v) = x.k.me().apc.remove(0); let p = x.a(0)?; for (i, w) in [x.k.widen(f), v[0], v[1], v[2]].into_iter().enumerate() { x.put_cell(p + x.k.cell() * i as u32, w)?; } Ok(TRUE) };
    Sleep 1 |x| sleep(x, false);
    ZhSleepEx 1 |x| { x.k.me().phase = 7; sleep(x, true) };
    WaitForSingleObject 2 |x| { let (h, t) = (x.a(0)?, x.a(1)?); wait(x, &[h], false, t, false) };
    WaitForMultipleObjects 4 |x| { let v = list(x, x.a(0)?, x.a(1)?)?; let (all, t) = (x.a(2)? != 0, x.a(3)?); wait(x, &v, all, t, false) };
    ZhWaitEx 4 |x| { let v = list(x, x.a(0)?, x.a(1)?)?; let (all, t) = (x.a(2)? != 0, x.a(3)?); x.k.me().phase = 7; wait(x, &v, all, t, true) };
    CreateEventA 4 |x| { let o = Obj::Event { manual: x.a(1)? != 0, on: x.a(2)? != 0 }; new_handle(x, x.a(3)?, false, o) };
    CreateEventW 4 |x| { let o = Obj::Event { manual: x.a(1)? != 0, on: x.a(2)? != 0 }; new_handle(x, x.a(3)?, true, o) };
    CreateEventExW 4 |x| { let f = x.a(2)?; let o = Obj::Event { manual: f & 1 != 0, on: f & 2 != 0 }; new_handle(x, x.a(1)?, true, o) };
    OpenEventA 3 open_named::<false>;
    OpenEventW 3 open_named::<true>;
    OpenMutexA 3 open_named::<false>;
    OpenMutexW 3 open_named::<true>;
    OpenSemaphoreA 3 open_named::<false>;
    OpenSemaphoreW 3 open_named::<true>;
    SetEvent 1 |x| set_event(x, true);
    ResetEvent 1 |x| set_event(x, false);
    PulseEvent 1 |x| { set_event(x, true)?; set_event(x, false) };
    CreateMutexA 3 |x| { let (own, name) = (x.a(1)? != 0, x.a(2)?); mutex(x, own, name, false) };
    CreateMutexW 3 |x| { let (own, name) = (x.a(1)? != 0, x.a(2)?); mutex(x, own, name, true) };
    CreateMutexExW 4 |x| { let (own, name) = (x.a(2)? & 1 != 0, x.a(1)?); mutex(x, own, name, true) };
    ReleaseMutex 1 release_mutex;
    CreateSemaphoreA 4 |x| { let o = Obj::Sem { count: x.a(1)? as i32, max: x.a(2)? as i32 }; new_handle(x, x.a(3)?, false, o) };
    CreateSemaphoreW 4 |x| { let o = Obj::Sem { count: x.a(1)? as i32, max: x.a(2)? as i32 }; new_handle(x, x.a(3)?, true, o) };
    CreateSemaphoreExW 6 |x| { let o = Obj::Sem { count: x.a(1)? as i32, max: x.a(2)? as i32 }; new_handle(x, x.a(3)?, true, o) };
    ReleaseSemaphore 3 release_sem;
    CreateWaitableTimerA 3 |x| { let o = Obj::Timer { manual: x.a(1)? != 0, on: false, at: None, every: 0 }; new_handle(x, x.a(2)?, false, o) };
    CreateWaitableTimerW 3 |x| { let o = Obj::Timer { manual: x.a(1)? != 0, on: false, at: None, every: 0 }; new_handle(x, x.a(2)?, true, o) };
    CreateWaitableTimerExW 4 |x| { let o = Obj::Timer { manual: x.a(2)? & 1 != 0, on: false, at: None, every: 0 }; new_handle(x, x.a(1)?, true, o) };
    SetWaitableTimer 6 set_timer;
    CancelWaitableTimer 1 |x| { if let Some(id) = x.k.obj_of(x.a(0)?) { if let Some(Obj::Timer { at, .. }) = Rc::make_mut(&mut x.k.objs).get_mut(&id) { *at = None; } } Ok(TRUE) };
    InitializeCriticalSection 1 cs_init;
    InitializeCriticalSectionAndSpinCount 2 cs_init;
    InitializeCriticalSectionEx 3 cs_init;
    SetCriticalSectionSpinCount 2 |_| Ok(0);
    EnterCriticalSection 1 |x| cs_enter(x, false);
    TryEnterCriticalSection 1 |x| cs_enter(x, true);
    LeaveCriticalSection 1 cs_leave;
    DeleteCriticalSection 1 cs_init;
    InitializeSRWLock 1 |x| { let a = x.a(0)?; x.put_ptr(a, 0)?; Ok(0) };
    AcquireSRWLockExclusive 1 |x| { let a = x.a(0)?; srw(x, a, false, false) };
    AcquireSRWLockShared 1 |x| { let a = x.a(0)?; srw(x, a, true, false) };
    TryAcquireSRWLockExclusive 1 |x| { let a = x.a(0)?; srw(x, a, false, true) };
    TryAcquireSRWLockShared 1 |x| { let a = x.a(0)?; srw(x, a, true, true) };
    ReleaseSRWLockExclusive 1 |x| { let a = x.a(0)?; srw_leave(x, a) };
    ReleaseSRWLockShared 1 |x| { let a = x.a(0)?; srw_leave(x, a) };
    InitializeConditionVariable 1 |x| { let a = x.a(0)?; x.put_ptr(a, 0)?; Ok(0) };
    SleepConditionVariableCS 3 |x| cond_sleep(x, true);
    SleepConditionVariableSRW 4 |x| cond_sleep(x, false);
    WakeConditionVariable 1 |x| { let a = x.a(0)?; x.k.wake(x.k.key(a), true); Ok(0) };
    WakeAllConditionVariable 1 |x| { let a = x.a(0)?; x.k.wake(x.k.key(a), false); Ok(0) };
    WaitOnAddress 4 wait_addr;
    WakeByAddressSingle 1 |x| { let a = x.a(0)?; x.k.wake(x.k.key(a), true); Ok(0) };
    WakeByAddressAll 1 |x| { let a = x.a(0)?; x.k.wake(x.k.key(a), false); Ok(0) };
    InitOnceInitialize 1 |x| { let a = x.a(0)?; x.put_ptr(a, 0)?; Ok(0) };
    InitOnceBeginInitialize 4 once_begin;
    InitOnceComplete 3 once_end;
    GetProcessTimes 5 times;
    GetThreadTimes 5 times;
};
