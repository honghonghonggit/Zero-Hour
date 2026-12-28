#!/usr/bin/env python3
"""범인 찾기 채점. 정답을 아는 견본을 여러 방식으로 컴파일해 지목한 함수와 열쇠가 맞는지 센다.
정답은 심볼 표에서 온다. 가짜 PC에는 심볼을 지운 exe를 넣는다. 필요: gcc-mingw-w64-i686
BITS=64를 앞에 붙이면 같은 견본을 64비트로 만들어 채점하고 results/culprit64.json에 적는다."""
import json, os, pathlib, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
R = pathlib.Path(__file__).resolve().parent.parent
W64 = os.environ.get("BITS") == "64"
CC, NM, STRIP = (("x86_64" if W64 else "i686") + "-w64-mingw32-" + x for x in ("gcc", "nm", "strip"))
subprocess.run(["cargo", "build", "--release", "--bins", "-q"], cwd=R / "core", check=True)
ZH = R / "core/target/release/judge"

def build(d, src, name, opt, defs, libs=()):
    e = d / f"{name}.exe"
    subprocess.run([CC, *opt.split(), "-w", "-mwindows", "-finput-charset=UTF-8", *defs, str(R / "samples" / src), "-o", str(e), "-ladvapi32", *libs], check=True)
    # 64비트는 이름 앞에 밑줄이 없고, 가짜 PC는 주소의 아래쪽 32비트 자리에 올린다
    syms = sorted((int(a, 16) & 0xffffffff, "_" * W64 + n) for a, _, n in re.findall(r"^([0-9a-f]+) (\w) (\S+)$", subprocess.run([NM, str(e)], capture_output=True, text=True, check=True).stdout, re.M))
    subprocess.run([STRIP, str(e)], check=True)
    return e, syms

def spans(syms, name):
    """컴파일러가 같은 함수를 여러 벌로 나누기도 한다(name.constprop.0 등). 모두 정답이다."""
    for i, (a, n) in enumerate(syms):
        if n == name or n.startswith(name + "."):
            yield a, next(s[0] for s in syms[i + 1:] if s[0] > a)

CIPHER = ["더하고 돌리는 흐름 암호", "반복 xor", "XTEA", "RC4(표)", "바이트 더하기", "이어지는 블록"]
KEY = ["난수", "시계", "박힌 값"]
KIND = ["색 뒤집기", "표로 밝기", "대문자", "합치기(시각·난수 이름표)", "16진수로", "간단한 압축", "파일 지문(SHA-256)", "설정 지키기(DPAPI)", "받은 소식 붙이기"]
OPTS = ["-O0", "-O1", "-O2", "-Os", "-O3 -funroll-loops", "-O2 -march=nehalem -fomit-frame-pointer" if W64 else "-O2 -march=pentium4 -mno-sse -fomit-frame-pointer"]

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

WAY = [["옛 함수 AES-256", "옛 함수 3DES", "옛 함수 RC4"], ["새 함수 AES-256", "새 함수 3DES", "새 함수 AES-256 GCM"]]
def windows(job):
    """직접 만든 암호 대신 윈도우의 암호 함수로 잠근다. 부른 함수, 열쇠의 값, 열쇠가 태어난 곳이 모두 맞아야 한다."""
    d, a, g, k, oi, extra = job
    e, syms = build(d, "winlock.c", f"w{a}{g}{k}{oi}{extra}", OPTS[oi], [f"-DAPI={a}", f"-DALG={g}", f"-DKEY={k}"] + [f"-D{extra}"] * bool(extra), ["-lbcrypt"])
    j = json.loads(subprocess.run([ZH, e], capture_output=True, text=True, check=True).stdout)
    f = {o: list(spans(syms, n)) for o, n in ((0, "_seal"), (1, "_unseal"), (2, "_wrap_key"))}
    word = [z for n in ("_g_pass", "_g_salt") for p, q in spans(syms, n) for z in range(p, q)]  # 열쇠는 암호말과 소금에서만 나온다
    true = j["left"]["C:/Zero-Hour/Desktop/열쇠.txt"].split()[-1]
    w = [x for x in j["writes"] if "Desktop" not in x["path"]]
    ok = [0, 0, 0]
    for x in w:
        c = x["cipher"] or dict(open=0, rsa=0, key="", **{"from": []})
        # 싼 열쇠는 새로 쓴 것이고, 푸는 것은 잠그는 것이 아니다
        ok[0] += x["verdict"] == ("New" if c["rsa"] else "Changed" if c["open"] else "Scrambled" if k == 2 else "Locked")
        ok[1] += bool(x["mix"]) and any(p <= x["mix"]["eip"] < q for p, q in f[2 if c["rsa"] else int(c["open"])])
        born = [s for s in c["from"] if s["kind"] == ["random", "clock", "baked"][k]]
        if c["rsa"]:  # 싼 내용이 바로 그 열쇠여야 한다
            ok[2] += any(s["kind"] == ["random", "clock", "baked"][k] for s in x["sources"])
        else:
            ok[2] += c["key"] == true and bool(born) and (k < 2 or all(z in word for s in born for z in s["addrs"]) and sum(len(s["addrs"]) for s in born) >= 27)
    return dict(way=WAY[a][g], key=KEY[k], opt=OPTS[oi], extra=extra, writes=len(w), verdict=ok[0], func=ok[1], keyok=ok[2], seen=sorted({x["verdict"] for x in w}))

PATH = ["소켓으로 웹", "wininet", "winhttp", "ftp로 올리기", "메일", "UDP 조각"]
SHAPE = ["그대로", "난수 열쇠로 섞어서", "base64로", "16진수로"]
def courier(job):
    """문서와 사진을 밖으로 보낸다. 내용이 나간 것마다 어느 파일이었는지 맞혀야 하고, 인사말이나 크기를 보고 파일이 나갔다고 하면 누명이다."""
    d, y, r, oi, size = job
    e, _ = build(d, "courier.c", f"c{y}{r}{oi}{size}", OPTS[oi], [f"-DWAY={y}", f"-DWRAP={r}"] + ["-DONLY_SIZE"] * size, ["-lws2_32", "-lwininet", "-lwinhttp"])
    j = json.loads(subprocess.run([ZH, e], capture_output=True, text=True, check=True).stdout)
    files = lambda x: {s["path"].split("/")[-1] for s in x["sources"] if s["kind"] == "file"}
    body = [x for x in j["sent"] if not size and (x["len"] >= 1000 or x["path"].endswith(":5353"))]
    talk = [x for x in j["sent"] if x not in body]
    # UDP는 500바이트씩 나눠 간다. 두 파일 모두 앞의 4096바이트를 읽는다
    each = -(-[4096, 4096, 5464, 8192][r] // 500) if y == 5 else 1
    want = [] if size else [{"b.txt"}] * each + [{"a.bin"}] * each
    assert len(body) == len(want), (job, len(body), len(want))
    return dict(way=PATH[y], shape="크기만" if size else SHAPE[r], opt=OPTS[oi], sends=len(body), file=sum(files(x) == z for x, z in zip(body, want)),
                verdict=sum(x["verdict"] == ["Copied", "Locked", "Changed", "Changed"][r] for x in body), talk=len(talk), framed=sum(bool(files(x)) for x in talk), seen=sorted({x["verdict"] for x in body}))

def served(job):
    """열쇠를 서버에서 받아 와 잠그는 것"""
    d, c, oi = job
    e, syms = build(d, "locker.c", f"s{c}{oi}", OPTS[oi], [f"-DCIPHER={c}", "-DKEY=3"], ["-lwininet"])
    j = json.loads(subprocess.run([ZH, e], capture_output=True, text=True, check=True).stdout)
    f = list(spans(syms, "_mix_bytes"))
    w = [x for x in j["writes"] if "읽어보세요" not in x["path"]]
    return dict(cipher=CIPHER[c], opt=OPTS[oi], writes=len(w), verdict=sum(x["verdict"] == "Locked" for x in w), func=sum(bool(x["mix"]) and any(a <= x["mix"]["eip"] < b for a, b in f) for x in w),
                keyok=sum(any(s["kind"] == "net" for s in x["sources"]) for x in w), seen=sorted({x["verdict"] for x in w}))

def good(job):
    d, k, oi = job
    src, defs = ("backup.c", []) if k < 0 else ("harmless.c", [f"-DKIND={k}"])
    e, _ = build(d, src, f"g{k}{oi}", OPTS[oi], defs, ["-lcrypt32", "-lwininet"])
    j = json.loads(subprocess.run([ZH, e], capture_output=True, text=True, check=True).stdout)
    v = [x["verdict"] for x in j["writes"]]
    return dict(kind="백업" if k < 0 else KIND[k], opt=OPTS[oi], writes=len(v), framed=sum(x in ("Locked", "Scrambled") for x in v), seen=sorted(set(v)))

ONLY = sys.argv[1:]  # 일부만 볼 때: lockers threads relay windows courier served harmless
run = lambda name, f, jobs: list(ex.map(f, jobs)) if not ONLY or name in ONLY else []
with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(4) as ex:
    d = pathlib.Path(t)
    B = run("lockers", bad, [(d, c, k, o, 0) for c in range(6) for k in range(3) for o in range(len(OPTS))])
    # 파일마다 스레드를 띄워 한꺼번에 잠그는 것. 700명령마다 번갈아 돌려 섞는 도중에 끊기게 한다
    P = run("threads", bad, [(d, c, k, o, 1) for c in range(6) for k in range(3) for o in (0, 2, 5)])
    L = run("relay", relay, [(d, c, k, r, o) for r in range(6) for c in range(6) for k in range(3) for o in [2 * ((c + k + r) % 2)]])
    W = run("windows", windows, [(d, a, g, k, o, "") for a in range(2) for g in range(3) for k in range(3) for o in (0, 2, 4)] + [(d, a, g, k, 3, x) for a in range(2) for g in range(3) for k, x in ((g, "UNDO"), (0, "WRAP")) if a == 0 or x == "UNDO"])
    C = run("courier", courier, [(d, y, r, o, 0) for y in range(6) for r in range(4) for o in (0, 2, 4)] + [(d, y, 0, o, 1) for y in range(6) if y != 3 for o in (0, 2, 4)])
    S = run("served", served, [(d, c, o) for c in range(6) for o in (0, 2, 5)])
    G = run("harmless", good, [(d, k, o) for k in range(-1, 9) for o in range(len(OPTS))])
out = dict(lockers=B, threads=P, relay=L, windows=W, courier=C, served=S, harmless=G)
(R / "results").mkdir(exist_ok=True)
if not ONLY:
    (R / f"results/culprit{'64' * W64}.json").write_text(json.dumps(out, ensure_ascii=False, indent=1))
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
for y in sum(WAY, []):
    s = [x for x in W if x["way"] == y]
    n = lambda k, s=s: sum(x[k] for x in s)
    print(f'윈도우 암호 {y:16} 쓰기 {n("writes")} 판정 {n("verdict")} 함수 {n("func")} 열쇠 {n("keyok")}', [(x["key"], x["opt"], x["extra"], x["seen"]) for x in s if min(x["verdict"], x["func"], x["keyok"]) < x["writes"]])
for r in ROUTE:
    s = [x for x in L if x["route"] == r]
    n = lambda k, s=s: sum(x[k] for x in s)
    print(f'건네주기 {r:8} 쓰기 {n("writes")} 판정 {n("verdict")} 함수 {n("func")} 열쇠 {n("keyok")}', sorted({(x["cipher"], x["key"]) for x in s if x["keyok"] < x["writes"]}))
for y in PATH:
    s = [x for x in C if x["way"] == y]
    n = lambda k, s=s: sum(x[k] for x in s)
    print(f'보내기 {y:12} 내용 {n("sends")} 파일 {n("file")} 판정 {n("verdict")} · 인사말과 크기 {n("talk")} 누명 {n("framed")}', [(x["shape"], x["opt"], x["seen"]) for x in s if min(x["file"], x["verdict"]) < x["sends"]])
for c in CIPHER:
    s = [x for x in S if x["cipher"] == c]
    n = lambda k, s=s: sum(x[k] for x in s)
    print(f'서버가 준 열쇠 {c:14} 쓰기 {n("writes")} 판정 {n("verdict")} 함수 {n("func")} 열쇠 {n("keyok")}', sorted({z for y in s for z in y["seen"]}))
