"""창 프로그램을 Wine과 가짜 PC에서 켜고, 몇 초 뒤의 창 구성(종류, 번호, 보임, 켜짐, 글)이 같은지 본다.
필요: wine, xvfb, gcc-mingw-w64-i686. 프로그램은 저장소에 없다(score/apps/gui.txt에 적힌 자리에 받아 둔 폴더를 준다).
python3 score/gui/run.py /tmp/apps/x 결과.json [--held | 이름…]
--from 목록은 score/gui/wild-*.txt 같은 다른 목록을 쓴다(프로그램은 score/gui/fetch.py가 받아 온다). --blind를 붙이면 합계만 보여 준다.
BITS=64를 앞에 붙이면 64비트 Wine으로 견준다(목록은 score/gui/wild64-*.txt).
--held는 만드는 동안 보지 않는 '안 본 문제'만 돌리고 합계만 보여 준다."""
import concurrent.futures as cf, difflib, json, os, pathlib, re, shutil, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = pathlib.Path(sys.argv[1])
ZH = os.environ.get("ZH") or HERE.parent.parent / "core/target/release/zh"  # 옛 본체와 견줄 때 ZH에 그 자리를 준다
ENV = {"HOME": os.environ["HOME"], "PATH": os.environ["PATH"], "LANG": "C.UTF-8", "WINEDEBUG": "-all", "DISPLAY": ":97"}
T = pathlib.Path(tempfile.mkdtemp())
LONG = os.environ.get("BITS") == "64"
BASE = pathlib.Path(os.environ.get("ZH_WINE_CLEAN", "/tmp/zh-wine-clean" + "64" * LONG))  # 아무 프로그램도 켜 본 적 없는 Wine
NOTEXT = ("edit", "richedit", "combobox", "msctls_statusbar32")  # 글을 창이 아니라 안쪽에 따로 들고 있는 것들


def run(*a, timeout, **k):
    """시간을 넘기면 끊고, 그때까지 나온 것만 쓴다. 하나가 멎어도 나머지를 계속 재려는 것이다."""
    try:
        r = subprocess.run(*a, timeout=timeout, stdout=subprocess.PIPE, stderr=subprocess.PIPE, **k)
        return r.stdout.decode("utf8", "replace"), r.stderr.decode("utf8", "replace")
    except subprocess.TimeoutExpired:
        return "", "[시간 넘김]"


def fresh(name):
    """프로그램마다 새 Wine을 준다. 앞서 켰던 프로그램이 남긴 설정이 있으면 첫 화면이 달라진다(가짜 PC는 늘 새것이다).
    윈도우 폴더는 크고 바뀌지 않으니 이어 붙이고, 설정과 사용자 폴더만 복사한다."""
    p = T / "wine" / name
    (p / "drive_c").mkdir(parents=True)
    subprocess.run(["cp", "-a", *BASE.glob("*.reg"), BASE / "dosdevices", *BASE.glob(".update-timestamp"), p], check=True)
    for d in (BASE / "drive_c").iterdir():
        subprocess.run(["cp", "-a", *(["-l"] if d.name == "windows" else []), d, p / "drive_c"], check=True)
    return {**ENV, "WINEPREFIX": str(p)}


def parse(s):
    v = []
    for l in s.splitlines():
        p = l.split("\t")
        if len(p) == 8:
            v.append((int(p[0]), p[1].lower(), p[2], *map(int, p[3:])))
    return v


def key(n):
    d, c, t, vis, en, i, w, h = n
    i = -1 if i > 0xffff else i  # 번호 자리에 메모리 주소를 넣는 프로그램이 있다. 주소는 돌릴 때마다 다르다
    t = t[:250]  # 창 글을 읽어 오는 길이가 양쪽이 한 글자 다르다
    return (d, c, "" if c.startswith(NOTEXT) else "" if t[:1] in ("\uffff", "\xff") else t.strip().replace("VM\\root", "ZERO-HOUR\\visitor"), vis, en, i)


def one(rel):
    root, _, inner = rel.partition("|")  # "폴더|bin/a.exe"는 폴더를 통째로 넣고 그 안의 프로그램을 켠다
    name = pathlib.PurePosixPath(inner or rel).stem if not inner else root.split("/")[0]
    d = T / name
    src = ROOT / root / inner if inner else ROOT / rel
    if (src.parent / "ntdll.dll").exists() or (src.parent / "system32").exists():  # 윈도우 폴더에서 온 것은 exe만
        d.mkdir()
        shutil.copy(src, d)
    else:
        shutil.copytree(ROOT / root if inner else src.parent, d)
    exe = d / (inner or src.name)
    env = fresh(name)
    run(["wine", str(T / "tree.exe"), f"Z:{d}/tree.txt", "15000", f"Z:{exe}"], env=env, cwd=exe.parent, timeout=90)
    subprocess.run(["wineserver", "-k"], env=env, capture_output=True)
    shutil.rmtree(T / "wine" / name, ignore_errors=True)
    f = d / "tree.txt"
    raw = f.read_text("utf8", "replace") if f.exists() else ""
    if f.exists():
        f.unlink()
    out, err = run([ZH, "gui", src, T / "s.txt", T / name], timeout=600, env={**os.environ, **({"ZH_ROOT": str(ROOT / root)} if inner else {})})
    shutil.rmtree(d, ignore_errors=True)  # 큰 프로그램은 사본 하나가 수백 MB라 두면 디스크가 찬다
    a, b = parse(raw), parse(out)
    (T / f"{name}.wine").write_text(raw)
    (T / f"{name}.zh").write_text(out + err)
    # 가짜 PC는 알림창을 창으로 만들지 않고 바깥 화면에 넘긴다. 같은 글이 떴으면 같은 것으로 본다
    # 작업 대화 상자는 첫 줄(큰 글씨)을 따로 떼어 놓으므로 첫 줄만 같아도 된다. 여러 줄짜리 글은 줄바꿈이 빈칸으로 바뀌고 뒤가 잘려 오므로, 양쪽을 한 줄로 펴서 앞 240자를 견준다
    flat = lambda t: " ".join(t.split())[:240]
    said = re.findall(r"^\[알림창\] (.*?) \| (.*?)(?=^\[|\Z)", err, re.S | re.M)
    if said and a and a[0][1] == "#32770" and a[0][2] == said[0][0] and {flat(said[0][1]), flat(said[0][1].split("\n")[0])} & {flat(n[2]) for n in a}:
        return name, {"Wine 창": len(a), "가짜 PC 창": len(a), "같은 창": len(a), "완전히 같음": True, "끝": [f"알림창: {flat(said[0][1])}"], "차이": []}
    x, y = [key(n) for n in a], [key(n) for n in b]
    hit = sum(m.size for m in difflib.SequenceMatcher(None, x, y, False).get_matching_blocks())
    return name, {"Wine 창": len(a), "가짜 PC 창": len(b), "같은 창": hit, "완전히 같음": bool(a) and x == y, "끝": err.strip().splitlines()[-1:], "차이": [l for l in difflib.unified_diff([str(k) for k in x], [str(k) for k in y], lineterm="", n=0) if l[:2] not in ("--", "++", "@@")][:40]}


(T / "s.txt").write_text("wait 250000\ntree\n")
subprocess.run([("x86_64" if LONG else "i686") + "-w64-mingw32-gcc", "-O1", "-o", T / "tree.exe", HERE / "tree.c", "-luser32"], check=True)
seen, unseen = [[l.strip() for l in part.splitlines() if l.strip() and l[0] != "#"] for part in (HERE.parent / "apps/gui.txt").read_text().split("# 안 본 문제\n")]
blind = "--held" in sys.argv or "--blind" in sys.argv
if "--blind" in sys.argv:
    sys.argv.remove("--blind")
if "--from" in sys.argv:  # 다른 목록 파일을 쓴다(score/gui/wild-*.txt)
    seen = [l.split("\t")[0].strip() for l in pathlib.Path(sys.argv[sys.argv.index("--from") + 1]).read_text().splitlines() if l.strip() and l[0] != "#"]
    sys.argv[3:] = sys.argv[5:]
apps = unseen if "--held" in sys.argv else [a for a in seen if len(sys.argv) < 4 or pathlib.Path(a).stem in sys.argv[3:] or a.split("/")[0] in sys.argv[3:]]
xv = subprocess.Popen(["Xvfb", ":97", "-screen", "0", "1024x768x24"], stderr=subprocess.DEVNULL)
try:
    if not BASE.exists():
        subprocess.run(["wineboot", "-i"], env={**ENV, "WINEPREFIX": str(BASE)}, capture_output=True)
        subprocess.run(["wineserver", "-w"], env={**ENV, "WINEPREFIX": str(BASE)}, capture_output=True)
    with cf.ThreadPoolExecutor(4) as ex:
        out = dict(ex.map(one, apps))
finally:
    xv.terminate()
for n, r in out.items():
    if not blind:
        print(f"{n:12} Wine {r['Wine 창']:3} 가짜 {r['가짜 PC 창']:3} 같음 {r['같은 창']:3} {'✓' if r['완전히 같음'] else ''}")
print("뜬 것", sum(r["가짜 PC 창"] > 0 for r in out.values()), "완전히 같은 것", sum(r["완전히 같음"] for r in out.values()), "전체", len(out))
json.dump(out, open(sys.argv[2], "w"), ensure_ascii=False, indent=1)
print("자세한 기록:", T)
