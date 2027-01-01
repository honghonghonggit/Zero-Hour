//! 브라우저와 주고받는 문. 글자와 JSON을 메모리에 놓고 길이를 알려 주는 단순한 약속만 쓴다.
use crate::machine::{Machine, Setup};
use crate::slice;
use crate::two::{self, Twin};
use crate::mem::loc;
use crate::win::{advapi, Input, Origin, Stop, DIR};
use std::cell::RefCell;
use std::fmt::Write;

#[derive(Default)]
struct App {
    m: Option<Machine>,
    /// "그때 막았다면"의 다른 한쪽
    other: Option<Machine>,
    /// 지금 m이 갈라져 나온 쪽인가
    alt: bool,
    /// 답을 바꿔 돌려 보는 중인 것과 지금 돌고 있는 세상
    twin: Option<(Twin, Option<(u32, Machine)>)>,
    out: Vec<u8>,
}
thread_local!(static APP: RefCell<App> = RefCell::default());

pub fn q(s: &str) -> String {
    let mut o = String::from("\"");
    for c in s.chars() {
        match c {
            '"' => o += "\\\"",
            '\\' => o += "\\\\",
            '\n' => o += "\\n",
            '\r' => o += "\\r",
            c if (c as u32) < 32 => {
                let _ = write!(o, "\\u{:04x}", c as u32);
            }
            c => o.push(c),
        }
    }
    o + "\""
}
fn hex(b: &[u8]) -> String {
    b.iter().map(|x| format!("{x:02x}")).collect()
}

fn reply(f: impl FnOnce(&mut Machine) -> Vec<u8>) -> *const u8 {
    APP.with_borrow_mut(|a| {
        a.out = match &mut a.m {
            Some(m) => f(m),
            None => b"null".to_vec(),
        };
        a.out.as_ptr()
    })
}

#[no_mangle]
pub extern "C" fn out_len() -> usize {
    APP.with_borrow(|a| a.out.len())
}
#[no_mangle]
pub extern "C" fn alloc(n: usize) -> *mut u8 {
    let mut v = Vec::<u8>::with_capacity(n);
    let p = v.as_mut_ptr();
    std::mem::forget(v);
    p
}
/// # Safety
/// alloc(n)이 준 자리를 n과 함께 한 번만 넘긴다.
unsafe fn take(p: *mut u8, n: usize) -> Vec<u8> {
    Vec::from_raw_parts(p, n, n)
}

/// 입력: [exe 길이][exe] 다음에 [이름 길이][이름][내용 길이][내용]이 반복된다. 첫 이름은 exe의 자리다.
#[no_mangle]
pub unsafe extern "C" fn boot(p: *mut u8, n: usize) -> *const u8 {
    let b = take(p, n);
    let mut i = 0;
    let mut part = || {
        let k = u32::from_le_bytes(b[i..i + 4].try_into().unwrap()) as usize;
        i += 4 + k;
        b[i - k..i].to_vec()
    };
    let exe = part();
    let exe_path = String::from_utf8(part()).unwrap();
    let count = u32::from_le_bytes(part().try_into().unwrap());
    let files = (0..count).map(|_| (String::from_utf8(part()).unwrap(), part())).collect();
    let size = part();
    let side = |i: usize| u32::from_le_bytes(size[i..i + 4].try_into().unwrap());
    let r = Machine::new(&exe, Setup { exe_path, files, screen: Some((side(0), side(4))), net: true, ..Default::default() });
    APP.with_borrow_mut(|a| {
        a.out = match &r {
            Ok(m) => format!("{{\"ok\":true,\"long\":{}}}", m.k.long).into_bytes(),
            Err(e) => format!("{{\"ok\":false,\"why\":{}}}", q(e)).into_bytes(),
        };
        (a.m, a.other, a.alt, a.twin) = (r.ok(), None, false, None);
        a.out.as_ptr()
    })
}
#[no_mangle]
pub extern "C" fn run(steps: f64) {
    reply(|m| {
        m.run(steps as u64);
        vec![]
    });
}
#[no_mangle]
pub extern "C" fn seek(n: f64) {
    reply(|m| {
        m.seek(n as u64);
        vec![]
    });
}
#[no_mangle]
pub extern "C" fn answer(v: u32) {
    reply(|m| {
        m.answer(v);
        vec![]
    });
}

/// 마우스나 글쇠. wait는 앞의 입력 뒤로 흐른 시간(ms)이다.
#[no_mangle]
pub extern "C" fn input(wait: u32, msg: u32, w: u32, l: u32) {
    reply(|m| {
        if wait > 0 {
            m.input(Input::Tick(wait));
        }
        if msg > 0 {
            m.input(Input::Msg(msg, w, l));
        }
        vec![]
    });
}
/// n번째 명령부터 원래 파일을 지키는 세상을 갈라내고 그쪽으로 간다. 원래 세상은 그대로 남는다.
#[no_mangle]
pub extern "C" fn branch(n: f64) {
    part(|m| m.guarded_from(n as u64));
}
/// 분석 중인지 묻는 말에 다르게 답하는 세상을 갈라내고 그쪽으로 간다.
#[no_mangle]
pub extern "C" fn mask(face: u32) {
    part(|m| m.disguised(face));
}
/// 언제나 원래 세상에서 갈라져 나온다.
fn part(f: impl FnOnce(&Machine) -> Machine) {
    APP.with_borrow_mut(|a| {
        let from = if a.alt { a.other.take() } else { a.m.take() };
        a.m = from.as_ref().map(f);
        (a.other, a.alt) = (from, true);
    });
}
/// 답을 바꿔 다시 돌려 견주기를 시작한다.
#[no_mangle]
pub extern "C" fn twin_open() {
    APP.with_borrow_mut(|a| {
        let real = if a.alt { &a.other } else { &a.m };
        a.twin = real.as_ref().map(|m| (Twin::new(m), None));
    });
}
#[no_mangle]
pub extern "C" fn twin_close() {
    APP.with_borrow_mut(|a| a.twin = None);
}
/// 조금 더 돌린다. 끝났으면 판정을, 아니면 지금 돌리는 얼굴을 준다.
#[no_mangle]
pub extern "C" fn twin_step(steps: f64) -> *const u8 {
    APP.with_borrow_mut(|a| {
        a.out = b"null".to_vec();
        let Some((t, now)) = &mut a.twin else { return a.out.as_ptr() };
        if let Some((bits, m)) = now {
            if !t.live(m, steps as u64) {
                t.learn(*bits, m);
                *now = None;
            }
        }
        if now.is_none() {
            match t.judge() {
                Ok(r) => {
                    let why: Vec<String> = r.why.iter().map(|w| w.0.to_string()).collect();
                    a.out = format!("{{\"verdict\":\"{:?}\",\"why\":[{}],\"alone\":{}}}", r.verdict, why.join(","), r.alone).into_bytes();
                    return a.out.as_ptr();
                }
                Err(bits) => *now = Some((bits, t.world(bits))),
            }
        }
        a.out = format!("{{\"bits\":{}}}", now.as_ref().unwrap().0).into_bytes();
        a.out.as_ptr()
    })
}
/// 두 세상을 오간다.
#[no_mangle]
pub extern "C" fn swap() {
    APP.with_borrow_mut(|a| {
        if a.other.is_some() {
            std::mem::swap(&mut a.m, &mut a.other);
            a.alt = !a.alt;
        }
    });
}
/// 갈라져 나온 세상을 steps만큼 돌리며 원래 세상에서 사람이 누른 것을 따라 누른다.
/// 더 할 일이 없거나, 원래 세상에서 답한 적 없는 알림창이 뜨면 0
#[no_mangle]
pub extern "C" fn follow(steps: f64) -> u32 {
    APP.with_borrow_mut(|a| {
        let end = a.other.as_ref().map_or(0, |m| m.frontier);
        let Some(m) = &mut a.m else { return 0 };
        if m.k.face != 0 {
            return two::more(m, end, steps as u64) as u32; // 판정할 때와 같은 데까지 보여 준다
        }
        m.run(steps as u64);
        (!m.unasked() && m.unattended()) as u32
    })
}
/// 창 목록
#[no_mangle]
pub extern "C" fn windows() -> *const u8 {
    reply(|m| {
        let (cursor, v) = m.windows();
        let w: Vec<String> = v
            .iter()
            .map(|w| format!("{{\"id\":{},\"x\":{},\"y\":{},\"w\":{},\"h\":{},\"front\":{},\"title\":{},\"print\":{}}}", w.id, w.x, w.y, w.w, w.h, w.front, q(&w.title), m.print(w)))
            .collect();
        format!("{{\"cursor\":{cursor},\"list\":[{}]}}", w.join(",")).into_bytes()
    })
}
/// i번째 창의 그림(RGBA)
#[no_mangle]
pub extern "C" fn pixels(i: usize) -> *const u8 {
    reply(|m| m.windows().1.get(i).map_or(vec![], |w| m.pixels(w)))
}

/// 지금 시점의 가짜 PC
#[no_mangle]
pub extern "C" fn state() -> *const u8 {
    reply(|m| {
        let k = &m.k;
        let mut s = format!("{{\"n\":{},\"frontier\":{},\"ms\":{},\"events\":{},", m.n, m.frontier, k.ms(m.n), k.events);
        let end = match &m.end {
            None => "null".into(),
            Some(Stop::Wait(d)) => format!("{{\"kind\":\"wait\",\"title\":{},\"text\":{},\"style\":{}}}", q(&d.title), q(&d.text), d.style),
            Some(Stop::Idle(t)) => format!("{{\"kind\":\"idle\",\"until\":{}}}", t.map_or("null".into(), |t| t.to_string())),
            Some(Stop::Exit(c)) => format!("{{\"kind\":\"exit\",\"code\":{}}}", *c as i32),
            Some(Stop::Crash(w)) => format!("{{\"kind\":\"crash\",\"text\":{}}}", q(w)),
            Some(Stop::Missing(w)) => format!("{{\"kind\":\"missing\",\"text\":{}}}", q(w)),
            Some(s) => unreachable!("{s:?}"),
        };
        let dialog = k.dialog.as_ref().map_or("null".into(), |(_, d)| format!("{{\"title\":{},\"text\":{},\"style\":{}}}", q(&d.title), q(&d.text), d.style));
        let _ = write!(s, "\"end\":{end},\"dialog\":{dialog},\"wallpaper\":{},\"out\":{},", k.wallpaper.as_ref().map_or("null".into(), |w| q(w)), q(&String::from_utf8_lossy(&k.out)));
        let files: Vec<String> = k
            .fs
            .values()
            .filter(|f| f.attr & DIR == 0)
            .map(|f| format!("{{\"path\":{},\"size\":{},\"ver\":{},\"id\":{}}}", q(&f.path), f.data.len(), f.ver, f.id))
            .collect();
        // 처음부터 있던 값은 빼고, 프로그램이 넣거나 바꾼 것만 보여 준다
        let first = advapi::factory();
        let reg: Vec<String> = k
            .reg
            .iter()
            .filter(|(k, r)| !r.0.ends_with('\\') && first.get(*k) != Some(*r))
            .map(|(_, r)| r)
            .map(|r| format!("{{\"path\":{},\"value\":{}}}", q(&r.0), q(&if matches!(r.1, 1 | 2 | 7) { advapi::text(&r.2) } else { hex(&r.2) })))
            .collect();
        let procs: Vec<String> = k
            .procs
            .iter()
            .map(|p| {
                let up = k.procs.iter().position(|q| q.pid == p.parent).map_or(-1, |i| i as i64);
                format!("{{\"path\":{},\"cmd\":{},\"up\":{up},\"born\":{},\"died\":{},\"exit\":{}}}", q(&p.path), q(&p.cmdline), p.born, p.died, p.exit.map_or("null".into(), |c| (c as i32).to_string()))
            })
            .collect();
        let _ = write!(s, "\"files\":[{}],\"reg\":[{}],\"procs\":[{}]}}", files.join(","), reg.join(","), procs.join(","));
        s.into_bytes()
    })
}

#[no_mangle]
pub extern "C" fn events(from: usize) -> *const u8 {
    reply(|m| {
        let v: Vec<String> = m
            .events
            .iter()
            .enumerate()
            .skip(from)
            .map(|(i, e)| {
                format!(
                    "{{\"i\":{i},\"n\":{},\"ms\":{},\"kind\":{},\"path\":{},\"detail\":{},\"len\":{},\"off\":{},\"file\":{},\"proc\":{}}}",
                    e.n, e.ms, q(e.kind), q(&e.path), q(&e.detail), e.len, e.off, e.file, e.proc
                )
            })
            .collect();
        format!("[{}]", v.join(",")).into_bytes()
    })
}

/// 지금 시점의 파일 내용
#[no_mangle]
pub unsafe extern "C" fn file(p: *mut u8, n: usize) -> *const u8 {
    let path = String::from_utf8(take(p, n)).unwrap();
    reply(|m| m.k.file(&path).map_or(vec![], |f| f.data.to_vec()))
}

/// 출처 하나하나로 가서, 태어난 직후의 실제 값을 꺼낸다.
fn sources(m: &mut Machine, v: &[slice::Source]) -> String {
    let mut out = vec![];
    for s in v {
        let kind = match &s.origin {
            _ if s.baked => "baked",
            Origin::File { .. } => "file",
            Origin::Random => "random",
            Origin::Clock => "clock",
            Origin::Net(_) => "net",
            _ => "other",
        };
        m.seek(s.n + 1);
        let value = match kind {
            "other" => String::new(),
            _ if s.addrs.is_empty() => format!("{:08x}", m.cpu.r[0]),
            _ => {
                let mut a = s.addrs.clone();
                a.sort_unstable();
                hex(&a.iter().take(64).filter_map(|a| m.peek(*a)).collect::<Vec<_>>())
            }
        };
        // 사람이 적어 둔 글자라면 그대로 보여 준다. C#의 글자는 두 바이트씩이라 한 칸씩 건너뛰어 있다
        let mut words: Vec<String> = vec![];
        if kind == "baked" {
            let mut a = s.addrs.clone();
            a.sort_unstable();
            for w in a[..a.len().min(256)].chunk_by(|x, y| y - x <= 2) {
                let t: Vec<u8> = w.iter().filter_map(|a| m.peek(*a)).collect();
                let t = t.strip_suffix(&[0]).unwrap_or(&t);
                if t.len() >= 6 && t.iter().all(|c| (32..127).contains(c)) && t.iter().filter(|c| c.is_ascii_alphanumeric()).count() * 2 > t.len() {
                    words.push(q(&String::from_utf8_lossy(t)));
                }
            }
        }
        let (path, off) = match &s.origin {
            Origin::File { path, off } => (path.as_str(), *off),
            Origin::Net(host) => (host.as_str(), 0),
            _ => ("", 0),
        };
        out.push(format!(
            "{{\"kind\":\"{kind}\",\"n\":{},\"ms\":{},\"proc\":{},\"api\":{},\"bytes\":{},\"value\":\"{value}\",\"words\":[{}],\"path\":{},\"off\":{off}}}",
            s.n, m.k.ms(m.n), m.k.proc, q(&s.api), s.addrs.len(), words.join(","), q(path)
        ));
    }
    out.join(",")
}
/// i번째 사건(파일 쓰기나 보내기)에 실린 내용이 어디서 왔는지 찾는다.
#[no_mangle]
pub extern "C" fn investigate(i: usize) -> *const u8 {
    reply(|m| {
        let Some(e) = m.events.get(i).cloned() else { return b"null".to_vec() };
        let here = m.n;
        let r = slice::investigate(m, e.n, loc(e.proc, e.buf), e.len);
        m.seek(e.n);
        let after = m.mem.read_bytes(e.buf, e.len.min(64)).unwrap_or_default();
        let before = m.k.file(&e.path).map_or(vec![], |f| f.data.iter().skip(e.off as usize).take(after.len()).copied().collect());
        let entropy = m.mem.read_bytes(e.buf, e.len).map_or(0.0, |b| bits(&b));
        let src = sources(m, &r.sources);
        let cipher = r.cipher.as_ref().map_or("null".into(), |c| {
            let from = sources(m, &c.from);
            format!(
                "{{\"n\":{},\"name\":{},\"open\":{},\"rsa\":{},\"api\":{},\"key\":\"{}\",\"from\":[{from}]}}",
                c.n, q(&c.name), c.open, c.rsa, q(&c.api), hex(&c.key[..c.key.len().min(64)])
            )
        });
        let mix = r.mix.as_ref().map_or("null".into(), |x| {
            m.seek(x.n);
            let a: Vec<String> = x.around.iter().map(|(p, t)| format!("[{p},{}]", q(t))).collect();
            format!("{{\"n\":{},\"ms\":{},\"eip\":{},\"func\":{},\"text\":{},\"name\":{},\"lines\":{},\"count\":{},\"proc\":{},\"around\":[{}]}}", x.n, m.k.ms(x.n), x.eip, x.func, q(&x.text), x.name.as_ref().map_or("null".into(), |s| q(s)), x.lines, x.count, x.proc, a.join(","))
        });
        m.seek(here);
        format!(
            "{{\"event\":{i},\"n\":{},\"ms\":{},\"path\":{},\"off\":{},\"len\":{},\"verdict\":\"{:?}\",\"mixed\":{:.3},\"indirect\":{},\"entropy\":{entropy:.2},\"before\":\"{}\",\"after\":\"{}\",\"walked\":{},\"skipped\":{},\"mix\":{mix},\"cipher\":{cipher},\"sources\":[{src}]}}",
            e.n, e.ms, q(&e.path), e.off, e.len, r.verdict, r.mixed, r.indirect, hex(&before), hex(&after), r.walked, r.skipped
        )
        .into_bytes()
    })
}

/// 포장이 풀린 사건의 이야기
#[no_mangle]
pub extern "C" fn unpacked(i: usize) -> *const u8 {
    reply(|m| {
        let Some(e) = m.events.get(i).filter(|e| e.kind == "풀림").cloned() else { return b"null".to_vec() };
        let here = m.n;
        let s = crate::unpack::story(m, e.n, &e.path, e.buf);
        m.seek(here);
        let Some(s) = s else { return b"null".to_vec() };
        let code = |v: &[(u32, String)]| v.iter().map(|(a, t)| format!("[{a},{}]", q(t))).collect::<Vec<_>>().join(",");
        let list = |v: &[String]| v.iter().take(400).map(|t| q(&t.chars().take(200).collect::<String>())).collect::<Vec<_>>().join(",");
        let map = |v: &[u8]| v.iter().map(|c| (b'0' + c) as char).collect::<String>();
        format!(
            "{{\"event\":{i},\"n\":{},\"apart\":{},\"first\":{},\"real\":{},\"packed\":{},\"fresh\":{},\"before\":[{}],\"after\":[{}],\"calls\":[{}],\"words\":[{}],\"maps\":[\"{}\",\"{}\"]}}",
            e.n, s.apart, s.first, s.real, s.packed, s.fresh, code(&s.before), code(&s.after), list(&s.calls), list(&s.words), map(&s.maps[0]), map(&s.maps[1])
        )
        .into_bytes()
    })
}

/// 바이트 하나에 든 정보량(0~8비트). 8에 가까우면 뒤죽박죽이다.
fn bits(b: &[u8]) -> f64 {
    let mut c = [0usize; 256];
    b.iter().for_each(|x| c[*x as usize] += 1);
    c.iter().filter(|x| **x > 0).map(|x| *x as f64 / b.len() as f64).map(|p| -p * p.log2()).sum()
}
