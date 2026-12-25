use super::*;
use crate::apis;

pub const USER32: &[Api] = apis! { "user32.dll";
    MessageBoxA 4 message_box::<false>;
    MessageBoxW 4 message_box::<true>;
    SystemParametersInfoA 4 spi::<false>;
    SystemParametersInfoW 4 spi::<true>;
    GetDesktopWindow 0 |_| Ok(0x10010);
    GetForegroundWindow 0 |_| Ok(0x10010);
    GetSystemMetrics 1 |x| Ok(match x.a(0)? { 0 => 1024, 1 => 768, _ => 0 });
    MessageBeep 1 |_| Ok(TRUE);
};

pub const SHELL32: &[Api] = apis! { "shell32.dll";
    SHGetFolderPathA 5 folder::<false>;
    SHGetFolderPathW 5 folder::<true>;
};

fn message_box<const W: bool>(x: &mut Ctx) -> R {
    let get = |x: &Ctx, i| -> Result<String, Stop> {
        let a = x.a(i)?;
        if a == 0 { Ok(String::new()) } else { x.s::<W>(a) }
    };
    let d = Dialog { text: get(x, 1)?, title: get(x, 2)?, style: x.a(3)? };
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
            x.k.dialog = Some((me, d));
            x.block(vec![sched::INPUT], INVALID)
        }
        _ => x.block(vec![sched::INPUT], INVALID),
    }
}

fn spi<const W: bool>(x: &mut Ctx) -> R {
    match x.a(0)? {
        0x14 => {
            let p = x.path::<W>(x.a(2)?)?;
            x.k.wallpaper = Some(p.clone());
            x.event("배경화면", &p, String::new());
            Ok(TRUE)
        }
        n => Err(Stop::Missing(format!("SystemParametersInfo({n:#x})"))),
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
