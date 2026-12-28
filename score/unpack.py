"""포장(압축)된 프로그램이 스스로 풀리는 순간을 제대로 잡는지 본다.
가: 우리 견본을 UPX로 여러 방식으로 압축해, 잡은 순간의 코드가 원본과 한 바이트까지 같은지, 범인 찾기 답이 압축 전과 같은지 본다.
나: 받아 둔 공개 프로그램마다 UPX에게 "네가 압축한 것인가"를 묻고, 가짜 PC가 풀렸다고 한 것과 견준다(놓침과 누명).
필요: upx-ucl. python3 -I score/unpack.py [받아 둔 폴더…]   # BITS=64를 주면 64비트 견본으로 재고 unpack64.json에 적는다"""
import concurrent.futures as cf, json, os, pathlib, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
BIN = ROOT / "core/target/release"
LONG = os.environ.get("BITS") == "64"
T = pathlib.Path(tempfile.mkdtemp())
WAYS = {"nrv2b": ["--nrv2b"], "nrv2d": ["--nrv2d"], "nrv2e": ["--nrv2e"], "lzma": ["--lzma"], "best": ["--best"], "빠르게": ["-1"]}


def out(*a, **k):
    return subprocess.run([str(x) for x in a], capture_output=True, text=True, errors="replace", timeout=300, **k)


def verdicts(exe):
    """범인 찾기의 답에서 압축하면 달라지는 것이 당연한 명령 번호를 뺀 것. 박힌 값이 있던 자리는 풀린 뒤의 주소라 그대로여야 한다"""
    d = json.loads(out(BIN / "judge", exe).stdout)
    return [(w["path"], w["len"], w["verdict"], w["mixed"], w["indirect"], w["mix"] and (w["mix"]["eip"], w["mix"]["func"], w["mix"]["text"]), sorted((s["kind"], s["path"], s["api"]) for s in w["sources"])) for w in d["writes"] + d["sent"]]


def ours(job):
    name, way, build = job
    old, new = T / f"{name}.exe", T / f"{name}-{way}.exe"
    subprocess.run(["upx", "-qqq", *WAYS[way], "-o", new, old], check=True, capture_output=True)
    r = json.loads(out(BIN / "unpack", old, new).stdout.splitlines()[-1])
    r["ok"] = r["found"] > 0 and r["start"] and r["code"] == r["same"] and r["back"]
    r["culprit"] = verdicts(old) == verdicts(new)
    return dict(견본=name, 방식=way, **r)


def wide(exe):
    """64비트 exe인가"""
    b = exe.read_bytes()[:4096]
    return b[(at := int.from_bytes(b[60:64], "little")) + 4 : at + 6] == b"\x64\x86"


def theirs(exe):
    exe = pathlib.Path(exe)
    packed = out("upx", "-qqq", "-t", exe).returncode == 0
    r = out(BIN / "zh", "gui", exe, T / "wait.txt", T / "x", env={**os.environ, "ZH_FRESH": "1"})
    if "[풀림]" not in r.stderr and "명령" not in r.stderr:
        return None  # .NET이거나 폴더에 섞인 다른 종류라 켜지지 않는다
    hits = [l.split(" ", 4) for l in r.stderr.splitlines() if l.startswith("[풀림]")]
    return dict(이름=exe.name, UPX=packed, 풀림=any(h[4] != "메모리" for h in hits), 메모리=any(h[4] == "메모리" for h in hits))


if __name__ == "__main__":
    (T / "wait.txt").write_text("wait 20000\n")
    cc = ("x86_64" if LONG else "i686") + "-w64-mingw32-gcc -Os -s -w -mwindows -finput-charset=UTF-8 -Wl,--no-insert-timestamp"
    cc = cc.split()
    S = ROOT / "samples"
    builds = {"잠그는 견본": ["locker.c"], "시계 열쇠": ["-DKEY=1", "-DCIPHER=2", "locker.c"], "복사 견본": ["backup.c"], "윈도우 암호": ["-DWRAP", "winlock.c", "-lbcrypt"], "보내는 견본": ["-DSTORY", "-DWAY=1", "-DWRAP=2", "courier.c", "-lws2_32", "-lwininet"]}
    for n, b in builds.items():
        subprocess.run([*cc, *[str(S / x) if x.endswith(".c") else x for x in b], "-o", T / f"{n}.exe", "-ladvapi32"], check=True)
    with cf.ThreadPoolExecutor(os.cpu_count()) as ex:
        a = list(ex.map(ours, [(n, w, b) for n, b in builds.items() for w in WAYS]))
        b = []
        if len(sys.argv) > 1:
            seen, exes = set(), []
            for p in sorted(p for a in sys.argv[1:] for p in pathlib.Path(a).resolve().rglob("*")):
                if p.suffix.lower() == ".exe" and p.is_file() and wide(p) == LONG and (h := (p.name.lower(), p.stat().st_size)) not in seen:
                    seen.add(h)
                    exes.append(p)
            b = [r for r in ex.map(theirs, exes) if r]
    miss = [r["이름"] for r in b if r["UPX"] and not r["풀림"]]
    extra = [r["이름"] for r in b if r["풀림"] and not r["UPX"]]
    d = dict(견본=a, 공개=dict(전체=len(b), UPX=sum(r["UPX"] for r in b), 놓침=miss, UPX가아닌데풀림=extra, 메모리에만든코드=[r["이름"] for r in b if r["메모리"]]))
    (ROOT / f"results/unpack{'64' * LONG}.json").write_text(json.dumps(d, ensure_ascii=False, indent=1))
    print("견본", sum(r["ok"] for r in a), "/", len(a), "범인 같음", sum(r["culprit"] for r in a), d["공개"])
