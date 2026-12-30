#!/bin/sh
# builds LISSAJOUS on a Mac: AU, VST3 and the app. Everything stays in build/; "install" copies the plugins into your own ~/Library
set -e
cd "$(dirname "$0")/.."
mkdir -p build
[ -d /Applications/Xcode.app ] && export DEVELOPER_DIR="${DEVELOPER_DIR:-/Applications/Xcode.app/Contents/Developer}"
CM=$(command -v cmake || true)
if [ -z "$CM" ]; then
  V=3.31.6; D="build/cmake-$V-macos-universal"
  [ -d "$D" ] || curl -fsSL "https://github.com/Kitware/CMake/releases/download/v$V/cmake-$V-macos-universal.tar.gz" | tar xz -C build
  CM="$PWD/$D/CMake.app/Contents/bin/cmake"
fi
"$CM" -S . -B build/mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES="${ARCHS:-arm64;x86_64}"
"$CM" --build build/mac --config Release -j "$(sysctl -n hw.ncpu)"
A=build/mac/LISSAJOUS_artefacts/Release
for f in "$A/AU/LISSAJOUS.component" "$A/VST3/LISSAJOUS.vst3" "$A/Standalone/LISSAJOUS.app"; do codesign --force --deep -s - "$f"; echo "built: $f"; done
if [ "$1" = install ]; then
  for p in "AU/LISSAJOUS.component Components" "VST3/LISSAJOUS.vst3 VST3"; do
    set -- $p; T="$HOME/Library/Audio/Plug-Ins/$2"; mkdir -p "$T"
    if [ -e "$T/$(basename "$1")" ]; then mkdir -p _to_delete; mv "$T/$(basename "$1")" "_to_delete/$(date +%Y%m%d%H%M%S)-$(basename "$1")"; fi
    ditto "$A/$1" "$T/$(basename "$1")"; touch "$T/$(basename "$1")"; echo "installed: $T/$(basename "$1")"
  done
fi
