#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build/windows
export ZIG_GLOBAL_CACHE_DIR="$PWD/build/zig-global"
export ZIG_LOCAL_CACHE_DIR="$PWD/build/zig-cache"
cat Core/Fields.inc Windows/Display.hlsl >build/windows/Art.hlsl
"${ZIG:-zig}" c++ -target x86_64-windows-gnu -std=c++17 -O2 -DUNICODE -D_UNICODE -municode -Wl,--subsystem,windows Core/Core.cpp Windows/main.cpp -o build/windows/Bloom.exe -ld3d11 -ld3dcompiler_47 -ldxgi -lshell32 -luser32 -lwtsapi32 -ladvapi32 -lwindowscodecs -lole32 -lgdi32 -lcomdlg32
lib=$("${ZIG:-zig}" env | awk -F'"' '/"lib_dir"/ {print $4; exit}')
{
  for item in ../LICENSE libcxx/LICENSE.TXT libcxxabi/LICENSE.TXT libunwind/LICENSE.TXT libc/mingw/COPYING; do
    printf '\n--- Zig toolchain: %s ---\n' "$item"
    cat "$lib/$item"
  done
} >build/windows/Notices.txt
zip -j build/Bloom-Windows-x64.zip build/windows/Bloom.exe build/windows/Art.hlsl build/windows/Notices.txt
