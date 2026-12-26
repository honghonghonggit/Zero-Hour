//! 채점용. exe 하나를 끝까지 돌리고 파일 쓰기마다 범인 찾기 결과를 JSON으로 낸다.
//! judge a.exe [저장점 간격]
use zero_hour::machine::*;
use zero_hour::slice::*;
use zero_hour::web::q;
use zero_hour::win::{Origin, Stop};

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let exe = std::fs::read(&a[1]).unwrap();
    let noise = |n: usize, s: u32| -> Vec<u8> { (0..n as u32).scan(s, |s, _| { *s = s.wrapping_mul(1103515245).wrapping_add(12345); Some((*s >> 16) as u8) }).collect() };
    let text = "사진 목록과 여행 계획을 적어 둔 문서입니다. Zero-Hour test document. aaaaaaaabbbbbbbb\r\n".repeat(60).into_bytes();
    let home = "C:\\Zero-Hour\\";
    let files = vec![
        (format!("{home}FAKE-PC.txt"), b"This is the Zero-Hour fake PC. Nothing here is real.".to_vec()),
        (format!("{home}Photos\\a.bin"), noise(9000, 7)),
        (format!("{home}Documents\\b.txt"), text),
    ];
    let slice = a.get(3).map_or(0, |x| x.parse().unwrap()); // 스레드를 얼마나 잘게 번갈아 돌릴지
    let mut m = Machine::new(&exe, Setup { exe_path: format!("{home}Desktop\\sample.exe"), files, slice, net: true, ..Default::default() }).unwrap();
    m.every = a.get(2).map_or(100_000, |x| x.parse().unwrap()); // 저장 간격이 달라도 결과는 같아야 한다
    while m.n < 1_000_000_000 {
        m.run(10_000_000);
        if !m.unattended() {
            break;
        }
    }
    assert_eq!(std::mem::discriminant(m.end.as_ref().unwrap()), std::mem::discriminant(&Stop::Exit(0)), "{:?}", m.end);
    let ev: Vec<_> = m.events.iter().filter(|e| matches!(e.kind, "쓰기" | "보냄")).cloned().collect();
    let mut out = vec![];
    for e in ev {
        let before = m.hash();
        let r = investigate(&mut m, e.n, zero_hour::mem::loc(e.proc, e.buf), e.len);
        assert_eq!(before, m.hash(), "조사한 뒤 원래 상태로 돌아오지 않음");
        let list = |v: &[Source]| -> String {
            let v: Vec<String> = v.iter().map(|s| {
                let k = match s.origin {
                    _ if s.baked => "baked",
                    Origin::File { .. } => "file",
                    Origin::Random => "random",
                    Origin::Clock => "clock",
                    Origin::Net(_) => "net",
                    _ => "other",
                };
                let from = if let Origin::File { path, .. } = &s.origin { path.replace('\\', "/") } else { String::new() };
                format!("{{\"kind\":\"{k}\",\"path\":\"{from}\",\"n\":{},\"api\":\"{}\",\"addrs\":{:?}}}", s.n, s.api, s.addrs)
            }).collect();
            v.join(",")
        };
        let src = list(&r.sources);
        let cipher = r.cipher.as_ref().map_or("null".into(), |c| {
            let key: String = c.key.iter().map(|b| format!("{b:02x}")).collect();
            format!("{{\"n\":{},\"name\":\"{}\",\"open\":{},\"rsa\":{},\"api\":\"{}\",\"key\":\"{key}\",\"from\":[{}]}}", c.n, c.name, c.open, c.rsa, c.api, list(&c.from))
        });
        let mix = r.mix.map_or("null".into(), |x| format!("{{\"proc\":{},\"eip\":{},\"func\":{},\"text\":\"{}\",\"count\":{}}}", x.proc, x.eip, x.func, x.text, x.count));
        out.push(format!(
            "{{\"kind\":\"{}\",\"path\":\"{}\",\"len\":{},\"verdict\":\"{:?}\",\"mixed\":{:.3},\"indirect\":{},\"walked\":{},\"skipped\":{},\"mix\":{mix},\"cipher\":{cipher},\"sources\":[{src}]}}",
            if e.kind == "쓰기" { "write" } else { "send" }, e.path.replace('\\', "/"), e.len, r.verdict, r.mixed, r.indirect, r.walked, r.skipped
        ));
    }
    // 견본이 바탕 화면에 남긴 짧은 파일은 정답과 견주는 데 쓴다.
    let left: Vec<String> = m.k.fs.values().filter(|f| f.path.contains("Desktop\\") && f.path.ends_with(".txt") && f.data.len() < 400).map(|f| format!("{}:{}", q(&f.path.replace('\\', "/")), q(&String::from_utf8_lossy(&f.data)))).collect();
    let (sent, out): (Vec<_>, Vec<_>) = out.into_iter().partition(|s| s.starts_with("{\"kind\":\"send"));
    println!("{{\"n\":{},\"sent\":[{}],\"writes\":[{}],\"left\":{{{}}}}}", m.n, sent.join(","), out.join(","), left.join(","));
}
