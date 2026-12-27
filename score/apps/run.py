"""공개된 진짜 프로그램이 가짜 PC에서 Wine과 똑같이 도는지 잰다.
쓰는 법: python run.py 받은폴더 [--64 [--new]] [--held|--all] [--save] [이름에 든 글자…]
한 줄 명령 프로그램은 출력, 종료 코드, 남긴 파일이 Wine과 모두 같아야 "돌아감"이다.
네 개 중 하나는 "안 본 문제"로 떼어 두고, 만드는 동안에는 결과를 보지 않는다(--held로만 돈다)."""
import hashlib, json, os, pathlib, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

HERE = pathlib.Path(__file__).resolve().parent
ZH = HERE / "../../core/target/release/zh"
flags = [a for a in sys.argv[2:] if a.startswith("--")]
want = [a for a in sys.argv[2:] if not a.startswith("--")]
APPS = pathlib.Path(sys.argv[1]).resolve()
W64 = "--64" in flags
NEW = "--new" in flags # 64비트의 "처음 보는" 묶음은 해시로 떼지 않고 파일이 따로 있다
PREFIX = pathlib.Path(os.environ.get("WINEPREFIX", "/tmp/zh-wine64" if W64 else "/tmp/zh-wine"))
LIMIT = 3_000_000_000
STEPS = 60  # 초

def held(path):
    return hashlib.sha1(path.encode()).digest()[0] % 4 == 0

def cases():
    for l in (HERE / ("cases64-new.txt" if NEW else "cases64.txt" if W64 else "cases.txt")).read_text().splitlines():
        if l and l[0] != "#":
            p, args, inp = (x.strip() for x in l.split("|", 1)[:1] + l.split("|", 1)[1].rsplit("|", 1))
            if W64 or held(p) == ("--held" in flags) or "--all" in flags:
                if not want or any(w in p for w in want):
                    yield p, args, inp

def split(s):  # 윈도우식 명령줄 나누기
    out, cur, q, any_, i = [], "", False, False, 0
    while i < len(s):
        c = s[i]
        if c == "\\" and i + 1 < len(s) and s[i + 1] == '"':
            cur += '"'; i += 1
        elif c == '"':
            q = not q; any_ = True
        elif c == " " and not q:
            if cur or any_: out.append(cur)
            cur, any_ = "", False
        else:
            cur += c
        i += 1
    return out + [cur] if cur or any_ else out

def tree(d):
    return {str(f.relative_to(d)).lower(): hashlib.sha256(f.read_bytes()).hexdigest() if f.is_file() else "폴더" for f in sorted(d.rglob("*"))}

def wine(exe, args, inp):
    key = hashlib.sha256(json.dumps(["kst", str(exe), args, inp, tree(HERE / "in")]).encode()).hexdigest()[:20]
    save = APPS / "wine" / (key + ".json")
    if save.exists():
        return json.loads(save.read_text())
    # 같은 경로(C:\t, C:\app)가 되도록 명령마다 새 방에서 돌린다.
    root = pathlib.Path(tempfile.mkdtemp(dir=PREFIX / "drive_c"))
    shutil.copytree(HERE / "in", root / "t"); shutil.copytree(exe.parent, root / "app")
    env = dict(HOME=os.environ["HOME"], PATH=os.environ["PATH"], LANG="C.UTF-8", TZ="KST-9", WINEDEBUG="-all", WINEPREFIX=str(PREFIX), WINEDLLOVERRIDES="winedbg.exe=d")
    data = (HERE / "in" / inp).read_bytes() if inp else b""
    try:
        r = subprocess.run(["wine", f"C:\\{root.name}\\app\\{exe.name}", *split(args)], cwd=root / "t", env=env, input=data, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
        text = b"".join(l for l in r.stdout.splitlines(True) if not l.startswith(b"wine client error:")) # Wine 자신이 끝날 때 뱉는 말
        out = dict(code=r.returncode, out=text.replace(root.name.encode() + b"\\", b"").decode("latin1"), files=tree(root / "t"))
    except subprocess.TimeoutExpired:
        out = dict(code=None, out="", files={})
    shutil.rmtree(root)
    save.parent.mkdir(exist_ok=True); save.write_text(json.dumps(out))
    return out

def ours(exe, args, inp):
    d = pathlib.Path(tempfile.mkdtemp())
    data = str(HERE / "in" / inp) if inp else "-"
    cmd = [str(ZH), "app", str(exe), str(HERE / "in"), str(d), data, str(LIMIT), args]
    try:
        r = subprocess.run(cmd, capture_output=True, timeout=STEPS)
        out = dict(code=r.returncode, out=r.stdout.decode("latin1"), files=tree(d), note=r.stderr.decode()[-300:].strip())
    except subprocess.TimeoutExpired:
        out = dict(code=None, out="", files={}, note="60초 안에 끝나지 않음")
    shutil.rmtree(d)
    return out

def one(c):
    p, args, inp = c
    exe = next(APPS.glob("x/" + p.replace("[", "[[]")))
    w, z = wine(exe, args, inp), ours(exe, args, inp)
    bad = [k for k in ("code", "out", "files") if w[k] != z[k]]
    return dict(app=p, args=args, ok=not bad, why=z["note"], bad=bad, wine=w, ours=z)

def main():
    env = dict(HOME=os.environ["HOME"], PATH=os.environ["PATH"], LANG="C.UTF-8", TZ="KST-9", WINEDEBUG="-all", WINEPREFIX=str(PREFIX))
    subprocess.run(["wine", "cmd", "/c", "exit"], env=env, capture_output=True)
    with ThreadPoolExecutor(4) as ex:
        res = list(ex.map(one, cases()))
    good = sum(r["ok"] for r in res)
    if "--held" not in flags or "--show" in flags:
        for r in res:
            if not r["ok"]:
                print("✗", r["app"], r["bad"], r["why"][:230])
                if want:
                    for k in ("wine", "ours"):
                        print(f"--- {k} {r[k]['code']}\n{r[k]['out'][:1500]}")
                    a, b = r["wine"]["files"], r["ours"]["files"]
                    print({f: (a.get(f, "없음")[:8], b.get(f, "없음")[:8]) for f in a.keys() | b.keys() if a.get(f) != b.get(f)})
    for r in res:
        if r["wine"]["code"] in (None, 5, 53):
            print("? Wine에서도 안 도는 문제:", r["app"])
    print(f"{good} / {len(res)}")
    if "--save" in flags:
        name = ("held" if "--held" in flags else "new" if NEW else "apps") + ("64" if W64 else "")
        if NEW: name += "-now" # 처음 돌린 점수(new64.json)는 다시 적지 않는다
        (HERE / f"../../results/{name}.json").write_text(json.dumps([dict(app=r["app"], args=r["args"], ok=r["ok"], why="" if r["ok"] else r["why"]) for r in res], ensure_ascii=False, indent=1) + "\n")

main()
