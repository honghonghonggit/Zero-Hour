//! 가짜 PC의 화면. 창은 user32.c가 메모리 속 그림에 그려 두고, 여기서는 그 목록을 읽기만 한다.
use crate::machine::Machine;
use crate::mem::{Fault, View};
use crate::win::{sched, Input};

/// 맨 위 창 하나. 앞에 있는 창부터 적힌다.
#[derive(Clone, Debug)]
pub struct Win {
    pub id: u32,
    /// 어느 프로그램의 창인가
    pub proc: usize,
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

fn read(m: &View, desk: u32) -> Result<(u32, Vec<Win>), Fault> {
    let n = m.read(desk, 4)?.min(64);
    let mut v = vec![];
    for i in 0..n {
        let at = |k: u32| m.read(desk + 12 + 36 * i + 4 * k, 4);
        v.push(Win { id: at(0)?, proc: 0, bits: at(1)?, x: at(2)? as i32, y: at(3)? as i32, w: at(4)?.min(4096), h: at(5)?.min(4096), framed: at(6)? & 1 != 0, front: at(6)? & 2 != 0, title: wide(m, at(7)?)?, pitch: at(8)? });
    }
    Ok((m.read(desk + 4, 4)?, v))
}

/// 창 나무의 마디 하나. 자식 창까지 모두 나온다.
#[derive(Clone, Debug)]
pub struct Node {
    pub depth: u32,
    pub class: String,
    pub text: String,
    pub visible: bool,
    pub enabled: bool,
    pub id: u32,
    pub rect: [i32; 4],
}
fn wide(m: &View, a: u32) -> Result<String, Fault> {
    let mut v = vec![];
    while a != 0 && v.len() < 256 {
        match m.read(a + 2 * v.len() as u32, 2)? as u16 {
            0 => break,
            c => v.push(c),
        }
    }
    Ok(String::from_utf16_lossy(&v))
}
/// guest/user32.c의 Wnd에서 읽을 칸의 자리. 주소가 8바이트인 64비트에서는 자리가 다르다
struct Spots {
    child: u32,
    next: u32,
    class: u32,
    name: u32,
    style: u32,
    id: u32,
    rect: u32,
    text: u32,
}
const SHORT: Spots = Spots { child: 24, next: 28, class: 12, name: 4, style: 32, id: 40, rect: 68, text: 160 };
const LONG: Spots = Spots { child: 40, next: 48, class: 16, name: 8, style: 56, id: 64, rect: 96, text: 200 };
fn walk(m: &View, p: &Spots, w: u32, depth: u32, out: &mut Vec<Node>) -> Result<(), Fault> {
    let mut c = m.read(w + p.child, 4)?;
    while c != 0 && out.len() < 5000 {
        let at = |k: u32| m.read(c + k, 4);
        let style = at(p.style)?;
        if depth > 0 || style >> 28 & 1 != 0 {
            let r = [at(p.rect)?, at(p.rect + 4)?, at(p.rect + 8)?, at(p.rect + 12)?].map(|v| v as i32);
            out.push(Node { depth, class: wide(m, at(p.class)? + p.name)?, text: wide(m, at(p.text)?)?, visible: style >> 28 & 1 != 0, enabled: style >> 27 & 1 == 0, id: if depth > 0 { at(p.id)? } else { 0 }, rect: r });
            walk(m, p, c, depth + 1, out)?;
        }
        c = at(p.next)?;
    }
    Ok(())
}

impl Machine {
    /// 보이는 맨 위 창과 그 자식 창 전부
    pub fn tree(&self) -> Vec<Node> {
        let mut v = vec![];
        for i in self.fronts() {
            let m = self.mem.view(i as u32);
            let long = if i == self.k.proc { self.k.long } else { self.k.procs[i].own.long };
            let (p, all) = if long { (&LONG, 2320) } else { (&SHORT, 2316) }; // 뿌리의 주소는 창 목록(12 + 36 * 64) 바로 뒤에 있다
            let _ = m.read(self.desk(i) + all, 4).and_then(|d| walk(&m, p, d, 0, &mut v));
        }
        v
    }
    /// 프로그램 i의 창 목록이 적힌 자리
    fn desk(&self, i: usize) -> u32 {
        if i == self.k.proc { self.k.desk } else { self.k.procs[i].own.desk }
    }
    /// 창을 가진 프로그램들. 앞에 나와 있는 것부터
    fn fronts(&self) -> Vec<usize> {
        let mut v: Vec<usize> = (0..self.k.procs.len()).rev().filter(|i| self.desk(*i) != 0).collect();
        v.sort_by_key(|i| self.k.front.iter().position(|f| f == i).unwrap_or(usize::MAX));
        v
    }
    /// 커서 모양과 창 목록. 창을 쓰는 프로그램이 없으면 비어 있다.
    pub fn windows(&self) -> (u32, Vec<Win>) {
        let (mut cursor, mut all) = (0, vec![]);
        for (j, i) in self.fronts().into_iter().enumerate() {
            let Ok((c, mut v)) = read(&self.mem.view(i as u32), self.desk(i)) else { continue };
            if j == 0 {
                cursor = c;
            }
            v.iter_mut().for_each(|w| (w.proc, w.front) = (i, w.front && j == 0));
            all.extend(v);
        }
        (cursor, all)
    }
    /// 마우스와 글쇠를 받을 프로그램에 준다. 글쇠는 맨 앞, 마우스는 그 자리에 보이는 창의 것이고, 누른 채로 끄는 동안은 누른 쪽의 것이다.
    pub fn give(&mut self, v: Input) {
        let Input::Msg(msg, w, l) = v else { return };
        let mut to = self.fronts().first().copied().unwrap_or(self.k.proc);
        if (0x200..=0x20e).contains(&msg) && self.k.procs.len() > 1 {
            let (x, y) = (l as i16 as i32, (l >> 16) as i16 as i32);
            let hit = || self.windows().1.iter().find(|w| (w.x..w.x + w.w as i32).contains(&x) && (w.y..w.y + w.h as i32).contains(&y)).map(|w| w.proc);
            to = self.k.grabbed.filter(|i| self.desk(*i) != 0).or_else(hit).unwrap_or(to);
            match msg {
                0x201 | 0x204 | 0x207 => {
                    self.k.grabbed = Some(to);
                    self.k.raise(to, true);
                }
                0x202 | 0x205 | 0x208 => self.k.grabbed = None,
                _ => {}
            }
        }
        self.k.queue_to(to, Input::Msg(msg, w, l));
        self.k.wake(sched::INPUT, false);
    }
    /// 창 하나의 그림의 지문. 그림이 달라졌는지 볼 때 쓴다
    pub fn print(&self, w: &Win) -> u32 {
        let mut h = 0x9e37_79b9_7f4a_7c15u64 ^ (w.w as u64) << 32 ^ w.h as u64;
        let m = self.mem.view(w.proc as u32);
        for y in 0..w.h {
            for c in m.read_bytes(w.bits + y * w.pitch * 4, w.w * 4).unwrap_or_default().chunks(8) {
                let mut b = [0; 8];
                b[..c.len()].copy_from_slice(c);
                h = (h ^ u64::from_le_bytes(b)).wrapping_mul(0x2545_f491_4f6c_dd1d).rotate_left(29);
            }
        }
        (h ^ h >> 32) as u32
    }
    /// 창 하나의 그림(RGBA)
    pub fn pixels(&self, w: &Win) -> Vec<u8> {
        let mut v = Vec::with_capacity((w.w * w.h * 4) as usize);
        let m = self.mem.view(w.proc as u32);
        for y in 0..w.h {
            match m.read_bytes(w.bits + y * w.pitch * 4, w.w * 4) {
                Ok(row) => v.extend(row.chunks_exact(4).flat_map(|p| [p[2], p[1], p[0], 255])),
                Err(_) => v.resize(v.len() + w.w as usize * 4, 0),
            }
        }
        v
    }
    /// 모든 창을 겹쳐 그린 화면(RGB). 채점과 눈으로 보는 확인에 쓴다.
    pub fn screen(&self) -> Vec<u8> {
        let (sw, sh) = (self.k.screen.0 as i32, self.k.screen.1 as i32);
        let mut v = [0x2b, 0x5a, 0x8c].repeat((sw * sh) as usize);
        for w in self.windows().1.iter().rev() {
            let p = self.pixels(w);
            for y in 0..w.h as i32 {
                for x in 0..w.w as i32 {
                    let (sx, sy) = (w.x + x, w.y + y);
                    if (0..sw).contains(&sx) && (0..sh).contains(&sy) {
                        let (d, s) = ((sy * sw + sx) as usize * 3, (y * w.w as i32 + x) as usize * 4);
                        v[d..d + 3].copy_from_slice(&p[s..s + 3]);
                    }
                }
            }
        }
        v
    }
}
