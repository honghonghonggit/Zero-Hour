use super::*;
use crate::{apis, font};

pub const USER32: &[Api] = apis! { "user32.dll";
    MessageBoxA 4 message_box::<false>;
    MessageBoxW 4 message_box::<true>;
    MessageBoxExA 5 message_box::<false>;
    MessageBoxExW 5 message_box::<true>;
    MessageBeep 1 |_| Ok(TRUE);
    // 아래는 user32.c가 쓰는 문
    ZhInput 3 input;
    ZhPoke 1 |x| {
        let id = x.a(0)?;
        if let Some(t) = x.k.threads.iter_mut().find(|t| t.id == id) { t.poked = true; }
        x.k.wake(sched::POKE | id as u64, false);
        Ok(0)
    };
    ZhMs 0 |x| Ok(x.ms() as u32);
    ZhDesk 1 |x| { x.k.desk = x.a(0)?; Ok(0) };
    ZhFront 1 |x| { let (i, on) = (x.k.proc, x.a(0)? != 0); if on { x.k.raise(i, false) } else { x.k.lower(i) } Ok(0) };
    ZhShown 1 |x| { let a = x.a(0)?; let t = if a == 0 { String::new() } else { x.s::<true>(a)? }; x.event("창", &t, String::new()); Ok(0) };
    ZhWallpaper 1 |x| { let p = x.path::<true>(x.a(0)?)?; x.k.wallpaper = Some(p.clone()); x.event("배경화면", &p, String::new()); Ok(TRUE) };
};

/// 그림 파일을 풀어 점들을 새 메모리에 담는다. 셋째 인자에는 너비, 높이, 종류(+투명이 있으면 256)를 적는다.
fn picture(x: &mut Ctx) -> R {
    let (a, n, o) = (x.a(0)?, x.a(1)?, x.a(2)?);
    let Some(p) = crate::image::decode(&x.m.read_bytes(a, n)?) else { return Ok(0) };
    let to = super::kernel::alloc(x, 4 * p.px.len() as u32, false)?;
    if to != 0 {
        let b: Vec<u8> = p.px.iter().flat_map(|c| c.to_le_bytes()).collect();
        x.put(to, &b, Origin::Copy(x.m.at(a)))?;
        let info: Vec<u8> = [p.w as u32, p.h as u32, p.kind as u32 | (p.alpha as u32) << 8].iter().flat_map(|v| v.to_le_bytes()).collect();
        x.put(o, &info, Origin::Other)?;
    }
    Ok(to)
}
pub const GDI32: &[Api] = apis! { "gdi32.dll";
    ZhScreenSize 0 |x| Ok(x.k.screen.0 | x.k.screen.1 << 16);
    ZhGlyph 6 glyph;
    ZhPicture 3 picture;
};

/// 마우스와 글쇠, 또는 다른 스레드의 알림을 기다린다. 방식 1은 입력 하나를 꺼내고, 2는 왔는지만 보고, 0은 알림만 기다린다.
fn input(x: &mut Ctx) -> R {
    let (buf, wait, mode) = (x.a(0)?, x.a(1)?, x.a(2)?);
    if mode != 0 && !x.k.queue.is_empty() {
        if mode == 1 {
            if let Input::Msg(m, w, l) = x.k.queue.remove(0) {
                x.put(buf, &[m, w, l].map(u32::to_le_bytes).concat(), Origin::Other)?;
            }
        }
        return Ok(1);
    }
    if wait == 0 || x.timed_out() || std::mem::take(&mut x.k.me().poked) {
        return Ok(0);
    }
    let mut keys = vec![sched::POKE | x.k.tid() as u64];
    if mode != 0 {
        keys.push(sched::INPUT);
    }
    x.block(keys, wait)
}
/// 글자 하나의 그림. gdi32.c가 한 번 받아 두고 다시 쓴다.
fn glyph(x: &mut Ctx) -> R {
    let (face, em, sx, c, to, cap) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?);
    let Some(g) = font::face(face).glyph(c, em as f32, sx as f32 / 1000.0) else { return Ok(0) };
    if 20 + g.cover.len() as u32 > cap {
        return Ok(0);
    }
    let mut b = [g.adv, g.left, g.top, g.w, g.h].map(i32::to_le_bytes).concat();
    b.extend(g.cover);
    x.put(to, &b, Origin::Other)?;
    Ok(1)
}

pub const SHELL32: &[Api] = apis! { "shell32.dll";
    SHGetFolderPathA 5 folder::<false>;
    SHGetFolderPathW 5 folder::<true>;
};

fn message_box<const W: bool>(x: &mut Ctx) -> R {
    let get = |x: &Ctx, i, none: &str| -> Result<String, Stop> {
        let a = x.a(i)?;
        if a == 0 { Ok(none.into()) } else { x.s::<W>(a) }
    };
    let d = Dialog { text: get(x, 1, "")?, title: get(x, 2, "Error")?, style: x.a(3)? };
    let me = x.k.tid();
    match (&x.k.dialog, x.k.answer) {
        // 내 알림창에 답이 왔다
        (Some((t, _)), Some(v)) if *t == me => {
            (x.k.dialog, x.k.answer) = (None, None);
            x.k.wake(sched::INPUT, false); // 차례를 기다리던 다른 알림창
            x.event("알림창", &d.title, d.text);
            Ok(v)
        }
        (None, _) => {
            (x.k.dialog, x.k.asked) = (Some((me, d)), x.ms());
            x.block(vec![sched::INPUT], INVALID)
        }
        _ => x.block(vec![sched::INPUT], INVALID),
    }
}

/// 정해진 폴더 번호(CSIDL)의 자리
pub fn folder_name(id: u32) -> &'static str {
    match id & 0xff {
        0x05 => "C:\\Zero-Hour\\Documents",
        0x27 => "C:\\Zero-Hour\\Photos",
        0x00 | 0x10 | 0x19 => "C:\\Zero-Hour\\Desktop",
        0x1a | 0x1c | 0x23 => "C:\\Zero-Hour\\AppData",
        0x24 => "C:\\Windows",
        0x25 | 0x29 => "C:\\Windows\\System32",
        0x26 | 0x2a => "C:\\Program Files",
        _ => "C:\\Zero-Hour",
    }
}
fn folder<const W: bool>(x: &mut Ctx) -> R {
    x.out_s::<W>(x.a(4)?, 260, folder_name(x.a(1)?))?;
    Ok(0)
}
