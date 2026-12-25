#!/bin/bash
# 가짜 PC에 넣을 msvcrt.dll을 만든다. 필요: apt install gcc-mingw-w64-i686
set -e
cd "$(dirname "$0")"
mkdir -p ../core/assets
i686-w64-mingw32-gcc -O2 -fno-builtin -ffreestanding -fno-asynchronous-unwind-tables -mno-sse -march=i686 -w -shared -nostdlib \
  -Wl,--entry,_DllMain@12,--image-base,0x78000000,--no-insert-timestamp,--exclude-all-symbols -s msvcrt.c -o ../core/assets/msvcrt.dll -lkernel32 -lgcc
ls -l ../core/assets/msvcrt.dll
