//! 가짜 윈도우의 상태. 저장점은 이 구조체를 통째로 `clone` 한다. 큰 것은 Rc라서 값이 싸다.
use super::sched::{Obj, Thread};
use super::{Dialog, Input};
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
    Dir(String),
    Map { key: Option<String>, name: String, size: u32, write: bool, id: u32 },
    /// 다른 손잡이를 복제한 것. 읽는 자리까지 함께 쓴다.
    Same(u32),
    Crypt,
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
    pub handles: Rc<BTreeMap<u32, Handle>>,
    pub next_handle: u32,
    pub next_file: u32,
    pub modules: Rc<Vec<Module>>,
    /// 가져다 쓰려 했지만 아직 만들지 않은 함수. 부르는 순간 멈춘다.
    pub missing: Rc<Vec<String>>,
    /// 압축된 실행 파일(UPX 등)이 스스로 풀리는 중인가. 함수를 DLL마다 하나씩만 가져오는 것을 보고 짐작한다.
    /// 푸는 코드는 원래 프로그램이 쓰던 함수를 하나라도 못 찾으면 말없이 꺼지므로, 이때는 없는 함수도 "부르면 멈추는 자리"로 준다.
    pub packed: bool,
    /// 실행 파일이 관리자 권한을 달라고 적어 두었으면 켠 사람이 "예"를 눌렀다고 본다.
    pub admin: bool,
    /// 원래 있던 파일을 지키는 중인가. 번호가 born보다 작은 것이 원래 있던 파일이다.
    pub guard: bool,
    pub born: u32,
    /// 화면의 크기
    pub screen: (u32, u32),
    pub exe: String,
    pub cwd: String,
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
    pub rng: u64,
    /// 잠든 시간(ms)
    pub slept: u64,
    pub tls: u64,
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
    pub answer: Option<u32>,
    /// 아직 프로그램이 가져가지 않은 마우스와 글쇠
    pub queue: Vec<Input>,
    /// 창 목록이 적힌 자리(user32.c의 board)
    pub desk: u32,
    /// 표준 입출력을 다른 곳으로 돌린 것
    pub std: [u32; 3],
    pub pipes: Rc<BTreeMap<u32, (Vec<u8>, u32)>>,
    pub views: Rc<BTreeMap<u32, View>>,
    /// 마지막으로 읽거나 쓴 크기
    pub last_io: u32,
    /// 닫으면 지우기로 한 파일
    pub doomed: Rc<Vec<String>>,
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
            handles: Rc::default(),
            next_handle: 0x40,
            next_file: 1,
            modules: Rc::default(),
            missing: Rc::default(),
            packed: false,
            admin: false,
            guard: false,
            born: 0,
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
            slept: 0,
            tls: 0,
            out: Rc::default(),
            wallpaper: None,
            inputs_used: 0,
            events: 0,
            last: 0,
            threads: vec![],
            cur: 0,
            turn: u64::MAX,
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
            answer: None,
            queue: vec![],
            desk: 0,
            std: [0x10, 0x14, 0x18],
            pipes: Rc::default(),
            views: Rc::default(),
            last_io: 0,
            doomed: Rc::default(),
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
        self.next_handle += 4;
        Rc::make_mut(&mut self.handles).insert(self.next_handle, h);
        self.next_handle
    }
    /// 이미 연 쪽과 새로 여는 쪽이 서로를 허락하는가. 비트는 읽기 1, 쓰기 2, 지우기 4.
    pub fn shared(&self, path: &str, want: u32, allow: u32) -> bool {
        let p = path.to_lowercase();
        // 날짜나 속성만 보려고 여는 것은 서로 막지 않는다.
        let real = |a: u32| a & 0xd001_0007 != 0;
        want == 0 || self.handles.values().all(|h| match h {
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
        let t = START + self.ms(n) * 10_000;
        let id = self.next_file;
        self.next_file += 1;
        let f = File { path: path.into(), data: Rc::new(data), attr, ctime: t, mtime: t, ver: n, id };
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
