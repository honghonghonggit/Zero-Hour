//! 프로그램이 "지금 누가 나를 들여다보고 있나"를 확인한 일을 가려 적는다(DESIGN 4.19).
//! 답을 바꾸지는 않는다. 무엇을 물었고 가짜 PC가 무엇이라고 답했는지만 사건으로 남긴다.
//! 멀쩡한 프로그램도 흔히 하는 것(메모리 크기, 사용자 이름)과 그렇지 않은 것을 "흔한 확인"과 "확인"으로 나눈다.

use super::*;
use crate::cpu::decode::{decode, Arg, Insn, Op};
use crate::cpu::ECX;
use std::collections::BTreeSet;
use std::rc::Rc;

pub const DEBUG: &str = "디버거";
pub const VM: &str = "가상 PC";
pub const TIME: &str = "시간";
pub const USE: &str = "사용 흔적";

/// 잇달아 해야 뜻이 생기는 일
#[derive(Clone, Copy, Debug, Default, PartialEq)]
enum Step {
    #[default]
    None,
    Clock,
    Sleep(u32),
    Cursor,
    Cpuid,
}
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Probe {
    /// 이미 적은 것. 같은 말을 두 번 적지 않는다
    said: Rc<BTreeSet<String>>,
    /// 방금 한 일 셋(오래된 것부터)과 그때의 명령 번호, 스레드
    last: [(Step, u64, u32); 3],
    /// 앞으로 눈여겨볼 명령의 수와 그 스레드
    pub near: (u32, u32),
}

/// 이름에 이 글자가 들면 가상 PC가 남기는 흔적이다(소문자)
const MACHINE: &[&str] = &["vbox", "virtualbox", "vmware", "vmhgfs", "vmmouse", "vmtools", "vmrawdsk", "qemu", "virtio", "parallels tools", "prl_", "xenbus", "xenservice", "hyper-v", "virtual machine\\guest", "sbiedll", "sandboxie", "cuckoo", "joebox"];
/// 분석하는 사람이 쓰는 도구
pub const TOOL: &[&str] = &["ollydbg", "x32dbg", "x64dbg", "windbg", "immunitydebugger", "obsidiangui", "\\\\.\\sice", "\\\\.\\ntice", "wireshark", "procmon", "processhacker"];
/// 켜진 프로그램 목록에서 찾을 만한 이름. 실행 파일에 그대로 적혀 있는지 본다
const NAMES: &[&str] = &["vmtoolsd.exe", "vmwaretray.exe", "vmwareuser.exe", "vmacthlp.exe", "vboxservice.exe", "vboxtray.exe", "qemu-ga.exe", "prl_tools.exe", "prl_cc.exe", "xenservice.exe", "vmsrvc.exe", "vmusrvc.exe", "sbiesvc.exe", "joeboxcontrol.exe", "joeboxserver.exe",
    "ollydbg.exe", "x32dbg.exe", "x64dbg.exe", "windbg.exe", "ida.exe", "ida64.exe", "idaq.exe", "idaq64.exe", "immunitydebugger.exe", "wireshark.exe", "dumpcap.exe", "fiddler.exe", "procmon.exe", "procmon64.exe", "procexp.exe", "procexp64.exe", "processhacker.exe", "pestudio.exe", "tcpview.exe"];
/// 분석용 PC에 흔히 붙는 사용자 이름과 컴퓨터 이름
const PEOPLE: &[&str] = &["sandbox", "maltest", "malware", "cuckoo", "wdagutilityaccount", "tequilaboomboom", "virus", "john doe", "currentuser"];

/// 무엇을 보아야 하는 함수인가
#[derive(Clone, Copy, PartialEq)]
enum Rule {
    No,
    /// 물었다는 것만으로 뜻이 통하는 것: 갈래, 무엇을, 흔한 일인가
    Ask(&'static str, &'static str, bool),
    /// i번째 인자가 이름인 것
    Name(u8, bool),
    Clock,
    Sleep,
    /// 켜진 프로그램의 목록
    List,
    Who(&'static str),
    Remote,
    Process,
    System,
    Context,
    Disk,
    /// 창 부품 쪽(guest/)에서 알려 오는 것
    Told,
}
fn pick(n: &str) -> Rule {
    use Rule::*;
    match n {
        "IsDebuggerPresent" => Ask(DEBUG, "디버거가 붙어 있는지 윈도우에 물음", true),
        "CheckRemoteDebuggerPresent" => Remote,
        "NtQueryInformationProcess" => Process,
        "NtQuerySystemInformation" => System,
        "GetThreadContext" => Context,
        "CreateFileA" | "GetFileAttributesA" | "FindFirstFileA" | "GetModuleHandleA" => Name(0, false),
        "CreateFileW" | "GetFileAttributesW" | "GetFileAttributesExW" | "FindFirstFileW" | "FindFirstFileExW" | "GetModuleHandleW" => Name(0, true),
        "GetModuleHandleExW" | "RegOpenKeyExW" | "RegOpenKeyW" | "RegQueryValueExW" | "RegGetValueW" | "OpenServiceW" => Name(1, true),
        "RegOpenKeyExA" | "RegOpenKeyA" | "RegQueryValueExA" | "OpenServiceA" => Name(1, false),
        "OpenMutexA" => Name(2, false),
        "OpenMutexW" => Name(2, true),
        "GetTickCount" | "GetTickCount64" | "QueryPerformanceCounter" | "GetSystemTimeAsFileTime" | "GetSystemTime" | "GetLocalTime" | "timeGetTime" => Clock,
        "Sleep" | "ZhSleepEx" => Sleep,
        "Process32First" | "Process32FirstW" | "EnumProcesses" | "WTSEnumerateProcessesW" => List,
        "GetUserNameA" | "GetUserNameW" => Who("사용자 이름"),
        "GetComputerNameA" | "GetComputerNameW" | "GetComputerNameExW" => Who("컴퓨터 이름"),
        "GlobalMemoryStatusEx" | "GlobalMemoryStatus" => Ask(VM, "메모리가 얼마나 큰지 물음", true),
        "GetDiskFreeSpaceExA" | "GetDiskFreeSpaceExW" => Ask(VM, "디스크가 얼마나 큰지 물음", true),
        "GetAdaptersInfo" | "GetAdaptersAddresses" => Ask(VM, "랜카드 정보를 물음", true),
        "EnumDeviceDrivers" => Ask(VM, "윈도우에 올라온 드라이버의 목록을 봄", true),
        "DeviceIoControl" => Disk,
        "ZhAsked" => Told,
        _ => No,
    }
}
/// 함수 번호마다 정해 둔 것. 함수를 부를 때마다 이름을 견주면 느리다
fn rule(id: u32) -> Rule {
    static ALL: std::sync::OnceLock<Vec<Rule>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| tables().iter().flat_map(|t| t.iter()).map(|a| pick(a.name)).collect()).get(id as usize).copied().unwrap_or(Rule::No)
}

/// 적을 것 하나: 갈래, 무엇을, 근거, 흔한 일인가
type Found = (&'static str, String, String, bool);

impl Ctx<'_> {
    /// 프로그램에 든 코드가 스스로 한 일인가. 윈도우 DLL이 제 일을 하다가 부른 것은 아니다.
    pub fn by_own(&self, at: u32) -> bool {
        // 스크립트는 윈도우에 든 실행기가 대신 부른다. 실행기가 저를 차리는 동안 한 일은 뺀다
        if crate::script::is_host(self.k) && self.k.modules.first().is_some_and(|m| at.wrapping_sub(m.base) < m.size) {
            return crate::script::running(self.m, self.k);
        }
        if self.k.modules.iter().any(|m| at.wrapping_sub(m.base) < m.size && m.path.get(..11).is_some_and(|p| p.eq_ignore_ascii_case("c:\\windows\\"))) {
            return false;
        }
        match &self.k.clr {
            Some(c) => crate::il::tell::frames(self.c, self.m, self.k).iter().any(|s| crate::il::tell::own(&c.w, s.m)),
            None => true,
        }
    }
    fn found(&mut self, f: Found, answer: &str) {
        let (group, what, proof, common) = f;
        if self.k.probe.said.contains(&what) {
            return;
        }
        Rc::make_mut(&mut self.k.probe.said).insert(what.clone());
        self.event(if common { "흔한 확인" } else { "확인" }, group, format!("{what}|{proof}|{answer}"));
    }
    /// 잇달아 한 일을 살핀다. 사이에 다른 일을 많이 했으면 시간을 재는 보통 프로그램이다.
    fn step(&mut self, s: Step) -> Option<Found> {
        let (n, me) = (self.n, self.k.cur as u32);
        // .NET은 시계 하나를 읽는 데도 명령이 많이 든다
        let near = if self.k.clr.is_some() { 4000 } else { 200 };
        let l = &mut self.k.probe.last;
        *l = [l[1], l[2], (s, n, me)];
        let [a, b, c] = *l;
        if a.2 != me || b.2 != me || b.1 - a.1 > near || c.1 - b.1 > near {
            return None;
        }
        match (a.0, b.0, c.0) {
            (Step::Clock, Step::Sleep(t), Step::Clock) if t >= 400 => Some((TIME, "잠든 시간이 정말로 흘렀는지 잼".into(), format!("시계를 보고 {} 잔 다음 곧바로 시계를 다시 봄", span(t)), false)),
            (Step::Cursor, Step::Sleep(t), Step::Cursor) if t >= 400 => Some((USE, "마우스가 움직이는지 지켜봄".into(), format!("마우스 자리를 보고 {} 잔 다음 다시 봄", span(t)), false)),
            (Step::Clock, Step::Cpuid, Step::Clock) => Some((TIME, "CPU 명령 하나에 걸린 시간을 잼".into(), "rdtsc, cpuid, rdtsc를 잇달아 실행함. 가상 PC에서는 가운데 명령이 유난히 느림".into(), false)),
            _ => None,
        }
    }
    /// 실행 파일에 그대로 적혀 있는 이름들
    fn written(&self, names: &[&'static str]) -> Vec<&'static str> {
        let Some(e) = self.k.modules.first() else { return vec![] };
        let mut b = vec![];
        for p in (0..e.size).step_by(4096) {
            b.extend(self.m.read_bytes(e.base + p, 4096).unwrap_or_else(|_| vec![0; 4096]));
        }
        b.make_ascii_lowercase();
        let has = |s: &str| {
            let hit = |w: usize| {
                let pat: Vec<u8> = s.bytes().flat_map(|c| [c, 0].into_iter().take(w)).collect();
                // 더 긴 이름의 꼬리가 아니어야 한다
                b.windows(pat.len()).enumerate().any(|(i, v)| v[0] == pat[0] && v == pat && (i < w || !b[i - w].is_ascii_alphanumeric() && b[i - w] != b'_'))
            };
            hit(1) || hit(2)
        };
        names.iter().copied().filter(|n| has(n)).collect()
    }
    fn named(&self, s: &str, api: &str) -> Option<Found> {
        let low = s.to_lowercase();
        // 제 폴더에 든 제 파일을 여는 것은 흔적을 찾는 일이 아니다
        let home = parent(&self.k.exe).to_lowercase();
        let reg = api.starts_with("Reg");
        let file = ["CreateFile", "GetFileAttributes", "FindFirst"].iter().any(|w| api.starts_with(w));
        if file && !home.is_empty() && self.k.full(s).to_lowercase().starts_with(&(home + "\\")) {
            return None;
        }
        let what = if reg { "윈도우 설정" } else if api.contains("Module") { "올라온 DLL" } else if api.contains("Service") { "서비스" } else if api.contains("Mutex") { "이름표(뮤텍스)" } else if api.starts_with("Zh") { "떠 있는 창" } else { "파일" };
        if MACHINE.iter().any(|w| low.contains(w)) {
            return Some((VM, format!("가상 PC나 분석용 PC의 흔적을 찾음: {what} {s}"), api.into(), false));
        }
        if TOOL.iter().any(|w| low.contains(w)) {
            return Some((DEBUG, format!("분석 도구를 찾음: {what} {s}"), api.into(), false));
        }
        if reg {
            if low.ends_with("disk\\enum") {
                return Some((VM, "디스크를 만든 회사의 이름을 봄".into(), format!("윈도우 설정 {s}"), false));
            }
            if ["systembiosversion", "videobiosversion", "systemmanufacturer", "systemproductname", "biosvendor"].contains(&low.as_str()) {
                return Some((VM, format!("컴퓨터를 만든 회사와 모델을 봄: {s}"), format!("윈도우 설정 {s}"), true));
            }
            if ["recentdocs", "typedurls", "userassist", "runmru"].iter().any(|w| low.ends_with(w)) {
                return Some((USE, "사람이 쓰던 PC인지 봄: 최근에 쓴 기록".into(), format!("윈도우 설정 {s}"), false));
            }
        } else if api.starts_with("FindFirst") && low.contains("\\windows\\recent\\") {
            return Some((USE, "사람이 쓰던 PC인지 봄: 최근에 연 문서".into(), s.into(), false));
        }
        None
    }
    fn who(&self, what: &str) -> Found {
        let v = self.written(PEOPLE);
        match v.is_empty() {
            true => (USE, format!("{what}을 물음"), String::new(), true),
            false => (USE, format!("{what}이 분석용 PC의 것인지 봄"), format!("실행 파일에 {}라고 적혀 있음", v.join(", ")), false),
        }
    }
}
fn span(t: u32) -> String {
    if t % 1000 == 0 { format!("{}초", t / 1000) } else { format!("{:.1}초", t as f64 / 1000.0) }
}

/// 윈도우 함수를 부르기 바로 앞. 재료가 아직 그대로일 때 본다.
pub fn before(x: &mut Ctx, id: u32) -> Option<Found> {
    let r = rule(id);
    if r == Rule::No {
        return None;
    }
    seen(x, id, r).ok().flatten()
}
fn seen(x: &mut Ctx, id: u32, r: Rule) -> Result<Option<Found>, Stop> {
    let api = api(id).map_or("", |a| a.name);
    let ret = x.ret_addr();
    Ok(match r {
        Rule::Name(i, wide) => {
            let p = x.a(i as u32)?;
            if p < 0x10000 {
                return Ok(None);
            }
            let s = if wide { x.s::<true>(p)? } else { x.s::<false>(p)? };
            x.named(&s, api)
        }
        Rule::Told => {
            let (code, from, p) = (x.a(0)?, x.a(1)?, x.a(2)?);
            match code {
                1 if x.by_own(from) => x.step(Step::Cursor),
                2 if x.by_own(from) => Some((USE, "사람이 마지막으로 마우스나 글쇠를 만진 때를 물음".into(), "GetLastInputInfo".into(), false)),
                3 => { let s = x.s::<true>(p)?; x.named(&s, "ZhFindWindow") }
                4 => Some((DEBUG, "디버거가 이 스레드를 못 보게 숨겨 달라고 함".into(), "NtSetInformationThread(0x11)".into(), false)),
                _ => None,
            }
        }
        Rule::Sleep => {
            // 잠든 함수는 깨어날 때 다시 불린다. 처음 불린 때만 센다
            if x.k.me().deadline.is_some() || api == "Sleep" && !x.by_own(ret) {
                return Ok(None);
            }
            let t = x.a(0)?;
            let v = x.step(Step::Sleep(t));
            // 창이 없고 아직 아무 파일도 쓰지 않은 프로그램의 첫 스레드가 1분 넘게 잔다
            v.or((t >= 60_000 && t != u32::MAX && x.k.cur == 0).then(|| (TIME, "오래 잠들어 시간을 끎".into(), format!("첫 스레드가 {} 동안 잠", span(t)), true)))
        }
        _ if !x.by_own(ret) => None,
        Rule::Ask(g, w, common) => Some((g, w.into(), api.into(), common)),
        Rule::Clock => x.step(Step::Clock),
        // C#에서 제 프로그램 하나를 알아보는 것도 속으로는 목록을 뒤진다
        Rule::List if x.k.clr.as_ref().is_some_and(|c| crate::il::tell::frames(x.c, x.m, x.k).iter().any(|s| &*c.w.m(s.m).name == "GetCurrentProcess")) => None,
        Rule::List => {
            let v = x.written(NAMES);
            Some(match v.is_empty() {
                true => (USE, "켜져 있는 프로그램의 목록을 봄".into(), api.into(), true),
                false => (DEBUG, "켜져 있는 프로그램 가운데 분석 도구나 가상 PC의 것이 있는지 봄".into(), format!("실행 파일에 {} 적혀 있음", v.join(", ")), false),
            })
        }
        Rule::Who(w) => Some(x.who(w)),
        Rule::Remote => Some((DEBUG, "다른 프로그램이 디버거로 붙어 있는지 물음".into(), api.into(), false)),
        Rule::Process => match x.a(1)? {
            c @ (7 | 0x1e | 0x1f) => Some((DEBUG, "디버거가 붙어 있는지 윈도우 깊은 곳에 물음".into(), format!("{api}({c:#x})"), false)),
            _ => None,
        },
        Rule::System => (x.a(0)? == 0x23).then(|| (DEBUG, "윈도우 전체를 들여다보는 디버거가 있는지 물음".into(), format!("{api}(0x23)"), false)),
        Rule::Context => {
            let p = x.a(1)?;
            let f = x.m.read(p + if x.k.long { 0x30 } else { 0 }, 4)?;
            // 멈춤 자리를 담는 칸만 콕 집어 달라고 한 때. 예외를 정리하는 도구는 모든 칸을 달라고 한다
            (f & 0x10 != 0 && f & 7 == 0).then(|| (DEBUG, "디버거가 걸어 둔 멈춤 자리가 있는지 봄".into(), "GetThreadContext(디버그 레지스터)".into(), false))
        }
        Rule::Disk => match x.a(1)? {
            0x2d1400 | 0x70000 | 0x700a0 | 0x7405c => Some((VM, "디스크의 모델이나 크기를 물음".into(), format!("{api}({:#x})", x.a(1)?), true)),
            _ => None,
        },
        Rule::No => None,
    })
}
/// 답까지 나온 뒤에 적는다.
pub fn after(x: &mut Ctx, f: Found, api: &str, v: u32) {
    let answer = match f.0 {
        DEBUG if f.1.contains("숨겨") => "그러겠다고만 답함",
        DEBUG if f.1.contains("켜져") => "목록을 그대로 보여 줌",
        DEBUG if f.1.contains("멈춤 자리") => "없다고 답함",
        DEBUG if !f.1.contains("찾음") => "없다고 답함",
        _ if f.1.contains("찾음") => match (api, v) {
            (a, 0) if a.starts_with("Reg") => "있다고 답함",
            (a, _) if a.starts_with("Reg") => "없다고 답함",
            (_, 0 | u32::MAX) => "없다고 답함",
            ("ZhAsked", _) => "그런 창은 없다고 답함",
            _ => "있다고 답함",
        },
        _ => "",
    };
    x.found(f, answer);
}

// ---- 윈도우에 묻지 않고 CPU 명령으로 확인하는 것 ----

/// 같은 일을 하는 명령들을 앞에서부터 줄줄이 읽는다. 갈라지는 곳도 그냥 지나친다.
fn ahead(x: &Ctx, mut at: u32, n: usize, mut f: impl FnMut(&Insn) -> bool) -> bool {
    for _ in 0..n {
        let Ok(i) = decode(x.m, at, x.c.long) else { return false };
        if f(&i) {
            return true;
        }
        if matches!(i.op, Op::Ret | Op::Jmp) {
            return false;
        }
        at = at.wrapping_add(i.len as u32);
    }
    false
}
pub fn rdtsc(x: &mut Ctx) {
    if x.by_own(x.c.eip) {
        if let Some(f) = x.step(Step::Clock) {
            x.found(f, "");
        }
    }
}
pub fn cpuid(x: &mut Ctx) {
    let at = x.c.eip;
    if !x.by_own(at) {
        return;
    }
    x.step(Step::Cpuid);
    let leaf = x.c.r32(0);
    if leaf >> 8 == 0x40_0000 {
        x.found((VM, "CPU에 가상 PC를 만든 회사의 이름을 물음".into(), format!("cpuid({leaf:#x})"), false), "가상 PC가 아니라고 답함");
    } else if leaf == 1 {
        // 1번 답에는 CPU의 재주가 모두 들어 있어 누구나 묻는다. 그 가운데 "가상 PC인가"(ECX의 맨 위 비트)를 꺼내는지 본다.
        // EBX의 맨 위는 CPU 번호, EDX의 맨 위는 아무도 쓰지 않는 칸이라 헷갈릴 것이 없다
        let hit = ahead(x, at.wrapping_add(2), 24, |i| {
            i.b == Arg::Imm && match i.op {
                Op::Shr | Op::Bt => i.imm & 63 == 31,
                Op::Test | Op::And => i.imm == 0x8000_0000,
                _ => false,
            } && !(i.a == Arg::Reg && i.op == Op::Bt && i.ra != ECX as u8)
        });
        if hit {
            x.found((VM, "CPU에 가상 PC 안인지 물음".into(), "cpuid(1)의 31번 비트".into(), false), "가상 PC가 아니라고 답함");
        }
    }
}
/// 프로그램 정보(PEB)나 스레드 정보(TEB)의 주소를 꺼냈다. 거기서 디버거 표시까지 읽으러 가는지 앞으로 몇 명령을 눈여겨본다.
/// 늘 지켜보면 모든 명령이 느려지므로 이 발걸음이 있을 때만 본다.
pub fn peb(x: &mut Ctx, i: &Insn) {
    // 최적화하지 않은 코드는 칸 번호를 레지스터에 담아 읽는다
    let at = place(x, i).wrapping_sub(x.c.fs);
    if matches!((x.c.long, at), (false, 0x18 | 0x30) | (true, 0x30 | 0x60)) && x.by_own(x.c.eip) {
        x.k.probe.near = (NEAR, x.k.cur as u32);
    }
}
const NEAR: u32 = 100;
/// 명령이 가리키는 메모리 자리
fn place(x: &mut Ctx, i: &Insn) -> u32 {
    use crate::cpu::{exec::Run, Off};
    let (c, m, t) = (&mut *x.c, &mut *x.m, &mut Off);
    if c.long { Run::<_, true> { c, m, t }.ea(i) } else { Run::<_, false> { c, m, t }.ea(i) }
}
/// 눈여겨보는 동안, 다음에 실행할 명령이 디버거 표시를 읽는지 본다.
pub fn glance(x: &mut Ctx) {
    if x.k.probe.near.1 != x.k.cur as u32 {
        return;
    }
    x.k.probe.near.0 -= 1;
    let long = x.c.long;
    let Ok(i) = decode(x.m, x.c.eip, long) else { return };
    if i.b != Arg::Mem && i.a != Arg::Mem || matches!(i.op, Op::Lea | Op::Nop | Op::Api) {
        return;
    }
    let what = match place(x, &i).wrapping_sub(super::process::PEB) {
        2 => "BeingDebugged",
        0x68 if !long => "NtGlobalFlag",
        0xbc if long => "NtGlobalFlag",
        _ => return,
    };
    if x.by_own(x.c.eip) {
        x.found((DEBUG, "디버거가 붙었다는 표시를 메모리에서 직접 읽음".into(), format!("프로그램 정보(PEB)의 {what}"), false), "표시가 없음");
    }
}
/// 예외가 난 자리의 명령이 일부러 낸 것인지 본다.
pub fn trap(x: &mut Ctx, b: &[u8]) {
    if !x.by_own(x.c.eip) {
        return;
    }
    let f: Found = match *b {
        [0xcc, ..] | [0xcd, 3 | 0x2d, ..] => (DEBUG, "멈춤 명령을 일부러 실행해 디버거가 가로채는지 봄".into(), if b[0] == 0xcc { "int3".into() } else { format!("int {:#x}", b[1]) }, false),
        [0xed, ..] if x.c.r32(0) == 0x564d_5868 => (VM, "VMware에만 있는 비밀 통로에 말을 걺".into(), "in eax, dx (VMXh)".into(), false),
        [0x0f, 0x3f, ..] => (VM, "Virtual PC에만 있는 명령을 실행함".into(), "0f 3f".into(), false),
        _ => return,
    };
    let vm = f.0 == VM;
    x.found(f, if vm { "진짜 PC처럼 오류를 냄" } else { "가로채지 않고 프로그램에 오류로 돌려줌" });
}
/// 윈도우 속 표의 자리를 묻는 명령(sidt 따위). 옛 가상 PC에서는 자리가 달랐다.
pub fn table(x: &mut Ctx, name: &str) {
    if x.by_own(x.c.eip) {
        x.found((VM, "윈도우 속 표의 자리로 가상 PC인지 가늠함".into(), name.into(), false), "진짜 PC에서 나올 법한 자리로 답함");
    }
}
