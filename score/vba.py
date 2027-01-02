"""매크로 말(VBA) 실행기와 엑셀 파일에서 매크로 꺼내기를 잰다.
  python3 -I score/vba.py lo <리브레오피스 소스 폴더> [seen|held|first]   리브레오피스의 VBA 시험(basic/qa/vba_tests)
  python3 -I score/vba.py own [zh]                 직접 만든 시험(score/vba)을 리눅스와 가짜 PC에서 돌려 적어 둔 답과 견준다
  python3 -I score/vba.py files <POI 시험 파일 폴더> [zh]   꺼낸 매크로를 olevba의 것과 견주고, 엑셀 파일을 가짜 PC에서 열어 본다(oletools가 깔린 파이썬으로)
  /usr/bin/python3 score/vba.py office             직접 만든 시험을 한 줄씩 리브레오피스에게도 시켜 답을 견준다(soffice와 uno가 있어야 한다)
리브레오피스 시험은 이름의 해시로 반씩 나눈다. 고치는 동안에는 보는 반(seen)만 돌리고, 안 보는 반(held)은 몇 개 맞았는지만 적는다.
받는 법은 docs/RUN.md."""
import hashlib, json, os, re, shutil, subprocess, sys, tempfile, time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BIN = os.path.join(tempfile.gettempdir(), 'zh-vba')


def build():
    src = os.path.join(ROOT, 'guest/macro/main.c')
    subprocess.run(['gcc', '-O1', '-w', '-fno-strict-aliasing', src, '-o', BIN, '-lm'], check=True)


def run(files, name, extra=()):
    try:
        r = subprocess.run([BIN, '-en', *extra, '-run', name, *files], capture_output=True, timeout=20, env={'TZ': 'UTC', 'PATH': '/usr/bin'})
    except subprocess.TimeoutExpired:
        return 'timeout'
    return r.stdout.decode('utf-8', 'replace') + (f'\n(rc {r.returncode})' if r.returncode not in (0, 3, 4, 5) else '')


def half(name):
    return 'seen' if hashlib.sha256(name.encode()).digest()[0] & 1 else 'held'


def lo(src, which):
    tests = os.path.join(src, 'basic/qa/vba_tests')
    d = tempfile.mkdtemp(); util = os.path.join(d, 'TestUtil.bas')
    shutil.copy(os.path.join(src, 'basic/qa/cppunit/_test_asserts.vb'), util)
    used = open(os.path.join(src, 'basic/qa/cppunit/test_vba.cxx')).read()  # 리브레오피스가 실제로 돌리는 것만. 목록에서 빠진 것은 스스로도 틀린다(rate.vb)
    got = {'seen': {}, 'held': {}}
    for f in sorted(os.listdir(tests)):
        if not f.endswith('.vb') or (which != 'first' and f'"{f}"' not in used) or (which in got and half(f) != which):
            continue
        t = os.path.join(d, 'T.bas'); shutil.copy(os.path.join(tests, f), t)
        out = run([util, t], 'T.doUnitTest')
        got[half(f)][f] = out.strip().endswith('OK')
        if which == 'seen' and not got[half(f)][f]:
            print(f'--- {f}\n' + out.strip()[:600])
    res = {h: [sum(v.values()), len(v)] for h, v in got.items() if v}
    print(res)
    return res


ZH = os.path.join(ROOT, 'core/target/release/zh')
MINE = ['t_num', 't_str', 't_date', 't_arr', 't_err', 't_algo', 't_flow', 'more', 't_cells']


def note(**kw):
    out = os.path.join(ROOT, 'results/vba.json'); o = json.load(open(out)) if os.path.exists(out) else {}
    o.update(kw); json.dump(o, open(out, 'w'), ensure_ascii=False); print(kw)


def names(f):
    return re.findall(r'^Function ([tu]_\w+)\(\)', open(f'{ROOT}/score/vba/{f}.bas', encoding='utf8').read(), re.M)


def own(zh):
    want = json.load(open(ROOT + '/score/vba/answers.json', encoding='utf8')); d = tempfile.mkdtemp(); exe = d + '/excel.exe'
    b = bytearray(open(ROOT + '/core/assets/excel.exe', 'rb').read()); b[int.from_bytes(b[60:64], 'little') + 92] = 3; open(exe, 'wb').write(b)  # 글로 받으려고 콘솔 프로그램이라고만 고쳐 적는다
    def pc(f, n):
        t = tempfile.mkdtemp(dir=d); os.mkdir(t + '/w'); os.mkdir(t + '/o'); shutil.copy(f'{ROOT}/score/vba/{f}.bas', t + '/w'); open(t + '/w/FAKE-PC.txt', 'w').write('mark')
        return subprocess.run([zh, 'app', exe, t + '/w', t + '/o', '-', '9000000000', f'-en -run {n} {f}.bas'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=60).stdout.decode('utf8', 'replace').strip('\r\n')
    def one(q):
        f, n = q; a = run([f'{ROOT}/score/vba/{f}.bas'], n).rstrip('\n').split('|'); b = pc(f, n).split('|'); w = want[n]
        for who, g in (('리눅스', a), ('가짜 PC', b)):
            if g != w: print(n, who, [(x, y) for x, y in zip(g, w) if x != y][:3], len(g), len(w))
        return [sum(x == y for x, y in zip(g[:-1], w[:-1])) for g in (a, b)] + [max(len(w), len(a), len(b)) - 1]
    with ThreadPoolExecutor(4) as ex: r = list(ex.map(one, [(f, n) for f in MINE for n in names(f)]))
    h = pc('host', 't_host').split('\n'); print(*h[1:], sep='\n'); got, all_ = map(int, h[0].split('/'))
    note(own={'functions': len(r), 'values': sum(x[2] for x in r), 'linux': sum(x[0] for x in r), 'pc': sum(x[1] for x in r)}, host=[got, all_]); shutil.rmtree(d)


def files(top, zh):
    from oletools.olevba import VBA_Parser
    import logging; logging.disable(50); cut = lambda s: s.replace('\r\n', '\n').replace('\r', '\n').rstrip('\0\n')
    every = [os.path.join(a, f) for a, _, fs in os.walk(top) for f in sorted(fs)]
    def one(p):
        try:
            v = VBA_Parser(p); w = {os.path.splitext(n)[0].lower(): cut(c if isinstance(c, str) else c.decode('latin1')) for _, _, n, c in v.extract_macros()} if v.detect_vba_macros() else {}; v.close()
        except Exception: return None
        if not w: return None
        r = subprocess.run([BIN, '-d', p], capture_output=True, timeout=20); g = {m[0].lower(): cut(m[2]) for m in json.loads(r.stdout or '[]')}
        if g != w: print(os.path.basename(p), [k for k in {*g, *w} if g.get(k) != w.get(k)][:4])
        return len(w), sum(g.get(k) == w[k] for k in w)
    with ThreadPoolExecutor(4) as ex: r = [x for x in ex.map(one, [p for p in every if re.search(r'\.(xl\w+|do[ct]\w?)$', p)]) if x]
    def opened(p):
        try: o = subprocess.run([zh, 'events', p], capture_output=True, timeout=30)
        except subprocess.TimeoutExpired: return 0
        t = o.stdout + o.stderr
        return b' - Excel' in t and (b'Idle(' in t or b'Some(Exit(0))' in t)  # 창이 뜨고, 그 뒤로 죽지 않았다
    books = [p for p in every if re.search(r'\.(xls|xlsm|xlsb|xltm|xlt|xlam|xla)$', p)]
    with ThreadPoolExecutor(4) as ex: k = sum(ex.map(opened, books))
    note(files={'files': len(r), 'modules': sum(x[0] for x in r), 'same': sum(x[1] for x in r)}, opened=[k, len(books)])


class Office:
    """리브레오피스 하나를 켜 두고 매크로 글을 건네 답을 받는다"""
    def __init__(s, k): s.k = k; s.up()
    def up(s):
        import uno
        prof = f'{tempfile.gettempdir()}/zh-lo{s.k}'; port = 2100 + s.k; shutil.rmtree(prof, ignore_errors=True)
        s.p = subprocess.Popen(['soffice', f'-env:UserInstallation=file://{prof}', '--headless', '--norestore', f'--accept=socket,host=127.0.0.1,port={port};urp;'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env={**os.environ, 'LANG': 'en_US.UTF-8', 'LC_ALL': 'en_US.UTF-8', 'TZ': 'UTC'}, start_new_session=True)
        here = uno.getComponentContext(); r = here.ServiceManager.createInstanceWithContext('com.sun.star.bridge.UnoUrlResolver', here)
        for _ in range(60):
            try: c = r.resolve(f'uno:socket,host=127.0.0.1,port={port};urp;StarOffice.ComponentContext'); break
            except Exception: time.sleep(.4)
        m = c.ServiceManager; lib = m.createInstanceWithContext('com.sun.star.script.ApplicationScriptLibraryContainer', c)
        if not lib.hasByName('Standard'): lib.createLibrary('Standard')
        lib.loadLibrary('Standard'); s.lib = lib.getByName('Standard'); s.run_ = m.createInstanceWithContext('com.sun.star.script.provider.MasterScriptProviderFactory', c).createScriptProvider('')
    def ask(s, n, src):
        try:
            if s.lib.hasByName('M'): s.lib.removeByName('M')
            s.lib.insertByName('M', 'Option VBASupport 1\n' + src); return s.run_.getScript(f'vnd.sun.star.script:Standard.M.{n}?language=Basic&location=application').invoke((), (), ())[0]
        except Exception as e:
            if 'ispos' in type(e).__name__ + str(e): s.down(); s.up()
            return None
    def down(s): os.killpg(s.p.pid, 9); s.p.wait()


def office():
    """P로 시작하는 줄을 하나씩만 남겨 물어 본다. 한 줄에서 막혀도 나머지를 견줄 수 있다"""
    jobs = [(f, n) for f in ('t_num', 't_str', 't_date', 'more') for n in names(f)]; seen = []
    offices = [Office(k) for k in range(4)]  # 켜는 일은 한꺼번에 하면 uno가 엉킨다
    def work(k):
        lo = offices[k]; d = tempfile.mkdtemp()
        try:
            for f, n in jobs[k::4]:
                L = []
                for q in open(f'{ROOT}/score/vba/{f}.bas', encoding='utf8').read().split('\n'):
                    L += ['  ' + z for z in re.split(r': (?=P )', q.strip())] if q.startswith('  P ') else [q]
                a = next(i for i, q in enumerate(L) if q.startswith(f'Function {n}(')); b = L.index('End Function', a); at = [i for i in range(a, b) if L[i].startswith('  P ')]
                def both(i):
                    src = '\n'.join(q for j, q in enumerate(L) if not q.startswith(('  P ', 'Attribute')) or j == i); open(d + '/m.bas', 'w', encoding='utf8').write(src)
                    return Counter(run([d + '/m.bas'], n).rstrip('\n').split('|')), lo.ask(n, src)
                mine, his = both(-1); his = Counter((his or '').split('|'))
                for i in at:
                    x, y = both(i); seen.append('no_answer' if not y else 'same' if x - mine == Counter(y.split('|')) - his else 'differ')
        finally: lo.down(); shutil.rmtree(d)
    with ThreadPoolExecutor(4) as ex: list(ex.map(work, range(4)))
    note(office={'lines': len(seen), **Counter(seen)})


if __name__ == '__main__':
    build()
    if sys.argv[1] == 'own': own(sys.argv[2] if len(sys.argv) > 2 else ZH)
    if sys.argv[1] == 'files': files(sys.argv[2], sys.argv[3] if len(sys.argv) > 3 else ZH)
    if sys.argv[1] == 'office': office()
    if sys.argv[1] == 'lo':
        which = sys.argv[3] if len(sys.argv) > 3 else 'all'
        out = os.path.join(ROOT, 'results/vba-first.json')
        if which == 'first' and os.path.exists(out):
            sys.exit('처음 점수는 다시 적지 않는다')
        r = lo(sys.argv[2], which)
        if which == 'first':
            json.dump({'libreoffice': r}, open(out, 'w'))
        if which == 'all':
            note(libreoffice=r)
