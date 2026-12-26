//! 가짜 PC가 거절하는 것들: 다른 사람으로 실행하기, 관리자 권한, 인증서, 웹 접속.
//! 진짜 윈도우에서 권한이나 연결이 없을 때 받는 오류 번호를 그대로 준다.
use super::*;
use crate::apis;

/// ERROR_PRIVILEGE_NOT_HELD. 관리자 권한이 없다
const NO_RIGHT: u32 = 1314;
/// ERROR_WINHTTP_CANNOT_CONNECT
const NO_WEB: u32 = 12029;
const NO_HANDLE: u32 = 6;

fn zero(x: &mut Ctx, i: u32) -> Result<(), Stop> {
    let p = x.a(i)?;
    if p != 0 {
        x.put32(p, 0)?;
    }
    Ok(())
}

pub const ACCOUNTS: &[Api] = apis! { "advapi32.dll";
    LogonUserA 6 |x| { zero(x, 5)?; Ok(x.err(1326)) };
    LogonUserW 6 |x| { zero(x, 5)?; Ok(x.err(1326)) };
    CreateProcessWithLogonW 11 |x| Ok(x.err(1326));
    CreateProcessAsUserA 11 |x| Ok(x.err(NO_RIGHT));
    CreateProcessAsUserW 11 |x| Ok(x.err(NO_RIGHT));
    RegReplaceKeyW 4 |_| Ok(NO_RIGHT);
    RegConnectRegistryA 3 |_| Ok(53);
    SetSecurityInfo 7 |_| Ok(5);
    // 파일마다 누가 만질 수 있는지는 따지지 않는다. 주인도 목록도 적혀 있지 않은 것으로 답한다
    SetEntriesInAclA 4 |x| { zero(x, 3)?; Ok(0) };
    SetEntriesInAclW 4 |x| { zero(x, 3)?; Ok(0) };
    GetSecurityDescriptorOwner 3 |x| { zero(x, 1)?; zero(x, 2)?; Ok(TRUE) };
    GetSecurityDescriptorGroup 3 |x| { zero(x, 1)?; zero(x, 2)?; Ok(TRUE) };
    GetSecurityDescriptorControl 3 |x| { let p = x.a(1)?; x.put(p, &[0, 0x80], Origin::Other)?; x.put32(x.a(2)?, 1)?; Ok(TRUE) };
    EnumServicesStatusExW 10 |x| Ok(x.err(NO_HANDLE));
    QueryServiceConfig2W 5 |x| Ok(x.err(NO_HANDLE));
    ChangeServiceConfigW 11 |x| Ok(x.err(NO_HANDLE));
    ChangeServiceConfig2W 3 |x| Ok(x.err(NO_HANDLE));
    RegDeleteKeyExA 4 super::advapi::delete_key::<false>;
    RegDeleteKeyExW 4 super::advapi::delete_key::<true>;
    // 윈도우의 속도 재는 장치(ETW)에 등록은 되지만, 듣는 쪽이 없다
    RegisterTraceGuidsA 8 |x| { let p = x.a(7)?; x.put(p, &[0; 8], Origin::Other)?; Ok(0) };
    RegisterTraceGuidsW 8 |x| { let p = x.a(7)?; x.put(p, &[0; 8], Origin::Other)?; Ok(0) };
    UnregisterTraceGuids 2 |_| Ok(0);
    TraceEvent 3 |_| Ok(NO_HANDLE);
    GetTraceLoggerHandle 1 |x| { x.c.r[EDX] = INVALID; Ok(INVALID) };
    GetTraceEnableLevel 2 |_| Ok(0);
    GetTraceEnableFlags 2 |_| Ok(0);
    SetServiceStatus 2 |x| Ok(x.err(NO_HANDLE));
    RegisterServiceCtrlHandlerExW 3 |x| Ok(x.err(1063));
    LsaFreeMemory 1 |_| Ok(0);
};
pub const KERNEL: &[Api] = apis! { "kernel32.dll";
    OpenJobObjectW 3 |x| Ok(x.err(2));
    AssignProcessToJobObject 2 |_| Ok(TRUE);
    DisconnectNamedPipe 1 |x| Ok(x.err(NO_HANDLE));
    CancelIoEx 2 |x| Ok(x.err(1168));
    GetThreadSelectorEntry 3 |x| Ok(x.err(87));
    SetSystemPowerState 2 |x| Ok(x.err(NO_RIGHT));
    FlushProcessWriteBuffers 0 |_| Ok(0);
    GetCurrentProcessorNumber 0 |_| Ok(0);
    RtlCaptureStackBackTrace 4 |x| { zero(x, 3)?; Ok(0) };
    ProcessIdToSessionId 2 |x| { x.put32(x.a(1)?, 1)?; Ok(TRUE) };
    K32EnumProcessModules 4 |x| { if x.a(2)? >= 4 { let p = misc::whose(x)?; x.put32(x.a(1)?, x.k.procs[p].image.0)?; } x.put32(x.a(3)?, 4)?; Ok(TRUE) };
};
pub const CERTS: &[Api] = apis! { "crypt32.dll";
    // 믿을 만한 기관의 목록이 비어 있어서, 인증서 사슬은 끝까지 이어지지 않는다
    CertOpenSystemStoreW 2 |x| Ok(x.err(5));
    CertCreateCertificateChainEngine 2 |x| { zero(x, 1)?; Ok(x.err(5)) };
    CertFreeCertificateChainEngine 1 |_| Ok(0);
    CertGetCertificateChain 8 |x| { zero(x, 7)?; Ok(x.err(5)) };
    CertFreeCertificateChain 1 |_| Ok(0);
    CertVerifyCertificateChainPolicy 4 |x| Ok(x.err(5));
    CertCreateCertificateContext 3 |x| Ok(x.err(0x8009_3102));
    CertDuplicateCertificateContext 1 |x| x.a(0);
    CertFindChainInStore 6 |x| Ok(x.err(0x8009_2004));
    CryptDecodeObject 7 |x| Ok(x.err(2));
    CryptEncryptMessage 7 |x| Ok(x.err(0x8009_2004));
    PFXImportCertStore 3 |x| Ok(x.err(0x8009_3102));
    CryptProtectData 7 |x| Ok(x.err(NO_RIGHT));
    CryptUnprotectData 7 |x| Ok(x.err(13));
};
pub const HTTP: &[Api] = apis! { "winhttp.dll";
    // 준비까지는 되지만 어디에도 이어지지 않는다
    WinHttpOpen 5 |x| Ok(x.k.open(Handle::Crypt));
    WinHttpCloseHandle 1 |x| { let h = x.a(0)?; x.k.close(h); Ok(TRUE) };
    WinHttpConnect 4 |x| { let s = x.s::<true>(x.a(1)?)?; x.event("인터넷", &s, "접속하려 했어요".into()); Ok(x.err(NO_WEB)) };
    WinHttpOpenRequest 7 |x| Ok(x.err(NO_HANDLE));
    WinHttpAddRequestHeaders 4 |x| Ok(x.err(NO_HANDLE));
    WinHttpSendRequest 7 |x| Ok(x.err(NO_HANDLE));
    WinHttpReceiveResponse 2 |x| Ok(x.err(NO_HANDLE));
    WinHttpQueryHeaders 6 |x| Ok(x.err(NO_HANDLE));
    WinHttpQueryDataAvailable 2 |x| Ok(x.err(NO_HANDLE));
    WinHttpQueryAuthSchemes 4 |x| Ok(x.err(NO_HANDLE));
    WinHttpReadData 4 |x| Ok(x.err(NO_HANDLE));
    WinHttpWriteData 4 |x| Ok(x.err(NO_HANDLE));
    WinHttpQueryOption 4 |x| Ok(x.err(12009));
    WinHttpSetOption 4 |_| Ok(TRUE);
    WinHttpSetCredentials 6 |x| Ok(x.err(NO_HANDLE));
    WinHttpSetStatusCallback 4 |_| Ok(0);
    WinHttpSetTimeouts 5 |_| Ok(TRUE);
    WinHttpGetProxyForUrl 4 |x| Ok(x.err(12180));
    WinHttpGetDefaultProxyConfiguration 1 |x| { let p = x.a(0)?; x.put(p, &[1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0], Origin::Other)?; Ok(TRUE) };
    WinHttpGetIEProxyConfigForCurrentUser 1 |x| { let p = x.a(0)?; x.put(p, &[0; 16], Origin::Other)?; Ok(TRUE) };
};
/// 소켓은 만들 수 있어도 이어지지 않는다. 그 뒤의 일은 모두 "이어져 있지 않음"(WSAENOTCONN)이다.
fn no_link(x: &mut Ctx) -> R {
    x.err(10057);
    Ok(INVALID)
}
pub const SOCKETS: &[Api] = apis! { "ws2_32.dll";
    WSASend 7 no_link;
    WSAIoctl 9 |x| { zero(x, 6)?; x.err(10045); Ok(INVALID) };
    WSAEnumNetworkEvents 3 |x| { let p = x.a(2)?; x.put(p, &[0; 44], Origin::Other)?; Ok(0) };
    WSAEventSelect 3 |_| Ok(0);
    WSAGetOverlappedResult 5 |x| { zero(x, 2)?; x.err(10057); Ok(FALSE) };
    WSAAccept 5 |x| { x.err(10035); Ok(INVALID) };
    WSAConnect 7 |x| { x.err(10051); Ok(INVALID) };
    WSACloseEvent 1 |x| { let h = x.a(0)?; x.k.close(h); Ok(TRUE) };
    // 소식이 올 일이 없으니 부탁만 받아 둔다
    WSAAsyncSelect 4 |_| Ok(0);
    WSAAsyncGetHostByName 5 |x| Ok(x.err(10050));
    WSAAsyncGetHostByAddr 7 |x| Ok(x.err(10050));
    WSACancelAsyncRequest 1 |x| { x.err(10022); Ok(INVALID) };
    WSACancelBlockingCall 0 |x| { x.err(10022); Ok(INVALID) };
    WSAIsBlocking 0 |_| Ok(FALSE);
    inet_pton 3 |x| {
        let s = x.s::<false>(x.a(1)?)?;
        let v: Vec<u8> = s.split('.').filter_map(|p| p.parse().ok()).collect();
        if x.a(0)? != 2 || v.len() != 4 || s.split('.').count() != 4 { return Ok(0); }
        x.put(x.a(2)?, &v, Origin::Other)?;
        Ok(1)
    };
    getnameinfo 7 |_| Ok(11001);
    getservbyport 2 |x| Ok(x.err(11004));
};
pub const ROUTES: &[Api] = apis! { "iphlpapi.dll";
    GetBestRoute 3 |_| Ok(1168);
    GetIpAddrTable 3 |_| Ok(232);
    if_indextoname 2 |_| Ok(0);
    if_nametoindex 1 |_| Ok(0);
    // 인터넷이 없는 컴퓨터: 핑을 쏠 준비는 되지만 답이 오지 않는다(11010 = 기다리다 끝남).
    IcmpCreateFile 0 |_| Ok(0x1cc);
    IcmpCloseHandle 1 |_| Ok(TRUE);
    IcmpSendEcho 8 |x| Ok(x.err(11010));
};
/// 같은 함수들이 옛 윈도우에서는 이 DLL에 있었다.
pub const ECHO: &[Api] = apis! { "icmp.dll";
    IcmpCreateFile 0 |_| Ok(0x1cc);
    IcmpCloseHandle 1 |_| Ok(TRUE);
    IcmpSendEcho 8 |x| Ok(x.err(11010));
};
/// 원격으로 이어진 사람이 없는, 혼자 쓰는 컴퓨터
pub const TERMINAL: &[Api] = apis! { "wtsapi32.dll";
    WTSRegisterSessionNotification 2 |_| Ok(TRUE);
    WTSUnRegisterSessionNotification 1 |_| Ok(TRUE);
    WTSQuerySessionInformationA 5 |x| { zero(x, 3)?; zero(x, 4)?; Ok(x.err(5)) };
    WTSQuerySessionInformationW 5 |x| { zero(x, 3)?; zero(x, 4)?; Ok(x.err(5)) };
    WTSEnumerateSessionsW 5 |x| { zero(x, 3)?; zero(x, 4)?; Ok(x.err(5)) };
    WTSEnumerateProcessesW 5 |x| { zero(x, 3)?; zero(x, 4)?; Ok(x.err(5)) };
    WTSQueryUserToken 2 |x| Ok(x.err(NO_RIGHT));
    WTSFreeMemory 1 |_| Ok(0);
};
pub const ETC: &[Api] = apis! { "powrprof.dll";
    SetSuspendState 3 |x| Ok(x.err(NO_RIGHT));
};
/// 웹 요청의 손잡이는 만들어지지 않으므로, 그것을 받는 함수는 모두 "잘못된 손잡이"다.
pub const WEB: &[Api] = apis! { "wininet.dll";
    HttpOpenRequestA 8 |x| Ok(x.err(NO_HANDLE));
    HttpOpenRequestW 8 |x| Ok(x.err(NO_HANDLE));
    HttpAddRequestHeadersA 4 |x| Ok(x.err(NO_HANDLE));
    HttpAddRequestHeadersW 4 |x| Ok(x.err(NO_HANDLE));
    HttpSendRequestA 5 |x| Ok(x.err(NO_HANDLE));
    HttpSendRequestW 5 |x| Ok(x.err(NO_HANDLE));
    HttpEndRequestA 4 |x| Ok(x.err(NO_HANDLE));
    HttpEndRequestW 4 |x| Ok(x.err(NO_HANDLE));
    InternetWriteFile 4 |x| { zero(x, 3)?; Ok(x.err(NO_HANDLE)) };
    InternetQueryDataAvailable 4 |x| { zero(x, 1)?; Ok(x.err(NO_HANDLE)) };
    InternetSetFilePointer 5 |x| { x.err(NO_HANDLE); Ok(INVALID) };
    InternetErrorDlg 5 |_| Ok(NO_HANDLE);
};
pub const DOWNLOAD: &[Api] = apis! { "urlmon.dll";
    URLDownloadToCacheFileA 6 |x| { let u = x.s::<false>(x.a(1)?)?; x.event("인터넷", &u, "파일을 내려받으려 했어요".into()); Ok(0x800c_0005) };
    URLDownloadToCacheFileW 6 |x| { let u = x.s::<true>(x.a(1)?)?; x.event("인터넷", &u, "파일을 내려받으려 했어요".into()); Ok(0x800c_0005) };
};
pub const SHARES: &[Api] = apis! { "mpr.dll";
    WNetConnectionDialog1A 1 |_| Ok(1222);
    WNetConnectionDialog1W 1 |_| Ok(1222);
    WNetGetLastErrorW 5 |x| { zero(x, 0)?; Ok(0) };
    WNetGetProviderNameW 3 |_| Ok(1222);
};
/// 소리 장치도, 소리와 영상을 줄이는 부품도 없다.
pub const SOUND: &[Api] = apis! { "winmm.dll";
    midiOutGetDevCapsA 3 |_| Ok(2);
    midiOutGetDevCapsW 3 |_| Ok(2);
    midiOutSetVolume 2 |_| Ok(2);
    waveInGetDevCapsA 3 |_| Ok(2);
    DefDriverProc 5 |_| Ok(0);
};
pub const CODECS: &[Api] = apis! { "msacm32.dll";
    acmDriverEnum 3 |_| Ok(0);
    acmDriverOpen 3 |_| Ok(5);
    acmDriverClose 2 |_| Ok(5);
    acmDriverID 3 |_| Ok(5);
    acmDriverMessage 4 |_| Ok(5);
    acmDriverDetailsA 3 |_| Ok(5);
    acmFormatDetailsA 3 |_| Ok(512);
    acmFormatEnumA 5 |_| Ok(512);
    acmFormatSuggest 5 |_| Ok(512);
    acmFormatTagEnumA 5 |_| Ok(0);
    acmMetrics 3 |x| { zero(x, 2)?; Ok(0) };
};
pub const FILMS: &[Api] = apis! { "msvfw32.dll";
    ICOpen 3 |_| Ok(0);
    ICClose 1 |_| Ok(0);
    ICInfo 3 |_| Ok(0);
    ICGetInfo 3 |_| Ok(0);
    ICRemove 3 |_| Ok(FALSE);
    ICSendMessage 4 |_| Ok(0);
};
pub const NAMES: &[Api] = apis! { "rpcrt4.dll"; UuidCreate 1 |x| { let b = x.k.random(16); x.put(x.a(0)?, &b, Origin::Random)?; Ok(0) }; };
pub const MODULES: &[Api] = apis! { "psapi.dll";
    GetModuleInformation 4 |x| {
        let h = x.a(1)?;
        let Some(m) = x.k.modules.iter().find(|m| m.base == h).map(|m| [m.base, m.size, m.entry]) else { return Ok(x.err(NO_HANDLE)) };
        x.put(x.a(2)?, &m.map(u32::to_le_bytes).concat(), Origin::Other)?;
        Ok(TRUE)
    };
    EmptyWorkingSet 1 |_| Ok(TRUE);
    InitializeProcessForWsWatch 1 |x| Ok(x.err(5));
    QueryWorkingSet 3 |x| Ok(x.err(5));
    GetWsChanges 3 |x| Ok(x.err(5));
    EnumDeviceDrivers 3 |x| { zero(x, 2)?; Ok(TRUE) };
    GetDeviceDriverBaseNameA 3 |x| Ok(x.err(NO_HANDLE));
    GetDeviceDriverBaseNameW 3 |x| Ok(x.err(NO_HANDLE));
    GetDeviceDriverFileNameA 3 |x| Ok(x.err(NO_HANDLE));
    GetDeviceDriverFileNameW 3 |x| Ok(x.err(NO_HANDLE));
    GetMappedFileNameA 4 |x| Ok(x.err(1006));
    GetMappedFileNameW 4 |x| Ok(x.err(1006));
    GetModuleBaseNameA 4 |x| { let p = base(&x.k.procs[misc::whose(x)?].path).to_string(); x.out_s::<false>(x.a(2)?, x.a(3)?, &p) };
    GetModuleFileNameExA 4 |x| { let p = x.k.procs[misc::whose(x)?].path.clone(); x.out_s::<false>(x.a(2)?, x.a(3)?, &p) };
};
/// 설치 관리자(MSI)로 깔린 것이 하나도 없다.
pub const INSTALLED: &[Api] = apis! { "msi.dll";
    MsiEnumRelatedProductsW 4 |_| Ok(259);
    MsiGetProductInfoW 4 |_| Ok(1605);
    MsiQueryProductStateW 1 |_| Ok(INVALID);
    MsiCloseHandle 1 |_| Ok(NO_HANDLE);
};
