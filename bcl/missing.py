#!/usr/bin/env python3
"""bcl.dll에 빠진 형과 메서드를 진짜 .NET Framework 4.7.2의 표와 견주어 적는다. python3 bcl/missing.py [이름의 일부]"""
import glob
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = '/tmp/zh-missing'
os.makedirs(OUT, exist_ok=True)
csc = sorted(glob.glob('/usr/lib/dotnet/sdk/*/Roslyn/bincore/csc.dll'))[-1]
run = sorted(glob.glob('/usr/lib/dotnet/shared/Microsoft.NETCore.App/*'))[-1]
subprocess.run(['dotnet', csc, '-nologo', '-nullable:disable', f'-out:{OUT}/m.dll', *(f'-r:{p}' for p in glob.glob(run + '/System*.dll') if 'Native' not in p), f'{HERE}/tool/Missing.cs'], check=True)
json.dump({'runtimeOptions': {'framework': {'name': 'Microsoft.NETCore.App', 'version': os.path.basename(run)}}}, open(f'{OUT}/m.runtimeconfig.json', 'w'))
refs = [f'/usr/lib/mono/4.7.2-api/{n}.dll' for n in (sys.argv[2].split(',') if len(sys.argv) > 2 else ['mscorlib'])]
subprocess.run(['dotnet', f'{OUT}/m.dll', f'{HERE}/../core/assets/bcl.dll', sys.argv[1] if len(sys.argv) > 1 else '', *refs])
