#!/usr/bin/env python3
"""진짜 프로그램이 부르는데 bcl.dll에 없는 형과 메서드를 센다. python3 bcl/used.py 폴더... [-v 이름의 일부] [-n 프로그램 수]"""
import glob
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = '/tmp/zh-used'
os.makedirs(OUT, exist_ok=True)
csc = sorted(glob.glob('/usr/lib/dotnet/sdk/*/Roslyn/bincore/csc.dll'))[-1]
run = sorted(glob.glob('/usr/lib/dotnet/shared/Microsoft.NETCore.App/*'))[-1]
subprocess.run(['dotnet', csc, '-nologo', '-nullable:disable', f'-out:{OUT}/m.dll', *(f'-r:{p}' for p in glob.glob(run + '/System*.dll') if 'Native' not in p), f'{HERE}/tool/Used.cs'], check=True)
json.dump({'runtimeOptions': {'framework': {'name': 'Microsoft.NETCore.App', 'version': os.path.basename(run)}}}, open(f'{OUT}/m.runtimeconfig.json', 'w'))
subprocess.run(['dotnet', f'{OUT}/m.dll', f'{HERE}/../core/assets/bcl.dll', *sys.argv[1:]])
