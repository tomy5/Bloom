#!/bin/sh
set -eu
cd "$(dirname "$0")"
app=build/Mandelbrot.app
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
swiftc -O -target arm64-apple-macosx13.0 -module-cache-path "$PWD/build/modules" Sources/*.swift -o "$app/Contents/MacOS/Mandelbrot"
cp Fractal.metal "$app/Contents/Resources/"
cp Info.plist "$app/Contents/"
codesign --force --sign - "$app"
