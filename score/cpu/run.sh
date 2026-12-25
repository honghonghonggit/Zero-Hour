#!/bin/bash
# 가짜 CPU를 진짜 CPU와 비교한다. 쓰는 법: score/cpu/run.sh [씨앗마다 개수] [씨앗 개수]
set -e
cd "$(dirname "$0")/../../core"
cargo build --release --bin cpufuzz 2>&1 | grep -E "^error" -A8 || true
T=$(mktemp -d); trap 'rm -rf $T' EXIT
gcc -m32 -O1 -no-pie ../score/cpu/native.c -o $T/native
F=target/release/cpufuzz
one() { $F gen $1 $2 $T/c$2 && $T/native $T/c$2 $T/a$2 && $F check $T/c$2 $T/a$2; rm -f $T/?$2; }
for s in $(seq 1 ${2:-4}); do one ${1:-100000} $s & P="$P $!"; done
R=0; for p in $P; do wait $p || R=1; done; exit $R
