//! psapi: 켜져 있는 프로그램과 올라와 있는 DLL을 묻는 함수들. 윈도우 7부터는 kernel32에도 K32를 붙인 이름으로 있다.
use super::process::{list, module_name, modules, of};
use super::*;

const DISK: &str = "\\Device\\HarddiskVolume1";
/// 드라이버라고 보여 줄 것들. 어느 PC에나 있는 둘만 있다.
const DRIVERS: [(u32, &str); 2] = [(0x804d_7000, "ntkrnlpa.exe"), (0x806d_0000, "hal.dll")];

/// 커널이 부르는 이름으로 바꾼다. C: 대신 몇 번째 디스크인지가 앞에 온다.
fn device(p: &str) -> String {
    format!("{DISK}{}", p.strip_prefix("C:").unwrap_or(p))
}
fn processes(x: &mut Ctx) -> R {
    let v: Vec<u32> = list(x).iter().map(|p| p.0).take(x.a(1)? as usize / 4).collect();
    for (i, p) in v.iter().enumerate() {
        x.put32(x.a(0)? + 4 * i as u32, *p)?;
    }
    x.put32(x.a(2)?, 4 * v.len() as u32)?;
    Ok(TRUE)
}
fn image<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = of(x, x.a(0)?) else { return Ok(x.err(6)) };
    let p = device(&x.k.procs[p].path);
    if x.a(2)? as usize <= p.chars().count() {
        return Ok(x.err(122));
    }
    x.out_s::<W>(x.a(1)?, x.a(2)?, &p)
}
/// 그 주소에 펼쳐져 있는 파일의 이름. 실행 파일과 DLL만 안다.
fn mapped<const W: bool>(x: &mut Ctx) -> R {
    let Some(p) = of(x, x.a(0)?) else { return Ok(x.err(6)) };
    let a = x.a(1)?;
    let hit = x.k.modules.iter().find(|m| p == x.k.proc && (m.base..m.base + m.size.max(1)).contains(&a)).map(|m| device(&m.path));
    let Some(n) = hit else { return Ok(x.err(998)) };
    x.out_s::<W>(x.a(2)?, x.a(3)?, &n)
}
fn module_info(x: &mut Ctx) -> R {
    let h = x.a(1)?;
    let Some(m) = x.k.modules.iter().find(|m| m.base == h).map(|m| [m.base, m.size, m.entry]) else { return Ok(x.err(6)) };
    x.lay(x.a(2)?, "pdp", &m)?;
    Ok(TRUE)
}
fn drivers(x: &mut Ctx) -> R {
    let w = x.k.cell();
    let (out, room) = (x.a(0)?, x.a(1)? / w);
    for (i, d) in DRIVERS.iter().take(room as usize).enumerate() {
        x.put_ptr(out + w * i as u32, d.0)?;
    }
    x.put32(x.a(2)?, w * DRIVERS.len() as u32)?;
    Ok(TRUE)
}
fn driver<const W: bool, const FULL: bool>(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    let Some((_, n)) = DRIVERS.iter().find(|d| d.0 == a) else { return Ok(x.err(6)) };
    let n = if FULL { format!("\\SystemRoot\\system32\\{n}") } else { n.to_string() };
    x.out_s::<W>(x.a(1)?, x.a(2)?, &n)
}
fn memory(x: &mut Ctx) -> R {
    let Some(i) = of(x, x.a(0)?) else { return Ok(x.err(6)) };
    let (p, n) = (x.a(1)?, x.a(2)?);
    if n < 8 + 8 * x.k.cell() {
        return Ok(x.err(122));
    }
    let used = x.m.pages(i as u32) as u32 * 4096;
    // 크기, 모자란 쪽 수, 가장 많이 쓴 때, 지금, (장부 넷), 지금 약속한 크기, 가장 컸던 약속, 혼자 쓰는 크기
    let mut b = x.k.laid("ddppppppppp", &[n, used / 4096, used, used, 0, 0, 0, 0, used, used, used]);
    b.truncate(n as usize);
    x.put(p, &b, Origin::Other)?;
    Ok(TRUE)
}
fn performance(x: &mut Ctx) -> R {
    let (p, n) = (x.a(0)?, x.a(1)?);
    let size = x.k.pick((56, 104));
    if n < size {
        return Ok(x.err(24));
    }
    let threads = list(x).iter().map(|p| p.3).sum();
    let v = [size, 0x3_0000, 0x18_0000, 0x4_0000, 0x4_0000, 0x3_0000, 0x1_0000, 0x4000, 0x3000, 0x1000, 4096, 9000, list(x).len() as u32, threads];
    x.lay(p, "dppppppppppddd", &v)?;
    Ok(TRUE)
}
/// 물어본 주소마다 그 쪽이 메모리에 있는지 답한다.
fn working(x: &mut Ctx) -> R {
    let (p, n) = (x.a(1)?, x.a(2)?);
    let w = x.k.cell();
    for i in 0..n / (2 * w) {
        let a = x.ptr(p + 2 * w * i)?;
        let v = x.m.prot(a).map_or(0, |_| 1 | 4 << 4); // 있음, 읽고 쓸 수 있음
        x.put_ptr(p + 2 * w * i + w, v)?;
    }
    Ok(TRUE)
}

/// 같은 함수를 두 DLL에 싣는다. psapi의 이름 그대로와, kernel32의 K32가 붙은 이름.
macro_rules! both {
    ($($name:ident $args:literal $f:expr;)*) => {
        pub const PSAPI: &[Api] = &[$(Api { dll: "psapi.dll", name: stringify!($name), args: $args, f: $f }),*];
        pub const K32: &[Api] = &[$(Api { dll: "kernel32.dll", name: concat!("K32", stringify!($name)), args: $args, f: $f }),*];
    };
}
both! {
    EnumProcesses 3 processes;
    GetProcessImageFileNameA 3 image::<false>;
    GetProcessImageFileNameW 3 image::<true>;
    EnumProcessModules 4 modules;
    EnumProcessModulesEx 5 modules;
    GetModuleFileNameExA 4 module_name::<false, true>;
    GetModuleFileNameExW 4 module_name::<true, true>;
    GetModuleBaseNameA 4 module_name::<false, false>;
    GetModuleBaseNameW 4 module_name::<true, false>;
    GetModuleInformation 4 module_info;
    GetMappedFileNameA 4 mapped::<false>;
    GetMappedFileNameW 4 mapped::<true>;
    EnumDeviceDrivers 3 drivers;
    GetDeviceDriverBaseNameA 3 driver::<false, false>;
    GetDeviceDriverBaseNameW 3 driver::<true, false>;
    GetDeviceDriverFileNameA 3 driver::<false, true>;
    GetDeviceDriverFileNameW 3 driver::<true, true>;
    GetProcessMemoryInfo 3 memory;
    GetPerformanceInfo 2 performance;
    QueryWorkingSetEx 3 working;
    // 쓰지 않는 메모리를 내놓으라는 부탁. 내놓을 것이 없어도 성공이다
    EmptyWorkingSet 1 |_| Ok(TRUE);
    InitializeProcessForWsWatch 1 |_| Ok(TRUE);
    GetWsChanges 3 |x| Ok(x.err(259));
}
