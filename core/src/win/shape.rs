//! 32비트와 64비트에서 달라지는 모양. 구조체 안의 주소와 손잡이가 4바이트냐 8바이트냐에 따라 뒤의 칸이 밀린다.
//!
//! 글자로 적은 모양은 칸 하나가 한 글자다: p는 주소나 손잡이, d는 4바이트, w는 2바이트, b는 1바이트, q는 8바이트.
//! 칸마다 제 크기의 배수 자리에 맞추는 것은 C 컴파일러와 같다.
use super::*;

/// 스레드 정보(TEB)와 프로그램 정보(PEB)에서 쓰는 칸의 자리: (32비트, 64비트)
pub mod at {
    pub const STACK_TOP: (u32, u32) = (4, 8);
    pub const STACK_LOW: (u32, u32) = (8, 0x10);
    pub const SELF: (u32, u32) = (0x18, 0x30);
    pub const PID: (u32, u32) = (0x20, 0x40);
    pub const TID: (u32, u32) = (0x24, 0x48);
    /// 스레드 저장소(__declspec(thread))의 표
    pub const STORE: (u32, u32) = (0x2c, 0x58);
    pub const PEB: (u32, u32) = (0x30, 0x60);
    pub const LAST_ERROR: (u32, u32) = (0x34, 0x68);
    /// TlsAlloc이 나눠 주는 64칸
    pub const SLOTS: (u32, u32) = (0xe10, 0x1480);
    // 여기부터 PEB
    pub const IMAGE: (u32, u32) = (8, 0x10);
    pub const LDR: (u32, u32) = (0x0c, 0x18);
    pub const PARAMS: (u32, u32) = (0x10, 0x20);
    pub const HEAP: (u32, u32) = (0x18, 0x30);
    /// TlsAlloc이 나눠 준 칸의 지도를 가리키는 주소와 그 지도의 비트들
    pub const SLOT_MAP: (u32, u32) = (0x40, 0x78);
    pub const SLOT_BITS: (u32, u32) = (0x44, 0x80);
    /// DLL을 올릴 때 쥐는 자물쇠의 주소
    pub const LOCK: (u32, u32) = (0xa0, 0x110);
    pub const CPUS: (u32, u32) = (0x64, 0xb8);
    /// 윈도우의 판 네 칸과 프로그램 종류 세 칸이 이어진다
    pub const VERSION: (u32, u32) = (0xa4, 0x118);
}

fn size(c: u8, long: bool) -> u32 {
    match c {
        b'p' => if long { 8 } else { 4 },
        b'q' => 8,
        b'd' => 4,
        b'w' => 2,
        _ => 1,
    }
}
/// 모양의 칸마다 시작 자리. 맨 뒤에는 전체 크기를 붙인다.
pub fn spots(shape: &str, long: bool) -> Vec<u32> {
    let (mut v, mut at, mut most) = (vec![], 0u32, 1);
    for c in shape.bytes() {
        let n = size(c, long);
        // 32비트 윈도우의 8바이트 정수도 8의 배수 자리에 놓인다
        at = at.next_multiple_of(n);
        v.push(at);
        at += n;
        most = most.max(n);
    }
    v.push(at.next_multiple_of(most));
    v
}

impl Kernel {
    /// 주소 한 칸의 크기
    pub fn cell(&self) -> u32 {
        if self.long { 8 } else { 4 }
    }
    pub fn pick(&self, at: (u32, u32)) -> u32 {
        if self.long { at.1 } else { at.0 }
    }
    pub fn pick2(&self, short: (u32, u32), long: (u32, u32)) -> (u32, u32) {
        if self.long { long } else { short }
    }
    /// 주소나 손잡이를 프로그램이 볼 값으로 넓힌다.
    pub fn widen(&self, v: u32) -> u64 {
        let (hi, base, size) = self.far;
        match self.long {
            false => v as u64,
            _ if v.wrapping_sub(base) < size => (hi as u64) << 32 | v as u64,
            _ => v as i32 as i64 as u64,
        }
    }
    pub fn cell_bytes(&self, v: u32) -> Vec<u8> {
        self.widen(v).to_le_bytes()[..self.cell() as usize].to_vec()
    }
    /// 모양대로 값들을 늘어놓은 바이트
    pub fn laid(&self, shape: &str, v: &[u32]) -> Vec<u8> {
        let at = spots(shape, self.long);
        let mut b = vec![0; at[v.len().min(shape.len())] as usize];
        b.resize(*at.last().unwrap() as usize, 0);
        for (i, c) in shape.bytes().enumerate().take(v.len()) {
            let w = if c == b'p' { self.widen(v[i]) } else { v[i] as u64 };
            let n = size(c, self.long) as usize;
            b[at[i] as usize..at[i] as usize + n].copy_from_slice(&w.to_le_bytes()[..n]);
        }
        b
    }
}

impl Ctx<'_> {
    pub fn long(&self) -> bool {
        self.k.long
    }
    /// i번째 인자를 통째로. 32비트에서는 4바이트다.
    pub fn a64(&self, i: u32) -> Result<u64, Stop> {
        Ok(self.c.arg64(self.m, i)?)
    }
    /// 8바이트 정수 인자. 32비트에서는 두 칸을 차지하므로, 뒤에 오는 인자의 번호는 `after`로 센다.
    pub fn a8(&self, i: u32) -> Result<u64, Stop> {
        Ok(if self.k.long { self.a64(i)? } else { self.a(i)? as u64 | (self.a(i + 1)? as u64) << 32 })
    }
    /// 32비트에서 센 번호를, 앞에 8바이트 인자가 하나 있을 때의 번호로 바꾼다.
    pub fn after(&self, i: u32) -> u32 {
        if self.k.long { i - 1 } else { i }
    }
    /// 8바이트 값을 돌려준다. 32비트는 EDX:EAX, 64비트는 RAX다.
    pub fn give(&mut self, v: u64) -> R {
        if self.k.long {
            self.wide = Some(v);
        } else {
            self.c.r[EDX] = v >> 32;
        }
        Ok(v as u32)
    }
    /// 한 칸(주소 크기)짜리 값을 그대로 돌려준다.
    pub fn give_cell(&mut self, v: u64) -> R {
        if self.k.long {
            self.wide = Some(v);
        }
        Ok(v as u32)
    }
    /// 메모리에 적힌 주소나 손잡이
    pub fn ptr(&self, a: u32) -> Result<u32, Stop> {
        Ok(self.m.load(a, self.k.cell())? as u32)
    }
    pub fn cell_at(&self, a: u32) -> Result<u64, Stop> {
        Ok(self.m.load(a, self.k.cell())?)
    }
    pub fn put_cell(&mut self, a: u32, v: u64) -> Result<(), Stop> {
        self.put(a, &v.to_le_bytes()[..self.k.cell() as usize], Origin::Other)
    }
    pub fn put_ptr(&mut self, a: u32, v: u32) -> Result<(), Stop> {
        let b = self.k.cell_bytes(v);
        self.put(a, &b, Origin::Other)
    }
    /// 구조체를 모양대로 읽는다. 8바이트 칸은 아래 4바이트만 준다.
    pub fn look(&self, a: u32, shape: &str) -> Result<Vec<u32>, Stop> {
        let at = spots(shape, self.k.long);
        shape.bytes().enumerate().map(|(i, c)| Ok(self.m.load(a.wrapping_add(at[i]), size(c, self.k.long))? as u32)).collect()
    }
    /// 구조체를 모양대로 적고 그 크기를 돌려준다.
    pub fn lay(&mut self, a: u32, shape: &str, v: &[u32]) -> Result<u32, Stop> {
        let b = self.k.laid(shape, v);
        self.put(a, &b, Origin::Other)?;
        Ok(b.len() as u32)
    }
}
