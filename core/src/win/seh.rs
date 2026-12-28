//! 예외를 프로그램에 알리는 길. CPU 오류가 나면 그때의 레지스터를 스택에 적어 두고 ntdll의 처리 코드로 보낸다.
//! 처리기를 찾아 부르는 일은 가짜 PC 안의 ntdll(guest/ntdll.c)이 한다.
use super::*;
use crate::apis;

pub const NTDLL: &[Api] = apis! { "ntdll.dll";
    RtlGetVersion 1 |x| { super::kernel::version_ex(x, 276)?; Ok(0) };
    NtReadFile 9 |x| nt_io(x, false);
    NtWriteFile 9 |x| nt_io(x, true);
    NtQueryInformationProcess 5 super::process::information;
    NtQuerySystemInformation 4 super::os::system_information;
    NtOpenProcessToken 3 |x| { x.put_ptr(x.a(2)?, super::misc::TOKEN)?; Ok(0) };
    NtOpenProcessTokenEx 4 |x| { x.put_ptr(x.a(3)?, super::misc::TOKEN)?; Ok(0) };
    NtOpenThreadToken 4 |_| Ok(0xc000_007c); // 스레드가 빌려 온 신분은 없다
    NtOpenThreadTokenEx 5 |_| Ok(0xc000_007c);
    NtQueryInformationToken 5 |x| {
        if super::misc::token_info(x)? != 0 {
            return Ok(0);
        }
        // 크기가 모자랄 때와 모르는 것을 물을 때만 실패한다
        Ok(if x.a(1)? == 1 || matches!(x.a(1)?, 2..=6 | 8 | 12 | 18 | 20 | 26 | 29) { 0xc000_0023 } else { 0xc000_0003 })
    };
    NtSetInformationToken 4 |_| Ok(0);
    NtShutdownSystem 1 |_| Ok(0xc000_0061);
    NtSetSystemPowerState 3 |_| Ok(0xc000_0061);
    NtClose 1 |x| { let h = x.a(0)?; Ok(if super::kernel::let_go(x, h)? != 0 { 0 } else { 0xc000_0008 }) };
    RtlNtStatusToDosError 1 |x| Ok(match x.a(0)? { 0 => 0, 0xc000_0011 => 38, 0xc000_014b => 109, 0xc000_0008 => 6, 0xc000_0022 => 5, 0xc000_0061 => 1314, _ => 317 });
    // 디버거에 보내는 말은 받아 줄 디버거가 없다.
    DbgPrint 0 |_| Ok(0);
    DbgPrintEx 0 |_| Ok(0);
    vDbgPrintEx 4 |_| Ok(0);
    vDbgPrintExWithPrefix 5 |_| Ok(0);
    RtlAssert 4 |_| Ok(0);
    NtContinue 2 |x| { let b = x.m.read_bytes(x.a(0)?, size(x.c.long) as u32)?; load(x.c, &b); Err(Stop::Jump) };
    ZhRaise 1 raise;
    ZhCrash 1 |x| { let v = x.look(x.a(0)?, RECORD)?; Err(end(&v)) };
    RtlCaptureContext 1 capture;
};

fn nt_io(x: &mut Ctx, write: bool) -> R {
    use super::kernel::*;
    let w = x.k.cell();
    let (h, io, buf, n, off) = (x.a(0)?, x.a(4)?, x.a(5)?, x.a(6)?, x.a(7)?);
    let at = if off == 0 { None } else { Some(x.m.load(off, 8)?) };
    let ok = if write { io_write(x, h, buf, n, io + w, 0, at)? } else { io_read(x, h, buf, n, io + w, 0, at)? };
    let std = matches!(x.k.hnd(h), Some(Handle::Std(_)));
    let st = match (ok, last_error(x)?) {
        (1, _) if x.k.last_io == 0 && n > 0 && !write => if std { 0xc000_014b } else { 0xc000_0011 },
        (1, _) => 0,
        (_, 38) => 0xc000_0011,
        (_, 109) => 0xc000_014b,
        (_, 5) => 0xc000_0022,
        _ => 0xc000_0008,
    };
    if x.k.long {
        x.put32(io + 4, 0)?;
        x.put32(io + 12, 0)?;
    }
    x.put32(io, st)?;
    Ok(st)
}
/// 다른 스레드의 레지스터 보기와 바꾸기
pub const CONTEXTS: &[Api] = apis! { "kernel32.dll";
    RtlCaptureContext 1 capture;
    GetThreadContext 2 get_context;
    SetThreadContext 2 set_context;
};
fn get_context(x: &mut Ctx) -> R {
    let (h, p) = (x.a(0)?, x.a(1)?);
    let Some(i) = sched::thread_of(x, h) else { return Ok(x.err(6)) };
    let c = if i == x.k.cur { x.c.clone() } else { x.k.threads[i].cpu.clone() };
    let mut b = save(&c);
    let at = if c.long { 0x30 } else { 0 };
    let f = x.m.read(p + at, 4)?;
    b[at as usize..at as usize + 4].copy_from_slice(&f.to_le_bytes());
    if !c.long && f & 0x20 != 0x20 {
        b.truncate(0xcc); // 뒤쪽(SSE 칸)은 달라고 할 때만 있다
    }
    x.put(p, &b, Origin::Other)?;
    Ok(TRUE)
}
/// 깃발에 적힌 묶음만 바꾼다.
fn set_context(x: &mut Ctx) -> R {
    let (h, p) = (x.a(0)?, x.a(1)?);
    let Some(i) = sched::thread_of(x, h) else { return Ok(x.err(6)) };
    if i == x.k.cur {
        return Ok(x.err(5));
    }
    let long = x.k.threads[i].cpu.long;
    let n = x.m.read_bytes(p, if long { CONTEXT64 as u32 } else { 0xcc })?;
    if long {
        load(&mut x.k.threads[i].cpu, &n);
        return Ok(TRUE);
    }
    let f = u32::from_le_bytes(n[..4].try_into().unwrap());
    let mut b = save(&x.k.threads[i].cpu);
    for (bit, r) in [(1, 0xb8..0xcc), (2, 0x9c..0xb8), (4, 0x8c..0x9c), (8, 0x1c..0x8c)] {
        if f & bit != 0 {
            b[r.clone()].copy_from_slice(&n[r]);
        }
    }
    load(&mut x.k.threads[i].cpu, &b);
    Ok(TRUE)
}
pub const CONTEXT: usize = 0x2cc;
pub const CONTEXT64: usize = 0x4d0;
fn size(long: bool) -> usize {
    if long { CONTEXT64 } else { CONTEXT }
}
/// EXCEPTION_RECORD: 번호, 깃발, 앞의 기록, 자리, 뒤에 붙은 수의 개수, 붙은 수 열다섯
const RECORD: &str = "ddppdppppppppppppppp";
fn end(rec: &[u32]) -> Stop {
    Stop::Crash(why(rec[0], &[rec[5], rec[6]], rec[3]))
}
/// CONTEXT(64비트)에서 레지스터 번호 순서로 놓인 첫 칸(RAX)
const REGS: usize = 0x78;
fn save64(c: &Cpu) -> Vec<u8> {
    let mut b = vec![0u8; CONTEXT64];
    let mut w = |o: usize, v: &[u8]| b[o..o + v.len()].copy_from_slice(v);
    w(0x30, &0x0010_001fu32.to_le_bytes());
    w(0x34, &c.mxcsr.to_le_bytes());
    // 조각(세그먼트) 번호: 코드 33, 자료 2b, 스레드 정보를 가리키는 FS 53
    for (i, v) in [0x33u16, 0x2b, 0x2b, 0x53, 0x2b, 0x2b].iter().enumerate() {
        w(0x38 + 2 * i, &v.to_le_bytes());
    }
    w(0x44, &c.fl.to_le_bytes());
    for (i, r) in c.r.iter().enumerate() {
        w(REGS + 8 * i, &r.to_le_bytes());
    }
    w(REGS + 128, &c.full(c.eip).to_le_bytes());
    let mut x = c.fpu.save();
    for (i, v) in c.x.iter().enumerate() {
        x[160 + 16 * i..176 + 16 * i].copy_from_slice(v);
    }
    x[24..28].copy_from_slice(&c.mxcsr.to_le_bytes());
    w(0x100, &x);
    b
}
fn load64(c: &mut Cpu, b: &[u8]) {
    let d = |o: usize| u32::from_le_bytes(b[o..o + 4].try_into().unwrap());
    let q = |o: usize| u64::from_le_bytes(b[o..o + 8].try_into().unwrap());
    let f = d(0x30);
    for i in 0..16 {
        // RSP는 "흐름" 묶음이고 나머지는 "정수" 묶음이다
        if f & if i == ESP { 1 } else { 2 } != 0 {
            c.r[i] = q(REGS + 8 * i);
        }
    }
    if f & 1 != 0 {
        (c.eip, c.fl) = (c.near(q(REGS + 128)), d(0x44));
    }
    if f & 8 != 0 {
        let x = &b[0x100..0x300];
        c.fpu.load(x);
        for (i, v) in c.x.iter_mut().enumerate() {
            v.copy_from_slice(&x[160 + 16 * i..176 + 16 * i]);
        }
        c.mxcsr = d(0x34);
    }
}

/// 진짜 윈도우의 CONTEXT와 같은 모양
fn save(c: &Cpu) -> Vec<u8> {
    if c.long {
        return save64(c);
    }
    let mut b = vec![0u8; CONTEXT];
    let mut w = |o: usize, v: u32| b[o..o + 4].copy_from_slice(&v.to_le_bytes());
    w(0, 0x1003f);
    let r = c.r.map(|v| v as u32);
    let v = [0, 0x3b, 0x23, 0x23, r[EDI], r[ESI], r[EBX], r[EDX], r[ECX], r[EAX], r[EBP], c.eip, 0x1b, c.fl, r[ESP], 0x23];
    for (i, v) in v.into_iter().enumerate() {
        w(0x8c + 4 * i, v);
    }
    let mut x = c.fpu.save();
    for i in 0..8 {
        x[160 + 16 * i..176 + 16 * i].copy_from_slice(&c.x[i]);
    }
    x[24..28].copy_from_slice(&c.mxcsr.to_le_bytes());
    b[0x1c..0x1e].copy_from_slice(&x[0..2]);
    b[0x20..0x22].copy_from_slice(&x[2..4]);
    b[0xcc..].copy_from_slice(&x);
    b
}
fn load(c: &mut Cpu, b: &[u8]) {
    if c.long {
        return load64(c, b);
    }
    let g = |o: usize| u32::from_le_bytes(b[o..o + 4].try_into().unwrap());
    let l = |o: usize| g(o) as u64;
    let f = g(0);
    if f & 2 != 0 {
        (c.r[EDI], c.r[ESI], c.r[EBX], c.r[EDX], c.r[ECX], c.r[EAX]) = (l(0x9c), l(0xa0), l(0xa4), l(0xa8), l(0xac), l(0xb0));
    }
    if f & 1 != 0 {
        (c.r[EBP], c.eip, c.fl, c.r[ESP]) = (l(0xb4), g(0xb8), g(0xc0), l(0xc4));
    }
    if f & 0x20 != 0 {
        let x = &b[0xcc..0x2cc];
        c.fpu.load(x);
        for i in 0..8 {
            c.x[i].copy_from_slice(&x[160 + 16 * i..176 + 16 * i]);
        }
        c.mxcsr = u32::from_le_bytes(x[24..28].try_into().unwrap());
    }
}
/// 이 함수에서 돌아간 뒤의 레지스터
fn leave(x: &Ctx, c: &mut Cpu, args: u32) -> Result<(), Stop> {
    Ok(c.back(x.m, args)?)
}
fn raise(x: &mut Ctx) -> R {
    let rec = x.m.read_bytes(x.a(0)?, x.k.pick((80, 152)))?;
    let mut c = x.c.clone();
    leave(x, &mut c, 1)?;
    *x.c = c;
    dispatch(x.c, x.m, x.k, &rec)?;
    Err(Stop::Jump)
}

pub fn record(k: &Kernel, code: u32, addr: u32, info: &[u32]) -> Vec<u8> {
    let mut v = vec![code, 0, 0, addr, info.len() as u32];
    v.extend(info);
    v.resize(20, 0);
    k.laid(RECORD, &v)
}
/// 기록과 레지스터를 스택에 쌓고 처리 코드로 뛴다. 쌓을 스택마저 없으면 여기서 끝난다.
pub fn dispatch(c: &mut Cpu, m: &mut Mem, k: &Kernel, rec: &[u8]) -> Result<(), Stop> {
    let at = shape::spots(RECORD, c.long);
    let v: Vec<u32> = at[..20].iter().map(|a| u32::from_le_bytes(rec[*a as usize..*a as usize + 4].try_into().unwrap())).collect();
    if k.dispatch == 0 {
        return Err(end(&v));
    }
    let made = if c.long { stack64(c, m, rec) } else { stack32(c, m, rec) };
    made.map_err(|_| end(&v))?;
    c.eip = k.dispatch;
    c.fl &= !DF;
    Ok(())
}
fn stack32(c: &mut Cpu, m: &mut Mem, rec: &[u8]) -> Result<(), crate::cpu::Trap> {
    let ctx = (c.r32(ESP) & !3).wrapping_sub(CONTEXT as u32);
    let r = ctx.wrapping_sub(80);
    let sp = r.wrapping_sub(12);
    let args: Vec<u8> = [0, r, ctx].iter().flat_map(|v: &u32| v.to_le_bytes()).collect();
    m.write_bytes(ctx, &save(c))?;
    m.write_bytes(r, rec)?;
    m.write_bytes(sp, &args)?;
    c.r[ESP] = sp as u64;
    Ok(())
}
/// 64비트의 처리 코드(guest/seh64.S)는 스택 위쪽부터 이렇게 놓인 것으로 안다: 멈춘 자리 다섯 칸, 기록, 레지스터.
/// 스택을 거꾸로 푸는 코드도 이 모양을 보고 멈춘 자리까지 이어서 푼다.
fn stack64(c: &mut Cpu, m: &mut Mem, rec: &[u8]) -> Result<(), crate::cpu::Trap> {
    let old = c.r32(ESP);
    let frame = (old & !15).wrapping_sub(128 + 0x28); // 함수가 스택 아래 128바이트를 몰래 쓰고 있을 수도 있다
    let ctx = frame.wrapping_sub(0xa0 + CONTEXT64 as u32 + 8) & !15;
    let r = ctx + CONTEXT64 as u32;
    let stop: Vec<u8> = [c.full(c.eip), 0x33, c.fl as u64, c.r[ESP], 0x2b].iter().flat_map(|v| v.to_le_bytes()).collect();
    m.write_bytes(ctx, &save64(c))?;
    m.write_bytes(r, rec)?;
    m.write_bytes(r + 0xa0, &stop)?;
    c.r[ESP] = ctx as u64;
    (c.r[ECX], c.r[EDX]) = (r as u64, ctx as u64);
    Ok(())
}

/// 처리되지 않은 예외를 사람 말로
pub fn why(code: u32, info: &[u32], addr: u32) -> String {
    let w = match code {
        0xc000_0005 if info[1] == addr && info[0] != 1 => return format!("실행할 수 없는 주소 0x{addr:08x}로 뛰었어요 (주소 0x{addr:08x})"),
        0xc000_0005 => format!("{} 수 없는 주소 0x{:08x}", if info[0] == 1 { "쓸" } else { "읽을" }, info[1]),
        0xc000_0094 | 0xc000_0095 => "0으로 나눴어요".into(),
        0xc000_008e => "실수를 0으로 나눴어요".into(),
        0xc000_0090 | 0xc000_0092 => "실수로 할 수 없는 셈을 했어요".into(),
        0xc000_0091 => "실수가 담을 수 없을 만큼 커졌어요".into(),
        0x8000_0003 => "디버거를 부르는 명령을 만났어요".into(),
        0xc000_0096 => "허락되지 않은 명령이에요".into(),
        0xc000_001d => "일부러 멈추는 명령을 만났어요".into(),
        0xe06d_7363 => "프로그램이 던진 오류를 아무도 받지 않았어요".into(),
        c => format!("처리하지 못한 예외 0x{c:08x}"),
    };
    format!("{w} (주소 0x{addr:08x})")
}
/// 부른 쪽으로 돌아간 순간의 레지스터를 적어 준다.
fn capture(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    let mut c = x.c.clone();
    leave(x, &mut c, 1)?;
    let b = save(&c);
    // 64비트는 xmm까지만 적는다. 실제 윈도우도 그래서, 뒤쪽이 짧은 묶음을 건네는 프로그램이 있다(프리 파스칼).
    let n = if x.k.long { 0x300 } else { b.len() };
    x.m.write_bytes(a, &b[..n])?;
    Ok(0)
}
