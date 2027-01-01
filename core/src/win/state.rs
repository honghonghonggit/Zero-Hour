//! 가짜 윈도우의 상태. 저장점은 이 구조체를 통째로 `clone` 한다. 큰 것은 Rc라서 값이 싸다.
use super::process::Proc;
use super::sched::{Obj, Thread};
use super::{Dialog, Input, Origin};
use crate::mem::{loc, FILES};
use std::collections::BTreeMap;
use std::rc::Rc;

#[derive(Clone, Debug, PartialEq)]
pub struct File {
    /// 대소문자를 살린 전체 경로
    pub path: String,
    pub data: Rc<Vec<u8>>,
    pub attr: u32,
    pub ctime: u64,
    pub mtime: u64,
    /// 마지막으로 바뀐 명령 번호. 화면이 다시 그릴지 정할 때 쓴다.
    pub ver: u64,
    /// 이름이 바뀌어도 같은 파일이면 같은 번호
    pub id: u32,
    /// 프로그램이 쓴 자리들(처음부터 있던 내용이 아닌 곳). 앞에서부터 겹치지 않게 적는다.
    pub own: Rc<Vec<(u32, u32)>>,
}
impl File {
    /// from..to를 프로그램이 썼다고 적는다.
    pub fn mine(&mut self, mut from: u32, mut to: u32) {
        if from >= to || self.own.iter().any(|(a, b)| *a <= from && to <= *b) {
            return;
        }
        let v = Rc::make_mut(&mut self.own);
        v.retain(|(a, b)| {
            let apart = *b < from || to < *a;
            if !apart {
                (from, to) = (from.min(*a), to.max(*b));
            }
            apart
        });
        let i = v.partition_point(|x| x.0 < from);
        v.insert(i, (from, to));
    }
    /// from..to를 읽었을 때 바이트마다의 출처. 원래 있던 내용과 프로그램이 쓴 내용으로 나뉜다.
    pub fn origins(&self, from: u32, to: u32) -> Vec<(u32, u32, Origin)> {
        let first = |a: u32| Origin::File { path: self.path.clone(), off: a };
        let (mut out, mut at) = (vec![], from);
        for &(a, b) in self.own.iter().filter(|(a, b)| *b > from && *a < to) {
            let (a, b) = (a.max(from), b.min(to));
            if at < a {
                out.push((at, a, first(at)));
            }
            out.push((a, b, Origin::Copy(self.loc(a))));
            at = b;
        }
        if at < to {
            out.push((at, to, first(at)));
        }
        out
    }
    /// 이 파일의 off번째 바이트가 놓인 자리
    pub fn loc(&self, off: u32) -> u64 {
        loc(FILES + self.id, off)
    }
}
pub const DIR: u32 = 0x10;

#[derive(Clone, Debug, PartialEq)]
pub enum Handle {
    Std(u32),
    File { key: String, pos: u64, access: u32, append: bool, share: u32 },
    Find { items: Rc<Vec<File>>, i: usize },
    Key(String),
    /// 스레드가 기다릴 수 있는 것(sched.rs)
    Obj(u32),
    /// 이름 없는 통로. 번호와, 쓰는 쪽인가
    Pipe(u32, bool),
    /// 이름 있는 통로(pipes.rs)의 한쪽 끝. r, w는 손님이 읽고 쓰는 통로, msg는 덩어리째 읽기,
    /// quick은 기다리지 않기, late는 나중에 끝나도 되게 열었음
    Named { id: u32, server: bool, r: u32, w: u32, msg: bool, quick: bool, late: bool },
    Dir(String),
    Map { key: Option<String>, name: String, size: u32, write: bool, id: u32 },
    Crypt,
    /// 소켓(net.rs)
    Sock(u32),
}
/// 프로그램이 쥔 손잡이. 열어 둔 것(opens)을 가리키기만 해서, 복제하거나 물려주면 읽는 자리까지 함께 쓴다.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Held {
    pub open: u32,
    /// 새로 켜는 프로그램에 물려줄 것인가
    pub pass: bool,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Module {
    pub name: String,
    pub path: String,
    pub base: u32,
    pub entry: u32,
    pub size: u32,
    /// 이름 → 번호, 번호 → 주소, 번호 → 넘겨받을 "DLL.함수"
    pub exports: Rc<BTreeMap<String, u32>>,
    pub ords: Rc<BTreeMap<u32, u32>>,
    pub fwd: Rc<BTreeMap<u32, String>>,
    pub tls: Option<Tls>,
    /// 시작 함수보다 먼저 불러야 할 함수
    pub calls: Vec<u32>,
    /// 압축된 파일이면 자기를 푸는 코드가 있는 자리(처음, 끝)
    pub stub: Option<(u32, u32)>,
    /// "시작 함수를 부르지 말라"며 올린 것. 제대로 다시 올리라고 하면 처음부터 새로 올려야 한다
    pub raw: bool,
}
/// 통로 하나. 아직 아무도 읽지 않은 내용과, 지금까지 지나간 바이트 수
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Pipe {
    pub data: Vec<u8>,
    pub gone: u32,
    /// 한 번에 쓴 덩어리의 길이들. 덩어리를 따지지 않는 통로에서는 비어 있다
    pub cuts: Vec<u32>,
}
/// 메모리에 펼쳐 놓은 파일
#[derive(Clone, Debug, PartialEq)]
pub struct View {
    /// 바뀌면 되돌려 적을 파일
    pub key: Option<String>,
    pub off: u32,
    pub len: u32,
    pub id: u32,
    pub count: u32,
    /// 파일이 아니라 프로그램끼리 함께 보는 메모리
    pub share: bool,
}
/// 스레드마다 한 벌씩 가지는 변수의 초기값
#[derive(Clone, Debug, PartialEq)]
pub struct Tls {
    pub slot: u32,
    pub index: u32,
    pub init: Rc<Vec<u8>>,
    pub zero: u32,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Kernel {
    pub fs: Rc<BTreeMap<String, File>>,
    pub reg: Rc<BTreeMap<String, (String, u32, Vec<u8>)>>,
    /// 프로그램이 적은 레지스트리 값이 어느 자리(mem::VALUES)에 있는지. 적을 때마다 새 자리를 준다.
    pub reg_at: Rc<BTreeMap<String, u32>>,
    pub next_value: u32,
    /// 열어 둔 것과 그것을 가리키는 손잡이 수. 모든 프로그램이 함께 쓴다.
    pub opens: Rc<BTreeMap<u32, (u32, Handle)>>,
    pub next_open: u32,
    /// 켜진 적이 있는 프로그램 모두. 끝나도 지우지 않는다. 번호가 곧 메모리 공간의 번호다.
    pub procs: Vec<Proc>,
    /// 지금 도는 프로그램. 아래의 "프로그램마다 따로"인 것들이 이 프로그램의 것이다.
    pub proc: usize,
    /// 64비트 윈도우가 깔린 PC인가. 첫 프로그램이 64비트면 그렇다.
    pub x64: bool,
    pub next_file: u32,
    // 프로그램마다 따로인 것(own! 참고)
    /// 64비트 프로그램인가
    pub long: bool,
    /// .NET 프로그램이면 그 형과 물건들의 상태(il/mod.rs)
    pub clr: Option<Box<crate::il::Clr>>,
    /// 4GB 밖에만 놓일 수 있는 실행 파일의 자리: 주소의 위쪽 32비트, 아래 32비트의 시작, 크기(cpu::Cpu::far)
    pub far: (u32, u32, u32),
    pub handles: Rc<BTreeMap<u32, Held>>,
    pub next_handle: u32,
    pub modules: Rc<Vec<Module>>,
    /// 가져다 쓰려 했지만 아직 만들지 않은 함수. 부르는 순간 멈춘다.
    pub missing: Rc<Vec<super::known::Lost>>,
    /// 그 가운데 불려서 "실패"라고 답한 것들의 번호
    pub refused: Rc<std::collections::BTreeSet<u32>>,
    /// 분석 중인지 확인한 것들(probe.rs)
    pub probe: super::probe::Probe,
    /// 압축된 실행 파일(UPX 등)이 스스로 풀리는 중인가. 함수를 DLL마다 하나씩만 가져오는 것을 보고 짐작한다.
    /// 푸는 코드는 원래 프로그램이 쓰던 함수를 하나라도 못 찾으면 말없이 꺼지므로, 이때는 없는 함수도 "부르면 멈추는 자리"로 준다.
    pub packed: bool,
    /// 파일에 없던 코드가 실행된 구역들(unpack.rs). 같은 구역을 두 번 말하지 않으려고 적어 둔다.
    pub loose: Rc<Vec<u32>>,
    /// 이미 부른 시작 함수들(함수, 모듈). 끝날 때 거꾸로 돌며 다시 부른다
    pub greeted: Rc<Vec<(u32, u32)>>,
    /// ExitProcess가 다른 스레드를 모두 끝내고 뒷정리하는 중. 죽은 스레드가 쥔 잠금은 없는 셈 친다
    pub leaving: bool,
    /// 실행 파일이 관리자 권한을 달라고 적어 두었으면 켠 사람이 "예"를 눌렀다고 본다.
    pub admin: bool,
    /// 가짜 PC에 깔린 윈도우의 판(큰 번호, 작은 번호, 빌드)
    pub os: (u32, u32, u32),
    /// 다음에 켜는 프로그램에 관리자 권한을 줄 것인가. "관리자 권한으로 실행"을 부탁받은 때
    pub raise: bool,
    /// 원래 있던 파일을 지키는 중인가. 번호가 born보다 작은 것이 원래 있던 파일이다.
    pub guard: bool,
    pub born: u32,
    /// 분석 중인지 묻는 말에 어떻게 답할 것인가(face.rs). 0이면 평소대로
    pub face: u32,
    /// 화면의 크기
    pub screen: (u32, u32),
    pub exe: String,
    pub cwd: String,
    /// DLL을 더 찾아볼 폴더. SetDllDirectory가 정한 것은 번호가 0, AddDllDirectory가 더한 것은 돌려준 번호
    pub dll_dirs: Rc<Vec<(u32, String)>>,
    pub cmdline: String,
    pub stdin: Rc<Vec<u8>>,
    pub stdin_at: usize,
    pub cmd_a: u32,
    pub cmd_w: u32,
    pub env_a: u32,
    pub env_w: u32,
    pub env: Rc<Vec<(String, String)>>,
    pub teb: u32,
    pub heap: Heap,
    /// VirtualAlloc이 내준 덩어리: 시작 주소와 크기
    pub blocks: Rc<BTreeMap<u32, u32>>,
    /// 가짜 인터넷이 이어져 있는가
    pub net: bool,
    pub socks: Rc<BTreeMap<u32, super::net::Sock>>,
    /// 물어본 이름과 지어 준 주소
    pub hosts: Rc<BTreeMap<String, u32>>,
    pub next_port: u16,
    pub rng: u64,
    /// 마지막으로 적은 암호 일(무엇을, 어떤 열쇠로)
    pub crypt: Option<Rc<(u32, Vec<u8>)>>,
    /// 잠든 시간(ms)
    pub slept: u64,
    pub out: Rc<Vec<u8>>,
    pub wallpaper: Option<String>,
    pub inputs_used: usize,
    pub events: usize,
    pub last: u32,
    // 스레드
    pub threads: Vec<Thread>,
    pub cur: usize,
    /// 다음 스레드로 넘어갈 명령 번호
    pub turn: u64,
    /// 한 번에 몇 명령씩 도는가. 채점에서 더 잘게 섞어 볼 때만 바꾼다
    pub slice: u64,
    pub resched: bool,
    pub objs: Rc<BTreeMap<u32, Obj>>,
    pub next_obj: u32,
    pub names: Rc<BTreeMap<String, u32>>,
    pub timers: bool,
    pub next_teb: u32,
    pub next_tid: u32,
    /// 다음 스레드 저장소(TLS) 번호
    pub next_slot: u32,
    /// ntdll의 KiUserExceptionDispatcher
    pub dispatch: u32,
    /// ntdll의 ZhThreadStart
    pub starter: u32,
    // 사람과 주고받는 것
    /// 떠 있는 알림창과 그것을 띄운 스레드
    pub dialog: Option<(u32, Dialog)>,
    /// 알림창이 뜬 시각(ms)
    pub asked: u64,
    pub answer: Option<u32>,
    /// 아직 프로그램이 가져가지 않은 마우스와 글쇠
    pub queue: Vec<Input>,
    /// 창 목록이 적힌 자리(user32.c의 board)
    pub desk: u32,
    /// 표준 입출력의 손잡이
    pub std: [u32; 3],
    /// 켠 쪽이 정해 준 창의 모양(STARTUPINFO의 표시와 ShowWindow 값)
    pub start: (u32, u32),
    pub pipes: Rc<BTreeMap<u32, Pipe>>,
    pub named: Rc<BTreeMap<u32, super::pipes::Named>>,
    pub later: Rc<Vec<super::pipes::Later>>,
    /// 지켜보는 폴더(watch.rs). 열쇠는 폴더 손잡이의 연 번호
    pub watches: Rc<BTreeMap<u64, super::watch::Watch>>,
    /// 여러 프로그램이 함께 펼쳐 보는 메모리의 내용. 도는 프로그램이 바뀔 때마다 맞춘다(process.rs).
    pub shared: Rc<BTreeMap<u32, Rc<Vec<u8>>>>,
    pub views: Rc<BTreeMap<u32, View>>,
    /// 마지막으로 읽거나 쓴 크기
    pub last_io: u32,
    /// 닫으면 지우기로 한 파일
    pub doomed: Rc<Vec<String>>,
    /// 창이 앞에 나온 순서대로 적은 프로그램들. 여기 없으면 나중에 켜진 것이 앞이다
    pub front: Vec<usize>,
    /// 마우스를 누른 채로 끌고 있는 프로그램
    pub grabbed: Option<usize>,
}

/// 프로그램마다 따로인 것. 쉬는 프로그램의 것은 여기에 담아 두고, 돌 차례가 되면 Kernel의 같은 이름과 맞바꾼다.
macro_rules! own {
    ($($f:ident: $t:ty,)*) => {
        #[derive(Clone, Debug, Default, PartialEq)]
        pub struct Own { $(pub $f: $t,)* }
        impl Kernel {
            pub fn trade(&mut self, o: &mut Own) {
                $(std::mem::swap(&mut self.$f, &mut o.$f);)*
            }
        }
    };
}
own! {
    long: bool,
    clr: Option<Box<crate::il::Clr>>,
    far: (u32, u32, u32),
    handles: Rc<BTreeMap<u32, Held>>,
    next_handle: u32,
    modules: Rc<Vec<Module>>,
    missing: Rc<Vec<super::known::Lost>>,
    refused: Rc<std::collections::BTreeSet<u32>>,
    probe: super::probe::Probe,
    packed: bool,
    loose: Rc<Vec<u32>>,
    greeted: Rc<Vec<(u32, u32)>>,
    leaving: bool,
    admin: bool,
    exe: String,
    cwd: String,
    cmdline: String,
    cmd_a: u32,
    cmd_w: u32,
    env_a: u32,
    env_w: u32,
    env: Rc<Vec<(String, String)>>,
    heap: Heap,
    blocks: Rc<BTreeMap<u32, u32>>,
    next_teb: u32,
    next_slot: u32,
    dispatch: u32,
    starter: u32,
    queue: Vec<Input>,
    desk: u32,
    std: [u32; 3],
    start: (u32, u32),
    views: Rc<BTreeMap<u32, View>>,
    last_io: u32,
}

/// 가짜 PC는 1ms에 명령 1만 개를 실행하는 느린 컴퓨터다.
pub const PER_MS: u64 = 10_000;
/// 2026-12-25 00:00:00 UTC (한국 시각 오전 9시). 1601년부터 센 100ns 단위.
pub const START: u64 = (1_798_156_800 + 11_644_473_600) * 10_000_000;

impl Kernel {
    pub fn new() -> Self {
        Kernel {
            fs: Rc::default(),
            reg: Rc::new(super::advapi::factory()),
            reg_at: Rc::default(),
            dll_dirs: Rc::default(),
            next_value: 0,
            opens: Rc::default(),
            next_open: 0,
            procs: vec![],
            proc: 0,
            x64: false,
            long: false,
            clr: None,
            far: (0, 0, 0),
            handles: Rc::default(),
            next_handle: 0x40,
            next_file: 1,
            modules: Rc::default(),
            missing: Rc::default(),
            refused: Rc::default(),
            probe: Default::default(),
            packed: false,
            loose: Rc::default(),
            greeted: Rc::default(),
            leaving: false,
            os: (6, 1, 7601),
            admin: false,
            raise: false,
            guard: false,
            born: 0,
            face: 0,
            screen: (1024, 768),
            exe: String::new(),
            cwd: "C:\\Zero-Hour".into(),
            cmdline: String::new(),
            stdin: Rc::default(),
            stdin_at: 0,
            cmd_a: 0,
            cmd_w: 0,
            env_a: 0,
            env_w: 0,
            env: Rc::default(),
            teb: 0,
            heap: Heap::default(),
            blocks: Rc::default(),
            rng: 0x5a65_726f_486f_7572,
            crypt: None,
            net: false,
            socks: Rc::default(),
            hosts: Rc::default(),
            next_port: 49151,
            slept: 0,
            out: Rc::default(),
            wallpaper: None,
            inputs_used: 0,
            events: 0,
            last: 0,
            threads: vec![],
            cur: 0,
            turn: 0,
            slice: super::sched::TURN,
            resched: false,
            objs: Rc::default(),
            next_obj: 0,
            names: Rc::default(),
            timers: false,
            next_teb: 0,
            next_tid: 0,
            next_slot: 0,
            dispatch: 0,
            starter: 0,
            dialog: None,
            asked: 0,
            answer: None,
            queue: vec![],
            desk: 0,
            std: [0x10, 0x14, 0x18],
            start: (0, 0),
            pipes: Rc::default(),
            named: Rc::default(),
            later: Rc::default(),
            watches: Rc::default(),
            shared: Rc::default(),
            views: Rc::default(),
            last_io: 0,
            doomed: Rc::default(),
            front: vec![],
            grabbed: None,
        }
    }
    /// 주소 a가 들어 있는 VirtualAlloc 덩어리
    pub fn block(&self, a: u32) -> Option<(u32, u32)> {
        self.blocks.range(..=a).next_back().map(|(b, n)| (*b, *n)).filter(|(b, n)| a - b < *n)
    }
    pub fn ms(&self, n: u64) -> u64 {
        n / PER_MS + self.slept
    }
    /// 씨앗이 정해진 난수(splitmix64). 되감았다 다시 돌려도 같은 값이 나온다.
    pub fn random(&mut self, n: usize) -> Vec<u8> {
        let mut v = Vec::with_capacity(n + 8);
        while v.len() < n {
            self.rng = self.rng.wrapping_add(0x9e37_79b9_7f4a_7c15);
            let mut z = self.rng;
            z = (z ^ z >> 30).wrapping_mul(0xbf58_476d_1ce4_e5b9);
            z = (z ^ z >> 27).wrapping_mul(0x94d0_49bb_1331_11eb);
            v.extend((z ^ z >> 31).to_le_bytes());
        }
        v.truncate(n);
        v
    }
    pub fn open(&mut self, h: Handle) -> u32 {
        self.next_open += 1;
        Rc::make_mut(&mut self.opens).insert(self.next_open, (0, h));
        self.hold(self.next_open, false)
    }
    /// 이미 열린 것을 가리키는 새 손잡이
    pub fn hold(&mut self, open: u32, pass: bool) -> u32 {
        self.next_handle += 4;
        Rc::make_mut(&mut self.handles).insert(self.next_handle, Held { open, pass });
        self.grab(open);
        self.next_handle
    }
    pub fn grab(&mut self, open: u32) {
        if let Some(o) = Rc::make_mut(&mut self.opens).get_mut(&open) {
            o.0 += 1;
        }
    }
    pub fn hnd(&self, h: u32) -> Option<&Handle> {
        self.opens.get(&self.handles.get(&h)?.open).map(|o| &o.1)
    }
    pub fn hnd_mut(&mut self, h: u32) -> Option<&mut Handle> {
        let o = self.handles.get(&h)?.open;
        Rc::make_mut(&mut self.opens).get_mut(&o).map(|o| &mut o.1)
    }
    /// 어느 프로그램이든 지금 열어 둔 모든 것
    pub fn opened(&self) -> impl Iterator<Item = &Handle> {
        self.opens.values().map(|o| &o.1)
    }
    pub fn close(&mut self, h: u32) -> bool {
        let Some(held) = Rc::make_mut(&mut self.handles).remove(&h) else { return false };
        let t = Rc::make_mut(&mut self.opens);
        let Some(o) = t.get_mut(&held.open) else { return true };
        o.0 -= 1;
        if o.0 == 0 {
            match t.remove(&held.open) {
                // 쓰는 쪽이 사라졌으면 읽는 쪽은 끝을 봐야 한다
                Some((_, Handle::Pipe(id, _))) => self.wake(super::os::PIPE | id as u64, false),
                Some((_, Handle::Named { id, r, w, .. })) => {
                    let n = self.named.get(&id).map_or((r, w), |n| (n.to_client, n.to_server));
                    for p in [n.0, n.1] {
                        self.wake(super::os::PIPE | p as u64, false);
                    }
                }
                Some((_, Handle::Sock(id))) => self.hang_up(id),
                Some((_, Handle::Dir(_))) => {
                    let key = held.open as u64;
                    if self.watches.contains_key(&key) {
                        Rc::make_mut(&mut self.watches).remove(&key);
                    }
                }
                _ => {}
            }
        }
        true
    }
    /// 이미 연 쪽과 새로 여는 쪽이 서로를 허락하는가. 비트는 읽기 1, 쓰기 2, 지우기 4.
    pub fn shared(&self, path: &str, want: u32, allow: u32) -> bool {
        let p = path.to_lowercase();
        // 날짜나 속성만 보려고 여는 것은 서로 막지 않는다.
        let real = |a: u32| a & 0xd001_0007 != 0;
        want == 0 || self.opened().all(|h| match h {
            Handle::File { key, access, share, .. } if *key == p && real(*access) => {
                let has = (access & 0x9000_0001 != 0) as u32 | ((access & 0x5000_0006 != 0) as u32) << 1;
                want & !share == 0 && has & !allow == 0
            }
            _ => true,
        })
    }
    /// 상대 경로, `/`, `.`, `..`를 풀어 전체 경로로 만든다.
    pub fn full(&self, p: &str) -> String {
        let p = p.replace('/', "\\");
        let p = p.strip_prefix("\\\\?\\").unwrap_or(&p).to_string();
        let b = p.as_bytes();
        let p = if b.len() > 1 && b[1] == b':' {
            p
        } else if p.starts_with('\\') {
            format!("C:{p}")
        } else {
            format!("{}\\{p}", self.cwd)
        };
        let mut v: Vec<&str> = vec![];
        for part in p.split('\\') {
            match part {
                "" | "." => {}
                ".." if v.len() > 1 => {
                    v.pop();
                }
                ".." => {}
                x => v.push(x),
            }
        }
        if v.len() == 1 {
            return format!("{}\\", v[0]);
        }
        v.join("\\")
    }
    pub fn file(&self, path: &str) -> Option<&File> {
        self.fs.get(&path.to_lowercase())
    }
    pub fn file_mut(&mut self, path: &str) -> Option<&mut File> {
        Rc::make_mut(&mut self.fs).get_mut(&path.to_lowercase())
    }
    pub fn is_dir(&self, path: &str) -> bool {
        path.ends_with(":\\") || self.file(path).is_some_and(|f| f.attr & DIR != 0)
    }
    /// 없는 파일을 물었을 때의 오류: 폴더부터 없으면 3, 파일만 없으면 2
    pub fn absent(&self, path: &str) -> u32 {
        if self.is_dir(parent(path)) { 2 } else { 3 }
    }
    pub fn create(&mut self, path: &str, data: Vec<u8>, attr: u32, n: u64) {
        self.place(path, Rc::new(data), attr, n);
    }
    pub fn place(&mut self, path: &str, data: Rc<Vec<u8>>, attr: u32, n: u64) {
        let t = START + self.ms(n) * 10_000;
        let id = self.next_file;
        self.next_file += 1;
        let f = File { path: path.into(), data, attr, ctime: t, mtime: t, ver: n, id, own: Rc::default() };
        Rc::make_mut(&mut self.fs).insert(path.to_lowercase(), f);
    }
    pub fn mkdirs(&mut self, path: &str) {
        let mut p = String::new();
        for part in path.split('\\') {
            if !p.is_empty() {
                p.push('\\');
            }
            p += part;
            if p.contains('\\') && self.file(&p).is_none() {
                self.create(&p, vec![], DIR, 0);
            }
        }
    }
}

pub fn parent(p: &str) -> &str {
    match p.rfind('\\') {
        Some(2) => &p[..3],
        Some(i) => &p[..i],
        None => p,
    }
}
pub fn base(p: &str) -> &str {
    &p[p.rfind('\\').map_or(0, |i| i + 1)..]
}

/// 단순한 힙. 크기별 빈 칸 목록을 두고, 없으면 끝에서 떼어 준다.
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Heap {
    pub next: u32,
    pub end: u32,
    pub live: Rc<BTreeMap<u32, u32>>,
    pub free: Rc<BTreeMap<u32, Vec<u32>>>,
}
impl Heap {
    fn class(n: u32) -> u32 {
        let n = n.max(1).div_ceil(16) * 16;
        if n <= 1024 { n } else { n.next_power_of_two() }
    }
    /// 주소와, 새로 연결해야 할 메모리 범위
    pub fn alloc(&mut self, n: u32) -> Option<(u32, Option<(u32, u32)>)> {
        if n > 0x3000_0000 {
            return None;
        }
        let c = Self::class(n);
        let live = Rc::make_mut(&mut self.live);
        if self.free.contains_key(&c) {
            let f = Rc::make_mut(&mut self.free);
            let v = f.get_mut(&c).unwrap();
            let a = v.pop().unwrap();
            if v.is_empty() {
                f.remove(&c);
            }
            live.insert(a, n);
            return Some((a, None));
        }
        let a = self.next;
        self.next = a.checked_add(c)?;
        let mut grow = None;
        if self.next > self.end {
            let more = (self.next - self.end).div_ceil(0x10000) * 0x10000;
            if self.end + more > 0x6000_0000 {
                self.next = a;
                return None;
            }
            grow = Some((self.end, more));
            self.end += more;
        }
        live.insert(a, n);
        Some((a, grow))
    }
    pub fn free(&mut self, a: u32) -> bool {
        let Some(n) = Rc::make_mut(&mut self.live).remove(&a) else { return false };
        Rc::make_mut(&mut self.free).entry(Self::class(n)).or_default().push(a);
        true
    }
    pub fn size(&self, a: u32) -> Option<u32> {
        self.live.get(&a).copied()
    }
}
