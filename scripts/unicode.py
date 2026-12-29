#!/usr/bin/env python3
"""글자의 종류(대문자, 숫자, 문장 부호...)와 숫자 값을 모아 core/assets/unicode.bin을 만든다. char.IsLetter 따위가 쓴다.

모양: 구간 수(2바이트), 구간마다 (시작, 종류), 그 뒤에 값이 있는 글자마다 (글자, 실수). 종류의 번호는 .NET의 UnicodeCategory와 같다."""
import pathlib
import struct
import unicodedata as u

KINDS = 'Lu Ll Lt Lm Lo Mn Mc Me Nd Nl No Zs Zl Zp Cc Cf Cs Co Pc Pd Ps Pe Pi Pf Po Sm Sc Sk So Cn'.split()
runs, last = [], None
for c in range(0x10000):
    k = KINDS.index(u.category(chr(c)))
    if k != last:
        runs.append((c, k))
        last = k
# 한자는 뺀다. .NET도 한자의 값은 모른다고 답한다
values = [(c, u.numeric(chr(c))) for c in range(0x10000) if u.numeric(chr(c), None) is not None and not 0x3400 <= c < 0xa000 and not 0xf900 <= c < 0xfb00]
b = struct.pack('<H', len(runs)) + b''.join(struct.pack('<HB', *r) for r in runs) + b''.join(struct.pack('<Hd', *v) for v in values)
(pathlib.Path(__file__).parent.parent / 'core/assets/unicode.bin').write_bytes(b)

# 글자를 풀고 합치는 표(string.Normalize): core/assets/normal.bin
# 푼 글자 수, (글자, 풀이의 시작, 길이, 호환 풀이인가)마다 8바이트, 결합 순서 수, (글자 | 순서 << 24), 합치기 수, (앞, 뒤, 합친 것), 풀이들(UTF-32)
dec, pool, ccc, comp = [], [], [], []
for c in range(0x110000):
    if 0xac00 <= c < 0xd7a4 or 0xd800 <= c < 0xe000:
        continue
    s = chr(c)
    nfd, nfkd = u.normalize('NFD', s), u.normalize('NFKD', s)
    for compat, d in ((0, nfd), (1, nfkd)):
        if d != s and not (compat and nfkd == nfd):
            dec.append((c, len(pool), len(d) | compat << 7))
            pool += map(ord, d)
    if u.combining(s):
        ccc.append(c | u.combining(s) << 24)
    one = u.decomposition(s)
    if one and one[0] != '<' and ' ' in one and u.normalize('NFC', s) == s:
        a, b = (int(x, 16) for x in one.split())
        comp.append((a, b, c))
b = struct.pack('<I', len(dec)) + b''.join(struct.pack('<IHBx', *d) for d in dec)
b += struct.pack('<I', len(ccc)) + b''.join(struct.pack('<I', c) for c in ccc)
b += struct.pack('<I', len(comp)) + b''.join(struct.pack('<III', *c) for c in sorted(comp))
b += b''.join(struct.pack('<I', c) for c in pool)
(pathlib.Path(__file__).parent.parent / 'core/assets/normal.bin').write_bytes(b)
