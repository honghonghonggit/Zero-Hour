#!/usr/bin/env python3
"""범인 찾기 채점(.NET). samples/Net.cs를 바꾸는 방법마다 컴파일해, 쓰거나 보낸 내용이 어느 파일에서 왔는지, 잠갔는지, 열쇠는 어디서 났는지,
범인을 C# 함수 이름으로 맞히는지 센다. 정답은 견본을 쓴 사람이 안다(want, KEY). 찾았다는 바이트가 맞는지는 원본의 한 바이트를 뒤집고 다시 돌려 확인한다.
필요: mono-mcs, dotnet-sdk. 결과: results/culprit-net.json"""
import json, pathlib, random, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
R = pathlib.Path(__file__).resolve().parent.parent
if len(sys.argv) < 2:  # 시험 삼아 다른 judge를, 이어서 방법 번호(5,30,31)를 줄 수 있다. 그때는 결과를 적지 않는다
    subprocess.run(["cargo", "build", "--release", "--bins", "-q"], cwd=R / "core", check=True)
JUDGE = sys.argv[1] if len(sys.argv) > 1 else R / "core/target/release/judge"
CSC = next(pathlib.Path("/usr/lib/dotnet/sdk").glob("*/Roslyn/bincore/csc.dll"))
MONO = pathlib.Path("/usr/lib/mono/4.5")
LOCK = ["반복 xor", "더하고 돌리는 흐름 암호", "RC4(표)", "AES(CryptoStream)", "시계 씨앗 난수", "LINQ로 xor", "포인터로 잇는 암호", "스레드마다 한 파일", "잠가서 16진수 글자로", "다른 파일을 열쇠로"]
KIND = ["그대로 복사", "대문자", "16진수", "base64", "지문(SHA-256)", "압축(GZip)", "줄 뒤집고 번호", "표로 밝기", "소수로 부옇게", "크기와 이름만", "읽고 정해진 글만", "윈도우 함수로 글자 쓰기",
        "세어서 차례대로", "거꾸로", "이름표 붙여 합치기", "그릇 돌려쓰기", "async", "낱말 나눠 모양 맞추기", "TCP로 보내기", "크기만 보내기"]
LOCK2 = ["AES, 적어 둔 비밀번호", "박힌 바이트 열쇠", "지금 시각이 열쇠", "서버가 준 열쇠", "async로 잠그기", "제네릭과 yield로 잠그기", "AES 열쇠를 RSA로 또 잠그기", "Guid가 열쇠", "3DES, 난수의 지문", "물려받은 함수로 잠그기",
         "글자째 더하기", "이름 없는 함수로 잠그기"]
KIND2 = ["글자표로 만든 base64", "CRC-32 붙이기", "난수 이름 임시 파일", "시각 붙인 일지", "차례 섞기", "잠갔다 바로 풀기", "앞 값과의 차이", "걸린 시간 재기"]
LOCK3 = ["적어 둔 비밀번호로 만든 열쇠", "난수의 지문이 열쇠"]
NAME = dict(enumerate(LOCK + KIND + LOCK2 + KIND2 + LOCK3))
LOCKS = {*range(10), *range(30, 42), 50, 51}
# 잠그는 방법마다 범인의 이름과 열쇠가 난 곳. 박힌 열쇠는 실행 파일의 그 자리에 정말 그 값이 있는지까지 본다
ONE, MIX, ANON = "Net.One", "Net.MixBytes", "Net.One 안의 이름 없는 함수"
KEY = {0: (MIX, "random"), 1: (MIX, "random"), 2: (MIX, "random"), 3: (ONE, "random"), 4: (ONE, "clock"), 5: (ANON, b"zero-hour practice key"), 6: (MIX, "random"), 7: (MIX, "random"), 8: (ONE, "random"), 9: (ONE, "file"),
       30: (ONE, b"zero-hour practicepractice salt"), 31: (ONE, bytes.fromhex("3A915CE708B26DF411C97E25D843AF60")), 32: (ONE, "clock"), 33: (ONE, "net"), 34: ("Net.SealLater", "random"), 35: ("Net.Safe.Lid.Turn", "random"),
       36: (ONE, "random"), 37: (ONE, "random"), 38: (ONE, "random"), 39: ("Net.Steel.Shut", "random"), 40: (ANON, "clock"), 41: (ANON, "random"),
       50: (ONE, b"zero-hour practicepractice salt"), 51: (ONE, "random")}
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
made = lambda x: {short(s["path"]) for s in x["sources"] if s["kind"] == "file"}

def want(w, x):
    """이 쓰기에 들어 있을 수 있는 원본"""
    p = short(x["path"])
    if p == "읽어보세요.txt" or w in NONE or w == 33 and x["kind"] == "send":  # 33이 보내는 것은 열쇠를 달라는 말
        return set()
    if x["kind"] == "send" or p == "all.out":
        return {"a.bin", "b.txt"}
    return {"a.bin" if p[0] in "a1" else "b.txt"} | ({"FAKE-PC.txt"} if w == 9 else set())

def image(e):
    """실행 파일이 메모리에 놓였을 때 그 주소의 바이트"""
    b = e.read_bytes()
    pe = struct.unpack_from("<I", b, 60)[0]
    n, opt = struct.unpack_from("<H", b, pe + 6)[0], struct.unpack_from("<H", b, pe + 20)[0]
    parts = [struct.unpack_from("<4I", b, pe + 24 + opt + 40 * i + 8) for i in range(n)]
    # 어디에 놓일지는 프로그램마다 다르지만 64KB의 배수이고, 견본은 64KB보다 작다
    return lambda a: next((b[(a & 0xffff) - v + f] for _, v, s, f in parts if v <= a & 0xffff < v + s), None)

def blame(w, q, at):
    """잠갔다고 했는가, 범인의 이름이 맞는가, 열쇠가 난 곳이 맞는가"""
    who, key = KEY[w]
    src = (q["cipher"] or {}).get("from", []) or q["sources"]
    baked = isinstance(key, bytes)
    if baked:
        k = b"baked" in {s["kind"].encode() for s in src} and bytes(at(a) or 0 for s in src if s["kind"] == "baked" for a in s["addrs"]) == key
    else:
        k = any(s["kind"] == key and not short(s["path"]) in ("a.bin", "b.txt") for s in src)
    return q["verdict"] == ("Scrambled" if baked else "Locked"), (q["mix"] or {}).get("name") == who, k

def sort(job):
    d, w, how, x = job
    e = build(d, w, how, x)
    v = judge(e)
    real = [q for q in v if want(w, q)]
    # 쓰기마다 엉뚱한 파일이 없어야 하고, 파일마다 재료를 빠짐없이 찾아야 한다
    wrong = sum(not made(q) <= want(w, q) for q in v)
    outs = {}
    for q in real:
        outs.setdefault(q["path"], [set(), want(w, q)])[0].update(made(q))
    # 열쇠만 적은 쓰기(W36)에는 파일 내용이 없으므로 잠근 것으로 세지 않는다
    b = [blame(w, q, image(e)) for q in real if made(q)] if w in LOCKS else []
    return dict(way=NAME[w], lock=w in LOCKS, build=how, bits=32 if x == "x86" else 64, writes=len(v), wrong=wrong, outs=len(outs), found=sum(a == b for a, b in outs.values()),
                mixed=len(b), verdict=sum(q[0] for q in b), name=sum(q[1] for q in b), key=sum(q[2] for q in b),
                accused=sum(q["verdict"] in ("Locked", "Scrambled") for q in v if w not in LOCKS or not made(q)), indirect=sum(q["indirect"] for q in v))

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
    WAYS = [int(w) for w in sys.argv[2].split(",")] if len(sys.argv) > 2 else list(NAME)
    A = list(ex.map(sort, [(d, w, h, x) for h in ("mcs", "mcs -o-", "csc") for x in ("x86", "x64") for w in WAYS]))
    B = [] if len(sys.argv) > 2 else list(ex.map(flip, [(d, w) for w in NAME]))
if len(sys.argv) < 2:
    (R / "results/culprit-net.json").write_text(json.dumps(dict(sources=A, flips=B), ensure_ascii=False, indent=1))
for w in (NAME[w] for w in WAYS):  # 결과
    s, b = [x for x in A if x["way"] == w], next((x for x in B if x["way"] == w), dict(real=0, claimed=0, moved=0, other=0))
    n = lambda k: sum(x[k] for x in s)
    print(f'{w:20} 파일 {n("found"):2}/{n("outs"):2}  엉뚱 {n("wrong")}/{n("writes")}  판정 {n("verdict")} 이름 {n("name")} 열쇠 {n("key")} /{n("mixed")}  누명 {n("accused")}  짚은 바이트 {b["real"]}/{b["claimed"]}  안 짚은 바이트가 바꾼 것 {b["moved"]}/{b["other"]}')
n = lambda v, k: sum(x[k] for x in v)
print("합계 파일", n(A, "found"), "/", n(A, "outs"), "엉뚱", n(A, "wrong"), "/", n(A, "writes"), "판정", n(A, "verdict"), "이름", n(A, "name"), "열쇠", n(A, "key"), "/", n(A, "mixed"), "누명", n(A, "accused"), "짚은 바이트", n(B, "real"), "/", n(B, "claimed"), "안 짚은", n(B, "moved"), "/", n(B, "other"))
