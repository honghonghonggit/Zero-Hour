"""엑셀 칸 읽기와 계산식을 공개 엑셀 파일로 잰다. 견주는 답은 둘이다.
  1) 값과 식: 널리 쓰는 파이썬 도구(openpyxl, xlrd)가 같은 파일에서 읽은 것
  2) 계산: 파일에 진짜 엑셀이 저장해 둔 계산 결과. 우리가 식을 다시 셈해 견준다
  python -I score/cells.py 파일폴더 [seen|held|all] [first]
파일은 이름의 해시로 반을 갈라, held 쪽은 고치는 동안 합계만 본다. 파일은 아파치 POI의 시험 자료다(받는 법은 docs/RUN.md)."""
import collections, hashlib, json, math, os, subprocess, sys, warnings, tempfile
from concurrent.futures import ThreadPoolExecutor, ProcessPoolExecutor
warnings.filterwarnings('ignore'); import logging; logging.disable(50)
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); BIN = '/tmp/zh-vba'
VOL = ('NOW(', 'TODAY(', 'RAND(', 'RANDBETWEEN(', 'INFO(', 'CELL(')
def held(p): return hashlib.sha256(os.path.basename(p).encode()).digest()[0] & 1
def same(a, b):
    if isinstance(a, bool) or isinstance(b, bool): return a is b
    if isinstance(a, (int, float)) and isinstance(b, (int, float)): return a == b or abs(a - b) <= 1e-9 * max(abs(a), abs(b), 1e-3)
    if isinstance(a, str) and isinstance(b, str): return a.replace('\r\n', '\n').replace('\r', '\n') == b.replace('\r\n', '\n').replace('\r', '\n')
    return a == b or (a in (None, '') and b in (None, ''))
def theirs(p):
    """{(시트, 줄, 열): (값, 식)}. 못 여는 파일은 None"""
    out = {}
    try:
        if p.endswith('.xls'):
            import xlrd
            b = xlrd.open_workbook(p, logfile=open(os.devnull, 'w'))
            if b.biff_version != 80: return None
            at = [i for i, k in enumerate(b._all_sheets_map) if k >= 0]  # 차트만 있는 시트를 xlrd는 빼고 센다
            for i, s in zip(at, b.sheets()):
                for r in range(s.nrows):
                    for c in range(s.row_len(r)):
                        x = s.cell(r, c)
                        if x.ctype in (0, 6): continue
                        v = {'e': xlrd.error_text_from_code.get(x.value, '?')} if x.ctype == 5 else bool(x.value) if x.ctype == 4 else x.value
                        out[i, r, c] = (v, None)
            return out
        import openpyxl
        from openpyxl.utils.datetime import to_excel
        import datetime
        V = openpyxl.load_workbook(p, data_only=True); F = openpyxl.load_workbook(p); names = V.sheetnames; n = 0
        for i, nm in enumerate(names):
            s, f = V[nm], F[nm]
            if not hasattr(s, '_cells'): continue
            for (r, c), x in s._cells.items():
                v = x.value; g = f._cells[r, c].value if (r, c) in f._cells else None
                if isinstance(v, (datetime.datetime, datetime.date, datetime.time, datetime.timedelta)): v = to_excel(v, V.epoch)
                if x.data_type == 'e' and v: v = {'e': v}
                g = getattr(g, 'text', g) if not isinstance(g, str) else g
                g = g[1:] if isinstance(g, str) and g.startswith('=') and f._cells[r, c].data_type == 'f' else None
                if v is not None or g: out[i, r - 1, c - 1] = (v, g)
        return out
    except BaseException: return None
def ours(p, flag):
    try: r = subprocess.run([BIN, flag, p], capture_output=True, timeout=40)
    except subprocess.TimeoutExpired: return 'slow'
    if r.returncode: return 'crash %d' % r.returncode
    try: return json.loads(r.stdout.decode('utf-16-surrogatepass' if 0 else 'utf-8'))
    except ValueError: return 'bad'
def one(p):
    t = theirs(p); o = ours(p, '-cells'); d = collections.Counter(files=1); why = []
    if isinstance(o, str): d[o.split()[0]] += 1; why.append(o); return p, d, why
    if t is not None:
        d['opened'] += 1; m = {(a, b, c): (v, f) for a, b, c, v, f, _ in o}; off = 0
        for k, (v, f) in t.items():
            d['cells'] += 1; w = m.get(k, (None, None))
            if same(v, w[0]): d['same'] += 1
            else:
                off += 1
                if len(why) < 3: why.append(f'값 {k} {str(v)[:40]!r} / {str(w[0])[:40]!r}')
        d['whole'] += not off
    a = ours(p, '-again')
    if isinstance(a, str): d['again-' + a.split()[0]] += 1; why.append('again ' + a); return p, d, why
    for s, r, c, v, f, _, w in a:
        if v is None or not f or any(x in f.upper() for x in VOL): continue
        d['formulas'] += 1
        if w == '(bad)': d['unknown'] += 1; why.append('모름 ' + f[:60])
        elif same(v, w): d['right'] += 1
        else: d['wrong'] += 1; why.append(f'셈 {f[:70]} 엑셀 {str(v)[:30]!r} 우리 {str(w)[:30]!r}')
    return p, d, why
def shown(p):
    """가짜 PC에서 열고 칸을 하나 누른 뒤에도 엑셀 창이 그대로 있나"""
    if theirs(p) is None: return p, collections.Counter(), []
    d = collections.Counter(files=1); t = tempfile.mkdtemp(); open(t + '/s.txt', 'w').write('wait 60000\nclick 300 400\nwait 500\nlist\n')
    try: r = subprocess.run([ZH, 'gui', p, t + '/s.txt', t + '/'], capture_output=True, timeout=100, text=True, errors='replace'); e = r.stderr + r.stdout
    except subprocess.TimeoutExpired: e = 'slow'
    import shutil; shutil.rmtree(t); ok = ' - Excel"' in e; d['window'] += ok; return p, d, [] if ok else [e[-300:].replace('\n', ' / ')]
if __name__ == '__main__':
    root, part = sys.argv[1], (sys.argv[2:] + ['all'])[0]; subprocess.run(['gcc', '-O1', '-w', '-fno-strict-aliasing', HERE + '/guest/macro/main.c', '-o', BIN, '-lm'], check=True)
    fs = sorted(os.path.join(d, f) for d, _, x in os.walk(root) for f in x if f.lower().endswith(('.xls', '.xlsx', '.xlsm', '.xltx')))
    fs = [f for f in fs if part in ('all', 'window') or held(f) == (part == 'held')]; tot = {0: collections.Counter(), 1: collections.Counter()}
    ZH = sys.argv[3] if part == 'window' else ''; fs = fs[::int((sys.argv[4:] + ['1'])[0])] if ZH else fs  # window zh [몇 개마다 하나]
    with ProcessPoolExecutor(4) as ex:
        for p, d, why in ex.map(shown if ZH else one, fs, chunksize=4):
            tot[held(p)] += d
            if not held(p) and why and part != 'all': print(os.path.basename(p), '|', ' ; '.join(why[:4])[:400])
    for k, name in ((0, 'seen'), (1, 'held')):
        if tot[k]: print(name, dict(tot[k]))
    if ZH: json.dump({'seen': tot[0], 'held': tot[1]}, open(HERE + '/results/cells-window.json', 'w'), indent=1, sort_keys=True)
    if part == 'all': json.dump({'seen': tot[0], 'held': tot[1]}, open(HERE + '/results/' + ('cells-first.json' if 'first' in sys.argv else 'cells.json'), 'w'), indent=1, sort_keys=True)
