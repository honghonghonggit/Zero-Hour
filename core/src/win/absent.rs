//! 가짜 PC에 없는 것들: 다른 디스크, 꽂힌 장치, 서비스, 믹서, 서명 정보.
//! 물어보면 진짜 윈도우에서 그 장치가 없을 때 받는 답을 준다.
use super::*;
use crate::apis;

/// CR_NO_SUCH_DEVNODE. 장치 나무에 그런 가지가 없다
const NO_NODE: u32 = 13;
/// MMSYSERR_NODRIVER. 소리 장치가 없다
const NO_DRIVER: u32 = 6;
const VOLUME: &str = "\\\\?\\Volume{5a484f55-5220-2026-1225-000000000000}\\";

fn is_c<const W: bool>(x: &mut Ctx) -> Result<bool, Stop> {
    let p = x.a(0)?;
    Ok(p != 0 && x.s::<W>(p)?.to_lowercase().starts_with("c:"))
}
fn volume_name<const W: bool>(x: &mut Ctx) -> R {
    if !is_c::<W>(x)? {
        return Ok(x.err(3));
    }
    x.out_s::<W>(x.a(1)?, x.a(2)?, VOLUME)?;
    Ok(TRUE)
}
fn volume_path<const W: bool>(x: &mut Ctx) -> R {
    x.out_s::<W>(x.a(1)?, x.a(2)?, "C:\\")?;
    Ok(TRUE)
}
fn first_volume<const W: bool>(x: &mut Ctx) -> R {
    x.out_s::<W>(x.a(0)?, x.a(1)?, VOLUME)?;
    Ok(x.k.open(Handle::Crypt))
}
fn dos_device<const W: bool>(x: &mut Ctx) -> R {
    if !is_c::<W>(x)? {
        return Ok(x.err(2));
    }
    x.out_s::<W>(x.a(1)?, x.a(2)?, "\\Device\\HarddiskVolume1\0")
}
fn image_name<const W: bool>(x: &mut Ctx) -> R {
    let (to, cap) = (x.a(2)?, x.a(3)?);
    let (p, have) = (x.k.modules[0].path.clone(), x.m.read(cap, 4)?);
    let n = x.out_s::<W>(to, have, &p)?;
    if n >= have {
        return Ok(x.err(122));
    }
    x.put32(cap, n)?;
    Ok(TRUE)
}
fn my_path<const W: bool>(x: &mut Ctx) -> R {
    let p = x.k.modules[0].path.clone();
    x.out_s::<W>(x.a(2)?, x.a(3)?, &p)
}
/// 바이트 개수를 돌려주는 자리에 "하나도 없음"을 적는다.
fn none_at(x: &mut Ctx, i: u32, v: R) -> R {
    let p = x.a(i)?;
    if p != 0 {
        x.put32(p, 0)?;
    }
    v
}

fn url<const W: bool>(x: &mut Ctx) -> R {
    let (s, cap) = (x.s::<W>(x.a(0)?)?.replace(' ', "%20"), x.a(2)?);
    let have = x.m.read(cap, 4)?;
    let n = s.encode_utf16().count() as u32;
    if n >= have {
        x.put32(cap, n + 1)?;
        return Ok(x.err(122));
    }
    x.out_s::<W>(x.a(1)?, have, &s)?;
    x.put32(cap, n)?;
    Ok(TRUE)
}

pub const DISKS: &[Api] = apis! { "kernel32.dll";
    DefineDosDeviceA 3 |x| Ok(x.err(5));
    DefineDosDeviceW 3 |x| Ok(x.err(5));
    DeleteVolumeMountPointA 1 |x| Ok(x.err(5));
    DeleteVolumeMountPointW 1 |x| Ok(x.err(5));
    SetVolumeMountPointA 2 |x| Ok(x.err(5));
    SetVolumeMountPointW 2 |x| Ok(x.err(5));
    SetVolumeLabelA 2 |x| Ok(x.err(5));
    SetVolumeLabelW 2 |x| Ok(x.err(5));
    FindFirstVolumeA 2 first_volume::<false>;
    FindFirstVolumeW 2 first_volume::<true>;
    FindNextVolumeA 3 |x| Ok(x.err(18));
    FindNextVolumeW 3 |x| Ok(x.err(18));
    FindVolumeClose 1 |x| { let h = x.a(0)?; x.k.close(h); Ok(TRUE) };
    GetVolumeNameForVolumeMountPointA 3 volume_name::<false>;
    GetVolumeNameForVolumeMountPointW 3 volume_name::<true>;
    GetVolumePathNameA 3 volume_path::<false>;
    GetVolumePathNameW 3 volume_path::<true>;
    GetVolumeInformationByHandleW 8 |x| Ok(x.err(1));
    QueryDosDeviceA 3 dos_device::<false>;
    QueryDosDeviceW 3 dos_device::<true>;
    IsWow64Process 2 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    QueryFullProcessImageNameA 4 image_name::<false>;
    QueryFullProcessImageNameW 4 image_name::<true>;
    K32GetModuleFileNameExA 4 my_path::<false>;
    K32GetModuleFileNameExW 4 my_path::<true>;
    K32GetProcessImageFileNameW 3 |x| x.out_s::<true>(x.a(1)?, x.a(2)?, "\\Device\\HarddiskVolume1\\app.exe");
    SetDllDirectoryA 1 |_| Ok(TRUE);
    SetDllDirectoryW 1 |_| Ok(TRUE);
    GetThreadUILanguage 0 |_| Ok(0x409);
    SetThreadUILanguage 1 |x| x.a(0);
    EnumUILanguagesA 3 |_| Ok(TRUE);
    EnumUILanguagesW 3 |_| Ok(TRUE);
    FindFirstChangeNotificationA 3 |x| Ok(x.k.open(Handle::Crypt));
    FindFirstChangeNotificationW 3 |x| Ok(x.k.open(Handle::Crypt));
    FindNextChangeNotification 1 |_| Ok(TRUE);
    FindCloseChangeNotification 1 |x| { let h = x.a(0)?; x.k.close(h); Ok(TRUE) };
    CreateMailslotA 4 |x| { x.err(5); Ok(INVALID) };
    CreateMailslotW 4 |x| { x.err(5); Ok(INVALID) };
    GetMailslotInfo 5 |x| Ok(x.err(6));
    VirtualFreeEx 4 |x| Ok(x.err(5));
};
/// 서비스 관리자에 이을 수 없으니(OpenSCManager가 거절한다) 그 뒤의 것도 모두 잘못된 손잡이다.
pub const SERVICES: &[Api] = apis! { "advapi32.dll";
    CloseServiceHandle 1 |x| Ok(x.err(6));
    LockServiceDatabase 1 |x| Ok(x.err(6));
    UnlockServiceDatabase 1 |x| Ok(x.err(6));
    OpenServiceA 3 |x| Ok(x.err(6));
    OpenServiceW 3 |x| Ok(x.err(6));
    CreateServiceA 13 |x| Ok(x.err(6));
    CreateServiceW 13 |x| Ok(x.err(6));
    StartServiceA 3 |x| Ok(x.err(6));
    StartServiceW 3 |x| Ok(x.err(6));
    ControlService 3 |x| Ok(x.err(6));
    DeleteService 1 |x| Ok(x.err(6));
    QueryServiceStatus 2 |x| Ok(x.err(6));
    QueryServiceConfigA 4 |x| Ok(x.err(6));
    QueryServiceConfigW 4 |x| Ok(x.err(6));
    EnumServicesStatusW 8 |x| Ok(x.err(6));
    SetSecurityDescriptorOwner 3 |_| Ok(TRUE);
    SetSecurityDescriptorGroup 3 |_| Ok(TRUE);
    RegLoadKeyA 3 |_| Ok(1314);
    RegLoadKeyW 3 |_| Ok(1314);
    RegUnLoadKeyA 2 |_| Ok(1314);
    RegUnLoadKeyW 2 |_| Ok(1314);
};
pub const DEVICES: &[Api] = apis! { "setupapi.dll";
    CM_Get_Child 3 |_| Ok(NO_NODE);
    CM_Get_Parent 3 |_| Ok(NO_NODE);
    CM_Get_Sibling 3 |_| Ok(NO_NODE);
    CM_Locate_DevNodeA 3 |_| Ok(NO_NODE);
    CM_Locate_DevNodeW 3 |_| Ok(NO_NODE);
    CM_Get_DevNode_Status 4 |_| Ok(NO_NODE);
    CM_Get_DevNode_Registry_PropertyA 6 |_| Ok(NO_NODE);
    CM_Get_Device_IDA 4 |_| Ok(NO_NODE);
    CM_Get_Device_IDW 4 |_| Ok(NO_NODE);
    CM_Get_Device_ID_ListA 4 |x| { let p = x.a(1)?; if p != 0 && x.a(2)? > 1 { x.put(p, &[0, 0], Origin::Other)?; } Ok(0) };
    CM_Get_Device_ID_List_SizeA 3 |x| { x.put32(x.a(0)?, 1)?; Ok(0) };
    SetupDiGetClassDevsA 4 |x| { x.err(259); Ok(INVALID) };
    SetupDiEnumDeviceInterfaces 5 |x| Ok(x.err(259));
    SetupDiGetDeviceInterfaceDetailA 6 |x| Ok(x.err(13));
    SetupDiGetDeviceInterfaceDetailW 6 |x| Ok(x.err(13));
    SetupDiGetDeviceInstanceIdA 5 |x| Ok(x.err(13));
    SetupDiGetDeviceRegistryPropertyA 7 |x| Ok(x.err(13));
    SetupDiSetClassInstallParamsA 4 |x| Ok(x.err(13));
    SetupDiSetClassInstallParamsW 4 |x| Ok(x.err(13));
    SetupDiChangeState 2 |x| Ok(x.err(13));
};
pub const MIXER: &[Api] = apis! { "winmm.dll";
    mixerOpen 5 |_| Ok(NO_DRIVER);
    mixerClose 1 |_| Ok(NO_DRIVER);
    mixerGetDevCapsA 3 |_| Ok(NO_DRIVER);
    mixerGetDevCapsW 3 |_| Ok(NO_DRIVER);
    mixerGetLineInfoA 3 |_| Ok(NO_DRIVER);
    mixerGetLineInfoW 3 |_| Ok(NO_DRIVER);
    mixerGetLineControlsA 3 |_| Ok(NO_DRIVER);
    mixerGetLineControlsW 3 |_| Ok(NO_DRIVER);
    mixerGetControlDetailsA 3 |_| Ok(NO_DRIVER);
    mixerGetControlDetailsW 3 |_| Ok(NO_DRIVER);
    mixerSetControlDetails 3 |_| Ok(NO_DRIVER);
    waveOutGetVolume 2 |_| Ok(NO_DRIVER);
    joyGetDevCapsA 3 |_| Ok(NO_DRIVER);
    joyGetDevCapsW 3 |_| Ok(NO_DRIVER);
};
pub const NET_MORE: &[Api] = apis! { "wininet.dll";
    InternetReadFile 4 |x| { x.err(6); none_at(x, 3, Ok(FALSE)) };
    InternetReadFileExA 4 |x| Ok(x.err(6));
    InternetReadFileExW 4 |x| Ok(x.err(6));
    InternetCanonicalizeUrlA 4 url::<false>;
    InternetCanonicalizeUrlW 4 url::<true>;
    InternetSetStatusCallbackA 2 |_| Ok(0);
    InternetSetStatusCallbackW 2 |_| Ok(0);
    HttpQueryInfoA 5 |x| Ok(x.err(12150));
    HttpQueryInfoW 5 |x| Ok(x.err(12150));
    FtpGetFileSize 2 |x| { x.err(6); Ok(INVALID) };
    InternetAttemptConnect 1 |_| Ok(12029);
    InternetQueryOptionA 4 |x| Ok(x.err(12009));
    InternetQueryOptionW 4 |x| Ok(x.err(12009));
    InternetSetOptionA 4 |_| Ok(TRUE);
    InternetSetOptionW 4 |_| Ok(TRUE);
};
pub const SIGNED: &[Api] = apis! { "crypt32.dll";
    CertGetNameStringA 6 |x| { let p = x.a(4)?; if p != 0 && x.a(5)? > 0 { x.put(p, &[0], Origin::Other)?; } Ok(1) };
    CryptDecodeObjectEx 8 |x| Ok(x.err(2));
    CryptMsgOpenToDecode 6 |x| Ok(x.err(0x8009_2009));
    CryptMsgUpdate 4 |x| Ok(x.err(87));
};
pub const SHELL_REST: &[Api] = apis! { "shell32.dll";
    SHChangeNotifyRegister 6 |_| Ok(1);
    SHChangeNotifyDeregister 1 |_| Ok(TRUE);
    SHCreateDirectoryExA 3 |x| { let p = x.path::<false>(x.a(1)?)?; x.k.mkdirs(&p); Ok(0) };
    SHBrowseForFolderA 1 |_| Ok(0);
    SHSimpleIDListFromPath 1 |_| Ok(0);
    SHGetDesktopFolder 1 |x| none_at(x, 0, Ok(0x8000_4001));
    SHGetFolderLocation 5 |x| none_at(x, 4, Ok(0x8000_4001));
    SHGetKnownFolderPath 4 |x| none_at(x, 3, Ok(0x8007_0002));
    DragQueryFileA 4 |_| Ok(0);
    ExtractIconA 3 |_| Ok(0);
    ExtractIconExA 5 |_| Ok(0);
    SHEmptyRecycleBinA 3 |x| { x.event("휴지통 비우기", "", String::new()); Ok(0) };
};
/// 보안 정책은 관리자만 만진다.
pub const POLICY: &[Api] = apis! { "advapi32.dll";
    LsaOpenPolicy 4 |x| none_at(x, 3, Ok(0xc000_0022));
    LsaClose 1 |_| Ok(0);
    LsaAddAccountRights 4 |_| Ok(0xc000_0022);
    LsaNtStatusToWinError 1 |_| Ok(5);
    LookupAccountNameW 7 |x| Ok(x.err(1332));
    LookupAccountNameA 7 |x| Ok(x.err(1332));
    EncryptFileA 1 |x| Ok(x.err(5));
    EncryptFileW 1 |x| Ok(x.err(5));
    DecryptFileA 2 |x| Ok(x.err(5));
    DecryptFileW 2 |x| Ok(x.err(5));
    GetNamedSecurityInfoA 8 |_| Ok(5);
    SetNamedSecurityInfoA 7 |_| Ok(5);
};
/// GDI+는 켜지지 않는다고 답한다. 없는 윈도우(98, 2000)도 있어서 프로그램들이 대비해 둔다.
pub const GDIPLUS: &[Api] = apis! { "gdiplus.dll";
    GdiplusStartup 3 |x| none_at(x, 0, Ok(17));
    GdiplusShutdown 1 |_| Ok(0);
};
pub const COM: &[Api] = apis! { "ole32.dll";
    CoRegisterMessageFilter 2 |x| none_at(x, 1, Ok(0));
    CoLockObjectExternal 3 |_| Ok(0);
    CoRevokeClassObject 1 |_| Ok(0);
    OleIsCurrentClipboard 1 |_| Ok(1);
    CoGetObject 4 |x| none_at(x, 3, Ok(0x8000_4001));
};
