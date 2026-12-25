//! 가짜 PC의 화면. 창은 user32.c가 메모리 속 그림에 그려 두고, 여기서는 그 목록을 읽기만 한다.
use crate::machine::Machine;
use crate::mem::{Fault, Mem};

pub const W: u32 = 1024;
pub const H: u32 = 768;

/// 맨 위 창 하나. 앞에 있는 창부터 적힌다.
#[derive(Clone, Debug)]
pub struct Win {
    pub id: u32,
    pub bits: u32,
    pub x: i32,
    pub y: i32,
    pub w: u32,
    pub h: u32,
    pub framed: bool,
    pub front: bool,
    pub title: String,
    /// 그림 한 줄의 폭(픽셀). 창보다 넓을 수 있다
    pub pitch: u32,
}

fn read(m: &Mem, desk: u32) -> Result<(u32, Vec<Win>), Fault> {
    let n = m.read(desk, 4)?.min(64);
    let mut v = vec![];
    for i in 0..n {
        let at = |k: u32| m.read(desk + 12 + 36 * i + 4 * k, 4);
        let mut title = vec![];
        let t = at(7)?;
        while t != 0 && title.len() < 200 {
            match m.read(t + 2 * title.len() as u32, 2)? as u16 {
                0 => break,
                c => title.push(c),
            }
        }
        v.push(Win { id: at(0)?, bits: at(1)?, x: at(2)? as i32, y: at(3)? as i32, w: at(4)?.min(4096), h: at(5)?.min(4096), framed: at(6)? & 1 != 0, front: at(6)? & 2 != 0, title: String::from_utf16_lossy(&title), pitch: at(8)? });
    }
    Ok((m.read(desk + 4, 4)?, v))
}

impl Machine {
    /// 커서 모양과 창 목록. 창을 쓰지 않는 프로그램이면 비어 있다.
    pub fn windows(&self) -> (u32, Vec<Win>) {
        if self.k.desk == 0 { (0, vec![]) } else { read(&self.mem, self.k.desk).unwrap_or_default() }
    }
    /// 창 하나의 그림(RGBA)
    pub fn pixels(&self, w: &Win) -> Vec<u8> {
        let mut v = Vec::with_capacity((w.w * w.h * 4) as usize);
        for y in 0..w.h {
            match self.mem.read_bytes(w.bits + y * w.pitch * 4, w.w * 4) {
                Ok(row) => v.extend(row.chunks_exact(4).flat_map(|p| [p[2], p[1], p[0], 255])),
                Err(_) => v.resize(v.len() + w.w as usize * 4, 0),
            }
        }
        v
    }
    /// 모든 창을 겹쳐 그린 화면(RGB). 채점과 눈으로 보는 확인에 쓴다.
    pub fn screen(&self) -> Vec<u8> {
        let mut v = [0x2b, 0x5a, 0x8c].repeat((W * H) as usize);
        for w in self.windows().1.iter().rev() {
            let p = self.pixels(w);
            for y in 0..w.h as i32 {
                for x in 0..w.w as i32 {
                    let (sx, sy) = (w.x + x, w.y + y);
                    if (0..W as i32).contains(&sx) && (0..H as i32).contains(&sy) {
                        let (d, s) = ((sy * W as i32 + sx) as usize * 3, (y * w.w as i32 + x) as usize * 4);
                        v[d..d + 3].copy_from_slice(&p[s..s + 3]);
                    }
                }
            }
        }
        v
    }
}
