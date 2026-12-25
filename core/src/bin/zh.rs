//! 명령줄에서 exe를 돌려 본다.
//!   zh run a.exe [명령 수 한도]
//!   zh events a.exe [한도]            사건까지 보여 준다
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
    while m.end.is_none() && m.n < limit {
        m.run(5_000_000);
        if let Some(Stop::Wait(d)) = &m.end {
            eprintln!("[알림창] {} | {}", d.title, d.text);
            m.answer(1);
        }
        // 바깥에서 들어올 것이 없으니 시계만 앞으로 보낸다.
        if let Some(Stop::Idle(Some(t))) = m.end {
            let d = t.saturating_sub(m.k.ms(m.n)).max(1);
            m.input(Input::Tick(d as u32));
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
