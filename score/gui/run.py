"""창 프로그램을 Wine과 가짜 PC에서 켜고, 몇 초 뒤의 창 구성(종류, 번호, 보임, 켜짐, 글)이 같은지 본다.
필요: wine, xvfb, gcc-mingw-w64-i686. 프로그램은 저장소에 없다(score/apps/gui.txt에 적힌 자리에 받아 둔 폴더를 준다).
python3 score/gui/run.py /tmp/apps/x 결과.json [--held | 이름…]
--held는 만드는 동안 보지 않는 '안 본 문제'만 돌리고 합계만 보여 준다."""
import concurrent.futures as cf, difflib, json, os, pathlib, re, shutil, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = pathlib.Path(sys.argv[1])
ZH = HERE.parent.parent / "core/target/release/zh"
ENV = {"HOME": os.environ["HOME"], "PATH": os.environ["PATH"], "LANG": "C.UTF-8", "WINEDEBUG": "-all", "WINEPREFIX": os.environ.get("WINEPREFIX", "/tmp/zh-wine"), "DISPLAY": ":97"}
T = pathlib.Path(tempfile.mkdtemp())
NOTEXT = ("edit", "richedit", "combobox", "msctls_statusbar32")  # 글을 창이 아니라 안쪽에 따로 들고 있는 것들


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
    name = pathlib.Path(rel).stem
    d = T / name
    src = ROOT / rel
    if (src.parent / "ntdll.dll").exists() or (src.parent / "system32").exists():  # 윈도우 폴더에서 온 것은 exe만
        d.mkdir()
        shutil.copy(src, d)
    else:
        shutil.copytree(src.parent, d)
    exe = d / src.name
    subprocess.run(["wine", str(T / "tree.exe"), f"Z:{d}/tree.txt", "15000", f"Z:{exe}"], env=ENV, cwd=d, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=90)
    f = d / "tree.txt"
    raw = f.read_text("utf8", "replace") if f.exists() else ""
    if f.exists():
        f.unlink()
    r = subprocess.run([ZH, "gui", src, T / "s.txt", T / name], capture_output=True, text=True, timeout=120)
    a, b = parse(raw), parse(r.stdout)
    (T / f"{name}.wine").write_text(raw)
    (T / f"{name}.zh").write_text(r.stdout + r.stderr)
    # 가짜 PC는 알림창을 창으로 만들지 않고 바깥 화면에 넘긴다. 같은 글이 떴으면 같은 것으로 본다
    # 작업 대화 상자는 첫 줄(큰 글씨)을 따로 떼어 놓으므로 첫 줄만 같아도 된다. 여러 줄짜리 글은 줄바꿈이 빈칸으로 바뀌고 뒤가 잘려 오므로, 양쪽을 한 줄로 펴서 앞 240자를 견준다
    flat = lambda t: " ".join(t.split())[:240]
    said = re.findall(r"^\[알림창\] (.*?) \| (.*?)(?=^\[|\Z)", r.stderr, re.S | re.M)
    if said and a and a[0][1] == "#32770" and a[0][2] == said[0][0] and {flat(said[0][1]), flat(said[0][1].split("\n")[0])} & {flat(n[2]) for n in a}:
        return name, {"Wine 창": len(a), "가짜 PC 창": len(a), "같은 창": len(a), "완전히 같음": True, "끝": [f"알림창: {flat(said[0][1])}"], "차이": []}
    x, y = [key(n) for n in a], [key(n) for n in b]
    hit = sum(m.size for m in difflib.SequenceMatcher(None, x, y, False).get_matching_blocks())
    return name, {"Wine 창": len(a), "가짜 PC 창": len(b), "같은 창": hit, "완전히 같음": bool(a) and x == y, "끝": r.stderr.strip().splitlines()[-1:], "차이": [l for l in difflib.unified_diff([str(k) for k in x], [str(k) for k in y], lineterm="", n=0) if l[:2] not in ("--", "++", "@@")][:40]}


(T / "s.txt").write_text("wait 250000\ntree\n")
subprocess.run(["i686-w64-mingw32-gcc", "-O1", "-o", T / "tree.exe", HERE / "tree.c", "-luser32"], check=True)
seen, unseen = [[l.strip() for l in part.splitlines() if l.strip() and l[0] != "#"] for part in (HERE.parent / "apps/gui.txt").read_text().split("# 안 본 문제\n")]
apps = unseen if "--held" in sys.argv else [a for a in seen if len(sys.argv) < 4 or pathlib.Path(a).stem in sys.argv[3:]]
xv = subprocess.Popen(["Xvfb", ":97", "-screen", "0", "1024x768x24"], stderr=subprocess.DEVNULL)
try:
    subprocess.run(["wine", "cmd", "/c", "exit"], env=ENV, capture_output=True)
    with cf.ThreadPoolExecutor(5) as ex:
        out = dict(ex.map(one, apps))
finally:
    xv.terminate()
for n, r in out.items():
    if "--held" not in sys.argv:
        print(f"{n:12} Wine {r['Wine 창']:3} 가짜 {r['가짜 PC 창']:3} 같음 {r['같은 창']:3} {'✓' if r['완전히 같음'] else ''}")
print("뜬 것", sum(r["가짜 PC 창"] > 0 for r in out.values()), "완전히 같은 것", sum(r["완전히 같음"] for r in out.values()), "전체", len(out))
json.dump(out, open(sys.argv[2], "w"), ensure_ascii=False, indent=1)
print("자세한 기록:", T)
