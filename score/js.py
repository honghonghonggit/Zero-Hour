#!/usr/bin/env python3
"""자바스크립트 실행기를 공개 언어 시험으로 잰다.  python3 -I score/js.py <받은 시험 폴더> [seen|all] [찾을 글자]
                                         python3 score/js.py host   (윈도우 기능)

시험(여기 싣지 않음. 받는 법은 docs/RUN.md):
  5.1   ECMAScript 5.1 공식 시험 test262의 언어 부분(ch06~ch14). mozjs52 꾸러미에 든 것
  lib   test262의 기본 기능 부분 가운데 5.1판부터 있던 것(es5id가 적힌 것). mozjs68 꾸러미에 든 것
  old   모질라가 옛날부터 쓰던 시험 ecma, ecma_2, ecma_3
빼는 것: 엄격 모드 전용(JScript에는 엄격 모드가 없다), 2015년 뒤의 기능이 있어야 도는 것(features 표시, 틀이 새 문법으로 된 Function toString 폴더).
파일 이름의 해시로 반을 갈라, 고칠 때는 앞 반(seen)만 이름을 본다. 나머지 반은 합계만 남긴다.
"""
import atexit, hashlib, json, os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
if sys.argv[1:2] == ['host']: # 윈도우 기능. 가짜 PC에서 돈 결과를 손으로 확인해 둔 답(host.txt)과 견준다
    top = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); zh = next((a for a in sys.argv[2:] if a != '--show'), 0) or top + '/core/target/release/zh'
    with tempfile.TemporaryDirectory() as t:
        os.makedirs(t + '/w'); os.makedirs(t + '/o'); shutil.copy(top + '/score/js/host.js', t + '/w')
        r = subprocess.run([zh, 'app', top + '/core/assets/cscript.exe', t + '/w', t + '/o', '-', '900000000', '//Nologo host.js one two'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=dict(os.environ, ZH_NET='1')).stdout.decode('utf8', 'replace').splitlines()
    want = open(top + '/score/js/host.txt', encoding='utf8').read().splitlines() if os.path.exists(top + '/score/js/host.txt') else []
    bad = [(a, b) for a, b in zip(r, want) if a != b]
    for a, b in bad: print('나온 것', a[:150], '| 답', b[:150])
    o = {'same': sum(a == b for a, b in zip(r, want)), 'all': max(len(r), len(want))}; print(o); json.dump(o, open(top + '/results/js-host.json', 'w'))
    if '--show' in sys.argv: print('\n'.join(r))
    sys.exit()
root = os.path.abspath(sys.argv[1]); what = sys.argv[2] if len(sys.argv) > 2 else 'all'; pat = sys.argv[3] if len(sys.argv) > 3 else ''
here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
A = root + '/src/mozjs-52.9.1/js/src/tests'; B = root + '/src/firefox-68.6.0/js/src/tests/test262'
tmp = tempfile.mkdtemp(); js = tmp + '/js'; atexit.register(shutil.rmtree, tmp, True)
subprocess.run(['gcc', '-O2', *os.environ.get('JS_FLAGS', '').split(), '-w', '-fno-strict-aliasing', '-o', js, here + '/guest/script/main.c', '-lm'], check=True)
read = lambda p: open(p, encoding='utf8', errors='replace').read()
def keep(name, text): open(f'{tmp}/{name}', 'w').write(text); return f'{tmp}/{name}'
# 시험을 돌리는 틀에서 2015년 뒤의 문법만 들어낸다(generator로 된 도우미 하나와 다른 브라우저용 부분)
base = re.sub(r'function \*XorShiftGenerator.*?\n}\n', '', read(A + '/shell.js'), flags=re.S)
base = re.sub(r'\(function\(global\) {\n  function getPromiseResult.*?\n}\)\(this\);\n', '', base, flags=re.S)
base = 'String.prototype.endsWith = function (t) { t = String(t); return this.length >= t.length && this.substring(this.length - t.length) === t; };\nvar Reflect = { apply: function (f, t, a) { return Function.prototype.apply.call(f, t, a); } };\nfunction options() { return ""; }\nfunction version() { return 0; }\nfunction gc() { }\nfunction quit() { }\n' + base + '\ndelete String.prototype.endsWith; delete this.Reflect;\n'
shA = keep('a.js', base); sh5 = keep('5.js', read(A + '/test262/shell.js'))
txt = read(B + '/shell.js'); shB = keep('b.js', txt[:txt.index('createHostObjectFn')].rsplit('\n(function', 1)[0].rsplit('\n// file:', 1)[0] + '\nfunction reportCompare(a, b) { if (a !== b) throw new Error("not equal"); }\n')
tests = []
def walk(d): return sorted(os.path.join(a, f) for a, _, fs in os.walk(d) for f in fs if f.endswith('.js') and f not in ('shell.js', 'browser.js', 'template.js'))
skip = {}
def miss(k): skip[k] = skip.get(k, 0) + 1
for p in [q for c in range(6, 15) for q in walk(f'{A}/test262/ch{c:02}')]:
    s = read(p)
    if re.search(r'@onlyStrict|["\']use strict["\']', s): miss('strict'); continue
    m = re.search(r'@negative ?([^\n]*)', s); tests.append(('5.1', p, [shA, sh5, p], m and (m.group(1).strip() or '.')))
for p in walk(B + '/built-ins'):
    s = read(p); h = re.search(r'/\*---(.*?)---\*/', s, re.S); h = h.group(1) if h else ''
    if not re.search(r'^es5id:', h, re.M): continue
    if 'onlyStrict' in h or re.search(r'["\']use strict["\']', s) or 'module' in h.split('flags:')[-1][:40]: miss('strict'); continue
    if re.search(r'^features:', h, re.M) or '/Function/prototype/toString/' in p: miss('features'); continue
    inc, d = [], os.path.dirname(p)
    while len(d) > len(B): inc.insert(0, d + '/shell.js'); d = os.path.dirname(d)
    m = re.search(r'negative:', h); tests.append(('lib', p, [shB] + [i for i in inc if os.path.exists(i) and os.path.getsize(i)] + [p], m and '.'))
for s in ('ecma', 'ecma_2', 'ecma_3'):
    for p in walk(f'{A}/{s}'):
        inc, d = [], os.path.dirname(p)
        while len(d) > len(A): inc.insert(0, d + '/shell.js'); d = os.path.dirname(d)
        tests.append(('old', p, [shA] + [i for i in inc if os.path.exists(i) and os.path.getsize(i)] + [p], '-n.js' in p and '.'))
seen = lambda p: hashlib.sha1(p[len(root):].encode()).digest()[0] & 1
def one(t):
    kind, p, files, neg = t
    try: r = subprocess.run([js] + files, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=20, cwd=tmp); out = r.stdout.decode('utf8', 'replace'); code = r.returncode
    except subprocess.TimeoutExpired: return 'timeout'
    bad = [l for l in out.split('\n') if 'FAILED!' in l]
    if kind == 'old' and 'EXPECT EXITCODE 3' in out.upper().replace('---', '').replace('NOTICE:', '') : neg = '.'
    if neg: return '' if code == 3 or bad and kind == 'old' else 'should throw'
    return '' if code == 0 and not bad else (bad or [out.strip().split('\n')[-1]])[0][-230:] or f'exit {code}'
if what == 'pc': # 가짜 PC 안에서 돈 결과가 리눅스에서 돈 것과 글자 하나까지 같은가. 시험을 고르게 뽑아 본다

    zh = sys.argv[4] if len(sys.argv) > 4 else here + '/core/target/release/zh'; step = int(pat or 20)
    mine = [(['-old'], [f]) for f in sorted(walk(here + '/score/js')) if not f.endswith('/host.js')]  # 윈도우 기능은 리눅스에 없다
    pick = mine + [(['-es5'], t[2]) for t in sorted(tests, key=lambda t: hashlib.sha1(t[1][len(root):].encode()).digest())[::step]]
    def both(i):
        mode, files = pick[i]; d = f'{tmp}/{i}'; os.makedirs(d + '/w'); os.makedirs(d + '/o')
        names = [f'{k}.js' for k in range(len(files))]
        for f, k in zip(files, names): shutil.copy(f, f'{d}/w/{k}')
        try:
            a = subprocess.run([js] + (mode if mode == ['-old'] else []) + names, cwd=d + '/w', stdout=subprocess.PIPE, timeout=20)
            b = subprocess.run([zh, 'app', here + '/core/assets/cscript.exe', d + '/w', d + '/o', '-', '9000000000', ' '.join((mode if mode == ['-es5'] else []) + names)], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=25)
            r = (a.returncode, a.stdout) == (b.returncode, b.stdout.replace(b'C:\\t\\', b'')) # 윈도우는 오류에 전체 경로를 적는다
            if not r: print(files[-1], a.returncode, b.returncode, a.stdout[-150:], '|', b.stdout[-150:])
        except subprocess.TimeoutExpired: r = None; print(files[-1], 'timeout')
        shutil.rmtree(d); return r
    with ThreadPoolExecutor(4) as ex: r = list(ex.map(both, range(len(pick))))
    o = {'same': r.count(True), 'all': len(r), 'timeout': r.count(None)}; print(o); json.dump(o, open(here + '/results/js-pc.json', 'w')); sys.exit()
todo = [t for t in tests if pat in t[1] and (what == 'all' or seen(t[1]))]
with ThreadPoolExecutor(5) as ex: res = list(ex.map(one, todo))
tot = {}
for t, r in zip(todo, res):
    k = (t[0], 'seen' if seen(t[1]) else 'held'); a = tot.setdefault(k, [0, 0]); a[1] += 1; a[0] += not r
    if r and k[1] == 'seen': print(t[1].replace(A, '').replace(B, 'lib'), '|', r.replace('\n', ' '))
out = {k: {h: tot.get((k, h)) for h in ('seen', 'held')} for k in ('5.1', 'lib', 'old')}
out['skip'] = skip
print(json.dumps(out), file=sys.stderr)
if what == 'all' and not pat:
    first = here + '/results/js-first.json'
    json.dump(out, open(first if not os.path.exists(first) else here + '/results/js.json', 'w'), indent=1)
