#!/usr/bin/env python3
"""C#으로 쓴 시험 프로그램을 진짜 .NET 실행기(mono)와 가짜 PC에서 돌려 화면 출력과 종료 코드를 견준다.

쓰는 법: python3 score/clr/run.py [이름의 일부...]   결과는 results/clr.json(이름을 고르지 않았을 때만 적는다)
같은 exe 하나를 양쪽이 돌린다. 컴파일은 Roslyn, 참조하는 표는 .NET Framework 4.7.2의 것이다."""
import base64
import concurrent.futures as cf
import json
import os
import pathlib
import shlex
import shutil
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = pathlib.Path(os.environ.get('CLR_OUT', '/tmp/clr'))
ZH = os.environ.get('ZH', str(ROOT / 'core/target/release/zh'))
REFS = pathlib.Path('/usr/lib/mono/4.7.2-api')
SCREEN = ':96'  # 창 시험에서 mono가 그릴 화면
CSC = next(pathlib.Path('/usr/lib/dotnet/sdk').glob('*/Roslyn/bincore/csc.dll'))


def head(src):
    """파일 맨 위의 지시. "// csc: -platform:x86", "// in: 첫 줄\\n둘째 줄", "// args: a \"b c\"", "// lib: 곁의 cs 파일" """
    d = {}
    for line in src.read_text().split('\n'):
        if not line.startswith('// '):
            break
        k, _, v = line[3:].partition(': ')
        if k in ('csc', 'in', 'args', 'lib'):
            d[k] = v
    return d


def build(src, lib=False, plat=''):
    d = head(src)
    dll = [build(HERE / x, True) for x in d.get('lib', '').split()]
    exe = OUT / (src.stem + plat + ('.dll' if lib else '.exe'))
    if not exe.exists() or exe.stat().st_mtime < max(x.stat().st_mtime for x in [src, *dll]):
        refs = [f'-r:{x}' for x in [REFS / n for n in ('mscorlib.dll', 'System.Drawing.dll', 'System.Windows.Forms.dll', 'System.dll', 'System.Core.dll', 'System.Numerics.dll', 'System.Security.dll', 'System.Xml.dll', 'System.Xml.Linq.dll', 'Microsoft.VisualBasic.dll', 'System.Configuration.dll', 'System.IO.Compression.dll', 'System.IO.Compression.FileSystem.dll', 'System.Runtime.Serialization.dll', 'System.Net.Http.dll', 'Microsoft.CSharp.dll', 'Facades/System.Runtime.dll')] + dll]
        kind = ['-target:library'] if lib else ['-target:winexe', f'-platform:x{plat}'] if plat else []
        r = subprocess.run(['dotnet', CSC, '-nologo', '-noconfig', '-nostdlib+', '-unsafe+', '-o+', '-debug-', '-langversion:latest', '-warn:0', *refs, *kind, *d.get('csc', '').split(), f'-out:{exe}', src], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(r.stdout)
    return exe


def go(cmd, limit=60, given=b''):
    env = {'PATH': os.environ['PATH'], 'LANG': 'en_US.UTF-8', 'HOME': '/tmp', 'TZ': 'UTC', 'DISPLAY': SCREEN}
    try:
        r = subprocess.run(cmd, capture_output=True, timeout=limit, env=env, input=given, cwd=OUT)
    except subprocess.TimeoutExpired as e:
        return None, (e.stdout or b'').decode('utf8', 'replace'), '시간 넘김'
    return r.returncode & 0xff, r.stdout.decode('utf8', 'replace').replace('\r\n', '\n'), r.stderr.decode('utf8', 'replace')


def one(src):
    exe = build(src)
    d = head(src)
    given, args = d.get('in', '').replace('\\n', '\n').encode(), d.get('args', '')
    ans = src.with_suffix('.want')  # mono에 몸통이 없는 비주얼 베이직 라이브러리는 마이크로소프트 .NET 8에서 얻어 둔 답과 견준다
    want = (0, ans.read_text(), '') if ans.exists() else go(['mono', exe, *shlex.split(args)], given=given)
    if d.keys() & {'in', 'args', 'lib'}:
        # 입력, 인자, 곁의 dll이 있으면 진짜 프로그램을 채점할 때와 같은 길로 돌린다
        t = OUT / 'app' / src.stem
        shutil.rmtree(t, ignore_errors=True)
        (t / 'work').mkdir(parents=True)
        for x in [exe, *(OUT / (pathlib.Path(x).stem + '.dll') for x in d.get('lib', '').split())]:
            shutil.copy(x, t)
        (t / 'in').write_bytes(given)
        got = go([ZH, 'app', t / exe.name, t / 'work', t / 'out', t / 'in', '2000000000', args])
    else:
        got = go([ZH, 'run', exe])
    if want[0] == 1 and 'UNHANDLED EXCEPTION' in want[2].upper():
        want = (0x52, *want[1:])  # 받지 않은 예외로 죽은 .NET 프로그램의 종료 코드는 윈도우에서 0xE0434352다
    w, g = want[1].splitlines(), got[1].splitlines()
    if want[0] == 0x52:
        # 죽으면서 적는 글은 mono에서는 오류 출력으로, 가짜 PC에서는 같은 화면으로 나온다. 예외의 이름과 까닭까지 견준다
        said = next(x for x in want[2].splitlines() if 'UNHANDLED EXCEPTION: ' in x.upper())
        w += ['', 'Unhandled Exception: ' + said.split('XCEPTION: ', 1)[1]] if 'XCEPTION: ' in said else ['', said]
        g = g[:len(w)]
    # 줄마다 견준다. 앞에서부터 어긋나기 시작하면 나머지도 틀린 것으로 센다
    same = sum(a == b for a, b in zip(w, g))
    return src.stem, {'lines': len(w), 'same': same, 'exit': want[0] == got[0], 'pass': w == g and want[0] == got[0]}, want, got


def click(job):
    """창에 진짜 마우스와 글쇠를 넣는다. mono 쪽 화면에는 똑같이 넣을 길이 없어, .NET 문서의 사건 차례대로 손으로 확인해 둔 .want와 견준다"""
    name, bits = job
    exe = OUT / f'{name}{bits}.exe'
    src = HERE / f'{name}.cs'
    build(src, plat=bits)
    r = go([ZH, 'gui', exe, HERE / f'{name}.txt', OUT / f'{name}{bits}_'])
    said = r[1] + r[2]
    g = [x for x in said.splitlines() if x[:1].isdigit() or x.startswith('[알림창]')]
    w = (HERE / f'{name}.want').read_text().splitlines()
    end = 'Exit(0)' in said
    return f'{name}{bits}', {'lines': len(w), 'same': sum(a == b for a, b in zip(w, g)), 'exit': end, 'pass': w == g and end}, (0, '\n'.join(w), ''), (0 if end else 1, '\n'.join(g), said)


def pictures():
    """장면마다 그린 그림을 mono의 것과 점마다 견준다. 글꼴과 다듬는 법이 달라 똑같을 수는 없으므로, 색이 거의 같은(차이 8 이하) 점의 비율을 잰다"""
    exe = build(HERE / 'p_draw.cs')
    a, b = ({x.split()[0][1:]: base64.b64decode(x.split()[1]) for x in go(c)[1].splitlines() if x.startswith('=')} for c in (['mono', exe], [ZH, 'run', exe]))
    res = {}
    for n, p in a.items():
        q = b.get(n, b'')
        at = int.from_bytes(p[10:14], 'little')
        step = p[28] // 8
        ok = len(p) == len(q) and p[18:30] == q[18:30]  # 크기와 색 깊이
        near = sum(all(abs(p[i + k] - q[i + k]) <= 8 for k in range(3)) for i in range(at, len(p) - 3, step)) if ok else 0
        res[n] = round(near * 100 / ((len(p) - at) // step), 1)
    return res


def main():
    OUT.mkdir(exist_ok=True)
    if sys.argv[1:2] == ['--build']:  # 돌리지 않고 컴파일만. 화면 시험(score/web.cjs)이 쓴다
        return print(build(HERE / sys.argv[2]))
    pick = sys.argv[1:]
    srcs = [s for s in sorted(HERE.glob('t_*.cs')) if not pick or any(p in s.stem for p in pick)]
    res = {}
    x = subprocess.Popen(['Xvfb', SCREEN, '-screen', '0', '1024x768x24'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) if any('System.Windows.Forms' in s.read_text() for s in srcs) else None
    if x:
        time.sleep(1)
    with cf.ThreadPoolExecutor(4) as ex:
        for name, r, want, got in [*ex.map(one, srcs), *ex.map(click, [(n, b) for n in ('w_input', 'w_draw', 'w_parts', 'w_mdi') if not pick or n in pick for b in ('86', '64')])]:
            res[name] = r
            print(f"{'같음' if r['pass'] else '다름'} {name} {r['same']}/{r['lines']}" + ('' if r['exit'] else f' 종료 코드 {want[0]} {got[0]}'))
            (OUT / f'{name}.want').write_text(want[1])
            (OUT / f'{name}.got').write_text(got[1] + ('' if r['pass'] else '\n' + got[2][-2000:]))
    if x:
        x.terminate()
    ok = sum(r['pass'] for r in res.values())
    print(f'{ok}/{len(res)}, 줄 {sum(r["same"] for r in res.values())}/{sum(r["lines"] for r in res.values())}')
    if not pick or 'p_draw' in pick:
        pic = pictures()
        print('그림', pic)
        (ROOT / 'results/clr-draw.json').write_text(json.dumps(pic, indent=1) + '\n')
    if not pick:
        (ROOT / 'results/clr.json').write_text(json.dumps(res, ensure_ascii=False, indent=1) + '\n')


main()
