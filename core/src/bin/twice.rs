//! 답을 바꿔 다시 돌려 견준다. twice a.exe…   한 줄에 하나씩 JSON
use zero_hour::{check, machine::Machine, two, web::q};

fn main() {
    for a in std::env::args().skip(1) {
        let exe = std::fs::read(&a).unwrap();
        let t = std::time::Instant::now();
        let mut m = check::pc(&exe);
        check::finish(&mut m);
        let end = m.hash();
        let r = two::twice(&m, |w: &mut Machine| check::finish(w));
        m.seek(m.frontier);
        let names = |v: &std::collections::BTreeSet<String>| v.iter().map(|p| q(p)).collect::<Vec<_>>().join(",");
        let gap = |a: usize, b: usize| r.lives[a].deeds.difference(&r.lives[b].deeds).map(|d| q(&format!("{} {}", d.0, d.1))).collect::<Vec<_>>().join(",");
        println!("{{\"exe\":{},\"verdict\":\"{:?}\",\"why\":[{}],\"hurt\":[[{}],[{}],[{}]],\"more\":[{}],\"less\":[{}],\"kept\":{},\"ms\":{}}}", q(&a), r.verdict,
            r.why.iter().map(|w| q(w)).collect::<Vec<_>>().join(","), names(&r.lives[0].hurt), names(&r.lives[1].hurt), names(&r.lives[2].hurt), gap(1, 0), gap(0, 2), m.hash() == end, t.elapsed().as_millis());
    }
}
