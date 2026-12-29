//! 형과 메서드. 이름과 모양은 표(meta.rs)에서 읽고, 제네릭은 쓰인 모습마다 형 하나로 따로 만든다.
//! 번호는 처음 쓰인 순서대로 매긴다. 되감으면 이 표도 저장점의 것으로 돌아가므로 다시 살아도 같은 번호가 나온다.
use super::compile::Body;
use super::meta::{self, *};
use std::collections::HashMap;
use std::rc::Rc;

pub type Tid = u32;
pub type Mid = u32;

/// 값이 놓이는 모양
#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Rep {
    Void,
    I1,
    U1,
    I2,
    U2,
    I4,
    U4,
    I8,
    U8,
    R4,
    R8,
    /// 물건을 가리키는 값. 어느 프로그램에서나 4바이트다(가짜 PC의 메모리가 4GB라서)
    Obj,
    /// 주소만 한 정수
    Nat,
    UNat,
    /// 주소. 물건의 속을 가리킬 수도 있다
    Ptr,
    /// 값으로 다루는 묶음
    Vt,
}

#[derive(Clone, Copy, PartialEq, Eq, Debug, Hash)]
pub enum Shape {
    Class,
    Iface,
    Struct,
    /// 바탕이 되는 정수
    Enum(Tid),
    /// 1차원 배열
    Sz(Tid),
    /// 여러 차원 배열
    Md(Tid, u32),
    Ptr(Tid),
    Ref(Tid),
    /// 제네릭의 빈자리. 참이면 메서드의 것
    Var(bool, u32),
    Fn,
    /// 우리에게 없는 형. 이름은 lost에 있고, 참이면 값 형이다
    Lost(u32, bool),
}

#[derive(Clone, PartialEq, Eq, Hash)]
enum Key {
    Def(u32, u32, Vec<Tid>),
    Of(Shape),
}

#[derive(Clone, Debug)]
pub struct Field {
    pub name: String,
    pub ty: Tid,
    /// 물건 머리 8바이트를 뺀 자리. 정적 필드면 정적 구역에서의 자리
    pub off: u32,
    pub row: u32,
    pub flags: u32,
    /// 스레드마다 따로인 정적 필드의 번호
    pub local: Option<u32>,
}
impl Field {
    pub fn fixed(&self) -> bool {
        self.flags & 0x10 != 0
    }
}

#[derive(Clone)]
pub struct Type {
    pub shape: Shape,
    pub asm: u32,
    /// 형 줄 번호. 배열과 포인터는 0
    pub row: u32,
    pub args: Vec<Tid>,
    pub parent: Tid,
    pub rep: Rep,
    pub flags: u32,
    // ---- 여기부터는 laid 뒤에 정해진다 ----
    pub laid: bool,
    /// 값의 크기(클래스는 머리를 뺀 필드의 크기)와 줄 맞춤
    pub size: u32,
    pub align: u32,
    pub fields: Vec<Field>,
    /// 물건을 가리키는 칸의 자리들(머리를 뺀)
    pub refs: Rc<Vec<u32>>,
    pub statics: u32,
    /// 정적 구역에서 물건을 가리키는 칸
    pub static_refs: Vec<u32>,
    /// 네이티브에 그대로 넘겨도 되는 모양인가
    pub plain: bool,
    // ---- 여기부터는 wired 뒤에 정해진다 ----
    pub wired: bool,
    pub vtable: Rc<Vec<Mid>>,
    pub ifaces: Rc<Vec<Tid>>,
    pub cctor: Option<Mid>,
    pub finalizer: Option<Mid>,
}

#[derive(Clone)]
pub struct Method {
    pub ty: Tid,
    pub asm: u32,
    pub row: u32,
    pub inst: Vec<Tid>,
    pub name: Rc<str>,
    pub flags: u32,
    pub impl_flags: u32,
    pub params: Vec<Tid>,
    pub ret: Tid,
    pub generic: u32,
    pub slot: Option<u32>,
    pub body: Option<Rc<Body>>,
}
impl Method {
    pub fn fixed(&self) -> bool {
        self.flags & 0x10 != 0
    }
    pub fn virt(&self) -> bool {
        self.flags & 0x40 != 0
    }
    /// 대리자 부르기. 같은 대리자의 BeginInvoke와 EndInvoke는 보통 메서드처럼 부른다
    pub fn is_invoke(&self) -> bool {
        self.impl_flags & 3 == 3 && &*self.name == "Invoke"
    }
    pub fn hollow(&self) -> bool {
        self.flags & 0x400 != 0
    }
}

/// 제네릭 빈자리에 들어갈 형들
#[derive(Clone, Copy, Default)]
pub struct Gen<'a> {
    pub t: &'a [Tid],
    pub m: &'a [Tid],
}

pub struct Asm {
    pub m: Meta,
    /// 가짜 PC의 메모리에 놓인 자리
    pub base: u32,
    pub path: String,
}

/// 자주 쓰는 형들. 이름 순서대로 번호가 붙는다.
macro_rules! known {
    ($($id:ident $name:literal)*) => {
        #[derive(Clone, Copy, Default)]
        pub struct Known { $(pub $id: Tid,)* }
        impl Known {
            fn fill(w: &mut Types) -> Res<()> {
                $(w.known.$id = w.by_name($name).ok_or_else(|| format!("기본 라이브러리에 {}이 없음", $name))?;)*
                Ok(())
            }
        }
    };
}
known! {
    object "System.Object" void "System.Void" boolean "System.Boolean" char "System.Char" i1 "System.SByte" u1 "System.Byte" i2 "System.Int16" u2 "System.UInt16"
    i4 "System.Int32" u4 "System.UInt32" i8 "System.Int64" u8 "System.UInt64" r4 "System.Single" r8 "System.Double" string "System.String" nat "System.IntPtr" unat "System.UIntPtr"
    value "System.ValueType" enumt "System.Enum" array "System.Array" array_of "System.ArrayOf`1" delegate "System.Delegate" multicast "System.MulticastDelegate" nullable "System.Nullable`1"
    exception "System.Exception" typedref "System.TypedReference" rt "Zh.Rt" type_ "System.RuntimeType" decimal "System.Decimal" builder "System.Text.StringBuilder" later "System.Runtime.Remoting.Messaging.AsyncResult"
    type_handle "System.RuntimeTypeHandle" method_handle "System.RuntimeMethodHandle" field_handle "System.RuntimeFieldHandle" guid "System.Guid" handle "System.Runtime.InteropServices.SafeHandle"
}

pub type Res<T> = Result<T, String>;

#[derive(Clone, Default)]
pub struct Types {
    pub asms: Vec<Rc<Asm>>,
    pub types: Vec<Rc<Type>>,
    pub methods: Vec<Rc<Method>>,
    keys: HashMap<Key, Tid>,
    mkeys: HashMap<(Tid, u32, Vec<Tid>), Mid>,
    impls: HashMap<(Tid, Mid), Option<Mid>>,
    casts: HashMap<(Tid, Tid), bool>,
    pub known: Known,
    /// 주소의 크기(4 또는 8)
    pub ptr: u32,
    /// 정적 필드가 놓일 다음 자리
    pub arena: u32,
    pub arena_end: u32,
    pub locals: u32,
    /// 정적 칸을 가진 형들
    pub rooted: Vec<Tid>,
    /// 정적 생성자가 어디까지 돌았나(call.rs의 DONE, BROKEN). 다 끝난 형은 다시 묻지 않게 옮긴다
    pub ready: Vec<u32>,
    /// 서명에만 나오고 우리에게 없는 형의 이름들. 실제로 쓰는 명령에 닿기 전에는 상관없다
    pub lost: Vec<String>,
}

impl Types {
    pub fn t(&self, t: Tid) -> &Type {
        &self.types[t as usize]
    }
    pub fn m(&self, m: Mid) -> &Method {
        &self.methods[m as usize]
    }
    pub fn nullable(&self, t: Tid) -> bool {
        let (t, n) = (self.t(t), self.t(self.known.nullable));
        t.row == n.row && t.asm == n.asm && t.rep == Rep::Vt && !t.args.is_empty()
    }
    /// 이미 따져 본 형 바꾸기의 답
    pub fn fast(&self, have: Tid, want: Tid) -> Option<bool> {
        if want == self.known.object && self.t(have).rep != Rep::Ptr {
            return Some(true);
        }
        self.casts.get(&(have, want)).copied()
    }
    /// 이미 찾아 본 가상 메서드
    pub fn known_target(&self, t: Tid, m: Mid) -> Option<Mid> {
        if self.m(m).virt() { self.impls.get(&(t, m)).copied().flatten() } else { Some(m) }
    }
    pub fn meta(&self, a: u32) -> Rc<Asm> {
        self.asms[a as usize].clone()
    }
    pub fn start(&mut self) -> Res<()> {
        // 0번은 "없음"
        let none = Type { shape: Shape::Fn, asm: 0, row: 0, args: vec![], parent: 0, rep: Rep::Void, flags: 0, laid: true, size: 0, align: 1, fields: vec![], refs: Default::default(), statics: 0, static_refs: vec![], plain: true, wired: true, vtable: Default::default(), ifaces: Default::default(), cctor: None, finalizer: None };
        self.types.push(Rc::new(none.clone()));
        self.methods.push(Rc::new(Method { ty: 0, asm: 0, row: 0, inst: vec![], name: "".into(), flags: 0, impl_flags: 0, params: vec![], ret: 0, generic: 0, slot: None, body: None }));
        Known::fill(self)?;
        let k = self.known;
        for (t, r) in [(k.void, Rep::Void), (k.boolean, Rep::U1), (k.char, Rep::U2), (k.i1, Rep::I1), (k.u1, Rep::U1), (k.i2, Rep::I2), (k.u2, Rep::U2), (k.i4, Rep::I4), (k.u4, Rep::U4), (k.i8, Rep::I8), (k.u8, Rep::U8), (k.r4, Rep::R4), (k.r8, Rep::R8), (k.nat, Rep::Nat), (k.unat, Rep::UNat)] {
            Rc::make_mut(&mut self.types[t as usize]).rep = r;
        }
        Ok(())
    }

    // ---- 형 찾기 ----

    pub fn by_name(&mut self, n: &str) -> Option<Tid> {
        let row = *self.asms[0].m.types.get(n)?;
        self.def(0, row, &[]).ok()
    }
    /// 이름으로 찾는다. 바깥+안 모양의 이름도 된다.
    pub fn find(&self, asm: u32, n: &str) -> Option<u32> {
        let a = &self.asms[asm as usize].m;
        let mut it = n.split('+');
        let mut row = *a.types.get(it.next()?)?;
        for s in it {
            row = *a.inner.get(&row)?.iter().find(|r| a.named(TYPEDEF, **r, 1, s))?;
        }
        Some(row)
    }
    fn intern(&mut self, k: Key, f: impl FnOnce(&mut Types) -> Res<Type>) -> Res<Tid> {
        if let Some(t) = self.keys.get(&k) {
            return Ok(*t);
        }
        let t = f(self)?;
        // f가 도는 동안 같은 형이 만들어졌을 수도 있다
        if let Some(t) = self.keys.get(&k) {
            return Ok(*t);
        }
        self.types.push(Rc::new(t));
        let id = self.types.len() as Tid - 1;
        self.keys.insert(k, id);
        Ok(id)
    }
    /// 형 줄 하나를 제네릭 인자 args로 만든 형. args가 비어 있으면 제네릭의 원형 그대로다.
    pub fn def(&mut self, asm: u32, row: u32, args: &[Tid]) -> Res<Tid> {
        let key = Key::Def(asm, row, args.to_vec());
        if let Some(t) = self.keys.get(&key) {
            return Ok(*t);
        }
        let a = self.meta(asm);
        let flags = a.m.get(TYPEDEF, row, 0);
        let up = a.m.tok(TYPEDEF, row, 3);
        let mut t = Type { asm, row, args: args.to_vec(), flags, laid: false, wired: false, ..self.types.first().map(|t| (**t).clone()).unwrap_or_else(blank) };
        t.shape = if flags & 0x20 != 0 { Shape::Iface } else { Shape::Class };
        t.rep = Rep::Obj;
        let name = up_name(&a.m, up);
        let own = join(&a.m.str(TYPEDEF, row, 2), &a.m.str(TYPEDEF, row, 1));
        if name == "System.Enum" {
            let base = a.m.span(TYPEDEF, row, 4, FIELD).find(|f| a.m.get(FIELD, *f, 0) & 0x10 == 0).ok_or("바탕이 없는 열거형")?;
            let mut b = Blob::new(a.m.blob(FIELD, base, 2));
            b.u8();
            let u = self.sig(asm, &mut b, Gen::default())?;
            t.shape = Shape::Enum(u);
            t.rep = self.t(u).rep;
        } else if name == "System.ValueType" && !(asm == 0 && own == "System.Enum") {
            t.shape = Shape::Struct;
            t.rep = Rep::Vt;
        }
        let id = match self.awaited(&a.m.name, &own, args) {
            Some(l) => {
                self.types[l as usize] = Rc::new(t);
                self.keys.insert(key, l);
                l
            }
            None => self.intern(key, |_| Ok(t))?,
        };
        // 부모는 자기 자신을 인자로 받기도 한다(class A : B<A>). 번호를 먼저 받아 두고 찾는다.
        let p = if up == 0 { 0 } else { self.soft(asm, up, Gen { t: args, m: &[] }, false)? };
        Rc::make_mut(&mut self.types[id as usize]).parent = p;
        Ok(id)
    }
    pub fn of(&mut self, s: Shape) -> Res<Tid> {
        let k = self.known;
        if let Shape::Sz(e) = s {
            if let Some(t) = self.keys.get(&Key::Of(s)) {
                return Ok(*t);
            }
            // 1차원 배열은 IList<T> 따위를 갖춘 숨은 형을 부모로 둔다
            let (a, r) = (self.t(k.array_of).asm, self.t(k.array_of).row);
            let blank = (**self.types.first().unwrap()).clone();
            let id = self.intern(Key::Of(s), |_| Ok(Type { shape: s, parent: k.array, rep: Rep::Obj, laid: false, wired: false, args: vec![], ..blank }))?;
            if !matches!(self.t(e).shape, Shape::Ptr(_) | Shape::Fn) {
                let p = self.def(a, r, &[e])?;
                Rc::make_mut(&mut self.types[id as usize]).parent = p;
            }
            return Ok(id);
        }
        let blank = (**self.types.first().unwrap()).clone();
        self.intern(Key::Of(s), |_| {
            let (rep, parent) = match s {
                Shape::Md(..) => (Rep::Obj, k.array),
                Shape::Ptr(_) | Shape::Ref(_) => (Rep::Ptr, 0),
                Shape::Fn => (Rep::Nat, 0),
                // 이름만 보고는 모양을 알 수 없다. 틀에 많은 열거형으로 본다
                Shape::Lost(_, true) => (Rep::I4, k.object),
                _ => (Rep::Obj, k.object),
            };
            Ok(Type { shape: s, parent, rep, laid: false, wired: false, ..blank })
        })
    }
    pub fn array(&mut self, e: Tid) -> Tid {
        self.of(Shape::Sz(e)).unwrap()
    }

    /// 표의 값(형 정의, 형 참조, 형 서명)이 가리키는 형
    pub fn token(&mut self, asm: u32, tok: u32, g: Gen) -> Res<Tid> {
        let (t, row) = ((tok >> 24) as usize, tok & 0xff_ffff);
        match t {
            TYPEDEF => self.def(asm, row, &[]),
            TYPEREF => {
                let (a, r) = self.refer(asm, row)?;
                self.def(a, r, &[])
            }
            TYPESPEC => {
                let a = self.meta(asm);
                self.sig(asm, &mut Blob::new(a.m.blob(TYPESPEC, row, 0)), g)
            }
            _ => Err(format!("형이 아닌 값 {tok:#x}")),
        }
    }
    /// 서명 속의 형. 없는 형이어도 자리만 채워 둔다. 그 형을 만들거나 부르는 명령만 실패하면 된다.
    pub fn soft(&mut self, asm: u32, tok: u32, g: Gen, value: bool) -> Res<Tid> {
        self.token(asm, tok, g).or_else(|name| self.vanished(name, value))
    }
    fn vanished(&mut self, name: String, value: bool) -> Res<Tid> {
        let i = self.lost.iter().position(|n| *n == name).unwrap_or_else(|| {
            self.lost.push(name);
            self.lost.len() - 1
        });
        self.of(Shape::Lost(i as u32, value))
    }
    /// 실행 중에 만든 형은 만들어지기 전에 다른 형의 서명에 먼저 나올 수 있다. 그때 채워 둔 자리를 그대로 이어받아야 같은 형이 된다.
    fn awaited(&self, asm: &str, own: &str, args: &[Tid]) -> Option<Tid> {
        if !args.is_empty() || !asm.contains('\u{1}') {
            return None;
        }
        let i = self.lost.iter().position(|n| n.strip_suffix(asm).and_then(|n| n.strip_suffix('\u{1}')) == Some(own))? as u32;
        [false, true].iter().find_map(|v| self.keys.get(&Key::Of(Shape::Lost(i, *v))).copied())
    }
    /// 형 참조가 가리키는 (어셈블리, 형 줄)
    fn refer(&self, asm: u32, row: u32) -> Res<(u32, u32)> {
        let a = &self.asms[asm as usize].m;
        let scope = a.tok(TYPEREF, row, 0);
        let (ns, n) = (a.str(TYPEREF, row, 2), a.str(TYPEREF, row, 1));
        let name = join(&ns, &n);
        match (scope >> 24) as usize {
            TYPEREF => {
                let (b, o) = self.refer(asm, scope & 0xff_ffff)?;
                let m = &self.asms[b as usize].m;
                let r = m.inner.get(&o).and_then(|v| v.iter().find(|r| m.named(TYPEDEF, **r, 1, &n)));
                r.map(|r| (b, *r)).ok_or(format!("{}+{n}", m.full_name(o)))
            }
            ASSEMBLYREF => {
                let want = a.str(ASSEMBLYREF, scope & 0xff_ffff, 6);
                let Some(b) = self.asms.iter().position(|x| x.m.name == want).or((!want.contains('\u{1}')).then_some(0)) else {
                    return Err(format!("{name}\u{1}{want}"));
                };
                let b = b as u32;
                self.asms[b as usize].m.types.get(&name).map(|r| (b, *r)).or_else(|| self.asms[0].m.types.get(&name).map(|r| (0, *r))).ok_or(name)
            }
            _ => a.types.get(&name).map(|r| (asm, *r)).ok_or(name),
        }
    }
    /// 서명에서 형 하나를 읽는다.
    pub fn sig(&mut self, asm: u32, b: &mut Blob, g: Gen) -> Res<Tid> {
        let k = self.known;
        Ok(match b.u8() {
            0x01 => k.void,
            0x02 => k.boolean,
            0x03 => k.char,
            0x04 => k.i1,
            0x05 => k.u1,
            0x06 => k.i2,
            0x07 => k.u2,
            0x08 => k.i4,
            0x09 => k.u4,
            0x0a => k.i8,
            0x0b => k.u8,
            0x0c => k.r4,
            0x0d => k.r8,
            0x0e => k.string,
            0x0f => {
                let t = self.sig(asm, b, g)?;
                self.of(Shape::Ptr(t))?
            }
            0x10 => {
                let t = self.sig(asm, b, g)?;
                self.of(Shape::Ref(t))?
            }
            c @ (0x11 | 0x12) => {
                let t = b.token();
                self.soft(asm, t, g, c == 0x11)?
            }
            0x13 => {
                let i = b.num();
                match g.t.get(i as usize) {
                    Some(t) => *t,
                    None => self.of(Shape::Var(false, i))?,
                }
            }
            0x1e => {
                let i = b.num();
                match g.m.get(i as usize) {
                    Some(t) => *t,
                    None => self.of(Shape::Var(true, i))?,
                }
            }
            0x14 => {
                let e = self.sig(asm, b, g)?;
                let rank = b.num();
                for _ in 0..b.num() {
                    b.num();
                }
                for _ in 0..b.num() {
                    b.signed();
                }
                self.of(Shape::Md(e, rank))?
            }
            0x15 => {
                let value = b.u8() == 0x11;
                let t = b.token();
                let at = match (t >> 24) as usize {
                    TYPEREF => self.refer(asm, t & 0xff_ffff),
                    _ => Ok((asm, t & 0xff_ffff)),
                };
                let mut args = vec![];
                for _ in 0..b.num() {
                    args.push(self.sig(asm, b, g)?);
                }
                match at {
                    Ok((a, r)) => self.def(a, r, &args)?,
                    Err(name) => self.vanished(name, value)?,
                }
            }
            0x16 => k.typedref,
            0x18 => k.nat,
            0x19 => k.unat,
            0x1b => {
                self.method_sig(asm, b, g)?;
                self.of(Shape::Fn)?
            }
            0x1c => k.object,
            0x1d => {
                let e = self.sig(asm, b, g)?;
                self.array(e)
            }
            0x1f | 0x20 => {
                b.token();
                self.sig(asm, b, g)?
            }
            // 고정된 지역 변수
            0x45 => self.sig(asm, b, g)?,
            x => return Err(format!("모르는 형 서명 {x:#x}")),
        })
    }
    /// 메서드 서명: (부르는 약속, 제네릭 수, 돌려주는 형, 인자들)
    pub fn method_sig(&mut self, asm: u32, b: &mut Blob, g: Gen) -> Res<(u8, u32, Tid, Vec<Tid>)> {
        let c = b.u8();
        let gen = if c & 0x10 != 0 { b.num() } else { 0 };
        let n = b.num();
        let ret = self.sig(asm, b, g)?;
        let mut v = vec![];
        for _ in 0..n {
            if b.peek() == 0x41 {
                b.u8(); // 가변 인자의 경계
            }
            v.push(self.sig(asm, b, g)?);
        }
        Ok((c, gen, ret, v))
    }

    // ---- 모양 ----

    pub fn rep_size(&self, r: Rep) -> u32 {
        match r {
            Rep::Void | Rep::Vt => 0,
            Rep::I1 | Rep::U1 => 1,
            Rep::I2 | Rep::U2 => 2,
            Rep::I4 | Rep::U4 | Rep::R4 | Rep::Obj => 4,
            Rep::I8 | Rep::U8 | Rep::R8 => 8,
            Rep::Nat | Rep::UNat | Rep::Ptr => self.ptr,
        }
    }
    /// 이 형의 값 하나가 차지하는 크기와 줄 맞춤
    pub fn room(&mut self, t: Tid) -> Res<(u32, u32)> {
        let r = self.t(t).rep;
        if r != Rep::Vt {
            let n = self.rep_size(r);
            return Ok((n, n.max(1)));
        }
        self.lay(t)?;
        Ok((self.t(t).size, self.t(t).align))
    }
    /// 필드의 자리를 정한다.
    pub fn lay(&mut self, id: Tid) -> Res<()> {
        if self.t(id).laid {
            return Ok(());
        }
        let t = self.types[id as usize].clone();
        let mut n = (*t).clone();
        n.laid = true;
        if t.row == 0 {
            (n.size, n.align) = (self.rep_size(t.rep), self.rep_size(t.rep).max(1));
            if matches!(t.shape, Shape::Sz(_) | Shape::Md(..)) {
                self.wire(id)?;
                n = (*self.types[id as usize]).clone();
                n.laid = true;
            }
            self.types[id as usize] = Rc::new(n);
            return Ok(());
        }
        let a = self.meta(t.asm);
        let class = matches!(t.shape, Shape::Class);
        let (mut size, mut align, mut refs, mut plain) = (0, 1, vec![], true);
        if class && t.parent != 0 {
            self.lay(t.parent)?;
            let p = self.t(t.parent);
            (size, align, refs, plain) = (p.size, p.align, p.refs.to_vec(), p.plain);
        }
        let g = Gen { t: &t.args, m: &[] };
        let layout = a.m.find(LAYOUT, 2, t.row).next().map(|l| (a.m.get(LAYOUT, l, 0), a.m.get(LAYOUT, l, 1)));
        let pack = layout.map_or(8, |l| if l.0 == 0 { 8 } else { l.0 });
        let start = size;
        let (mut top, mut at_static, mut fields) = (size, 0u32, vec![]);
        for f in a.m.span(TYPEDEF, t.row, 4, FIELD) {
            let flags = a.m.get(FIELD, f, 0);
            let mut b = Blob::new(a.m.blob(FIELD, f, 2));
            b.u8();
            let ty = self.sig(t.asm, &mut b, g)?;
            let mut fd = Field { name: a.m.str(FIELD, f, 1), ty, off: 0, row: f, flags, local: None };
            if flags & 0x40 != 0 {
                fields.push(fd); // 상수는 자리가 없다
                continue;
            }
            if matches!(self.t(ty).shape, Shape::Var(..)) {
                fields.push(fd); // 제네릭의 원형. 실제로 만들어지는 일은 없다
                continue;
            }
            if flags & 0x10 != 0 {
                fields.push(fd); // 정적 필드의 자리는 아래에서
                continue;
            }
            let rep = self.t(ty).rep;
            let (len, al) = if ty == id { (self.rep_size(rep), self.rep_size(rep)) } else { self.room(ty)? };
            let al = al.min(pack).max(1);
            fd.off = if t.flags & 0x18 == 0x10 { a.m.find(FIELDLAYOUT, 1, f).next().map_or(0, |r| a.m.get(FIELDLAYOUT, r, 0)) + start } else { top.next_multiple_of(al) };
            self.refs_at(ty, fd.off, &mut refs);
            top = top.max(fd.off + len);
            size = size.max(top);
            align = align.max(al);
            plain &= match rep {
                Rep::Obj => false,
                Rep::Vt => self.t(ty).plain,
                _ => ty != self.known.boolean && ty != self.known.char,
            };
            fields.push(fd);
        }
        if let Some(l) = layout {
            size = size.max(l.1 + start);
        }
        if !class {
            size = if size == 0 { 1 } else { size.next_multiple_of(align) };
        }
        (n.size, n.align, n.refs, n.plain, n.fields) = (size, align, Rc::new(refs), plain && t.flags & 0x18 != 0, fields.clone());
        // 구조체가 자기 형의 정적 필드를 갖는 일이 흔하다(Guid.Empty). 크기부터 정해 두고 정적 필드를 본다
        self.settled(id, n.clone());
        for f in &mut fields {
            if f.flags & 0x50 != 0x10 || matches!(self.t(f.ty).shape, Shape::Var(..)) {
                continue;
            }
            if f.flags & 0x100 != 0 {
                f.off = a.base + a.m.find(FIELDRVA, 1, f.row).next().map_or(0, |r| a.m.get(FIELDRVA, r, 0));
            } else if self.attribute(t.asm, FIELD, f.row, "System.ThreadStaticAttribute").is_some() {
                self.locals += 1;
                f.local = Some(self.locals - 1);
            } else {
                let (len, al) = self.room(f.ty)?;
                f.off = at_static.next_multiple_of(al.max(4));
                self.refs_at(f.ty, f.off, &mut n.static_refs);
                at_static = f.off + len.max(1);
            }
        }
        if at_static > 0 {
            self.arena = self.arena.next_multiple_of(8);
            n.statics = self.arena;
            self.arena += at_static;
            if self.arena > self.arena_end {
                return Err("정적 필드가 너무 많음".into());
            }
            for f in fields.iter_mut().filter(|f| f.fixed() && f.flags & 0x140 == 0 && f.local.is_none()) {
                f.off += n.statics;
            }
            self.rooted.push(id);
        }
        n.fields = fields;
        self.settled(id, n);
        Ok(())
    }
    /// 자리를 정한 형을 표에 넣는다. 필드를 살피는 동안 wire가 먼저 끝났을 수도 있다.
    fn settled(&mut self, id: Tid, mut n: Type) {
        let now = self.t(id);
        (n.wired, n.vtable, n.ifaces, n.cctor, n.finalizer) = (now.wired, now.vtable.clone(), now.ifaces.clone(), now.cctor, now.finalizer);
        self.types[id as usize] = Rc::new(n);
    }
    /// 형 ty의 값이 off에 있을 때 그 안의 참조들
    fn refs_at(&self, ty: Tid, off: u32, refs: &mut Vec<u32>) {
        match self.t(ty).rep {
            Rep::Obj => refs.push(off),
            Rep::Vt => refs.extend(self.t(ty).refs.iter().map(|r| off + r)),
            _ => {}
        }
    }

    // ---- 메서드 ----

    /// 형 ty의 메서드 줄 row를 제네릭 인자 inst로
    pub fn method(&mut self, ty: Tid, row: u32, inst: &[Tid]) -> Res<Mid> {
        let key = (ty, row, inst.to_vec());
        if let Some(m) = self.mkeys.get(&key) {
            return Ok(*m);
        }
        let t = self.types[ty as usize].clone();
        let a = self.meta(t.asm);
        let mut b = Blob::new(a.m.blob(METHOD, row, 4));
        let (_, generic, ret, params) = self.method_sig(t.asm, &mut b, Gen { t: &t.args, m: inst })?;
        let m = Method { ty, asm: t.asm, row, inst: inst.to_vec(), name: a.m.str(METHOD, row, 3).into(), flags: a.m.get(METHOD, row, 2), impl_flags: a.m.get(METHOD, row, 1), params, ret, generic, slot: None, body: None };
        self.methods.push(Rc::new(m));
        let id = self.methods.len() as Mid - 1;
        self.mkeys.insert(key, id);
        Ok(id)
    }
    /// 네이티브 함수의 주소 p를 대리자 t로 부를 때 쓸 메서드. 몸은 DllImport와 같은 다리다.
    pub fn pointer(&mut self, t: Tid, p: u32) -> Res<Mid> {
        let key = (t, 0, vec![p]);
        if let Some(m) = self.mkeys.get(&key) {
            return Ok(*m);
        }
        let i = self.method_named(t, "Invoke")?;
        let me = self.methods[i as usize].clone();
        self.methods.push(Rc::new(Method { row: 0, inst: vec![], name: "Native".into(), flags: 0x2010, impl_flags: 0, slot: None, body: None, ..(*me).clone() }));
        let id = self.methods.len() as Mid - 1;
        self.mkeys.insert(key, id);
        Ok(id)
    }
    /// 이름이 같은 메서드 가운데 첫 번째
    pub fn method_named(&mut self, ty: Tid, name: &str) -> Res<Mid> {
        let t = self.types[ty as usize].clone();
        let a = self.meta(t.asm);
        let r = a.m.span(TYPEDEF, t.row, 5, METHOD).find(|r| a.m.named(METHOD, *r, 3, name));
        self.method(ty, r.ok_or_else(|| format!("{}.{name}", self.name(ty)))?, &[])
    }
    /// 메서드를 부르는 자리의 값이 가리키는 메서드. 배열의 숨은 메서드면 이름과 함께 돌려준다.
    pub fn callee(&mut self, asm: u32, tok: u32, g: Gen) -> Res<Callee> {
        let a = self.meta(asm);
        let row = tok & 0xff_ffff;
        match (tok >> 24) as usize {
            METHOD => {
                let o = a.m.owner(5, row);
                // 제네릭 형 안에서 제 메서드를 줄 번호로 바로 부르는 일은 없다(형 서명을 거친다). 원형 그대로 만든다
                let t = self.def(asm, o, &[])?;
                Ok(Callee::Method(self.method(t, row, &[])?))
            }
            MEMBERREF => self.member(asm, row, g, &[]),
            METHODSPEC => {
                let mut b = Blob::new(a.m.blob(METHODSPEC, row, 1));
                b.u8();
                let mut inst = vec![];
                for _ in 0..b.num() {
                    inst.push(self.sig(asm, &mut b, g)?);
                }
                let to = a.m.tok(METHODSPEC, row, 0);
                match (to >> 24) as usize {
                    METHOD => {
                        let r = to & 0xff_ffff;
                        let t = self.def(asm, a.m.owner(5, r), &[])?;
                        Ok(Callee::Method(self.method(t, r, &inst)?))
                    }
                    _ => self.member(asm, to & 0xff_ffff, g, &inst),
                }
            }
            _ => Err(format!("메서드가 아닌 값 {tok:#x}")),
        }
    }
    fn member(&mut self, asm: u32, row: u32, g: Gen, inst: &[Tid]) -> Res<Callee> {
        let a = self.meta(asm);
        let p = a.m.tok(MEMBERREF, row, 0);
        let name = a.m.str(MEMBERREF, row, 1);
        let sig = a.m.blob(MEMBERREF, row, 2);
        if (p >> 24) as usize == METHOD {
            // 가변 인자를 부르는 자리
            let r = p & 0xff_ffff;
            let t = self.def(asm, a.m.owner(5, r), &[])?;
            return Ok(Callee::Method(self.method(t, r, &[])?));
        }
        let ty = self.token(asm, p, g)?;
        if matches!(self.t(ty).shape, Shape::Md(..) | Shape::Sz(_)) && matches!(name.as_str(), "Get" | "Set" | "Address" | ".ctor") {
            let (.., params) = self.method_sig(asm, &mut Blob::new(sig), g)?;
            return Ok(Callee::Array(ty, name, params.len() as u32));
        }
        // 제네릭 인자를 채우기 전의 모양끼리 견준다. 채운 뒤에는 F(T)와 F(int)가 같아 보일 수 있다.
        let want = self.method_sig(asm, &mut Blob::new(sig), Gen::default())?;
        let mut at = ty;
        while at != 0 {
            let t = self.types[at as usize].clone();
            if t.row != 0 {
                let d = self.meta(t.asm);
                for r in d.m.span(TYPEDEF, t.row, 5, METHOD) {
                    if d.m.named(METHOD, r, 3, &name) {
                        let have = self.method_sig(t.asm, &mut Blob::new(d.m.blob(METHOD, r, 4)), Gen::default());
                        if have.is_ok_and(|h| h.1 == want.1 && h.2 == want.2 && h.3 == want.3 && (h.0 ^ want.0) & 0x20 == 0) {
                            return Ok(Callee::Method(self.method(at, r, inst)?));
                        }
                    }
                }
            }
            at = t.parent;
        }
        let args: Vec<String> = want.3.iter().map(|p| self.name(*p)).collect();
        Err(format!("{}.{name}({})", self.name(ty), args.join(", ")))
    }
    /// 필드를 가리키는 값 → (형, 필드 순서)
    pub fn field(&mut self, asm: u32, tok: u32, g: Gen) -> Res<(Tid, usize)> {
        let a = self.meta(asm);
        let row = tok & 0xff_ffff;
        if (tok >> 24) as usize == FIELD {
            let o = a.m.owner(4, row);
            let t = self.def(asm, o, &[])?;
            self.lay(t)?;
            return Ok((t, (row - a.m.get(TYPEDEF, o, 4)) as usize));
        }
        let ty = self.token(asm, a.m.tok(MEMBERREF, row, 0), g)?;
        let name = a.m.str(MEMBERREF, row, 1);
        let mut at = ty;
        while at != 0 {
            self.lay(at)?;
            if let Some(i) = self.t(at).fields.iter().position(|f| f.name == name) {
                return Ok((at, i));
            }
            at = self.t(at).parent;
        }
        Err(format!("{}.{name}", self.name(ty)))
    }

    /// 가상 메서드 표와 인터페이스, 정적 생성자를 정한다.
    pub fn wire(&mut self, id: Tid) -> Res<()> {
        if self.t(id).wired {
            return Ok(());
        }
        let t = self.types[id as usize].clone();
        let (mut vt, mut ifaces, mut fin) = (vec![], vec![], None);
        if t.parent != 0 {
            self.wire(t.parent)?;
            let p = self.t(t.parent);
            (vt, ifaces, fin) = (p.vtable.to_vec(), p.ifaces.to_vec(), p.finalizer);
        }
        let mut cctor = None;
        if t.row != 0 {
            let a = self.meta(t.asm);
            let g = Gen { t: &t.args, m: &[] };
            let mine: Vec<u32> = a.m.find(IFACEIMPL, 0, t.row).map(|i| a.m.tok(IFACEIMPL, i, 1)).collect();
            for i in mine {
                let i = self.soft(t.asm, i, g, false)?;
                self.wire(i)?;
                for x in std::iter::once(i).chain(self.t(i).ifaces.to_vec()) {
                    if !ifaces.contains(&x) {
                        ifaces.push(x);
                    }
                }
            }
            let up = vt.len();
            for r in a.m.span(TYPEDEF, t.row, 5, METHOD) {
                let flags = a.m.get(METHOD, r, 2);
                if flags & 0x1810 == 0x1810 && a.m.named(METHOD, r, 3, ".cctor") {
                    cctor = Some(self.method(id, r, &[])?);
                }
                if flags & 0x40 == 0 {
                    continue;
                }
                let m = match self.method(id, r, &[]) {
                    Ok(m) => m,
                    Err(_) => continue, // 서명에 우리가 모르는 형이 있다. 부르지 않으면 상관없다
                };
                let me = self.methods[m as usize].clone();
                let slot = if flags & 0x100 != 0 { None } else { (0..up).rev().find(|s| self.alike(vt[*s], &me)) };
                let slot = slot.unwrap_or_else(|| {
                    vt.push(m);
                    vt.len() - 1
                });
                vt[slot] = m;
                Rc::make_mut(&mut self.methods[m as usize]).slot = Some(slot as u32);
                if &*me.name == "Finalize" && me.params.is_empty() && t.parent != 0 {
                    fin = Some(m);
                }
            }
            // "이 메서드가 저 가상 메서드의 자리를 맡는다"고 따로 적은 것. 인터페이스의 것은 find_impl에서 본다
            for i in a.m.find(IMPL, 0, t.row).collect::<Vec<_>>() {
                let (body, decl) = (a.m.tok(IMPL, i, 1), a.m.tok(IMPL, i, 2));
                if let (Ok(Callee::Method(d)), Ok(Callee::Method(b))) = (self.callee(t.asm, decl, g), self.callee(t.asm, body, g)) {
                    let (dt, slot) = (self.m(d).ty, self.m(d).slot);
                    if let (Shape::Class, Some(s)) = (self.t(dt).shape, slot) {
                        let b = self.on(b, id)?;
                        vt[s as usize] = b;
                    }
                }
            }
        }
        let n = Rc::make_mut(&mut self.types[id as usize]);
        (n.vtable, n.ifaces, n.cctor, n.finalizer, n.wired) = (Rc::new(vt), Rc::new(ifaces), cctor, fin, true);
        Ok(())
    }
    /// 제네릭 원형에서 찾은 메서드를 실제 형의 것으로
    fn on(&mut self, m: Mid, ty: Tid) -> Res<Mid> {
        let (r, i, o) = (self.m(m).row, self.m(m).inst.clone(), self.m(m).ty);
        if self.t(o).row == self.t(ty).row && self.t(o).asm == self.t(ty).asm { self.method(ty, r, &i) } else { Ok(m) }
    }
    fn alike(&self, a: Mid, b: &Method) -> bool {
        let a = self.m(a);
        a.name == b.name && a.generic == b.generic && a.params == b.params && a.ret == b.ret
    }
    /// 형 t의 물건에서 가상 메서드 m을 부르면 실제로 불리는 메서드
    pub fn target(&mut self, t: Tid, m: Mid) -> Res<Mid> {
        let me = self.m(m);
        if !me.virt() {
            return Ok(m);
        }
        if let Some(r) = self.impls.get(&(t, m)) {
            return r.ok_or_else(|| self.lost(t, m));
        }
        let me = self.methods[m as usize].clone();
        self.wire(t)?;
        self.wire(me.ty)?;
        let r = if self.t(me.ty).shape == Shape::Iface {
            self.find_impl(t, m)?
        } else {
            let base = if me.inst.is_empty() { m } else { self.method(me.ty, me.row, &[])? };
            let s = self.m(base).slot.ok_or("자리가 없는 가상 메서드")?;
            self.t(t).vtable.get(s as usize).copied()
        };
        let r = match r {
            Some(r) if !me.inst.is_empty() => {
                let (o, row) = (self.m(r).ty, self.m(r).row);
                Some(self.method(o, row, &me.inst)?)
            }
            r => r,
        };
        self.impls.insert((t, m), r);
        r.ok_or_else(|| self.lost(t, m))
    }
    fn lost(&self, t: Tid, m: Mid) -> String {
        format!("{}에 {}.{}", self.name(t), self.name(self.m(m).ty), self.m(m).name)
    }
    fn find_impl(&mut self, t: Tid, m: Mid) -> Res<Option<Mid>> {
        let me = self.methods[m as usize].clone();
        let mut iface = me.ty;
        if !self.t(t).ifaces.contains(&iface) {
            // IEnumerable<string>을 IEnumerable<object>로 부르는 경우
            // 배열은 원소가 통하면 ICollection<부모>로도 부를 수 있다. 통하는지는 형을 바꿀 때 이미 보았다
            let all = self.t(t).ifaces.clone();
            let array = matches!(self.t(t).shape, Shape::Sz(_));
            match all.iter().find(|i| self.t(**i).row == self.t(iface).row && self.t(**i).asm == self.t(iface).asm && (array || self.casts_to(**i, iface))) {
                Some(i) => iface = *i,
                None => return Ok(None),
            }
        }
        let want = self.method(iface, me.row, &[])?;
        let w = self.methods[want as usize].clone();
        let mut c = t;
        let mut open = false;
        while c != 0 {
            let ct = self.types[c as usize].clone();
            if ct.row != 0 {
                let a = self.meta(ct.asm);
                let g = Gen { t: &ct.args, m: &[] };
                for i in a.m.find(IMPL, 0, ct.row).collect::<Vec<_>>() {
                    if let Ok(Callee::Method(d)) = self.callee(ct.asm, a.m.tok(IMPL, i, 2), g) {
                        if (self.m(d).ty, self.m(d).row) == (iface, me.row) {
                            let Callee::Method(b) = self.callee(ct.asm, a.m.tok(IMPL, i, 1), g)? else { continue };
                            return Ok(Some(self.on(b, c)?));
                        }
                    }
                }
                // 이 인터페이스를 스스로 내건 가장 가까운 형부터 이름으로 찾는다
                if !open {
                    let mine: Vec<u32> = a.m.find(IFACEIMPL, 0, ct.row).map(|i| a.m.tok(IFACEIMPL, i, 1)).collect();
                    for i in mine {
                        let i = self.token(ct.asm, i, g)?;
                        self.wire(i)?;
                        open |= i == iface || self.t(i).ifaces.contains(&iface);
                    }
                }
                if open {
                    for r in a.m.span(TYPEDEF, ct.row, 5, METHOD) {
                        let f = a.m.get(METHOD, r, 2);
                        if f & 0x47 == 0x46 && a.m.named(METHOD, r, 3, &w.name) {
                            let b = self.method(c, r, &[])?;
                            if self.alike(b, &w) {
                                let s = self.m(b).slot;
                                return Ok(Some(s.and_then(|s| self.t(t).vtable.get(s as usize).copied()).unwrap_or(b)));
                            }
                        }
                    }
                }
            }
            c = ct.parent;
        }
        Ok(if w.hollow() { None } else { Some(want) })
    }

    /// a의 물건을 b로 볼 수 있는가
    pub fn casts_to(&mut self, a: Tid, b: Tid) -> bool {
        if a == b || b == self.known.object && self.t(a).rep != Rep::Ptr {
            return true;
        }
        if let Some(v) = self.casts.get(&(a, b)) {
            return *v;
        }
        // 서로를 되묻는 형(IComparable<T> 따위)에서 끝없이 돌지 않게
        self.casts.insert((a, b), false);
        let v = self.fits(a, b).unwrap_or(false);
        self.casts.insert((a, b), v);
        v
    }
    fn fits(&mut self, a: Tid, b: Tid) -> Res<bool> {
        let (ta, tb) = (self.types[a as usize].clone(), self.types[b as usize].clone());
        match (ta.shape, tb.shape) {
            (Shape::Sz(x), Shape::Sz(y)) => return Ok(self.element(x, y)),
            (Shape::Md(x, n), Shape::Md(y, m)) => return Ok(n == m && self.element(x, y)),
            (_, Shape::Sz(_) | Shape::Md(..) | Shape::Ptr(_) | Shape::Ref(_)) => return Ok(false),
            _ => {}
        }
        if tb.shape == Shape::Iface {
            self.wire(a)?;
            let mut all = self.t(a).ifaces.to_vec();
            if ta.shape == Shape::Iface {
                all.push(a);
            }
            if all.contains(&b) {
                return Ok(true);
            }
            if !tb.args.is_empty() {
                let array = matches!(ta.shape, Shape::Sz(_));
                for i in all {
                    let ti = self.types[i as usize].clone();
                    if ti.row == tb.row && ti.asm == tb.asm && self.vary(&ti, &tb, array) {
                        return Ok(true);
                    }
                }
            }
            return Ok(false);
        }
        let mut c = a;
        while c != 0 {
            if c == b {
                return Ok(true);
            }
            let tc = self.types[c as usize].clone();
            if tc.row == tb.row && tc.asm == tb.asm && !tb.args.is_empty() && self.vary(&tc, &tb, false) {
                return Ok(true);
            }
            c = tc.parent;
        }
        Ok(false)
    }
    /// 배열의 칸 x를 y로 볼 수 있는가. 부호만 다른 정수는 같은 것으로 친다.
    fn element(&mut self, x: Tid, y: Tid) -> bool {
        let plain = |r: Rep| match r {
            Rep::I1 => Rep::U1,
            Rep::I2 => Rep::U2,
            Rep::I4 => Rep::U4,
            Rep::I8 => Rep::U8,
            Rep::Nat => Rep::UNat,
            r => r,
        };
        let (rx, ry) = (self.t(x).rep, self.t(y).rep);
        if rx == Rep::Obj && ry == Rep::Obj { self.casts_to(x, y) } else { x == y || rx != Rep::Vt && rx != Rep::Obj && plain(rx) == plain(ry) && ![x, y].iter().any(|t| *t == self.known.boolean || *t == self.known.char) }
    }
    fn vary(&mut self, a: &Type, b: &Type, array: bool) -> bool {
        let d = self.meta(b.asm);
        for (i, (x, y)) in a.args.iter().zip(&b.args).enumerate() {
            if x == y {
                continue;
            }
            let code = Meta::code(12, TYPEDEF, b.row);
            let how = d.m.find(GENPARAM, 0, i as u32).find(|r| d.m.get(GENPARAM, *r, 2) == code).map_or(0, |r| d.m.get(GENPARAM, r, 1) & 3);
            let refs = self.t(*x).rep == Rep::Obj && self.t(*y).rep == Rep::Obj;
            let ok = match how {
                _ if array => self.element(*x, *y),
                1 => refs && self.casts_to(*x, *y),
                2 => refs && self.casts_to(*y, *x),
                _ => false,
            };
            if !ok {
                return false;
            }
        }
        true
    }

    // ---- 이름과 속성 ----

    /// 사람이 읽는 이름. C#의 typeof(T).ToString()과 같다.
    pub fn name(&self, id: Tid) -> String {
        let t = self.t(id);
        match t.shape {
            Shape::Sz(e) => self.name(e) + "[]",
            Shape::Md(e, 1) => self.name(e) + "[*]",
            Shape::Md(e, n) => format!("{}[{}]", self.name(e), ",".repeat(n as usize - 1)),
            Shape::Ptr(e) => self.name(e) + "*",
            Shape::Ref(e) => self.name(e) + "&",
            Shape::Var(m, i) => if m { format!("!!{i}") } else { format!("!{i}") },
            Shape::Fn => "(fnptr)".into(),
            Shape::Lost(i, _) => self.lost[i as usize].clone(),
            _ => {
                let mut s = self.asms[t.asm as usize].m.full_name(t.row);
                if !t.args.is_empty() {
                    let a: Vec<String> = t.args.iter().map(|a| self.name(*a)).collect();
                    s += &format!("[{}]", a.join(","));
                }
                s
            }
        }
    }
    /// 지나온 길에 적는 메서드의 이름. "이름공간.형.메서드(형 이름, ...)"
    pub fn full(&mut self, m: Mid) -> String {
        let me = self.methods[m as usize].clone();
        let t = self.types[me.ty as usize].clone();
        let a = self.meta(t.asm);
        let mut s = format!("{}.{}", a.m.full_name(t.row).replace('+', "."), me.name);
        let holes = |kind: usize, row: u32| -> Vec<String> {
            let mut v: Vec<(u32, String)> = a.m.find(GENPARAM, 2, (kind as u32) << 24 | row).map(|g| (a.m.get(GENPARAM, g, 0), a.m.str(GENPARAM, g, 3))).collect();
            v.sort();
            v.into_iter().map(|x| x.1).collect()
        };
        let (of_type, of_method) = (holes(TYPEDEF, t.row), holes(METHOD, me.row));
        if !of_method.is_empty() {
            s += &format!("[{}]", of_method.join(","));
        }
        let params = if me.row == 0 { me.params.clone() } else { self.method_sig(t.asm, &mut Blob::new(a.m.blob(METHOD, me.row, 4)), Gen::default()).map_or(vec![], |x| x.3) };
        let v: Vec<String> = params.iter().enumerate().map(|(i, p)| {
            let n = a.m.span(METHOD, me.row, 5, PARAM).find(|p| a.m.get(PARAM, *p, 1) == i as u32 + 1).map_or(String::new(), |p| a.m.str(PARAM, p, 2));
            format!("{} {n}", self.short(*p, &of_type, &of_method))
        }).collect();
        s + &format!("({})", v.join(", "))
    }
    /// 이름공간과 제네릭 인자를 뺀 이름
    fn short(&self, id: Tid, ts: &[String], ms: &[String]) -> String {
        let t = self.t(id);
        match t.shape {
            Shape::Sz(e) => self.short(e, ts, ms) + "[]",
            Shape::Md(e, n) => format!("{}[{}]", self.short(e, ts, ms), ",".repeat(n as usize - 1)),
            Shape::Ptr(e) => self.short(e, ts, ms) + "*",
            Shape::Ref(e) => self.short(e, ts, ms) + "&",
            Shape::Var(m, i) => if m { ms } else { ts }.get(i as usize).cloned().unwrap_or_default(),
            Shape::Fn => "IntPtr".into(),
            Shape::Lost(i, _) => self.lost[i as usize].rsplit(['.', '+']).next().unwrap_or("").into(),
            _ => self.asms[t.asm as usize].m.str(TYPEDEF, t.row, 1),
        }
    }
    /// 이름표(attribute)가 붙어 있으면 그 값의 덩어리를 돌려준다.
    pub fn attribute(&self, asm: u32, table: usize, row: u32, name: &str) -> Option<Vec<u8>> {
        let a = &self.asms[asm as usize].m;
        let key = Meta::code(2, table, row);
        let first = a.first(ATTRIBUTE, 0, key)?;
        (first..=a.rows(ATTRIBUTE)).take_while(|i| a.get(ATTRIBUTE, *i, 0) == key).find(|i| self.attribute_type(asm, *i).as_deref() == Some(name)).map(|i| a.blob(ATTRIBUTE, i, 2).to_vec())
    }
    fn attribute_type(&self, asm: u32, i: u32) -> Option<String> {
        let a = &self.asms[asm as usize].m;
        let c = a.tok(ATTRIBUTE, i, 1);
        let r = c & 0xff_ffff;
        match (c >> 24) as usize {
            METHOD => Some(a.full_name(a.owner(5, r))),
            _ => match a.tok(MEMBERREF, r, 0) {
                p if (p >> 24) as usize == TYPEREF => Some(join(&a.str(TYPEREF, p & 0xff_ffff, 2), &a.str(TYPEREF, p & 0xff_ffff, 1))),
                p if (p >> 24) as usize == TYPEDEF => Some(a.full_name(p & 0xff_ffff)),
                _ => None,
            },
        }
    }
}

pub enum Callee {
    Method(Mid),
    /// 배열의 숨은 메서드: 배열 형, 이름, 인자 수
    Array(Tid, String, u32),
}

fn blank() -> Type {
    Type { shape: Shape::Class, asm: 0, row: 0, args: vec![], parent: 0, rep: Rep::Obj, flags: 0, laid: false, size: 0, align: 1, fields: vec![], refs: Default::default(), statics: 0, static_refs: vec![], plain: false, wired: false, vtable: Default::default(), ifaces: Default::default(), cctor: None, finalizer: None }
}
fn up_name(m: &Meta, tok: u32) -> String {
    let r = tok & 0xff_ffff;
    match (tok >> 24) as usize {
        TYPEREF => join(&m.str(TYPEREF, r, 2), &m.str(TYPEREF, r, 1)),
        TYPEDEF if r != 0 => meta::join(&m.str(TYPEDEF, r, 2), &m.str(TYPEDEF, r, 1)),
        _ => String::new(),
    }
}
