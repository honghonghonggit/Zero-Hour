//! 글자 코드 바꾸기. 윈도우의 "코드 페이지"는 한 바이트(또는 두 바이트)로 글자를 적는 옛 방식의 번호다.
//! 표는 scripts/codepage.py가 만든다.
use std::{collections::HashMap, sync::OnceLock};

static RAW: &[u8] = include_bytes!("tables.bin");
const ONE: [u32; 18] = [1252, 437, 850, 1250, 1251, 1253, 1254, 1255, 1256, 1257, 1258, 852, 866, 874, 10000, 28591, 28592, 28605];
const FIT: [u32; 4] = [1252, 437, 850, 949];
/// 두 바이트 코드(949)의 첫 바이트는 0x81~0xfe, 둘째 바이트는 0x41~0xfe
const WIDE: (usize, usize) = (126, 190);
pub const UTF8: u32 = 65001;
/// 437은 화면에 그릴 때 0x01~0x1f와 0x7f를 그림 글자로 본다(MB_USEGLYPHCHARS)
const GLYPH: [u16; 31] = [
    0x263a, 0x263b, 0x2665, 0x2666, 0x2663, 0x2660, 0x2022, 0x25d8, 0x25cb, 0x25d9, 0x2642, 0x2640, 0x266a, 0x266b, 0x263c, 0x25ba, 0x25c4, 0x2195, 0x203c, 0xb6, 0xa7, 0x25ac, 0x21a8, 0x2191, 0x2193, 0x2192, 0x2190, 0x221f, 0x2194, 0x25b2,
    0x25bc,
];

fn at(i: usize) -> u16 {
    u16::from_le_bytes([RAW[2 * i], RAW[2 * i + 1]])
}
/// 번호 0(ANSI), 1(OEM), 2(맥), 3(스레드)을 실제 코드로 바꾼다. 모르는 코드는 None.
pub fn page(cp: u32) -> Option<u32> {
    let cp = match cp {
        0 | 3 => 1252,
        1 => 437,
        2 => 10000,
        n => n,
    };
    (ONE.contains(&cp) || matches!(cp, 949 | 20127 | UTF8)).then_some(cp)
}
/// 이 코드에서 두 바이트 글자의 첫 바이트인가
pub fn lead(cp: u32, b: u8) -> bool {
    page(cp) == Some(949) && (0x81..=0xfe).contains(&b)
}
fn high(cp: u32, b: u8) -> u16 {
    ONE.iter().position(|c| *c == cp).map_or(0, |i| at(128 * i + b as usize - 128))
}
fn pair(a: u8, b: u8) -> u16 {
    if a < 0x81 || !(0x41..=0xfe).contains(&b) || a == 0xff {
        return 0;
    }
    at(128 * ONE.len() + (a as usize - 0x81) * WIDE.1 + b as usize - 0x41)
}

/// 바이트를 글자로. 뒤의 값은 코드에 없는 바이트가 있었는지.
pub fn decode(cp: u32, s: &[u8], glyph: bool) -> (Vec<u16>, bool) {
    let mut bad = false;
    if cp == UTF8 {
        let t = String::from_utf8_lossy(s);
        // lossy는 고칠 것이 있을 때만 새 글을 만든다
        return (t.encode_utf16().collect(), matches!(t, std::borrow::Cow::Owned(_)));
    }
    let mut v = Vec::with_capacity(s.len());
    let mut i = 0;
    while i < s.len() {
        let b = s[i];
        i += 1;
        v.push(match b {
            1..=31 if glyph && cp == 437 => GLYPH[b as usize - 1],
            127 if glyph && cp == 437 => 0x2302,
            0..=127 => b as u16,
            _ if cp == 20127 => {
                bad = true;
                (b & 127) as u16
            }
            _ if cp == 949 => match b {
                0x80 => 0x80,
                0xff => 0xf8f7,
                _ => {
                    let next = s.get(i).copied().unwrap_or(0);
                    let c = pair(b, next);
                    // 짝이 없는 첫 바이트는 물음표 하나, 표에 없는 짝은 둘을 함께 먹고 하나로 친다
                    if next != 0 {
                        i += 1;
                    }
                    bad |= c == 0;
                    if c == 0 { b'?' as u16 } else { c }
                }
            },
            _ => {
                let c = high(cp, b);
                bad |= (0xf800..0xf900).contains(&c); // 비어 있는 자리의 번호
                c
            }
        });
    }
    (v, bad)
}

/// 글자 → 바이트 표. 처음 쓸 때 한 번 만든다. 앞은 정확한 글자, 뒤는 닮은 글자
type Back = (HashMap<u16, u16>, HashMap<u16, u16>);
fn back(cp: u32) -> &'static Back {
    static ALL: OnceLock<Vec<(u32, Back)>> = OnceLock::new();
    let all = ALL.get_or_init(|| {
        let mut out: Vec<(u32, Back)> = ONE.iter().map(|cp| (*cp, ((128..=255u8).rev().map(|b| (high(*cp, b), b as u16)).filter(|p| p.0 != 0).collect(), HashMap::new()))).collect();
        let mut ko = HashMap::from([(0x80, 0x80), (0xf8f7, 0xff)]);
        for a in 0x81..=0xfeu8 {
            for b in 0x41..=0xfeu8 {
                let c = pair(a, b);
                if c != 0 {
                    ko.insert(c, u16::from_be_bytes([a, b]));
                }
            }
        }
        out.push((949, (ko, HashMap::new())));
        let mut i = 128 * ONE.len() + WIDE.0 * WIDE.1;
        for cp in FIT {
            let n = at(i) as usize;
            let m = (0..n).map(|k| (at(i + 1 + 2 * k), at(i + 2 + 2 * k).swap_bytes())).map(|(c, b)| (c, if b & 255 == 0 { b >> 8 } else { b })).collect();
            i += 1 + 2 * n;
            out.iter_mut().find(|p| p.0 == cp).unwrap().1.1 = m;
        }
        out
    });
    &all.iter().find(|p| p.0 == cp).unwrap().1
}
/// 글자를 바이트로. 돌려주는 것은 바이트, cap 안에 온전히 들어가는 앞부분의 길이, 대신할 글자를 썼는지.
/// exact면 닮은 글자로 바꾸지 않는다(WC_NO_BEST_FIT_CHARS).
pub fn encode(cp: u32, s: &[u16], or: &[u8], exact: bool, cap: usize) -> (Vec<u8>, usize, bool) {
    let (mut out, mut fits, mut used) = (Vec::with_capacity(s.len()), 0, false);
    let mut grow = |out: &Vec<u8>| {
        if out.len() <= cap {
            fits = out.len();
        }
    };
    if cp == UTF8 {
        for c in char::decode_utf16(s.iter().copied()) {
            let c = c.unwrap_or_else(|_| {
                used = true;
                char::REPLACEMENT_CHARACTER
            });
            out.extend(c.encode_utf8(&mut [0; 4]).as_bytes());
            grow(&out);
        }
        return (out, fits, used);
    }
    let mut i = 0;
    while i < s.len() {
        let c = s[i];
        i += 1;
        if c < 128 {
            out.push(c as u8);
        } else {
            let t = if cp == 20127 { None } else { Some(back(cp)) };
            match t.and_then(|t| t.0.get(&c).or_else(|| if exact { None } else { t.1.get(&c) })) {
                Some(b) if *b > 255 => out.extend(b.to_be_bytes()),
                Some(b) => out.push(*b as u8),
                None => {
                    used = true;
                    out.extend(or);
                }
            }
        }
        grow(&out);
    }
    (out, fits, used)
}
/// A로 끝나는 함수들이 쓰는 서유럽 코드
pub fn from_ansi(b: &[u8]) -> Vec<u16> {
    b.iter().map(|b| if *b < 128 { *b as u16 } else { high(1252, *b) }).collect()
}
pub fn to_ansi(s: &str) -> Vec<u8> {
    if s.is_ascii() {
        return s.as_bytes().to_vec();
    }
    encode(1252, &s.encode_utf16().collect::<Vec<_>>(), b"?", false, usize::MAX).0
}
