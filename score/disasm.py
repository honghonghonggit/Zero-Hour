"""명령을 글자로 바꾸는 부분을 binutils의 objdump와 견준다. 범인 화면에 나오는 글자가 맞는지 보는 것이다.
python3 -I score/disasm.py [exe나 폴더…]   # 결과는 results/disasm.json. 없으면 시험 프로그램만 본다
표기만 다른 것(DWORD PTR, 앞에 붙는 0 따위)은 한 모양으로 맞춘 뒤 견준다. tzcnt와 lzcnt는 가짜 CPU가
"그런 명령은 없다"고 밝히는 것이라 옛 CPU처럼 bsf, bsr로 도는 것이 맞다. 본체가 모르는 명령은 따로 센다."""
import collections, concurrent.futures, json, pathlib, re, subprocess, sys, tempfile

R = pathlib.Path(__file__).resolve().parent.parent
DIS = R / "core/target/release/dis"
SAME = {"nopw": "nop", "nopl": "nop", "data16": "", "movabs": "mov", "retf": "ret", "jz": "je", "jnz": "jne", "wait": "fwait", "sal": "shl", "tzcnt": "bsf", "lzcnt": "bsr"}
SIZE = {"BYTE": "byte", "WORD": "word", "DWORD": "dword", "QWORD": "qword", "XMMWORD": "xmmword", "TBYTE": "tbyte", "OWORD": "xmmword"}


def number(s):
    return re.sub(r"0x[0-9a-f]+|\b[0-9]+\b", lambda m: hex(int(m[0], 0) & 0xffffffff), s)


def theirs(s, long):
    s = re.sub(r"\s*<[^>]*>|\s*#.*", "", s).strip()
    s = re.sub(r"^(?:(?:data16|cs|ds|es|ss|bnd|notrack|rex(?:\.\w+)?|repz(?= ret)|repz(?= nop)|repz(?= jmp)|repz(?= call))\s+)+", "", s)
    s = re.sub(r"\b([A-Z]+) PTR ", lambda m: SIZE.get(m[1], m[1]) + " ", s)
    s = re.sub(r"\b(?:ds|cs|ss|es):(?=0x)([0-9a-fx]+)", r"[\1]", s) if not re.search(r"^(jmp|call)\s+0x", s) else s
    s = re.sub(r"\b(fs|gs):(0x[0-9a-f]+)", r"\1:[\2]", s)
    s = re.sub(r"\b(?:ds|cs|ss|es):\[", "[", s)
    s = s.replace("*1", "")
    # 뛰는 곳은 0x 없이 적혀 있다. eiz는 "더할 레지스터 없음"이다
    s = re.sub(r"^((?:j\w+|call|loop\w*)\s+)(?:0x)?([0-9a-f]+)$", r"\g<1>0x\2", s).replace("movabs", "mov")
    s = re.sub(r"\+[er]iz(\*\d)?|[er]iz\+", "", s)
    s = re.sub(r"^(?:rep\w* (?!movs|cmps|stos|lods|scas)|(?:addr32|rex\.\w+) )+", "", s)  # 뜻 없는 앞머리
    if "[" not in s:
        s = re.sub(r"^[fg]s ", "", s)
    if re.match("prefetch|pause|bnd|endbr|xlat", s):
        return {"x": "xlat"}.get(s[0], "nop")
    if m := re.match(r"(rep|repz|repnz) (movs|cmps|stos|lods|scas) (\w+) ", s):
        return {"rep": "rep ", "repz": "repe ", "repnz": "repne "}[m[1]] + m[2] + m[3][0]
    if m := re.match(r"(movs|cmps|stos|lods|scas)\s+(?:(\w+) )?", s):
        if "[" in s and not re.search("xmm", s):
            w = re.search(r"\b(byte|word|dword|qword) ", s)
            return m[1] + (w[1][0] if w else "b")
    if s.startswith("nop"):
        return "nop"
    return s


def shape(s):
    s = re.sub(r"\s+", " ", s.lower()).replace(", ", ",").strip()
    if s in ("xchg ax,ax",):
        return "nop"
    s = re.sub(r"\[([^\]]*)\]", lambda m: "[" + re.sub(r"[-+]0x0\b", "", re.sub(r"-(0x[0-9a-f]+|\d+)", lambda n: "+" + hex(-int(n[1], 0) & 0xffffffff), m[1])) + "]", s)
    s = re.sub(r",-(0x[0-9a-f]+|\d+)", lambda n: "," + hex(-int(n[1], 0) & 0xffffffff), s)
    s = re.sub(r" -(0x[0-9a-f]+|\d+)", lambda n: " " + hex(-int(n[1], 0) & 0xffffffff), s)
    s = re.sub(r"0x[0-9a-f]+|(?<![\w(])[0-9]+\b", lambda m: hex(int(m[0], 0) & (0xffffffffffffffff if s.startswith("mov ") and "[" not in s and int(m[0], 0) >> 31 != 0x1ffffffff else 0xffffffff)), s)
    # 크기는 레지스터가 이미 말해 준다
    s = re.sub(r"\b(?:byte|word|dword|qword|xmmword|tbyte|fword) ", "", s)
    s = re.sub(r"\[(\w+)\+(\w+)\+", lambda m: "[" + m[0][1:] if m[2].startswith("0x") else "[" + "+".join(sorted((m[1], m[2]))) + "+", s)
    s = re.sub(r"\[(\w+)\+(\w+)\]", lambda m: m[0] if m[2].startswith("0x") else "[" + "+".join(sorted((m[1], m[2]))) + "]", s)
    w = s.split(" ", 1)
    w[0] = SAME.get(w[0], w[0])
    s = " ".join(w).strip()
    s = re.sub(r"^(rol|ror|rcl|rcr|shl|shr|sar) ([^,]+)$", r"\1 \2,0x1", s)
    s = re.sub(r"^(rol|ror|rcl|rcr|shl|shr|sar) (.+),1$", r"\1 \2,0x1", s)
    a = re.match(r"^(test|xchg) (.+),(.+)$", s)
    return f"{a[1]} {','.join(sorted((a[2], a[3])))}" if a else s


def run(exe):
    head = exe.read_bytes()
    pe = int.from_bytes(head[60:64], "little")
    long = head[pe + 4 : pe + 6] == b"\x64\x86"
    text = subprocess.run(["x86_64-w64-mingw32-objdump", "-d", "-j", ".text", "-M", "intel", "-w", str(exe)], capture_output=True, text=True, errors="replace").stdout
    rows = {}
    for a, b, s in re.findall(r"^\s*([0-9a-f]+):\t((?:[0-9a-f]{2} )+)\s*\t(.+)$", text, re.M):
        b = b.replace(" ", "")
        if "(bad)" not in s and s.strip() not in ("rep", "repz", "repnz", "lock", "cs", "ds"):
            rows.setdefault(b if not re.search(r"^(j|call|loop)|rip", s) else b + a[-3:], (int(a, 16) & 0xffffffff, b, s))
    rows = list(rows.values())[:60000]  # 한 프로그램이 점수를 차지하지 않게
    out = subprocess.run([DIS, "64" if long else "32"], input="".join(f"{a:x} {b}\n" for a, b, _ in rows), capture_output=True, text=True, check=True).stdout.splitlines()
    good = unknown = 0
    bad = []
    for (a, b, s), o in zip(rows, out):
        n, mine = o.split(" ", 1)
        if mine == "?":
            unknown += 1
            continue
        t = theirs(s, long)
        if m := re.search(r"#\s*(0x)?([0-9a-f]+)", s):  # rip에서 잰 거리는 도착하는 주소로
            t = re.sub(r"\[rip[^\]]*\]", f"[0x{int(m[2], 16) & 0xffffffff:x}]", t)
        x, y = shape(t.replace("lock ", "")), shape(mine)
        if t.startswith("f") and mine == "fwait":  # fstsw는 기다리기와 fnstsw를 붙여 부르는 이름이다
            continue
        if ".byte" in s or t in ("addr32", "rex", "lock"):
            continue
        if x == y and int(n) == len(b) // 2:
            good += 1
        else:
            bad.append((b, s, mine, x, y))
    return long, good, unknown, bad


def tried(p):
    if p.stat().st_size > 6 << 20:  # objdump의 글이 수백 MB가 된다
        return None
    try:
        return run(p)
    except (subprocess.CalledProcessError, IndexError):
        return None


todo = [p for a in sys.argv[1:] if not a.startswith("-") for p in ([pathlib.Path(a)] if pathlib.Path(a).is_file() else sorted(pathlib.Path(a).rglob("*.exe")))]
sums = {}
kinds = collections.Counter()
show = {}
with tempfile.TemporaryDirectory() as t:
    for cc in ("i686", "x86_64"):
        for o in ("-O0", "-O2", "-O3 -march=nehalem"):
            e = pathlib.Path(t) / f"{cc}{o[:3]}.exe"
            subprocess.run([f"{cc}-w64-mingw32-gcc", *o.split(), "-w", "-static", str(R / "score/crypt.c"), "-o", str(e), "-lbcrypt", "-lcrypt32"], check=True)
            todo.append(e)
    pool = concurrent.futures.ProcessPoolExecutor()
    for r in pool.map(tried, todo):
        if not r:
            continue
        long, g, u, bad = r
        s = sums.setdefault("64비트" if long else "32비트", {"프로그램": 0, "같음": 0, "다름": 0, "모르는 명령": 0})
        s["프로그램"] += 1; s["같음"] += g; s["다름"] += len(bad); s["모르는 명령"] += u
        for b in bad:
            k = b[2].split(" ")[0] + "/" + b[1].split(" ")[0]
            kinds[k] += 1
            show.setdefault(k, b)
if "--save" in sys.argv:
    (R / "results/disasm.json").write_text(json.dumps(sums, ensure_ascii=False, indent=1) + "\n")
print(json.dumps(sums, ensure_ascii=False))
for k, n in kinds.most_common(40):
    print(n, *show[k], sep=" | ")
