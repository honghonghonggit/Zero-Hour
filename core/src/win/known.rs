//! 진짜 윈도우에는 있지만 가짜 PC에는 아직 없는 함수.
//! 프로그램을 세우지 않고 그 함수가 실패했다고 답한다. 윈도우 함수는 언제든 실패할 수 있어서 대부분의 프로그램이 알아서 넘어간다.
//! 대신 어느 함수에 그렇게 답했는지 반드시 사건으로 남긴다. 진짜 PC와 다르게 움직였을 수 있기 때문이다.
use super::Ctx;

/// scripts/winnames.py가 만든다. "DLL 이름@인자수 …", 이름 앞 한 글자는 바로 앞 이름과 겹치는 글자 수다.
const NAMES: &str = include_str!("../../assets/winnames.txt");

/// 만든 함수가 하나도 없어도 윈도우에 늘 있는 DLL. 불러오면 올라오고, 그 안의 함수를 부르면 실패한다.
/// 그래픽 카드나 영상을 다루는 것은 뺀다. 없다고 하면 평범한 그리기로 넘어가는 프로그램이 많다.
pub fn dlls() -> impl Iterator<Item = &'static str> {
    const CARD: [&str; 13] = ["d2d1", "dwrite", "dcomp", "d3d8", "d3d9", "d3d10", "d3d11", "dxgi", "dxva2", "evr", "mf", "mfplat", "mfreadwrite"];
    NAMES.lines().filter_map(|l| l.split(' ').next()).filter(|d| !CARD.contains(&d.trim_end_matches(".dll")))
}
#[derive(Clone, Debug, PartialEq)]
pub struct Lost {
    pub dll: String,
    pub name: String,
    /// 진짜 윈도우의 함수일 때, 스택에서 치워야 할 인자 수. 모르는 함수면 실패라고 답할 수도 없다.
    pub args: Option<u8>,
}
impl Lost {
    pub fn new(dll: &str, name: &str) -> Self {
        Lost { dll: dll.into(), name: name.into(), args: args(dll, name) }
    }
    pub fn text(&self) -> String {
        format!("{}의 {}", self.dll, self.name)
    }
}

fn args(dll: &str, name: &str) -> Option<u8> {
    let l = NAMES.lines().find_map(|l| l.strip_prefix(dll)?.strip_prefix(' '))?;
    let mut last = String::new();
    for w in l.split(' ') {
        let (n, k) = w.rsplit_once('@')?;
        last.truncate(n[..1].parse().ok().or_else(|| u8::from_str_radix(&n[..1], 36).ok().map(usize::from))?);
        last.push_str(&n[1..]);
        if last == name {
            return k.parse().ok();
        }
    }
    None
}

/// 그 함수가 실패했을 때 돌려주는 값. 윈도우는 DLL마다 실패를 알리는 약속이 다르다.
pub fn refusal(x: &mut Ctx, f: &Lost) -> u32 {
    /// ERROR_CALL_NOT_IMPLEMENTED
    const NOT_MADE: u32 = 120;
    /// E_NOTIMPL
    const NO_COM: u32 = 0x8000_4001;
    /// STATUS_NOT_IMPLEMENTED
    const NO_NT: u32 = 0xc000_0002;
    let starts = |v: &[&str]| v.iter().any(|p| f.name.starts_with(p));
    let zero = |x: &mut Ctx| x.err(NOT_MADE);
    match f.dll.trim_end_matches(".dll") {
        "advapi32" if starts(&["Reg"]) && !starts(&["Register"]) => NOT_MADE,
        "ntdll" if starts(&["Nt", "Zw", "Rtl", "Ldr"]) => NO_NT,
        "bcrypt" | "ncrypt" => NO_NT,
        // MMSYSERR_NOTSUPPORTED
        "winmm" if starts(&["wave", "midi", "mixer", "joy", "aux", "mci"]) => 8,
        "msacm32" => 8,
        "shell32" if starts(&["SHGet", "SHCreate", "SHBind", "SHParse", "SHOpen", "SHLoad", "SetCurrent", "GetCurrent", "SHAssoc", "SHSet"]) => NO_COM,
        "shlwapi" if starts(&["Assoc", "Url", "SHLoad", "SHCreateStreamOn", "Path", "StrRet"]) && !starts(&["PathIs", "PathFile", "PathFind", "PathMatch"]) => NO_COM,
        "ole32" if starts(&["CoTaskMemAlloc", "OleIsRunning", "OleGetIconOfClass", "CoGetCurrentProcess"]) => 0,
        "ole32" | "oleaut32" | "olepro32" | "oleacc" | "urlmon" | "d2d1" | "d3d10" | "d3d11" | "dxgi" | "dxva2" | "dwrite" | "dcomp" | "dwmapi" | "propsys" | "shcore" | "mf" | "mfplat" | "mfreadwrite" | "evr" | "avrt" | "wer" | "xmllite" | "windowscodecs"
        | "usp10" | "msctf" | "ddraw" | "dinput" | "dinput8" | "dsound" | "quartz" | "msdmo" | "mshtml" | "bluetoothapis" | "vssapi" => NO_COM,
        "uxtheme" if !starts(&["OpenTheme", "Is", "GetWindowTheme", "GetThemeSysColor", "BeginBuffered"]) => NO_COM,
        "netapi32" | "iphlpapi" | "rpcrt4" | "dnsapi" | "wlanapi" | "rasapi32" | "msi" | "dhcpcsvc" | "powrprof" | "wevtapi" | "rstrtmgr" | "tdh" | "traffic" | "ntdsapi" | "mprapi" | "httpapi" => NOT_MADE,
        // ERROR_NO_NETWORK
        "mpr" => 1222,
        // SEC_E_UNSUPPORTED_FUNCTION
        "secur32" | "sspicli" if !starts(&["GetUser", "GetComputer", "Translate"]) => 0x8009_0302,
        // GDI+의 "안 만들었음"
        "gdiplus" => 6,
        // CR_CALL_NOT_IMPLEMENTED
        "cfgmgr32" => 32,
        "setupapi" if starts(&["CM_"]) => 32,
        // PDH_CSTATUS_NO_MACHINE, SQL_ERROR
        "pdh" => 0x8000_07d0,
        "odbc32" => 0xffff,
        "xinput1_3" | "xinput9_1_0" => 1167,
        // SetupDi…처럼 손잡이를 돌려주는 것 가운데 이 둘만 실패가 -1이다
        _ if starts(&["FindFirst", "CreateFile", "SetupDiGetClassDevs", "SetupOpen"]) => {
            x.err(NOT_MADE);
            super::INVALID
        }
        _ => zero(x),
    }
}
