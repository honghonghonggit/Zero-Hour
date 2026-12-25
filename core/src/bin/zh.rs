//! 명령줄에서 exe를 돌려 본다. zh run a.exe [명령 수 한도]
use zero_hour::machine::*;
use zero_hour::win::Stop;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let exe = std::fs::read(&a[2]).unwrap();
    let name = a[2].rsplit('/').next().unwrap();
    let s = Setup { exe_path: format!("C:\\Zero-Hour\\Desktop\\{name}"), files: vec![], dirs: vec![] };
    let mut m = match Machine::new(&exe, s) {
        Ok(m) => m,
        Err(e) => {
            eprintln!("{e}");
            std::process::exit(120);
        }
    };
    let limit: u64 = a.get(3).map_or(2_000_000_000, |x| x.parse().unwrap());
    let t = std::time::Instant::now();
    while m.end.is_none() && m.n < limit {
        m.run(5_000_000);
        if let Some(Stop::Wait(d)) = &m.end {
            eprintln!("[알림창] {} | {}", d.title, d.text);
            m.answer(1);
        }
    }
    let sec = t.elapsed().as_secs_f64();
    use std::io::Write;
    std::io::stdout().write_all(&m.k.out).unwrap();
    eprintln!("[{:?}] 명령 {} · {:.2}초 · 초당 {:.0}만 · 메모리 {}MB · 저장점 {}", m.end, m.n, sec, m.n as f64 / sec / 1e4, m.mem.used_bytes() >> 20, m.snap_count());
    if a[1] == "events" {
        for e in &m.events {
            eprintln!("{:>12} {:>6}ms {} {} {} +{} {}B", e.n, e.ms, e.kind, e.path, e.detail, e.off, e.len);
        }
    }
    std::process::exit(match m.end {
        Some(Stop::Exit(c)) => c as i32,
        _ => 121,
    });
}
