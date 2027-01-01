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
    RegGetValueA 7 get_value::<false>;
    RegGetValueW 7 get_value::<true>;
    RegGetKeySecurity 4 |_| Ok(5);
    RegSetKeySecurity 3 |_| Ok(0);
    RegDeleteKeyA 2 delete_key::<false>;
    RegDeleteKeyW 2 delete_key::<true>;
    RegDeleteValueA 2 delete_value::<false>;
    RegDeleteValueW 2 delete_value::<true>;
    GetUserNameA 2 user_name::<false>;
    GetUserNameW 2 user_name::<true>;
};

pub const REG_MORE: &[Api] = apis! { "advapi32.dll";
    RegOpenKeyA 3 |x| open_key::<false>(x, 2, false);
    RegOpenKeyW 3 |x| open_key::<true>(x, 2, false);
    RegCreateKeyA 3 |x| open_key::<false>(x, 2, true);
    RegCreateKeyW 3 |x| open_key::<true>(x, 2, true);
    RegOpenCurrentUser 2 |x| { let h = x.k.open(Handle::Key("HKCU".into())); x.put_ptr(x.a(1)?, h)?; Ok(0) };
    RegEnumKeyExA 8 enum_key::<false>;
    RegEnumKeyExW 8 enum_key::<true>;
    RegEnumKeyA 4 |x| { let v = subkeys(x)?; let i = x.a(1)? as usize; let Some(s) = v.get(i) else { return Ok(259) }; Ok(if x.out_s::<false>(x.a(2)?, x.a(3)?, s)? >= x.a(3)? { 234 } else { 0 }) };
    RegEnumKeyW 4 |x| { let v = subkeys(x)?; let i = x.a(1)? as usize; let Some(s) = v.get(i) else { return Ok(259) }; Ok(if x.out_s::<true>(x.a(2)?, x.a(3)?, s)? >= x.a(3)? { 234 } else { 0 }) };
    RegEnumValueA 8 enum_value::<false>;
    RegEnumValueW 8 enum_value::<true>;
    RegQueryInfoKeyA 12 key_info;
    RegQueryInfoKeyW 12 key_info;
    RegFlushKey 1 |_| Ok(0);
    RegConnectRegistryW 3 connect::<true>;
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

pub fn random(x: &mut Ctx, p: u32, n: u32) -> Result<(), Stop> {
    let b = x.k.random(n.min(1 << 20) as usize);
    x.put(p, &b, Origin::Random)?;
    x.event_io("난수", "", format!("{n}바이트"), p, n, 0);
    Ok(())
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

/// 윈도우 10이 깔린 PC로 바꾼다.
pub fn upgrade(k: &mut Kernel) {
    const NT: &str = "HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\";
    let reg = Rc::make_mut(&mut k.reg);
    for (n, v) in [("ProductName", "Windows 10 Pro"), ("CurrentVersion", "6.3"), ("CurrentBuild", "19045"), ("CurrentBuildNumber", "19045"), ("ReleaseId", "2009"), ("DisplayVersion", "22H2")] {
        let p = format!("{NT}{n}");
        reg.insert(p.to_lowercase(), (p, 1, v.encode_utf16().chain([0]).flat_map(u16::to_le_bytes).collect()));
    }
    reg.remove(&format!("{NT}CSDVersion").to_lowercase());
}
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
    put("HKLM\\HARDWARE\\DESCRIPTION\\System\\", "SystemBiosVersion", "ZERO   - 1");
    put("HKLM\\HARDWARE\\DESCRIPTION\\System\\", "VideoBiosVersion", "Version 1.0");
    put(NT, "ProductName", "Windows 7 Professional");
    put(NT, "CurrentVersion", "6.1");
    put(NT, "CurrentBuild", "7601");
    put(NT, "CurrentBuildNumber", "7601");
    put(NT, "CSDVersion", "Service Pack 1");
    put(NT, "SystemRoot", "C:\\Windows");
    // 깔려 있는 .NET. 프로그램이 켜지자마자 "있는가"를 여기서 확인하고, 없으면 받으라는 안내만 띄우고 끝난다
    const NDP: &str = "HKLM\\SOFTWARE\\Microsoft\\NET Framework Setup\\NDP\\";
    for (v, n) in [("v2.0.50727", "2.0.50727.4927"), ("v3.0", "3.0.30729.4926"), ("v3.5", "3.5.30729.4926"), ("v4\\Full", "4.8.03761"), ("v4\\Client", "4.8.03761")] {
        put(&format!("{NDP}{v}\\"), "Version", n);
    }
    put("HKLM\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI\\Background\\", "", "");
    // 시간대. 이름표(TZI)는 분 단위 차이 셋과 여름 시간의 시작과 끝이다. 한국은 여름 시간이 없다.
    const ZONES: [(&str, &str, i32); 2] = [("Korea Standard Time", "(UTC+09:00) Seoul", -540), ("UTC", "(UTC) Coordinated Universal Time", 0)];
    for (n, show, _) in ZONES {
        let dir = format!("{NT}Time Zones\\{n}\\");
        for (k, v) in [("Display", show), ("Std", n), ("Dlt", n), ("TZI", "")] {
            put(&dir, k, v);
        }
    }
    put("HKLM\\SYSTEM\\CurrentControlSet\\Control\\TimeZoneInformation\\", "TimeZoneKeyName", "Korea Standard Time");
    put("HKLM\\SYSTEM\\CurrentControlSet\\Control\\TimeZoneInformation\\", "StandardName", "Korea Standard Time");
    for (n, v) in [("AppData", "AppData"), ("Local AppData", "AppData"), ("Desktop", "Desktop"), ("Personal", "Documents"), ("My Pictures", "Photos")] {
        put(&format!("{USER}Explorer\\Shell Folders\\"), n, &format!("C:\\Zero-Hour\\{v}"));
    }
    // 나라와 언어 설정. Tcl로 만든 프로그램은 쓸 말을 여기서 고르고, 칸이 아예 없으면 시작하다 멈춘다. 값은 GetLocaleInfo가 하는 답과 같다.
    const INTL: &str = "HKCU\\Control Panel\\International\\";
    for (n, v) in [
        ("Locale", "00000409"), ("LocaleName", "en-US"), ("sLanguage", "ENU"), ("sCountry", "United States"), ("iCountry", "1"), ("sShortDate", "M/d/yyyy"), ("sLongDate", "dddd, MMMM d, yyyy"),
        ("sTimeFormat", "h:mm:ss tt"), ("sDate", "/"), ("sTime", ":"), ("s1159", "AM"), ("s2359", "PM"), ("sDecimal", "."), ("sThousand", ","), ("sGrouping", "3;0"), ("sList", ","),
        ("sCurrency", "$"), ("sMonDecimalSep", "."), ("sMonThousandSep", ","), ("sMonGrouping", "3;0"), ("sPositiveSign", ""), ("sNegativeSign", "-"), ("sNativeDigits", "0123456789"),
        ("iDigits", "2"), ("iLZero", "1"), ("iCurrDigits", "2"), ("iCurrency", "0"), ("iNegCurr", "0"), ("iNegNumber", "1"), ("iMeasure", "1"), ("iDate", "0"), ("iTime", "0"), ("iTLZero", "0"),
        ("iCalendarType", "1"), ("iFirstDayOfWeek", "6"), ("iFirstWeekOfYear", "0"),
    ] {
        put(INTL, n, v);
    }
    put("HKCU\\Control Panel\\International\\User Profile\\", "Languages", "en-US\0"); // 고른 말의 목록(아래에서 갈래를 7로 바꾼다)
    const DESK: &str = "HKCU\\Control Panel\\Desktop\\";
    for (n, v) in [("DragFullWindows", "1"), ("FontSmoothing", "2"), ("ScreenSaveActive", "0"), ("WheelScrollLines", "3"), ("CursorBlinkRate", "530"), ("MenuShowDelay", "400"), ("Wallpaper", "")] {
        put(DESK, n, v);
    }
    for d in ["Run\\", "RunOnce\\", "Uninstall\\"] {
        put(&format!("{WIN}{d}"), "", "");
        put(&format!("{USER}{d}"), "", "");
    }
    for (n, x) in [("v2.0.50727\\Install", 1u32), ("v2.0.50727\\SP", 2), ("v3.0\\Install", 1), ("v3.0\\SP", 2), ("v3.5\\Install", 1), ("v3.5\\SP", 1), ("v4\\Full\\Install", 1), ("v4\\Full\\Release", 528_049), ("v4\\Client\\Install", 1), ("v4\\Client\\Release", 528_049)] {
        let p = format!("{NDP}{n}");
        out.insert(p.to_lowercase(), (p, 4, x.to_le_bytes().to_vec()));
    }
    if let Some(v) = out.get_mut("hkcu\\control panel\\international\\user profile\\languages") {
        v.1 = 7;
    }
    for (n, _, bias) in ZONES {
        if let Some(v) = out.get_mut(&format!("{NT}Time Zones\\{n}\\TZI").to_lowercase()) {
            (v.1, v.2) = (3, [bias, 0, -60].iter().flat_map(|b| b.to_le_bytes()).chain([0; 32]).collect());
        }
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
    // HKEY_USERS 아래 자기 번호로 들어가면 HKEY_CURRENT_USER와 같은 곳이다
    const ME: &str = "HKU\\S-1-5-21-23112-8230-4645-1000";
    if p.get(..ME.len()).is_some_and(|h| h.eq_ignore_ascii_case(ME)) && !p[ME.len()..].starts_with('_') {
        p = format!("HKCU{}", &p[ME.len()..]);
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
    x.put_ptr(x.a(out)?, h)?;
    if create && out == 7 && x.a(8)? != 0 {
        x.put32(x.a(8)?, if exists { 2 } else { 1 })?;
    }
    Ok(0)
}
fn value_path<const W: bool>(x: &Ctx, i: u32) -> Result<Option<String>, Stop> {
    let Some(p) = root(x, x.a(0)?) else { return Ok(None) };
    let a = x.a(i)?;
    let n = if a == 0 { String::new() } else { x.s::<W>(a)? };
    Ok(Some(format!("{p}\\{}", if n.is_empty() { "@" } else { &n }))) // 이름이 빈 글자여도 "기본값"이다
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
/// %이름%을 환경 변수의 값으로 바꾼다. 없는 이름은 그대로 둔다.
pub fn unfold(x: &Ctx, s: &str) -> String {
    let mut out = String::new();
    let mut rest = s;
    while let Some((a, b)) = rest.split_once('%') {
        out.push_str(a);
        let hit = b.split_once('%').and_then(|(n, r)| x.k.env.iter().find(|e| e.0.eq_ignore_ascii_case(n)).map(|e| (e.1.clone(), r)));
        rest = match hit {
            Some((v, r)) => { out.push_str(&v); r }
            None => { out.push('%'); b }
        };
    }
    out + rest
}
/// 열쇠 열기와 값 읽기를 한 번에 한다. 바라는 종류(flags의 아래 16비트)가 아니면 돌려주지 않는다.
fn get_value<const W: bool>(x: &mut Ctx) -> R {
    let Some(mut p) = root(x, x.a(0)?) else { return Ok(6) };
    for i in [1, 2] {
        let s = if x.a(i)? == 0 { String::new() } else { x.s::<W>(x.a(i)?)? };
        if i == 2 || !s.is_empty() {
            p = format!("{p}\\{}", if i == 1 { s.trim_matches('\\') } else if s.is_empty() { "@" } else { &s });
        }
    }
    let Some((_, ty, b)) = x.k.reg.get(&p.to_lowercase()).cloned() else { return Ok(2) };
    // 값의 종류마다 허락하는 비트. 늘어나는 글자(2)는 펼쳐서 보통 글자(1)로 돌려주는 것이 기본이다
    let want = x.a(3)?;
    let bit = match ty { 0 => 1, 1 | 2 => 2, 3 => 8, 4 => 0x10, 7 => 0x20, 11 => 0x40, _ => 0xffff };
    if want & 0xffff & bit == 0 {
        return Ok(1630);
    }
    let (ty, b) = if ty == 2 && want & 0x1000_0000 == 0 {
        let s = String::from_utf16_lossy(&b.chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect::<Vec<_>>());
        (1, unfold(x, &s).encode_utf16().flat_map(|c| c.to_le_bytes()).collect())
    } else {
        (ty, b)
    };
    give::<W>(x, 4, ty, b, &p)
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
        keep(x, &p);
        x.event("레지스트리", &p, "지움".into());
    }
    Ok(if gone { 0 } else { 2 })
}
/// 안에 든 것의 이름으로만 있던 폴더가, 마지막 하나가 지워질 때 함께 사라지지 않게 표시를 남긴다.
fn keep(x: &mut Ctx, gone: &str) {
    let Some((up, _)) = gone.rsplit_once('\\') else { return };
    let low = up.to_lowercase() + "\\";
    if up.contains('\\') && !x.k.reg.keys().any(|k| k.starts_with(&low)) {
        Rc::make_mut(&mut x.k.reg).insert(low, (up.to_string() + "\\", 0, vec![]));
    }
}
pub fn delete_key<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = root(x, x.a(0)?) else { return Ok(6) };
    let sub = x.s::<W>(x.a(1)?)?;
    // 빈 이름은 손잡이가 가리키는 폴더 자신이다
    let full = if sub.is_empty() { format!("{p}\\") } else { format!("{p}\\{sub}\\") };
    let low = full.to_lowercase();
    // 하위 폴더가 있으면 지울 수 없다.
    if x.k.reg.keys().any(|k| k.strip_prefix(&low).is_some_and(|r| r.contains('\\'))) {
        return Ok(5);
    }
    let before = x.k.reg.len();
    Rc::make_mut(&mut x.k.reg).retain(|k, _| !k.starts_with(&low));
    keep(x, full.trim_end_matches('\\'));
    Ok(if x.k.reg.len() < before { 0 } else { 2 })
}

/// 다른 PC의 레지스트리 열기. 이름이 없거나 자기 이름이면 자기 것이고, 그 밖의 PC는 없다.
pub fn connect<const W: bool>(x: &mut Ctx) -> R {
    let (name, key, out) = (x.a(0)?, x.a(1)?, x.a(2)?);
    let name = if name == 0 { String::new() } else { x.s::<W>(name)? };
    if !matches!(name.trim_start_matches('\\').to_uppercase().as_str(), "" | "ZERO-HOUR") {
        return Ok(53);
    }
    x.put_cell(out, x.k.widen(key))?;
    Ok(0)
}
