//! 큰 축은 아니지만 진짜 프로그램이 자주 부르는 것들: 권한, 인터넷, COM, 셸, 소리.
//! 가짜 PC에 없는 장치는 "없다"고 답하고, 인터넷은 시도만 기록하고 이어 주지 않는다.
use super::kernel::*;
use super::*;
use crate::apis;
use std::rc::Rc;

/// S-1-5-21-…-1000. 가짜 PC의 사용자
const SID: [u32; 7] = [0x0000_0501, 0x0500_0000, 21, 0x5a48, 0x2026, 0x1225, 1000];
const NO_CLASS: u32 = 0x8004_0154;
/// 토큰이라는 손잡이
pub const TOKEN: u32 = 0x5a48_0004;

pub const TOKENS: &[Api] = apis! { "advapi32.dll";
    OpenProcessToken 3 |x| { x.put_ptr(x.a(2)?, TOKEN)?; Ok(TRUE) };
    OpenThreadToken 4 |x| Ok(x.err(1008));
    ImpersonateSelf 1 |_| Ok(TRUE);
    RevertToSelf 0 |_| Ok(TRUE);
    LookupPrivilegeValueA 3 |x| { x.put(x.a(2)?, &20u64.to_le_bytes(), Origin::Other)?; Ok(TRUE) };
    LookupPrivilegeValueW 3 |x| { x.put(x.a(2)?, &20u64.to_le_bytes(), Origin::Other)?; Ok(TRUE) };
    // 관리자가 아니면 권한은 켜지지 않는다. 이때 진짜 윈도우도 성공이라고 하면서 오류 1300을 남긴다.
    AdjustTokenPrivileges 6 |x| { let e = if x.k.admin { 0 } else { 1300 }; x.err(e); Ok(TRUE) };
    GetTokenInformation 5 token_info;
    CheckTokenMembership 3 |x| { x.put32(x.a(2)?, x.k.admin as u32)?; Ok(TRUE) };
    IsValidSid 1 |x| { let a = x.a(0)?; Ok((a != 0 && x.m.read(a, 1)? == 1) as u32) };
    GetLengthSid 1 |x| Ok(8 + 4 * x.m.read(x.a(0)? + 1, 1)?);
    GetSidLengthRequired 1 |x| Ok(8 + 4 * (x.a(0)? & 255));
    GetSidIdentifierAuthority 1 |x| Ok(x.a(0)? + 2);
    GetSidSubAuthority 2 |x| Ok(x.a(0)? + 8 + 4 * x.a(1)?);
    GetSidSubAuthorityCount 1 |x| Ok(x.a(0)? + 1);
    EqualSid 2 |x| { let (a, b) = (x.a(0)?, x.a(1)?); let n = 8 + 4 * x.m.read(a + 1, 1)?; Ok((x.m.read_bytes(a, n)? == x.m.read_bytes(b, n)?) as u32) };
    CopySid 3 |x| { let (n, to, s) = (x.a(0)?, x.a(1)?, x.a(2)?); let k = 8 + 4 * x.m.read(s + 1, 1)?; if n < k { return Ok(x.err(122)); } let b = x.m.read_bytes(s, k)?; x.put(to, &b, Origin::Copy(x.m.at(s)))?; Ok(TRUE) };
    IsWellKnownSid 2 |_| Ok(FALSE);
    AllocateAndInitializeSid 11 |x| { let (auth, n) = (x.a(0)?, x.a(1)? & 255); let mut b = vec![1, n as u8]; b.extend(x.m.read_bytes(auth, 6)?); for i in 0..n.min(8) { b.extend(x.a(2 + i)?.to_le_bytes()); } let p = alloc(x, b.len() as u32, false)?; x.put(p, &b, Origin::Other)?; x.put_ptr(x.a(10)?, p)?; Ok(TRUE) };
    FreeSid 1 |x| { let a = x.a(0)?; x.k.heap.free(a); Ok(0) };
    LookupAccountSidA 7 account::<false>;
    LookupAccountSidW 7 account::<true>;
    ConvertSidToStringSidW 2 |x| { let p = text_w(x, "S-1-5-21-23112-8230-4645-1000")?; x.put_ptr(x.a(1)?, p)?; Ok(TRUE) };
    // 파일 주인과 접근 목록은 흉내 내지 않는다.
    GetNamedSecurityInfoW 8 |_| Ok(5);
    GetSecurityInfo 8 |_| Ok(5);
    SetNamedSecurityInfoW 7 |_| Ok(5);
    GetFileSecurityA 5 |x| Ok(x.err(5));
    GetFileSecurityW 5 |x| Ok(x.err(5));
    SetFileSecurityW 3 |x| Ok(x.err(5));
    GetKernelObjectSecurity 5 |x| Ok(x.err(5));
    GetSecurityDescriptorLength 1 |_| Ok(20);
    ConvertStringSecurityDescriptorToSecurityDescriptorW 4 blank_security;
    ConvertStringSecurityDescriptorToSecurityDescriptorA 4 blank_security;
    InitializeSecurityDescriptor 2 |x| { x.put(x.a(0)?, &[1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0], Origin::Other)?; Ok(TRUE) };
    SetSecurityDescriptorDacl 4 |_| Ok(TRUE);
    GetSecurityDescriptorDacl 4 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    MapGenericMask 2 |_| Ok(0);
    AccessCheck 8 |x| Ok(x.err(5));
    GetInheritanceSourceW 10 |_| Ok(5);
    FreeInheritedFromArray 3 |_| Ok(0);
    GetEffectiveRightsFromAclW 3 |_| Ok(5);
    BuildTrusteeWithSidW 2 |_| Ok(0);
    // 사건 기록장은 비어 있다.
    OpenEventLogW 2 |x| Ok(x.k.open(Handle::Crypt));
    OpenBackupEventLogW 2 |x| Ok(x.err(2));
    CloseEventLog 1 |_| Ok(TRUE);
    GetNumberOfEventLogRecords 2 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    GetOldestEventLogRecord 2 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    ReadEventLogW 7 |x| Ok(x.err(38));
    ClearEventLogW 2 |_| Ok(TRUE);
    BackupEventLogW 2 |x| Ok(x.err(5));
    RegisterEventSourceA 2 |x| Ok(x.k.open(Handle::Crypt));
    RegisterEventSourceW 2 |x| Ok(x.k.open(Handle::Crypt));
    DeregisterEventSource 1 |_| Ok(TRUE);
    ReportEventA 9 |_| Ok(TRUE);
    ReportEventW 9 |_| Ok(TRUE);
    // 서비스도 없다.
    OpenSCManagerA 3 |x| Ok(x.err(5));
    OpenSCManagerW 3 |x| Ok(x.err(5));
    StartServiceCtrlDispatcherA 1 |x| Ok(x.err(1063));
    StartServiceCtrlDispatcherW 1 |x| Ok(x.err(1063));
    IsTextUnicode 3 is_unicode;
    SystemFunction040 3 |_| Ok(0);
    SystemFunction041 3 |_| Ok(0);
};

/// 번호(SID)의 이름과 컴퓨터 이름. 자리가 모자라면 둘 다 얼마나 필요한지 적어 준다.
fn account<const W: bool>(x: &mut Ctx) -> R {
    let mut short = false;
    for (i, s) in [(2, "visitor"), (4, COMPUTER)] {
        let (p, c) = (x.a(i)?, x.a(i + 1)?);
        let have = x.m.read(c, 4)?;
        let n = x.out_s::<W>(p, have, s)?;
        x.put32(c, n)?;
        short |= n >= have;
    }
    if short {
        return Ok(x.err(122));
    }
    x.put32(x.a(6)?, 1)?;
    Ok(TRUE)
}
pub fn token_info(x: &mut Ctx) -> R {
    let (class, p, n, need) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
    let mut b = vec![];
    match class {
        1 | 4 => {
            // 번호(SID)는 앞의 칸들 바로 뒤에 놓는다. 1번(TOKEN_USER)에는 성질 한 칸이 더 있다
            let head = if class == 1 { 2 } else { 1 } * x.k.cell();
            b.extend(x.k.cell_bytes(p + head));
            b.resize(head as usize, 0);
            b.extend(SID.iter().flat_map(|v| v.to_le_bytes()));
        }
        5 => {
            // 사용자가 속한 으뜸 무리(Domain Users에 해당하는 513번)
            b.extend(x.k.cell_bytes(p + x.k.cell()));
            let mut sid = SID.to_vec();
            *sid.last_mut().unwrap() = 513;
            b.extend(sid.iter().flat_map(|v| v.to_le_bytes()));
        }
        6 => b.extend(x.k.cell_bytes(0)), // 새 물건에 붙일 접근 목록 없음
        8 => b.extend(1u32.to_le_bytes()), // 빌려 온 신분이 아닌 본래 신분
        2 | 3 => b.extend([0; 4]),        // 무리와 권한 없음
        18 => b.extend((1 + x.k.admin as u32).to_le_bytes()), // 권한 상승 방식: 기본, 또는 올린 상태
        20 => b.extend((x.k.admin as u32).to_le_bytes()),
        12 | 26 | 29 => b.extend([0; 4]),
        _ => return Ok(x.err(87)),
    }
    if need != 0 {
        x.put32(need, b.len() as u32)?;
    }
    if (n as usize) < b.len() {
        return Ok(x.err(122));
    }
    x.put(p, &b, Origin::Other)?;
    Ok(TRUE)
}
fn is_unicode(x: &mut Ctx) -> R {
    let (p, n) = (x.a(0)?, x.a(1)?);
    let b = x.m.read_bytes(p, n.min(512))?;
    let zeros = b.iter().skip(1).step_by(2).filter(|c| **c == 0).count();
    Ok((b.starts_with(&[0xff, 0xfe]) || b.len() >= 2 && b.len() % 2 == 0 && zeros * 4 > b.len()) as u32)
}
fn text_w(x: &mut Ctx, s: &str) -> R {
    let b = Ctx::enc::<true>(&format!("{s}\0"));
    let p = alloc(x, b.len() as u32, false)?;
    x.put(p, &b, Origin::Other)?;
    Ok(p)
}

pub const SENSAPI: &[Api] = apis! { "sensapi.dll";
    IsNetworkAlive 1 |x| { x.err(0); Ok(FALSE) };
    IsDestinationReachableW 2 |_| Ok(FALSE);
};
pub const SECUR32: &[Api] = apis! { "secur32.dll";
    QuerySecurityPackageInfoW 2 |_| Ok(0x8009_0305);
    AcquireCredentialsHandleW 9 |_| Ok(0x8009_0305);
    InitializeSecurityContextW 12 |_| Ok(0x8009_0305);
    CompleteAuthToken 2 |_| Ok(0x8009_0302);
    DeleteSecurityContext 1 |_| Ok(0);
    FreeCredentialsHandle 1 |_| Ok(0);
    FreeContextBuffer 1 |_| Ok(0);
    // 도메인에 들지 않은 PC라 "PC이름\\사용자" 꼴(2번)만 있다
    GetUserNameExW 3 |x| {
        if x.a(0)? != 2 { return Ok(x.err(1332)); }
        let (s, c) = (format!("{COMPUTER}\\visitor"), x.a(2)?);
        let have = x.m.read(c, 4)?;
        let n = s.len() as u32;
        if have <= n { x.put32(c, n + 1)?; return Ok(x.err(234)); }
        x.out_s::<true>(x.a(1)?, have, &s)?;
        x.put32(c, n)?;
        Ok(TRUE)
    };
};
pub const CRYPT32: &[Api] = apis! { "crypt32.dll";
    CryptQueryObject 11 |x| Ok(x.err(0x8009_2009));
    CryptMsgGetParam 5 |x| Ok(x.err(87));
    CryptMsgClose 1 |_| Ok(TRUE);
    CertNameToStrW 5 |_| Ok(0);
    CertGetNameStringW 6 |_| Ok(0);
    CertGetCertificateContextProperty 4 |x| Ok(x.err(0x8009_2004));
    CertFindCertificateInStore 6 |x| Ok(x.err(0x8009_2004));
    CertFreeCertificateContext 1 |_| Ok(TRUE);
    CertCloseStore 2 |_| Ok(TRUE);
    CertEnumCertificatesInStore 2 |x| Ok(x.err(0x8009_2004));
    CertAddCertificateContextToStore 4 |x| Ok(x.err(1314));
    CertFindExtension 3 |_| Ok(0);
    CertOpenStore 5 |x| Ok(x.err(2));
};
pub const WINTRUST: &[Api] = apis! { "wintrust.dll"; WinVerifyTrust 3 |_| Ok(0x800b_0100); };
/// 꽂힌 장치 찾기. 가짜 PC에는 꽂힌 것이 없고 새로 꽂히는 일도 없다. 목록은 빈 글자 하나다.
pub const CFGMGR32: &[Api] = apis! { "cfgmgr32.dll";
    CM_Register_Notification 4 |x| { let o = x.a(3)?; if o != 0 { x.put_cell(o, 0x5a48)?; } Ok(0) };
    CM_Unregister_Notification 1 |_| Ok(0);
    CM_Get_Device_Interface_List_SizeW 5 |x| { let o = x.a(0)?; x.put32(o, 1)?; Ok(0) };
    CM_Get_Device_Interface_ListW 5 |x| { let (o, n) = (x.a(2)?, x.a(3)?); if o != 0 && n != 0 { x.put(o, &[0; 2], Origin::Other)?; } Ok(0) };
    CM_Get_Device_ID_List_SizeW 3 |x| { let o = x.a(0)?; x.put32(o, 1)?; Ok(0) };
    CM_Get_Device_ID_ListW 4 |x| { let (o, n) = (x.a(1)?, x.a(2)?); if o != 0 && n != 0 { x.put(o, &[0; 2], Origin::Other)?; } Ok(0) };
};
/// 화면 배율. 이 PC의 화면은 하나고 배율은 100%다.
pub const SHCORE: &[Api] = apis! { "shcore.dll";
    GetDpiForMonitor 4 |x| { let (a, b) = (x.a(2)?, x.a(3)?); if a == 0 || b == 0 { return Ok(0x8007_0057); } x.put32(a, 96)?; x.put32(b, 96)?; Ok(0) };
    SetProcessDpiAwareness 1 |x| Ok(if x.a(0)? > 2 { 0x8007_0057 } else { 0 });
    GetProcessDpiAwareness 2 |x| { let o = x.a(1)?; if o == 0 { return Ok(0x8007_0057); } x.put32(o, 1)?; Ok(0) };
    GetScaleFactorForMonitor 2 |x| { x.put32(x.a(1)?, 100)?; Ok(0) };
    GetScaleFactorForDevice 1 |_| Ok(100);
};
pub const PRNG: &[Api] = apis! { "bcryptprimitives.dll";
    ProcessPrng 2 |x| { let (p, n) = (x.a(0)?, x.a(1)?); advapi::random(x, p, n)?; Ok(TRUE) };
};

// ---- COM과 글자열 ----

pub const OLE32: &[Api] = apis! { "ole32.dll";
    OleInitialize 1 |_| Ok(0);
    OleUninitialize 0 |_| Ok(0);
    CoInitialize 1 |_| Ok(0);
    CoInitializeEx 2 |_| Ok(0);
    CoUninitialize 0 |_| Ok(0);
    CoInitializeSecurity 9 |_| Ok(0);
    CoCreateGuid 1 |x| { let b = x.k.random(16); x.put(x.a(0)?, &b, Origin::Random)?; Ok(0) };
    CoFreeUnusedLibraries 0 |_| Ok(0);
    StgOpenStorage 6 |_| Ok(0x8003_00fb);
    DoDragDrop 4 |_| Ok(0x0004_0101);
};
/// 글자 앞쪽의 숫자를 읽고, 읽은 글자 수를 돌려준다. 십진 글자를 가장 가까운 실수로 바꾸는 일은 본체가 정확하다.
fn number(x: &mut Ctx) -> R {
    let (s, o) = (x.s::<true>(x.a(0)?)?, x.a(1)?);
    let b = s.as_bytes();
    let run = |mut i: usize| {
        while b.get(i).is_some_and(u8::is_ascii_digit) {
            i += 1;
        }
        i
    };
    let from = matches!(b.first(), Some(b'+' | b'-')) as usize;
    let whole = run(from);
    let mut end = if b.get(whole) == Some(&b'.') { run(whole + 1) } else { whole };
    if end - from == (end > whole) as usize {
        return Ok(0);
    }
    if matches!(b.get(end), Some(b'e' | b'E')) {
        let at = end + 1 + matches!(b.get(end + 1), Some(b'+' | b'-')) as usize;
        if run(at) > at {
            end = run(at);
        }
    }
    let v: f64 = s[..end].parse().unwrap_or(0.0);
    x.put(o, &v.to_le_bytes(), Origin::Other)?;
    Ok(end as u32)
}
pub const OLEAUT32: &[Api] = apis! { "oleaut32.dll"; ZhNumber 2 number; };

// ---- 글자의 이름 ----

pub const GETUNAME: &[Api] = apis! { "getuname.dll";
    // 이름표를 통째로 싣는 대신, 규칙으로 말할 수 있는 영문자와 숫자만 이름을 붙인다
    GetUName 2 |x| {
        let c = x.a(0)? & 0xffff;
        let s = match char::from_u32(c) {
            Some(c @ 'A'..='Z') => format!("Latin Capital Letter {c}"),
            Some(c @ 'a'..='z') => format!("Latin Small Letter {}", c.to_ascii_uppercase()),
            Some(c @ '0'..='9') => format!("Digit {}", ["Zero", "One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine"][c as usize - 48]),
            Some(' ') => "Space".into(),
            _ => format!("U+{c:04X}"),
        };
        x.out_s::<true>(x.a(1)?, 256, &s)?;
        Ok(s.len() as u32)
    };
};

/// 누가 무엇을 할 수 있는지는 따지지 않는 PC다. 글로 적은 규칙은 "제한 없음"으로 바꿔 준다.
fn blank_security(x: &mut Ctx) -> R {
    let p = alloc(x, 20, true)?;
    x.put(p, &[1, 0, 4, 0x80], Origin::Other)?;
    x.put_ptr(x.a(2)?, p)?;
    if x.a(3)? != 0 {
        x.put32(x.a(3)?, 20)?;
    }
    Ok(TRUE)
}

// ---- 셸과 장치 ----

pub const SHELL_MORE: &[Api] = apis! { "shell32.dll";
    CommandLineToArgvW 2 argv;
    DragAcceptFiles 2 |_| Ok(0);
    DragQueryFileW 4 |_| Ok(0);
    DragQueryPoint 2 |_| Ok(0);
    DragFinish 1 |_| Ok(0);
    SHAddToRecentDocs 2 |_| Ok(0);
    Shell_NotifyIconA 2 |_| Ok(TRUE);
    Shell_NotifyIconW 2 |_| Ok(TRUE);
    SHAppBarMessage 2 |_| Ok(0);
    SHChangeNotify 4 |_| Ok(0);
    SHCreateDirectoryExW 3 |x| { let p = x.path::<true>(x.a(1)?)?; x.k.mkdirs(&p); Ok(0) };
    SHGetSpecialFolderPathA 4 |x| special::<false>(x);
    SHGetSpecialFolderPathW 4 |x| special::<true>(x);
    IsUserAnAdmin 0 |x| Ok(x.k.admin as u32);
    SHEmptyRecycleBinW 3 |x| { x.event("휴지통 비우기", "", String::new()); Ok(0) };
    SHFileOperationA 1 file_op::<false>;
    SHFileOperationW 1 file_op::<true>;
};
fn special<const W: bool>(x: &mut Ctx) -> R {
    let p = user::folder_name(x.a(2)?);
    x.out_s::<W>(x.a(1)?, 260, p)?;
    Ok(TRUE)
}
fn argv(x: &mut Ctx) -> R {
    let (s, out) = (x.s::<true>(x.a(0)?)?, x.a(1)?);
    let s: Vec<char> = s.chars().collect();
    let (mut v, mut i) = (vec![], 0);
    if s.is_empty() {
        v.push(x.k.modules[0].path.clone());
    } else {
        // 첫 번째(프로그램 이름)는 따옴표만 보고 자른다.
        let end = if s[0] == '"' { i = 1; '"' } else { ' ' };
        let n = s[i..].iter().position(|c| *c == end || end == ' ' && *c == '\t').map_or(s.len(), |p| p + i);
        v.push(s[i..n].iter().collect());
        i = n + 1;
    }
    let (mut cur, mut quote, mut any) = (String::new(), false, false);
    while i < s.len() {
        let c = s[i];
        if c == '\\' {
            let n = s[i..].iter().take_while(|c| **c == '\\').count();
            any = true;
            i += n;
            if s.get(i) == Some(&'"') {
                cur.extend(std::iter::repeat_n('\\', n / 2));
                if n % 2 == 1 {
                    cur.push('"');
                    i += 1;
                }
            } else {
                cur.extend(std::iter::repeat_n('\\', n));
            }
            continue;
        }
        if c == '"' {
            if quote && s.get(i + 1) == Some(&'"') {
                cur.push('"');
                i += 1;
            }
            quote = !quote;
            any = true;
        } else if (c == ' ' || c == '\t') && !quote {
            if any {
                v.push(std::mem::take(&mut cur));
            }
            any = false;
        } else {
            cur.push(c);
            any = true;
        }
        i += 1;
    }
    if any {
        v.push(cur);
    }
    let head = x.k.cell() * (v.len() as u32 + 1);
    let all: Vec<Vec<u8>> = v.iter().map(|s| Ctx::enc::<true>(&format!("{s}\0"))).collect();
    let p = alloc(x, head + all.iter().map(|b| b.len() as u32).sum::<u32>(), true)?;
    let mut at = p + head;
    for (i, b) in all.iter().enumerate() {
        x.put_ptr(p + x.k.cell() * i as u32, at)?;
        x.put(at, b, Origin::Other)?;
        at += b.len() as u32;
    }
    x.put32(out, v.len() as u32)?;
    Ok(p)
}
/// 탐색기식 파일 작업. 이름 여러 개가 널로 이어지고 널 둘로 끝난다.
fn file_op<const W: bool>(x: &mut Ctx) -> R {
    let s = x.a(0)?;
    let v = x.look(s, "pdpp")?;
    let (op, from, to) = (v[1], v[2], v[3]);
    let list = |x: &Ctx, mut a: u32| -> Result<Vec<String>, Stop> {
        let mut v = vec![];
        while a != 0 {
            let t = x.s::<W>(a)?;
            if t.is_empty() {
                break;
            }
            a += (t.encode_utf16().count() as u32 + 1) * if W { 2 } else { 1 };
            v.push(x.k.full(&t));
        }
        Ok(v)
    };
    let (from, to) = (list(x, from)?, if op == 3 { vec![] } else { list(x, to)? });
    for (i, p) in from.iter().enumerate() {
        let Some(f) = x.k.file(p).cloned() else { return Ok(2) };
        let low = p.to_lowercase();
        let all: Vec<String> = x.k.fs.keys().filter(|k| **k == low || k.starts_with(&format!("{low}\\"))).cloned().collect();
        let dest = to.get(i).or(to.first()).map(|t| if x.k.is_dir(t) && op != 4 { format!("{t}\\{}", base(p)) } else { t.clone() });
        for k in all {
            let f = x.k.fs[&k].clone();
            if op != 2 && x.guarded(&k, if op == 3 { "지우기를 막음" } else { "이름 바꾸기를 막음" }) {
                return Ok(5);
            }
            if let Some(d) = &dest {
                let q = format!("{d}{}", &f.path[p.len()..]);
                if x.guarded(&q.to_lowercase(), "갈아치우기를 막음") {
                    return Ok(5);
                }
                let n = x.n;
                x.k.create(&q, f.data.to_vec(), f.attr, n);
                x.event(if op == 2 { "복사" } else { "이름 바꾸기" }, &f.path, q);
            }
            if op != 2 {
                Rc::make_mut(&mut x.k.fs).remove(&k);
            }
        }
        if op == 3 {
            x.event("지우기", &f.path, String::new());
        }
    }
    // 도중에 그만두었는가. 32비트의 이 구조체는 칸 사이를 띄우지 않는다
    x.put32(s + x.k.pick((18, 36)), 0)?;
    Ok(0)
}

/// 사용자 폴더를 적어 준다. 자리가 모자라면 필요한 글자 수를 알린다.
fn known_dir<const W: bool>(x: &mut Ctx, i: u32, dir: &str) -> R {
    let (to, c) = (x.a(i)?, x.a(i + 1)?);
    if c == 0 {
        return Ok(x.err(87));
    }
    let have = x.m.read(c, 4)?;
    let need = dir.len() as u32 + 1;
    x.put32(c, need)?;
    if to == 0 || have < need {
        return Ok(x.err(122));
    }
    x.out_s::<W>(to, have, dir)?;
    Ok(TRUE)
}
pub const USERENV: &[Api] = apis! { "userenv.dll";
    ExpandEnvironmentStringsForUserW 4 |x| {
        let s = x.s::<true>(x.a(1)?)?;
        let out = super::advapi::unfold(x, &s);
        let have = x.a(3)?;
        let n = x.out_s::<true>(x.a(2)?, have, &out)?;
        Ok(if n >= have { x.err(122) } else { TRUE })
    };
    GetUserProfileDirectoryW 3 |x| known_dir::<true>(x, 1, "C:\\Zero-Hour");
    GetUserProfileDirectoryA 3 |x| known_dir::<false>(x, 1, "C:\\Zero-Hour");
    GetAllUsersProfileDirectoryW 2 |x| known_dir::<true>(x, 0, "C:\\ProgramData");
    GetAllUsersProfileDirectoryA 2 |x| known_dir::<false>(x, 0, "C:\\ProgramData");
    GetProfilesDirectoryW 2 |x| known_dir::<true>(x, 0, "C:\\Users");
    GetProfilesDirectoryA 2 |x| known_dir::<false>(x, 0, "C:\\Users");
    GetDefaultUserProfileDirectoryW 2 |x| known_dir::<true>(x, 0, "C:\\Users\\Default");
    GetDefaultUserProfileDirectoryA 2 |x| known_dir::<false>(x, 0, "C:\\Users\\Default");
    GetProfileType 1 |x| { x.put32(x.a(0)?, 0)?; Ok(TRUE) };
    CreateEnvironmentBlock 3 |x| { let to = x.a(0)?; let b = super::os::env_block::<true>(x)?; x.put_ptr(to, b)?; Ok(TRUE) };
    DestroyEnvironmentBlock 1 |_| Ok(TRUE);
};
/// 소리 장치는 없다(MMSYSERR_NODRIVER 6, BADDEVICEID 2).
pub const WINMM: &[Api] = apis! { "winmm.dll";
    timeGetTime 0 |x| { x.ret_from = Origin::Clock; Ok(x.ms() as u32 + 600_000) };
    timeBeginPeriod 1 |_| Ok(0);
    timeEndPeriod 1 |_| Ok(0);
    waveOutGetErrorTextA 3 |x| { x.out_s::<false>(x.a(1)?, x.a(2)?, "There is no driver installed on your system.")?; Ok(0) };
    waveOutGetErrorTextW 3 |x| { x.out_s::<true>(x.a(1)?, x.a(2)?, "There is no driver installed on your system.")?; Ok(0) };
    timeGetDevCaps 2 |x| { x.put32(x.a(0)?, 1)?; x.put32(x.a(0)? + 4, 1_000_000)?; Ok(0) };
    PlaySoundA 3 |_| Ok(TRUE);
    PlaySoundW 3 |_| Ok(TRUE);
    sndPlaySoundA 2 |_| Ok(TRUE);
    sndPlaySoundW 2 |_| Ok(TRUE);
    mciSendStringA 4 |_| Ok(263);
    mciSendStringW 4 |_| Ok(263);
    mciSendCommandA 4 |_| Ok(263);
    mciSendCommandW 4 |_| Ok(263);
    waveOutGetNumDevs 0 |_| Ok(0);
    waveOutGetDevCapsA 3 |_| Ok(2);
    waveOutGetDevCapsW 3 |_| Ok(2);
    waveOutOpen 6 |_| Ok(2);
    waveOutClose 1 |_| Ok(5);
    waveOutWrite 3 |_| Ok(5);
    waveOutPause 1 |_| Ok(5);
    waveOutRestart 1 |_| Ok(5);
    waveOutReset 1 |_| Ok(5);
    mciGetErrorStringA 3 |x| { x.out_s::<false>(x.a(1)?, x.a(2)?, "The MCI device is not available.")?; Ok(TRUE) };
    mciGetErrorStringW 3 |x| { x.out_s::<true>(x.a(1)?, x.a(2)?, "The MCI device is not available.")?; Ok(TRUE) };
    waveOutSetVolume 2 |_| Ok(5);
    waveOutGetPosition 3 |_| Ok(5);
    waveOutPrepareHeader 3 |_| Ok(5);
    waveOutUnprepareHeader 3 |_| Ok(5);
    waveInGetNumDevs 0 |_| Ok(0);
    waveInGetDevCapsW 3 |_| Ok(2);
    waveInOpen 6 |_| Ok(2);
    waveInClose 1 |_| Ok(5);
    waveInStart 1 |_| Ok(5);
    waveInStop 1 |_| Ok(5);
    waveInReset 1 |_| Ok(5);
    waveInAddBuffer 3 |_| Ok(5);
    waveInPrepareHeader 3 |_| Ok(5);
    waveInUnprepareHeader 3 |_| Ok(5);
    midiOutGetNumDevs 0 |_| Ok(0);
    midiOutOpen 5 |_| Ok(2);
    mixerGetNumDevs 0 |_| Ok(0);
    joyGetNumDevs 0 |_| Ok(0);
    joyGetPos 2 |_| Ok(6);
    joyGetPosEx 2 |_| Ok(6);
};
pub const MSACM: &[Api] = apis! { "msacm32.dll";
    acmStreamOpen 8 |_| Ok(512);
    acmStreamClose 2 |_| Ok(5);
    acmStreamSize 4 |_| Ok(5);
    acmStreamConvert 3 |_| Ok(5);
    acmStreamPrepareHeader 3 |_| Ok(5);
    acmStreamUnprepareHeader 3 |_| Ok(5);
};
pub const DDRAW: &[Api] = apis! { "ddraw.dll";
    DirectDrawCreate 3 |_| Ok(0x8876_00ff);
    DirectDrawCreateEx 4 |_| Ok(0x8876_00ff);
};
pub const DINPUT: &[Api] = apis! { "dinput8.dll"; DirectInput8Create 5 |_| Ok(NO_CLASS); };
pub const DINPUT7: &[Api] = apis! { "dinput.dll";
    DirectInputCreateA 4 |_| Ok(NO_CLASS);
    DirectInputCreateW 4 |_| Ok(NO_CLASS);
    DirectInputCreateEx 5 |_| Ok(NO_CLASS);
};
pub const HHCTRL: &[Api] = apis! { "hhctrl.ocx"; HtmlHelpA 4 |_| Ok(0); HtmlHelpW 4 |_| Ok(0); };
pub const DBGHELP: &[Api] = apis! { "dbghelp.dll";
    ImageNtHeader 1 |x| { let b = x.a(0)?; Ok(b + x.m.read(b + 0x3c, 4)?) };
    SymInitialize 3 |_| Ok(FALSE);
    SymCleanup 1 |_| Ok(TRUE);
    SymSetOptions 1 |x| x.a(0);
    SymGetOptions 0 |_| Ok(0);
    // 디버그 정보 파일(pdb)이 없으니 이름도 줄 번호도 모른다
    SymFromAddr 4 |x| Ok(x.err(487));
    SymGetModuleBase64 2 |_| Ok(0);
    SymGetLineFromAddr64 4 |x| Ok(x.err(487));
    SymFunctionTableAccess64 2 |_| Ok(0);
    StackWalk64 9 |_| Ok(FALSE);
    MiniDumpWriteDump 7 |x| Ok(x.err(1314));
};
pub const SETUPAPI: &[Api] = apis! { "setupapi.dll";
    SetupDiGetClassDevsW 4 |x| { x.err(259); Ok(INVALID) };
    SetupDiEnumDeviceInfo 3 |x| Ok(x.err(259));
    SetupDiEnumDriverInfoW 5 |x| Ok(x.err(259));
    SetupDiDestroyDeviceInfoList 1 |_| Ok(TRUE);
    SetupDiGetDeviceRegistryPropertyW 7 |x| Ok(x.err(13));
    SetupDiGetDeviceInstanceIdW 5 |x| Ok(x.err(13));
    SetupDiGetDeviceInstallParamsW 3 |x| Ok(x.err(13));
    SetupDiSetDeviceInstallParamsW 3 |x| Ok(x.err(13));
    SetupDiSetSelectedDriverW 3 |x| Ok(x.err(13));
    SetupDiBuildDriverInfoList 3 |x| Ok(x.err(13));
    SetupDiCallClassInstaller 3 |x| Ok(x.err(13));
};
/// 첫 인자가 가리키는 프로그램. 잘못된 손잡이면 없다고 한다.
pub fn whose(x: &Ctx) -> Result<Option<usize>, Stop> {
    Ok(process::of(x, x.a(0)?))
}

/// 이름 대신 번호로 가져가는 함수들
pub fn by_number<'a>(dll: &str, name: &'a str) -> &'a str {
    let Some(n) = name.strip_prefix('#').and_then(|n| n.parse::<u32>().ok()) else { return name };
    if let Some(l) = include_str!("ordinals.txt").lines().find_map(|l| l.strip_prefix(dll)) {
        let mut w = l.split_ascii_whitespace();
        while let (Some(i), Some(f)) = (w.next(), w.next()) {
            if i.parse() == Ok(n) {
                return f;
            }
        }
        return name;
    }
    let t: &[(u32, &str)] = match dll {
        "ws2_32.dll" => &[(10, "ioctlsocket"), (11, "inet_addr"), (12, "inet_ntoa")],
        "msi.dll" => &[(8, "MsiCloseHandle"), (70, "MsiGetProductInfoW"), (113, "MsiQueryProductStateW"), (205, "MsiEnumRelatedProductsW")],
        // 이름 없이 번호로만 있는 어두운 화면 함수. 윈도우 10부터 있어서, 있는지 확인하지 않고 부르는 프로그램이 있다.
        "uxtheme.dll" => &[
            (49, "OpenNcThemeData"), (104, "RefreshImmersiveColorPolicyState"), (106, "GetIsImmersiveColorUsingHighContrast"), (132, "ShouldAppsUseDarkMode"), (133, "AllowDarkModeForWindow"),
            (135, "SetPreferredAppMode"), (136, "FlushMenuThemes"), (137, "IsDarkModeAllowedForWindow"), (138, "ShouldSystemUseDarkMode"), (139, "IsDarkModeAllowedForApp"),
        ],
        "wsock32.dll" => &[(10, "inet_addr"), (11, "inet_ntoa"), (12, "ioctlsocket")],
        "comctl32.dll" => &[
            (2, "MenuHelp"), (3, "ShowHideMenuCtl"), (4, "GetEffectiveClientRect"), (5, "DrawStatusTextA"), (6, "CreateStatusWindowA"), (7, "CreateToolbar"), (8, "CreateMappedBitmap"), (13, "MakeDragList"), (14, "LBItemFromPt"), (15, "DrawInsert"),
            (16, "CreateUpDownControl"), (17, "InitCommonControls"), (71, "Alloc"), (72, "ReAlloc"), (73, "Free"), (236, "Str_SetPtrW"), (320, "DSA_Create"), (321, "DSA_Destroy"), (322, "DSA_GetItem"), (323, "DSA_GetItemPtr"), (324, "DSA_InsertItem"),
            (325, "DSA_SetItem"), (326, "DSA_DeleteItem"), (327, "DSA_DeleteAllItems"), (328, "DPA_Create"), (329, "DPA_Destroy"), (330, "DPA_Grow"), (331, "DPA_Clone"), (332, "DPA_GetPtr"), (333, "DPA_GetPtrIndex"), (334, "DPA_InsertPtr"),
            (335, "DPA_SetPtr"), (336, "DPA_DeletePtr"), (337, "DPA_DeleteAllPtrs"), (338, "DPA_Sort"), (339, "DPA_Search"), (340, "DPA_CreateEx"), (344, "TaskDialog"), (345, "TaskDialogIndirect"), (380, "LoadIconMetric"), (381, "LoadIconWithScaleDown"), (410, "SetWindowSubclass"), (411, "GetWindowSubclass"), (412, "RemoveWindowSubclass"), (413, "DefSubclassProc"),
        ],
        _ => &[],
    };
    let sock: &[(u32, &str)] = &[
        (1, "accept"), (2, "bind"), (3, "closesocket"), (4, "connect"), (5, "getpeername"), (6, "getsockname"), (7, "getsockopt"), (8, "htonl"), (9, "htons"), (13, "listen"), (14, "ntohl"), (15, "ntohs"),
        (16, "recv"), (17, "recvfrom"), (18, "select"), (19, "send"), (20, "sendto"), (21, "setsockopt"), (22, "shutdown"), (23, "socket"), (51, "gethostbyaddr"), (52, "gethostbyname"), (53, "getprotobyname"),
        (55, "getservbyname"), (57, "gethostname"), (101, "WSAAsyncSelect"), (102, "WSAAsyncGetHostByAddr"), (103, "WSAAsyncGetHostByName"), (108, "WSACancelAsyncRequest"), (113, "WSACancelBlockingCall"), (114, "WSAIsBlocking"), (111, "WSAGetLastError"), (112, "WSASetLastError"), (115, "WSAStartup"), (116, "WSACleanup"), (151, "__WSAFDIsSet"),
    ];
    let more = if matches!(dll, "ws2_32.dll" | "wsock32.dll") { sock } else { &[] };
    t.iter().chain(more).find(|x| x.0 == n).map_or(name, |x| x.1)
}
