"""guest/*.c에서 K(가져오기)로 선언한 함수를 모아 가져오기 이름표를 만든다. 어느 DLL의 것인지는 표시로 구분한다.
선언 앞 줄에 `// from 이름.dll`이 있으면 그 DLL, 없으면 kernel32다."""
import pathlib, re, subprocess, sys

out = pathlib.Path(sys.argv[1])
LONG = sys.argv[2:] == ["64"] # 64비트 이름표에는 넘기는 바이트 수(@N)가 붙지 않는다
SIZE = {"double": 8, "u64": 8, "i64": 8, "Pt": 8}
libs = {}
for f in sorted(pathlib.Path(".").glob("*.[ch]")):
    dll = "kernel32"
    for line in f.read_text().splitlines():
        m = re.match(r"// from (\w+)\.dll", line)
        if m:
            dll = m[1]
        m = re.match(r"^[\w ]+[ *]+K (\w+)\((.*?)\)(?: __attribute__.*)?;", line)
        if m:
            args = [a.strip() for a in re.sub(r"\([^()]*\)", "", m[2]).split(",") if a.strip() not in ("", "void")]
            n = sum(8 if "*" not in a and a.split()[-1 if len(a.split()) == 1 else 0] in SIZE else 4 for a in args)
            d = "ntdll" if m[1] in ("NtContinue", "ZhRaise", "ZhCrash", "RtlCaptureContext", "ZhFilter") or m[1].startswith("Rtl") else dll
            libs.setdefault(d, set()).add(m[1] if LONG else f"{m[1]}@{n}")
for d in ("kernel32", "ntdll", "user32", "gdi32", "advapi32", "shell32", "comctl32", "comdlg32", "shlwapi", "msvcrt", "oleaut32", "bcrypt", "ws2_32", "wininet", "opengl32", "rpcrt4", "gdiplus"):
    libs.setdefault(d, set())
for d, names in libs.items():
    (out / f"{d}.def").write_text(f"LIBRARY {d}.dll\nEXPORTS\n" + "".join(f"{n}\n" for n in sorted(names)))
    subprocess.run(["x86_64-w64-mingw32-dlltool" if LONG else "i686-w64-mingw32-dlltool", "-k", "-d", str(out / f"{d}.def"), "-l", str(out / f"{d}.a")], check=True)
