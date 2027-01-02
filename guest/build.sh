#!/bin/bash
# 가짜 PC에 넣을 DLL들을 만든다. 필요: apt install gcc-mingw-w64-i686 gcc-mingw-w64-x86-64 mingw-w64-tools
set -e
cd "$(dirname "$0")"
mkdir -p ../core/assets ../core/assets64
T=$(mktemp -d); trap 'rm -rf $T' EXIT
# 서로를 부르는 DLL이 있어서, 가져올 함수의 이름표(.a)는 부르는 소스에서 뽑아 만든다.
one() { # 이름 주소 가져오는DLL들…
  local n=$1 b=$2; shift 2
  local libs="" def=""
  for d in "$@"; do libs="$libs $L/$d.a"; done
  [ -f $n.def ] && def=$n.def
  [ $B = 64 ] && [ $n = msvcrt ] && def=$L/$n.def && python3 names64.py $n.def > $def
  [ -f $n.rc ] && $A-windres -I $L $n.rc $L/$n.res.o && def="$def $L/$n.res.o"
  $CC -Wl,--entry,$START,--image-base,$b $n.c $def -o $O/$n.dll $libs -lgcc
}
wait_all() { for j in $(jobs -p); do wait $j; done; } # 하나라도 실패하면 멈춘다
COMMON="-O2 -fno-builtin -ffreestanding -fno-ident -w -shared -nostdlib -Wl,--no-insert-timestamp -s"
# 같은 소스를 두 번 컴파일한다. 64비트 쪽은 스택을 거슬러 올라가는 표(.pdata)를 남겨야 예외가 돈다.
for B in 32 64; do
if [ $B = 32 ]; then
  A=i686-w64-mingw32 O=../core/assets START=_DllMain@12
  CC="$A-gcc $COMMON -fno-asynchronous-unwind-tables -mno-sse -march=i686 -mpreferred-stack-boundary=2 -Wl,--enable-stdcall-fixup,--kill-at"
else
  A=x86_64-w64-mingw32 O=../core/assets64 START=DllMain
  CC="$A-gcc $COMMON"
fi
L=$T/$B; mkdir -p $L
python3 imports.py $L $B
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
$A-widl -t -o $L/stdole2.tlb stdole.idl # 기본 형 설명서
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
one windowscodecs 0x76300000 kernel32 gdi32 user32 gdiplus &
one dwrite 0x76200000 kernel32 gdi32 user32 &
one usp10 0x76400000 kernel32 gdi32 user32 &
wait_all
done
# 명령 프롬프트 같은 기본 프로그램. 이것들은 평범한 윈도우 프로그램이라 진짜 윈도우에서도 돈다.
P="i686-w64-mingw32-gcc -Os -s -w -finput-charset=UTF-8 -Wl,--no-insert-timestamp"
$P -municode tools/tools.c tools/cmd.c -o ../core/assets/tools.exe &
$P -mwindows tools/notepad.c -o ../core/assets/notepad.exe &
# 자바스크립트 실행기. 깊이 들어가는 스크립트가 있어 스택을 넉넉히 잡는다
${P/-Os/-O2} -municode -fno-strict-aliasing -Wl,--stack,8388608 script/main.c -o ../core/assets/cscript.exe -lwinhttp -lshell32 -ladvapi32 -luser32 &
# 엑셀 자리에 들어가는 매크로 실행기
${P/-Os/-O2} -municode -mwindows -fno-strict-aliasing -Wl,--stack,8388608 macro/main.c -o ../core/assets/excel.exe -lwinhttp -lshell32 -ladvapi32 -luser32 -lgdi32 &
wait_all
ls -l ../core/assets ../core/assets64
