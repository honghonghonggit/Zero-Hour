//! 실행 파일(PE) 읽기와 메모리에 올리기.
use crate::cpu::API_BASE;
use crate::mem::{self, Mem};
use crate::win::shape::at;
use crate::win::{self, dll_name, Kernel, Module, Tls};
use std::collections::BTreeMap;
use std::rc::Rc;

pub struct Image<'a> {
    b: &'a [u8],
    pub base: u32,
    pub entry: u32,
    pub size: u32,
    pub dll: bool,
    pub long: bool,
    /// .NET 프로그램(IL)인가
    pub clr: bool,
    /// 원하는 주소의 위쪽 32비트. 64비트 파일은 4GB 밖을 바라는 일이 많다.
    high: u32,
    /// 다른 자리에는 올릴 수 없다고 스스로 적어 둔 파일
    fixed: bool,
    head: u32,
    dirs: Vec<(u32, u32)>,
    pub sections: Vec<Section>,
}
#[derive(Clone, Debug)]
pub struct Section {
    pub va: u32,
    pub vsize: u32,
    raw: u32,
    pub rsize: u32,
    flags: u32,
}

fn rd(b: &[u8], o: usize, n: usize) -> Result<u32, String> {
    let s = b.get(o..o + n).ok_or("파일이 중간에 끊겨 있어요")?;
    Ok(s.iter().rev().fold(0, |a, c| a << 8 | *c as u32))
}

impl<'a> Image<'a> {
    /// 구역 하나가 파일에 적혀 있는 내용
    pub fn bytes(&self, s: &Section) -> &'a [u8] {
        let from = (s.raw as usize).min(self.b.len());
        let n = if s.vsize == 0 { s.rsize } else { s.rsize.min(s.vsize) } as usize;
        &self.b[from..(from + n).min(self.b.len())]
    }
    /// 올렸을 때의 자리가 파일의 어디인가
    fn at(&self, va: u32) -> Option<usize> {
        self.sections.iter().find(|s| va.wrapping_sub(s.va) < s.rsize).map(|s| (s.raw + va - s.va) as usize)
    }
    /// 파일에서 그 종류의 첫 자원을 꺼낸다(16은 버전 정보).
    pub fn resource(&self, kind: u32) -> Option<&'a [u8]> {
        let top = self.at(self.dirs[2].0)?;
        let mut at = top;
        for level in 0..3 {
            let n = rd(self.b, at + 12, 2).ok()? + rd(self.b, at + 14, 2).ok()?;
            let e = (0..n as usize).map(|i| at + 16 + 8 * i).find(|e| level > 0 || rd(self.b, *e, 4) == Ok(kind))?;
            at = top + (rd(self.b, e + 4, 4).ok()? & 0x7fff_ffff) as usize;
        }
        let (a, n) = (self.at(rd(self.b, at, 4).ok()?)?, rd(self.b, at + 4, 4).ok()? as usize);
        self.b.get(a..a + n)
    }
    pub fn parse(b: &'a [u8]) -> Result<Self, String> {
        if b.get(..2) != Some(b"MZ") {
            return Err("윈도우 실행 파일(.exe)이 아니에요".into());
        }
        let pe = rd(b, 60, 4)? as usize;
        if b.get(pe..pe + 4) != Some(b"PE\0\0") {
            return Err("도스 시절 프로그램이라 돌릴 수 없어요".into());
        }
        let long = match rd(b, pe + 4, 2)? {
            0x14c => false,
            0x8664 => true,
            m => return Err(format!("이 CPU용 프로그램은 돌릴 수 없어요({m:#x})")),
        };
        let (ns, osz) = (rd(b, pe + 6, 2)? as usize, rd(b, pe + 20, 2)? as usize);
        let op = pe + 24;
        // 64비트 머리글은 주소와 크기 몇 칸이 8바이트라 뒤쪽이 16바이트 밀린다
        let tail = op + if long { 108 } else { 92 };
        let nd = rd(b, tail, 4)?.min(16) as usize;
        let mut dirs = vec![(0, 0); 16];
        for (i, d) in dirs.iter_mut().enumerate().take(nd) {
            *d = (rd(b, tail + 4 + 8 * i, 4)?, rd(b, tail + 8 + 8 * i, 4)?);
        }
        let mut sections = vec![];
        for i in 0..ns {
            let s = op + osz + 40 * i;
            sections.push(Section {
                vsize: rd(b, s + 8, 4)?,
                va: rd(b, s + 12, 4)?,
                rsize: rd(b, s + 16, 4)?,
                raw: rd(b, s + 20, 4)?,
                flags: rd(b, s + 36, 4)?,
            });
        }
        let size = rd(b, op + 56, 4)?;
        if size == 0 || size > 0x1000_0000 {
            return Err("실행 파일의 크기 정보가 이상해요".into());
        }
        Ok(Image {
            b,
            base: rd(b, op + if long { 24 } else { 28 }, 4)?,
            high: if long { rd(b, op + 28, 4)? } else { 0 },
            long,
            clr: dirs[14].0 != 0,
            entry: rd(b, op + 16, 4)?,
            size,
            dll: rd(b, pe + 22, 2)? & 0x2000 != 0,
            fixed: rd(b, pe + 22, 2)? & 1 != 0,
            head: rd(b, op + 60, 4)?,
            dirs,
            sections,
        })
    }

    /// 정해진 자리에서만 도는가
    fn stuck(&self) -> bool {
        self.fixed || self.dirs[5].1 == 0 && !self.dll
    }
    /// 옮길 자리를 적은 표가 없는 64비트 exe를 옮긴다. 프리 파스칼(라자루스)이 만든 exe가 그런데, 바라는 자리가 딱 4GB라
    /// 아래 32비트만 보면 0번지가 된다. 64비트 코드는 자기 자리에서 얼마나 떨어졌는지로 자료를 가리키므로, 온전한 주소가
    /// 적힌 곳은 자료와 `mov 레지스터, 8바이트` 명령뿐이다. 위쪽 절반이 1이고 아래쪽이 exe 안인 값은 주소로 본다.
    fn guess(&self, m: &mut Mem, base: u32, want: u64) {
        // 자리(i)가 8로 나누어떨어지지 않는 주소는 형 설명표와 번호표에 있다. 거기서 가리키는 것은 함수의 첫머리(16의 배수)나
        // 8의 배수에 놓인 다른 설명표고, 4의 배수에 놓인 표만 아무 글자나 빈 자리를 가리킨다. 실제 프로그램에서 세어 정했다.
        let odd = |v: u64, i: usize| {
            self.sections.iter().find(|s| v.wrapping_sub(want + s.va as u64) < s.vsize.max(s.rsize) as u64).is_some_and(|s| match s.flags & 0x2000_0000 {
                0 if s.rsize == 0 => v % 8 == 0 && i % 4 == 0,
                0 => v % 8 == 0 || i % 4 == 0,
                _ => v % 16 == 0,
            })
        };
        // 창의 설계도(TabOrder에 1 같은 글)도 자료 사이에 들어 있다. "der"와 2, 1을 붙여 읽으면 빈 구역을 가리키는 주소처럼 보인다.
        let word = |v: u64| v.to_le_bytes()[..3].iter().all(|c| c.is_ascii_alphabetic());
        let text = |v: u64| word(v) && self.sections.iter().any(|s| s.rsize == 0 && v.wrapping_sub(want + s.va as u64) < s.vsize as u64);
        let inside = |v: u64| !text(v) && self.sections.iter().any(|s| v.wrapping_sub(want + s.va as u64) < s.vsize.max(s.rsize) as u64);
        // 자원, 함수 표, 함수마다 딸린 되돌리기 정보에는 온전한 주소가 없고 주소처럼 보이는 숫자만 있다.
        // 되돌리기 정보는 자료 사이에 끼어 있기도 해서 하나씩 찾아 비켜 간다: 머리 4바이트, 2바이트짜리 줄들, 있으면 처리 함수와 구역 표.
        let undo: std::collections::HashSet<u32> = (0..self.dirs[3].1 / 12)
            .filter_map(|i| {
                let u = rd(self.b, self.at(self.dirs[3].0 + 12 * i + 8)?, 4).ok()?;
                let head = rd(self.b, self.at(u)?, 4).ok()?;
                let code = 4 + (head >> 16 & 0xff).div_ceil(2) * 4;
                let rows = if head >> 3 & 3 == 0 { 0 } else { rd(self.b, self.at(u + code + 4)?, 4).ok()? };
                Some(u..u + code + if rows == 0 { 0 } else { 8 + 16 * rows.min(1000) })
            })
            .flatten()
            .collect();
        for s in self.sections.iter().filter(|s| s.va != self.dirs[2].0 && s.va != self.dirs[3].0) {
            let b = self.bytes(s);
            let fix = |m: &mut Mem, i: usize| {
                let v = u64::from_le_bytes(b[i..i + 8].try_into().unwrap());
                // 파스칼 글자 상수의 머리(코드 쪽 0, 칸 크기 1, 참조 수 -1)도 앞의 두 글자와 붙여 읽으면 주소처럼 보인다
                // 클래스 표의 머리는 물건의 크기와 그 음수가 잇달아 놓인다. 크기 앞의 글자와 붙여 읽어 크기를 망가뜨리지 않는다.
                let at = |j: usize| b.get(j..j + 8).map_or(0, |v| u64::from_le_bytes(v.try_into().unwrap()));
                // 앞의 빈 바이트까지 붙여 읽어도 같은 모양이 되므로 가장 뒤의 것을 참된 자리로 친다.
                let sizes = || (1..12).rev().find(|k| (1..1 << 24).contains(&at(i + k)) && at(i + k + 8) == at(i + k).wrapping_neg()).is_some_and(|k| k < 8);
                let hit = inside(v) && (s.flags & 0x2000_0000 != 0 || i % 8 == 0 || odd(v, i)) && b.get(i + 10..i + 18) != Some(&[0xff; 8]) && !sizes();
                if hit {
                    m.poke(base + s.va + i as u32, &(v - want + base as u64).to_le_bytes());
                }
                hit
            };
            let mut i = 0;
            while i + 8 <= b.len() {
                // 코드 속에서는 `mov [자리], 1` 같은 명령의 숫자가 주소처럼 보일 수 있다. 8바이트를 담는 명령과 주소가 잇따르는 표만 고친다.
                let table = |j: usize| j % 8 == 0 && b.get(j..j + 8).is_some_and(|v| inside(u64::from_le_bytes(v.try_into().unwrap())));
                let ok = s.flags & 0x2000_0000 == 0
                    || i >= 2 && matches!(b[i - 2], 0x48 | 0x49) && b[i - 1] & 0xf8 == 0xb8
                    || table(i) && (table(i + 8) || i >= 8 && table(i - 8));
                i += if ok && !undo.contains(&(s.va + i as u32)) && fix(m, i) { 8 } else { 1 };
            }
        }
        m.poke(base + rd(self.b, 0x3c, 4).unwrap_or(0) + 0x30, &(base as u64).to_le_bytes());
    }
    /// 메모리에 올리고 모듈 정보를 돌려준다. 가져오기 연결과 쪽 보호는 `link`가 한다.
    pub fn load(&self, m: &mut Mem, path: &str) -> Result<Module, String> {
        let mut base = self.base;
        let busy = |m: &Mem, a: u32| (0..self.size.div_ceil(4096)).any(|i| m.prot(a.wrapping_add(i * 4096)).is_some());
        if base < 0x10000 || base.checked_add(self.size).is_none_or(|e| e > API_BASE) || busy(m, base) {
            if self.stuck() && self.high == 0 {
                return Err("정해진 주소에 올릴 수 없는 프로그램이에요".into());
            }
            base = m.find_free(0x1000_0000, self.size).ok_or("메모리가 모자라요")?;
        }
        m.map(base, self.size, mem::R | mem::W);
        let head = (self.head as usize).min(self.b.len());
        m.poke(base, &self.b[..head]);
        for s in &self.sections {
            let b = self.bytes(s);
            if s.va as u64 + b.len() as u64 > self.size as u64 {
                return Err("실행 파일의 구역 정보가 이상해요".into());
            }
            m.poke(base + s.va, b);
        }
        let g = |m: &Mem, a: u32| m.read(base.wrapping_add(a), 4).map_err(|_| "실행 파일 안의 주소가 이상해요".to_string());
        // 4GB 밖을 바라던 파일도 아래로 옮긴다. 옮길 수 없는 exe만 위쪽 주소를 그대로 쓴다(Kernel::far).
        let want = (self.high as u64) << 32 | self.base as u64;
        let stay = self.stuck() && base == self.base;
        let delta = if stay { 0 } else { (base as u64).wrapping_sub(want) };
        if delta != 0 && self.stuck() {
            self.guess(m, base, want);
        } else if delta != 0 {
            let (mut p, end) = (self.dirs[5].0, self.dirs[5].0 + self.dirs[5].1);
            while p + 8 <= end {
                let (page, n) = (g(m, p)?, g(m, p + 4)?);
                if n < 8 {
                    break;
                }
                for i in (8..n).step_by(2) {
                    let e = m.read(base + p + i, 2).map_err(|_| "재배치 정보가 이상해요")?;
                    // 3은 4바이트 주소, 10은 8바이트 주소
                    if let n @ 1.. = match e >> 12 { 3 => 4, 10 => 8, _ => 0 } {
                        let a = base + page + (e & 0xfff);
                        let v = m.load(a, n).map_err(|_| "재배치 정보가 이상해요")?;
                        m.poke(a, &v.wrapping_add(delta).to_le_bytes()[..n as usize]);
                    }
                }
                p += n;
            }
        }
        // 압축된 exe는 함수 목록까지 눌러 담아 두어 풀리기 전에는 읽히지 않는다. 그때는 비워 두었다가 물어볼 때 다시 읽는다(export).
        let (exports, ords, fwd) = exports(m, base, self.dirs[0]).unwrap_or_default();
        let mut tls = None;
        let mut calls = vec![];
        if self.dirs[9].1 != 0 {
            let d = base + self.dirs[9].0;
            let w = if self.long { 8 } else { 4 };
            let g = |i: u32| m.load(d + w * i, w).unwrap_or(0) as u32;
            let (from, to, index, list) = (g(0), g(1), g(2), g(3));
            let zero = m.read(d + 4 * w, 4).unwrap_or(0);
            let init = m.read_bytes(from, to.saturating_sub(from).min(1 << 20)).unwrap_or_default();
            tls = Some(Tls { slot: 0, index, init: Rc::new(init), zero: zero.min(1 << 20) });
            if list != 0 {
                let mut p = list;
                while let Ok(f @ 1..) = m.load(p, w) {
                    calls.push(f as u32);
                    p += w;
                }
            }
        }
        Ok(Module {
            name: dll_name(win::base(path)),
            path: path.into(),
            base,
            // .NET 파일의 시작점은 mscoree를 부르는 한 줄뿐이다. 시작은 process::settle이 정한다
            entry: if self.entry == 0 || self.clr { 0 } else { base + self.entry },
            size: self.size,
            exports: Rc::new(exports),
            ords: Rc::new(ords),
            fwd: Rc::new(fwd),
            tls,
            calls,
            stub: None,
            raw: false,
        })
    }

    /// 가져다 쓰는 함수의 주소를 채우고, 구역마다 읽기·쓰기·실행 권한을 건다.
    fn link(&self, m: &mut Mem, k: &mut Kernel, base: u32, inits: &mut Vec<(u32, u32)>) -> Result<(), String> {
        let bad = |_| "가져오기 표가 이상해요".to_string();
        let (mut most, mut loads, mut finds) = (0, false, false);
        let w = k.cell();
        if self.dirs[1].1 != 0 {
            let mut d = base + self.dirs[1].0;
            loop {
                let (names, dll, iat) = (m.read(d, 4).map_err(bad)?, m.read(d + 12, 4).map_err(bad)?, m.read(d + 16, 4).map_err(bad)?);
                if dll == 0 {
                    break;
                }
                let dll = dll_name(&text(m, base + dll));
                ensure(m, k, &dll, inits)?;
                let names = if names == 0 { iat } else { names };
                for i in (0..).step_by(w as usize) {
                    let e = m.load(base + names + i, w).map_err(bad)?;
                    if e == 0 {
                        break;
                    }
                    let name = if e >> (8 * w - 1) == 1 { format!("#{}", e & 0xffff) } else { text(m, base + e as u32 + 2) };
                    if dll != "kernel32.dll" {
                        most = most.max(i / w + 1);
                    }
                    loads |= name == "LoadLibraryA";
                    finds |= name == "GetProcAddress";
                    let a = resolve(m, k, &dll, &name, inits)?;
                    m.poke(base + iat + i, &k.cell_bytes(a));
                }
                d += 20;
            }
        }
        let packed = loads && finds && most <= 1;
        if base == k.modules[0].base {
            k.packed = packed;
        }
        if packed {
            // 자기를 푸는 코드는 시작 함수가 있는 구역에 산다. 풀려나온 원래 코드는 다른 구역으로 간다.
            let stub = self.sections.iter().find(|s| self.entry.wrapping_sub(s.va) < s.vsize.max(s.rsize)).map(|s| (base + s.va, base + s.va + s.vsize.max(s.rsize)));
            if let Some(d) = Rc::make_mut(&mut k.modules).iter_mut().find(|d| d.base == base) {
                d.stub = stub;
            }
        }
        // 진짜 윈도우는 DLL을 올리면서 "스택이 넘쳤나" 확인하는 값을 새로 뽑아 넣는다. 처음 값 그대로 두면 프로그램이 넘친 줄 알고 멈춘다.
        let spot = k.pick((0x3c, 0x58));
        if self.dirs[10].1 > spot {
            if let Ok(at) = m.read(base.wrapping_add(self.dirs[10].0 + spot), 4) {
                if m.load(at, w) == Ok(if self.long { 0x2b99_2ddf_a232 } else { 0xbb40_e64e }) {
                    // 위쪽 두 바이트는 진짜 윈도우도 0으로 둔다
                    let v = if self.long { [k.random(6), vec![0; 2]].concat() } else { [&k.random(4)[..2], &[0; 2]].concat() };
                    m.poke(at, &v);
                }
            }
        }
        m.protect(base, 4096.max(self.head), mem::R);
        for s in &self.sections {
            let p = mem::R | if s.flags >> 31 == 1 { mem::W } else { 0 } | if s.flags >> 29 & 1 == 1 { mem::X } else { 0 };
            m.protect(base + s.va, s.vsize.max(s.rsize).max(1).min(self.size - s.va), p);
        }
        Ok(())
    }
}

type Exports = (BTreeMap<String, u32>, BTreeMap<u32, u32>, BTreeMap<u32, String>);
/// 모듈이 내놓는 함수의 목록: 이름 → 번호, 번호 → 주소, 번호 → 넘겨받을 곳
fn exports(m: &Mem, base: u32, (d, dn): (u32, u32)) -> Option<Exports> {
    let (mut exports, mut ords, mut fwd) = Exports::default();
    if dn != 0 {
        let g = |a: u32| m.read(base.wrapping_add(a), 4).ok();
        let (first, nf, n) = (g(d + 16)?, g(d + 20)?, g(d + 24)?);
        let (fns, names, idx) = (g(d + 28)?, g(d + 32)?, g(d + 36)?);
        for i in 0..nf.min(65536) {
            let v = g(fns.wrapping_add(4 * i))?;
            if v.wrapping_sub(d) < dn {
                // 다른 DLL로 넘기는 함수: "NTDLL.RtlAllocateHeap"
                fwd.insert(first.wrapping_add(i), text(m, base + v));
            } else if v != 0 {
                ords.insert(first.wrapping_add(i), base.wrapping_add(v));
            }
        }
        for i in 0..n.min(65536) {
            let name = text(m, base.wrapping_add(g(names.wrapping_add(4 * i))?));
            let o = m.read(base.wrapping_add(idx).wrapping_add(2 * i), 2).ok()?;
            exports.insert(name, first.wrapping_add(o));
        }
    }
    Some((exports, ords, fwd))
}

/// 우리가 C로 쓴 DLL들. guest/build.sh가 만든다.
type Files = [(&'static str, &'static [u8])];
const BUILTIN: &Files = &[
    ("ntdll.dll", include_bytes!("../assets/ntdll.dll")),
    ("kernel32.dll", include_bytes!("../assets/kernel32.dll")),
    ("msvcrt.dll", include_bytes!("../assets/msvcrt.dll")),
    ("gdi32.dll", include_bytes!("../assets/gdi32.dll")),
    ("user32.dll", include_bytes!("../assets/user32.dll")),
    ("comctl32.dll", include_bytes!("../assets/comctl32.dll")),
    ("comdlg32.dll", include_bytes!("../assets/comdlg32.dll")),
    ("shell32.dll", include_bytes!("../assets/shell32.dll")),
    ("rpcrt4.dll", include_bytes!("../assets/rpcrt4.dll")),
    ("setupapi.dll", include_bytes!("../assets/setupapi.dll")),
    ("shlwapi.dll", include_bytes!("../assets/shlwapi.dll")),
    ("riched20.dll", include_bytes!("../assets/riched20.dll")),
    ("oleaut32.dll", include_bytes!("../assets/oleaut32.dll")),
    ("ws2_32.dll", include_bytes!("../assets/ws2_32.dll")),
    ("wininet.dll", include_bytes!("../assets/wininet.dll")),
    ("winhttp.dll", include_bytes!("../assets/winhttp.dll")),
    ("urlmon.dll", include_bytes!("../assets/urlmon.dll")),
    ("dsound.dll", include_bytes!("../assets/dsound.dll")),
    ("dwrite.dll", include_bytes!("../assets/dwrite.dll")),
    ("windowscodecs.dll", include_bytes!("../assets/windowscodecs.dll")),
    ("winmm.dll", include_bytes!("../assets/winmm.dll")),
    ("ole32.dll", include_bytes!("../assets/ole32.dll")),
    ("gdiplus.dll", include_bytes!("../assets/gdiplus.dll")),
    ("uxtheme.dll", include_bytes!("../assets/uxtheme.dll")),
    ("bcrypt.dll", include_bytes!("../assets/bcrypt.dll")),
    ("advapi32.dll", include_bytes!("../assets/advapi32.dll")),
    ("crypt32.dll", include_bytes!("../assets/crypt32.dll")),
    ("opengl32.dll", include_bytes!("../assets/opengl32.dll")),
    ("glu32.dll", include_bytes!("../assets/glu32.dll")),
    ("usp10.dll", include_bytes!("../assets/usp10.dll")),
    ("msimg32.dll", include_bytes!("../assets/msimg32.dll")),
];
include!("pe64.rs");
/// 가짜 윈도우에 처음부터 들어 있는 프로그램들. 첫째 파일 하나가 제 이름을 보고 노릇을 바꾼다(guest/tools/tools.c).
pub const TOOLS: &[(&[u8], &str)] = &[
    (
        include_bytes!("../assets/tools.exe"),
        "cmd ping timeout attrib reg taskkill tasklist find findstr sort more where hostname whoami rundll32 regsvr32 vssadmin wbadmin bcdedit wmic net net1 sc schtasks icacls cacls takeown netsh wevtutil cipher shutdown chcp mode",
    ),
    (include_bytes!("../assets/notepad.exe"), "notepad"),
    (CSCRIPT, "cscript"),
];
/// 자바스크립트 실행기(guest/script)
pub const CSCRIPT: &[u8] = include_bytes!("../assets/cscript.exe");
/// 엑셀 자리의 매크로 실행기(guest/macro)와 그 자리, 그리고 그것으로 여는 파일들
pub const EXCEL: &[u8] = include_bytes!("../assets/excel.exe");
pub const EXCEL_AT: &str = "C:\\Program Files\\Microsoft Office\\root\\Office16\\EXCEL.EXE";
/// 이름을 모르는 견본에 붙일 꼬리말. 앞머리만 보고 정한다
pub fn tail_of(b: &[u8]) -> &'static str {
    if b.starts_with(b"MZ") { "exe" } else if b.starts_with(b"PK") { "xlsm" } else if b.starts_with(&[0xd0, 0xcf, 0x11, 0xe0]) { "xls" } else { "js" }
}
pub fn is_book(name: &str) -> bool {
    let n = name.to_lowercase();
    [".xls", ".xlsm", ".xlsx", ".xlsb", ".xlt", ".xltm", ".xla", ".xlam"].iter().any(|e| n.ends_with(e))
}
/// wscript는 cscript와 같은 파일인데 콘솔 프로그램이 아니라 창 프로그램이라고만 적혀 있다. 제 이름을 보고 말을 창으로 한다.
pub fn wscript() -> Vec<u8> {
    let mut b = CSCRIPT.to_vec();
    let pe = u32::from_le_bytes(b[60..64].try_into().unwrap()) as usize;
    b[pe + 92] = 2;
    b
}

/// 여러 이름으로 불리는 C 라이브러리는 하나가 대신한다.
pub fn builtin(name: &str, long: bool) -> Option<&'static (&'static str, &'static [u8])> {
    let crt = matches!(name, "ucrtbase.dll" | "vcruntime140.dll" | "crtdll.dll" | "msvcrt40.dll" | "msvcrt20.dll") || name.starts_with("msvcr") && !name.trim_end_matches(".dll").ends_with('d');
    let want = match name {
        _ if crt => "msvcrt.dll",
        "riched32.dll" | "msftedit.dll" => "riched20.dll",
        "shfolder.dll" => "shell32.dll",
        "wsock32.dll" => "ws2_32.dll",
        "cryptsp.dll" | "cryptbase.dll" => "advapi32.dll",
        _ => name,
    };
    if long { BUILTIN64 } else { BUILTIN }.iter().find(|b| b.0 == want)
}

/// DLL을 메모리에 올린다. 이미 있으면 그 자리를 돌려준다. 새로 올린 DLL의 시작 함수는 inits에 순서대로 쌓인다.
pub fn ensure(m: &mut Mem, k: &mut Kernel, name: &str, inits: &mut Vec<(u32, u32)>) -> Result<Option<u32>, String> {
    let key = dll_name(name);
    if let Some(d) = k.modules.iter().find(|d| d.name == key) {
        return Ok(Some(d.base));
    }
    let own = builtin(&key, k.long);
    // 윈도우가 늘 제 것을 쓰는 DLL이 아니면, 프로그램이 함께 가져온 파일이 먼저다.
    if !matches!(own, Some((n, _)) if *n == key) && !win::made(&key) {
        let mut places = vec![k.full(name), format!("{}\\{key}", win::parent(&k.exe)), k.full(&key), format!("C:\\Windows\\System32\\{key}")];
        places.extend(k.dll_dirs.iter().map(|d| format!("{}\\{key}", d.1)));
        let path = k.env.iter().find(|(n, _)| n.eq_ignore_ascii_case("PATH")).map_or("", |v| &v.1[..]);
        places.extend(path.split(';').filter(|d| !d.is_empty()).map(|d| format!("{}\\{key}", d.trim_end_matches('\\'))));
        for p in places {
            if let Some(b) = k.file(&p).filter(|f| f.attr & win::DIR == 0 && !Image::parse(&f.data).is_ok_and(|i| i.long != k.long)).map(|f| f.data.clone()) {
                return add(m, k, &b, &p, inits).map(Some);
            }
        }
    }
    if let Some((n, b)) = own {
        if *n != key {
            let base = ensure(m, k, n, inits)?.unwrap();
            let same = k.modules.iter().find(|d| d.base == base).unwrap().clone();
            Rc::make_mut(&mut k.modules).push(Module { name: key, tls: None, calls: vec![], ..same });
            return Ok(Some(base));
        }
        let base = add(m, k, b, &format!("C:\\Windows\\System32\\{key}"), inits)?;
        publish(m, k, base, n);
        return Ok(Some(base));
    }
    if let Some(base) = win::fake(&key).filter(|b| m.prot(*b).is_none()) {
        husk(m, base, k.long);
        publish(m, k, base, &key);
    }
    Ok(win::fake(&key))
}

/// 본체가 직접 처리하는 DLL에는 파일이 없다. 머리글만 있는 빈 껍데기를 만들어 둔다.
fn husk(m: &mut Mem, base: u32, long: bool) {
    let mut b = vec![0u8; 0x1000];
    let mut w = |o: usize, v: &[u8]| b[o..o + v.len()].copy_from_slice(v);
    let four = |v: u32| v.to_le_bytes();
    w(0, b"MZ");
    w(0x3c, &four(0x80));
    w(0x80, if long { b"PE\0\0\x64\x86" } else { b"PE\0\0\x4c\x01" });
    w(0x94, if long { &[0xf0, 0, 0x22, 0x20] } else { &[0xe0, 0, 0x02, 0x21] }); // 뒤에 오는 머리글의 크기, DLL이라는 표시
    w(0x98, &[0x0b, if long { 2 } else { 1 }]);
    w(if long { 0xb0 } else { 0xb4 }, &four(base));
    w(0xb8, &four(0x1000));
    w(0xbc, &four(0x200));
    w(0xc0, &[5, 0, 1, 0]);
    w(0xc8, &[5, 0, 1, 0]);
    w(0xd0, &four(0x1000));
    w(0xd4, &four(0x1000));
    w(0xdc, &[3, 0]);
    w(if long { 0x104 } else { 0xf4 }, &four(16));
    m.map(base, 0x1000, mem::R);
    m.poke(base, &b);
}
/// 함수 목록을 직접 읽어 주소를 찾는 프로그램이 있다(GetProcAddress를 엿보지 못하게 하려는 것이다).
/// 본체의 표에 있는 함수까지 모두 담은 목록을 새로 만들고, 머리글이 그것을 가리키게 한다.
const LISTS: u32 = 0x7b80_0000;
fn publish(m: &mut Mem, k: &Kernel, base: u32, name: &str) {
    let mut all: BTreeMap<String, Result<u32, String>> = win::names(name).map(|(n, i)| (n.to_string(), Ok(API_BASE + 16 * i))).collect();
    if let Some(d) = k.modules.iter().find(|d| d.base == base) {
        for (n, o) in d.exports.iter() {
            if let Some(v) = d.ords.get(o).map(|a| Ok(*a)).or_else(|| d.fwd.get(o).map(|f| Err(f.clone()))) {
                all.insert(n.clone(), v);
            }
        }
    }
    let n = all.len() as u32;
    // 넘겨주는 함수의 글자까지 모두 들어갈 자리. DLL을 수십 개 쓰는 프로그램도 있어 꼭 맞게 잡는다.
    let room = 41 + 10 * n + name.len() as u32 + all.iter().map(|(n, v)| n.len() as u32 + 1 + v.as_ref().err().map_or(0, |f| f.len() as u32 + 1)).sum::<u32>();
    let to = m.find_free(LISTS, room).expect("함수 목록을 둘 자리가 없다");
    let rva = to.wrapping_sub(base);
    // 머리글 40바이트, 주소, 이름의 자리, 이름의 번호, 글자 순서로 놓는다. 넘겨주는 함수의 글자는 이 범위 안에 있어야 한다.
    let (funcs, names, nums) = (40, 40 + 4 * n, 40 + 8 * n);
    let mut text = vec![];
    let start = nums + 2 * n;
    let mut put = |s: &str| {
        let at = rva.wrapping_add(start + text.len() as u32);
        text.extend(s.bytes().chain([0]));
        at
    };
    let title = put(name);
    let mut a = vec![];
    let mut p = vec![];
    for (n, v) in &all {
        p.extend(put(n).to_le_bytes());
        a.extend(match v {
            Ok(v) => v.wrapping_sub(base),
            Err(f) => put(f),
        }.to_le_bytes());
    }
    let r = |o: u32| rva.wrapping_add(o);
    let mut b: Vec<u8> = [0, 0, 0, title, 1, n, n, r(funcs), r(names), r(nums)].iter().flat_map(|v: &u32| v.to_le_bytes()).collect();
    b.extend(a);
    b.extend(p);
    b.extend((0..n).flat_map(|i| (i as u16).to_le_bytes()));
    b.extend(text);
    m.map(to, b.len() as u32, mem::R);
    m.poke(to, &b);
    let head = base + m.read(base + 0x3c, 4).unwrap_or(0) + k.pick((0x78, 0x88));
    m.poke(head, &[rva.to_le_bytes(), (b.len() as u32).to_le_bytes()].concat());
}
/// 실행 파일 하나를 올리고, 기대는 DLL까지 모두 이어 준다.
pub fn add(m: &mut Mem, k: &mut Kernel, b: &[u8], path: &str, inits: &mut Vec<(u32, u32)>) -> Result<u32, String> {
    let img = Image::parse(b)?;
    if img.long != k.long {
        return Err(if img.long { "64비트 DLL이라 32비트 프로그램에 올릴 수 없어요" } else { "32비트 DLL이라 64비트 프로그램에 올릴 수 없어요" }.into());
    }
    let mut md = img.load(m, path)?;
    if img.long && img.high != 0 && img.stuck() && md.base == img.base {
        k.far = (img.high, md.base, md.size);
    }
    if let Some(t) = &mut md.tls {
        t.slot = k.next_slot;
        k.next_slot += 1;
        m.poke(t.index, &t.slot.to_le_bytes());
    }
    let (base, entry, tls, calls) = (md.base, md.entry, md.tls.is_some(), md.calls.clone());
    Rc::make_mut(&mut k.modules).push(md);
    list(m, k)?;
    let before = inits.len();
    if let Err(e) = img.link(m, k, base, inits) {
        // 기대는 DLL이 잘못돼 못 올렸다. 반쯤 올라온 것을 목록에서 뺀다.
        Rc::make_mut(&mut k.modules).retain(|d| d.base != base);
        inits.truncate(before);
        return Err(e);
    }
    if tls && k.threads.len() + k.modules.len() > 1 {
        let tebs: Vec<u32> = k.threads.iter().filter(|t| t.proc == k.proc).map(|t| t.teb).collect();
        tebs.into_iter().for_each(|t| tls_room(m, k, t));
    }
    inits.extend(calls.into_iter().map(|f| (f, base)));
    if img.dll && entry != 0 {
        inits.push((entry, base));
    }
    Ok(base)
}
/// 그림과 글만 꺼내 보려고 여는 파일. 자리에 펼쳐 두기만 하고 다른 DLL과 이어 주지도, 시작 함수를 부르지도 않는다.
pub fn only_data(m: &mut Mem, k: &mut Kernel, b: &[u8], path: &str) -> Result<u32, String> {
    let img = Image::parse(b)?;
    let mut md = img.load(m, path)?;
    (md.tls, md.entry) = (None, 0);
    md.calls.clear();
    let base = md.base;
    Rc::make_mut(&mut k.modules).push(md);
    m.protect(base, img.size, mem::R);
    Ok(base)
}
/// 스레드 저장소(TLS). 모듈마다 정해 둔 초기값을 스레드마다 한 벌씩 만든다.
pub fn tls_room(m: &mut Mem, k: &mut Kernel, teb: u32) {
    let get = |m: &mut Mem, k: &mut Kernel, n: u32| {
        let (a, grow) = k.heap.alloc(n)?;
        if let Some((from, len)) = grow {
            m.map(from, len, mem::R | mem::W);
        }
        m.poke(a, &vec![0; n as usize]);
        Some(a)
    };
    let (spot, w) = (teb + k.pick(at::STORE), k.cell());
    let mut table = m.load(spot, w).unwrap_or(0) as u32;
    if table == 0 {
        let Some(t) = get(m, k, 64 * w) else { return };
        m.poke(spot, &k.cell_bytes(t));
        table = t;
    }
    let all: Vec<Tls> = k.modules.iter().filter_map(|d| d.tls.clone()).collect();
    for t in all {
        let at = table + w * t.slot.min(63);
        if m.load(at, w) != Ok(0) {
            continue;
        }
        let Some(a) = get(m, k, t.init.len() as u32 + t.zero + 8) else { return };
        m.poke(a, &t.init);
        m.poke(at, &k.cell_bytes(a));
    }
}

pub fn text(m: &Mem, a: u32) -> String {
    let mut s = String::new();
    for i in 0..512 {
        match m.read8(a.wrapping_add(i)) {
            Ok(c @ 1..) => s.push(c as char),
            _ => break,
        }
    }
    s
}

/// 모듈이 내놓은 함수의 주소. 이름 대신 "#번호"도 받는다.
pub fn export(m: &mut Mem, k: &mut Kernel, base: u32, name: &str, inits: &mut Vec<(u32, u32)>) -> Result<Option<u32>, String> {
    let Some(mut d) = k.modules.iter().find(|d| d.base == base).cloned() else { return Ok(None) };
    if d.stub.is_some() && d.exports.is_empty() {
        let head = base.wrapping_add(m.read(base + 0x3c, 4).unwrap_or(0) + k.pick((0x78, 0x88)));
        let at = (m.read(head, 4).unwrap_or(0), m.read(head + 4, 4).unwrap_or(0));
        if let Some((names, ords, fwd)) = exports(m, base, at).filter(|e| !e.0.is_empty()) {
            (d.exports, d.ords, d.fwd) = (Rc::new(names), Rc::new(ords), Rc::new(fwd));
            *Rc::make_mut(&mut k.modules).iter_mut().find(|x| x.base == base).unwrap() = d.clone();
        }
    }
    let o = match name.strip_prefix('#') {
        // 우리가 만든 DLL의 번호는 진짜와 다르다. 진짜 번호의 이름은 win::by_number가 안다.
        Some(_) if builtin(&d.name, k.long).is_some() && d.path.starts_with("C:\\Windows\\") => None,
        Some(n) => n.parse().ok(),
        None => d.exports.get(name).copied(),
    };
    let Some(o) = o else { return Ok(None) };
    if let Some(a) = d.ords.get(&o) {
        return Ok(Some(*a));
    }
    let Some((dll, f)) = d.fwd.get(&o).and_then(|f| f.rsplit_once('.')) else { return Ok(None) };
    let dll = dll_name(dll);
    ensure(m, k, &dll, inits)?;
    resolve(m, k, &dll, f, inits).map(Some)
}
pub fn via_ntdll(dll: &str, name: &str) -> Option<&'static str> {
    (dll == "kernel32.dll" && matches!(name, "RtlMoveMemory" | "RtlFillMemory" | "RtlZeroMemory")).then_some("ntdll.dll")
}
/// 함수를 찾는다. 가짜 PC 안의 DLL → 본체의 표 → 둘 다 없으면 부르는 순간 이름을 밝히고 멈추는 자리.
pub fn resolve(m: &mut Mem, k: &mut Kernel, dll: &str, name: &str, inits: &mut Vec<(u32, u32)>) -> Result<u32, String> {
    let base = k.modules.iter().find(|d| d.name == dll).map(|d| d.base);
    if let Some(b) = base {
        for n in [name, win::by_number(dll, name)] {
            if let Some(a) = export(m, k, b, n, inits)? {
                return Ok(a);
            }
        }
    }
    let name = win::by_number(dll, name);
    // shfolder.dll처럼 다른 DLL의 별명이면 본이름의 표에서 찾는다.
    if let Some(i) = win::find_api(builtin(dll, k.long).map_or(dll, |b| b.0), name) {
        return Ok(API_BASE + 16 * i);
    }
    // kernel32에도 있지만 일은 ntdll이 하는 함수들. 매크로가 Declare로 자주 부른다
    if let Some(d) = via_ntdll(dll, name) {
        ensure(m, k, d, inits)?;
        return resolve(m, k, d, name, inits);
    }
    // ntdll에서 Zw…와 Nt…는 같은 함수의 두 이름이다.
    if let Some(f) = name.strip_prefix("Zw").filter(|_| dll == "ntdll.dll") {
        return resolve(m, k, dll, &format!("Nt{f}"), inits);
    }
    // ntdll에도 작은 C 라이브러리가 들어 있다. 같은 이름의 msvcrt 함수가 대신한다. (Nt, Zw, Rtl, Ldr로 시작하는 것은 ntdll만의 것이다)
    if dll == "ntdll.dll" && name.starts_with(|c: char| c == '_' || c.is_ascii_lowercase()) {
        if let Some(b) = ensure(m, k, "msvcrt.dll", inits)? {
            if let Some(a) = export(m, k, b, name, inits)? {
                return Ok(a);
            }
        }
    }
    let lost = win::known::Lost::new(dll, name);
    let v = Rc::make_mut(&mut k.missing);
    let i = v.iter().position(|l| *l == lost).unwrap_or_else(|| {
        v.push(lost);
        v.len() - 1
    });
    Ok(API_BASE + 16 * (win::api_count() + i as u32))
}

/// PEB가 가리키는 "올라온 DLL 목록". 운영체제에 묻지 않고 이 목록을 직접 더듬는 프로그램이 있다.
pub const LDR: u32 = 0x0022_0000;
pub const LDR_ROOM: u32 = 0x1_0000;
pub(crate) fn list(m: &mut Mem, k: &Kernel) -> Result<(), String> {
    // 진짜 윈도우처럼 프로그램, ntdll, kernel32, 나머지 순서
    let mut all: Vec<&Module> = k.modules.iter().collect();
    all.sort_by_key(|d| if d.base == k.modules[0].base { 0 } else { ["ntdll.dll", "kernel32.dll"].iter().position(|n| *n == d.name).map_or(9, |p| p + 1) });
    all.dedup_by_key(|d| d.base);
    let n = all.len().min(200) as u32;
    let mut put = |a: u32, b: &[u8]| m.write_bytes(a, b).map_err(|_| "DLL 목록을 적지 못했어요".to_string());
    // 고리 하나는 앞과 뒤 두 칸이고, 항목 하나는 고리 셋으로 시작한다
    let w = k.cell();
    let (heads, room) = (k.pick((0x0c, 0x10)), k.pick((0x60, 0xa0)));
    let at = |i: u32| LDR + 0x80 + room * i;
    let mut text = at(n);
    for (i, d) in all.iter().take(n as usize).enumerate() {
        let i = i as u32;
        let name: Vec<u8> = d.path.encode_utf16().chain([0]).flat_map(|c| c.to_le_bytes()).collect();
        if text + name.len() as u32 > LDR + LDR_ROOM {
            break;
        }
        put(text, &name)?;
        let len = name.len() as u32 - 2;
        let base = 2 * d.path.rsplit('\\').next().unwrap_or("").encode_utf16().count() as u32;
        let mut e = vec![];
        for o in [0, 2 * w, 4 * w] {
            let head = LDR + heads + o;
            e.extend([if i + 1 < n { at(i + 1) + o } else { head }, if i > 0 { at(i - 1) + o } else { head }]);
        }
        e.extend([d.base, d.entry, d.size, len, len + 2, text, base, base + 2, text + len - base, 0x4004, 0xffff, 0]);
        // 크기 칸은 4바이트지만 뒤에 오는 이름(길이 둘과 주소)이 주소 크기에 맞춰 시작하므로 64비트에서는 여덟 바이트를 차지한다
        put(at(i), &k.laid("pppppppppwwpwwpdww", &e))?;
        text += name.len() as u32 + 2 & !3;
    }
    // 준비된 순서 목록에는 프로그램 자신이 없다
    let (seen, init) = (2 * w, 4 * w);
    put(LDR, &k.laid("ddppppppp", &[k.pick((0x30, 0x58)), 1, 0, at(0), at(n - 1), at(0) + seen, at(n - 1) + seen, at(1.min(n - 1)) + init, at(n - 1) + init]))?;
    if n > 1 {
        put(at(1) + init + w, &k.cell_bytes(LDR + heads + init))?;
    }
    Ok(())
}
