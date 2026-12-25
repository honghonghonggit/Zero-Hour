//! 가짜 PC 한 대. 앞으로 돌리고, 아무 시점으로나 되감는다.
use crate::cpu::{decode::Op, exec::Run, *};
use crate::mem::{self, Log, Mem};
use crate::pe::Image;
use crate::win::{self, Ctx, Event, Handle, Kernel, Module, Origin, Stop};
use std::collections::BTreeSet;
use std::rc::Rc;

/// 우리가 C로 쓴 msvcrt.dll. guest/build.sh가 만든다.
const MSVCRT: &[u8] = include_bytes!("../assets/msvcrt.dll");

const STACK: (u32, u32) = (0x0010_0000, 0x000f_0000);
const START_CODE: u32 = 0x0020_0000;
const ENV: u32 = 0x0021_0000;
const TLS_ROOM: u32 = 0x0022_0000;
const TEB: u32 = 0x7ffd_e000;
const PEB: u32 = 0x7ffd_f000;
const HEAP: u32 = 0x3000_0000;

struct Snap {
    n: u64,
    cpu: Cpu,
    k: Kernel,
}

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
    pub inputs: Vec<(u64, u32)>,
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
}

pub struct Setup {
    pub exe_path: String,
    pub files: Vec<(String, Vec<u8>)>,
    pub dirs: Vec<String>,
}

impl Machine {
    pub fn new(exe: &[u8], s: Setup) -> Result<Machine, String> {
        let img = Image::parse(exe)?;
        if img.dll {
            return Err("DLL은 혼자 실행할 수 없어요. 실행 파일(.exe)을 넣어 주세요".into());
        }
        let mut m = Mem::new();
        let mut k = Kernel::new();
        for d in ["C:\\Windows\\System32", "C:\\Zero-Hour\\Temp", "C:\\Zero-Hour\\Desktop", "C:\\Zero-Hour\\AppData"] {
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
        k.cwd = win::parent(&s.exe_path).into();
        k.cmdline = format!("\"{}\"", s.exe_path);
        k.teb = TEB;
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
        m.map(TLS_ROOM, 0x4000, RW);
        m.map(TEB, 0x2000, RW);
        // 함수 자리를 읽어 보는 프로그램이 있어서 빈 쪽을 깔아 둔다.
        m.map(API_BASE, win::api_count() * 16 + 4096, mem::R);

        // 실행 파일을 먼저 올려야 원하는 주소를 차지한다.
        let main = img.load(&mut m, &s.exe_path)?;
        let rt = Image::parse(MSVCRT)?;
        let rtm = rt.load(&mut m, "C:\\Windows\\System32\\msvcrt.dll")?;
        let (base, entry) = (main.base, main.entry);
        k.modules = Rc::new(vec![main, rtm.clone()]);
        rt.link(&mut m, &mut k, rtm.base)?;
        img.link(&mut m, &mut k, base)?;
        // 요즘 프로그램이 찾는 ucrtbase도 같은 DLL이 대신한다.
        let alias = Module { name: "ucrtbase.dll".into(), ..rtm.clone() };
        Rc::make_mut(&mut k.modules).push(alias);

        let env: Vec<(String, String)> = [
            ("COMPUTERNAME", win::kernel::COMPUTER),
            ("HOMEDRIVE", "C:"),
            ("Path", "C:\\Windows\\System32;C:\\Windows"),
            ("SystemRoot", "C:\\Windows"),
            ("TEMP", "C:\\Zero-Hour\\Temp"),
            ("USERNAME", "visitor"),
            ("USERPROFILE", "C:\\Zero-Hour"),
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
        w(&mut m, TEB + 0x2c, TLS_ROOM);
        w(&mut m, TEB + 0x30, PEB);
        w(&mut m, PEB + 8, base);
        w(&mut m, PEB + 0x18, 0x0030_0000);

        // 시작 코드: DLL 준비 → TLS 함수 → 프로그램 → 끝내기. 가짜 PC 안의 진짜 명령이다.
        let mut code = vec![];
        let mut call3 = |f: u32, h: u32| {
            code.extend([0x6a, 0, 0x6a, 1, 0x68]);
            code.extend(h.to_le_bytes());
            code.push(0xb8);
            code.extend(f.to_le_bytes());
            code.extend([0xff, 0xd0]);
        };
        for (i, (im, md)) in [(&rt, &k.modules[1].clone()), (&img, &k.modules[0].clone())].into_iter().enumerate() {
            let room = TLS_ROOM + 0x1000 * (i as u32 + 1);
            w(&mut m, TLS_ROOM + 4 * i as u32, room);
            for f in im.tls(&mut m, md.base, i as u32, room) {
                call3(f, md.base);
            }
            if im.dll && md.entry != 0 {
                call3(md.entry, md.base);
            }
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
    fn exec<T: Trace>(&mut self, to: u64, t: &mut T) -> Option<Stop> {
        while self.n < to {
            if T::ON {
                t.tick(self.n);
            }
            let i = match self.cache.get(self.cpu.eip, &mut self.mem) {
                Ok(i) => i,
                Err(e) => return Some(self.crash(e)),
            };
            match i.op {
                Op::Api => {
                    let id = i.imm;
                    if let Err(s) = self.call(id, t) {
                        return Some(s);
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
                        return Some(self.crash(e));
                    }
                    if op as u8 == Op::Call as u8 || op as u8 == Op::CallInd as u8 {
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
                for (a, n) in std::mem::take(&mut self.mem.code_writes) {
                    self.cache.forget(a, n);
                }
            }
        }
        None
    }

    fn crash(&self, t: Trap) -> Stop {
        let e = self.cpu.eip;
        let why = match t {
            Trap::Mem(f) if f.addr == e && !f.write => format!("실행할 수 없는 주소 0x{e:08x}로 뛰었어요"),
            Trap::Mem(f) => format!("{} 수 없는 주소 0x{:08x}", if f.write { "쓸" } else { "읽을" }, f.addr),
            Trap::Divide => "0으로 나눴어요".into(),
            Trap::Unknown => {
                let b = self.mem.read_bytes(e, 6).unwrap_or_default();
                let b: Vec<String> = b.iter().map(|x| format!("{x:02x}")).collect();
                return Stop::Missing(format!("CPU 명령 {} (주소 0x{e:08x})", b.join(" ")));
            }
            Trap::Break => "디버거를 부르는 명령을 만났어요".into(),
            Trap::Int(n) => return Stop::Missing(format!("인터럽트 {n:#x}")),
            Trap::Halt | Trap::Api(_) => "허락되지 않은 명령이에요".into(),
        };
        Stop::Crash(format!("{why} (주소 0x{e:08x})"))
    }

    fn call<T: Trace>(&mut self, id: u32, t: &mut T) -> Result<(), Stop> {
        let Some(api) = win::api(id) else {
            let name = self.k.missing.get((id - win::api_count()) as usize).cloned();
            return Err(Stop::Missing(name.unwrap_or_else(|| "알 수 없는 함수".into())));
        };
        let n = self.n;
        let input = self.inputs.get(self.k.inputs_used).filter(|i| i.0 == n).map(|i| i.1);
        let mut x = Ctx {
            c: &mut self.cpu,
            m: &mut self.mem,
            k: &mut self.k,
            n,
            outs: vec![],
            ret_from: Origin::Other,
            events: vec![],
            input,
            used_input: false,
        };
        let v = (api.f)(&mut x)?;
        let (outs, from, events, used) = (x.outs, x.ret_from, x.events, x.used_input);
        self.cpu.eip = self.mem.read(self.cpu.r[ESP], 4)?;
        self.cpu.r[ESP] = self.cpu.r[ESP].wrapping_add(4 + 4 * api.args as u32);
        self.cpu.r[EAX] = v;
        self.k.inputs_used += used as usize;
        for e in events {
            // 되감았다 다시 지나가는 길이면 이미 적혀 있다.
            if self.k.events == self.events.len() {
                self.events.push(e);
            } else {
                debug_assert_eq!(self.events[self.k.events], e);
            }
            self.k.events += 1;
        }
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
            self.seek(self.frontier);
            self.inputs.push((self.n, v));
            self.end = None;
        }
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
        for b in format!("{:?}", self.k).bytes() {
            f(b as u64);
        }
        h
    }

    pub fn snap_count(&self) -> usize {
        self.snaps.len()
    }
}
