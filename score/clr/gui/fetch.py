"""apps.txt의 공개 .NET 창 프로그램을 SourceForge에서 받아 푼다. 저장소에는 주소와 지문만 둔다.
쓰는 법: python3 -I score/clr/gui/fetch.py 받을폴더   필요: curl, 7z"""
import concurrent.futures as cf, hashlib, pathlib, subprocess, sys, tempfile, urllib.parse

OUT = pathlib.Path(sys.argv[1])


def one(r):
    name, folder, exe, project, file, size, sha = r
    p = OUT / folder / exe
    if not p.exists():
        with tempfile.TemporaryDirectory() as t:
            f = pathlib.Path(t) / 'a'
            subprocess.run(['curl', '-sL', '-m', '240', '--retry', '2', '-o', f, f'https://downloads.sourceforge.net/project/{project}' + urllib.parse.quote(file)])
            subprocess.run(['7z', 'x', '-y', '-bso0', '-bse0', f"-o{OUT / folder.split('/')[0]}", f], capture_output=True, stdin=subprocess.DEVNULL)
    if not p.exists() or hashlib.sha256(p.read_bytes()).hexdigest() != sha:
        return f'받지 못했거나 내용이 다름: {name}'


rows = {r.split('\t')[1].split('/')[0]: [] for r in (pathlib.Path(__file__).parent / 'apps.txt').read_text().splitlines() if r and r[0] != '#'}
for r in (pathlib.Path(__file__).parent / 'apps.txt').read_text().splitlines():
    if r and r[0] != '#':
        rows[r.split('\t')[1].split('/')[0]].append(r.split('\t'))
with cf.ThreadPoolExecutor(4) as ex:  # 한 꾸러미에 프로그램이 둘이면 차례로
    bad = [b for l in ex.map(lambda v: [one(r) for r in v], rows.values()) for b in l if b]
print(*bad or ['모두 준비됨'], sep='\n')
