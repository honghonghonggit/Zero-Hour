#!/bin/bash
# 64비트만 따로 채점해 results/의 이름이 64로 끝나는 파일들에 적는다. score/all.sh가 마지막에 부른다.
# 필요: apt install gcc-mingw-w64-x86-64 g++-mingw-w64-x86-64 wine64
set -e
cd "$(dirname "$0")/.."
T=$(mktemp -d); trap 'rm -rf $T' EXIT
score/cpu/run.sh ${CPU:-500000} 4 64 | grep '^{' > $T/cpu
BITS=64 score/win/run.sh > $T/win.txt || true
grep '^{' $T/win.txt > $T/win
# 받는 법: python3 -I score/apps/fetch64.py /tmp/apps64
A=${APPS64:-/tmp/apps64}
if [ -d $A/x ]; then
  python3 -I score/apps/run.py $A --64 --save | tail -1
  python3 -I score/apps/run.py $A --64 --new --save | tail -1
fi
(cd core && cargo build --release --bins -q)
# 창 프로그램 묶음. 받는 법: python3 score/gui/fetch.py score/gui/wild64-a.txt /tmp/wild64. 다 묶음은 처음 한 번만 재는 것이라 여기 없다
if [ -d "${WILD64:=/tmp/wild64}" ]; then for b in a b; do BITS=64 python3 -I score/gui/run.py $WILD64 results/wild64-$b.json --from score/gui/wild64-$b.txt | grep 전체; done; fi
M="x86_64-w64-mingw32-gcc -O2 -s -w -mwindows -finput-charset=UTF-8"
$M samples/locker.c -o $T/locker.exe -ladvapi32; $M samples/backup.c -o $T/backup.exe; $M samples/long.c -o $T/long.exe; $M samples/relay.c -o $T/relay.exe -ladvapi32 -lshell32
x86_64-w64-mingw32-gcc -O2 -w score/win/t_thread.c -o $T/thread.exe; x86_64-w64-mingw32-g++ -O2 -w -static score/win/t_except.cpp -o $T/except.exe
R=core/target/release/rewind
{ $R $T/locker.exe 200 500000; $R $T/locker.exe 400 3000; $R $T/backup.exe 300 500; $R $T/long.exe 60 500000; $R $T/thread.exe 200 3000; $R $T/except.exe 200 3000; $R $T/relay.exe 200 3000
  if [ -d $A/x ]; then for n in 7z/7z rg/rg fzf/fzf dasel/dasel eza/eza; do $R $A/x/$n.exe 60 20000; done; fi; } > $T/rewind
BITS=64 python3 score/culprit.py > /dev/null
BITS=64 python3 score/crypt.py; BITS=64 python3 score/net/run.py
BITS=64 python3 -I score/unpack.py $([ -d $A/x ] && echo $A/x) $(for f in a b; do grep -v '^#' score/gui/wild64-$f.txt | sed "s|^|$WILD64/|; s|/App/.*||"; done | sort -u | while read d; do [ -d "$d" ] && echo "$d"; done)
W=core/target/release/whatif
{ for c in 0 1 2 3 4 5; do $M -DCIPHER=$c samples/locker.c -o $T/w.exe -ladvapi32; $W $T/w.exe 40; done
  $M -DTHREADS samples/locker.c -o $T/w.exe -ladvapi32; $W $T/w.exe 40
  $M -DWINDOW samples/locker.c -o $T/w.exe -ladvapi32 -lcomctl32 -lgdi32; $W $T/w.exe 40 905 695; } > $T/whatif
$M -DKEY=1 -DCIPHER=2 samples/locker.c -o $T/clock.exe -ladvapi32; $M -DWRAP samples/winlock.c -o $T/winlock.exe -ladvapi32 -lbcrypt
$M -DSTORY -DWAY=1 -DWRAP=2 samples/courier.c -o $T/courier.exe -ladvapi32 -lws2_32 -lwininet
for s in locker clock backup courier winlock; do node score/wasm.mjs $T/$s.exe 200; done > $T/wasm
python3 - $T <<'P'
import json, pathlib, sys
t = pathlib.Path(sys.argv[1])
rows = lambda n: [json.loads(x) for x in (t / n).read_text().splitlines()]
names = [("잠그는 견본", 500000), ("잠그는 견본", 3000), ("복사 견본", 500), ("오래 도는 견본", 500000), ("스레드 시험", 3000), ("예외 시험", 3000), ("다른 프로그램을 켜는 견본", 3000), *((n, 20000) for n in ("7z", "ripgrep(Rust)", "fzf(Go)", "dasel(Go)", "eza(Rust)"))]
pathlib.Path("results/checks64.json").write_text(json.dumps(dict(cpu=rows("cpu"), win=rows("win"), rewind=[dict(견본=n, 간격=e, **r) for (n, e), r in zip(names, rows("rewind"))],
    whatif=[dict(견본=n, **r) for n, r in zip(["암호 1", "암호 2", "암호 3", "암호 4", "암호 5", "암호 6", "여러 스레드로 잠그는 견본", "창을 띄우고 눌러야 잠그는 견본"], rows("whatif"))],
    wasm=[r | {"name": pathlib.Path(r["name"]).name} for r in rows("wasm")]), ensure_ascii=False, indent=1))
P
