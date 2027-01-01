//! 해독한 명령을 사람이 읽는 글자로 바꾼다. binutils의 objdump와 견주어 채점한다(score/disasm.py).
use super::decode::{Arg, Insn, Op, HIGH, NOREG};
use super::names::{self, P};

const R64: [&str; 16] = ["rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi", "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"];
const R32: [&str; 16] = ["eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi", "r8d", "r9d", "r10d", "r11d", "r12d", "r13d", "r14d", "r15d"];
const R16: [&str; 16] = ["ax", "cx", "dx", "bx", "sp", "bp", "si", "di", "r8w", "r9w", "r10w", "r11w", "r12w", "r13w", "r14w", "r15w"];
const R8: [&str; 16] = ["al", "cl", "dl", "bl", "spl", "bpl", "sil", "dil", "r8b", "r9b", "r10b", "r11b", "r12b", "r13b", "r14b", "r15b"];
const SEG: [&str; 8] = ["es", "cs", "ss", "ds", "fs", "gs", "?", "?"];
const CC: [&str; 16] = ["o", "no", "b", "ae", "e", "ne", "be", "a", "s", "ns", "p", "np", "l", "ge", "le", "g"];

fn reg(r: u8, size: u8) -> &'static str {
    match size {
        1 if r >= HIGH => ["ah", "ch", "dh", "bh"][r as usize & 3],
        1 => R8[r as usize & 15],
        2 => R16[r as usize & 15],
        8 => R64[r as usize & 15],
        _ => R32[r as usize & 15],
    }
}
fn hex(v: u32) -> String {
    if v < 10 {
        v.to_string()
    } else {
        format!("0x{v:x}")
    }
}
/// 명령에 적힌 수. 64비트 계산에는 부호를 살려 넓힌 값이 쓰이므로, 음수면 음수로 적는다.
fn imm(v: u32, size: u8) -> String {
    match size {
        8 if (v as i32) < 0 => format!("-{}", hex(v.wrapping_neg())),
        1 => hex(v & 0xff),
        2 => hex(v & 0xffff),
        _ => hex(v),
    }
}
fn mem(i: &Insn, long: bool) -> String {
    let r = if long && !i.half { &R64 } else { &R32 };
    let mut s = String::from(if !i.fs { "[" } else if long { "gs:[" } else { "fs:[" });
    let mut plus = "";
    if i.base != NOREG {
        s += r[i.base as usize & 15];
        plus = "+";
    }
    if i.index != NOREG {
        s += plus;
        s += r[i.index as usize & 15];
        if i.scale > 0 {
            s += &format!("*{}", 1 << i.scale);
        }
        plus = "+";
    }
    if i.disp != 0 || plus.is_empty() {
        if !plus.is_empty() && (i.disp as i32) < 0 && (long || i.disp as i32 > -0x10000) {
            s += &format!("-{}", hex(i.disp.wrapping_neg()));
        } else {
            s += plus;
            s += &hex(i.disp);
        }
    }
    s + "]"
}
fn sized(i: &Insn, size: u8, long: bool) -> String {
    let w = match size {
        1 => "byte ",
        2 => "word ",
        4 => "dword ",
        8 => "qword ",
        10 => "tbyte ",
        16 => "xmmword ",
        _ => "",
    };
    format!("{w}{}", mem(i, long))
}

pub fn text(i: &Insn, long: bool) -> String {
    let arg = |a: Arg, r: u8, size: u8| match a {
        Arg::None => String::new(),
        Arg::Reg => reg(r, size).into(),
        Arg::Imm => imm(i.imm, size),
        Arg::Mem => sized(i, size, long),
    };
    let name = format!("{:?}", i.op).to_lowercase();
    // 부르고 뛰고 쌓는 명령은 64비트에서 늘 8바이트다
    let word = if long { 8 } else { 4 };
    let (a, b) = (arg(i.a, i.ra, i.size), arg(i.b, i.rb, i.size));
    let tail = |n: u8| match n { 1 => "b", 2 => "w", 8 => "q", _ => "d" };
    match i.op {
        Op::Jcc => format!("j{} {}", CC[i.ext as usize & 15], hex(i.imm)),
        Op::Jmp | Op::Call | Op::Loop | Op::Loope | Op::Loopne => format!("{name} {}", hex(i.imm)),
        Op::Jecxz => format!("{} {}", if long && !i.half { "jrcxz" } else { "jecxz" }, hex(i.imm)),
        Op::JmpInd => format!("jmp {}", arg(i.a, i.ra, word)),
        Op::CallInd => format!("call {}", arg(i.a, i.ra, word)),
        Op::Ret if i.imm != 0 => format!("ret {}", hex(i.imm)),
        Op::Ret | Op::Leave | Op::Pusha | Op::Popa | Op::Pushf | Op::Popf => name,
        Op::Table => format!("{} {a}", ["sldt", "str", "", "", "", "", "", "", "sgdt", "sidt", "", "", "smsw"][i.ext as usize % 13]),
        Op::Setcc => format!("set{} {}", CC[i.ext as usize & 15], arg(i.a, i.ra, 1)),
        Op::Cmov => format!("cmov{} {a}, {b}", CC[i.ext as usize & 15]),
        Op::Movsx if i.ssize == 4 => format!("movsxd {a}, {}", arg(i.b, i.rb, 4)),
        Op::Movzx | Op::Movsx | Op::Crc32 => format!("{name} {a}, {}", arg(i.b, i.rb, i.ssize)),
        Op::Lea => format!("lea {a}, {}", mem(i, long)),
        Op::MovAbs => format!("mov {a}, 0x{:x}", (i.disp as u64) << 32 | i.imm as u64),
        Op::Imul2 if i.ext == 1 => {
            let b = if i.b == Arg::Reg { reg(i.rb, i.size).into() } else { sized(i, i.size, long) };
            format!("imul {a}, {b}, {}", imm(i.imm, i.size))
        }
        Op::Imul2 => format!("imul {a}, {b}"),
        Op::Shld | Op::Shrd => format!("{name} {a}, {b}, {}", if i.ext == 256 { "cl".into() } else { hex(i.ext) }),
        Op::Movs | Op::Cmps | Op::Stos | Op::Lods | Op::Scas => {
            let test = matches!(i.op, Op::Cmps | Op::Scas);
            format!("{}{name}{}", ["", if test { "repe " } else { "rep " }, "repne "][i.rep as usize % 3], tail(i.size))
        }
        Op::Rol | Op::Ror | Op::Rcl | Op::Rcr | Op::Shl | Op::Shr | Op::Sal | Op::Sar => {
            format!("{name} {a}, {}", if i.b == Arg::Imm { hex(i.imm) } else { "cl".into() })
        }
        Op::PushSeg | Op::PopSeg => format!("{} {}", &name[..name.len() - 3], SEG[i.ext as usize & 7]),
        Op::MovFromSeg => format!("mov {a}, {}", SEG[i.ext as usize & 7]),
        Op::MovToSeg => format!("mov {}, {a}", SEG[i.ext as usize & 7]),
        Op::Aam | Op::Aad => format!("{name} {}", hex(i.imm)),
        Op::Enter => format!("enter {}, {}", hex(i.imm), hex(i.ext)),
        Op::Cmpxchg8b => format!("{} {}", if i.size == 8 { "cmpxchg16b" } else { "cmpxchg8b" }, sized(i, if i.size == 8 { 16 } else { 8 }, long)),
        Op::Sse | Op::Sse4 => vector(i, long),
        Op::SseState if i.a != Arg::Mem => ["", "", "", "", "", "lfence", "mfence", "sfence"][i.ext as usize & 7].into(),
        Op::SseState => format!("{} {}", ["fxsave", "fxrstor", "ldmxcsr", "stmxcsr", "xsave", "xrstor", "xsaveopt", "clflush"][i.ext as usize & 7], mem(i, long)),
        Op::Fpu => float(i, long),
        Op::Cbw => ["cbw", "cwde", "cdqe"][i.size as usize / 4].into(),
        Op::Cwd => ["cwd", "cdq", "cqo"][i.size as usize / 4].into(),
        Op::Int => format!("int {}", hex(i.imm)),
        Op::Sahf | Op::Lahf | Op::Nop | Op::Cpuid | Op::Rdtsc => name,
        _ => match (a.is_empty(), b.is_empty()) {
            (true, true) => name,
            (false, true) => format!("{name} {a}"),
            (true, false) => format!("{name} {b}"),
            _ => format!("{name} {a}, {b}"),
        },
    }
}

fn vector(i: &Insn, long: bool) -> String {
    let (o, reg_rm) = (i.ext & 255, i.a != Arg::Mem);
    if i.op == Op::Sse && o == 0x77 {
        return "emms".into();
    }
    let n = if i.op == Op::Sse { names::two(i.ext >> 8, o, reg_rm, i.rb) } else { names::three(i.ext, i.size) };
    let one = |p: P, r: u8| match p {
        P::X => format!("xmm{}", r & 15),
        P::M => format!("mm{}", r & 7),
        P::G => reg(r, if i.size == 8 { 8 } else { 4 }).into(),
        P::D => reg(r, 4).into(),
    };
    let rm = if reg_rm { one(n.1, i.ra) } else { sized(i, if n.4 > 0 { n.4 } else if i.size == 8 { 8 } else { 4 }, long) };
    let mid = one(n.2, i.rb);
    // movd가 여덟 바이트를 옮기면 이름이 movq다
    let name = if n.0 == "movd" && i.size == 8 { "movq" } else { n.0 };
    if i.op == Op::Sse && matches!(o, 0x71..=0x73) {
        return format!("{name} {rm}, {}", hex(i.imm));
    }
    let last = if i.op == Op::Sse4 && i.ext >> 12 == 2 || i.op == Op::Sse && super::sse::has_imm(o) { format!(", {}", hex(i.imm)) } else { String::new() };
    // 견주기 명령은 숫자 대신 뜻이 담긴 이름으로 부른다(cmpltps)
    if o == 0xc2 && i.op == Op::Sse && i.imm < 8 {
        let how = ["eq", "lt", "le", "unord", "neq", "nlt", "nle", "ord"][i.imm as usize];
        return format!("cmp{how}{} {mid}, {rm}", &name[3..]);
    }
    if n.3 { format!("{name} {rm}, {mid}{last}") } else { format!("{name} {mid}, {rm}{last}") }
}

/// 옛 실수 명령(x87)
fn float(i: &Insn, long: bool) -> String {
    let (o, md) = (i.ext >> 8 & 7, i.ext & 255);
    let (sub, st) = (md >> 3 & 7, md & 7);
    const MATH: [&str; 8] = ["add", "mul", "com", "comp", "sub", "subr", "div", "divr"];
    if i.a == Arg::Mem {
        let k = sub as usize;
        let (name, size) = match o {
            0 | 4 => (format!("f{}", MATH[k]), if o == 0 { 4 } else { 8 }),
            2 | 6 => (format!("fi{}", MATH[k]), if o == 2 { 4 } else { 2 }),
            1 => (["fld", "", "fst", "fstp", "fldenv", "fldcw", "fnstenv", "fnstcw"][k].into(), [4, 0, 4, 4, 0, 2, 0, 2][k]),
            3 => (["fild", "fisttp", "fist", "fistp", "", "fld", "", "fstp"][k].into(), [4, 4, 4, 4, 0, 10, 0, 10][k]),
            5 => (["fld", "fisttp", "fst", "fstp", "frstor", "", "fnsave", "fnstsw"][k].into(), [8, 8, 8, 8, 0, 0, 0, 2][k]),
            _ => (["fild", "fisttp", "fist", "fistp", "fbld", "fild", "fbstp", "fistp"][k].into(), [2, 2, 2, 2, 10, 8, 10, 8][k]),
        };
        return format!("{name} {}", sized(i, size, long));
    }
    let k = sub as usize;
    match (o, sub, st) {
        (0, 2 | 3, _) => format!("f{} st({st})", MATH[k]),
        (0, ..) => format!("f{} st, st({st})", MATH[k]),
        (1, 0, _) => format!("fld st({st})"),
        (1, 1, _) => format!("fxch st({st})"),
        (1, 2, 0) => "fnop".into(),
        (1, 4..=7, _) => [
            "fchs", "fabs", "", "", "ftst", "fxam", "", "", "fld1", "fldl2t", "fldl2e", "fldpi", "fldlg2", "fldln2", "fldz", "",
            "f2xm1", "fyl2x", "fptan", "fpatan", "fxtract", "fprem1", "fdecstp", "fincstp", "fprem", "fyl2xp1", "fsqrt", "fsincos", "frndint", "fscale", "fsin", "fcos",
        ][(sub as usize - 4) * 8 + st as usize].into(),
        (2, 0..=3, _) => format!("fcmov{} st, st({st})", ["b", "e", "be", "u"][k]),
        (2, 5, 1) => "fucompp".into(),
        (3, 0..=3, _) => format!("fcmovn{} st, st({st})", ["b", "e", "be", "u"][k]),
        (3, 4, 2) => "fnclex".into(),
        (3, 4, 3) => "fninit".into(),
        (3, 5, _) => format!("fucomi st, st({st})"),
        (3, 6, _) => format!("fcomi st, st({st})"),
        // 받는 쪽이 st가 아니면 빼기와 나누기의 방향이 이름과 반대로 적힌다
        (4, ..) => format!("f{} st({st}), st", ["add", "mul", "com", "comp", "subr", "sub", "divr", "div"][k]),
        (5, 0, _) => format!("ffree st({st})"),
        (5, 2, _) => format!("fst st({st})"),
        (5, 3, _) => format!("fstp st({st})"),
        (5, 4, _) => format!("fucom st({st})"),
        (5, 5, _) => format!("fucomp st({st})"),
        (6, 3, 1) => "fcompp".into(),
        (6, ..) => format!("f{}p st({st}), st", ["add", "mul", "com", "", "subr", "sub", "divr", "div"][k]),
        (7, 4, 0) => "fnstsw ax".into(),
        (7, 5, _) => format!("fucomip st, st({st})"),
        (7, 6, _) => format!("fcomip st, st({st})"),
        _ => format!("x87 {:x}", 0xd800 + i.ext),
    }
}
