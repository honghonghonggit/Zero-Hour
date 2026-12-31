#!/bin/bash
# .NET만 따로 채점해 results/clr.json과 clr-rewind.json에 적는다. score/all.sh가 부른다.
# 필요: mono 6.8(mono-devel의 4.7.2-api 포함)과 dotnet SDK(C# 컴파일러)
set -e
cd "$(dirname "$0")/.."
(cd core && cargo build --release --bins -q)
python3 score/clr/run.py | tail -1
T=$(mktemp -d); trap 'rm -rf $T' EXIT
C=${CLR_OUT:-/tmp/clr}
# 시간을 재는 것은 하나씩
for n in basic collect file thread winform draw wgrid; do core/target/release/rewind $C/t_$n.exe 200 20000; done > $T/rewind
core/target/release/whatif $C/t_file.exe 40 > $T/whatif
for n in file text winform draw wgrid; do node score/wasm.mjs $C/t_$n.exe 100; done > $T/wasm
python3 - $T <<'P'
import json, pathlib, sys
t = pathlib.Path(sys.argv[1])
rows = lambda n: [json.loads(x) for x in (t / n).read_text().splitlines() if x.startswith("{")]
rw = [dict(견본=n, 간격=20000, **r) for n, r in zip(["기본 문법 시험", "모음 시험", "파일 시험", "스레드와 async 시험", "창 사건 시험", "그리기 시험", "표 시험"], rows("rewind"))]
pathlib.Path("results/clr-rewind.json").write_text(json.dumps(dict(rewind=rw, wasm=rows("wasm"), whatif=rows("whatif")), ensure_ascii=False, indent=1) + "\n")
P
