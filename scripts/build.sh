#!/bin/bash
# 본체를 WebAssembly로, 견본을 exe로 만들어 화면 폴더에 넣는다.
# 필요: rustup target add wasm32-unknown-unknown · 견본을 다시 만들 때만 gcc-mingw-w64-i686
set -e
cd "$(dirname "$0")/.."
(cd core && cargo build --release --lib --target wasm32-unknown-unknown)
mkdir -p web/public/samples
cp core/target/wasm32-unknown-unknown/release/zero_hour.wasm web/public/
cp samples/js/parcel.js web/public/samples/
python3 samples/macro/quote.py web/public/samples/quote.xlsm
if command -v i686-w64-mingw32-gcc >/dev/null; then
  M="i686-w64-mingw32-gcc -Os -s -mwindows -finput-charset=UTF-8 -Wl,--no-insert-timestamp"
  $M samples/locker.c -o web/public/samples/locker.exe -ladvapi32
  $M -DKEY=1 -DCIPHER=2 samples/locker.c -o web/public/samples/clock.exe -ladvapi32
  $M -DWINDOW samples/locker.c -o web/public/samples/window.exe -ladvapi32 -lcomctl32 -lgdi32
  $M samples/fortune.c -o web/public/samples/fortune.exe -ladvapi32
  $M samples/backup.c -o web/public/samples/backup.exe
  $M -DSTORY samples/relay.c -o web/public/samples/relay.exe -ladvapi32
  $M -DWRAP samples/winlock.c -o web/public/samples/winlock.exe -ladvapi32 -lbcrypt
  $M -DSTORY -DWAY=1 -DWRAP=2 samples/courier.c -o web/public/samples/courier.exe -ladvapi32 -lws2_32 -lwininet
  # 압축해 둔 견본. 켜지면 스스로 풀린다. 공개 압축 도구 UPX를 쓴다(apt install upx-ucl)
  if command -v upx >/dev/null; then
    $M -DTHREADS samples/locker.c -o web/public/samples/packed.exe -ladvapi32
    upx -qqq --lzma web/public/samples/packed.exe
  fi
fi
# C#으로 만든 견본. 컴파일러는 dotnet SDK에 든 것을, 클래스 이름표는 mono의 것을 쓴다
CSC=$(ls /usr/lib/dotnet/sdk/*/Roslyn/bincore/csc.dll 2>/dev/null | head -1); L=/usr/lib/mono/4.5
if [ -n "$CSC" ] && [ -d $L ]; then
  dotnet "$CSC" -nologo -noconfig -nostdlib+ -o+ -debug- -deterministic+ -target:winexe -platform:x86 -out:web/public/samples/album.exe \
    -r:$L/mscorlib.dll -r:$L/System.dll -r:$L/System.Core.dll -r:$L/System.Drawing.dll -r:$L/System.Windows.Forms.dll samples/Album.cs
fi
ls -l web/public web/public/samples
