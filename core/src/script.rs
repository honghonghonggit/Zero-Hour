//! 범인 찾기가 자바스크립트를 사람의 말로 옮길 때 쓰는 것. 스크립트는 실행기(guest/script)가 대신 돌리므로, 범인으로 찾은 명령은 늘 실행기 안에 있다.
//! 실행기가 내보낸 이정표(ZhScript)를 따라 그 순간의 메모리에서 "지금 어느 함수의 몇째 줄인가"를 읽는다.
use crate::mem::Mem;
use crate::win::Kernel;

/// 이정표에 적힌 차례(guest/script/main.c)
enum Post { Frame, Doing, FrameFn, At, Up, Name, Hint, Kind, Src, From, NodeT, NodeOp, NodePos, StrS, StrLen, Bin, AsgOp }
use Post::*;

pub struct Here {
    /// 함수의 자리. 같은 함수인지 견줄 때만 쓴다
    pub func: u32,
    pub name: String,
    pub line: u32,
    /// 지금 줄의 앞뒤. (줄 번호, 글자)
    pub around: Vec<(u32, String)>,
    /// 지금 하고 있는 셈. 기계어 이름으로 적어 화면이 exe와 같은 말로 풀어 쓴다
    pub op: &'static str,
}
struct Map<'a> {
    m: &'a Mem,
    at: u32,
}
impl Map<'_> {
    fn n(&self, a: u32) -> Option<u32> {
        self.m.read(a, 4).ok()
    }
    fn post(&self, p: Post) -> Option<u32> {
        self.n(self.at + 4 * p as u32)
    }
    /// 물건 a의 p번 칸
    fn get(&self, a: u32, p: Post) -> Option<u32> {
        self.n(a.wrapping_add(self.post(p)?))
    }
    fn wide(&self, at: u32, len: u32) -> Option<Vec<u16>> {
        Some(self.m.read_bytes(at, len * 2).ok()?.chunks(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect())
    }
    fn word(&self, s: u32) -> Option<String> {
        let (at, len) = (self.get(s, StrS)?, self.get(s, StrLen)?);
        (at != 0 && len > 0 && len < 200).then(|| self.wide(at, len).map(|w| String::from_utf16_lossy(&w))).flatten()
    }
    fn ascii(&self, a: u32) -> Option<String> {
        let b: Vec<u8> = (a..a + 64).map_while(|a| self.m.read8(a).ok()).take_while(|c| *c != 0).collect();
        String::from_utf8(b).ok()
    }
}
/// 지금 도는 프로그램이 스크립트 실행기인가
pub fn is_host(k: &Kernel) -> bool {
    k.modules.first().is_some_and(|d| d.exports.contains_key("ZhScript"))
}
fn map<'a>(m: &'a Mem, k: &Kernel) -> Option<Map<'a>> {
    let d = k.modules.first()?;
    Some(Map { m, at: *d.ords.get(d.exports.get("ZhScript")?)? })
}
/// 스크립트의 코드가 시작되었나. 그 전은 실행기가 저를 차리는 때다
pub fn running(m: &Mem, k: &Kernel) -> bool {
    map(m, k).and_then(|s| s.n(s.post(Frame)?)).is_some_and(|f| f != 0)
}
/// 지금 일하고 있는 기능의 이름. 예: ADODB.Stream.Read, Math.random
pub fn doing(m: &Mem, k: &Kernel) -> Option<String> {
    let s = map(m, k)?;
    let at = s.post(Doing)?;
    let (kind, name) = (s.n(at)?, s.n(at + 4)?);
    let name = s.ascii(name).filter(|n| name != 0 && !n.is_empty())?;
    let kind = s.ascii(kind).unwrap_or_default();
    Some(match name.as_str() {
        "random" => "Math.random".into(),
        _ if kind.is_empty() => name,
        _ => format!("{kind}.{name}"),
    })
}
fn line_of(src: &[u16], pos: usize) -> u32 {
    src[..pos.min(src.len())].iter().filter(|c| **c == 10).count() as u32 + 1
}
pub fn here(m: &Mem, k: &Kernel) -> Option<Here> {
    let s = map(m, k)?;
    let f = s.n(s.post(Frame)?)?;
    if f == 0 {
        return None;
    }
    let (func, at) = (s.get(f, FrameFn)?, s.get(f, At)?);
    let text = |func: u32| -> Option<Vec<u16>> {
        let src = s.get(func, Src)?; // {글자, 길이, 이름}
        s.wide(s.n(src)?, s.n(src + 4)?)
    };
    let src = text(func)?;
    let pos = if at != 0 { s.get(at, NodePos)? as usize } else { s.get(func, From)? as usize };
    let line = line_of(&src, pos);
    let mut op = "";
    if at != 0 {
        let t = s.get(at, NodeT)? & 255;
        if t == s.post(Bin)? || t == s.post(AsgOp)? {
            op = ["add", "sub", "imul", "div", "div", "shl", "sar", "shr", "and", "or", "xor"].get((s.get(at, NodeOp)? & 255) as usize).copied().unwrap_or("");
        }
    }
    // 압축해 둔 스크립트는 한 줄이 아주 길다. 지금 자리의 앞뒤만 보여 준다
    let lines: Vec<&[u16]> = src.split(|c| *c == 10).collect();
    let from = (line as usize).saturating_sub(5);
    let start: usize = lines[..line as usize - 1].iter().map(|l| l.len() + 1).sum();
    let around = lines.iter().enumerate().skip(from).take(9).map(|(i, l)| {
        let (i, cut) = (i as u32 + 1, if i as u32 + 1 == line && l.len() > 160 { (pos - start).saturating_sub(60) } else { 0 });
        let t = String::from_utf16_lossy(&l[cut..l.len().min(cut + 160)]);
        (i, format!("{}{}{}", if cut > 0 { "…" } else { "" }, t.trim_end(), if l.len() > cut + 160 { "…" } else { "" }))
    });
    let around = around.collect();
    // eval로 만든 글이나 맨 바깥이면 그렇게 말하고, 이름 없는 함수는 담아 둔 변수의 이름이나 줄 번호로 부른다
    let named = |func: u32| -> Option<String> {
        let kind = s.get(func, Kind)? & 255;
        Some(match kind {
            0 => match s.word(s.get(func, Name)?).or(s.word(s.get(func, Hint)?)) {
                Some(n) => n,
                None => format!("이름 없는 함수({}째 줄)", line_of(&text(func)?, s.get(func, From)? as usize)),
            },
            1 => "맨 바깥(함수 밖)".into(),
            _ => "eval로 실행한 글".into(),
        })
    };
    // 이름 없는 함수라면 그것을 부른 이름 있는 함수까지 적는다
    let mut name = named(func)?;
    let mut up = s.get(f, Up)?;
    for _ in 0..64 {
        if up == 0 || !name.starts_with("이름 없는") {
            break;
        }
        let who = s.get(up, FrameFn)?;
        let n = named(who)?;
        if who != func && !n.starts_with("이름 없는") && s.get(who, Kind)? & 255 == 0 {
            name = format!("{n} 안의 {name}");
            break;
        }
        up = s.get(up, Up)?;
    }
    Some(Here { func, name, line, around, op })
}

/// 스크립트 파일에서 "박힌 값"으로 칠 자리: 따옴표 속의 글자와, 둘 넘게 늘어놓은 배열 속의 숫자.
/// 셈에 적힌 숫자(& 255 따위)까지 치면 값을 바꾸기만 하는 스크립트에도 열쇠가 있다고 누명을 씌운다.
/// 정규식은 가리지 못할 때가 있지만, 그 속의 글자가 열쇠가 되는 일은 없다.
pub fn literals(b: &[u8]) -> Vec<bool> {
    let mut out = vec![false; b.len()];
    let mut open: Vec<(u8, usize, bool)> = vec![]; // 괄호, 시작, 쉼표가 있었나
    let mut nums: Vec<(usize, usize, usize)> = vec![]; // 숫자의 시작, 끝, 몇 겹
    let (mut i, mut last) = (0, b'(');
    while i < b.len() {
        let c = b[i];
        match c {
            b'/' if b.get(i + 1) == Some(&b'/') => while i < b.len() && b[i] != 10 { i += 1 },
            b'/' if b.get(i + 1) == Some(&b'*') => {
                i += 2;
                while i + 1 < b.len() && !(b[i] == b'*' && b[i + 1] == b'/') { i += 1 }
                i += 2;
                continue;
            }
            b'/' if b"(,=:[!&|?{};\n".contains(&last) => {
                let (mut j, mut set) = (i + 1, false);
                while j < b.len() && b[j] != 10 && (set || b[j] != b'/') {
                    match b[j] { b'\\' => j += 1, b'[' => set = true, b']' => set = false, _ => {} }
                    j += 1;
                }
                i = j;
                last = b'/';
            }
            b'"' | b'\'' => {
                let s = i + 1;
                i = s;
                while i < b.len() && b[i] != c && b[i] != 10 { i += 1 + (b[i] == b'\\') as usize }
                let e = i.min(b.len());
                out[s.min(e)..e].fill(true);
                last = c;
            }
            b'(' | b'[' | b'{' => { open.push((c, i, false)); last = c }
            b')' | b']' | b'}' => {
                let top = open.pop();
                let deep = open.len() + 1;
                let list = top.is_some_and(|t| t.0 == b'[' && t.2);
                while let Some(&(s, e, d)) = nums.last().filter(|n| n.2 >= deep) {
                    if d == deep && list { out[s..e].fill(true) }
                    nums.pop();
                }
                last = c;
            }
            b',' => { if let Some(t) = open.last_mut() { t.2 = true } last = c }
            b'0'..=b'9' if last == b'[' || last == b',' || last == b'-' => {
                let s = i;
                while i < b.len() && (b[i].is_ascii_alphanumeric() || b[i] == b'.') { i += 1 }
                let next = b[i..].iter().find(|c| !c.is_ascii_whitespace());
                if open.last().is_some_and(|t| t.0 == b'[') && matches!(next, Some(b',' | b']')) { nums.push((s, i, open.len())) }
                last = b'0';
                continue;
            }
            c if c.is_ascii_whitespace() => {}
            _ => last = c,
        }
        i += 1;
    }
    out
}
