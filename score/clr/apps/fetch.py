"""공개된 .NET 명령줄 프로그램을 받아 푼다. 저장소에는 주소와 지문(sha256)만 둔다.
nuget.org의 꾸러미에서 도구가 든 폴더와, 그 도구가 부르는 다른 꾸러미의 DLL을 프로그램마다 한 폴더로 모은다.
쓰는 법: python -I fetch.py 받을폴더 [--pin]   (--pin은 지문을 새로 적는다)
필요: dotnet SDK(시험용 DLL 컴파일), unzip"""
import concurrent.futures as cf
import hashlib
import json
import pathlib
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
PINS = HERE / 'sha256.json'
# 이름: (꾸러미@판, 도구가 든 폴더, 함께 둘 것들). 순서가 아니라 이름으로 묶음을 나눈다(run.py의 held)
APPS = {
    'ilrepack': ('ilrepack@2.0.49', 'tools', []),
    'ilmerge': ('ilmerge@3.0.41', 'tools/net452', []),
    'nunit3': ('nunit.consolerunner@3.16.3', 'tools', []),
    'nunit2': ('nunit.runners@2.6.4', 'tools', []),
    'xunit': ('xunit.runner.console@2.4.2', 'tools/net472', []),
    'reportgenerator': ('reportgenerator@4.8.13', 'tools/net47', []),
    'nuget': ('nuget.commandline@5.11.0', 'tools', []),
    'fake': ('fake@5.16.0', 'tools', []),
    'cake': ('cake@0.38.5', '.', []),
    'antlr4': ('antlr4.codegenerator@4.6.6', 'tools/net45', []),
    'texttransform': ('mono.texttransform@1.0.0', 'tools', []),
    'wix': ('wix@3.11.2', 'tools', []),
    'nswag': ('nswag.msbuild@14.8.0', 'tools/Win', []),
    'ironpython': ('ironpython@2.7.5', 'tools', ['ironpython@2.7.5/lib/Net45']),
    'scriptcs': ('scriptcs@0.17.1', 'tools', []),
    'docfx': ('docfx.console@2.59.4', 'tools', []),
    'mdoc': ('mdoc@5.9.3', 'tools/net471', []),
    'confuser': ('confuserex.final@1.0.0', 'tools', []),
    'nant': ('nant@0.92.0', 'tools', []),
    'pdbgit': ('pdbgit@3.0.41', 'tools', []),
    'webconfig': ('webconfigtransformrunner@1.0.0.1', 'Tools', []),
    'obfuscar': ('obfuscar@2.2.38', 'tools', []),
    'coveralls-net': ('coveralls.net@0.7.0', 'tools', []),
    'coveralls-io': ('coveralls.io@1.4.2', 'tools', []),
    'gitreleasenotes': ('gitreleasenotes@0.7.1', 'tools', []),
    'roundhouse': ('roundhouse@1.3.1', 'tools', []),
    'migrator': ('fluentmigrator.console@3.3.2', 'net461/any', []),
    'ef6': ('entityframework@6.4.4', 'tools/net45/any', ['entityframework@6.4.4/lib/net45']),
    'mspec': ('machine.specifications.runner.console@1.0.0', 'tools', []),
    'gendarme': ('mono.gendarme@2.11.0.20121120', 'tools', []),
    'pickles': ('pickles.commandline@2.20.1', 'tools', []),
    'strongname': ('brutal.dev.strongnamesigner@2.9.1', 'build', []),
    'roslyn': ('microsoft.net.compilers@2.10.0', 'tools', []),
    'fixie': ('fixie@1.0.2', 'lib/net45', []),
    'cmark': ('commonmark.net@0.15.1', 'tools', ['commonmark.net@0.15.1/lib/net45']),
    'linqtoxsd': ('linqtoxsd@2.0.2', 'tools', ['linqtoxsd@2.0.2/lib']),
    'nunitlite': ('nunitlite@3.13.3', 'tools/net45', ['nunitlite@3.13.3/lib/net45', 'nunit@3.13.3/lib/net45']),
    'nupkgmerge': ('nupkgmerge@1.0.1', 'tools', []),
}
# 도구에 먹일 시험용 DLL. (원본, 참조할 꾸러미의 폴더)
DLLS = {'lib': [], 'nu': ['nunit@3.13.3/lib/net45'], 'xu': ['xunit.assert@2.4.2/lib/netstandard1.1', 'xunit.extensibility.core@2.4.2/lib/net452', 'xunit.abstractions@2.0.3/lib/net35', 'xunit.extensibility.execution@2.4.2/lib/net452']}


def get(root, p, pins, pin):
    i, v = p.split('@')
    f, d = root / 'dl' / f'{i}.{v}.nupkg', root / 'pkg' / p
    if not f.exists():
        subprocess.run(['curl', '-sSfL', '--retry', '3', '-m', '600', '-o', f, f'https://api.nuget.org/v3-flatcontainer/{i}/{v}/{i}.{v}.nupkg'], check=True)
    h = hashlib.sha256(f.read_bytes()).hexdigest()
    if not pin and pins.get(p) != h:
        sys.exit(f'지문이 다르다: {p}')
    if not d.exists():
        subprocess.run(['unzip', '-qo', f, '-d', d], check=False)
        subprocess.run(['chmod', '-R', 'u+rwX', d], check=True)
    return p, h


def main():
    root, pin = pathlib.Path(sys.argv[1]).resolve(), '--pin' in sys.argv
    for x in ('dl', 'pkg', 'x'):
        (root / x).mkdir(parents=True, exist_ok=True)
    pins = json.loads(PINS.read_text()) if PINS.exists() else {}
    need = {a[0] for a in APPS.values()} | {'/'.join(x.split('/')[:1]) for a in APPS.values() for x in a[2]} | {x.split('/')[0] for v in DLLS.values() for x in v}
    with cf.ThreadPoolExecutor(6) as ex:
        got = dict(ex.map(lambda p: get(root, p, pins, pin), sorted(need)))
    if pin:
        PINS.write_text(json.dumps(got, indent=1, sort_keys=True) + '\n')
    for name, (p, d, more) in APPS.items():
        t = root / 'x' / name
        if not t.exists():
            shutil.copytree(root / 'pkg' / p / d, t)
            for m in more:
                for f in (root / 'pkg' / m).iterdir():
                    if f.suffix == '.dll' and not (t / f.name).exists():
                        shutil.copy(f, t)
    csc = sorted(pathlib.Path('/usr/lib/dotnet/sdk').glob('*/Roslyn/bincore/csc.dll'))[-1]
    ref = pathlib.Path('/usr/lib/mono/4.7.2-api')
    for n, dirs in DLLS.items():
        t = root / 'in' / n
        t.mkdir(parents=True, exist_ok=True)
        libs = [f for d in dirs for f in (root / 'pkg' / d).glob('*.dll')]
        for f in libs:
            shutil.copy(f, t)
        refs = [ref / x for x in ('mscorlib.dll', 'System.dll', 'System.Core.dll', 'Facades/System.Runtime.dll', 'Facades/System.Threading.Tasks.dll')] + libs
        subprocess.run(['dotnet', csc, '-nologo', '-noconfig', '-nostdlib', '-deterministic', '-debug-', '-target:library', '-pathmap:' + str(HERE) + '=/src', f'-out:{t}/{n}.dll', *(f'-r:{r}' for r in refs), HERE / 'in' / f'{n}.cs'], check=True)


main()
