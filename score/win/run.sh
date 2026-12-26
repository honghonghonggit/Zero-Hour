#!/bin/bash
# bash score/win/run.sh [시험 이름들]  (이름이 없으면 전부)
# 같은 exe를 Wine과 가짜 PC에서 돌려 출력과 종료 코드를 비교한다.
# 필요: apt install gcc-mingw-w64-i686 wine wine32 xvfb
cd "$(dirname "$0")"
W=${*:-$(ls t_*.c t_*.cpp)}
(cd ../../core && cargo build --release --bin zh 2>&1 | grep -E "^error" -A8)
ZH=$PWD/../../core/target/release/zh; HERE=$PWD; T=$(mktemp -d); trap 'rm -rf $T' EXIT
Xvfb :97 -screen 0 1024x768x24 >/dev/null 2>&1 & XV=$!; trap 'kill $XV; rm -rf $T' EXIT
wn() { env -i DISPLAY=:97 HOME=$HOME PATH=$PATH LANG=C.UTF-8 WINEDEBUG=-all WINEDLLOVERRIDES=winedbg.exe=d WINEPREFIX=${WINEPREFIX:-/tmp/zh-wine} timeout 60 wine "$@"; }
wn cmd /c exit >/dev/null 2>&1
same=0; bad=0
for c in $W; do
  for o in O0 O2 Os; do
    e=$T/${c%.c*}-$o.exe
    case $c in *.cpp) CC="i686-w64-mingw32-g++ -static";; *) CC=i686-w64-mingw32-gcc;; esac
    $CC -$o -w "$c" -o "$e" -lgdi32 -lole32 -loleaut32 -luuid -lgdiplus -lshlwapi -lwinmm -lcrypt32 -lbcrypt -lws2_32 -lwininet -lwinhttp -liphlpapi || exit 1
    D=$T/${c%.c*}-$o; mkdir $D # 앞 시험이 남긴 파일에 영향받지 않게 새 폴더에서
    (cd $D && wn "$e" >$T/w.txt 2>/dev/null; echo "종료 $?" >>$T/w.txt)
    ($ZH run "$e" >$T/z.txt 2>$T/z.err; echo "종료 $?" >>$T/z.txt)
    if cmp -s $T/w.txt $T/z.txt; then same=$((same+1)); else bad=$((bad+1)); echo "다름: $c -$o"; tail -1 $T/z.err; diff $T/w.txt $T/z.txt | head -${LINES_MAX:-10}; fi
  done
done
lines=$(cat t_*.c | grep -c printf)
echo "{\"같음\":$same,\"다름\":$bad}"
[ $bad = 0 ]
