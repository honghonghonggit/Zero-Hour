"""그림 읽기(core/src/image.rs)를 Pillow와 대조한다. 필요: python -m pip install pillow
색과 담는 방식을 바꿔 가며 만든 그림이 점 하나까지 같은지 본다. JPEG은 되돌리는 계산의 반올림이 달라서, 색 하나의 차이가 평균 1 이하인지 본다."""
import io, json, pathlib, random, subprocess, sys, tempfile
from PIL import Image, ImageDraw

ZH = pathlib.Path(__file__).resolve().parent.parent / "core/target/release/picture"
R = random.Random(7)


def scene(w, h, alpha):
    p = Image.new("RGBA", (w, h))
    d = ImageDraw.Draw(p)
    for y in range(h):
        d.line((0, y, w, y), (y * 255 // h, 90, 255 - y * 200 // h, 255))
    for _ in range(12):
        x, y = R.randrange(w), R.randrange(h)
        d.ellipse((x, y, x + R.randrange(1, w + 1), y + R.randrange(1, h + 1)), tuple(R.randrange(256) for _ in range(3)) + (R.choice([0, 120, 255]) if alpha else 255,))
    return p


def cases():
    for w, h in [(1, 1), (7, 5), (16, 16), (33, 47), (200, 133)]:
        a, b = scene(w, h, True), scene(w, h, False).convert("RGB")
        for lace in (0, 1):
            for name, im in [("RGBA", a), ("RGB", b), ("L", b.convert("L")), ("LA", a.convert("LA")), ("1", b.convert("1")), ("P", b.quantize(200)), ("P4", b.quantize(16)), ("P2", b.quantize(4)), ("I;16", b.convert("L").convert("I;16"))]:
                yield f"PNG {name}", im, dict(format="PNG", **({"bits": int(name[1])} if name in ("P4", "P2") else {})), False
        yield "GIF", b.quantize(200), dict(format="GIF"), False
        yield "GIF 투명", b.quantize(60), dict(format="GIF", transparency=3), False
        yield "GIF 건너뛰기 없음", b.quantize(7), dict(format="GIF", interlace=0), False
        for name, im in [("RGB", b), ("8", b.quantize(256)), ("1", b.convert("1")), ("L", b.convert("L")), ("32", a)]:
            yield f"BMP {name}", im, dict(format="BMP"), False
        for q in (30, 75, 95):
            for sub in (0, 1, 2):
                for prog in (False, True):
                    yield f"JPEG {q}/{sub}/{prog}", b, dict(format="JPEG", quality=q, subsampling=sub, progressive=prog), True
        yield "JPEG 흑백", b.convert("L"), dict(format="JPEG", quality=80), True
        yield "JPEG 끊어 담기", b, dict(format="JPEG", quality=80, restart_marker_blocks=3), True
        yield "JPEG 인쇄용", b.convert("CMYK"), dict(format="JPEG", quality=90), True
        yield "ICO", a.resize((32, 32)), dict(format="ICO", sizes=[(32, 32)]), False


same, bad, seen = 0, [], set()
with tempfile.TemporaryDirectory() as t:
    f, o = pathlib.Path(t, "in"), pathlib.Path(t, "out")
    for name, im, how, near in cases():
        b = io.BytesIO()
        im.save(b, **how)
        f.write_bytes(b.getvalue())
        seen.add(name.split()[0])
        r = subprocess.run([ZH, f, o], capture_output=True, text=True).stdout.split()
        want = Image.open(f)
        want = want.convert("RGBA") if want.mode != "I;16" else Image.merge("RGBA", [want.point(lambda v: v / 256).convert("L")] * 3 + [Image.new("L", want.size, 255)])
        w = want.tobytes()
        ok = r[:2] == [str(im.width), str(im.height)]
        if ok:
            g = o.read_bytes()
            # 완전히 투명한 점은 색이 무엇이든 같은 점이다
            w, g = [b"".join(x[i : i + 4] if x[i + 3] else bytes(4) for i in range(0, len(x), 4)) for x in (w, g)]
            d = sum(abs(x - y) for x, y in zip(w, g)) / len(w)
            ok = d <= 1 if near else w == g
        if ok:
            same += 1
        else:
            bad.append((name, im.size, r, round(d, 2) if r[:1] != ["못"] else None))
    # 망가진 파일을 주어도 죽지 않아야 한다
    crash = 0
    for i in range(600):
        im = scene(24, 24, False).convert("RGB") if i % 2 else scene(24, 24, False).quantize(30)
        b = io.BytesIO()
        im.save(b, format=["PNG", "JPEG", "GIF", "BMP"][i % 4] if i % 4 != 1 else "JPEG", **({"progressive": True} if i % 8 == 1 else {}))
        v = bytearray(b.getvalue())
        for _ in range(R.randrange(1, 8)):
            v[R.randrange(len(v))] = R.randrange(256)
        f.write_bytes(v[: R.randrange(len(v) // 2, len(v) + 1)])
        crash += subprocess.run([ZH, f, o], capture_output=True, timeout=20).returncode != 0
for x in bad[:20]:
    print("다름:", *x, file=sys.stderr)
print(json.dumps(dict(형식=sorted(seen), 같음=same, 다름=len(bad), 망가진_파일=600, 죽음=crash), ensure_ascii=False))
sys.exit(bool(bad or crash))
