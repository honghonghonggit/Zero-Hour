//! 프로그램 켜고 끄기. 프로그램마다 메모리와 손잡이가 따로 있고, 파일과 통로와 시계는 함께 쓴다.
//!
//! 도는 프로그램은 늘 하나다. 스레드의 차례가 다른 프로그램으로 넘어갈 때 Kernel의 "프로그램마다 따로"인 것과
//! 메모리의 쪽 표를 통째로 맞바꾼다(visit). 그래서 다른 코드는 프로그램이 여럿인 줄 몰라도 된다.
use super::*;
use crate::apis;
use crate::cpu::Cpu;
use crate::mem::{self, loc, Mem, SHARED};
use crate::pe::{self, Image};
use sched::{Obj, TState, Thread, OBJ};
use shape::at;
use std::collections::BTreeMap;
use std::rc::Rc;

const STACK: (u32, u32) = (0x0010_0000, 0x000f_0000);
/// 스택을 1MB보다 넉넉히 달라고 적어 둔 exe의 스택이 끝나는 자리. 함수 하나가 512KB를 쓰는 프로그램도 있다.
const DEEP: u32 = 0x3000_0000;
/// 실행 파일이 바라는 스택의 크기. 앞부분만 있으면 읽을 수 있다.
pub fn stack_size(head: impl Fn(u32) -> Option<u32>) -> u32 {
    head(0x3c).and_then(|pe| head(pe + 24 + 72)).unwrap_or(0).min(0x0200_0000).next_multiple_of(0x10000)
}
const START_CODE: u32 = 0x0020_0000;
const ENV: u32 = 0x0021_0000;
/// 64비트의 TEB는 두 쪽을 차지한다
const TEB: (u32, u32) = (0x7ffd_e000, 0x7ffd_d000);
pub const PEB: u32 = 0x7ffd_f000;
const PARAMS: u32 = 0x0023_0000;
/// 64비트에서는 4GB 밖을 바라던 exe가 0x4000_0000에 놓이므로 힙을 그 뒤로 미룬다.
const HEAP: (u32, u32) = (0x3000_0000, 0x5000_0000);
/// 켠 사람(탐색기)의 번호와 첫 프로그램의 번호
const EXPLORER: u32 = 1100;
/// 명령 프롬프트에서 켰을 때 그 창의 번호
pub const PROMPT: u32 = 1160;
const FIRST: u32 = 1204;
/// 끝없이 스스로를 켜는 프로그램이 브라우저까지 멈추지 않게 하는 한도: 동시에, 통틀어
const LIMIT: (usize, usize) = (48, 400);

/// 켜진 적이 있는 프로그램 하나
#[derive(Clone, Debug, PartialEq)]
pub struct Proc {
    pub pid: u32,
    /// 켠 쪽의 pid
    pub parent: u32,
    pub path: String,
    pub cmdline: String,
    /// 기다리는 스레드들이 보는 물건
    pub obj: u32,
    pub exit: Option<u32>,
    /// 켜진 때와 끝난 때(명령 번호)
    pub born: u64,
    pub died: u64,
    /// 실행 파일이 올라간 자리와 크기. 끝난 뒤에도 "박힌 값"을 가려내야 해서 남겨 둔다.
    pub image: (u32, u32),
    /// 쉬는 동안의 것들. 지금 도는 프로그램이면 비어 있다.
    pub own: Own,
}

/// 프로그램 하나를 켜는 데 필요한 것
pub struct Birth<'a> {
    pub exe: &'a [u8],
    pub path: String,
    pub cmdline: String,
    pub cwd: String,
    pub env: Vec<(String, String)>,
    /// 물려받는 손잡이와 표준 입출력. 비어 있으면 콘솔에 잇는다.
    pub handles: BTreeMap<u32, Held>,
    pub std: Option<[u32; 3]>,
    pub asleep: bool,
    /// 켜는 쪽이 정해 준 창의 모양: 표시와 ShowWindow 값(STARTUPINFO)
    pub start: (u32, u32),
    pub n: u64,
}

/// 새 프로그램의 메모리를 차리고 첫 스레드를 만든다. 지금 도는 프로그램은 그대로 남는다.
pub fn birth(m: &mut Mem, k: &mut Kernel, b: Birth) -> Result<usize, String> {
    let (me, i) = (k.proc, k.procs.len());
    let first = i == 0;
    let (pid, tid) = if first { (FIRST, FIRST + 4) } else { (k.next_tid + 4, k.next_tid + 8) };
    let obj = k.new_obj(Obj::Proc(i));
    let parent = if first { EXPLORER } else { k.pid() };
    let (path, cmdline) = (b.path.clone(), b.cmdline.clone());
    k.procs.push(Proc { pid, parent, path, cmdline, obj, exit: None, born: b.n, died: 0, image: (0, 0), own: Own::default() });
    k.next_tid = tid;
    let teb = k.teb;
    // 권한은 켠 쪽에서 물려받는다.
    let above = !first && k.admin | std::mem::take(&mut k.raise);
    if !first {
        k.visit(m, i);
    }
    k.admin = above;
    let r = settle(m, k, b, tid);
    if !first {
        if r.is_err() {
            m.wipe();
        }
        k.visit(m, me);
    }
    k.teb = teb;
    if let Err(e) = r {
        k.threads.retain(|t| t.proc != i);
        k.procs.pop();
        return Err(e);
    }
    Ok(i)
}

/// 윈도우 7에서는 안 돈다고 스스로 적어 둔 프로그램인가. 파일 속 "supportedOS" 목록에 7은 없고 8.1이나 10만 있으면 그렇다.
/// 가짜 PC는 보통 윈도우 7이지만, 이런 프로그램을 켤 때는 윈도우 10이 깔린 PC를 준비한다.
fn needs_ten(exe: &[u8]) -> bool {
    let has = |s: &[u8]| exe.windows(s.len()).any(|w| w.eq_ignore_ascii_case(s));
    has(b"supportedOS") && !has(b"{35138b9a-5d96-4fbd-8e2d-a2440225f93a}") && (has(b"{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}") || has(b"{1f676c76-80e1-4239-95bb-83d0f6d0da78}"))
}

fn settle(m: &mut Mem, k: &mut Kernel, s: Birth, tid: u32) -> Result<(), String> {
    let exe = s.exe;
    k.exe = s.path.clone();
    k.long = Image::parse(exe)?.long;
    k.x64 |= k.long;
    // 64비트 프로그램이 켜진 PC에는 윈도우 10이 깔려 있다고 본다.
    if k.procs.len() == 1 && (k.long || needs_ten(exe)) {
        k.os = (10, 0, 19045);
        super::advapi::upgrade(k);
    }
    k.admin |= exe.windows(20).any(|w| w == b"requireAdministrator");
    k.cwd = s.cwd;
    k.cmdline = s.cmdline;
    k.start = s.start;
    let long = k.long;
    let teb = k.pick(TEB);
    k.teb = teb;
    k.heap.next = k.pick(HEAP);
    k.heap.end = k.heap.next;
    k.next_handle = s.handles.keys().max().map_or(0x40, |h| h.next_multiple_of(4)).max(0x40);
    k.handles = Rc::new(s.handles);
    // 창 프로그램은 표준 입출력 없이 켜진다. 있는 척하면 "창이 없는 환경"으로 알고 제 창 대신 거기에 쓰는 프로그램이 있다.
    let window = s.exe.get(0x3c..0x40).and_then(|b| s.exe.get(u32::from_le_bytes(b.try_into().unwrap()) as usize + 0x5c)) == Some(&2);
    k.std = s.std.unwrap_or(if window { [0; 3] } else { [0x10, 0x14, 0x18] });
    for i in 0..3 {
        let h = 0x10 + 4 * i;
        if !k.handles.contains_key(&h) {
            Rc::make_mut(&mut k.handles).insert(h, Held { open: 1 + i, pass: true });
        }
    }
    let held: Vec<u32> = k.handles.values().map(|h| h.open).collect();
    held.into_iter().for_each(|o| k.grab(o));

    const RW: u8 = mem::R | mem::W;
    let want = stack_size(|a| Some(u32::from_le_bytes(s.exe.get(a as usize..a as usize + 4)?.try_into().unwrap())));
    let stack = if want > 0x0010_0000 { (DEEP - want, want) } else { STACK };
    m.map(stack.0, stack.1, RW);
    m.map(teb, PEB + 0x1000 - teb, RW);
    // 윈도우 함수의 첫 다섯 바이트를 옮겨 두고 그 자리에 자기 코드로 가는 jmp를 심는(후킹) 프로그램이 있다.
    // 그래서 자리마다 "mov eax, 번호; ret 인자"처럼 보이는 바이트를 깔아 둔다. 해독기가 이 자리들을 알아본다(decode.rs).
    let size = api_count() * 16 + 0x4000;
    m.map(API_BASE, size, mem::R | mem::X);
    let slots: Vec<u8> = (0..size / 16).flat_map(|i| {
        let mut b = [0xcc; 16];
        b[0] = 0xb8;
        b[1..5].copy_from_slice(&i.to_le_bytes());
        // 64비트에서는 부른 쪽이 스택을 치운다
        b[5..8].copy_from_slice(&[0xc2, api(i).map_or(0, |a| if long { 0 } else { 4 * a.args }), 0]);
        b
    }).collect();
    m.poke(API_BASE, &slots);

    let block: String = s.env.iter().map(|(a, b)| format!("{a}={b}\0")).collect::<String>() + "\0";
    k.env = Rc::new(s.env);
    let texts = [Ctx::enc::<false>(&k.cmdline), Ctx::enc::<true>(&k.cmdline), Ctx::enc::<false>(&block), Ctx::enc::<true>(&block)];
    m.map(ENV, texts.iter().map(|t| t.len() as u32 + 8).sum::<u32>().max(0x4000), RW);
    let mut p = ENV;
    let [a, b, c, d] = texts.map(|t| {
        let at = p;
        m.poke(at, &t);
        p += t.len().div_ceil(4) as u32 * 4 + 4;
        at
    });
    (k.cmd_a, k.cmd_w, k.env_a, k.env_w) = (a, b, c, d);

    let w = |m: &mut Mem, a: u32, v: u32| m.poke(a, &v.to_le_bytes());
    k.fill_teb(m, teb, stack, tid, PEB);
    // 주소가 들어가는 칸. 64비트에서는 여덟 바이트다
    let cell = |k: &Kernel, m: &mut Mem, a: u32, v: u32| m.poke(a, &k.cell_bytes(v));
    cell(k, m, PEB + k.pick(at::HEAP), 0x0030_0000);

    shared_page(m, k.os, k.x64);
    m.map(pe::LDR, pe::LDR_ROOM, RW);
    cell(k, m, PEB + k.pick(at::LDR), pe::LDR);
    w(m, PEB + k.pick(at::CPUS), 1);
    for (i, v) in [k.os.0, k.os.1, k.os.2, 2, if window { 2 } else { 3 }, 5, 1].into_iter().enumerate() {
        w(m, PEB + k.pick(at::VERSION) + 4 * i as u32, v);
    }
    super::face::dress(k, m);
    // PEB의 뒤쪽 빈 곳에 칸 지도(크기와 비트의 주소)와 DLL 자물쇠를 둔다. ntdll을 직접 쓰는 프로그램이 가져다 쓴다
    m.poke(PEB + 0xf00, &k.laid("dp", &[64, PEB + k.pick(at::SLOT_BITS)]));
    cell(k, m, PEB + k.pick(at::SLOT_MAP), PEB + 0xf00);
    m.poke(PEB + 0xf40, &k.laid("pddppp", &[0, INVALID]));
    cell(k, m, PEB + k.pick(at::LOCK), PEB + 0xf40);
    // 켜질 때 받은 것들(RTL_USER_PROCESS_PARAMETERS)
    m.map(PARAMS, 0x1000, RW);
    cell(k, m, PEB + k.pick(at::PARAMS), PARAMS);
    // 크기, 길이, 표시, 디버그 표시, 콘솔, 콘솔 표시, 입력, 출력, 오류, 지금 폴더(글자와 손잡이), DLL 폴더, 파일, 명령줄, 환경
    let shape = "ddddpdpppwwppwwpwwpwwpp";
    let mut v = vec![0x1000, 0x298, 1, 0, 0, 0, k.std[0], k.std[1], k.std[2]];
    v.resize(22, 0);
    v.push(k.env_w);
    m.poke(PARAMS, &k.laid(shape, &v));
    let spots = super::shape::spots(shape, long);
    let mut at = PARAMS + 0x800;
    for (o, s) in [(9, k.cwd.clone()), (16, k.exe.clone()), (19, k.cmdline.clone())] {
        let b: Vec<u8> = s.encode_utf16().take(300).chain([0]).flat_map(|c| c.to_le_bytes()).collect();
        let n = b.len() as u32 - 2;
        m.write_bytes(at, &b).unwrap();
        w(m, PARAMS + spots[o], n | (n + 2) << 16);
        cell(k, m, PARAMS + spots[o + 2], at);
        at += n + 4 & !3;
    }
    k.next_teb = teb;
    let obj = k.new_obj(Obj::Thread(tid));

    // 실행 파일을 먼저 올려야 원하는 주소를 차지한다. 기대는 DLL은 따라 올라온다.
    let mut inits = vec![];
    k.threads.push(Thread::new(k.proc, tid, teb, stack, obj));
    let base = pe::add(m, k, exe, &s.path, &mut inits)?;
    let entry = if Image::parse(exe)?.clr { API_BASE + 16 * find_api("zh-clr", "_CorExeMain").unwrap() } else { k.modules[0].entry };
    k.procs[k.proc].image = (base, k.modules[0].size);
    for d in ["ntdll.dll", "kernel32.dll"] {
        let b = pe::ensure(m, k, d, &mut inits)?.unwrap();
        if d == "ntdll.dll" {
            k.dispatch = pe::export(m, k, b, "KiUserExceptionDispatcher", &mut inits)?.unwrap_or(0);
            k.starter = pe::export(m, k, b, "ZhThreadStart", &mut inits)?.unwrap_or(0);
        }
    }
    pe::tls_room(m, k, teb);
    cell(k, m, PEB + k.pick(at::IMAGE), base);

    // 시작 코드: DLL 준비 → TLS 함수 → 프로그램 → 끝내기. 가짜 PC 안의 진짜 명령이다.
    k.greeted = Rc::new(inits.clone());
    let kernel = pe::ensure(m, k, "kernel32.dll", &mut vec![])?.unwrap();
    let leave = pe::export(m, k, kernel, "ExitProcess", &mut vec![])?.unwrap();
    let mut code = vec![];
    if long {
        code.extend([0x48, 0x83, 0xec, 0x20]); // sub rsp, 20h: 불리는 쪽이 쓸 빈 네 칸. 스택은 부르기 직전에 16의 배수여야 한다
        for (f, h) in inits {
            code.extend([0x48, 0xb9]); // mov rcx, 모듈
            code.extend(k.widen(h).to_le_bytes());
            code.extend([0xba, 1, 0, 0, 0, 0x41, 0xb8, 1, 0, 0, 0]); // mov edx, 1; mov r8d, 1
            code.extend([0x48, 0xb8]);
            code.extend(k.widen(f).to_le_bytes());
            code.extend([0xff, 0xd0]);
        }
        for (to, v) in [(0xb9, PEB), (0xb8, entry)] {
            code.extend([0x48, to]);
            code.extend(k.widen(v).to_le_bytes());
        }
        code.extend([0xff, 0xd0, 0x89, 0xc1, 0xb8]); // call rax; mov ecx, eax; mov eax, ExitProcess
        code.extend(leave.to_le_bytes());
        code.extend([0xff, 0xd0]);
    } else {
        for (f, h) in inits {
            code.extend([0x6a, 1, 0x6a, 1, 0x68]);
            code.extend(h.to_le_bytes());
            code.push(0xb8);
            code.extend(f.to_le_bytes());
            code.extend([0xff, 0xd0]);
        }
        for f in [entry, leave] {
            code.push(0xb8);
            code.extend(f.to_le_bytes());
            code.extend([0xff, 0xd0, 0x50]);
        }
    }
    m.map(START_CODE, code.len() as u32, RW);
    m.poke(START_CODE, &code);
    m.protect(START_CODE, code.len() as u32, mem::R | mem::X);

    let mut cpu = k.new_cpu(teb);
    cpu.eip = START_CODE;
    cpu.r[ESP] = (stack.0 + stack.1 - 0x100) as u64;
    cpu.r[EBP] = cpu.r[ESP];
    cpu.r[EBX] = PEB as u64; // 잠든 채로 켠 프로그램의 PEB를 여기서 찾는 코드가 있다
    cpu.r[EAX] = k.widen(entry);
    let t = k.threads.iter_mut().find(|t| t.id == tid).unwrap();
    t.cpu = cpu;
    t.suspend = s.asleep as u32;
    Ok(())
}

/// 처음 켜질 때의 환경 변수
pub fn environment(long: bool) -> Vec<(String, String)> {
    [
        ("APPDATA", "C:\\Zero-Hour\\AppData"),
        ("COMPUTERNAME", kernel::COMPUTER),
        ("ComSpec", "C:\\Windows\\System32\\cmd.exe"),
        ("HOMEDRIVE", "C:"),
        ("HOMEPATH", "\\Zero-Hour"),
        ("NUMBER_OF_PROCESSORS", "1"),
        ("OS", "Windows_NT"),
        ("Path", "C:\\Windows\\System32;C:\\Windows"),
        ("PATHEXT", ".COM;.EXE;.BAT;.CMD"),
        ("PROCESSOR_ARCHITECTURE", if long { "AMD64" } else { "x86" }),
        ("SystemDrive", "C:"),
        ("SystemRoot", "C:\\Windows"),
        ("TEMP", "C:\\Zero-Hour\\Temp"),
        ("TMP", "C:\\Zero-Hour\\Temp"),
        ("USERNAME", "visitor"),
        ("USERPROFILE", "C:\\Zero-Hour"),
        ("windir", "C:\\Windows"),
    ]
    .map(|(a, b)| (a.to_string(), b.to_string()))
    .to_vec()
}

impl Kernel {
    /// 이 프로그램의 새 스레드가 쓸 CPU
    pub fn new_cpu(&self, teb: u32) -> Cpu {
        Cpu { fs: teb, long: self.long, far: self.far.0, image: (self.far.1, self.far.2), ..Cpu::new() }
    }
    /// 스레드 정보(TEB)의 첫 모습
    pub fn fill_teb(&self, m: &mut Mem, teb: u32, stack: (u32, u32), tid: u32, peb: u32) {
        let mut put = |at: (u32, u32), v: u32| m.poke(teb + self.pick(at), &self.cell_bytes(v));
        if !self.long {
            put((0, 0), u32::MAX); // 예외 처리 고리의 끝
        }
        put(at::STACK_TOP, stack.0 + stack.1);
        put(at::STACK_LOW, stack.0 + super::kernel::STACK_FLOOR);
        put(at::SELF, teb);
        put(at::PID, self.pid());
        put(at::TID, tid);
        put(at::PEB, peb);
    }
    pub fn pid(&self) -> u32 {
        self.procs[self.proc].pid
    }
    /// 프로그램 i의 자리로 건너간다. 지금 것은 담아 두고 i의 것을 꺼낸다.
    pub fn visit(&mut self, m: &mut Mem, i: usize) {
        if i == self.proc {
            return;
        }
        let mut now = std::mem::take(&mut self.procs[self.proc].own);
        self.trade(&mut now);
        self.procs[self.proc].own = now;
        let mut next = std::mem::take(&mut self.procs[i].own);
        self.trade(&mut next);
        self.procs[i].own = next;
        self.proc = i;
        m.enter(i as u32);
    }
    /// 프로그램 i의 손잡이 표. 지금 것이든 쉬는 것이든.
    pub fn table(&mut self, i: usize) -> (&mut Rc<BTreeMap<u32, Held>>, &mut u32) {
        if i == self.proc {
            (&mut self.handles, &mut self.next_handle)
        } else {
            let o = &mut self.procs[i].own;
            (&mut o.handles, &mut o.next_handle)
        }
    }
    fn running(&self, i: usize) -> bool {
        self.threads.iter().any(|t| t.proc == i && t.state != TState::Dead)
    }
    /// 지금 도는 것 말고도 살아 있는 프로그램이 있는가
    pub fn company(&self) -> bool {
        self.threads.iter().any(|t| t.proc != self.proc && t.state != TState::Dead)
    }

    // ---- 여러 프로그램이 함께 보는 메모리 ----
    // 한 번에 한 프로그램만 돌므로, 차례가 바뀔 때 바뀐 내용을 옮겨 주면 같은 메모리를 보는 것과 다름없다.

    /// 이 프로그램이 펼쳐 둔 것 가운데 바뀐 내용을 거둔다.
    pub fn store(&mut self, m: &mut Mem) -> Vec<Out> {
        let mut outs = vec![];
        for (a, v) in self.views.clone().iter().filter(|v| v.1.share) {
            let Ok(b) = m.read_bytes(*a, v.len) else { continue };
            let old = self.shared.get(&v.id);
            if old.is_some_and(|o| **o == b) {
                continue;
            }
            for (i, n) in changes(old.map_or(&[][..], |o| o), &b) {
                let to = loc(SHARED + v.id, i);
                m.touch(to, n);
                outs.push(Out { addr: to, len: n, from: Origin::Copy(m.at(a + i)) });
            }
            Rc::make_mut(&mut self.shared).insert(v.id, Rc::new(b));
        }
        outs
    }
    /// 그사이 남이 바꾼 내용을 이 프로그램의 메모리에 옮긴다.
    pub fn load(&mut self, m: &mut Mem) -> Vec<Out> {
        let mut outs = vec![];
        for (a, v) in self.views.clone().iter().filter(|v| v.1.share) {
            let (Some(new), Ok(b)) = (self.shared.get(&v.id).cloned(), m.read_bytes(*a, v.len)) else { continue };
            if *new == b {
                continue;
            }
            for (i, n) in changes(&b, &new) {
                m.poke(a + i, &new[i as usize..(i + n) as usize]);
                outs.push(Out { addr: m.at(a + i), len: n, from: Origin::Copy(loc(SHARED + v.id, i)) });
            }
        }
        outs
    }
}
/// 달라진 자리들: 시작과 길이
fn changes(old: &[u8], new: &[u8]) -> Vec<(u32, u32)> {
    let mut v: Vec<(u32, u32)> = vec![];
    for (i, b) in new.iter().enumerate() {
        if old.get(i) == Some(b) {
            continue;
        }
        match v.last_mut() {
            Some((a, n)) if *a + *n == i as u32 => *n += 1,
            _ => v.push((i as u32, 1)),
        }
    }
    v
}

// ---- 끝내기 ----

/// 프로그램 i를 끝낸다. 손잡이를 모두 닫고 메모리를 돌려받는다.
impl Kernel {
    pub fn queue_to(&mut self, i: usize, v: Input) {
        if i == self.proc { self.queue.push(v) } else { self.procs[i].own.queue.push(v) }
    }
    /// 프로그램 i의 창들을 맨 앞으로 가져온다. 물러난 쪽에는 그 사실을 알린다(WM_ACTIVATEAPP).
    /// tell이면 나온 쪽에도 알린다. 스스로 나온 프로그램은 이미 안다.
    pub fn raise(&mut self, i: usize, tell: bool) {
        let was = self.front.first().copied();
        if was == Some(i) {
            return;
        }
        self.front.retain(|f| *f != i);
        self.front.insert(0, i);
        if let Some(j) = was {
            self.queue_to(j, Input::Msg(0x1c, 0, 0));
        }
        if tell {
            self.queue_to(i, Input::Msg(0x1c, 1, 0));
        }
        self.wake(sched::INPUT, false);
    }
    /// 프로그램 i에 남은 창이 없다. 그 뒤에 있던 프로그램이 앞이 된다.
    pub fn lower(&mut self, i: usize) {
        let first = self.front.first() == Some(&i);
        self.front.retain(|f| *f != i);
        if let (true, Some(j)) = (first, self.front.first().copied()) {
            self.queue_to(j, Input::Msg(0x1c, 1, 0));
            self.wake(sched::INPUT, false);
        }
    }
}

fn end(x: &mut Ctx, i: usize, code: u32) -> Result<(), Stop> {
    let me = x.k.proc;
    let p = &x.k.procs[i];
    let (path, how) = (p.path.clone(), if code >> 28 == 0xc { format!("오류로 꺼짐 {code:#010x}") } else { format!("종료 코드 {}", code as i32) });
    if i != 0 {
        x.event("꺼짐", &path, how);
    }
    let teb = x.k.teb;
    x.k.visit(x.m, i);
    let views: Vec<u32> = x.k.views.keys().copied().collect();
    for a in views {
        os::flush_view(x, a)?;
    }
    x.k.store(x.m);
    let mine: Vec<u32> = x.k.threads.iter().filter(|t| t.proc == i).map(|t| t.id).collect();
    if matches!(&x.k.dialog, Some((t, _)) if mine.contains(t)) {
        x.k.dialog = None;
        x.k.wake(sched::INPUT, false);
    }
    for t in 0..x.k.threads.len() {
        if x.k.threads[t].proc == i {
            x.k.finish(t, code);
        }
    }
    let held: Vec<u32> = x.k.handles.keys().copied().collect();
    for h in held {
        kernel::let_go(x, h)?;
    }
    x.m.wipe();
    let last = std::mem::take(&mut x.k.modules);
    x.k.trade(&mut Own::default());
    x.k.modules = Rc::new(last.iter().take(1).cloned().collect());
    x.k.visit(x.m, me);
    x.k.teb = teb;
    let n = x.n;
    let p = &mut x.k.procs[i];
    (p.exit, p.died) = (Some(code), n);
    let obj = p.obj;
    x.k.lower(i);
    x.k.wake(OBJ | obj as u64, false);
    x.k.resched = true;
    Ok(())
}
/// 지금 프로그램이 끝난다. 마지막 하나였다면 가짜 PC가 멈춘다. 그때는 마지막 모습을 볼 수 있게 메모리를 그대로 둔다.
pub fn exit(x: &mut Ctx, code: u32) -> R {
    if !x.k.company() {
        return Err(Stop::Exit(if x.k.proc == 0 { code } else { x.k.procs[0].exit.unwrap_or(code) }));
    }
    let me = x.k.proc;
    end(x, me, code)?;
    Err(Stop::Block)
}
/// ExitProcess의 첫걸음. 다른 스레드를 모두 끝내고, 뒷정리를 부탁할 DLL을 나중에 올라온 것부터 하나씩 알려 준다. 0이면 다 불렀다.
pub fn leave(x: &mut Ctx, out: u32) -> R {
    if !x.k.leaving {
        x.k.leaving = true;
        let me = x.k.tid();
        for t in 0..x.k.threads.len() {
            if x.k.threads[t].proc == x.k.proc && x.k.threads[t].id != me {
                x.k.finish(t, 0);
            }
        }
    }
    // 내려간 DLL은 건너뛴다
    while let Some((f, b)) = Rc::make_mut(&mut x.k.greeted).pop() {
        if x.k.modules.iter().any(|m| m.base == b) {
            x.put32(out, b)?;
            return Ok(f);
        }
    }
    Ok(0)
}
/// 스레드 하나가 끝난다. 그 프로그램의 마지막 스레드였다면 프로그램도 끝난다.
pub fn end_thread(x: &mut Ctx, t: usize, code: u32) -> Result<(), Stop> {
    let i = x.k.threads[t].proc;
    let last = !x.k.threads.iter().enumerate().any(|(j, o)| j != t && o.proc == i && o.state != TState::Dead);
    let others = x.k.threads.iter().any(|o| o.proc != i && o.state != TState::Dead);
    if last && others && x.k.threads[t].state != TState::Dead {
        return end(x, i, code);
    }
    x.k.finish(t, code);
    Ok(())
}
pub fn terminate(x: &mut Ctx) -> R {
    let (h, code) = (x.a(0)?, x.a(1)?);
    let Some(i) = of(x, h) else {
        let e = if matches!(x.k.hnd(h), Some(Handle::Crypt)) { 5 } else { 6 };
        return Ok(x.err(e));
    };
    if i == x.k.proc {
        return exit(x, code);
    }
    if x.k.procs[i].exit.is_some() {
        return Ok(x.err(5));
    }
    let path = x.k.procs[i].path.clone();
    x.event("끄기", &path, "다른 프로그램을 억지로 끔".into());
    end(x, i, code)?;
    Ok(TRUE)
}
/// 손잡이가 가리키는 프로그램
pub fn of(x: &Ctx, h: u32) -> Option<usize> {
    if h == INVALID {
        return Some(x.k.proc);
    }
    match x.k.objs.get(&x.k.obj_of(h)?) {
        Some(Obj::Proc(i)) => Some(*i),
        _ => None,
    }
}

// ---- 켜기 ----

/// 명령줄에서 실행 파일을 찾는다. 따옴표가 없으면 윈도우처럼 빈칸에서 끊어 가며 앞에서부터 맞춰 본다.
fn search(k: &Kernel, line: &str) -> Option<String> {
    let line = line.trim_start();
    let tries: Vec<&str> = match line.strip_prefix('"') {
        Some(l) => vec![l.split('"').next().unwrap_or("")],
        None => line.char_indices().filter(|c| c.1 == ' ' || c.1 == '\t').map(|c| &line[..c.0]).chain([line]).collect(),
    };
    tries.into_iter().find_map(|t| find(k, t))
}
/// 이름 하나를 윈도우가 찾는 순서대로 찾는다: 켜는 프로그램의 폴더, 지금 폴더, 시스템 폴더, Path
pub fn find(k: &Kernel, name: &str) -> Option<String> {
    let name = name.trim();
    if name.is_empty() {
        return None;
    }
    let file = base(name);
    let names = if file.contains('.') { vec![name.to_string()] } else { vec![format!("{name}.exe"), name.to_string()] };
    let path = k.env.iter().find(|e| e.0.eq_ignore_ascii_case("path")).map_or("", |e| &e.1);
    let mut dirs = vec![parent(&k.exe), &k.cwd, "C:\\Windows\\System32", "C:\\Windows"];
    dirs.extend(path.split(';').filter(|d| !d.is_empty()));
    let whole = name.contains(['\\', '/', ':']);
    let is = |p: String| k.file(&p).filter(|f| f.attr & DIR == 0).map(|f| f.path.clone());
    names.iter().find_map(|n| if whole { is(k.full(n)) } else { dirs.iter().find_map(|d| is(k.full(&format!("{d}\\{n}")))) })
}

fn create<const W: bool>(x: &mut Ctx) -> R {
    let (app, line, flags, env, cwd, si, out) = (x.a(0)?, x.a(1)?, x.a(5)?, x.a(6)?, x.a(7)?, x.a(8)?, x.a(9)?);
    let pass = x.a(4)? != 0;
    let mut cmd = if line != 0 { x.s::<W>(line)? } else { format!("\"{}\"", x.s::<W>(app)?) };
    let name = if app != 0 { x.s::<W>(app)? } else { cmd.clone() };
    let found = if app != 0 { x.k.file(&x.k.full(&name)).filter(|f| f.attr & DIR == 0).map(|f| f.path.clone()) } else { search(x.k, &cmd) };
    let Some(mut path) = found else {
        x.event("실행 시도", &name, "그런 프로그램이 가짜 PC에 없음".into());
        return Ok(x.err(2));
    };
    let mut src = Some(line).filter(|l| *l != 0);
    let low = path.to_lowercase();
    if low.ends_with(".bat") || low.ends_with(".cmd") {
        path = "C:\\Windows\\System32\\cmd.exe".into();
        cmd = format!("cmd.exe /c \"{cmd}\"");
        src = None;
    }
    let cwd = if cwd == 0 { x.k.cwd.clone() } else { x.path::<W>(cwd)? };
    if !x.k.is_dir(&cwd) {
        return Ok(x.err(267));
    }
    let env = if env == 0 { x.k.env.to_vec() } else { if flags & 0x400 != 0 { block::<true>(x, env)? } else { block::<false>(x, env)? } };

    // 물려줄 손잡이. 번호까지 그대로 넘어간다.
    let mut handles = BTreeMap::new();
    if pass {
        handles.extend(x.k.handles.iter().filter(|h| h.1.pass).map(|h| (*h.0, *h.1)));
    }
    let s = x.look(si, kernel::STARTUP)?;
    let sf = s[11];
    let mut std = x.k.std;
    if sf & 0x100 != 0 {
        std.copy_from_slice(&s[15..18]);
    } else {
        // 켜는 쪽의 표준 입출력을 이어 쓴다. 번호가 겹치지 않는 자리에 넣는다.
        for s in std.iter_mut().filter(|s| !(0x10..=0x18).contains(*s)) {
            if let (Some(h), false) = (x.k.handles.get(s), handles.contains_key(s)) {
                handles.insert(*s, *h);
            }
        }
    }
    let data = x.k.file(&path).unwrap().data.clone();
    if let Err(e) = Image::parse(&data) {
        x.event("실행 시도", &path, e);
        return Ok(x.err(193));
    }
    let running = (0..x.k.procs.len()).filter(|i| x.k.running(*i)).count();
    if running >= LIMIT.0 || x.k.procs.len() >= LIMIT.1 {
        x.event("실행 시도", &path, "프로그램이 너무 많이 켜져서 막음".into());
        return Ok(x.err(8));
    }
    let start = (sf, s[12]);
    let b = Birth { exe: &data, path: path.clone(), cmdline: cmd.clone(), cwd, env, handles, std: Some(std), asleep: flags & 4 != 0, start, n: x.n };
    let i = match birth(x.m, x.k, b) {
        Ok(i) => i,
        Err(e) => {
            x.event("실행 시도", &path, e);
            return Ok(x.err(193));
        }
    };
    x.event_io("켜기", &path, cmd.clone(), src.unwrap_or(0), if src.is_some() { cmd.encode_utf16().count() as u32 * if W { 2 } else { 1 } } else { 0 }, 0);
    // 명령줄에 실어 보낸 값(열쇠 따위)도 따라갈 수 있게, 글자마다 어디서 왔는지 남긴다.
    if let Some(from) = src {
        let (a, w) = (x.k.procs[i].own.cmd_a, x.k.procs[i].own.cmd_w);
        let n = cmd.encode_utf16().count() as u32;
        let wide = if W { 2 } else { 1 };
        for j in 0..n {
            for (to, size) in [(a + j, 1), (w + 2 * j, wide)] {
                let from = Origin::Copy(x.m.at(from + wide * j));
                x.outs.push(Out { addr: loc(i as u32, to), len: size, from });
            }
        }
    }
    let t = x.k.threads.iter().find(|t| t.proc == i).map(|t| (t.obj, t.id)).unwrap();
    let p = (x.k.procs[i].obj, x.k.procs[i].pid);
    let (hp, ht) = (x.k.open(Handle::Obj(p.0)), x.k.open(Handle::Obj(t.0)));
    x.lay(out, "ppdd", &[hp, ht, p.1, t.1])?;
    x.k.turn = x.k.turn.min(x.n + x.k.slice);
    x.k.resched = true;
    x.err(0);
    Ok(TRUE)
}
fn block<const W: bool>(x: &Ctx, mut a: u32) -> Result<Vec<(String, String)>, Stop> {
    let mut v = vec![];
    loop {
        let s = x.s::<W>(a)?;
        if s.is_empty() {
            return Ok(v);
        }
        a += (s.encode_utf16().count() as u32 + 1) * if W { 2 } else { 1 };
        // "=C:=C:\\폴더"처럼 등호로 시작하는 숨은 변수도 있다
        let cut = s[1.min(s.len())..].find('=').map(|i| i + 1);
        if let Some(i) = cut.filter(|i| s.is_char_boundary(*i)) {
            v.push((s[..i].to_string(), s[i + 1..].to_string()));
        }
    }
}

// ---- 손잡이 복제, 남의 메모리와 스레드 ----

pub fn duplicate(x: &mut Ctx) -> R {
    let (from, h, to, out, pass, opt) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(5)? != 0, x.a(6)?);
    let (Some(a), Some(b)) = (of(x, from), of(x, to)) else { return Ok(x.err(6)) };
    let open = if h >= INVALID - 1 {
        let o = if h == INVALID { x.k.procs[a].obj } else { x.k.me().obj };
        x.k.next_open += 1;
        let id = x.k.next_open;
        Rc::make_mut(&mut x.k.opens).insert(id, (0, Handle::Obj(o)));
        id
    } else {
        match x.k.table(a).0.get(&h) {
            Some(h) => h.open,
            None => return Ok(x.err(6)),
        }
    };
    x.k.grab(open);
    let (t, next) = x.k.table(b);
    *next += 4;
    let new = *next;
    Rc::make_mut(t).insert(new, Held { open, pass });
    if opt & 1 != 0 && h < INVALID - 1 {
        if a == x.k.proc {
            x.k.close(h);
        } else {
            let me = x.k.proc;
            x.k.visit(x.m, a);
            x.k.close(h);
            x.k.visit(x.m, me);
        }
    }
    if out != 0 {
        x.put_ptr(out, new)?;
    }
    Ok(TRUE)
}
/// i번째 프로그램이 64비트인가
pub fn is_long(x: &Ctx, i: usize) -> bool {
    if i == x.k.proc { x.k.long } else { x.k.procs[i].own.long }
}
/// 다른 프로그램의 메모리를 만진다. 남의 프로그램에 끼어드는 것은 중요한 단서라 기록에 남긴다.
fn reach(x: &mut Ctx, write: bool) -> R {
    let (h, there, here, n, done) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
    let Some(i) = of(x, h) else { return Ok(x.err(6)) };
    let me = x.k.proc;
    let r = if write {
        let b = x.m.read_bytes(here, n)?;
        let from = x.m.at(here);
        x.k.visit(x.m, i);
        let r = x.m.write_bytes(there, &b);
        x.k.visit(x.m, me);
        if r.is_ok() {
            x.outs.push(Out { addr: loc(i as u32, there), len: n, from: Origin::Copy(from) });
            if i != me {
                let path = x.k.procs[i].path.clone();
                x.event_io("끼어들기", &path, format!("다른 프로그램의 메모리에 {n}바이트를 써넣음"), here, n, 0);
            }
        }
        r
    } else {
        x.k.visit(x.m, i);
        let r = x.m.read_bytes(there, n);
        x.k.visit(x.m, me);
        match r {
            Ok(b) => {
                x.put(here, &b, Origin::Copy(loc(i as u32, there)))?;
                Ok(())
            }
            Err(e) => Err(e),
        }
    };
    if r.is_err() {
        return Ok(x.err(if write { 998 } else { 299 }));
    }
    if done != 0 {
        x.put_ptr(done, n)?;
    }
    Ok(TRUE)
}
/// 다른 프로그램 안에서 할 일을 하고 돌아온다.
pub fn inside(x: &mut Ctx, h: u32, f: impl FnOnce(&mut Ctx) -> R) -> R {
    let Some(i) = of(x, h) else { return Ok(x.err(6)) };
    let (me, teb) = (x.k.proc, x.k.teb);
    if i != me {
        x.k.visit(x.m, i);
        x.k.teb = x.k.threads.iter().find(|t| t.proc == i).map_or(0, |t| t.teb); // 오류 번호가 엉뚱한 곳에 적히지 않게
    }
    let r = f(x);
    x.k.visit(x.m, me);
    x.k.teb = teb;
    r
}
fn remote_thread(x: &mut Ctx) -> R {
    let (h, size, f, arg, flags, out) = (x.a(0)?, x.a(2)?, x.a(3)?, x.a64(4)?, x.a(5)?, x.a(6)?);
    let Some(i) = of(x, h) else { return Ok(x.err(6)) };
    if i != x.k.proc {
        let path = x.k.procs[i].path.clone();
        x.event("끼어들기", &path, "다른 프로그램 안에서 코드를 돌리기 시작함".into());
    }
    let mut made = None;
    inside(x, h, |x| {
        made = sched::spawn(x, size, f, arg, flags)?;
        Ok(0)
    })?;
    let Some((obj, id)) = made else { return Ok(x.err(8)) };
    if out != 0 {
        x.put32(out, id)?;
    }
    Ok(x.k.open(Handle::Obj(obj)))
}

// ---- 켜져 있는 프로그램 목록 ----

/// 가짜 PC에서 돌고 있는 것으로 보이는 프로그램: (번호, 부모, 이름, 스레드 수, 우선순위, 메모리 KB)
pub fn list(x: &Ctx) -> Vec<(u32, u32, String, u32, u32, u32)> {
    let v = [(0, 0, "System Idle Process", 1, 0, 28), (4, 0, "System", 8, 8, 236), (380, 4, "smss.exe", 1, 11, 400), (604, 380, "csrss.exe", 4, 13, 3000), (628, 380, "winlogon.exe", 6, 13, 2400), (672, 628, "services.exe", 5, 9, 3300), (848, 672, "svchost.exe", 7, 8, 4800), (EXPLORER, 1080, "explorer.exe", 9, 8, 14600)];
    let mut v: Vec<_> = v.into_iter().map(|(a, b, n, t, p, m)| (a, b, n.to_string(), t, p, m)).collect();
    if x.k.procs[0].parent == PROMPT {
        v.push((PROMPT, EXPLORER, "cmd.exe".into(), 1, 8, 2900));
    }
    if x.k.wears(super::face::TOOLS) {
        super::face::RUNNING.iter().for_each(|(id, n)| v.push((*id, EXPLORER, n.to_string(), 4, 8, 9000)));
    }
    for (i, p) in x.k.procs.iter().enumerate().filter(|p| x.k.running(p.0)) {
        let threads = x.k.threads.iter().filter(|t| t.proc == i && t.state != TState::Dead).count() as u32;
        v.push((p.pid, p.parent, base(&p.path).to_string(), threads, 8, x.m.pages(i as u32) * 4));
    }
    v
}
fn process32<const W: bool, const FIRST: bool>(x: &mut Ctx) -> R {
    let a = x.a(1)?;
    let last = x.m.read(a + 8, 4)?;
    let v = list(x);
    let at = if FIRST { 0 } else { v.iter().position(|p| p.0 == last).map_or(v.len(), |i| i + 1) };
    let Some(p) = v.get(at) else { return Ok(x.err(18)) };
    let size = x.m.read(a, 4)?;
    let mut b = x.k.laid("dddpddddd", &[size, 0, p.0, 0, 0, p.3, p.1, p.4, 0]);
    b.truncate(x.k.pick((36, 44)) as usize);
    x.put(a, &b, Origin::Other)?;
    x.out_s::<W>(a + b.len() as u32, 260, &p.2)?;
    Ok(TRUE)
}
/// 스레드 목록. 이 PC에서 도는 프로그램의 것만 적는다.
fn thread32<const FIRST: bool>(x: &mut Ctx) -> R {
    let a = x.a(1)?;
    let last = x.m.read(a + 8, 4)?;
    let v: Vec<(u32, u32)> = x.k.threads.iter().filter(|t| t.state != TState::Dead).map(|t| (t.id, x.k.procs[t.proc].pid)).collect();
    let at = if FIRST { 0 } else { v.iter().position(|t| t.0 == last).map_or(v.len(), |i| i + 1) };
    let Some(&(id, pid)) = v.get(at) else { return Ok(x.err(18)) };
    let size = x.m.read(a, 4)?;
    x.lay(a, "ddddddd", &[size, 0, id, pid, 8, 0, 0])?;
    Ok(TRUE)
}
/// 불러온 DLL 목록. 앞서 어디까지 봤는지는 받은 칸에 적힌 주소로 안다.
fn module32<const W: bool, const FIRST: bool>(x: &mut Ctx) -> R {
    let a = x.a(1)?;
    let last = x.ptr(a + x.k.pick((28, 40)))?;
    let v = &x.k.modules;
    let at = if FIRST { 0 } else { v.iter().rposition(|m| m.base == last).map_or(v.len(), |i| i + 1) };
    let Some(m) = v.get(at).cloned() else { return Ok(x.err(18)) };
    let pid = x.k.procs[x.k.proc].pid;
    let size = x.m.read(a, 4)?;
    let to = a + x.lay(a, "dddddpdp", &[size, 1, pid, 0xffff, 0xffff, m.base, m.size, m.base])?;
    x.out_s::<W>(to, 256, base(&m.path))?;
    x.out_s::<W>(to + if W { 512 } else { 256 }, 260, &m.path)?;
    Ok(TRUE)
}
pub fn modules(x: &mut Ctx) -> R {
    let w = x.k.cell();
    let (out, room) = (x.a(1)?, x.a(2)? / w);
    let Some(p) = misc::whose(x)? else { return Ok(x.err(6)) };
    // 다른 프로그램의 속은 들여다보지 않으므로 실행 파일 하나만 보인다
    let mut v = vec![x.k.procs[p].image.0];
    if p == x.k.proc {
        x.k.modules.iter().for_each(|m| if !v.contains(&m.base) { v.push(m.base) });
    }
    for (i, b) in v.iter().take(room as usize).enumerate() {
        x.put_ptr(out + w * i as u32, *b)?;
    }
    x.put32(x.a(3)?, w * v.len() as u32)?;
    Ok(TRUE)
}
/// GetModuleFileNameEx가 가리키는 파일. 둘째 인자가 0이면 프로그램 자신이다.
pub fn module_path(x: &Ctx) -> Result<Option<String>, Stop> {
    let (Some(p), h) = (misc::whose(x)?, x.a(1)?) else { return Ok(None) };
    if h == 0 || h == x.k.procs[p].image.0 {
        return Ok(Some(x.k.procs[p].path.clone()));
    }
    Ok(x.k.modules.iter().find(|m| p == x.k.proc && m.base == h).map(|m| m.path.clone()))
}
pub fn module_name<const W: bool, const FULL: bool>(x: &mut Ctx) -> R {
    let Some(p) = module_path(x)? else { return Ok(x.err(6)) };
    x.out_s::<W>(x.a(2)?, x.a(3)?, if FULL { &p } else { base(&p) })
}
fn open(x: &mut Ctx) -> R {
    let (pass, pid) = (x.a(1)? != 0, x.a(2)?);
    if let Some(i) = (0..x.k.procs.len()).find(|i| x.k.procs[*i].pid == pid && x.k.procs[*i].exit.is_none()) {
        let o = x.k.procs[i].obj;
        let h = x.k.open(Handle::Obj(o));
        Rc::make_mut(&mut x.k.handles).get_mut(&h).unwrap().pass = pass;
        return Ok(h);
    }
    // 윈도우의 부품인 척하는 것들은 이름뿐이라 열어 줄 수 없다.
    let known = list(x).iter().any(|p| p.0 == pid);
    Ok(x.err(if known { 5 } else { 87 }))
}

/// 프로그램의 기본 정보를 묻는 창구(ntdll)
pub fn information(x: &mut Ctx) -> R {
    let (h, class, out, n, got) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
    let Some(i) = of(x, h) else { return Ok(0xc000_0008) };
    let b = match class {
        0 => {
            let p = &x.k.procs[i];
            x.k.laid("dppdpp", &[p.exit.unwrap_or(259), PEB, 1, 8, p.pid, p.parent])
        }
        // 디버거가 붙어 있는가, 64비트 위에서 도는 32비트인가
        7 => x.k.cell_bytes(if x.k.wears(super::face::DEBUGGER) { u32::MAX } else { 0 }),
        26 => x.k.cell_bytes(0),
        // 디버거와 이어진 손잡이, 디버거 없이 켜졌다는 깃발
        0x1e if x.k.wears(super::face::DEBUGGER) => x.k.cell_bytes(0x5c),
        0x1e => return Ok(0xc000_0353),
        0x1f => (!x.k.wears(super::face::DEBUGGER) as u32).to_le_bytes().to_vec(),
        _ => return Ok(0xc000_0003),
    };
    if (n as usize) < b.len() {
        return Ok(0xc000_0004);
    }
    x.put(out, &b, Origin::Other)?;
    if got != 0 {
        x.put32(got, b.len() as u32)?;
    }
    Ok(0)
}

pub const PROCESS: &[Api] = apis! { "kernel32.dll";
    ZhSurf 1 |x| { let u = x.s::<true>(x.a(0)?)?; x.event("주소 열기", &u, "인터넷 주소를 열려고 함. 가짜 PC에는 브라우저가 없음".into()); Ok(0) };
    ZhElevate 0 |x| { x.k.raise = true; x.event("권한", "", "관리자 권한".into()); Ok(0) };
    ZhNoObject 1 |x| { let f = x.s::<true>(x.a(0)?)?; x.event("없는 기능", &f, "스크립트가 찾은 물건이 가짜 PC에 없음".into()); Ok(0) };
    ZhNoOpen 1 |x| { let f = x.s::<true>(x.a(0)?)?; x.event("실행 시도", &f, "가짜 PC에 이 파일을 열 프로그램이 없음".into()); Ok(0) };
    CreateProcessA 10 create::<false>;
    CreateProcessW 10 create::<true>;
    OpenProcess 3 open;
    GetExitCodeProcess 2 |x| { let Some(i) = of(x, x.a(0)?) else { return Ok(x.err(6)) }; let c = x.k.procs[i].exit.unwrap_or(259); x.put32(x.a(1)?, c)?; Ok(TRUE) };
    GetProcessId 1 |x| Ok(match of(x, x.a(0)?) { Some(i) => x.k.procs[i].pid, None => x.err(6) });
    ReadProcessMemory 5 |x| reach(x, false);
    WriteProcessMemory 5 |x| reach(x, true);
    VirtualAllocEx 5 |x| { let (h, a, n, t, p) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?); inside(x, h, |x| kernel::reserve(x, a, n, t, p)) };
    VirtualFreeEx 4 |x| { let (h, a, n, t) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?); inside(x, h, |x| kernel::release(x, a, n, t)) };
    VirtualProtectEx 5 |x| { let (h, a, n, p, old) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?); let mut was = 0; let r = inside(x, h, |x| { let Some(o) = kernel::guard(x, a, n, p) else { return Ok(x.err(487)) }; was = o; Ok(TRUE) })?; if r != 0 { x.put32(old, was)?; } Ok(r) };
    VirtualQueryEx 4 |x| { let (h, a, out) = (x.a(0)?, x.a(1)?, x.a(2)?); let mut v = [0; 7]; inside(x, h, |x| { v = kernel::region(x, a); Ok(0) })?; x.lay(out, kernel::REGION, &v) };
    CreateRemoteThread 7 remote_thread;
    CreateToolhelp32Snapshot 2 |x| Ok(x.k.open(Handle::Crypt));
    Process32FirstW 2 process32::<true, true>;
    Process32NextW 2 process32::<true, false>;
    Process32First 2 process32::<false, true>;
    Process32Next 2 process32::<false, false>;
    Thread32First 2 thread32::<true>;
    Thread32Next 2 thread32::<false>;
    // 힙은 하나이고 속은 보여 주지 않는다
    Heap32ListFirst 2 |x| { let a = x.a(1)?; let v = [x.m.read(a, 4)?, x.k.pid(), 0x0030_0000, 1]; x.lay(a, "pdpd", &v)?; Ok(TRUE) };
    Heap32ListNext 2 |x| Ok(x.err(18));
    Heap32First 3 |x| Ok(x.err(18));
    Heap32Next 1 |x| Ok(x.err(18));
    Module32FirstW 2 module32::<true, true>;
    Module32NextW 2 module32::<true, false>;
    Module32First 2 module32::<false, true>;
    Module32Next 2 module32::<false, false>;
};

// ---- 모든 프로그램이 함께 보는 벽(KUSER_SHARED_DATA) ----

/// 윈도우가 함수를 부르지 않고도 시각과 버전을 볼 수 있게 늘 같은 자리에 걸어 두는 읽기 전용 한 장
const WALL: u32 = 0x7ffe_0000;
fn shared_page(m: &mut Mem, os: (u32, u32, u32), x64: bool) {
    m.map(WALL, 0x1000, mem::R);
    let mut w = |o: u32, v: u32| m.poke(WALL + o, &v.to_le_bytes());
    w(4, 0x0fa0_0000); // 눈금 하나가 15.625ms
    w(0x2c, if x64 { 0x8664_8664 } else { 0x014c_014c });
    w(0x240, 0);
    w(0x244, 0x20_0000);
    if os.0 >= 10 {
        w(0x260, os.2);
    }
    w(0x264, 1); // 서버가 아닌 보통 PC
    w(0x268, 1);
    w(0x26c, os.0);
    w(0x270, os.1);
    // CPU가 할 줄 아는 것. IsProcessorFeaturePresent의 답과 같다
    for i in [2, 3, 6, 8, 10, 12, 13, 36, 37, 38] {
        m.poke(WALL + 0x274 + i, &[1]);
    }
    let mut w = |o: u32, v: u32| m.poke(WALL + o, &v.to_le_bytes());
    w(0x2d0, 0x100);
    w(0x2d4, 2 << 8); // 디버거 없음. 실행 막기는 고른 프로그램만
    w(0x2d8, 1);
    w(0x2e8, 0x4_0000);
    let dir: Vec<u8> = "C:\\Windows\0".encode_utf16().flat_map(|c| c.to_le_bytes()).collect();
    m.poke(WALL + 0x30, &dir);
    clock(m, 0, super::kernel::UPTIME);
}
/// 벽시계를 맞춘다: 켜진 뒤 흐른 시간, 지금 시각, 눈금 수. 세 토막(아래, 위, 위)으로 적는 것은 진짜와 같다.
/// booted는 프로그램을 켜기 전까지 PC가 켜져 있던 시간이다.
pub fn clock(m: &mut Mem, ms: u64, booted: u64) {
    let up = (ms + booted) * 10_000;
    let mut put = |o: u32, v: u64| {
        let (lo, hi) = ((v as u32).to_le_bytes(), ((v >> 32) as u32).to_le_bytes());
        m.poke(WALL + o, &[lo, hi, hi].concat());
    };
    put(8, up);
    put(0x14, START + ms * 10_000);
    put(0x320, up / 156_250);
    m.poke(WALL, &((up / 156_250) as u32).to_le_bytes());
}
