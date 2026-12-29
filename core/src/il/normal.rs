//! 글자를 풀고 합치기(string.Normalize). 표는 scripts/unicode.py가 만든 normal.bin이고, 한글은 규칙으로 셈한다.

const T: &[u8] = include_bytes!("../../assets/normal.bin");

fn w(i: usize) -> u32 {
    u32::from_le_bytes(T[i..i + 4].try_into().unwrap())
}
/// 표 넷의 시작: 풀이, 결합 순서, 합치기, 글자들
fn parts() -> [usize; 4] {
    let a = 4;
    let b = a + 8 * w(0) as usize + 4;
    let c = b + 4 * w(b - 4) as usize + 4;
    [a, b, c, c + 12 * w(c - 4) as usize]
}
/// 차례대로 놓인 줄에서 처음으로 아래가 아닌 곳
fn seek(n: usize, below: impl Fn(usize) -> bool) -> usize {
    let (mut a, mut b) = (0, n);
    while a < b {
        let m = (a + b) / 2;
        if below(m) { a = m + 1 } else { b = m }
    }
    a
}
fn order(at: usize, c: u32) -> u32 {
    let n = w(at - 4) as usize;
    let i = seek(n, |i| w(at + 4 * i) & 0xff_ffff < c);
    if i < n && w(at + 4 * i) & 0xff_ffff == c { w(at + 4 * i) >> 24 } else { 0 }
}
fn split([a, _, _, pool]: [usize; 4], c: u32, compat: bool, out: &mut Vec<u32>) {
    if (0xac00..0xd7a4).contains(&c) {
        let s = c - 0xac00;
        out.extend([0x1100 + s / 588, 0x1161 + s % 588 / 28]);
        if s % 28 != 0 {
            out.push(0x11a7 + s % 28);
        }
        return;
    }
    let n = w(a - 4) as usize;
    let first = seek(n, |i| w(a + 8 * i) < c);
    // 한 글자에 보통 풀이와 호환 풀이가 둘 다 있으면 보통 것이 앞이다
    let hit = (first..n).take_while(|i| w(a + 8 * i) == c).filter(|i| compat || T[a + 8 * i + 6] < 128).last();
    match hit {
        Some(i) => {
            let v = w(a + 8 * i + 4);
            out.extend((v & 0xffff..(v & 0xffff) + (v >> 16 & 127)).map(|k| w(pool + 4 * k as usize)));
        }
        None => out.push(c),
    }
}
fn join(at: usize, a: u32, b: u32) -> Option<u32> {
    if (0x1100..0x1113).contains(&a) && (0x1161..0x1176).contains(&b) {
        return Some(0xac00 + ((a - 0x1100) * 21 + b - 0x1161) * 28);
    }
    if (0xac00..0xd7a4).contains(&a) && (a - 0xac00).is_multiple_of(28) && (0x11a8..0x11c3).contains(&b) {
        return Some(a + b - 0x11a7);
    }
    let n = w(at - 4) as usize;
    let i = seek(n, |i| (w(at + 12 * i), w(at + 12 * i + 4)) < (a, b));
    (i < n && (w(at + 12 * i), w(at + 12 * i + 4)) == (a, b)).then(|| w(at + 12 * i + 8))
}
/// 모양: 1 C, 2 D, 5 KC, 6 KD. 짝이 없는 대리 글자가 있으면 그 자리를 돌려준다.
pub fn normalize(s: &[u16], form: u32) -> Result<Vec<u16>, usize> {
    let p = parts();
    let mut v = vec![];
    let mut at = 0;
    for c in char::decode_utf16(s.iter().copied()) {
        let c = c.map_err(|_| at)?;
        at += c.len_utf16();
        split(p, c as u32, form >= 5, &mut v);
    }
    // 결합하는 글자끼리는 순서 번호대로 늘어놓는다
    let rank = v.iter().map(|c| order(p[1], *c)).collect::<Vec<_>>();
    let mut v = v.into_iter().zip(rank).collect::<Vec<_>>();
    for run in v.chunk_by_mut(|a, b| (a.1 == 0) == (b.1 == 0)) {
        if run[0].1 != 0 {
            run.sort_by_key(|x| x.1);
        }
    }
    if form & 1 != 0 {
        let mut out: Vec<(u32, u32)> = vec![];
        let mut head = None;
        for (c, r) in v {
            if let Some(h) = head {
                let last: (u32, u32) = *out.last().unwrap();
                // 사이에 순서가 같거나 큰 글자가 끼면 앞 글자에 닿지 못한다
                let near = out.len() - 1 == h || last.1 != 0 && last.1 < r;
                if let (true, Some(j)) = (near, join(p[2], out[h].0, c)) {
                    out[h].0 = j;
                    continue;
                }
            }
            if r == 0 {
                head = Some(out.len());
            }
            out.push((c, r));
        }
        v = out;
    }
    let mut b = [0; 2];
    Ok(v.into_iter().flat_map(|(c, _)| char::from_u32(c).unwrap_or('\u{fffd}').encode_utf16(&mut b).to_vec()).collect())
}
