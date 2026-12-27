//! 가짜 PC의 메모리. 4KB 쪽 단위로 나누고, 저장점 뒤에 처음 쓰이는 쪽만 원본을 남긴다.
//! 프로그램마다 제 주소 공간이 따로 있다. 쪽 표만 여러 벌이고 되감기 기록은 하나라서, 되감으면 모두 함께 돌아간다.

pub const PAGE: usize = 4096;
const NPAGE: usize = 1 << 20;
const NONE: u32 = u32::MAX;
/// 아직 아무도 쓰지 않은 쪽이 다 함께 가리키는 칸. 늘 0으로 차 있다. 처음 쓸 때 제 칸을 받는다.
/// 수백 MB를 예약만 해 두는 프로그램(Go로 만든 것들)이 메모리를 정말로 쓰지는 않게 한다.
const ZERO: u32 = 0;

pub const R: u8 = 1;
pub const W: u8 = 2;
pub const X: u8 = 4;
/// 이번 구간의 기록에 원본을 이미 남긴 쪽. 다시 남길 필요가 없다.
const SAVED: u8 = 8;
/// 해독해 둔 명령이 있는 쪽. 여기에 쓰면 해독 결과를 버려야 한다.
const CODE: u8 = 16;
/// 윈도우가 올려 준 뒤로 프로그램이 쓴 적이 있는 쪽. 여기서 실행되는 것은 파일에 없던 코드일 수 있다(unpack.rs).
const WROTE: u8 = 32;
/// 되감을 때 함께 돌려놓는 표시
const KEPT: u8 = 7 | WROTE;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Fault {
    pub addr: u32,
    pub write: bool,
}

/// 어느 공간의 몇 번지인가. 위 32비트가 공간의 번호다.
/// 파일과 통로도 바이트가 놓이는 곳이라 공간 하나씩으로 친다. 그래야 값이 그곳을 거쳐 가도 내력을 좇을 수 있다.
pub type Loc = u64;
/// 이 번호부터는 메모리가 아니다. 파일, 통로, 레지스트리 값, 함께 쓰는 메모리의 순서
pub const FILES: u32 = 1 << 24;
pub const PIPES: u32 = 2 << 24;
pub const VALUES: u32 = 3 << 24;
pub const SHARED: u32 = 4 << 24;
pub fn loc(space: u32, addr: u32) -> Loc {
    (space as u64) << 32 | addr as u64
}
const fn key(space: u32, page: usize) -> u64 {
    (space as u64) << 20 | page as u64
}

/// 쪽 하나가 바뀌기 전의 모습. 되감을 때 지금 모습과 맞바꾸면 그대로 "앞으로 감기" 기록이 된다.
#[derive(Clone, Copy)]
pub struct PageRec {
    /// 공간의 번호와 쪽 번호
    page: u64,
    slot: u32,
    prot: u8,
}
impl PageRec {
    pub fn page(&self) -> u64 {
        self.page
    }
}
/// 쪽 번호 → 칸, 쪽 번호 → 권한과 표시
type Table = (Vec<u32>, Vec<u8>);
pub type Log = Vec<PageRec>;

#[derive(Clone)]
pub struct Mem {
    slots: Vec<Box<[u8; PAGE]>>,
    free: Vec<u32>,
    /// 지금 도는 프로그램의 쪽 표. 가장 자주 읽는 것이라 꺼내 둔다.
    map: Vec<u32>,
    flags: Vec<u8>,
    /// 쉬고 있는 프로그램들의 쪽 표. 지금 것의 자리는 비어 있다.
    rest: Vec<Table>,
    now: u32,
    pub log: Log,
    /// 코드 쪽에 쓴 곳(공간, 주소, 길이). CPU가 비운다.
    pub code_writes: Vec<(u32, u32, u32)>,
}

impl Mem {
    pub fn new() -> Self {
        Mem { slots: vec![Box::new([0; PAGE])], free: vec![], map: vec![NONE; NPAGE], flags: vec![0; NPAGE], rest: vec![Table::default()], now: 0, log: vec![], code_writes: vec![] }
    }

    /// 지금 공간의 번호
    pub fn space(&self) -> u32 {
        self.now
    }
    pub fn at(&self, a: u32) -> Loc {
        loc(self.now, a)
    }
    /// 다른 프로그램의 공간으로 건너간다. 처음 가는 곳이면 빈 표를 만든다.
    pub fn enter(&mut self, space: u32) {
        if space == self.now {
            return;
        }
        let i = space as usize;
        if self.rest.len() <= i {
            self.rest.resize_with(i + 1, Table::default);
        }
        self.rest[self.now as usize] = (std::mem::take(&mut self.map), std::mem::take(&mut self.flags));
        (self.map, self.flags) = std::mem::take(&mut self.rest[i]);
        if self.map.is_empty() {
            (self.map, self.flags) = (vec![NONE; NPAGE], vec![0; NPAGE]);
        }
        self.now = space;
    }
    /// 다른 공간의 한 바이트. 지금 공간은 그대로 둔다.
    pub fn peek(&self, l: Loc) -> Option<u8> {
        let (s, a) = ((l >> 32) as u32, l as u32);
        if s == self.now {
            return self.read8(a).ok();
        }
        let (map, flags) = self.rest.get(s as usize)?;
        let p = (a >> 12) as usize;
        (flags.get(p)? & R != 0).then(|| self.slots[map[p] as usize][a as usize & 4095])
    }
    /// 공간 하나를 들여다보기만 하는 창
    pub fn view(&self, space: u32) -> View<'_> {
        View { mem: self, space }
    }
    /// 메모리가 아닌 곳(파일, 통로)에 무언가 쓰였다고 되감기 기록에 표시만 남긴다. 범인 찾기가 볼 필요 없는 구간을 가를 때 쓴다.
    pub fn touch(&mut self, l: Loc, len: u32) {
        for p in l >> 12..=l + len.max(1) as u64 - 1 >> 12 {
            if self.log.last().is_none_or(|r| r.page != p) {
                self.log.push(PageRec { page: p, slot: NONE, prot: 0 });
            }
        }
    }
    /// 끝난 프로그램의 메모리를 모두 돌려받는다.
    pub fn wipe(&mut self) {
        for p in 0..NPAGE {
            if self.map[p] != NONE {
                self.drop_page(p);
            }
        }
    }
    fn drop_page(&mut self, p: usize) {
        if self.flags[p] & SAVED == 0 {
            // 원본을 기록에 그대로 넘긴다. 베낄 것이 없다.
            self.log.push(PageRec { page: key(self.now, p), slot: self.map[p], prot: self.flags[p] & KEPT });
        } else if self.map[p] != ZERO {
            self.free.push(self.map[p]);
        }
        self.map[p] = NONE;
        self.flags[p] = SAVED | self.flags[p] & CODE;
    }

    fn slot(&mut self) -> u32 {
        if let Some(s) = self.free.pop() {
            return s;
        }
        self.slots.push(Box::new([0; PAGE]));
        (self.slots.len() - 1) as u32
    }

    /// 쪽을 바꾸기 전에 원본을 기록에 넘기고 사본을 만든다. 0으로 찬 공용 칸은 그대로 둔다.
    fn save(&mut self, p: usize) {
        if self.flags[p] & SAVED != 0 {
            return;
        }
        let old = self.map[p];
        self.log.push(PageRec { page: key(self.now, p), slot: old, prot: self.flags[p] & KEPT });
        if old != NONE && old != ZERO {
            let new = self.slot();
            let copy = *self.slots[old as usize];
            *self.slots[new as usize] = copy;
            self.map[p] = new;
        }
        self.flags[p] |= SAVED;
    }
    /// 내용을 쓰기 직전에 부른다. 공용 칸을 쓰던 쪽이면 제 칸을 준다.
    fn own(&mut self, p: usize) {
        self.save(p);
        if self.map[p] == ZERO {
            let s = self.slot();
            self.slots[s as usize].fill(0);
            self.map[p] = s;
        }
    }

    pub fn map(&mut self, addr: u32, len: u32, prot: u8) {
        for p in pages(addr, len) {
            self.save(p);
            if self.map[p] == NONE {
                self.map[p] = ZERO;
            }
            self.flags[p] = self.flags[p] & !7 | prot;
        }
    }

    pub fn unmap(&mut self, addr: u32, len: u32) {
        for p in pages(addr, len) {
            if self.map[p] == NONE {
                continue;
            }
            self.drop_page(p);
            self.code_writes.push((self.now, (p * PAGE) as u32, PAGE as u32));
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

    /// 프로그램이 쓴 적이 있는 쪽인가
    pub fn wrote(&self, addr: u32) -> bool {
        self.flags[addr as usize / PAGE] & WROTE != 0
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
        debug_assert!(size <= 4);
        Ok(self.load(a, size)? as u32)
    }
    /// 1, 2, 4, 8바이트 값 하나
    #[inline(always)]
    pub fn load(&self, a: u32, size: u32) -> Result<u64, Fault> {
        let (p, o) = ((a >> 12) as usize, a as usize & 4095);
        if o + size as usize <= PAGE {
            if self.flags[p] & R == 0 {
                return Err(Fault { addr: a, write: false });
            }
            let s = &self.slots[self.map[p] as usize];
            return Ok(match size {
                4 => u32::from_le_bytes([s[o], s[o + 1], s[o + 2], s[o + 3]]) as u64,
                1 => s[o] as u64,
                2 => u16::from_le_bytes([s[o], s[o + 1]]) as u64,
                _ => u64::from_le_bytes(s[o..o + 8].try_into().unwrap()),
            });
        }
        let mut v = 0;
        for i in 0..size {
            v |= (self.read8(a.wrapping_add(i))? as u64) << (8 * i);
        }
        Ok(v)
    }

    #[inline(always)]
    pub fn write(&mut self, a: u32, v: u32, size: u32) -> Result<(), Fault> {
        self.store(a, v as u64, size)
    }
    #[inline(always)]
    pub fn store(&mut self, a: u32, v: u64, size: u32) -> Result<(), Fault> {
        let (p, o) = ((a >> 12) as usize, a as usize & 4095);
        if o + size as usize <= PAGE && self.flags[p] & (W | SAVED | CODE | WROTE) == W | SAVED | WROTE {
            let s = &mut self.slots[self.map[p] as usize];
            match size {
                4 => s[o..o + 4].copy_from_slice(&(v as u32).to_le_bytes()),
                1 => s[o] = v as u8,
                2 => s[o..o + 2].copy_from_slice(&(v as u16).to_le_bytes()),
                _ => s[o..o + 8].copy_from_slice(&v.to_le_bytes()),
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
            self.own(p);
            self.flags[p] |= WROTE;
            if self.flags[p] & CODE != 0 && (i == 0 || q & 4095 == 0) {
                self.code_writes.push((self.now, q, b.len() as u32));
            }
            self.slots[self.map[p] as usize][q as usize & 4095] = *v;
        }
        Ok(())
    }

    /// 네 바이트로 줄 맞은 값 하나를 빨리 읽는다. 그림의 점을 하나씩 집을 때 쓴다.
    pub fn word(&self, a: u32) -> Result<u32, Fault> {
        let (p, o) = ((a >> 12) as usize, a as usize & 4092);
        if self.flags[p] & R == 0 {
            return Err(Fault { addr: a, write: false });
        }
        Ok(u32::from_le_bytes(self.slots[self.map[p] as usize][o..o + 4].try_into().unwrap()))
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
            self.own(p);
            self.flags[p] |= WROTE;
            if self.flags[p] & CODE != 0 {
                self.code_writes.push((self.now, q, k as u32));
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
            self.own(p);
            self.slots[self.map[p] as usize][q as usize & 4095] = *v;
        }
    }

    // ---- 되감기 ----

    /// 구간을 닫고 기록을 넘긴다. 다음 쓰기부터는 새 구간의 기록에 남는다.
    pub fn take_log(&mut self) -> Log {
        let log = std::mem::take(&mut self.log);
        for r in &log {
            if let Some((_, flags)) = self.table(r.page) {
                flags[r.page as usize & NPAGE - 1] &= !SAVED;
            }
        }
        log
    }

    /// 그 쪽이 적힌 표. 메모리가 아니면 없다.
    #[inline(always)]
    fn table(&mut self, page: u64) -> Option<(&mut Vec<u32>, &mut Vec<u8>)> {
        let s = (page >> 20) as u32;
        if s == self.now {
            return Some((&mut self.map, &mut self.flags));
        }
        if s >= FILES {
            return None;
        }
        let t = &mut self.rest[s as usize];
        if t.0.is_empty() {
            *t = (vec![NONE; NPAGE], vec![0; NPAGE]);
        }
        Some((&mut t.0, &mut t.1))
    }

    /// 기록과 지금을 맞바꾼다. 같은 기록으로 한 번 더 부르면 원래대로 돌아온다.
    pub fn swap(&mut self, log: &mut Log) {
        for r in log {
            let p = r.page as usize & NPAGE - 1;
            let Some((map, flags)) = self.table(r.page) else { continue };
            let now = PageRec { page: r.page, slot: map[p], prot: flags[p] & KEPT };
            map[p] = r.slot;
            flags[p] = r.prot;
            *r = now;
        }
    }

    /// 기록이 쥐고 있던 쪽을 돌려받는다.
    pub fn drop_log(&mut self, log: Log) {
        self.free.extend(log.iter().filter(|r| r.slot != NONE && r.slot != ZERO).map(|r| r.slot));
    }

    /// 공간 하나에 연결된 쪽의 수
    pub fn pages(&self, space: u32) -> u32 {
        let map = if space == self.now { &self.map } else { &self.rest[space as usize].0 };
        map.iter().filter(|m| **m != NONE).count() as u32
    }
    pub fn used_bytes(&self) -> usize {
        (self.slots.len() - 1 - self.free.len()) * PAGE
    }

    /// 지금 보이는 모든 쪽을 순서대로 넘긴다(상태 비교용).
    pub fn each_page(&self, mut f: impl FnMut(u64, u8, &[u8; PAGE])) {
        for s in 0..self.rest.len() {
            let (map, flags) = if s == self.now as usize { (&self.map, &self.flags) } else { (&self.rest[s].0, &self.rest[s].1) };
            for (p, m) in map.iter().enumerate().filter(|m| *m.1 != NONE) {
                f(key(s as u32, p), flags[p] & 7, &self.slots[*m as usize]);
            }
        }
    }
}

/// 어느 프로그램이 돌고 있든 정해진 공간의 메모리를 읽는다. 화면을 그릴 때 쓴다.
pub struct View<'a> {
    mem: &'a Mem,
    space: u32,
}
impl View<'_> {
    pub fn read_bytes(&self, a: u32, n: u32) -> Result<Vec<u8>, Fault> {
        if self.space == self.mem.now {
            return self.mem.read_bytes(a, n);
        }
        (0..n).map(|i| a.wrapping_add(i)).map(|a| self.mem.peek(loc(self.space, a)).ok_or(Fault { addr: a, write: false })).collect()
    }
    pub fn read(&self, a: u32, size: u32) -> Result<u32, Fault> {
        Ok(self.read_bytes(a, size)?.iter().rev().fold(0, |v, b| v << 8 | *b as u32))
    }
}

pub fn log_pages(log: &Log) -> impl Iterator<Item = u64> + '_ {
    log.iter().map(|r| r.page)
}

fn pages(addr: u32, len: u32) -> std::ops::Range<usize> {
    let end = (addr as u64 + len as u64 + PAGE as u64 - 1) / PAGE as u64;
    addr as usize / PAGE..(end as usize).min(NPAGE)
}
