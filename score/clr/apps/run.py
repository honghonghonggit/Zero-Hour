"""공개된 .NET 명령줄 프로그램이 가짜 PC에서 mono와 똑같이 도는지 잰다.
쓰는 법: python -I run.py 받은폴더 [--held|--all] [--save 이름] [--jobs 수] [이름에 든 글자…]
출력, 종료 코드, 남긴 파일이 모두 같아야 "돌아감"이다. 프로그램 셋 중 하나쯤은 이름의 해시로 떼어 두고, 만드는 동안에는 보지 않는다(--held로만 돌고 합계만 나온다).
mono를 두 번 돌려 서로 다른 줄(걸린 시간, 새로 뽑은 번호)과 파일은 견주지 않는다. 경로의 \\와 /, 작업 폴더의 이름은 한 모양으로 맞춘다."""
import concurrent.futures as cf
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ZH = os.environ.get('ZH', str(HERE / '../../../core/target/release/zh'))
LIMIT, STEPS = '6000000000', int(os.environ.get('STEPS', 60))
ROOT = pathlib.Path(sys.argv[1]).resolve()
opt = sys.argv[2:]
held_ = '--held' in opt
save = opt[opt.index('--save') + 1] if '--save' in opt else None
jobs = int(opt[opt.index('--jobs') + 1]) if '--jobs' in opt else 4
want = [a for i, a in enumerate(opt) if not a.startswith('--') and (i == 0 or opt[i - 1] not in ('--save', '--jobs'))]
sys.path.insert(0, str(HERE))
BESIDE = ['Mono.Security.dll', 'Commons.Xml.Relaxng.dll', 'Mono.Cecil.dll', 'ICSharpCode.SharpZipLib.dll', 'Mono.Options.dll', 'Mono.CSharp.dll', 'Mono.CompilerServices.SymbolWriter.dll', 'Mono.Posix.dll', 'Mono.CodeContracts.dll']
MASK = [(r'\d{4}-\d\d-\d\d[T ]\d\d:\d\d:\d\d(\.\d+)?(Z|[+-]\d\d:\d\d)?', '<때>'), (r'\d{1,2}/\d{1,2}/\d{4}( \d{1,2}:\d\d:\d\d( [AP]M)?)?', '<날>'), (r'(Mon|Tues|Wednes|Thurs|Fri|Satur|Sun)day, \d+ \w+ \d{4}( \d\d:\d\d:\d\d)?', '<날>'), (r'\b20[2-3]\d\b', '<해>')]

LONG = re.compile(r'(Mon|Tues|Wednes|Thurs|Fri|Satur|Sun)day, [A-Z][a-z]+ \d+, \S+ \d{1,2}:\d\d:\d\d [AP]M')


def held(app):
    return hashlib.sha1(app.encode()).digest()[0] % 3 == 0


def cases():
    for l in (HERE / 'cases.txt').read_text().splitlines():
        if l and l[0] != '#':
            p, args, inp = (x.strip() for x in l.split('|'))
            if ('--all' in opt or held(p.split('/')[0]) == held_) and (not want or any(w in p + ' ' + args for w in want)):
                yield p, args, inp


def split(s):
    return [a or b for a, b in re.findall(r'"([^"]*)"|(\S+)', s)]


def exe(p):
    a, e = p.split('/', 1)
    return pathlib.Path('/usr/lib/mono/4.5') / e if a == 'mono' else ROOT / 'x' / a / e


def room():
    """입력 폴더 하나. 저장소의 글 파일과 컴파일해 둔 시험용 DLL"""
    d = ROOT / 'room'
    if not d.exists():
        shutil.copytree(HERE / 'in', d)
        for x in (ROOT / 'in').iterdir():
            shutil.copytree(x, d / x.name)
    return d


def tidy(b, dirs):
    s = b.decode('utf8', 'replace').replace('\r\n', '\n').replace('\ufeff', '')
    for d in dirs:
        s = s.replace(d, '<방>')
    s = s.replace('\\', '/').replace('C:/t', '<방>').replace('C:/app', '<앱>')
    for a, b in MASK:
        s = re.sub(a, b, s)
    return s


def tree(d, was, dirs):
    out = {}
    for f in sorted(d.rglob('*')):
        n = str(f.relative_to(d))
        if f.is_file() and not ((was / n).exists() and (was / n).read_bytes() == f.read_bytes()):
            b = f.read_bytes()
            out[n] = hashlib.sha256(b if b'\0' in b[:4096] else tidy(b, dirs).encode()).hexdigest()[:16]
        elif f.is_dir() and not (was / n).exists():
            out[n] = '폴더'
    return out


def mono1(e, args, inp, tag):
    t = pathlib.Path(tempfile.mkdtemp(dir=ROOT / 'run'))
    shutil.copytree(room(), t / 'w')
    env = dict(PATH=os.environ['PATH'], LANG='en_US.UTF-8', HOME=str(t), TZ='UTC', TERM='dumb', TMPDIR=str(t))
    try:
        r = subprocess.run(['mono', str(e), *split(args)], cwd=t / 'w', env=env, input=(HERE / 'in' / inp).read_bytes() if inp else b'', stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=120)
        dirs = [str(t / 'w'), str(t)]
        out = [r.returncode, tidy(r.stdout, dirs).replace(str(e.parent), '<앱>'), tree(t / 'w', room(), dirs)]
    except subprocess.TimeoutExpired:
        out = [None, '', {}]
    shutil.rmtree(t)
    return out


def mono(p, args, inp):
    key = hashlib.sha256(json.dumps([p, args, inp, sorted((str(f.relative_to(room())), hashlib.sha256(f.read_bytes()).hexdigest()) for f in room().rglob('*') if f.is_file())]).encode()).hexdigest()[:20]
    f = ROOT / 'mono' / (key + '.json')
    if f.exists():
        return json.loads(f.read_text())
    a, b = mono1(exe(p), args, inp, 1), mono1(exe(p), args, inp, 2)
    la, lb = a[1].split('\n'), b[1].split('\n')
    shaky = [i for i, (x, y) in enumerate(zip(la, lb)) if x != y] if len(la) == len(lb) else None
    out = dict(code=a[0], out=a[1], files={k: v if b[2].get(k) == v else '흔들림' for k, v in a[2].items()}, shaky=shaky)
    f.write_text(json.dumps(out, ensure_ascii=False))
    return out


def ours(p, args, inp):
    d = pathlib.Path(tempfile.mkdtemp(dir=ROOT / 'run'))
    e = exe(p)
    if p.startswith('mono/'):  # mono의 도구 폴더에는 mono의 라이브러리가 함께 있다. 도구만 떼어 놓는다
        e = ROOT / 'x' / p.replace('.exe', '') / e.name
        if not e.exists():
            e.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(exe(p), e)
            for n in BESIDE:  # 닷넷 프레임워크에는 없고 mono에만 있는 라이브러리. 이 도구들이 기댄다
                if (exe(p).parent / n).exists():
                    shutil.copy(exe(p).parent / n, e.parent)
    try:
        r = subprocess.run([ZH, 'app', str(e), str(room()), str(d), str(HERE / 'in' / inp) if inp else '-', LIMIT, args], capture_output=True, timeout=STEPS, env=dict(os.environ, ZH_ALL='1'))
        out = dict(code=r.returncode, out=tidy(r.stdout, []), files=tree(d, room(), []), note=r.stderr.decode('utf8', 'replace')[-300:].strip())
    except subprocess.TimeoutExpired:
        out = dict(code=None, out='', files={}, note=f'{STEPS}초 안에 끝나지 않음')
    shutil.rmtree(d)
    return out


def one(c):
    w, z = mono(*c), ours(*c)
    # 가짜 PC의 시계는 늘 12월 25일이라 요일부터 적는 긴 날짜는 양쪽 다 가린다
    a, b = (LONG.sub('<긴날>', x['out']).split('\n') for x in (w, z))
    if w['shaky'] is None:
        same = True  # 줄 수까지 흔들리면 출력은 견줄 수 없다
    else:
        same = len(a) == len(b) and all(x == y for i, (x, y) in enumerate(zip(a, b)) if i not in w['shaky'])
    fw = w['files']
    files = fw.keys() == z['files'].keys() and all(v == '흔들림' or v == z['files'][k] for k, v in fw.items())
    code = w['code'] is not None and z['code'] is not None and w['code'] & 0xff == z['code'] & 0xff
    return c, w, z, [n for n, ok in (('code', code), ('out', same), ('files', files)) if not ok]


def main():
    for x in ('run', 'mono'):
        (ROOT / x).mkdir(exist_ok=True)
    room()
    with cf.ThreadPoolExecutor(jobs) as ex:
        res = list(ex.map(one, cases()))
    if held_:
        d = {}
        for c, w, z, bad in res:
            d.setdefault(c[0].split('/')[0], []).append(not bad)
        print(f'안 본 묶음: 문제 {sum(not r[3] for r in res)} / {len(res)}, 프로그램 {sum(all(v) for v in d.values())} / {len(d)}')
    else:
        for c, w, z, bad in res:
            if bad:
                last = next((l for l in reversed(z['out'].split('\n')) if 'xception' in l or 'rror' in l), '')
                print('✗', c[0], c[1][:50], bad, z['note'][:90].replace('\n', ' '), '·', last[:200])
        print(f'{sum(not r[3] for r in res)} / {len(res)}')
        if want and len(res) < 4:
            for c, w, z, bad in res:
                a, b = ROOT / 'a.txt', ROOT / 'b.txt'
                a.write_text(w['out']); b.write_text(z['out'])
                print(subprocess.run(['diff', a, b], capture_output=True, text=True).stdout[:int(os.environ.get('N', 1500))])
                print({k: (w['files'].get(k), z['files'].get(k)) for k in w['files'].keys() | z['files'].keys() if w['files'].get(k) not in (z['files'].get(k), '흔들림')})
    if save:
        (HERE / f'../../../results/{save}.json').write_text(json.dumps([dict(app=c[0], args=c[1], ok=not bad, bad=bad) for c, w, z, bad in res], ensure_ascii=False, indent=1) + '\n')


if __name__ == '__main__':
    main()
