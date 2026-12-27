//! 가짜 인터넷. 진짜 인터넷으로 나가는 길은 이 본체 어디에도 없다. 이름을 물으면 연습용 주소(198.18.0.0/15)를 지어 주고,
//! 이으면 무엇이든 받아 주는 가짜 서버가 간단히 답한다. 무엇을 어디로 보냈는지가 모두 남는다.
//! 같은 컴퓨터 안(127.0.0.1)끼리 잇는 것은 정말로 오간다. 프로그램끼리 이 길로 열쇠를 건네도 거슬러 갈 수 있다.
//! 주소를 글자로 바꾸는 일 따위는 가짜 PC 안의 ws2_32.dll(guest/ws2_32.c)이 한다.
use super::*;
use crate::apis;
use crate::mem::{loc, PIPES};
use std::collections::BTreeMap;
use std::rc::Rc;

/// 소켓에 무슨 일이 있기를 기다리는 열쇠
pub const NET: u64 = 1 << 43;
/// 할 말이 없는 서버가 먼저 끊기까지(ms). 답을 영영 기다리느라 프로그램이 서지 않게 한다.
const QUIET: u64 = 5000;
/// 답 없는 컴퓨터에 잇기를 포기하기까지(ms)
const GIVE_UP: u64 = 21_000;
/// 이 컴퓨터의 주소. 192.168.0.10
const HOME: u32 = 0xc0a8_000a;
const AGAIN: u32 = 10035;

type Addr = (u32, u16);

#[derive(Clone, Debug, PartialEq)]
pub enum Link {
    None,
    /// 걸려 온 연결들
    Listen(Vec<u32>),
    /// 같은 컴퓨터의 다른 소켓
    Pair(u32),
    /// 가짜 서버
    Far(Server),
    /// 이으려 했지만 답이 없다
    Lost,
}
/// 답을 기다리는 겹친(overlapped) 읽기
#[derive(Clone, Copy, Debug, PartialEq)]
struct Later {
    proc: usize,
    buf: u32,
    len: u32,
    over: u32,
}
#[derive(Clone, Debug, PartialEq)]
pub struct Sock {
    tcp: bool,
    nonblock: bool,
    me: Addr,
    to: Addr,
    link: Link,
    inbox: Vec<u8>,
    /// UDP는 한 통씩 온다. 길이와 보낸 이
    mail: Vec<(u32, Addr)>,
    /// 지금까지 꺼내 간 바이트 수
    gone: u32,
    /// 이번 답을 이미 적었다. 한 글자씩 받는 프로그램이 기록을 채우지 않게 답 하나에 한 번만 적는다
    noted: bool,
    /// 저쪽이 다 보냈다
    ended: bool,
    shut: bool,
    /// 마지막으로 말을 건 시각
    spoke: u64,
    /// WSAEventSelect: 이벤트와 알고 싶은 일
    tell: (u32, u32),
    told: u32,
    news: u32,
    opts: Rc<BTreeMap<(u32, u32), u32>>,
    later: Vec<Later>,
}
#[derive(Clone, Debug, PartialEq, Default)]
pub struct Server {
    /// 사람이 읽는 이름과 문 번호. example.com:80
    pub name: String,
    got: Vec<u8>,
    /// 메일 본문이나 파일을 받는 중
    bulk: bool,
    /// AUTH LOGIN 뒤에 올 이름과 비밀번호의 수
    auth: u8,
}

const READ: u32 = 1;
const WRITE: u32 = 2;
const ACCEPT: u32 = 8;
const CONNECT: u32 = 16;
const CLOSE: u32 = 32;

pub const HOST: &[Api] = apis! { "kernel32.dll";
    ZhLook 1 |x| { let s = x.s::<false>(x.a(0)?)?; Ok(look(x, &s)) };
    ZhSocket 2 |x| {
        let (af, ty) = (x.a(0)?, x.a(1)?);
        if af != 2 { return no(x, 10047); }
        if !(1..=2).contains(&ty) { return no(x, if ty == 3 { 10013 } else { 10044 }); }
        let i = new(x.k, ty == 1);
        Ok(x.k.open(Handle::Sock(i)))
    };
    ZhNetOn 0 |x| Ok(x.k.net as u32);
    ZhNetWait 0 |x| wait(x);
};
pub const PING: &[Api] = apis! { "iphlpapi.dll"; IcmpCreateFile 0 |x| Ok(x.k.open(Handle::Crypt)); IcmpCloseHandle 1 |x| { let h = x.a(0)?; x.k.close(h); Ok(TRUE) }; IcmpSendEcho 8 ping; };
/// 같은 함수들이 옛 윈도우에서는 다른 DLL에 있었다.
pub const PING_OLD: &[Api] = apis! { "icmp.dll"; IcmpCreateFile 0 |x| Ok(x.k.open(Handle::Crypt)); IcmpCloseHandle 1 |x| { let h = x.a(0)?; x.k.close(h); Ok(TRUE) }; IcmpSendEcho 8 ping; };
pub const WS2: &[Api] = apis! { "ws2_32.dll";
    closesocket 1 |x| { let h = x.a(0)?; if id(x, 0)?.is_none() { return no(x, 10038); } x.k.close(h); Ok(0) };
    bind 3 bind;
    listen 2 listen;
    accept 3 accept;
    connect 3 connect;
    send 4 |x| { let (p, n) = (x.a(1)?, x.a(2)?); let Some(i) = id(x, 0)? else { return no(x, 10038) }; send(x, i, p, n, None) };
    sendto 6 |x| { let (p, n, a) = (x.a(1)?, x.a(2)?, x.a(4)?); let Some(i) = id(x, 0)? else { return no(x, 10038) }; let to = if a == 0 { None } else { Some(addr(x, a)?) }; send(x, i, p, n, to) };
    recv 4 |x| { let (p, n, f) = (x.a(1)?, x.a(2)?, x.a(3)?); let Some(i) = id(x, 0)? else { return no(x, 10038) }; recv(x, i, p, n, f, 0, 0) };
    recvfrom 6 |x| { let (p, n, f, a, l) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?); let Some(i) = id(x, 0)? else { return no(x, 10038) }; recv(x, i, p, n, f, a, l) };
    shutdown 2 |x| {
        let Some(i) = id(x, 0)? else { return no(x, 10038) };
        let how = x.a(1)?;
        let s = x.k.sock(i);
        if matches!(s.link, Link::None | Link::Listen(_) | Link::Lost) { return no(x, 10057); }
        if how != 0 { s.shut = true; if let Link::Pair(j) = s.link { x.k.sock(j).ended = true; kick(x, j)?; } }
        Ok(0)
    };
    ioctlsocket 3 |x| {
        let Some(i) = id(x, 0)? else { return no(x, 10038) };
        let (c, p) = (x.a(1)?, x.a(2)?);
        match c {
            0x8004_667e => x.k.sock(i).nonblock = x.m.read(p, 4)? != 0,
            0x4004_667f => { let s = x.k.sock(i); let n = s.mail.first().map_or(s.inbox.len() as u32, |m| m.0); x.put32(p, n)? }
            0x4004_7307 => x.put32(p, 1)?,
            _ => return no(x, 10022),
        }
        Ok(0)
    };
    setsockopt 5 |x| {
        let Some(i) = id(x, 0)? else { return no(x, 10038) };
        let (l, o, p, n) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
        let v = if p == 0 { 0 } else { x.m.read(p, if n >= 4 { 4 } else { 1 })? };
        Rc::make_mut(&mut x.k.sock(i).opts).insert((l, o), v);
        Ok(0)
    };
    getsockopt 5 |x| {
        let Some(i) = id(x, 0)? else { return no(x, 10038) };
        let (l, o, p, n) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
        let s = x.k.sock(i);
        let v = match (l, o) {
            (0xffff, 0x1007) => 0,
            (0xffff, 0x1008) => 2 - s.tcp as u32,
            (0xffff, 2) => matches!(s.link, Link::Listen(_)) as u32,
            (0xffff, 0x1001 | 0x1002) => s.opts.get(&(l, o)).copied().unwrap_or(65536),
            _ => s.opts.get(&(l, o)).copied().unwrap_or(0),
        };
        if x.m.read(n, 4)? < 4 { x.put(p, &[v as u8], Origin::Other)?; x.put32(n, 1)?; } else { x.put32(p, v)?; x.put32(n, 4)?; }
        Ok(0)
    };
    getsockname 3 |x| { let Some(i) = id(x, 0)? else { return no(x, 10038) }; let a = x.k.sock(i).me; if a.1 == 0 { return no(x, 10022); } let (p, n) = (x.a(1)?, x.a(2)?); tell_addr(x, p, n, a)?; Ok(0) };
    getpeername 3 |x| { let Some(i) = id(x, 0)? else { return no(x, 10038) }; let a = x.k.sock(i).to; if a.1 == 0 { return no(x, 10057); } let (p, n) = (x.a(1)?, x.a(2)?); tell_addr(x, p, n, a)?; Ok(0) };
    select 5 select;
    WSAPoll 3 poll;
    WSASend 7 |x| { let (v, n, got, over) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(5)?); send_all(x, v, n, None, got, over) };
    WSASendTo 9 |x| { let (v, n, got, a, over) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(5)?, x.a(7)?); let to = if a == 0 { None } else { Some(addr(x, a)?) }; send_all(x, v, n, to, got, over) };
    WSARecv 7 |x| { let (fl, over) = (x.a(4)?, x.a(5)?); recv_all(x, fl, 0, 0, over) };
    WSARecvFrom 9 |x| { let (fl, a, l, over) = (x.a(4)?, x.a(5)?, x.a(6)?, x.a(7)?); recv_all(x, fl, a, l, over) };
    WSAGetOverlappedResult 5 |x| {
        let Some(i) = id(x, 0)? else { x.err(10038); return Ok(FALSE) };
        let (o, n, wait, f) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
        if x.m.read(o, 4)? == 0x103 {
            if wait == 0 { return Ok(x.err(996)); }
            return x.block(vec![NET | i as u64], INVALID);
        }
        let v = x.ptr(o + x.k.cell())?;
        x.put32(n, v)?;
        x.put32(f, 0)?;
        Ok(TRUE)
    };
    WSAIoctl 9 |x| {
        // 부가 함수(ConnectEx 따위)는 없다고 한다. 프로그램은 보통 함수로 돌아간다.
        let (c, got) = (x.a(1)?, x.a(6)?);
        if got != 0 { x.put32(got, 0)?; }
        if c == 0x9800_0004 { Ok(0) } else if c == 0x8004_667e { let p = x.a(2)?; let v = x.m.read(p, 4)? != 0; let Some(i) = id(x, 0)? else { return no(x, 10038) }; x.k.sock(i).nonblock = v; Ok(0) } else { no(x, 10045) }
    };
    WSAEventSelect 3 |x| {
        let Some(i) = id(x, 0)? else { return no(x, 10038) };
        let e = x.k.obj_of(x.a(1)?).unwrap_or(0);
        let mask = x.a(2)?;
        let s = x.k.sock(i);
        (s.tell, s.told, s.nonblock) = ((e, mask), 0, true);
        kick(x, i)?;
        Ok(0)
    };
    WSAEnumNetworkEvents 3 |x| {
        let Some(i) = id(x, 0)? else { return no(x, 10038) };
        let (e, p) = (x.a(1)?, x.a(2)?);
        let (n, lost) = (std::mem::take(&mut x.k.sock(i).news), x.k.sock(i).link == Link::Lost);
        let mut b = [0; 44];
        b[..4].copy_from_slice(&n.to_le_bytes());
        if lost { b[4 + 4 * 4..][..4].copy_from_slice(&10060u32.to_le_bytes()); }
        x.put(p, &b, Origin::Other)?;
        if e != 0 { sched::set_event_of(x, e, false); }
        Ok(0)
    };
};

/// 살아 있는지 묻는다(핑).
fn ping(x: &mut Ctx) -> R {
    let (ip, from, n, to, room) = (x.a(1)?.swap_bytes(), x.a(2)?, x.a(3)?, x.a(5)?, x.a(6)?);
    let name = x.k.host(ip);
    if !mine(ip) {
        x.event_io("보냄", &name, format!("살아 있는지 확인(핑), {n}바이트"), from, n, 0);
        if !x.k.net || near(ip) {
            return Ok(x.err(11010)); // 시간이 다 되도록 답이 없다
        }
    }
    let size = x.k.pick((28, 40));
    if room < size + n {
        return Ok(x.err(122));
    }
    let head = [ip.swap_bytes(), 0, !mine(ip) as u32 * 12, n, to + size, 128, 0];
    let b = x.m.read_bytes(from, n)?;
    x.lay(to, "ddddpdp", &head)?;
    x.put(to + size, &b, Origin::Copy(from as u64))?;
    Ok(1)
}
/// 시간이 지나면 저절로 생기는 일(말 없는 서버가 끊음, 끝내 이어지지 않음)을 처리하고, 다음 일까지 남은 시간을 돌려준다.
fn wait(x: &mut Ctx) -> R {
    let mut t = INVALID;
    for i in x.k.socks.keys().copied().collect::<Vec<_>>() {
        if x.k.sock(i).tell.0 != 0 {
            kick(x, i)?;
            t = t.min(patience(x, i));
        }
    }
    Ok(t)
}

fn no(x: &mut Ctx, e: u32) -> R {
    x.err(e);
    Ok(INVALID)
}
fn id(x: &Ctx, i: u32) -> Result<Option<u32>, Stop> {
    Ok(match x.k.hnd(x.a(i)?) {
        Some(Handle::Sock(s)) => Some(*s),
        _ => None,
    })
}
fn addr(x: &Ctx, a: u32) -> Result<Addr, Stop> {
    let b = x.m.read_bytes(a, 8)?;
    Ok((u32::from_be_bytes([b[4], b[5], b[6], b[7]]), u16::from_be_bytes([b[2], b[3]])))
}
fn tell_addr(x: &mut Ctx, p: u32, len: u32, a: Addr) -> Result<(), Stop> {
    if p == 0 {
        return Ok(());
    }
    let mut b = vec![2, 0];
    b.extend(a.1.to_be_bytes());
    b.extend(a.0.to_be_bytes());
    b.extend([0; 8]);
    if len != 0 {
        b.truncate(x.m.read(len, 4)? as usize);
        x.put32(len, 16)?;
    }
    x.put(p, &b, Origin::Other)
}
pub fn dotted(ip: u32) -> String {
    let b = ip.to_be_bytes();
    format!("{}.{}.{}.{}", b[0], b[1], b[2], b[3])
}
/// 이 컴퓨터가 있는 집 안의 주소. 다른 컴퓨터는 없다.
fn near(ip: u32) -> bool {
    matches!(ip >> 24, 0 | 10 | 127 | 224..=255) || ip >> 16 == 0xc0a8 || ip >> 20 == 0xac1 || ip >> 16 == 0xa9fe
}
fn mine(ip: u32) -> bool {
    ip >> 24 == 127 || ip == HOME || ip == 0
}

impl Sock {
    /// 할 말이 없는 서버는 기다리다 끊는다.
    fn age(&mut self, now: u64) {
        self.ended |= matches!(self.link, Link::Far(_)) && now >= self.spoke + QUIET;
    }
    /// 밖에서 누가 걸어오기를 기다리는 중인가. 그런 프로그램은 멈춘 것이 아니라 쉬는 것이다.
    pub fn open_ended(&self) -> bool {
        matches!(self.link, Link::Listen(_)) || !self.tcp && self.me.1 != 0
    }
}
impl Kernel {
    fn sock(&mut self, i: u32) -> &mut Sock {
        Rc::make_mut(&mut self.socks).get_mut(&i).unwrap()
    }
    /// 주소에 붙인 이름. 이름을 물어본 적이 없으면 숫자 그대로
    fn host(&self, ip: u32) -> String {
        self.hosts.iter().find(|h| *h.1 == ip).map_or_else(|| dotted(ip), |h| h.0.clone())
    }
    /// 소켓을 쥔 손잡이가 모두 사라졌다.
    pub fn hang_up(&mut self, i: u32) {
        let Some(s) = Rc::make_mut(&mut self.socks).remove(&i) else { return };
        let others = match s.link {
            Link::Pair(j) => vec![j],
            Link::Listen(v) => v,
            _ => vec![],
        };
        for j in others {
            if let Some(o) = Rc::make_mut(&mut self.socks).get_mut(&j) {
                o.ended = true;
                let (e, mask) = o.tell;
                if mask & CLOSE != 0 {
                    o.news |= CLOSE;
                    o.told |= CLOSE;
                    signal(self, e);
                }
            }
            self.wake(NET | j as u64, false);
        }
    }
}
fn signal(k: &mut Kernel, e: u32) {
    if let Some(sched::Obj::Event { on, .. }) = Rc::make_mut(&mut k.objs).get_mut(&e) {
        *on = true;
        k.wake(sched::OBJ | e as u64, false);
    }
}
fn new(k: &mut Kernel, tcp: bool) -> u32 {
    k.next_obj += 1;
    let i = k.next_obj;
    let s = Sock { tcp, nonblock: false, me: (0, 0), to: (0, 0), link: Link::None, inbox: vec![], mail: vec![], gone: 0, noted: false, ended: false, shut: false, spoke: 0, tell: (0, 0), told: 0, news: 0, opts: Default::default(), later: vec![] };
    Rc::make_mut(&mut k.socks).insert(i, s);
    i
}

/// 이름의 주소. 없으면 0
fn look(x: &mut Ctx, name: &str) -> u32 {
    let low = name.trim_end_matches('.').to_lowercase();
    if low == "localhost" {
        return 0x7f00_0001;
    }
    if low.is_empty() || low == "zero-hour" {
        return HOME;
    }
    if !x.k.net || !low.contains('.') {
        x.event("인터넷", name, "주소를 물었지만 답이 없음".into());
        return 0;
    }
    if let Some(ip) = x.k.hosts.get(&low) {
        return *ip;
    }
    // 198.18.0.0/15는 시험용으로 비워 둔 주소라 진짜 컴퓨터를 가리킬 일이 없다.
    let mut h = low.bytes().fold(0x811c_9dc5u32, |h, b| (h ^ b as u32).wrapping_mul(0x0100_0193));
    let ip = loop {
        let ip = 0xc612_0000 | h & 0x1_ffff;
        if ip & 255 != 0 && ip & 255 != 255 && !x.k.hosts.values().any(|v| *v == ip) {
            break ip;
        }
        h = h.wrapping_mul(31).wrapping_add(7);
    };
    Rc::make_mut(&mut x.k.hosts).insert(low.clone(), ip);
    x.event("주소 찾기", &low, format!("가짜 주소 {}", dotted(ip)));
    ip
}
fn any_port(k: &mut Kernel) -> u16 {
    k.next_port = if k.next_port >= 65000 { 49152 } else { k.next_port + 1 };
    k.next_port
}

fn bind(x: &mut Ctx) -> R {
    let Some(i) = id(x, 0)? else { return no(x, 10038) };
    let (mut a, tcp) = (addr(x, x.a(1)?)?, x.k.sock(i).tcp);
    if !mine(a.0) {
        return no(x, 10049);
    }
    if x.k.sock(i).me.1 != 0 {
        return no(x, 10022);
    }
    if a.1 == 0 {
        a.1 = any_port(x.k);
    } else if x.k.socks.values().any(|s| s.tcp == tcp && s.me.1 == a.1 && !s.opts.contains_key(&(0xffff, 4))) {
        return no(x, 10048);
    }
    x.k.sock(i).me = a;
    Ok(0)
}
fn listen(x: &mut Ctx) -> R {
    let Some(i) = id(x, 0)? else { return no(x, 10038) };
    let s = x.k.sock(i);
    if s.me.1 == 0 {
        return no(x, 10022);
    }
    if s.link == Link::None {
        s.link = Link::Listen(vec![]);
        let (ip, port) = s.me;
        x.event("문 열기", &format!("{port}번 문"), if ip >> 24 == 127 { "이 컴퓨터 안에서 걸려 올 연결을 기다림" } else { "밖에서 걸려 올 연결을 기다림" }.into());
    }
    Ok(0)
}
fn accept(x: &mut Ctx) -> R {
    let Some(i) = id(x, 0)? else { return no(x, 10038) };
    let (p, n) = (x.a(1)?, x.a(2)?);
    let s = x.k.sock(i);
    let Link::Listen(q) = &mut s.link else { return no(x, 10022) };
    if q.is_empty() {
        return if s.nonblock { no(x, AGAIN) } else { x.block(vec![NET | i as u64], INVALID) };
    }
    let j = q.remove(0);
    s.told &= !ACCEPT;
    let to = x.k.sock(j).to;
    tell_addr(x, p, n, to)?;
    kick(x, i)?;
    Ok(x.k.open(Handle::Sock(j)))
}
fn connect(x: &mut Ctx) -> R {
    let Some(i) = id(x, 0)? else { return no(x, 10038) };
    let a = x.a(1)?;
    if x.m.read(a, 2)? != 2 {
        return no(x, 10047);
    }
    let to = addr(x, a)?;
    let now = x.ms();
    let port = any_port(x.k);
    let s = x.k.sock(i);
    if s.link == Link::Lost && s.nonblock {
        return no(x, 10037);
    }
    if s.link == Link::Lost {
        // 21초를 기다린 끝에 깨어났다
        if x.timed_out() {
            x.k.sock(i).link = Link::None;
            return no(x, 10060);
        }
        return x.block(vec![], GIVE_UP as u32);
    }
    if s.tcp && s.link != Link::None {
        return no(x, 10056);
    }
    if s.me.1 == 0 {
        s.me = (if mine(to.0) { to.0 } else { HOME }, port);
    }
    let (me, slow) = (s.me, s.nonblock);
    if !s.tcp {
        s.to = to;
        return Ok(0);
    }
    if mine(to.0) {
        let Some(j) = x.k.socks.iter().find(|(_, s)| s.me.1 == to.1 && matches!(s.link, Link::Listen(_))).map(|s| *s.0) else {
            return no(x, 10061);
        };
        // 저쪽 끝을 만들어 줄에 세운다. 손잡이는 accept할 때 생긴다.
        let n = new(x.k, true);
        let o = x.k.sock(n);
        (o.me, o.to, o.link) = (to, me, Link::Pair(i));
        let s = x.k.sock(i);
        (s.to, s.link) = (to, Link::Pair(n));
        if let Link::Listen(q) = &mut x.k.sock(j).link {
            q.push(n);
        }
        kick(x, j)?;
    } else {
        let name = format!("{}:{}", x.k.host(to.0), to.1);
        if !x.k.net {
            x.event("인터넷", &name, "이으려 했지만 막혀 있음".into());
            return no(x, 10051);
        }
        if near(to.0) {
            x.event("인터넷", &name, "같은 집 안의 다른 컴퓨터에 이으려 함. 그런 컴퓨터는 없음".into());
            let s = x.k.sock(i);
            (s.to, s.link, s.spoke) = (to, Link::Lost, now);
            return if slow { no(x, AGAIN) } else { x.block(vec![], GIVE_UP as u32) };
        }
        x.event("연결", &name, String::new());
        let hello: &[u8] = match to.1 {
            25 | 587 | 2525 => b"220 mail.zero-hour.example ESMTP\r\n",
            21 => b"220 Zero-Hour FTP\r\n",
            110 => b"+OK Zero-Hour POP3\r\n",
            _ => b"",
        };
        let s = x.k.sock(i);
        (s.to, s.spoke, s.inbox) = (to, now, hello.to_vec());
        s.link = Link::Far(Server { name, ..Default::default() });
    }
    kick(x, i)?;
    if slow { no(x, AGAIN) } else { Ok(0) }
}

/// 보낸다. to는 UDP에서 받을 곳
fn send(x: &mut Ctx, i: u32, p: u32, n: u32, to: Option<Addr>) -> R {
    let now = x.ms();
    let port = any_port(x.k);
    let s = x.k.sock(i);
    if s.shut {
        return no(x, 10058);
    }
    let b = x.m.read_bytes(p, n)?;
    if !s.tcp {
        let to = to.unwrap_or(s.to);
        if to.1 == 0 {
            return no(x, 10057);
        }
        if s.me.1 == 0 {
            s.me = (HOME, port);
        }
        let me = s.me;
        (s.spoke, s.noted) = (now, false);
        if mine(to.0) {
            let hit = x.k.socks.iter().find(|(_, s)| !s.tcp && s.me.1 == to.1).map(|s| *s.0);
            if let Some(j) = hit {
                drop_in(x, j, p, &b);
                x.k.sock(j).mail.push((n, (if to.0 >> 24 == 127 { to.0 } else { me.0 }, me.1)));
                kick(x, j)?;
            }
            return Ok(n);
        }
        let name = format!("{}:{}", x.k.host(to.0), to.1);
        if !x.k.net {
            x.event("인터넷", &name, "이으려 했지만 막혀 있음".into());
            return no(x, 10051);
        }
        x.event_io("보냄", &name, format!("{n}바이트 (UDP)"), p, n, 0);
        if to.1 == 53 {
            if let Some(r) = dns(x, &b) {
                let s = x.k.sock(i);
                s.mail.push((r.len() as u32, to));
                s.inbox.extend(r);
                kick(x, i)?;
            }
        }
        return Ok(n);
    }
    match s.link.clone() {
        Link::Pair(j) => {
            if !x.k.socks.contains_key(&j) {
                return no(x, 10054);
            }
            drop_in(x, j, p, &b);
            kick(x, j)?;
        }
        Link::Far(mut f) => {
            if s.ended {
                return no(x, 10053);
            }
            let (r, end) = f.hear(&b, s.to);
            let what = f.what(&b);
            (s.spoke, s.ended, s.noted) = (now, end, false);
            s.inbox.extend(&r);
            let name = f.name.clone();
            s.link = Link::Far(f);
            x.event_io("보냄", &name, what, p, n, 0);
            kick(x, i)?;
        }
        _ => return no(x, 10057),
    }
    Ok(n)
}
/// 같은 컴퓨터의 소켓에 넣는다. 어디서 온 바이트인지 이어 둔다.
fn drop_in(x: &mut Ctx, j: u32, p: u32, b: &[u8]) {
    let s = x.k.sock(j);
    let at = s.gone + s.inbox.len() as u32;
    s.inbox.extend(b);
    x.sent(loc(PIPES + j, at), b.len() as u32, p);
}
/// 여러 토막으로 나눈 자료(WSABUF)의 k번째: 길이와 자리
fn part(x: &Ctx, v: u32, k: u32) -> Result<(u32, u32), Stop> {
    let b = x.look(v + 2 * x.k.cell() * k, "dp")?;
    Ok((b[0], b[1]))
}
fn send_all(x: &mut Ctx, v: u32, count: u32, to: Option<Addr>, got: u32, over: u32) -> R {
    let Some(i) = id(x, 0)? else { return no(x, 10038) };
    let mut all = 0;
    for k in 0..count {
        let (n, p) = part(x, v, k)?;
        let r = send(x, i, p, n, to)?;
        if r == INVALID {
            return Ok(INVALID);
        }
        all += r;
    }
    finish(x, over, got, all)?;
    Ok(0)
}
/// 겹친 입출력의 끝을 알린다.
fn finish(x: &mut Ctx, over: u32, got: u32, n: u32) -> Result<(), Stop> {
    if got != 0 {
        x.put32(got, n)?;
    }
    if over != 0 {
        super::kernel::over_put(x, over, 0, n)?;
        let h = super::kernel::over_event(x, over)?;
        sched::set_event_of(x, h, true);
    }
    Ok(())
}

/// 받을 것이 있으면 꺼낸다. 끝났으면 0, 아직 없으면 None
fn take(x: &mut Ctx, i: u32, p: u32, n: u32, peek: bool, from: u32, flen: u32) -> Result<Option<u32>, Stop> {
    let now = x.ms();
    let s = x.k.sock(i);
    s.age(now);
    if s.inbox.is_empty() && s.mail.is_empty() {
        return Ok(if s.ended && s.tcp { Some(0) } else { None });
    }
    let whole = s.mail.first().map_or(s.inbox.len() as u32, |m| m.0);
    let k = whole.min(n);
    let who = s.mail.first().map_or(s.to, |m| m.1);
    let b = s.inbox[..k as usize].to_vec();
    let at = s.gone;
    let origin = match &s.link {
        Link::Far(f) => Origin::Net(f.name.clone()),
        _ if !s.tcp && !mine(who.0) => Origin::Net(dotted(who.0)),
        _ => Origin::Copy(loc(PIPES + i, at)),
    };
    if !peek {
        // UDP는 한 통을 다 못 담으면 나머지를 버린다.
        let eat = if s.mail.is_empty() { k } else { s.mail.remove(0).0 };
        s.inbox.drain(..eat as usize);
        s.gone += eat;
        s.told &= !READ;
    }
    if let Origin::Net(name) = &origin {
        if !peek && !std::mem::replace(&mut x.k.sock(i).noted, true) {
            x.event_io("받음", &name.clone(), format!("{whole}바이트"), p, k, 0);
        }
    }
    x.put(p, &b, origin)?;
    if from != 0 {
        tell_addr(x, from, flen, who)?;
    }
    if !peek {
        kick(x, i)?;
    }
    Ok(Some(k | if k < whole && !x.k.sock(i).tcp { CUT } else { 0 }))
}
/// 한 통이 다 안 들어갔다는 표시
const CUT: u32 = 1 << 31;
fn recv(x: &mut Ctx, i: u32, p: u32, n: u32, flags: u32, from: u32, flen: u32) -> R {
    let s = x.k.sock(i);
    if s.tcp && matches!(s.link, Link::None | Link::Listen(_) | Link::Lost) {
        return no(x, 10057);
    }
    if !s.tcp && s.me.1 == 0 {
        return no(x, 10022);
    }
    if let Some(k) = take(x, i, p, n, flags & 2 != 0, from, flen)? {
        return if k & CUT != 0 { no(x, 10040) } else { Ok(k) };
    }
    if x.k.sock(i).nonblock {
        return no(x, AGAIN);
    }
    if x.timed_out() {
        return no(x, 10060);
    }
    let t = patience(x, i);
    let own = x.k.sock(i).opts.get(&(0xffff, 0x1006)).copied().filter(|t| *t > 0).unwrap_or(INVALID);
    x.block(vec![NET | i as u64], own.min(t))
}
/// 가짜 서버가 먼저 끊을 때까지 남은 시간. 그런 일이 없으면 INVALID
fn patience(x: &mut Ctx, i: u32) -> u32 {
    let now = x.ms();
    let s = x.k.sock(i);
    match s.link {
        Link::Far(_) if !s.ended => (s.spoke + QUIET).saturating_sub(now).max(1) as u32,
        Link::Lost if now < s.spoke + GIVE_UP => (s.spoke + GIVE_UP - now) as u32,
        _ => INVALID,
    }
}
fn recv_all(x: &mut Ctx, fl: u32, from: u32, flen: u32, over: u32) -> R {
    let Some(i) = id(x, 0)? else { return no(x, 10038) };
    let (v, count, got) = (x.a(1)?, x.a(2)?, x.a(3)?);
    let flags = if fl == 0 { 0 } else { x.m.read(fl, 4)? };
    let mut all = 0;
    for k in 0..count {
        let (n, p) = part(x, v, k)?;
        if k > 0 && x.k.sock(i).inbox.is_empty() {
            break;
        }
        if k == 0 && over != 0 {
            let r = take(x, i, p, n, flags & 2 != 0, from, flen)?;
            let Some(r) = r else {
                super::kernel::over_put(x, over, 0x103, 0)?;
                let proc = x.k.proc;
                x.k.sock(i).later.push(Later { proc, buf: p, len: n, over });
                return no(x, 997);
            };
            all += r & !CUT;
            continue;
        }
        let r = recv(x, i, p, n, flags, from, flen)?;
        if r == INVALID {
            return Ok(INVALID);
        }
        all += r;
        if r < n {
            break;
        }
    }
    if fl != 0 {
        x.put32(fl, 0)?;
    }
    finish(x, over, got, all)?;
    Ok(0)
}

/// 소켓에 일이 생겼다. 기다리던 스레드를 깨우고, 이벤트를 켜고, 맡겨 둔 읽기를 채운다.
fn kick(x: &mut Ctx, i: u32) -> Result<(), Stop> {
    let me = x.k.proc;
    while let Some(w) = x.k.sock(i).later.first().copied() {
        x.k.visit(x.m, w.proc);
        let r = take_quiet(x, i, w.buf, w.len);
        if let Ok(Some(n)) = r {
            x.k.sock(i).later.remove(0);
            finish(x, w.over, 0, n)?;
        }
        x.k.visit(x.m, me);
        if r?.is_none() {
            break;
        }
    }
    let now = x.ms();
    let s = x.k.sock(i);
    s.age(now);
    let lost = s.link == Link::Lost && now >= s.spoke + GIVE_UP;
    let on = |b: bool, v: u32| if b { v } else { 0 };
    let linked = matches!(s.link, Link::Pair(_) | Link::Far(_));
    let is = on(!s.inbox.is_empty() || !s.mail.is_empty(), READ) | on(linked || !s.tcp, WRITE) | on(linked && s.tcp || lost, CONNECT) | on(matches!(&s.link, Link::Listen(q) if !q.is_empty()), ACCEPT) | on(s.ended && s.inbox.is_empty(), CLOSE);
    let fresh = is & s.tell.1 & !s.told;
    s.told |= fresh;
    s.news |= fresh;
    let e = s.tell.0;
    if fresh != 0 {
        signal(x.k, e);
    }
    x.k.wake(NET | i as u64, false);
    Ok(())
}
fn take_quiet(x: &mut Ctx, i: u32, p: u32, n: u32) -> Result<Option<u32>, Stop> {
    let was = std::mem::take(&mut x.k.sock(i).later); // take가 다시 kick을 부른다
    let r = take(x, i, p, n, false, 0, 0);
    x.k.sock(i).later = was;
    r
}

/// 지금 읽을 수 있는가, 쓸 수 있는가, 잘못됐는가
fn ready(x: &mut Ctx, i: u32) -> (bool, bool, bool) {
    let now = x.ms();
    let s = x.k.sock(i);
    s.age(now);
    let queue = matches!(&s.link, Link::Listen(q) if !q.is_empty());
    (queue || !s.inbox.is_empty() || !s.mail.is_empty() || s.ended && s.tcp, !s.tcp || matches!(s.link, Link::Pair(_) | Link::Far(_)), s.link == Link::Lost && now >= s.spoke + GIVE_UP)
}
fn select(x: &mut Ctx) -> R {
    let sets = [x.a(1)?, x.a(2)?, x.a(3)?];
    let mut hits = vec![];
    let (mut keys, mut wait, mut count) = (vec![], INVALID, 0);
    for (k, a) in sets.iter().enumerate() {
        let mut v = vec![];
        for j in 0..if *a == 0 { 0 } else { x.m.read(*a, 4)?.min(64) } {
            let h = x.ptr(a + x.k.cell() * (1 + j))?;
            let Some(Handle::Sock(i)) = x.k.hnd(h).cloned() else { return no(x, 10038) };
            let r = ready(x, i);
            if [r.0, r.1, r.2][k] {
                v.push(h);
            }
            keys.push(NET | i as u64);
            wait = wait.min(patience(x, i));
        }
        count += v.len();
        hits.push(v);
    }
    let t = x.a(4)?;
    let own = if t == 0 { INVALID } else { x.m.read(t, 4)?.saturating_mul(1000).saturating_add(x.m.read(t + 4, 4)? / 1000) };
    // 서버가 끊을 때까지만 자고 다시 본다. 제 시간이 남았으면 이어서 잔다.
    if count == 0 && own > 0 && !(x.timed_out() && own <= wait) {
        if keys.is_empty() {
            return no(x, 10022);
        }
        x.k.me().deadline = x.k.me().deadline.filter(|_| !x.timed_out());
        return x.block(keys, own.min(wait));
    }
    for (a, v) in sets.iter().zip(&hits).filter(|s| *s.0 != 0) {
        let mut b = (v.len() as u32).to_le_bytes().to_vec();
        b.resize(x.k.cell() as usize, 0);
        v.iter().for_each(|h| b.extend(x.k.cell_bytes(*h)));
        x.put(*a, &b, Origin::Other)?;
    }
    Ok(count as u32)
}
fn poll(x: &mut Ctx) -> R {
    let (a, n, t) = (x.a(0)?, x.a(1)?, x.a(2)?);
    let (mut keys, mut wait, mut count, mut out) = (vec![], INVALID, 0, vec![]);
    let w = x.k.cell();
    for j in 0..n {
        let v = x.look(a + 2 * w * j, "pww")?;
        let (h, want) = (v[0], v[1]);
        let Some(Handle::Sock(i)) = x.k.hnd(h).cloned() else {
            out.push(4u16);
            count += 1;
            continue;
        };
        let r = ready(x, i);
        let ended = x.k.sock(i).ended && x.k.sock(i).inbox.is_empty();
        let v = if r.0 { 0x100 & want } else { 0 } | if r.1 { 0x10 & want } else { 0 } | if ended { 2 } else { 0 };
        count += (v != 0) as u32;
        out.push(v as u16);
        keys.push(NET | i as u64);
        wait = wait.min(patience(x, i));
    }
    if count == 0 && t != 0 && !(x.timed_out() && t <= wait) {
        x.k.me().deadline = x.k.me().deadline.filter(|_| !x.timed_out());
        return x.block(keys, t.min(wait));
    }
    for (j, v) in out.iter().enumerate() {
        x.put(a + 2 * w * j as u32 + w + 2, &v.to_le_bytes(), Origin::Other)?;
    }
    Ok(count)
}
/// 파일처럼 읽고 쓰는 프로그램도 있다.
pub fn file_io(x: &mut Ctx, i: u32, write: bool, p: u32, n: u32, done: u32, over: u32) -> R {
    let r = if write { send(x, i, p, n, None)? } else { recv(x, i, p, n, 0, 0, 0)? };
    if r == INVALID {
        return Ok(FALSE);
    }
    finish(x, over, done, r)?;
    Ok(TRUE)
}

// ---- 가짜 서버가 하는 말 ----

pub const PAGE: &str = "<!DOCTYPE html><html><head><title>Zero-Hour</title></head><body>This page comes from the Zero-Hour fake internet. Nothing left the fake PC.</body></html>\n";
impl Server {
    /// 이번에 보낸 것이 무엇인지 한 줄로
    fn what(&self, b: &[u8]) -> String {
        let line: String = b.iter().take(200).take_while(|c| **c >= 32 && **c < 127).map(|c| *c as char).collect();
        if http(b) || line.len() >= 4 && b.get(line.len()) == Some(&13) { format!("{line} ({}바이트)", b.len()) } else { format!("{}바이트", b.len()) }
    }
    /// 들은 말에 답한다. 둘째 값은 말을 마치고 끊는가
    fn hear(&mut self, b: &[u8], to: Addr) -> (Vec<u8>, bool) {
        let port = to.1;
        self.got.extend(b);
        let mut out = vec![];
        let mut end = false;
        if matches!(port, 25 | 587 | 2525 | 21 | 110) {
            loop {
                if self.bulk {
                    let Some(i) = find(&self.got, b"\r\n.\r\n") else { break };
                    self.got.drain(..i + 5);
                    self.bulk = false;
                    out.extend(b"250 OK\r\n");
                    continue;
                }
                let Some(i) = find(&self.got, b"\r\n") else { break };
                let line = String::from_utf8_lossy(&self.got[..i]).into_owned();
                self.got.drain(..i + 2);
                if self.auth > 0 {
                    self.auth -= 1;
                    out.extend(if self.auth > 0 { &b"334 UGFzc3dvcmQ6\r\n"[..] } else { b"235 ok\r\n" });
                    continue;
                }
                let word = line.split(' ').next().unwrap_or("").to_uppercase();
                let pasv = format!("227 Entering Passive Mode ({},78,33)", dotted(to.0).replace('.', ","));
                let say = match (port, word.as_str()) {
                    (_, "QUIT") => { end = true; if port == 110 { "+OK bye" } else { "221 bye" } }
                    (21, "USER") => "331 password please",
                    (21, "PASS") => "230 logged in",
                    (21, "PWD" | "XPWD") => "257 \"/\"",
                    (21, "TYPE" | "CWD" | "PORT" | "NOOP" | "MKD" | "OPTS" | "SITE") => "200 ok",
                    (21, "SYST") => "215 UNIX Type: L8",
                    // 자료가 오갈 두 번째 연결도 같은 서버의 아무 문이나 받아 준다
                    (21, "STOR" | "APPE" | "STOU") => "150 go ahead\r\n226 stored",
                    (21, "RETR" | "SIZE") => "550 no such file",
                    (21, "LIST" | "NLST") => "150 here\r\n226 done",
                    (21, "PASV") => &pasv,
                    (21, _) => "502 no",
                    (110, _) => "+OK",
                    (_, "EHLO") => "250-mail.zero-hour.example\r\n250-AUTH LOGIN PLAIN\r\n250 SIZE 35882577",
                    (_, "DATA") => { self.bulk = true; "354 go ahead" }
                    (_, "AUTH") if line.split(' ').count() < 3 => { self.auth = 2; "334 VXNlcm5hbWU6" }
                    (_, "AUTH") => "235 ok",
                    _ => "250 OK",
                };
                out.extend(say.bytes().chain(*b"\r\n"));
            }
            return (out, end);
        }
        while http(&self.got) {
            let Some(i) = find(&self.got, b"\r\n\r\n") else { break };
            let head = String::from_utf8_lossy(&self.got[..i]).to_lowercase();
            let field = |n: &str| head.lines().find_map(|l| l.strip_prefix(n)).map(|v| v.trim().to_string());
            let n = field("content-length:").and_then(|v| v.parse().ok()).unwrap_or(0usize);
            if self.got.len() < i + 4 + n {
                if head.contains("100-continue") && !self.bulk {
                    self.bulk = true;
                    out.extend(b"HTTP/1.1 100 Continue\r\n\r\n");
                }
                break;
            }
            if head.contains("transfer-encoding: chunked") {
                let Some(e) = find(&self.got, b"0\r\n\r\n") else { break };
                self.got.drain(..e + 5);
            } else {
                self.got.drain(..i + 4 + n);
            }
            self.bulk = false;
            let line = head.lines().next().unwrap_or("");
            end = field("connection:").is_some_and(|v| v == "close") || !line.ends_with("1.1");
            out.extend(format!("HTTP/1.1 200 OK\r\nServer: Zero-Hour\r\nContent-Type: text/html\r\nContent-Length: {}\r\nConnection: {}\r\n\r\n", PAGE.len(), if end { "close" } else { "keep-alive" }).bytes());
            if !line.starts_with("head ") {
                out.extend(PAGE.bytes());
            }
        }
        (out, end)
    }
}
fn http(b: &[u8]) -> bool {
    ["GET ", "POST ", "PUT ", "HEAD ", "OPTIONS ", "DELETE ", "PATCH "].iter().any(|m| b.starts_with(m.as_bytes()))
}
fn find(b: &[u8], what: &[u8]) -> Option<usize> {
    b.windows(what.len()).position(|w| w == what)
}
/// 이름을 묻는 편지(DNS)를 직접 써서 보내는 프로그램에도 답한다.
fn dns(x: &mut Ctx, b: &[u8]) -> Option<Vec<u8>> {
    let (mut i, mut name) = (12, String::new());
    while *b.get(i)? != 0 {
        let n = b[i] as usize;
        name += &String::from_utf8_lossy(b.get(i + 1..i + 1 + n)?);
        name.push('.');
        i += n + 1;
    }
    let kind = u16::from_be_bytes([*b.get(i + 1)?, *b.get(i + 2)?]);
    let ip = look(x, &name);
    let yes = kind == 1 && ip != 0;
    let mut r = b[..2].to_vec();
    r.extend([0x81, if ip == 0 { 0x83 } else { 0x80 }, 0, 1, 0, yes as u8, 0, 0, 0, 0]);
    r.extend(b.get(12..i + 5)?);
    if yes {
        r.extend([0xc0, 12, 0, 1, 0, 1, 0, 0, 0, 60, 0, 4]);
        r.extend(ip.to_be_bytes());
    }
    Some(r)
}
