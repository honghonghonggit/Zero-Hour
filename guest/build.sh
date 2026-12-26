#!/bin/bash
# 가짜 PC에 넣을 DLL들을 만든다. 필요: apt install gcc-mingw-w64-i686 mingw-w64-tools
set -e
cd "$(dirname "$0")"
mkdir -p ../core/assets
T=$(mktemp -d); trap 'rm -rf $T' EXIT
CC="i686-w64-mingw32-gcc -O2 -fno-builtin -ffreestanding -fno-asynchronous-unwind-tables -fno-ident -mno-sse -march=i686 -mpreferred-stack-boundary=2 -w -shared -nostdlib -Wl,--no-insert-timestamp,--enable-stdcall-fixup,--kill-at -s"
# 서로를 부르는 DLL이 있어서, 가져올 함수의 이름표(.a)는 부르는 소스에서 뽑아 만든다.
one() { # 이름 주소 가져오는DLL들…
  local n=$1 b=$2; shift 2
  local libs=""
  for d in "$@"; do libs="$libs $T/$d.a"; done
  local def=""; [ -f $n.def ] && def=$n.def
  [ -f $n.rc ] && i686-w64-mingw32-windres -I $T $n.rc $T/$n.res.o && def="$def $T/$n.res.o"
  $CC -Wl,--entry,_DllMain@12,--image-base,$b $n.c $def -o ../core/assets/$n.dll -L$T $libs -lgcc
}
python3 imports.py $T
one ntdll 0x77f00000 kernel32 ntdll &
one kernel32 0x77e00000 ntdll kernel32 &
one msvcrt 0x78000000 kernel32 ntdll &
one gdi32 0x77d00000 kernel32 gdi32 &
one user32 0x77c00000 kernel32 gdi32 user32 &
one comctl32 0x77b00000 kernel32 gdi32 user32 &
one comdlg32 0x77a00000 kernel32 gdi32 user32 &
one shell32 0x77900000 kernel32 gdi32 user32 shell32 &
one shlwapi 0x77800000 kernel32 gdi32 user32 advapi32 &
one riched20 0x77700000 kernel32 gdi32 user32 &
i686-w64-mingw32-widl -t -o $T/stdole2.tlb stdole.idl # 기본 형 설명서
one oleaut32 0x77600000 kernel32 gdi32 user32 advapi32 oleaut32 &
one ole32 0x77500000 kernel32 advapi32 &
one gdiplus 0x77400000 kernel32 gdi32 user32 &
one winmm 0x77100000 kernel32 &
one dsound 0x76500000 kernel32 user32 &
one bcrypt 0x77000000 kernel32 &
one advapi32 0x76f00000 kernel32 bcrypt advapi32 ntdll &
one crypt32 0x76e00000 kernel32 bcrypt advapi32 &
one ws2_32 0x76d00000 kernel32 ws2_32 &
one wininet 0x76c00000 kernel32 ws2_32 &
one winhttp 0x76b00000 kernel32 ws2_32 &
one urlmon 0x76a00000 kernel32 wininet &
one msimg32 0x77300000 gdi32 &
one uxtheme 0x77200000 kernel32 gdi32 user32 &
one opengl32 0x76900000 kernel32 gdi32 user32 &
one setupapi 0x76600000 kernel32 advapi32 shlwapi shell32 &
one rpcrt4 0x76700000 kernel32 rpcrt4 &
one glu32 0x76800000 kernel32 opengl32 &
one usp10 0x76400000 kernel32 gdi32 user32 &
# 명령 프롬프트 같은 기본 프로그램. 이것들은 평범한 윈도우 프로그램이라 진짜 윈도우에서도 돈다.
P="i686-w64-mingw32-gcc -Os -s -w -finput-charset=UTF-8 -Wl,--no-insert-timestamp"
$P -municode tools/tools.c tools/cmd.c -o ../core/assets/tools.exe &
$P -mwindows tools/notepad.c -o ../core/assets/notepad.exe &
for j in $(jobs -p); do wait $j; done # 하나라도 실패하면 멈춘다
ls -l ../core/assets
