//! "그때 막았다면" 채점. 여러 순간에서 세상을 갈라 보고 네 가지를 확인한다.
//! whatif a.exe [순간 수] [처음에 누를 자리 x y]
use std::collections::BTreeMap;
use zero_hour::{check, machine::Machine, win::Input};

/// 원래 있던 파일의 번호 → 내용
fn originals(m: &Machine) -> BTreeMap<u32, (String, Vec<u8>)> {
    m.k.fs.values().filter(|f| f.id < m.k.born && f.attr & 0x10 == 0).map(|f| (f.id, (f.path.clone(), f.data.to_vec()))).collect()
}

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let exe = std::fs::read(&a[1]).unwrap();
    let count: u64 = a[2].parse().unwrap();
    let mut m = check::pc(&exe);
    let clean = originals(&m);
    if let Some(x) = a.get(3) {
        let at = x.parse::<u32>().unwrap() | a[4].parse::<u32>().unwrap() << 16;
        check::finish(&mut m);
        [(0x200, 0), (0x201, 0), (0x202, 0)].into_iter().for_each(|(k, w)| m.input(Input::Msg(k, w, at)));
    }
    check::finish(&mut m);
    let (end, before) = (m.frontier, m.hash());
    // 파일마다 처음 손댄 순간. 그보다 앞에서 막았다면 무사해야 하고, 뒤라면 그 순간의 모습대로 남아야 한다
    let (mut kept, mut exact, mut same, mut saved) = (0, 0, 0, vec![]);
    for i in 0..count {
        let n = end * i / count;
        let mut w = m.guarded_from(n);
        check::finish(&mut w);
        m.seek(n);
        kept += (originals(&w) == originals(&m)) as u32;
        saved.push(originals(&w).iter().filter(|f| clean[f.0] == *f.1).count());
        // 갈라져 나온 세상을 처음부터 혼자 살아 본 것과 같은가
        let mut r = check::pc(&exe);
        for (at, v) in w.inputs.clone() {
            while r.n < at && r.end.is_none() {
                r.run(at - r.n);
            }
            r.input(v);
        }
        while r.end.is_none() && r.n < w.frontier {
            r.run(w.frontier - r.n);
        }
        exact += (r.n == w.frontier && r.hash() == w.hash()) as u32;
        m.seek(end);
        same += (m.hash() == before && m.frontier == end) as u32;
    }
    println!(
        "{{\"moments\":{count},\"kept\":{kept},\"exact\":{exact},\"untouched\":{same},\"files\":{},\"lost\":{},\"saved\":{saved:?}}}",
        clean.len(),
        { m.seek(end); originals(&m).iter().filter(|f| clean[f.0] != *f.1).count() }
    );
}
