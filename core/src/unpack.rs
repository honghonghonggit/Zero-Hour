//! 포장(압축, 암호화)된 프로그램이 스스로 풀리는 순간 잡기.
//! 특정 압축 프로그램의 모양을 외워 두지 않는다. "파일에는 없던 코드가 실행되기 시작했다"는 사실 하나만 본다.
//! 그래서 처음 보는 포장이라도 풀리기만 하면 잡고, 코드를 조금 고쳐 끼우는 정도(함수 가로채기)는 포장으로 치지 않는다.
use crate::cpu::{decode, disasm};
use crate::machine::Machine;
use crate::mem::{Mem, PAGE};
use crate::pe::{Image, Section};
use crate::win::{known::Lost, Kernel, Module};

/// 한 쪽에서 이만큼은 달라져야 새로 만든 코드로 본다. 그 아래는 주소를 고쳐 넣었거나 함수 몇 개를 가로챈 것이다.
const FRESH: usize = 64;

/// 갈라지거나 돌아가기 전까지 명령이 이만큼은 이어져야 징검다리가 아닌 코드로 본다.
const BODY: usize = 16;

/// 처음 실행하려는 자리 eip가, 파일에 없던 코드인가. 그렇다면 어느 모듈의 어느 구역이고 몇 바이트가 새로 생겼고 모듈은 어디서 시작하는지 돌려준다.
/// 윈도우가 올려 준 뒤에 프로그램이 한 번이라도 쓴 쪽에서만 부른다.
pub fn look(m: &Mem, k: &Kernel, eip: u32) -> Option<(String, u32, u32, u32)> {
    let Some(d) = k.modules.iter().find(|d| eip.wrapping_sub(d.base) < d.size) else {
        // 어느 파일의 것도 아닌 메모리. 창 프로그램은 서너 명령짜리 징검다리를 흔히 만들어 쓰므로, 제대로 된 코드 뭉치일 때만 말한다.
        // 윈도우 함수의 자리(API_BASE부터)를 고쳐 쓰는 프로그램도 있는데, 그것은 가로채기다.
        let at = eip & !0xffff;
        return (eip < crate::cpu::API_BASE && !k.loose.contains(&at) && lines(m, k.long, eip, BODY).len() == BODY).then(|| (String::new(), at, 0, 0));
    };
    let f = k.file(&d.path)?;
    let img = Image::parse(&f.data).ok()?;
    let s = img.sections.iter().find(|s| (eip - d.base).wrapping_sub(s.va) < span(s))?;
    if k.loose.contains(&(d.base + s.va)) {
        return None;
    }
    // 막 실행하려는 명령 자체가 파일과 달라야 하고, 그 둘레도 넉넉히 달라야 한다.
    let page = eip & !(PAGE as u32 - 1);
    let here = changed(m, d, &img, eip, 8);
    if here == 0 || changed(m, d, &img, page, PAGE as u32) < FRESH {
        return None;
    }
    let all: usize = img.sections.iter().map(|s| changed(m, d, &img, d.base + s.va, span(s))).sum();
    Some((d.path.clone(), d.base + s.va, all as u32, d.base))
}
fn span(s: &Section) -> u32 {
    s.vsize.max(s.rsize).next_multiple_of(PAGE as u32)
}
/// 메모리 a부터 n바이트 가운데 파일에서 올린 그대로가 아닌 것의 수
fn changed(m: &Mem, d: &Module, img: &Image, a: u32, n: u32) -> usize {
    let Some(s) = img.sections.iter().find(|s| a.wrapping_sub(d.base).wrapping_sub(s.va) < span(s)) else { return 0 };
    let from = a - d.base - s.va;
    let n = n.min(span(s) - from);
    let file = img.bytes(s);
    (0..n).step_by(PAGE).map(|i| {
        let now = m.read_bytes(a + i, (n - i).min(PAGE as u32)).unwrap_or_default();
        now.iter().enumerate().filter(|(j, v)| file.get((from + i) as usize + j).copied().unwrap_or(0) != **v).count()
    }).sum()
}

/// 사람에게 보여 줄 이야기
pub struct Story {
    /// 파일이 아니라 따로 얻은 메모리에 만든 코드인가. 이때는 파일과 견줄 것이 없다
    pub apart: bool,
    /// 파일에 적힌 시작 자리와, 진짜 프로그램이 시작한 자리
    pub first: u32,
    pub real: u32,
    /// 파일에서 차지하던 크기와 풀린 뒤 새로 생긴 크기
    pub packed: u32,
    pub fresh: u32,
    /// 진짜 시작 자리의 명령들. 앞의 것은 켜자마자, 뒤의 것은 풀린 뒤
    pub before: Vec<(u32, String)>,
    pub after: Vec<(u32, String)>,
    /// 파일에서는 보이지 않다가 풀리고 나서 드러난 윈도우 함수 이름과 글
    pub calls: Vec<String>,
    pub words: Vec<String>,
    /// 프로그램이 차지한 메모리를 CELLS칸으로 나누어, 칸마다 0이 아닌 바이트의 몫(0~9). 파일을 막 올렸을 때와 풀린 순간
    pub maps: [Vec<u8>; 2],
}
pub const CELLS: usize = 120;
/// 구역들을 이어 붙인 것을 칸으로 나누어 얼마나 차 있는지 본다.
fn fill(all: &[Vec<u8>]) -> Vec<u8> {
    let b = all.concat();
    (0..CELLS).map(|i| {
        let c = &b[b.len() * i / CELLS..b.len() * (i + 1) / CELLS];
        (c.iter().filter(|v| **v != 0).count() * 9).div_ceil(c.len().max(1)) as u8
    }).collect()
}
/// n번째 명령에서 풀린 path의 이야기를 모은다. 보던 자리로 돌아오는 것은 부른 쪽이 한다.
pub fn story(m: &mut Machine, n: u64, path: &str, eip: u32) -> Option<Story> {
    m.seek(n);
    if path.is_empty() {
        let exe = m.k.modules.first()?.clone();
        let known: std::collections::HashSet<String> = strings(&m.k.file(&exe.path)?.data).into_iter().collect();
        let (from, size) = m.k.blocks.range(..=eip).next_back().map(|(a, n)| (*a, *n)).filter(|(a, n)| eip - a < *n).unwrap_or((eip & !(PAGE as u32 - 1), PAGE as u32)); // 힙이나 스택이면 그 쪽만 본다
        let now = [m.mem.read_bytes(from, size.min(1 << 24)).unwrap_or_default()];
        let (calls, words) = sort_out(&now, known);
        return Some(Story { maps: [vec![0; CELLS], fill(&now)], apart: true, first: exe.entry, real: eip, packed: 0, fresh: size, before: vec![], after: lines(&m.mem, m.cpu.long, eip, 8), calls, words });
    }
    let d = m.k.modules.iter().find(|d| d.path == path && eip.wrapping_sub(d.base) < d.size)?.clone();
    let file = m.k.file(path)?.data.clone();
    let img = Image::parse(&file).ok()?;
    let after = lines(&m.mem, m.cpu.long, eip, 8);
    let fresh = img.sections.iter().map(|s| changed(&m.mem, &d, &img, d.base + s.va, span(s))).sum::<usize>() as u32;
    let known: std::collections::HashSet<String> = strings(&file).into_iter().collect();
    let all: Vec<Vec<u8>> = img.sections.iter().map(|s| m.mem.read_bytes(d.base + s.va, span(s)).unwrap_or_default()).collect();
    let (calls, words) = sort_out(&all, known);
    let old: Vec<Vec<u8>> = img.sections.iter().map(|s| { let mut b = img.bytes(s).to_vec(); b.resize(span(s) as usize, 0); b }).collect();
    // 풀기 전의 모습은 그 프로그램이 막 켜졌을 때의 메모리에 있다. 그동안의 쓰기를 되감아 보는 대신 파일에서 읽는다.
    let mut then = Mem::new();
    let page = eip & !(PAGE as u32 - 1);
    then.map(page, 2 * PAGE as u32, 7);
    if let Some(s) = img.sections.iter().find(|s| (page - d.base).wrapping_sub(s.va) < span(s)) {
        let b = img.bytes(s);
        let at = ((page - d.base - s.va) as usize).min(b.len());
        then.poke(page, &b[at..(at + 2 * PAGE).min(b.len())]);
    }
    Some(Story { maps: [fill(&old), fill(&all)], apart: false, first: d.entry, real: eip, packed: file.len() as u32, fresh, before: lines(&then, m.cpu.long, eip, 8), after, calls, words })
}
/// 전에는 보이지 않던 글을 윈도우 함수 이름과 그 밖의 읽을 만한 글로 나눈다.
fn sort_out(all: &[Vec<u8>], mut seen: std::collections::HashSet<String>) -> (Vec<String>, Vec<String>) {
    const COMMON: [&str; 11] = ["kernel32.dll", "user32.dll", "advapi32.dll", "gdi32.dll", "shell32.dll", "ws2_32.dll", "wininet.dll", "winhttp.dll", "ole32.dll", "crypt32.dll", "bcrypt.dll"];
    let (mut calls, mut words) = (vec![], vec![]);
    for b in all {
        for t in strings(b) {
            if !seen.insert(t.clone()) {
                continue;
            }
            if COMMON.iter().any(|d| Lost::new(d, &t).args.is_some()) {
                calls.push(t);
            } else if telling(&t) {
                words.push(t);
            }
        }
    }
    (calls, words)
}
/// 한 줄로 이어지는 명령들. 무조건 뛰거나 돌아가는 명령까지만 센다.
fn lines(m: &Mem, long: bool, eip: u32, most: usize) -> Vec<(u32, String)> {
    let mut a = eip;
    let mut v = vec![];
    while v.len() < most {
        let Ok(i) = decode::decode(m, a, long) else { break };
        let t = disasm::text(&i, long);
        let last = t.starts_with("jmp") || t.starts_with("ret");
        v.push((a, t));
        if last {
            break;
        }
        a = a.wrapping_add(i.len as u32);
    }
    v
}
/// 여섯 글자가 넘게 이어지는 읽을 수 있는 글. 한 글자에 두 바이트인 것(UTF-16)도 찾는다.
fn strings(b: &[u8]) -> Vec<String> {
    let ok = |c: u8| (0x20..0x7f).contains(&c);
    let mut v = vec![];
    for s in b.split(|c| !ok(*c)).filter(|s| s.len() >= 6) {
        v.push(String::from_utf8_lossy(s).into_owned());
    }
    let mut i = 0;
    while i + 1 < b.len() {
        let mut u = vec![];
        let mut j = i;
        while j + 1 < b.len() {
            let c = u16::from_le_bytes([b[j], b[j + 1]]);
            if !((0x20..0x7f).contains(&c) || (0xac00..0xd7a4).contains(&c)) {
                break;
            }
            u.push(c);
            j += 2;
        }
        if u.len() >= 6 {
            v.push(String::from_utf16_lossy(&u));
            i = j;
        } else {
            i += 1;
        }
    }
    v
}
/// 기계어가 우연히 글자로 보이는 것을 거른다. 글자와 숫자가 대부분이고, 경로나 낱말의 꼴이어야 한다.
fn telling(t: &str) -> bool {
    let n = t.chars().count();
    let word = t.chars().filter(|c| c.is_alphanumeric() || " _-./\\:".contains(*c)).count();
    let run = t.split(|c: char| !c.is_alphabetic()).map(|w| w.chars().count()).max().unwrap_or(0);
    let kinds = t.chars().collect::<std::collections::HashSet<_>>().len();
    n >= 6 && word * 10 >= n * 9 && run >= 4 && kinds >= 4
}
