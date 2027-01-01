#!/usr/bin/env python3
"""범인 찾기 채점(스크립트). samples/js/ways.js의 W를 바꾸며 돌려, 쓰거나 보낸 내용이 어느 파일에서 왔는지, 잠갔는지, 열쇠는 어디서 났는지,
범인을 자바스크립트 함수 이름과 줄 번호로 맞히는지 센다. 정답은 스크립트를 쓴 사람이 안다. 찾았다는 바이트가 맞는지는 원본의 한 바이트를 뒤집고 다시 돌려 확인한다.
python3 score/culprit-js.py [judge] [방법 번호,…]   결과: results/culprit-js.json(인자가 없을 때만 적는다)"""
import json, pathlib, random, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
R = pathlib.Path(__file__).resolve().parent.parent
JUDGE = sys.argv[1] if len(sys.argv) > 1 else R / "core/target/release/judge"
SRC = (R / "samples/js/ways.js").read_text()
LINES = SRC.split("\n")
# 잠그는 방법: (이름, 범인, 그 줄에 있는 글자, 열쇠가 난 곳)
RND = "Math.random"
LOCK = {0: ("반복 xor", "mixXor", "^ k[", RND), 1: ("더하기", "mixAdd", "+ k[", RND), 2: ("RC4", "mixRc4", "^ s[", RND), 3: ("물건에 든 함수", "mix", "^= k[", RND),
        4: ("replace에 넘긴 이름 없는 함수", "mixReplace 안의 이름 없는 함수", "^ k[", RND), 5: ("지금 시각이 열쇠", "mixXor", "^ k[", "clock"), 6: ("적어 둔 숫자가 열쇠", "mixXor", "^ k[", "script"),
        7: ("적어 둔 글자가 열쇠", "mixXor", "^ k[", "script"), 8: ("서버가 준 열쇠", "mixXor", "^ k[", "net"), 9: ("eval로 만든 함수", "inner", None, RND),
        10: ("새 이름으로 쓰고 원본 지우기", "mixXor", "^ k[", RND), 11: ("앞의 600바이트만 잠그기", "mixXor", "^ k[", RND)}
KIND = {20: "그대로 옮겨 쓰기", 21: "CopyFile", 22: "직접 만든 base64", 23: "16진수", 24: "대문자", 25: "거꾸로", 26: "크기만 적기", 27: "앞부분만 옮기기", 28: "줄마다 번호", 29: "색 뒤집기",
        30: "XML로 base64", 31: "16진수로 보내기", 32: "시각과 난수를 붙인 일지"}
NAME = {**{k: v[0] for k, v in LOCK.items()}, **KIND}
NONE = {26, 32}  # 파일의 내용이 들어가지 않는 것
short = lambda p: p.split("/")[-1]
made = lambda q: {short(s["path"]) for s in q["sources"] if s["kind"] == "file"}

def judge(d, w, flip=None):
    f = d / f"{w}.js"
    a = [JUDGE, f] + (["100000", "0", flip] if flip else [])
    j = json.loads(subprocess.run(a, capture_output=True, text=True, check=True).stdout)
    return [q for q in j["writes"] + j["sent"] if not (w == 8 and q["kind"] == "send")]  # 8이 보내는 것은 열쇠를 달라는 말
def want(w, q):
    if w in NONE: return set()
    p = short(q["path"])
    return {"a.bin"} if p.startswith("a.bin") else {"b.txt"} if p.startswith("b.txt") else {"a.bin", "b.txt"}
def blame(w, q):
    _, who, text, key = LOCK[w]
    m, at = q["mix"] or {}, [s for s in q["sources"] if s["kind"] != "file"]
    name = (m.get("name") or "").split("(")[0] == who
    line = m.get("eip", 0) > 0 and (text is None or text in LINES[m["eip"] - 1])
    k = any({"clock": s["kind"] == "clock" and s["api"] != RND, "net": s["kind"] == "net", "script": s["kind"] == "baked" and s["api"] == "script", RND: s["api"] == RND}[key] for s in at)
    return q["verdict"] == ("Scrambled" if key == "script" else "Locked"), name, line, k

def sort(job):
    d, w = job
    v = judge(d, w); b = [blame(w, q) for q in v] if w in LOCK else []
    outs = {}
    for q in v:
        outs.setdefault(q["path"], [set(), want(w, q)])[0].update(made(q))
    return dict(way=NAME[w], lock=w in LOCK, writes=len(v), wrong=sum(not made(q) <= want(w, q) for q in v), outs=sum(bool(b) for _, b in outs.values()), found=sum(a == b for a, b in outs.values() if b),
                mixed=len(b), **{k: sum(x[i] for x in b) for i, k in enumerate(("verdict", "name", "line", "key"))}, accused=0 if w in LOCK else sum(q["verdict"] in ("Locked", "Scrambled") for q in v))
def flip(job):
    """짚은 바이트를 뒤집으면 결과가 달라져야 하고, 짚지 않은 바이트를 뒤집으면 그대로여야 한다"""
    d, w = job
    rnd, base, res = random.Random(w), judge(d, w), dict(way=NAME[w], lock=w in LOCK, claimed=0, real=0, other=0, moved=0)
    for f in ("a.bin", "b.txt"):
        at = [{i for s in q["sources"] if short(s["path"]) == f for i in s["at"]} for q in base]
        every = set().union(*at); rest = sorted(set(range(6000)) - every)  # 두 파일 모두 6,000바이트는 넘는다
        for i in rnd.sample(sorted(every), min(3, len(every))) + rnd.sample(rest, min(2, len(rest))):
            new = judge(d, w, f"{f}:{i}")
            for k, q in enumerate(base):
                hit, moved = i in at[k], k >= len(new) or new[k]["sum"] != q["sum"]
                if hit: res["claimed"] += 1; res["real"] += moved
                elif i not in every: res["other"] += 1; res["moved"] += moved
    return res

with tempfile.TemporaryDirectory() as t, ThreadPoolExecutor(4) as ex:
    d = pathlib.Path(t)
    ways = [int(w) for w in sys.argv[2].split(",")] if len(sys.argv) > 2 else list(NAME)
    for w in ways:
        (d / f"{w}.js").write_text(re.sub(r"^var W = 0;$", f"var W = {w};", SRC, count=1, flags=re.M))
    A = list(ex.map(sort, [(d, w) for w in ways])); B = list(ex.map(flip, [(d, w) for w in ways]))
if len(sys.argv) < 2:
    (R / "results/culprit-js.json").write_text(json.dumps(dict(sources=A, flips=B), ensure_ascii=False, indent=1))
for a, b in zip(A, B):
    print(f'{a["way"]:22} 파일 {a["found"]}/{a["outs"]} 엉뚱 {a["wrong"]}/{a["writes"]} 판정 {a["verdict"]} 이름 {a["name"]} 줄 {a["line"]} 열쇠 {a["key"]} /{a["mixed"]} 누명 {a["accused"]} 짚은 {b["real"]}/{b["claimed"]} 안 짚은 {b["moved"]}/{b["other"]}')
