#!/bin/bash
# bash score/win/run.sh [시험 이름들]  (이름이 없으면 전부)
# BITS=64 를 앞에 붙이면 64비트로 컴파일해 비교한다. OPTS="O2"처럼 최적화 단계를 고를 수도 있다.
# 같은 exe를 Wine과 가짜 PC에서 돌려 출력과 종료 코드를 비교한다.
# 필요: apt install gcc-mingw-w64-i686 mingw-w64-tools wine wine32 wine64 xvfb pulseaudio
cd "$(dirname "$0")"
W=${*:-$(ls t_*.c t_*.cpp)}
CPU=i686; PFX=/tmp/zh-wine; [ "$BITS" = 64 ] && CPU=x86_64 && PFX=/tmp/zh-wine64
export WINEPREFIX=${WINEPREFIX:-$PFX}
(cd ../../core && cargo build --release --bin zh 2>&1 | grep -E "^error" -A8)
ZH=$PWD/../../core/target/release/zh; HERE=$PWD; T=$(mktemp -d); trap 'rm -rf $T' EXIT
Xvfb :97 -screen 0 1024x768x24 >/dev/null 2>&1 & XV=$!; trap 'kill $XV; rm -rf $T' EXIT
# Wine은 소리 장치가 없으면 DirectSound를 거절한다. 아무 데도 소리를 내지 않는 장치를 하나 붙여 준다.
PA=/tmp/zh-sound; mkdir -p $PA
[ -S $PA/sock ] && HOME=$PA XDG_RUNTIME_DIR=$PA pulseaudio --check 2>/dev/null || HOME=$PA XDG_RUNTIME_DIR=$PA pulseaudio -n --daemonize=yes --exit-idle-time=300 -L "module-null-sink sink_name=n" -L "module-native-protocol-unix socket=$PA/sock auth-anonymous=1" >/dev/null 2>&1
# t_dsound만 그 장치를 쓴다. waveOut은 장치가 있을 때 Wine이 설명서와 다르게 답한다(재생 중에 닫아도 받아 준다).
wn() { env -i DISPLAY=:97 HOME=$HOME PATH=$PATH LANG=C.UTF-8 $SOUND WINEDEBUG=-all WINEDLLOVERRIDES=winedbg.exe=d WINEPREFIX=$WINEPREFIX timeout 60 wine "$@"; }
wn cmd /c exit >/dev/null 2>&1
same=0; bad=0
for c in $W; do
  # 형 설명서가 필요한 시험은 .idl에서 만들어 exe 속에 넣는다(기본 설명서도 우리 것으로 만든다)
  if [ -f "${c%.c}.idl" ]; then $CPU-w64-mingw32-widl -t -o $T/stdole2.tlb ../../guest/stdole.idl && $CPU-w64-mingw32-widl -L$T -t -o "$T/${c%.c}.tlb" "${c%.c}.idl" || exit 1; fi
  for o in ${OPTS:-O0 O2 Os}; do
    e=$T/${c%.c*}-$o.exe
    case $c in *.cpp) CC="$CPU-w64-mingw32-g++ -static";; *) CC=$CPU-w64-mingw32-gcc;; esac
    $CC -$o -w "$c" -o "$e" -lusp10 -lgdi32 -lole32 -loleaut32 -luuid -lgdiplus -lshlwapi -lwinmm -lcrypt32 -lbcrypt -lws2_32 -lwininet -lwinhttp -liphlpapi -lpsapi -lrpcrt4 -lsetupapi -ldsound -ldwrite -finput-charset=UTF-8 -Wa,-I$T || exit 1
    rm -rf $WINEPREFIX/drive_c/zh_inf # t_inf가 C: 맨 위에 만드는 폴더
    D=$T/${c%.c*}-$o; mkdir $D # 앞 시험이 남긴 파일에 영향받지 않게 새 폴더에서
    SOUND=; [ ${c%.c} = t_dsound ] && SOUND=PULSE_SERVER=unix:$PA/sock
    (cd $D && wn "$e" >$T/w.txt 2>/dev/null; echo "종료 $?" >>$T/w.txt)
    ($ZH run "$e" >$T/z.txt 2>$T/z.err; echo "종료 $?" >>$T/z.txt)
    if cmp -s $T/w.txt $T/z.txt; then same=$((same+1)); else bad=$((bad+1)); echo "다름: $c -$o"; tail -1 $T/z.err; diff $T/w.txt $T/z.txt | head -${LINES_MAX:-10}; fi
  done
done
lines=$(cat t_*.c | grep -c printf)
echo "{\"같음\":$same,\"다름\":$bad}"
[ $bad = 0 ]
