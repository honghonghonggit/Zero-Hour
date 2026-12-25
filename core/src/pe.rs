//! 실행 파일(PE) 읽기와 메모리에 올리기.
use crate::cpu::API_BASE;
use crate::mem::{self, Mem};
use crate::win::{self, dll_name, Kernel, Module};
use std::collections::BTreeMap;
use std::rc::Rc;

pub struct Image<'a> {
    b: &'a [u8],
    pub base: u32,
    pub entry: u32,
    pub size: u32,
    pub dll: bool,
    head: u32,
    dirs: Vec<(u32, u32)>,
    pub sections: Vec<Section>,
}
#[derive(Clone, Debug)]
pub struct Section {
    pub va: u32,
    vsize: u32,
    raw: u32,
    rsize: u32,
    flags: u32,
}

fn rd(b: &[u8], o: usize, n: usize) -> Result<u32, String> {
    let s = b.get(o..o + n).ok_or("파일이 중간에 끊겨 있어요")?;
    Ok(s.iter().rev().fold(0, |a, c| a << 8 | *c as u32))
}

impl<'a> Image<'a> {
    pub fn parse(b: &'a [u8]) -> Result<Self, String> {
        if b.get(..2) != Some(b"MZ") {
            return Err("윈도우 실행 파일(.exe)이 아니에요".into());
        }
        let pe = rd(b, 60, 4)? as usize;
        if b.get(pe..pe + 4) != Some(b"PE\0\0") {
            return Err("도스 시절 프로그램이라 돌릴 수 없어요".into());
        }
        match rd(b, pe + 4, 2)? {
            0x14c => {}
            0x8664 => return Err("64비트 프로그램은 아직 돌릴 수 없어요. 32비트만 돼요".into()),
            m => return Err(format!("이 CPU용 프로그램은 돌릴 수 없어요({m:#x})")),
        }
        let (ns, osz) = (rd(b, pe + 6, 2)? as usize, rd(b, pe + 20, 2)? as usize);
        let op = pe + 24;
        let nd = rd(b, op + 92, 4)?.min(16) as usize;
        let mut dirs = vec![(0, 0); 16];
        for (i, d) in dirs.iter_mut().enumerate().take(nd) {
            *d = (rd(b, op + 96 + 8 * i, 4)?, rd(b, op + 100 + 8 * i, 4)?);
        }
        if dirs[14].0 != 0 {
            return Err(".NET 프로그램은 아직 돌릴 수 없어요".into());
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
            base: rd(b, op + 28, 4)?,
            entry: rd(b, op + 16, 4)?,
            size,
            dll: rd(b, pe + 22, 2)? & 0x2000 != 0,
            head: rd(b, op + 60, 4)?,
            dirs,
            sections,
        })
    }

    /// 메모리에 올리고 모듈 정보를 돌려준다. 가져오기 연결과 쪽 보호는 `link`가 한다.
    pub fn load(&self, m: &mut Mem, path: &str) -> Result<Module, String> {
        let mut base = self.base;
        let busy = |m: &Mem, a: u32| (0..self.size.div_ceil(4096)).any(|i| m.prot(a.wrapping_add(i * 4096)).is_some());
        if base < 0x10000 || base.checked_add(self.size).is_none_or(|e| e > API_BASE) || busy(m, base) {
            if self.dirs[5].1 == 0 {
                return Err("정해진 주소에 올릴 수 없는 프로그램이에요".into());
            }
            base = m.find_free(0x1000_0000, self.size).ok_or("메모리가 모자라요")?;
        }
        m.map(base, self.size, mem::R | mem::W);
        let head = (self.head as usize).min(self.b.len());
        m.poke(base, &self.b[..head]);
        for s in &self.sections {
            let n = if s.vsize == 0 { s.rsize } else { s.rsize.min(s.vsize) } as usize;
            let from = (s.raw as usize).min(self.b.len());
            let to = (from + n).min(self.b.len());
            if s.va as u64 + n as u64 > self.size as u64 {
                return Err("실행 파일의 구역 정보가 이상해요".into());
            }
            m.poke(base + s.va, &self.b[from..to]);
        }
        let g = |m: &Mem, a: u32| m.read(base.wrapping_add(a), 4).map_err(|_| "실행 파일 안의 주소가 이상해요".to_string());
        let delta = base.wrapping_sub(self.base);
        if delta != 0 {
            let (mut p, end) = (self.dirs[5].0, self.dirs[5].0 + self.dirs[5].1);
            while p + 8 <= end {
                let (page, n) = (g(m, p)?, g(m, p + 4)?);
                if n < 8 {
                    break;
                }
                for i in (8..n).step_by(2) {
                    let e = m.read(base + p + i, 2).map_err(|_| "재배치 정보가 이상해요")?;
                    if e >> 12 == 3 {
                        let a = base + page + (e & 0xfff);
                        let v = m.read(a, 4).map_err(|_| "재배치 정보가 이상해요")?;
                        m.poke(a, &v.wrapping_add(delta).to_le_bytes());
                    }
                }
                p += n;
            }
        }
        let mut exports = BTreeMap::new();
        if self.dirs[0].1 != 0 {
            let d = self.dirs[0].0;
            let (n, fns, names, ords) = (g(m, d + 24)?, g(m, d + 28)?, g(m, d + 32)?, g(m, d + 36)?);
            for i in 0..n.min(65536) {
                let name = text(m, base.wrapping_add(g(m, names + 4 * i)?));
                let o = m.read(base + ords + 2 * i, 2).map_err(|_| "내보내기 표가 이상해요")?;
                exports.insert(name, base + g(m, fns + 4 * o)?);
            }
        }
        Ok(Module {
            name: dll_name(win::base(path)),
            path: path.into(),
            base,
            entry: if self.entry == 0 { 0 } else { base + self.entry },
            size: self.size,
            exports: Rc::new(exports),
        })
    }

    /// 가져다 쓰는 함수의 주소를 채우고, 구역마다 읽기·쓰기·실행 권한을 건다.
    pub fn link(&self, m: &mut Mem, k: &mut Kernel, base: u32) -> Result<(), String> {
        let bad = |_| "가져오기 표가 이상해요".to_string();
        if self.dirs[1].1 != 0 {
            let mut d = base + self.dirs[1].0;
            loop {
                let (names, dll, iat) = (m.read(d, 4).map_err(bad)?, m.read(d + 12, 4).map_err(bad)?, m.read(d + 16, 4).map_err(bad)?);
                if dll == 0 {
                    break;
                }
                let dll = dll_name(&text(m, base + dll));
                let names = if names == 0 { iat } else { names };
                for i in (0..).step_by(4) {
                    let e = m.read(base + names + i, 4).map_err(bad)?;
                    if e == 0 {
                        break;
                    }
                    let name = if e >> 31 == 1 { format!("#{}", e & 0xffff) } else { text(m, base + e + 2) };
                    let a = resolve(k, &dll, &name);
                    m.poke(base + iat + i, &a.to_le_bytes());
                }
                d += 20;
            }
        }
        m.protect(base, 4096.max(self.head), mem::R);
        for s in &self.sections {
            let p = mem::R | if s.flags >> 31 == 1 { mem::W } else { 0 } | if s.flags >> 29 & 1 == 1 { mem::X } else { 0 };
            m.protect(base + s.va, s.vsize.max(s.rsize).max(1).min(self.size - s.va), p);
        }
        Ok(())
    }

    /// 스레드 저장소(TLS). 번호를 받고, 초기값을 복사하고, 먼저 불러야 할 함수들을 돌려준다.
    pub fn tls(&self, m: &mut Mem, base: u32, slot: u32, room: u32) -> Vec<u32> {
        if self.dirs[9].1 == 0 {
            return vec![];
        }
        let d = base + self.dirs[9].0;
        let g = |m: &Mem, i: u32| m.read(d + 4 * i, 4).unwrap_or(0);
        let (from, to, index, calls) = (g(m, 0), g(m, 1), g(m, 2), g(m, 3));
        if to > from {
            let v = m.read_bytes(from, (to - from).min(4096)).unwrap_or_default();
            m.poke(room, &v);
        }
        m.poke(index, &slot.to_le_bytes());
        let mut out = vec![];
        if calls != 0 {
            let mut p = calls;
            while let Ok(f @ 1..) = m.read(p, 4) {
                out.push(f);
                p += 4;
            }
        }
        out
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

fn resolve(k: &mut Kernel, dll: &str, name: &str) -> u32 {
    if let Some(a) = k.modules.iter().find(|m| m.name == dll).and_then(|m| m.exports.get(name)) {
        return *a;
    }
    if let Some(i) = win::find_api(dll, name) {
        return API_BASE + 16 * i;
    }
    let v = Rc::make_mut(&mut k.missing);
    v.push(format!("{dll}의 {name}"));
    API_BASE + 16 * (win::api_count() + v.len() as u32 - 1)
}
