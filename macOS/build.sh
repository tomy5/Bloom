#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
app=build/Bloom.app
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
clang++ -std=c++17 -O3 -target arm64-apple-macosx13.0 -c Core/Core.cpp -o build/core.o
swiftc -O -import-objc-header Core/Core.h build/core.o -lc++ -target arm64-apple-macosx13.0 -module-cache-path "$PWD/build/modules" macOS/Sources/*.swift -o "$app/Contents/MacOS/Bloom"
cp Core/Fields.inc macOS/Fractal.metal "$app/Contents/Resources/"
cp macOS/Info.plist "$app/Contents/"
codesign --force --sign - "$app"
