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
    // 분석 중인지 확인한 것을 알리는 길(probe.rs): 번호, 물은 자리, 이름
    ZhAsked 3 super::face::asked;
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
    ZhFont 4 font_info;
    ZhShape 3 shape;
    ZhFontData 4 |x| {
        let (b, o, n) = (font::file(x.a(0)?), x.a(1)? as usize, x.a(3)? as usize);
        let v = b.get(o..).unwrap_or(&[]);
        if x.a(2)? == 0 { return Ok(b.len() as u32); }
        x.put(x.a(2)?, &v[..n.min(v.len())], Origin::Other)?;
        Ok(n.min(v.len()) as u32)
    };
    ZhPicture 3 picture;
    ZhGl 1 gl::paint;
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

/// 글꼴 파일: 길이가 0이면 우리 글꼴의 번호, 아니면 프로그램이 가져온 것이 놓인 자리
fn source<'a>(x: &'a Ctx, at: u32, len: u32) -> font::Src<'a> {
    if len == 0 { font::Src::Own(font::file(at)) } else { font::Src::Guest(&x.m, at, len) }
}
/// 파일(자리, 길이) 속 i번째 글꼴의 됨됨이를 적고 글꼴 수를 돌려준다. 못 읽는 글꼴이면 0
fn font_info(x: &mut Ctx) -> R {
    let (at, len, i, to) = (x.a(0)?, x.a(1)?, x.a(2)? as usize, x.a(3)?);
    let b = {
        let s = source(x, at, len);
        let Some(f) = font::Font::new(s, i) else { return Ok(0) };
        let (os, post) = (f.table(b"OS/2"), f.table(b"post"));
        let short = |a: usize| f.u16(a) as u16 as i16 as i32;
        let or = |v: i32, w: f32| if os == 0 || v == 0 { w as i32 } else { v };
        // gdi32.c의 Face와 같은 차례다
        let mut b = [
            f.em as i32,
            or(f.u16(os + 74) as i32, f.ascent),
            or(f.u16(os + 76) as i32, f.descent),
            f.ascent as i32,
            f.descent as i32,
            if os == 0 { 400 } else { f.u16(os + 4) as i32 },
            if os == 0 { 0 } else { short(os + 2) },
            (f.u16(f.table(b"head") + 44) & 2 != 0) as i32,
            (post != 0 && f.u16(post + 12) | f.u16(post + 14) != 0) as i32,
            f.count as i32,
            f.symbol as i32,
            if post == 0 { -(f.em as i32) / 10 } else { short(post + 8) },
            if post == 0 { f.em as i32 / 20 } else { short(post + 10) },
        ].map(i32::to_le_bytes).concat();
        for id in [1, 2, 4] {
            let mut t: Vec<u16> = f.name(id).unwrap_or_default().encode_utf16().take(63).collect();
            t.resize(64, 0);
            b.extend(t.iter().flat_map(|c| c.to_le_bytes()));
        }
        (b, font::Font::faces(s))
    };
    x.put(to, &b.0, Origin::Other)?;
    Ok(b.1 as u32)
}
/// 글자 하나를 꺼낸다. 요청: 자리, 길이, 몇째 글꼴, 글자, 종류, 변환 네 칸(16.16)
/// 종류: 0 글자의 번호만, 1 농담 그림, 2 테두리(글자는 번호로 준다). 받을 자리가 모자라면 필요한 크기만 알려 준다.
fn shape(x: &mut Ctx) -> R {
    let (q, to, cap) = (x.a(0)?, x.a(1)?, x.a(2)?);
    let mut r = [0u32; 9];
    for (i, v) in r.iter_mut().enumerate() {
        let wide = if x.k.long && i > 0 { 4 } else { 0 }; // 첫 칸은 주소라 64비트에서는 8바이트다
        *v = x.m.read(q + 4 * i as u32 + wide, 4)?;
    }
    let b = {
        let Some(f) = font::Font::new(source(x, r[0], r[1]), r[2] as usize) else { return Ok(0) };
        let m = [r[5], r[6], r[7], r[8]].map(|v| v as i32 as f32 / 65536.0);
        match r[4] {
            0 => return Ok(f.index(r[3]) as u32),
            1 => {
                let g = f.draw(r[3] as usize, m);
                let mut b = [g.adv, g.left, g.top, g.w, g.h].map(i32::to_le_bytes).concat();
                b.extend(g.cover);
                b
            }
            _ => outline(&f.shape(r[3] as usize, m)),
        }
    };
    if to != 0 && b.len() as u32 <= cap {
        x.put(to, &b, Origin::Other)?;
    }
    Ok(b.len() as u32)
}
/// GetGlyphOutline이 돌려주는 모양(TTPOLYGONHEADER와 TTPOLYCURVE)
fn outline(v: &[font::Seg]) -> Vec<u8> {
    use font::Seg::*;
    let pt = |p: font::P| [p.0, p.1].map(|v| ((v * 65536.0).round() as i32).to_le_bytes()).concat();
    let mut out = vec![];
    for part in v.chunk_by(|_, b| !matches!(b, Move(_))) {
        let Move(first) = part[0] else { continue };
        // 처음 자리로 돌아오는 선은 적지 않아도 이어진 것으로 친다
        let n = part.len() - matches!(part.last(), Some(Line(p)) if *p == first) as usize;
        let mut b = vec![];
        let kind = |s: &font::Seg| match s { Line(_) => 1u16, Quad(..) => 2, _ => 3 };
        for run in part[1..n.max(1)].chunk_by(|a, b| kind(a) == kind(b)) {
            // 개수가 두 바이트라 긴 것은 나눈다
            for run in run.chunks(10_000) {
                b.extend(kind(&run[0]).to_le_bytes());
                b.extend((run.len() as u16 * kind(&run[0])).to_le_bytes());
                for s in run {
                    match *s {
                        Move(p) | Line(p) => b.extend(pt(p)),
                        Quad(c, p) => b.extend([pt(c), pt(p)].concat()),
                        Cubic(c, d, p) => b.extend([pt(c), pt(d), pt(p)].concat()),
                    }
                }
            }
        }
        out.extend((b.len() as u32 + 16).to_le_bytes());
        out.extend(24u32.to_le_bytes()); // TT_POLYGON_TYPE
        out.extend(pt(first));
        out.extend(b);
    }
    out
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
        0x08 => "C:\\Zero-Hour\\AppData\\Microsoft\\Windows\\Recent",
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
