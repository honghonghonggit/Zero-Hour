//! .NET 실행 파일 속의 표 읽기(ECMA-335 II편). 표는 옮기지 않고 파일에서 그때그때 읽는다.
use std::collections::HashMap;
use std::rc::Rc;

pub const MODULE: usize = 0x00;
pub const TYPEREF: usize = 0x01;
pub const TYPEDEF: usize = 0x02;
pub const FIELD: usize = 0x04;
pub const METHOD: usize = 0x06;
pub const PARAM: usize = 0x08;
pub const IFACEIMPL: usize = 0x09;
pub const MEMBERREF: usize = 0x0a;
pub const CONSTANT: usize = 0x0b;
pub const ATTRIBUTE: usize = 0x0c;
pub const MARSHAL: usize = 0x0d;
pub const LAYOUT: usize = 0x0f;
pub const FIELDLAYOUT: usize = 0x10;
pub const SIGNATURE: usize = 0x11;
pub const EVENTMAP: usize = 0x12;
pub const EVENT: usize = 0x14;
pub const PROPMAP: usize = 0x15;
pub const PROPERTY: usize = 0x17;
pub const SEMANTICS: usize = 0x18;
pub const IMPL: usize = 0x19;
pub const MODULEREF: usize = 0x1a;
pub const TYPESPEC: usize = 0x1b;
pub const IMPLMAP: usize = 0x1c;
pub const FIELDRVA: usize = 0x1d;
pub const ASSEMBLY: usize = 0x20;
pub const ASSEMBLYREF: usize = 0x23;
pub const FILE: usize = 0x26;
pub const EXPORTED: usize = 0x27;
pub const RESOURCE: usize = 0x28;
pub const NESTED: usize = 0x29;
pub const GENPARAM: usize = 0x2a;
pub const METHODSPEC: usize = 0x2b;
pub const CONSTRAINT: usize = 0x2c;

/// 칸의 종류: 2나 4는 바이트 수, S는 글자, G는 GUID, B는 덩어리, T(n)은 표 n의 줄 번호, C(n)은 여러 표 가운데 하나를 가리키는 값
#[derive(Clone, Copy)]
enum Col {
    N(u8),
    S,
    G,
    B,
    T(usize),
    C(usize),
}
use Col::*;
const NO: usize = 99;
/// 여러 표를 가리키는 값의 종류: 아래쪽 비트 수와, 그 비트가 고르는 표
const CODED: [(u32, &[usize]); 13] = [
    (2, &[TYPEDEF, TYPEREF, TYPESPEC]),
    (2, &[FIELD, PARAM, PROPERTY]),
    (5, &[METHOD, FIELD, TYPEREF, TYPEDEF, PARAM, IFACEIMPL, MEMBERREF, MODULE, 0x0e, PROPERTY, EVENT, SIGNATURE, MODULEREF, TYPESPEC, ASSEMBLY, ASSEMBLYREF, FILE, EXPORTED, RESOURCE, GENPARAM, CONSTRAINT, METHODSPEC]),
    (1, &[FIELD, PARAM]),
    (2, &[TYPEDEF, METHOD, ASSEMBLY]),
    (3, &[TYPEDEF, TYPEREF, MODULEREF, METHOD, TYPESPEC]),
    (1, &[EVENT, PROPERTY]),
    (1, &[METHOD, MEMBERREF]),
    (1, &[FIELD, METHOD]),
    (2, &[FILE, ASSEMBLYREF, EXPORTED]),
    (3, &[NO, NO, METHOD, MEMBERREF, NO]),
    (2, &[MODULE, MODULEREF, ASSEMBLYREF, TYPEREF]),
    (1, &[TYPEDEF, METHOD]),
];
pub const TYPE_DEF_OR_REF: usize = 0;
const COLS: [&[Col]; 0x2d] = [
    &[N(2), S, G, G, G],
    &[C(11), S, S],
    &[N(4), S, S, C(0), T(FIELD), T(METHOD)],
    &[T(FIELD)],
    &[N(2), S, B],
    &[T(METHOD)],
    &[N(4), N(2), N(2), S, B, T(PARAM)],
    &[T(PARAM)],
    &[N(2), N(2), S],
    &[T(TYPEDEF), C(0)],
    &[C(5), S, B],
    &[N(2), C(1), B],
    &[C(2), C(10), B],
    &[C(3), B],
    &[N(2), C(4), B],
    &[N(2), N(4), T(TYPEDEF)],
    &[N(4), T(FIELD)],
    &[B],
    &[T(TYPEDEF), T(EVENT)],
    &[T(EVENT)],
    &[N(2), S, C(0)],
    &[T(TYPEDEF), T(PROPERTY)],
    &[T(PROPERTY)],
    &[N(2), S, B],
    &[N(2), T(METHOD), C(6)],
    &[T(TYPEDEF), C(7), C(7)],
    &[S],
    &[B],
    &[N(2), C(8), S, T(MODULEREF)],
    &[N(4), T(FIELD)],
    &[N(4), N(4)],
    &[N(4)],
    &[N(4), N(2), N(2), N(2), N(2), N(4), B, S, S],
    &[N(4)],
    &[N(4), N(4), N(4)],
    &[N(2), N(2), N(2), N(2), N(4), B, S, S, B],
    &[N(4), T(ASSEMBLYREF)],
    &[N(4), N(4), N(4), T(ASSEMBLYREF)],
    &[N(4), S, B],
    &[N(4), N(4), S, S, C(9)],
    &[N(4), N(4), S, C(9)],
    &[T(TYPEDEF), T(TYPEDEF)],
    &[N(2), N(2), C(12), S],
    &[C(7), B],
    &[T(GENPARAM), C(0)],
];

#[derive(Clone, Default)]
struct Table {
    rows: u32,
    at: usize,
    width: usize,
    /// 칸마다 줄 안의 자리와 크기
    cols: Vec<(usize, usize)>,
}

/// 어셈블리 하나
pub struct Meta {
    pub b: Rc<Vec<u8>>,
    /// 구역: 메모리 자리, 크기, 파일 자리
    sections: Vec<(u32, u32, u32)>,
    strings: (usize, usize),
    user: (usize, usize),
    blobs: (usize, usize),
    guids: (usize, usize),
    tables: Vec<Table>,
    pub name: String,
    pub entry: u32,
    pub resources: u32,
    /// 머리글의 표시. 1: IL만 있음, 2: 32비트에서만
    pub flags: u32,
    pub version: String,
    /// "이름공간.이름" → 형 줄 번호(다른 형 안에 든 것은 빼고)
    pub types: HashMap<String, u32>,
    /// 안에 든 형 → 바깥 형
    pub outer: HashMap<u32, u32>,
    pub inner: HashMap<u32, Vec<u32>>,
}

/// 덩어리에서 차례로 읽는다.
#[derive(Clone)]
pub struct Blob<'a> {
    pub b: &'a [u8],
    pub i: usize,
}
impl<'a> Blob<'a> {
    pub fn new(b: &'a [u8]) -> Self {
        Blob { b, i: 0 }
    }
    pub fn u8(&mut self) -> u8 {
        self.i += 1;
        self.b.get(self.i - 1).copied().unwrap_or(0)
    }
    pub fn peek(&self) -> u8 {
        self.b.get(self.i).copied().unwrap_or(0)
    }
    pub fn done(&self) -> bool {
        self.i >= self.b.len()
    }
    /// 1, 2, 4바이트로 줄여 적은 수
    pub fn num(&mut self) -> u32 {
        let a = self.u8() as u32;
        if a & 0x80 == 0 {
            a
        } else if a & 0x40 == 0 {
            (a & 0x3f) << 8 | self.u8() as u32
        } else {
            (a & 0x1f) << 24 | (self.u8() as u32) << 16 | (self.u8() as u32) << 8 | self.u8() as u32
        }
    }
    pub fn signed(&mut self) -> i32 {
        let from = self.i;
        let v = self.num();
        let bits = [0, 7, 14, 0, 29][(self.i - from).min(4)];
        if v & 1 != 0 { (v >> 1) as i32 - (1 << (bits - 1)) } else { (v >> 1) as i32 }
    }
    pub fn fixed(&mut self, n: usize) -> u64 {
        (0..n).fold(0, |v, i| v | (self.u8() as u64) << (8 * i))
    }
    /// 형을 가리키는 값(TypeDefOrRef)
    pub fn token(&mut self) -> u32 {
        let v = self.num();
        coded(0, v)
    }
    /// 속성 값 속의 글자. 없으면(0xff) None
    pub fn text(&mut self) -> Option<String> {
        if self.peek() == 0xff {
            self.i += 1;
            return None;
        }
        let n = self.num() as usize;
        let s = self.b.get(self.i..self.i + n).unwrap_or(&[]);
        self.i += n;
        Some(String::from_utf8_lossy(s).into())
    }
}
fn coded(kind: usize, v: u32) -> u32 {
    let (bits, to) = CODED[kind];
    let t = to.get((v & ((1 << bits) - 1)) as usize).copied().unwrap_or(NO);
    if v >> bits == 0 { 0 } else { (t as u32) << 24 | v >> bits }
}

fn rd(b: &[u8], a: usize, n: usize) -> Result<u32, String> {
    let s = b.get(a..a + n).ok_or(".NET 정보가 잘려 있어요")?;
    Ok(s.iter().rev().fold(0, |v, x| v << 8 | *x as u32))
}

impl Meta {
    pub fn parse(b: Rc<Vec<u8>>) -> Result<Meta, String> {
        let pe = rd(&b, 60, 4)? as usize;
        let long = rd(&b, pe + 24, 2)? == 0x20b;
        let ns = rd(&b, pe + 6, 2)? as usize;
        let first = pe + 24 + rd(&b, pe + 20, 2)? as usize;
        let mut sections = vec![];
        for i in 0..ns {
            let s = first + 40 * i;
            sections.push((rd(&b, s + 12, 4)?, rd(&b, s + 8, 4)?.max(rd(&b, s + 16, 4)?), rd(&b, s + 20, 4)?));
        }
        let at = |rva: u32| sections.iter().find(|s| rva.wrapping_sub(s.0) < s.1).map(|s| (rva - s.0 + s.2) as usize).ok_or(".NET 정보의 자리가 이상해요".to_string());
        let clr = at(rd(&b, pe + 24 + if long { 112 } else { 96 } + 14 * 8, 4)?)?;
        let root = at(rd(&b, clr + 8, 4)?)?;
        if rd(&b, root, 4)? != 0x424a_5342 {
            return Err(".NET 정보의 표시가 없어요".into());
        }
        let vl = rd(&b, root + 12, 4)? as usize;
        let version = String::from_utf8_lossy(b.get(root + 16..root + 16 + vl).unwrap_or(&[])).trim_end_matches('\0').to_string();
        let mut p = root + 16 + vl;
        let count = rd(&b, p + 2, 2)?;
        p += 4;
        let (mut strings, mut user, mut blobs, mut guids, mut heap) = ((0, 0), (0, 0), (0, 0), (0, 0), 0);
        for _ in 0..count {
            let (o, n) = (root + rd(&b, p, 4)? as usize, rd(&b, p + 4, 4)? as usize);
            let name: String = b[p + 8..].iter().take(32).take_while(|c| **c != 0).map(|c| *c as char).collect();
            match name.as_str() {
                "#Strings" => strings = (o, n),
                "#US" => user = (o, n),
                "#Blob" => blobs = (o, n),
                "#GUID" => guids = (o, n),
                "#~" | "#-" => heap = o,
                _ => {}
            }
            p += 8 + (name.len() + 4 & !3);
        }
        let wide = rd(&b, heap + 6, 1)?;
        let valid = rd(&b, heap + 8, 4)? as u64 | (rd(&b, heap + 12, 4)? as u64) << 32;
        let mut p = heap + 24;
        let mut tables = vec![Table::default(); 0x2d];
        for i in 0..64 {
            if valid >> i & 1 != 0 {
                if i >= 0x2d {
                    return Err(".NET 정보에 모르는 표가 있어요".into());
                }
                tables[i].rows = rd(&b, p, 4)?;
                p += 4;
            }
        }
        let rows: Vec<u32> = tables.iter().map(|t| t.rows).collect();
        let size = |c: Col| match c {
            N(n) => n as usize,
            S => if wide & 1 != 0 { 4 } else { 2 },
            G => if wide & 2 != 0 { 4 } else { 2 },
            B => if wide & 4 != 0 { 4 } else { 2 },
            T(t) => if rows[t] > 0xffff { 4 } else { 2 },
            C(k) => {
                let most = CODED[k].1.iter().filter(|t| **t != NO).map(|t| rows[*t]).max().unwrap_or(0);
                if most >= 1 << (16 - CODED[k].0) { 4 } else { 2 }
            }
        };
        for (i, t) in tables.iter_mut().enumerate() {
            let mut o = 0;
            for c in COLS[i] {
                t.cols.push((o, size(*c)));
                o += size(*c);
            }
            (t.width, t.at) = (o, p);
            p += o * t.rows as usize;
        }
        if p > b.len() {
            return Err(".NET 정보가 잘려 있어요".into());
        }
        let (flags, entry, resources) = (rd(&b, clr + 16, 4)?, rd(&b, clr + 20, 4)?, rd(&b, clr + 24, 4)?);
        let mut m = Meta { sections, strings, user, blobs, guids, tables, name: String::new(), entry, resources, flags, version, types: HashMap::new(), outer: HashMap::new(), inner: HashMap::new(), b };
        m.name = if m.rows(ASSEMBLY) > 0 { m.str(ASSEMBLY, 1, 7) } else { String::new() };
        for i in 1..=m.rows(NESTED) {
            let (a, o) = (m.get(NESTED, i, 0), m.get(NESTED, i, 1));
            m.outer.insert(a, o);
            m.inner.entry(o).or_default().push(a);
        }
        for i in 1..=m.rows(TYPEDEF) {
            if !m.outer.contains_key(&i) {
                m.types.insert(join(&m.str(TYPEDEF, i, 2), &m.str(TYPEDEF, i, 1)), i);
            }
        }
        Ok(m)
    }
    pub fn rows(&self, t: usize) -> u32 {
        self.tables[t].rows
    }
    /// 표 t의 row번째 줄(1부터), c번째 칸의 값
    pub fn get(&self, t: usize, row: u32, c: usize) -> u32 {
        let x = &self.tables[t];
        if row == 0 || row > x.rows {
            return 0;
        }
        let (o, n) = x.cols[c];
        let a = x.at + (row as usize - 1) * x.width + o;
        if n == 2 { u16::from_le_bytes([self.b[a], self.b[a + 1]]) as u32 } else { rd(&self.b, a, n).unwrap_or(0) }
    }
    /// 여러 표 가운데 하나를 가리키는 칸을 "표 번호 << 24 | 줄"로
    pub fn tok(&self, t: usize, row: u32, c: usize) -> u32 {
        let C(k) = COLS[t][c] else { unreachable!() };
        coded(k, self.get(t, row, c))
    }
    pub fn str(&self, t: usize, row: u32, c: usize) -> String {
        self.string(self.get(t, row, c))
    }
    fn string(&self, i: u32) -> String {
        String::from_utf8_lossy(self.raw(i)).into()
    }
    fn raw(&self, i: u32) -> &[u8] {
        let s = self.b.get(self.strings.0 + i as usize..self.strings.0 + self.strings.1).unwrap_or(&[]);
        &s[..s.iter().position(|c| *c == 0).unwrap_or(s.len())]
    }
    /// 글자를 새로 만들지 않고 견준다.
    pub fn named(&self, t: usize, row: u32, c: usize, s: &str) -> bool {
        self.raw(self.get(t, row, c)) == s.as_bytes()
    }
    pub fn blob(&self, t: usize, row: u32, c: usize) -> &[u8] {
        self.lump(self.blobs, self.get(t, row, c))
    }
    fn lump(&self, h: (usize, usize), i: u32) -> &[u8] {
        let Some(s) = self.b.get(h.0 + i as usize..h.0 + h.1) else { return &[] };
        let mut b = Blob::new(s);
        let n = b.num() as usize;
        s.get(b.i..b.i + n).unwrap_or(&[])
    }
    /// 프로그램에 적힌 글자 상수(ldstr)
    pub fn text(&self, i: u32) -> Vec<u16> {
        self.lump(self.user, i).chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect()
    }
    /// 그 글자 상수가 놓인 메모리 자리(상대 주소)
    pub fn text_at(&self, i: u32) -> Option<u32> {
        let p = self.lump(self.user, i);
        let o = (p.as_ptr() as usize).checked_sub(self.b.as_ptr() as usize).filter(|o| *o < self.b.len())? as u32;
        self.sections.iter().find(|s| o.wrapping_sub(s.2) < s.1).map(|s| o - s.2 + s.0)
    }
    pub fn guid(&self, t: usize, row: u32, c: usize) -> [u8; 16] {
        let i = self.get(t, row, c).max(1) as usize - 1;
        self.b.get(self.guids.0 + 16 * i..self.guids.0 + 16 * i + 16).map_or([0; 16], |b| b.try_into().unwrap())
    }
    /// 줄 row가 거느린 다른 표의 줄들(형의 필드, 메서드의 인자 등). 다음 줄이 가리키는 곳 앞까지다.
    pub fn span(&self, t: usize, row: u32, c: usize, to: usize) -> std::ops::Range<u32> {
        let a = self.get(t, row, c);
        let e = if row < self.rows(t) { self.get(t, row + 1, c) } else { self.rows(to) + 1 };
        a..e.max(a)
    }
    /// 칸 c가 v인 줄들. 정렬된 표여도 순서를 믿지 않는다.
    pub fn find(&self, t: usize, c: usize, v: u32) -> impl Iterator<Item = u32> + '_ {
        (1..=self.rows(t)).filter(move |i| if matches!(COLS[t][c], C(_)) { self.tok(t, *i, c) == v } else { self.get(t, *i, c) == v })
    }
    /// 정렬된 표에서 칸 c가 v인 첫 줄. 큰 표를 자주 찾을 때 쓴다.
    pub fn first(&self, t: usize, c: usize, v: u32) -> Option<u32> {
        let key = |i: u32| self.get(t, i, c);
        let (mut a, mut b) = (1, self.rows(t) + 1);
        while a < b {
            let m = (a + b) / 2;
            if key(m) < v { a = m + 1 } else { b = m }
        }
        (a <= self.rows(t) && key(a) == v).then_some(a)
    }
    /// 정렬된 표에서 여러 표를 가리키는 칸을 찾을 때 쓸 값
    pub fn code(kind: usize, table: usize, row: u32) -> u32 {
        let (bits, to) = CODED[kind];
        row << bits | to.iter().position(|t| *t == table).unwrap_or(0) as u32
    }
    /// 메모리 자리 → 파일 자리
    pub fn at(&self, rva: u32) -> Option<usize> {
        self.sections.iter().find(|s| rva.wrapping_sub(s.0) < s.1).map(|s| (rva - s.0 + s.2) as usize)
    }
    /// 메서드 줄이 속한 형
    pub fn owner(&self, c: usize, row: u32) -> u32 {
        let (mut a, mut b) = (1, self.rows(TYPEDEF));
        while a < b {
            let m = (a + b + 1) / 2;
            if self.get(TYPEDEF, m, c) <= row { a = m } else { b = m - 1 }
        }
        a
    }
    pub fn full_name(&self, row: u32) -> String {
        let n = self.str(TYPEDEF, row, 1);
        match self.outer.get(&row) {
            Some(o) => format!("{}+{n}", self.full_name(*o)),
            None => join(&self.str(TYPEDEF, row, 2), &n),
        }
    }
    /// 메서드의 몸
    pub fn body(&self, row: u32) -> Option<Code> {
        let rva = self.get(METHOD, row, 0);
        if rva == 0 || self.get(METHOD, row, 1) & 3 != 0 {
            return None;
        }
        let at = self.at(rva)?;
        let h = *self.b.get(at)?;
        if h & 3 == 2 {
            let n = h as usize >> 2;
            return Some(Code { rva: rva + 1, il: at + 1..at + 1 + n, stack: 8, locals: 0, zero: false, clauses: vec![] });
        }
        let f = rd(&self.b, at, 2).ok()?;
        let n = rd(&self.b, at + 4, 4).ok()? as usize;
        let (stack, locals) = (rd(&self.b, at + 2, 2).ok()?, rd(&self.b, at + 8, 4).ok()?);
        let head = (f as usize >> 12) * 4;
        let mut clauses = vec![];
        let mut p = at + head + n;
        let mut more = f & 8 != 0;
        while more {
            p = p + 3 & !3;
            let k = rd(&self.b, p, 1).ok()?;
            more = k & 0x80 != 0;
            let fat = k & 0x40 != 0;
            let size = if fat { rd(&self.b, p, 4).ok()? as usize >> 8 } else { rd(&self.b, p + 1, 1).ok()? as usize };
            if k & 1 != 0 {
                // 옛 비주얼 베이직 컴파일러는 크기에 머리 4바이트를 빼고 적는다. 진짜 .NET처럼 나눈 몫만 본다
                for i in 0..size / if fat { 24 } else { 12 } {
                    let q = p + 4 + i * if fat { 24 } else { 12 };
                    let w: Vec<u32> = if fat { (0..6).map(|j| rd(&self.b, q + 4 * j, 4).unwrap_or(0)).collect() } else { [(0, 2), (2, 2), (4, 1), (5, 2), (7, 1), (8, 4)].map(|(o, n)| rd(&self.b, q + o, n).unwrap_or(0)).to_vec() };
                    clauses.push(Clause { kind: w[0], from: w[1], to: w[1] + w[2], at: w[3], end: w[3] + w[4], token: w[5] });
                }
            }
            p += size;
        }
        Some(Code { rva: rva + head as u32, il: at + head..at + head + n, stack, locals, zero: f & 16 != 0, clauses })
    }
}
pub fn join(ns: &str, n: &str) -> String {
    if ns.is_empty() { n.into() } else { format!("{ns}.{n}") }
}

pub struct Code {
    pub rva: u32,
    /// 파일에서 명령이 있는 자리
    pub il: std::ops::Range<usize>,
    pub stack: u32,
    pub locals: u32,
    pub zero: bool,
    pub clauses: Vec<Clause>,
}
/// 예외 처리 구역. kind: 0 잡기, 1 거르기, 2 마무리, 4 잘못됐을 때만
#[derive(Clone, Copy, Debug)]
pub struct Clause {
    pub kind: u32,
    pub from: u32,
    pub to: u32,
    pub at: u32,
    pub end: u32,
    pub token: u32,
}
