//! 얼굴(win/face.rs)을 바꿔 다시 돌린 결과를 견준다. 얌전한 척했는가, 무엇을 보고 그랬는가(DESIGN 4.20).

use crate::machine::Machine;
use crate::win::{face, Event, DIR};
use std::collections::{BTreeMap, BTreeSet};

/// 바깥에 남는 일. 읽기나 시계 보기처럼 흔적이 없는 것은 견주지 않는다.
const DEEDS: &[&str] = &["쓰기", "만들기", "비우기", "지우기", "이름 바꾸기", "베끼기", "보냄", "연결", "인터넷", "레지스트리", "배경화면", "켜기", "실행 시도", "권한", "끼어들기", "끄기", "휴지통 비우기"];

/// 한 일의 종류와 상대
pub type Deed = (&'static str, String);
#[derive(Clone, Debug, Default, PartialEq)]
pub struct Life {
    pub deeds: BTreeSet<Deed>,
    /// 내용이 바뀌거나 없어진 원래 파일
    pub hurt: BTreeSet<String>,
}

/// 달라졌다면 숨긴 것이라고 말할 만한 일. 제 설정 파일을 덜 쓰거나 더 쓰는 것은 멀쩡한 프로그램에도 흔하다.
const HEAVY: &[&str] = &["보냄", "연결", "배경화면", "켜기", "실행 시도", "권한", "끼어들기", "끄기", "휴지통 비우기"];
fn heavy(d: &Deed) -> bool {
    HEAVY.contains(&d.0) || d.0 == "레지스트리" && d.1.contains("\\currentversion\\run") || [".exe", ".scr", ".bat", ".cmd", ".vbs", ".js", ".ps1"].iter().any(|x| d.1.ends_with(x))
}

/// 난수나 시각으로 지은 새 이름은 돌릴 때마다 달라진다. 새 파일은 원래 있던 폴더와 확장자까지만 본다.
fn place(m: &Machine, e: &Event) -> String {
    let p = e.path.to_lowercase();
    if e.file == 0 && !p.contains(":\\") || e.file != 0 && e.file < m.k.born {
        return p;
    }
    let (mut dir, name) = p.rsplit_once('\\').unwrap_or(("", &p));
    while !m.k.fs.get(dir).is_some_and(|f| f.id < m.k.born) {
        let Some((up, _)) = dir.rsplit_once('\\') else { break };
        dir = up;
    }
    // 확장자 뒤에도 난수를 붙이는 프로그램이 있다(.tmpUE9Y2n)
    format!("{dir}\\*{}", name.rfind('.').map(|i| &name[i..]).filter(|e| e.len() < 8).unwrap_or(""))
}
pub fn life(m: &Machine, first: &BTreeMap<u32, (String, Vec<u8>)>) -> Life {
    let deeds = m.events.iter().filter(|e| DEEDS.contains(&e.kind)).map(|e| (e.kind, place(m, e))).collect();
    let now: BTreeMap<u32, &[u8]> = m.k.fs.values().map(|f| (f.id, &f.data[..])).collect();
    let hurt = first.iter().filter(|(id, (_, d))| now.get(id) != Some(&&d[..])).map(|(_, (p, _))| p.clone()).collect();
    Life { deeds, hurt }
}
pub fn originals(m: &Machine) -> BTreeMap<u32, (String, Vec<u8>)> {
    m.k.fs.values().filter(|f| f.id < m.k.born && f.attr & DIR == 0).map(|f| (f.id, (f.path.clone(), f.data.to_vec()))).collect()
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Verdict {
    /// 답을 바꿔도 하는 일이 같다
    Same,
    /// 평소에는 가만히 있다가 사람이 쓰는 PC처럼 답하자 더 했다
    Posed,
    /// 분석하는 PC처럼 답하자 하던 일을 하지 않았다
    Shy,
    /// 하는 일이 달라졌지만 숨긴 것인지는 모른다
    Other,
}
pub struct Twice {
    pub verdict: Verdict,
    /// 평소, 사람이 쓰는 PC처럼, 분석하는 PC처럼
    pub lives: [Life; 3],
    /// 얌전한 척했으면 이 답들을 함께 바꿔야 본모습이 나온다. 들키자 숨었으면 이 가운데 하나만 보아도 숨는다
    pub why: Vec<&'static str>,
}

/// m은 끝까지 돌린 가짜 PC다. 맨 처음으로 되돌려 놓아도 되는 사본을 쓴다. live는 갈라진 세상을 끝까지 돌린다.
pub fn twice(m: &Machine, mut live: impl FnMut(&mut Machine)) -> Twice {
    let mut start = m.clone();
    start.seek(0);
    let first = originals(&start);
    let mut go = |bits: u32| {
        let mut w = m.disguised(bits);
        live(&mut w);
        life(&w, &first)
    };
    // 평소의 답도 같은 길로 다시 돌린다. 세 번이 답 말고는 모두 같은 조건이어야 견줄 수 있다
    let usual = go(0);
    let (human, lab) = (go(face::HUMAN), go(face::LAB));
    let more = |a: &Life, b: &Life| !a.hurt.is_subset(&b.hurt) || a.deeds.difference(&b.deeds).any(heavy);
    let (verdict, set) = if more(&human, &usual) {
        (Verdict::Posed, face::HUMAN)
    } else if more(&usual, &lab) {
        (Verdict::Shy, face::LAB)
    } else if human != usual {
        (Verdict::Other, face::HUMAN)
    } else if lab != usual {
        (Verdict::Other, face::LAB)
    } else {
        (Verdict::Same, 0)
    };
    let changed = if set == face::HUMAN { &human } else { &lab };
    let bits = || face::WORDS.iter().map(|w| w.0).filter(|b| set & b != 0);
    // 숨는 데에는 하나만 들켜도 충분할 때가 많다. 그래서 하나씩만 바꿔 본다
    let mut need = if verdict == Verdict::Shy { bits().filter(|b| go(*b) == *changed).sum() } else { 0 };
    if need == 0 {
        // 하나씩 되돌려 보며 꼭 필요한 것만 남긴다
        need = set;
        for bit in bits() {
            if go(need & !bit) == *changed {
                need &= !bit;
            }
        }
    }
    let why = face::WORDS.iter().filter(|w| need & w.0 != 0).map(|w| w.1).collect();
    Twice { verdict, lives: [usual, human, lab], why }
}
