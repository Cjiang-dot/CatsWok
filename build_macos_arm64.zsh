#!/bin/zsh
set -euo pipefail
root=${0:A:h}
cd "$root"
if (( $# > 1 )) || [[ ${1:-} != "" && ${1:-} != --test ]]; then
    print -u2 "Usage: $0 [--test]"
    exit 2
fi

out="$root/build/macos-arm64"
mkdir -p "$out" .artifacts/build
work=$(mktemp -d "$root/.artifacts/build/macos-arm64.XXXXXX")
trap 'rm -rf "$work"' EXIT
app="$work/CatsWok.app"
mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
cp src/platform/macos/Info.plist "$app/Contents/"
cp src/platform/macos/CatKitchen.icns "$app/Contents/Resources/"
cxx=(xcrun --sdk macosx clang++ -std=c++17 -O2 -arch arm64 -mmacosx-version-min=11.0 -Isrc)
objects=()
for unit in save save_location session; do
    "$cxx[@]" -c "src/core/$unit.cpp" -o "$work/$unit.o"
    objects+=("$work/$unit.o")
done
"$cxx[@]" -fobjc-arc src/platform/macos/main.mm "$objects[@]" \
    -framework AppKit -framework Foundation -framework CoreGraphics -framework CoreFoundation \
    -o "$app/Contents/MacOS/CatsWok"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
if [[ ${1:-} == --test ]]; then
    for source in test/*.cpp; do
        binary="$work/${source:t:r}"
        "$cxx[@]" "$source" "$objects[@]" -o "$binary"
        "$binary" "$work"
    done
fi
ditto "$app" "$out/CatsWok.app"
codesign --verify --strict "$out/CatsWok.app"
print -r -- "$out/CatsWok.app"
