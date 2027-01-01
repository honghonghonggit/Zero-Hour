//! 가짜 PC의 얼굴. 프로그램이 "지금 분석 중인가"를 물을 때 하는 답을 바꿔 준다(DESIGN 4.20).
//! 평소의 답은 디버거도 가상 PC도 아니지만, 사람이 쓴 흔적이 없는 작은 컴퓨터다. 숨는 프로그램은 어느 한쪽에서만 본모습을 보인다.
//! 답 하나가 한 비트다. 하나씩 되돌려 보면 어느 답을 보고 얌전한 척했는지 알 수 있다.

use super::process::PEB;
use super::shape::at;
use super::*;
use crate::mem::Mem;
use std::rc::Rc;

pub const MOUSE: u32 = 1;
pub const TOUCH: u32 = 2;
pub const RECENT: u32 = 4;
pub const MEMORY: u32 = 8;
pub const CPUS: u32 = 16;
pub const DISK: u32 = 32;
pub const LONG: u32 = 64;
pub const DEBUGGER: u32 = 128;
pub const CPUID: u32 = 256;
pub const TRACES: u32 = 512;
pub const TOOLS: u32 = 1024;
/// 사람이 쓰는 PC처럼
pub const HUMAN: u32 = MOUSE | TOUCH | RECENT | MEMORY | CPUS | DISK | LONG;
/// 분석하는 PC처럼
pub const LAB: u32 = DEBUGGER | CPUID | TRACES | TOOLS;

/// 바꾼 답을 사람의 말로
pub const WORDS: [(u32, &str); 11] = [
    (MOUSE, "마우스가 움직임"), (TOUCH, "방금 누가 마우스나 글쇠를 만졌음"), (RECENT, "최근에 연 문서가 많음"), (MEMORY, "메모리가 16GB"), (CPUS, "CPU가 8개"), (DISK, "디스크가 512GB"), (LONG, "켠 지 사흘이 지남"),
    (DEBUGGER, "디버거가 붙어 있음"), (CPUID, "CPU가 가상 PC 안이라고 답함"), (TRACES, "가상 PC의 파일과 설정이 있음"), (TOOLS, "분석 도구가 켜져 있음"),
];

/// 목록에 끼워 넣는 것들
pub const RUNNING: [(u32, &str); 3] = [(2904, "vmtoolsd.exe"), (2936, "x64dbg.exe"), (2968, "Wireshark.exe")];
const DRIVERS: [&str; 5] = ["vmmouse.sys", "vmhgfs.sys", "VBoxGuest.sys", "VBoxMouse.sys", "VBoxSF.sys"];
const PAPERS: [&str; 12] = ["가계부", "휴가 계획", "이력서", "회의록", "영수증", "여행 사진", "발표 자료", "레시피", "주소록", "계약서", "할 일", "편지"];

/// 프로그램이 첫 명령을 실행하기 전에 얼굴을 바꾼다.
pub fn put_on(k: &mut Kernel, m: &mut Mem, face: u32, n: u64) {
    k.face = face;
    dress(k, m);
    if face & CPUS != 0 {
        Rc::make_mut(&mut k.env).iter_mut().filter(|e| e.0 == "NUMBER_OF_PROCESSORS").for_each(|e| e.1 = "8".into());
        // 환경 변수는 이미 메모리에 놓여 있다. 자릿수가 같아 한 글자만 바꾸면 된다
        for (at, w) in [(k.env_a, 1u32), (k.env_w, 2)] {
            let key = b"NUMBER_OF_PROCESSORS=";
            let hit = (0..32768).find(|i| key.iter().enumerate().all(|(j, c)| m.read(at + (i + j as u32) * w, w) == Ok(*c as u32)));
            if let Some(i) = hit {
                let _ = m.write(at + (i + key.len() as u32) * w, b'8' as u32, w);
            }
        }
    }
    if face & RECENT != 0 {
        let dir = "C:\\Zero-Hour\\AppData\\Microsoft\\Windows\\Recent";
        k.mkdirs(dir);
        for i in 0..36 {
            k.create(&format!("{dir}\\{} {}.lnk", PAPERS[i % 12], i / 12 + 1), vec![0x4c, 0, 0, 0], 0x20, n);
        }
    }
    if face & TRACES != 0 {
        DRIVERS.iter().for_each(|d| k.create(&format!("C:\\Windows\\System32\\drivers\\{d}"), b"MZ".to_vec(), 0x20, n));
        let reg = Rc::make_mut(&mut k.reg);
        let mut put = |dir: &str, name: &str, v: &str| {
            let p = format!("HKLM\\{dir}\\{name}");
            reg.insert(p.to_lowercase(), (p, u32::from(!name.is_empty()), if name.is_empty() { vec![] } else { v.encode_utf16().chain([0]).flat_map(u16::to_le_bytes).collect() }));
        };
        put("SOFTWARE\\VMware, Inc.\\VMware Tools", "", "");
        put("SOFTWARE\\VMware, Inc.\\VMware Tools", "InstallPath", "C:\\Program Files\\VMware\\VMware Tools\\");
        put("SOFTWARE\\Oracle\\VirtualBox Guest Additions", "", "");
        put("SOFTWARE\\Oracle\\VirtualBox Guest Additions", "Version", "7.0.20");
        put("HARDWARE\\DESCRIPTION\\System", "SystemBiosVersion", "VBOX   - 1");
        put("HARDWARE\\DESCRIPTION\\System", "VideoBiosVersion", "Oracle VM VirtualBox Version 7.0.20");
    }
}
/// 켜지는 프로그램마다 제 프로그램 정보(PEB)에 적어 두는 것
pub fn dress(k: &Kernel, m: &mut Mem) {
    if k.face & CPUS != 0 {
        let _ = m.write(PEB + k.pick(at::CPUS), 8, 4);
    }
    if k.face & DEBUGGER != 0 {
        let _ = m.write(PEB + 2, 1, 1);
        let _ = m.write(PEB + if k.long { 0xbc } else { 0x68 }, 0x70, 4);
    }
}
impl Kernel {
    pub fn wears(&self, bit: u32) -> bool {
        self.face & bit != 0
    }
    /// 가짜 PC를 켠 지 얼마나 되었나(ms). 프로그램을 켜기 전까지의 시간이다
    pub fn uptime(&self) -> u64 {
        if self.wears(LONG) { 3 * 86_400_000 + 4_321_000 } else { kernel::UPTIME }
    }
}
/// 창 부품 쪽에서 물어 온 것의 답. 0이면 평소대로 하라는 뜻이다.
pub fn asked(x: &mut Ctx) -> R {
    let (code, from) = (x.a(0)?, x.a(1)?);
    let ms = x.ms();
    Ok(match code {
        // 손이 멈췄다 움직였다 하는 것처럼, 0.3초마다 다른 자리. 창이 쓰는 진짜 마우스 자리는 건드리지 않는다
        1 if x.k.wears(MOUSE) && x.by_own(from) => {
            let t = (ms / 300) as u32;
            300 + t * 37 % 311 | (200 + t * 53 % 257) << 16
        }
        // 마지막으로 만진 때. GetTickCount와 같은 시계로 답한다
        2 => (x.k.uptime() + if x.k.wears(TOUCH) { ms.saturating_sub(150) } else { x.a(2)? as u64 }) as u32,
        3 if x.k.wears(TOOLS) => {
            let s = x.s::<true>(x.a(2)?)?.to_lowercase();
            probe::TOOL.iter().any(|w| s.contains(w)) as u32
        }
        _ => 0,
    })
}
/// CPUID 명령이 끝난 뒤 답을 고친다.
pub fn cpuid(c: &mut crate::cpu::Cpu, leaf: u32) {
    use crate::cpu::{EAX, EBX, ECX, EDX};
    let word = |s: &[u8]| u32::from_le_bytes(s.try_into().unwrap()) as u64;
    match leaf {
        1 => c.r[ECX] |= 1 << 31,
        0x4000_0000 => (c.r[EAX], c.r[EBX], c.r[ECX], c.r[EDX]) = (0x4000_0010, word(b"VMwa"), word(b"reVM"), word(b"ware")),
        _ => {}
    }
}
