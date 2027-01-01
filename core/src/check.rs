//! 채점 프로그램들이 함께 쓰는 가짜 PC: 사진 6장과 문서 하나
use crate::machine::{Machine, Setup};

/// 견본은 이 글이 있는 PC에서만 움직인다(samples/guard.h)
pub const MARK: &[u8] = b"This is the Zero-Hour fake PC. Nothing here is real.";

pub fn pc(exe: &[u8]) -> Machine {
    let h = "C:\\Zero-Hour\\";
    let mut files = vec![(format!("{h}FAKE-PC.txt"), MARK.to_vec())];
    for i in 0..6u32 {
        files.push((format!("{h}Photos\\{i}.bmp"), (0..40_000 + i * 777).map(|k| (k * (i + 3) >> 5) as u8).collect()));
    }
    files.push((format!("{h}Documents\\a.txt"), b"hello ".repeat(900)));
    Machine::new(exe, Setup { exe_path: format!("{h}Desktop\\sample.{}", if exe.starts_with(b"MZ") { "exe" } else { "js" }), files, ..Default::default() }).unwrap()
}
/// 사람 없이 끝까지 돌린다.
pub fn finish(m: &mut Machine) {
    while m.n < 3_000_000_000 {
        m.run(5_000_000);
        if !m.unattended() {
            break;
        }
    }
}
