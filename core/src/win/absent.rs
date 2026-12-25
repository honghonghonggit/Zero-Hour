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
    // 폴더 속을 보여 주는 창(탐색기의 오른쪽)은 아직 없다
    SHCreateShellFolderView 2 |x| none_at(x, 1, Ok(0x8000_4001));
    SHCreateShellFolderViewEx 2 |x| none_at(x, 1, Ok(0x8000_4001));
    SHChangeNotifyRegister 6 |_| Ok(1);
    SHChangeNotifyDeregister 1 |_| Ok(TRUE);
    SHCreateDirectoryExA 3 |x| { let p = x.path::<false>(x.a(1)?)?; x.k.mkdirs(&p); Ok(0) };
    DragQueryFileA 4 |_| Ok(0);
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
pub const COM: &[Api] = apis! { "ole32.dll";
    CoRegisterMessageFilter 2 |x| none_at(x, 1, Ok(0));
    CoLockObjectExternal 3 |_| Ok(0);
    OleIsCurrentClipboard 1 |_| Ok(1);
    CoGetObject 4 |x| none_at(x, 3, Ok(0x8000_4001));
};

/// 3차원 그림을 그려 줄 그래픽 카드가 없다. 그림판(context)을 만들지 못하니 나머지는 불려도 할 일이 없다.
pub const OPENGL: &[Api] = apis! { "opengl32.dll";
    wglCreateContext 1 |x| Ok(x.err(2000));
    wglDeleteContext 1 |x| Ok(x.err(6));
    wglMakeCurrent 2 |x| { let c = x.a(1)?; Ok(if c == 0 { TRUE } else { x.err(6) }) };
    wglGetProcAddress 1 |x| Ok(x.err(127));
    wglGetCurrentDC 0 |_| Ok(0);
    wglGetCurrentContext 0 |_| Ok(0);
    wglShareLists 2 |x| Ok(x.err(6));
    glGetError 0 |_| Ok(0x502);
    glGetString 1 |_| Ok(0);
    glBegin 1 |_| Ok(0);
    glEnd 0 |_| Ok(0);
    glBindTexture 2 |_| Ok(0);
    glCallList 1 |_| Ok(0);
    glClear 1 |_| Ok(0);
    glClearColor 4 |_| Ok(0);
    glColor3f 3 |_| Ok(0);
    glColor4f 4 |_| Ok(0);
    glDeleteLists 2 |_| Ok(0);
    glDeleteTextures 2 |_| Ok(0);
    glDisable 1 |_| Ok(0);
    glEnable 1 |_| Ok(0);
    glEndList 0 |_| Ok(0);
    glFlush 0 |_| Ok(0);
    glFrustum 12 |_| Ok(0);
    glGenLists 1 |_| Ok(0);
    glGenTextures 2 |_| Ok(0);
    glGetBooleanv 2 |_| Ok(0);
    glGetIntegerv 2 |_| Ok(0);
    glIndexi 1 |_| Ok(0);
    glLoadIdentity 0 |_| Ok(0);
    glMatrixMode 1 |_| Ok(0);
    glNewList 2 |_| Ok(0);
    glNormal3f 3 |_| Ok(0);
    glOrtho 12 |_| Ok(0);
    glPixelStorei 2 |_| Ok(0);
    glTexCoord2f 2 |_| Ok(0);
    glTexImage2D 9 |_| Ok(0);
    glTexSubImage2D 9 |_| Ok(0);
    glTexParameteri 3 |_| Ok(0);
    glVertex3f 3 |_| Ok(0);
    glVertex3i 3 |_| Ok(0);
    glViewport 4 |_| Ok(0);
};
pub const D3D: &[Api] = apis! { "d3d9.dll"; Direct3DCreate9 1 |_| Ok(0); };
pub const IME: &[Api] = apis! { "imm32.dll";
    // 한글 같은 글자를 짜 맞추는 입력기가 없다
    ImmGetContext 1 |_| Ok(0);
    ImmReleaseContext 2 |_| Ok(FALSE);
    ImmAssociateContext 2 |_| Ok(0);
    ImmAssociateContextEx 3 |_| Ok(FALSE);
    ImmCreateContext 0 |_| Ok(0);
    ImmDestroyContext 1 |_| Ok(FALSE);
    ImmGetCompositionStringA 4 |_| Ok(0);
    ImmGetCompositionStringW 4 |_| Ok(0);
    ImmSetCompositionStringA 6 |_| Ok(FALSE);
    ImmSetCompositionStringW 6 |_| Ok(FALSE);
    ImmSetCompositionWindow 2 |_| Ok(FALSE);
    ImmSetCompositionFontA 2 |_| Ok(FALSE);
    ImmSetCompositionFontW 2 |_| Ok(FALSE);
    ImmGetCandidateListA 4 |_| Ok(0);
    ImmGetCandidateListW 4 |_| Ok(0);
    ImmSetCandidateWindow 2 |_| Ok(FALSE);
    ImmNotifyIME 4 |_| Ok(FALSE);
    ImmGetConversionStatus 3 |_| Ok(FALSE);
    ImmSetConversionStatus 3 |_| Ok(FALSE);
    ImmGetOpenStatus 1 |_| Ok(FALSE);
    ImmSetOpenStatus 2 |_| Ok(FALSE);
    ImmIsIME 1 |_| Ok(FALSE);
    ImmIsUIMessageA 4 |_| Ok(FALSE);
    ImmIsUIMessageW 4 |_| Ok(FALSE);
    ImmGetProperty 2 |_| Ok(0);
    ImmGetDefaultIMEWnd 1 |_| Ok(0);
    ImmGetVirtualKey 1 |_| Ok(0xe5);
    ImmDisableIME 1 |_| Ok(TRUE);
    ImmGetIMEFileNameA 3 |_| Ok(0);
    ImmGetIMEFileNameW 3 |_| Ok(0);
    ImmGetDescriptionW 3 |_| Ok(0);
};
/// 창에 유리 효과를 주는 관리자가 꺼져 있다.
const NO_DWM: u32 = 0x8026_3001;
pub const DWM: &[Api] = apis! { "dwmapi.dll";
    DwmIsCompositionEnabled 1 |x| none_at(x, 0, Ok(0));
    DwmExtendFrameIntoClientArea 2 |_| Ok(NO_DWM);
    DwmEnableBlurBehindWindow 2 |_| Ok(NO_DWM);
    DwmEnableComposition 1 |_| Ok(NO_DWM);
    DwmDefWindowProc 5 |_| Ok(FALSE);
    DwmFlush 0 |_| Ok(NO_DWM);
    DwmGetColorizationColor 2 |_| Ok(NO_DWM);
    DwmGetWindowAttribute 4 |_| Ok(NO_DWM);
    DwmSetWindowAttribute 4 |_| Ok(NO_DWM);
    DwmInvalidateIconicBitmaps 1 |_| Ok(NO_DWM);
    DwmSetIconicThumbnail 3 |_| Ok(NO_DWM);
    DwmSetIconicLivePreviewBitmap 4 |_| Ok(NO_DWM);
    DwmRegisterThumbnail 3 |_| Ok(NO_DWM);
    DwmUnregisterThumbnail 1 |_| Ok(NO_DWM);
};
/// 화면 읽어 주는 프로그램이 없다.
pub const ACCESS: &[Api] = apis! { "oleacc.dll";
    CreateStdAccessibleObject 4 |x| none_at(x, 3, Ok(0x8000_4001));
    AccessibleObjectFromWindow 4 |x| none_at(x, 3, Ok(0x8000_4001));
    AccessibleObjectFromPoint 4 |x| none_at(x, 2, Ok(0x8000_4001));
    LresultFromObject 3 |_| Ok(0x8000_4005);
    ObjectFromLresult 4 |x| none_at(x, 3, Ok(0x8000_4005));
};
pub const VIDEO: &[Api] = apis! { "avifil32.dll";
    // 동영상으로 저장할 부호기가 없다
    AVIFileInit 0 |_| Ok(0);
    AVIFileExit 0 |_| Ok(0);
    AVIFileOpenA 4 |x| none_at(x, 0, Ok(0x8004_4066));
    AVIFileOpenW 4 |x| none_at(x, 0, Ok(0x8004_4066));
    AVIFileRelease 1 |_| Ok(0);
    AVIFileCreateStreamA 3 |x| none_at(x, 1, Ok(0x8004_4066));
    AVIFileCreateStreamW 3 |x| none_at(x, 1, Ok(0x8004_4066));
    AVIMakeCompressedStream 4 |x| none_at(x, 0, Ok(0x8004_4066));
    AVISaveOptions 5 |_| Ok(FALSE);
    AVISaveOptionsFree 2 |_| Ok(0);
    AVIStreamRelease 1 |_| Ok(0);
    AVIStreamSetFormat 4 |_| Ok(0x8004_4066);
    AVIStreamWrite 8 |_| Ok(0x8004_4066);
};
/// 이 컴퓨터는 회사 망에 들어가 있지 않다.
pub const DOMAIN: &[Api] = apis! { "netapi32.dll";
    NetWkstaGetInfo 3 |x| none_at(x, 2, Ok(5));
    NetServerGetInfo 3 |x| none_at(x, 2, Ok(5));
    NetGetJoinInformation 3 |x| { x.put32(x.a(1)?, 0)?; x.put32(x.a(2)?, 1)?; Ok(0) };
    NetGetDCName 3 |x| none_at(x, 2, Ok(2453));
    NetUserGetInfo 4 |x| none_at(x, 3, Ok(5));
    NetUserEnum 8 |x| none_at(x, 3, Ok(5));
    NetShareEnum 7 |x| none_at(x, 2, Ok(5));
    NetLocalGroupGetMembers 8 |x| none_at(x, 3, Ok(5));
    NetApiBufferFree 1 |_| Ok(0);
};
/// ERROR_NOT_CONNECTED와 ERROR_NO_NETWORK. 연결된 네트워크 드라이브가 없다
pub const DRIVES: &[Api] = apis! { "mpr.dll";
    WNetGetConnectionA 3 |_| Ok(2250);
    WNetGetConnectionW 3 |_| Ok(2250);
    WNetGetUniversalNameA 4 |_| Ok(2250);
    WNetGetUniversalNameW 4 |_| Ok(2250);
    WNetGetUserA 3 |_| Ok(1222);
    WNetGetUserW 3 |_| Ok(1222);
    WNetOpenEnumA 5 |_| Ok(1222);
    WNetOpenEnumW 5 |_| Ok(1222);
    WNetEnumResourceA 4 |_| Ok(6);
    WNetEnumResourceW 4 |_| Ok(6);
    WNetCloseEnum 1 |_| Ok(6);
    WNetAddConnectionW 3 |_| Ok(1222);
    WNetAddConnection2A 4 |_| Ok(1222);
    WNetAddConnection2W 4 |_| Ok(1222);
    WNetAddConnection3W 5 |_| Ok(1222);
    WNetCancelConnection2A 3 |_| Ok(2250);
    WNetCancelConnection2W 3 |_| Ok(2250);
    WNetConnectionDialog 2 |_| Ok(1222);
    WNetDisconnectDialog 2 |_| Ok(1222);
    WNetGetResourceInformationW 4 |_| Ok(1222);
    WNetGetResourceParentW 3 |_| Ok(1222);
};
pub const PRINTERS: &[Api] = apis! { "winspool.drv";
    OpenPrinterA 3 |x| { x.err(1801); none_at(x, 1, Ok(FALSE)) };
    OpenPrinterW 3 |x| { x.err(1801); none_at(x, 1, Ok(FALSE)) };
    ClosePrinter 1 |x| Ok(x.err(6));
    GetPrinterA 5 |x| Ok(x.err(6));
    GetPrinterW 5 |x| Ok(x.err(6));
    GetJobA 6 |x| Ok(x.err(6));
    GetJobW 6 |x| Ok(x.err(6));
    DocumentPropertiesA 6 |_| Ok(INVALID);
    DocumentPropertiesW 6 |_| Ok(INVALID);
    DeviceCapabilitiesA 5 |_| Ok(INVALID);
    DeviceCapabilitiesW 5 |_| Ok(INVALID);
    GetDefaultPrinterA 2 |x| Ok(x.err(2));
    GetDefaultPrinterW 2 |x| Ok(x.err(2));
    EnumPrintersA 7 |x| { none_at(x, 5, Ok(0))?; none_at(x, 6, Ok(TRUE)) };
    EnumPrintersW 7 |x| { none_at(x, 5, Ok(0))?; none_at(x, 6, Ok(TRUE)) };
};
pub const ADAPTERS: &[Api] = apis! { "iphlpapi.dll";
    GetAdaptersAddresses 5 |_| Ok(232);
    GetAdaptersInfo 2 |_| Ok(232);
    GetNetworkParams 2 |_| Ok(232);
    GetBestInterface 2 |_| Ok(1231);
    GetIfTable 3 |_| Ok(232);
    GetTcpTable 3 |_| Ok(232);
};
/// 원격으로 이어진 세션이 없다.
pub const SESSIONS: &[Api] = apis! { "winsta.dll";
    WinStationConnectW 5 |x| Ok(x.err(5));
    WinStationDisconnect 3 |x| Ok(x.err(5));
    WinStationEnumerateW 3 |x| { x.err(5); none_at(x, 2, Ok(FALSE)) };
    WinStationFreeGAPMemory 3 |_| Ok(TRUE);
    WinStationFreeMemory 1 |_| Ok(TRUE);
    WinStationGetAllProcesses 4 |x| Ok(x.err(5));
    WinStationQueryInformationW 6 |x| Ok(x.err(5));
    WinStationRegisterConsoleNotification 3 |_| Ok(TRUE);
    WinStationReset 3 |x| Ok(x.err(5));
    WinStationSendMessageW 10 |x| Ok(x.err(5));
    WinStationShadow 5 |x| Ok(x.err(5));
};
pub const DOWNLOAD: &[Api] = apis! { "urlmon.dll";
    URLDownloadToFileA 5 |x| { let u = x.s::<false>(x.a(1)?)?; x.event("인터넷", &u, "파일을 내려받으려 했어요".into()); Ok(0x800c_0005) };
    URLDownloadToFileW 5 |x| { let u = x.s::<true>(x.a(1)?)?; x.event("인터넷", &u, "파일을 내려받으려 했어요".into()); Ok(0x800c_0005) };
    CreateURLMoniker 3 |x| none_at(x, 2, Ok(0x8000_4001));
};
pub const LAST: &[Api] = apis! { "wininet.dll";
    DeleteUrlCacheEntryA 1 |x| Ok(x.err(2));
    DeleteUrlCacheEntryW 1 |x| Ok(x.err(2));
    InternetGetLastResponseInfoA 3 |x| { x.put32(x.a(0)?, 0)?; x.put32(x.a(2)?, 0)?; Ok(TRUE) };
    InternetGetLastResponseInfoW 3 |x| { x.put32(x.a(0)?, 0)?; x.put32(x.a(2)?, 0)?; Ok(TRUE) };
};
pub const OLEDLG: &[Api] = apis! { "oledlg.dll"; OleUIBusyA 1 |_| Ok(2); OleUIBusyW 1 |_| Ok(2); };
