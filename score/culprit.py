#!/usr/bin/env python3
"""범인 찾기 채점. 정답을 아는 견본을 여러 방식으로 컴파일해 지목한 함수와 열쇠가 맞는지 센다.
정답은 심볼 표에서 온다. 가짜 PC에는 심볼을 지운 exe를 넣는다. 필요: gcc-mingw-w64-i686"""
import json, pathlib, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
R = pathlib.Path(__file__).resolve().parent.parent
CC, NM, STRIP = ("i686-w64-mingw32-" + x for x in ("gcc", "nm", "strip"))
subprocess.run(["cargo", "build", "--release", "--bins", "-q"], cwd=R / "core", check=True)
ZH = R / "core/target/release/judge"

def build(d, src, name, opt, defs, libs=()):
    e = d / f"{name}.exe"
    subprocess.run([CC, *opt.split(), "-w", "-mwindows", "-finput-charset=UTF-8", *defs, str(R / "samples" / src), "-o", str(e), "-ladvapi32", *libs], check=True)
    syms = sorted((int(a, 16), n) for a, _, n in re.findall(r"^([0-9a-f]+) (\w) (\S+)$", subprocess.run([NM, str(e)], capture_output=True, text=True, check=True).stdout, re.M))
    subprocess.run([STRIP, str(e)], check=True)
    return e, syms

def spans(syms, name):
    """컴파일러가 같은 함수를 여러 벌로 나누기도 한다(name.constprop.0 등). 모두 정답이다."""
    for i, (a, n) in enumerate(syms):
        if n == name or n.startswith(name + "."):
            yield a, next(s[0] for s in syms[i + 1:] if s[0] > a)

CIPHER = ["더하고 돌리는 흐름 암호", "반복 xor", "XTEA", "RC4(표)", "바이트 더하기", "이어지는 블록"]
KEY = ["난수", "시계", "박힌 값"]
KIND = ["색 뒤집기", "표로 밝기", "대문자", "합치기(시각·난수 이름표)", "16진수로", "간단한 압축"]
OPTS = ["-O0", "-O1", "-O2", "-Os", "-O3 -funroll-loops", "-O2 -march=pentium4 -mno-sse -fomit-frame-pointer"]

def bad(job):
    d, c, k, oi, th = job
    e, syms = build(d, "locker.c", f"l{c}{k}{oi}{th}", OPTS[oi], [f"-DCIPHER={c}", f"-DKEY={k}"] + ["-DTHREADS"] * th)
    j = json.loads(subprocess.run([ZH, e, *(["100000", "700"] if th else [])], capture_output=True, text=True, check=True).stdout)
    f, key = list(spans(syms, "_mix_bytes")), next(spans(syms, "_g_key"))
    want = "Scrambled" if k == 2 else "Locked"
    w = [x for x in j["writes"] if "읽어보세요" not in x["path"]]
    ok = [0, 0, 0]
    for x in w:
        ok[0] += x["verdict"] == want
        ok[1] += bool(x["mix"]) and any(a <= x["mix"]["eip"] < b and x["mix"]["func"] == a for a, b in f)
        secret = [s for s in x["sources"] if s["kind"] == ["random", "clock", "baked"][k]]
        ok[2] += bool(secret) and (k == 1 or any(set(s["addrs"]) and all(key[0] <= a < key[0] + 32 for a in s["addrs"]) for s in secret))
    # 옆 스레드가 읽던 다른 파일을 재료라고 하면 틀린 것
    ok.append(sum(all(s["path"].lower() == x["path"].lower() for s in x["sources"] if s["kind"] == "file") for x in w))
    note = [x for x in j["writes"] if "읽어보세요" in x["path"]]
    return dict(threads=bool(th), cipher=CIPHER[c], key=KEY[k], opt=OPTS[oi], writes=len(w), verdict=ok[0], func=ok[1], keyok=ok[2], own=ok[3],
                note_ok=all(x["verdict"] == "New" for x in note) and len(note) == 1, seen=sorted({x["verdict"] for x in w}))

ROUTE = ["명령줄", "통로", "파일", "레지스트리", "공유 메모리", "남의 메모리에 쓰기"]
def relay(job):
    """켠 프로그램이 열쇠를 만들고, 켜진 프로그램이 그 열쇠로 잠근다. 건네준 쪽까지 거슬러 올라가야 맞다."""
    d, c, k, r, oi = job
    e, syms = build(d, "relay.c", f"r{c}{k}{r}{oi}", OPTS[oi], [f"-DCIPHER={c}", f"-DKEY={k}", f"-DROUTE={r + 1}"])
    j = json.loads(subprocess.run([ZH, e], capture_output=True, text=True, check=True).stdout)
    f, key = list(spans(syms, "_mix_bytes")), next(spans(syms, "_g_key"))
    w = [x for x in j["writes"] if "/Temp/" not in x["path"]]
    ok = [0, 0, 0]
    for x in w:
        ok[0] += x["verdict"] == ("Scrambled" if k == 2 else "Locked")
        # 섞은 것은 켜진 쪽(1번), 열쇠가 태어난 곳은 켠 쪽(0번)
        ok[1] += bool(x["mix"]) and x["mix"]["proc"] == 1 and any(a <= x["mix"]["eip"] < b for a, b in f)
        secret = [s for s in x["sources"] if s["kind"] == ["random", "clock", "baked"][k]]
        ok[2] += k == 1 and bool(secret) or any(s["addrs"] and all(key[0] <= a < key[0] + 32 for a in s["addrs"]) for s in secret)
    return dict(route=ROUTE[r], cipher=CIPHER[c], key=KEY[k], opt=OPTS[oi], writes=len(w), verdict=ok[0], func=ok[1], keyok=ok[2], seen=sorted({x["verdict"] for x in w}))

def good(job):
    d, k, oi = job
    src, defs = ("backup.c", []) if k < 0 else ("harmless.c", [f"-DKIND={k}"])
    e, _ = build(d, src, f"g{k}{oi}", OPTS[oi], defs)
    j = json.loads(subprocess.run([ZH, e], capture_output=True, text=True, check=True).stdout)
    v = [x["verdict"] for x in j["writes"]]
    return dict(kind="백업" if k < 0 else KIND[k], opt=OPTS[oi], writes=len(v), framed=sum(x in ("Locked", "Scrambled") for x in v), seen=sorted(set(v)))

ONLY = sys.argv[1:]  # 일부만 볼 때: lockers threads relay harmless
run = lambda name, f, jobs: list(ex.map(f, jobs)) if not ONLY or name in ONLY else []
with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(4) as ex:
    d = pathlib.Path(t)
    B = run("lockers", bad, [(d, c, k, o, 0) for c in range(6) for k in range(3) for o in range(len(OPTS))])
    # 파일마다 스레드를 띄워 한꺼번에 잠그는 것. 700명령마다 번갈아 돌려 섞는 도중에 끊기게 한다
    P = run("threads", bad, [(d, c, k, o, 1) for c in range(6) for k in range(3) for o in (0, 2, 5)])
    L = run("relay", relay, [(d, c, k, r, o) for r in range(6) for c in range(6) for k in range(3) for o in [2 * ((c + k + r) % 2)]])
    G = run("harmless", good, [(d, k, o) for k in range(-1, 6) for o in range(len(OPTS))])
out = dict(lockers=B, threads=P, relay=L, harmless=G)
(R / "results").mkdir(exist_ok=True)
if not ONLY:
    (R / "results/culprit.json").write_text(json.dumps(out, ensure_ascii=False, indent=1))
for key in KEY:
    for c in CIPHER:
        s = [x for x in B if x["key"] == key and x["cipher"] == c]
        n = sum(x["writes"] for x in s)
        print(f'{key:6} {c:14} 쓰기 {n:4}  판정 {sum(x["verdict"] for x in s):4}  함수 {sum(x["func"] for x in s):4}  열쇠 {sum(x["keyok"] for x in s):4}', sorted({y for x in s for y in x["seen"]}))
print("쪽지를 '새로 썼다'로:", sum(x["note_ok"] for x in B), "/", len(B))
for x in KIND + ["백업"]:
    s = [y for y in G if y["kind"] == x]
    print(f'착한 {x}: 쓰기 {sum(y["writes"] for y in s)} 누명 {sum(y["framed"] for y in s)}', sorted({z for y in s for z in y["seen"]}))
s = lambda k: sum(x[k] for x in P)
print(f'스레드 여럿: 쓰기 {s("writes")} 판정 {s("verdict")} 함수 {s("func")} 열쇠 {s("keyok")} 제 파일만 {s("own")}')
for r in ROUTE:
    s = [x for x in L if x["route"] == r]
    n = lambda k, s=s: sum(x[k] for x in s)
    print(f'건네주기 {r:8} 쓰기 {n("writes")} 판정 {n("verdict")} 함수 {n("func")} 열쇠 {n("keyok")}', sorted({(x["cipher"], x["key"]) for x in s if x["keyok"] < x["writes"]}))
