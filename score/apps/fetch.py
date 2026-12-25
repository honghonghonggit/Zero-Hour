"""공개된 32비트 윈도우 프로그램을 받아 푼다. 프로그램 자체는 저장소에 싣지 않고 주소와 지문(sha256)만 둔다.
쓰는 법: python fetch.py 받을폴더 [--pin]   (--pin은 지문을 새로 적는다)"""
import hashlib, json, pathlib, subprocess, sys, urllib.request, zipfile

HERE = pathlib.Path(__file__).parent
GH, SF = "https://github.com/", "https://downloads.sourceforge.net/project/"
SRC = {
    "jq": GH + "jqlang/jq/releases/download/jq-1.7.1/jq-windows-i386.exe",
    "7zr": GH + "ip7z/7zip/releases/download/24.09/7zr.exe",
    "rg": GH + "BurntSushi/ripgrep/releases/download/14.1.1/ripgrep-14.1.1-i686-pc-windows-msvc.zip",
    "fd": GH + "sharkdp/fd/releases/download/v8.7.1/fd-v8.7.1-i686-pc-windows-msvc.zip",
    "hexyl": GH + "sharkdp/hexyl/releases/download/v0.14.0/hexyl-v0.14.0-i686-pc-windows-msvc.zip",
    "bat": GH + "sharkdp/bat/releases/download/v0.24.0/bat-v0.24.0-i686-pc-windows-msvc.zip",
    "lz4": GH + "lz4/lz4/releases/download/v1.9.4/lz4_win32_v1_9_4.zip",
    "zstd": GH + "facebook/zstd/releases/download/v1.5.6/zstd-v1.5.6-win32.zip",
    "upx": GH + "upx/upx/releases/download/v4.2.4/upx-4.2.4-win32.zip",
    "npp": GH + "notepad-plus-plus/notepad-plus-plus/releases/download/v7.9.5/npp.7.9.5.portable.zip",
    "ros": GH + "reactos/reactos/releases/download/0.4.15-release/ReactOS-0.4.15-release-1-gdbb43bbaeb2-x86-live.zip",
    "grep": SF + "gnuwin32/grep/2.5.4/grep-2.5.4-bin.zip",
    "unx": SF + "unxutils/unxutils/current/UnxUtils.zip",
    "7za": SF + "sevenzip/7-Zip/9.20/7za920.zip",
    "sed": SF + "gnuwin32/sed/4.2.1/sed-4.2.1-bin.zip",
    "gawk": SF + "gnuwin32/gawk/3.1.6-1/gawk-3.1.6-1-bin.zip",
    "core": SF + "gnuwin32/coreutils/5.3.0/coreutils-5.3.0-bin.zip",
    "core-dep": SF + "gnuwin32/coreutils/5.3.0/coreutils-5.3.0-dep.zip",
    "grep-dep": SF + "gnuwin32/grep/2.5.4/grep-2.5.4-dep.zip",
    "sed-dep": SF + "gnuwin32/sed/4.2.1/sed-4.2.1-dep.zip",
    "tree": SF + "gnuwin32/tree/1.5.2.2/tree-1.5.2.2-bin.zip",
    "bc": SF + "gnuwin32/bc/1.06-2/bc-1.06-2-bin.zip",
    "bc-dep": SF + "gnuwin32/bc/1.06-2/bc-1.06-2-dep.zip",
    "lua": SF + "luabinaries/5.3.6/Tools%20Executables/lua-5.3.6_Win32_bin.zip",
    "opti": SF + "optipng/OptiPNG/optipng-0.7.7/optipng-0.7.7-win32.zip",
    "nasm": SF + "nasm/Win32%20binaries/2.07/nasm-2.07-win32.zip",
}

def main():
    out = pathlib.Path(sys.argv[1])
    pins = json.loads((HERE / "sha256.json").read_text()) if (HERE / "sha256.json").exists() else {}
    (out / "dl").mkdir(parents=True, exist_ok=True)
    for name, url in SRC.items():
        f = out / "dl" / (name + (".exe" if url.endswith(".exe") else ".zip"))
        if not f.exists():
            print("받는 중", name)
            f.write_bytes(urllib.request.urlopen(url).read())
        h = hashlib.sha256(f.read_bytes()).hexdigest()
        if "--pin" in sys.argv:
            pins[name] = h
        elif pins.get(name) != h:
            sys.exit(f"{name}: 지문이 달라요. 받은 파일이 바뀌었을 수 있어요")
        to = out / "x" / name
        if (out / "dl" / (name + ".done")).exists():
            continue
        if name.endswith("-dep"):  # 딸린 DLL은 그 프로그램 폴더에 함께 푼다
            to = to.with_name(name[:-4])
        to.mkdir(parents=True, exist_ok=True)
        if f.suffix == ".exe":
            (to / (name + ".exe")).write_bytes(f.read_bytes())
        else:
            zipfile.ZipFile(f).extractall(to)
        if name == "ros":
            # CD 그림 안의 프로그램만 꺼낸다
            iso = next(to.glob("*.iso"))
            subprocess.run(["7z", "x", "-y", "-bso0", f"-o{to}", str(iso), "reactos/*.exe", "reactos/system32/*.exe", "reactos/system32/*.dll"], check=True)
            iso.unlink()
        (out / "dl" / (name + ".done")).touch()
    if "--pin" in sys.argv:
        (HERE / "sha256.json").write_text(json.dumps(pins, indent=1) + "\n")
    print("준비 끝", len(SRC), "꾸러미")

main()
