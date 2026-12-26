#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
./macOS/build.sh
app=build/Bloom.app
if [ -n "${DEVELOPER_ID:-}" ]; then
  codesign --force --timestamp --options runtime --sign "$DEVELOPER_ID" "$app"
fi
codesign --verify --strict "$app"
hdiutil create -ov -volname Bloom -srcfolder "$app" -format UDZO build/Bloom-arm64.dmg
hdiutil verify build/Bloom-arm64.dmg
