//! 범인 찾기. 파일에 쓰인 바이트에서 시작해 "이 값은 어디서 왔나"를 거꾸로 좇는다.
//!
//! 1. 거꾸로: 구간을 하나씩 다시 실행하며 명령마다 읽고 쓴 곳을 적고, 뒤에서부터 훑는다.
//! 2. 앞으로: 찾은 출처에 표를 붙이고 다시 돌려, 원래 파일과 비밀 값이 처음 섞이는 명령을 찾는다.
//! 값이 곧장 이어지지 않으면 "주소를 고르는 데 쓴 값"까지 넣어 한 번 더 한다(RC4처럼 표를 쓰는 암호).
use crate::cpu::{decode, disasm, Kind, Trace, API_BASE, ESP, LOCS, LOC_FLAGS};
use crate::il::tell;
use crate::script;
use crate::machine::{Machine, Wrote};
use crate::mem::{loc, Loc, FILES};
use crate::win::crypt::Work;
use crate::win::{self, Origin, Out};
use std::collections::{BTreeMap, HashMap as Slow, HashSet as SlowSet};
use std::hash::{BuildHasherDefault, Hasher};

/// 바이트마다 표를 뒤지므로 해시가 전체 시간을 정한다. 열쇠가 모두 숫자라 곱셈 한 번이면 된다
#[derive(Default)]
struct Quick(u64);
impl Hasher for Quick {
    fn finish(&self) -> u64 {
        self.0
    }
    fn write(&mut self, b: &[u8]) {
        b.iter().for_each(|x| self.write_u64(*x as u64));
    }
    fn write_u8(&mut self, x: u8) {
        self.write_u64(x as u64);
    }
    fn write_u32(&mut self, x: u32) {
        self.write_u64(x as u64);
    }
    fn write_usize(&mut self, x: usize) {
        self.write_u64(x as u64);
    }
    fn write_u64(&mut self, x: u64) {
        self.0 = (self.0.rotate_left(5) ^ x).wrapping_mul(0x9e37_79b9_7f4a_7c15).rotate_left(26);
    }
}
type HashMap<K, V> = Slow<K, V, BuildHasherDefault<Quick>>;
type HashSet<K> = SlowSet<K, BuildHasherDefault<Quick>>;

const DEF: u8 = 1;
const REG: u8 = 2;
const ADDR: u8 = 4;

#[derive(Clone, Copy)]
struct Acc {
    loc: u32,
    size: u8,
    bits: u8,
}
struct Ins {
    eip: u32,
    n: u32,
    from: u32,
    kind: Kind,
}
struct ApiRec {
    /// 이 기록 다음에 오는 명령의 자리
    at: usize,
    n: u64,
    id: u32,
    outs: Vec<Out>,
    ret: Origin,
}

#[derive(Clone, Copy)]
struct Turn {
    /// 이 뒤에 오는 명령의 자리
    at: usize,
    from: usize,
    to: usize,
    n: u64,
    /// 뒤의 스레드가 사는 공간
    space: u32,
}

/// 한 구간의 실행 기록
#[derive(Default)]
struct Rec {
    start: u64,
    now: u64,
    ins: Vec<Ins>,
    acc: Vec<Acc>,
    apis: Vec<ApiRec>,
    /// 스레드가 바뀐 자리
    turns: Vec<Turn>,
    /// 구간이 시작할 때 돌던 프로그램의 공간. 명령이 적은 주소는 모두 그때 돌던 프로그램의 것이다.
    space: u32,
}
impl Rec {
    fn clear(&mut self, start: u64) {
        self.start = start;
        self.now = start.wrapping_sub(1); // 첫 명령 앞에서 바뀐 스레드가 그 명령보다 먼저인 것으로 보이게
        self.ins.clear();
        self.acc.clear();
        self.apis.clear();
        self.turns.clear();
    }
    fn accs(&self, i: usize) -> &[Acc] {
        let e = self.ins.get(i + 1).map_or(self.acc.len(), |x| x.from as usize);
        &self.acc[self.ins[i].from as usize..e]
    }
}
impl Trace for Rec {
    const ON: bool = true;
    fn tick(&mut self, n: u64) {
        self.now = n;
    }
    fn begin(&mut self, space: u32) {
        self.space = space;
    }
    fn switch(&mut self, from: usize, to: usize, space: u32) {
        self.turns.push(Turn { at: self.ins.len(), from, to, n: self.now, space });
    }
    fn insn(&mut self, eip: u32, kind: Kind) {
        self.ins.push(Ins { eip, n: (self.now - self.start) as u32, from: self.acc.len() as u32, kind });
    }
    fn reg(&mut self, def: bool, loc: u32, size: u32) {
        self.acc.push(Acc { loc, size: size as u8, bits: REG | def as u8 });
    }
    fn mem(&mut self, def: bool, addr: u32, size: u32) {
        self.acc.push(Acc { loc: addr, size: size as u8, bits: def as u8 });
    }
    fn addr(&mut self, loc: u32, size: u32) {
        self.acc.push(Acc { loc, size: size as u8, bits: REG | ADDR });
    }
    fn place(&mut self, addr: u32, size: u32) {
        self.acc.push(Acc { loc: addr, size: size as u8, bits: ADDR });
    }
    fn api(&mut self, id: u32, outs: Vec<Out>, ret: Origin) {
        self.apis.push(ApiRec { at: self.ins.len(), n: self.now, id, outs, ret });
    }
}

/// 지금 뒤를 밟고 있는 바이트들
struct Live {
    mem: HashMap<u64, Box<[u64; 64]>>,
    /// 지금 되짚는 명령이 속한 공간
    space: u32,
    count: usize,
    reg: [bool; LOCS],
    /// 쉬고 있는 스레드의 레지스터 가운데 좇는 것
    bank: HashMap<usize, [bool; LOCS]>,
    regs: usize,
}
impl Live {
    /// 레지스터는 스레드마다 따로다. from의 것을 치워 두고 to의 것을 꺼낸다.
    fn swap(&mut self, from: usize, to: usize) {
        let new = self.bank.remove(&to).unwrap_or([false; LOCS]);
        let old = std::mem::replace(&mut self.reg, new);
        if old.contains(&true) {
            self.bank.insert(from, old);
        }
    }
    fn has(&self, a: &Acc, i: u32) -> bool {
        let l = a.loc.wrapping_add(i);
        if a.bits & REG != 0 {
            self.reg[l as usize]
        } else {
            self.has_mem(loc(self.space, l))
        }
    }
    fn has_mem(&self, l: Loc) -> bool {
        self.mem.get(&(l >> 12)).is_some_and(|p| p[(l as usize & 4095) / 64] >> (l & 63) & 1 == 1)
    }
    /// 이 접근에 좇는 바이트가 하나라도 있는가
    fn any(&self, a: &Acc) -> bool {
        let (at, n) = (a.loc as usize, a.size as usize);
        if a.bits & REG != 0 {
            return self.regs > 0 && self.reg[at..at + n].contains(&true);
        }
        if at & 4095 > 4096 - n {
            return (0..n as u32).any(|k| self.has(a, k));
        }
        self.mem.get(&(loc(self.space, a.loc) >> 12)).is_some_and(|p| (at & 4095..(at & 4095) + n).any(|l| p[l / 64] >> (l & 63) & 1 == 1))
    }
    fn set_mem(&mut self, l: Loc, on: bool) -> bool {
        if !on && !self.mem.contains_key(&(l >> 12)) {
            return false;
        }
        let p = self.mem.entry(l >> 12).or_insert_with(|| Box::new([0; 64]));
        let w = &mut p[(l as usize & 4095) / 64];
        let had = *w >> (l & 63) & 1 == 1;
        if had != on {
            *w ^= 1 << (l & 63);
            if on {
                self.count += 1;
            } else {
                self.count -= 1;
            }
        }
        had
    }
    fn set(&mut self, a: &Acc, i: u32, on: bool) {
        let l = a.loc.wrapping_add(i);
        if a.bits & REG != 0 {
            if l / 8 == ESP as u32 {
                return; // 스택 자리는 값의 출처가 아니다
            }
            if self.reg[l as usize] != on {
                self.reg[l as usize] = on;
                if on {
                    self.regs += 1;
                } else {
                    self.regs -= 1;
                }
            }
        } else {
            self.set_mem(loc(self.space, l), on);
        }
    }
    fn watching(&self, page: u64) -> bool {
        self.mem.get(&page).is_some_and(|b| b.iter().any(|w| *w != 0))
    }
}

/// 어느 바이트에 쓰였는지만 적는다. 쪽은 바뀌었어도 정작 좇는 바이트는 그대로인 구간이 많다.
/// 한 번 적은 것은 가짜 PC가 간직하므로, 파일을 여럿 조사해도 같은 구간을 다시 돌리지 않는다.
struct Writes {
    pages: Wrote,
    index: HashMap<u64, u32>,
    /// 최근에 쓴 쪽. 쓸 때마다 표를 뒤지지 않게 한다.
    recent: [(u64, u32); 256],
    space: u32,
}
impl Writes {
    fn new() -> Self {
        Writes { pages: vec![], index: HashMap::default(), recent: [(u64::MAX, 0); 256], space: 0 }
    }
    fn page(&mut self, p: u64) -> &mut [u64; 64] {
        let r = &mut self.recent[p as usize & 255];
        if r.0 != p {
            let new = self.pages.len() as u32;
            *r = (p, *self.index.entry(p).or_insert(new));
            if r.1 == new {
                self.pages.push((p, Box::new([0; 64])));
            }
        }
        &mut self.pages[self.recent[p as usize & 255].1 as usize].1
    }
    fn write(&mut self, space: u32, a: u32, n: u32) {
        for i in 0..n {
            let l = loc(space, a.wrapping_add(i));
            self.page(l >> 12)[(l as usize & 4095) / 64] |= 1 << (l & 63);
        }
    }
}
impl Trace for Writes {
    const ON: bool = true;
    fn begin(&mut self, space: u32) {
        self.space = space;
    }
    fn switch(&mut self, _: usize, _: usize, space: u32) {
        self.space = space;
    }
    fn insn(&mut self, _: u32, _: Kind) {}
    fn reg(&mut self, _: bool, _: u32, _: u32) {}
    fn mem(&mut self, def: bool, addr: u32, size: u32) {
        if def {
            self.write(self.space, addr, size);
        }
    }
    fn api(&mut self, _: u32, outs: Vec<Out>, _: Origin) {
        outs.iter().for_each(|o| self.write((o.addr >> 32) as u32, o.addr as u32, o.len));
    }
}
/// 구간 e에서 좇는 바이트에 무언가 쓰였는가
fn hit(m: &mut Machine, e: usize, live: &Live) -> bool {
    if m.epoch_pages(e).is_some_and(|mut p| !p.any(|p| live.watching(p))) {
        return false;
    }
    if m.wrote(e).is_none() {
        let mut w = Writes::new();
        m.retrace(e, m.epoch_end(e), &mut w);
        m.keep(e, w.pages);
    }
    m.wrote(e).unwrap().iter().any(|(p, b)| live.mem.get(p).is_some_and(|l| l.iter().zip(b.iter()).any(|(x, y)| x & y != 0)))
}

/// 값이 태어난 곳 하나
#[derive(Clone, Debug)]
pub struct Source {
    /// 태어난 시각. 프로그램에 박힌 값이면 그 프로그램이 켜진 시각.
    pub n: u64,
    pub origin: Origin,
    /// 값을 만든 윈도우 함수 이름. 박힌 값이면 빈칸.
    pub api: String,
    /// 기댄 바이트의 자리. EAX로 받은 값은 비어 있다.
    pub addrs: Vec<Loc>,
    pub baked: bool,
}

#[derive(Clone, Copy, PartialEq, Debug)]
pub enum Verdict {
    /// 원래 내용과 비밀 값을 섞었다
    Locked,
    /// 원래 내용과 프로그램에 박힌 값을 섞었다
    Scrambled,
    /// 원래 내용을 비밀 없이 바꿨다
    Changed,
    Copied,
    New,
}

#[derive(Clone, Debug)]
pub struct Mix {
    pub n: u64,
    /// 섞은 프로그램
    pub proc: u32,
    pub eip: u32,
    pub func: u32,
    pub text: String,
    /// .NET이면 C#에서, 스크립트면 자바스크립트에서 부르던 함수 이름
    pub name: Option<String>,
    /// 자바스크립트라 eip와 around의 번호가 주소가 아니라 줄 번호인가
    pub lines: bool,
    /// 섞은 명령의 앞뒤. (주소, 글자)
    pub around: Vec<(u32, String)>,
    /// 이 명령이 섞은 횟수
    pub count: u64,
}

#[derive(Clone, Debug)]
pub struct Report {
    pub verdict: Verdict,
    pub sources: Vec<Source>,
    pub mix: Option<Mix>,
    /// 쓴 바이트 가운데 원래 내용과 비밀이 함께 든 것의 비율
    pub mixed: f64,
    /// 표를 거친 간접 추적까지 해야 찾았는가
    pub indirect: bool,
    /// 다시 실행한 구간과 건너뛴 구간의 수
    pub walked: usize,
    pub skipped: usize,
    /// 윈도우의 암호 함수를 거쳤다면 그 이야기
    pub cipher: Option<Cipher>,
    /// 다른 값이 고른 칸으로만 읽힌 표(16진수 글자표 따위). 열쇠가 아니다.
    tables: HashSet<Loc>,
}
/// 윈도우 암호 함수로 잠그거나 푼 일. 섞는 계산은 윈도우 안에서 일어나므로, 부른 자리와 열쇠의 내력을 따로 밝힌다.
#[derive(Clone, Debug)]
pub struct Cipher {
    pub n: u64,
    /// 예: AES-256 CBC
    pub name: String,
    pub open: bool,
    pub rsa: bool,
    /// 프로그램이 부른 윈도우 함수
    pub api: String,
    pub key: Vec<u8>,
    /// 열쇠가 태어난 곳
    pub from: Vec<Source>,
}
/// 되짚던 바이트가 암호 함수를 지나간 흔적(win/crypt.rs의 tell)
#[derive(Clone, Copy)]
struct Pass {
    n: u64,
    key: Loc,
    key_len: u32,
    bytes: usize,
}
/// 박힌 값에서 표를 빼고, 남는 것이 없으면 그 출처를 지운다.
fn without(sources: &mut Vec<Source>, tables: &HashSet<Loc>) {
    sources.iter_mut().filter(|s| s.baked).for_each(|s| s.addrs.retain(|a| !tables.contains(a)));
    sources.retain(|s| !s.baked || !s.addrs.is_empty());
}

struct Back {
    sources: Vec<Source>,
    /// 결과에 실제로 기여한 명령의 주소
    touched: HashSet<Loc>,
    /// 기록하며 다시 실행한 구간
    epochs: HashSet<usize>,
    skipped: usize,
    passes: Vec<Pass>,
    /// 여러 칸을 한꺼번에 읽은 자리와 칸의 크기(결과에 기여한 것만)
    broad: HashSet<(Loc, u8)>,
}

const FILE: u8 = 1;
const SECRET: u8 = 2;
const BAKED: u8 = 4;

/// n번째 명령(파일 쓰기나 보내기)이 내보내려던 buf..buf+len의 내력을 조사한다.
/// 끝나면 가짜 PC는 조사하기 전의 시점으로 돌아와 있다.
pub fn investigate(m: &mut Machine, n: u64, buf: Loc, len: u32) -> Report {
    let back = m.n;
    m.settle();
    m.seek(n);
    let (mut r, passes) = attempt(m, n, buf, len, false);
    if !passes.is_empty() {
        r = ciphered(m, n, buf, len.min(4096));
    } else if !matches!(r.verdict, Verdict::Locked | Verdict::Copied) {
        let w = attempt(m, n, buf, len, true).0;
        let better = match (w.verdict, r.verdict) {
            (Verdict::Locked, _) => true,
            // 표를 거친 경우에도 원래 내용에서 왔다는 사실은 알려야 한다.
            (Verdict::Changed, Verdict::New) => true,
            _ => false,
        };
        if better {
            r = Report { indirect: true, ..w };
        } else if r.verdict == Verdict::Scrambled {
            // 열쇠가 글자표를 거쳐 왔다면 곧장 이어진 것은 표뿐이다. 넓게 본 쪽에서 표를 고른 값을 가져온다.
            let mut own = r.sources.clone();
            without(&mut own, &w.tables);
            if !own.iter().any(|s| s.baked) {
                own.extend(w.sources.into_iter().filter(|s| s.baked));
            }
            if own.iter().any(|s| s.baked) {
                r.sources = own;
            }
        }
    }
    credit(m, &mut r.sources);
    if let Some(c) = &mut r.cipher {
        credit(m, &mut c.from);
    }
    m.seek(back);
    r
}

/// 윈도우 암호 함수를 거친 내용. 명령 하나하나가 아니라 "무엇을 어떤 열쇠로"를 본다.
fn ciphered(m: &mut Machine, n: u64, buf: Loc, len: u32) -> Report {
    let mut b = backward(m, n, buf, len, true);
    // 같은 열쇠로 한 일을 묶고, 내용을 가장 많이 거쳐 간 묶음을 고른다. 겹쳐 잠갔다면 마지막 것이다.
    let mut sets: Vec<(Work, Vec<u8>, Vec<Pass>)> = vec![];
    for p in &b.passes {
        m.seek(p.n);
        let kind = m.cpu.arg(&m.mem, 0).unwrap_or(0);
        let key = m.mem.read_bytes(p.key as u32, p.key_len).unwrap_or_default();
        let w = Work::new(kind, p.key_len);
        match sets.iter_mut().find(|s| s.0 == w && s.1 == key) {
            Some(s) => s.2.push(*p),
            None => sets.push((w, key, vec![*p])),
        }
    }
    let sum = |v: &[Pass]| v.iter().map(|p| p.bytes).sum::<usize>();
    let (work, key, v) = sets.into_iter().max_by_key(|s| (sum(&s.2), s.2.iter().map(|p| p.n).max())).unwrap();
    let first = *v.iter().min_by_key(|p| p.n).unwrap();
    // 열쇠의 내력. 글자표를 거쳐 온 열쇠라면 표는 뺀다.
    let k = backward(m, first.n, first.key, first.key_len, true);
    let mut from = k.sources.clone();
    if from.iter().any(|s| s.baked) {
        let t = forward(m, first.n, first.key, first.key_len, &k, true).tables;
        without(&mut from, &t);
    }
    // 넓게 되짚으면 메모리 덩어리의 주소까지 딸려 온다. 내용의 출처가 아니다.
    let heap = |s: &Source| s.origin != Origin::Other || s.baked || !s.api.starts_with("Heap");
    from.retain(heap);
    b.sources.retain(heap);
    // 열쇠를 읽어 온 파일은 "원래 내용"이 아니다.
    let file = b.sources.iter().any(|s| matches!(s.origin, Origin::File { .. }) && !from.iter().any(|k| k.n == s.n));
    let secret = from.iter().any(|s| matches!(s.origin, Origin::Random | Origin::Clock | Origin::Net(_)));
    let baked = from.iter().any(|s| s.baked);
    b.sources.retain(|s| !s.baked);
    b.sources.extend(from.iter().filter(|s| s.baked).cloned());
    let (api, at) = outer(m, first.n).unwrap_or_default();
    Report {
        verdict: match () {
            _ if !file => Verdict::New,
            _ if work.open => Verdict::Changed,
            // 공개 열쇠로 잠근 것은 짝이 되는 개인 열쇠 없이는 못 푼다. 열쇠가 어디서 왔든 같다.
            _ if work.rsa() || secret => Verdict::Locked,
            _ if baked => Verdict::Scrambled,
            _ => Verdict::Changed,
        },
        sources: b.sources,
        mix: (at != 0).then(|| describe(m, at, first.n, v.len() as u64)),
        mixed: sum(&v) as f64 / len.max(1) as f64,
        indirect: false,
        walked: b.epochs.len(),
        skipped: b.skipped,
        cipher: Some(Cipher { n: first.n, name: work.name(), open: work.open, rsa: work.rsa(), api, key, from }),
        tables: HashSet::default(),
    }
}

/// 가짜 윈도우의 DLL이 속에서 부른 일(ZhRandom 따위)은 프로그램이 부른 윈도우 함수의 이름으로 바꿔 부른다.
fn credit(m: &mut Machine, v: &mut [Source]) {
    // 스크립트가 아는 이름은 윈도우 함수가 아니라 저가 부른 기능이다(ADODB.Stream.Read 따위)
    for s in v.iter_mut().filter(|s| !s.api.is_empty() && !s.baked) {
        m.seek(s.n);
        if let Some(name) = script::doing(&m.mem, &m.k) {
            s.api = name;
        }
    }
    for s in v.iter_mut().filter(|s| s.api.starts_with("Zh")) {
        if let Some((name, _)) = outer(m, s.n) {
            s.api = name;
        }
    }
}
/// n번째 시점에 윈도우 안에 있을 때, 프로그램이 부른 윈도우 함수의 이름과 부른 명령의 자리를 스택에서 찾는다.
fn outer(m: &mut Machine, n: u64) -> Option<(String, Loc)> {
    m.seek(n);
    if let Some(name) = script::doing(&m.mem, &m.k) {
        return Some((name, loc(m.k.proc as u32, m.cpu.eip)));
    }
    if let Some(clr) = &m.k.clr {
        // .NET은 부른 메서드의 틀이 메모리에 줄지어 있다. 윈도우 함수는 클래스 라이브러리가 대신 부르기도 한다
        let f = tell::frames(&m.cpu, &m.mem, &m.k);
        let own = f.iter().find(|s| tell::own(&clr.w, s.m)).or(f.last())?;
        let api = f.iter().find_map(|s| tell::api(&clr.w, s.m))?;
        return Some((api, loc(m.k.proc as u32, own.at)));
    }
    let mods = m.k.modules.clone();
    let system = |d: &win::Module| d.path.starts_with("C:\\Windows\\") && crate::pe::builtin(&d.name, m.k.long).is_some();
    let home = |a: u32| mods.iter().find(|d| a.wrapping_sub(d.base) < d.size);
    let four = |a: u32| m.mem.read(a, 4).ok();
    // 돌아갈 주소 바로 앞에는 부르는 명령이 있다. 그 명령의 길이와, 알 수 있으면 부른 곳
    let call = |v: u32| -> Option<(u32, Option<u32>)> {
        let b = m.mem.read_bytes(v.wrapping_sub(6), 6).ok()?;
        let mem = |a: u32| four(a);
        if b[1] == 0xe8 {
            let to = v.wrapping_add(four(v - 4)?);
            let thunk = m.mem.read(to, 2) == Ok(0x25ff);
            return thunk.then(|| (5, four(to + 2).and_then(mem)));
        }
        match (b[0], b[1]) {
            (0xff, 0x15) => return Some((6, four(v - 4).and_then(mem))),
            (0xff, 0x90..=0x97) => return Some((6, None)),
            _ => {}
        }
        match (b[3], b[4], b[5]) {
            (_, 0xff, 0xd0..=0xd7) => Some((2, None)),
            (0xff, 0x50..=0x57, _) => Some((3, None)),
            _ => None,
        }
    };
    let name = |a: u32| {
        let d = home(a).filter(|d| system(d))?;
        // 그 자리를 품은 함수: 시작이 a보다 앞선 것 가운데 가장 가까운 것
        let (o, _) = d.ords.iter().filter(|x| *x.1 <= a).max_by_key(|x| x.1)?;
        d.exports.iter().find(|x| x.1 == o).map(|x| x.0.clone())
    };
    let esp = m.cpu.r32(ESP);
    let mut last = None;
    if m.k.long {
        let mut r: [u32; 16] = std::array::from_fn(|i| m.cpu.r32(i));
        let mut v = four(esp)?;
        r[ESP] = esp.wrapping_add(8);
        for _ in 0..200 {
            let d = home(v)?;
            if !system(d) {
                // 부르는 명령의 길이와 부른 곳. 64비트에서는 주소 칸을 다음 명령에서 잰 거리로 적는다.
                let b = m.mem.read_bytes(v.wrapping_sub(6), 6).ok()?;
                let cell = |at: u32| four(at.wrapping_add(four(at.wrapping_sub(4))?)).filter(|a| home(*a).is_some_and(|d| system(d)));
                let (size, to) = match (b[0], b[1], b[3], b[4], b[5]) {
                    (0xff, 0x15, ..) => (6, cell(v)),
                    (_, 0xe8, ..) => {
                        let to = v.wrapping_add(four(v.wrapping_sub(4))?);
                        (5, (m.mem.read(to, 2) == Ok(0x25ff)).then(|| cell(to.wrapping_add(6))).flatten())
                    }
                    (_, _, 0x41, 0xff, 0xd0..=0xd7) => (3, None),
                    (_, _, _, 0xff, 0xd0..=0xd7) => (2, None),
                    (_, _, 0xff, 0x50..=0x57, _) => (3, None),
                    _ => (6, None),
                };
                return Some((to.or(last).and_then(name)?, loc(m.k.proc as u32, v - size)));
            }
            last = Some(v);
            v = crate::unwind::up(&m.mem, d.base, v, &mut r)?;
        }
        return None;
    }
    for i in 0..4096 {
        let v = four(esp + 4 * i)?;
        let Some(d) = home(v) else { continue };
        if system(d) {
            if m.mem.read_bytes(v.wrapping_sub(6), 6).is_ok_and(|b| b[1] == 0xe8 || b[..2] == [0xff, 0x15] || b[4] == 0xff && b[5] >= 0xd0) {
                last = Some(v);
            }
            continue;
        }
        let Some((size, to)) = call(v) else { continue };
        let Some(s) = to.or(last).and_then(name) else { continue };
        if !s.starts_with("Zh") && !s.starts_with("Zc") {
            return Some((s, loc(m.k.proc as u32, v - size)));
        }
    }
    None
}

fn attempt(m: &mut Machine, n: u64, buf: Loc, len: u32, wide: bool) -> (Report, Vec<Pass>) {
    let len = len.min(4096);
    let b = backward(m, n, buf, len, wide);
    let has = |f: fn(&Origin) -> bool| b.sources.iter().any(|s| !s.baked && f(&s.origin));
    let file = b.passes.is_empty() && has(|o| matches!(o, Origin::File { .. }));
    let secret = has(|o| matches!(o, Origin::Random | Origin::Clock | Origin::Net(_)));
    let baked = b.sources.iter().any(|s| s.baked);
    let mut rep = Report {
        verdict: if file { Verdict::Changed } else { Verdict::New },
        sources: b.sources.clone(),
        mix: None,
        mixed: 0.0,
        indirect: false,
        walked: b.epochs.len(),
        skipped: b.skipped,
        cipher: None,
        tables: HashSet::default(),
    };
    if !file {
        return (rep, b.passes);
    }
    let f = forward(m, n, buf, len, &b, wide);
    rep.mixed = f.mixed;
    without(&mut rep.sources, &f.tables);
    rep.tables = f.tables;
    // 파일의 앞부분만 잠그고 나머지는 그대로 두는 것도 있다. 넓게 본 쪽은 어림이라 절반을 넘어야 믿는다
    if secret && (f.mixed > 0.5 || !wide && f.mixed * len as f64 >= 256.0) {
        rep.verdict = Verdict::Locked;
        rep.mix = f.mix;
    } else if f.copied {
        rep.verdict = Verdict::Copied;
    } else if baked && (f.baked > 0.5 || f.baked * len as f64 >= 256.0) && f.mix_baked.is_some() && !wide {
        rep.verdict = Verdict::Scrambled;
        rep.mixed = f.baked;
        rep.mix = f.mix_baked;
    }
    (rep, b.passes)
}

/// 포장된 프로그램이 풀린 시각과 그 프로그램이 차지한 자리(공간, 시작, 크기).
/// 풀리기 전에 돈 것은 포장을 푸는 코드뿐이라, 그 순간 메모리에 있던 것은 모두 파일에 눌러 담아 두었던 "박힌 값"이다.
/// 압축을 푸는 계산까지 되짚으면 출처가 흐려지기만 한다. 다만 그 전에 바깥에서 무언가를 얻었다면(난수, 파일, 서버) 누명이 될 수 있어 믿지 않는다.
fn gates(m: &Machine, n: u64) -> Vec<(u64, u32, u32, u32)> {
    let mut v: Vec<(u64, u32, u32, u32)> = vec![];
    let mut tainted = HashSet::default();
    // C 라이브러리는 켜질 때마다 스스로 시계를 본다. 그것은 프로그램이 얻은 값이 아니다.
    let own = |e: &win::Event| m.k.procs.get(e.proc as usize).is_some_and(|p| e.from.wrapping_sub(p.image.0) < p.image.1);
    for e in m.events.iter().take_while(|e| e.n < n) {
        match e.kind {
            "난수" | "읽기" | "받음" => {
                tainted.insert(e.proc);
            }
            "시계" if own(e) => {
                tainted.insert(e.proc);
            }
            "풀림" if !e.path.is_empty() && !tainted.contains(&e.proc) => {
                let img = m.k.file(&e.path).and_then(|f| crate::pe::Image::parse(&f.data).ok().map(|i| i.size)).unwrap_or(0);
                if !v.iter().any(|g| g.1 == e.proc && e.off.wrapping_sub(g.2) < g.3) {
                    v.push((e.n, e.proc, e.from, img));
                }
            }
            _ => {}
        }
    }
    v
}

fn backward(m: &mut Machine, n: u64, buf: Loc, len: u32, wide: bool) -> Back {
    let mut live = Live { mem: HashMap::default(), space: 0, count: 0, reg: [false; LOCS], bank: HashMap::default(), regs: 0 };
    for i in 0..len {
        live.set_mem(buf + i as u64, true);
    }
    let mut found: BTreeMap<(u64, u8), Source> = BTreeMap::new();
    let mut out = Back { sources: vec![], touched: HashSet::default(), epochs: HashSet::default(), skipped: 0, passes: vec![], broad: HashSet::default() };
    let crypt = win::find_api("kernel32.dll", "ZhCrypt").unwrap();
    let mut rec = Rec::default();
    let mut procs = vec![]; // 그때까지 켜진 프로그램마다 켜진 시각과 실행 파일의 자리
    let first = m.epochs_until(n);
    let mut gate = gates(m, n);
    let mut poured = vec![];
    for e in (0..=first).rev() {
        while gate.last().is_some_and(|g| e < first && g.0 >= m.epoch_end(e)) {
            pour(gate.pop().unwrap(), &mut live, &mut poured);
        }
        if live.count + live.regs == 0 {
            break;
        }
        // 뒤를 밟는 쪽이 하나도 안 바뀐 구간은 다시 볼 필요가 없다.
        if e < first && live.regs == 0 {
            if !hit(m, e, &live) {
                out.skipped += 1;
                continue;
            }
        }
        out.epochs.insert(e);
        rec.clear(m.epoch_start(e));
        m.retrace(e, if e == first { n } else { m.epoch_end(e) }, &mut rec);
        if e == first {
            procs = m.k.procs.iter().map(|p| (p.born, p.image, p.path.to_lowercase().ends_with("script.exe"))).collect();
        }
        let (mut api, mut turn) = (rec.apis.len(), rec.turns.len());
        live.space = rec.turns.last().map_or(rec.space, |t| t.space);
        for i in (0..=rec.ins.len()).rev() {
            while i > 0 && gate.last().is_some_and(|g| g.0 > rec.start + rec.ins[i - 1].n as u64) {
                pour(gate.pop().unwrap(), &mut live, &mut poured);
            }
            // 같은 자리에 둘 다 있으면 시각이 늦은 것부터 되짚는다.
            while turn > 0 && rec.turns[turn - 1].at == i || api > 0 && rec.apis[api - 1].at == i {
                let t_last = turn > 0 && rec.turns[turn - 1].at == i && (api == 0 || rec.apis[api - 1].at != i || rec.turns[turn - 1].n >= rec.apis[api - 1].n);
                if t_last {
                    turn -= 1;
                    live.swap(rec.turns[turn].to, rec.turns[turn].from);
                    live.space = if turn > 0 { rec.turns[turn - 1].space } else { rec.space };
                    continue;
                }
                api -= 1;
                let r = &rec.apis[api];
                if r.id == crypt && !r.outs.is_empty() {
                    let (d, k) = (&r.outs[0], &r.outs[1]);
                    let bytes = (0..d.len as u64).filter(|i| live.has_mem(d.addr + i)).count();
                    if bytes > 0 {
                        out.passes.push(Pass { n: r.n, key: k.addr, key_len: k.len, bytes });
                    }
                }
                back_api(r, &mut live, &mut found);
            }
            if i > 0 {
                back_ins(&rec, i - 1, &mut live, &mut out, wide);
            }
        }
    }
    // 끝까지 남은 것은 처음부터 있던 값이다. 실행 파일 안에 있으면 "박힌 값".
    // 프로그램이 여럿이면 어느 프로그램에 박힌 값인지도 나눈다.
    let mut left: BTreeMap<u32, Vec<Loc>> = BTreeMap::new();
    for (p, b) in live.mem.iter().filter(|p| p.0 >> 20 < FILES as u64) {
        let space = (p >> 20) as u32;
        let Some(&(_, (base, size), script)) = procs.get(space as usize) else { continue };
        // 스크립트 실행기에 든 값은 스크립트를 쓴 사람의 것이 아니다
        if script {
            continue;
        }
        for i in (0..4096u64).filter(|i| b[*i as usize / 64] >> (i & 63) & 1 == 1) {
            let a = p << 12 | i;
            if (a as u32).wrapping_sub(base) < size {
                left.entry(space).or_default().push(a);
            }
        }
    }
    out.sources = found.into_values().collect();
    let here = m.n;
    written(m, &mut out.sources);
    if m.n != here {
        m.seek(here);
    }
    out.sources.extend(poured);
    for (space, mut addrs) in left {
        addrs.sort_unstable();
        let mut dull = HashSet::default();
        // .NET에서는 글자를 하나씩 옮긴 줄들이 그렇게 보일 뿐이고, 한꺼번에 계산하는 명령은 없다
        if !out.broad.is_empty() && m.k.clr.is_none() && (space as usize) < m.k.procs.len() {
            let here = m.k.proc;
            m.k.visit(&mut m.mem, space as usize);
            for &(a, n) in out.broad.iter().filter(|a| (a.0 >> 32) as u32 == space && addrs.binary_search(&a.0).is_ok()) {
                // 읽은 칸이 열여섯 바이트 가운데 몇 번째인지는 모른다
                if (0..16 / n as u32).any(|k| m.mem.read_bytes(a as u32 - k * n as u32, 16).is_ok_and(|b| plain(&b))) {
                    dull.extend(a..a + n as u64);
                }
            }
            m.k.visit(&mut m.mem, here);
        }
        addrs.retain(|a| !dull.contains(a));
        if addrs.is_empty() {
            continue;
        }
        out.sources.push(Source { n: procs[space as usize].0, origin: Origin::Other, api: String::new(), addrs, baked: true });
    }
    out
}

/// 실행기가 스크립트 파일을 읽은 것은 "원래 내용"을 읽은 것이 아니다. 거기서 온 것은 프로그램에 박힌 값으로 치고, 글자와 배열로 적어 둔 것만 남긴다.
/// 스크립트가 나중에 저를 다시 읽은 것은 보통 파일을 읽은 것과 같다.
fn written(m: &mut Machine, v: &mut Vec<Source>) {
    for s in v.iter_mut() {
        let Origin::File { path, .. } = &s.origin else { continue };
        if !path.to_lowercase().ends_with(".js") {
            continue;
        }
        let Some(e) = m.events.iter().find(|e| e.kind == "읽기" && e.path == *path && e.n == s.n).cloned() else { continue };
        m.seek(s.n);
        if !script::is_host(&m.k) || script::running(&m.mem, &m.k) {
            continue;
        }
        m.seek(s.n + 1);
        let keep = script::literals(&m.mem.read_bytes(e.buf, e.len).unwrap_or_default());
        s.addrs.retain(|a| keep.get((*a as u32).wrapping_sub(e.buf) as usize) == Some(&true));
        (s.baked, s.origin, s.api) = (true, Origin::Other, SCRIPT.into());
    }
    v.retain(|s| s.api != SCRIPT || !s.addrs.is_empty());
}
/// 스크립트에 적힌 값이라는 표시. 켜질 때부터 있던 것이 아니라 파일을 읽은 때에 생긴다.
const SCRIPT: &str = "script";

/// 풀린 순간에 이르렀다. 그 프로그램 안에 있던 것은 더 좇지 않고 박힌 값으로 친다.
fn pour((n, space, base, size): (u64, u32, u32, u32), live: &mut Live, out: &mut Vec<Source>) {
    let mut addrs = vec![];
    for (p, b) in live.mem.iter().filter(|p| (p.0 >> 20) as u32 == space) {
        addrs.extend((0..4096u64).filter(|i| b[*i as usize / 64] >> (i & 63) & 1 == 1).map(|i| p << 12 | i).filter(|a| (*a as u32).wrapping_sub(base) < size));
    }
    addrs.sort_unstable();
    addrs.iter().for_each(|a| { live.set_mem(*a, false); });
    if !addrs.is_empty() {
        out.push(Source { n, origin: Origin::Other, api: String::new(), addrs, baked: true });
    }
}

/// 한꺼번에 여러 칸을 계산하는 명령에 딸린 상수인가. 32가 열여섯 번 놓였거나 0, 1, 2…처럼 고르게 늘어난다.
/// 보통 명령이라면 명령 속에 적힐 숫자("32를 뺀다")라서 열쇠가 아니다. 열쇠로 치면 대문자로 바꾸는 프로그램에 누명을 씌운다.
fn plain(b: &[u8]) -> bool {
    let step = |n: usize| {
        let v: Vec<u64> = b.chunks(n).map(|c| c.iter().rev().fold(0, |a, x| a << 8 | *x as u64)).collect();
        let mask = u64::MAX >> (64 - 8 * n);
        let d = v[1].wrapping_sub(v[0]) & mask;
        (n < 8 || d == 0) && v.windows(2).all(|w| w[1].wrapping_sub(w[0]) & mask == d)
    };
    [1, 2, 4, 8].into_iter().any(step)
}

/// 한 명령이 여러 칸을 나란히 읽었다면 그 칸을 적는다. 그런 명령은 칸마다 한 줄씩, 같은 시각으로 기록되어 있다.
fn broad(rec: &Rec, i: usize, space: u32, out: &mut HashSet<(Loc, u8)>) {
    let reads = |k: usize| rec.accs(k).iter().filter(|x| x.bits & (DEF | REG) == 0).map(|x| (x.loc, x.size));
    let mate = |k: usize| rec.ins.get(k).is_some_and(|x| (x.n, x.eip) == (rec.ins[i].n, rec.ins[i].eip));
    for (a, n) in reads(i) {
        if [i.wrapping_sub(1), i + 1].into_iter().any(|k| mate(k) && reads(k).any(|(b, m)| m == n && a.abs_diff(b) == n as u32)) {
            out.insert((loc(space, a), n));
        }
    }
}

fn back_ins(rec: &Rec, i: usize, live: &mut Live, out: &mut Back, wide: bool) {
    let touched = &mut out.touched;
    let a = rec.accs(i);
    let ins = &rec.ins[i];
    if !a.iter().any(|x| x.bits & DEF != 0 && live.any(x)) {
        return;
    }
    if ins.kind == Kind::Mix {
        let mut hit = false;
        for d in a.iter().filter(|x| x.bits & DEF != 0) {
            for k in 0..d.size as u32 {
                if live.has(d, k) {
                    hit = true;
                    live.set(d, k, false);
                }
            }
        }
        if hit {
            touched.insert(loc(live.space, ins.eip));
            broad(rec, i, live.space, &mut out.broad);
            for u in a.iter().filter(|x| x.bits & DEF == 0 && (wide || x.bits & ADDR == 0)) {
                (0..u.size as u32).for_each(|k| live.set(u, k, true));
            }
        }
        return;
    }
    // 바이트끼리 짝이 맞는 명령: 필요한 바이트만 좇는다.
    let mut need = 0u128;
    for d in a.iter().filter(|x| x.bits & DEF != 0) {
        for k in 0..d.size as u32 {
            if live.has(d, k) {
                // 플래그만 필요했다면 결과의 모든 바이트에 기댄다.
                need |= if d.bits & REG != 0 && d.loc == LOC_FLAGS { 0xff } else { 1 << k };
                live.set(d, k, false);
            }
        }
    }
    if need != 0 {
        touched.insert(loc(live.space, ins.eip));
        broad(rec, i, live.space, &mut out.broad);
        for u in a.iter().filter(|x| x.bits & DEF == 0) {
            if u.bits & ADDR != 0 {
                if wide {
                    (0..u.size as u32).for_each(|k| live.set(u, k, true));
                }
            } else {
                (0..u.size as u32).filter(|k| need >> k & 1 == 1).for_each(|k| live.set(u, k, true));
            }
        }
    }
}

fn back_api(r: &ApiRec, live: &mut Live, found: &mut BTreeMap<(u64, u8), Source>) {
    let name = || if r.id == u32::MAX { "rdtsc".to_string() } else { win::api(r.id).map_or("", |a| a.name).to_string() };
    let mut born = |o: &Origin, addr: Option<Loc>| {
        let tag = match o {
            Origin::File { .. } => 0,
            Origin::Random => 1,
            Origin::Clock => 2,
            Origin::Net(_) => 4,
            _ => 3,
        };
        let s = found.entry((r.n, tag)).or_insert_with(|| Source {
            n: r.n,
            origin: o.clone(),
            api: name(),
            addrs: vec![],
            baked: false,
        });
        s.addrs.extend(addr);
    };
    // EAX와 EDX로 돌려준 값
    let mut hit = false;
    for l in (0..8).chain(if r.id == u32::MAX { 16..24 } else { 0..0 }) {
        if live.reg[l] {
            hit = true;
            live.reg[l] = false;
            live.regs -= 1;
        }
    }
    if hit {
        born(&r.ret, None);
    }
    for o in r.outs.iter().rev() {
        for i in 0..o.len {
            if live.set_mem(o.addr + i as u64, false) {
                match o.from {
                    Origin::Copy(s) => {
                        live.set_mem(s + i as u64, true);
                    }
                    Origin::Each(s, ref v) => {
                        live.set_mem(s + v[i as usize] as u64, true);
                    }
                    _ => born(&o.from, Some(o.addr + i as u64)),
                }
            }
        }
    }
}

struct Fwd {
    mixed: f64,
    baked: f64,
    copied: bool,
    mix: Option<Mix>,
    mix_baked: Option<Mix>,
    tables: HashSet<Loc>,
}

/// 메모리와 레지스터의 바이트마다 붙이는 표
struct Shadow {
    mem: HashMap<u64, Box<[u8; 4096]>>,
    space: u32,
    reg: [u8; LOCS],
    bank: HashMap<usize, [u8; LOCS]>,
}
/// 옮기기만 했는지 보려고 표의 한 비트를 "계산을 거쳤음"에 쓴다.
const COOKED: u8 = 8;

impl Shadow {
    fn mem(&self, a: Loc) -> u8 {
        self.mem.get(&(a >> 12)).map_or(0, |p| p[a as usize & 4095])
    }
    fn set(&mut self, a: Loc, v: u8) {
        if let Some(p) = self.mem.get_mut(&(a >> 12)) {
            p[a as usize & 4095] = v;
        } else if v != 0 {
            let mut p = Box::new([0; 4096]);
            p[a as usize & 4095] = v;
            self.mem.insert(a >> 12, p);
        }
    }
    fn get(&self, a: &Acc, k: u32) -> u8 {
        let l = a.loc.wrapping_add(k);
        if a.bits & REG != 0 { self.reg[l as usize] } else { self.mem(loc(self.space, l)) }
    }
    /// 접근 하나에 걸린 표를 모두 모은다. 거의 모든 명령이 좇는 값과 상관없어서, 쪽을 한 번만 찾는다
    fn any(&self, a: &Acc) -> u8 {
        let (at, n) = (a.loc as usize, a.size as usize);
        if a.bits & REG != 0 {
            return self.reg[at..at + n].iter().fold(0, |t, x| t | x);
        }
        if at & 4095 > 4096 - n {
            return (0..n as u32).fold(0, |t, k| t | self.get(a, k));
        }
        self.mem.get(&(loc(self.space, a.loc) >> 12)).map_or(0, |p| p[at & 4095..][..n].iter().fold(0, |t, x| t | x))
    }
    fn wipe(&mut self, a: &Acc) {
        if self.any(a) != 0 {
            (0..a.size as u32).for_each(|k| self.put(a, k, 0));
        }
    }
    fn put(&mut self, a: &Acc, k: u32, v: u8) {
        let l = a.loc.wrapping_add(k);
        if a.bits & REG != 0 { self.reg[l as usize] = v } else { self.set(loc(self.space, l), v) }
    }
}

fn forward(m: &mut Machine, n: u64, buf: Loc, len: u32, b: &Back, wide: bool) -> Fwd {
    let mut sh = Shadow { mem: HashMap::default(), space: 0, reg: [0; LOCS], bank: HashMap::default() };
    let mut want: HashMap<u64, u8> = HashMap::default();
    let mut first = n;
    let gate = gates(m, n);
    let mut late: Vec<&Source> = b.sources.iter().filter(|s| s.baked && gate.iter().any(|g| g.0 == s.n)).collect();
    late.sort_by_key(|s| std::cmp::Reverse(s.n));
    for s in &b.sources {
        if s.baked && gate.iter().any(|g| g.0 == s.n) {
            first = first.min(s.n);
            continue;
        }
        if s.baked && s.api == SCRIPT {
            first = first.min(s.n);
            continue;
        }
        if s.baked {
            s.addrs.iter().for_each(|a| sh.set(*a, BAKED));
            first = first.min(s.n); // 켜지자마자 다른 곳(다른 프로그램)으로 옮겨 갔을 수도 있다
            continue;
        }
        let v = match s.origin {
            Origin::File { .. } => FILE,
            Origin::Random | Origin::Clock | Origin::Net(_) => SECRET,
            _ => continue,
        };
        *want.entry(s.n).or_default() |= v;
        first = first.min(s.n);
    }
    let mut hits: [BTreeMap<Loc, (u64, u64)>; 2] = Default::default();
    let mut tables = HashSet::default();
    let mut rec = Rec::default();
    let last = m.epochs_until(n);
    let mut before = usize::MAX;
    for e in m.epochs_until(first + 1)..=last {
        // 거꾸로 갈 때 건너뛴 구간은 결과에 기여한 바이트를 건드리지 않았으니 여기서도 볼 필요가 없다.
        if !b.epochs.contains(&e) {
            continue;
        }
        if before.wrapping_add(1) != e {
            sh.bank.clear();
            sh.reg = [0; LOCS]; // 건너뛰었다면 그 경계에서 좇던 레지스터는 없었다
        }
        before = e;
        rec.clear(m.epoch_start(e));
        m.retrace(e, if e == last { n } else { m.epoch_end(e) }, &mut rec);
        let (mut api, mut turn) = (0, 0);
        sh.space = rec.space;
        for i in 0..=rec.ins.len() {
            while late.last().is_some_and(|s| rec.ins.get(i).is_none_or(|x| s.n <= rec.start + x.n as u64)) && late.last().is_some_and(|s| i < rec.ins.len() || s.n < m.epoch_end(e)) {
                late.pop().unwrap().addrs.iter().for_each(|a| sh.set(*a, BAKED));
            }
            loop {
                let a = rec.apis.get(api).filter(|a| a.at == i);
                if let Some(t) = rec.turns.get(turn).filter(|t| t.at == i && a.is_none_or(|a| t.n < a.n)) {
                    let new = sh.bank.remove(&t.to).unwrap_or([0; LOCS]);
                    let old = std::mem::replace(&mut sh.reg, new);
                    sh.bank.insert(t.from, old);
                    sh.space = t.space;
                    turn += 1;
                    continue;
                }
                let Some(r) = a else { break };
                let tag = want.get(&r.n).copied().unwrap_or(0);
                let v = |o: &Origin| match o {
                    Origin::File { .. } => FILE & tag,
                    Origin::Random | Origin::Clock | Origin::Net(_) => SECRET & tag,
                    _ => 0,
                };
                sh.reg[..8].fill(v(&r.ret));
                if r.id == u32::MAX {
                    sh.reg[16..24].fill(v(&r.ret));
                }
                for o in &r.outs {
                    for k in 0..o.len {
                        let t = match &o.from {
                            Origin::Copy(s) => sh.mem(s + k as u64),
                            Origin::Each(s, at) => sh.mem(s + at[k as usize] as u64),
                            o => v(o),
                        };
                        sh.set(o.addr + k as u64, t);
                    }
                }
                for s in b.sources.iter().filter(|s| s.n == r.n && s.api == SCRIPT) {
                    s.addrs.iter().for_each(|a| sh.set(*a, BAKED));
                }
                api += 1;
            }
            if i < rec.ins.len() {
                if wide {
                    table_read(&rec, i, &sh, &mut tables);
                }
                fwd_ins(&rec, i, &mut sh, &b.touched, &mut hits, wide);
            }
        }
    }
    let tags: Vec<u8> = (0..len).map(|i| sh.mem(buf + i as u64)).collect();
    let part = |f: &dyn Fn(u8) -> bool| tags.iter().filter(|t| f(**t)).count() as f64 / len.max(1) as f64;
    let mut pick = |k: usize| {
        // 가장 자주 섞은 명령이 범인이다. 같으면 먼저 섞은 쪽.
        let (at_eip, (count, at)) = hits[k].iter().max_by_key(|(_, (c, n))| (*c, u64::MAX - n)).map(|(a, b)| (*a, *b))?;
        Some(describe(m, at_eip, at, count))
    };
    Fwd {
        mix: pick(0),
        mix_baked: pick(1),
        mixed: part(&|t| t & (FILE | SECRET) == FILE | SECRET),
        baked: part(&|t| t & (FILE | BAKED) == FILE | BAKED),
        tables,
        copied: tags.iter().all(|t| t & 15 == FILE),
    }
}

/// 좇는 값이 주소를 골라 읽은 박힌 바이트를 표로 적어 둔다.
fn table_read(rec: &Rec, i: usize, sh: &Shadow, tables: &mut HashSet<Loc>) {
    let a = rec.accs(i);
    let tag = |x: &Acc| sh.any(x) & 7;
    if !a.iter().any(|x| x.bits & ADDR != 0 && tag(x) != 0) {
        return;
    }
    for u in a.iter().filter(|x| x.bits & (DEF | REG) == 0 && tag(x) == BAKED) {
        tables.extend((0..u.size as u32).map(|k| loc(sh.space, u.loc.wrapping_add(k))));
    }
}

fn fwd_ins(rec: &Rec, i: usize, sh: &mut Shadow, touched: &HashSet<Loc>, hits: &mut [BTreeMap<Loc, (u64, u64)>; 2], wide: bool) {
    let a = rec.accs(i);
    let ins = &rec.ins[i];
    let use_of = |x: &Acc| x.bits & DEF == 0 && (wide || x.bits & ADDR == 0);
    // 재료마다 붙은 표
    let mut all = 0;
    let (mut f, mut s, mut c, mut pure) = (false, false, false, false);
    let (mut sort, mut unlike) = (None, false); // 재료끼리 표가 다른가
    for u in a.iter().filter(|x| use_of(x)) {
        let t = sh.any(u);
        all |= t;
        pure |= matches!(t & 7, FILE | SECRET | BAKED);
        f |= t & FILE != 0;
        s |= t & SECRET != 0;
        c |= t & BAKED != 0 && t & SECRET == 0;
        unlike |= *sort.get_or_insert(t & 7) != t & 7;
    }
    if all & 7 == 0 {
        a.iter().filter(|x| x.bits & DEF != 0).for_each(|d| sh.wipe(d));
        return;
    }
    // 이미 섞인 값끼리 만나는 것은 섞는 자리가 아니다. 한쪽은 아직 깨끗해야 한다.
    let mixing = f && pure && unlike;
    let real = a.iter().any(|d| d.bits & DEF != 0 && !(d.bits & REG != 0 && d.loc == LOC_FLAGS));
    if real && mixing && (s || c) && touched.contains(&loc(sh.space, ins.eip)) && (ins.kind != Kind::Move || wide) {
        let h = hits[if s { 0 } else { 1 }].entry(loc(sh.space, ins.eip)).or_insert((0, rec.start + ins.n as u64));
        h.0 += 1;
    }
    let cook = if ins.kind == Kind::Move { 0 } else { COOKED };
    // 한 번에 128바이트까지 옮긴다. 여덟 바이트로 접으면 앞머리가 붙은 배열을 통째로 베낄 때 뒤의 열쇠를 놓친다
    let mut by = [0u8; 128];
    if ins.kind != Kind::Mix && all != 0 {
        let top = a.iter().map(|x| x.size as usize).max().unwrap_or(0).clamp(8, 128);
        for u in a.iter().filter(|x| use_of(x)) {
            for k in 0..top {
                by[k] |= if u.bits & ADDR != 0 {
                    sh.any(u) | COOKED
                } else if k < u.size as usize {
                    sh.get(u, k as u32)
                } else {
                    0
                };
            }
        }
    }
    for d in a.iter().filter(|x| x.bits & DEF != 0) {
        for k in 0..d.size as u32 {
            let t = if ins.kind == Kind::Mix || d.bits & REG != 0 && d.loc == LOC_FLAGS { all } else { by[k as usize & 127] };
            sh.put(d, k, if t & 7 != 0 { t | cook } else { 0 });
        }
    }
}

fn describe(m: &mut Machine, at: Loc, n: u64, count: u64) -> Mix {
    let (proc, eip) = ((at >> 32) as u32, at as u32);
    // 그 프로그램이 돌고 있던 때로 가야 그 프로그램의 코드가 보인다. 바로 그 순간에 차례가 바뀌었을 수도 있어 자리까지 옮긴다.
    m.seek(n);
    if let Some(x) = managed(m, proc, eip, n, count) {
        return x;
    }
    if let Some(h) = script::here(&m.mem, &m.k).filter(|_| m.k.proc == proc as usize) {
        return Mix { n, proc, eip: h.line, func: h.func, text: h.op.into(), name: Some(h.name), lines: true, around: h.around, count };
    }
    let here = m.k.proc;
    m.k.visit(&mut m.mem, proc as usize);
    let func = m.calls.range(loc(proc, 0)..=at).next_back().map_or(eip, |f| *f as u32);
    // 함수 처음부터 풀어야 명령 경계가 맞는다.
    let mut all = vec![];
    let mut p = func;
    while p <= eip.saturating_add(40) && all.len() < 4000 {
        let Ok(i) = decode::decode(&m.mem, p, m.cpu.long) else { break };
        if p >= API_BASE {
            break;
        }
        all.push((p, disasm::text(&i, m.cpu.long)));
        p += i.len as u32;
    }
    m.k.visit(&mut m.mem, here);
    let k = all.iter().position(|x| x.0 == eip).unwrap_or(0);
    let around: Vec<_> = all.iter().skip(k.saturating_sub(4)).take(9).cloned().collect();
    let text = all.get(k).map_or(String::new(), |x| x.1.clone());
    Mix { n, proc, eip, func, text, name: None, lines: false, around, count }
}
/// .NET 코드라면 C# 함수 이름과 IL 명령으로 말한다. 클래스 라이브러리 안에서 섞였다면 그것을 부른 프로그램의 메서드가 범인이다.
fn managed(m: &Machine, proc: u32, eip: u32, n: u64, count: u64) -> Option<Mix> {
    let w = &m.k.clr.as_ref()?.w;
    let here = tell::method_at(w, eip)?;
    let (who, eip) = if tell::own(w, here) {
        (here, eip)
    } else {
        tell::frames(&m.cpu, &m.mem, &m.k).iter().find(|s| tell::own(w, s.m)).map_or((here, eip), |s| (s.m, s.at))
    };
    let all = tell::listing(w, who);
    let k = all.iter().position(|x| x.0 == eip).unwrap_or(0);
    Some(Mix {
        n,
        proc,
        eip,
        func: w.m(who).body.as_ref().map_or(eip, |b| b.code),
        text: all.get(k).map_or(String::new(), |x| x.1.clone()),
        name: Some(tell::name(w, who)),
        lines: false,
        around: all.iter().skip(k.saturating_sub(4)).take(9).cloned().collect(),
        count,
    })
}
