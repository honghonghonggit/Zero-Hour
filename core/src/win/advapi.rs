use super::*;
use crate::apis;
use crate::mem::{loc, VALUES};
use std::collections::BTreeMap;
use std::rc::Rc;

pub const ADVAPI32: &[Api] = apis! { "advapi32.dll";
    RegOpenKeyExA 5 |x| open_key::<false>(x, 4, false);
    RegOpenKeyExW 5 |x| open_key::<true>(x, 4, false);
    RegCreateKeyExA 9 |x| open_key::<false>(x, 7, true);
    RegCreateKeyExW 9 |x| open_key::<true>(x, 7, true);
    RegCloseKey 1 |x| { let h = x.a(0)?; Rc::make_mut(&mut x.k.handles).remove(&h); Ok(0) };
    RegSetValueExA 6 set_value::<false>;
    RegSetValueA 5 set_default::<false>;
    RegSetValueW 5 set_default::<true>;
    RegQueryValueA 4 query_default::<false>;
    RegQueryValueW 4 query_default::<true>;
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

pub const REG_MORE: &[Api] = apis! { "advapi32.dll";
    RegOpenKeyA 3 |x| open_key::<false>(x, 2, false);
    RegOpenKeyW 3 |x| open_key::<true>(x, 2, false);
    RegCreateKeyA 3 |x| open_key::<false>(x, 2, true);
    RegCreateKeyW 3 |x| open_key::<true>(x, 2, true);
    RegOpenCurrentUser 2 |x| { let h = x.k.open(Handle::Key("HKCU".into())); x.put32(x.a(1)?, h)?; Ok(0) };
    RegEnumKeyExA 8 enum_key::<false>;
    RegEnumKeyExW 8 enum_key::<true>;
    RegEnumKeyA 4 |x| { let v = subkeys(x)?; let i = x.a(1)? as usize; let Some(s) = v.get(i) else { return Ok(259) }; Ok(if x.out_s::<false>(x.a(2)?, x.a(3)?, s)? >= x.a(3)? { 234 } else { 0 }) };
    RegEnumKeyW 4 |x| { let v = subkeys(x)?; let i = x.a(1)? as usize; let Some(s) = v.get(i) else { return Ok(259) }; Ok(if x.out_s::<true>(x.a(2)?, x.a(3)?, s)? >= x.a(3)? { 234 } else { 0 }) };
    RegEnumValueA 8 enum_value::<false>;
    RegEnumValueW 8 enum_value::<true>;
    RegQueryInfoKeyA 12 key_info;
    RegQueryInfoKeyW 12 key_info;
    RegFlushKey 1 |_| Ok(0);
    RegConnectRegistryW 3 |_| Ok(53);
    RegLoadKeyW 3 |_| Ok(1314);
    RegUnLoadKeyW 2 |_| Ok(1314);
    RegSaveKeyW 3 |_| Ok(1314);
    RegRestoreKeyW 3 |_| Ok(1314);
};

/// 바로 아래 폴더 이름들
fn subkeys(x: &Ctx) -> Result<Vec<String>, Stop> {
    let Some(p) = root(x, x.a(0)?) else { return Ok(vec![]) };
    let low = p.to_lowercase() + "\\";
    let mut v: Vec<String> = vec![];
    for (k, (path, ..)) in x.k.reg.iter() {
        if let Some((s, _)) = k.strip_prefix(&low).and_then(|_| path[low.len()..].split_once('\\')) {
            if !v.iter().any(|o| o.eq_ignore_ascii_case(s)) {
                v.push(s.into());
            }
        }
    }
    Ok(v)
}
/// 바로 아래 값들(이름, 종류, 내용)
fn values(x: &Ctx) -> Result<Vec<(String, u32, Vec<u8>)>, Stop> {
    let Some(p) = root(x, x.a(0)?) else { return Ok(vec![]) };
    let low = p.to_lowercase() + "\\";
    let hit = x.k.reg.iter().filter(|(k, _)| k.strip_prefix(&low).is_some_and(|r| !r.is_empty() && !r.contains('\\')));
    Ok(hit.map(|(_, (path, ty, b))| (path[low.len()..].trim_start_matches('@').into(), *ty, b.clone())).collect())
}
fn enum_key<const W: bool>(x: &mut Ctx) -> R {
    let (v, i, p, n) = (subkeys(x)?, x.a(1)? as usize, x.a(2)?, x.a(3)?);
    let Some(s) = v.get(i) else { return Ok(259) };
    let have = x.m.read(n, 4)?;
    let k = x.out_s::<W>(p, have, s)?;
    if k >= have {
        return Ok(234);
    }
    x.put32(n, k)?;
    Ok(0)
}
fn enum_value<const W: bool>(x: &mut Ctx) -> R {
    let (v, i, p, n) = (values(x)?, x.a(1)? as usize, x.a(2)?, x.a(3)?);
    let Some((s, ty, b)) = v.get(i).cloned() else { return Ok(259) };
    let have = x.m.read(n, 4)?;
    let k = x.out_s::<W>(p, have, &s)?;
    if k >= have {
        return Ok(234);
    }
    x.put32(n, k)?;
    let p = format!("{}\\{}", root(x, x.a(0)?).unwrap_or_default(), if s.is_empty() { "@" } else { &s });
    give::<W>(x, 5, ty, b, &p)
}
fn key_info(x: &mut Ctx) -> R {
    let (k, v) = (subkeys(x)?, values(x)?);
    let max = |i: &mut dyn Iterator<Item = usize>| i.max().unwrap_or(0) as u32;
    let long = max(&mut k.iter().map(|s| s.chars().count()));
    let name = max(&mut v.iter().map(|s| s.0.chars().count()));
    let data = max(&mut v.iter().map(|s| s.2.len()));
    for (i, n) in [(4, k.len() as u32), (5, long), (6, 0), (7, v.len() as u32), (8, name), (9, data), (10, 0)] {
        let p = x.a(i)?;
        if p != 0 {
            x.put32(p, n)?;
        }
    }
    if x.a(11)? != 0 {
        x.put(x.a(11)?, &START.to_le_bytes(), Origin::Other)?;
    }
    Ok(0)
}

pub const BCRYPT: &[Api] = apis! { "bcrypt.dll";
    BCryptGenRandom 4 |x| { let (p, n) = (x.a(1)?, x.a(2)?); random(x, p, n)?; Ok(0) };
};

pub fn random(x: &mut Ctx, p: u32, n: u32) -> Result<(), Stop> {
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

/// 막 설치한 윈도우에 이미 들어 있는 값. 설치 프로그램은 프로그램 폴더의 자리를 여기서 읽는다.
pub fn factory() -> BTreeMap<String, (String, u32, Vec<u8>)> {
    const WIN: &str = "HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\";
    const NT: &str = "HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\";
    const USER: &str = "HKCU\\Software\\Microsoft\\Windows\\CurrentVersion\\";
    let mut out = BTreeMap::new();
    let mut put = |dir: &str, name: &str, v: &str| {
        let p = format!("{dir}{name}");
        let b = if name.is_empty() { vec![] } else { v.encode_utf16().chain([0]).flat_map(u16::to_le_bytes).collect() };
        out.insert(p.to_lowercase(), (p, u32::from(!name.is_empty()), b));
    };
    put(WIN, "ProgramFilesDir", "C:\\Program Files");
    put(WIN, "CommonFilesDir", "C:\\Program Files\\Common Files");
    put(NT, "ProductName", "Windows 7 Professional");
    put(NT, "CurrentVersion", "6.1");
    put(NT, "CurrentBuild", "7601");
    put(NT, "CurrentBuildNumber", "7601");
    put(NT, "CSDVersion", "Service Pack 1");
    put(NT, "SystemRoot", "C:\\Windows");
    for (n, v) in [("AppData", "AppData"), ("Local AppData", "AppData"), ("Desktop", "Desktop"), ("Personal", "Documents"), ("My Pictures", "Photos")] {
        put(&format!("{USER}Explorer\\Shell Folders\\"), n, &format!("C:\\Zero-Hour\\{v}"));
    }
    for d in ["Run\\", "RunOnce\\", "Uninstall\\"] {
        put(&format!("{WIN}{d}"), "", "");
        put(&format!("{USER}{d}"), "", "");
    }
    out
}
fn root(x: &Ctx, h: u32) -> Option<String> {
    Some(match h {
        0x8000_0000 => "HKCR".into(),
        0x8000_0001 => "HKCU".into(),
        0x8000_0002 => "HKLM".into(),
        0x8000_0003 => "HKU".into(),
        _ => match x.k.hnd(h) {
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
    if create && out == 7 && x.a(8)? != 0 {
        x.put32(x.a(8)?, if exists { 2 } else { 1 })?;
    }
    Ok(0)
}
fn value_path<const W: bool>(x: &Ctx, i: u32) -> Result<Option<String>, Stop> {
    let Some(p) = root(x, x.a(0)?) else { return Ok(None) };
    let a = x.a(i)?;
    Ok(Some(format!("{p}\\{}", if a == 0 { "@".into() } else { x.s::<W>(a)? })))
}
/// 이름 없는 값 하나만 다루던 옛 함수들. 하위 자리의 "@"를 쓴다.
fn default_path<const W: bool>(x: &Ctx) -> Result<Option<String>, Stop> {
    let (Some(p), sub) = (root(x, x.a(0)?), x.a(1)?) else { return Ok(None) };
    let s = if sub == 0 { String::new() } else { x.s::<W>(sub)? };
    Ok(Some(if s.is_empty() { format!("{p}\\@") } else { format!("{p}\\{}\\@", s.trim_matches('\\')) }))
}
fn set_default<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = default_path::<W>(x)? else { return Ok(6) };
    let v = x.s::<W>(x.a(3)?)?;
    let b: Vec<u8> = v.encode_utf16().chain([0]).flat_map(|c| c.to_le_bytes()).collect();
    Rc::make_mut(&mut x.k.reg).insert(p.to_lowercase(), (p.clone(), 1, b));
    x.event("레지스트리", &p, v);
    Ok(0)
}
fn query_default<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = default_path::<W>(x)? else { return Ok(6) };
    let Some((_, _, b)) = x.k.reg.get(&p.to_lowercase()).cloned() else { return Ok(2) };
    let (to, pn) = (x.a(2)?, x.a(3)?);
    let s = text(&b);
    let need = (s.encode_utf16().count() as u32 + 1) * if W { 2 } else { 1 };
    let have = if pn == 0 { 0 } else { x.m.read(pn, 4)? };
    if pn != 0 {
        x.put32(pn, need)?;
    }
    if to != 0 {
        if have < need {
            return Ok(234);
        }
        x.out_s::<W>(to, have, &s)?;
    }
    Ok(0)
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
    // 레지스트리에 숨겨 둔 열쇠도 따라갈 수 있게, 값이 어디서 왔는지 남긴다.
    let at = x.k.next_value;
    x.k.next_value += b.len() as u32;
    Rc::make_mut(&mut x.k.reg_at).insert(p.to_lowercase(), at);
    let step = if is_text(ty) && !W { 1 } else { n.max(1) };
    for i in (0..n).step_by(step as usize) {
        let to = if step == 1 { 2 * i } else { i };
        x.sent(loc(VALUES, at + to), step, a + i);
    }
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
    let Some((_, ty, b)) = x.k.reg.get(&p.to_lowercase()).cloned() else { return Ok(2) };
    give::<W>(x, 3, ty, b, &p)
}
/// i번째 인자부터 종류, 내용 자리, 크기 자리가 이어지는 약속
fn give<const W: bool>(x: &mut Ctx, i: u32, ty: u32, mut b: Vec<u8>, path: &str) -> R {
    if is_text(ty) && !W {
        b = b.chunks_exact(2).map(|c| c[0]).collect();
    }
    let (pt, pd, pn) = (x.a(i)?, x.a(i + 1)?, x.a(i + 2)?);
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
    let Some(at) = x.k.reg_at.get(&path.to_lowercase()).copied() else {
        x.put(pd, &b, Origin::Other)?;
        return Ok(0);
    };
    let step = if is_text(ty) && !W { 1 } else { b.len().max(1) };
    for (i, c) in b.chunks(step).enumerate() {
        x.put(pd + (i * step) as u32, c, Origin::Copy(loc(VALUES, at + if step == 1 { 2 * i as u32 } else { 0 })))?;
    }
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
pub fn delete_key<const W: bool>(x: &mut Ctx) -> R {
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
