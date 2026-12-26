"""글자 코드표를 만든다: python3 scripts/codepage.py → core/src/text/tables.bin
표는 파이썬이 갖고 있는 것을 쓰고, 표에 없는 글자를 닮은 글자로 바꾸는 규칙(Á → A)은 bestfit.txt에서 읽는다.
bestfit.txt는 Wine의 WideCharToMultiByte에 글자 65,535개를 하나씩 넣어 받아 적은 것이다(코드 글자 바이트).
담는 차례: 한 바이트 코드마다 0x80~0xff의 글자 128개, 949의 두 바이트 글자(126줄 x 190칸), 닮은 글자."""
import pathlib
import struct

TEXT = pathlib.Path(__file__).resolve().parent.parent / "core/src/text"
ONE = [1252, 437, 850, 1250, 1251, 1253, 1254, 1255, 1256, 1257, 1258, 852, 866, 874, 10000, 28591, 28592, 28605]
NAME = {874: "cp874", 10000: "mac_roman", 28591: "latin1", 28592: "iso8859_2", 28605: "iso8859_15"}

# 파이썬 표와 윈도우가 다른 자리. 비어 있는 바이트에는 아무 글자도 아닌 번호(0xf8xx)를 준다
EMPTY = {1253: {0xaa: 0xf8f9, 0xd2: 0xf8fa, 0xff: 0xf8fb}, 1257: {0xa1: 0xf8fc, 0xa5: 0xf8fd}, 10000: {0xbd: 0x2126},
         1255: {0xca: 0x05ba, 0xfb: 0xf894, 0xfc: 0xf895, 0xff: 0xf896, **{0xd9 + i: 0xf88d + i for i in range(7)}},
         874: {**{0xdb + i: 0xf8c1 + i for i in range(4)}, **{0xfc + i: 0xf8c5 + i for i in range(4)}}}


def one(cp, b):
    if b in EMPTY.get(cp, {}):
        return EMPTY[cp][b]
    try:
        return ord(bytes([b]).decode(NAME.get(cp, f"cp{cp}")))
    except (UnicodeDecodeError, TypeError):
        assert b < 0xa0, (cp, hex(b))
        return b  # 0x80~0x9f의 빈자리는 윈도우가 그 번호 그대로 옮긴다


def two(a, b):
    if a in (0xc9, 0xfe) and b > 0xa0:  # 쓰는 사람이 글자를 만들어 넣으라고 비워 둔 두 줄
        return (0xe000 if a == 0xc9 else 0xe05e) + b - 0xa1
    try:
        return ord(bytes([a, b]).decode("cp949"))
    except (UnicodeDecodeError, TypeError):
        return 0


out = [one(cp, b) for cp in ONE for b in range(0x80, 0x100)]
out += [two(a, b) for a in range(0x81, 0xff) for b in range(0x41, 0xff)]
fit = [l.split() for l in (TEXT / "bestfit.txt").read_text().splitlines()]
for cp in (1252, 437, 850, 949):
    rows = [(int(c, 16), int(b[2:] + b[:2] if b[2:] != "00" else "00" + b[:2], 16)) for p, c, b in fit if int(p) == cp]
    out += [len(rows)] + [v for r in rows for v in r]
(TEXT / "tables.bin").write_bytes(struct.pack(f"<{len(out)}H", *out))
print(len(out) * 2, "바이트")
