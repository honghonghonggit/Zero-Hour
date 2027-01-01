#!/usr/bin/env python3
"""chartab.h를 만든다.  python3 guest/script/chartab.py > guest/script/chartab.h"""
import unicodedata as u
C = [chr(i) for i in range(0x10000)]
def runs(f):
    out = []
    for i, c in enumerate(C):
        if f(c):
            if out and out[-1][1] == i - 1: out[-1][1] = i
            else: out.append([i, i])
    return out
def maps(f):
    out = []
    for i, c in enumerate(C):
        t = f(c)
        if 0xd800 <= i < 0xe000 or len(t) != 1 or t == c or ord(t) > 0xffff: continue
        d = (ord(t) - i) & 0xffff; o = out[-1] if out else None
        if o and o[3] == d and (i - o[1] == o[2] or (o[0] == o[1] and i - o[1] <= 2)): o[2] = i - o[1]; o[1] = i
        else: out.append([i, i, 1, d])
    return out
show = lambda name, k, rows: print(f'static const u16 {name}[][{k}] = {{' + ','.join('{' + ','.join(map(str, r)) + '}' for r in rows) + '};')
print(f'// 만든 것: python unicodedata {u.unidata_version}. 이름에 쓸 수 있는 글자(처음, 이어서)와 대소문자 짝(처음, 끝, 간격, 더할 값)')
show('LETTER', 2, runs(lambda c: u.category(c) in ('Lu', 'Ll', 'Lt', 'Lm', 'Lo', 'Nl')))
show('PART', 2, runs(lambda c: u.category(c) in ('Mn', 'Mc', 'Nd', 'Pc')))
show('UPPER', 4, maps(str.upper)); show('LOWER', 4, maps(str.lower))
show('UPPER_LONG', 4, [[i] + [ord(x) for x in c.upper()] + [0] * (3 - len(c.upper())) for i, c in enumerate(C) if not 0xd800 <= i < 0xe000 and len(c.upper()) > 1])
