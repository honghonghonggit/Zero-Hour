"""공개된 64비트 윈도우 프로그램을 받아 푼다. 프로그램 자체는 저장소에 싣지 않고 주소와 지문(sha256)만 둔다.
conda 꾸러미에서 cases64.txt에 적힌 exe와, 그 exe가 부르는 DLL만 골라 프로그램마다 한 폴더로 모은다.
쓰는 법: python -I fetch64.py 받을폴더 [--pin 꾸러미 주소…]   (--pin은 주소와 지문을 새로 적는다)
필요: unzip, zstd, tar"""
import hashlib, json, pathlib, shutil, struct, subprocess, sys, zipfile
from concurrent.futures import ThreadPoolExecutor

HERE = pathlib.Path(__file__).resolve().parent
PINS = HERE / "sha256-64.json"
# 윈도우에 들어 있는 것. 나머지는 프로그램과 함께 다니는 DLL이라 옆에 두어야 한다.
SYSTEM = ("api-ms-", "ext-ms-", "ucrtbase")

def needs(path):
    """PE가 이름으로 부르는 DLL들(늦게 부르는 것까지)"""
    b = path.read_bytes(); pe = struct.unpack_from("<I", b, 60)[0]
    n, opt = struct.unpack_from("<H", b, pe + 6)[0], struct.unpack_from("<H", b, pe + 20)[0]
    dirs = pe + 24 + (112 if struct.unpack_from("<H", b, pe + 24)[0] == 0x20B else 96)
    secs = [struct.unpack_from("<IIII", b, pe + 24 + opt + 40 * i + 8) for i in range(n)]
    at = lambda rva: next((rva - v + p for vs, v, rs, p in secs if v <= rva < v + max(vs, rs)), None)
    out = []
    for slot, step, name in ((1, 20, 12), (13, 32, 4)):
        p = at(struct.unpack_from("<I", b, dirs + 8 * slot)[0])
        while p:
            rva = struct.unpack_from("<I", b, p + name)[0]
            if not rva: break
            o = at(rva); out.append(b[o:b.index(b"\0", o)].decode().lower()); p += step
    return out

def get(root, url, want):
    f = root / "dl" / url.rsplit("/", 1)[1]; env = root / "env"; mark = f.with_name(f.name + ".done")
    if mark.exists(): return url, mark.read_text()
    subprocess.run(["curl", "-sSfL", "--retry", "3", "-m", "600", "-o", f, url.replace("!", "%21")], check=True)
    got = hashlib.sha256(f.read_bytes()).hexdigest()
    if want and got != want: sys.exit(f"지문이 다르다: {url}")
    if f.suffix == ".conda":
        t = f.with_suffix(".d"); subprocess.run(["unzip", "-qo", f, "-d", t], check=True)
        subprocess.run(["tar", "--zstd", "-xf", next(t.glob("pkg-*.tar.zst")), "-C", env, "--no-same-owner"], check=True); shutil.rmtree(t)
    else:
        subprocess.run(["tar", "xjf", f, "-C", env, "--no-same-owner"], check=True)
    f.unlink(); mark.write_text(got)
    return url, got

def lay(root):
    env = root / "env"; where = {}
    for d in (env, env / "Library/bin", env / "Scripts", env / "bin"):
        for f in d.iterdir():
            if f.suffix.lower() in (".exe", ".dll"): where.setdefault(f.name.lower(), f)
    for p in sorted({l.split("|")[0].strip() for f in ("cases64.txt", "cases64-new.txt") for l in (HERE / f).read_text().splitlines() if l and l[0] != "#"}):
        to = root / "x" / p; to.parent.mkdir(parents=True, exist_ok=True)
        if to.exists(): continue
        todo, seen = [to.name.lower()], set()
        while todo:
            n = todo.pop()
            if n in seen or n not in where or n.startswith(SYSTEM): continue
            seen.add(n); shutil.copy(where[n], to.parent / where[n].name); todo += needs(where[n])
        if n := next(env.glob("python3??.dll"), None) if to.name == "python.exe" else None: # 파이썬은 표준 라이브러리까지 있어야 켜진다
            with zipfile.ZipFile(to.parent / (n.stem + ".zip"), "w", zipfile.ZIP_STORED) as z:
                for f in sorted((env / "lib/python").rglob("*.py")):
                    r = f.relative_to(env / "lib/python")
                    if r.parts[0] not in ("test", "site-packages", "idlelib", "tkinter", "ensurepip", "lib2to3"): z.write(f, r)
            (to.parent / (n.stem + "._pth")).write_text(n.stem + ".zip\n.\n")

def main():
    root = pathlib.Path(sys.argv[1]).resolve()
    for d in ("dl", "env", "x"): (root / d).mkdir(parents=True, exist_ok=True)
    pin = "--pin" in sys.argv
    urls = {u: None for u in sys.argv[3:]} if pin else json.loads(PINS.read_text())
    with ThreadPoolExecutor(8) as ex: got = dict(ex.map(lambda u: get(root, u, urls[u]), urls))
    if pin: PINS.write_text(json.dumps(dict(sorted(got.items())), indent=1) + "\n")
    lay(root)

main()
