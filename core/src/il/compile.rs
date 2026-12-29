//! .NET의 명령(IL)을 돌리기 좋은 모양으로 바꾼다.
//!
//! IL은 "쌓고 더하고 꺼내는" 스택 기계의 말이다. 그런데 어느 명령 앞에서든 스택의 높이가 정해져 있으므로, 칸마다 함수의
//! 틀(frame) 속 정해진 자리를 줄 수 있다. 그러면 `쌓고 쌓고 더하고 꺼내기` 넷이 "a = b + c" 하나가 된다.
//! 틀은 가짜 PC의 스택 메모리에 있다. 그래서 되감기 기록과 값의 내력이 x86 프로그램과 똑같이 남는다.
//!
//! 틀의 모양: [부른 쪽의 틀, 부른 명령, 메서드, 표시] 4바이트씩 · 인자 · 예외 처리 기록(구역마다 16바이트) · 지역 변수 · 스택 칸
use super::meta::*;
use super::types::*;

pub const HEAD: u32 = 16;
/// 배열과 글자의 길이가 있는 자리, 글자 내용의 자리, 배열 내용의 자리
pub const LEN: u32 = 8;
pub const CHARS: u32 = 12;
pub const ITEMS: u32 = 16;

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
#[repr(u8)]
pub enum K {
    Mov4,
    Mov8,
    MovN,
    Set4,
    Set8,
    Zero,
    Lea,
    Add4,
    Sub4,
    Mul4,
    And4,
    Or4,
    Xor4,
    Shl4,
    Shr4,
    Ushr4,
    Div4,
    Add8,
    Sub8,
    Mul8,
    And8,
    Or8,
    Xor8,
    Shl8,
    Shr8,
    Ushr8,
    Div8,
    /// 넘치면 예외. x에 어느 계산인지
    Ovf,
    AddF,
    SubF,
    MulF,
    DivF,
    RemF,
    AddS,
    SubS,
    MulS,
    DivS,
    RemS,
    /// 부호 바꾸기와 뒤집기. x에 종류
    Un,
    Cmp4,
    Cmp8,
    CmpF,
    CmpS,
    Br4,
    Br8,
    BrF,
    BrS,
    Jmp,
    Switch,
    Conv,
    ConvOvf,
    LdI1,
    LdU1,
    LdI2,
    LdU2,
    Ld4,
    Ld8,
    LdN,
    St1,
    St2,
    St4,
    St8,
    StN,
    /// 정해진 주소(정적 필드)에서 읽고 쓰기
    Get,
    Put,
    LdElem,
    LdElemN,
    LdElemA,
    StElem,
    StElemN,
    StElemRef,
    LdLen,
    StrCh,
    New,
    NewArr,
    NewMd,
    MdAddr,
    Box,
    Unbox,
    UnboxAny,
    IsInst,
    Cast,
    Str,
    LdVirtFtn,
    Call,
    CallV,
    CallI,
    Icall,
    Ret,
    Init,
    Throw,
    Rethrow,
    Leave,
    EndFinally,
    EndFilter,
    InitObj,
    LocAlloc,
    CpBlk,
    InitBlk,
    NewDel,
    /// 여러 메서드를 묶은 대리자(delegate)의 다음 것을 부른다
    Many,
    /// 대리자의 BeginInvoke와 EndInvoke. x가 몇 번째 걸음인지 말한다(call.rs later)
    Later,
    /// 스레드마다 따로인 정적 필드의 주소
    Local,
    ChkFinite,
    /// 우리에게 없는 것을 쓰는 자리. 실제로 닿으면 예외가 된다
    Fail,
}
use K::*;

/// 견주는 방법. 뒤의 넷은 부호 없이(실수면 "수가 아님"도 참)
pub const EQ: u16 = 0;
pub const NE: u16 = 1;
pub const LT: u16 = 2;
pub const LE: u16 = 3;
pub const GT: u16 = 4;
pub const GE: u16 = 5;
pub const LTU: u16 = 6;
pub const LEU: u16 = 7;
pub const GTU: u16 = 8;
pub const GEU: u16 = 9;
/// 둘째 재료가 칸이 아니라 명령에 적힌 수(v)라는 표시
pub const IMM: u16 = 0x100;

#[derive(Clone, Copy, Debug)]
pub struct Op {
    pub k: K,
    pub x: u16,
    /// 보통 결과가 들어갈 자리
    pub a: u32,
    pub b: u32,
    pub c: u32,
    pub v: u64,
    /// 메서드 안에서 원래 명령의 자리
    pub il: u32,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Src {
    /// 틀의 칸
    Slot(u32),
    Imm(u64),
    /// 틀의 칸을 가리키는 주소
    Addr(u32),
}
#[derive(Clone, Copy, Debug)]
pub struct Arg {
    pub from: Src,
    pub size: u32,
    /// 불리는 쪽 틀에서의 자리
    pub to: u32,
}
#[derive(Clone, Debug)]
pub struct CallInfo {
    pub args: Vec<Arg>,
    /// 돌려받는 값의 크기. 없으면 0
    pub ret: u32,
}
#[derive(Clone, Debug)]
pub struct Region {
    pub kind: u32,
    pub from: u32,
    pub to: u32,
    pub at: u32,
    pub end: u32,
    /// 처리 코드와 거르는 코드가 시작하는 명령 번호
    pub go: u32,
    pub filter: u32,
    pub catch: Tid,
    /// 틀 속 기록의 자리
    pub rec: u32,
}

pub struct Body {
    pub ops: Vec<Op>,
    pub size: u32,
    /// 시작할 때 0으로 채울 구간
    pub clear: (u32, u32),
    pub calls: Vec<CallInfo>,
    pub tables: Vec<Vec<u32>>,
    pub regions: Vec<Region>,
    /// 바깥으로 나갈 때 거쳐야 하는 마무리 구역들과 갈 곳
    pub leaves: Vec<(Vec<u32>, u32)>,
    /// 예외 물건이 놓일 칸
    pub temp: u32,
    /// 명령이 있는 가짜 PC의 주소
    pub code: u32,
    pub len: u32,
    pub fails: Vec<String>,
}

impl Body {
    /// 몸이 없는 메서드와 다리 틀에 쓰는, 명령 몇 개뿐인 몸
    pub fn only(ops: Vec<Op>, size: u32, fails: Vec<String>) -> Body {
        Body { ops, size: size + 16 & !15, clear: (0, 0), calls: vec![], tables: vec![], regions: vec![], leaves: vec![], temp: 0, code: 0, len: 0, fails }
    }
}

/// 스택 칸 하나의 종류
#[derive(Clone, Copy, PartialEq, Debug)]
enum Ty {
    I4,
    I8,
    F,
    S,
    O,
    V(Tid),
}
#[derive(Clone, Copy, Debug)]
struct Item {
    src: Src,
    ty: Ty,
    /// 이미 이 좁은 모양에 맞게 다듬어져 있다
    narrow: Option<Rep>,
}

struct Var {
    off: u32,
    ty: Tid,
    rep: Rep,
    size: u32,
    /// 주소를 가져간 적이 있어, 모르는 사이에 바뀔 수 있다
    taken: bool,
}

pub fn round(n: u32) -> u32 {
    n.max(1).next_multiple_of(8)
}

struct Work<'a> {
    w: &'a mut Types,
    asm: u32,
    mid: Mid,
    ty: Tid,
    inst: Vec<Tid>,
    args: Vec<Tid>,
    vars: Vec<Var>,
    params: Vec<Var>,
    stack: Vec<Item>,
    temp: u32,
    top: u32,
    scratch: u32,
    b: Body,
    il: u32,
    /// 뒤에서 번호로 바꿀 IL 자리가 a에 적힌 명령들
    jumps: Vec<usize>,
    /// 마지막 명령의 결과 칸을 곧장 지역 변수로 바꿔도 되는가
    fresh: Option<usize>,
}

/// 부르는 쪽이 알아야 할 인자의 자리
pub fn layout(w: &mut Types, m: Mid) -> Res<(Vec<(u32, Tid, u32)>, u32)> {
    let me = w.methods[m as usize].clone();
    let mut at = HEAD;
    let mut v = vec![];
    if !me.fixed() {
        v.push((at, 0, w.ptr.max(4)));
        at += 8;
    }
    for p in &me.params {
        let n = w.room(*p)?.0;
        v.push((at, *p, n));
        at += round(n);
    }
    Ok((v, at))
}

pub fn compile(w: &mut Types, m: Mid) -> Res<Body> {
    let me = w.methods[m as usize].clone();
    let a = w.meta(me.asm);
    let (lay, mut at) = layout(w, m)?;
    let owner = w.types[me.ty as usize].clone();
    let code = a.m.body(me.row).ok_or_else(|| format!("{}.{}의 몸", w.name(me.ty), me.name))?;
    let il: &[u8] = &a.m.b[code.il.clone()];
    let g = Gen { t: &owner.args, m: &me.inst };
    // 값 형의 메서드에서 this는 주소다
    let self_ref = !matches!(owner.shape, Shape::Class | Shape::Iface);
    let params: Vec<Var> = lay.iter().map(|(off, ty, n)| {
        let rep = if *ty == 0 { if self_ref { Rep::Ptr } else { Rep::Obj } } else { w.t(*ty).rep };
        Var { off: *off, ty: *ty, rep, size: *n, taken: false }
    }).collect();
    let mut regions = vec![];
    for c in &code.clauses {
        let catch = if c.kind == 0 { w.soft(me.asm, c.token, g, false)? } else { 0 };
        regions.push(Region { kind: c.kind, from: c.from, to: c.to, at: c.at, end: c.end, go: c.at, filter: c.token, catch, rec: at });
        at += 16;
    }
    let low = at;
    let mut vars = vec![];
    if code.locals != 0 {
        let mut b = Blob::new(a.m.blob(SIGNATURE, code.locals & 0xff_ffff, 0));
        b.u8();
        for _ in 0..b.num() {
            let ty = w.sig(me.asm, &mut b, g)?;
            let n = w.room(ty)?.0;
            vars.push(Var { off: at, ty, rep: w.t(ty).rep, size: n, taken: false });
            at += round(n);
        }
    }
    let body = Body { ops: vec![], size: 0, clear: (low, at), calls: vec![], tables: vec![], regions, leaves: vec![], temp: at, code: a.base + code.rva, len: il.len() as u32, fails: vec![] };
    let mut k = Work { w, mid: m, asm: me.asm, ty: me.ty, inst: me.inst.clone(), args: owner.args.clone(), vars, params, stack: vec![], temp: at, top: at, scratch: at, b: body, il: 0, jumps: vec![], fresh: None };
    k.run(il, me.ret)?;
    Ok(k.b)
}

/// Icall 명령의 v: 메서드와 본체 함수의 번호
pub fn icall_op(w: &Types, m: Mid) -> u64 {
    let me = w.m(m);
    let t = w.t(me.ty);
    let id = super::icall::find(&w.asms[t.asm as usize].m.full_name(t.row), &me.name).unwrap_or(u32::MAX);
    m as u64 | (id as u64) << 32
}

/// 명령 하나의 크기(명령 번호 뒤의 값까지)
fn operand(op: u32) -> usize {
    match op {
        0x0e..=0x13 | 0x1f | 0x2b..=0x37 | 0xde | 0xfe12 | 0xfe19 => 1,
        0xfe09..=0xfe0e => 2,
        0x20 | 0x22 | 0x27..=0x29 | 0x38..=0x44 | 0x6f..=0x75 | 0x79 | 0x7b..=0x81 | 0x8c | 0x8d | 0x8f | 0xa3..=0xa5 | 0xc2 | 0xc6 | 0xd0 | 0xdd | 0xfe06 | 0xfe07 | 0xfe15 | 0xfe16 | 0xfe1c => 4,
        0x21 | 0x23 => 8,
        _ => 0,
    }
}
pub fn next(il: &[u8], p: usize) -> (u32, u64, usize) {
    let mut o = il[p] as u32;
    let mut q = p + 1;
    if o == 0xfe {
        o = 0xfe00 | il.get(q).copied().unwrap_or(0) as u32;
        q += 1;
    }
    let n = operand(o);
    let v = (0..n).fold(0u64, |v, i| v | (il.get(q + i).copied().unwrap_or(0) as u64) << (8 * i));
    q += n;
    if o == 0x45 {
        let c = (0..4).fold(0u32, |v, i| v | (il.get(q + i).copied().unwrap_or(0) as u32) << (8 * i));
        return (o, c as u64, q + 4 + 4 * c as usize);
    }
    (o, v, q)
}

impl Work<'_> {
    fn run(&mut self, il: &[u8], ret: Tid) -> Res<()> {
        // 먼저 훑어서 뛰어드는 자리와 주소를 가져가는 변수를 찾는다
        let mut land = vec![false; il.len() + 1];
        let mut p = 0;
        while p < il.len() {
            let (o, v, q) = next(il, p);
            match o {
                0x2b..=0x37 | 0xde => land[(q as i64 + v as u8 as i8 as i64).clamp(0, il.len() as i64) as usize] = true,
                0x38..=0x44 | 0xdd => land[(q as i64 + v as u32 as i32 as i64).clamp(0, il.len() as i64) as usize] = true,
                0x45 => {
                    for i in 0..v as usize {
                        land[self.case(il, p, i, q)] = true;
                    }
                }
                0x12 | 0xfe0d => self.vars.get_mut(v as usize).into_iter().for_each(|x| x.taken = true),
                0x0f | 0xfe0a => self.params.get_mut(v as usize).into_iter().for_each(|x| x.taken = true),
                _ => {}
            }
            p = q;
        }
        for r in &self.b.regions {
            for a in [r.from, r.at] {
                land[a as usize] = true;
            }
            if r.kind == 1 {
                land[r.filter as usize] = true;
            }
        }
        let mut states: std::collections::HashMap<u32, Vec<Ty>> = Default::default();
        for r in &self.b.regions {
            if r.kind < 2 {
                states.insert(r.at, vec![Ty::O]);
            }
            if r.kind == 1 {
                states.insert(r.filter, vec![Ty::O]);
            }
        }
        let mut index = vec![0u32; il.len() + 1];
        let mut dead = false;
        let mut limit = 0; // constrained. 접두어의 형
        p = 0;
        while p < il.len() {
            let (o, v, q) = next(il, p);
            if land[p] {
                if !dead {
                    self.flush();
                    states.entry(p as u32).or_insert_with(|| self.stack.iter().map(|i| i.ty).collect());
                }
                let s = states.get(&(p as u32)).cloned().unwrap_or_default();
                self.stack.clear();
                for t in s {
                    self.push_slot(t);
                }
                dead = false;
                self.fresh = None;
            }
            index[p] = self.b.ops.len() as u32;
            self.il = p as u32;
            if dead {
                // 닿지 않는 코드. 컴파일러가 뒤에 남겨 둔 것이다
                p = q;
                continue;
            }
            let from = self.jumps.len();
            if o == 0xfe16 {
                limit = self.tok(v as u32)?;
                p = q;
                continue;
            }
            let depth = self.stack.len();
            self.scratch = self.place(depth);
            let r = self.one(o, v, il, p, q, ret, limit);
            limit = 0;
            match r {
                Ok(d) => dead = d,
                Err(e) => {
                    // 없는 형이나 메서드를 쓴다. 이 길로 실제로 오기 전에는 상관없다
                    self.stack.truncate(depth);
                    self.b.fails.push(e);
                    let n = self.b.fails.len() as u64 - 1;
                    self.emit(Fail, 0, 0, 0, 0, n);
                    dead = true;
                }
            }
            for j in self.jumps[from..].to_vec() {
                let t = self.b.ops[j].a;
                states.entry(t).or_insert_with(|| self.stack.iter().map(|i| i.ty).collect());
            }
            if o == 0x45 {
                let t = self.b.tables.last().unwrap().clone();
                for t in t {
                    states.entry(t).or_insert_with(|| self.stack.iter().map(|i| i.ty).collect());
                }
            }
            p = q;
        }
        index[il.len()] = self.b.ops.len() as u32;
        self.emit(Fail, 0, 0, 0, 0, u64::MAX);
        for j in &self.jumps {
            self.b.ops[*j].a = index[(self.b.ops[*j].a as usize).min(il.len())];
        }
        for t in &mut self.b.tables {
            t.iter_mut().for_each(|x| *x = index[(*x as usize).min(il.len())]);
        }
        for l in &mut self.b.leaves {
            l.1 = index[(l.1 as usize).min(il.len())];
        }
        for r in &mut self.b.regions {
            r.go = index[r.at as usize];
            if r.kind == 1 {
                r.filter = index[r.filter as usize];
            }
        }
        self.b.size = round(self.top) + 16 & !15;
        Ok(())
    }
    fn case(&self, il: &[u8], p: usize, i: usize, q: usize) -> usize {
        let a = p + 5 + 4 * i;
        let d = (0..4).fold(0u32, |v, j| v | (il.get(a + j).copied().unwrap_or(0) as u32) << (8 * j)) as i32;
        (q as i64 + d as i64).clamp(0, il.len() as i64) as usize
    }

    fn g(&self) -> (Vec<Tid>, Vec<Tid>) {
        (self.args.clone(), self.inst.clone())
    }
    fn tok(&mut self, t: u32) -> Res<Tid> {
        let (a, b) = self.g();
        self.w.token(self.asm, t, Gen { t: &a, m: &b })
    }
    fn emit(&mut self, k: K, x: u16, a: u32, b: u32, c: u32, v: u64) -> usize {
        self.b.ops.push(Op { k, x, a, b, c, v, il: self.il });
        self.fresh = None;
        self.b.ops.len() - 1
    }

    // ---- 스택 흉내 ----

    fn wide(&self, t: Ty) -> u32 {
        match t {
            Ty::I4 | Ty::S | Ty::O => 4,
            Ty::I8 | Ty::F => 8,
            Ty::V(t) => self.w.t(t).size,
        }
    }
    /// 스택의 i번째 칸이 차지할 틀의 자리
    fn place(&self, i: usize) -> u32 {
        self.temp + self.stack[..i].iter().map(|x| round(self.wide(x.ty))).sum::<u32>()
    }
    /// 다음에 쌓일 칸의 자리. 크기만큼 틀을 늘려 둔다.
    fn room(&mut self, t: Ty) -> u32 {
        let a = self.place(self.stack.len());
        self.top = self.top.max(a + round(self.wide(t)));
        a
    }
    fn push_slot(&mut self, t: Ty) -> u32 {
        let a = self.room(t);
        self.stack.push(Item { src: Src::Slot(a), ty: t, narrow: None });
        a
    }
    fn push(&mut self, src: Src, ty: Ty) {
        self.room(ty);
        self.stack.push(Item { src, ty, narrow: None });
    }
    fn pop(&mut self) -> Res<Item> {
        self.stack.pop().ok_or("빈 스택에서 꺼냄".into())
    }
    /// 결과가 들어갈 새 칸을 쌓고 명령을 적는다. 바로 다음이 변수에 담기면 그 변수로 곧장 보낸다.
    fn out(&mut self, k: K, x: u16, b: u32, c: u32, v: u64, t: Ty) {
        let a = self.push_slot(t);
        let i = self.emit(k, x, a, b, c, v);
        self.fresh = Some(i);
    }
    /// 값을 실제 칸에 놓는다.
    fn settle(&mut self, s: Src, t: Ty, to: u32) {
        let n = self.wide(t);
        match s {
            Src::Slot(a) if a == to => {}
            Src::Slot(a) => match n {
                4 => drop(self.emit(Mov4, 0, to, a, 0, 0)),
                8 => drop(self.emit(Mov8, 0, to, a, 0, 0)),
                n => drop(self.emit(MovN, 0, to, a, 0, n as u64)),
            },
            Src::Imm(v) => drop(self.emit(if n == 8 { Set8 } else { Set4 }, 0, to, 0, 0, v)),
            Src::Addr(a) => drop(self.emit(Lea, 0, to, a, 0, 0)),
        }
    }
    /// 스택의 모든 칸을 제자리에 놓는다. 갈림길과 만나는 길에서 부른다.
    fn flush(&mut self) {
        for i in 0..self.stack.len() {
            self.fix(i);
        }
    }
    fn fix(&mut self, i: usize) {
        let to = self.place(i);
        let x = self.stack[i];
        self.settle(x.src, x.ty, to);
        self.stack[i].src = Src::Slot(to);
    }
    /// 칸으로 읽을 수 있게 한다. 이미 칸이면 그 자리 그대로.
    fn slot(&mut self, x: Item) -> u32 {
        match x.src {
            Src::Slot(a) => a,
            _ => {
                let to = self.tmp(self.wide(x.ty));
                self.settle(x.src, x.ty, to);
                to
            }
        }
    }
    /// 이 명령 안에서만 쓰는 임시 칸. 스택이 차지한 자리보다 뒤에 차례로 잡으므로 겹치지 않는다.
    fn tmp(&mut self, n: u32) -> u32 {
        let a = self.scratch;
        self.scratch += round(n);
        self.top = self.top.max(self.scratch);
        a
    }
    /// 변수에 담기 전에, 그 변수를 가리키며 쌓여 있는 칸을 떠 놓는다.
    fn detach(&mut self, off: u32, n: u32) {
        for i in 0..self.stack.len() {
            if matches!(self.stack[i].src, Src::Slot(a) if a >= off && a < off + round(n)) {
                self.fix(i);
            }
        }
    }

    fn ty(&mut self, t: Tid) -> Res<Ty> {
        Ok(match self.w.t(t).rep {
            Rep::Obj => Ty::O,
            Rep::R4 => Ty::S,
            Rep::R8 => Ty::F,
            Rep::I8 | Rep::U8 => Ty::I8,
            Rep::Nat | Rep::UNat | Rep::Ptr => self.nat(),
            Rep::Vt => {
                self.w.lay(t)?;
                Ty::V(t)
            }
            _ => Ty::I4,
        })
    }
    fn nat(&self) -> Ty {
        if self.w.ptr == 8 { Ty::I8 } else { Ty::I4 }
    }
    fn narrow(r: Rep) -> Option<Rep> {
        matches!(r, Rep::I1 | Rep::U1 | Rep::I2 | Rep::U2).then_some(r)
    }

    fn load_var(&mut self, arg: bool, i: usize) -> Res<()> {
        let v = if arg { &self.params } else { &self.vars }.get(i).ok_or("없는 변수")?;
        let (off, taken, rep, tid, size) = (v.off, v.taken, v.rep, v.ty, v.size);
        let ty = if tid == 0 { if rep == Rep::Obj { Ty::O } else { self.nat() } } else { self.ty(tid)? };
        if !taken {
            self.push(Src::Slot(off), ty);
            self.stack.last_mut().unwrap().narrow = Self::narrow(rep);
            return Ok(());
        }
        // 주소로 고쳐졌을 수 있는 변수: 지금 값을 떠 놓는다. 좁은 값은 아래 바이트만 믿는다
        match rep {
            Rep::I1 | Rep::U1 | Rep::I2 | Rep::U2 => self.out(Conv, conv(Rep::I4, rep), off, 0, 0, ty),
            _ => match self.wide(ty) {
                4 => self.out(Mov4, 0, off, 0, 0, ty),
                8 => self.out(Mov8, 0, off, 0, 0, ty),
                _ => self.out(MovN, 0, off, 0, size as u64, ty),
            },
        }
        self.stack.last_mut().unwrap().narrow = Self::narrow(rep);
        Ok(())
    }
    fn store_var(&mut self, arg: bool, i: usize) -> Res<()> {
        let v = if arg { &self.params } else { &self.vars }.get(i).ok_or("없는 변수")?;
        let (off, rep, tid, size) = (v.off, v.rep, v.ty, v.size);
        let fresh = self.fresh;
        let x = self.pop()?;
        self.detach(off, size);
        let need = Self::narrow(rep).filter(|r| x.narrow != Some(*r));
        if let (Some(r), Src::Imm(v)) = (need, x.src) {
            let v = match r {
                Rep::I1 => v as i8 as i32 as u32,
                Rep::U1 => v as u8 as u32,
                Rep::I2 => v as i16 as i32 as u32,
                _ => v as u16 as u32,
            };
            self.emit(Set4, 0, off, 0, 0, v as u64);
            return Ok(());
        }
        if let Some(r) = need {
            let s = self.slot(x);
            self.emit(Conv, conv(Rep::I4, r), off, s, 0, 0);
            return Ok(());
        }
        let ty = if tid == 0 { x.ty } else { self.ty(tid)? };
        let x = self.adapt(x, ty);
        if let (Some(j), Src::Slot(s)) = (fresh, x.src) {
            if j + 1 == self.b.ops.len() && self.b.ops[j].a == s && s >= self.temp {
                self.b.ops[j].a = off;
                return Ok(());
            }
        }
        self.settle(x.src, ty, off);
        Ok(())
    }
    /// 실수의 폭이나 주소의 폭이 다르면 맞춘다.
    fn adapt(&mut self, x: Item, to: Ty) -> Item {
        let how = match (x.ty, to) {
            (Ty::S, Ty::F) => conv(Rep::R4, Rep::R8),
            (Ty::F, Ty::S) => conv(Rep::R8, Rep::R4),
            (Ty::I4, Ty::I8) => {
                if let Src::Imm(v) = x.src {
                    return Item { src: Src::Imm(v as u32 as i32 as i64 as u64), ty: to, narrow: None };
                }
                conv(Rep::I4, Rep::I8)
            }
            (Ty::O, Ty::I8) => conv(Rep::U4, Rep::I8),
            _ => return Item { ty: if let Ty::V(_) = x.ty { x.ty } else { to }, ..x },
        };
        let s = self.slot(x);
        let a = self.tmp(8);
        self.emit(Conv, how, a, s, 0, 0);
        Item { src: Src::Slot(a), ty: to, narrow: None }
    }

    // ---- 명령 ----

    fn bin(&mut self, i4: K, i8: K, f: K, s: K, x: u16) -> Res<()> {
        let (mut b, mut a) = (self.pop()?, self.pop()?);
        let t = match (a.ty, b.ty) {
            (Ty::F, _) | (_, Ty::F) => Ty::F,
            (Ty::S, _) => Ty::S,
            (Ty::I8, _) | (_, Ty::I8) => Ty::I8,
            _ => Ty::I4,
        };
        let shift = matches!(i4, Shl4 | Shr4 | Ushr4);
        let t = if shift { a.ty } else { t };
        a = self.adapt(a, t);
        if !shift {
            b = self.adapt(b, t);
        }
        let k = match t {
            Ty::F => f,
            Ty::S => s,
            Ty::I8 => i8,
            _ => i4,
        };
        // 두 수가 다 상수인 일은 거의 없다. 바꿔도 되는 계산이면 상수를 뒤로 보낸다
        if matches!(a.src, Src::Imm(_)) && matches!(k, Add4 | Mul4 | And4 | Or4 | Xor4 | Add8 | Mul8 | And8 | Or8 | Xor8) {
            std::mem::swap(&mut a, &mut b);
        }
        let ab = self.slot(a);
        let (x, c, v) = match b.src {
            Src::Imm(v) if !matches!(t, Ty::F | Ty::S) => (x | IMM, 0, v),
            _ => (x, self.slot(b), 0),
        };
        self.out(k, x, ab, c, v, t);
        Ok(())
    }
    /// 견줄 두 값을 꺼내 같은 폭으로 맞춘다: (계산 종류 0..3, b, c, 상수, 표시)
    fn pair(&mut self) -> Res<(usize, u32, u32, u64, u16)> {
        let (b, a) = (self.pop()?, self.pop()?);
        let t = match (a.ty, b.ty) {
            (Ty::F, _) | (_, Ty::F) => Ty::F,
            (Ty::S, _) => Ty::S,
            (Ty::I8, _) | (_, Ty::I8) => Ty::I8,
            _ => Ty::I4,
        };
        let (a, b) = (self.adapt(a, t), self.adapt(b, t));
        let n = match t {
            Ty::F => 2,
            Ty::S => 3,
            Ty::I8 => 1,
            _ => 0,
        };
        let ab = self.slot(a);
        Ok(match b.src {
            Src::Imm(v) if n < 2 => (n, ab, 0, v, IMM),
            _ => (n, ab, self.slot(b), 0, 0),
        })
    }
    fn compare(&mut self, how: u16) -> Res<()> {
        let (n, b, c, v, x) = self.pair()?;
        self.out([Cmp4, Cmp8, CmpF, CmpS][n], how | x, b, c, v, Ty::I4);
        self.stack.last_mut().unwrap().narrow = Some(Rep::U1);
        Ok(())
    }
    fn branch(&mut self, how: u16, to: usize) -> Res<()> {
        let (n, b, c, v, x) = self.pair()?;
        // 갈라지기 전에 남은 칸을 제자리에 둔다. 임시 칸은 그보다 뒤에 있어 덮이지 않는다
        self.flush();
        let j = self.emit([Br4, Br8, BrF, BrS][n], how | x, to as u32, b, c, v);
        self.jumps.push(j);
        Ok(())
    }
    fn jump(&mut self, to: usize) {
        self.flush();
        let j = self.emit(Jmp, 0, to as u32, 0, 0, 0);
        self.jumps.push(j);
    }
    fn cast(&mut self, to: Rep, unsigned: bool, check: bool) -> Res<()> {
        let x = self.pop()?;
        let from = match x.ty {
            Ty::I8 => if unsigned { Rep::U8 } else { Rep::I8 },
            Ty::F => Rep::R8,
            Ty::S => Rep::R4,
            Ty::O => Rep::U4,
            _ => if unsigned { Rep::U4 } else { Rep::I4 },
        };
        let to = match to {
            Rep::Nat if self.w.ptr == 8 => Rep::I8,
            Rep::Nat => Rep::I4,
            Rep::UNat if self.w.ptr == 8 => Rep::U8,
            Rep::UNat => Rep::U4,
            r => r,
        };
        let ty = match to {
            Rep::I8 | Rep::U8 => Ty::I8,
            Rep::R4 => Ty::S,
            Rep::R8 => Ty::F,
            _ => Ty::I4,
        };
        if !check {
            if let Src::Imm(v) = x.src {
                if !matches!(x.ty, Ty::F | Ty::S) && !matches!(to, Rep::R4 | Rep::R8) {
                    // 주소로 넓힐 때 conv.u는 0으로 채운다
                    let v = super::run::convert(if to == Rep::U8 && x.ty == Ty::I4 { Rep::U4 } else { from }, to, v);
                    self.push(Src::Imm(v), ty);
                    self.stack.last_mut().unwrap().narrow = Self::narrow(to);
                    return Ok(());
                }
            }
            let same = matches!((x.ty, to), (Ty::I4, Rep::I4 | Rep::U4) | (Ty::I8, Rep::I8 | Rep::U8) | (Ty::F, Rep::R8) | (Ty::S, Rep::R4)) && !(unsigned && matches!(to, Rep::R4 | Rep::R8));
            if same || x.narrow == Some(to) {
                self.push(x.src, ty);
                self.stack.last_mut().unwrap().narrow = x.narrow;
                return Ok(());
            }
        }
        let from = if !check && to == Rep::U8 && x.ty == Ty::I4 { Rep::U4 } else { from };
        // 주소(&x)를 수로 바꾸는 일이 있어 먼저 칸에 놓는다
        let s = self.slot(x);
        self.out(if check { ConvOvf } else { Conv }, conv(from, to), s, 0, 0, ty);
        self.stack.last_mut().unwrap().narrow = Self::narrow(to);
        Ok(())
    }

    /// 주소 p에서 off만큼 뒤의 값을 읽어 쌓는다.
    fn load(&mut self, p: Item, off: u32, t: Tid) -> Res<()> {
        let ty = self.ty(t)?;
        let rep = self.w.t(t).rep;
        let n = self.w.room(t)?.0;
        if let Src::Addr(a) = p.src {
            // 틀 속의 값이다. 다른 데서 고칠 수 있으므로 지금 떠 놓는다
            match rep {
                Rep::I1 | Rep::U1 | Rep::I2 | Rep::U2 => self.out(Conv, conv(Rep::I4, rep), a + off, 0, 0, ty),
                _ => match n {
                    4 => self.out(Mov4, 0, a + off, 0, 0, ty),
                    8 => self.out(Mov8, 0, a + off, 0, 0, ty),
                    n => self.out(MovN, 0, a + off, 0, n as u64, ty),
                },
            }
        } else {
            let b = self.slot(p);
            let k = match (rep, n) {
                (Rep::I1, _) => LdI1,
                (Rep::U1, _) => LdU1,
                (Rep::I2, _) => LdI2,
                (Rep::U2, _) => LdU2,
                (Rep::Vt, _) => LdN,
                (_, 4) => Ld4,
                _ => Ld8,
            };
            self.out(k, 0, b, off, n as u64, ty);
        }
        self.stack.last_mut().unwrap().narrow = Self::narrow(rep);
        Ok(())
    }
    fn store(&mut self, p: Item, off: u32, x: Item, t: Tid) -> Res<()> {
        let ty = self.ty(t)?;
        let n = self.w.room(t)?.0;
        let x = self.adapt(x, ty);
        if let (Src::Addr(a), false) = (p.src, n < 4 && !matches!(ty, Ty::V(_))) {
            self.detach(a + off, n);
            if !matches!(ty, Ty::V(_)) || x.src != Src::Slot(a + off) {
                self.settle(x.src, ty, a + off);
            }
            return Ok(());
        }
        let b = self.slot(p);
        let k = match (ty, n) {
            (Ty::V(_), _) => StN,
            (_, 1) => St1,
            (_, 2) => St2,
            (_, 4) => St4,
            _ => St8,
        };
        match x.src {
            Src::Imm(v) => self.emit(k, IMM, off, b, 0, v),
            _ => {
                let c = self.slot(x);
                self.emit(k, 0, off, b, c, n as u64)
            }
        };
        Ok(())
    }
    /// 정적 필드의 준비가 필요하면 정적 생성자를 먼저 부르게 한다.
    fn ready(&mut self, t: Tid, access: bool) -> Res<()> {
        self.w.lay(t)?;
        self.w.wire(t)?;
        let x = self.w.t(t);
        // beforefieldinit이면 필드를 만질 때만, 아니면 정적 메서드와 생성자를 부를 때도
        if x.cctor.is_some() && x.cctor != Some(self.mid) && (t != self.ty || x.flags & 0x10_0000 != 0) && self.w.ready.get(t as usize) != Some(&super::call::DONE) && (access || x.flags & 0x10_0000 == 0) {
            self.emit(Init, 0, 0, 0, 0, t as u64);
        }
        Ok(())
    }

    fn call(&mut self, m: Mid, virt: bool, limit: Tid, made: Option<Item>) -> Res<()> {
        let me = self.w.methods[m as usize].clone();
        let n = me.params.len();
        if self.stack.len() < n + (!me.fixed() && made.is_none()) as usize {
            return Err("인자가 모자람".into());
        }
        let mut items = self.stack.split_off(self.stack.len() - n);
        let mut virt = virt && me.virt() && !(me.flags & 0x20 != 0) || virt && self.w.t(me.ty).shape == Shape::Iface;
        let mut m = m;
        let mut check = false;
        if !me.fixed() {
            let mut this = match made {
                Some(x) => x,
                None => self.pop()?,
            };
            check = virt && made.is_none();
            if limit != 0 {
                let lt = self.w.types[limit as usize].clone();
                if lt.rep == Rep::Obj {
                    // T가 물건이면 주소에서 물건을 꺼내 부른다
                    self.stack.push(this);
                    let p = self.pop()?;
                    self.load(p, 0, limit)?;
                    this = self.pop()?;
                } else {
                    let real = self.w.target(limit, m)?;
                    if self.w.m(real).ty == limit {
                        // 값 형이 스스로 만든 메서드: 주소 그대로 부른다
                        m = real;
                        virt = false;
                        check = false;
                    } else {
                        let p = self.slot(this);
                        let to = self.tmp(4);
                        self.emit(Box, 1, to, p, 0, limit as u64);
                        this = Item { src: Src::Slot(to), ty: Ty::O, narrow: None };
                    }
                }
            }
            items.insert(0, this);
        }
        let me = self.w.methods[m as usize].clone();
        if virt && me.fixed() {
            virt = false;
        }
        // 정적 메서드(와 생성자)를 부르면 그 형이 준비되어 있어야 한다
        if me.fixed() || made.is_some() {
            self.ready(me.ty, false)?;
        }
        if self.inline(&me, &items)? {
            return Ok(());
        }
        let (lay, _) = layout(self.w, m)?;
        let mut args = vec![];
        for (x, (to, t, size)) in items.iter().zip(&lay) {
            let mut x = *x;
            if *t != 0 {
                let ty = self.ty(*t)?;
                if x.ty != ty && !matches!(ty, Ty::V(_)) {
                    x = self.adapt(x, ty);
                }
            }
            let size = if *t == 0 { if x.ty == Ty::O { 4 } else { self.w.ptr } } else { *size };
            args.push(Arg { from: x.src, size: size.max(if matches!(x.ty, Ty::V(_)) { 0 } else { 4 }), to: *to });
        }
        let native = me.impl_flags & 0x1000 != 0 && !virt;
        let ret = if me.ret == self.w.known.void { None } else { Some(self.ty(me.ret)?) };
        let size = match ret {
            Some(_) => self.w.room(me.ret)?.0,
            None => 0,
        };
        self.b.calls.push(CallInfo { args, ret: size });
        let i = self.b.calls.len() as u32 - 1;
        let k = if native { Icall } else if virt { CallV } else { Call };
        // 본체의 함수는 이름을 번호로 바꿔 둔다. 없는 것이면 불렀을 때 알린다
        let v = if native { icall_op(self.w, m) } else { m as u64 };
        match ret {
            Some(t) => {
                self.out(k, check as u16, 0, i, v, t);
                self.stack.last_mut().unwrap().narrow = Self::narrow(self.w.t(me.ret).rep);
            }
            None => drop(self.emit(k, check as u16, 0, 0, i, v)),
        }
        Ok(())
    }
    /// 부르지 않고 그 자리에서 끝낼 수 있는 것들
    fn inline(&mut self, me: &Method, items: &[Item]) -> Res<bool> {
        let k = self.w.known;
        if me.ty == k.string {
            match &*me.name {
                "get_Length" => {
                    let s = self.slot(items[0]);
                    self.out(LdLen, 0, s, 0, 0, Ty::I4);
                    return Ok(true);
                }
                "get_Chars" => {
                    let (s, i) = (self.slot(items[0]), self.slot(items[1]));
                    self.out(StrCh, 0, s, i, 0, Ty::I4);
                    self.stack.last_mut().unwrap().narrow = Some(Rep::U2);
                    return Ok(true);
                }
                _ => {}
            }
        }
        Ok(false)
    }

    /// 명령 하나를 옮긴다. 돌려주는 값이 참이면 다음 명령으로 이어지지 않는다.
    #[allow(clippy::too_many_arguments)]
    fn one(&mut self, o: u32, v: u64, il: &[u8], p: usize, q: usize, ret: Tid, limit: Tid) -> Res<bool> {
        let near = (q as i64 + v as u8 as i8 as i64).clamp(0, il.len() as i64) as usize;
        let far = (q as i64 + v as u32 as i32 as i64).clamp(0, il.len() as i64) as usize;
        let kn = self.w.known;
        let t = v as u32;
        match o {
            0x00 | 0x01 | 0xfe12 | 0xfe13 | 0xfe14 | 0xfe19 | 0xfe1e => {}
            0x02..=0x05 => self.load_var(true, o as usize - 2)?,
            0x06..=0x09 => self.load_var(false, o as usize - 6)?,
            0x0a..=0x0d => self.store_var(false, o as usize - 10)?,
            0x0e | 0xfe09 => self.load_var(true, v as usize)?,
            0x0f | 0xfe0a => {
                let a = self.params.get(v as usize).ok_or("없는 인자")?.off;
                self.push(Src::Addr(a), self.nat());
            }
            0x10 | 0xfe0b => self.store_var(true, v as usize)?,
            0x11 | 0xfe0c => self.load_var(false, v as usize)?,
            0x12 | 0xfe0d => {
                let a = self.vars.get(v as usize).ok_or("없는 변수")?.off;
                self.push(Src::Addr(a), self.nat());
            }
            0x13 | 0xfe0e => self.store_var(false, v as usize)?,
            0x14 => self.push(Src::Imm(0), Ty::O),
            0x15..=0x1e => self.push(Src::Imm((o as i32 - 0x16) as u32 as u64), Ty::I4),
            0x1f => self.push(Src::Imm(v as i8 as i32 as u32 as u64), Ty::I4),
            0x20 => self.push(Src::Imm(v), Ty::I4),
            0x21 => self.push(Src::Imm(v), Ty::I8),
            0x22 => self.push(Src::Imm(v), Ty::S),
            0x23 => self.push(Src::Imm(v), Ty::F),
            0x25 => {
                // 같은 값을 둘로. 뒤의 것이 바뀌어도 앞의 것이 남도록 앞의 것을 제자리에 둔다
                let i = self.stack.len().checked_sub(1).ok_or("빈 스택")?;
                if matches!(self.stack[i].src, Src::Slot(_)) {
                    self.fix(i);
                }
                // 이 칸은 이제 둘이 함께 본다. 결과를 변수로 곧장 보내면 남은 하나가 빈 칸을 보게 된다
                self.fresh = None;
                let x = self.stack[i];
                self.push(x.src, x.ty);
                self.stack.last_mut().unwrap().narrow = x.narrow;
            }
            0x26 => drop(self.pop()?),
            0x28 | 0x6f => {
                let (a, b) = self.g();
                match self.w.callee(self.asm, t, Gen { t: &a, m: &b })? {
                    Callee::Method(m) => self.call(m, o == 0x6f, limit, None)?,
                    Callee::Array(ty, name, n) => self.grid(ty, &name, n)?,
                }
            }
            0x29 => {
                let a = self.w.meta(self.asm);
                let (g, h) = self.g();
                let (c, _, r, ps) = self.w.method_sig(self.asm, &mut Blob::new(a.m.blob(SIGNATURE, t & 0xff_ffff, 0)), Gen { t: &g, m: &h })?;
                let f = self.pop()?;
                let f = self.slot(f);
                let n = ps.len() + (c & 0x20 != 0) as usize;
                let items = self.stack.split_off(self.stack.len().checked_sub(n).ok_or("인자가 모자람")?);
                let mut to = HEAD;
                let mut args = vec![];
                for (i, x) in items.iter().enumerate() {
                    let n = if c & 0x20 != 0 && i == 0 { self.wide(x.ty) } else { self.w.room(ps[i - (c & 0x20 != 0) as usize])?.0.max(4) };
                    args.push(Arg { from: x.src, size: n, to });
                    to += round(n);
                }
                let size = if r == kn.void { 0 } else { self.w.room(r)?.0 };
                self.b.calls.push(CallInfo { args, ret: size });
                let i = self.b.calls.len() as u32 - 1;
                if r == kn.void {
                    self.emit(CallI, 0, 0, f, i, 0);
                } else {
                    let ty = self.ty(r)?;
                    self.out(CallI, 0, f, i, 0, ty);
                }
            }
            0x2a => {
                if ret == kn.void {
                    self.emit(Ret, 0, 0, 0, 0, 0);
                } else {
                    let ty = self.ty(ret)?;
                    let x = self.pop()?;
                    let x = self.adapt(x, ty);
                    let n = self.w.room(ret)?.0;
                    // 좁은 값은 부른 쪽이 그대로 믿으므로 여기서 다듬는다
                    let s = match Self::narrow(self.w.t(ret).rep).filter(|r| x.narrow != Some(*r)) {
                        Some(r) => {
                            let s = self.slot(x);
                            let to = self.tmp(4);
                            self.emit(Conv, conv(Rep::I4, r), to, s, 0, 0);
                            to
                        }
                        None => self.slot(x),
                    };
                    self.emit(Ret, 0, 0, s, 0, if matches!(ty, Ty::V(_)) { n } else { n.max(4) } as u64);
                }
                return Ok(true);
            }
            0x2b => {
                self.jump(near);
                return Ok(true);
            }
            0x38 => {
                self.jump(far);
                return Ok(true);
            }
            0x2c | 0x2d | 0x39 | 0x3a => {
                let x = self.pop()?;
                let k = if x.ty == Ty::I8 { Br8 } else { Br4 };
                let s = self.slot(x);
                self.flush();
                let to = if o < 0x38 { near } else { far };
                let j = self.emit(k, if o & 1 == 0 && o < 0x38 || o == 0x39 { EQ } else { NE } | IMM, to as u32, s, 0, 0);
                self.jumps.push(j);
            }
            0x2e..=0x37 | 0x3b..=0x44 => {
                let (i, to) = if o < 0x38 { (o - 0x2e, near) } else { (o - 0x3b, far) };
                let how = [EQ, GE, GT, LE, LT, NE, GEU, GTU, LEU, LTU][i as usize];
                self.branch(how, to)?;
            }
            0x45 => {
                let x = self.pop()?;
                let s = self.slot(x);
                self.flush();
                let t = (0..v as usize).map(|i| self.case(il, p, i, q) as u32).collect();
                self.b.tables.push(t);
                let n = self.b.tables.len() as u64 - 1;
                self.emit(Switch, 0, 0, s, 0, n);
            }
            0x46..=0x50 => {
                let p = self.pop()?;
                let t = [kn.i1, kn.u1, kn.i2, kn.u2, kn.i4, kn.u4, kn.i8, kn.nat, kn.r4, kn.r8, kn.object][o as usize - 0x46];
                self.load(p, 0, t)?;
            }
            0x51..=0x57 | 0xdf => {
                let x = self.pop()?;
                let p = self.pop()?;
                let t = if o == 0xdf { kn.nat } else { [kn.object, kn.i1, kn.i2, kn.i4, kn.i8, kn.r4, kn.r8][o as usize - 0x51] };
                self.store(p, 0, x, t)?;
            }
            0x58 => self.bin(Add4, Add8, AddF, AddS, 0)?,
            0x59 => self.bin(Sub4, Sub8, SubF, SubS, 0)?,
            0x5a => self.bin(Mul4, Mul8, MulF, MulS, 0)?,
            0x5b => self.bin(Div4, Div8, DivF, DivS, 0)?,
            0x5c => self.bin(Div4, Div8, DivF, DivS, 1)?,
            0x5d => self.bin(Div4, Div8, RemF, RemS, 2)?,
            0x5e => self.bin(Div4, Div8, RemF, RemS, 3)?,
            0x5f => self.bin(And4, And8, Fail, Fail, 0)?,
            0x60 => self.bin(Or4, Or8, Fail, Fail, 0)?,
            0x61 => self.bin(Xor4, Xor8, Fail, Fail, 0)?,
            0x62 => self.bin(Shl4, Shl8, Fail, Fail, 0)?,
            0x63 => self.bin(Shr4, Shr8, Fail, Fail, 0)?,
            0x64 => self.bin(Ushr4, Ushr8, Fail, Fail, 0)?,
            0x65 | 0x66 => {
                let x = self.pop()?;
                let n = match x.ty {
                    Ty::I8 => 1,
                    Ty::F => 2,
                    Ty::S => 3,
                    _ => 0,
                };
                let s = self.slot(x);
                self.out(Un, n | (o as u16 & 2) << 1, s, 0, 0, x.ty);
            }
            0x67..=0x6e => self.cast([Rep::I1, Rep::I2, Rep::I4, Rep::I8, Rep::R4, Rep::R8, Rep::U4, Rep::U8][o as usize - 0x67], false, false)?,
            0x76 => {
                self.cast(Rep::R8, true, false)?;
            }
            0xd1..=0xd3 => self.cast([Rep::U2, Rep::U1, Rep::Nat][o as usize - 0xd1], false, false)?,
            0xe0 => self.cast(Rep::UNat, false, false)?,
            0x82..=0x8b => self.cast([Rep::I1, Rep::I2, Rep::I4, Rep::I8, Rep::U1, Rep::U2, Rep::U4, Rep::U8, Rep::Nat, Rep::UNat][o as usize - 0x82], true, true)?,
            0xb3..=0xba => self.cast([Rep::I1, Rep::U1, Rep::I2, Rep::U2, Rep::I4, Rep::U4, Rep::I8, Rep::U8][o as usize - 0xb3], false, true)?,
            0xd4 => self.cast(Rep::Nat, false, true)?,
            0xd5 => self.cast(Rep::UNat, false, true)?,
            0x70 | 0x81 => {
                let ty = self.tok(t)?;
                if o == 0x81 {
                    let x = self.pop()?;
                    let p = self.pop()?;
                    self.store(p, 0, x, ty)?;
                } else {
                    let s = self.pop()?;
                    let d = self.pop()?;
                    self.load(s, 0, ty)?;
                    let x = self.pop()?;
                    self.store(d, 0, x, ty)?;
                }
            }
            0x71 => {
                let ty = self.tok(t)?;
                let p = self.pop()?;
                self.load(p, 0, ty)?;
            }
            0x72 => self.out(Str, 0, 0, 0, (self.asm as u64) << 32 | (t & 0xff_ffff) as u64, Ty::O),
            0x73 => self.new_obj(t)?,
            0x74 | 0x75 => {
                // 없는 형으로 만들어진 물건은 있을 수 없으니 "x is 없는 형"은 거짓이면 된다
                let (g, m) = self.g();
                let ty = self.w.soft(self.asm, t, Gen { t: &g, m: &m }, false)?;
                let x = self.pop()?;
                let s = self.slot(x);
                self.w.wire(ty)?;
                self.out(if o == 0x74 { Cast } else { IsInst }, 0, s, 0, ty as u64, Ty::O);
            }
            0x79 | 0xa5 => {
                let ty = self.tok(t)?;
                let x = self.pop()?;
                let s = self.slot(x);
                self.w.lay(ty)?;
                if o == 0xa5 && self.w.t(ty).rep == Rep::Obj {
                    self.out(Cast, 0, s, 0, ty as u64, Ty::O);
                } else if o == 0xa5 {
                    let r = self.ty(ty)?;
                    self.out(UnboxAny, 0, s, 0, ty as u64, r);
                    self.stack.last_mut().unwrap().narrow = Self::narrow(self.w.t(ty).rep);
                } else {
                    let n = self.nat();
                    self.out(Unbox, 0, s, 0, ty as u64, n);
                }
            }
            0x7a => {
                let x = self.pop()?;
                let s = self.slot(x);
                self.emit(Throw, 0, 0, s, 0, 0);
                return Ok(true);
            }
            0x7b | 0x7c | 0x7e | 0x7f | 0x7d | 0x80 => return self.fields(o, t).map(|_| false),
            0x8c => {
                let ty = self.tok(t)?;
                if self.w.t(ty).rep == Rep::Obj {
                    return Ok(false); // 물건은 그대로다
                }
                let r = self.ty(ty)?;
                let x = self.pop()?;
                let x = self.adapt(x, r);
                let s = self.slot(x);
                self.w.wire(ty)?;
                self.out(Box, 0, s, 0, ty as u64, Ty::O);
            }
            0x8d => {
                let e = self.tok(t)?;
                self.w.room(e)?;
                let a = self.w.array(e);
                self.w.lay(a)?;
                let x = self.pop()?;
                let s = self.slot(x);
                self.out(NewArr, 0, s, 0, a as u64, Ty::O);
            }
            0x8e => {
                let x = self.pop()?;
                let s = self.slot(x);
                self.out(LdLen, 0, s, 0, 0, Ty::I4);
            }
            0x8f | 0x90..=0x9a | 0xa3 => {
                let (e, addr) = match o {
                    0x8f | 0xa3 => (self.tok(t)?, o == 0x8f),
                    _ => ([kn.i1, kn.u1, kn.i2, kn.u2, kn.i4, kn.u4, kn.i8, kn.nat, kn.r4, kn.r8, kn.object][o as usize - 0x90], false),
                };
                let (i, a) = (self.pop()?, self.pop()?);
                let i = self.index(i);
                let a = self.slot(a);
                let (x, c, hi) = match i {
                    Src::Imm(v) => (IMM, 0, v << 32),
                    Src::Slot(s) => (0, s, 0),
                    Src::Addr(_) => return Err("주소를 순서로 씀".into()),
                };
                let n = self.w.room(e)?.0;
                let rep = self.w.t(e).rep;
                if addr {
                    let ty = self.nat();
                    self.out(LdElemA, x, a, c, hi | n as u64, ty);
                } else {
                    let ty = self.ty(e)?;
                    if rep == Rep::Vt {
                        self.out(LdElemN, x, a, c, hi | n as u64, ty);
                    } else {
                        self.out(LdElem, x | rep as u16, a, c, hi | n as u64, ty);
                        self.stack.last_mut().unwrap().narrow = Self::narrow(rep);
                    }
                }
            }
            0x9b..=0xa2 | 0xa4 => {
                let e = if o == 0xa4 { self.tok(t)? } else { [kn.nat, kn.i1, kn.i2, kn.i4, kn.i8, kn.r4, kn.r8, kn.object][o as usize - 0x9b] };
                let ty = self.ty(e)?;
                let x = self.pop()?;
                let x = self.adapt(x, ty);
                let (i, a) = (self.pop()?, self.pop()?);
                let i = self.index(i);
                let a = self.slot(a);
                let c = self.slot(x);
                let (f, b, hi) = match i {
                    Src::Imm(v) => (IMM, 0, v << 32),
                    Src::Slot(s) => (0, s, 0),
                    Src::Addr(_) => return Err("주소를 순서로 씀".into()),
                };
                let n = self.w.room(e)?.0;
                let k = match ty {
                    Ty::O => StElemRef,
                    Ty::V(_) => StElemN,
                    _ => StElem,
                };
                self.emit(k, f, a, b, c, hi | n as u64);
            }
            0xc3 => {
                let x = self.pop()?;
                let s = self.slot(x);
                self.emit(ChkFinite, (x.ty == Ty::S) as u16, 0, s, 0, 0);
                self.push(Src::Slot(s), x.ty);
            }
            0xd0 => {
                let (a, b) = self.g();
                let id = match (t >> 24) as usize {
                    TYPEDEF | TYPEREF | TYPESPEC => self.tok(t)? as u64,
                    FIELD => {
                        let (ty, i) = self.w.field(self.asm, t, Gen { t: &a, m: &b })?;
                        (ty as u64) << 12 | i as u64
                    }
                    MEMBERREF if self.w.meta(self.asm).m.blob(MEMBERREF, t & 0xff_ffff, 2).first() == Some(&6) => {
                        let (ty, i) = self.w.field(self.asm, t, Gen { t: &a, m: &b })?;
                        (ty as u64) << 12 | i as u64
                    }
                    _ => match self.w.callee(self.asm, t, Gen { t: &a, m: &b })? {
                        Callee::Method(m) => m as u64,
                        _ => return Err("배열의 메서드를 가리킴".into()),
                    },
                };
                // RuntimeTypeHandle 등은 주소만 한 값 하나로 된 묶음이다
                let h = match (t >> 24) as usize {
                    TYPEDEF | TYPEREF | TYPESPEC => kn.type_handle,
                    FIELD => kn.field_handle,
                    MEMBERREF if self.w.meta(self.asm).m.blob(MEMBERREF, t & 0xff_ffff, 2).first() == Some(&6) => kn.field_handle,
                    _ => kn.method_handle,
                };
                let ty = self.ty(h)?;
                self.out(if self.w.ptr == 8 { Set8 } else { Set4 }, 0, 0, 0, id, ty);
            }
            0xd6 | 0xd7 | 0xd8 | 0xd9 | 0xda | 0xdb => {
                let i = o as u16 - 0xd6;
                let (b, a) = (self.pop()?, self.pop()?);
                let t = if a.ty == Ty::I8 || b.ty == Ty::I8 { Ty::I8 } else { Ty::I4 };
                let (a, b) = (self.adapt(a, t), self.adapt(b, t));
                let (a, b) = (self.slot(a), self.slot(b));
                self.out(Ovf, i | if t == Ty::I8 { 8 } else { 0 }, a, b, 0, t);
            }
            0xdc => {
                let il = p as u32;
                let i = self.b.regions.iter().enumerate().filter(|(_, r)| r.kind >= 2 && il >= r.at && il < r.end).min_by_key(|(_, r)| r.end - r.at).ok_or("마무리 구역 밖의 endfinally")?.0;
                self.emit(EndFinally, i as u16, 0, 0, 0, 0);
                return Ok(true);
            }
            0xdd | 0xde => {
                let to = if o == 0xdd { far } else { near } as u32;
                let il = p as u32;
                // 나가는 자리를 품고 갈 곳은 품지 않는 마무리 구역을 안쪽부터
                let mut v: Vec<(u32, u32)> = self.b.regions.iter().enumerate().filter(|(_, r)| r.kind == 2 && il >= r.from && il < r.to && !(to >= r.from && to < r.to)).map(|(i, r)| (r.to - r.from, i as u32)).collect();
                v.sort();
                self.stack.clear();
                self.b.leaves.push((v.into_iter().map(|x| x.1).collect(), to));
                let n = self.b.leaves.len() as u64 - 1;
                self.emit(Leave, 0, 0, 0, 0, n);
                return Ok(true);
            }
            0xfe00 => return Err("가변 인자 목록".into()),
            0xfe01 => self.compare(EQ)?,
            0xfe02 => self.compare(GT)?,
            0xfe03 => self.compare(GTU)?,
            0xfe04 => self.compare(LT)?,
            0xfe05 => self.compare(LTU)?,
            0xfe06 | 0xfe07 => {
                let (a, b) = self.g();
                let Callee::Method(m) = self.w.callee(self.asm, t, Gen { t: &a, m: &b })? else { return Err("배열의 메서드를 가리킴".into()) };
                let n = self.nat();
                if o == 0xfe07 && self.w.m(m).virt() {
                    let x = self.pop()?;
                    let s = self.slot(x);
                    self.out(LdVirtFtn, 0, s, 0, m as u64, n);
                } else {
                    if o == 0xfe07 {
                        self.pop()?;
                    }
                    self.push(Src::Imm(m as u64), n);
                }
            }
            0xfe0f => {
                let x = self.pop()?;
                let s = self.slot(x);
                let n = self.nat();
                self.out(LocAlloc, 0, s, 0, 0, n);
            }
            0xfe11 => {
                let x = self.pop()?;
                let s = self.slot(x);
                self.emit(EndFilter, 0, 0, s, 0, 0);
                return Ok(true);
            }
            0xfe15 => {
                let ty = self.tok(t)?;
                let p = self.pop()?;
                let n = self.w.room(ty)?.0;
                if let Src::Addr(a) = p.src {
                    self.detach(a, n);
                    self.emit(Zero, 0, a, 0, 0, round(n) as u64);
                } else {
                    let s = self.slot(p);
                    self.emit(InitObj, 0, 0, s, 0, n as u64);
                }
            }
            0xfe17 | 0xfe18 => {
                let (n, b, a) = (self.pop()?, self.pop()?, self.pop()?);
                let (n, b, a) = (self.slot(n), self.slot(b), self.slot(a));
                self.emit(if o == 0xfe17 { CpBlk } else { InitBlk }, 0, a, b, n, 0);
            }
            0xfe1a => {
                let il = p as u32;
                let i = self.b.regions.iter().enumerate().filter(|(_, r)| r.kind < 2 && il >= r.at && il < r.end).min_by_key(|(_, r)| r.end - r.at).ok_or("잡기 구역 밖의 rethrow")?.0;
                self.emit(Rethrow, i as u16, 0, 0, 0, 0);
                return Ok(true);
            }
            0xfe1c => {
                let ty = self.tok(t)?;
                let n = self.w.room(ty)?.0;
                self.push(Src::Imm(n as u64), Ty::I4);
            }
            _ => return Err(format!("명령 {o:#x}")),
        }
        Ok(false)
    }
    /// 배열의 순서는 4바이트로 본다. 주소만 한 정수로 온 것도 아래쪽이면 된다.
    fn index(&mut self, i: Item) -> Src {
        match i.src {
            Src::Imm(v) => Src::Imm(v as u32 as u64),
            _ => Src::Slot(self.slot(i)),
        }
    }
    fn fields(&mut self, o: u32, t: u32) -> Res<()> {
        let (a, b) = self.g();
        let (ty, i) = self.w.field(self.asm, t, Gen { t: &a, m: &b })?;
        let f = self.w.t(ty).fields[i].clone();
        let stat = f.fixed();
        if stat {
            // ldfld로 정적 필드를 읽는 일도 허락된다
            let x = if matches!(o, 0x7d | 0x80) { Some(self.pop()?) } else { None };
            if o < 0x7e {
                self.pop()?;
            }
            self.ready(ty, true)?;
            let n = self.w.room(f.ty)?.0;
            let rep = self.w.t(f.ty).rep;
            if let Some(l) = f.local {
                let to = self.tmp(8);
                self.emit(Local, 0, to, 0, n, l as u64 | (rep == Rep::Obj || rep == Rep::Vt) as u64 * (f.ty as u64) << 32);
                let p = Item { src: Src::Slot(to), ty: self.nat(), narrow: None };
                return match (o, x) {
                    (0x7d | 0x80, Some(x)) => self.store(p, 0, x, f.ty),
                    (0x7c | 0x7f, _) => {
                        let (n, d) = (self.nat(), self.room(self.nat()));
                        self.settle(p.src, n, d);
                        self.push_slot(n);
                        Ok(())
                    }
                    _ => self.load(p, 0, f.ty),
                };
            }
            let r = self.ty(f.ty)?;
            match (o, x) {
                (0x7d | 0x80, Some(x)) => {
                    let x = self.adapt(x, r);
                    let s = self.slot(x);
                    self.emit(Put, rep as u16, n, s, 0, f.off as u64);
                }
                (0x7c | 0x7f, _) => {
                    let n = self.nat();
                    self.push(Src::Imm(f.off as u64), n);
                }
                _ => {
                    self.out(Get, rep as u16, n, 0, f.off as u64, r);
                    self.stack.last_mut().unwrap().narrow = Self::narrow(rep);
                }
            }
            return Ok(());
        }
        match o {
            0x7d => {
                let x = self.pop()?;
                let p = self.pop()?;
                let off = self.inside(p, f.off);
                self.store(p, off, x, f.ty)
            }
            0x7c => {
                let p = self.pop()?;
                let off = self.inside(p, f.off);
                let n = self.nat();
                if let Src::Addr(a) = p.src {
                    self.push(Src::Addr(a + off), n);
                } else {
                    let b = self.slot(p);
                    self.out(if self.w.ptr == 8 { Add8 } else { Add4 }, IMM | 2, b, 0, off as u64, n);
                }
                Ok(())
            }
            _ => {
                let p = self.pop()?;
                if let Ty::V(_) = p.ty {
                    // 값 자체에서 필드를 꺼낸다
                    let Src::Slot(a) = p.src else { return Err("값이 칸에 없음".into()) };
                    return self.load(Item { src: Src::Addr(a), ty: self.nat(), narrow: None }, f.off, f.ty);
                }
                let off = self.inside(p, f.off);
                self.load(p, off, f.ty)
            }
        }
    }
    /// 물건이면 머리 8바이트를 건너뛴다.
    fn inside(&self, p: Item, off: u32) -> u32 {
        if p.ty == Ty::O { off + 8 } else { off }
    }
    /// 여러 차원 배열의 숨은 메서드
    fn grid(&mut self, t: Tid, name: &str, n: u32) -> Res<()> {
        let e = match self.w.t(t).shape {
            Shape::Md(e, _) | Shape::Sz(e) => e,
            _ => return Err("배열이 아님".into()),
        };
        let x = if name == "Set" { Some(self.pop()?) } else { None };
        let rank = n - x.is_some() as u32;
        let mut args = self.stack.split_off(self.stack.len().checked_sub(rank as usize + 1).ok_or("인자가 모자람")?);
        let arr = args.remove(0);
        let arr = self.slot(arr);
        let args = args.iter().map(|x| Arg { from: x.src, size: 4, to: 0 }).collect();
        self.b.calls.push(CallInfo { args, ret: 0 });
        let i = self.b.calls.len() as u32 - 1;
        let size = self.w.room(e)?.0;
        let to = self.tmp(8);
        self.emit(MdAddr, 0, to, arr, i, size as u64);
        let p = Item { src: Src::Slot(to), ty: self.nat(), narrow: None };
        match x {
            Some(x) => self.store(p, 0, x, e),
            None if name == "Address" => {
                let n = self.nat();
                let d = self.push_slot(n);
                self.settle(p.src, n, d);
                Ok(())
            }
            None => self.load(p, 0, e),
        }
    }

    fn new_obj(&mut self, tok: u32) -> Res<()> {
        let (a, b) = self.g();
        let c = self.w.callee(self.asm, tok, Gen { t: &a, m: &b })?;
        let m = match c {
            Callee::Array(t, _, n) => {
                let args = self.stack.split_off(self.stack.len() - n as usize);
                let args = args.iter().map(|x| Arg { from: x.src, size: 4, to: 0 }).collect();
                self.b.calls.push(CallInfo { args, ret: 4 });
                let i = self.b.calls.len() as u32 - 1;
                self.w.lay(t)?;
                self.out(NewMd, 0, 0, i, t as u64, Ty::O);
                return Ok(());
            }
            Callee::Method(m) => m,
        };
        let me = self.w.methods[m as usize].clone();
        let t = me.ty;
        let owner = self.w.types[t as usize].clone();
        self.w.lay(t)?;
        self.w.wire(t)?;
        if t == self.w.known.string {
            // 글자는 길이를 알아야 만들 수 있다. 같은 인자를 받아 글자를 돌려주는 숨은 함수로 바꿔 부른다
            let o = self.w.types[t as usize].clone();
            let a = self.w.meta(o.asm);
            for r in a.m.span(TYPEDEF, o.row, 5, METHOD) {
                if a.m.named(METHOD, r, 3, "Ctor") {
                    let c = self.w.method(t, r, &[])?;
                    if self.w.m(c).params == me.params {
                        return self.call(c, false, 0, None);
                    }
                }
            }
            return Err("System.String의 생성자".into());
        }
        if self.w.casts_to(t, self.w.known.delegate) {
            let (f, o) = (self.pop()?, self.pop()?);
            let (f, o) = (self.slot(f), self.slot(o));
            self.out(NewDel, 0, o, f, t as u64, Ty::O);
            return Ok(());
        }
        let n = me.params.len();
        if self.stack.len() < n {
            return Err("인자가 모자람".into());
        }
        if owner.rep == Rep::Obj {
            self.ready(t, false)?;
            let at = self.tmp(4);
            self.emit(New, 0, at, 0, 0, t as u64);
            self.call(m, false, 0, Some(Item { src: Src::Slot(at), ty: Ty::O, narrow: None }))?;
            let to = self.push_slot(Ty::O);
            self.emit(Mov4, 0, to, at, 0, 0);
            return Ok(());
        }
        // 값 형은 틀 안에 만들고 그 주소를 this로 준다
        let ty = self.ty(t)?;
        let size = self.w.room(t)?.0;
        let at = self.tmp(size);
        self.emit(Zero, 0, at, 0, 0, round(size) as u64);
        self.call(m, false, 0, Some(Item { src: Src::Addr(at), ty: self.nat(), narrow: None }))?;
        let to = self.push_slot(ty);
        self.settle(Src::Slot(at), ty, to);
        Ok(())
    }
}
pub fn conv(from: Rep, to: Rep) -> u16 {
    (from as u16) << 8 | to as u16
}
