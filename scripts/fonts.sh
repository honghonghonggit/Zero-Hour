#!/bin/bash
# 가짜 PC의 글꼴을 만든다. Pretendard와 JetBrains Mono(둘 다 SIL OFL 1.1)에서 쓸 글자만 뽑는다.
# 필요: (cd web && npm ci), python -m pip install fonttools brotli
set -e
cd "$(dirname "$0")/.."
U=$(python3 - <<'P'
ks = {ord(bytes([a, b]).decode("euc-kr")) for a in range(0xB0, 0xC9) for b in range(0xA1, 0xFF)}  # 자주 쓰는 한글 2,350자
extra = [0x2010, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC, 0x2122, 0x2190, 0x2191, 0x2192, 0x2193, 0x221A, 0x2212, 0x25A0, 0x25B2, 0x25BC, 0x25CF, 0x2713]
print(",".join("%x" % c for c in sorted({*range(0x20, 0x7F), *range(0xA0, 0x180), *range(0x3131, 0x318F), *extra, *ks})))
P
)
one() { python3 -m fontTools.subset "$1" --unicodes="$2" --no-hinting --layout-features='' --drop-tables+=GSUB,GPOS,GDEF,DSIG,name,OS/2,post,hdmx --notdef-outline --output-file=core/assets/fonts/$3.ttf; }
P=web/node_modules/pretendard/dist/public/static/alternative
one $P/Pretendard-Regular.ttf "$U" ui
one $P/Pretendard-Bold.ttf 20-7e,a0-ff bold
one web/node_modules/@fontsource/jetbrains-mono/files/jetbrains-mono-latin-400-normal.woff2 20-7e,a0-ff mono
# 웹용으로 압축된 글꼴은 풀어 둔다
python3 -c "
from fontTools.ttLib import TTFont
f = TTFont('core/assets/fonts/mono.ttf'); f.flavor = None; f.save('core/assets/fonts/mono.ttf')"
