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
    pub why: Vec<(u32, &'static str)>,
    /// why 가운데 하나만 바꿔도 달라지는가. 아니면 모두 함께 바꿔야 한다
    pub alone: bool,
}

/// 갈라진 세상을 조금 돌리고 더 볼 것이 있는지 답한다. 창을 띄운 채 깜빡이기만 하는 프로그램은 끝이 없으므로,
/// 원래 돌린 만큼(end)은 꼭 가고, 그 뒤로는 한동안 바깥에 남는 일이 없으면 그만 본다.
/// 잠은 빨리 감으므로 오래 자고 일어나는 것도 10분까지는 기다린다.
pub fn more(w: &mut Machine, end: u64, steps: u64) -> bool {
    w.run(steps);
    if w.frontier >= end + 1_000_000_000 || w.unasked() {
        return false;
    }
    let last = w.events.iter().rev().find(|e| !matches!(e.kind, "잠" | "시계")).map_or((0, 0), |e| (e.n, e.ms));
    let quiet = w.frontier > last.0 + 60_000_000 || w.k.ms(w.frontier) > last.1 + 600_000;
    !(w.frontier > end && quiet) && w.unattended()
}
/// 답을 바꾼 세상을 하나씩 살아 보며 판정에 다가간다. 화면은 사이사이에 그림을 그려야 해서 조금씩 나누어 돌린다.
pub struct Twin {
    start: Machine,
    end: u64,
    first: BTreeMap<u32, (String, Vec<u8>)>,
    lives: BTreeMap<u32, Life>,
}
impl Twin {
    /// m은 끝까지 돌린 가짜 PC다. 맨 처음으로 되돌려 놓아도 되는 사본을 쓴다.
    pub fn new(m: &Machine) -> Twin {
        let mut start = m.clone();
        start.seek(0);
        Twin { end: m.frontier, first: originals(&start), start, lives: BTreeMap::new() }
    }
    pub fn world(&self, bits: u32) -> Machine {
        self.start.disguised(bits)
    }
    pub fn live(&self, w: &mut Machine, steps: u64) -> bool {
        more(w, self.end, steps)
    }
    pub fn learn(&mut self, bits: u32, m: &Machine) {
        self.lives.insert(bits, life(m, &self.first));
    }
    /// 지금까지 살아 본 것으로 판정한다. 모자라면 다음에 살아 볼 얼굴을 준다.
    pub fn judge(&self) -> Result<Twice, u32> {
        let go = |bits: u32| self.lives.get(&bits).ok_or(bits);
        // 평소의 답도 같은 길로 다시 돌린다. 세 번이 답 말고는 모두 같은 조건이어야 견줄 수 있다
        let (usual, human, lab) = (go(0)?, go(face::HUMAN)?, go(face::LAB)?);
        let worse = |a: &Life, b: &Life| !a.hurt.is_subset(&b.hurt) || a.deeds.difference(&b.deeds).any(heavy);
        let (verdict, set) = if worse(human, usual) {
            (Verdict::Posed, face::HUMAN)
        } else if worse(usual, lab) {
            (Verdict::Shy, face::LAB)
        } else if human != usual {
            (Verdict::Other, face::HUMAN)
        } else if lab != usual {
            (Verdict::Other, face::LAB)
        } else {
            (Verdict::Same, 0)
        };
        let changed = if set == face::HUMAN { human } else { lab };
        let bits = || face::WORDS.iter().map(|w| w.0).filter(|b| set & b != 0);
        let mut need = 0;
        // 숨는 데에는 하나만 들켜도 충분할 때가 많다. 그래서 하나씩만 바꿔 본다
        if verdict == Verdict::Shy {
            for b in bits() {
                if go(b)? == changed {
                    need |= b;
                }
            }
        }
        let alone = need != 0;
        if need == 0 {
            // 하나씩 되돌려 보며 꼭 필요한 것만 남긴다
            need = set;
            for b in bits() {
                if go(need & !b)? == changed {
                    need &= !b;
                }
            }
        }
        let alone = alone || need.count_ones() == 1;
        Ok(Twice { alone, verdict, lives: [usual.clone(), human.clone(), lab.clone()], why: face::WORDS.iter().filter(|w| need & w.0 != 0).copied().collect() })
    }
}
/// 한 번에 끝까지
pub fn twice(m: &Machine) -> Twice {
    let mut t = Twin::new(m);
    loop {
        match t.judge() {
            Ok(r) => return r,
            Err(bits) => {
                let mut w = t.world(bits);
                while t.live(&mut w, 5_000_000) {}
                t.learn(bits, &w);
            }
        }
    }
}
