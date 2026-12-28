//! 이름 있는 통로(named pipe). 이름을 아는 프로그램끼리 양쪽으로 말을 주고받는다.
//! 통로 하나는 한쪽으로만 흐르는 `Pipe` 둘(서버로 가는 것, 손님에게 가는 것)로 되어 있다.
//! 나중에 끝나는 읽기와 기다리기(OVERLAPPED)는 `Later`에 적어 두었다가 상대가 움직일 때 끝낸다.
use super::sched::{self, TState};
use super::*;
use crate::apis;
use crate::mem;
use std::rc::Rc;

/// 통로 하나를 기다리는 열쇠
const NAMED: u64 = 1 << 42;
/// 서버가 여는 쪽(CreateNamedPipe)의 비트
const INBOUND: u32 = 1;
const OUTBOUND: u32 = 2;
const OVERLAPPED: u32 = 0x4000_0000;

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Line {
    /// 손님을 기다린다
    Open,
    Joined,
    /// 서버가 끊었다. 다시 기다리겠다고 할 때까지 손님을 받지 않는다
    Cut,
}
#[derive(Clone, Debug, PartialEq)]
pub struct Named {
    /// 소문자로 적은 이름
    pub name: String,
    pub line: Line,
    /// 흐르는 방향(INBOUND, OUTBOUND)
    pub way: u32,
    /// 한 번 쓴 것을 한 덩어리로 다루는가
    pub msg: bool,
    pub max: u32,
    /// 서버로 가는 것과 손님에게 가는 것
    pub to_server: u32,
    pub to_client: u32,
    /// 서버와 손님의 프로그램 번호
    pub who: [u32; 2],
}
/// 아직 끝나지 않은 일
#[derive(Clone, Debug, PartialEq)]
pub struct Later {
    pub proc: usize,
    pub handle: u32,
    /// OVERLAPPED의 주소와 끝나면 켤 이벤트
    pub over: u32,
    pub event: Option<u32>,
    /// 끝나면 불러 줄 함수(ReadFileEx): 맡긴 스레드의 번호와 함수
    pub call: Option<(u32, u32)>,
    pub job: Job,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Job {
    /// 손님 기다리기: 통로의 번호
    Join(u32),
    /// 읽기: 통로의 번호, 담을 자리, 길이, 덩어리째 읽는가
    Read(u32, u32, u32, bool),
    /// 폴더 지켜보기: 열쇠, 담을 자리, 길이
    Watch(u64, u32, u32),
}

/// 통로 이름이면 `이름`만 떼어 준다: `\\.\pipe\이름`
pub fn pipe_name(p: &str) -> Option<String> {
    let low = p.replace('/', "\\").to_lowercase();
    let (_, rest) = low.strip_prefix("\\\\")?.split_once('\\')?;
    Some(rest.strip_prefix("pipe\\")?.to_string()).filter(|n| !n.is_empty())
}
fn fresh(x: &mut Ctx) -> u32 {
    x.k.next_obj += 1;
    let id = x.k.next_obj;
    Rc::make_mut(&mut x.k.pipes).insert(id, Pipe::default());
    id
}
/// 손잡이가 읽는 통로와 쓰는 통로. 아직 이어지지 않았으면 오류 번호
fn ends(x: &Ctx, h: u32) -> Option<Result<(u32, u32), u32>> {
    let Handle::Named { id, server, r, w, .. } = *x.k.hnd(h)? else { return None };
    let Some(n) = x.k.named.get(&id) else { return Some(if server { Err(6) } else { Ok((r, w)) }) };
    if !server {
        // 서버가 끊었으면 남은 것도 읽지 못한다
        let mine = n.to_client == r;
        return Some(if mine && n.line == Line::Joined || !mine && x.k.pipes.contains_key(&r) { Ok((r, w)) } else { Err(233) });
    }
    Some(match n.line {
        Line::Open => Err(536),
        Line::Cut => Err(233),
        Line::Joined => Ok((n.to_server, n.to_client)),
    })
}
/// 통로 p에 쓸 수 있는(또는 읽을 수 있는) 쪽이 아직 있는가
fn alive(k: &Kernel, p: u32, writer: bool) -> bool {
    k.opened().any(|h| match *h {
        Handle::Pipe(id, w) => id == p && w == writer,
        Handle::Named { server: false, r, w, .. } => p == if writer { w } else { r },
        Handle::Named { id, server: true, .. } => k.named.get(&id).is_some_and(|n| n.line == Line::Joined && p == if writer { n.to_client } else { n.to_server }),
        _ => false,
    })
}

pub fn create<const W: bool>(x: &mut Ctx) -> R {
    let (path, open, mode, max) = (x.s::<W>(x.a(0)?)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let bad = |x: &mut Ctx, e| {
        x.err(e);
        Ok(INVALID)
    };
    let Some(name) = pipe_name(&path) else { return bad(x, 123) };
    let way = open & 3;
    if way == 0 || max == 0 || max > 255 || mode & 4 == 0 && mode & 2 != 0 {
        return bad(x, 87);
    }
    let same: Vec<&Named> = x.k.named.values().filter(|n| n.name == name).collect();
    if let Some(first) = same.first() {
        // 이미 있는 이름이면 처음 만든 약속(방향, 최대 수)을 따라야 한다
        if open & 0x8_0000 != 0 || first.way != way {
            return bad(x, 5);
        }
        if same.len() as u32 >= first.max {
            return bad(x, 231);
        }
    } else {
        x.event("통로 열기", &path, "다른 프로그램이 이 이름으로 찾아와 말을 걸 수 있음".into());
    }
    let (to_server, to_client) = (fresh(x), fresh(x));
    x.k.next_obj += 1;
    let id = x.k.next_obj;
    let who = [x.k.pid(), 0];
    Rc::make_mut(&mut x.k.named).insert(id, Named { name, line: Line::Open, way, msg: mode & 4 != 0, max, to_server, to_client, who });
    x.k.wake(NAMED, false);
    x.err(0);
    let h = x.k.open(Handle::Named { id, server: true, r: 0, w: 0, msg: mode & 2 != 0, quick: mode & 1 != 0, late: open & OVERLAPPED != 0 });
    if x.a(7)? != 0 {
        x.pass(h, x.a(7)?)?;
    }
    Ok(h)
}
/// CreateFile로 남의 통로에 찾아가기
pub fn join(x: &mut Ctx, name: &str, access: u32, flags: u32) -> R {
    x.k.sweep();
    let v: Vec<(u32, u32, Line)> = x.k.named.iter().filter(|n| n.1.name == name).map(|(i, n)| (*i, n.way, n.line)).collect();
    let need = if access & 0x9000_0001 != 0 { OUTBOUND } else { 0 } | if access & 0x5000_0002 != 0 { INBOUND } else { 0 };
    let e = match v.first() {
        None => 2,
        Some(f) if need & !f.1 != 0 => 5,
        Some(_) if !v.iter().any(|n| n.2 == Line::Open) => 231,
        _ => 0,
    };
    if e != 0 {
        x.err(e);
        return Ok(INVALID);
    }
    let id = v.iter().find(|n| n.2 == Line::Open).unwrap().0;
    let pid = x.k.pid();
    let n = Rc::make_mut(&mut x.k.named).get_mut(&id).unwrap();
    n.line = Line::Joined;
    n.who[1] = pid;
    let (r, w) = (n.to_client, n.to_server);
    let h = x.k.open(Handle::Named { id, server: false, r, w, msg: false, quick: false, late: flags & OVERLAPPED != 0 });
    x.event("통로 잇기", &format!("\\\\.\\pipe\\{name}"), "이 이름으로 기다리던 프로그램에 말을 걸었음".into());
    x.k.wake(NAMED | id as u64, false);
    settle(x)?;
    x.err(0);
    x.pass(h, x.a(3)?)?;
    Ok(h)
}
pub fn later(x: &mut Ctx, h: u32, over: u32, job: Job) -> R {
    let ev = super::kernel::over_event(x, over)?;
    let event = x.k.obj_of(ev);
    if ev != 0 {
        sched::set_event_of(x, ev, false);
    }
    super::kernel::over_put(x, over, 0x103, 0)?;
    Rc::make_mut(&mut x.k.later).push(Later { proc: x.k.proc, handle: h, over, event, call: None, job });
    Ok(x.err(997))
}
/// ReadFileEx로 읽을 것이 아직 없는 통로. 겹쳐 쓰는 통로에서 멈춰 기다리면 자기 자신에게 쓰는 프로그램이 영영 멈춘다.
pub fn read_ex(x: &mut Ctx, h: u32, buf: u32, n: u32, over: u32, f: u32) -> Result<Option<u32>, Stop> {
    let Some(Handle::Named { msg, quick: false, late: true, .. }) = x.k.hnd(h).cloned() else { return Ok(None) };
    let Some(Ok((p, _))) = ends(x, h) else { return Ok(None) };
    if !x.k.pipes[&p].data.is_empty() || !alive(x.k, p, true) {
        return Ok(None);
    }
    super::kernel::over_put(x, over, 0x103, 0)?;
    let call = Some((x.k.me().id, f));
    Rc::make_mut(&mut x.k.later).push(Later { proc: x.k.proc, handle: h, over, event: None, call, job: Job::Read(p, buf, n, msg) });
    Ok(Some(TRUE))
}
fn connect(x: &mut Ctx) -> R {
    let (h, o) = (x.a(0)?, x.a(1)?);
    let Some(Handle::Named { id, server: true, quick, late, .. }) = x.k.hnd(h).cloned() else { return Ok(x.err(6)) };
    let first = x.k.me().phase != 9;
    let line = x.k.named[&id].line;
    if line == Line::Joined {
        x.k.me().phase = 0;
        if !first {
            return Ok(TRUE);
        }
        let gone = !alive(x.k, x.k.named[&id].to_server, true);
        return Ok(x.err(if gone { 232 } else { 535 }));
    }
    if line == Line::Cut {
        let (a, b) = (fresh(x), fresh(x));
        let n = Rc::make_mut(&mut x.k.named).get_mut(&id).unwrap();
        (n.line, n.to_server, n.to_client) = (Line::Open, a, b);
        x.k.wake(NAMED, false); // 빈 자리가 나기를 기다리던 손님들
    }
    if late && o != 0 {
        return later(x, h, o, Job::Join(id));
    }
    if quick {
        return Ok(x.err(536));
    }
    x.k.me().phase = 9;
    x.block(vec![NAMED | id as u64], INVALID)
}
fn disconnect(x: &mut Ctx) -> R {
    let Some(Handle::Named { id, server: true, .. }) = x.k.hnd(x.a(0)?).cloned() else { return Ok(x.err(6)) };
    let n = Rc::make_mut(&mut x.k.named).get_mut(&id).unwrap();
    if n.line == Line::Cut {
        return Ok(x.err(233));
    }
    n.line = Line::Cut;
    let (a, b) = (n.to_server, n.to_client);
    for p in [a, b] {
        x.k.wake(os::PIPE | p as u64, false);
    }
    settle(x)?;
    Ok(TRUE)
}

/// 통로 p에서 한 번 읽을 만큼을 꺼낸다: (바이트들, 처음 자리, 덩어리가 덜 읽혔는가)
fn pull(k: &mut Kernel, p: u32, n: u32, msg: bool) -> Option<(Vec<u8>, u32, bool)> {
    let q = Rc::make_mut(&mut k.pipes).get_mut(&p)?;
    if q.data.is_empty() && q.cuts.is_empty() {
        return None;
    }
    let (gone, first) = (q.gone, q.cuts.first().copied());
    let whole = if msg { first.unwrap_or(q.data.len() as u32) } else { q.data.len() as u32 };
    let take = whole.min(n);
    let b = q.data.drain(..take as usize).collect();
    q.gone += take;
    // 덩어리의 경계도 읽은 만큼 당긴다
    let mut left = take;
    while let Some(c) = q.cuts.first_mut() {
        if *c > left {
            *c -= left;
            break;
        }
        left -= *c;
        q.cuts.remove(0);
        if left == 0 {
            break;
        }
    }
    Some((b, gone, msg && whole > take))
}
/// 이름 있는 통로에서 읽기. 그런 손잡이가 아니면 None
pub fn read(x: &mut Ctx, h: u32, buf: u32, n: u32, got: u32, o: u32) -> Result<Option<u32>, Stop> {
    let Some(Handle::Named { msg, quick, late, .. }) = x.k.hnd(h).cloned() else { return Ok(None) };
    let p = match ends(x, h).unwrap() {
        Ok((r, _)) => r,
        Err(e) => return Ok(Some(x.err(e))),
    };
    if let Some((b, from, more)) = pull(x.k, p, n, msg) {
        x.put(buf, &b, Origin::Copy(mem::loc(mem::PIPES + p, from)))?;
        kernel::io_done(x, o, got, b.len() as u32)?;
        return Ok(Some(if more { x.err(234) } else { TRUE }));
    }
    if !alive(x.k, p, true) {
        kernel::io_done(x, 0, got, 0)?;
        return Ok(Some(x.err(109)));
    }
    if quick {
        return Ok(Some(x.err(232)));
    }
    if late && o != 0 {
        return later(x, h, o, Job::Read(p, buf, n, msg)).map(Some);
    }
    x.block(vec![os::PIPE | p as u64], INVALID).map(Some)
}
pub fn write(x: &mut Ctx, h: u32, buf: u32, n: u32, done: u32, o: u32) -> Result<Option<u32>, Stop> {
    let Some(Handle::Named { id, .. }) = x.k.hnd(h).cloned() else { return Ok(None) };
    let p = match ends(x, h).unwrap() {
        Ok((_, w)) => w,
        Err(e) => return Ok(Some(x.err(e))),
    };
    if !alive(x.k, p, false) {
        return Ok(Some(x.err(232)));
    }
    let b = x.m.read_bytes(buf, n)?;
    let msg = x.k.named.get(&id).is_some_and(|n| n.msg);
    let q = Rc::make_mut(&mut x.k.pipes).get_mut(&p).unwrap();
    let to = mem::loc(mem::PIPES + p, q.gone + q.data.len() as u32);
    if msg {
        if q.cuts.is_empty() && !q.data.is_empty() {
            q.cuts.push(q.data.len() as u32);
        }
        q.cuts.push(n);
    }
    q.data.extend(b);
    x.sent(to, n, buf);
    x.k.wake(os::PIPE | p as u64, false);
    settle(x)?;
    kernel::io_done(x, o, done, n).map(Some)
}

/// 기다리던 일 가운데 이제 끝낼 수 있는 것을 끝낸다. 상대가 쓰거나, 찾아오거나, 닫을 때마다 부른다.
pub fn settle(x: &mut Ctx) -> Result<(), Stop> {
    let mut i = 0;
    while i < x.k.later.len() {
        let l = x.k.later[i].clone();
        let (status, bytes, from) = match l.job {
            Job::Join(id) => match x.k.named.get(&id).map(|n| n.line) {
                Some(Line::Open) => {
                    i += 1;
                    continue;
                }
                Some(Line::Joined) => (0, vec![], 0),
                _ => (0xc000_014b, vec![], 0),
            },
            Job::Watch(key, _, n) => match watch::take(x.k, key, n) {
                Some(b) => (0, b, 0),
                None if x.k.watches.contains_key(&key) => {
                    i += 1;
                    continue;
                }
                None => (0xc000_0120, vec![], 0),
            },
            Job::Read(p, _, n, msg) => match pull(x.k, p, n, msg) {
                Some((b, from, more)) => (if more { 0x8000_0005 } else { 0 }, b, from),
                None if alive(x.k, p, true) => {
                    i += 1;
                    continue;
                }
                None => (0xc000_014b, vec![], 0),
            },
        };
        Rc::make_mut(&mut x.k.later).remove(i);
        finish(x, &l, status, bytes, from)?;
    }
    Ok(())
}
/// 결과를 그 프로그램의 메모리에 적고 이벤트를 켠다.
fn finish(x: &mut Ctx, l: &Later, status: u32, b: Vec<u8>, from: u32) -> Result<(), Stop> {
    let me = x.k.proc;
    if !x.k.threads.iter().any(|t| t.proc == l.proc && t.state != TState::Dead) {
        return Ok(());
    }
    x.k.visit(x.m, l.proc);
    if let Job::Read(p, buf, ..) = l.job {
        let _ = x.put(buf, &b, Origin::Copy(mem::loc(mem::PIPES + p, from)));
    }
    if let Job::Watch(_, buf, _) = l.job {
        let _ = x.put(buf, &b, Origin::Other);
    }
    let _ = super::kernel::over_put(x, l.over, status, b.len() as u32);
    let key = x.k.key(l.over);
    x.k.visit(x.m, me);
    x.k.wake(key, false);
    if let Some(o) = l.event {
        sched::set_event_obj(x, o, true);
    }
    if let Some((id, f)) = l.call {
        let e = match status {
            0 => 0,
            0x8000_0005 => 234,
            0xc000_0120 => 995,
            _ => 109,
        };
        let v = [e, b.len() as u64, x.k.widen(l.over)];
        if let Some(i) = x.k.threads.iter().position(|t| t.proc == l.proc && t.id == id) {
            sched::entrust(x, i, f, v);
        }
    }
    Ok(())
}
/// GetOverlappedResult: 끝났으면 몇 바이트인지, 아니면 기다린다
pub fn result(x: &mut Ctx) -> R {
    let (o, n, wait) = (x.a(1)?, x.a(2)?, x.a(3)?);
    let status = x.m.read(o, 4)?;
    if status == 0x103 {
        if wait == 0 {
            return Ok(x.err(996));
        }
        let key = x.k.key(o);
        return x.block(vec![key], INVALID);
    }
    let len = x.ptr(o + x.k.cell())?;
    x.put32(n, len)?;
    Ok(match status {
        0 => TRUE,
        0x8000_0005 => x.err(234),
        0xc000_014b => x.err(109),
        0xc000_0120 => x.err(995),
        0xc000_0011 => x.err(38),
        s if s < 0x1_0000 => x.err(s),
        _ => x.err(317),
    })
}
/// 이 손잡이로 걸어 둔 일을 그만둔다. over가 0이면 모두
pub fn cancel(x: &mut Ctx, h: u32, over: u32) -> Result<bool, Stop> {
    let me = x.k.proc;
    let (go, stay): (Vec<Later>, Vec<Later>) = x.k.later.iter().cloned().partition(|l| l.proc == me && l.handle == h && (over == 0 || l.over == over));
    if go.is_empty() {
        return Ok(false);
    }
    x.k.later = Rc::new(stay);
    for l in go {
        finish(x, &l, 0xc000_0120, vec![], 0)?;
    }
    Ok(true)
}

pub fn peek(x: &mut Ctx, h: u32) -> Result<Option<Result<(Vec<u8>, u32), u32>>, Stop> {
    let Some(Handle::Named { msg, .. }) = x.k.hnd(h).cloned() else { return Ok(None) };
    Ok(Some(match ends(x, h).unwrap() {
        Err(e) => Err(e),
        Ok((r, _)) => {
            let q = &x.k.pipes[&r];
            if q.data.is_empty() && !alive(x.k, r, true) {
                Err(109)
            } else {
                Ok((q.data.clone(), if msg { q.cuts.first().copied().unwrap_or(0) } else { 0 }))
            }
        }
    }))
}
fn wait_for<const W: bool>(x: &mut Ctx) -> R {
    let (path, ms) = (x.s::<W>(x.a(0)?)?, x.a(1)?);
    x.k.sweep();
    let Some(name) = pipe_name(&path) else { return Ok(x.err(2)) };
    let v: Vec<Line> = x.k.named.values().filter(|n| n.name == name).map(|n| n.line).collect();
    if v.is_empty() {
        return Ok(x.err(2));
    }
    if v.contains(&Line::Open) {
        x.k.me().deadline = None;
        return Ok(TRUE);
    }
    if x.timed_out() {
        x.k.me().deadline = None;
        return Ok(x.err(121));
    }
    x.block(vec![NAMED], if ms == 0 { 50 } else { ms })
}
fn set_state(x: &mut Ctx) -> R {
    let p = x.a(1)?;
    let mode = if p == 0 { None } else { Some(x.m.read(p, 4)?) };
    let h = x.a(0)?;
    let kind = match x.k.hnd(h) {
        Some(Handle::Named { id, .. }) => x.k.named.get(id).is_some_and(|n| n.msg),
        Some(Handle::Pipe(..)) => false,
        _ => return Ok(x.err(6)),
    };
    if mode.is_some_and(|m| m & !3 != 0 || m & 2 != 0 && !kind) {
        return Ok(x.err(87));
    }
    if let (Some(m), Some(Handle::Named { msg, quick, .. })) = (mode, x.k.hnd_mut(h)) {
        (*msg, *quick) = (m & 2 != 0, m & 1 != 0);
    }
    Ok(TRUE)
}
fn get_state(x: &mut Ctx) -> R {
    let Some(Handle::Named { id, msg, quick, .. }) = x.k.hnd(x.a(0)?).cloned() else { return Ok(x.err(6)) };
    let name = x.k.named.get(&id).map(|n| n.name.clone());
    let count = x.k.named.values().filter(|n| Some(&n.name) == name.as_ref()).count() as u32;
    for (i, v) in [(1, (msg as u32) << 1 | quick as u32), (2, count)] {
        if x.a(i)? != 0 {
            x.put32(x.a(i)?, v)?;
        }
    }
    Ok(TRUE)
}
fn info(x: &mut Ctx) -> R {
    let Some(Handle::Named { id, server, .. }) = x.k.hnd(x.a(0)?).cloned() else { return Ok(x.err(6)) };
    let Some(n) = x.k.named.get(&id).cloned() else { return Ok(x.err(233)) };
    for (i, v) in [(1, (n.msg as u32) << 2 | server as u32), (2, 4096), (3, 4096), (4, n.max)] {
        if x.a(i)? != 0 {
            x.put32(x.a(i)?, v)?;
        }
    }
    Ok(TRUE)
}
fn who(x: &mut Ctx, i: usize) -> R {
    let Some(Handle::Named { id, .. }) = x.k.hnd(x.a(0)?).cloned() else { return Ok(x.err(6)) };
    let Some(pid) = x.k.named.get(&id).map(|n| n.who[i]).filter(|p| *p != 0) else { return Ok(x.err(1168)) };
    x.put32(x.a(1)?, pid)?;
    Ok(TRUE)
}
impl Kernel {
    /// 서버가 닫은 통로를 치운다. 손님이 덜 읽은 것은 통로(Pipe)에 남아 있다.
    pub fn sweep(&mut self) {
        let live: Vec<u32> = self.opened().filter_map(|h| if let Handle::Named { id, server: true, .. } = h { Some(*id) } else { None }).collect();
        if self.named.keys().any(|k| !live.contains(k)) {
            Rc::make_mut(&mut self.named).retain(|k, _| live.contains(k));
        }
    }
}
/// 손잡이를 닫은 뒤: 상대가 끝을 보게 하고, 기다리던 일을 끝낸다.
pub fn closed(x: &mut Ctx) -> Result<(), Stop> {
    x.k.sweep();
    if x.k.later.is_empty() { Ok(()) } else { settle(x) }
}

pub const PIPES: &[Api] = apis! { "kernel32.dll";
    CreateNamedPipeA 8 create::<false>;
    CreateNamedPipeW 8 create::<true>;
    ConnectNamedPipe 2 connect;
    DisconnectNamedPipe 1 disconnect;
    WaitNamedPipeA 2 wait_for::<false>;
    WaitNamedPipeW 2 wait_for::<true>;
    SetNamedPipeHandleState 4 set_state;
    GetNamedPipeHandleStateA 7 get_state;
    GetNamedPipeHandleStateW 7 get_state;
    GetNamedPipeInfo 5 info;
    GetNamedPipeServerProcessId 2 |x| who(x, 0);
    GetNamedPipeClientProcessId 2 |x| who(x, 1);
    GetOverlappedResult 4 result;
    CancelIo 1 |x| { let h = x.a(0)?; cancel(x, h, 0)?; Ok(TRUE) };
    CancelIoEx 2 |x| { let (h, o) = (x.a(0)?, x.a(1)?); Ok(if cancel(x, h, o)? { TRUE } else { x.err(1168) }) };
};
