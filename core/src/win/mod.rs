//! 가짜 윈도우. 진짜 파일, 레지스트리, 네트워크에는 손이 닿지 않는다.
mod absent;
mod refuse;
mod version;
pub mod advapi;
pub mod crypt;
mod gl;
pub mod kernel;
pub mod known;
pub mod misc;
pub mod net;
pub use misc::by_number;
pub mod os;
pub mod pipes;
pub mod process;
pub mod psapi;
pub mod sched;
pub mod seh;
pub mod shape;
pub mod state;
pub mod user;
pub mod face;
pub mod probe;
pub mod watch;

use crate::cpu::*;
use crate::mem::{Fault, Loc, Mem};
pub use state::*;

/// 프로그램이 멈춘 이유
#[derive(Clone, Debug, PartialEq)]
pub enum Stop {
    /// 프로그램이 할 일이 없어 사람을 기다린다. 있으면 저절로 깨어날 시각(ms).
    Idle(Option<u64>),
    /// 알림창이 떠서 사람을 기다린다.
    Wait(Dialog),
    Exit(u32),
    Crash(String),
    /// 아직 만들지 않은 기능. 이름을 밝히고 멈춘다.
    Missing(String),
    // 아래 셋은 본체 안에서만 오간다.
    /// 이 스레드가 잠들었다. 깨면 같은 함수를 다시 부른다.
    Block,
    /// 레지스터를 이미 새로 정했다. 평소처럼 돌아가지 않는다.
    Jump,
    /// 윈도우 함수가 만질 수 없는 메모리를 만졌다. 프로그램에 예외로 알린다.
    Fault(Fault),
}

/// 바깥에서 들어온 것. 몇 번째 명령에서 들어왔는지와 함께 기록돼 되감아도 똑같이 들어온다.
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Input {
    /// 알림창의 단추
    Answer(u32),
    /// 아무 일 없이 흐른 시간(ms)
    Tick(u32),
    /// 마우스와 글쇠: 윈도우 메시지 번호, 인자 둘
    Msg(u32, u32, u32),
    /// 이때부터 원래 있던 파일을 지킨다("그때 막았다면")
    Guard,
    /// 분석 중인지 묻는 말에 다르게 답한다(face.rs). 맨 처음에만 들어온다
    Face(u32),
}

#[derive(Clone, Debug, PartialEq)]
pub struct Dialog {
    pub title: String,
    pub text: String,
    pub style: u32,
}
impl Dialog {
    /// 엔터를 눌렀을 때 눌리는 단추의 번호
    pub fn usual(&self) -> u32 {
        let v: &[u32] = [&[1][..], &[1, 2], &[3, 4, 5], &[6, 7, 2], &[6, 7], &[4, 2], &[2, 10, 11]].get(self.style as usize & 15).copied().unwrap_or(&[1]);
        *v.get(self.style as usize >> 8 & 3).unwrap_or(&v[0])
    }
}

impl From<Fault> for Stop {
    fn from(f: Fault) -> Self {
        Stop::Fault(f)
    }
}

/// 윈도우 함수가 메모리나 레지스터에 넣은 값이 어디서 왔는지
#[derive(Clone, Debug, PartialEq)]
pub enum Origin {
    /// 다른 메모리에서 그대로 옮겨 옴
    Copy(Loc),
    /// 바이트마다 다른 자리에서 옮겨 옴(글자 부호 바꾸기). i번째 바이트는 앞의 자리에서 v[i]만큼 떨어진 곳에서 왔다
    Each(Loc, std::rc::Rc<Vec<u32>>),
    File { path: String, off: u32 },
    Random,
    Clock,
    /// 가짜 인터넷의 어느 서버가 보내 준 것
    Net(String),
    Other,
}

/// 함께 보는 메모리의 내용을 옮긴 일. 윈도우 함수가 아니라서 번호가 따로 있다.
pub const SHARE: u32 = u32::MAX - 1;
/// 가짜 PC에 없는 함수에 "실패"라고 답한 일
pub const REFUSED: u32 = u32::MAX - 2;
#[derive(Clone, Debug)]
pub struct Out {
    pub addr: Loc,
    pub len: u32,
    pub from: Origin,
}

/// 시간 막대에 찍히는 사건
#[derive(Clone, Debug, PartialEq)]
pub struct Event {
    pub n: u64,
    pub ms: u64,
    pub kind: &'static str,
    pub path: String,
    pub detail: String,
    /// 어느 프로그램이 한 일인가
    pub proc: u32,
    /// 이 함수를 부른 명령의 다음 주소
    pub from: u32,
    pub buf: u32,
    pub len: u32,
    pub off: u32,
    /// 파일 번호. 이름이 바뀌어도 이어진다. 파일이 아니면 0
    pub file: u32,
}

pub struct Ctx<'a> {
    pub c: &'a mut Cpu,
    pub m: &'a mut Mem,
    pub k: &'a mut Kernel,
    pub n: u64,
    pub outs: Vec<Out>,
    pub ret_from: Origin,
    pub events: Vec<Event>,
    /// 돌려주는 값이 32비트에 들어가지 않을 때(64비트 프로그램)
    pub wide: Option<u64>,
}

pub type R = Result<u32, Stop>;
pub struct Api {
    pub dll: &'static str,
    pub name: &'static str,
    pub args: u8,
    pub f: fn(&mut Ctx) -> R,
}

pub const TRUE: u32 = 1;
pub const FALSE: u32 = 0;
pub const INVALID: u32 = u32::MAX;

/// 표에 적은 함수만 있는 것이다. 없는 함수는 0을 돌려주는 대신 멈춘다.
#[macro_export]
macro_rules! apis {
    ($dll:literal; $($name:ident $args:literal $f:expr;)*) => {
        &[$($crate::win::Api { dll: $dll, name: stringify!($name), args: $args, f: $f }),*]
    };
}

pub fn tables() -> &'static [&'static [Api]] {
    use misc::*;
    &[
        crate::il::MSCOREE, kernel::K32, sched::SCHED, os::OS, pipes::PIPES, process::PROCESS, psapi::K32, psapi::PSAPI, seh::NTDLL, seh::CONTEXTS, user::USER32, user::GDI32, user::SHELL32, SHELL_MORE, GETUNAME, advapi::ADVAPI32, advapi::REG_MORE, TOKENS, crypt::CRYPT, PRNG, SHCORE, CFGMGR32, net::HOST, net::WS2, net::PING, net::PING_OLD, SENSAPI, SECUR32,
        CRYPT32, watch::WATCH, WINTRUST, OLE32, OLEAUT32, version::VERSION, USERENV, WINMM, MSACM, DDRAW, DINPUT, DINPUT7, HHCTRL, DBGHELP, SETUPAPI, absent::DISKS, absent::SERVICES, absent::DEVICES, absent::MIXER, absent::URLS, absent::SIGNED, absent::SHELL_REST, absent::POLICY, absent::COM, absent::D3D, absent::IME, absent::DWM, absent::ACCESS, absent::VIDEO, absent::DOMAIN, absent::DRIVES, absent::PRINTERS, absent::ADAPTERS, absent::SESSIONS, absent::OLEDLG, refuse::ACCOUNTS, refuse::KERNEL, refuse::CERTS, refuse::ROUTES, refuse::TERMINAL, refuse::ETC, absent::DOWNLOAD, refuse::SHARES, refuse::SOUND, refuse::CODECS, refuse::FILMS, refuse::NAMES, refuse::INSTALLED,
    ]
}
pub fn api(id: u32) -> Option<&'static Api> {
    let mut i = id as usize;
    for t in tables() {
        if i < t.len() {
            return Some(&t[i]);
        }
        i -= t.len();
    }
    None
}
pub fn api_count() -> u32 {
    tables().iter().map(|t| t.len() as u32).sum()
}
pub fn find_api(dll: &str, name: &str) -> Option<u32> {
    let mut id = 0;
    for t in tables() {
        for a in t.iter() {
            if a.dll == dll && a.name == name {
                return Some(id);
            }
            id += 1;
        }
    }
    None
}
/// 이 DLL의 함수 이름과 번호
pub fn names(dll: &str) -> impl Iterator<Item = (&'static str, u32)> + '_ {
    tables().iter().flat_map(|t| t.iter()).zip(0..).filter(move |(a, _)| a.dll == dll).map(|(a, i)| (a.name, i))
}
/// 본체가 직접 처리하는 DLL은 메모리에 머리글과 함수 목록만 있다(pe::husk). 자리는 여기서 정한다.
/// 함수들의 자리(API_BASE)보다 아래여야 한다. 64비트 프로그램이 함수 목록을 직접 읽어 "DLL의 자리 + 거리"를 셈할 때
/// 거리가 음수면 4바이트 칸에서 넘쳐 엉뚱한 주소가 된다.
const FAKE_DLL: u32 = 0x7900_0000;
pub fn fakes() -> &'static [&'static str] {
    static ALL: std::sync::OnceLock<Vec<&'static str>> = std::sync::OnceLock::new();
    ALL.get_or_init(|| {
        let mut v: Vec<&str> = vec![];
        for d in tables().iter().flat_map(|t| t.iter()).map(|a| a.dll).chain(known::dlls()) {
            if !v.contains(&d) {
                v.push(d);
            }
        }
        v
    })
}
/// 우리가 만든 함수가 하나라도 든 DLL인가
pub fn made(name: &str) -> bool {
    tables().iter().flat_map(|t| t.iter()).any(|a| a.dll == name)
}
pub fn fake(name: &str) -> Option<u32> {
    fakes().iter().position(|d| *d == name).map(|i| FAKE_DLL + i as u32 * 0x10000)
}
/// kernelbase, api-ms-win-… 같은 다른 이름을 하나로 모은다.
pub fn dll_name(s: &str) -> String {
    let s = s.rsplit(['\\', '/']).next().unwrap_or(s).to_lowercase();
    let s = if s.contains('.') { s } else { s + ".dll" };
    // 여러 DLL의 함수가 섞인 이름은 실제로 든 곳으로 보낸다
    for (head, to) in [("core-winrt", "ole32"), ("core-com", "ole32"), ("core-registry", "advapi32"), ("security", "advapi32"), ("shcore", "shcore"), ("core-version", "version"), ("ntuser", "user32"), ("gdi", "gdi32")] {
        if s.strip_prefix("api-ms-win-").is_some_and(|r| r.starts_with(head)) {
            return format!("{to}.dll");
        }
    }
    if s == "kernelbase.dll" || s.starts_with("api-ms-win-core") {
        "kernel32.dll".into()
    } else if s.starts_with("api-ms-win-crt") || s == "ucrtbase.dll" {
        "ucrtbase.dll".into()
    } else if s == "combase.dll" {
        "ole32.dll".into()
    } else {
        s
    }
}

impl Ctx<'_> {
    pub fn a(&self, i: u32) -> Result<u32, Stop> {
        Ok(self.c.arg(self.m, i)?)
    }
    pub fn ret_addr(&self) -> u32 {
        self.c.ret(self.m).unwrap_or(0)
    }
    pub fn ms(&self) -> u64 {
        self.k.ms(self.n)
    }
    pub fn err(&mut self, code: u32) -> u32 {
        let _ = self.m.write(self.k.teb + self.k.pick(shape::at::LAST_ERROR), code, 4);
        FALSE
    }
    /// 지키는 중인 원래 파일이면 참. 막은 일을 기록하고, 프로그램에는 "거절됨"(오류 5)이라고 답하면 된다.
    pub fn guarded(&mut self, key: &str, what: &str) -> bool {
        let Some(path) = self.k.fs.get(key).filter(|f| self.k.guard && f.id < self.k.born).map(|f| f.path.clone()) else { return false };
        self.event("막음", &path, what.into());
        self.err(5);
        true
    }
    pub fn event(&mut self, kind: &'static str, path: &str, detail: String) {
        self.event_io(kind, path, detail, 0, 0, 0);
    }
    pub fn event_io(&mut self, kind: &'static str, path: &str, detail: String, buf: u32, len: u32, off: u32) {
        let (n, ms, from) = (self.n, self.ms(), self.ret_addr());
        let file = self.k.file(path).or_else(|| self.k.file(&detail)).map_or(0, |f| f.id);
        let proc = self.k.proc as u32;
        self.stirred(kind, path, &detail);
        self.events.push(Event { n, ms, kind, proc, path: path.into(), detail, from, buf, len, off, file });
    }
    pub fn put(&mut self, a: u32, b: &[u8], from: Origin) -> Result<(), Stop> {
        self.m.write_bytes(a, b)?;
        self.outs.push(Out { addr: self.m.at(a), len: b.len() as u32, from });
        Ok(())
    }
    /// 파일의 from..to를 메모리에 넣는다. 프로그램이 썼던 자리는 쓴 쪽의 메모리까지 이어 준다.
    pub fn put_file(&mut self, a: u32, f: &File, from: u32, to: u32) -> Result<(), Stop> {
        self.m.write_bytes(a, &f.data[from as usize..to as usize])?;
        for (i, j, o) in f.origins(from, to) {
            self.outs.push(Out { addr: self.m.at(a + i - from), len: j - i, from: o });
        }
        Ok(())
    }
    /// 메모리 buf의 내용이 파일이나 통로의 to 자리로 나갔다.
    pub fn sent(&mut self, to: Loc, len: u32, buf: u32) {
        if len > 0 {
            self.m.touch(to, len);
            self.outs.push(Out { addr: to, len, from: Origin::Copy(self.m.at(buf)) });
        }
    }
    /// 파일을 읽고 쓰는 자리를 옮긴다.
    pub fn move_to(&mut self, h: u32, to: u64) {
        if let Some(Handle::File { pos, .. }) = self.k.hnd_mut(h) {
            *pos = to;
        }
    }
    /// 켜는 프로그램에 물려줄 손잡이인지 SECURITY_ATTRIBUTES에서 읽어 적는다.
    pub fn pass(&mut self, h: u32, attr: u32) -> Result<(), Stop> {
        if attr != 0 && self.look(attr, "dpd")?[2] != 0 {
            if let Some(h) = std::rc::Rc::make_mut(&mut self.k.handles).get_mut(&h) {
                h.pass = true;
            }
        }
        Ok(())
    }
    pub fn put32(&mut self, a: u32, v: u32) -> Result<(), Stop> {
        self.put(a, &v.to_le_bytes(), Origin::Other)
    }
    /// 널로 끝나는 글자를 읽는다. A 함수의 바이트는 서유럽 코드로 본다.
    pub fn s<const W: bool>(&self, a: u32) -> Result<String, Stop> {
        let mut v = vec![];
        for i in 0..65536u32 {
            let c = if W { self.m.read(a.wrapping_add(2 * i), 2)? } else { self.m.read(a.wrapping_add(i), 1)? };
            if c == 0 {
                break;
            }
            v.push(if W || c < 128 { c as u16 } else { crate::text::from_ansi(&[c as u8])[0] });
        }
        Ok(String::from_utf16_lossy(&v))
    }
    pub fn enc<const W: bool>(s: &str) -> Vec<u8> {
        if W {
            s.encode_utf16().flat_map(|c| c.to_le_bytes()).collect()
        } else {
            crate::text::to_ansi(s)
        }
    }
    /// 버퍼에 글자를 담는 함수들의 공통 약속: 들어가면 길이를, 모자라면 필요한 크기를 돌려준다.
    pub fn out_s<const W: bool>(&mut self, a: u32, cap: u32, s: &str) -> R {
        let mut b = Self::enc::<W>(s);
        let w = if W { 2 } else { 1 };
        let n = (b.len() / w) as u32;
        if n >= cap {
            return Ok(n + 1);
        }
        b.resize(b.len() + w, 0);
        self.put(a, &b, Origin::Other)?;
        Ok(n)
    }
    pub fn path<const W: bool>(&self, a: u32) -> Result<String, Stop> {
        Ok(self.k.full(&self.s::<W>(a)?))
    }
}
