#!/bin/bash
# 본체를 WebAssembly로, 견본을 exe로 만들어 화면 폴더에 넣는다.
# 필요: rustup target add wasm32-unknown-unknown · 견본을 다시 만들 때만 gcc-mingw-w64-i686
set -e
cd "$(dirname "$0")/.."
(cd core && cargo build --release --lib --target wasm32-unknown-unknown)
mkdir -p web/public/samples
cp core/target/wasm32-unknown-unknown/release/zero_hour.wasm web/public/
if command -v i686-w64-mingw32-gcc >/dev/null; then
  M="i686-w64-mingw32-gcc -Os -s -mwindows -finput-charset=UTF-8 -Wl,--no-insert-timestamp"
  $M samples/locker.c -o web/public/samples/locker.exe -ladvapi32
  $M -DKEY=1 -DCIPHER=2 samples/locker.c -o web/public/samples/clock.exe -ladvapi32
  $M -DWINDOW samples/locker.c -o web/public/samples/window.exe -ladvapi32 -lcomctl32 -lgdi32
  $M samples/backup.c -o web/public/samples/backup.exe
  $M -DSTORY samples/relay.c -o web/public/samples/relay.exe -ladvapi32
  $M -DWRAP samples/winlock.c -o web/public/samples/winlock.exe -ladvapi32 -lbcrypt
  $M -DSTORY -DWAY=1 -DWRAP=2 samples/courier.c -o web/public/samples/courier.exe -ladvapi32 -lws2_32 -lwininet
fi
ls -l web/public web/public/samples
