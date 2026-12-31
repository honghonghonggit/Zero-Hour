#!/usr/bin/env python3
"""이름과 모양이 전부인 형을 .NET Framework 4.7.2의 참조 표(mono-devel에 든 것)에서 bcl/Shapes.cs로 옮긴다.
bcl.dll이 먼저 있어야 한다. 손으로 쓴 형이 늘면 다시 돌린다: python3 bcl/build.py && python3 bcl/shapes.py && python3 bcl/build.py"""
import glob
import json
import os
import subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = '/tmp/zh-shapes'
os.makedirs(OUT, exist_ok=True)
csc = sorted(glob.glob('/usr/lib/dotnet/sdk/*/Roslyn/bincore/csc.dll'))[-1]
run = sorted(glob.glob('/usr/lib/dotnet/shared/Microsoft.NETCore.App/*'))[-1]
mlc = sorted(glob.glob('/usr/lib/dotnet/sdk/**/System.Reflection.MetadataLoadContext.dll', recursive=True))[-1]
subprocess.run(['cp', mlc, OUT], check=True)
subprocess.run(['dotnet', csc, '-nologo', f'-out:{OUT}/m.dll', '-r:' + mlc, *(f'-r:{p}' for p in glob.glob(run + '/System*.dll') if 'Native' not in p), f'{HERE}/tool/Shapes.cs'], check=True)
json.dump({'runtimeOptions': {'framework': {'name': 'Microsoft.NETCore.App', 'version': os.path.basename(run)}}}, open(f'{OUT}/m.runtimeconfig.json', 'w'))
subprocess.run(['dotnet', f'{OUT}/m.dll', f'{HERE}/../core/assets/bcl.dll', f'{HERE}/Shapes.cs', '/usr/lib/mono/4.7.2-api', 'mscorlib', 'System', 'System.Core', 'System.Xml', 'System.Xml.Linq', 'System.Configuration', 'System.Numerics',
                'System.IO.Compression', 'System.IO.Compression.FileSystem', 'System.Net.Http', 'System.Runtime.Serialization', 'System.Security', 'System.Data', 'System.ComponentModel.DataAnnotations', 'Microsoft.CSharp', 'System.Transactions', 'System.Drawing', 'System.Windows.Forms', 'System.Runtime.Caching'], check=True)
