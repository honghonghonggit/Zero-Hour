//! 암호 기능 가운데 본체가 맡는 것: 난수, RSA 열쇠 한 쌍 만들기, 무엇을 어떤 열쇠로 잠갔는지 적기.
//! 잠그고 푸는 계산은 가짜 PC 안의 bcrypt.dll이 진짜 명령으로 한다. 그래야 되짚을 수 있다.
use super::*;
use crate::apis;
use std::cell::RefCell;
use std::collections::HashMap;

pub const CRYPT: &[Api] = apis! { "kernel32.dll";
    ZhRandom 2 |x| { let (p, n) = (x.a(0)?, x.a(1)?); advapi::random(x, p, n)?; Ok(TRUE) };
    ZhRsa 2 rsa;
    ZhCrypt 5 tell;
};

/// ZhCrypt의 첫 인자가 말하는 것
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Work {
    pub open: bool,
    pub mode: u32,
    pub alg: u32,
    pub key_len: u32,
}
impl Work {
    pub fn new(kind: u32, key_len: u32) -> Self {
        Work { open: kind & 1 == 1, mode: kind >> 4 & 15, alg: kind >> 16, key_len }
    }
    /// 사람이 읽는 이름. 예: AES-256 CBC
    pub fn name(&self) -> String {
        let bits = self.key_len * 8;
        let mode = ["", " CBC", " ECB", " OFB", " CFB", "", " GCM", " CCM"][self.mode as usize & 7];
        match self.alg {
            0x660e..=0x6611 => format!("AES-{bits}{mode}"),
            0x6601 => format!("DES{mode}"),
            0x6603 | 0x6609 => format!("3DES{mode}"),
            0x6602 => format!("RC2{mode}"),
            0x6801 => format!("RC4 {bits}비트"),
            _ => format!("RSA-{bits}"),
        }
    }
    pub fn rsa(&self) -> bool {
        self.alg == 0xa400
    }
}

/// 잠그거나 푼 결과가 data에 막 놓였다. 값은 그대로 두고 "이 자리를 지나갔다"는 흔적만 남긴다.
/// 범인 찾기는 이 흔적에서 열쇠의 자리를 알아내 열쇠를 따로 되짚는다(slice.rs).
fn tell(x: &mut Ctx) -> R {
    let (kind, key, kn, p, n) = (x.a(0)?, x.a(1)?, x.a(2)?, x.a(3)?, x.a(4)?);
    for (a, n) in [(p, n), (key, kn)] {
        x.outs.push(Out { addr: x.m.at(a), len: n, from: Origin::Copy(x.m.at(a)) });
    }
    // 같은 열쇠로 이어서 하는 일은 한 번만 적는다.
    let now = (kind, x.m.read_bytes(key, kn)?);
    if x.k.crypt.as_deref() != Some(&now) {
        let w = Work::new(kind, kn);
        x.event_io("암호", &w.name(), if w.open { "풀기" } else { "잠그기" }.into(), p, n, 0);
        x.k.crypt = Some(std::rc::Rc::new(now));
    }
    Ok(0)
}

thread_local! {
    /// 되감았다 다시 돌리면 같은 열쇠를 또 만들게 된다. 난수의 상태가 같으면 답도 같다.
    static MADE: RefCell<HashMap<(u64, u32), (u64, Vec<u8>)>> = RefCell::default();
}
/// ZhRsa(비트, 놓을 자리): n p q dp dq qi d를 아래 자리부터 놓는다.
fn rsa(x: &mut Ctx) -> R {
    let (bits, p) = (x.a(0)?, x.a(1)?);
    let at = (x.k.rng, bits);
    let (rng, key) = MADE.with_borrow_mut(|m| {
        m.entry(at)
            .or_insert_with(|| {
                let v = pair(bits, x.k);
                (x.k.rng, v)
            })
            .clone()
    });
    x.k.rng = rng;
    x.put(p, &key, Origin::Random)?;
    x.event_io("열쇠", &format!("RSA-{bits}"), "공개 열쇠와 개인 열쇠 한 쌍을 만듦".into(), p, key.len() as u32, 0);
    Ok(TRUE)
}

// ---- 큰 수. 64비트씩, 아래 자리부터 ----
type Big = Vec<u64>;
const E: u64 = 65537;

fn less(a: &[u64], b: &[u64]) -> bool {
    a.iter().rev().cmp(b.iter().rev()).is_lt()
}
fn sub(a: &mut [u64], b: &[u64]) -> bool {
    let mut c = false;
    for (x, y) in a.iter_mut().zip(b) {
        let (v, p) = x.overflowing_sub(*y);
        let (v, q) = v.overflowing_sub(c as u64);
        (*x, c) = (v, p | q);
    }
    c
}
fn mul(a: &[u64], b: &[u64]) -> Big {
    let mut r = vec![0; a.len() + b.len()];
    for (i, x) in a.iter().enumerate() {
        let mut c = 0;
        for (j, y) in b.iter().enumerate() {
            c += *x as u128 * *y as u128 + r[i + j] as u128;
            r[i + j] = c as u64;
            c >>= 64;
        }
        r[i + b.len()] = c as u64;
    }
    r
}
fn small(a: &[u64], d: u64) -> u64 {
    a.iter().rev().fold(0u128, |r, x| (r << 64 | *x as u128) % d as u128) as u64
}
fn rem(a: &[u64], m: &[u64]) -> Big {
    let mut r = vec![0; m.len()];
    for i in (0..64 * a.len()).rev() {
        let over = r[m.len() - 1] >> 63 == 1;
        for j in (1..m.len()).rev() {
            r[j] = r[j] << 1 | r[j - 1] >> 63;
        }
        r[0] = r[0] << 1 | a[i / 64] >> (i % 64) & 1;
        if over || !less(&r, m) {
            sub(&mut r, m);
        }
    }
    r
}
/// a·b/2^(64n) mod m (몽고메리 곱)
fn mont(a: &[u64], b: &[u64], m: &[u64], inv: u64) -> Big {
    let n = m.len();
    let mut t = vec![0u64; n + 2];
    for x in a {
        let mut c = 0u128;
        for j in 0..n {
            c += *x as u128 * b[j] as u128 + t[j] as u128;
            t[j] = c as u64;
            c >>= 64;
        }
        c += t[n] as u128;
        (t[n], t[n + 1]) = (c as u64, (c >> 64) as u64);
        let q = t[0].wrapping_mul(inv);
        let mut c = (q as u128 * m[0] as u128 + t[0] as u128) >> 64;
        for j in 1..n {
            c += q as u128 * m[j] as u128 + t[j] as u128;
            t[j - 1] = c as u64;
            c >>= 64;
        }
        c += t[n] as u128;
        (t[n - 1], t[n]) = (c as u64, t[n + 1] + (c >> 64) as u64);
    }
    if t[n] != 0 || !less(&t[..n], m) {
        sub(&mut t[..n], m);
    }
    t.truncate(n);
    t
}
fn power(x: &[u64], e: &[u64], m: &[u64]) -> Big {
    let mut inv = 1u64;
    (0..6).for_each(|_| inv = inv.wrapping_mul(2u64.wrapping_sub(m[0].wrapping_mul(inv))));
    let inv = inv.wrapping_neg();
    let mut big = vec![0; 2 * m.len() + 1];
    big[2 * m.len()] = 1;
    let sq = rem(&big, m);
    let mut one = vec![0; m.len()];
    one[0] = 1;
    let mut r = mont(&sq, &one, m, inv);
    let x = mont(x, &sq, m, inv);
    for i in (0..64 * e.len()).rev() {
        r = mont(&r, &r, m, inv);
        if e[i / 64] >> (i % 64) & 1 == 1 {
            r = mont(&r, &x, m, inv);
        }
    }
    mont(&r, &one, m, inv)
}
/// E의 역수 mod m. 1 + k·m이 E로 나누어떨어지는 k를 찾는다.
fn inverse(m: &[u64]) -> Big {
    let t = small(m, E);
    // E는 소수이므로 t^(E-2)가 t의 역수다.
    let (mut r, mut b, mut e) = (1u64, t, E - 2);
    while e > 0 {
        if e & 1 == 1 {
            r = r * b % E;
        }
        b = b * b % E;
        e >>= 1;
    }
    let mut v = mul(m, &[E - r]);
    for x in v.iter_mut() {
        *x = x.wrapping_add(1);
        if *x != 0 {
            break;
        }
    }
    let mut left = 0u128;
    for x in v.iter_mut().rev() {
        left = left << 64 | *x as u128;
        *x = (left / E as u128) as u64;
        left %= E as u128;
    }
    v.truncate(m.len());
    v
}
fn prime(bits: u32, k: &mut Kernel) -> Big {
    let few: Vec<u64> = (3..2000).step_by(2).filter(|n| (3..*n).step_by(2).take_while(|d| d * d <= *n).all(|d| n % d != 0)).collect();
    let from = |b: Vec<u8>| -> Big {
        let mut v: Big = b.chunks(8).map(|c| c.iter().rev().fold(0, |r, x| r << 8 | *x as u64)).collect();
        v[0] |= 1;
        v
    };
    loop {
        let mut p = from(k.random(bits as usize / 8));
        // 두 소수를 곱한 것이 꼭 bits의 두 배가 되도록 맨 위 두 비트를 켠다.
        let top = (bits - 1) as usize;
        p[top / 64] |= 1 << (top % 64) | 1 << ((top - 1) % 64);
        let mut less1 = p.clone();
        less1[0] -= 1;
        if few.iter().any(|d| small(&p, *d) == 0) || small(&less1, E) == 0 {
            continue;
        }
        // 밀러와 라빈의 소수 시험
        let s = (0..64 * p.len()).find(|i| less1[i / 64] >> (i % 64) & 1 == 1).unwrap();
        let mut odd = less1.clone();
        for _ in 0..s {
            for i in 0..odd.len() {
                odd[i] = odd[i] >> 1 | odd.get(i + 1).map_or(0, |x| x << 63);
            }
        }
        let mut one = vec![0; p.len()];
        one[0] = 1;
        let good = few[..8].iter().all(|b| {
            let mut a = one.clone();
            a[0] = *b;
            let mut y = power(&a, &odd, &p);
            y == one || (0..s).any(|_| {
                let hit = y == less1;
                y = rem(&mul(&y, &y), &p);
                hit
            })
        });
        if good {
            return p;
        }
    }
}
fn pair(bits: u32, k: &mut Kernel) -> Vec<u8> {
    let (mut p, mut q) = (prime(bits / 2, k), prime(bits / 2, k));
    if less(&p, &q) {
        std::mem::swap(&mut p, &mut q);
    }
    let minus = |v: &Big, n| {
        let mut v = v.clone();
        v[0] -= n;
        v
    };
    let (p1, q1) = (minus(&p, 1), minus(&q, 1));
    let qi = power(&rem(&q, &p), &minus(&p, 2), &p); // p가 소수라서 q^(p-2)가 역수다
    let half = bits as usize / 16;
    let mut out = vec![];
    for (v, n) in [(&mul(&p, &q), 2 * half), (&p, half), (&q, half), (&inverse(&p1), half), (&inverse(&q1), half), (&qi, half), (&inverse(&mul(&p1, &q1)), 2 * half)] {
        out.extend(v.iter().flat_map(|x| x.to_le_bytes()).chain(std::iter::repeat(0)).take(n));
    }
    out
}
