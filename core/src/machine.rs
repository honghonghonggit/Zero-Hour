//! 가짜 PC 한 대. 앞으로 돌리고, 아무 시점으로나 되감는다.
use crate::cpu::{decode::Op, exec::Run, *};
use crate::mem::{self, Log, Mem};
use crate::pe::{self, Image};
use crate::win::sched::{Obj, TState, Thread};
use crate::win::{self, seh, Ctx, Event, Handle, Input, Kernel, Origin, Stop};
use std::collections::BTreeSet;
use std::rc::Rc;

const STACK: (u32, u32) = (0x0010_0000, 0x000f_0000);
const START_CODE: u32 = 0x0020_0000;
const ENV: u32 = 0x0021_0000;
const TEB: u32 = 0x7ffd_e000;
const PEB: u32 = 0x7ffd_f000;
const PARAMS: u32 = 0x0023_0000;
const HEAP: u32 = 0x3000_0000;

#[derive(Clone)]
struct Snap {
    n: u64,
    cpu: Cpu,
    k: Kernel,
}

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
    pub calls: BTreeSet<u32>,
    recent: Vec<u32>,
    cache: Cache,
    snaps: Vec<Snap>,
    /// logs[i]는 저장점 i와 i+1 사이에 바뀐 쪽
    logs: Vec<Log>,
    at: usize,
    /// 저장점 간격
    pub every: u64,
    /// 되감기 기록까지 합쳐 이만큼만 쓴다. 브라우저의 한계는 4GB다.
    pub room: usize,
    /// 갈라져 나온 세상에서 원래 세상의 사람이 하던 대로 따라 할 일: 가짜 시각과 입력
    later: std::collections::VecDeque<(u64, Input)>,
}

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
    /// 비워 두면 실행 파일이 있는 폴더
    pub cwd: String,
    /// 화면 크기. 비워 두면 1024x768
    pub screen: Option<(u32, u32)>,
}

impl Machine {
    pub fn new(exe: &[u8], s: Setup) -> Result<Machine, String> {
        let img = Image::parse(exe)?;
        if img.dll {
            return Err("DLL은 혼자 실행할 수 없어요. 실행 파일(.exe)을 넣어 주세요".into());
        }
        let mut m = Mem::new();
        let mut k = Kernel::new();
        for d in ["C:\\Windows\\System32", "C:\\Zero-Hour\\Temp", "C:\\Zero-Hour\\Desktop", "C:\\Zero-Hour\\AppData", "C:\\Zero-Hour\\Documents", "C:\\Zero-Hour\\Photos", "C:\\Program Files\\Common Files"] {
            k.mkdirs(d);
        }
        for d in &s.dirs {
            k.mkdirs(d);
        }
        for (p, b) in s.files {
            k.mkdirs(win::parent(&p));
            k.create(&p, b, 0x20, 0);
        }
        k.mkdirs(win::parent(&s.exe_path));
        k.create(&s.exe_path, exe.to_vec(), 0x20, 0);
        k.exe = s.exe_path.clone();
        k.admin = exe.windows(20).any(|w| w == b"requireAdministrator");
        if s.slice > 0 {
            k.slice = s.slice;
        }
        k.cwd = if s.cwd.is_empty() { win::parent(&s.exe_path).into() } else { s.cwd };
        k.cmdline = if s.args.is_empty() { format!("\"{}\"", s.exe_path) } else { format!("{} {}", s.exe_path, s.args) };
        k.stdin = Rc::new(s.stdin);
        k.teb = TEB;
        k.born = k.next_file;
        k.screen = s.screen.unwrap_or(k.screen);
        k.heap.next = HEAP;
        k.heap.end = HEAP;
        k.next_handle = 0x40;
        let h = Rc::make_mut(&mut k.handles);
        for i in 0..3 {
            h.insert(0x10 + 4 * i, Handle::Std(i));
        }

        const RW: u8 = mem::R | mem::W;
        m.map(STACK.0, STACK.1, RW);
        m.map(ENV, 0x4000, RW);
        m.map(TEB, 0x2000, RW);
        // 윈도우 함수의 첫 다섯 바이트를 옮겨 두고 그 자리에 자기 코드로 가는 jmp를 심는(후킹) 프로그램이 있다.
        // 그래서 자리마다 "mov eax, 번호; ret 인자"처럼 보이는 바이트를 깔아 둔다. 해독기가 이 자리들을 알아본다(decode.rs).
        let size = win::api_count() * 16 + 0x4000;
        m.map(API_BASE, size, mem::R | mem::X);
        let slots: Vec<u8> = (0..size / 16).flat_map(|i| {
            let mut b = [0xcc; 16];
            b[0] = 0xb8;
            b[1..5].copy_from_slice(&i.to_le_bytes());
            b[5..8].copy_from_slice(&[0xc2, win::api(i).map_or(0, |a| 4 * a.args), 0]);
            b
        }).collect();
        m.poke(API_BASE, &slots);

        let env: Vec<(String, String)> = [
            ("APPDATA", "C:\\Zero-Hour\\AppData"),
            ("COMPUTERNAME", win::kernel::COMPUTER),
            ("ComSpec", "C:\\Windows\\System32\\cmd.exe"),
            ("HOMEDRIVE", "C:"),
            ("HOMEPATH", "\\Zero-Hour"),
            ("NUMBER_OF_PROCESSORS", "1"),
            ("OS", "Windows_NT"),
            ("Path", "C:\\Windows\\System32;C:\\Windows"),
            ("PATHEXT", ".COM;.EXE;.BAT;.CMD"),
            ("PROCESSOR_ARCHITECTURE", "x86"),
            ("SystemDrive", "C:"),
            ("SystemRoot", "C:\\Windows"),
            ("TEMP", "C:\\Zero-Hour\\Temp"),
            ("TMP", "C:\\Zero-Hour\\Temp"),
            ("USERNAME", "visitor"),
            ("USERPROFILE", "C:\\Zero-Hour"),
            ("windir", "C:\\Windows"),
        ]
        .map(|(a, b)| (a.to_string(), b.to_string()))
        .to_vec();
        let block: String = env.iter().map(|(a, b)| format!("{a}={b}\0")).collect::<String>() + "\0";
        k.env = Rc::new(env);
        let mut p = ENV;
        let mut put = |m: &mut Mem, b: Vec<u8>| {
            let a = p;
            m.poke(a, &b);
            p += b.len().div_ceil(4) as u32 * 4 + 4;
            a
        };
        let cmd = k.cmdline.clone();
        k.cmd_a = put(&mut m, Ctx::enc::<false>(&cmd));
        k.cmd_w = put(&mut m, Ctx::enc::<true>(&cmd));
        k.env_a = put(&mut m, Ctx::enc::<false>(&block));
        k.env_w = put(&mut m, Ctx::enc::<true>(&block));

        let w = |m: &mut Mem, a: u32, v: u32| m.poke(a, &v.to_le_bytes());
        w(&mut m, TEB, u32::MAX); // 예외 처리 고리의 끝
        w(&mut m, TEB + 4, STACK.0 + STACK.1);
        w(&mut m, TEB + 8, STACK.0);
        w(&mut m, TEB + 0x18, TEB);
        w(&mut m, TEB + 0x20, 1204);
        w(&mut m, TEB + 0x24, 1208);
        w(&mut m, TEB + 0x30, PEB);
        w(&mut m, PEB + 0x18, 0x0030_0000);

        m.map(pe::LDR, pe::LDR_ROOM, RW);
        w(&mut m, PEB + 0x0c, pe::LDR);
        w(&mut m, PEB + 0x64, 1); // CPU 수
        for (o, v) in [(0xa4, 6), (0xa8, 1), (0xac, 7601), (0xb0, 2), (0xb4, 3), (0xb8, 5), (0xbc, 1)] {
            w(&mut m, PEB + o, v);
        }
        // 켜질 때 받은 것들(RTL_USER_PROCESS_PARAMETERS)
        m.map(PARAMS, 0x1000, RW);
        w(&mut m, PEB + 0x10, PARAMS);
        for (o, v) in [(0, 0x1000), (4, 0x298), (8, 1), (0x18, 0x10), (0x1c, 0x14), (0x20, 0x18), (0x48, k.env_w)] {
            w(&mut m, PARAMS + o, v);
        }
        let mut at = PARAMS + 0x2a0;
        for (o, s) in [(0x24, k.cwd.clone()), (0x38, s.exe_path.clone()), (0x40, k.cmdline.clone())] {
            let b: Vec<u8> = s.encode_utf16().take(300).chain([0]).flat_map(|c| c.to_le_bytes()).collect();
            let n = b.len() as u32 - 2;
            m.write_bytes(at, &b).unwrap();
            w(&mut m, PARAMS + o, n | (n + 2) << 16);
            w(&mut m, PARAMS + o + 4, at);
            at += n + 4 & !3;
        }
        k.next_teb = TEB;
        k.next_tid = 1208;
        let obj = k.new_obj(Obj::Thread(1208));
        k.threads.push(Thread::new(1208, TEB, STACK, obj));

        // 실행 파일을 먼저 올려야 원하는 주소를 차지한다. 기대는 DLL은 따라 올라온다.
        let mut inits = vec![];
        let base = pe::add(&mut m, &mut k, exe, &s.exe_path, &mut inits)?;
        let entry = k.modules[0].entry;
        for d in ["ntdll.dll", "kernel32.dll"] {
            let b = pe::ensure(&mut m, &mut k, d, &mut inits)?.unwrap();
            if d == "ntdll.dll" {
                k.dispatch = pe::export(&mut m, &mut k, b, "KiUserExceptionDispatcher", &mut inits)?.unwrap_or(0);
                k.starter = pe::export(&mut m, &mut k, b, "ZhThreadStart", &mut inits)?.unwrap_or(0);
            }
        }
        pe::tls_room(&mut m, &mut k, TEB);
        w(&mut m, PEB + 8, base);

        // 시작 코드: DLL 준비 → TLS 함수 → 프로그램 → 끝내기. 가짜 PC 안의 진짜 명령이다.
        let mut code = vec![];
        for (f, h) in inits {
            code.extend([0x6a, 1, 0x6a, 1, 0x68]);
            code.extend(h.to_le_bytes());
            code.push(0xb8);
            code.extend(f.to_le_bytes());
            code.extend([0xff, 0xd0]);
        }
        for f in [entry, API_BASE + 16 * win::find_api("kernel32.dll", "ExitProcess").unwrap()] {
            code.push(0xb8);
            code.extend(f.to_le_bytes());
            code.extend([0xff, 0xd0, 0x50]);
        }
        m.map(START_CODE, code.len() as u32, RW);
        m.poke(START_CODE, &code);
        m.protect(START_CODE, code.len() as u32, mem::R | mem::X);

        let mut cpu = Cpu::new();
        cpu.eip = START_CODE;
        cpu.fs = TEB;
        cpu.r[ESP] = STACK.0 + STACK.1 - 0x100;
        cpu.r[EBP] = cpu.r[ESP];
        m.take_log(); // 여기가 0번 시각이다
        m.code_writes.clear();
        let snaps = vec![Snap { n: 0, cpu: cpu.clone(), k: k.clone() }];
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
            snaps,
            logs: vec![],
            at: 0,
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
                        return Some(Stop::Exit(self.k.me().exit));
                    }
                    if let Some((_, d)) = &self.k.dialog {
                        return Some(Stop::Wait(d.clone()));
                    }
                    let e = self.k.earliest();
                    if self.k.threads.iter().any(|t| t.state == TState::Wait && t.keys.contains(&win::sched::INPUT)) {
                        return Some(Stop::Idle(e));
                    }
                    let Some(e) = e else { return Some(Stop::Crash("서로를 기다리다 멈췄어요. 깨워 줄 것이 없어요".into())) };
                    let d = e.saturating_sub(self.k.ms(self.n)).max(1);
                    self.nap(d);
                    self.n += 1;
                    continue;
                }
                if T::ON && from != self.k.cur {
                    t.switch(from, self.k.cur);
                }
            }
            self.k.resched = false;
            if let Some(s) = self.stretch(to.min(self.k.turn).min(next), t) {
                return Some(s);
            }
        }
        None
    }
    /// 한 스레드를 lim까지 쭉 실행한다.
    fn stretch<T: Trace>(&mut self, lim: u64, t: &mut T) -> Option<Stop> {
        while self.n < lim {
            if T::ON {
                t.tick(self.n);
            }
            let i = match self.cache.get(self.cpu.eip, &mut self.mem) {
                Ok(i) => i,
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
                Op::Rdtsc => {
                    let v = self.n * 200 + 0x1000_0000;
                    if T::ON {
                        t.api(u32::MAX, vec![], Origin::Clock);
                    }
                    self.cpu.r[EAX] = v as u32;
                    self.cpu.r[EDX] = (v >> 32) as u32;
                    self.cpu.eip = self.cpu.eip.wrapping_add(i.len as u32);
                }
                op => {
                    if let Err(e) = (Run { c: &mut self.cpu, m: &mut self.mem, t }).step(i) {
                        if let Some(s) = self.trap(e) {
                            return Some(s);
                        }
                    } else if op as u8 == Op::Call as u8 || op as u8 == Op::CallInd as u8 {
                        let e = self.cpu.eip;
                        let r = &mut self.recent[e as usize >> 2 & 1023];
                        if *r != e {
                            *r = e;
                            if e < API_BASE {
                                self.calls.insert(e);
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
    /// 고쳐진 코드의 해독 결과를 버린다.
    fn fresh(&mut self) {
        for (a, n) in std::mem::take(&mut self.mem.code_writes) {
            self.cache.forget(a, n);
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
        let from = self.mem.read(self.cpu.r[ESP], 4).unwrap_or(0);
        let e = Event { n: self.n, ms: self.k.ms(self.n), kind: "잠", path: String::new(), detail: String::new(), from, buf: 0, len: ms as u32, off: 0, file: 0 };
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
            v => {
                self.k.queue.push(v);
                self.k.wake(win::sched::INPUT, false);
            }
        }
    }

    /// CPU 오류. 프로그램에 예외로 알릴 수 있으면 알리고, 아니면 멈출 이유를 돌려준다.
    fn trap(&mut self, t: Trap) -> Option<Stop> {
        let e = self.cpu.eip;
        let bytes = || self.mem.read_bytes(e, 6).or_else(|_| self.mem.read_bytes(e, 2)).unwrap_or_default();
        let (code, info) = match t {
            Trap::Mem(f) if f.addr == e && !f.write => (0xc000_0005, vec![8, e]),
            Trap::Mem(f) => (0xc000_0005, vec![f.write as u32, f.addr]),
            Trap::Divide => (0xc000_0094, vec![]),
            Trap::Break => (0x8000_0003, vec![0]),
            Trap::Halt | Trap::Api(_) => (0xc000_0096, vec![]),
            Trap::Unknown if bytes().starts_with(&[0x0f, 0x0b]) => (0xc000_001d, vec![]),
            Trap::Unknown => {
                let b: Vec<String> = bytes().iter().map(|x| format!("{x:02x}")).collect();
                return Some(Stop::Missing(format!("CPU 명령 {} (주소 0x{e:08x})", b.join(" "))));
            }
            Trap::Int(0x29) => return Some(Stop::Crash(format!("프로그램이 이상을 느끼고 스스로 멈췄어요 (주소 0x{e:08x})"))),
            Trap::Int(n) => return Some(Stop::Missing(format!("인터럽트 {n:#x}"))),
        };
        let text = seh::why(code, &[info.first().copied().unwrap_or(0), info.get(1).copied().unwrap_or(0)], e);
        let ev = Event { n: self.n, ms: self.k.ms(self.n), kind: "예외", path: text, detail: String::new(), from: e, buf: 0, len: 0, off: 0, file: 0 };
        self.log_events(vec![ev]);
        seh::dispatch(&mut self.cpu, &mut self.mem, &self.k, &seh::record(code, e, &info)).err()
    }

    fn call<T: Trace>(&mut self, id: u32, t: &mut T) -> Result<(), Stop> {
        let Some(api) = win::api(id) else {
            let name = self.k.missing.get((id - win::api_count()) as usize).cloned();
            return Err(Stop::Missing(name.unwrap_or_else(|| "알 수 없는 함수".into())));
        };
        if self.k.packed {
            let exe = &self.k.modules[0];
            let own = self.mem.read(self.cpu.r[ESP], 4)?.wrapping_sub(exe.base) < exe.size;
            if own && !["Load", "GetProc", "GetModule", "Virtual", "Heap", "Global", "Local"].iter().any(|s| api.name.starts_with(s)) {
                self.k.packed = false; // 원래 프로그램이 움직이기 시작했다
            }
        }
        let n = self.n;
        if self.log {
            let a: Vec<String> = (0..api.args.min(8) as u32).map(|i| {
                let v = self.mem.read(self.cpu.r[ESP] + 4 + 4 * i, 4).unwrap_or(0);
                let step = if v > 0x10000 && self.mem.read(v + 1, 1) == Ok(0) { 2 } else { 1 };
                let t: String = (0..60).map_while(|j| self.mem.read(v.wrapping_add(j * step), 1).ok().filter(|c| (0x20..0x7f).contains(c))).map(|c| c as u8 as char).collect();
                if v > 0x10000 && t.len() > 2 { format!("{v:x}\"{t}\"") } else { format!("{v:x}") }
            }).collect();
            eprintln!("{n} [{}] {}({}) ← {:x}", self.k.cur, api.name, a.join(","), self.mem.read(self.cpu.r[ESP], 4).unwrap_or(0));
        }
        let mut x = Ctx { c: &mut self.cpu, m: &mut self.mem, k: &mut self.k, n, outs: vec![], ret_from: Origin::Other, events: vec![] };
        let v = match (api.f)(&mut x) {
            Ok(v) => v,
            Err(s) => {
                let events = x.events;
                self.log_events(events);
                return Err(s);
            }
        };
        let (outs, from, events) = (x.outs, x.ret_from, x.events);
        self.cpu.eip = self.mem.read(self.cpu.r[ESP], 4)?;
        self.cpu.r[ESP] = self.cpu.r[ESP].wrapping_add(4 + 4 * api.args as u32);
        self.cpu.r[EAX] = v;
        let me = self.k.me();
        (me.deadline, me.phase, me.woken) = (None, 0, false);
        self.log_events(events);
        if T::ON {
            t.api(id, outs, from);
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
        if matches!(self.end, Some(Stop::Wait(_))) {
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
        (m.frontier, m.end) = (m.n, None);
        m.input(Input::Guard);
        m
    }
    /// n번째 명령의 가짜 시각(ms). 잠든 시간은 일지에 남아 있다.
    fn ms_at(&self, n: u64) -> u64 {
        n / win::state::PER_MS + self.events.iter().filter(|e| e.kind == "잠" && e.n < n).map(|e| e.len as u64).sum::<u64>()
    }

    // ---- 되감기 ----

    fn snapshot(&mut self) {
        self.logs.push(self.mem.take_log());
        self.snaps.push(Snap { n: self.n, cpu: self.cpu.clone(), k: self.k.clone() });
        self.at = self.snaps.len() - 1;
        while self.snaps.len() > 1024 || self.mem.used_bytes() > self.room && self.snaps.len() > 8 {
            self.thin();
        }
    }

    /// 저장점이 너무 많아지면 하나 걸러 하나씩 지우고 간격을 두 배로 늘린다.
    fn thin(&mut self) {
        let snaps = std::mem::take(&mut self.snaps);
        let mut logs = std::mem::take(&mut self.logs).into_iter();
        let last = snaps.len() - 1;
        for (i, s) in snaps.into_iter().enumerate() {
            if i % 2 == 0 || i == last {
                self.snaps.push(s);
                if i < last {
                    self.logs.push(logs.next().unwrap());
                }
            } else if i < last {
                // 같은 쪽이 두 기록에 다 있으면 더 옛것이 진짜 원본이다.
                let a = self.logs.last_mut().unwrap();
                let have: std::collections::HashSet<u32> = mem::log_pages(a).collect();
                let (dup, new): (Log, Log) = logs.next().unwrap().into_iter().partition(|r| have.contains(&r.page()));
                a.extend(new);
                self.mem.drop_log(dup);
            }
        }
        self.at = self.snaps.len() - 1;
        self.every *= 2;
    }

    /// 저장점 i로 간다.
    fn goto(&mut self, i: usize) {
        if self.n == self.frontier && self.n > self.snaps.last().unwrap().n {
            self.snapshot(); // 돌아올 자리를 남긴다
        }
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
        self.cache.clear();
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
        let i = self.snap_before(n);
        if i != self.at || n < self.n {
            // goto가 저장점을 하나 늘릴 수 있지만 i 앞쪽은 그대로다.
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
    pub fn epoch_pages(&self, i: usize) -> Option<impl Iterator<Item = u32> + '_> {
        self.logs.get(i).map(mem::log_pages)
    }
    /// 구간 i의 처음부터 n까지 기록하며 다시 실행한다.
    pub fn retrace<T: Trace>(&mut self, i: usize, n: u64, t: &mut T) {
        self.goto(i);
        self.exec(n, t);
    }
    pub fn epoch_end(&self, i: usize) -> u64 {
        self.snaps.get(i + 1).map_or(self.frontier, |s| s.n)
    }

    /// 상태 전체의 지문. 되감기가 정확한지 확인할 때만 쓴다.
    pub fn hash(&self) -> u64 {
        let mut h = 0xcbf2_9ce4_8422_2325u64;
        let mut f = |v: u64| h = (h ^ v).wrapping_mul(0x100_0000_01b3).rotate_left(23);
        self.mem.each_page(|p, prot, b| {
            f((p as u64) << 8 | prot as u64);
            for c in b.chunks_exact(8) {
                f(u64::from_le_bytes(c.try_into().unwrap()));
            }
        });
        for r in self.cpu.r.iter().chain([&self.cpu.eip, &self.cpu.fl]) {
            f(*r as u64);
        }
        self.cpu.fpu.feed(&mut |v| f(v as u64));
        for v in self.cpu.x {
            f(u128::from_le_bytes(v) as u64);
            f((u128::from_le_bytes(v) >> 64) as u64);
        }
        self.cpu.mm.iter().for_each(|v| f(*v));
        f(self.cpu.mxcsr as u64);
        for b in format!("{:?}", self.k).bytes() {
            f(b as u64);
        }
        h
    }

    pub fn snap_count(&self) -> usize {
        self.snaps.len()
    }
}
