//! 채점용(score/disasm.py). 표준 입력에서 "주소 16진수바이트"를 한 줄씩 받아 명령의 글자를 적는다. dis 32 또는 dis 64
use std::io::Read;
use zero_hour::cpu::{decode, disasm};
use zero_hour::mem::*;

fn main() {
    let long = std::env::args().nth(1).as_deref() == Some("64");
    let mut s = String::new();
    std::io::stdin().read_to_string(&mut s).unwrap();
    let mut out = String::new();
    let mut m = Mem::new();
    let mut at = 0;
    for l in s.lines() {
        let (a, b) = l.split_once(' ').unwrap();
        let a = u32::from_str_radix(a, 16).unwrap();
        let b: Vec<u8> = (0..b.len() / 2).map(|i| u8::from_str_radix(&b[2 * i..2 * i + 2], 16).unwrap()).collect();
        if at != a >> 12 {
            (m, at) = (Mem::new(), a >> 12);
            m.map(a & !4095, 8192, R | W | X);
        }
        m.write_bytes(a, &b).unwrap();
        out += &match decode::decode(&m, a, long) {
            Ok(i) => format!("{} {}\n", i.len, disasm::text(&i, long)),
            Err(_) => "0 ?\n".into(),
        };
    }
    print!("{out}");
}
