"""shell32.dll에 들어갈 아이콘을 그린다. 번호는 윈도우의 것과 같아야 프로그램이 찾아 쓴다. 필요: python -m pip install pillow"""
import pathlib
from PIL import Image, ImageDraw

OUT = pathlib.Path(__file__).parent.parent / "guest" / "icons"
OUT.mkdir(exist_ok=True)
Z = 8  # 크게 그려서 줄인다


class Pen:
    """32칸짜리 종이에 그린다"""

    def __init__(self):
        self.im = Image.new("RGBA", (32 * Z, 32 * Z))
        self.d = ImageDraw.Draw(self.im)

    def box(self, x0, y0, x1, y1, fill, line=None, r=2.0, w=1.0):
        self.d.rounded_rectangle([x0 * Z, y0 * Z, x1 * Z - 1, y1 * Z - 1], r * Z, fill, line, int(w * Z) if line else 0)

    def dot(self, x, y, r, fill, line=None, w=1.0):
        self.d.ellipse([(x - r) * Z, (y - r) * Z, (x + r) * Z, (y + r) * Z], fill, line, int(w * Z) if line else 0)

    def poly(self, pts, fill):
        self.d.polygon([(x * Z, y * Z) for x, y in pts], fill)

    def line(self, pts, fill, w=2.0):
        self.d.line([(x * Z, y * Z) for x, y in pts], fill, int(w * Z), "curve")


PAPER, EDGE, INK, BLUE, GOLD, DARK, GRAY, GREEN, RED = "#ffffff", "#8c97a8", "#c3cad6", "#3b74e0", "#f5c451", "#dba22b", "#dfe3ea", "#35a853", "#e0483c"


def sheet(p):
    p.box(6, 2, 26, 30, PAPER, EDGE, 2.5, 1.4)


def document(p):
    sheet(p)
    for y in (9, 14, 19, 24):
        p.box(10, y - 1, 22 if y < 24 else 17, y + 1, INK, r=1)


def app(p):
    p.box(3, 5, 29, 27, PAPER, EDGE, 3, 1.4)
    p.box(3, 5, 29, 12, BLUE, r=3)
    p.box(3, 9, 29, 12, BLUE, r=0)


def folder(p):
    p.box(2, 6, 14, 14, DARK, r=2)
    p.box(2, 9, 30, 27, GOLD, r=2.5)
    p.box(2, 9, 30, 11.5, "#ffd980", r=1.2)


def opened(p):
    p.box(2, 6, 14, 14, DARK, r=2)
    p.box(2, 9, 27, 27, DARK, r=2.5)
    p.poly([(7, 14), (31, 14), (26, 27), (2, 27)], GOLD)


def drive(p, light=GREEN):
    p.box(2, 11, 30, 23, GRAY, EDGE, 3, 1.4)
    p.box(6, 16, 18, 18, EDGE, r=1)
    p.dot(25, 17, 1.8, light)


def computer(p):
    p.box(3, 4, 29, 23, "#33415c", r=2.5)
    p.box(5.5, 6.5, 26.5, 20.5, "#6ea3f7", r=1)
    p.box(13, 23, 19, 26, EDGE, r=0)
    p.box(9, 26, 23, 28.5, EDGE, r=1.2)


def globe(p):
    p.dot(16, 16, 13, "#5b93f2", "#2f62c4", 1.5)
    for r in (5.5, 13):
        p.d.ellipse([(16 - r) * Z, 3 * Z, (16 + r) * Z, 29 * Z], None, "#dce8ff", int(1.3 * Z))
    p.line([(3.5, 16), (28.5, 16)], "#dce8ff", 1.3)


def network(p):
    p.line([(16, 12), (16, 18), (8, 18), (8, 22)], EDGE, 1.8)
    p.line([(16, 18), (24, 18), (24, 22)], EDGE, 1.8)
    p.box(10, 3, 22, 13, BLUE, r=2)
    p.box(3, 21, 13, 29, "#6ea3f7", r=2)
    p.box(19, 21, 29, 29, "#6ea3f7", r=2)


def printer(p):
    p.box(8, 3, 24, 14, PAPER, EDGE, 1, 1.4)
    p.box(3, 11, 29, 23, "#6b7a94", r=3)
    p.box(8, 18, 24, 29, PAPER, EDGE, 1, 1.4)


def glass(p):
    p.line([(20, 20), (28, 28)], "#6b7a94", 4)
    p.dot(13, 13, 10, "#d8e8ff", BLUE, 2.4)


def help_(p):
    p.dot(16, 16, 13, BLUE)
    p.d.arc([11 * Z, 7 * Z, 21 * Z, 17 * Z], 180, 90, "white", int(3 * Z))
    p.line([(16, 16), (16, 20)], "white", 3)
    p.dot(16, 24, 1.8, "white")


def run(p):
    app(p)
    p.poly([(13, 15), (21, 19.5), (13, 24)], GREEN)


def power(p):
    p.box(3, 3, 29, 29, RED, r=6)
    p.d.arc([9 * Z, 9 * Z, 23 * Z, 23 * Z], -50, 230, "white", int(2.6 * Z))
    p.line([(16, 7), (16, 15)], "white", 2.6)


def gear(p):
    import math
    for i in range(8):
        a = i * math.pi / 4
        p.line([(16 + 7 * math.cos(a), 16 + 7 * math.sin(a)), (16 + 13 * math.cos(a), 16 + 13 * math.sin(a))], "#6b7a94", 5)
    p.dot(16, 16, 9.5, "#6b7a94")
    p.dot(16, 16, 4, PAPER)


def bin_(p, full=False):
    if full:
        p.box(10, 3, 20, 12, PAPER, EDGE, 1, 1.2)
    p.poly([(6, 10), (26, 10), (23, 29), (9, 29)], "#9fb4d6")
    p.box(4, 7, 28, 11, "#7d93b8", r=1.5)


def star(p):
    import math
    v = [(16 + (13 if i % 2 == 0 else 5.6) * math.sin(i * math.pi / 5), 17 - (13 if i % 2 == 0 else 5.6) * math.cos(i * math.pi / 5)) for i in range(10)]
    p.poly(v, "#f7b928")


def lock(p):
    p.d.arc([9 * Z, 3 * Z, 23 * Z, 21 * Z], 180, 0, "#6b7a94", int(3 * Z))
    p.box(5, 13, 27, 29, GOLD, r=3)
    p.dot(16, 20, 2.4, "#7a5a12")


def warn(p):
    p.poly([(16, 3), (30, 28), (2, 28)], "#f7b928")
    p.line([(16, 12), (16, 19)], "#4a3706", 3)
    p.dot(16, 24, 1.8, "#4a3706")


def font(p):
    sheet(p)
    p.line([(10.5, 24), (16, 9), (21.5, 24)], BLUE, 2.6)
    p.line([(12.5, 19), (19.5, 19)], BLUE, 2.4)


ICONS = {1: document, 2: run, 3: app, 4: folder, 5: opened, 6: drive, 7: drive, 8: drive, 9: drive, 10: lambda p: drive(p, BLUE), 11: lambda p: drive(p, RED), 12: lambda p: drive(p, GOLD), 13: globe, 14: globe, 15: network, 16: computer, 17: printer, 18: network, 19: network,
         20: folder, 21: document, 22: gear, 23: glass, 24: help_, 25: run, 27: power, 28: power, 32: bin_, 33: lambda p: bin_(p, True), 34: opened, 35: computer, 36: folder, 37: folder, 38: font, 39: font, 44: star, 48: lock, 78: warn, 137: gear, 235: folder}

rc = []
done = {}
for n, f in ICONS.items():
    key = f.__name__ if f.__name__ != "<lambda>" else f"{n}"
    if key not in done:
        p = Pen()
        f(p)
        p.im.resize((48, 48), Image.LANCZOS).save(OUT / f"{key.strip('_')}.ico", sizes=[(16, 16), (32, 32), (48, 48)], bitmap_format="bmp")
        done[key] = f"{key.strip('_')}.ico"
    rc.append(f'{n} ICON "icons/{done[key]}"')
(OUT.parent / "shell32.rc").write_text("\n".join(rc) + "\n")
