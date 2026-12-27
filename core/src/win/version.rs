//! 파일의 버전 정보(만든 곳, 버전, 설명). 자원 속의 나무를 그대로 넘겨주고, 물어보는 가지를 찾아 준다.
use super::*;
use crate::{apis, pe};

pub const VERSION: &[Api] = apis! { "version.dll";
    GetFileVersionInfoSizeA 2 size::<false>;
    GetFileVersionInfoSizeW 2 size::<true>;
    GetFileVersionInfoSizeExW 3 |x| { let p = x.a(1)?; let v = info::<true>(x, p)?; Ok(answer(x, v)) };
    GetFileVersionInfoA 4 |x| { let p = x.a(0)?; copy::<false>(x, p, 2) };
    GetFileVersionInfoW 4 |x| { let p = x.a(0)?; copy::<true>(x, p, 2) };
    GetFileVersionInfoExW 5 |x| { let p = x.a(1)?; copy::<true>(x, p, 3) };
    VerQueryValueA 4 query::<false>;
    VerQueryValueW 4 query::<true>;
};

fn info<const W: bool>(x: &mut Ctx, p: u32) -> Result<Vec<u8>, Stop> {
    let p = x.path::<W>(p)?;
    let near = format!("C:\\Windows\\System32\\{}", base(&p));
    let own = x.k.modules.iter().find(|m| m.path.eq_ignore_ascii_case(&p) || m.path.eq_ignore_ascii_case(&near)).map(|m| m.name.clone());
    let b = match x.k.file(&p) {
        Some(f) => f.data.to_vec(),
        None => own.and_then(|n| pe::builtin(&n, x.k.long)).map(|b| b.1.to_vec()).unwrap_or_default(),
    };
    Ok(pe::Image::parse(&b).ok().and_then(|i| i.resource(16)).map(<[u8]>::to_vec).unwrap_or_default())
}
/// 뒤에 절반을 더 달라고 한다. VerQueryValueA가 한 바이트 글자로 바꾼 것을 둘 자리다.
fn answer(x: &mut Ctx, v: Vec<u8>) -> u32 {
    if v.is_empty() { x.err(1813) } else { v.len() as u32 * 3 / 2 + 4 }
}
fn size<const W: bool>(x: &mut Ctx) -> R {
    let (p, zero) = (x.a(0)?, x.a(1)?);
    if zero != 0 {
        x.put32(zero, 0)?;
    }
    let v = info::<W>(x, p)?;
    Ok(answer(x, v))
}
fn copy<const W: bool>(x: &mut Ctx, p: u32, at: u32) -> R {
    let (n, to) = (x.a(at)?, x.a(at + 1)?);
    let v = info::<W>(x, p)?;
    if v.is_empty() {
        return Ok(x.err(1813));
    }
    let k = v.len().min(n as usize);
    x.put(to, &v[..k], Origin::Other)?;
    Ok(TRUE)
}

struct Node {
    end: u32,
    value: u32,
    len: u32,
    text: bool,
    name: String,
    kids: u32,
}
/// 나무의 가지 하나: 길이, 값 길이, 글인가, 이름, (4의 배수로 맞춤) 값, 아래 가지들
fn node(x: &Ctx, at: u32) -> Result<Node, Stop> {
    let (len, vlen, text) = (x.m.read(at, 2)?, x.m.read(at + 2, 2)?, x.m.read(at + 4, 2)? == 1);
    let name = x.s::<true>(at + 6)?;
    let value = (at + 6 + 2 * (name.encode_utf16().count() as u32 + 1) + 3) & !3;
    let bytes = if text { 2 * vlen } else { vlen };
    Ok(Node { end: at + len, value, len: vlen, text, name, kids: (value + bytes + 3) & !3 })
}
fn query<const W: bool>(x: &mut Ctx) -> R {
    let (top, want, out, n) = (x.a(0)?, x.s::<W>(x.a(1)?)?, x.a(2)?, x.a(3)?);
    // 자원은 4의 배수 자리에 있고, 읽은 곳도 그렇다고 본다
    let mut at = node(x, top)?;
    let total = at.end - top;
    'step: for part in want.split('\\').filter(|p| !p.is_empty()) {
        let mut kid = at.kids;
        while kid + 6 < at.end {
            let k = node(x, kid)?;
            if k.end <= kid {
                break;
            }
            if k.name.eq_ignore_ascii_case(part) {
                at = k;
                continue 'step;
            }
            kid = (k.end + 3) & !3;
        }
        if n != 0 {
            x.put32(n, 0)?;
        }
        return Ok(x.err(1813));
    }
    let (mut p, mut len) = (at.value, at.len);
    if !W && at.text {
        let s = x.s::<true>(p)?;
        let b = Ctx::enc::<false>(&format!("{s}\0"));
        p = top + total + (at.value - top) / 2;
        len = b.len() as u32;
        x.put(p, &b, Origin::Copy(x.m.at(at.value)))?;
    }
    x.put_ptr(out, p)?;
    if n != 0 {
        x.put32(n, len)?;
    }
    Ok(TRUE)
}
