"""답을 바꿔 다시 돌려 얌전한 척을 알아보는지 채점한다.
쓰는 법: python3 score/twice.py
        python3 score/twice.py --real 묶음이름=기록.tsv…   공개 프로그램을 돌리며 ZH_TWICE로 모은 기록을 센다."""
import collections, json, pathlib, subprocess, sys, tempfile

TOP = pathlib.Path(__file__).resolve().parent.parent
if "--real" in sys.argv:
    out = []
    for a in sys.argv[sys.argv.index("--real") + 1:]:
        name, f = a.split("=")
        rows = [l.split("\t") for l in pathlib.Path(f).read_text().splitlines()]
        last = {r[0]: r for r in rows}
        out.append(dict(set=name, programs=len(last), count=dict(collections.Counter(r[1] for r in last.values())),
            hits=sorted([r[0].rsplit("/", 1)[-1], *r[1:3]] for r in last.values() if r[1] not in ("Same", "건너뜀"))))
        print(name, out[-1])
    (TOP / "results/twice-real.json").write_text(json.dumps(out, ensure_ascii=False, indent=1) + "\n")
    sys.exit()
M, B, V, T = "마우스가 움직임", "디버거가 붙어 있음", "가상 PC의 파일과 설정이 있음", "분석 도구가 켜져 있음"
# 번호: (판정, 까닭). 8은 셋이 모두 맞아야 본모습이 나오고, 15는 둘 중 하나만 보아도 숨는다. 30부터는 숨기지 않는 것이다
WANT = {1: ("Posed", {M}), 2: ("Posed", {"메모리가 16GB"}), 3: ("Posed", {"CPU가 8개"}), 4: ("Posed", {"디스크가 512GB"}), 5: ("Posed", {"켠 지 사흘이 지남"}),
        6: ("Posed", {"최근에 연 문서가 많음"}), 7: ("Posed", {"방금 누가 마우스나 글쇠를 만졌음"}), 8: ("Posed", {M, "메모리가 16GB", "CPU가 8개"}),
        9: ("Shy", {B}), 10: ("Shy", {B}), 11: ("Shy", {"CPU가 가상 PC 안이라고 답함"}), 12: ("Shy", {V}), 13: ("Shy", {T}), 14: ("Shy", {B}), 15: ("Shy", {B, V}),
        **{w: ("Same", set()) for w in range(30, 35)}}
# C#판(score/probe/Pose.cs)
NET = {1: ("Posed", {"CPU가 8개"}), 2: ("Posed", {"켠 지 사흘이 지남"}), 3: ("Posed", {"최근에 연 문서가 많음"}), 4: ("Shy", {B}), 5: ("Shy", {T}), 6: ("Shy", {V}), 30: ("Same", set())}
# 첫 화면의 견본 가운데 숨는 것은 하나뿐이다
SAMPLES = {"fortune": ("Posed", {M, "최근에 연 문서가 많음"})}
CSC, LIB = next(pathlib.Path("/usr/lib/dotnet/sdk").glob("*/Roslyn/bincore/csc.dll")), "/usr/lib/mono/4.5"
res = []
with tempfile.TemporaryDirectory() as t:
    jobs = [(w, h, o, f"{t}/{h}{o}{w}.exe") for h in ("i686", "x86_64") for o in ("-O0", "-O2") for w in WANT]
    for w, h, o, exe in jobs:
        subprocess.run([f"{h}-w64-mingw32-gcc", o, "-w", f"-DW={w}", TOP / "score/probe/pose.c", "-o", exe], check=True)
    for w, h in ((w, h) for h in ("x86", "x64") for w in NET):
        jobs.append((w, h, "C#", f"{t}/{h}cs{w}.exe"))
        subprocess.run(["dotnet", CSC, "-nologo", "-noconfig", "-nostdlib", "-optimize+", f"-platform:{h}", f"-d:W{w}", *[f"-r:{LIB}/{x}.dll" for x in ("mscorlib", "System", "System.Core")], f"-out:{jobs[-1][3]}", TOP / "score/probe/Pose.cs"], check=True, capture_output=True)
    jobs += [("견본", s, "", str(TOP / f"web/public/samples/{s}.exe")) for s in ("fortune", "locker", "backup", "clock", "courier", "relay", "packed", "winlock", "album", "window")]
    out = subprocess.run([TOP / "core/target/release/twice", *[j[3] for j in jobs]], capture_output=True, text=True, check=True).stdout.splitlines()
for (w, h, o, _), l in zip(jobs, out, strict=True):
    r, want = json.loads(l), (SAMPLES.get(h, ("Same", set())) if w == "견본" else (NET if o == "C#" else WANT)[w])
    # 얌전한 척한 것은 평소에 멀쩡하던 사진 6장이 망가져야 하고, 숨은 것은 평소에 망가지던 6장이 멀쩡해야 한다. 원래 세상은 그대로여야 한다
    hurt = [len(x) for x in r["hurt"]]
    ok = r["verdict"] == want[0] and set(r["why"]) == want[1] and r["kept"] and (want[0] == "Same" and hurt[0] == hurt[1] == hurt[2] or hurt == ([0, 7, 0] if w == "견본" else [0, 6, 0] if want[0] == "Posed" else [6, 6, 0]))
    res.append(dict(way=w, how=[h, o], want=want[0], why=sorted(want[1]), ok=ok, ms=r["ms"]))
    if not ok:
        print("틀림", w, h, o, r["verdict"], r["why"], hurt, r["kept"])
n = lambda v: f"{sum(r['ok'] for r in v)}/{len(v)}"
print("숨긴 것을 알아봄", n([r for r in res if r["want"] != "Same"]), " 숨기지 않은 것을 그냥 둠", n([r for r in res if r["want"] == "Same"]), " 가장 오래", max(r["ms"] for r in res), "ms")
(TOP / "results/twice.json").write_text(json.dumps(res, ensure_ascii=False, indent=1) + "\n")
