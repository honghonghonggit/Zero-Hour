//! 해독한 명령을 사람이 읽는 글자로 바꾼다.
use super::decode::{Arg, Insn, Op, NOREG};

const R32: [&str; 8] = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"];
const R16: [&str; 8] = ["ax", "cx", "dx", "bx", "sp", "bp", "si", "di"];
const R8: [&str; 8] = ["al", "cl", "dl", "bl", "ah", "ch", "dh", "bh"];
const CC: [&str; 16] = ["o", "no", "b", "ae", "e", "ne", "be", "a", "s", "ns", "p", "np", "l", "ge", "le", "g"];

fn reg(r: u8, size: u8) -> &'static str {
    match size {
        1 => R8[r as usize & 7],
        2 => R16[r as usize & 7],
        _ => R32[r as usize & 7],
    }
}
fn hex(v: u32) -> String {
    if v < 10 {
        v.to_string()
    } else {
        format!("0x{v:x}")
    }
}
fn mem(i: &Insn) -> String {
    let mut s = String::from(if i.fs { "fs:[" } else { "[" });
    let mut plus = "";
    if i.base != NOREG {
        s += R32[i.base as usize & 7];
        plus = "+";
    }
    if i.index != NOREG {
        s += plus;
        s += R32[i.index as usize & 7];
        if i.scale > 0 {
            s += &format!("*{}", 1 << i.scale);
        }
        plus = "+";
    }
    if i.disp != 0 || plus.is_empty() {
        if !plus.is_empty() && i.disp as i32 > -0x10000 && (i.disp as i32) < 0 {
            s += &format!("-{}", hex(i.disp.wrapping_neg()));
        } else {
            s += plus;
            s += &hex(i.disp);
        }
    }
    s + "]"
}
fn arg(i: &Insn, a: Arg, r: u8, size: u8) -> String {
    match a {
        Arg::None => String::new(),
        Arg::Reg => reg(r, size).into(),
        Arg::Imm => hex(i.imm),
        Arg::Mem => format!("{} {}", ["", "byte", "word", "", "dword"][size as usize & 7], mem(i)),
    }
}

pub fn text(i: &Insn) -> String {
    let name = format!("{:?}", i.op).to_lowercase();
    let (a, b) = (arg(i, i.a, i.ra, i.size), arg(i, i.b, i.rb, i.size));
    match i.op {
        Op::Jcc => format!("j{} {}", CC[i.ext as usize], hex(i.imm)),
        Op::Jmp | Op::Call | Op::Loop | Op::Loope | Op::Loopne | Op::Jecxz => format!("{name} {}", hex(i.imm)),
        Op::JmpInd => format!("jmp {a}"),
        Op::CallInd => format!("call {a}"),
        Op::Ret if i.imm != 0 => format!("ret {}", hex(i.imm)),
        Op::Setcc => format!("set{} {a}", CC[i.ext as usize]),
        Op::Cmov => format!("cmov{} {a}, {b}", CC[i.ext as usize]),
        Op::Movzx | Op::Movsx => format!("{name} {a}, {}", arg(i, i.b, i.rb, i.ssize)),
        Op::Lea => format!("lea {a}, {}", mem(i)),
        Op::Imul2 if i.ext == 1 => {
            let b = if i.b == Arg::Reg { reg(i.rb, i.size).into() } else { arg(i, Arg::Mem, 0, i.size) };
            format!("imul {a}, {b}, {}", hex(i.imm))
        }
        Op::Imul2 => format!("imul {a}, {b}"),
        Op::Shld | Op::Shrd => format!("{name} {a}, {b}, {}", if i.ext == 256 { "cl".into() } else { hex(i.ext) }),
        Op::Movs | Op::Cmps | Op::Stos | Op::Lods | Op::Scas => {
            format!("{}{name}{}", ["", "rep ", "repne "][i.rep as usize], ["", "b", "w", "", "d"][i.size as usize])
        }
        Op::Rol | Op::Ror | Op::Rcl | Op::Rcr | Op::Shl | Op::Shr | Op::Sal | Op::Sar => {
            format!("{name} {a}, {}", if i.b == Arg::Imm { hex(i.imm) } else { "cl".into() })
        }
        Op::Sse | Op::Sse4 | Op::SseState => format!("sse {:x} xmm{}, {}", i.ext, i.rb, if i.a == Arg::Mem { mem(i) } else { format!("xmm{}", i.ra) }),
        Op::Fpu => format!("x87 {:x}", 0xd800 + i.ext),
        Op::Cbw => if i.size == 4 { "cwde".into() } else { name },
        Op::Cwd => if i.size == 4 { "cdq".into() } else { name },
        Op::Int => format!("int {}", hex(i.imm)),
        _ => match (a.is_empty(), b.is_empty()) {
            (true, true) => name,
            (false, true) => format!("{name} {a}"),
            (true, false) => format!("{name} {b}"),
            _ => format!("{name} {a}, {b}"),
        },
    }
}
