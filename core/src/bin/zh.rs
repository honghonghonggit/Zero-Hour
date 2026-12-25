//! 명령줄에서 exe를 돌려 본다.
//!   zh run a.exe [명령 수 한도]
//!   zh events a.exe [한도]            사건까지 보여 준다
//!   zh gui a.exe 각본 결과이름 [작업폴더]   창 프로그램을 각본대로 만지고 화면을 찍는다
//!   zh app a.exe 작업폴더 결과폴더 입력 한도 인자   진짜 프로그램 채점용(score/apps/run.py)
use std::path::Path;
use zero_hour::machine::*;
use zero_hour::win::{Input, Stop};

/// 진짜 폴더의 내용을 가짜 PC에 넣을 모양으로 읽는다.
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

/// 화면을 PPM으로 저장한다.
fn shot(m: &Machine, to: &str) {
    let mut b = format!("P6\n{} {}\n255\n", zero_hour::gui::W, zero_hour::gui::H).into_bytes();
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
/// 각본 한 줄: wait ms / click x y / dbl x y / right x y / drag x y x y / key 번호… / type 글자 / shot 이름 / list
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
        o => panic!("모르는 각본: {o}"),
    }
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let exe = std::fs::read(&a[2]).unwrap();
    let path = Path::new(&a[2]);
    let name = path.file_name().unwrap().to_string_lossy();
    let mut s = Setup::default();
    let app = a[1] == "app";
    let mut limit = 2_000_000_000u64;
    if app {
        s.exe_path = format!("C:\\app\\{name}");
        read_dir(path.parent().unwrap(), "C:\\app", false, &mut s.files, &mut s.dirs);
        s.files.retain(|f| f.0.to_lowercase().ends_with(".dll"));
        s.dirs.push("C:\\t".into());
        read_dir(Path::new(&a[3]), "C:\\t", true, &mut s.files, &mut s.dirs);
        s.cwd = "C:\\t".into();
        if a[5] != "-" {
            s.stdin = std::fs::read(&a[5]).unwrap();
        }
        limit = a[6].parse().unwrap();
        s.args = a[7].clone();
    } else if a[1] == "gui" || a[1] == "missing" {
        s.exe_path = format!("C:\\app\\{name}");
        read_dir(path.parent().unwrap(), "C:\\app", false, &mut s.files, &mut s.dirs);
        s.files.retain(|f| f.0.to_lowercase().ends_with(".dll"));
        // 윈도우 폴더째로 받은 것이면 그 안의 DLL은 윈도우의 부품이지 프로그램의 것이 아니다.
        if s.files.iter().any(|f| f.0.to_lowercase().ends_with("ntdll.dll")) {
            s.files.clear();
        }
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
    let t = std::time::Instant::now();
    if a[1] == "missing" {
        m.k.missing.iter().for_each(|f| println!("{f}"));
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
    while m.n < limit {
        m.run(5_000_000);
        if let Some(Stop::Wait(d)) = &m.end {
            eprintln!("[알림창] {} | {}", d.title, d.text);
        }
        if !m.unattended() {
            break;
        }
    }
    let sec = t.elapsed().as_secs_f64();
    use std::io::Write;
    std::io::stdout().write_all(&m.k.out).unwrap();
    if a[1] == "events" {
        for e in &m.events {
            eprintln!("{:>12} {:>6}ms {} {} {} +{} {}B", e.n, e.ms, e.kind, e.path, e.detail, e.off, e.len);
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
