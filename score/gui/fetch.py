"""wild-*.txt에 적힌 프로그램을 SourceForge에서 받아 푼다. 프로그램은 저장소에 싣지 않는다. 필요: curl, 7z
python3 score/gui/fetch.py score/gui/wild-a.txt 풀곳
이 목록은 portableapps 프로젝트의 폴더 460개를 섞고(씨앗 4) 앞의 300개를 열어, 32비트 창 프로그램이 든 103개를 모두 넣은 것이다.
이미 쓰던 프로그램과 40MB가 넘는 것은 뺐고, 돌려 보고 고른 것이 아니다. 앞의 44개가 a, 나머지를 반으로 나눈 것이 b와 c다."""
import concurrent.futures as cf, hashlib, pathlib, subprocess, sys, tempfile, urllib.parse

OUT = pathlib.Path(sys.argv[2])


def one(line):
    where, file, size, sha = line.split("\t")
    root, exe = where.split("|")
    if not (OUT / root / exe).exists():
        with tempfile.TemporaryDirectory() as t:
            f = pathlib.Path(t) / "a.exe"
            subprocess.run(["curl", "-sL", "-m", "300", "--retry", "2", "-o", f, "https://downloads.sourceforge.net/project/portableapps" + urllib.parse.quote(file)])
            if not f.exists() or f.stat().st_size != int(size):
                return f"못 받음: {file}"
            subprocess.run(["7z", "x", "-y", "-bso0", "-bse0", f"-o{OUT / root.split('/')[0]}", f], capture_output=True)
    p = OUT / root / exe
    if not p.exists() or hashlib.sha256(p.read_bytes()).hexdigest() != sha:
        return f"내용이 다름: {where}"


lines = [l.rstrip("\n") for l in open(sys.argv[1], encoding="utf8") if l.strip() and l[0] != "#"]
with cf.ThreadPoolExecutor(4) as ex:
    bad = [r for r in ex.map(one, lines) if r]
print(*bad, sep="\n") if bad else print("모두 준비됨:", len(lines))
