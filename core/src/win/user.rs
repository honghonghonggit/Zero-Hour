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
    let Some(v) = x.input else { return Err(Stop::Wait(d)) };
    x.used_input = true;
    let (title, text) = (d.title, d.text);
    x.event("알림창", &title, text);
    Ok(v)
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

fn folder<const W: bool>(x: &mut Ctx) -> R {
    let p = match x.a(1)? & 0xff {
        0x05 => "C:\\Zero-Hour\\Documents",
        0x27 => "C:\\Zero-Hour\\Photos",
        0x00 | 0x10 => "C:\\Zero-Hour\\Desktop",
        0x1a | 0x1c => "C:\\Zero-Hour\\AppData",
        0x24 => "C:\\Windows",
        0x25 => "C:\\Windows\\System32",
        0x28 => "C:\\Zero-Hour",
        _ => return Ok(0x8007_0057),
    };
    x.out_s::<W>(x.a(4)?, 260, p)?;
    Ok(0)
}
