#!/bin/bash
# 채점을 모두 돌려 results/에 적고 docs/RESULTS.md를 만든다. 먼저 scripts/build.sh가 끝나 있어야 한다.
set -e
cd "$(dirname "$0")/.."
mkdir -p results; T=$(mktemp -d); trap 'rm -rf $T' EXIT
score/cpu/run.sh ${CPU:-500000} 4 | grep '^{' > $T/cpu
score/win/run.sh | grep '^{' > $T/win
python3 score/culprit.py > /dev/null
(cd core && cargo build --release --bins -q)
M="i686-w64-mingw32-gcc -O2 -s -w -mwindows -finput-charset=UTF-8"
$M samples/locker.c -o $T/locker.exe -ladvapi32; $M samples/backup.c -o $T/backup.exe; $M samples/long.c -o $T/long.exe
# 시간을 재는 것은 하나씩
R=core/target/release/rewind
{ $R $T/locker.exe 600 500000; $R $T/locker.exe 400 3000; $R $T/backup.exe 300 500; $R $T/long.exe 60 500000; } > $T/rewind
for s in locker clock backup; do node score/wasm.mjs $s.exe 200; done > $T/wasm
python3 - $T <<'P'
import json, pathlib, sys
t = pathlib.Path(sys.argv[1])
rows = lambda n: [json.loads(x) for x in (t / n).read_text().splitlines()]
rw = [dict(견본=n, 간격=e, **r) for (n, e), r in zip([("잠그는 견본", 500000), ("잠그는 견본", 3000), ("복사 견본", 500), ("오래 도는 견본", 500000)], rows("rewind"))]
pathlib.Path("results/checks.json").write_text(json.dumps(dict(cpu=rows("cpu"), win=rows("win"), rewind=rw, wasm=rows("wasm")), ensure_ascii=False, indent=1))
P
python3 scripts/results.py
