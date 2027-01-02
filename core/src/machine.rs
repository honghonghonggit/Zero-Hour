//! 가짜 PC 한 대. 앞으로 돌리고, 아무 시점으로나 되감는다.
use crate::cpu::{self, decode::Op, *};
use crate::mem::{self, Loc, Log, Mem};
use crate::pe::Image;
use crate::win::process::{self, Birth};
use crate::win::sched::TState;
use crate::unpack;
use crate::win::{self, seh, Ctx, Event, Handle, Input, Kernel, Origin, Stop};
use std::collections::{BTreeMap, BTreeSet};
use std::rc::Rc;

#[derive(Clone)]
struct Snap {
    n: u64,
    cpu: Cpu,
    k: Kernel,
    /// 바로 앞 저장점과 나눠 갖지 않고 이 저장점이 따로 붙들고 있는 것의 크기
    own: usize,
}
/// a 다음에 b가 있을 때 b가 따로 갖고 있는 것의 크기(어림). 저장점은 바뀌지 않은 표를 앞 저장점과 나눠 갖는다.
fn apart(a: &Kernel, b: &Kernel) -> usize {
    use std::rc::Rc;
    let map = |same: bool, n: usize, each: usize| if same { 0 } else { n * each };
    let files = if Rc::ptr_eq(&a.fs, &b.fs) {
        0
    } else {
        b.fs.iter().map(|(k, f)| 300 + a.fs.get(k).map_or(f.data.len(), |o| map(Rc::ptr_eq(&o.data, &f.data), f.data.len(), 1))).sum()
    };
    files + map(Rc::ptr_eq(&a.heap.live, &b.heap.live), b.heap.live.len(), 16)
        + map(Rc::ptr_eq(&a.heap.free, &b.heap.free), b.heap.free.len(), 64)
        + map(Rc::ptr_eq(&a.blocks, &b.blocks), b.blocks.len(), 16)
        + map(Rc::ptr_eq(&a.reg, &b.reg), b.reg.len(), 200)
        + map(Rc::ptr_eq(&a.objs, &b.objs), b.objs.len(), 100)
        + map(Rc::ptr_eq(&a.handles, &b.handles), b.handles.len(), 100)
        + map(Rc::ptr_eq(&a.out, &b.out), b.out.len(), 1)
}

/// 쓰인 쪽과, 그 안에서 쓰인 바이트를 한 비트씩
pub type Wrote = Vec<(u64, Box<[u64; 64]>)>;

#[derive(Clone)]
pub struct Machine {
    pub cpu: Cpu,
    pub mem: Mem,
    pub k: Kernel,
    /// 지금까지 실행한 명령 수. 이 가짜 PC의 시간이다.
    pub n: u64,
    /// 여기까지는 이미 살아 봤다.
    pub frontier: u64,
    /// 맨 앞에서 멈춘 이유
    pub end: Option<Stop>,
    pub events: Vec<Event>,
    pub inputs: Vec<(u64, Input)>,
    /// 부르는 함수를 모두 화면에 찍는다(고칠 때만 켠다)
    pub log: bool,
    /// 불린 적이 있는 함수의 시작 주소
    pub calls: BTreeSet<Loc>,
    recent: Vec<Loc>,
    cache: Cache,
    /// 쉬고 있는 프로그램들이 해독해 둔 명령
    rest: BTreeMap<u32, Cache>,
    snaps: Vec<Snap>,
    /// logs[i]는 저장점 i와 i+1 사이에 바뀐 쪽
    logs: Vec<Log>,
    at: usize,
    /// 구간마다 쓰인 바이트. 구간의 처음과 끝을 함께 적어, 저장점이 솎이면 저절로 못 쓰게 된다.
    wrote: BTreeMap<u64, (u64, Wrote)>,
    /// 저장점 간격
    pub every: u64,
    /// 되감기 기록까지 합쳐 이만큼만 쓴다. 브라우저의 한계는 4GB다.
    pub room: usize,
    /// 갈라져 나온 세상에서 원래 세상의 사람이 하던 대로 따라 할 일: 가짜 시각과 입력
    later: std::collections::VecDeque<(u64, Input)>,
}

/// 알림창이 떠 있는 동안 다른 스레드를 돌려 주는 시간(ms)
const READING: u64 = 60_000;

#[derive(Default)]
pub struct Setup {
    pub exe_path: String,
    /// 스레드가 한 번에 도는 명령 수. 0이면 평소대로
    pub slice: u64,
    pub files: Vec<(String, Vec<u8>)>,
    pub dirs: Vec<String>,
    /// 프로그램에 넘길 말과 키보드 대신 넣어 줄 내용
    pub args: String,
    pub stdin: Vec<u8>,
    /// 덧붙일 환경 변수
    pub env: Vec<(String, String)>,
    /// 비워 두면 실행 파일이 있는 폴더
    pub cwd: String,
    /// 가짜 인터넷을 이어 줄 것인가. 끄면 인터넷이 없는 컴퓨터다
    pub net: bool,
    /// 화면 크기. 비워 두면 1024x768
    pub screen: Option<(u32, u32)>,
}

impl Machine {
    pub fn new(exe: &[u8], mut s: Setup) -> Result<Machine, String> {
        // 자바스크립트 파일은 저 혼자 돌지 않는다. 진짜 윈도우처럼 실행기(guest/script)를 켜고 파일 이름을 넘긴다
        // 화면이 있으면 두 번 누른 것처럼 wscript로(말을 창으로 한다), 없으면 명령줄의 cscript로
        let wscript = crate::pe::wscript();
        let (host, name) = if s.screen.is_some() { (&wscript[..], "wscript") } else { (crate::pe::CSCRIPT, "cscript") };
        // 엑셀 파일도 마찬가지로 엑셀 자리의 프로그램(guest/macro)이 연다
        let book = crate::pe::is_book(&s.exe_path);
        let (host, at) = if book { (crate::pe::EXCEL, crate::pe::EXCEL_AT.to_string()) } else { (host, format!("C:\\Windows\\System32\\{name}.exe")) };
        let exe = if !exe.starts_with(b"MZ") && (book || s.exe_path.to_lowercase().ends_with(".js")) {
            if s.cwd.is_empty() {
                s.cwd = win::parent(&s.exe_path).into();
            }
            s.args = format!("\"{}\" {}", s.exe_path, s.args).trim_end().into();
            s.files.push((std::mem::replace(&mut s.exe_path, at), exe.to_vec()));
            host
        } else {
            exe
        };
        let img = Image::parse(exe)?;
        if img.dll {
            return Err("DLL은 혼자 실행할 수 없어요. 실행 파일(.exe)을 넣어 주세요".into());
        }
        let mut m = Mem::new();
        let mut k = Kernel::new();
        for d in ["C:\\Windows\\System32", "C:\\Zero-Hour\\Temp", "C:\\Zero-Hour\\Desktop", "C:\\Zero-Hour\\AppData", "C:\\Zero-Hour\\AppData\\Microsoft\\Windows\\Recent", "C:\\Zero-Hour\\Documents", "C:\\Zero-Hour\\Photos", "C:\\Program Files\\Common Files"] {
            k.mkdirs(d);
        }
        for (b, names) in crate::pe::TOOLS {
            let b = Rc::new(b.to_vec());
            for n in names.split(' ') {
                k.place(&format!("C:\\Windows\\System32\\{n}.exe"), b.clone(), 0x20, 0);
            }
        }
        k.mkdirs(win::parent(crate::pe::EXCEL_AT));
        k.place(crate::pe::EXCEL_AT, Rc::new(crate::pe::EXCEL.to_vec()), 0x20, 0);
        k.place("C:\\Windows\\System32\\wscript.exe", Rc::new(wscript.clone()), 0x20, 0);
        for d in &s.dirs {
            k.mkdirs(d);
        }
        for (p, b) in s.files {
            k.mkdirs(win::parent(&p));
            k.create(&p, b, 0x20, 0);
        }
        k.mkdirs(win::parent(&s.exe_path));
        k.create(&s.exe_path, exe.to_vec(), 0x20, 0);
        if s.slice > 0 {
            k.slice = s.slice;
        }
        let cwd = if s.cwd.is_empty() { win::parent(&s.exe_path).into() } else { s.cwd };
        let typed = !s.args.is_empty();
        let mut env = process::environment(img.long);
        env.extend(s.env);
        env.sort_by_key(|e| e.0.to_lowercase());
        let shown = if s.exe_path.contains(' ') && typed { format!("\"{}\"", s.exe_path) } else { s.exe_path.clone() };
        let cmdline = if s.args.is_empty() { format!("\"{}\"", s.exe_path) } else { format!("{shown} {}", s.args) };
        k.stdin = Rc::new(s.stdin);
        k.born = k.next_file;
        k.net = s.net;
        k.screen = s.screen.unwrap_or(k.screen);
        // 콘솔의 입력, 출력, 오류. 모든 프로그램이 함께 쓴다(process.rs가 1, 2, 3번으로 안다).
        for i in 0..3 {
            Rc::make_mut(&mut k.opens).insert(1 + i, (1, Handle::Std(i)));
        }
        k.next_open = 3;

        process::birth(&mut m, &mut k, Birth { exe, path: s.exe_path, cmdline, cwd, env, handles: Default::default(), std: None, asleep: false, start: (0, 0), n: 0 })?;
        // 붙일 말이 있는 것은 명령 프롬프트에서 켠 것이다. 부모가 탐색기면 "더블 클릭하지 말라"며 멈추는 프로그램이 있다
        if typed {
            k.procs[0].parent = process::PROMPT;
        }
        let cpu = k.threads[0].cpu.clone();
        k.teb = k.threads[0].teb;
        m.take_log(); // 여기가 0번 시각이다
        m.code_writes.clear();
        let snaps = vec![Snap { n: 0, cpu: cpu.clone(), k: k.clone(), own: 0 }];
        Ok(Machine {
            cpu,
            mem: m,
            k,
            n: 0,
            frontier: 0,
            end: None,
            events: vec![],
            inputs: vec![],
            log: false,
            later: Default::default(),
            calls: BTreeSet::new(),
            recent: vec![0; 1024],
            cache: Cache::new(),
            rest: BTreeMap::new(),
            snaps,
            logs: vec![],
            at: 0,
            wrote: BTreeMap::new(),
            every: 500_000,
            room: 768 << 20,
        })
    }

    // ---- 실행 ----

    /// n이 to가 될 때까지 명령을 실행한다. 저장점은 신경 쓰지 않는다.
    /// 상태가 바뀔 때마다 n이 적어도 1 늘어난다. 그래야 "n번째 시점"이 하나로 정해진다.
    fn exec<T: Trace>(&mut self, to: u64, t: &mut T) -> Option<Stop> {
        while self.n < to {
            let next = self.inputs.get(self.k.inputs_used).map_or(u64::MAX, |i| i.0);
            if next == self.n {
                self.take_input();
                self.n += 1;
                continue;
            }
            let me = self.k.me();
            if me.state != TState::Run || me.suspend > 0 || self.n >= self.k.turn {
                self.k.expire(self.k.ms(self.n));
                let from = self.k.cur;
                if !self.k.switch(&mut self.cpu, self.n) {
                    if self.k.alive() == 0 {
                        let last = self.k.me().exit;
                        return Some(Stop::Exit(self.k.procs[0].exit.unwrap_or(last)));
                    }
                    let e = self.k.earliest();
                    if let Some((_, d)) = &self.k.dialog {
                        // 사람이 알림창을 읽는 동안에도 다른 스레드와 프로그램의 시간은 흐른다. 되풀이되는 시계에 끝없이 끌려가지 않게 정해진 때까지만 기다린다.
                        let Some(e) = e.filter(|e| *e < self.k.asked + READING) else { return Some(Stop::Wait(d.clone())) };
                        self.nap(e.saturating_sub(self.k.ms(self.n)).max(1));
                        self.n += 1;
                        continue;
                    }
                    if self.k.threads.iter().any(|t| t.state == TState::Wait && (t.keys.contains(&win::sched::INPUT) || t.keys.iter().any(|k| k & win::net::NET != 0 && k >> 44 == 0))) {
                        return Some(Stop::Idle(e));
                    }
                    let Some(e) = e else { return Some(Stop::Crash("서로를 기다리다 멈췄어요. 깨워 줄 것이 없어요".into())) };
                    let d = e.saturating_sub(self.k.ms(self.n)).max(1);
                    self.nap(d);
                    self.n += 1;
                    continue;
                }
                let to = self.k.threads[self.k.cur].proc;
                if to != self.k.proc {
                    self.enter(to, t);
                }
                if T::ON && from != self.k.cur {
                    t.switch(from, self.k.cur, self.mem.space());
                }
                // 차례가 돌아올 때마다 벽시계를 맞춘다. 되감아도 같은 명령에서 같은 값이 되게 여기서만 한다.
                process::clock(&mut self.mem, self.k.ms(self.n), self.k.uptime());
            }
            self.k.resched = false;
            let mut lim = to.min(self.k.turn).min(next);
            if self.k.probe.near.0 > 0 && self.cpu.il == 0 {
                self.probe(win::probe::glance);
                lim = self.n + 1;
            }
            if let Some(s) = self.stretch(lim, t) {
                // 여럿 가운데 하나가 오류로 죽은 것은 가짜 PC가 멈출 일이 아니다.
                if matches!(s, Stop::Crash(_)) && self.k.company() {
                    self.bury();
                    self.n += 1;
                    continue;
                }
                return Some(s);
            }
        }
        None
    }
    /// 다른 프로그램의 차례다. 메모리와 해독해 둔 명령을 바꾸고, 함께 보는 메모리의 내용을 맞춘다.
    fn enter<T: Trace>(&mut self, to: usize, t: &mut T) {
        let from = self.k.proc;
        let mut outs = self.k.store(&mut self.mem);
        self.k.visit(&mut self.mem, to);
        outs.extend(self.k.load(&mut self.mem));
        if T::ON && !outs.is_empty() {
            t.api(win::SHARE, outs, Origin::Other);
        }
        let new = self.rest.remove(&(to as u32)).unwrap_or_else(Cache::new);
        let old = std::mem::replace(&mut self.cache, new);
        if self.k.procs[from].exit.is_none() {
            self.rest.insert(from as u32, old);
        }
        self.fresh();
    }
    /// 오류로 죽은 프로그램을 치운다.
    fn bury(&mut self) {
        let mut x = Ctx { c: &mut self.cpu, m: &mut self.mem, k: &mut self.k, n: self.n, outs: vec![], ret_from: Origin::Other, events: vec![], wide: None };
        let _ = process::exit(&mut x, 0xc000_0005);
        let events = x.events;
        self.log_events(events);
    }
    /// 한 스레드를 lim까지 쭉 실행한다.
    fn stretch<T: Trace>(&mut self, lim: u64, t: &mut T) -> Option<Stop> {
        while self.n < lim {
            if self.cpu.il != 0 {
                let (v, events) = crate::il::run(&mut self.cpu, &mut self.mem, &mut self.k, &mut self.n, lim, t);
                self.log_events(events);
                match v {
                    Ok(()) => {}
                    Err(Stop::Block) => {
                        self.n += 1;
                        return None;
                    }
                    Err(s) => return Some(s),
                }
                if !self.mem.code_writes.is_empty() {
                    self.fresh();
                }
                if self.k.resched {
                    return None;
                }
                continue;
            }
            if T::ON {
                t.tick(self.n);
            }
            let i = match self.cache.get(self.cpu.eip, &mut self.mem, self.cpu.long) {
                Ok(i) => i,
                Err(Trap::Look) => {
                    self.look();
                    continue;
                }
                Err(e) => {
                    if let Some(s) = self.trap(e) {
                        return Some(s);
                    }
                    self.n += 1;
                    continue;
                }
            };
            match i.op {
                Op::Api => {
                    let id = i.imm;
                    match self.call(id, t) {
                        Ok(()) => {}
                        // 잠들었거나, 누가 깨어났거나, 순서가 바뀌었다
                        Err(Stop::Block) => {
                            self.n += 1;
                            return None;
                        }
                        Err(Stop::Jump) => {}
                        Err(Stop::Fault(f)) => {
                            if let Some(s) = self.trap(Trap::Mem(f)) {
                                return Some(s);
                            }
                        }
                        Err(s) => return Some(s),
                    }
                    if self.k.resched {
                        self.n += 1;
                        self.fresh();
                        return None;
                    }
                }
                Op::Cpuid | Op::Peb | Op::Table => {
                    let i = *i;
                    self.probe(|x| match i.op {
                        Op::Cpuid => win::probe::cpuid(x),
                        Op::Peb => win::probe::peb(x, &i),
                        _ => win::probe::table(x, ["sldt", "str", "", "", "", "", "", "", "sgdt", "sidt", "", "", "smsw"].get(i.ext as usize).copied().unwrap_or("")),
                    });
                    let leaf = self.cpu.r32(EAX);
                    let i = if i.op == Op::Peb { cpu::decode::Insn { op: Op::Mov, ..i } } else { i };
                    if let Err(e) = cpu::step(&mut self.cpu, &mut self.mem, t, &i) {
                        if let Some(s) = self.trap(e) {
                            return Some(s);
                        }
                    }
                    if i.op == Op::Cpuid && self.k.wears(win::face::CPUID) {
                        win::face::cpuid(&mut self.cpu, leaf);
                    }
                    if self.k.probe.near.0 > 0 {
                        self.n += 1;
                        self.fresh();
                        return None;
                    }
                }
                Op::Rdtsc => {
                    let len = i.len as u32;
                    self.probe(win::probe::rdtsc);
                    let v = (self.n + self.k.slept * win::state::PER_MS) * 200 + 0x1000_0000;
                    if T::ON {
                        t.api(u32::MAX, vec![], Origin::Clock);
                    }
                    self.cpu.r[EAX] = v as u32 as u64;
                    self.cpu.r[EDX] = v >> 32;
                    self.cpu.eip = self.cpu.eip.wrapping_add(len);
                }
                op => {
                    if let Err(e) = cpu::step(&mut self.cpu, &mut self.mem, t, i) {
                        if let Some(s) = self.trap(e) {
                            return Some(s);
                        }
                    } else if op as u8 == Op::Call as u8 || op as u8 == Op::CallInd as u8 {
                        let e = self.cpu.eip;
                        let r = &mut self.recent[e as usize >> 2 & 1023];
                        let l = self.mem.at(e);
                        if *r != l {
                            *r = l;
                            if e < API_BASE {
                                self.calls.insert(l);
                            }
                        }
                    }
                }
            }
            self.n += 1;
            if !self.mem.code_writes.is_empty() {
                self.fresh();
            }
        }
        None
    }
    /// CPU 명령으로 분석 중인지 확인하는지 본다.
    #[cold]
    fn probe(&mut self, f: impl FnOnce(&mut Ctx)) {
        let mut x = Ctx { c: &mut self.cpu, m: &mut self.mem, k: &mut self.k, n: self.n, outs: vec![], ret_from: Origin::Other, events: vec![], wide: None };
        f(&mut x);
        let events = x.events;
        self.log_events(events);
    }
    /// 프로그램이 쓴 적이 있는 쪽의 코드를 처음 실행하려 한다. 파일에 없던 코드라면 포장이 풀린 순간이다.
    /// 되감았다 다시 지나가면 같은 자리를 몇 번이고 다시 묻게 되는데, 답은 메모리와 loose에만 달려 있어서 언제나 같다.
    #[cold]
    fn look(&mut self) {
        let e = self.cpu.eip;
        if let Some((path, at, len, base)) = unpack::look(&self.mem, &self.k, e) {
            Rc::make_mut(&mut self.k.loose).push(at);
            let ev = Event { n: self.n, ms: self.k.ms(self.n), kind: "풀림", proc: self.k.proc as u32, path, detail: String::new(), from: base, buf: e, len, off: at, file: 0 };
            self.log_events(vec![ev]);
        }
    }
    /// 고쳐진 코드의 해독 결과를 버린다.
    fn fresh(&mut self) {
        for (s, a, n) in std::mem::take(&mut self.mem.code_writes) {
            if s == self.mem.space() {
                self.cache.forget(a, n);
            } else if let Some(c) = self.rest.get_mut(&s) {
                c.forget(a, n);
            }
        }
    }

    fn log_events(&mut self, events: Vec<Event>) {
        for e in events {
            // 되감았다 다시 지나가는 길이면 이미 적혀 있다.
            if self.k.events == self.events.len() {
                self.events.push(e);
            } else {
                debug_assert_eq!(self.events[self.k.events], e);
            }
            self.k.events += 1;
        }
    }
    /// 할 일이 없는 시간을 건너뛴다. 시간 막대가 알 수 있게 사건으로 남긴다.
    fn nap(&mut self, ms: u64) {
        let from = self.cpu.ret(&self.mem).unwrap_or(0);
        let e = Event { n: self.n, ms: self.k.ms(self.n), kind: "잠", proc: self.k.proc as u32, path: String::new(), detail: String::new(), from, buf: 0, len: ms as u32, off: 0, file: 0 };
        self.log_events(vec![e]);
        self.k.slept += ms;
    }
    fn take_input(&mut self) {
        let v = self.inputs[self.k.inputs_used].1;
        self.k.inputs_used += 1;
        match v {
            Input::Answer(v) => {
                self.k.answer = Some(v);
                self.k.wake(win::sched::INPUT, false);
            }
            Input::Tick(ms) => self.nap(ms as u64),
            Input::Guard => self.k.guard = true,
            Input::Face(v) => win::face::put_on(&mut self.k, &mut self.mem, v, self.n),
            v => self.give(v),
        }
    }

    /// CPU 오류. 프로그램에 예외로 알릴 수 있으면 알리고, 아니면 멈출 이유를 돌려준다.
    fn trap(&mut self, t: Trap) -> Option<Stop> {
        let e = self.cpu.eip;
        if matches!(t, Trap::Break | Trap::Int(3 | 0x2d) | Trap::Unknown) {
            let b = self.mem.read_bytes(e, 2).unwrap_or_default();
            self.probe(|x| win::probe::trap(x, &b));
        }
        let bytes = || self.mem.read_bytes(e, 6).or_else(|_| self.mem.read_bytes(e, 2)).unwrap_or_default();
        let (code, info) = match t {
            Trap::Mem(f) if f.addr == e && !f.write => (0xc000_0005, vec![8, e]),
            Trap::Mem(f) => (0xc000_0005, vec![f.write as u32, f.addr]),
            Trap::Divide => (0xc000_0094, vec![]),
            Trap::Float => {
                // 여럿이면 앞의 것부터: 잘못된 셈, 아주 작은 입력, 0으로 나눔, 넘침, 모자람
                let p = self.cpu.fpu.pending();
                let code = if p & 1 != 0 && self.cpu.fpu.stack_fault() { 0xc000_0092 } else { [0xc000_0090u32, 0xc000_008d, 0xc000_008e, 0xc000_0091, 0xc000_0093, 0xc000_008f][p.trailing_zeros().min(5) as usize] };
                (code, vec![0])
            }
            Trap::Break | Trap::Int(3 | 0x2d) => (0x8000_0003, vec![0]),
            Trap::Halt | Trap::Api(_) | Trap::Look => (0xc000_0096, vec![]),
            // 장치와 직접 말하는 명령(in, out). 보통 프로그램에는 허락되지 않는다
            Trap::Unknown if matches!(bytes()[..], [0xe4..=0xe7 | 0xec..=0xef, ..]) => (0xc000_0096, vec![]),
            Trap::Unknown if bytes().starts_with(&[0x0f, 0x3f]) => (0xc000_001d, vec![]),
            Trap::Unknown if bytes().starts_with(&[0x0f, 0x0b]) => (0xc000_001d, vec![]),
            // SHA 명령. CPUID가 없다고 답한 것이라 진짜 CPU처럼 "잘못된 명령" 예외를 낸다. 일부러 한 번 해 보고 예외가 나면 접는 프로그램이 있다.
            Trap::Unknown if { let b = bytes(); let b = &b[(b[0] & 0xf0 == 0x40) as usize..]; matches!(b[..3], [0x0f, 0x38, 0xc8..=0xcd] | [0x0f, 0x3a, 0xcc]) } => (0xc000_001d, vec![]),
            Trap::Unknown => {
                let b: Vec<String> = bytes().iter().map(|x| format!("{x:02x}")).collect();
                return Some(Stop::Missing(format!("CPU 명령 {} (주소 0x{e:08x})", b.join(" "))));
            }
            Trap::Int(0x29) => return Some(Stop::Crash(format!("프로그램이 이상을 느끼고 스스로 멈췄어요 (주소 0x{e:08x})"))),
            Trap::Int(n) => return Some(Stop::Missing(format!("인터럽트 {n:#x}"))),
        };
        let text = seh::why(code, &[info.first().copied().unwrap_or(0), info.get(1).copied().unwrap_or(0)], e);
        let ev = Event { n: self.n, ms: self.k.ms(self.n), kind: "예외", proc: self.k.proc as u32, path: text, detail: String::new(), from: e, buf: 0, len: 0, off: 0, file: 0 };
        self.log_events(vec![ev]);
        seh::dispatch(&mut self.cpu, &mut self.mem, &self.k, &seh::record(&self.k, code, e, &info)).err()
    }

    fn call<T: Trace>(&mut self, id: u32, t: &mut T) -> Result<(), Stop> {
        let Some(api) = win::api(id) else {
            return self.refuse(id - win::api_count(), t);
        };
        if self.k.packed {
            let exe = &self.k.modules[0];
            let own = self.cpu.ret(&self.mem)?.wrapping_sub(exe.base) < exe.size;
            if own && !["Load", "GetProc", "GetModule", "Virtual", "Heap", "Global", "Local"].iter().any(|s| api.name.starts_with(s)) {
                self.k.packed = false; // 원래 프로그램이 움직이기 시작했다
            }
        }
        let n = self.n;
        if self.log {
            let a: Vec<String> = (0..api.args.min(8) as u32).map(|i| {
                let v = self.cpu.arg(&self.mem, i).unwrap_or(0);
                let step = if v > 0x10000 && self.mem.read(v + 1, 1) == Ok(0) { 2 } else { 1 };
                let t: String = (0..60).map_while(|j| self.mem.read(v.wrapping_add(j * step), 1).ok().filter(|c| (0x20..0x7f).contains(c))).map(|c| c as u8 as char).collect();
                if v > 0x10000 && t.len() > 2 { format!("{v:x}\"{t}\"") } else { format!("{v:x}") }
            }).collect();
            eprintln!("{n} [{}] {}({}) ← {:x}", self.k.cur, api.name, a.join(","), self.cpu.ret(&self.mem).unwrap_or(0));
        }
        let mut x = Ctx { c: &mut self.cpu, m: &mut self.mem, k: &mut self.k, n, outs: vec![], ret_from: Origin::Other, events: vec![], wide: None };
        let asked = win::probe::before(&mut x, id);
        let v = match (api.f)(&mut x) {
            Ok(v) => {
                if let Some(f) = asked {
                    win::probe::after(&mut x, f, api.name, v);
                }
                v
            }
            Err(s) => {
                // 잠드는 함수는 답이 나오기 전에 돌아온다
                if let (Some(f), Stop::Block) = (asked, &s) {
                    win::probe::after(&mut x, f, api.name, 0);
                }
                let events = x.events;
                self.log_events(events);
                return Err(s);
            }
        };
        let (outs, from, events, wide) = (x.outs, x.ret_from, x.events, x.wide);
        self.cpu.back(&self.mem, api.args as u32)?;
        self.cpu.answer(v);
        if let Some(w) = wide {
            self.cpu.r[EAX] = w;
        }
        let me = self.k.me();
        (me.deadline, me.phase, me.woken) = (None, 0, false);
        self.log_events(events);
        if T::ON {
            t.api(id, outs, from);
        }
        Ok(())
    }

    /// 가짜 PC에 아직 없는 함수를 불렀다. 진짜 윈도우의 함수면 실패했다고 답하고 처음 한 번 적는다. 어디 것인지도 모르면 멈춘다.
    fn refuse<T: Trace>(&mut self, i: u32, t: &mut T) -> Result<(), Stop> {
        let Some(f) = self.k.missing.get(i as usize).cloned() else { return Err(Stop::Missing("알 수 없는 함수".into())) };
        let Some(args) = f.args else { return Err(Stop::Missing(f.text())) };
        let mut x = Ctx { c: &mut self.cpu, m: &mut self.mem, k: &mut self.k, n: self.n, outs: vec![], ret_from: Origin::Other, events: vec![], wide: None };
        if !x.k.refused.contains(&i) {
            x.event("못함", &f.text(), "실패라고 답함".into());
            Rc::make_mut(&mut x.k.refused).insert(i);
        }
        let v = win::known::refusal(&mut x, &f);
        let events = x.events;
        self.cpu.back(&self.mem, args as u32)?;
        self.cpu.answer(v);
        self.log_events(events);
        if T::ON {
            t.api(win::REFUSED, vec![], Origin::Other);
        }
        Ok(())
    }

    /// 맨 앞에서 새 명령을 steps개까지 실행한다. 뒤로 가 있었다면 먼저 맨 앞으로 간다.
    pub fn run(&mut self, steps: u64) {
        if self.n != self.frontier {
            self.seek(self.frontier);
        }
        let to = self.n + steps;
        while self.n < to && self.end.is_none() {
            let next = self.snaps.last().unwrap().n + self.every;
            self.end = self.exec(to.min(next), &mut Off);
            self.frontier = self.n;
            if self.n >= next {
                self.snapshot();
            }
        }
    }

    /// 알림창의 단추를 누른다. 몇 번째 명령에서 눌렀는지도 함께 남는다.
    pub fn answer(&mut self, v: u32) {
        self.seek(self.frontier);
        if self.k.dialog.is_some() {
            self.input(Input::Answer(v));
        }
    }
    /// 바깥에서 무언가 들어온다. 지금(맨 앞)의 일로 기록한다.
    pub fn input(&mut self, v: Input) {
        if !matches!(self.end, None | Some(Stop::Wait(_) | Stop::Idle(_))) {
            return;
        }
        self.seek(self.frontier);
        // 한 명령에 하나씩만 들어온다. 앞의 것이 아직 처리되지 않았으면 그다음 번호로 미룬다.
        let n = self.inputs.last().map_or(self.n, |l| self.n.max(l.0 + 1));
        self.inputs.push((n, v));
        self.end = None;
    }

    /// 사람 없이 돌릴 때: 알림창은 엔터를 누르고, 할 일이 없으면 시계를 보낸다. 더 할 것이 없으면 거짓.
    /// 갈라져 나온 세상이면 원래 세상에서 하던 대로 누른다.
    pub fn unattended(&mut self) -> bool {
        let now = self.k.ms(self.frontier);
        let next = self.later.front().copied();
        match &self.end {
            Some(Stop::Wait(d)) => {
                let usual = d.usual();
                let i = self.later.iter().position(|l| matches!(l.1, Input::Answer(_)));
                let said = i.and_then(|i| self.later.remove(i));
                self.input(said.map_or(Input::Answer(usual), |l| l.1));
            }
            None | Some(Stop::Idle(_)) if next.is_some_and(|l| l.0 <= now) => {
                self.later.pop_front();
                self.input(next.unwrap().1);
            }
            None => {}
            Some(Stop::Idle(t)) => {
                let Some(t) = [*t, next.map(|l| l.0)].into_iter().flatten().min() else { return false };
                self.input(Input::Tick(t.saturating_sub(now).max(1) as u32));
            }
            _ => return false,
        }
        true
    }

    /// 원래 세상의 사람이 답해 준 적 없는 알림창 앞에 서 있는가
    pub fn unasked(&self) -> bool {
        matches!(self.end, Some(Stop::Wait(_))) && !self.later.iter().any(|l| matches!(l.1, Input::Answer(_)))
    }

    /// n번째 명령에서 갈라져 나온 다른 세상. 그때부터 원래 있던 파일을 지킨다.
    pub fn guarded_from(&self, n: u64) -> Machine {
        self.fork(n, Input::Guard)
    }
    /// 분석 중인지 묻는 말에 다르게 답하는 가짜 PC에서 처음부터 다시 산다. 사람이 하던 대로 누르는 것은 같다.
    pub fn disguised(&self, face: u32) -> Machine {
        self.fork(0, Input::Face(face))
    }
    fn fork(&self, n: u64, v: Input) -> Machine {
        let mut m = self.clone();
        m.seek(n);
        m.later = m.inputs[m.k.inputs_used..].iter().filter(|i| !matches!(i.1, Input::Tick(_))).map(|i| (self.ms_at(i.0), i.1)).collect();
        m.inputs.truncate(m.k.inputs_used);
        m.events.retain(|e| e.n < m.n);
        let i = m.at;
        m.snaps.truncate(i + 1);
        for l in m.logs.drain(i..) {
            m.mem.drop_log(l);
        }
        m.wrote.split_off(&m.n); // 갈라진 뒤는 다른 역사다
        m.wrote.retain(|_, w| w.0 <= m.n);
        (m.frontier, m.end) = (m.n, None);
        m.input(v);
        m
    }
    /// n번째 명령의 가짜 시각(ms). 잠든 시간은 일지에 남아 있다.
    fn ms_at(&self, n: u64) -> u64 {
        n / win::state::PER_MS + self.events.iter().filter(|e| e.kind == "잠" && e.n < n).map(|e| e.len as u64).sum::<u64>()
    }

    // ---- 되감기 ----

    fn snapshot(&mut self) {
        self.logs.push(self.mem.take_log());
        let own = apart(&self.snaps.last().unwrap().k, &self.k);
        self.snaps.push(Snap { n: self.n, cpu: self.cpu.clone(), k: self.k.clone(), own });
        self.at = self.snaps.len() - 1;
        // 화면이 조금 가고 뒤를 돌아보기를 되풀이하면 촘촘한 저장점이 쌓인다. 앞뒤 간격이 넉넉해지는 만큼만 남긴다.
        let l = self.snaps.len();
        if l > 2 && self.snaps[l - 1].n - self.snaps[l - 3].n <= self.every {
            self.merge(l - 2);
        }
        // 큰 파일을 조금씩 이어 쓰면 저장점마다 파일이 통째로 하나씩 남는다. 그래서 메모리와 함께 센다
        while self.snaps.len() > 1024 || self.mem.used_bytes() + self.snaps.iter().map(|s| s.own).sum::<usize>() > self.room && self.snaps.len() > 8 {
            // 너무 많아지면 하나 걸러 하나씩 지우고 간격을 두 배로 늘린다.
            for i in (1..self.snaps.len() - 1).rev().filter(|i| i % 2 == 1) {
                self.merge(i);
            }
            self.every *= 2;
        }
    }
    /// 맨 앞에 서 있으면 돌아올 자리를 남긴다. 저장점의 순서가 바뀔 수 있으니 순서를 세기 전에 부른다.
    pub fn settle(&mut self) {
        if self.n == self.frontier && self.n > self.snaps.last().unwrap().n {
            self.snapshot();
        }
    }
    /// 저장점 i를 지우고 그 앞뒤 구간을 하나로 잇는다. 맨 끝에 서 있을 때만 부른다.
    fn merge(&mut self, i: usize) {
        self.snaps.remove(i);
        self.snaps[i].own = apart(&self.snaps[i - 1].k, &self.snaps[i].k);
        let next = self.logs.remove(i);
        let a = &mut self.logs[i - 1];
        // 같은 쪽이 두 기록에 다 있으면 더 옛것이 진짜 원본이다.
        let have: std::collections::HashSet<u64> = mem::log_pages(a).collect();
        let (dup, new): (Log, Log) = next.into_iter().partition(|r| have.contains(&r.page()));
        a.extend(new);
        self.mem.drop_log(dup);
        self.at = self.snaps.len() - 1;
    }

    /// 저장점 i로 간다.
    fn goto(&mut self, i: usize) {
        debug_assert!(self.n < self.frontier || self.n == self.snaps.last().unwrap().n, "돌아올 자리가 없다");
        let mut scratch = self.mem.take_log();
        self.mem.swap(&mut scratch);
        self.mem.drop_log(scratch);
        while self.at > i {
            self.at -= 1;
            self.mem.swap(&mut self.logs[self.at]);
        }
        while self.at < i {
            self.mem.swap(&mut self.logs[self.at]);
            self.at += 1;
        }
        let s = &self.snaps[i];
        self.cpu = s.cpu.clone();
        self.k = s.k.clone();
        self.n = s.n;
        self.mem.enter(self.k.proc as u32);
        self.cache.clear();
        self.rest.clear();
        self.mem.code_writes.clear();
    }

    fn snap_before(&self, n: u64) -> usize {
        self.snaps.partition_point(|s| s.n <= n) - 1
    }

    /// n번째 명령을 실행하기 직전으로 간다.
    pub fn seek(&mut self, n: u64) {
        let n = n.min(self.frontier);
        if n == self.n {
            return;
        }
        self.settle();
        let i = self.snap_before(n);
        if i != self.at || n < self.n {
            self.goto(i);
        }
        let s = self.exec(n, &mut Off);
        debug_assert!(s.is_none(), "{s:?}");
    }

    // ---- 범인 찾기에 쓰는 길 ----

    pub fn epochs_until(&self, n: u64) -> usize {
        self.snap_before(n.max(1) - 1)
    }
    pub fn epoch_start(&self, i: usize) -> u64 {
        self.snaps[i].n
    }
    /// 구간 i에서 바뀐 쪽. 아직 끝나지 않은 구간이면 None.
    pub fn epoch_pages(&self, i: usize) -> Option<impl Iterator<Item = u64> + '_> {
        self.logs.get(i).map(mem::log_pages)
    }
    /// 구간 i의 처음부터 n까지 기록하며 다시 실행한다.
    pub fn retrace<T: Trace>(&mut self, i: usize, n: u64, t: &mut T) {
        self.goto(i);
        t.begin(self.mem.space());
        self.exec(n, t);
    }
    /// 구간 i에서 쓰인 바이트를 적어 둔 것이 있으면
    pub fn wrote(&self, i: usize) -> Option<&Wrote> {
        self.wrote.get(&self.epoch_start(i)).filter(|w| w.0 == self.epoch_end(i)).map(|w| &w.1)
    }
    pub fn keep(&mut self, i: usize, w: Wrote) {
        // 다른 프로그램이 한없이 도는 경우에도 이 기록이 메모리를 다 먹지 않게 한다(쪽마다 512바이트).
        if self.wrote.values().map(|w| w.1.len()).sum::<usize>() > 1 << 17 {
            self.wrote.clear();
        }
        self.wrote.insert(self.epoch_start(i), (self.epoch_end(i), w));
    }
    pub fn epoch_end(&self, i: usize) -> u64 {
        self.snaps.get(i + 1).map_or(self.frontier, |s| s.n)
    }

    /// 그 자리에 지금 있는 바이트. 메모리뿐 아니라 파일과 통로 속도 본다.
    pub fn peek(&self, l: Loc) -> Option<u8> {
        let (s, a) = ((l >> 32) as u32, l as u32);
        let id = s & 0xff_ffff;
        match s >> 24 {
            0 => self.mem.peek(l),
            1 => self.k.fs.values().find(|f| f.id == id)?.data.get(a as usize).copied(),
            2 => self.k.pipes.get(&id).and_then(|p| p.data.get(a.checked_sub(p.gone)? as usize)).copied(),
            4 => self.k.shared.get(&id)?.get(a as usize).copied(),
            _ => None,
        }
    }

    /// 상태 전체의 지문. 되감기가 정확한지 확인할 때만 쓴다.
    pub fn hash(&self) -> u64 {
        let mut h = 0xcbf2_9ce4_8422_2325u64;
        let mut f = |v: u64| h = (h ^ v).wrapping_mul(0x100_0000_01b3).rotate_left(23);
        self.mem.each_page(|p, prot, b| {
            f(p << 8 | prot as u64);
            for c in b.chunks_exact(8) {
                f(u64::from_le_bytes(c.try_into().unwrap()));
            }
        });
        for r in self.cpu.r.into_iter().chain([self.cpu.eip as u64, self.cpu.fl as u64]) {
            f(r);
        }
        self.cpu.fpu.feed(&mut |v| f(v as u64));
        for v in self.cpu.x {
            f(u128::from_le_bytes(v) as u64);
            f((u128::from_le_bytes(v) >> 64) as u64);
        }
        self.cpu.mm.iter().for_each(|v| f(*v));
        f(self.cpu.mxcsr as u64);
        f(self.cpu.il as u64);
        // 파일의 내용은 글자로 풀지 않고 그대로 섞는다. 가짜 윈도우의 프로그램들까지 풀면 지문 하나에 수십 ms가 든다.
        let mut k = self.k.clone();
        for x in Rc::make_mut(&mut k.fs).values_mut() {
            let b = std::mem::take(&mut x.data);
            f(b.len() as u64);
            for c in b.chunks(8) {
                f(c.iter().fold(0, |v, c| v << 8 | *c as u64));
            }
        }
        for b in format!("{k:?}").bytes() {
            f(b as u64);
        }
        h
    }

    pub fn snap_count(&self) -> usize {
        self.snaps.len()
    }
}
