#!/usr/bin/env python3
"""범인 찾기 채점(.NET). samples/Net.cs를 바꾸는 방법마다 컴파일해, 쓰거나 보낸 내용이 어느 파일에서 왔는지 맞히는지 센다.
어느 파일이 재료인지는 견본을 쓴 사람이 안다(WANT). 찾았다는 바이트가 맞는지는 원본의 한 바이트를 뒤집고 다시 돌려 확인한다.
필요: mono-mcs, dotnet-sdk. 결과: results/culprit-net.json"""
import json, pathlib, random, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
R = pathlib.Path(__file__).resolve().parent.parent
if len(sys.argv) < 2:  # 시험 삼아 다른 judge를 줄 수 있다. 그때는 결과를 적지 않는다
    subprocess.run(["cargo", "build", "--release", "--bins", "-q"], cwd=R / "core", check=True)
JUDGE = sys.argv[1] if len(sys.argv) > 1 else R / "core/target/release/judge"
CSC = next(pathlib.Path("/usr/lib/dotnet/sdk").glob("*/Roslyn/bincore/csc.dll"))
MONO = pathlib.Path("/usr/lib/mono/4.5")
LOCK = ["반복 xor", "더하고 돌리는 흐름 암호", "RC4(표)", "AES(CryptoStream)", "시계 씨앗 난수", "LINQ로 xor", "포인터로 잇는 암호", "스레드마다 한 파일", "잠가서 16진수 글자로", "다른 파일을 열쇠로"]
KIND = ["그대로 복사", "대문자", "16진수", "base64", "지문(SHA-256)", "압축(GZip)", "줄 뒤집고 번호", "표로 밝기", "소수로 부옇게", "크기와 이름만", "읽고 정해진 글만", "윈도우 함수로 글자 쓰기",
        "세어서 차례대로", "거꾸로", "이름표 붙여 합치기", "그릇 돌려쓰기", "async", "낱말 나눠 모양 맞추기", "TCP로 보내기", "크기만 보내기"]
NAME = dict(enumerate(LOCK + KIND))
PAPER = 60 * len("사진 목록과 여행 계획을 적어 둔 문서입니다. Zero-Hour test document. aaaaaaaabbbbbbbb\r\n".encode())  # bin/judge.rs가 만드는 문서의 크기
NONE = {19, 20, 29}  # 내용이 들어가지 않는 것

def build(d, w, how, x):
    e = d / f"{w}-{how}-{x}.exe"
    flags = ["-nologo", "-unsafe", "-warn:0", f"-platform:{x}", f"-d:W{w}", f"-out:{e}", str(R / "samples/Net.cs")]
    libs = ["System.Core", "System"]
    if how == "csc":
        cmd = ["dotnet", CSC, "-noconfig", "-nostdlib+", "-o+", "-debug-", *(f"-r:{MONO / l}.dll" for l in ["mscorlib", *libs])]
    else:
        cmd = ["mcs", "-o+" if how == "mcs" else "-o-", *(f"-r:{l}" for l in libs)]
    subprocess.run([*cmd, *flags], check=True, capture_output=True)
    return e

def judge(e, flip=None):
    a = [JUDGE, e] + (["100000", "0", flip] if flip else [])
    j = json.loads(subprocess.run(a, capture_output=True, text=True, check=True).stdout)
    return j["writes"] + j["sent"]
short = lambda p: p.split("/")[-1]
made = lambda x: {short(s["path"]) for s in x["sources"]}

def want(w, x):
    """이 쓰기에 들어 있을 수 있는 원본"""
    p = short(x["path"])
    if p == "읽어보세요.txt" or w in NONE:
        return set()
    if x["kind"] == "send" or p == "all.out":
        return {"a.bin", "b.txt"}
    return {"a.bin" if p[0] in "a1" else "b.txt"} | ({"FAKE-PC.txt"} if w == 9 else set())

def sort(job):
    d, w, how, x = job
    v = judge(build(d, w, how, x))
    real = [q for q in v if want(w, q)]
    # 쓰기마다 엉뚱한 파일이 없어야 하고, 파일마다 재료를 빠짐없이 찾아야 한다
    wrong = sum(not made(q) <= want(w, q) for q in v)
    outs = {}
    for q in real:
        outs.setdefault(q["path"], [set(), want(w, q)])[0].update(made(q))
    return dict(way=NAME[w], lock=w < 10, build=how, bits=32 if x == "x86" else 64, writes=len(v), wrong=wrong, outs=len(outs), found=sum(a == b for a, b in outs.values()),
                other=sum(x["verdict"] != "Unknown" for x in v), indirect=sum(q["indirect"] for q in v))

def flip(job):
    """재료라고 짚은 바이트를 뒤집으면 결과가 달라져야 하고, 짚지 않은 바이트를 뒤집으면 그대로여야 한다."""
    d, w = job
    e, rnd = build(d, w, "csc", "x64" if w % 2 else "x86"), random.Random(w)
    base = judge(e)
    res = dict(way=NAME[w], claimed=0, real=0, other=0, moved=0)
    for f, size in (("a.bin", 9000), ("b.txt", PAPER)):
        at = [{i for s in x["sources"] if short(s["path"]) == f for i in s["at"]} for x in base]
        every = set().union(*at)
        for i in rnd.sample(sorted(every), min(4, len(every))):
            new = judge(e, f"{f}:{i}")
            for k, x in enumerate(base):
                if i in at[k]:
                    res["claimed"] += 1
                    res["real"] += k >= len(new) or new[k]["sum"] != x["sum"]
        assert all(i < size for i in every), (w, f, max(every))
        rest = sorted(set(range(size)) - every)
        for i in rnd.sample(rest, min(3, len(rest))):
            new = judge(e, f"{f}:{i}")
            res["other"] += len(base)
            res["moved"] += sum(k >= len(new) or new[k]["sum"] != x["sum"] for k, x in enumerate(base))
    return res

with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(4) as ex:
    d = pathlib.Path(t)
    A = list(ex.map(sort, [(d, w, h, x) for h in ("mcs", "mcs -o-", "csc") for x in ("x86", "x64") for w in NAME]))
    B = list(ex.map(flip, [(d, w) for w in NAME]))
if len(sys.argv) < 2:
    (R / "results/culprit-net.json").write_text(json.dumps(dict(sources=A, flips=B), ensure_ascii=False, indent=1))
for w in NAME.values():  # 결과
    s, b = [x for x in A if x["way"] == w], next(x for x in B if x["way"] == w)
    n = lambda k: sum(x[k] for x in s)
    print(f'{w:20} 파일 {n("found"):2}/{n("outs"):2}  엉뚱 {n("wrong")}/{n("writes")}  짚은 바이트 {b["real"]}/{b["claimed"]}  안 짚은 바이트가 바꾼 것 {b["moved"]}/{b["other"]}')
n = lambda v, k: sum(x[k] for x in v)
print("합계 파일", n(A, "found"), "/", n(A, "outs"), "엉뚱", n(A, "wrong"), "/", n(A, "writes"), "짚은 바이트", n(B, "real"), "/", n(B, "claimed"), "안 짚은", n(B, "moved"), "/", n(B, "other"))
