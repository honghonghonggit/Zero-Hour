use super::*;
use crate::apis;
use crate::mem;
use crate::text;
use std::rc::Rc;

pub const K32: &[Api] = apis! { "kernel32.dll";
    // 파일
    CreateFileA 7 create_file::<false>;
    CreateFileW 7 create_file::<true>;
    ReadFile 5 read_file;
    WriteFile 5 write_file;
    SetFilePointer 4 set_pointer;
    SetFilePointerEx 5 set_pointer_ex;
    GetFileSize 2 file_size;
    GetFileSizeEx 2 file_size_ex;
    SetEndOfFile 1 set_end;
    FlushFileBuffers 1 |_| Ok(TRUE);
    GetFileType 1 file_type;
    CloseHandle 1 close;
    ReadFileEx 5 |x| io_ex(x, false);
    WriteFileEx 5 |x| io_ex(x, true);
    BackupRead 7 |x| Ok(x.err(5));
    BackupWrite 7 |x| Ok(x.err(5));
    InitializeProcThreadAttributeList 4 |x| Ok(x.err(50));
    UpdateProcThreadAttribute 7 |x| Ok(x.err(50));
    DeleteProcThreadAttributeList 1 |_| Ok(0);
    ReOpenFile 4 |x| Ok(x.err(6));
    FindFirstFileExA 6 find_first_ex::<false>;
    FindFirstFileExW 6 find_first_ex::<true>;
    CopyFileExW 6 copy_file::<true>;
    MoveFileWithProgressW 5 |x| { let r = x.a(4)? & 1 != 0; rename(x, true, r) };
    FindFirstFileA 2 find_first::<false>;
    FindFirstFileW 2 find_first::<true>;
    FindNextFileA 2 find_next::<false>;
    FindNextFileW 2 find_next::<true>;
    FindClose 1 close;
    MoveFileA 2 |x| rename(x, false, false);
    MoveFileW 2 |x| rename(x, true, false);
    MoveFileExA 3 move_file::<false>;
    MoveFileExW 3 move_file::<true>;
    CopyFileA 3 copy_file::<false>;
    CopyFileW 3 copy_file::<true>;
    DeleteFileA 1 delete_file::<false>;
    DeleteFileW 1 delete_file::<true>;
    CreateDirectoryA 2 make_dir::<false>;
    CreateDirectoryW 2 make_dir::<true>;
    RemoveDirectoryA 1 remove_dir::<false>;
    RemoveDirectoryW 1 remove_dir::<true>;
    GetFileAttributesA 1 get_attr::<false>;
    GetFileAttributesW 1 get_attr::<true>;
    SetFileAttributesA 2 set_attr::<false>;
    SetFileAttributesW 2 set_attr::<true>;
    GetFileTime 4 file_time;
    SetFileTime 4 set_file_time;
    GetFullPathNameA 4 full_path::<false>;
    GetFullPathNameW 4 full_path::<true>;
    GetCurrentDirectoryA 2 |x| { let d = x.k.cwd.clone(); x.out_s::<false>(x.a(1)?, x.a(0)?, &d) };
    GetCurrentDirectoryW 2 |x| { let d = x.k.cwd.clone(); x.out_s::<true>(x.a(1)?, x.a(0)?, &d) };
    SetCurrentDirectoryA 1 set_cwd::<false>;
    SetCurrentDirectoryW 1 set_cwd::<true>;
    GetTempPathA 2 |x| x.out_s::<false>(x.a(1)?, x.a(0)?, "C:\\Zero-Hour\\Temp\\");
    GetTempPathW 2 |x| x.out_s::<true>(x.a(1)?, x.a(0)?, "C:\\Zero-Hour\\Temp\\");
    GetSystemDirectoryA 2 |x| x.out_s::<false>(x.a(0)?, x.a(1)?, "C:\\Windows\\System32");
    GetSystemDirectoryW 2 |x| x.out_s::<true>(x.a(0)?, x.a(1)?, "C:\\Windows\\System32");
    GetWindowsDirectoryA 2 |x| x.out_s::<false>(x.a(0)?, x.a(1)?, "C:\\Windows");
    GetWindowsDirectoryW 2 |x| x.out_s::<true>(x.a(0)?, x.a(1)?, "C:\\Windows");
    GetLogicalDrives 0 |_| Ok(4);
    GetDriveTypeA 1 |x| { let a = x.a(0)?; let s = if a == 0 { "C:".into() } else { x.s::<false>(a)? }; Ok(if s.to_uppercase().starts_with("C:") { 3 } else { 1 }) };
    GetDriveTypeW 1 |x| { let a = x.a(0)?; let s = if a == 0 { "C:".into() } else { x.s::<true>(a)? }; Ok(if s.to_uppercase().starts_with("C:") { 3 } else { 1 }) };
    // 프로세스
    ZhExit 1 |x| { let c = x.a(0)?; process::exit(x, c) };
    ZhLeave 1 |x| { let a = x.a(0)?; process::leave(x, a) };
    TerminateProcess 2 process::terminate;
    GetCommandLineA 0 |x| Ok(x.k.cmd_a);
    GetCommandLineW 0 |x| Ok(x.k.cmd_w);
    GetStartupInfoA 1 startup_info;
    GetStartupInfoW 1 startup_info;
    GetCurrentProcess 0 |_| Ok(INVALID);
    GetCurrentThread 0 |_| Ok(INVALID - 1);
    GetCurrentProcessId 0 |x| Ok(x.k.pid());
    ZhAsked 3 super::face::asked;
    IsDebuggerPresent 0 |x| Ok(x.k.wears(super::face::DEBUGGER) as u32);
    GetEnvironmentStringsA 0 os::env_block::<false>;
    GetEnvironmentStrings 0 os::env_block::<false>;
    GetEnvironmentStringsW 0 os::env_block::<true>;
    FreeEnvironmentStringsA 1 |_| Ok(TRUE);
    FreeEnvironmentStringsW 1 |_| Ok(TRUE);
    GetEnvironmentVariableA 3 env_var::<false>;
    GetEnvironmentVariableW 3 env_var::<true>;
    GetComputerNameA 2 computer_name::<false>;
    GetComputerNameW 2 computer_name::<true>;
    GetVersion 0 |x| Ok(x.k.os.0 | x.k.os.1 << 8 | x.k.os.2 << 16);
    GetVersionExA 1 |x| version_ex(x, 148);
    GetVersionExW 1 |x| version_ex(x, 276);
    GetSystemInfo 1 system_info;
    GetNativeSystemInfo 1 system_info;
    // 메모리
    VirtualAlloc 4 virtual_alloc;
    VirtualFree 3 virtual_free;
    VirtualProtect 4 virtual_protect;
    VirtualQuery 3 virtual_query;
    GetProcessHeap 0 |_| Ok(0x0030_0000);
    HeapCreate 3 |_| Ok(0x0030_0000);
    HeapDestroy 1 |_| Ok(TRUE);
    HeapSetInformation 4 |_| Ok(TRUE);
    HeapAlloc 3 |x| alloc(x, x.a(2)?, x.a(1)? & 8 != 0);
    HeapFree 3 |x| { let a = x.a(2)?; Ok((a == 0 || x.k.heap.free(a)) as u32) };
    HeapReAlloc 4 |x| realloc(x, x.a(2)?, x.a(3)?, x.a(1)? & 8 != 0);
    HeapSize 3 |x| Ok(x.k.heap.size(x.a(2)?).unwrap_or(INVALID));
    LocalAlloc 2 |x| alloc(x, x.a(1)?, x.a(0)? & 0x40 != 0);
    LocalFree 1 |x| { let a = x.a(0)?; Ok(if a == 0 || x.k.heap.free(a) { 0 } else { a }) };
    GlobalAlloc 2 |x| alloc(x, x.a(1)?, x.a(0)? & 0x40 != 0);
    GlobalFree 1 |x| { let a = x.a(0)?; Ok(if a == 0 || x.k.heap.free(a) { 0 } else { a }) };
    GlobalLock 1 |x| x.a(0);
    GlobalUnlock 1 |_| Ok(TRUE);
    // 한 스레드뿐이라 잠금은 늘 성공한다.
    InterlockedIncrement 1 |x| interlocked(x, |v, _| v.wrapping_add(1), true);
    InterlockedDecrement 1 |x| interlocked(x, |v, _| v.wrapping_sub(1), true);
    InterlockedExchange 2 |x| interlocked(x, |_, n| n, false);
    InterlockedExchangeAdd 2 |x| interlocked(x, |v, n| v.wrapping_add(n), false);
    InterlockedCompareExchange 3 |x| { let c = x.a(2)?; let p = x.a(0)?; let v = x.m.read(p, 4)?; if v == c { let n = x.a(1)?; x.put32(p, n)?; } Ok(v) };
    TlsAlloc 0 tls_alloc;
    TlsFree 1 tls_free;
    TlsGetValue 1 |x| { let a = slot(x)?; x.err(0); let v = x.cell_at(a)?; x.give_cell(v) };
    TlsSetValue 2 |x| { let a = slot(x)?; let v = x.a64(1)?; x.put_cell(a, v)?; Ok(TRUE) };
    FlsAlloc 1 tls_alloc;
    FlsFree 1 tls_free;
    FlsGetValue2 1 |x| { let a = slot(x)?; let v = x.cell_at(a)?; x.give_cell(v) };
    TlsGetValue2 1 |x| { let a = slot(x)?; let v = x.cell_at(a)?; x.give_cell(v) };
    FlsGetValue 1 |x| { let a = slot(x)?; let v = x.cell_at(a)?; x.give_cell(v) };
    FlsSetValue 2 |x| { let a = slot(x)?; let v = x.a64(1)?; x.put_cell(a, v)?; Ok(TRUE) };
    // 시계
    GetTickCount 0 |x| { x.ret_from = Origin::Clock; x.event("시계", "", "GetTickCount".into()); Ok((x.ms() + x.k.uptime()) as u32) };
    GetTickCount64 0 |x| { x.ret_from = Origin::Clock; let v = x.ms() + x.k.uptime(); x.give(v) };
    // 쉬는 동안(slept)도 흘러야 한다. 명령 수만 답했더니 "8초만 기다리자"를 이 시계로 재는 프로그램이 영영 기다렸다.
    QueryPerformanceCounter 1 |x| { let v = x.n + x.k.slept * PER_MS; x.put(x.a(0)?, &v.to_le_bytes(), Origin::Clock)?; Ok(TRUE) };
    QueryPerformanceFrequency 1 |x| { x.put(x.a(0)?, &(PER_MS * 1000).to_le_bytes(), Origin::Other)?; Ok(TRUE) };
    GetSystemTimeAsFileTime 1 |x| { let t = now(x, 0); x.put(x.a(0)?, &t.to_le_bytes(), Origin::Clock)?; Ok(0) };
    GetSystemTime 1 |x| { let t = now(x, 0); x.put(x.a(0)?, &system_time(t), Origin::Clock)?; Ok(0) };
    GetLocalTime 1 |x| { let t = now(x, 9); x.put(x.a(0)?, &system_time(t), Origin::Clock)?; Ok(0) };
    FileTimeToSystemTime 2 |x| { let t = u64_at(x, x.a(0)?)?; x.put(x.a(1)?, &system_time(t), Origin::Clock)?; Ok(TRUE) };
    FileTimeToLocalFileTime 2 |x| { let t = u64_at(x, x.a(0)?)? + 9 * HOUR; x.put(x.a(1)?, &t.to_le_bytes(), Origin::Clock)?; Ok(TRUE) };
    // 글자
    MultiByteToWideChar 6 to_wide;
    WideCharToMultiByte 8 to_bytes;
    lstrlenA 1 |x| { let a = x.a(0)?; Ok(if a == 0 { 0 } else { len::<false>(x, a)? }) };
    lstrlenW 1 |x| { let a = x.a(0)?; Ok(if a == 0 { 0 } else { len::<true>(x, a)? }) };
    lstrcpyA 2 |x| { let d = x.a(0)?; str_copy::<false>(x, d, x.a(1)?, u32::MAX) };
    lstrcpyW 2 |x| { let d = x.a(0)?; str_copy::<true>(x, d, x.a(1)?, u32::MAX) };
    lstrcpynA 3 |x| { let d = x.a(0)?; str_copy::<false>(x, d, x.a(1)?, x.a(2)?) };
    lstrcpynW 3 |x| { let d = x.a(0)?; str_copy::<true>(x, d, x.a(1)?, x.a(2)?) };
    lstrcatA 2 |x| { let d = x.a(0)?; let e = d + len::<false>(x, d)?; str_copy::<false>(x, e, x.a(1)?, u32::MAX)?; Ok(d) };
    lstrcatW 2 |x| { let d = x.a(0)?; let e = d + 2 * len::<true>(x, d)?; str_copy::<true>(x, e, x.a(1)?, u32::MAX)?; Ok(d) };
    GetACP 0 |_| Ok(1252);
    GetOEMCP 0 |_| Ok(437);
    IsValidCodePage 1 |x| Ok((x.a(0)? > 3 && text::page(x.a(0)?).is_some()) as u32);
    GetCPInfo 2 cp_info;
    IsDBCSLeadByte 1 |_| Ok(0);
    IsDBCSLeadByteEx 2 |x| Ok(text::lead(x.a(0)?, x.a(1)? as u8) as u32);
    // 모듈
    GetModuleHandleA 1 module_handle::<false>;
    GetModuleHandleW 1 module_handle::<true>;
    GetModuleFileNameA 3 module_name::<false>;
    GetModuleFileNameW 3 module_name::<true>;
    FreeLibrary 1 |_| Ok(TRUE);
    DisableThreadLibraryCalls 1 |_| Ok(TRUE);
    GetProcAddress 2 proc_address;
    ZhLoad 4 zh_load;
    ZhDrop 1 zh_drop;
    // 그 밖
    GetLastError 0 |x| last_error(x);
    SetLastError 1 |x| { let e = x.a(0)?; x.err(e); Ok(0) };
    OutputDebugStringA 1 |_| Ok(0);
    OutputDebugStringW 1 |_| Ok(0);
    IsProcessorFeaturePresent 1 |x| Ok(matches!(x.a(0)?, 2 | 3 | 6 | 8 | 10 | 12 | 13 | 36 | 37 | 38) as u32 | (x.k.long && x.a(0)? == 14) as u32);
    EncodePointer 1 |x| { let v = x.a64(0)?; x.give_cell(v) };
    DecodePointer 1 |x| { let v = x.a64(0)?; x.give_cell(v) };
    GetStdHandle 1 std_handle;
    SetHandleCount 1 |x| x.a(0);
    GetConsoleMode 2 |x| Ok(x.err(6));
    SetConsoleMode 2 |x| Ok(x.err(6));
    GetConsoleCP 0 |_| Ok(437);
    GetConsoleOutputCP 0 |_| Ok(437);
    WriteConsoleA 5 write_console::<false>;
    WriteConsoleW 5 write_console::<true>;
};

/// 가짜 PC가 켜진 뒤 프로그램이 시작되기까지 흐른 것으로 하는 시간(ms)
pub const UPTIME: u64 = 3_600_000;
const HOUR: u64 = 36_000_000_000;


// ---- 파일 ----

fn create_file<const W: bool>(x: &mut Ctx) -> R {
    let raw = x.s::<W>(x.a(0)?)?;
    if let Some(name) = super::pipes::pipe_name(&raw) {
        let (access, flags) = (x.a(1)?, x.a(5)?);
        return super::pipes::join(x, &name, access, flags);
    }
    let path = x.path::<W>(x.a(0)?)?;
    let (access, how, attr) = (x.a(1)?, x.a(4)?, x.a(5)?);
    let exists = x.k.file(&path).is_some();
    if path.to_uppercase().ends_with("\\NUL") {
        return Ok(x.k.open(Handle::Std(9))); // 무엇이든 삼키는 곳
    }
    if path.to_uppercase().ends_with("\\CONIN$") || path.to_uppercase().ends_with("\\CONOUT$") || path.to_uppercase().ends_with("\\CON") {
        x.err(2);
        return Ok(INVALID);
    }
    if x.k.is_dir(&path) {
        // 폴더는 이 표시(BACKUP_SEMANTICS)가 있어야만 열린다.
        if attr & 0x0200_0000 != 0 && matches!(how, 3 | 4) {
            return Ok(x.k.open(Handle::Dir(path)));
        }
        x.err(5);
        return Ok(INVALID);
    }
    if !x.k.is_dir(parent(&path)) {
        x.err(3);
        return Ok(INVALID);
    }
    let write = access & 0x5000_0002 != 0;
    if exists && write && x.k.file(&path).unwrap().attr & 1 != 0 {
        x.err(5);
        return Ok(INVALID);
    }
    let fail = match how {
        1 if exists => 80,
        3 | 5 if !exists => 2,
        1..=5 => 0,
        _ => 87,
    };
    if fail != 0 {
        x.err(fail);
        return Ok(INVALID);
    }
    if (write || matches!(how, 2 | 5)) && x.guarded(&path.to_lowercase(), "덮어쓰려고 여는 것을 막음") {
        return Ok(INVALID);
    }
    let share = x.a(2)?;
    let want = (access & 0x9000_0001 != 0) as u32 | (write as u32) << 1;
    if exists && !x.k.shared(&path, want, share) {
        x.err(32);
        return Ok(INVALID);
    }
    x.err(if exists && matches!(how, 2 | 4) { 183 } else { 0 });
    let n = x.n;
    if !exists {
        x.k.create(&path, vec![], if attr & 0x27 == 0 { 0x20 } else { attr & 0x27 | 0x20 }, n);
        x.event("만들기", &path, String::new());
    } else if matches!(how, 2 | 5) {
        let had = x.k.file(&path).unwrap().data.len();
        let f = x.k.file_mut(&path).unwrap();
        (f.data, f.own) = (Rc::default(), Rc::default());
        f.ver = n;
        if had > 0 {
            x.event("비우기", &path, format!("{had}바이트를 비움"));
        }
    }
    let key = path.to_lowercase();
    let append = access & 0x4000_0002 == 0 && access & 4 != 0;
    if attr & 0x0400_0000 != 0 {
        Rc::make_mut(&mut x.k.doomed).push(key.clone());
    }
    let h = x.k.open(Handle::File { key, pos: 0, access, append, share });
    x.pass(h, x.a(3)?)?;
    Ok(h)
}

/// 자리를 따로 정해 읽고 쓰는 방식(OVERLAPPED). 가짜 PC는 늘 그 자리에서 끝낸다.
fn overlapped(x: &Ctx, a: u32) -> Result<Option<u64>, Stop> {
    if a == 0 { Ok(None) } else { Ok(Some(x.m.load(a + 2 * x.k.cell(), 8)?)) }
}
/// OVERLAPPED의 앞 두 칸: 결과와 오간 바이트 수
pub fn over_put(x: &mut Ctx, o: u32, status: u32, n: u32) -> Result<(), Stop> {
    x.put32(o, status)?;
    if x.k.long {
        x.put32(o + 4, 0)?;
    }
    x.put_ptr(o + x.k.cell(), n)
}
/// 끝나면 켤 이벤트. 맨 아래 비트는 "완료 통로에는 알리지 말라"는 표시라 뺀다.
pub fn over_event(x: &Ctx, o: u32) -> Result<u32, Stop> {
    Ok(x.ptr(o + 2 * x.k.cell() + 8)? & !1)
}
pub fn last_error(x: &Ctx) -> Result<u32, Stop> {
    Ok(x.m.read(x.k.teb + x.k.pick(shape::at::LAST_ERROR), 4)?)
}
/// 스레드 저장소의 칸
fn slot(x: &Ctx) -> Result<u32, Stop> {
    Ok(x.k.teb + x.k.pick(shape::at::SLOTS) + x.k.cell() * (x.a(0)? & 63))
}
pub fn io_done(x: &mut Ctx, o: u32, count: u32, n: u32) -> R {
    x.k.last_io = n;
    if count != 0 {
        x.put32(count, n)?;
    }
    if o != 0 {
        over_put(x, o, 0, n)?;
        let h = over_event(x, o)?;
        if h != 0 {
            sched::set_event_of(x, h, true);
        }
    }
    Ok(TRUE)
}

/// 끝나면 정해 둔 함수를 불러 주는 읽고 쓰기. 그 함수는 스레드가 "불러도 되는 잠"에 들 때 불린다.
fn io_ex(x: &mut Ctx, write: bool) -> R {
    let (h, buf, n, o, f) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
    let at = overlapped(x, o)?;
    x.err(0);
    if !write {
        if let Some(r) = super::pipes::read_ex(x, h, buf, n, o, f)? {
            return Ok(r);
        }
    }
    let ok = if write { io_write(x, h, buf, n, 0, 0, at)? } else { io_read(x, h, buf, n, 0, 0, at)? };
    let e = if ok == 0 { last_error(x)? } else { 0 };
    if ok == 0 && e != 38 && e != 109 {
        return Ok(FALSE);
    }
    let done = if ok == 0 { 0 } else { x.k.last_io };
    over_put(x, o, e, done)?;
    let v = [e as u64, done as u64, x.k.widen(o)];
    x.k.me().apc.push((f, v));
    Ok(TRUE)
}
fn read_file(x: &mut Ctx) -> R {
    let (h, buf, n, got, o) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
    let at = overlapped(x, o)?;
    io_read(x, h, buf, n, got, o, at)
}
pub fn io_read(x: &mut Ctx, h: u32, buf: u32, n: u32, got: u32, o: u32, at: Option<u64>) -> R {
    if let Some(r) = super::pipes::read(x, h, buf, n, got, o)? {
        return Ok(r);
    }
    match x.k.hnd(h).cloned() {
        Some(Handle::File { key, pos, access, .. }) => {
            if access & 0x9000_0001 == 0 {
                return Ok(x.err(5));
            }
            let Some(f) = x.k.fs.get(&key).cloned() else { return Ok(x.err(2)) };
            let from = (at.unwrap_or(pos) as usize).min(f.data.len());
            let to = (from + n as usize).min(f.data.len());
            x.put_file(buf, &f, from as u32, to as u32)?;
            x.move_to(h, to as u64);
            if to > from {
                x.event_io("읽기", &f.path, String::new(), buf, (to - from) as u32, from as u32);
            }
            io_done(x, o, got, (to - from) as u32)?;
            if at.is_some() && to == from && n > 0 {
                return Ok(x.err(38));
            }
            Ok(TRUE)
        }
        // 미리 넣어 준 내용이 없으면 늘 끝에 닿은 것으로 한다.
        Some(Handle::Std(0)) => {
            let from = x.k.stdin_at;
            let to = (from + n as usize).min(x.k.stdin.len());
            let b = x.k.stdin[from..to].to_vec();
            x.put(buf, &b, Origin::Other)?;
            x.k.stdin_at = to;
            io_done(x, o, got, (to - from) as u32)
        }
        Some(Handle::Std(9)) => io_done(x, o, got, 0),
        Some(Handle::Pipe(id, false)) => {
            let p = &x.k.pipes[&id];
            let (have, gone) = (p.data.len(), p.gone);
            if have == 0 {
                if x.k.opened().any(|v| *v == Handle::Pipe(id, true)) {
                    return x.block(vec![os::PIPE | id as u64], INVALID);
                }
                io_done(x, 0, got, 0)?;
                return Ok(x.err(109));
            }
            let k = have.min(n as usize);
            let p = Rc::make_mut(&mut x.k.pipes).get_mut(&id).unwrap();
            let b: Vec<u8> = p.data.drain(..k).collect();
            p.gone += k as u32;
            x.put(buf, &b, Origin::Copy(mem::loc(mem::PIPES + id, gone)))?;
            io_done(x, o, got, k as u32)
        }
        Some(Handle::Sock(i)) => net::file_io(x, i, false, buf, n, got, o),
        _ => Ok(x.err(6)),
    }
}

fn write_file(x: &mut Ctx) -> R {
    let (h, buf, n, done, o) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
    let place = overlapped(x, o)?;
    io_write(x, h, buf, n, done, o, place)
}
pub fn io_write(x: &mut Ctx, h: u32, buf: u32, n: u32, done: u32, o: u32, place: Option<u64>) -> R {
    if let Some(r) = super::pipes::write(x, h, buf, n, done, o)? {
        return Ok(r);
    }
    match x.k.hnd(h).cloned() {
        Some(Handle::File { key, pos, access, append, .. }) => {
            if access & 0x5000_0006 == 0 {
                return Ok(x.err(5));
            }
            if n > 0 && x.guarded(&key, "덮어쓰기를 막음") {
                return Ok(FALSE);
            }
            let b = x.m.read_bytes(buf, n)?;
            let now = x.n;
            let t = START + x.ms() * 10_000;
            let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) else { return Ok(x.err(2)) };
            let d = Rc::make_mut(&mut f.data);
            let at = if append || place == Some(u64::MAX) { d.len() } else { place.unwrap_or(pos) as usize };
            if at + b.len() > 1 << 30 {
                return Ok(x.err(112));
            }
            if d.len() < at + b.len() && n > 0 {
                d.resize(at + b.len(), 0);
            }
            if n > 0 {
                d[at..at + b.len()].copy_from_slice(&b);
                (f.ver, f.mtime) = (now, t);
                f.mine(at as u32, (at + b.len()) as u32);
            }
            let (path, to) = (f.path.clone(), f.loc(at as u32));
            x.sent(to, n, buf);
            x.move_to(h, (at + b.len()) as u64);
            if n > 0 {
                x.event_io("쓰기", &path, String::new(), buf, n, at as u32);
            }
            io_done(x, o, done, n)
        }
        Some(Handle::Std(k @ (1 | 2 | 9))) => {
            let b = x.m.read_bytes(buf, n)?;
            if k != 9 {
                Rc::make_mut(&mut x.k.out).extend(b);
            }
            io_done(x, o, done, n)
        }
        Some(Handle::Pipe(id, true)) => {
            let b = x.m.read_bytes(buf, n)?;
            let p = Rc::make_mut(&mut x.k.pipes).get_mut(&id).unwrap();
            let to = mem::loc(mem::PIPES + id, p.gone + p.data.len() as u32);
            p.data.extend(b);
            x.sent(to, n, buf);
            x.k.wake(os::PIPE | id as u64, false);
            io_done(x, o, done, n)
        }
        Some(Handle::Sock(i)) => net::file_io(x, i, true, buf, n, done, o),
        _ => Ok(x.err(6)),
    }
}

/// 프로그램의 메모리를 거치지 않고 표준 오류에 적는다.
pub fn scream(x: &mut Ctx, h: u32, b: &[u8]) {
    match x.k.hnd(h).cloned() {
        Some(Handle::Std(1 | 2)) => Rc::make_mut(&mut x.k.out).extend(b),
        Some(Handle::File { key, .. }) => {
            if let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) {
                Rc::make_mut(&mut f.data).extend(b);
            }
        }
        Some(Handle::Pipe(id, true)) => {
            Rc::make_mut(&mut x.k.pipes).get_mut(&id).unwrap().data.extend(b);
            x.k.wake(os::PIPE | id as u64, false);
        }
        _ => {}
    }
}

fn write_console<const W: bool>(x: &mut Ctx) -> R {
    let n = x.a(2)?;
    let b = x.m.read_bytes(x.a(1)?, if W { 2 * n } else { n })?;
    let b = if W { advapi::text(&b).into_bytes() } else { b };
    Rc::make_mut(&mut x.k.out).extend(b);
    if x.a(3)? != 0 {
        x.put32(x.a(3)?, n)?;
    }
    Ok(TRUE)
}

fn seek(x: &mut Ctx, h: u32, d: i64, how: u32) -> Result<Option<u64>, Stop> {
    let Some(Handle::File { key, pos, .. }) = x.k.hnd(h).cloned() else {
        x.err(6);
        return Ok(None);
    };
    let size = x.k.fs.get(&key).map_or(0, |f| f.data.len()) as i64;
    let to = d + match how {
        0 => 0,
        1 => pos as i64,
        _ => size,
    };
    if to < 0 {
        x.err(131);
        return Ok(None);
    }
    let pos = to as u64;
    x.move_to(h, pos);
    x.err(0);
    Ok(Some(pos))
}
fn set_pointer(x: &mut Ctx) -> R {
    let (h, lo, hi, how) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let d = if hi == 0 { lo as i32 as i64 } else { (x.m.read(hi, 4)? as i64) << 32 | lo as i64 };
    let Some(p) = seek(x, h, d, how)? else { return Ok(INVALID) };
    if hi != 0 {
        x.put32(hi, (p >> 32) as u32)?;
    }
    Ok(p as u32)
}
fn set_pointer_ex(x: &mut Ctx) -> R {
    let d = x.a8(1)? as i64;
    let Some(p) = seek(x, x.a(0)?, d, x.a(x.after(4))?)? else { return Ok(FALSE) };
    let out = x.a(x.after(3))?;
    if out != 0 {
        x.put(out, &p.to_le_bytes(), Origin::Other)?;
    }
    Ok(TRUE)
}
fn size_of(x: &mut Ctx, h: u32) -> Option<u64> {
    match x.k.hnd(h) {
        Some(Handle::File { key, .. }) => x.k.fs.get(key).map(|f| f.data.len() as u64),
        _ => {
            x.err(6);
            None
        }
    }
}
fn file_size(x: &mut Ctx) -> R {
    let Some(n) = size_of(x, x.a(0)?) else { return Ok(INVALID) };
    if x.a(1)? != 0 {
        x.put32(x.a(1)?, (n >> 32) as u32)?;
    }
    Ok(n as u32)
}
fn file_size_ex(x: &mut Ctx) -> R {
    let Some(n) = size_of(x, x.a(0)?) else { return Ok(FALSE) };
    x.put(x.a(1)?, &n.to_le_bytes(), Origin::Other)?;
    Ok(TRUE)
}
fn set_end(x: &mut Ctx) -> R {
    let h = x.a(0)?;
    let Some(Handle::File { pos, .. }) = x.k.hnd(h) else { return Ok(x.err(6)) };
    let n = *pos as u32;
    set_length(x, h, n)
}
/// 열어 둔 파일의 길이를 바꾼다.
pub fn set_length(x: &mut Ctx, h: u32, pos: u32) -> R {
    let Some(Handle::File { key, .. }) = x.k.hnd(h).cloned() else { return Ok(x.err(6)) };
    if x.guarded(&key, "길이 바꾸기를 막음") {
        return Ok(FALSE);
    }
    let n = x.n;
    if let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) {
        Rc::make_mut(&mut f.data).resize(pos as usize, 0);
        f.ver = n;
    }
    Ok(TRUE)
}
fn file_type(x: &mut Ctx) -> R {
    Ok(match x.k.hnd(x.a(0)?) {
        Some(Handle::Std(9)) => 2,
        Some(Handle::Pipe(..) | Handle::Named { .. }) => 3,
        Some(Handle::Std(_)) => 3, // 파이프. 화면 폭을 묻지 않게 한다.
        Some(Handle::File { .. } | Handle::Dir(_)) => 1,
        _ => {
            x.err(6);
            0
        }
    })
}
fn close(x: &mut Ctx) -> R {
    let h = x.a(0)?;
    let_go(x, h)
}
pub fn let_go(x: &mut Ctx, h: u32) -> R {
    if h >= INVALID - 1 {
        return Ok(TRUE);
    }
    let key = match x.k.hnd(h) {
        Some(Handle::File { key, .. }) => key.clone(),
        _ => String::new(),
    };
    if !x.k.close(h) {
        return Ok(x.err(6));
    }
    super::pipes::closed(x)?;
    // 닫으면 지우기로 약속한 파일
    if x.k.doomed.contains(&key) && !x.k.opened().any(|v| matches!(v, Handle::File { key: k, .. } if *k == key)) {
        Rc::make_mut(&mut x.k.doomed).retain(|d| *d != key);
        if x.guarded(&key, "지우기를 막음") {
            return Ok(TRUE);
        }
        if let Some(f) = Rc::make_mut(&mut x.k.fs).remove(&key) {
            x.event("지우기", &f.path, String::new());
        }
    }
    Ok(TRUE)
}

fn find_data<const W: bool>(x: &mut Ctx, a: u32, f: &File) -> Result<(), Stop> {
    let mut b = vec![];
    b.extend(f.attr.to_le_bytes());
    for t in [f.ctime, f.mtime, f.mtime] {
        b.extend(t.to_le_bytes());
    }
    b.extend(((f.data.len() as u64 >> 32) as u32).to_le_bytes());
    b.extend((f.data.len() as u32).to_le_bytes());
    b.extend([0; 8]);
    let w = if W { 2 } else { 1 };
    let mut name = Ctx::enc::<W>(base(&f.path));
    name.resize((260 + 14) * w, 0);
    b.extend(name);
    x.put(a, &b, Origin::Other)
}
fn matches(pat: &[char], s: &[char]) -> bool {
    match (pat.first(), s.first()) {
        (None, None) => true,
        (Some('*'), _) => matches(&pat[1..], s) || !s.is_empty() && matches(pat, &s[1..]),
        (Some('?'), Some(_)) => matches(&pat[1..], &s[1..]),
        (Some(a), Some(b)) if a == b => matches(&pat[1..], &s[1..]),
        _ => false,
    }
}
fn find_first_ex<const W: bool>(x: &mut Ctx) -> R {
    let out = x.a(2)?;
    find::<W>(x, out)
}
fn find_first<const W: bool>(x: &mut Ctx) -> R {
    let out = x.a(1)?;
    find::<W>(x, out)
}
fn find<const W: bool>(x: &mut Ctx, out: u32) -> R {
    let path = x.path::<W>(x.a(0)?)?;
    let dir = parent(&path).trim_end_matches('\\').to_lowercase() + "\\";
    let pat = base(&path).to_lowercase();
    if !x.k.is_dir(parent(&path)) {
        x.err(3);
        return Ok(INVALID);
    }
    let pat = if pat == "*.*" { "*".to_string() } else { pat };
    let pc: Vec<char> = pat.chars().collect();
    let mut items = vec![];
    if dir.len() > 3 {
        for name in [".", ".."] {
            if matches(&pc, &name.chars().collect::<Vec<_>>()) {
                let mut f = x.k.file(&dir[..dir.len() - 1]).unwrap().clone();
                f.path = format!("{dir}{name}");
                items.push(f);
            }
        }
    }
    for (k, f) in x.k.fs.range(dir.clone()..) {
        let Some(rest) = k.strip_prefix(&dir) else { break };
        if !rest.contains('\\') && matches(&pc, &rest.chars().collect::<Vec<_>>()) {
            items.push(f.clone());
        }
    }
    if items.is_empty() {
        x.err(2);
        return Ok(INVALID);
    }
    x.event("뒤지기", &path, format!("{}개", items.iter().filter(|f| f.attr & DIR == 0).count()));
    find_data::<W>(x, out, &items[0])?;
    Ok(x.k.open(Handle::Find { items: Rc::new(items), i: 1 }))
}
fn find_next<const W: bool>(x: &mut Ctx) -> R {
    let h = x.a(0)?;
    let Some(Handle::Find { items, i }) = x.k.hnd(h).cloned() else { return Ok(x.err(6)) };
    let Some(f) = items.get(i) else { return Ok(x.err(18)) };
    find_data::<W>(x, x.a(1)?, f)?;
    if let Some(Handle::Find { i, .. }) = x.k.hnd_mut(h) {
        *i += 1;
    }
    Ok(TRUE)
}
fn move_file<const W: bool>(x: &mut Ctx) -> R {
    rename(x, W, x.a(2)? & 1 != 0)
}
fn rename(x: &mut Ctx, wide: bool, replace: bool) -> R {
    let get = |x: &Ctx, i| -> Result<String, Stop> { if wide { x.path::<true>(x.a(i)?) } else { x.path::<false>(x.a(i)?) } };
    let (a, b) = (get(x, 0)?, get(x, 1)?);
    move_to(x, a, b, replace)
}
/// 열어 둔 손잡이로 이름을 바꾼다. 그 손잡이는 새 이름의 파일을 계속 가리킨다.
pub fn rename_open(x: &mut Ctx, h: u32, a: &str, b: &str, replace: bool) -> R {
    // 자기가 열어 둔 것이 자기를 막지 않게, 옮기는 동안만 비켜 둔다
    let was = x.k.hnd(h).cloned();
    if let Some(Handle::File { key, .. }) = x.k.hnd_mut(h) {
        key.clear();
    }
    let r = move_to(x, a.into(), b.into(), replace)?;
    if let (Some(v), Some(mut old)) = (x.k.hnd_mut(h), was) {
        match &mut old {
            Handle::File { key, .. } if r != 0 => *key = b.to_lowercase(),
            Handle::Dir(p) if r != 0 => *p = b.into(),
            _ => {}
        }
        *v = old;
    }
    Ok(r)
}
fn move_to(x: &mut Ctx, a: String, b: String, replace: bool) -> R {
    let Some(mut f) = x.k.file(&a).cloned() else {
        let e = x.k.absent(&a);
        return Ok(x.err(e));
    };
    if !x.k.shared(&a, 4, 7) {
        return Ok(x.err(32));
    }
    let same = a.to_lowercase() == b.to_lowercase();
    if let Some(old) = x.k.file(&b).filter(|_| !same) {
        if !replace {
            return Ok(x.err(183));
        }
        if old.attr & (DIR | 1) != 0 {
            return Ok(x.err(5));
        }
        if !x.k.shared(&b, 4, 7) {
            return Ok(x.err(5));
        }
    }
    if !x.k.is_dir(parent(&b)) {
        return Ok(x.err(3));
    }
    if x.guarded(&a.to_lowercase(), "이름 바꾸기를 막음") || !same && x.guarded(&b.to_lowercase(), "갈아치우기를 막음") {
        return Ok(FALSE);
    }
    let dir = f.attr & DIR != 0;
    f.path = b.clone();
    f.ver = x.n;
    let (ka, kb) = (a.to_lowercase(), b.to_lowercase());
    let fs = Rc::make_mut(&mut x.k.fs);
    fs.remove(&ka);
    fs.insert(kb.clone(), f);
    if dir {
        let sub = format!("{ka}\\");
        let all: Vec<String> = fs.range(sub.clone()..).map(|x| x.0.clone()).take_while(|k| k.starts_with(&sub)).collect();
        for k in all {
            let mut g = fs.remove(&k).unwrap();
            g.path = format!("{b}{}", &g.path[a.len()..]);
            fs.insert(format!("{kb}{}", &k[ka.len()..]), g);
        }
    }
    x.event("이름 바꾸기", &a, b);
    Ok(TRUE)
}
fn copy_file<const W: bool>(x: &mut Ctx) -> R {
    let (a, b) = (x.path::<W>(x.a(0)?)?, x.path::<W>(x.a(1)?)?);
    let Some(f) = x.k.file(&a).cloned() else {
        let e = x.k.absent(&a);
        return Ok(x.err(e));
    };
    if x.k.file(&b).is_some() && x.a(2)? != 0 {
        return Ok(x.err(80));
    }
    if !x.k.is_dir(parent(&b)) {
        return Ok(x.err(3));
    }
    if x.k.file(&b).is_some_and(|f| f.attr & (DIR | 1) != 0) {
        return Ok(x.err(5));
    }
    if x.guarded(&b.to_lowercase(), "갈아치우기를 막음") {
        return Ok(FALSE);
    }
    let n = x.n;
    x.k.create(&b, f.data.to_vec(), f.attr, n);
    let new = x.k.file_mut(&b).unwrap();
    let len = f.data.len() as u32;
    new.mtime = f.mtime;
    new.mine(0, len);
    let to = new.loc(0);
    for (from, end, o) in f.origins(0, len) {
        x.outs.push(Out { addr: to + from as u64, len: end - from, from: o });
    }
    x.m.touch(to, len);
    x.event("베끼기", &a, b);
    Ok(TRUE)
}
fn delete_file<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    match x.k.file(&p) {
        None => {
            let e = x.k.absent(&p);
            return Ok(x.err(e));
        }
        Some(f) if f.attr & (DIR | 1) != 0 => return Ok(x.err(5)),
        _ => {}
    }
    if !x.k.shared(&p, 4, 7) {
        return Ok(x.err(32));
    }
    if x.guarded(&p.to_lowercase(), "지우기를 막음") {
        return Ok(FALSE);
    }
    let f = Rc::make_mut(&mut x.k.fs).remove(&p.to_lowercase()).unwrap();
    x.event("지우기", &f.path, String::new());
    Ok(TRUE)
}
fn make_dir<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    if x.k.file(&p).is_some() {
        return Ok(x.err(183));
    }
    if !x.k.is_dir(parent(&p)) {
        return Ok(x.err(3));
    }
    let n = x.n;
    x.k.create(&p, vec![], DIR, n);
    x.stir(&p, 1);
    Ok(TRUE)
}
fn remove_dir<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    if !x.k.is_dir(&p) {
        let e = if x.k.file(&p).is_some() { 267 } else { x.k.absent(&p) };
        return Ok(x.err(e));
    }
    let key = p.to_lowercase();
    let sub = format!("{key}\\");
    if x.k.fs.keys().any(|k| k.starts_with(&sub)) {
        return Ok(x.err(145));
    }
    Rc::make_mut(&mut x.k.fs).remove(&key);
    x.stir(&p, 2);
    Ok(TRUE)
}
fn get_attr<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    if let Some(f) = x.k.file(&p) {
        return Ok(f.attr);
    }
    if x.k.is_dir(&p) {
        return Ok(DIR);
    }
    let e = x.k.absent(&p);
    x.err(e);
    Ok(INVALID)
}
fn set_attr<const W: bool>(x: &mut Ctx) -> R {
    let (p, a) = (x.path::<W>(x.a(0)?)?, x.a(1)?);
    match x.k.file_mut(&p) {
        Some(f) => {
            f.attr = f.attr & DIR | a & 0x27;
            if f.attr == 0 {
                f.attr = 0x80;
            }
            Ok(TRUE)
        }
        None => Ok(x.err(2)),
    }
}
fn set_file_time(x: &mut Ctx) -> R {
    let key = match x.k.hnd(x.a(0)?).cloned() {
        Some(Handle::File { key, .. }) => key,
        Some(Handle::Dir(p)) => p.to_lowercase(),
        _ => return Ok(x.err(6)),
    };
    let (c, m) = (x.a(1)?, x.a(3)?);
    let (c, m) = (if c == 0 { 0 } else { u64_at(x, c)? }, if m == 0 { 0 } else { u64_at(x, m)? });
    if let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) {
        if c != 0 {
            f.ctime = c;
        }
        if m != 0 {
            f.mtime = m;
        }
    }
    Ok(TRUE)
}
fn file_time(x: &mut Ctx) -> R {
    let Some(Handle::File { key, .. }) = x.k.hnd(x.a(0)?).cloned() else { return Ok(x.err(6)) };
    let f = x.k.fs[&key].clone();
    for (i, t) in [(1, f.ctime), (2, f.mtime), (3, f.mtime)] {
        let p = x.a(i)?;
        if p != 0 {
            x.put(p, &t.to_le_bytes(), Origin::Clock)?;
        }
    }
    Ok(TRUE)
}
fn full_path<const W: bool>(x: &mut Ctx) -> R {
    if x.s::<W>(x.a(0)?)?.is_empty() {
        return Ok(x.err(123)); // 빈 이름은 지금 폴더가 아니라 오류다
    }
    let p = x.path::<W>(x.a(0)?)?;
    let n = x.out_s::<W>(x.a(2)?, x.a(1)?, &p)?;
    let last = x.a(3)?;
    if last != 0 && n < x.a(1)? {
        let i = p.len() - base(&p).len();
        x.put_ptr(last, if base(&p).is_empty() { 0 } else { x.a(2)? + (p[..i].encode_utf16().count() * if W { 2 } else { 1 }) as u32 })?;
    }
    Ok(n)
}
fn set_cwd<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    if !x.k.is_dir(&p) {
        return Ok(x.err(2));
    }
    x.k.cwd = p;
    Ok(TRUE)
}

// ---- 프로세스와 환경 ----

/// STARTUPINFO: 크기, (남겨 둔 칸, 데스크톱, 제목), 자리와 크기 일곱 칸, 표시, 창을 어떻게 띄울지, 남겨 둔 것 둘, 표준 손잡이 셋
pub const STARTUP: &str = "dpppddddddddwwpppp";
fn startup_info(x: &mut Ctx) -> R {
    let (flags, show) = x.k.start;
    let s = if flags & 0x100 != 0 { x.k.std } else { [0; 3] };
    let v = [if x.k.long { 104 } else { 68 }, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, flags, show, 0, 0, s[0], s[1], s[2]];
    x.lay(x.a(0)?, STARTUP, &v)?;
    Ok(0)
}
fn env_var<const W: bool>(x: &mut Ctx) -> R {
    let k = x.s::<W>(x.a(0)?)?.to_lowercase();
    match x.k.env.iter().find(|e| e.0.to_lowercase() == k).cloned() {
        Some((_, v)) => x.out_s::<W>(x.a(1)?, x.a(2)?, &v),
        None => Ok(x.err(203)),
    }
}
pub const COMPUTER: &str = "ZERO-HOUR";
fn computer_name<const W: bool>(x: &mut Ctx) -> R {
    let (p, cap) = (x.a(0)?, x.a(1)?);
    let have = x.m.read(cap, 4)?;
    let n = x.out_s::<W>(p, have, COMPUTER)?;
    x.put32(cap, n)?;
    if n >= have {
        return Ok(x.err(111));
    }
    Ok(TRUE)
}
/// 윈도우 7(6.1)이라고 답한다.
pub fn version_ex(x: &mut Ctx, min: u32) -> R {
    let a = x.a(0)?;
    // 크기 칸을 채우지 않고 부르는 프로그램(Ditto)이 있다. 윈도우처럼 정해진 두 크기가 아니면 아무것도 쓰지 않아야 한다.
    let size = x.m.read(a, 4)?;
    if size != min && size != min + 8 {
        return Ok(x.err(122));
    }
    let os = x.k.os;
    for (i, v) in [os.0, os.1, os.2, 2].into_iter().enumerate() {
        x.put32(a + 4 + 4 * i as u32, v)?;
    }
    let old = os.0 == 6; // 서비스 팩은 윈도우 7까지만 있다
    let pack = if old { "Service Pack 1\0" } else { "\0" };
    let pack = if min == 148 { Ctx::enc::<false>(pack) } else { Ctx::enc::<true>(pack) };
    x.put(a + 20, &pack, Origin::Other)?;
    if size == min + 8 {
        x.put(a + min, &[old as u8, 0, 0, 0, 0, 1, 1, 0], Origin::Other)?; // 서비스 팩 1.0, 홈 프리미엄, 개인용
    }
    Ok(TRUE)
}
fn system_info(x: &mut Ctx) -> R {
    let (arch, kind) = if x.k.long { (9, 8664) } else { (0, 586) };
    let many = x.k.wears(super::face::CPUS);
    x.lay(x.a(0)?, "ddpppdddd", &[arch, 4096, 0x10000, 0x7ffe_ffff, if many { 0xff } else { 1 }, if many { 8 } else { 1 }, kind, 0x10000, 6])?;
    Ok(0)
}
fn std_handle(x: &mut Ctx) -> R {
    Ok(match x.a(0)? as i32 {
        i @ -12..=-10 => x.k.std[(-10 - i) as usize],
        _ => INVALID,
    })
}

// ---- 메모리 ----

fn prot(p: u32) -> u8 {
    match p & 0xff {
        0x02 => mem::R,
        0x04 | 0x08 => mem::R | mem::W,
        0x10 | 0x20 => mem::R | mem::X,
        0x40 | 0x80 => mem::R | mem::W | mem::X,
        _ => 0,
    }
}
fn prot_code(p: u8) -> u32 {
    match (p & mem::R != 0, p & mem::W != 0, p & mem::X != 0) {
        (true, false, false) => 2,
        (true, true, false) => 4,
        (true, false, true) => 0x20,
        (true, true, true) => 0x40,
        _ => 1,
    }
}
fn virtual_alloc(x: &mut Ctx) -> R {
    let (a, n, how, p) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    // 가짜 PC의 메모리는 4GB 안에만 있다. 그 위의 자리를 콕 집어 달라면 이미 찬 자리라고 한다.
    if x.k.long && x.a64(1)? >> 32 != 0 {
        return Ok(x.err(8));
    }
    if x.a64(0)? != x.k.widen(a) {
        return Ok(x.err(487));
    }
    reserve(x, a, n, how, p)
}
pub fn reserve(x: &mut Ctx, a: u32, n: u32, how: u32, p: u32) -> R {
    if n == 0 || n > 0x4000_0000 {
        return Ok(x.err(87));
    }
    let (a, n) = if a == 0 {
        match x.m.find_free(0x0100_0000, n) {
            Some(a) => (a, n),
            None => return Ok(x.err(8)),
        }
    } else {
        // 이미 누가 쓰는 자리를 새로 예약할 수는 없다. 빈자리를 찾을 때까지 이렇게 두드려 보는 프로그램이 있다.
        let taken = |a: u32, n: u32| (0..n.div_ceil(4096)).any(|i| x.m.prot(a.wrapping_add(i * 4096)).is_some());
        if how & 0x2000 != 0 && taken(a & !0xffff, n + (a & 0xffff)) {
            return Ok(x.err(487));
        }
        (a & !0xfff, n + (a & 0xfff))
    };
    // 예약만 해도 바로 연결한다. 예약한 칸을 건드려 오류를 내는 프로그램은 다르게 움직일 수 있다.
    x.m.map(a, n, prot(p));
    if x.k.block(a).is_none() {
        Rc::make_mut(&mut x.k.blocks).insert(a, n.div_ceil(4096) * 4096);
    }
    Ok(a)
}
fn virtual_free(x: &mut Ctx) -> R {
    let (a, n, how) = (x.a(0)?, x.a(1)?, x.a(2)?);
    release(x, a, n, how)
}
pub fn release(x: &mut Ctx, a: u32, n: u32, how: u32) -> R {
    if how & 0x4000 != 0 {
        x.m.unmap(a, n);
        return Ok(TRUE);
    }
    if n != 0 {
        return Ok(x.err(87));
    }
    // 바로 옆에 다른 덩어리가 붙어 있을 수 있어서 받아 간 크기만큼만 푼다.
    let Some(n) = Rc::make_mut(&mut x.k.blocks).remove(&a) else { return Ok(x.err(487)) };
    x.m.unmap(a, n);
    Ok(TRUE)
}
fn virtual_protect(x: &mut Ctx) -> R {
    let (a, n, p, old) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let Some(was) = guard(x, a, n, p) else { return Ok(x.err(487)) };
    x.put32(old, was)?;
    Ok(TRUE)
}
/// 쪽의 권한을 바꾸고 앞의 권한을 돌려준다.
pub fn guard(x: &mut Ctx, a: u32, n: u32, p: u32) -> Option<u32> {
    let was = x.m.prot(a)?;
    x.m.protect(a & !0xfff, n + (a & 0xfff), prot(p));
    Some(prot_code(was))
}
/// MEMORY_BASIC_INFORMATION: 자리, 덩어리의 시작, 처음 권한, 길이, 상태, 권한, 종류
pub const REGION: &str = "ppdpddd";
fn virtual_query(x: &mut Ctx) -> R {
    let (a, out) = (x.a(0)?, x.a(1)?);
    if x.k.long && x.a64(0)? != x.k.widen(a) {
        return Ok(x.err(87));
    }
    let v = region(x, a);
    x.lay(out, REGION, &v)
}
/// 스택의 맨 아래에서 진짜로 쓸 수 있는 데까지(예약만 된 쪽 하나, 지키는 쪽 하나)
pub const STACK_FLOOR: u32 = 0x2000;
pub fn region(x: &Ctx, a: u32) -> [u32; 7] {
    let a = a & !0xfff;
    // 스택은 아래에서부터 "예약, 지키는 쪽, 쓰는 자리"로 보인다. 이 모양을 보고 남은 스택을 재는 프로그램(Tcl, WebKit)이 있다
    if let Some((b, n)) = x.k.threads.iter().filter(|t| t.proc == x.k.proc).map(|t| t.stack).find(|(b, n)| a.wrapping_sub(*b) < *n) {
        let (len, state, prot) = match a - b {
            0 => (0x1000, 0x2000, 0),
            0x1000 => (0x1000, 0x1000, 0x104),
            o => (n - o, 0x1000, 4),
        };
        return [a, b, 4, len, state, prot, 0x20000];
    }
    let p = x.m.prot(a);
    let mut e = a;
    let block = x.k.block(a);
    while e < block.map_or(0x7fff_0000, |b| b.0 + b.1) && x.m.prot(e) == p {
        e += 4096;
    }
    let base = x.k.modules.iter().find(|m| (m.base..m.base + m.size).contains(&a)).map(|m| m.base);
    let (base, ty) = (base.or(block.map(|b| b.0)).unwrap_or(a), if base.is_some() { 0x100_0000 } else { 0x20000 });
    let (state, pr, ty) = match p {
        None => (0x10000, 1, 0),
        Some(p) => (0x1000, prot_code(p), ty),
    };
    [a, base, 0x40, e - a, state, pr, ty]
}
pub fn alloc(x: &mut Ctx, n: u32, zero: bool) -> R {
    let Some((a, grow)) = x.k.heap.alloc(n) else { return Ok(x.err(8)) };
    if let Some((from, len)) = grow {
        x.m.map(from, len, mem::R | mem::W);
    }
    if zero {
        x.put(a, &vec![0; n as usize], Origin::Other)?;
    }
    Ok(a)
}
pub fn realloc(x: &mut Ctx, a: u32, n: u32, zero: bool) -> R {
    let Some(old) = x.k.heap.size(a) else { return Ok(x.err(87)) };
    let b = alloc(x, n, zero)?;
    if b != 0 {
        let v = x.m.read_bytes(a, old.min(n))?;
        x.put(b, &v, Origin::Copy(x.m.at(a)))?;
        x.k.heap.free(a);
    }
    Ok(b)
}

// ---- 스레드 저장소 ----

fn interlocked(x: &mut Ctx, f: fn(u32, u32) -> u32, new: bool) -> R {
    let p = x.a(0)?;
    let v = x.m.read(p, 4)?;
    let w = f(v, if new { 0 } else { x.a(1)? });
    x.put32(p, w)?;
    Ok(if new { w } else { v })
}
/// 쓰고 있는 칸의 지도. PEB에 있어서 프로그램이 스스로 읽고 고치기도 한다.
fn tls_used(x: &mut Ctx) -> Result<(u32, u64), Stop> {
    let at = super::process::PEB + x.k.pick(shape::at::SLOT_BITS);
    Ok((at, x.m.read(at, 4)? as u64 | (x.m.read(at + 4, 4)? as u64) << 32))
}
fn tls_free(x: &mut Ctx) -> R {
    let i = x.a(0)? & 63;
    let (at, used) = tls_used(x)?;
    x.m.write(at + i / 8, ((used & !(1 << i)) >> (i / 8 * 8)) as u32 & 255, 1)?;
    Ok(TRUE)
}
fn tls_alloc(x: &mut Ctx) -> R {
    let (at, used) = tls_used(x)?;
    let i = (!used).trailing_zeros();
    if i >= 64 {
        return Ok(INVALID);
    }
    x.m.write(at + i / 8, ((used | 1 << i) >> (i / 8 * 8)) as u32 & 255, 1)?;
    x.put_ptr(x.k.teb + x.k.pick(shape::at::SLOTS) + x.k.cell() * i, 0)?;
    Ok(i)
}

// ---- 시계 ----

pub fn now(x: &Ctx, hours: u64) -> u64 {
    START + x.ms() * 10_000 + hours * HOUR
}
fn u64_at(x: &Ctx, a: u32) -> Result<u64, Stop> {
    Ok(x.m.read(a, 4)? as u64 | (x.m.read(a + 4, 4)? as u64) << 32)
}
fn system_time(t: u64) -> Vec<u8> {
    let ms = t / 10_000;
    let days = (ms / 86_400_000) as i64;
    let r = ms % 86_400_000;
    // 1601년부터 센 날짜를 연·월·일로 바꾼다(400년 주기).
    let z = days + 584_694; // 0000-03-01부터 센 날
    let era = z.div_euclid(146_097);
    let doe = z.rem_euclid(146_097);
    let yoe = (doe - doe / 1460 + doe / 36524 - doe / 146_096) / 365;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = doy - (153 * mp + 2) / 5 + 1;
    let m = if mp < 10 { mp + 3 } else { mp - 9 };
    let y = yoe + era * 400 + (m <= 2) as i64;
    [y, m, (days + 1) % 7, d, (r / 3_600_000) as i64, (r / 60_000 % 60) as i64, (r / 1000 % 60) as i64, (r % 1000) as i64]
        .iter()
        .flat_map(|v| (*v as u16).to_le_bytes())
        .collect()
}

// ---- 글자 ----

fn len<const W: bool>(x: &Ctx, a: u32) -> R {
    let w = if W { 2 } else { 1 };
    let mut n = 0;
    while x.m.read(a.wrapping_add(n * w), w)? != 0 {
        n += 1;
    }
    Ok(n)
}
fn str_copy<const W: bool>(x: &mut Ctx, d: u32, s: u32, cap: u32) -> R {
    let w = if W { 2 } else { 1 };
    if cap == 0 {
        return Ok(d);
    }
    let n = len::<W>(x, s)?.min(cap - 1) * w;
    let b = x.m.read_bytes(s, n)?;
    x.put(d, &b, Origin::Copy(x.m.at(s)))?;
    x.put(d + n, &[0; 2][..w as usize], Origin::Other)?;
    Ok(d)
}
/// 받을 자리가 모자라면 오류를 답하지만, 들어가는 데까지는 담아 준다.
/// MFC와 ATL은 끝의 널 한 칸을 일부러 빼고 불러 놓고 오류를 무시하므로, 담지 않으면 모든 글이 빈 글이 된다.
fn to_wide(x: &mut Ctx) -> R {
    let (cp, flags, s, n, d, cap) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?);
    if s == 0 || n == 0 || d == 0 && cap != 0 || cap as i32 <= -1 {
        return Ok(x.err(87));
    }
    let Some(cp) = text::page(cp) else { return Ok(x.err(87)) };
    if flags & !15 != 0 {
        return Ok(x.err(1004));
    }
    let n = if (n as i32) < 0 { len::<false>(x, s)? + 1 } else { n };
    let (t, bad) = text::decode(cp, &x.m.read_bytes(s, n)?, flags & 4 != 0);
    if bad && flags & 8 != 0 {
        return Ok(x.err(1113));
    }
    if cap == 0 {
        return Ok(t.len() as u32);
    }
    let fits = t.len().min(cap as usize);
    // 글자마다 몇 바이트에서 왔는지 세어 내력을 잇는다. 아래 바이트는 글자의 끝, 위 바이트는 글자의 처음에서 왔다고 본다
    let src = x.m.read_bytes(s, n)?;
    let mut at = Vec::with_capacity(2 * fits);
    let mut i = 0;
    while i < src.len() && at.len() < 2 * fits {
        let size = match (cp, src[i]) {
            (text::UTF8, 0xc2..=0xdf) => 2,
            (text::UTF8, 0xe0..=0xef) => 3,
            (text::UTF8, 0xf0..=0xf4) => 4,
            // 짝이 안 맞는 바이트는 하나만 먹고 지나가기도 한다. 그것까지 둘로 세면 그 뒤의 내력이 한 바이트씩 밀린다
            (_, b) => 1 + (cp != text::UTF8 && text::lead(cp, b) && i + 1 < src.len() && text::decode(cp, &src[i..i + 2], false).0.len() == 1) as usize,
        }
        .min(src.len() - i);
        for _ in 0..1 + (size == 4) as usize {
            at.extend([(i + size - 1) as u32, i as u32]);
        }
        i += size;
    }
    at.resize(2 * fits, n - 1); // 깨진 글자가 섞여 수가 안 맞으면 마지막 글자로 친다
    let from = Origin::Each(x.m.at(s), at.into());
    x.put(d, &t[..fits].iter().flat_map(|c| c.to_le_bytes()).collect::<Vec<_>>(), from)?;
    Ok(if fits < t.len() { x.err(122) } else { t.len() as u32 })
}
fn to_bytes(x: &mut Ctx) -> R {
    let (cp, flags, s, n, d, cap) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?);
    let (or, used) = (x.a(6)?, x.a(7)?);
    if s == 0 || n == 0 || d == 0 && cap != 0 || cap as i32 <= -1 {
        return Ok(x.err(87));
    }
    let Some(cp) = text::page(cp) else { return Ok(x.err(87)) };
    let n = if (n as i32) < 0 { len::<true>(x, s)? + 1 } else { n };
    let v: Vec<u16> = x.m.read_bytes(s, 2 * n)?.chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect();
    let or = if or == 0 {
        vec![b'?']
    } else {
        let two = text::lead(cp, x.m.read(or, 1)? as u8);
        x.m.read_bytes(or, 1 + two as u32)?
    };
    let (b, fits, bad) = text::encode(cp, &v, &or, flags & 0x400 != 0, if cap == 0 { usize::MAX } else { cap as usize });
    if bad && cp == text::UTF8 && flags & 0x80 != 0 {
        return Ok(x.err(1113));
    }
    if used != 0 {
        x.put32(used, (bad && cp != text::UTF8) as u32)?;
    }
    if cap == 0 {
        return Ok(b.len() as u32);
    }
    let mut at = Vec::with_capacity(fits);
    for (i, c) in v.iter().enumerate() {
        let size = match (cp, *c) {
            (_, 0..=0x7f) => 1,
            (text::UTF8, 0x80..=0x7ff | 0xd800..=0xdfff) => 2,
            (text::UTF8, _) => 3,
            _ => text::encode(cp, &[*c], &or, false, 2).0.len(),
        };
        at.extend((0..size).map(|k| 2 * i as u32 + (size > 1 && k == 0) as u32));
        if at.len() >= fits {
            break;
        }
    }
    at.resize(fits, 2 * n - 1);
    let from = Origin::Each(x.m.at(s), at.into());
    x.put(d, &b[..fits], from)?;
    Ok(if fits < b.len() { x.err(122) } else { b.len() as u32 })
}
/// CPINFO: 한 글자가 차지하는 가장 큰 바이트 수, 모르는 글자 대신 쓸 글자, 두 바이트 글자의 첫 바이트 범위
pub fn cp_bytes(cp: u32) -> Option<[u8; 20]> {
    let cp = text::page(cp)?;
    let mut b = [0u8; 20];
    (b[0], b[4]) = (1, b'?');
    match cp {
        text::UTF8 => (b[0], b[4]) = (4, b'?'),
        949 => (b[0], b[6], b[7]) = (2, 0x81, 0xfe),
        _ => {}
    }
    Some(b)
}
fn cp_info(x: &mut Ctx) -> R {
    let Some(b) = cp_bytes(x.a(0)?) else { return Ok(x.err(87)) };
    if x.a(1)? == 0 {
        return Ok(x.err(87));
    }
    x.put(x.a(1)?, &b[..18], Origin::Other)?;
    Ok(TRUE)
}

// ---- 모듈 ----

pub fn find_module(x: &Ctx, name: &str) -> Option<u32> {
    let n = dll_name(name);
    x.k.modules.iter().find(|m| m.name == n).map(|m| m.base).or_else(|| fake(&n).filter(|b| x.m.prot(*b).is_some() || made(&n) && crate::pe::builtin(&n, x.k.long).is_none()))
}
fn module_handle<const W: bool>(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    if a == 0 {
        return Ok(x.k.modules[0].base);
    }
    let name = x.s::<W>(a)?;
    Ok(match find_module(x, &name) {
        Some(b) => b,
        None => x.err(126),
    })
}
/// DLL을 올리고, 불러야 할 시작 함수 목록을 돌려준다. 부르는 일은 kernel32.c가 한다.
fn zh_load(x: &mut Ctx) -> R {
    let (name, wide, list) = (x.a(0)?, x.a(1)? != 0, x.a(3)?);
    let name = if wide { x.s::<true>(name)? } else { x.s::<false>(name)? };
    let mut inits = vec![];
    let quiet = x.a(2)? & 1 != 0;
    // 속만 들여다본 DLL(Qt가 부품을 고를 때 이렇게 한다)을 제대로 쓰려는 것이면, 준비가 안 된 채로 주지 않고 새로 올린다.
    if !quiet && find_module(x, &name).is_some_and(|b| x.k.modules.iter().any(|m| m.base == b && m.raw)) {
        for (b, n) in x.k.modules.iter().filter(|m| m.raw).map(|m| (m.base, m.size)).collect::<Vec<_>>() {
            x.m.unmap(b, n);
        }
        Rc::make_mut(&mut x.k.modules).retain(|m| !m.raw);
    }
    let before = x.k.modules.len();
    // 폴더째로 적어 부른 DLL이 기대는 다른 DLL은, 부탁하면 그 폴더에서도 찾는다.
    let dirs = x.k.dll_dirs.clone();
    if x.a(2)? & 0x108 != 0 && name.contains('\\') {
        let d = parent(&x.k.full(&name)).to_string();
        Rc::make_mut(&mut x.k.dll_dirs).insert(0, (u32::MAX, d));
    }
    // 자원만 볼 때(DATAFILE 등)와 시작 함수를 부르지 말라고 할 때
    let r = if x.a(2)? & 0x62 != 0 && find_module(x, &name).is_none() {
        let p = x.k.full(&name);
        x.k.file(&p).map(|f| f.data.clone()).map(|b| crate::pe::only_data(x.m, x.k, &b, &p)).transpose()
    } else {
        crate::pe::ensure(x.m, x.k, &name, &mut inits)
    };
    x.k.dll_dirs = dirs;
    let r = match r {
        Ok(r) => r,
        Err(e) => {
            x.event("없는 기능", &name, format!("DLL을 올리지 못했다고 답함: {e}"));
            x.put32(list, 0)?;
            return Ok(x.err(193)); // ERROR_BAD_EXE_FORMAT
        }
    };
    if quiet {
        inits.clear();
        Rc::make_mut(&mut x.k.modules).iter_mut().skip(before).for_each(|m| m.raw = true);
    }
    inits.truncate(64);
    Rc::make_mut(&mut x.k.greeted).extend(&inits);
    x.put32(list, inits.len() as u32)?;
    for (i, (f, b)) in inits.into_iter().enumerate() {
        x.put32(list + 4 + 8 * i as u32, f)?;
        x.put32(list + 8 + 8 * i as u32, b)?;
    }
    Ok(match r {
        Some(b) => b,
        None => {
            x.event("없는 기능", &name, "DLL을 찾지 못했다고 답함".into());
            x.err(126)
        }
    })
}
fn module_name<const W: bool>(x: &mut Ctx) -> R {
    let h = x.a(0)?;
    let p = x.k.modules.iter().find(|m| h == 0 || m.base == h).map(|m| m.path.clone());
    let Some(p) = p else { return Ok(x.err(126)) };
    let cap = x.a(2)?;
    let n = x.out_s::<W>(x.a(1)?, cap, &p)?;
    Ok(n.min(cap))
}
/// 압축된 파일이 자기를 푸는 코드가 묻는 중인가. 이때 "없다"고 하면 푸는 일을 포기한다.
fn unpacking(x: &Ctx) -> bool {
    let from = x.ret_addr();
    x.k.modules.iter().any(|m| m.stub.is_some_and(|(a, b)| (a..b).contains(&from)))
}
/// DLL을 찾아볼 폴더를 하나 정한다. NULL이면 정한 것을 지운다.
pub fn dll_dir<const W: bool>(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    let d = if a == 0 { String::new() } else { x.s::<W>(a)? };
    let v = Rc::make_mut(&mut x.k.dll_dirs);
    v.retain(|d| d.0 != 0);
    if !d.is_empty() {
        v.insert(0, (0, d));
    }
    Ok(TRUE)
}
pub fn dll_dir_now<const W: bool>(x: &mut Ctx) -> R {
    let d = x.k.dll_dirs.iter().find(|d| d.0 == 0).map_or(String::new(), |d| d.1.clone());
    if x.a(0)? as usize <= d.len() {
        return Ok(d.len() as u32 + 1);
    }
    x.out_s::<W>(x.a(1)?, x.a(0)?, &d)
}
/// 폴더를 더하고, 나중에 뺄 때 쓸 번호를 돌려준다.
pub fn dll_dir_add(x: &mut Ctx) -> R {
    let d = x.s::<true>(x.a(0)?)?;
    if !d.contains(':') {
        return Ok(x.err(87)); // 온전한 경로만 받는다
    }
    if x.k.file(&d).is_none_or(|f| f.attr & DIR == 0) {
        return Ok(x.err(2));
    }
    let v = Rc::make_mut(&mut x.k.dll_dirs);
    let id = v.iter().map(|d| d.0).max().unwrap_or(0).max(0x30_0000) + 8;
    v.push((id, d));
    Ok(id)
}
pub fn dll_dir_del(x: &mut Ctx) -> R {
    let id = x.a(0)?;
    Rc::make_mut(&mut x.k.dll_dirs).retain(|d| d.0 != id || id == 0);
    Ok(TRUE)
}
/// 시작 함수가 "준비하지 못했다"고 한 DLL을 목록에서 뺀다.
fn zh_drop(x: &mut Ctx) -> R {
    let b = x.a(0)?;
    std::rc::Rc::make_mut(&mut x.k.modules).retain(|m| m.base != b);
    Ok(x.err(1114)) // ERROR_DLL_INIT_FAILED
}
fn expected(dll: &str, name: &str) -> bool {
    const PROBED: [&str; 15] = ["comctl32", "kernel32", "kernelbase", "ntdll", "user32", "gdi32", "advapi32", "shell32", "shcore", "dwmapi", "uxtheme", "msvcrt", "ucrtbase", "powrprof", "version"];
    !PROBED.contains(&dll.trim_end_matches(".dll")) && known::Lost::new(dll, name).args.is_some()
}
fn proc_address(x: &mut Ctx) -> R {
    let (h, a) = (x.a(0)?, x.a(1)?);
    let name = if a < 0x10000 { format!("#{a}") } else { x.s::<false>(a)? };
    let h = if h == 0 { x.k.modules[0].base } else { h };
    let dll = match x.k.modules.iter().find(|m| m.base == h) {
        Some(m) => m.name.clone(),
        None => fakes().iter().find(|d| fake(d) == Some(h)).map_or(String::new(), |d| d.to_string()),
    };
    for n in [&name[..], by_number(&dll, &name)] {
        if let Some(p) = crate::pe::export(x.m, x.k, h, n, &mut vec![]).map_err(Stop::Missing)? {
            return Ok(p);
        }
    }
    Ok(match find_api(&dll, by_number(&dll, &name)) {
        Some(i) => API_BASE + 16 * i,
        // 있는지 보고 없으면 옛 방법을 쓰는 함수는 대개 아래의 DLL에 있다. 거기서는 없다고 하는 편이 낫고,
        // 그 밖의 DLL에서는 윈도우에 당연히 있는 줄 알고 찾는 것이라 "부르면 실패하는 함수"를 준다.
        None if (x.k.packed || unpacking(x) || expected(&dll, &name) || crate::pe::via_ntdll(&dll, &name).is_some()) && !dll.is_empty() => crate::pe::resolve(x.m, x.k, &dll, &name, &mut vec![]).map_err(Stop::Missing)?,
        None => {
            x.event("없는 기능", &name, "그런 함수는 없다고 답함".into());
            x.err(127)
        }
    })
}
