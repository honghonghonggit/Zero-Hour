"""공개된 32비트 윈도우 프로그램을 받아 푼다. 프로그램 자체는 저장소에 싣지 않고 주소와 지문(sha256)만 둔다.
쓰는 법: python fetch.py 받을폴더 [--pin]   (--pin은 지문을 새로 적는다)"""
import hashlib, json, pathlib, shutil, subprocess, sys, urllib.request, zipfile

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
    # 창이 뜨는 프로그램(gui.txt)
    "gui/7zinst/7z2408.exe": GH + "ip7z/7zip/releases/download/24.08/7z2408.exe",
    "gui/ahk": GH + "AutoHotkey/AutoHotkey/releases/download/v1.1.37.02/AutoHotkey_1.1.37.02.zip",
    "gui/dosbox/DOSBox0.74-3-win32-installer.exe": SF + "dosbox/dosbox/0.74-3/DOSBox0.74-3-win32-installer.exe",
    "gui/keepass": SF + "keepass/KeePass%201.x/1.42/KeePass-1.42.zip",
    "gui/nsis": SF + "nsis/NSIS%203/3.10/nsis-3.10.zip",
    "gui/rufus/rufus-3.22.exe": GH + "pbatard/rufus/releases/download/v3.22/rufus-3.22.exe",
    "gui/wds/windirstat1_1_2_setup.exe": SF + "windirstat/windirstat/1.1.2%20installer%20re-release%20%28more%20languages%21%29/windirstat1_1_2_setup.exe",
    "gui2/Git-2.40.0-32-bit/Git-2.40.0-32-bit.exe": GH + "git-for-windows/git/releases/download/v2.40.0.windows.1/Git-2.40.0-32-bit.exe",
    "gui2/OBS-27.2.4-x86/OBS-27.2.4-x86.exe": GH + "obsproject/obs-studio/releases/download/27.2.4/OBS-Studio-27.2.4-Full-Installer-x86.exe",
    "gui2/Rainmeter-4.5.17/Rainmeter-4.5.17.exe": GH + "rainmeter/rainmeter/releases/download/v4.5.17.3700/Rainmeter-4.5.17.exe",
    "gui2/innosetup-6.2.2/innosetup-6.2.2.exe": GH + "jrsoftware/issrc/releases/download/is-6_2_2/innosetup-6.2.2.exe",
    "gui2/Notepad2-mod/Notepad2-mod.exe": GH + "XhmikosR/notepad2-mod/releases/download/4.2.25.998/Notepad2-mod.4.2.25.998.exe",
    "gui2/expp": GH + "derceg/explorerplusplus/releases/download/version-1.4.0/explorerpp_x86.zip",
    "gui2/fceux": GH + "TASEmulators/fceux/releases/download/v2.6.6/fceux-2.6.6-win32.zip",
    "gui2/pea": GH + "peazip/PeaZip/releases/download/8.6.0/peazip_portable-8.6.0.WINDOWS.zip",
    "gui2/ph": GH + "processhacker/processhacker/releases/download/v2.39/processhacker-2.39-bin.zip",
    "gui2/snes": GH + "snes9xgit/snes9x/releases/download/1.60/snes9x-1.60-win32.zip",
    "gui2/vba": GH + "visualboyadvance-m/visualboyadvance-m/releases/download/v2.1.4/visualboyadvance-m-Win-32bit.zip",
    "gui2/wm": GH + "WinMerge/winmerge/releases/download/v2.16.14/winmerge-2.16.14-exe.zip",
    # 두 번째로 모은 안 본 창 프로그램. 첫 묶음을 고친 뒤에, 돌려 보기 전에 목록부터 정했다
    "gui3/winscp": SF + "winscp/WinSCP/6.7.2/WinSCP-6.7.2-Portable.zip",
    "gui3/scite": SF + "scintilla/SciTE/5.7.0/wscite32_570.zip",
    "gui3/vdub": SF + "virtualdub/virtualdub-win/1.10.4.35491/VirtualDub-1.10.4.zip",
    "gui3/ditto": SF + "ditto-cp/Ditto/3.24.246.0/DittoPortable_3_24_246_0.zip",
    "gui3/cuda": SF + "cudatext/release/1.242.2.0/cudatext-windows-i386-1.242.2.0.zip",
    "gui3/dcmd": SF + "doublecmd/Double%20Commander/v1.2.12/doublecmd-1.2.12.i386-win32.zip",
    "gui3/emule": SF + "emule/eMule%20Beta/0.50b%20BETA1/eMule0.50b_BETA1.zip",
    "gui3/mpchc": SF + "mpc-hc/MPC%20HomeCinema%20-%20Win32/MPC-HC_v1.7.9_x86/MPC-HC.1.7.9.x86.zip",
    "gui3/frhed": SF + "frhed/1.%20Stable%20Releases/1.6.0/Frhed-1.6.0-exe.zip",
    "gui3/udefrag": SF + "ultradefrag/stable-release/7.1.4/ultradefrag-portable-7.1.4.bin.i386.zip",
    "gui3/openttd": SF + "openttd/openttd/openttd-0.7.3/openttd-0.7.3-windows-win32.zip",
    "gui3/console": SF + "console/console-devel/2.00/Console-2.00b148-Beta_32bit.zip",
    "gui3/WinCDEmu-3.6/WinCDEmu-3.6.exe": SF + "wincdemu/wincdemu/3.6/WinCDEmu-3.6.exe",
    "gui/7zip": GH + "ip7z/7zip/releases/download/24.08/7z2408.exe",
}

def main():
    out = pathlib.Path(sys.argv[1])
    pins = json.loads((HERE / "sha256.json").read_text()) if (HERE / "sha256.json").exists() else {}
    (out / "dl").mkdir(parents=True, exist_ok=True)
    for name, url in SRC.items():
        f = out / "dl" / (name.replace("/", "+").removesuffix(".exe") + (".exe" if url.endswith(".exe") else ".zip"))
        if not f.exists():
            print("받는 중", name)
            f.write_bytes(urllib.request.urlopen(url).read())
        h = hashlib.sha256(f.read_bytes()).hexdigest()
        if "--pin" in sys.argv:
            pins[name] = h
        elif pins.get(name) != h:
            sys.exit(f"{name}: 지문이 달라요. 받은 파일이 바뀌었을 수 있어요")
        to = out / "x" / name
        if f.with_suffix(".done").exists():
            continue
        if name.endswith("-dep"):  # 딸린 DLL은 그 프로그램 폴더에 함께 푼다
            to = to.with_name(name[:-4])
        if name.endswith(".exe"):  # 내려받은 것이 프로그램 자체이고 자리까지 정해져 있다
            to = to.parent
        to.mkdir(parents=True, exist_ok=True)
        if name == "gui/7zip":  # 설치 파일을 풀면 나온다
            subprocess.run(["7z", "x", "-y", "-bso0", f"-o{to}", str(f)], check=True)
        elif f.suffix == ".exe":
            (to / (name.split("/")[-1].removesuffix(".exe") + ".exe")).write_bytes(f.read_bytes())
        else:
            zipfile.ZipFile(f).extractall(to)
        if name == "ros":
            # CD 그림 안의 프로그램만 꺼낸다
            iso = next(to.glob("*.iso"))
            subprocess.run(["7z", "x", "-y", "-bso0", f"-o{to}", str(iso), "reactos/*.exe", "reactos/system32/*.exe", "reactos/system32/*.dll"], check=True)
            iso.unlink()
            # 카드놀이는 cards.dll을 곁에 두어야 한다. 윈도우 부품이 가득한 폴더에서 따로 빼 둔다
            (to / "cards").mkdir(exist_ok=True)
            for n in ("sol.exe", "spider.exe", "cards.dll"):
                shutil.copy(to / "reactos/system32" / n, to / "cards")
        f.with_suffix(".done").touch()
    if "--pin" in sys.argv:
        pins = {n: pins[n] for n in SRC}
        (HERE / "sha256.json").write_text(json.dumps(pins, indent=1) + "\n")
    print("준비 끝", len(SRC), "꾸러미")

main()
