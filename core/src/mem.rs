//! 가짜 PC의 메모리. 4KB 쪽 단위로 나누고, 저장점 뒤에 처음 쓰이는 쪽만 원본을 남긴다.

pub const PAGE: usize = 4096;
const NPAGE: usize = 1 << 20;
const NONE: u32 = u32::MAX;

pub const R: u8 = 1;
pub const W: u8 = 2;
pub const X: u8 = 4;
/// 이번 구간의 기록에 원본을 이미 남긴 쪽. 다시 남길 필요가 없다.
const SAVED: u8 = 8;
/// 해독해 둔 명령이 있는 쪽. 여기에 쓰면 해독 결과를 버려야 한다.
const CODE: u8 = 16;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Fault {
    pub addr: u32,
    pub write: bool,
}

/// 쪽 하나가 바뀌기 전의 모습. 되감을 때 지금 모습과 맞바꾸면 그대로 "앞으로 감기" 기록이 된다.
#[derive(Clone, Copy)]
pub struct PageRec {
    page: u32,
    slot: u32,
    prot: u8,
}
impl PageRec {
    pub fn page(&self) -> u32 {
        self.page
    }
}
pub type Log = Vec<PageRec>;

#[derive(Clone)]
pub struct Mem {
    slots: Vec<Box<[u8; PAGE]>>,
    free: Vec<u32>,
    map: Vec<u32>,
    flags: Vec<u8>,
    pub log: Log,
    /// 코드 쪽에 쓴 곳. CPU가 비운다.
    pub code_writes: Vec<(u32, u32)>,
}

impl Mem {
    pub fn new() -> Self {
        Mem { slots: vec![], free: vec![], map: vec![NONE; NPAGE], flags: vec![0; NPAGE], log: vec![], code_writes: vec![] }
    }

    fn slot(&mut self) -> u32 {
        if let Some(s) = self.free.pop() {
            return s;
        }
        self.slots.push(Box::new([0; PAGE]));
        (self.slots.len() - 1) as u32
    }

    /// 쪽을 바꾸기 전에 원본을 기록에 넘기고 사본을 만든다.
    fn save(&mut self, p: usize) {
        if self.flags[p] & SAVED != 0 {
            return;
        }
        let old = self.map[p];
        self.log.push(PageRec { page: p as u32, slot: old, prot: self.flags[p] & 7 });
        if old != NONE {
            let new = self.slot();
            let copy = *self.slots[old as usize];
            *self.slots[new as usize] = copy;
            self.map[p] = new;
        }
        self.flags[p] |= SAVED;
    }

    pub fn map(&mut self, addr: u32, len: u32, prot: u8) {
        for p in pages(addr, len) {
            self.save(p);
            if self.map[p] == NONE {
                let s = self.slot();
                self.slots[s as usize].fill(0);
                self.map[p] = s;
            }
            self.flags[p] = self.flags[p] & !7 | prot;
        }
    }

    pub fn unmap(&mut self, addr: u32, len: u32) {
        for p in pages(addr, len) {
            if self.map[p] == NONE {
                continue;
            }
            self.save(p);
            self.free.push(self.map[p]);
            self.map[p] = NONE;
            self.flags[p] &= SAVED | CODE;
            self.code_writes.push(((p * PAGE) as u32, PAGE as u32));
        }
    }

    pub fn protect(&mut self, addr: u32, len: u32, prot: u8) {
        for p in pages(addr, len) {
            self.save(p);
            self.flags[p] = self.flags[p] & !7 | prot;
        }
    }

    pub fn prot(&self, addr: u32) -> Option<u8> {
        let p = addr as usize / PAGE;
        (self.map[p] != NONE).then(|| self.flags[p] & 7)
    }

    /// 비어 있는 연속 주소를 찾는다.
    pub fn find_free(&self, from: u32, len: u32) -> Option<u32> {
        let need = pages(0, len).count();
        let mut p = from as usize / PAGE;
        while p + need < 0x7ff00 {
            match (0..need).rev().find(|i| self.map[p + i] != NONE) {
                None => return Some((p * PAGE) as u32),
                Some(i) => p = (p + i + 16) & !15, // 윈도우처럼 64KB 단위로 맞춘다
            }
        }
        None
    }

    pub fn mark_code(&mut self, addr: u32) {
        self.flags[addr as usize / PAGE] |= CODE;
    }

    #[inline(always)]
    pub fn read8(&self, a: u32) -> Result<u8, Fault> {
        let p = (a >> 12) as usize;
        if self.flags[p] & R == 0 {
            return Err(Fault { addr: a, write: false });
        }
        Ok(self.slots[self.map[p] as usize][a as usize & 4095])
    }

    #[inline(always)]
    pub fn read(&self, a: u32, size: u32) -> Result<u32, Fault> {
        let (p, o) = ((a >> 12) as usize, a as usize & 4095);
        if o + size as usize <= PAGE {
            if self.flags[p] & R == 0 {
                return Err(Fault { addr: a, write: false });
            }
            let s = &self.slots[self.map[p] as usize];
            return Ok(match size {
                4 => u32::from_le_bytes([s[o], s[o + 1], s[o + 2], s[o + 3]]),
                1 => s[o] as u32,
                _ => u16::from_le_bytes([s[o], s[o + 1]]) as u32,
            });
        }
        let mut v = 0;
        for i in 0..size {
            v |= (self.read8(a.wrapping_add(i))? as u32) << (8 * i);
        }
        Ok(v)
    }

    #[inline(always)]
    pub fn write(&mut self, a: u32, v: u32, size: u32) -> Result<(), Fault> {
        let (p, o) = ((a >> 12) as usize, a as usize & 4095);
        if o + size as usize <= PAGE && self.flags[p] & (W | SAVED | CODE) == W | SAVED {
            let s = &mut self.slots[self.map[p] as usize];
            match size {
                4 => s[o..o + 4].copy_from_slice(&v.to_le_bytes()),
                1 => s[o] = v as u8,
                _ => s[o..o + 2].copy_from_slice(&(v as u16).to_le_bytes()),
            }
            return Ok(());
        }
        self.write_slow(a, &v.to_le_bytes()[..size as usize])
    }

    fn write_slow(&mut self, a: u32, b: &[u8]) -> Result<(), Fault> {
        // 두 쪽에 걸친 쓰기가 반만 되지 않도록 먼저 전부 확인한다.
        for i in 0..b.len() as u32 {
            let q = a.wrapping_add(i);
            if self.flags[(q >> 12) as usize] & W == 0 {
                return Err(Fault { addr: q, write: true });
            }
        }
        for (i, v) in b.iter().enumerate() {
            let q = a.wrapping_add(i as u32);
            let p = (q >> 12) as usize;
            self.save(p);
            if self.flags[p] & CODE != 0 && (i == 0 || q & 4095 == 0) {
                self.code_writes.push((q, b.len() as u32));
            }
            self.slots[self.map[p] as usize][q as usize & 4095] = *v;
        }
        Ok(())
    }

    pub fn read_bytes(&self, a: u32, n: u32) -> Result<Vec<u8>, Fault> {
        let mut out = Vec::with_capacity(n.min(1 << 20) as usize);
        let mut i = 0;
        while i < n {
            let q = a.wrapping_add(i);
            let (p, o) = ((q >> 12) as usize, q as usize & 4095);
            if self.flags[p] & R == 0 {
                return Err(Fault { addr: q, write: false });
            }
            let k = (PAGE - o).min((n - i) as usize);
            out.extend_from_slice(&self.slots[self.map[p] as usize][o..o + k]);
            i += k as u32;
        }
        Ok(out)
    }

    pub fn write_bytes(&mut self, a: u32, b: &[u8]) -> Result<(), Fault> {
        let mut i = 0;
        while i < b.len() {
            let q = a.wrapping_add(i as u32);
            let k = (PAGE - (q as usize & 4095)).min(b.len() - i);
            if self.flags[(q >> 12) as usize] & W == 0 {
                return Err(Fault { addr: q, write: true });
            }
            i += k;
        }
        let mut i = 0;
        while i < b.len() {
            let q = a.wrapping_add(i as u32);
            let (p, o) = ((q >> 12) as usize, q as usize & 4095);
            let k = (PAGE - o).min(b.len() - i);
            self.save(p);
            if self.flags[p] & CODE != 0 {
                self.code_writes.push((q, k as u32));
            }
            self.slots[self.map[p] as usize][o..o + k].copy_from_slice(&b[i..i + k]);
            i += k;
        }
        Ok(())
    }

    /// 적재기만 쓴다. 쓰기 금지인 쪽에도 쓴다.
    pub fn poke(&mut self, a: u32, b: &[u8]) {
        for (i, v) in b.iter().enumerate() {
            let q = a.wrapping_add(i as u32);
            let p = (q >> 12) as usize;
            if self.map[p] == NONE {
                continue;
            }
            self.save(p);
            self.slots[self.map[p] as usize][q as usize & 4095] = *v;
        }
    }

    // ---- 되감기 ----

    /// 구간을 닫고 기록을 넘긴다. 다음 쓰기부터는 새 구간의 기록에 남는다.
    pub fn take_log(&mut self) -> Log {
        for r in &self.log {
            self.flags[r.page as usize] &= !SAVED;
        }
        std::mem::take(&mut self.log)
    }

    /// 기록과 지금을 맞바꾼다. 같은 기록으로 한 번 더 부르면 원래대로 돌아온다.
    pub fn swap(&mut self, log: &mut Log) {
        for r in log {
            let p = r.page as usize;
            let now = PageRec { page: r.page, slot: self.map[p], prot: self.flags[p] & 7 };
            self.map[p] = r.slot;
            self.flags[p] = r.prot;
            *r = now;
        }
    }

    /// 기록이 쥐고 있던 쪽을 돌려받는다.
    pub fn drop_log(&mut self, log: Log) {
        self.free.extend(log.iter().filter(|r| r.slot != NONE).map(|r| r.slot));
    }

    pub fn used_bytes(&self) -> usize {
        (self.slots.len() - self.free.len()) * PAGE
    }

    /// 지금 보이는 모든 쪽을 순서대로 넘긴다(상태 비교용).
    pub fn each_page(&self, mut f: impl FnMut(u32, u8, &[u8; PAGE])) {
        for p in 0..NPAGE {
            if self.map[p] != NONE {
                f(p as u32, self.flags[p] & 7, &self.slots[self.map[p] as usize]);
            }
        }
    }
}

pub fn log_pages(log: &Log) -> impl Iterator<Item = u32> + '_ {
    log.iter().map(|r| r.page)
}

fn pages(addr: u32, len: u32) -> std::ops::Range<usize> {
    let end = (addr as u64 + len as u64 + PAGE as u64 - 1) / PAGE as u64;
    addr as usize / PAGE..(end as usize).min(NPAGE)
}
