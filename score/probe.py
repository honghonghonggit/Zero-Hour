"""분석 중인지 확인한 것을 빠짐없이, 엉뚱한 것 없이 적는지 채점한다.
쓰는 법: python3 score/probe.py [zh 실행 파일] [번호,번호…]   번호를 고르면 결과를 적지 않는다.
        python3 score/probe.py --real 묶음이름=기록.tsv…   공개 프로그램을 돌리며 ZH_PROBE로 모은 기록을 센다."""
import concurrent.futures as cf, json, pathlib, subprocess, sys, tempfile

TOP = pathlib.Path(__file__).resolve().parent.parent
if "--real" in sys.argv:
    out = []
    for a in sys.argv[sys.argv.index("--real") + 1:]:
        name, f = a.split("=")
        rows = [l.split("\t") for l in pathlib.Path(f).read_text().splitlines()]
        short = lambda s: s.rsplit("/", 1)[-1]
        out.append(dict(set=name, programs=len({r[0] for r in rows if r[1] == "켬"}), usual=len({r[0] for r in rows if r[1] == "흔한 확인"}),
            hits=sorted({(short(r[0]), r[2], r[3].split("|")[0]) for r in rows if r[1] == "확인"})))
        print(name, out[-1]["programs"], "흔한 확인", out[-1]["usual"], "확인", out[-1]["hits"])
    (TOP / "results/probe-real.json").write_text(json.dumps(out, ensure_ascii=False, indent=1) + "\n")
    sys.exit()
ZH = sys.argv[1] if len(sys.argv) > 1 else str(TOP / "core/target/release/zh")
ONLY = set(sys.argv[2].split(",")) if len(sys.argv) > 2 else None
CSC = next(pathlib.Path("/usr/lib/dotnet/sdk").glob("*/Roslyn/bincore/csc.dll"))
D, V, T, U = "디버거", "가상 PC", "시간", "사용 흔적"
# 번호: (종류, 갈래, 들어야 할 말). None은 아무것도 적히지 않아야 하는 보통 일
C = {1: ("흔한 확인", D, "윈도우에 물음"), 2: ("확인", D, "다른 프로그램이"), 3: ("확인", D, "깊은 곳"), 4: ("확인", D, "BeingDebugged"), 5: ("확인", D, "NtGlobalFlag"), 6: ("확인", D, "숨겨"),
     7: ("확인", D, "멈춤 자리"), 8: ("확인", D, "int3"), 9: ("확인", D, "윈도우 전체"), 10: ("확인", D, "OLLYDBG"), 11: ("확인", D, "vmtoolsd.exe, x64dbg.exe, wireshark.exe"), 12: ("확인", V, "31번 비트"),
     13: ("확인", V, "0x40000000"), 14: ("확인", V, "VMware Tools"), 15: ("확인", V, "VBoxGuest"), 16: ("확인", V, "SbieDll"), 17: ("흔한 확인", V, "SystemBiosVersion"), 18: ("확인", V, "VMXh"),
     19: ("확인", V, "sidt"), 20: ("흔한 확인", V, "메모리"), 21: ("확인", T, "2초 잔"), 22: ("확인", T, "cpuid"), 23: ("확인", U, "마우스"), 24: ("확인", U, "마지막으로"), 25: ("확인", U, "sandbox, maltest"), 26: ("확인", U, "최근에 연 문서"),
     **{w: None for w in range(40, 48)}}
N = {1: ("흔한 확인", D, "윈도우에 물음"), 2: ("확인", D, "다른 프로그램이"), 3: ("확인", D, "x64dbg.exe"), 4: ("확인", V, "VirtualBox"), 5: ("확인", V, "vmmouse"), 6: ("확인", T, "2초 잔"), 7: ("확인", U, "마우스"),
     8: ("확인", U, "sandbox"), 9: ("확인", V, "SbieDll"), 10: ("확인", T, "3초 잔"), **{w: None for w in range(40, 44)}}


def one(job):
    d, lang, w, how = job
    exe = d / f"{lang}{w}{''.join(how)}.exe"
    if lang == "c":
        cmd = [f"{how[0]}-w64-mingw32-gcc", how[1], "-w", f"-DW={w}", TOP / "score/probe/ask.c", "-o", exe]
    else:
        L = "/usr/lib/mono/4.5"
        cmd = ["dotnet", CSC, "-nologo", "-noconfig", "-nostdlib", "-optimize+", f"-platform:{how[0]}", f"-d:W{w}", *[f"-r:{L}/{x}.dll" for x in ("mscorlib", "System", "System.Core")], f"-out:{exe}", TOP / "score/probe/Ask.cs"]
    subprocess.run(cmd, check=True, capture_output=True)
    r = subprocess.run([ZH, "events", exe], capture_output=True, text=True, timeout=60)
    got = [l.split(None, 2)[2] for l in r.stderr.splitlines() if "확인 " in l and len(l.split(None, 2)) > 2]
    want, out = (C if lang == "c" else N)[w], r.stdout.strip()
    ok = bool(out) and (not got if want is None else len(got) == 1 and got[0].startswith(f"{want[0]} {want[1]} ") and want[2] in got[0])
    return dict(lang=lang, way=w, how=how, want=want, ok=ok, got=got, out=out[:60])


with tempfile.TemporaryDirectory() as t, cf.ThreadPoolExecutor(4) as ex:
    jobs = [(pathlib.Path(t), "c", w, h) for w in C for h in (("i686", "-O0"), ("i686", "-O2"), ("x86_64", "-O0"), ("x86_64", "-O2"))]
    jobs += [(pathlib.Path(t), "cs", w, (p,)) for w in N for p in ("x86", "x64")]
    res = list(ex.map(one, [j for j in jobs if not ONLY or str(j[2]) in ONLY]))
for r in res:
    if not r["ok"]:
        print("틀림", r["lang"], r["way"], *r["how"], "|", r["out"], "|", *r["got"])
n = lambda v: f"{sum(r['ok'] for r in v)}/{len(v)}"
print("확인을 알아챔", n([r for r in res if r["want"]]), " 보통 일을 그냥 둠", n([r for r in res if not r["want"]]))
if not ONLY:
    (TOP / "results/probe.json").write_text(json.dumps([{k: r[k] for k in ("lang", "way", "how", "want", "ok")} for r in res], ensure_ascii=False, indent=1) + "\n")
