use super::*;
use crate::apis;
use crate::mem;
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
    FindFirstFileA 2 find_first::<false>;
    FindFirstFileW 2 find_first::<true>;
    FindNextFileA 2 find_next::<false>;
    FindNextFileW 2 find_next::<true>;
    FindClose 1 close;
    MoveFileA 2 move_file::<false>;
    MoveFileW 2 move_file::<true>;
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
    SetFileTime 4 |_| Ok(TRUE);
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
    ExitProcess 1 |x| Err(Stop::Exit(x.a(0)?));
    TerminateProcess 2 |x| if x.a(0)? == INVALID { Err(Stop::Exit(x.a(1)?)) } else { Ok(x.err(5)) };
    GetCommandLineA 0 |x| Ok(x.k.cmd_a);
    GetCommandLineW 0 |x| Ok(x.k.cmd_w);
    GetStartupInfoA 1 startup_info;
    GetStartupInfoW 1 startup_info;
    GetCurrentProcess 0 |_| Ok(INVALID);
    GetCurrentThread 0 |_| Ok(INVALID - 1);
    GetCurrentProcessId 0 |_| Ok(1204);
    GetCurrentThreadId 0 |_| Ok(1208);
    IsDebuggerPresent 0 |_| Ok(0);
    GetEnvironmentStringsA 0 |x| Ok(x.k.env_a);
    GetEnvironmentStrings 0 |x| Ok(x.k.env_a);
    GetEnvironmentStringsW 0 |x| Ok(x.k.env_w);
    FreeEnvironmentStringsA 1 |_| Ok(TRUE);
    FreeEnvironmentStringsW 1 |_| Ok(TRUE);
    GetEnvironmentVariableA 3 env_var::<false>;
    GetEnvironmentVariableW 3 env_var::<true>;
    GetComputerNameA 2 computer_name::<false>;
    GetComputerNameW 2 computer_name::<true>;
    GetVersion 0 |_| Ok(0x23f0_0206 & 0x7fff_ffff);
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
    InitializeCriticalSection 1 |_| Ok(0);
    InitializeCriticalSectionAndSpinCount 2 |_| Ok(TRUE);
    InitializeCriticalSectionEx 3 |_| Ok(TRUE);
    EnterCriticalSection 1 |_| Ok(0);
    TryEnterCriticalSection 1 |_| Ok(TRUE);
    LeaveCriticalSection 1 |_| Ok(0);
    DeleteCriticalSection 1 |_| Ok(0);
    CreateMutexA 3 |x| { x.err(0); Ok(x.k.open(Handle::Mutex)) };
    CreateMutexW 3 |x| { x.err(0); Ok(x.k.open(Handle::Mutex)) };
    ReleaseMutex 1 |_| Ok(TRUE);
    CreateEventA 4 |x| { let on = x.a(2)? != 0; Ok(x.k.open(Handle::Event(on))) };
    CreateEventW 4 |x| { let on = x.a(2)? != 0; Ok(x.k.open(Handle::Event(on))) };
    SetEvent 1 |x| { let h = x.a(0)?; Rc::make_mut(&mut x.k.handles).insert(h, Handle::Event(true)); Ok(TRUE) };
    WaitForSingleObject 2 wait_one;
    InterlockedIncrement 1 |x| interlocked(x, |v, _| v.wrapping_add(1), true);
    InterlockedDecrement 1 |x| interlocked(x, |v, _| v.wrapping_sub(1), true);
    InterlockedExchange 2 |x| interlocked(x, |_, n| n, false);
    InterlockedExchangeAdd 2 |x| interlocked(x, |v, n| v.wrapping_add(n), false);
    InterlockedCompareExchange 3 |x| { let c = x.a(2)?; let p = x.a(0)?; let v = x.m.read(p, 4)?; if v == c { let n = x.a(1)?; x.put32(p, n)?; } Ok(v) };
    TlsAlloc 0 tls_alloc;
    TlsFree 1 |x| { let i = x.a(0)?; x.k.tls &= !(1u64 << (i & 63)); Ok(TRUE) };
    TlsGetValue 1 |x| { let i = x.a(0)? & 63; x.err(0); Ok(x.m.read(x.k.teb + 0xe10 + 4 * i, 4)?) };
    TlsSetValue 2 |x| { let i = x.a(0)? & 63; let v = x.a(1)?; x.put32(x.k.teb + 0xe10 + 4 * i, v)?; Ok(TRUE) };
    FlsAlloc 1 tls_alloc;
    FlsFree 1 |x| { let i = x.a(0)?; x.k.tls &= !(1u64 << (i & 63)); Ok(TRUE) };
    FlsGetValue 1 |x| { let i = x.a(0)? & 63; Ok(x.m.read(x.k.teb + 0xe10 + 4 * i, 4)?) };
    FlsSetValue 2 |x| { let i = x.a(0)? & 63; let v = x.a(1)?; x.put32(x.k.teb + 0xe10 + 4 * i, v)?; Ok(TRUE) };
    // 시계
    Sleep 1 |x| { let t = x.a(0)?; if t == INVALID { return Err(Stop::Crash("영원히 잠들었어요".into())); } nap(x, t) };
    SleepEx 2 |x| { let t = x.a(0)?; nap(x, t) };
    GetTickCount 0 |x| { x.ret_from = Origin::Clock; x.event("시계", "", "GetTickCount".into()); Ok((x.ms() + 3_600_000) as u32) };
    GetTickCount64 0 |x| { x.ret_from = Origin::Clock; x.c.r[EDX] = 0; Ok((x.ms() + 3_600_000) as u32) };
    QueryPerformanceCounter 1 |x| { let v = x.n; x.put(x.a(0)?, &v.to_le_bytes(), Origin::Clock)?; Ok(TRUE) };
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
    lstrcmpA 2 |x| { let (a, b) = (x.s::<false>(x.a(0)?)?, x.s::<false>(x.a(1)?)?); Ok(a.cmp(&b) as i32 as u32) };
    lstrcmpW 2 |x| { let (a, b) = (x.s::<true>(x.a(0)?)?, x.s::<true>(x.a(1)?)?); Ok(a.cmp(&b) as i32 as u32) };
    lstrcmpiA 2 |x| { let (a, b) = (x.s::<false>(x.a(0)?)?, x.s::<false>(x.a(1)?)?); Ok(a.to_lowercase().cmp(&b.to_lowercase()) as i32 as u32) };
    lstrcmpiW 2 |x| { let (a, b) = (x.s::<true>(x.a(0)?)?, x.s::<true>(x.a(1)?)?); Ok(a.to_lowercase().cmp(&b.to_lowercase()) as i32 as u32) };
    GetACP 0 |_| Ok(1252);
    GetOEMCP 0 |_| Ok(437);
    IsValidCodePage 1 |x| Ok(matches!(x.a(0)?, 1252 | 437 | 65001) as u32);
    GetCPInfo 2 cp_info;
    IsDBCSLeadByte 1 |_| Ok(0);
    IsDBCSLeadByteEx 2 |_| Ok(0);
    // 모듈
    GetModuleHandleA 1 module_handle::<false>;
    GetModuleHandleW 1 module_handle::<true>;
    GetModuleFileNameA 3 module_name::<false>;
    GetModuleFileNameW 3 module_name::<true>;
    LoadLibraryA 1 load_library::<false>;
    LoadLibraryW 1 load_library::<true>;
    LoadLibraryExA 3 load_library::<false>;
    LoadLibraryExW 3 load_library::<true>;
    FreeLibrary 1 |_| Ok(TRUE);
    DisableThreadLibraryCalls 1 |_| Ok(TRUE);
    GetProcAddress 2 proc_address;
    // 그 밖
    GetLastError 0 |x| Ok(x.m.read(x.k.teb + 0x34, 4)?);
    SetLastError 1 |x| { let e = x.a(0)?; x.err(e); Ok(0) };
    SetErrorMode 1 |_| Ok(0);
    SetUnhandledExceptionFilter 1 |_| Ok(0);
    UnhandledExceptionFilter 1 |_| Err(Stop::Crash("처리하지 못한 예외".into()));
    OutputDebugStringA 1 |_| Ok(0);
    OutputDebugStringW 1 |_| Ok(0);
    IsProcessorFeaturePresent 1 |_| Ok(0);
    EncodePointer 1 |x| x.a(0);
    DecodePointer 1 |x| x.a(0);
    GetStdHandle 1 std_handle;
    SetStdHandle 2 |_| Ok(TRUE);
    SetHandleCount 1 |x| x.a(0);
    GetConsoleMode 2 |x| Ok(x.err(6));
    SetConsoleMode 2 |x| Ok(x.err(6));
    GetConsoleCP 0 |_| Ok(437);
    GetConsoleOutputCP 0 |_| Ok(437);
    WriteConsoleA 5 write_console::<false>;
    WriteConsoleW 5 write_console::<true>;
};

pub const NTDLL: &[Api] = apis! { "ntdll.dll";
    RtlGetVersion 1 |x| { version_ex(x, 276)?; Ok(0) };
};

const HOUR: u64 = 36_000_000_000;

fn ok(b: bool) -> R {
    Ok(b as u32)
}

// ---- 파일 ----

fn create_file<const W: bool>(x: &mut Ctx) -> R {
    let path = x.path::<W>(x.a(0)?)?;
    let (access, how, attr) = (x.a(1)?, x.a(4)?, x.a(5)?);
    let exists = x.k.file(&path).is_some();
    if x.k.is_dir(&path) {
        // 폴더를 여는 특별한 방법은 아직 없다.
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
        f.data = Rc::default();
        f.ver = n;
        if had > 0 {
            x.event("비우기", &path, format!("{had}바이트를 비움"));
        }
    }
    let key = path.to_lowercase();
    let append = access & 0x4000_0002 == 0 && access & 4 != 0;
    Ok(x.k.open(Handle::File { key, pos: 0, access, append, share }))
}

fn overlapped(x: &Ctx, a: u32) -> Result<(), Stop> {
    if a != 0 {
        return Err(Stop::Missing("겹쳐 쓰는 파일 입출력(OVERLAPPED)".into()));
    }
    let _ = x;
    Ok(())
}

fn read_file(x: &mut Ctx) -> R {
    let (h, buf, n, got) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    overlapped(x, x.a(4)?)?;
    match x.k.handles.get(&h).cloned() {
        Some(Handle::File { key, pos, access, append, share }) => {
            if access & 0x9000_0001 == 0 {
                return Ok(x.err(5));
            }
            let Some(f) = x.k.fs.get(&key).cloned() else { return Ok(x.err(2)) };
            let from = (pos as usize).min(f.data.len());
            let to = (from + n as usize).min(f.data.len());
            x.put(buf, &f.data[from..to], Origin::File { path: f.path.clone(), off: from as u32 })?;
            if got != 0 {
                x.put32(got, (to - from) as u32)?;
            }
            Rc::make_mut(&mut x.k.handles).insert(h, Handle::File { key, pos: to as u64, access, append, share });
            if to > from {
                x.event_io("읽기", &f.path, String::new(), buf, (to - from) as u32, from as u32);
            }
            Ok(TRUE)
        }
        // 키보드 입력은 없다. 늘 끝에 닿은 것으로 한다.
        Some(Handle::Std(0)) => {
            if got != 0 {
                x.put32(got, 0)?;
            }
            Ok(TRUE)
        }
        _ => Ok(x.err(6)),
    }
}

fn write_file(x: &mut Ctx) -> R {
    let (h, buf, n, done) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    overlapped(x, x.a(4)?)?;
    match x.k.handles.get(&h).cloned() {
        Some(Handle::File { key, pos, access, append, share }) => {
            if access & 0x5000_0006 == 0 {
                return Ok(x.err(5));
            }
            let b = x.m.read_bytes(buf, n)?;
            let now = x.n;
            let t = START + x.ms() * 10_000;
            let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) else { return Ok(x.err(2)) };
            let d = Rc::make_mut(&mut f.data);
            let at = if append { d.len() } else { pos as usize };
            if d.len() < at + b.len() {
                d.resize(at + b.len(), 0);
            }
            d[at..at + b.len()].copy_from_slice(&b);
            (f.ver, f.mtime) = (now, t);
            let path = f.path.clone();
            let pos = (at + b.len()) as u64;
            Rc::make_mut(&mut x.k.handles).insert(h, Handle::File { key, pos, access, append, share });
            if done != 0 {
                x.put32(done, n)?;
            }
            if n > 0 {
                x.event_io("쓰기", &path, String::new(), buf, n, at as u32);
            }
            Ok(TRUE)
        }
        Some(Handle::Std(1 | 2)) => {
            let b = x.m.read_bytes(buf, n)?;
            Rc::make_mut(&mut x.k.out).extend(b);
            if done != 0 {
                x.put32(done, n)?;
            }
            Ok(TRUE)
        }
        _ => Ok(x.err(6)),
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
    let Some(Handle::File { key, pos, access, append, share }) = x.k.handles.get(&h).cloned() else {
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
    Rc::make_mut(&mut x.k.handles).insert(h, Handle::File { key, pos, access, append, share });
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
    let d = (x.a(2)? as i64) << 32 | x.a(1)? as i64;
    let Some(p) = seek(x, x.a(0)?, d, x.a(4)?)? else { return Ok(FALSE) };
    if x.a(3)? != 0 {
        x.put(x.a(3)?, &p.to_le_bytes(), Origin::Other)?;
    }
    Ok(TRUE)
}
fn size_of(x: &mut Ctx, h: u32) -> Option<u64> {
    match x.k.handles.get(&h) {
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
    let Some(Handle::File { key, pos, .. }) = x.k.handles.get(&x.a(0)?).cloned() else { return Ok(x.err(6)) };
    let n = x.n;
    if let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) {
        Rc::make_mut(&mut f.data).resize(pos as usize, 0);
        f.ver = n;
    }
    Ok(TRUE)
}
fn file_type(x: &mut Ctx) -> R {
    Ok(match x.k.handles.get(&x.a(0)?) {
        Some(Handle::Std(_)) => 3, // 파이프. 화면 폭을 묻지 않게 한다.
        Some(Handle::File { .. }) => 1,
        _ => {
            x.err(6);
            0
        }
    })
}
fn close(x: &mut Ctx) -> R {
    let h = x.a(0)?;
    if Rc::make_mut(&mut x.k.handles).remove(&h).is_none() {
        return Ok(x.err(6));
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
fn find_first<const W: bool>(x: &mut Ctx) -> R {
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
    find_data::<W>(x, x.a(1)?, &items[0])?;
    Ok(x.k.open(Handle::Find { items: Rc::new(items), i: 1 }))
}
fn find_next<const W: bool>(x: &mut Ctx) -> R {
    let h = x.a(0)?;
    let Some(Handle::Find { items, i }) = x.k.handles.get(&h).cloned() else { return Ok(x.err(6)) };
    let Some(f) = items.get(i) else { return Ok(x.err(18)) };
    find_data::<W>(x, x.a(1)?, f)?;
    Rc::make_mut(&mut x.k.handles).insert(h, Handle::Find { items: items.clone(), i: i + 1 });
    Ok(TRUE)
}
fn move_file<const W: bool>(x: &mut Ctx) -> R {
    let (a, b) = (x.path::<W>(x.a(0)?)?, x.path::<W>(x.a(1)?)?);
    let Some(mut f) = x.k.file(&a).cloned() else { return Ok(x.err(2)) };
    if !x.k.shared(&a, 4, 7) {
        return Ok(x.err(32));
    }
    if x.k.is_dir(&a) {
        return Err(Stop::Missing("폴더 이름 바꾸기".into()));
    }
    let same = a.to_lowercase() == b.to_lowercase();
    if x.k.file(&b).is_some() && !same {
        return Ok(x.err(183));
    }
    if !x.k.is_dir(parent(&b)) {
        return Ok(x.err(3));
    }
    f.path = b.clone();
    f.ver = x.n;
    let fs = Rc::make_mut(&mut x.k.fs);
    fs.remove(&a.to_lowercase());
    fs.insert(b.to_lowercase(), f);
    x.event("이름 바꾸기", &a, b);
    Ok(TRUE)
}
fn copy_file<const W: bool>(x: &mut Ctx) -> R {
    let (a, b) = (x.path::<W>(x.a(0)?)?, x.path::<W>(x.a(1)?)?);
    let Some(f) = x.k.file(&a).cloned() else { return Ok(x.err(2)) };
    if x.k.file(&b).is_some() && x.a(2)? != 0 {
        return Ok(x.err(80));
    }
    if !x.k.is_dir(parent(&b)) {
        return Ok(x.err(3));
    }
    let n = x.n;
    x.k.create(&b, f.data.to_vec(), f.attr, n);
    x.event("베끼기", &a, b);
    Ok(TRUE)
}
fn delete_file<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    match x.k.file(&p) {
        None => return Ok(x.err(2)),
        Some(f) if f.attr & (DIR | 1) != 0 => return Ok(x.err(5)),
        _ => {}
    }
    if !x.k.shared(&p, 4, 7) {
        return Ok(x.err(32));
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
    Ok(TRUE)
}
fn remove_dir<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    if !x.k.is_dir(&p) {
        return Ok(x.err(2));
    }
    let key = p.to_lowercase();
    let sub = format!("{key}\\");
    if x.k.fs.keys().any(|k| k.starts_with(&sub)) {
        return Ok(x.err(145));
    }
    Rc::make_mut(&mut x.k.fs).remove(&key);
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
    x.err(2);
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
fn file_time(x: &mut Ctx) -> R {
    let Some(Handle::File { key, .. }) = x.k.handles.get(&x.a(0)?).cloned() else { return Ok(x.err(6)) };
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
    let p = x.path::<W>(x.a(0)?)?;
    let n = x.out_s::<W>(x.a(2)?, x.a(1)?, &p)?;
    let last = x.a(3)?;
    if last != 0 && n < x.a(1)? {
        let i = p.len() - base(&p).len();
        x.put32(last, if base(&p).is_empty() { 0 } else { x.a(2)? + (p[..i].encode_utf16().count() * if W { 2 } else { 1 }) as u32 })?;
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

fn startup_info(x: &mut Ctx) -> R {
    let mut b = [0u8; 68];
    b[0] = 68;
    x.put(x.a(0)?, &b, Origin::Other)?;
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
fn version_ex(x: &mut Ctx, min: u32) -> R {
    let a = x.a(0)?;
    if x.m.read(a, 4)? < min {
        return Ok(x.err(122));
    }
    for (i, v) in [6, 1, 7601, 2].into_iter().enumerate() {
        x.put32(a + 4 + 4 * i as u32, v)?;
    }
    x.put(a + 20, &[0, 0], Origin::Other)?;
    Ok(TRUE)
}
fn system_info(x: &mut Ctx) -> R {
    let v = [0, 4096, 0x10000, 0x7ffe_ffff, 1, 1, 586, 0x10000, 6];
    for (i, v) in v.into_iter().enumerate() {
        x.put32(x.a(0)? + 4 * i as u32, v)?;
    }
    Ok(0)
}
fn std_handle(x: &mut Ctx) -> R {
    Ok(match x.a(0)? as i32 {
        -10 => 0x10,
        -11 => 0x14,
        -12 => 0x18,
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
    let (a, n, p) = (x.a(0)?, x.a(1)?, x.a(3)?);
    if n == 0 || n > 0x4000_0000 {
        return Ok(x.err(87));
    }
    let a = if a == 0 {
        match x.m.find_free(0x0100_0000, n) {
            Some(a) => a,
            None => return Ok(x.err(8)),
        }
    } else {
        a & !0xfff
    };
    // 예약만 해도 바로 연결한다. 예약한 칸을 건드려 오류를 내는 프로그램은 다르게 움직일 수 있다.
    x.m.map(a, n, prot(p));
    Ok(a)
}
fn virtual_free(x: &mut Ctx) -> R {
    let (a, n, how) = (x.a(0)?, x.a(1)?, x.a(2)?);
    if how & 0x4000 != 0 {
        x.m.unmap(a, n);
        return Ok(TRUE);
    }
    // 크기를 0으로 준 해제: 이어진 쪽을 끝까지 푼다. 할당은 64KB 간격이라 옆 덩어리와 붙는 일이 드물다.
    let mut e = a;
    while x.m.prot(e).is_some() && (e == a || e & 0xffff != 0 || e - a < 0x10000) {
        e += 4096;
        if e & 0xffff == 0 && x.m.prot(e).is_none() {
            break;
        }
    }
    while x.m.prot(e).is_some() {
        e += 4096;
    }
    x.m.unmap(a, e - a);
    ok(e > a)
}
fn virtual_protect(x: &mut Ctx) -> R {
    let (a, n, p, old) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let Some(o) = x.m.prot(a) else { return Ok(x.err(487)) };
    x.put32(old, prot_code(o))?;
    x.m.protect(a & !0xfff, n + (a & 0xfff), prot(p));
    Ok(TRUE)
}
fn virtual_query(x: &mut Ctx) -> R {
    let (a, out) = (x.a(0)? & !0xfff, x.a(1)?);
    let p = x.m.prot(a);
    let mut e = a;
    while e < 0x7fff_0000 && x.m.prot(e) == p {
        e += 4096;
    }
    let base = x.k.modules.iter().find(|m| (m.base..m.base + m.size).contains(&a)).map_or(a, |m| m.base);
    let (state, pr, ty) = match p {
        None => (0x10000, 1, 0),
        Some(p) => (0x1000, prot_code(p), if base != a { 0x100_0000 } else { 0x20000 }),
    };
    for (i, v) in [a, base, 0x40, e - a, state, pr, ty].into_iter().enumerate() {
        x.put32(out + 4 * i as u32, v)?;
    }
    Ok(28)
}
fn alloc(x: &mut Ctx, n: u32, zero: bool) -> R {
    let Some((a, grow)) = x.k.heap.alloc(n) else { return Ok(x.err(8)) };
    if let Some((from, len)) = grow {
        x.m.map(from, len, mem::R | mem::W);
    }
    if zero {
        x.put(a, &vec![0; n as usize], Origin::Other)?;
    }
    Ok(a)
}
fn realloc(x: &mut Ctx, a: u32, n: u32, zero: bool) -> R {
    let Some(old) = x.k.heap.size(a) else { return Ok(x.err(87)) };
    let b = alloc(x, n, zero)?;
    if b != 0 {
        let v = x.m.read_bytes(a, old.min(n))?;
        x.put(b, &v, Origin::Copy(a))?;
        x.k.heap.free(a);
    }
    Ok(b)
}

// ---- 기다리기와 스레드 저장소 ----

/// 진짜로 기다리지 않고 가짜 시계만 돌린다. 시간 막대가 빈 시간을 알 수 있게 사건으로 남긴다.
fn nap(x: &mut Ctx, t: u32) -> R {
    if t > 0 {
        x.event_io("잠", "", String::new(), 0, t, 0);
    }
    x.k.slept += t as u64;
    Ok(0)
}
fn wait_one(x: &mut Ctx) -> R {
    let (h, t) = (x.a(0)?, x.a(1)?);
    Ok(match x.k.handles.get(&h) {
        Some(Handle::Mutex | Handle::Event(true)) => 0,
        Some(Handle::Event(false)) if t == INVALID => return Err(Stop::Crash("오지 않을 신호를 기다려요".into())),
        Some(Handle::Event(false)) => {
            nap(x, t)?;
            0x102
        }
        _ => {
            x.err(6);
            INVALID
        }
    })
}
fn interlocked(x: &mut Ctx, f: fn(u32, u32) -> u32, new: bool) -> R {
    let p = x.a(0)?;
    let v = x.m.read(p, 4)?;
    let w = f(v, if new { 0 } else { x.a(1)? });
    x.put32(p, w)?;
    Ok(if new { w } else { v })
}
fn tls_alloc(x: &mut Ctx) -> R {
    let i = (!x.k.tls).trailing_zeros();
    if i >= 64 {
        return Ok(INVALID);
    }
    x.k.tls |= 1 << i;
    x.put32(x.k.teb + 0xe10 + 4 * i, 0)?;
    Ok(i)
}

// ---- 시계 ----

fn now(x: &Ctx, hours: u64) -> u64 {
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
    x.put(d, &b, Origin::Copy(s))?;
    x.put(d + n, &[0; 2][..w as usize], Origin::Other)?;
    Ok(d)
}
fn to_wide(x: &mut Ctx) -> R {
    let (cp, s, n, d, cap) = (x.a(0)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?);
    let n = if n == INVALID { len::<false>(x, s)? + 1 } else { n };
    let b = x.m.read_bytes(s, n)?;
    let t: Vec<u16> = if cp == 65001 { String::from_utf8_lossy(&b).encode_utf16().collect() } else { b.iter().map(|c| *c as u16).collect() };
    if cap == 0 {
        return Ok(t.len() as u32);
    }
    if t.len() as u32 > cap {
        return Ok(x.err(122));
    }
    x.put(d, &t.iter().flat_map(|c| c.to_le_bytes()).collect::<Vec<_>>(), Origin::Other)?;
    Ok(t.len() as u32)
}
fn to_bytes(x: &mut Ctx) -> R {
    let (cp, s, n, d, cap) = (x.a(0)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?);
    let n = if n == INVALID { len::<true>(x, s)? + 1 } else { n };
    let v: Vec<u16> = x.m.read_bytes(s, 2 * n)?.chunks_exact(2).map(|c| u16::from_le_bytes([c[0], c[1]])).collect();
    let t = String::from_utf16_lossy(&v);
    let b = if cp == 65001 { t.into_bytes() } else { Ctx::enc::<false>(&t) };
    if cap == 0 {
        return Ok(b.len() as u32);
    }
    if b.len() as u32 > cap {
        return Ok(x.err(122));
    }
    x.put(d, &b, Origin::Other)?;
    Ok(b.len() as u32)
}
fn cp_info(x: &mut Ctx) -> R {
    let mut b = [0u8; 20];
    (b[0], b[4]) = (1, b'?');
    x.put(x.a(1)?, &b[..18], Origin::Other)?;
    Ok(TRUE)
}

// ---- 모듈 ----

/// 에뮬레이터가 직접 처리하는 DLL의 가짜 주소
const FAKE_DLL: u32 = 0x7b00_0000;
fn fake(name: &str) -> Option<u32> {
    let mut seen: Vec<&str> = vec![];
    for t in tables() {
        for a in t {
            if !seen.contains(&a.dll) {
                seen.push(a.dll);
            }
        }
    }
    seen.iter().position(|d| *d == name).map(|i| FAKE_DLL + i as u32 * 0x10000)
}
fn find_module(x: &Ctx, name: &str) -> Option<u32> {
    let n = dll_name(name);
    x.k.modules.iter().find(|m| m.name == n).map(|m| m.base).or_else(|| fake(&n))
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
fn load_library<const W: bool>(x: &mut Ctx) -> R {
    let name = x.s::<W>(x.a(0)?)?;
    Ok(match find_module(x, &name) {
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
fn proc_address(x: &mut Ctx) -> R {
    let (h, a) = (x.a(0)?, x.a(1)?);
    if a < 0x10000 {
        return Err(Stop::Missing(format!("번호로 함수 찾기(#{a})")));
    }
    let name = x.s::<false>(a)?;
    if let Some(m) = x.k.modules.iter().find(|m| m.base == h) {
        return Ok(match m.exports.get(&name).copied() {
            Some(v) => v,
            None => x.err(127),
        });
    }
    let id = tables().iter().flat_map(|t| t.iter()).map(|a| a.dll).find(|d| fake(d) == Some(h)).and_then(|d| find_api(d, &name));
    Ok(match id {
        Some(i) => API_BASE + 16 * i,
        None => {
            x.event("없는 기능", &name, "그런 함수는 없다고 답함".into());
            x.err(127)
        }
    })
}
