//! 클래스 라이브러리(bcl/)가 C#으로는 할 수 없어 본체에 맡긴 것들. C# 쪽에는 InternalCall이라고 적혀 있다.
//!
//! 이름은 "형_메서드"다. 인자는 값(물건이면 주소)으로 받고, 결과도 값 하나로 돌려준다.
use super::compile::*;
use super::decimal::{Bad, Dec};
use super::meta::*;
use super::run::*;
use super::types::*;
use super::{attach, Lock};
use crate::cpu::Trace;
use crate::win::shape::at;
use std::rc::Rc;

/// 끝나면 돌려받은 값을 물건으로 싼다
pub const BOXED: u32 = 8;

const UNICODE: &[u8] = include_bytes!("../../assets/unicode.bin");
fn half(i: usize) -> u16 {
    u16::from_le_bytes([UNICODE[i], UNICODE[i + 1]])
}
fn category(c: u16) -> u32 {
    let n = half(0) as usize;
    let (mut a, mut b) = (0, n);
    while b - a > 1 {
        let m = (a + b) / 2;
        if half(2 + 3 * m) <= c { a = m } else { b = m }
    }
    UNICODE[2 + 3 * a + 2] as u32
}
fn value(c: u16) -> f64 {
    let v = &UNICODE[2 + 3 * half(0) as usize..];
    let i = v.chunks_exact(10).find(|x| u16::from_le_bytes([x[0], x[1]]) == c);
    i.map_or(-1.0, |x| f64::from_le_bytes(x[2..].try_into().unwrap()))
}
/// 한 글자로 바뀌는 것만 바꾼다(ß 따위는 그대로).
fn one(c: u16, mut it: impl Iterator<Item = char>) -> u64 {
    match (it.next(), it.next()) {
        (Some(x), None) if (x as u32) < 0x10000 => x as u64,
        _ => c as u64,
    }
}
fn ch(v: u64) -> Option<char> {
    char::from_u32(v as u32 & 0xffff)
}

/// 이름표를 만들고, 번호로 찾아가는 갈림길을 만든다.
macro_rules! icalls {
    ($r:ident, $a:ident, $m:ident, $o:ident; $($n:ident => $e:expr,)*) => {
        #[allow(non_camel_case_types)]
        #[repr(u32)]
        enum Id { $($n,)* }
        const NAMES: &[&str] = &[$(stringify!($n),)*];
        impl<T: Trace> Run<'_, T> {
            fn dispatch(&mut self, id: u32, $m: Mid, $a: &[u64], $o: &Op) -> Go<u64> {
                let $r = self;
                $(if id == Id::$n as u32 { return $e; })*
                Err("본체에 없는 함수".to_string().into())
            }
        }
    };
}
/// 형과 메서드의 이름으로 번호를 찾는다.
pub fn find(ty: &str, name: &str) -> Option<u32> {
    let ty = ty.rsplit(['.', '+']).next()?;
    NAMES.iter().position(|n| n.strip_prefix(ty).and_then(|n| n.strip_prefix('_')) == Some(name)).map(|i| i as u32)
}

fn f(v: u64) -> f64 {
    f64::from_bits(v)
}
fn yes(v: bool) -> Go<u64> {
    Ok(v as u64)
}
fn none(r: Go<()>) -> Go<u64> {
    r.map(|_| 0)
}

icalls! { r, a, m, o;
    Interlocked_Cas32 => {
        let v = r.ld(a[0] as u32, 4)?;
        if v as u32 == a[2] as u32 { r.st(a[0] as u32, a[1], 4)?; }
        Ok(v)
    },
    Interlocked_Add32 => {
        let v = r.ld(a[0] as u32, 4)?.wrapping_add(a[1]);
        r.st(a[0] as u32, v, 4)?;
        Ok(v)
    },
    Monitor_Take => r.take(a[0] as u32),
    Monitor_Drop => r.release(a[0] as u32),
    Array_Move => r.array_move(a[0] as u32, a[1] as u32, a[2] as u32, a[3] as u32, a[4] as u32),
    String_FastAlloc => {
        if (a[0] as i32) < 0 || a[0] as u32 > 0x3000_0000 { return Err(Halt::Raise("Memory", vec![])); }
        r.new_text(a[0] as u32).map(|v| v as u64)
    },
    Buffer_Move => none(r.copy(a[0] as u32, a[1] as u32, a[2] as u32)),
    BigInteger_Power => {
        // 밑과 결과는 나누는 수와 같은 길이 n이다
        let n = a[1] as u32;
        let words = |r: &mut Run<_>, p: u64, n: u32| -> Go<Vec<u32>> { (0..n).map(|i| r.ld(p as u32 + 4 * i, 4).map(|v| v as u32)).collect() };
        let (b, e, m) = (words(r, a[0], n)?, words(r, a[2], a[3] as u32)?, words(r, a[4], n)?);
        for (i, v) in power(&b, &e, &m).iter().enumerate() { r.st(a[5] as u32 + 4 * i as u32, *v as u64, 4)?; }
        Ok(0)
    },
    Object_Kind => r.type_of(a[0] as u32).map(|t| t as u64),
    Object_MemberwiseClone => r.twin(a[0] as u32),

    Interlocked_Add64 => {
        let v = r.ld(a[0] as u32, 8)?.wrapping_add(a[1]);
        r.st(a[0] as u32, v, 8)?;
        Ok(v)
    },
    Interlocked_Swap32 => r.swap(a[0], a[1], 4),
    Interlocked_Swap64 => r.swap(a[0], a[1], 8),
    Interlocked_SwapObj => r.swap(a[0], a[1], 4),
    Interlocked_SwapT => r.swap(a[0], a[1], 4),
    Interlocked_Cas64 => {
        let v = r.ld(a[0] as u32, 8)?;
        if v == a[2] { r.st(a[0] as u32, a[1], 8)?; }
        Ok(v)
    },
    Interlocked_CasObj => r.dispatch(Id::Interlocked_Cas32 as u32, m, a, o),
    Interlocked_CasT => r.dispatch(Id::Interlocked_Cas32 as u32, m, a, o),
    Monitor_Queue => {
        if r.take(a[0] as u32)? != 0 {
            r.lock(a[0] as u32).queue.retain(|e| *e != a[1] as u32);
            return Ok(1);
        }
        let l = r.lock(a[0] as u32);
        if !l.queue.contains(&(a[1] as u32)) { l.queue.push(a[1] as u32); }
        Ok(0)
    },
    Monitor_Unqueue => {
        r.lock(a[0] as u32).queue.retain(|e| *e != a[1] as u32);
        r.tidy(a[0] as u32);
        Ok(0)
    },
    Monitor_Mine => {
        let me = r.k.tid();
        yes(r.clr.locks.get(&(a[0] as u32)).is_some_and(|l| l.owner == me))
    },
    Monitor_Rest => {
        let l = r.lock(a[0] as u32);
        let n = std::mem::take(&mut l.depth);
        l.owner = 0;
        l.rest.push(a[1] as u32);
        let next = l.queue.first().copied().unwrap_or(0);
        r.st(a[2] as u32, next as u64, r.clr.w.ptr)?;
        Ok(n as u64)
    },
    Monitor_Resting => {
        let e = a[1] as u32;
        let l = r.lock(a[0] as u32);
        let had = l.rest.contains(&e);
        if a[2] as u8 != 0 { l.rest.retain(|x| *x != e); }
        r.tidy(a[0] as u32);
        yes(had)
    },
    Monitor_Signal => {
        let l = r.lock(a[0] as u32);
        Ok(if l.rest.is_empty() { 0 } else { l.rest.remove(0) as u64 })
    },
    Monitor_Deepen => {
        r.lock(a[0] as u32).depth = a[1] as u32;
        Ok(0)
    },

    Enum_Names => r.enum_names(a[0] as Tid, a[1] as u32),
    Enum_Bare => {
        let t = r.type_of(a[0] as u32)?;
        let t = if let Shape::Enum(u) = r.clr.w.t(t).shape { u } else { t };
        r.boxed(t, a[0] as u32 + 8).map(|v| v as u64)
    },
    Enum_Make => {
        let t = a[0] as Tid;
        let n = r.clr.types().room(t)?.0;
        let b = r.alloc(t, 8 + n)?;
        r.st(b + 8, a[1], n)?;
        Ok(b as u64)
    },
    GC_Run => none(r.collect()),
    GC_Runs => Ok(r.clr.heap.runs as u64),
    GC_Used => Ok(r.clr.heap.live + r.clr.heap.since),
    GC_SuppressFinalize => {
        if r.clr.finals.contains(&(a[0] as u32)) { Rc::make_mut(&mut r.clr.finals).retain(|x| *x != a[0] as u32); }
        Ok(0)
    },
    GC_ReRegisterForFinalize => {
        let t = r.type_of(a[0] as u32)?;
        if r.clr.w.t(t).finalizer.is_some() { Rc::make_mut(&mut r.clr.finals).push(a[0] as u32); }
        Ok(0)
    },

    Rt_NextDead => Ok(if r.clr.dying.is_empty() { 0 } else { Rc::make_mut(&mut r.clr.dying).remove(0) as u64 }),
    Rt_Buried => {
        r.clr.burying = false;
        Ok(0)
    },
    Rt_AllDead => {
        let v = std::mem::take(&mut r.clr.finals);
        Rc::make_mut(&mut r.clr.dying).extend(v.iter());
        Ok(0)
    },
    Rt_Main => {
        let Some(e) = r.entry_point(1)? else { return Err("프로그램의 시작 메서드".to_string().into()) };
        let me = r.clr.w.methods[e as usize].clone();
        r.ready(me.ty)?;
        r.st(r.fp + o.a, 0, 4)?;
        Err(Halt::Call(e, if me.params.is_empty() { vec![] } else { vec![a[0]] }))
    },
    FinalizeCall_Run => {
        let t = r.type_of(a[0] as u32)?;
        match r.clr.w.t(t).finalizer {
            Some(f) => Err(Halt::Call(f, vec![a[0]])),
            None => Ok(0),
        }
    },
    RuntimeHelpers_InitializeArray => {
        let (arr, h) = (a[0] as u32, a[1]);
        let (_, size, to, n) = r.items(arr)?;
        let from = r.clr.w.t((h >> 12) as Tid).fields.get(h as usize & 0xfff).ok_or_else(|| "배열의 처음 값".to_string())?.off;
        none(r.copy(to, from, size * n))
    },
    RuntimeHelpers_GetHashCode => {
        let p = a[0] as u32;
        if p == 0 { return Ok(0); }
        let v = r.ld(p + 4, 4)?;
        if v != 0 { return Ok(v); }
        // 만든 차례대로 흩어 놓은 수. 진짜도 주소와 상관없는 수를 준다
        r.clr.hash = r.clr.hash.wrapping_add(0x9e37_79b9);
        let h = (r.clr.hash ^ r.clr.hash >> 15).wrapping_mul(0x2c1b_3c6d) >> 6 | 1;
        r.st(p + 4, h as u64, 4)?;
        Ok(h as u64)
    },
    RuntimeHelpers_SameBytes => {
        let (t, u) = (r.type_of(a[0] as u32)?, r.type_of(a[1] as u32)?);
        if t != u { return Ok(0); }
        let n = r.clr.types().room(t)?.0;
        yes(r.m.read_bytes(a[0] as u32 + 8, n)? == r.m.read_bytes(a[1] as u32 + 8, n)?)
    },
    RuntimeHelpers_Fields => {
        let p = a[0] as u32;
        let t = r.type_of(p)?;
        r.clr.types().lay(t)?;
        let ty = r.clr.w.types[t as usize].clone();
        let mut v = vec![];
        for x in ty.fields.iter().filter(|x| !x.fixed()) {
            v.push(r.boxed(x.ty, p + 8 + x.off)?);
        }
        r.list(r.clr.w.known.object, &v)
    },
    RuntimeHelpers_Blank => {
        let t = a[0] as Tid;
        r.ready(t)?;
        r.clr.types().lay(t)?;
        let ty = r.clr.w.types[t as usize].clone();
        let n = if ty.rep == Rep::Obj { ty.size } else { r.clr.types().room(t)?.0 };
        let p = r.alloc(t, 8 + n)?;
        if ty.rep == Rep::Obj && ty.finalizer.is_some() { Rc::make_mut(&mut r.clr.finals).push(p); }
        Ok(p as u64)
    },
    RuntimeHelpers_Prepare => none(r.ready(a[0] as Tid)),
    ExceptionDispatchInfo_Again => none(r.again(a[0] as u32)),
    Environment_get_StackTrace => {
        let v = r.walk()?;
        let s: Vec<String> = v.into_iter().map(|m| format!("   at {}", r.clr.types().full(m))).collect();
        r.text(&s.join("\r\n")).map(|v| v as u64)
    },

    GCHandle_New => {
        let h = Rc::make_mut(&mut r.clr.handles);
        let x = (a[1] as u8, a[0] as u32);
        let i = h.iter().position(|h| h.0 == 255).unwrap_or(h.len());
        if i == h.len() { h.push(x); } else { h[i] = x; }
        Ok(i as u64 + 1)
    },
    GCHandle_Get => Ok(r.clr.handles.get((a[0] as u32).wrapping_sub(1) as usize).filter(|h| h.0 != 255).map_or(0, |h| h.1 as u64)),
    GCHandle_Set => {
        if let Some(h) = Rc::make_mut(&mut r.clr.handles).get_mut((a[0] as u32).wrapping_sub(1) as usize) { h.1 = a[1] as u32; }
        Ok(0)
    },
    GCHandle_Drop => {
        if let Some(h) = Rc::make_mut(&mut r.clr.handles).get_mut((a[0] as u32).wrapping_sub(1) as usize) { *h = (255, 0); }
        Ok(0)
    },
    Marshal_GetLastWin32Error => r.ld(r.k.teb + super::TEB_ERROR, 4),
    Marshal_SetLast => {
        r.st(r.k.teb + super::TEB_ERROR, a[0], 4)?;
        none(r.st(r.k.teb + r.k.pick(at::LAST_ERROR), a[0], 4))
    },
    Marshal_Inside => {
        let p = a[0] as u32;
        if p == 0 { return Ok(0); }
        let t = r.type_of(p)?;
        Ok((p + match r.clr.w.t(t).shape {
            Shape::Sz(_) => ITEMS,
            Shape::Md(_, n) => ITEMS + 8 * n,
            _ if t == r.clr.w.known.string => CHARS,
            _ => 8,
        }) as u64)
    },
    Marshal_Size => r.native_size(a[0] as Tid).map(|v| v as u64),
    Marshal_Pack => {
        let t = r.type_of(a[0] as u32)?;
        none(r.put_struct(t, a[0] as u32 + 8, a[1] as u32))
    },
    Marshal_Unpack => {
        let t = r.type_of(a[1] as u32)?;
        none(r.take_struct(t, a[0] as u32, a[1] as u32 + 8))
    },
    Marshal_Thunk => r.thunk(a[0] as u32).map(|v| v as u64),
    Marshal_FieldAt => {
        let name = r.read_text(a[1] as u32)?;
        let t = a[0] as Tid;
        let f = r.fields(t)?.0;
        let i = r.clr.w.t(t).fields.iter().filter(|f| !f.fixed()).position(|f| f.name == name);
        Ok(i.map_or(u32::MAX, |i| f[i].1) as u64)
    },
    Marshal_NativeCall => {
        let (p, t) = (a[0] as u32, a[1] as Tid);
        let v = r.clr.types().pointer(t, p)?;
        Rc::make_mut(&mut r.clr.entries).insert(v, p);
        Ok(v as u64)
    },

    String_Intern => {
        if a[0] == 0 { return Err(Halt::Raise("NoObject", vec![])); }
        let s = r.read16(a[0] as u32)?;
        if let Some(o) = r.clr.pool.get(&s) { return Ok(*o as u64); }
        Rc::make_mut(&mut r.clr.pool).insert(s, a[0] as u32);
        Ok(a[0])
    },
    String_IsInterned => {
        let s = r.read16(a[0] as u32)?;
        Ok(r.clr.pool.get(&s).map_or(0, |o| *o as u64))
    },
    // 보통은 명령 하나로 바로 하고, 리플렉션이나 대리자로 부를 때만 여기로 온다
    String_get_Length => r.ld(a[0] as u32 + LEN, 4),
    String_get_Chars => {
        if a[1] as u32 >= r.ld(a[0] as u32 + LEN, 4)? as u32 { return Err(Halt::Raise("Index", vec![])); }
        r.ld(a[0] as u32 + CHARS + 2 * a[1] as u32, 2)
    },
    String_Normal => {
        let s = r.read16(a[0] as u32)?;
        match super::normal::normalize(&s, a[1] as u32) {
            Ok(n) if n == s => Ok(a[0]),
            Ok(n) => {
                let v = r.text16(&n)?;
                r.carry(a[0] as u32 + CHARS, 2, s.len() as u32, v + CHARS, 2, n.len() as u32);
                Ok(v as u64)
            }
            Err(_) => Ok(0),
        }
    },
    Char_Category => Ok(category(a[0] as u16) as u64),
    // 문화권을 가리지 않는 바꾸기에서는 터키어의 점 없는 i가 그대로 남는다
    Char_Up => Ok(ch(a[0]).filter(|c| *c != 'ı').map_or(a[0], |c| one(a[0] as u16, c.to_uppercase()))),
    Char_Down => Ok(ch(a[0]).filter(|c| *c != 'İ').map_or(a[0], |c| one(a[0] as u16, c.to_lowercase()))),
    Char_Value => Ok(value(a[0] as u16).to_bits()),

    Number_Exact => {
        let n = a[1] as usize;
        // 딱 가운데면 0에서 먼 쪽으로 올린다(윈도우의 _ecvt). 러스트는 짝수로 붙이므로 끝까지 적어 놓고 직접 자른다
        let s = format!("{:.800e}", f(a[0]).abs());
        let (d, e) = s.split_once('e').unwrap();
        let mut e = e.parse::<i32>().unwrap() + 1;
        let mut d = d.bytes().filter(|c| *c != b'.').collect::<Vec<_>>();
        let up = d[n] >= b'5';
        d.truncate(n);
        if up {
            match d.iter().rposition(|c| *c != b'9') {
                Some(i) => {
                    d[i] += 1;
                    d[i + 1..].fill(b'0');
                }
                None => {
                    d.fill(b'0');
                    d[0] = b'1';
                    e += 1;
                }
            }
        }
        for (i, c) in d.into_iter().enumerate() {
            r.st(a[2] as u32 + 2 * i as u32, c as u64, 2)?;
        }
        Ok(e as u32 as u64)
    },
    Number_Nearest => {
        let d = r.digits(a[0] as u32, a[1] as u32)?;
        let s = format!("0.{}e{}", String::from_utf8_lossy(&d), a[2] as i32);
        let v = if a[3] as u8 != 0 { s.parse::<f32>().unwrap_or(0.0) as f64 } else { s.parse::<f64>().unwrap_or(0.0) };
        Ok(v.to_bits())
    },
    Decimal_Do => {
        let (x, y) = (r.dec(a[1] as u32)?, r.dec(a[2] as u32)?);
        let v = match a[0] as u32 {
            0 => x.add(y),
            1 => x.add(Dec { neg: !y.neg, ..y }),
            2 => x.mul(y),
            3 => x.div(y),
            _ => x.rem(y),
        };
        match v {
            Ok(v) => none(r.put_dec(a[3] as u32, v)),
            Err(Bad::Big) => Ok(1),
            Err(Bad::Zero) => Ok(2),
        }
    },
    Decimal_Order => {
        let (x, y) = (r.dec(a[0] as u32)?, r.dec(a[1] as u32)?);
        Ok(x.order(y) as i32 as u32 as u64)
    },
    Decimal_Round => {
        let v = r.dec(a[0] as u32)?.round(a[1] as u32, a[2] as u32);
        none(r.put_dec(a[0] as u32, v))
    },
    Decimal_Spell => {
        let v = r.dec(a[0] as u32)?;
        if v.m == 0 { return Ok(0); }
        let s = v.m.to_string();
        for (i, c) in s.bytes().enumerate() {
            r.st(a[1] as u32 + 2 * i as u32, c as u64, 2)?;
        }
        Ok(s.len() as u64)
    },
    Decimal_Make => {
        let d = r.digits(a[0] as u32, a[1] as u32)?;
        match Dec::parse(&d, a[2] as i32, a[3] as u8 != 0) {
            Some(v) => {
                r.put_dec(a[4] as u32, v)?;
                Ok(1)
            }
            None => Ok(0),
        }
    },
    Decimal_Real => Ok(r.dec(a[0] as u32)?.real().to_bits()),
    Math_Sqrt => Ok(f(a[0]).sqrt().to_bits()),
    Math_Floor => Ok(f(a[0]).floor().to_bits()),
    Math_Ceiling => Ok(f(a[0]).ceil().to_bits()),
    Math_Round => Ok(f(a[0]).round_ties_even().to_bits()),
    Math_Truncate => Ok(f(a[0]).trunc().to_bits()),
    Math_IEEERemainder => Ok(nearest_rest(f(a[0]), f(a[1])).to_bits()),

    Array_Zero => {
        let (_, size, at, _) = r.items(a[0] as u32)?;
        none(r.fill(at + size * a[1] as u32, 0, size * a[2] as u32))
    },
    Array_Make => {
        let (e, rank) = (a[0] as Tid, a[1] as u32);
        let mut v = vec![];
        for i in 0..rank {
            v.push((if a[3] == 0 { 0 } else { r.m.load(a[3] as u32 + 4 * i, 4)? }, r.m.load(a[2] as u32 + 4 * i, 4)?));
        }
        r.clr.types().room(e)?;
        if rank == 1 && v[0].0 == 0 {
            let t = r.clr.types().array(e);
            r.clr.types().lay(t)?;
            return r.new_array(t, v[0].1 as u32).map(|v| v as u64);
        }
        let t = r.clr.types().of(Shape::Md(e, rank))?;
        r.clr.types().lay(t)?;
        let v: Vec<u64> = v.into_iter().flat_map(|x| [x.0, x.1]).collect();
        r.new_md(t, &v).map(|v| v as u64)
    },
    Array_Get => {
        let (e, size, at, n) = r.items(a[0] as u32)?;
        if a[1] as u32 >= n { return Err(Halt::Raise("Index", vec![])); }
        r.boxed(e, at + size * a[1] as u32).map(|v| v as u64)
    },
    Array_Put => {
        let (e, size, at, n) = r.items(a[0] as u32)?;
        if a[1] as u32 >= n { return Err(Halt::Raise("Index", vec![])); }
        yes(r.fit(a[2] as u32, e, at + size * a[1] as u32)?)
    },
    Array_Size => {
        let t = r.type_of(a[0] as u32)?;
        let rank = if let Shape::Md(_, n) = r.clr.w.t(t).shape { n } else { 1 };
        match a[1] as i32 {
            -1 => Ok(rank as u64),
            d if d as u32 >= rank => Err(Halt::Raise("Index", vec![])),
            _ if !matches!(r.clr.w.t(t).shape, Shape::Md(..)) => r.ld(a[0] as u32 + LEN, 4),
            d => r.ld(a[0] as u32 + ITEMS + 8 * d as u32, 4),
        }
    },
    Array_Low => {
        let t = r.type_of(a[0] as u32)?;
        match r.clr.w.t(t).shape {
            Shape::Md(_, n) if (a[1] as u32) < n => r.ld(a[0] as u32 + ITEMS + 4 + 8 * a[1] as u32, 4),
            _ if a[1] as u32 == 0 => Ok(0),
            _ => Err(Halt::Raise("Index", vec![])),
        }
    },
    Buffer_ItemSize => {
        let (e, size, ..) = r.items(a[0] as u32)?;
        Ok(if matches!(r.clr.w.t(e).rep, Rep::Obj | Rep::Vt) { 0 } else { size as u64 })
    },

    Look_Cell => Ok(r.asm(a[0])?.m.get(a[1] as usize, a[2] as u32, a[3] as usize) as u64),
    Look_Tok => Ok(r.asm(a[0])?.m.tok(a[1] as usize, a[2] as u32, a[3] as usize) as u64),
    Look_Str => {
        let s = r.asm(a[0])?.m.str(a[1] as usize, a[2] as u32, a[3] as usize);
        r.text(&s).map(|v| v as u64)
    },
    Look_Blob => {
        let x = r.asm(a[0])?;
        r.bytes(x.m.blob(a[1] as usize, a[2] as u32, a[3] as usize))
    },
    Look_Rows => Ok(r.asm(a[0])?.m.rows(a[1] as usize) as u64),
    Look_Span => {
        let v: Vec<u32> = r.asm(a[0])?.m.span(a[1] as usize, a[2] as u32, a[3] as usize, a[4] as usize).collect();
        r.ints(&v)
    },
    Look_Where => {
        let v: Vec<u32> = r.asm(a[0])?.m.find(a[1] as usize, a[2] as usize, a[3] as u32).collect();
        r.ints(&v)
    },
    Look_TypeAt => {
        let g = r.clr.w.t(a[2] as Tid).args.clone();
        let t = r.clr.types().token(a[0] as u32, a[1] as u32, Gen { t: &g, m: &[] });
        Ok(t.unwrap_or(0) as u64)
    },
    Look_Make => {
        let (x, y) = (a[1] as u32, a[2] as u32);
        let v = r.int_list(a[3] as u32)?;
        let w = r.clr.types();
        Ok(match a[0] as u32 {
            0 => w.def(x, y, &v)?,
            1 => w.array(x),
            2 => w.of(Shape::Md(x, y))?,
            3 => w.of(Shape::Ptr(x))?,
            4 => w.of(Shape::Ref(x))?,
            k => w.of(Shape::Var(k == 6, x))?,
        } as u64)
    },
    Look_Find => {
        let s = r.read_text(a[1] as u32)?;
        let i = a[0] as u32;
        match r.clr.w.find(i, &s) {
            Some(row) => Ok(r.clr.types().def(i, row, &[])? as u64),
            None => Ok(0),
        }
    },
    Look_Casts => yes(r.clr.types().casts_to(a[0] as Tid, a[1] as Tid)),
    Look_Num => {
        let t = r.clr.w.types[a[0] as usize].clone();
        Ok(match a[1] as u32 {
            0 => t.asm,
            1 => t.row,
            2 => t.parent,
            3 => match t.shape {
                Shape::Class => 0,
                Shape::Iface => 1,
                Shape::Struct => 2,
                Shape::Enum(_) => 3,
                Shape::Sz(_) => 4,
                Shape::Md(..) => 5,
                Shape::Ptr(_) => 6,
                Shape::Ref(_) => 7,
                Shape::Var(..) => 8,
                Shape::Fn => 9,
                Shape::Lost(..) => 0,
            },
            4 => match t.shape {
                Shape::Enum(x) | Shape::Sz(x) | Shape::Md(x, _) | Shape::Ptr(x) | Shape::Ref(x) | Shape::Var(_, x) => x,
                _ => 0,
            },
            5 => match t.shape {
                Shape::Md(_, n) => n,
                Shape::Var(b, _) => b as u32,
                _ => 0,
            },
            6 => t.flags,
            _ => r.clr.w.asms[t.asm as usize].m.outer.get(&t.row).copied().unwrap_or(0),
        } as u64)
    },
    Look_Args => {
        let v = r.clr.w.t(a[0] as Tid).args.clone();
        r.ints(&v)
    },
    Look_Ifaces => {
        r.clr.types().wire(a[0] as Tid)?;
        let v = r.clr.w.t(a[0] as Tid).ifaces.clone();
        r.ints(&v)
    },
    Look_MethodAt => {
        let v = r.int_list(a[2] as u32)?;
        Ok(r.clr.types().method(a[0] as Tid, a[1] as u32, &v).unwrap_or(0) as u64)
    },
    Look_Callee => {
        let g = r.clr.w.t(a[2] as Tid).args.clone();
        Ok(match r.clr.types().callee(a[0] as u32, a[1] as u32, Gen { t: &g, m: &[] }) {
            Ok(Callee::Method(m)) => m as u64,
            _ => 0,
        })
    },
    Look_MNum => {
        let x = r.clr.w.m(a[0] as Mid);
        Ok(match a[1] as u32 {
            0 => x.ty,
            1 => x.row,
            2 => x.asm,
            3 => x.flags,
            4 => x.impl_flags,
            5 => x.ret,
            _ => x.generic,
        } as u64)
    },
    Look_MArgs => {
        let x = r.clr.w.methods[a[0] as usize].clone();
        r.ints(if a[1] as u8 != 0 { &x.inst } else { &x.params })
    },
    Look_FieldType => {
        let f = r.field_at(a[0] as Tid, a[1] as u32)?;
        Ok(f.ty as u64)
    },
    // 필드 손잡이(형과 형 안에서의 차례)와 필드 표의 줄을 서로 바꾼다
    Look_FieldRow => Ok(r.clr.w.t((a[0] >> 12) as Tid).fields.get(a[0] as usize & 0xfff).map_or(0, |f| f.row) as u64),
    Look_FieldId => Ok(r.clr.w.t(a[0] as Tid).fields.iter().position(|f| f.row == a[1] as u32).map_or(0, |i| (a[0] & 0xffff_ffff) << 12 | i as u64)),
    Look_Get => {
        let f = r.field_at(a[0] as Tid, a[1] as u32)?;
        let p = r.field_place(a[0] as Tid, &f, a[2] as u32)?;
        r.boxed(f.ty, p).map(|v| v as u64)
    },
    Look_Set => {
        let f = r.field_at(a[0] as Tid, a[1] as u32)?;
        let p = r.field_place(a[0] as Tid, &f, a[2] as u32)?;
        r.fit(a[3] as u32, f.ty, p)?;
        Ok(0)
    },
    Look_Invoke => none(r.reflect(a[0] as Mid, a[1] as u32, a[2] as u32)),
    Look_Loaded => Ok(r.clr.w.asms.len() as u64),
    Look_AsmPath => {
        let s = r.asm(a[0])?.path.clone();
        r.text(&s).map(|v| v as u64)
    },
    Look_Entry => Ok(r.entry_point(a[0])?.unwrap_or(0) as u64),
    Look_Caller => Ok(r.walk()?.get(a[0] as usize).copied().unwrap_or(0) as u64),
    Look_Load => {
        let path = r.read_text(a[1] as u32)?;
        if let Some(i) = r.clr.w.asms.iter().position(|x| !path.is_empty() && x.path.eq_ignore_ascii_case(&path)) { return Ok(i as u64); }
        let n = r.ld(a[0] as u32 + LEN, 4)? as u32;
        let b = Rc::new(r.m.read_bytes(a[0] as u32 + ITEMS, n)?);
        match attach(r.m, r.k, b, &path, None) {
            Ok(x) => {
                let w = r.clr.types();
                w.asms.push(Rc::new(x));
                let i = w.asms.len() - 1;
                super::beside(r.m, r.k, w, i);
                Ok(i as u64)
            }
            Err(_) => Ok(u32::MAX as u64),
        }
    },
    Look_Resource => {
        let x = r.asm(a[0])?;
        let p = x.m.at(x.m.resources).unwrap_or(0) + a[1] as usize;
        let n = x.m.b.get(p..p + 4).map_or(0, |b| u32::from_le_bytes(b.try_into().unwrap())) as usize;
        r.bytes(x.m.b.get(p + 4..p + 4 + n).unwrap_or(&[]))
    },
}

/// 가장 가까운 배수에서 얼마나 떨어졌나
fn nearest_rest(x: f64, y: f64) -> f64 {
    if x.is_nan() || y.is_nan() || x.is_infinite() || y == 0.0 {
        return f64::NAN;
    }
    if y.is_infinite() {
        return x;
    }
    let r = x % y;
    if r == 0.0 {
        return if x.is_sign_negative() { -0.0 } else { 0.0 };
    }
    let far = r - y.abs() * x.signum();
    match far.abs().total_cmp(&r.abs()) {
        std::cmp::Ordering::Less => far,
        std::cmp::Ordering::Equal if (x / y).round_ties_even() % 2.0 == 0.0 => if ((x - r) / y).trunc() % 2.0 == 0.0 { r } else { far },
        std::cmp::Ordering::Equal => far,
        _ => r,
    }
}

impl<T: Trace> Run<'_, T> {
    pub fn icall(&mut self, o: &Op) -> Go<()> {
        // 물건을 만들 수 있으므로 정리할 때가 됐으면 먼저 한다. 지금은 모든 값이 틀 안에 있다
        self.sweep_if_due()?;
        let mut v = [0u64; 8];
        let c = &self.body.calls[o.c as usize];
        let (n, ret) = (c.args.len(), c.ret);
        for (i, v) in v.iter_mut().enumerate().take(n) {
            let x = self.body.calls[o.c as usize].args[i];
            *v = match x.from {
                Src::Imm(v) => v,
                Src::Addr(x) => (self.fp + x) as u64,
                Src::Slot(s) => self.ld(self.fp + s, if x.size > 4 { 8 } else { 4 })?,
            };
        }
        let (id, m) = ((o.v >> 32) as u32, o.v as Mid);
        if id == u32::MAX {
            let s = self.clr.types().full(m);
            return Err(s.into());
        }
        let r = self.dispatch(id, m, &v[..n], o)?;
        match ret {
            0 => Ok(()),
            8 => self.st(self.fp + o.a, r, 8),
            _ => self.st(self.fp + o.a, r as u32 as u64, 4),
        }
    }

    // ---- 잠금 ----

    fn lock(&mut self, o: u32) -> &mut Lock {
        Rc::make_mut(&mut self.clr.locks).entry(o).or_default()
    }
    /// 아무도 쥐지도 기다리지도 않으면 지운다.
    fn tidy(&mut self, o: u32) {
        if self.clr.locks.get(&o).is_some_and(|l| l.owner == 0 && l.queue.is_empty() && l.rest.is_empty()) {
            Rc::make_mut(&mut self.clr.locks).remove(&o);
        }
    }
    fn take(&mut self, o: u32) -> Go<u64> {
        if o == 0 {
            return Err(Halt::Raise("NoObject", vec![]));
        }
        let me = self.k.tid();
        let l = self.lock(o);
        if l.owner != 0 && l.owner != me {
            return Ok(0);
        }
        l.owner = me;
        l.depth += 1;
        Ok(1)
    }
    fn release(&mut self, o: u32) -> Go<u64> {
        if o == 0 {
            return Err(Halt::Raise("NoObject", vec![]));
        }
        let me = self.k.tid();
        if self.clr.locks.get(&o).is_none_or(|l| l.owner != me) {
            return Ok(if self.clr.w.ptr == 8 { u64::MAX } else { u32::MAX as u64 });
        }
        let l = self.lock(o);
        l.depth -= 1;
        if l.depth > 0 {
            return Ok(0);
        }
        l.owner = 0;
        let next = l.queue.first().copied().unwrap_or(0);
        self.tidy(o);
        Ok(next as u64)
    }
    fn swap(&mut self, p: u64, v: u64, n: u32) -> Go<u64> {
        let old = self.ld(p as u32, n)?;
        self.st(p as u32, v, n)?;
        Ok(old)
    }

    // ---- 배열과 값 ----

    /// 배열의 (원소의 형, 원소의 크기, 첫 원소의 자리, 개수)
    fn items(&mut self, a: u32) -> Go<(Tid, u32, u32, u32)> {
        let t = self.type_of(a)?;
        let (e, at) = match self.clr.w.t(t).shape {
            Shape::Sz(e) => (e, a + ITEMS),
            Shape::Md(e, n) => (e, a + ITEMS + 8 * n),
            _ => return Err("배열이 아님".to_string().into()),
        };
        let rep = self.clr.w.t(e).rep;
        let size = if rep == Rep::Vt { self.clr.types().room(e)?.0 } else { self.clr.w.rep_size(rep) };
        Ok((e, size, at, self.m.load(a + LEN, 4)? as u32))
    }
    fn array_move(&mut self, a: u32, i: u32, b: u32, j: u32, n: u32) -> Go<u64> {
        let ((x, sx, p, _), (y, sy, q, _)) = (self.items(a)?, self.items(b)?);
        let (p, q) = (p + sx * i, q + sy * j);
        let (rx, ry) = (self.clr.w.t(x).rep, self.clr.w.t(y).rep);
        let same = if x == y || rx == Rep::Obj && ry == Rep::Obj {
            x == y || self.is(x, y)
        } else if [rx, ry].iter().all(|r| !matches!(r, Rep::Vt | Rep::Obj)) {
            // int[]와 uint[]처럼 서로 통하는 배열
            let (x, y) = (self.array_of(x), self.array_of(y));
            self.is(x, y)
        } else {
            false
        };
        if same {
            self.copy(q, p, sx * n)?;
            return Ok(0);
        }
        if n == 0 {
            return Ok(0);
        }
        let related = match (rx, ry) {
            (Rep::Obj, Rep::Obj) => self.is(y, x) || matches!(self.clr.w.t(x).shape, Shape::Iface) || matches!(self.clr.w.t(y).shape, Shape::Iface),
            (_, Rep::Obj) => self.is(x, y),
            (Rep::Obj, _) => self.is(y, x),
            _ => widens(rx, ry),
        };
        if !related {
            return Ok(2);
        }
        for k in 0..n {
            let v = self.boxed(x, p + sx * k)?;
            if v == 0 && ry != Rep::Obj || !self.fit(v, y, q + sy * k)? {
                return Ok(1);
            }
        }
        Ok(0)
    }
    fn array_of(&mut self, e: Tid) -> Tid {
        self.clr.types().array(e)
    }
    /// 물건 v를 형 t의 칸(p)에 담는다. 비었으면 0으로 채운다. 맞지 않는 형이면 거짓
    pub fn fit(&mut self, v: u32, t: Tid, p: u32) -> Go<bool> {
        let ty = self.clr.w.types[t as usize].clone();
        let n = self.clr.types().room(t)?.0;
        if ty.rep == Rep::Obj {
            if v != 0 {
                let have = self.type_of(v)?;
                if !self.is(have, t) {
                    return Ok(false);
                }
            }
            self.st(p, v as u64, 4)?;
            return Ok(true);
        }
        if v == 0 {
            self.fill(p, 0, n)?;
            return Ok(true);
        }
        if self.clr.w.nullable(t) {
            self.fill(p, 0, n)?;
            let ok = self.fit(v, ty.args[0], p + ty.fields[1].off)?;
            self.st(p, ok as u64, 1)?;
            return Ok(ok);
        }
        let have = self.type_of(v)?;
        if have == t {
            self.copy(p, v + 8, n)?;
            return Ok(true);
        }
        let from = self.clr.w.t(have).rep;
        if ty.rep == Rep::Vt || !(from == ty.rep || widens(from, ty.rep)) {
            return Ok(false);
        }
        let k = self.clr.w.rep_size(from);
        let x = self.ld(v + 8, k)?;
        let x = if from == Rep::I1 { x as i8 as i32 as u32 as u64 } else if from == Rep::I2 { x as i16 as i32 as u32 as u64 } else { x };
        self.st(p, convert(from, ty.rep, x), n)?;
        Ok(true)
    }
    fn twin(&mut self, o: u32) -> Go<u64> {
        let t = self.type_of(o)?;
        let ty = self.clr.w.types[t as usize].clone();
        let n = match ty.shape {
            Shape::Sz(_) | Shape::Md(..) => {
                let (_, size, at, n) = self.items(o)?;
                at - o + size * n
            }
            _ if t == self.clr.w.known.string => CHARS + 2 * self.m.load(o + LEN, 4)? as u32 + 2,
            _ if ty.rep == Rep::Obj => 8 + ty.size,
            _ => 8 + self.clr.types().room(t)?.0,
        };
        let v = self.alloc(t, n)?;
        self.copy(v + 8, o + 8, n - 8)?;
        if ty.finalizer.is_some() {
            Rc::make_mut(&mut self.clr.finals).push(v);
        }
        Ok(v as u64)
    }
    /// 물건들(4바이트 값)을 담은 배열
    pub fn list(&mut self, e: Tid, v: &[u32]) -> Go<u64> {
        let t = self.array_of(e);
        self.clr.types().lay(t)?;
        let a = self.new_array(t, v.len() as u32)?;
        for (i, x) in v.iter().enumerate() {
            self.st(a + ITEMS + 4 * i as u32, *x as u64, 4)?;
        }
        Ok(a as u64)
    }
    fn ints(&mut self, v: &[u32]) -> Go<u64> {
        self.list(self.clr.w.known.i4, v)
    }
    fn bytes(&mut self, b: &[u8]) -> Go<u64> {
        let t = self.array_of(self.clr.w.known.u1);
        self.clr.types().lay(t)?;
        let a = self.new_array(t, b.len() as u32)?;
        self.m.write_bytes(a + ITEMS, b)?;
        if T::ON {
            for i in (0..b.len() as u32).step_by(128) {
                self.t.mem(true, a + ITEMS + i, (b.len() as u32 - i).min(128));
            }
        }
        Ok(a as u64)
    }
    fn int_list(&mut self, a: u32) -> Go<Vec<u32>> {
        if a == 0 {
            return Ok(vec![]);
        }
        let n = self.m.load(a + LEN, 4)? as u32;
        (0..n).map(|i| Ok(self.m.load(a + ITEMS + 4 * i, 4)? as u32)).collect()
    }
    fn digits(&mut self, p: u32, n: u32) -> Go<Vec<u8>> {
        (0..n).map(|i| Ok(self.ld(p + 2 * i, 2)? as u8)).collect()
    }
    fn dec(&mut self, p: u32) -> Go<Dec> {
        let (a, b) = (self.ld(p, 8)?, self.ld(p + 8, 8)?);
        Ok(Dec::from_bits(a as u32, (a >> 32) as u32, b as u32, (b >> 32) as u32))
    }
    fn put_dec(&mut self, p: u32, v: Dec) -> Go<()> {
        let [a, b, c, d] = v.bits().map(|x| x as u64);
        self.st(p, a | b << 32, 8)?;
        self.st(p + 8, c | d << 32, 8)
    }
    /// 열거형의 이름들. 값들은 out으로 돌려준다.
    fn enum_names(&mut self, t: Tid, out: u32) -> Go<u64> {
        let ty = self.clr.w.types[t as usize].clone();
        let x = self.asm(ty.asm as u64)?;
        let (mut names, mut values) = (vec![], vec![]);
        for f in x.m.span(TYPEDEF, ty.row, 4, FIELD) {
            if x.m.get(FIELD, f, 0) & 0x50 != 0x50 {
                continue;
            }
            let Some(c) = x.m.first(CONSTANT, 1, Meta::code(1, FIELD, f)) else { continue };
            let b = x.m.blob(CONSTANT, c, 2);
            let v = b.iter().rev().fold(0u64, |v, x| v << 8 | *x as u64);
            // 부호 있는 바탕이면 64비트로 늘린다
            let k = 64 - 8 * b.len() as u32;
            let v = if matches!(ty.rep, Rep::I1 | Rep::I2 | Rep::I4) { ((v << k) as i64 >> k) as u64 } else { v };
            names.push(self.text(&x.m.str(FIELD, f, 1))?);
            values.push(v);
        }
        let u8 = self.clr.w.known.u8;
        let t = self.array_of(u8);
        self.clr.types().lay(t)?;
        let a = self.new_array(t, values.len() as u32)?;
        for (i, v) in values.iter().enumerate() {
            self.st(a + ITEMS + 8 * i as u32, *v, 8)?;
        }
        self.st(out, a as u64, 4)?;
        self.list(self.clr.w.known.string, &names)
    }

    // ---- 형 정보 ----

    fn asm(&self, i: u64) -> Go<Rc<Asm>> {
        self.clr.w.asms.get(i as u32 as usize).cloned().ok_or_else(|| "없는 어셈블리".to_string().into())
    }
    fn entry_point(&mut self, asm: u64) -> Go<Option<Mid>> {
        let x = self.asm(asm)?;
        if x.m.entry >> 24 != METHOD as u32 {
            return Ok(None);
        }
        let row = x.m.entry & 0xff_ffff;
        let w = self.clr.types();
        let t = w.def(asm as u32 as _, x.m.owner(5, row), &[])?;
        Ok(Some(w.method(t, row, &[])?))
    }
    /// 형을 쓸 수 있게 한다: 모양을 정하고 정적 생성자를 부른다.
    fn ready(&mut self, t: Tid) -> Go<()> {
        let w = self.clr.types();
        w.lay(t)?;
        w.wire(t)?;
        self.init(t)
    }
    fn field_at(&mut self, t: Tid, row: u32) -> Go<Field> {
        // 제네릭의 원형은 자리를 정할 수 없지만 필드의 형은 물을 수 있다
        self.clr.types().lay(t)?;
        self.clr.w.t(t).fields.iter().find(|f| f.row == row).cloned().ok_or_else(|| "없는 필드".to_string().into())
    }
    fn field_place(&mut self, t: Tid, f: &Field, o: u32) -> Go<u32> {
        if !f.fixed() {
            self.type_of(o)?;
            return Ok(o + 8 + f.off);
        }
        self.ready(t)?;
        match f.local {
            None => Ok(f.off),
            Some(i) => {
                let n = self.clr.types().room(f.ty)?.0;
                self.local_place(i, f.ty, n)
            }
        }
    }
    /// 메서드를 형 정보로 부른다. 인자는 object[]에 있고, ref 인자는 그 배열에 되돌려 놓는다.
    fn reflect(&mut self, m: Mid, o: u32, args: u32) -> Go<()> {
        let mut m = m;
        let mut v = vec![];
        self.ready(self.clr.w.m(m).ty)?;
        if !self.clr.w.m(m).fixed() {
            let t = self.type_of(o)?;
            m = self.clr.types().target(t, m)?;
            let inside = self.clr.w.t(self.clr.w.m(m).ty).rep != Rep::Obj;
            v.push(if inside { o + 8 } else { o } as u64);
        }
        let me = self.clr.w.methods[m as usize].clone();
        for (i, t) in me.params.iter().enumerate() {
            let slot = args + ITEMS + 4 * i as u32;
            let x = self.m.load(slot, 4)? as u32;
            let (by, t) = if let Shape::Ref(e) = self.clr.w.t(*t).shape { (true, e) } else { (false, *t) };
            let ty = self.clr.w.types[t as usize].clone();
            if ty.rep == Rep::Obj {
                v.push(if by { slot as u64 } else { x as u64 });
                continue;
            }
            // 값은 새 상자에 옮겨 담고 그 속을 가리킨다
            let n = self.clr.types().room(t)?.0;
            let b = self.alloc(t, 8 + n)?;
            self.fit(x, t, b + 8)?;
            if by {
                self.st(slot, b as u64, 4)?;
            }
            v.push(if by || ty.rep == Rep::Vt { (b + 8) as u64 } else {
                let y = self.ld(b + 8, n)?;
                match ty.rep {
                    Rep::I1 => y as i8 as i32 as u32 as u64,
                    Rep::I2 => y as i16 as i32 as u32 as u64,
                    _ => y,
                }
            });
        }
        self.push(m, &v, BOXED)
    }
}
/// 값이 줄지 않고 옮겨 담기는가(배열에 담을 때 허락되는 변환)
fn widens(a: Rep, b: Rep) -> bool {
    use Rep::*;
    match a {
        U1 => matches!(b, U2 | I2 | U4 | I4 | U8 | I8 | R4 | R8),
        I1 => matches!(b, I2 | I4 | I8 | R4 | R8),
        U2 => matches!(b, U4 | I4 | U8 | I8 | R4 | R8),
        I2 => matches!(b, I4 | I8 | R4 | R8),
        U4 => matches!(b, U8 | I8 | R4 | R8),
        I4 => matches!(b, I8 | R4 | R8),
        U8 | I8 => matches!(b, R4 | R8),
        R4 => b == R8,
        _ => false,
    }
}

#[cfg(test)]
mod tests {
    /// bcl.dll이 러스트에 맡긴 메서드는 모두 여기에 있어야 하고, 여기 있는 것은 모두 쓰여야 한다.
    #[test]
    fn every_icall_is_there() {
        let m = crate::il::meta::Meta::parse(std::rc::Rc::new(include_bytes!("../../assets/bcl.dll").to_vec())).unwrap();
        let (mut used, mut lost) = (std::collections::HashSet::new(), vec![]);
        for row in 1..=m.rows(6) {
            if m.get(6, row, 1) & 0x1000 == 0 {
                continue;
            }
            let (t, n) = (m.full_name(m.owner(5, row)), m.str(6, row, 3));
            match super::find(&t, &n) {
                Some(i) => drop(used.insert(i)),
                None => lost.push(format!("{t}.{n}")),
            }
        }
        let idle: Vec<_> = (0..super::NAMES.len() as u32).filter(|i| !used.contains(i)).map(|i| super::NAMES[i as usize]).collect();
        assert!(lost.is_empty() && idle.is_empty(), "없음 {lost:?}\n안 쓰임 {idle:?}");
    }
}

/// 몽고메리 곱: a × b ÷ 2^(32n) mod m
fn mont(a: &[u32], b: &[u32], m: &[u32], inv: u32) -> Vec<u32> {
    let n = m.len();
    let mut t = vec![0u32; n + 2];
    for i in 0..n {
        let (mut c, x) = (0u64, a[i] as u64);
        for j in 0..n { c += x * b[j] as u64 + t[j] as u64; t[j] = c as u32; c >>= 32; }
        c += t[n] as u64; t[n] = c as u32; t[n + 1] = (c >> 32) as u32;
        let q = t[0].wrapping_mul(inv) as u64;
        c = (q * m[0] as u64 + t[0] as u64) >> 32;
        for j in 1..n { c += q * m[j] as u64 + t[j] as u64; t[j - 1] = c as u32; c >>= 32; }
        c += t[n] as u64; t[n - 1] = c as u32; t[n] = t[n + 1] + (c >> 32) as u32;
    }
    less(&mut t, m);
    t.truncate(n);
    t
}

/// t가 m보다 작지 않으면 한 번 뺀다. t는 m보다 길다
fn less(t: &mut [u32], m: &[u32]) {
    let n = m.len();
    if t[n] == 0 && t[..n].iter().rev().lt(m.iter().rev()) { return; }
    let mut c = 0i64;
    for i in 0..n { c += t[i] as i64 - m[i] as i64; t[i] = c as u32; c >>= 32; }
    t[n] = (t[n] as i64 + c) as u32;
}

/// b^e mod m. m은 홀수이고 b는 m보다 작다
fn power(b: &[u32], e: &[u32], m: &[u32]) -> Vec<u32> {
    let n = m.len();
    let mut inv = 1u32;
    for _ in 0..5 { inv = inv.wrapping_mul(2u32.wrapping_sub(m[0].wrapping_mul(inv))); }
    let inv = inv.wrapping_neg();
    // 1을 64n번 두 배로 늘려 2^(64n) mod m을 얻는다
    let mut s = vec![0u32; n + 1];
    s[0] = 1;
    less(&mut s, m);
    for _ in 0..64 * n {
        let mut c = 0;
        for w in s.iter_mut() { let v = *w; *w = v << 1 | c; c = v >> 31; }
        less(&mut s, m);
    }
    s.truncate(n);
    let mut one = vec![0u32; n];
    one[0] = 1;
    let (b, mut r) = (mont(b, &s, m, inv), mont(&one, &s, m, inv));
    for i in (0..e.len() * 32).rev() {
        r = mont(&r, &r, m, inv);
        if e[i / 32] >> (i % 32) & 1 != 0 { r = mont(&r, &b, m, inv); }
    }
    mont(&r, &one, m, inv)
}
