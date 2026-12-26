"""crypt_tab.h를 만든다. 암호 표를 손으로 베끼지 않고 정의에서 계산한다(DES와 RC2의 표만 표준 문서의 값이다)."""
from math import isqrt, sin
def primes(n):
    v, k = [], 2
    while len(v) < n:
        if all(k % p for p in v): v.append(k)
        k += 1
    return v
def root(p, k, bits):
    """p의 k제곱근에서 소수점 아래 bits비트"""
    n = p << (k * bits)
    if k == 2: r = isqrt(n)
    else:
        r = 1 << (n.bit_length() // 3 + 1)
        while (t := (2 * r + n // (r * r)) // 3) < r: r = t
    return r & (1 << bits) - 1
def mul(a, b):
    r = 0
    while b:
        if b & 1: r ^= a
        a = a << 1 ^ (0x11b if a & 128 else 0); b >>= 1
    return r
inv = [0] + [next(b for b in range(1, 256) if mul(a, b) == 1) for a in range(1, 256)]
sbox = []
for x in inv:
    y = x
    for k in range(1, 5): y ^= (x << k | x >> (8 - k)) & 255
    sbox.append(y ^ 0x63)
isbox = [sbox.index(i) for i in range(256)]
word = lambda *b: b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24
te = [word(mul(s, 2), s, s, mul(s, 3)) for s in sbox]
td = [word(mul(s, 14), mul(s, 9), mul(s, 13), mul(s, 11)) for s in isbox]
P = primes(80)
S = """14 4 13 1 2 15 11 8 3 10 6 12 5 9 0 7 0 15 7 4 14 2 13 1 10 6 12 11 9 5 3 8 4 1 14 8 13 6 2 11 15 12 9 7 3 10 5 0 15 12 8 2 4 9 1 7 5 11 3 14 10 0 6 13
15 1 8 14 6 11 3 4 9 7 2 13 12 0 5 10 3 13 4 7 15 2 8 14 12 0 1 10 6 9 11 5 0 14 7 11 10 4 13 1 5 8 12 6 9 3 2 15 13 8 10 1 3 15 4 2 11 6 7 12 0 5 14 9
10 0 9 14 6 3 15 5 1 13 12 7 11 4 2 8 13 7 0 9 3 4 6 10 2 8 5 14 12 11 15 1 13 6 4 9 8 15 3 0 11 1 2 12 5 10 14 7 1 10 13 0 6 9 8 7 4 15 14 3 11 5 2 12
7 13 14 3 0 6 9 10 1 2 8 5 11 12 4 15 13 8 11 5 6 15 0 3 4 7 2 12 1 10 14 9 10 6 9 0 12 11 7 13 15 1 3 14 5 2 8 4 3 15 0 6 10 1 13 8 9 4 5 11 12 7 2 14
2 12 4 1 7 10 11 6 8 5 3 15 13 0 14 9 14 11 2 12 4 7 13 1 5 0 15 10 3 9 8 6 4 2 1 11 10 13 7 8 15 9 12 5 6 3 0 14 11 8 12 7 1 14 2 13 6 15 0 9 10 4 5 3
12 1 10 15 9 2 6 8 0 13 3 4 14 7 5 11 10 15 4 2 7 12 9 5 6 1 13 14 0 11 3 8 9 14 15 5 2 8 12 3 7 0 4 10 1 13 11 6 4 3 2 12 9 5 15 10 11 14 1 7 6 0 8 13
4 11 2 14 15 0 8 13 3 12 9 7 5 10 6 1 13 0 11 7 4 9 1 10 14 3 5 12 2 15 8 6 1 4 11 13 12 3 7 14 10 15 6 8 0 5 9 2 6 11 13 8 1 4 10 7 9 5 0 15 14 2 3 12
13 2 8 4 6 15 11 1 10 9 3 14 5 0 12 7 1 15 13 8 10 3 7 4 12 5 6 11 0 14 9 2 7 11 4 1 9 12 14 2 0 6 10 13 15 3 5 8 2 1 14 7 4 10 8 13 15 12 9 0 3 5 6 11"""
PP = [16, 7, 20, 21, 29, 12, 28, 17, 1, 15, 23, 26, 5, 18, 31, 10, 2, 8, 24, 14, 32, 27, 3, 9, 19, 13, 30, 6, 22, 11, 4, 25]
sp = []
for i, l in enumerate(S.splitlines()):
    v = list(map(int, l.split()))
    for x in range(64):
        r = (x >> 5 & 1) * 2 + (x & 1); c = x >> 1 & 15
        w = v[r * 16 + c] << (28 - 4 * i)
        sp.append(sum((w >> (32 - b) & 1) << (31 - k) for k, b in enumerate(PP)))
PC1 = [57, 49, 41, 33, 25, 17, 9, 1, 58, 50, 42, 34, 26, 18, 10, 2, 59, 51, 43, 35, 27, 19, 11, 3, 60, 52, 44, 36, 63, 55, 47, 39, 31, 23, 15, 7, 62, 54, 46, 38, 30, 22, 14, 6, 61, 53, 45, 37, 29, 21, 13, 5, 28, 20, 12, 4]
PC2 = [14, 17, 11, 24, 1, 5, 3, 28, 15, 6, 21, 10, 23, 19, 12, 4, 26, 8, 16, 7, 27, 20, 13, 2, 41, 52, 31, 37, 47, 55, 30, 40, 51, 45, 33, 48, 44, 49, 39, 56, 34, 53, 46, 42, 50, 36, 29, 32]
PI = "d978f9c419ddb5ed28e9fd794aa0d89dc67e37832b76538e624c6488448bfba2179a59f587b34f1361456d8d09817d32bd8f40eb86b77b0bf09521225c6b4e8254d66593ce60b21c7356c014a78cf1dc1275ca1f3bbee4d1423dd430a33cb6266fbf0eda4669075727f21d9bbc944303f811c7f690ef3ee706c3d52fc8661ed708e8eade8052eef784aa72ac354d6a2a961ad2715a1549744b9fd05e0418a4ecc2e0416e0f51cbcc2491af50a1f47039997c3a8523b8b47afc02365b255597312d5dfa98e38a92ae05df2910676cbac9d300e6cfe19ea82c6316013f58e289a90d38341bab33ffb0bb480c5fb9b1cd2ec5f3db47e5a59c770aa62068fe7fc1ad"  # RFC 2268
def show(t, name, v, f):
    print(f"static const {t} {name}[{len(v)}] = {{" + ", ".join(f.format(x) for x in v) + "};")
print("// guest/crypt_tab.py가 만든 표. 직접 고치지 않는다.")
show("u8", "SBOX", sbox, "{}"); show("u8", "INV", isbox, "{}"); show("u32", "TE", te, "{:#x}"); show("u32", "TD", td, "{:#x}")
show("u32", "K256", [root(p, 3, 32) for p in P[:64]], "{:#x}"); show("u64", "K512", [root(p, 3, 64) for p in P], "{:#x}ull")
show("u32", "H256", [root(p, 2, 32) for p in P[:8]], "{:#x}"); show("u64", "H512", [root(p, 2, 64) for p in P[:8]], "{:#x}ull"); show("u64", "H384", [root(p, 2, 64) for p in P[8:16]], "{:#x}ull")
show("u32", "K5", [int(abs(sin(i + 1)) * 2**32) for i in range(64)], "{:#x}")
show("u32", "SP", sp, "{:#x}"); show("u8", "PITAB", list(bytes.fromhex(PI)), "{}"); show("u8", "PC1", PC1, "{}"); show("u8", "PC2", PC2, "{}")
