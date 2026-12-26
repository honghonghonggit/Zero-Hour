"""글꼴 시험(t_font.c)에 넣을 아주 작은 글꼴 두 개를 만들어 font_data.h로 적는다. 하나는 TrueType, 하나는 CFF 테두리다.
모양은 직접 정한 도형이고, 20픽셀로 그리면 점의 자리가 모두 정수가 되게 했다(다듬기 방식이 달라도 답이 같도록).
필요: python3 -m pip install fonttools.  python3 score/win/make_font.py"""
import io, pathlib
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.t2CharStringPen import T2CharStringPen
from fontTools.pens.ttGlyphPen import TTGlyphPen


def square(p):
    for x, y, w, h in ((100, 0, 500, 700), (200, 100, 300, 500)):  # 안이 빈 네모
        v = [(x, y), (x, y + h), (x + w, y + h), (x + w, y)]
        v = v if w == 500 else v[::-1]
        p.moveTo(v[0]); [p.lineTo(q) for q in v[1:]]; p.closePath()


def leaf(p, cubic):
    p.moveTo((50, -200))
    p.lineTo((50, 400))
    if cubic:
        p.curveTo((250, 400), (450, 200), (450, 0))
        p.curveTo((450, -100), (250, -200), (50, -200))
    else:
        p.qCurveTo((450, 400), (450, 0))
        p.qCurveTo((450, -200), (50, -200))
    p.closePath()


def stairs(p):
    v = [(0, 0), (0, 600), (200, 600), (200, 400), (400, 400), (400, 200), (600, 200), (600, 0)]
    p.moveTo(v[0]); [p.lineTo(q) for q in v[1:]]; p.closePath()


def build(cff):
    names = [".notdef", "space", "A", "B", "C", "hangul"]
    b = FontBuilder(1000, isTTF=not cff)
    b.setupGlyphOrder(names)
    b.setupCharacterMap({32: "space", 65: "A", 66: "B", 67: "C", 0xAC00: "hangul"})
    wide = {".notdef": 500, "space": 300, "A": 700, "B": 550, "C": 650, "hangul": 1000}
    out = {}
    for n in names:
        p = T2CharStringPen(wide[n], None) if cff else TTGlyphPen(None)
        if n in (".notdef", "A", "hangul"):
            square(p)
        elif n == "B":
            leaf(p, cff)
        elif n == "C":
            stairs(p)
        out[n] = p.getCharString() if cff else p.glyph()
    if cff:
        b.setupCFF("ZhTestCff", {}, out, {})
    else:
        b.setupGlyf(out)
    b.setupHorizontalMetrics({n: (wide[n], {"B": 50, "C": 0, "space": 0}.get(n, 100)) for n in names})
    b.setupHorizontalHeader(ascent=800, descent=-200)
    b.setupNameTable(dict(familyName="Zh Test " + ("Cff" if cff else "True"), styleName="Regular", fullName="Zh Test " + ("Cff" if cff else "True"), psName="ZhTest" + ("Cff" if cff else "True")))
    b.setupOS2(sTypoAscender=800, sTypoDescender=-200, usWinAscent=800, usWinDescent=200, xAvgCharWidth=600, ulCodePageRange1=1)
    b.setupPost(isFixedPitch=0, underlinePosition=-100, underlineThickness=50)
    f = io.BytesIO()
    b.font["head"].created = b.font["head"].modified = 3_000_000_000
    b.font.recalcTimestamp = False
    b.save(f)
    return f.getvalue()


text = "// score/win/make_font.py가 만든다. 손으로 고치지 않는다.\n"
for n, c in (("TRUE_FONT", False), ("CFF_FONT", True)):
    d = build(c)
    text += f"static const unsigned char {n}[{len(d)}] = {{\n" + "\n".join(",".join(map(str, d[i:i + 40])) + "," for i in range(0, len(d), 40)) + "\n};\n"
(pathlib.Path(__file__).parent / "font_data.h").write_text(text)
