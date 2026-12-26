"""OpenGL 장면들을 가짜 PC와 Wine(Mesa의 소프트웨어 그림)에서 그려 점마다 견준다. 쓰는 법: python3 score/gl/run.py [결과.json]
점을 칠하는 규칙은 구현마다 조금씩 달라도 되게 정해져 있어서, 색이 열여섯 단계 넘게 다른 점의 비율을 잰다."""
import json, os, pathlib, subprocess, sys, tempfile

here = pathlib.Path(__file__).resolve().parent
root = here.parent.parent
N = 128


def scenes(b):
    size = 32 + N * N * 4
    return {b[i : i + 32].rstrip(b"\0").decode(): b[i + 32 : i + size] for i in range(0, len(b) - size + 1, size)}


def far(a, b, limit):
    return sum(max(abs(a[i + k] - b[i + k]) for k in range(3)) > limit for i in range(0, len(a), 4))


def main():
    out = pathlib.Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else None
    t = pathlib.Path(os.environ.get("KEEP") or tempfile.mkdtemp())
    exe = t / "scenes.exe"
    subprocess.run(["i686-w64-mingw32-gcc", "-O2", "-w", str(here / "scenes.c"), "-o", str(exe), "-lopengl32", "-lglu32", "-lgdi32"], check=True)
    work = t / "work"
    work.mkdir(exist_ok=True)
    env = {"HOME": os.environ["HOME"], "PATH": os.environ["PATH"], "LANG": "C.UTF-8", "WINEDEBUG": "-all", "WINEPREFIX": "/tmp/zh-wine", "LIBGL_ALWAYS_SOFTWARE": "1"}
    w = subprocess.run(["xvfb-run", "-a", "-s", "-screen 0 1024x768x24 +extension GLX", "wine", str(exe), "wine.raw"], cwd=t, env=env, capture_output=True, timeout=120)
    z = subprocess.run([str(root / "core/target/release/zh"), "app", str(exe), str(work), str(t / "out"), "/dev/null", "4000000000", "zh.raw"], cwd=t, capture_output=True, timeout=120)
    got = next((t / "out").rglob("zh.raw"))
    a, b = scenes((t / "wine.raw").read_bytes()), scenes(got.read_bytes())
    rows = {n: round(100 * far(a[n], b[n], 16) / N / N, 2) if n in b else None for n in a}
    lines = [[l for l in p.stdout.decode(errors="replace").splitlines() if not l.startswith("X connection")] for p in (w, z)]
    same = lines[0] == lines[1]
    for n, v in rows.items():
        print(f"{n:24} {'없음' if v is None else f'{v:5.2f}%'}")
    if not same:
        for i in range(max(map(len, lines))):
            p, q = (l[i] if i < len(l) else "(없음)" for l in lines)
            if p != q:
                print(f"Wine: {p[:300]}\n가짜: {q[:300]}")
    r = {"장면": len(a), "1% 안쪽": sum(v is not None and v <= 1 for v in rows.values()), "물어본 답이 같음": same, "Wine 그림": (t / "who.txt").read_text(), "다른 점(%)": rows}
    print(r["1% 안쪽"], "/", r["장면"])
    if out:
        out.write_text(json.dumps(r, ensure_ascii=False, indent=1) + "\n")


main()
