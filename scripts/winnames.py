"""윈도우에 원래 있는 함수의 이름과 인자 크기를 모아 core/assets/winnames.txt를 만든다.
가짜 PC에 아직 없는 함수를 불렀을 때, 그것이 진짜 윈도우의 함수인지와 스택에서 인자를 몇 개 치워야 하는지 알기 위한 표다.
mingw-w64의 가져오기 이름표에서 뽑는다. 필요: gcc-mingw-w64-i686
python3 scripts/winnames.py"""
import pathlib, re, subprocess

LIB = pathlib.Path("/usr/i686-w64-mingw32/lib")
OUT = pathlib.Path(__file__).parent.parent / "core/assets/winnames.txt"
# 윈도우에 늘 있는 DLL만. d3dx처럼 따로 설치하는 것과 C 라이브러리는 뺀다.
DLLS = """aclui activeds advapi32 authz avicap32 avifil32 avrt bcrypt bluetoothapis cabinet cfgmgr32 comctl32 comdlg32 credui crypt32 cryptnet cryptui d2d1 d3d10 d3d11 d3d8 d3d9
dbghelp dcomp ddraw dhcpcsvc dinput dinput8 dnsapi dsound dwmapi dwrite dxgi dxva2 esent evr gdi32 gdiplus glu32 hid httpapi imagehlp imm32 iphlpapi kernel32 ktmw32 lz32 mapi32 mf mfplat
mfreadwrite mpr mprapi msacm32 mscms msctf msdmo mshtml msi msimg32 mstask msvfw32 mswsock ncrypt netapi32 newdev normaliz ntdll ntdsapi odbc32 odbccp32 ole32 oleacc oleaut32 oledlg olepro32
opengl32 pdh powrprof propsys psapi quartz rasapi32 rasdlg rpcrt4 rstrtmgr rtutils secur32 sensapi setupapi shcore shell32 shfolder shlwapi snmpapi sspicli sxs t2embed tapi32 tdh traffic url
urlmon user32 userenv usp10 uxtheme version vssapi wer wevtapi windowscodecs winhttp wininet winmm winscard winspool wintrust winusb wlanapi ws2_32 wsnmp32 wsock32 wtsapi32 xinput1_3 xinput9_1_0 xmllite""".split()

lines = []
for d in DLLS:
    a = LIB / f"lib{d}.a"
    if not a.exists():
        continue
    s = subprocess.run(["nm", a], capture_output=True, text=True).stdout
    v = sorted({(m[1], int(m[2]) // 4) for m in re.finditer(r" __imp__(\w+)@(\d+)$", s, re.M)})
    # 앞 이름과 겹치는 앞부분은 글자 수로 줄여 적는다. 윈도우 함수는 앞이 같은 것이 많다.
    out, last = [], ""
    for n, k in v:
        same = 0
        while same < min(len(n), len(last), 35) and n[same] == last[same]:
            same += 1
        out.append("0123456789abcdefghijklmnopqrstuvwxyz"[same] + n[same:] + f"@{k}")
        last = n
    if out:
        lines.append(f"{d}{'.drv' if d == 'winspool' else '.dll'} " + " ".join(out))
OUT.write_text("\n".join(lines) + "\n")
print(len(lines), "DLL", sum(l.count(" ") for l in lines), "함수", OUT.stat().st_size, "바이트")
