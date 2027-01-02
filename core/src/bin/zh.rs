//! 명령줄에서 exe를 돌려 본다.
//!   zh run a.exe [명령 수 한도]
//!   zh events a.exe [한도]            사건까지 보여 준다
//!   zh gui a.exe 각본 결과이름 [작업폴더]   창 프로그램을 각본대로 만지고 화면을 찍는다
//!   zh trace a.exe [한도]             프로그램이 부른 윈도우 함수를 인자, 결과와 함께 적는다
//!   zh why a.exe [명령 수]             멈춘 까닭을 찾는다. 끝에서 그만큼 되감아 부른 함수와 스택을 적는다
//!   zh app a.exe 작업폴더 결과폴더 입력 한도 인자   진짜 프로그램 채점용(score/apps/run.py)
use std::path::Path;
use zero_hour::machine::*;
use zero_hour::win::{Input, Stop};

/// 진짜 폴더의 내용을 가짜 PC에 넣을 모양으로 읽는다.
/// ebp를 따라 올라가며 읽은 되돌아갈 자리들. 틀 포인터를 쓰는 프로그램에서만 맞는다.
fn frames(m: &Machine) -> Vec<u32> {
    let step = if m.cpu.long { 8 } else { 4 };
    let mut bp = m.cpu.r32(5);
    let mut out = vec![];
    while out.len() < 6 {
        let (Ok(up), Ok(ret)) = (m.mem.read(bp, 4), m.mem.read(bp.wrapping_add(step), 4)) else { break };
        out.push(ret);
        if up <= bp { break }
        bp = up;
    }
    out
}
fn read_dir(d: &Path, to: &str, deep: bool, files: &mut Vec<(String, Vec<u8>)>, dirs: &mut Vec<String>) {
    let mut v: Vec<_> = std::fs::read_dir(d).unwrap().map(|e| e.unwrap().path()).collect();
    v.sort();
    for p in v {
        let name = format!("{to}\\{}", p.file_name().unwrap().to_string_lossy());
        if p.is_file() {
            files.push((name, std::fs::read(&p).unwrap()));
        } else if deep {
            dirs.push(name.clone());
            read_dir(&p, &name, deep, files, dirs);
        }
    }
}

/// 방금 불린 함수의 i번째 인자(1부터). 64비트는 앞의 넷을 레지스터로 받고, 다섯째부터 스택의 0x28 자리에 놓인다.
fn arg(m: &Machine, i: u32) -> u32 {
    match (m.k.long, i) {
        (true, 1..=4) => m.cpu.r32([1, 2, 8, 9][i as usize - 1]),
        (true, _) => m.mem.read(m.cpu.r32(4) + 8 * i, 4).unwrap_or(0),
        _ => m.mem.read(m.cpu.r32(4) + 4 * i, 4).unwrap_or(0),
    }
}

/// 한 명령씩 가며, 프로그램이 제 모듈 바깥의 함수를 부르고 돌아오는 순간을 적는다.
fn trace(m: &mut Machine, limit: u64) {
    let mut names = std::collections::HashMap::new();
    let mut open: Vec<(u32, u32, String)> = vec![];
    let mut mods = 0;
    let show = |m: &Machine, v: u32| {
        let (a, w) = (m.mem.read_bytes(v, 24).unwrap_or_default(), v > 0x10000);
        let plain = |c: u8| (32..127).contains(&c);
        if w && a.len() == 24 && a[..3].iter().all(|c| plain(*c)) {
            format!("{v:x}\"{}\"", a.iter().take_while(|c| plain(**c)).map(|c| *c as char).collect::<String>())
        } else if w && a.len() == 24 && plain(a[0]) && a[1] == 0 && plain(a[2]) && a[3] == 0 {
            format!("{v:x}L\"{}\"", a.chunks(2).take_while(|c| plain(c[0]) && c[1] == 0).map(|c| c[0] as char).collect::<String>())
        } else {
            format!("{v:x}")
        }
    };
    while m.n < limit {
        if m.k.modules.len() != mods {
            mods = m.k.modules.len();
            for d in m.k.modules.iter().skip(1) {
                names.extend(d.exports.iter().filter_map(|(n, o)| Some((*d.ords.get(o)?, format!("{}!{n}", d.name.trim_end_matches(".dll"))))));
            }
        }
        m.run(1);
        if m.end.is_some() && !m.unattended() {
            break;
        }
        let (eip, esp) = (m.cpu.eip, m.cpu.r32(4));
        while let Some((back, at, name)) = open.last() {
            if eip == *back && esp > *at {
                println!("{:>9} {}= {:x}  {}", m.n, "  ".repeat(open.len()), m.cpu.r[0], name);
            } else if esp <= at.wrapping_add(0x4000) {
                break;
            }
            open.pop();
        }
        let api = eip.wrapping_sub(0x7a00_0000) / 16;
        let name = if eip % 16 == 0 && api < zero_hour::win::api_count() { zero_hour::win::api(api).map(|f| f.name.to_string()) } else { names.get(&eip).cloned() };
        let Some(name) = name else { continue };
        let back = m.mem.read(esp, 4).unwrap_or(0);
        let exe = &m.k.modules[0];
        if back.wrapping_sub(exe.base) >= exe.size {
            continue;
        }
        let args: Vec<String> = (1..7).map(|i| show(m, arg(m, i))).collect();
        println!("{:>9} {}{} {:x}: {}", m.n, "  ".repeat(open.len() + 1), name, back, args.join(" "));
        open.push((back, esp, name));
    }
}

/// 멈춘 자리에서 back개 명령만큼 되감아, 거기서부터 누가 어느 함수를 불렀는지와 멈춘 순간의 스택을 적는다.
fn why(m: &mut Machine, back: u64) {
    // ZH_END=번호: 멈춘 자리 대신 그 명령에서 멈춘 셈 친다
    let end = std::env::var("ZH_END").ok().and_then(|v| v.parse().ok()).unwrap_or(m.n);
    // ZH_DUMP="시작,길이,파일": 압축이 풀린 뒤의 메모리를 파일로 꺼내 역어셈블러로 본다
    if let Some((a, r)) = std::env::var("ZH_DUMP").ok().as_deref().and_then(|v| v.split_once(',')) {
        let (n, f) = r.split_once(',').expect("ZH_DUMP=시작,길이,파일");
        let (a, n) = (u32::from_str_radix(a, 16).unwrap(), u32::from_str_radix(n, 16).unwrap());
        let b: Vec<u8> = (a..a + n).map(|p| m.mem.read8(p).unwrap_or(0)).collect();
        std::fs::write(f, b).unwrap();
    }
    m.seek(end.saturating_sub(back));
    let mut names = std::collections::HashMap::new();
    for d in m.k.modules.iter() {
        names.extend(d.exports.iter().filter_map(|(n, o)| Some((*d.ords.get(o)?, n.clone()))));
    }
    let place = |m: &Machine, a: u32| m.k.modules.iter().find(|d| a.wrapping_sub(d.base) < d.size).map(|d| format!("{}+{:x}", d.name, a - d.base));
    let show = |m: &Machine, v: u32| {
        let b = m.mem.read_bytes(v, 40).unwrap_or_default();
        let plain = |c: &&u8| (32..127).contains(*c);
        let (a, w): (Vec<u8>, Vec<u8>) = (b.iter().take_while(plain).copied().collect(), b.iter().step_by(2).take_while(plain).copied().collect());
        if v > 0x10000 && a.len() > 2 { format!("\"{}\"", String::from_utf8_lossy(&a)) } else if v > 0x10000 && w.len() > 2 && b[1] == 0 { format!("L\"{}\"", String::from_utf8_lossy(&w)) } else { format!("{v:x}") }
    };
    // ZH_AT=주소,주소…  그 명령에 닿을 때마다 레지스터를 적는다
    let at: Vec<u32> = std::env::var("ZH_AT").unwrap_or_default().split(',').filter_map(|s| u32::from_str_radix(s, 16).ok()).collect();
    let mut open: Vec<(u32, String)> = vec![];
    while m.n < end {
        let (eip, esp) = (m.cpu.eip, m.cpu.r32(4));
        if at.contains(&eip) {
            println!("{:>9} @{eip:x} {:x?} [ebp-4]={:x} 틀 {:x?}", m.n, m.cpu.r, m.mem.read(m.cpu.r32(5).wrapping_sub(4), 4).unwrap_or(0), frames(m));
        }
        if let Some(i) = open.iter().rposition(|o| o.0 == eip) {
            println!("{:>9} {}= {:x}  {}", m.n, "  ".repeat(i.min(20)), m.cpu.r[0], open[i].1);
            open.truncate(i);
        }
        let api = eip.wrapping_sub(0x7a00_0000) / 16;
        let name = if eip % 16 != 0 || eip < 0x7a00_0000 { names.get(&eip).cloned() } else if api < zero_hour::win::api_count() { zero_hour::win::api(api).map(|f| f.name.to_string()) } else { m.k.missing.get((api - zero_hour::win::api_count()) as usize).map(|f| f.text() + " (없음)") };
        if let Some(name) = name {
            let from = m.mem.read(esp, 4).unwrap_or(0);
            let args: Vec<String> = (1..7).map(|i| show(m, arg(m, i))).collect();
            println!("{:>9} {}{name}({}) ← {}", m.n, "  ".repeat(open.len().min(20)), args.join(", "), place(m, from).unwrap_or(format!("{from:x}")));
            open.push((from, name));
        }
        let n = m.n + 1;
        m.seek(n);
    }
    // ZH_WHO=주소: 그 네 바이트를 마지막으로 바꾼 명령을 되감아 찾는다(값이 도로 같아진 적이 있으면 그 앞은 못 본다)
    if let Some(w) = std::env::var("ZH_WHO").ok().and_then(|v| u32::from_str_radix(&v, 16).ok()) {
        let last = m.mem.read(w, 4).ok();
        let mut step = 1000;
        let mut lo = end;
        while lo > 0 && m.mem.read(w, 4).ok() == last {
            lo = lo.saturating_sub(step);
            step *= 2;
            m.seek(lo);
        }
        let mut hi = lo + step / 2;
        while hi - lo > 1 {
            let mid = lo + (hi - lo) / 2;
            m.seek(mid);
            if m.mem.read(w, 4).ok() == last { hi = mid } else { lo = mid }
        }
        m.seek(lo);
        println!("바꾼 명령 {lo} 자리 {:x} {} 앞의 값 {:x?} 뒤의 값 {last:x?} 레지스터 {:x?}", m.cpu.eip, place(m, m.cpu.eip).unwrap_or_default(), m.mem.read(w, 4).ok(), m.cpu.r);
        m.seek(end);
    }
    // ZH_MODS: 무엇이 어디에 올라와 있는지
    if std::env::var("ZH_MODS").is_ok() {
        m.k.modules.iter().for_each(|d| println!("{:x} {:x} {}", d.base, d.size, d.path));
    }
    // ZH_MEM=주소:길이,…  멈춘 순간의 메모리를 적는다
    for s in std::env::var("ZH_MEM").unwrap_or_default().split(',') {
        let Some((a, n)) = s.split_once(':').and_then(|(a, n)| Some((u32::from_str_radix(a, 16).ok()?, u32::from_str_radix(n, 16).ok()?))) else { continue };
        println!("{a:x}: {:02x?}", m.mem.read_bytes(a, n).unwrap_or_default());
    }
    let r = m.cpu.r;
    println!("eip {:x} {} eax {:x} ecx {:x} edx {:x} ebx {:x} esp {:x} ebp {:x} esi {:x} edi {:x}", m.cpu.eip, place(m, m.cpu.eip).unwrap_or_default(), r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7]);
    for i in 0..400 {
        let v = m.mem.read((r[4] as u32).wrapping_add(4 * i), 4).unwrap_or(0);
        if let Some(p) = place(m, v) {
            let b = m.mem.read_bytes(v.wrapping_sub(7), 7).unwrap_or_default();
            // 부르는 명령 바로 뒤를 가리키는 값만 되돌아갈 자리로 친다
            if b.len() == 7 && (b[2] == 0xe8 || b[5] == 0xff || b[4] == 0xff || b[1] == 0xff || b[3] == 0xff || b[0] == 0xff) {
                println!("  스택 +{:<4x} {p}", 4 * i);
            }
        }
    }
}

/// 화면을 PPM으로 저장한다.
fn shot(m: &Machine, to: &str) {
    let mut b = format!("P6\n{} {}\n255\n", m.k.screen.0, m.k.screen.1).into_bytes();
    b.extend(m.screen());
    std::fs::write(to, b).unwrap();
}
/// 가짜 시간으로 ms만큼 돌린다. 할 일이 없으면 시간을 건너뛴다. 끝났으면 false.
fn spend(m: &mut Machine, ms: u64) -> bool {
    let until = m.k.ms(m.n) + ms;
    while m.k.ms(m.n) < until {
        m.run(200_000);
        match &m.end {
            None => {}
            Some(Stop::Wait(d)) => {
                eprintln!("[알림창] {} | {}", d.title, d.text);
                m.unattended();
            }
            Some(Stop::Idle(t)) => {
                let now = m.k.ms(m.n);
                m.input(Input::Tick(t.unwrap_or(until).min(until).saturating_sub(now).max(1) as u32));
            }
            _ => return false,
        }
    }
    true
}
/// 각본 한 줄: wait ms / click x y / dbl x y / right x y / drag x y x y / key 번호… / type 글자 / shot 이름 / list / tree
fn act(m: &mut Machine, line: &str, out: &str) -> bool {
    let w: Vec<&str> = line.split_whitespace().collect();
    let num = |i: usize| w.get(i).and_then(|s| s.strip_prefix("0x").map_or_else(|| s.parse().ok(), |h| u32::from_str_radix(h, 16).ok())).unwrap_or(0);
    let at = |i: usize| num(i) | num(i + 1) << 16;
    let mut send = |v: &[(u32, u32, u32)]| {
        v.iter().all(|&(a, b, c)| {
            m.input(Input::Msg(a, b, c));
            spend(m, 30)
        })
    };
    match w.first().copied().unwrap_or("") {
        "" | "#" => true,
        "wait" => spend(m, num(1) as u64),
        "move" => send(&[(0x200, 0, at(1))]),
        "click" => send(&[(0x200, 0, at(1)), (0x201, 0, at(1)), (0x202, 0, at(1))]),
        "dbl" => send(&[(0x200, 0, at(1)), (0x201, 0, at(1)), (0x202, 0, at(1)), (0x201, 0, at(1)), (0x202, 0, at(1))]),
        "right" => send(&[(0x200, 0, at(1)), (0x204, 0, at(1)), (0x205, 0, at(1))]),
        "drag" => {
            let mid = (num(1) + num(3)) / 2 | (num(2) + num(4)) / 2 << 16;
            send(&[(0x200, 0, at(1)), (0x201, 0, at(1)), (0x200, 0, mid), (0x200, 0, at(3)), (0x202, 0, at(3))])
        }
        "wheel" => send(&[(0x20a, num(3) << 16, at(1))]),
        "key" => {
            let down: Vec<_> = (1..w.len()).map(|i| (0x100, num(i), 0)).collect();
            let up: Vec<_> = (1..w.len()).rev().map(|i| (0x101, num(i), 0)).collect();
            send(&down) && send(&up)
        }
        "type" => line[5..].encode_utf16().all(|c| match c as u8 {
            b'0'..=b'9' | b'a'..=b'z' | b' ' if c < 128 => {
                let v = (c as u8).to_ascii_uppercase() as u32;
                send(&[(0x100, v, 0), (0x101, v, 0)])
            }
            _ => send(&[(0x102, c as u32, 0)]),
        }),
        "shot" => {
            shot(m, &format!("{out}{}.ppm", w.get(1).unwrap_or(&"")));
            true
        }
        "list" => {
            for w in m.windows().1 {
                eprintln!("  창 {:x} ({},{}) {}x{} {} {:?}", w.id, w.x, w.y, w.w, w.h, w.front, w.title);
            }
            true
        }
        "tree" => {
            for t in m.tree() {
                let (r, text) = (t.rect, t.text.replace(|c: char| c < ' ', " "));
                println!("{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}", t.depth, t.class, text, t.visible as u8, t.enabled as u8, t.id as i32, r[2] - r[0], r[3] - r[1]);
            }
            true
        }
        o => panic!("모르는 각본: {o}"),
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let exe = std::fs::read(&a[2]).unwrap();
    let path = Path::new(&a[2]);
    let name = path.file_name().unwrap().to_string_lossy();
    // ZH_NET=1이면 가짜 인터넷을 이어 준다
    let mut s = Setup { net: std::env::var_os("ZH_NET").is_some(), ..Default::default() };
    let app = a[1] == "app";
    let mut limit = 2_000_000_000u64;
    if app {
        s.exe_path = format!("C:\\app\\{name}");
        // ZH_ALL: 프로그램 폴더를 안쪽까지 통째로. .NET 프로그램은 설정 파일과 곁의 폴더를 찾는다
        let all = std::env::var_os("ZH_ALL").is_some();
        read_dir(path.parent().unwrap(), "C:\\app", all, &mut s.files, &mut s.dirs);
        s.files.retain(|f| all || [".dll", ".zip", "._pth"].iter().any(|e| f.0.to_lowercase().ends_with(e)));
        s.dirs.push("C:\\t".into());
        read_dir(Path::new(&a[3]), "C:\\t", true, &mut s.files, &mut s.dirs);
        s.cwd = "C:\\t".into();
        // 비교하는 Wine은 이 환경 변수를 떼고 돌릴 수 없어서 여기에도 넣는다
        s.env.push(("LANG".into(), "C.UTF-8".into()));
        if a[5] != "-" {
            s.stdin = std::fs::read(&a[5]).unwrap();
        }
        limit = a[6].parse().unwrap();
        s.args = a[7].clone();
    } else if matches!(&a[1][..], "gui" | "missing" | "trace" | "why") {
        // ZH_ROOT는 프로그램이 폴더 안쪽(bin 등)에 있을 때 통째로 넣을 맨 위 폴더
        let root = std::env::var_os("ZH_ROOT").map(std::path::PathBuf::from);
        let near = root.as_deref().unwrap_or(path.parent().unwrap());
        s.exe_path = format!("C:\\app\\{}", path.strip_prefix(near).unwrap().to_string_lossy().replace('/', "\\"));
        // 윈도우 폴더째로 받은 것이면 곁의 파일은 윈도우의 부품이지 프로그램의 것이 아니다.
        let system = near.join("ntdll.dll").exists() || near.join("system32").exists();
        read_dir(near, "C:\\app", !system, &mut s.files, &mut s.dirs);
        if system {
            s.files.clear();
        }
        s.files.push(("C:\\Zero-Hour\\FAKE-PC.txt".into(), zero_hour::check::MARK.to_vec()));
        if let Some(d) = a.get(5) {
            s.dirs.push("C:\\t".into());
            read_dir(Path::new(d), "C:\\t", true, &mut s.files, &mut s.dirs);
            s.cwd = "C:\\t".into();
        }
    } else {
        s.exe_path = format!("C:\\Zero-Hour\\Desktop\\{name}");
        if let Some(x) = a.get(3) {
            limit = x.parse().unwrap();
        }
    }
    let mut m = match Machine::new(&exe, s) {
        Ok(m) => m,
        Err(e) => {
            eprintln!("{e}");
            std::process::exit(120);
        }
    };
    if app {
        for f in std::rc::Rc::make_mut(&mut m.k.fs).values_mut() {
            let real = f.path.strip_prefix("C:\\t\\").map(|p| Path::new(&a[3]).join(p.replace('\\', "/")));
            if let Some(t) = real.and_then(|p| p.metadata().ok()).and_then(|d| d.modified().ok()) {
                f.mtime = 116_444_736_000_000_000 + t.duration_since(std::time::UNIX_EPOCH).unwrap().as_nanos() as u64 / 100;
            }
        }
    }
    m.log = std::env::var("ZH_LOG").is_ok();
    zero_hour::il::LOG.store(std::env::var("ZH_IL").is_ok(), std::sync::atomic::Ordering::Relaxed);
    let t = std::time::Instant::now();
    if a[1] == "missing" {
        m.k.missing.iter().for_each(|f| println!("{}{}", f.text(), if f.args.is_none() { " (모름)" } else { "" }));
        return;
    }
    if a[1] == "gui" {
        for l in std::fs::read_to_string(&a[3]).unwrap().lines() {
            if !act(&mut m, l, &a[4]) {
                eprintln!("[각본 \"{l}\"에서 멈춤]");
                break;
            }
        }
        limit = 0;
    }
    if a[1] == "trace" {
        trace(&mut m, a.get(3).map_or(5_000_000, |x| x.parse().unwrap()));
        m.k.missing.iter().for_each(|f| println!("없음 {}", f.text()));
        limit = 0;
    }
    if a[1] == "why" {
        spend(&mut m, std::env::var("ZH_MS").ok().and_then(|v| v.parse().ok()).unwrap_or(250_000)); // ZH_MS: 볼 때까지 흘려보낼 시간(밀리초)
        // 프로그램이 남긴 기록 파일에 까닭이 적혀 있을 때가 많다. ZH_CAT에 이름의 일부를 주면 끝에 보여 준다.
        if let Ok(n) = std::env::var("ZH_CAT") {
            for f in m.k.fs.values().filter(|f| f.path.to_lowercase().contains(&n)) {
                let t = String::from_utf8_lossy(&f.data);
                let skip = t.chars().count().saturating_sub(4000);
                println!("── {} ──\n{}", f.path, t.chars().skip(skip).collect::<String>());
            }
        }
        why(&mut m, a.get(3).map_or(3_000, |x| x.parse().unwrap()));
        limit = 0;
    }
    // ZH_PROF=파일: 만 번마다 지금 명령의 자리를 적는다. 어느 함수가 오래 걸리는지 nm과 맞춰 본다
    if let Ok(p) = std::env::var("ZH_PROF") {
        let mut o = String::new();
        while m.n < limit && m.end.is_none() {
            m.run(10_007);
            o += &format!("{:x}\n", m.cpu.eip);
        }
        std::fs::write(p, o).unwrap();
    }
    while m.n < limit {
        m.run(5_000_000);
        if let Some(Stop::Wait(d)) = &m.end {
            eprintln!("[알림창] {} | {}", d.title, d.text);
        }
        if !m.unattended() {
            break;
        }
    }
    // ZH_PROBE에 파일 자리를 주면 분석 중인지 확인한 것을 그 뒤에 덧붙인다. 멀쩡한 프로그램 여럿을 한꺼번에 잴 때 쓴다(score/probe.py)
    if let Ok(p) = std::env::var("ZH_PROBE") {
        let l: String = m.events.iter().filter(|e| e.kind.ends_with("확인")).map(|e| format!("{}\t{}\t{}\t{}\n", a[2], e.kind, e.path, e.detail)).collect();
        let l = format!("{}\t켬\t\t\n{l}", a[2]);
        std::fs::OpenOptions::new().append(true).create(true).open(p).and_then(|mut f| std::io::Write::write_all(&mut f, l.as_bytes())).unwrap();
    }
    // ZH_TWICE에 파일 자리를 주면 답을 바꿔 다시 돌려 견준 것을 덧붙인다. 너무 오래 도는 것은 건너뛰었다고 적는다
    if let Ok(p) = std::env::var("ZH_TWICE") {
        let (end, sec) = (m.frontier, t.elapsed().as_secs_f64());
        let l = if end > 400_000_000 { format!("{}\t건너뜀\t\t\n", a[2]) } else {
            let r = zero_hour::two::twice(&m);
            let gap = |i: usize, j: usize| r.lives[i].deeds.difference(&r.lives[j].deeds).take(4).map(|d| format!("{} {}", d.0, d.1)).collect::<Vec<_>>().join(", ");
            format!("{}\t{:?}\t{}\t늘어난 것: {} / 준 것: {} / {} {sec:.1}초\n", a[2], r.verdict, r.why.iter().map(|w| w.1).collect::<Vec<_>>().join(", "), gap(1, 0), gap(0, 2), gap(0, 1))
        };
        std::fs::OpenOptions::new().append(true).create(true).open(p).and_then(|mut f| std::io::Write::write_all(&mut f, l.as_bytes())).unwrap();
    }
    let sec = t.elapsed().as_secs_f64();
    use std::io::Write;
    std::io::stdout().write_all(&m.k.out).unwrap();
    if a[1] == "events" {
        for e in &m.events {
            eprintln!("{:>12} {:>6}ms {} {} {} +{} {}B", e.n, e.ms, e.kind, e.path, e.detail, e.off, e.len);
        }
    }
    // ZH_FRESH=1이면 포장이 풀린 사건을, 2면 그때 나온 코드까지 적는다
    if let Ok(v) = std::env::var("ZH_FRESH") {
        for e in m.events.iter().filter(|e| e.kind == "풀림").cloned().collect::<Vec<_>>() {
            eprintln!("[풀림] {} {} {} {}", e.n, e.proc, e.len, if e.path.is_empty() { "메모리" } else { &e.path });
            if v == "2" {
                let s = zero_hour::unpack::story(&mut m, e.n, &e.path, e.buf).unwrap();
                s.after.iter().for_each(|(a, t)| eprintln!("  {a:08x} {t}"));
            }
        }
    }
    eprintln!("[{:?}] 명령 {} · {:.2}초 · 초당 {:.0}만 · 메모리 {}MB · 저장점 {}", m.end, m.n, sec, m.n as f64 / sec / 1e4, m.mem.used_bytes() >> 20, m.snap_count());
    if app {
        for f in m.k.fs.values() {
            let Some(rest) = f.path.strip_prefix("C:\\t\\").or_else(|| f.path.strip_prefix("c:\\t\\")) else { continue };
            let to = Path::new(&a[4]).join(rest.replace('\\', "/"));
            if f.attr & 0x10 != 0 {
                std::fs::create_dir_all(to).unwrap();
            } else {
                std::fs::create_dir_all(to.parent().unwrap()).unwrap();
                std::fs::write(to, &*f.data).unwrap();
            }
        }
    }
    std::process::exit(match m.end {
        Some(Stop::Exit(c)) => c as i32,
        _ => 121,
    });
}
