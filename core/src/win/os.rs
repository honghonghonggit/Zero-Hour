//! kernel32 가운데 파일 정보, 통로(pipe), 파일 지도, 디스크, 콘솔, 프로세스.
use super::kernel::*;
use super::*;
use crate::apis;
use crate::mem::{self, loc, SHARED};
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
    CreatePipe 4 |x| { x.k.next_obj += 1; let id = x.k.next_obj; Rc::make_mut(&mut x.k.pipes).insert(id, Pipe::default()); let (r, w) = (x.k.open(Handle::Pipe(id, false)), x.k.open(Handle::Pipe(id, true))); let s = x.a(2)?; x.pass(r, s)?; x.pass(w, s)?; x.put_ptr(x.a(0)?, r)?; x.put_ptr(x.a(1)?, w)?; Ok(TRUE) };
    PeekNamedPipe 6 peek_pipe;
    DuplicateHandle 7 process::duplicate;
    GetHandleInformation 2 |x| { let Some(h) = x.k.handles.get(&x.a(0)?).copied() else { return Ok(x.err(6)) }; x.put32(x.a(1)?, h.pass as u32)?; Ok(TRUE) };
    SetHandleInformation 3 |x| { let (h, mask, v) = (x.a(0)?, x.a(1)?, x.a(2)?); let Some(h) = Rc::make_mut(&mut x.k.handles).get_mut(&h) else { return Ok(x.err(6)) }; if mask & 1 != 0 { h.pass = v & 1 != 0; } Ok(TRUE) };
    SetStdHandle 2 |x| { let (w, h) = (x.a(0)? as i32, x.a(1)?); let i = (-10 - w) as usize; if i > 2 { return Ok(x.err(6)); } x.k.std[i] = h; Ok(TRUE) };
    CreateFileMappingA 6 map_new::<false>;
    CreateFileMappingW 6 map_new::<true>;
    OpenFileMappingA 3 map_open::<false>;
    OpenFileMappingW 3 map_open::<true>;
    MapViewOfFile 5 |x| { let (h, access, off, n) = (x.a(0)?, x.a(1)?, x.a(3)?, x.a(4)?); map_view(x, INVALID, h, access, off, n, 0) };
    MapViewOfFileEx 6 |x| { let (h, access, off, n, at) = (x.a(0)?, x.a(1)?, x.a(3)?, x.a(4)?, x.a(5)?); map_view(x, INVALID, h, access, off, n, at) };
    // 지도, 프로그램, 쓰임, 자리, 길이, 바라는 주소 (NtMapViewOfSection)
    ZhMapInto 6 |x| { let (h, p, access, off, n, at) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?); map_view(x, p, h, access, off, n, at) };
    ZhUnmapFrom 2 |x| { let (p, a) = (x.a(0)?, x.a(1)?); process::inside(x, p, |x| unmap_view(x, a)) };
    // 지도의 크기
    ZhMapSize 1 |x| Ok(match x.k.hnd(x.a(0)?) { Some(Handle::Map { size, .. }) => *size, _ => x.err(6) });
    ZhHandle 4 handle_info;
    FlushViewOfFile 2 |x| { let a = x.a(0)?; flush_view(x, a)?; Ok(TRUE) };
    UnmapViewOfFile 1 |x| { let a = x.a(0)?; unmap_view(x, a) };
    // 환경과 프로세스
    SetEnvironmentVariableA 2 set_env::<false>;
    SetEnvironmentVariableW 2 set_env::<true>;
    GetProcessVersion 1 |_| Ok(0x0004_0000);
    GetPriorityClass 1 |_| Ok(0x20);
    SetPriorityClass 2 |_| Ok(TRUE);
    GetProcessPriorityBoost 2 |x| { x.put32(x.a(1)?, 0)?; Ok(TRUE) };
    SetProcessPriorityBoost 2 |_| Ok(TRUE);
    SetThreadPriorityBoost 2 |_| Ok(TRUE);
    GetProcessAffinityMask 3 |x| { x.put_ptr(x.a(1)?, 1)?; x.put_ptr(x.a(2)?, 1)?; Ok(TRUE) };
    SetProcessAffinityMask 2 |_| Ok(TRUE);
    SetProcessWorkingSetSize 3 |_| Ok(TRUE);
    GetProcessIoCounters 2 |x| { x.put(x.a(1)?, &[0; 48], Origin::Other)?; Ok(TRUE) };
    GetSystemTimes 3 |x| { let t = (x.ms() * 10_000).to_le_bytes(); for i in 0..3 { let p = x.a(i)?; if p != 0 { x.put(p, &t, Origin::Clock)?; } } Ok(TRUE) };
    GetNumaHighestNodeNumber 1 |x| { x.put32(x.a(0)?, 0)?; Ok(TRUE) };
    GetLogicalProcessorInformation 2 |x| Ok(x.err(120));
    FlushInstructionCache 3 |_| Ok(TRUE);
    SetThreadStackGuarantee 1 |_| Ok(TRUE);
    SetThreadExecutionState 1 |_| Ok(0x8000_0000);
    SetThreadDescription 2 |_| Ok(0);
    CheckRemoteDebuggerPresent 2 |x| { x.put32(x.a(1)?, x.k.wears(super::face::DEBUGGER) as u32)?; Ok(TRUE) };
    GetComputerNameExW 3 |x| { let (p, cap) = (x.a(1)?, x.a(2)?); let have = x.m.read(cap, 4)?; let n = x.out_s::<true>(p, have, COMPUTER)?; x.put32(cap, n)?; if n >= have { return Ok(x.err(234)); } Ok(TRUE) };
    GetModuleHandleExA 3 module_ex::<false>;
    GetModuleHandleExW 3 module_ex::<true>;
    GetProductInfo 5 |x| { x.put32(x.a(4)?, 1)?; Ok(TRUE) };
    // 메모리
    GlobalMemoryStatus 1 |x| { let big = x.k.wears(super::face::MEMORY); let v = [8 + 6 * x.k.cell(), 25, if big { 0xffff_ffff } else { 0x4000_0000 }, if big { 0xffff_ffff } else { 0x3000_0000 }, 0x7fff_f000, 0x6000_0000, 0x7ffe_0000, 0x7000_0000]; x.lay(x.a(0)?, "ddpppppp", &v)?; Ok(0) };
    GlobalMemoryStatusEx 1 |x| { let a = x.a(0)?; let big = x.k.wears(super::face::MEMORY); let v = [if big { 38 } else { 25 }, if big { 0 } else { 0x4000_0000 }, if big { 4 } else { 0 }, if big { 0x8000_0000 } else { 0x3000_0000 }, if big { 2 } else { 0 }, 0x7fff_f000, 0, 0x6000_0000, 0, 0x7ffe_0000, 0, 0x7000_0000, 0, 0, 0]; for (i, v) in v.into_iter().enumerate() { x.put32(a + 4 + 4 * i as u32, v)?; } Ok(TRUE) };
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
    let Some(f) = file_of(x, h) else { return Ok(FALSE) };
    match class {
        // 시각과 속성
        0 => {
            let m = x.m.read(p + 16, 4)? as u64 | (x.m.read(p + 20, 4)? as u64) << 32;
            let attr = x.m.read(p + 32, 4)?;
            if let Some(f) = x.k.file_mut(&f.path) {
                if m != 0 && m != u64::MAX {
                    f.mtime = m;
                }
                if attr != 0 {
                    f.attr = attr & !DIR | f.attr & DIR;
                }
            }
            Ok(TRUE)
        }
        // 이름 바꾸기: 덮어써도 되나, 기준 폴더, 이름 길이, 이름
        3 => {
            let len = p + x.k.pick((8, 16));
            let (over, n) = (x.m.read(p, 1)? != 0, x.m.read(len, 4)?);
            let b: Vec<u16> = x.m.read_bytes(len + 4, n)?.chunks(2).map(|c| c[0] as u16 | (c[1] as u16) << 8).collect();
            let name = String::from_utf16_lossy(&b);
            let to = x.k.full(name.trim_start_matches("\\??\\").trim_start_matches("\\\\?\\"));
            super::kernel::rename_open(x, h, &f.path, &to, over)
        }
        // 닫을 때 지우기. 마음을 바꿔 되돌릴 수도 있다
        4 => {
            let key = f.path.to_lowercase();
            if f.attr & 1 != 0 {
                return Ok(x.err(5));
            }
            let on = x.m.read(p, 1)? != 0;
            let v = Rc::make_mut(&mut x.k.doomed);
            v.retain(|d| *d != key);
            if on {
                v.push(key);
            }
            Ok(TRUE)
        }
        5 => Ok(TRUE), // 미리 잡아 둘 자리. 보이는 길이는 그대로다
        6 => {
            let n = x.m.read(p, 4)?;
            super::kernel::set_length(x, h, n)
        }
        _ => Ok(x.err(87)),
    }
}
fn attr_ex<const W: bool>(x: &mut Ctx) -> R {
    let p = x.path::<W>(x.a(0)?)?;
    let f = match x.k.file(&p) {
        Some(f) => f.clone(),
        None if x.k.is_dir(&p) => File { path: p, data: Rc::default(), attr: DIR, ctime: START, mtime: START, ver: 0, id: 0, own: Rc::default() },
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
    for (i, v) in if x.k.wears(super::face::DISK) { [(1, 8), (2, 512), (3, 0x04b0_0000), (4, 0x0800_0000)] } else { [(1, 8), (2, 512), (3, 0x0100_0000), (4, 0x0200_0000)] } {
        if x.a(i)? != 0 {
            x.put32(x.a(i)?, v)?;
        }
    }
    Ok(TRUE)
}
fn disk_free_ex(x: &mut Ctx) -> R {
    for (i, v) in if x.k.wears(super::face::DISK) { [(1, 300u64 << 30), (2, 512 << 30), (3, 300 << 30)] } else { [(1, 64u64 << 30), (2, 128 << 30), (3, 64 << 30)] } {
        if x.a(i)? != 0 {
            x.put(x.a(i)?, &v.to_le_bytes(), Origin::Other)?;
        }
    }
    Ok(TRUE)
}
fn peek_pipe(x: &mut Ctx) -> R {
    let (h, buf, cap, got, avail, left) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?, x.a(5)?);
    let mut rest = 0;
    let named = super::pipes::peek(x, h)?;
    let b = match x.k.hnd(h) {
        Some(Handle::Named { .. }) => match named.unwrap() {
            Ok((b, whole)) => {
                rest = whole.saturating_sub(cap);
                b
            }
            Err(e) => return Ok(x.err(e)),
        },
        Some(Handle::Std(0)) => x.k.stdin[x.k.stdin_at..].to_vec(),
        Some(Handle::Pipe(id, false)) => x.k.pipes[id].data.clone(),
        _ => return Ok(x.err(6)),
    };
    if b.is_empty() && matches!(x.k.hnd(h), Some(Handle::Std(0))) {
        return Ok(x.err(109));
    }
    let n = b.len().min(cap as usize);
    if buf != 0 {
        x.put(buf, &b[..n], Origin::Other)?;
    }
    for (p, v) in [(got, if buf != 0 { n } else { 0 }), (avail, b.len()), (left, rest as usize)] {
        if p != 0 {
            x.put32(p, v as u32)?;
        }
    }
    Ok(TRUE)
}
/// 손잡이가 가리키는 것의 종류와 이름, 함께 가리키는 손잡이 수 (NtQueryObject)
fn handle_info(x: &mut Ctx) -> R {
    let (h, ty, name, count) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let dev = |p: &str| p.get(1..2).filter(|c| *c == ":").map_or(p.to_string(), |_| format!("\\Device\\HarddiskVolume1{}", &p[2..]));
    let (t, n) = match x.k.hnd(h) {
        None if h == INVALID => ("Process", String::new()),
        None if h == INVALID - 1 => ("Thread", String::new()),
        None => return Ok(x.err(6)),
        Some(Handle::File { key, .. }) => ("File", dev(&x.k.fs.get(key).map_or(key.clone(), |f| f.path.clone()))),
        Some(Handle::Dir(p)) => ("File", dev(p)),
        Some(Handle::Std(_) | Handle::Pipe(..)) => ("File", String::new()),
        Some(Handle::Named { id, .. }) => ("File", x.k.named.get(id).map_or(String::new(), |n| format!("\\Device\\NamedPipe\\{}", n.name))),
        Some(Handle::Sock(_)) => ("File", "\\Device\\Afd".into()),
        Some(Handle::Key(p)) => {
            let (r, rest) = p.split_once('\\').map_or((p.as_str(), String::new()), |(a, b)| (a, format!("\\{b}")));
            let r = match r {
                "HKLM" => "\\REGISTRY\\MACHINE",
                "HKCR" => "\\REGISTRY\\MACHINE\\SOFTWARE\\Classes",
                "HKCU" => "\\REGISTRY\\USER\\S-1-5-21-23112-8230-4645-1000",
                _ => "\\REGISTRY\\USER",
            };
            ("Key", format!("{r}{rest}"))
        }
        Some(Handle::Map { name, .. }) => ("Section", if name.is_empty() { String::new() } else { format!("\\Sessions\\1\\BaseNamedObjects\\{name}") }),
        Some(Handle::Obj(o)) => (match x.k.objs.get(o) {
            Some(super::sched::Obj::Event { .. }) => "Event",
            Some(super::sched::Obj::Mutex { .. }) => "Mutant",
            Some(super::sched::Obj::Sem { .. }) => "Semaphore",
            Some(super::sched::Obj::Thread(_)) => "Thread",
            Some(super::sched::Obj::Proc(_)) => "Process",
            _ => "Timer",
        }, String::new()),
        Some(_) => ("Token", String::new()),
    };
    let shared = x.k.handles.get(&h).and_then(|v| x.k.opens.get(&v.open)).map_or(1, |o| o.0);
    x.put(ty, &Ctx::enc::<true>(&format!("{t}\0")), Origin::Other)?;
    x.put(name, &Ctx::enc::<true>(&format!("{n}\0")), Origin::Other)?;
    x.put32(count, shared)?;
    Ok(TRUE)
}
// ---- 파일을 메모리에 펼치기 ----

fn map_new<const W: bool>(x: &mut Ctx) -> R {
    let (h, prot, lo, name) = (x.a(0)?, x.a(2)? & 0xff, x.a(4)?, x.a(5)?);
    let name = if name == 0 { String::new() } else { x.s::<W>(name)? };
    x.err(0);
    if !name.is_empty() {
        let had = x.k.opened().find(|v| matches!(v, Handle::Map { name: n, .. } if *n == name)).cloned();
        if let Some(v) = had {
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
    let had = x.k.opened().find(|v| matches!(v, Handle::Map { name: n, .. } if *n == name)).cloned();
    match had {
        Some(v) => Ok(x.k.open(v)),
        None => Ok(x.err(2)),
    }
}
/// 지도 하나를 프로그램 p의 메모리에 펼친다. 손잡이 h는 부른 쪽의 것이다.
fn map_view(x: &mut Ctx, p: u32, h: u32, access: u32, off: u32, n: u32, at: u32) -> R {
    let Some(map) = x.k.hnd(h).cloned() else { return Ok(x.err(6)) };
    if let Some(i) = process::of(x, p).filter(|i| *i != x.k.proc) {
        let path = x.k.procs[i].path.clone();
        x.event("끼어들기", &path, "다른 프로그램의 메모리에 함께 쓰는 자리를 펼침".into());
    }
    process::inside(x, p, |x| lay(x, map, access, off, n, at))
}
fn lay(x: &mut Ctx, map: Handle, access: u32, off: u32, n: u32, at: u32) -> R {
    let Handle::Map { key, size, write, id, .. } = map else { return Ok(x.err(6)) };
    // 실행하겠다고 펼치면(FILE_MAP_EXECUTE) 실행도 되게 한다
    let run = if access & 0x20 != 0 { mem::X } else { 0 };
    if key.is_none() {
        if let Some((a, v)) = x.k.views.iter().find(|(_, v)| v.id == id).map(|(a, v)| (*a, v.clone())) {
            if run != 0 {
                x.m.protect(a, v.len, mem::R | mem::W | run);
            }
            Rc::make_mut(&mut x.k.views).insert(a, View { count: v.count + 1, ..v });
            return Ok(a + off);
        }
    }
    let (off, len) = if key.is_none() { (0, size) } else { (off, if n == 0 { size.saturating_sub(off) } else { n }) };
    if len == 0 {
        return Ok(x.err(87));
    }
    let free = |x: &Ctx, a: u32| a & 0xffff == 0 && (0..len.div_ceil(4096)).all(|i| x.m.prot(a + 4096 * i).is_none());
    let a = match at {
        0 => match x.m.find_free(0x0200_0000, len) { Some(a) => a, None => return Ok(x.err(8)) },
        a if free(x, a) => a,
        _ => return Ok(x.err(487)),
    };
    x.m.map(a, len, mem::R | mem::W | run);
    let copy = access & 1 != 0 && access & 2 == 0;
    let w = write && access & 2 != 0;
    let share = key.is_none();
    if let Some(b) = x.k.shared.get(&id).filter(|_| share).cloned() {
        x.put(a, &b, Origin::Copy(loc(SHARED + id, 0)))?; // 다른 프로그램이 이미 적어 둔 내용
    }
    if let Some(f) = key.as_ref().and_then(|k| x.k.fs.get(k)).cloned() {
        let from = (off as usize).min(f.data.len());
        let to = (from + len as usize).min(f.data.len());
        x.put_file(a, &f, from as u32, to as u32)?;
        x.event_io("읽기", &f.path, String::new(), a, (to - from) as u32, off);
    }
    if !w && !copy {
        x.m.protect(a, len, mem::R | run);
    }
    Rc::make_mut(&mut x.k.views).insert(a, View { key: if w { key } else { None }, off, len, id, count: 1, share });
    Ok(if off != 0 && x.k.views[&a].key.is_none() && len == size { a + off } else { a })
}
/// 펼친 메모리에서 바뀐 것을 파일에 되돌려 적는다.
pub fn flush_view(x: &mut Ctx, a: u32) -> Result<(), Stop> {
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
    f.mine(v.off + first as u32, v.off + last as u32 + 1);
    let (path, to) = (f.path.clone(), f.loc(v.off + first as u32));
    x.sent(to, (last - first + 1) as u32, a + first as u32);
    x.event_io("쓰기", &path, String::new(), a + first as u32, (last - first + 1) as u32, v.off + first as u32);
    Ok(())
}
fn unmap_view(x: &mut Ctx, a: u32) -> R {
    let Some(v) = x.k.views.get(&a).cloned() else {
        // 프로그램 본체도 펼쳐 놓은 것이다. 남의 속을 비우고 자기 코드로 채우는 수법이 여기서 시작한다
        let Some((base, size)) = x.k.modules.iter().find(|m| m.base == a).map(|m| (m.base, m.size)) else { return Ok(x.err(487)) };
        x.m.unmap(base, size);
        return Ok(TRUE);
    };
    flush_view(x, a)?;
    let outs = x.k.store(x.m);
    x.outs.extend(outs);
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
        _ => {} // 없는 것을 지우는 것도 성공이다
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
    x.put_ptr(out, base.unwrap_or(0))?;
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

/// 작업 관리자 같은 프로그램이 PC의 상태를 물어보는 창구
pub fn system_information(x: &mut Ctx) -> R {
    let (class, to, cap, got) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?);
    let time = x.ms() * 10_000;
    let mut b: Vec<u8> = vec![];
    let words = |b: &mut Vec<u8>, v: &[u32]| v.iter().for_each(|v| b.extend(v.to_le_bytes()));
    match class {
        0 => b = x.k.laid("dddddddpppb", &[0, 156_250, 4096, 0x20000, 1, 0x1ffff, 0x10000, 0x10000, 0x7ffe_ffff, 1, 1]),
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
            let v = process::list(x);
            // 프로그램 하나의 칸과 스레드 하나의 칸
            let (one, each) = x.k.pick2((184, 64), (256, 80));
            let sizes: Vec<u32> = v.iter().map(|p| (one + each * p.3 + 2 * p.2.len() as u32 + 2 + 7) & !7).collect();
            if sizes.iter().sum::<u32>() > cap {
                if got != 0 {
                    x.put32(got, sizes.iter().sum())?;
                }
                return Ok(0xc000_0004);
            }
            for (i, p) in v.iter().enumerate() {
                let start = b.len();
                let name: Vec<u8> = p.2.encode_utf16().flat_map(|c| c.to_le_bytes()).collect();
                let name_at = to + start as u32 + one + each * p.3;
                words(&mut b, &[if i + 1 < v.len() { sizes[i] } else { 0 }, p.3, 0, 0, 0, 0, 0, 0, 0, 0]);
                b.extend((if p.0 == x.k.pid() { time } else { 0 }).to_le_bytes());
                b.extend((if p.0 == 0 { time / 2 } else { 0 }).to_le_bytes());
                let m = p.5 << 10;
                // 이름, 우선순위, 번호와 부모, 손잡이 수, 메모리를 얼마나 쓰는지
                b.extend(x.k.laid("dpdppddpppdppppppppp", &[name.len() as u32 * 0x10001 + 0x20000, if p.0 == 0 { 0 } else { name_at }, p.4, p.0, p.1, 40, 0, 0, 2 * m, 2 * m, m >> 12, m, m, 0, 0, 0, 0, m, m, m]));
                b.resize(start + (one + each * p.3) as usize, 0);
                b.extend(name);
                b.resize(start + sizes[i] as usize, 0);
            }
        }
        8 => {
            for t in [time / 2, time / 2 + time / 8, time - time / 2 - time / 8, 0, 0, time / 100_000] {
                b.extend(t.to_le_bytes());
            }
        }
        1 => words(&mut b, &[6 << 16, 0x5e03, 0x0003_0001]),
        // 커널에 올라와 있는 것들. 주소와 크기는 지어낸 것이다
        11 => {
            let list = [("ntoskrnl.exe", 0x8280_0000u32, 0x41_2000u32), ("hal.dll", 0x82c1_2000, 0x3_7000), ("kdcom.dll", 0x8bc0_0000, 0x8000), ("ntfs.sys", 0x8be0_0000, 0x12_f000), ("tcpip.sys", 0x8c20_0000, 0x14_9000), ("win32k.sys", 0x9640_0000, 0x24_b000)];
            b = x.k.cell_bytes(list.len() as u32);
            for (i, (n, at, size)) in list.iter().enumerate() {
                let (dir, skip) = if n.ends_with("sys") && *n != "win32k.sys" { ("\\SystemRoot\\system32\\drivers\\", 29) } else { ("\\SystemRoot\\system32\\", 21) };
                let start = b.len();
                b.extend(x.k.laid("pppdddd", &[0, 0, *at, *size, 0x0800_4000, (i as u32) * 0x10001, 1 | skip << 16]));
                let head = b.len() - start;
                b.extend(format!("{dir}{n}").bytes());
                b.resize(start + head + 256, 0);
            }
        }
        // 열려 있는 손잡이 목록. 이 프로그램의 것만 적는다. 커널 속 주소는 비우고(요즘 윈도우도 관리자가 아니면 비운다) 권한은 모두로 적는다
        0x40 => {
            let v: Vec<u32> = x.k.handles.keys().copied().collect();
            b = x.k.laid("pp", &[v.len() as u32, 0]);
            v.iter().for_each(|h| b.extend(x.k.laid("pppdddd", &[0, x.k.pid(), *h, 0x1f_ffff, 0, 0, 0])));
        }
        0x15 => b = vec![0; 36],
        0x23 => { let on = x.k.wears(super::face::DEBUGGER) as u8; b = vec![on, 1 - on] } // 커널 디버거 없음
        0x67 => words(&mut b, &[8, 1]), // 드라이버 서명 확인 켜짐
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
