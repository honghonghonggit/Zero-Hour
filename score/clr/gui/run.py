"""공개된 .NET 창 프로그램을 mono와 가짜 PC에서 켜고 견준다. 프로그램은 fetch.py로 받는다.
쓰는 법: python3 -I score/clr/gui/run.py 받은폴더 [--held] [--save 이름] [이름…]
- 떴다: 프로그램을 그대로 켰을 때 창이 보이고, 받지 않은 예외로 끝나거나 오류 알림창이 먼저 나오지 않았다.
- 같은 부품: look.cs로 켜서 적은 부품 나무(종류, 글, 보임, 켜짐)가 mono의 것과 같은 줄 수.
--held는 만드는 동안 보지 않는 '안 본 문제'만 돌리고 합계만 보여 준다.
필요: mono 6.8, mcs, xvfb, unshare. 남의 프로그램이라 mono 쪽은 네트워크를 끊고 빈 집 폴더에서 켠다."""
import concurrent.futures as cf, difflib, json, os, pathlib, re, shutil, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
TOP = HERE.parent.parent.parent
ZH = os.environ.get('ZH') or TOP / 'core/target/release/zh'
opt = sys.argv[2:]
save = opt.pop(opt.index('--save') + 1) if '--save' in opt else None
held = '--held' in opt
names = [o for o in opt if not o.startswith('--')]
ROOT = pathlib.Path(sys.argv[1])
T = pathlib.Path(os.environ.get('NETGUI_OUT') or tempfile.mkdtemp())
# 새 네트워크 칸에서는 제 컴퓨터(lo)도 꺼져 있다. mono의 창 코드가 그리로 말을 걸어서 그것만 켠다
LO = 'import fcntl,os,socket,struct; fcntl.ioctl(socket.socket(socket.AF_INET, socket.SOCK_DGRAM), 0x8914, struct.pack("16sh", b"lo", 1) + bytes(22)); os.execvp("mono", ["mono", "zh-look.exe"])'
MS = 40000  # 가짜 PC에서 기다릴 시간. 시계가 명령 수로 가서 진짜보다 넉넉히 준다


def go(a, timeout, **k):
    """시간을 넘기면 끊고 그때까지 나온 것을 쓴다"""
    p = subprocess.Popen(a, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True, **k)
    try:
        return p.communicate(timeout=timeout)[0].decode('utf8', 'replace')
    except subprocess.TimeoutExpired:
        os.killpg(p.pid, 9)
        return p.communicate()[0].decode('utf8', 'replace') + '\n[시간 넘김]'


def one(r):
    name, folder, exe = r[:3]
    d = T / name
    shutil.rmtree(d, ignore_errors=True)
    out = {}
    for who in ('mono', 'zh'):  # 설정 파일을 남기는 프로그램이 있어 사본을 따로 준다
        shutil.copytree(ROOT / folder, d / who)
        shutil.copy(T / 'look.exe', d / who / 'zh-look.exe')
        if (c := d / who / (exe + '.config')).exists():
            shutil.copy(c, d / who / 'zh-look.exe.config')
        (d / who / 'zh-look.txt').write_text(f"{exe}\n{6000 if who == 'mono' else MS}\n")
    (d / 'home').mkdir()
    env = {'PATH': os.environ['PATH'], 'HOME': str(d / 'home'), 'LANG': 'en_US.UTF-8', 'DISPLAY': ':96'}
    out['mono'] = go(['unshare', '-rn', 'python3', '-Ic', LO], 40, cwd=d / 'mono', env=env)
    out['zh'] = go([ZH, 'gui', d / 'zh/zh-look.exe', T / 'look.s', d / 'l_'], 110)
    self = go([ZH, 'gui', ROOT / folder / exe, T / 'self.s', d / 's_'], 110)
    for k, v in {**out, 'self': self}.items():
        (T / f'{name}.{k}').write_text(v)
    shutil.rmtree(d / 'mono')
    shutil.rmtree(d / 'zh')
    tree = lambda s: [l for l in s.splitlines() if re.match(r'@\d', l)]
    a, b = tree(out['mono']), tree(out['zh'])
    hit = sum(m.size for m in difflib.SequenceMatcher(None, a, b, False).get_matching_blocks())
    wins = [l.split('\t') for l in self.splitlines() if re.match(r'0\t', l)]
    up = any(len(w) == 8 and w[3] == '1' and int(w[6]) > 60 and 'Unhandled exception' not in self for w in wins)
    find = lambda t: [e[:200] for e in re.findall(r'^\[알림창\].*|^@(?:died|thrown) .*|^Unhandled [Ee]xception.*|^\[Some\(Crash.*', t, re.M)]
    err = find(self)  # 떴는지는 프로그램을 그대로 켠 쪽만 보고 정한다
    return name, {'떴다': up and not any('xception' in e for e in err), 'mono 줄': len(a), '가짜 PC 줄': len(b), '같은 줄': hit, '완전히 같음': bool(a) and a == b, '오류': (err + find(out['zh']))[:3]}


seen, unseen = [[l.split('\t') for l in part.splitlines() if l and l[0] != '#'] for part in (HERE / 'apps.txt').read_text().split('# 안 본 문제\n')]
rows = unseen if held else [r for r in seen if not names or r[0] in names]
subprocess.run(['mcs', '-langversion:latest', '-platform:x86', '-r:System.Windows.Forms', '-r:System.Drawing', f"-out:{T / 'look.exe'}", HERE / 'look.cs'], check=True)
# 여러 개를 함께 돌리는 동안 다시 쓰면 빈 각본을 읽는 수가 있다
(T / 'look.s').write_text(f'wait {MS + 20000}\n')
(T / 'self.s').write_text(f'wait {MS}\ntree\nshot 1\n')
xv = subprocess.Popen(['Xvfb', ':96', '-screen', '0', '1024x768x24'], stderr=subprocess.DEVNULL)
try:
    with cf.ThreadPoolExecutor(4) as ex:
        res = dict(ex.map(one, rows))
finally:
    xv.terminate()
if not held:
    for n, r in res.items():
        print(f"{'✓' if r['떴다'] else '✗'} {n:18} mono {r['mono 줄']:4} 가짜 {r['가짜 PC 줄']:4} 같음 {r['같은 줄']:4} {'=' if r['완전히 같음'] else ' '} {(r['오류'] or [''])[0][:110]}")
v = res.values()
print(f"뜬 것 {sum(r['떴다'] for r in v)} / {len(v)}, mono에서도 창이 나온 것 {sum(r['mono 줄'] > 0 for r in v)}, 완전히 같은 것 {sum(r['완전히 같음'] for r in v)}, 같은 줄 {sum(r['같은 줄'] for r in v)} / {sum(r['mono 줄'] for r in v)}")
if save:
    (TOP / f'results/{save}.json').write_text(json.dumps(res, ensure_ascii=False, indent=1) + '\n')
