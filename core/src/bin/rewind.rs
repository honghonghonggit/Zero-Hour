//! 되감기 채점. 처음 지나갈 때 적어 둔 상태 지문과, 무작위 순서로 되감아 도착한 상태의 지문을 비교한다.
//! rewind a.exe [시점 수] [저장점 간격]
use std::collections::BTreeMap;
use std::time::Instant;
use zero_hour::{machine::*, win::Stop};

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let exe = std::fs::read(&a[1]).unwrap();
    let count: usize = a[2].parse().unwrap();
    let every: u64 = a[3].parse().unwrap();
    let start = || {
        let h = "C:\\Zero-Hour\\";
        let mut files = vec![(format!("{h}FAKE-PC.txt"), b"This is the Zero-Hour fake PC. Nothing here is real.".to_vec())];
        for i in 0..6u32 {
            files.push((format!("{h}Photos\\{i}.bmp"), (0..40_000 + i * 777).map(|k| (k * (i + 3) >> 5) as u8).collect()));
        }
        files.push((format!("{h}Documents\\a.txt"), b"hello ".repeat(900)));
        let mut m = Machine::new(&exe, Setup { exe_path: format!("{h}Desktop\\sample.exe"), files, ..Default::default() }).unwrap();
        m.every = every;
        m
    };
    let finish = |m: &mut Machine| {
        while m.n < 3_000_000_000 {
            m.run(u32::MAX as u64);
            match m.end {
                Some(Stop::Wait(_)) => m.answer(1),
                Some(_) => break,
                None => {}
            }
        }
    };
    let mut m = start();
    let t = Instant::now();
    finish(&mut m);
    let run = t.elapsed().as_secs_f64();
    let total = m.n;
    let end = format!("{:?}", m.end);

    let mut s = 88172645463325252u64;
    let mut rnd = || {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;
        s
    };
    let mut pts: Vec<u64> = (0..count).map(|_| rnd() % (total + 1)).collect();
    pts.sort_unstable();
    // 정답: 한 번도 되감지 않은 다른 가짜 PC가 앞으로만 가며 남긴 지문
    let mut w = start();
    let mut truth = BTreeMap::new();
    for p in &pts {
        while w.n < *p {
            w.run(*p - w.n);
            if let Some(Stop::Wait(_)) = w.end {
                w.answer(1);
            }
        }
        truth.insert(*p, w.hash());
    }
    for i in (1..pts.len()).rev() {
        pts.swap(i, (rnd() % (i as u64 + 1)) as usize);
    }
    let (mut same, mut ms) = (0, vec![]);
    for p in &pts {
        let t = Instant::now();
        m.seek(*p);
        ms.push(t.elapsed().as_secs_f64() * 1e3);
        same += (m.hash() == truth[p]) as usize;
    }
    let t = Instant::now();
    m.seek(0);
    let zero = t.elapsed().as_secs_f64() * 1e3;
    let t = Instant::now();
    m.seek(total);
    let fwd = t.elapsed().as_secs_f64() * 1e3;
    ms.sort_by(f64::total_cmp);
    let pct = |q: f64| ms[((ms.len() - 1) as f64 * q) as usize];
    println!(
        "{{\"명령\":{total},\"끝\":\"{}\",\"처음 실행 초\":{run:.2},\"시점\":{count},\"같음\":{same},\"되감기 중앙 ms\":{:.1},\"되감기 99% ms\":{:.1},\"되감기 최대 ms\":{:.1},\"맨 처음으로 ms\":{zero:.1},\"맨 끝으로 ms\":{fwd:.1},\"저장점\":{},\"메모리 MB\":{}}}",
        end.replace('"', "'"), pct(0.5), pct(0.99), pct(1.0), m.snap_count(), m.mem.used_bytes() >> 20
    );
    std::process::exit((same != count) as i32);
}
