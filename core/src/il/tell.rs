//! 범인 찾기(slice.rs)가 .NET 코드의 자리를 사람의 말로 옮길 때 쓰는 것: 부르고 있는 메서드들, C# 이름, IL 명령의 글자.
use super::compile::next;
use super::meta::*;
use super::types::*;
use super::TEB_LINK;
use crate::cpu::{Cpu, EBP, ESI};
use crate::mem::Mem;
use crate::win::Kernel;

/// 부르고 있는 메서드 하나와 지금 명령의 주소
pub struct Spot {
    pub m: Mid,
    pub at: u32,
}

/// 안쪽부터 바깥쪽으로. 네이티브에 나가 있을 때는 마지막으로 나간 틀에서 시작한다.
pub fn frames(c: &Cpu, mem: &Mem, k: &Kernel) -> Vec<Spot> {
    let mut v = vec![];
    let Some(clr) = &k.clr else { return v };
    let (mut f, mut pc) = if c.il == 1 { (c.r[EBP] as u32, c.r[ESI] as usize) } else { (mem.load(k.teb + TEB_LINK, 4).unwrap_or(0) as u32, 0) };
    while f != 0 && v.len() < 4096 {
        let (Ok(a), Ok(b)) = (mem.load(f, 8), mem.load(f + 8, 8)) else { break };
        let m = b as Mid;
        // 0번은 네이티브와 관리 코드 사이의 다리다
        if let (true, Some(me)) = (m != 0, clr.w.methods.get(m as usize)) {
            let at = me.body.as_ref().filter(|b| b.code != 0).map_or(0, |b| b.code + b.ops.get(pc).map_or(0, |o| o.il));
            v.push(Spot { m, at });
        }
        (f, pc) = (a as u32, (a >> 32) as usize);
    }
    v
}
/// 우리 클래스 라이브러리가 아닌, 프로그램에 든 메서드인가
pub fn own(w: &Types, m: Mid) -> bool {
    w.m(m).asm != 0
}
/// 그 주소의 명령을 가진 메서드
pub fn method_at(w: &Types, at: u32) -> Option<Mid> {
    w.methods.iter().position(|m| m.body.as_ref().is_some_and(|b| at.wrapping_sub(b.code) < b.len)).map(|m| m as Mid)
}
/// 윈도우 함수를 부르는 메서드라면 그 함수의 이름
pub fn api(w: &Types, m: Mid) -> Option<String> {
    let me = w.m(m);
    let a = &w.asms[me.asm as usize].m;
    (me.flags & 0x2000 != 0).then(|| a.first(IMPLMAP, 1, Meta::code(8, METHOD, me.row)).map(|r| a.str(IMPLMAP, r, 2)).filter(|s| !s.is_empty()).unwrap_or(me.name.to_string()))
}

/// 소스에 적혀 있던 모양에 가깝게 부른다. 컴파일러가 지어낸 이름(<Lock>b__0 따위)은 그것을 낳은 함수로 되돌린다.
pub fn name(w: &Types, m: Mid) -> String {
    let me = w.m(m);
    let a = &w.asms[me.asm as usize].m;
    let mut row = w.t(me.ty).row;
    let mut types = vec![];
    let mut host = String::new(); // <여기>에 적힌 진짜 함수
    loop {
        let n = a.str(TYPEDEF, row, 1);
        match n.strip_prefix('<').and_then(|s| s.split_once('>')) {
            Some((h, _)) => host = if h.is_empty() { host } else { h.into() },
            None => types.insert(0, n.split('`').next().unwrap_or(&n).to_string()),
        }
        match a.outer.get(&row) {
            Some(o) => row = *o,
            None => break,
        }
    }
    let class = types.join(".");
    let (mut what, mut inner) = (me.name.to_string(), String::new());
    if let Some((h, rest)) = me.name.strip_prefix('<').and_then(|s| s.split_once('>')) {
        // g__이름|0_1은 함수 속의 함수, b__와 m__은 이름 없는 함수
        inner = match rest.strip_prefix("g__") {
            Some(s) => format!(" 안의 {}", s.split('|').next().unwrap_or(s)),
            None => " 안의 이름 없는 함수".into(),
        };
        what = if h.is_empty() { host } else { h.into() };
    } else if &*me.name == "MoveNext" && !host.is_empty() {
        what = host; // async와 yield는 상태 기계로 바뀐다
    }
    let s = match what.as_str() {
        ".ctor" => format!("{class} 생성자"),
        ".cctor" => format!("{class}의 첫 준비"),
        "" | "<Module>" => class,
        n => match n.strip_prefix("get_").or(n.strip_prefix("set_")) {
            Some(p) if me.flags & 0x800 != 0 => format!("{class}.{p} 속성"),
            _ if class == "<Module>" || class.is_empty() => n.to_string(),
            _ => format!("{class}.{n}"),
        },
    };
    // 이름을 일부러 망가뜨린 프로그램은 찍을 수 없는 글자를 쓰기도 한다
    (s + &inner).chars().map(|c| if c.is_control() || matches!(c, '\u{200b}'..='\u{200f}' | '\u{202a}'..='\u{202e}' | '\u{2066}'..='\u{2069}' | '\u{e000}'..='\u{f8ff}') { '□' } else { c }).collect()
}

const ONE: &str = "nop break ldarg.0 ldarg.1 ldarg.2 ldarg.3 ldloc.0 ldloc.1 ldloc.2 ldloc.3 stloc.0 stloc.1 stloc.2 stloc.3 ldarg.s ldarga.s starg.s ldloc.s ldloca.s stloc.s ldnull ldc.i4.m1 ldc.i4.0 ldc.i4.1 ldc.i4.2 ldc.i4.3 ldc.i4.4 ldc.i4.5 ldc.i4.6 ldc.i4.7 ldc.i4.8 ldc.i4.s ldc.i4 ldc.i8 ldc.r4 ldc.r8 ? dup pop jmp call calli ret br.s brfalse.s brtrue.s beq.s bge.s bgt.s ble.s blt.s bne.un.s bge.un.s bgt.un.s ble.un.s blt.un.s br brfalse brtrue beq bge bgt ble blt bne.un bge.un bgt.un ble.un blt.un switch ldind.i1 ldind.u1 ldind.i2 ldind.u2 ldind.i4 ldind.u4 ldind.i8 ldind.i ldind.r4 ldind.r8 ldind.ref stind.ref stind.i1 stind.i2 stind.i4 stind.i8 stind.r4 stind.r8 add sub mul div div.un rem rem.un and or xor shl shr shr.un neg not conv.i1 conv.i2 conv.i4 conv.i8 conv.r4 conv.r8 conv.u4 conv.u8 callvirt cpobj ldobj ldstr newobj castclass isinst conv.r.un ? ? unbox throw ldfld ldflda stfld ldsfld ldsflda stsfld stobj conv.ovf.i1.un conv.ovf.i2.un conv.ovf.i4.un conv.ovf.i8.un conv.ovf.u1.un conv.ovf.u2.un conv.ovf.u4.un conv.ovf.u8.un conv.ovf.i.un conv.ovf.u.un box newarr ldlen ldelema ldelem.i1 ldelem.u1 ldelem.i2 ldelem.u2 ldelem.i4 ldelem.u4 ldelem.i8 ldelem.i ldelem.r4 ldelem.r8 ldelem.ref stelem.i stelem.i1 stelem.i2 stelem.i4 stelem.i8 stelem.r4 stelem.r8 stelem.ref ldelem stelem unbox.any ? ? ? ? ? ? ? ? ? ? ? ? ? conv.ovf.i1 conv.ovf.u1 conv.ovf.i2 conv.ovf.u2 conv.ovf.i4 conv.ovf.u4 conv.ovf.i8 conv.ovf.u8 ? ? ? ? ? ? ? refanyval ckfinite ? ? mkrefany ? ? ? ? ? ? ? ? ? ldtoken conv.u2 conv.u1 conv.i conv.ovf.i conv.ovf.u add.ovf add.ovf.un mul.ovf mul.ovf.un sub.ovf sub.ovf.un endfinally leave leave.s stind.i conv.u";
const TWO: &str = "arglist ceq cgt cgt.un clt clt.un ldftn ldvirtftn ? ldarg ldarga starg ldloc ldloca stloc localloc ? endfilter unaligned. volatile. tail. initobj constrained. cpblk initblk no. rethrow ? sizeof refanytype readonly.";

/// 메서드의 명령을 (주소, 글자)로 늘어놓는다.
pub fn listing(w: &Types, m: Mid) -> Vec<(u32, String)> {
    let me = w.m(m);
    let a = &w.asms[me.asm as usize].m;
    let (Some(b), Some(code)) = (&me.body, a.body(me.row)) else { return vec![] };
    let il = &a.b[code.il];
    let (one, two): (Vec<&str>, Vec<&str>) = (ONE.split(' ').collect(), TWO.split(' ').collect());
    let mut v = vec![];
    let mut p = 0;
    while p < il.len() && v.len() < 20000 {
        let (o, x, q) = next(il, p);
        let n = if o >= 0xfe00 { two.get(o as usize & 255) } else { one.get(o as usize) }.copied().unwrap_or("?");
        let more = match o {
            0x45 => String::new(),
            0x0e..=0x13 | 0xfe09..=0xfe0e => format!(" {x}"),
            0x1f => format!(" {}", x as i8),
            0x20 => format!(" {}", x as i32),
            0x21 => format!(" {}", x as i64),
            0x22 => format!(" {}", f32::from_bits(x as u32)),
            0x23 => format!(" {}", f64::from_bits(x)),
            0x2b..=0x37 | 0xde => format!(" {:08x}", b.code.wrapping_add(q as u32).wrapping_add(x as i8 as u32)),
            0x38..=0x44 | 0xdd => format!(" {:08x}", b.code.wrapping_add(q as u32).wrapping_add(x as u32)),
            0x72 => {
                let s = String::from_utf16_lossy(&a.text(x as u32 & 0xff_ffff));
                let t: String = s.chars().take(40).map(|c| if c.is_control() { ' ' } else { c }).collect();
                format!(" \"{t}\"")
            }
            _ if q - p > 4 => token(a, x as u32).map_or(String::new(), |s| format!(" {s}")),
            _ => String::new(),
        };
        v.push((b.code + p as u32, format!("{n}{more}")));
        p = q;
    }
    v
}
/// 명령이 가리키는 형, 필드, 메서드의 이름
fn token(a: &Meta, t: u32) -> Option<String> {
    let (table, row) = ((t >> 24) as usize, t & 0xff_ffff);
    if row == 0 || table >= 0x2d || row > a.rows(table) {
        return None;
    }
    let of = |r: u32, n: String| {
        let t = a.str(TYPEDEF, r, 1);
        if t.is_empty() { n } else { format!("{t}.{n}") }
    };
    Some(match table {
        TYPEDEF | TYPEREF => a.str(table, row, 1),
        METHOD => of(a.owner(5, row), a.str(METHOD, row, 3)),
        FIELD => of(a.owner(4, row), a.str(FIELD, row, 1)),
        MEMBERREF => {
            let p = a.tok(MEMBERREF, row, 0);
            let n = a.str(MEMBERREF, row, 1);
            match (p >> 24) as usize {
                TYPEDEF | TYPEREF => format!("{}.{n}", a.str((p >> 24) as usize, p & 0xff_ffff, 1)),
                _ => n,
            }
        }
        METHODSPEC => return token(a, a.tok(METHODSPEC, row, 0)),
        _ => return None,
    })
}
