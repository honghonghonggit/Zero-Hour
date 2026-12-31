#!/usr/bin/env python3
"""우리가 만든 .NET 클래스 라이브러리(bcl/*.cs)를 core/assets/bcl.dll로 묶는다.
모양이 똑같은 것(정수 여덟 가지, 예외 수십 가지)은 여기서 틀에 찍어 낸다. 컴파일러는 dotnet-sdk-8.0에 든 Roslyn이다."""
import glob, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
CSC = sorted(glob.glob('/usr/lib/dotnet/sdk/*/Roslyn/bincore/csc.dll') + glob.glob('/usr/share/dotnet/sdk/*/Roslyn/bincore/csc.dll'))

# 이름, C#의 이름, 최소, 최대, 비트 수, 부호가 있는가
INTS = [('SByte', 'sbyte', '-128', '127', 8, 1), ('Byte', 'byte', '0', '255', 8, 0), ('Int16', 'short', '-32768', '32767', 16, 1), ('UInt16', 'ushort', '0', '65535', 16, 0),
        ('Int32', 'int', '-2147483648', '2147483647', 32, 1), ('UInt32', 'uint', '0', '4294967295', 32, 0), ('Int64', 'long', '-9223372036854775808', '9223372036854775807', 64, 1), ('UInt64', 'ulong', '0', '18446744073709551615', 64, 0)]


def ints():
    t = open(f'{HERE}/Int.template').read()
    out = []
    for name, cs, lo, hi, bits, signed in INTS:
        big = 'long' if signed else 'ulong'
        s = t.replace('$NAME', name).replace('$CS', cs).replace('$MIN', lo).replace('$MAX', hi).replace('$BITS', str(bits)).replace('$BIG', big).replace('$SIGNED', 'true' if signed else 'false')
        s = s.replace('$HASH', {8: '_v', 16: '_v', 32: '(int)_v', 64: '(int)_v ^ (int)(_v >> 32)'}[bits] if not (bits == 8 and signed or bits == 16 and signed) else ('(int)_v ^ (int)_v << 8' if bits == 8 else '(int)(ushort)_v | (int)_v << 16'))
        s = s.replace('$COMPARE', '_v - v' if bits < 32 else '_v < v ? -1 : _v > v ? 1 : 0')
        out.append(s)
    return 'namespace System {\n' + ''.join(out) + '}\n'


def exceptions():
    out = []
    for line in open(f'{HERE}/Exceptions.list'):
        line = line.rstrip('\n')
        if not line or line.startswith('#'):
            continue
        full, base, hr, msg = line.split('|')
        ns, name = full.rsplit('.', 1)
        # IOException만 (글, HRESULT) 생성자가 하나 더 있다
        more = f'public {name}(string message, int hresult) : base(message) {{ HResult = hresult; }}' if name == 'IOException' else ''
        out.append(f'''namespace {ns} {{ [Serializable] public class {name} : {base} {{
    public {name}() : base("{msg}") {{ HResult = unchecked((int)0x{hr}); }}
    public {name}(string message) : base(message ?? "{msg}") {{ HResult = unchecked((int)0x{hr}); }}
    public {name}(string message, System.Exception innerException) : base(message ?? "{msg}", innerException) {{ HResult = unchecked((int)0x{hr}); }}
    {more}
    protected {name}(System.Runtime.Serialization.SerializationInfo info, System.Runtime.Serialization.StreamingContext context) : base(info, context) {{ }}
}} }}
''')
    return 'using System;\n' + ''.join(out)


def events(m):
    """EVENTS(XEventHandler: A, B); 사건과 그것을 알리는 OnA, OnB는 모양이 모두 같아 여기서 풀어 쓴다"""
    h, names = m.group(1), re.split(r'\s*,\s*', m.group(2))
    a = h[:-7] + 'Args'
    return f'public event {h} ' + ', '.join(names) + '; ' + ' '.join(f'protected virtual void On{n}({a} e) {{ if ({n} != null) {n}(this, e); }}' for n in names)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else f'{HERE}/../core/assets/bcl.dll'
    with tempfile.TemporaryDirectory() as d:
        for n, s in [('Ints.cs', ints()), ('Exceptions.cs', exceptions())]:
            open(f'{d}/{n}', 'w').write(s)
        src = [f'{d}/Ints.cs', f'{d}/Exceptions.cs']
        for p in sorted(glob.glob(f'{HERE}/*.cs')):
            t = open(p).read()
            if 'EVENTS(' in t:
                p = f'{d}/{os.path.basename(p)}'
                open(p, 'w').write(re.sub(r'\bEVENTS\((\w+): ([\w, ]+)\);', events, t))
            src.append(p)
        # 0626: 몸이 없는 extern, 0649 0169 0414: 본체가 채우는 칸, 0660 0661 0659: Equals와 ==를 다른 곳에서 정의
        args = ['dotnet', CSC[-1], '-nologo', '-nostdlib', '-noconfig', '-unsafe', '-optimize+', '-debug-', '-deterministic', '-target:library', '-langversion:latest', '-runtimemetadataversion:v4.0.30319',
                '-pathmap:' + d + '=/gen,' + HERE + '=/bcl', '-nowarn:0109,1718,0626,0649,0169,0414,0660,0661,0659,0108,0114,0067,0618,1591,3021,0436,0824,8632,8981', '-out:' + out] + src
        env = dict(os.environ, DOTNET_CLI_TELEMETRY_OPTOUT='1', LANG='C.UTF-8')
        sys.exit(subprocess.run(args, env=env).returncode)


main()
