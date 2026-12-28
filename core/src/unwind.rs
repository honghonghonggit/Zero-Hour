//! 64비트 프로그램에서 "누가 불렀나"를 찾는다. 컴파일러가 함수마다 스택을 어떻게 썼는지 표(.pdata, .xdata)로 남기므로 그것을 거꾸로 따라간다.
//! 스택을 훑어 주소처럼 생긴 것을 줍는 방법은 64비트에서 틀린다. 함수마다 쓰지 않고 남겨 두는 칸이 많아, 앞서 끝난 호출의 돌아갈 주소가 그대로 누워 있다.
use crate::mem::Mem;

const RSP: usize = 4;

/// 주소는 모두 아래쪽 4GB 안이라 8바이트 칸도 아래 절반만 읽는다.
fn four(m: &Mem, a: u32) -> Option<u32> {
    m.read(a, 4).ok()
}
fn two(m: &Mem, a: u32) -> Option<u32> {
    m.read(a, 2).ok()
}

/// base에 올라온 실행 파일에서 pc를 품은 함수의 스택 내력(.xdata)의 자리와 함수의 시작
fn entry(m: &Mem, base: u32, pc: u32) -> Option<(u32, u32)> {
    let nt = base.wrapping_add(four(m, base.wrapping_add(60))?);
    let (table, size) = (base.wrapping_add(four(m, nt.wrapping_add(0xa0))?), four(m, nt.wrapping_add(0xa4))?);
    let (mut lo, mut hi, at) = (0, size / 12, pc.wrapping_sub(base));
    while lo < hi {
        let mid = (lo + hi) / 2;
        let f = table.wrapping_add(mid * 12);
        if at < four(m, f)? {
            hi = mid;
        } else if at >= four(m, f.wrapping_add(4))? {
            lo = mid + 1;
        } else {
            return Some((base.wrapping_add(four(m, f.wrapping_add(8))?), base.wrapping_add(four(m, f)?)));
        }
    }
    None
}

/// 한 칸 위로. r을 부른 쪽의 레지스터로 바꾸고 돌아갈 주소를 돌려준다. base는 pc가 든 실행 파일의 자리.
pub fn up(m: &Mem, base: u32, pc: u32, r: &mut [u32; 16]) -> Option<u32> {
    if let Some((mut info, start)) = entry(m, base, pc) {
        let into = pc.wrapping_sub(start);
        let mut first = true;
        for _ in 0..32 {
            let head = four(m, info)?;
            let (flags, count, reg, off) = (head >> 11 & 31, head >> 16 & 255, (head >> 24 & 15) as usize, head >> 28);
            // 저장한 자리는 틀 레지스터가 있으면 그것에서, 없으면 지금 스택 꼭대기에서 잰다.
            let frame = if reg != 0 { r[reg].wrapping_sub(off * 16) } else { r[RSP] };
            let slot = |i: u32| two(m, info.wrapping_add(4 + 2 * i));
            let mut i = 0;
            while i < count {
                let c = slot(i)?;
                let (at, op, x) = (c & 255, c >> 8 & 15, c >> 12);
                let more = match (op, x) {
                    (1, 0) | (4, _) | (8, _) => 1,
                    (1, _) | (5, _) | (9, _) => 2,
                    _ => 0,
                };
                let v = match more {
                    0 => 0,
                    1 => slot(i + 1)?,
                    _ => slot(i + 1)? | slot(i + 2)? << 16,
                };
                i += 1 + more;
                if first && at > into {
                    continue; // 아직 하지 않은 준비
                }
                match (op, x) {
                    (0, _) => {
                        r[x as usize] = four(m, r[RSP])?;
                        r[RSP] = r[RSP].wrapping_add(8);
                    }
                    (1, 0) => r[RSP] = r[RSP].wrapping_add(v * 8),
                    (1, _) => r[RSP] = r[RSP].wrapping_add(v),
                    (2, _) => r[RSP] = r[RSP].wrapping_add(x * 8 + 8),
                    (3, _) => r[RSP] = frame,
                    (4, _) => r[x as usize] = four(m, frame.wrapping_add(v * 8))?,
                    (5, _) => r[x as usize] = four(m, frame.wrapping_add(v))?,
                    (10, _) => r[RSP] = four(m, r[RSP].wrapping_add(x * 8 + 24))?,
                    _ => {}
                }
            }
            if flags & 4 == 0 {
                break;
            }
            // 내력이 이어지는 다른 칸
            info = base.wrapping_add(four(m, info.wrapping_add(4 + 2 * (count + 1 & !1) + 8))?);
            first = false;
        }
    }
    let ret = four(m, r[RSP])?;
    r[RSP] = r[RSP].wrapping_add(8);
    Some(ret)
}
