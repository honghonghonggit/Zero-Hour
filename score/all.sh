#!/bin/bash
# 채점을 모두 돌려 results/에 적고 docs/RESULTS.md를 만든다. 먼저 scripts/build.sh가 끝나 있어야 한다.
set -e
cd "$(dirname "$0")/.."
mkdir -p results; T=$(mktemp -d); trap 'rm -rf $T' EXIT
score/cpu/run.sh ${CPU:-500000} 4 | grep '^{' > $T/cpu
score/win/run.sh | grep '^{' > $T/win
python3 score/culprit.py > /dev/null
python3 score/culprit-net.py > /dev/null
(cd core && cargo build --release --bins -q); python3 score/probe.py | tail -1
python3 -I score/disasm.py --save $([ -d ${APPS:-/tmp/apps}/x ] && echo ${APPS:-/tmp/apps}/x) $([ -d ${APPS64:-/tmp/apps64}/x ] && echo ${APPS64:-/tmp/apps64}/x) | head -1
python3 score/crypt.py; python3 score/net/run.py
(cd core && cargo build --release --bins -q)
python3 score/image.py > $T/image
M="i686-w64-mingw32-gcc -O2 -s -w -mwindows -finput-charset=UTF-8"
# 받아 둔 공개 프로그램이 있으면 함께 잰다. 받는 법: python3 score/apps/fetch.py /tmp/apps
if [ -d "${APPS:=/tmp/apps}/x" ]; then
  python3 -I score/apps/run.py $APPS --save | tail -1
  python3 -I score/gui/run.py $APPS/x results/gui.json | grep 전체
fi
# 처음 보는 프로그램 묶음. 받는 법: python3 score/gui/fetch.py score/gui/wild-a.txt /tmp/wild
if [ -d "${WILD:=/tmp/wild}" ]; then for b in a b c; do python3 -I score/gui/run.py $WILD results/wild-$b.json --from score/gui/wild-$b.txt --blind | grep 전체; done; fi
python3 score/gl/run.py results/gl.json | tail -1
python3 -I score/unpack.py $([ -d $APPS/x ] && echo $APPS/x)
$M samples/locker.c -o $T/locker.exe -ladvapi32; $M samples/backup.c -o $T/backup.exe; $M samples/long.c -o $T/long.exe; $M samples/relay.c -o $T/relay.exe -ladvapi32 -lshell32
i686-w64-mingw32-gcc -O2 -w score/win/t_thread.c -o $T/thread.exe; i686-w64-mingw32-g++ -O2 -w -static score/win/t_except.cpp -o $T/except.exe
# 시간을 재는 것은 하나씩
R=core/target/release/rewind
{ $R $T/locker.exe 600 500000; $R $T/locker.exe 400 3000; $R $T/backup.exe 300 500; $R $T/long.exe 60 500000; $R $T/thread.exe 200 3000; $R $T/except.exe 200 3000; $R $T/relay.exe 200 3000; } > $T/rewind
W=core/target/release/whatif
{ for c in 0 1 2 3 4 5; do $M -DCIPHER=$c samples/locker.c -o $T/w.exe -ladvapi32; $W $T/w.exe 40; done
  $M -DTHREADS samples/locker.c -o $T/w.exe -ladvapi32; $W $T/w.exe 40
  $M -DWINDOW samples/locker.c -o $T/w.exe -ladvapi32 -lcomctl32 -lgdi32; $W $T/w.exe 40 905 695; } > $T/whatif
for s in locker clock backup courier winlock; do node score/wasm.mjs $s.exe 200; done > $T/wasm
python3 - $T <<'P'
import json, pathlib, sys
t = pathlib.Path(sys.argv[1])
rows = lambda n: [json.loads(x) for x in (t / n).read_text().splitlines()]
rw = [dict(견본=n, 간격=e, **r) for (n, e), r in zip([("잠그는 견본", 500000), ("잠그는 견본", 3000), ("복사 견본", 500), ("오래 도는 견본", 500000), ("스레드 시험", 3000), ("예외 시험", 3000), ("다른 프로그램을 켜는 견본", 3000)], rows("rewind"))]
pathlib.Path("results/checks.json").write_text(json.dumps(dict(cpu=rows("cpu"), win=rows("win"), image=rows("image"), rewind=rw, wasm=rows("wasm"), whatif=[dict(견본=n, **r) for n, r in zip(["암호 1", "암호 2", "암호 3", "암호 4", "암호 5", "암호 6", "여러 스레드로 잠그는 견본", "창을 띄우고 눌러야 잠그는 견본"], rows("whatif"))]), ensure_ascii=False, indent=1))
P
score/clr.sh
score/x64.sh
python3 scripts/results.py
