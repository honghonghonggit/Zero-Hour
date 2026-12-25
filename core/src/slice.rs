//! 범인 찾기. 파일에 쓰인 바이트에서 시작해 "이 값은 어디서 왔나"를 거꾸로 좇는다.
//!
//! 1. 거꾸로: 구간을 하나씩 다시 실행하며 명령마다 읽고 쓴 곳을 적고, 뒤에서부터 훑는다.
//! 2. 앞으로: 찾은 출처에 표를 붙이고 다시 돌려, 원래 파일과 비밀 값이 처음 섞이는 명령을 찾는다.
//! 값이 곧장 이어지지 않으면 "주소를 고르는 데 쓴 값"까지 넣어 한 번 더 한다(RC4처럼 표를 쓰는 암호).
use crate::cpu::{decode, disasm, Kind, Trace, API_BASE, ESP, LOCS, LOC_FLAGS};
use crate::machine::Machine;
use crate::win::{self, Origin, Out};
use std::collections::{BTreeMap, HashMap, HashSet};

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

/// 한 구간의 실행 기록
#[derive(Default)]
struct Rec {
    start: u64,
    now: u64,
    ins: Vec<Ins>,
    acc: Vec<Acc>,
    apis: Vec<ApiRec>,
    /// 스레드가 바뀐 자리: 다음 명령의 자리, 앞의 스레드, 뒤의 스레드, 시각
    turns: Vec<(usize, usize, usize, u64)>,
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
    fn switch(&mut self, from: usize, to: usize) {
        self.turns.push((self.ins.len(), from, to, self.now));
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
    fn api(&mut self, id: u32, outs: Vec<Out>, ret: Origin) {
        self.apis.push(ApiRec { at: self.ins.len(), n: self.now, id, outs, ret });
    }
}

/// 지금 뒤를 밟고 있는 바이트들
struct Live {
    mem: HashMap<u32, Box<[u64; 64]>>,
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
            self.mem.get(&(l >> 12)).is_some_and(|p| p[(l as usize & 4095) / 64] >> (l & 63) & 1 == 1)
        }
    }
    fn set_mem(&mut self, l: u32, on: bool) -> bool {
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
            if l / 4 == ESP as u32 {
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
            self.set_mem(l, on);
        }
    }
}

/// 기록은 하지 않고, 좇는 바이트에 무언가 쓰는지만 본다. 쪽은 바뀌었어도 정작 그 바이트는 그대로인 구간이 많다.
struct Watch<'a> {
    live: &'a Live,
    /// 좇는 바이트가 있는 쪽. 명령마다 표를 뒤지지 않게 비트로 먼저 거른다.
    pages: Vec<u64>,
    hit: bool,
}
impl<'a> Watch<'a> {
    fn new(live: &'a Live) -> Self {
        let mut pages = vec![0u64; 1 << 14];
        for (p, b) in &live.mem {
            if b.iter().any(|w| *w != 0) {
                pages[(p >> 6) as usize] |= 1 << (p & 63);
            }
        }
        Watch { live, pages, hit: false }
    }
    fn write(&mut self, a: u32, n: u32) {
        let on = |a: u32| self.pages[(a >> 18) as usize] >> (a >> 12 & 63) & 1 == 1;
        if (0..n).any(|i| on(a.wrapping_add(i)) && self.live.has(&Acc { loc: a, size: 0, bits: 0 }, i)) {
            self.hit = true;
        }
    }
}
impl Trace for Watch<'_> {
    const ON: bool = true;
    fn insn(&mut self, _: u32, _: Kind) {}
    fn reg(&mut self, _: bool, _: u32, _: u32) {}
    fn mem(&mut self, def: bool, addr: u32, size: u32) {
        if def && !self.hit {
            self.write(addr, size);
        }
    }
    fn api(&mut self, _: u32, outs: Vec<Out>, _: Origin) {
        outs.iter().for_each(|o| self.write(o.addr, o.len));
    }
}

/// 값이 태어난 곳 하나
#[derive(Clone, Debug)]
pub struct Source {
    /// 태어난 시각. 프로그램에 박힌 값이면 0.
    pub n: u64,
    pub origin: Origin,
    /// 값을 만든 윈도우 함수 이름. 박힌 값이면 빈칸.
    pub api: String,
    /// 기댄 바이트의 자리. EAX로 받은 값은 비어 있다.
    pub addrs: Vec<u32>,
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
    pub eip: u32,
    pub func: u32,
    pub text: String,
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
}

struct Back {
    sources: Vec<Source>,
    /// 결과에 실제로 기여한 명령의 주소
    touched: HashSet<u32>,
    /// 기록하며 다시 실행한 구간
    epochs: HashSet<usize>,
    skipped: usize,
}

const FILE: u8 = 1;
const SECRET: u8 = 2;
const BAKED: u8 = 4;

/// n번째 명령(파일 쓰기)이 쓰려던 buf..buf+len의 내력을 조사한다.
/// 끝나면 가짜 PC는 조사하기 전의 시점으로 돌아와 있다.
pub fn investigate(m: &mut Machine, n: u64, buf: u32, len: u32) -> Report {
    let back = m.n;
    let mut r = attempt(m, n, buf, len, false);
    if !matches!(r.verdict, Verdict::Locked | Verdict::Copied) {
        let w = attempt(m, n, buf, len, true);
        let better = match (w.verdict, r.verdict) {
            (Verdict::Locked, _) => true,
            // 표를 거친 경우에도 원래 내용에서 왔다는 사실은 알려야 한다.
            (Verdict::Changed, Verdict::New) => true,
            _ => false,
        };
        if better {
            r = Report { indirect: true, ..w };
        }
    }
    m.seek(back);
    r
}

fn attempt(m: &mut Machine, n: u64, buf: u32, len: u32, wide: bool) -> Report {
    let len = len.min(4096);
    let b = backward(m, n, buf, len, wide);
    let has = |f: fn(&Origin) -> bool| b.sources.iter().any(|s| !s.baked && f(&s.origin));
    let file = has(|o| matches!(o, Origin::File { .. }));
    let secret = has(|o| matches!(o, Origin::Random | Origin::Clock));
    let baked = b.sources.iter().any(|s| s.baked);
    let mut rep = Report {
        verdict: if file { Verdict::Changed } else { Verdict::New },
        sources: b.sources.clone(),
        mix: None,
        mixed: 0.0,
        indirect: false,
        walked: b.epochs.len(),
        skipped: b.skipped,
    };
    if !file {
        return rep;
    }
    let f = forward(m, n, buf, len, &b, wide);
    rep.mixed = f.mixed;
    if secret && f.mixed > 0.5 {
        rep.verdict = Verdict::Locked;
        rep.mix = f.mix;
    } else if f.copied {
        rep.verdict = Verdict::Copied;
    } else if baked && f.baked > 0.5 && f.mix_baked.is_some() && !wide {
        rep.verdict = Verdict::Scrambled;
        rep.mixed = f.baked;
        rep.mix = f.mix_baked;
    }
    rep
}

fn backward(m: &mut Machine, n: u64, buf: u32, len: u32, wide: bool) -> Back {
    let mut live = Live { mem: HashMap::new(), count: 0, reg: [false; LOCS], bank: HashMap::new(), regs: 0 };
    for i in 0..len {
        live.set_mem(buf.wrapping_add(i), true);
    }
    let mut found: BTreeMap<(u64, u8), Source> = BTreeMap::new();
    let mut out = Back { sources: vec![], touched: HashSet::new(), epochs: HashSet::new(), skipped: 0 };
    let mut rec = Rec::default();
    let first = m.epochs_until(n);
    for e in (0..=first).rev() {
        if live.count + live.regs == 0 {
            break;
        }
        // 뒤를 밟는 쪽이 하나도 안 바뀐 구간은 다시 볼 필요가 없다.
        if e < first && live.regs == 0 {
            let page = |p: u32| live.mem.get(&p).is_some_and(|b| b.iter().any(|w| *w != 0));
            let still = m.epoch_pages(e).is_some_and(|mut p| !p.any(page));
            if still || {
                let mut w = Watch::new(&live);
                m.retrace(e, m.epoch_end(e), &mut w);
                !w.hit
            } {
                out.skipped += 1;
                continue;
            }
        }
        out.epochs.insert(e);
        rec.clear(m.epoch_start(e));
        m.retrace(e, if e == first { n } else { m.epoch_end(e) }, &mut rec);
        let (mut api, mut turn) = (rec.apis.len(), rec.turns.len());
        for i in (0..=rec.ins.len()).rev() {
            // 같은 자리에 둘 다 있으면 시각이 늦은 것부터 되짚는다.
            while turn > 0 && rec.turns[turn - 1].0 == i || api > 0 && rec.apis[api - 1].at == i {
                let t_last = turn > 0 && rec.turns[turn - 1].0 == i && (api == 0 || rec.apis[api - 1].at != i || rec.turns[turn - 1].3 >= rec.apis[api - 1].n);
                if t_last {
                    turn -= 1;
                    live.swap(rec.turns[turn].2, rec.turns[turn].1);
                    continue;
                }
                api -= 1;
                back_api(&rec.apis[api], &mut live, &mut found);
            }
            if i > 0 {
                back_ins(&rec, i - 1, &mut live, &mut out.touched, wide);
            }
        }
    }
    // 끝까지 남은 것은 처음부터 있던 값이다. 실행 파일 안에 있으면 "박힌 값".
    let main = m.k.modules[0].clone();
    let mut left = vec![];
    for (p, b) in &live.mem {
        for i in (0..4096u32).filter(|i| b[*i as usize / 64] >> (i & 63) & 1 == 1) {
            let a = p << 12 | i;
            if a.wrapping_sub(main.base) < main.size {
                left.push(a);
            }
        }
    }
    left.sort_unstable();
    out.sources = found.into_values().collect();
    if !left.is_empty() {
        out.sources.push(Source { n: 0, origin: Origin::Other, api: String::new(), addrs: left, baked: true });
    }
    out
}

fn back_ins(rec: &Rec, i: usize, live: &mut Live, touched: &mut HashSet<u32>, wide: bool) {
    let a = rec.accs(i);
    let ins = &rec.ins[i];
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
            touched.insert(ins.eip);
            for u in a.iter().filter(|x| x.bits & DEF == 0 && (wide || x.bits & ADDR == 0)) {
                (0..u.size as u32).for_each(|k| live.set(u, k, true));
            }
        }
        return;
    }
    // 바이트끼리 짝이 맞는 명령: 필요한 바이트만 좇는다.
    let mut need = 0u32;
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
        touched.insert(ins.eip);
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
    let mut born = |o: &Origin, addr: Option<u32>| {
        let tag = match o {
            Origin::File { .. } => 0,
            Origin::Random => 1,
            Origin::Clock => 2,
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
    for l in (0..4).chain(if r.id == u32::MAX { 8..12 } else { 0..0 }) {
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
            if live.set_mem(o.addr.wrapping_add(i), false) {
                match o.from {
                    Origin::Copy(s) => {
                        live.set_mem(s.wrapping_add(i), true);
                    }
                    _ => born(&o.from, Some(o.addr.wrapping_add(i))),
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
}

/// 메모리와 레지스터의 바이트마다 붙이는 표
struct Shadow {
    mem: HashMap<u32, Box<[u8; 4096]>>,
    reg: [u8; LOCS],
    bank: HashMap<usize, [u8; LOCS]>,
}
/// 옮기기만 했는지 보려고 표의 한 비트를 "계산을 거쳤음"에 쓴다.
const COOKED: u8 = 8;

impl Shadow {
    fn mem(&self, a: u32) -> u8 {
        self.mem.get(&(a >> 12)).map_or(0, |p| p[a as usize & 4095])
    }
    fn set(&mut self, a: u32, v: u8) {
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
        if a.bits & REG != 0 { self.reg[l as usize] } else { self.mem(l) }
    }
    fn put(&mut self, a: &Acc, k: u32, v: u8) {
        let l = a.loc.wrapping_add(k);
        if a.bits & REG != 0 { self.reg[l as usize] = v } else { self.set(l, v) }
    }
}

fn forward(m: &mut Machine, n: u64, buf: u32, len: u32, b: &Back, wide: bool) -> Fwd {
    let mut sh = Shadow { mem: HashMap::new(), reg: [0; LOCS], bank: HashMap::new() };
    let mut want: HashMap<u64, u8> = HashMap::new();
    let mut first = n;
    for s in &b.sources {
        if s.baked {
            s.addrs.iter().for_each(|a| sh.set(*a, BAKED));
            continue;
        }
        let v = match s.origin {
            Origin::File { .. } => FILE,
            Origin::Random | Origin::Clock => SECRET,
            _ => continue,
        };
        *want.entry(s.n).or_default() |= v;
        first = first.min(s.n);
    }
    let mut hits: [BTreeMap<u32, (u64, u64)>; 2] = Default::default();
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
        for i in 0..=rec.ins.len() {
            loop {
                let a = rec.apis.get(api).filter(|a| a.at == i);
                if let Some(t) = rec.turns.get(turn).filter(|t| t.0 == i && a.is_none_or(|a| t.3 < a.n)) {
                    let new = sh.bank.remove(&t.2).unwrap_or([0; LOCS]);
                    let old = std::mem::replace(&mut sh.reg, new);
                    sh.bank.insert(t.1, old);
                    turn += 1;
                    continue;
                }
                let Some(r) = a else { break };
                let tag = want.get(&r.n).copied().unwrap_or(0);
                let v = |o: &Origin| match o {
                    Origin::File { .. } => FILE & tag,
                    Origin::Random | Origin::Clock => SECRET & tag,
                    _ => 0,
                };
                sh.reg[..4].fill(v(&r.ret));
                if r.id == u32::MAX {
                    sh.reg[8..12].fill(v(&r.ret));
                }
                for o in &r.outs {
                    for k in 0..o.len {
                        let t = if let Origin::Copy(s) = o.from { sh.mem(s.wrapping_add(k)) } else { v(&o.from) };
                        sh.set(o.addr.wrapping_add(k), t);
                    }
                }
                api += 1;
            }
            if i < rec.ins.len() {
                fwd_ins(&rec, i, &mut sh, &b.touched, &mut hits, wide);
            }
        }
    }
    let tags: Vec<u8> = (0..len).map(|i| sh.mem(buf.wrapping_add(i))).collect();
    let part = |f: &dyn Fn(u8) -> bool| tags.iter().filter(|t| f(**t)).count() as f64 / len.max(1) as f64;
    let mut pick = |k: usize| {
        // 가장 자주 섞은 명령이 범인이다. 같으면 먼저 섞은 쪽.
        let (eip, (count, at)) = hits[k].iter().max_by_key(|(_, (c, n))| (*c, u64::MAX - n)).map(|(a, b)| (*a, *b))?;
        Some(describe(m, eip, at, count))
    };
    Fwd {
        mix: pick(0),
        mix_baked: pick(1),
        mixed: part(&|t| t & (FILE | SECRET) == FILE | SECRET),
        baked: part(&|t| t & (FILE | BAKED) == FILE | BAKED),
        copied: tags.iter().all(|t| t & 15 == FILE),
    }
}

fn fwd_ins(rec: &Rec, i: usize, sh: &mut Shadow, touched: &HashSet<u32>, hits: &mut [BTreeMap<u32, (u64, u64)>; 2], wide: bool) {
    let a = rec.accs(i);
    let ins = &rec.ins[i];
    let use_of = |x: &Acc| x.bits & DEF == 0 && (wide || x.bits & ADDR == 0);
    // 재료마다 붙은 표
    let mut all = 0;
    let (mut f, mut s, mut c, mut pure) = (false, false, false, false);
    let mut kinds = vec![];
    for u in a.iter().filter(|x| use_of(x)) {
        let t = (0..u.size as u32).fold(0, |t, k| t | sh.get(u, k));
        all |= t;
        pure |= matches!(t & 7, FILE | SECRET | BAKED);
        f |= t & FILE != 0;
        s |= t & SECRET != 0;
        c |= t & BAKED != 0 && t & SECRET == 0;
        kinds.push(t & 7);
    }
    // 이미 섞인 값끼리 만나는 것은 섞는 자리가 아니다. 한쪽은 아직 깨끗해야 한다.
    let mixing = f && pure && kinds.iter().any(|k| *k != kinds[0]);
    let real = a.iter().any(|d| d.bits & DEF != 0 && !(d.bits & REG != 0 && d.loc == LOC_FLAGS));
    if real && mixing && (s || c) && touched.contains(&ins.eip) && (ins.kind != Kind::Move || wide) {
        let h = hits[if s { 0 } else { 1 }].entry(ins.eip).or_insert((0, rec.start + ins.n as u64));
        h.0 += 1;
    }
    let cook = if ins.kind == Kind::Move { 0 } else { COOKED };
    let mut by = [0u8; 8];
    if ins.kind != Kind::Mix && all != 0 {
        for u in a.iter().filter(|x| use_of(x)) {
            for k in 0..8 {
                by[k] |= if u.bits & ADDR != 0 {
                    (0..u.size as u32).fold(0, |t, k| t | sh.get(u, k)) | COOKED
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
            let t = if ins.kind == Kind::Mix || d.bits & REG != 0 && d.loc == LOC_FLAGS { all } else { by[k as usize & 7] };
            sh.put(d, k, if t & 7 != 0 { t | cook } else { 0 });
        }
    }
}

fn describe(m: &mut Machine, eip: u32, n: u64, count: u64) -> Mix {
    let func = m.calls.range(..=eip).next_back().copied().unwrap_or(eip);
    // 함수 처음부터 풀어야 명령 경계가 맞는다.
    let mut all = vec![];
    let mut p = func;
    while p <= eip.saturating_add(40) && all.len() < 4000 {
        let Ok(i) = decode::decode(&m.mem, p) else { break };
        if p >= API_BASE {
            break;
        }
        all.push((p, disasm::text(&i)));
        p += i.len as u32;
    }
    let k = all.iter().position(|x| x.0 == eip).unwrap_or(0);
    let around: Vec<_> = all.iter().skip(k.saturating_sub(4)).take(9).cloned().collect();
    let text = all.get(k).map_or(String::new(), |x| x.1.clone());
    Mix { n, eip, func, text, around, count }
}
