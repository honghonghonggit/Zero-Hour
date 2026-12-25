//! kernel32 가운데 파일 정보, 통로(pipe), 파일 지도, 디스크, 콘솔, 프로세스.
use super::kernel::*;
use super::*;
use crate::apis;
use crate::mem;
use std::rc::Rc;

/// 통로를 기다리는 열쇠
pub const PIPE: u64 = 1 << 41;
const SERIAL: u32 = 0x5a48_2026;

pub const OS: &[Api] = apis! { "kernel32.dll";
    GetFileInformationByHandle 2 file_info;
    GetFileInformationByHandleEx 4 file_info_ex;
    SetFileInformationByHandle 4 set_file_info;
    GetFileAttributesExA 3 attr_ex::<false>;
    GetFileAttributesExW 3 attr_ex::<true>;
    GetFinalPathNameByHandleW 4 |x| { let h = x.a(0)?; let p = match x.k.hnd(h) { Some(Handle::File { key, .. }) => x.k.fs.get(key).map(|f| f.path.clone()), Some(Handle::Dir(p)) => Some(p.clone()), _ => None }; match p { Some(p) => x.out_s::<true>(x.a(1)?, x.a(2)?, &format!("\\\\?\\{p}")), None => Ok(x.err(6)) } };
    GetShortPathNameA 3 same_path::<false>;
    GetShortPathNameW 3 same_path::<true>;
    GetLongPathNameA 3 same_path::<false>;
    GetLongPathNameW 3 same_path::<true>;
    GetBinaryTypeA 2 |x| Ok(x.err(193));
    GetBinaryTypeW 2 |x| Ok(x.err(193));
    GetCompressedFileSizeA 2 |x| { let p = x.path::<false>(x.a(0)?)?; Ok(match x.k.file(&p).map(|f| f.data.len() as u32) { Some(n) => n, None => { x.err(2); INVALID } }) };
    GetCompressedFileSizeW 2 |x| { let p = x.path::<true>(x.a(0)?)?; Ok(match x.k.file(&p).map(|f| f.data.len() as u32) { Some(n) => n, None => { x.err(2); INVALID } }) };
    LockFile 5 |_| Ok(TRUE);
    LockFileEx 6 |_| Ok(TRUE);
    UnlockFile 5 |_| Ok(TRUE);
    UnlockFileEx 5 |_| Ok(TRUE);
    DeviceIoControl 8 |x| Ok(x.err(1));
    GetOverlappedResult 4 |x| { let n = x.m.read(x.a(1)? + 4, 4)?; x.put32(x.a(2)?, n)?; Ok(TRUE) };
    CancelIo 1 |_| Ok(TRUE);
    CreateHardLinkW 3 |x| Ok(x.err(1));
    CreateSymbolicLinkW 3 |x| Ok(x.err(1314));
    // 디스크
    GetVolumeInformationA 8 volume::<false>;
    GetVolumeInformationW 8 volume::<true>;
    GetLogicalDriveStringsA 2 |x| { let (n, p) = (x.a(0)?, x.a(1)?); if n < 5 { return Ok(5); } x.put(p, b"C:\\\0\0", Origin::Other)?; Ok(4) };
    GetLogicalDriveStringsW 2 |x| { let (n, p) = (x.a(0)?, x.a(1)?); if n < 5 { return Ok(5); } let b = Ctx::enc::<true>("C:\\\0\0"); x.put(p, &b, Origin::Other)?; Ok(4) };
    GetDiskFreeSpaceA 5 disk_free;
    GetDiskFreeSpaceW 5 disk_free;
    GetDiskFreeSpaceExA 4 disk_free_ex;
    GetDiskFreeSpaceExW 4 disk_free_ex;
    AreFileApisANSI 0 |_| Ok(TRUE);
    SetFileApisToOEM 0 |_| Ok(0);
    SetFileApisToANSI 0 |_| Ok(0);
    GetSystemWindowsDirectoryW 2 |x| x.out_s::<true>(x.a(0)?, x.a(1)?, "C:\\Windows");
    GetSystemWindowsDirectoryA 2 |x| x.out_s::<false>(x.a(0)?, x.a(1)?, "C:\\Windows");
    // 통로와 손잡이
    CreatePipe 4 |x| { x.k.next_obj += 1; let id = x.k.next_obj; Rc::make_mut(&mut x.k.pipes).insert(id, (vec![], 0)); let (r, w) = (x.k.open(Handle::Pipe(id, false)), x.k.open(Handle::Pipe(id, true))); x.put32(x.a(0)?, r)?; x.put32(x.a(1)?, w)?; Ok(TRUE) };
    PeekNamedPipe 6 peek_pipe;
    CreateNamedPipeA 8 |x| { x.err(5); Ok(INVALID) };
    CreateNamedPipeW 8 |x| { x.err(5); Ok(INVALID) };
    DuplicateHandle 7 duplicate;
    GetHandleInformation 2 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    SetHandleInformation 3 |_| Ok(TRUE);
    SetStdHandle 2 |x| { let (w, h) = (x.a(0)? as i32, x.a(1)?); let i = (-10 - w) as usize; if i > 2 { return Ok(x.err(6)); } x.k.std[i] = h; Ok(TRUE) };
    CreateFileMappingA 6 map_new::<false>;
    CreateFileMappingW 6 map_new::<true>;
    OpenFileMappingA 3 map_open::<false>;
    OpenFileMappingW 3 map_open::<true>;
    MapViewOfFile 5 |x| map_view(x, 0);
    MapViewOfFileEx 6 |x| map_view(x, 0);
    FlushViewOfFile 2 |x| { let a = x.a(0)?; flush_view(x, a)?; Ok(TRUE) };
    UnmapViewOfFile 1 unmap_view;
    // 환경과 프로세스
    SetEnvironmentVariableA 2 set_env::<false>;
    SetEnvironmentVariableW 2 set_env::<true>;
    CreateProcessA 10 create_process::<false>;
    CreateProcessW 10 create_process::<true>;
    WinExec 2 |x| { let p = x.s::<false>(x.a(0)?)?; x.event("실행 시도", &p, "가짜 PC에서는 다른 프로그램을 켜 주지 않음".into()); Ok(2) };
    OpenProcess 3 |x| if x.a(2)? == 1204 { Ok(INVALID) } else { Ok(x.err(87)) };
    GetExitCodeProcess 2 |x| { x.put32(x.a(1)?, 259)?; Ok(TRUE) };
    GetProcessId 1 |_| Ok(1204);
    GetProcessVersion 1 |_| Ok(0x0004_0000);
    GetPriorityClass 1 |_| Ok(0x20);
    SetPriorityClass 2 |_| Ok(TRUE);
    GetProcessPriorityBoost 2 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    SetProcessPriorityBoost 2 |_| Ok(TRUE);
    SetThreadPriorityBoost 2 |_| Ok(TRUE);
    GetProcessAffinityMask 3 |x| { x.put32(x.a(1)?, 1)?; x.put32(x.a(2)?, 1)?; Ok(TRUE) };
    SetProcessAffinityMask 2 |_| Ok(TRUE);
    SetProcessWorkingSetSize 3 |_| Ok(TRUE);
    GetProcessIoCounters 2 |x| { x.put(x.a(1)?, &[0; 48], Origin::Other)?; Ok(TRUE) };
    GetSystemTimes 3 |x| { let t = (x.ms() * 10_000).to_le_bytes(); for i in 0..3 { let p = x.a(i)?; if p != 0 { x.put(p, &t, Origin::Clock)?; } } Ok(TRUE) };
    GetNumaHighestNodeNumber 1 |x| { x.put32(x.a(0)?, 0)?; Ok(TRUE) };
    GetLogicalProcessorInformation 2 |x| Ok(x.err(120));
    GetActiveProcessorCount 1 |_| Ok(1);
    ReadProcessMemory 5 |x| { let (from, to, n, done) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?); let Ok(b) = x.m.read_bytes(from, n) else { return Ok(x.err(299)) }; x.put(to, &b, Origin::Copy(from))?; if done != 0 { x.put32(done, n)?; } Ok(TRUE) };
    WriteProcessMemory 5 |x| { let (to, from, n, done) = (x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?); if x.a(0)? != INVALID { return Ok(x.err(5)); } let b = x.m.read_bytes(from, n)?; x.put(to, &b, Origin::Copy(from))?; if done != 0 { x.put32(done, n)?; } Ok(TRUE) };
    FlushInstructionCache 3 |_| Ok(TRUE);
    CreateToolhelp32Snapshot 2 |x| Ok(x.k.open(Handle::Crypt));
    Process32FirstW 2 process32::<true, true>;
    Process32NextW 2 process32::<true, false>;
    Process32First 2 process32::<false, true>;
    Process32Next 2 process32::<false, false>;
    Module32FirstW 2 |x| Ok(x.err(18));
    SetThreadStackGuarantee 1 |_| Ok(TRUE);
    SetThreadExecutionState 1 |_| Ok(0x8000_0000);
    SetThreadDescription 2 |_| Ok(0);
    CheckRemoteDebuggerPresent 2 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    GetComputerNameExW 3 |x| { let (p, cap) = (x.a(1)?, x.a(2)?); let have = x.m.read(cap, 4)?; let n = x.out_s::<true>(p, have, COMPUTER)?; x.put32(cap, n)?; if n >= have { return Ok(x.err(234)); } Ok(TRUE) };
    GetModuleHandleExA 3 module_ex::<false>;
    GetModuleHandleExW 3 module_ex::<true>;
    GetProductInfo 5 |x| { x.put32(x.a(4)?, 1)?; Ok(TRUE) };
    // 메모리
    GlobalMemoryStatus 1 |x| { let v = [32, 25, 0x4000_0000, 0x3000_0000, 0x7fff_f000, 0x6000_0000, 0x7ffe_0000, 0x7000_0000]; for (i, v) in v.into_iter().enumerate() { x.put32(x.a(0)? + 4 * i as u32, v)?; } Ok(0) };
    GlobalMemoryStatusEx 1 |x| { let a = x.a(0)?; let v = [25, 0x4000_0000, 0, 0x3000_0000, 0, 0x7fff_f000, 0, 0x6000_0000, 0, 0x7ffe_0000, 0, 0x7000_0000, 0, 0, 0]; for (i, v) in v.into_iter().enumerate() { x.put32(a + 4 + 4 * i as u32, v)?; } Ok(TRUE) };
    GlobalReAlloc 3 |x| if x.a(2)? & 0x80 != 0 { x.a(0) } else { realloc(x, x.a(0)?, x.a(1)?, x.a(2)? & 0x40 != 0) };
    LocalReAlloc 3 |x| if x.a(2)? & 0x80 != 0 { x.a(0) } else { realloc(x, x.a(0)?, x.a(1)?, x.a(2)? & 0x40 != 0) };
    GlobalSize 1 |x| Ok(x.k.heap.size(x.a(0)?).unwrap_or(0));
    LocalSize 1 |x| Ok(x.k.heap.size(x.a(0)?).unwrap_or(0));
    GlobalFlags 1 |_| Ok(0);
    LocalFlags 1 |_| Ok(0);
    GlobalHandle 1 |x| x.a(0);
    LocalHandle 1 |x| x.a(0);
    LocalLock 1 |x| x.a(0);
    LocalUnlock 1 |_| Ok(FALSE);
    HeapValidate 3 |_| Ok(TRUE);
    HeapCompact 2 |_| Ok(0x10_0000);
    HeapLock 1 |_| Ok(TRUE);
    HeapUnlock 1 |_| Ok(TRUE);
    HeapQueryInformation 5 |x| { let (p, n) = (x.a(2)?, x.a(4)?); if p != 0 { x.put32(p, 2)?; } if n != 0 { x.put32(n, 4)?; } Ok(TRUE) };
    VirtualAllocEx 5 |x| Ok(x.err(5));
    VirtualLock 2 |_| Ok(TRUE);
    VirtualUnlock 2 |_| Ok(TRUE);
    GetLargePageMinimum 0 |_| Ok(0);
    // 콘솔은 없다. 화면이 아니라 통로에 이어진 것으로 답한다.
    SetConsoleCtrlHandler 2 |_| Ok(TRUE);
    GetConsoleScreenBufferInfo 2 |x| Ok(x.err(6));
    SetConsoleTextAttribute 2 |x| Ok(x.err(6));
    SetConsoleCursorPosition 2 |x| Ok(x.err(6));
    SetConsoleCursorInfo 2 |x| Ok(x.err(6));
    GetConsoleCursorInfo 2 |x| Ok(x.err(6));
    FillConsoleOutputCharacterA 5 |x| Ok(x.err(6));
    FillConsoleOutputCharacterW 5 |x| Ok(x.err(6));
    FillConsoleOutputAttribute 5 |x| Ok(x.err(6));
    ReadConsoleA 5 |x| Ok(x.err(6));
    ReadConsoleW 5 |x| Ok(x.err(6));
    ReadConsoleInputA 4 |x| Ok(x.err(6));
    ReadConsoleInputW 4 |x| Ok(x.err(6));
    PeekConsoleInputA 4 |x| Ok(x.err(6));
    PeekConsoleInputW 4 |x| Ok(x.err(6));
    GetNumberOfConsoleInputEvents 2 |x| Ok(x.err(6));
    FlushConsoleInputBuffer 1 |x| Ok(x.err(6));
    CreateConsoleScreenBuffer 5 |x| { x.err(6); Ok(INVALID) };
    ScrollConsoleScreenBufferA 5 |x| Ok(x.err(6));
    ScrollConsoleScreenBufferW 5 |x| Ok(x.err(6));
    SetConsoleScreenBufferSize 2 |x| Ok(x.err(6));
    SetConsoleWindowInfo 3 |x| Ok(x.err(6));
    SetConsoleActiveScreenBuffer 1 |x| Ok(x.err(6));
    WriteConsoleOutputA 5 |x| Ok(x.err(6));
    WriteConsoleOutputW 5 |x| Ok(x.err(6));
    ReadConsoleOutputA 5 |x| Ok(x.err(6));
    ReadConsoleOutputW 5 |x| Ok(x.err(6));
    WriteConsoleOutputCharacterA 5 |x| Ok(x.err(6));
    WriteConsoleOutputCharacterW 5 |x| Ok(x.err(6));
    ReadConsoleOutputCharacterA 5 |x| Ok(x.err(6));
    ReadConsoleOutputCharacterW 5 |x| Ok(x.err(6));
    WriteConsoleOutputAttribute 5 |x| Ok(x.err(6));
    ReadConsoleOutputAttribute 5 |x| Ok(x.err(6));
    GetLargestConsoleWindowSize 1 |x| Ok(x.err(6));
    GetConsoleTitleA 2 |x| Ok(x.err(6));
    GetConsoleTitleW 2 |x| Ok(x.err(6));
    GetConsoleDisplayMode 1 |x| Ok(x.err(6));
    GetConsoleProcessList 2 |x| Ok(x.err(6));
    GenerateConsoleCtrlEvent 2 |x| Ok(x.err(6));
    WriteConsoleInputA 4 |x| Ok(x.err(6));
    WriteConsoleInputW 4 |x| Ok(x.err(6));
    GetNumberOfConsoleMouseButtons 1 |x| Ok(x.err(6));
    GetCurrentConsoleFont 3 |x| Ok(x.err(6));
    GetConsoleScreenBufferInfoEx 2 |x| Ok(x.err(6));
    SetConsoleTitleA 1 |_| Ok(TRUE);
    SetConsoleTitleW 1 |_| Ok(TRUE);
    SetConsoleCP 1 |_| Ok(TRUE);
    SetConsoleOutputCP 1 |_| Ok(TRUE);
    GetConsoleWindow 0 |_| Ok(0);
    AllocConsole 0 |x| Ok(x.err(5));
    FreeConsole 0 |_| Ok(TRUE);
    AttachConsole 1 |x| Ok(x.err(6));
    Beep 2 |_| Ok(TRUE);
    GetCPInfoExA 3 |x| Ok(x.err(87));
    GetCPInfoExW 3 |x| { let a = x.a(2)?; let mut b = vec![0u8; 544]; (b[0], b[4], b[18]) = (1, b'?', b'?'); b[20..24].copy_from_slice(&1252u32.to_le_bytes()); b[24..].iter_mut().zip(Ctx::enc::<true>("1252  (ANSI - Latin I)")).for_each(|(d, s)| *d = s); x.put(a, &b, Origin::Other)?; Ok(TRUE) };
    OpenFile 3 open_file;
    _lclose 1 |x| { let h = x.a(0)?; Ok(if x.k.close(h) { 0 } else { INVALID }) };
};

impl Kernel {
    /// 복제한 손잡이면 원래 손잡이의 번호
    pub fn real(&self, h: u32) -> u32 {
        match self.handles.get(&h) {
            Some(Handle::Same(o)) => *o,
            _ => h,
        }
    }
    pub fn hnd(&self, h: u32) -> Option<&Handle> {
        self.handles.get(&self.real(h))
    }
    pub fn close(&mut self, h: u32) -> bool {
        let t = Rc::make_mut(&mut self.handles);
        let Some(old) = t.remove(&h) else { return false };
        if let Handle::Same(_) = old {
            return true;
        }
        // 복제본이 남아 있으면 그쪽이 주인이 된다.
        if let Some(d) = t.iter().find(|(_, v)| **v == Handle::Same(h)).map(|x| *x.0) {
            t.insert(d, old);
            for v in t.values_mut().filter(|v| **v == Handle::Same(h)) {
                *v = Handle::Same(d);
            }
            return true;
        }
        if let Handle::Pipe(id, _) = old {
            self.wake(PIPE | id as u64, false);
        }
        true
    }
}

fn info(f: &File) -> Vec<u8> {
    let mut b = f.attr.to_le_bytes().to_vec();
    for t in [f.ctime, f.mtime, f.mtime] {
        b.extend(t.to_le_bytes());
    }
    b
}
fn file_of(x: &mut Ctx, h: u32) -> Option<File> {
    match x.k.hnd(h) {
        Some(Handle::File { key, .. }) => x.k.fs.get(key).cloned(),
        Some(Handle::Dir(p)) => x.k.file(p).cloned(),
        _ => {
            x.err(6);
            None
        }
    }
}
fn file_info(x: &mut Ctx) -> R {
    let Some(f) = file_of(x, x.a(0)?) else { return Ok(FALSE) };
    let mut b = info(&f);
    for v in [SERIAL, 0, f.data.len() as u32, 1, 0, f.id] {
        b.extend(v.to_le_bytes());
    }
    x.put(x.a(1)?, &b, Origin::Other)?;
    Ok(TRUE)
}
fn file_info_ex(x: &mut Ctx) -> R {
    let (class, out) = (x.a(1)?, x.a(2)?);
    let Some(f) = file_of(x, x.a(0)?) else { return Ok(FALSE) };
    let mut b = vec![];
    match class {
        0 => {
            for t in [f.ctime, f.mtime, f.mtime, f.mtime] {
                b.extend(t.to_le_bytes());
            }
            b.extend((f.attr as u64).to_le_bytes());
        }
        1 => {
            b.extend((f.data.len() as u64).div_ceil(4096).wrapping_mul(4096).to_le_bytes());
            b.extend((f.data.len() as u64).to_le_bytes());
            b.extend([1, 0, 0, 0, 0, (f.attr & DIR != 0) as u8, 0, 0]);
        }
        9 => b.extend([f.attr, 0].iter().flat_map(|v| v.to_le_bytes())),
        _ => return Ok(x.err(87)),
    }
    x.put(out, &b, Origin::Other)?;
    Ok(TRUE)
}
fn set_file_info(x: &mut Ctx) -> R {
    let (h, class, p) = (x.a(0)?, x.a(1)?, x.a(2)?);
    match class {
        0 => {
            if let Some(f) = file_of(x, h) {
                let m = x.m.read(p + 16, 4)? as u64 | (x.m.read(p + 20, 4)? as u64) << 32;
                if let Some(f) = x.k.file_mut(&f.path) {
                    if m != 0 {
                        f.mtime = m;
                    }
                }
            }
            Ok(TRUE)
        }
        _ => Ok(x.err(87)),
    }
}
fn attr_ex<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    let f = match x.k.file(&p) {
        Some(f) => f.clone(),
        None if x.k.is_dir(&p) => File { path: p, data: Rc::default(), attr: DIR, ctime: START, mtime: START, ver: 0, id: 0 },
        None => {
            let e = x.k.absent(&p);
            return Ok(x.err(e));
        }
    };
    let mut b = info(&f);
    b.extend(((f.data.len() as u64) << 32).to_le_bytes());
    x.put(x.a(2)?, &b, Origin::Other)?;
    Ok(TRUE)
}
fn same_path<const W: bool>(x: &mut Ctx) -> R {
    let s = x.s::<W>(x.a(0)?)?;
    let p = x.k.full(&s);
    if x.k.file(&p).is_none() && !x.k.is_dir(&p) {
        return Ok(x.err(2));
    }
    x.out_s::<W>(x.a(1)?, x.a(2)?, &s)
}
fn volume<const W: bool>(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    if a != 0 && !x.k.full(&x.s::<W>(a)?).starts_with("C:") {
        return Ok(x.err(3));
    }
    if x.a(1)? != 0 {
        x.out_s::<W>(x.a(1)?, x.a(2)?, "ZEROHOUR")?;
    }
    for (i, v) in [(3, SERIAL), (4, 255), (5, 0x0004_00ff)] {
        if x.a(i)? != 0 {
            x.put32(x.a(i)?, v)?;
        }
    }
    if x.a(6)? != 0 {
        x.out_s::<W>(x.a(6)?, x.a(7)?, "NTFS")?;
    }
    Ok(TRUE)
}
fn disk_free(x: &mut Ctx) -> R {
    for (i, v) in [(1, 8), (2, 512), (3, 0x0100_0000), (4, 0x0200_0000)] {
        if x.a(i)? != 0 {
            x.put32(x.a(i)?, v)?;
        }
    }
    Ok(TRUE)
}
fn disk_free_ex(x: &mut Ctx) -> R {
    for (i, v) in [(1, 64u64 << 30), (2, 128 << 30), (3, 64 << 30)] {
        if x.a(i)? != 0 {
            x.put(x.a(i)?, &v.to_le_bytes(), Origin::Other)?;
        }
    }
    Ok(TRUE)
}
fn peek_pipe(x: &mut Ctx) -> R {
    let (h, buf, cap, got, avail, left) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?);
    let b = match x.k.hnd(h) {
        Some(Handle::Std(0)) => x.k.stdin[x.k.stdin_at..].to_vec(),
        Some(Handle::Pipe(id, false)) => x.k.pipes[id].0.clone(),
        _ => return Ok(x.err(6)),
    };
    if b.is_empty() && matches!(x.k.hnd(h), Some(Handle::Std(0))) {
        return Ok(x.err(109));
    }
    let n = b.len().min(cap as usize);
    if buf != 0 {
        x.put(buf, &b[..n], Origin::Other)?;
    }
    for (p, v) in [(got, if buf != 0 { n } else { 0 }), (avail, b.len()), (left, 0)] {
        if p != 0 {
            x.put32(p, v as u32)?;
        }
    }
    Ok(TRUE)
}
fn duplicate(x: &mut Ctx) -> R {
    let (h, out, opt) = (x.a(1)?, x.a(3)?, x.a(6)?);
    let new = if h == INVALID - 1 {
        let o = x.k.me().obj;
        x.k.open(Handle::Obj(o))
    } else if h == INVALID {
        INVALID
    } else {
        let r = x.k.real(h);
        match x.k.handles.get(&r).cloned() {
            Some(v @ (Handle::File { .. } | Handle::Pipe(..))) => {
                let _ = v;
                x.k.open(Handle::Same(r))
            }
            Some(v) => x.k.open(v),
            None => return Ok(x.err(6)),
        }
    };
    if opt & 1 != 0 {
        x.k.close(h);
    }
    x.put32(out, new)?;
    Ok(TRUE)
}

// ---- 파일을 메모리에 펼치기 ----

fn map_new<const W: bool>(x: &mut Ctx) -> R {
    let (h, prot, lo, name) = (x.a(0)?, x.a(2)? & 0xff, x.a(4)?, x.a(5)?);
    let name = if name == 0 { String::new() } else { x.s::<W>(name)? };
    x.err(0);
    if !name.is_empty() {
        if let Some(v) = x.k.handles.values().find(|v| matches!(v, Handle::Map { name: n, .. } if *n == name)).cloned() {
            x.err(183);
            return Ok(x.k.open(v));
        }
    }
    let write = prot == 4 || prot == 0x40;
    let (key, size) = if h == INVALID {
        (None, lo)
    } else {
        let Some(Handle::File { key, .. }) = x.k.hnd(h).cloned() else { return Ok(x.err(6)) };
        let n = x.k.fs.get(&key).map_or(0, |f| f.data.len() as u32);
        if lo > n {
            if !write {
                return Ok(x.err(8));
            }
            if x.guarded(&key, "길이 바꾸기를 막음") {
                return Ok(FALSE);
            }
            if let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) {
                Rc::make_mut(&mut f.data).resize(lo as usize, 0);
            }
        }
        if n == 0 && lo == 0 {
            return Ok(x.err(1006));
        }
        (Some(key), if lo == 0 { n } else { lo })
    };
    // 같은 지도를 여러 번 펼쳐도 같은 메모리가 보이도록 번호를 붙여 둔다.
    x.k.next_obj += 1;
    let id = x.k.next_obj;
    Ok(x.k.open(Handle::Map { key, name, size, write, id }))
}
fn map_open<const W: bool>(x: &mut Ctx) -> R {
    let name = x.s::<W>(x.a(2)?)?;
    match x.k.handles.values().find(|v| matches!(v, Handle::Map { name: n, .. } if *n == name)).cloned() {
        Some(v) => Ok(x.k.open(v)),
        None => Ok(x.err(2)),
    }
}
fn map_view(x: &mut Ctx, _at: u32) -> R {
    let (h, access, off, n) = (x.a(0)?, x.a(1)?, x.a(3)?, x.a(4)?);
    let Some(Handle::Map { key, size, write, id, .. }) = x.k.hnd(h).cloned() else { return Ok(x.err(6)) };
    if key.is_none() {
        if let Some((a, v)) = x.k.views.iter().find(|(_, v)| v.id == id).map(|(a, v)| (*a, v.clone())) {
            Rc::make_mut(&mut x.k.views).insert(a, View { count: v.count + 1, ..v });
            return Ok(a + off);
        }
    }
    let (off, len) = if key.is_none() { (0, size) } else { (off, if n == 0 { size.saturating_sub(off) } else { n }) };
    if len == 0 {
        return Ok(x.err(87));
    }
    let Some(a) = x.m.find_free(0x0200_0000, len) else { return Ok(x.err(8)) };
    x.m.map(a, len, mem::R | mem::W);
    let copy = access & 1 != 0 && access & 2 == 0;
    let w = write && access & 2 != 0;
    if let Some(f) = key.as_ref().and_then(|k| x.k.fs.get(k)).cloned() {
        let from = (off as usize).min(f.data.len());
        let to = (from + len as usize).min(f.data.len());
        x.put(a, &f.data[from..to], Origin::File { path: f.path.clone(), off })?;
        x.event_io("읽기", &f.path, String::new(), a, (to - from) as u32, off);
    }
    if !w && !copy {
        x.m.protect(a, len, mem::R);
    }
    Rc::make_mut(&mut x.k.views).insert(a, View { key: if w { key } else { None }, off, len, id, count: 1 });
    Ok(if off != 0 && x.k.views[&a].key.is_none() && len == size { a + off } else { a })
}
/// 펼친 메모리에서 바뀐 것을 파일에 되돌려 적는다.
fn flush_view(x: &mut Ctx, a: u32) -> Result<(), Stop> {
    let Some(v) = x.k.views.get(&a).cloned() else { return Ok(()) };
    let Some(key) = v.key else { return Ok(()) };
    let b = x.m.read_bytes(a, v.len)?;
    let (n, t) = (x.n, START + x.ms() * 10_000);
    if x.k.guard && x.k.fs.get(&key).is_some_and(|f| f.id < x.k.born && f.data.get(v.off as usize..).is_some_and(|d| !d.starts_with(&b) && !b.starts_with(d))) {
        x.guarded(&key, "덮어쓰기를 막음");
        return Ok(());
    }
    let Some(f) = Rc::make_mut(&mut x.k.fs).get_mut(&key) else { return Ok(()) };
    let end = (v.off as usize + b.len()).min(f.data.len());
    let now = &f.data[(v.off as usize).min(end)..end];
    let Some(first) = (0..now.len()).find(|i| now[*i] != b[*i]) else { return Ok(()) };
    let last = (0..now.len()).rev().find(|i| now[*i] != b[*i]).unwrap();
    Rc::make_mut(&mut f.data)[v.off as usize + first..=v.off as usize + last].copy_from_slice(&b[first..=last]);
    (f.ver, f.mtime) = (n, t);
    let path = f.path.clone();
    x.event_io("쓰기", &path, String::new(), a + first as u32, (last - first + 1) as u32, v.off + first as u32);
    Ok(())
}
fn unmap_view(x: &mut Ctx) -> R {
    let a = x.a(0)?;
    let Some(v) = x.k.views.get(&a).cloned() else { return Ok(x.err(487)) };
    flush_view(x, a)?;
    let t = Rc::make_mut(&mut x.k.views);
    if v.count > 1 {
        t.insert(a, View { count: v.count - 1, ..v });
    } else {
        t.remove(&a);
        x.m.unmap(a, v.len);
    }
    Ok(TRUE)
}

// ---- 환경과 프로세스 ----

fn set_env<const W: bool>(x: &mut Ctx) -> R {
    let (k, v) = (x.s::<W>(x.a(0)?)?, x.a(1)?);
    let v = if v == 0 { None } else { Some(x.s::<W>(v)?) };
    let e = Rc::make_mut(&mut x.k.env);
    let i = e.iter().position(|e| e.0.eq_ignore_ascii_case(&k));
    match (i, v) {
        (Some(i), Some(v)) => e[i].1 = v,
        (Some(i), None) => {
            e.remove(i);
        }
        (None, Some(v)) => {
            e.push((k, v));
            e.sort_by_key(|e| e.0.to_lowercase());
        }
        _ => return Ok(x.err(203)),
    }
    (x.k.env_a, x.k.env_w) = (0, 0); // 다음에 물을 때 새로 적는다
    Ok(TRUE)
}
pub fn env_block<const W: bool>(x: &mut Ctx) -> R {
    let now = if W { x.k.env_w } else { x.k.env_a };
    if now != 0 {
        return Ok(now);
    }
    let s: String = x.k.env.iter().map(|(a, b)| format!("{a}={b}\0")).collect::<String>() + "\0";
    let b = Ctx::enc::<W>(&s);
    let a = alloc(x, b.len() as u32, false)?;
    x.put(a, &b, Origin::Other)?;
    if W {
        x.k.env_w = a;
    } else {
        x.k.env_a = a;
    }
    Ok(a)
}
/// 다른 프로그램을 켜려는 것은 중요한 단서라 기록에 남긴다. 켜 주지는 않는다.
fn create_process<const W: bool>(x: &mut Ctx) -> R {
    let (a, b) = (x.a(0)?, x.a(1)?);
    let name = if b != 0 { x.s::<W>(b)? } else { x.s::<W>(a)? };
    x.event("실행 시도", &name, "가짜 PC에서는 다른 프로그램을 켜 주지 않음".into());
    Ok(x.err(2))
}
fn module_ex<const W: bool>(x: &mut Ctx) -> R {
    let (f, a, out) = (x.a(0)?, x.a(1)?, x.a(2)?);
    let base = if f & 4 != 0 {
        x.k.modules.iter().find(|m| (m.base..m.base + m.size).contains(&a)).map(|m| m.base)
    } else if a == 0 {
        Some(x.k.modules[0].base)
    } else {
        let n = x.s::<W>(a)?;
        find_module(x, &n)
    };
    x.put32(out, base.unwrap_or(0))?;
    if base.is_none() {
        x.err(126);
    }
    Ok(base.is_some() as u32)
}
fn open_file(x: &mut Ctx) -> R {
    let (p, of, m) = (x.path::<false>(x.a(0)?)?, x.a(1)?, x.a(2)?);
    let exists = x.k.file(&p).is_some();
    let mut b = vec![136u8, 1, if exists { 0 } else { 2 }, 0, 0, 0, 0, 0];
    b.extend(Ctx::enc::<false>(&p));
    b.push(0);
    b.truncate(136);
    x.put(of, &b, Origin::Other)?;
    if m & 0x1000 == 0 && !exists {
        x.err(2);
        return Ok(INVALID);
    }
    if m & 0x4000 != 0 {
        return Ok(1);
    }
    if m & 0x1000 != 0 {
        let n = x.n;
        x.k.create(&p, vec![], 0x20, n);
    }
    let access = [0x8000_0000, 0x4000_0000, 0xc000_0000, 0x8000_0000][m as usize & 3];
    Ok(x.k.open(Handle::File { key: p.to_lowercase(), pos: 0, access, append: false, share: 3 }))
}

/// 가짜 PC에서 돌고 있는 것으로 보이는 프로그램: (번호, 부모, 이름, 스레드 수, 우선순위, 메모리 KB)
pub fn processes(x: &Ctx) -> Vec<(u32, u32, String, u32, u32, u32)> {
    let own = x.k.exe.rsplit('\\').next().unwrap_or("").to_string();
    let v = [(0, 0, "System Idle Process", 1, 0, 28), (4, 0, "System", 8, 8, 236), (380, 4, "smss.exe", 1, 11, 400), (604, 380, "csrss.exe", 4, 13, 3000), (628, 380, "winlogon.exe", 6, 13, 2400), (672, 628, "services.exe", 5, 9, 3300), (848, 672, "svchost.exe", 7, 8, 4800), (1100, 1080, "explorer.exe", 9, 8, 14600)];
    let mut v: Vec<_> = v.into_iter().map(|(a, b, n, t, p, m)| (a, b, n.to_string(), t, p, m)).collect();
    v.push((1204, 1100, own, x.k.threads.iter().filter(|t| t.exit == 259).count().max(1) as u32, 8, x.m.used_bytes() as u32 >> 10));
    v
}
fn process32<const W: bool, const FIRST: bool>(x: &mut Ctx) -> R {
    let a = x.a(1)?;
    let last = x.m.read(a + 8, 4)?;
    let v = processes(x);
    let at = if FIRST { 0 } else { v.iter().position(|p| p.0 == last).map_or(v.len(), |i| i + 1) };
    let Some(p) = v.get(at) else { return Ok(x.err(18)) };
    for (i, d) in [0, p.0, 0, 0, p.3, p.1, p.4, 0].into_iter().enumerate() {
        x.put32(a + 4 + 4 * i as u32, d)?;
    }
    x.out_s::<W>(a + 36, 260, &p.2)?;
    Ok(TRUE)
}
/// 작업 관리자 같은 프로그램이 PC의 상태를 물어보는 창구
pub fn system_information(x: &mut Ctx) -> R {
    let (class, to, cap, got) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let time = x.ms() * 10_000;
    let mut b: Vec<u8> = vec![];
    let words = |b: &mut Vec<u8>, v: &[u32]| v.iter().for_each(|v| b.extend(v.to_le_bytes()));
    match class {
        0 => words(&mut b, &[0, 156_250, 4096, 0x20000, 1, 0x1ffff, 0x10000, 0x10000, 0x7ffe_ffff, 1, 1]),
        2 => {
            b = vec![0; 312];
            for (at, v) in [(44, 0x18000u32), (48, 0x9000), (52, 0x4c000), (56, 0xa000), (112, 0x900), (116, 0x500)] {
                b[at..at + 4].copy_from_slice(&v.to_le_bytes());
            }
        }
        3 => {
            let now = super::kernel::now(x, 0);
            b.extend((now - time).to_le_bytes());
            b.extend(now.to_le_bytes());
            b.resize(48, 0);
        }
        5 => {
            let v = processes(x);
            let sizes: Vec<u32> = v.iter().map(|p| (184 + 64 * p.3 + 2 * p.2.len() as u32 + 2 + 7) & !7).collect();
            if sizes.iter().sum::<u32>() > cap {
                if got != 0 {
                    x.put32(got, sizes.iter().sum())?;
                }
                return Ok(0xc000_0004);
            }
            for (i, p) in v.iter().enumerate() {
                let start = b.len();
                let name: Vec<u8> = p.2.encode_utf16().flat_map(|c| c.to_le_bytes()).collect();
                let name_at = to + start as u32 + 184 + 64 * p.3;
                words(&mut b, &[if i + 1 < v.len() { sizes[i] } else { 0 }, p.3, 0, 0, 0, 0, 0, 0, 0, 0]);
                b.extend((if p.0 == 1204 { time } else { 0 }).to_le_bytes());
                b.extend((if p.0 == 0 { time / 2 } else { 0 }).to_le_bytes());
                words(&mut b, &[name.len() as u32 * 0x10001 + 0x20000, if p.0 == 0 { 0 } else { name_at }, p.4, p.0, p.1, 40, 0, 0]);
                let m = p.5 << 10;
                words(&mut b, &[2 * m, 2 * m, m >> 12, m, m, 0, 0, 0, 0, m, m, m]);
                b.resize(start + 184 + 64 * p.3 as usize, 0);
                b.extend(name);
                b.resize(start + sizes[i] as usize, 0);
            }
        }
        8 => {
            for t in [time / 2, time / 2 + time / 8, time - time / 2 - time / 8, 0, 0, time / 100_000] {
                b.extend(t.to_le_bytes());
            }
        }
        0x15 => b = vec![0; 36],
        _ => return Ok(0xc000_0003),
    }
    if got != 0 {
        x.put32(got, b.len() as u32)?;
    }
    if (cap as usize) < b.len() {
        return Ok(0xc000_0004);
    }
    x.put(to, &b, Origin::Other)?;
    Ok(0)
}
