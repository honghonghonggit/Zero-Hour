use super::*;
use crate::apis;
use std::rc::Rc;

pub const ADVAPI32: &[Api] = apis! { "advapi32.dll";
    RegOpenKeyExA 5 |x| open_key::<false>(x, 4, false);
    RegOpenKeyExW 5 |x| open_key::<true>(x, 4, false);
    RegCreateKeyExA 9 |x| open_key::<false>(x, 7, true);
    RegCreateKeyExW 9 |x| open_key::<true>(x, 7, true);
    RegCloseKey 1 |x| { let h = x.a(0)?; Rc::make_mut(&mut x.k.handles).remove(&h); Ok(0) };
    RegSetValueExA 6 set_value::<false>;
    RegSetValueExW 6 set_value::<true>;
    RegQueryValueExA 6 query_value::<false>;
    RegQueryValueExW 6 query_value::<true>;
    RegDeleteKeyA 2 delete_key::<false>;
    RegDeleteKeyW 2 delete_key::<true>;
    RegDeleteValueA 2 delete_value::<false>;
    RegDeleteValueW 2 delete_value::<true>;
    CryptAcquireContextA 5 acquire;
    CryptAcquireContextW 5 acquire;
    CryptReleaseContext 2 |_| Ok(TRUE);
    CryptGenRandom 3 |x| { let (n, p) = (x.a(1)?, x.a(2)?); random(x, p, n)?; Ok(TRUE) };
    SystemFunction036 2 |x| { let (p, n) = (x.a(0)?, x.a(1)?); random(x, p, n)?; Ok(TRUE) };
    GetUserNameA 2 user_name::<false>;
    GetUserNameW 2 user_name::<true>;
};

pub const BCRYPT: &[Api] = apis! { "bcrypt.dll";
    BCryptGenRandom 4 |x| { let (p, n) = (x.a(1)?, x.a(2)?); random(x, p, n)?; Ok(0) };
};

fn random(x: &mut Ctx, p: u32, n: u32) -> Result<(), Stop> {
    let b = x.k.random(n.min(1 << 20) as usize);
    x.put(p, &b, Origin::Random)?;
    x.event_io("난수", "", format!("{n}바이트"), p, n, 0);
    Ok(())
}
fn acquire(x: &mut Ctx) -> R {
    let h = x.k.open(Handle::Crypt);
    x.put32(x.a(0)?, h)?;
    Ok(TRUE)
}
fn user_name<const W: bool>(x: &mut Ctx) -> R {
    let (p, cap) = (x.a(0)?, x.a(1)?);
    let have = x.m.read(cap, 4)?;
    let n = x.out_s::<W>(p, have, "visitor")?;
    if n >= have {
        x.put32(cap, n)?;
        return Ok(x.err(122));
    }
    x.put32(cap, n + 1)?;
    Ok(TRUE)
}

// ---- 레지스트리. 열쇠는 "경로\\이름"으로, 폴더는 이름이 빈 값으로 둔다 ----

fn root(x: &Ctx, h: u32) -> Option<String> {
    Some(match h {
        0x8000_0000 => "HKCR".into(),
        0x8000_0001 => "HKCU".into(),
        0x8000_0002 => "HKLM".into(),
        0x8000_0003 => "HKU".into(),
        _ => match x.k.handles.get(&h) {
            Some(Handle::Key(p)) => p.clone(),
            _ => return None,
        },
    })
}
fn open_key<const W: bool>(x: &mut Ctx, out: u32, create: bool) -> R {
    let Some(mut p) = root(x, x.a(0)?) else { return Ok(6) };
    let sub = x.a(1)?;
    if sub != 0 {
        let s = x.s::<W>(sub)?;
        if !s.is_empty() {
            p = format!("{p}\\{}", s.trim_matches('\\'));
        }
    }
    let low = p.to_lowercase() + "\\";
    let exists = !p.contains('\\') || x.k.reg.keys().any(|k| k.starts_with(&low));
    if !exists {
        if !create {
            return Ok(2);
        }
        Rc::make_mut(&mut x.k.reg).insert(low, (p.clone() + "\\", 0, vec![]));
    }
    let h = x.k.open(Handle::Key(p));
    x.put32(x.a(out)?, h)?;
    if create && x.a(8)? != 0 {
        x.put32(x.a(8)?, if exists { 2 } else { 1 })?;
    }
    Ok(0)
}
fn value_path<const W: bool>(x: &Ctx, i: u32) -> Result<Option<String>, Stop> {
    let Some(p) = root(x, x.a(0)?) else { return Ok(None) };
    let a = x.a(i)?;
    Ok(Some(format!("{p}\\{}", if a == 0 { "@".into() } else { x.s::<W>(a)? })))
}
fn is_text(ty: u32) -> bool {
    matches!(ty, 1 | 2 | 7)
}
fn set_value<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = value_path::<W>(x, 1)? else { return Ok(6) };
    let (ty, a, n) = (x.a(3)?, x.a(4)?, x.a(5)?);
    let mut b = x.m.read_bytes(a, n)?;
    // 글자는 늘 UTF-16으로 간직한다.
    if is_text(ty) && !W {
        b = b.iter().flat_map(|c| [*c, 0]).collect();
    }
    let show = if is_text(ty) { text(&b) } else { format!("{n}바이트") };
    Rc::make_mut(&mut x.k.reg).insert(p.to_lowercase(), (p.clone(), ty, b));
    x.event_io("레지스트리", &p, show, a, n, 0);
    Ok(0)
}
pub fn text(b: &[u8]) -> String {
    let v: Vec<u16> = b.chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).take_while(|c| *c != 0).collect();
    String::from_utf16_lossy(&v)
}
fn query_value<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = value_path::<W>(x, 1)? else { return Ok(6) };
    let Some((_, ty, mut b)) = x.k.reg.get(&p.to_lowercase()).cloned() else { return Ok(2) };
    if is_text(ty) && !W {
        b = b.chunks_exact(2).map(|c| c[0]).collect();
    }
    let (pt, pd, pn) = (x.a(3)?, x.a(4)?, x.a(5)?);
    if pt != 0 {
        x.put32(pt, ty)?;
    }
    if pn == 0 {
        return Ok(0);
    }
    let cap = x.m.read(pn, 4)?;
    x.put32(pn, b.len() as u32)?;
    if pd == 0 {
        return Ok(0);
    }
    if cap < b.len() as u32 {
        return Ok(234);
    }
    x.put(pd, &b, Origin::Other)?;
    Ok(0)
}
fn delete_value<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = value_path::<W>(x, 1)? else { return Ok(6) };
    let gone = Rc::make_mut(&mut x.k.reg).remove(&p.to_lowercase()).is_some();
    if gone {
        x.event("레지스트리", &p, "지움".into());
    }
    Ok(if gone { 0 } else { 2 })
}
fn delete_key<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = root(x, x.a(0)?) else { return Ok(6) };
    let low = format!("{p}\\{}\\", x.s::<W>(x.a(1)?)?).to_lowercase();
    // 하위 폴더가 있으면 지울 수 없다.
    if x.k.reg.keys().any(|k| k.strip_prefix(&low).is_some_and(|r| r.contains('\\'))) {
        return Ok(5);
    }
    let before = x.k.reg.len();
    Rc::make_mut(&mut x.k.reg).retain(|k, _| !k.starts_with(&low));
    Ok(if x.k.reg.len() < before { 0 } else { 2 })
}
