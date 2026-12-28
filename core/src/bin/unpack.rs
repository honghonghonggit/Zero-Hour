//! 채점용. 압축한 exe가 풀리는 순간을 제대로 잡았는지, 압축하기 전의 exe와 견준다.
//! unpack 원본.exe 압축한것.exe
use zero_hour::check;
use zero_hour::pe::Image;
use zero_hour::unpack::story;

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let (old, new) = (std::fs::read(&a[1]).unwrap(), std::fs::read(&a[2]).unwrap());
    let mut m = check::pc(&new);
    check::finish(&mut m);
    let end = (m.n, m.hash());
    let found: Vec<_> = m.events.iter().filter(|e| e.kind == "풀림").cloned().collect();
    let Some(e) = found.first() else {
        println!("{{\"found\":0}}");
        return;
    };
    let img = Image::parse(&old).unwrap();
    let base = m.k.modules.first().map_or(img.base, |d| d.base);
    m.seek(e.n);
    // 잡은 순간의 코드 구역이 원본의 코드 구역과 몇 바이트나 같은가
    let code = img.sections.iter().find(|s| img.entry.wrapping_sub(s.va) < s.vsize).unwrap();
    // 원본은 파일이 아니라 막 올린 모습으로 본다. 64비트는 올리면서 코드에 적힌 주소를 고친다
    let first = zero_hour::machine::Machine::new(&old, Default::default()).unwrap();
    let want = first.mem.read_bytes(base + code.va, img.bytes(code).len() as u32).unwrap();
    // 원본이 시작 함수보다 먼저 부르라고 적어 둔 함수(TLS)가 있으면 그것이 처음 실행된다
    let tls = &first.k.modules[0].calls;
    let got = m.mem.read_bytes(base + code.va, want.len() as u32).unwrap_or_default();
    let same = want.iter().zip(&got).filter(|(a, b)| a == b).count();
    let s = story(&mut m, e.n, &e.path, e.buf).unwrap();
    // 조사하고 돌아와도, 풀리는 순간 앞뒤를 오가도 끝은 같아야 한다
    let mut back = true;
    for n in [e.n.saturating_sub(1), e.n + 1, 0, e.n] {
        m.seek(n);
        m.seek(end.0);
        back &= m.hash() == end.1;
    }
    let again = m.events.iter().filter(|x| x.kind == "풀림").count() == found.len();
    println!(
        "{{\"found\":{},\"n\":{},\"start\":{},\"code\":{},\"same\":{same},\"fresh\":{},\"calls\":{},\"words\":{},\"back\":{},\"ops\":{}}}",
        found.len(), e.n, e.buf == base + img.entry || tls.contains(&e.buf), want.len(), s.fresh, s.calls.len(), s.words.len(), back && again, s.before.len()
    );
    if a.len() > 3 {
        println!("{:x} → {:x}\n앞 {:x?}\n뒤 {:x?}\n함수 {:?}\n글 {:?}", s.first, s.real, s.before, s.after, s.calls, s.words);
    }
}
