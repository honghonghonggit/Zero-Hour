//! 여러 칸을 한꺼번에 계산하는 명령(SSE)의 이름과 재료. 화면에 번호 대신 진짜 이름을 보여 주는 데만 쓴다.

/// 재료 한 칸
#[derive(Clone, Copy, PartialEq)]
pub enum P {
    X,
    /// 64비트 MMX 레지스터
    M,
    /// 일반 레지스터(크기는 명령이 정한다)
    G,
    /// 언제나 32비트인 일반 레지스터
    D,
}
/// 이름, r/m 쪽 레지스터의 종류, 가운데 칸 레지스터의 종류, 받는 쪽이 r/m인가, 메모리에서 읽고 쓰는 바이트 수
pub struct Name(pub &'static str, pub P, pub P, pub bool, pub u8);

use P::*;

/// 두 바이트 명령(0f xx). pre: 0 없음, 1은 66, 2는 f3, 3은 f2
pub fn two(pre: u32, o: u32, reg: bool, sub: u8) -> Name {
    let k = pre as usize & 3;
    let of = |v: [&'static str; 4]| v[k];
    let wide = [16, 16, 4, 8][k];
    // 정수 계산은 앞머리가 없으면 MMX, 66이면 XMM이다
    let (v, vn) = if pre == 0 { (M, 8) } else { (X, 16) };
    let int = |s| Name(s, v, v, false, vn);
    let math = |v: [&'static str; 4]| Name(v[k], X, X, false, wide);
    let pack = |v: [&'static str; 2]| Name(v[k & 1], X, X, false, 16);
    match o {
        0x10 | 0x11 => Name(of(["movups", "movupd", "movss", "movsd"]), X, X, o == 0x11, wide),
        0x12 if pre == 0 && reg => Name("movhlps", X, X, false, 0),
        0x16 if pre == 0 && reg => Name("movlhps", X, X, false, 0),
        0x12 if pre < 2 => Name(of(["movlps", "movlpd", "", ""]), X, X, false, 8),
        0x12 => Name(of(["", "", "movsldup", "movddup"]), X, X, false, if pre == 3 { 8 } else { 16 }),
        0x13 => Name(of(["movlps", "movlpd", "", ""]), X, X, true, 8),
        0x14 => pack(["unpcklps", "unpcklpd"]),
        0x15 => pack(["unpckhps", "unpckhpd"]),
        0x16 if pre == 2 => Name("movshdup", X, X, false, 16),
        0x16 => Name(of(["movhps", "movhpd", "", ""]), X, X, false, 8),
        0x17 => Name(of(["movhps", "movhpd", "", ""]), X, X, true, 8),
        0x28 | 0x29 => Name(of(["movaps", "movapd", "", ""]), X, X, o == 0x29, 16),
        0x2a => Name(of(["cvtpi2ps", "cvtpi2pd", "cvtsi2ss", "cvtsi2sd"]), if pre < 2 { M } else { G }, X, false, if pre < 2 { 8 } else { 0 }),
        0x2b => Name(of(["movntps", "movntpd", "", ""]), X, X, true, 16),
        0x2c => Name(of(["cvttps2pi", "cvttpd2pi", "cvttss2si", "cvttsd2si"]), X, if pre < 2 { M } else { G }, false, [8, 16, 4, 8][k]),
        0x2d => Name(of(["cvtps2pi", "cvtpd2pi", "cvtss2si", "cvtsd2si"]), X, if pre < 2 { M } else { G }, false, [8, 16, 4, 8][k]),
        0x2e => Name(of(["ucomiss", "ucomisd", "", ""]), X, X, false, [4, 8][k & 1]),
        0x2f => Name(of(["comiss", "comisd", "", ""]), X, X, false, [4, 8][k & 1]),
        0x50 => Name(of(["movmskps", "movmskpd", "", ""]), X, D, false, 0),
        0x51 => math(["sqrtps", "sqrtpd", "sqrtss", "sqrtsd"]),
        0x52 => math(["rsqrtps", "", "rsqrtss", ""]),
        0x53 => math(["rcpps", "", "rcpss", ""]),
        0x54 => pack(["andps", "andpd"]),
        0x55 => pack(["andnps", "andnpd"]),
        0x56 => pack(["orps", "orpd"]),
        0x57 => pack(["xorps", "xorpd"]),
        0x58 => math(["addps", "addpd", "addss", "addsd"]),
        0x59 => math(["mulps", "mulpd", "mulss", "mulsd"]),
        0x5a => Name(of(["cvtps2pd", "cvtpd2ps", "cvtss2sd", "cvtsd2ss"]), X, X, false, [8, 16, 4, 8][k]),
        0x5b => Name(of(["cvtdq2ps", "cvtps2dq", "cvttps2dq", ""]), X, X, false, 16),
        0x5c => math(["subps", "subpd", "subss", "subsd"]),
        0x5d => math(["minps", "minpd", "minss", "minsd"]),
        0x5e => math(["divps", "divpd", "divss", "divsd"]),
        0x5f => math(["maxps", "maxpd", "maxss", "maxsd"]),
        0x60..=0x62 => Name(["punpcklbw", "punpcklwd", "punpckldq"][o as usize - 0x60], v, v, false, if pre == 0 { 4 } else { 16 }),
        0x63..=0x6d => int(["packsswb", "pcmpgtb", "pcmpgtw", "pcmpgtd", "packuswb", "punpckhbw", "punpckhwd", "punpckhdq", "packssdw", "punpcklqdq", "punpckhqdq"][o as usize - 0x63]),
        0x6e => Name("movd", G, v, false, 0),
        0x7e if pre == 2 => Name("movq", X, X, false, 8),
        0x7e => Name("movd", G, v, true, 0),
        0x6f | 0x7f => Name(of(["movq", "movdqa", "movdqu", ""]), v, v, o == 0x7f, vn),
        0x70 => Name(of(["pshufw", "pshufd", "pshufhw", "pshuflw"]), v, v, false, vn),
        0x71 => Name(["", "", "psrlw", "", "psraw", "", "psllw", ""][sub as usize & 7], v, v, true, vn),
        0x72 => Name(["", "", "psrld", "", "psrad", "", "pslld", ""][sub as usize & 7], v, v, true, vn),
        0x73 => Name(["", "", "psrlq", "psrldq", "", "", "psllq", "pslldq"][sub as usize & 7], v, v, true, vn),
        0x74 => int("pcmpeqb"),
        0x75 => int("pcmpeqw"),
        0x76 => int("pcmpeqd"),
        0x7c => Name(of(["", "haddpd", "", "haddps"]), X, X, false, 16),
        0x7d => Name(of(["", "hsubpd", "", "hsubps"]), X, X, false, 16),
        0xc2 => math(["cmpps", "cmppd", "cmpss", "cmpsd"]),
        0xc3 => Name("movnti", G, G, true, 0),
        0xc4 => Name("pinsrw", D, v, false, 2),
        0xc5 => Name("pextrw", v, D, false, 0),
        0xc6 => pack(["shufps", "shufpd"]),
        0xd0 => Name(of(["", "addsubpd", "", "addsubps"]), X, X, false, 16),
        0xd6 => match pre {
            1 => Name("movq", X, X, true, 8),
            2 => Name("movq2dq", M, X, false, 0),
            _ => Name("movdq2q", X, M, false, 0),
        },
        0xd7 => Name("pmovmskb", v, D, false, 0),
        0xe6 => Name(of(["", "cvttpd2dq", "cvtdq2pd", "cvtpd2dq"]), X, X, false, if pre == 2 { 8 } else { 16 }),
        0xe7 => Name(of(["movntq", "movntdq", "", ""]), v, v, true, vn),
        0xf0 => Name("lddqu", X, X, false, 16),
        0xf7 => Name(of(["maskmovq", "maskmovdqu", "", ""]), v, v, false, 0),
        0xd1..=0xfe => int([
            "psrlw", "psrld", "psrlq", "paddq", "pmullw", "", "", "psubusb", "psubusw", "pminub", "pand", "paddusb", "paddusw", "pmaxub", "pandn", // d1..df
            "pavgb", "psraw", "psrad", "pavgw", "pmulhuw", "pmulhw", "", "", "psubsb", "psubsw", "pminsw", "por", "paddsb", "paddsw", "pmaxsw", "pxor", // e0..ef
            "", "psllw", "pslld", "psllq", "pmuludq", "pmaddwd", "psadbw", "", "psubb", "psubw", "psubd", "psubq", "paddb", "paddw", "paddd", // f0..fe
        ][o as usize - 0xd1]),
        _ => Name("", X, X, false, 0),
    }
}

/// 세 바이트 명령(0f 38 xx, 0f 3a xx)
pub fn three(ext: u32, size: u8) -> Name {
    let (table, pre, o) = (ext >> 12, ext >> 8 & 15, ext & 255);
    let (v, n) = if pre == 0 { (M, 8) } else { (X, 16) };
    let int = |s| Name(s, v, v, false, n);
    if table == 1 {
        let (s, n) = match o {
            0..=0x0b => (["pshufb", "phaddw", "phaddd", "phaddsw", "pmaddubsw", "phsubw", "phsubd", "phsubsw", "psignb", "psignw", "psignd", "pmulhrsw"][o as usize], n),
            0x10 => ("pblendvb", 16),
            0x14 => ("blendvps", 16),
            0x15 => ("blendvpd", 16),
            0x17 => ("ptest", 16),
            0x1c..=0x1e => (["pabsb", "pabsw", "pabsd"][o as usize - 0x1c], n),
            0x20..=0x25 => (["pmovsxbw", "pmovsxbd", "pmovsxbq", "pmovsxwd", "pmovsxwq", "pmovsxdq"][o as usize - 0x20], [8, 4, 2, 8, 4, 8][o as usize - 0x20]),
            0x28..=0x2b => (["pmuldq", "pcmpeqq", "movntdqa", "packusdw"][o as usize - 0x28], 16),
            0x30..=0x35 => (["pmovzxbw", "pmovzxbd", "pmovzxbq", "pmovzxwd", "pmovzxwq", "pmovzxdq"][o as usize - 0x30], [8, 4, 2, 8, 4, 8][o as usize - 0x30]),
            0x37..=0x41 => (["pcmpgtq", "pminsb", "pminsd", "pminuw", "pminud", "pmaxsb", "pmaxsd", "pmaxuw", "pmaxud", "pmulld", "phminposuw"][o as usize - 0x37], 16),
            _ => ("", 16),
        };
        return Name(s, v, v, false, n);
    }
    match o {
        0x08..=0x0f => match o {
            0x0a => Name("roundss", X, X, false, 4),
            0x0b => Name("roundsd", X, X, false, 8),
            _ => int(["roundps", "roundpd", "", "", "blendps", "blendpd", "pblendw", "palignr"][o as usize - 8]),
        },
        0x14 => Name("pextrb", D, X, true, 1),
        0x15 => Name("pextrw", D, X, true, 2),
        0x16 => Name(if size == 8 { "pextrq" } else { "pextrd" }, G, X, true, 0),
        0x17 => Name("extractps", D, X, true, 4),
        0x20 => Name("pinsrb", D, X, false, 1),
        0x21 => Name("insertps", X, X, false, 4),
        0x22 => Name(if size == 8 { "pinsrq" } else { "pinsrd" }, G, X, false, 0),
        0x40..=0x42 => int(["dpps", "dppd", "mpsadbw"][o as usize - 0x40]),
        0x60..=0x63 => int(["pcmpestrm", "pcmpestri", "pcmpistrm", "pcmpistri"][o as usize - 0x60]),
        _ => int(""),
    }
}
