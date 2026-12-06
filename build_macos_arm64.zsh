#!/bin/zsh
set -euo pipefail
root=${0:A:h}
cd "$root"
modes=(share debug)
check=0
for option in "$@"; do
    case $option in
        --share) modes=(share) ;;
        --debug) modes=(debug) ;;
        --test) check=1 ;;
        *) print -u2 "Usage: $0 [--share | --debug] [--test]"; exit 2 ;;
    esac
done

out="$root/build/macos-arm64"
mkdir -p "$out" .artifacts/build
work=$(mktemp -d "$root/.artifacts/build/macos-arm64.XXXXXX")
trap 'rm -rf "$work"' EXIT
cxx=(xcrun --sdk macosx clang++ -std=c++17 -O2 -arch arm64 -mmacosx-version-min=11.0 -Isrc)
"$cxx[@]" src/core/compile_strings.cpp -o "$work/compile_strings"
"$work/compile_strings" strings "$work/generated" arts/fonts/SourceHanSansCN-Regular.otf licenses/SourceHanSans-OFL.txt
cxx+=("-I$work/generated")
"$cxx[@]" -c "$work/generated/catswok_fonts.cpp" -o "$work/embedded_fonts.o"
objects=("$work/embedded_fonts.o")
for unit in core/content_registry core/plugin_loader core/game core/i18n core/save core/save_location core/session core/obs_stream platform/posix/save_file; do
    "$cxx[@]" -c "src/$unit.cpp" -o "$work/${unit:t}.o"
    objects+=("$work/${unit:t}.o")
done
mkdir -p "$out"/tools "$work/packs"
"$cxx[@]" src/core/plugin_tool.cpp "$work/content_registry.o" "$work/plugin_loader.o" "$work/i18n.o" "$work/save_file.o" -o "$out"/tools/plugin_tool
for pack in arts/plugins/*.catplugins; do
    "$out"/tools/plugin_tool pack "$pack" "$work/packs/$(basename "$pack")"
done
products=()
frameworks=(-framework ImageIO -framework AppKit -framework Foundation -framework CoreGraphics
            -framework CoreFoundation -framework CoreText -framework CoreServices -framework ServiceManagement)
for mode in "$modes[@]"; do
    name=CatsWok
    debugTools=0
    if [[ $mode == debug ]]; then name=CatsWok-DEBUG; debugTools=1; fi
    products+=("$name")
    app="$work/$name.app"
    mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
    cp src/platform/macos/Info.plist "$app/Contents/"
    mkdir -p "$app/Contents/Resources/licenses"
    cp licenses/SourceHanSans-OFL.txt "$app/Contents/Resources/licenses/"
    cp "$work"/packs/*.catplugins "$app/Contents/Resources/"
    cp src/platform/macos/CatKitchen.icns "$app/Contents/Resources/"
    plist="$app/Contents/Info.plist"
    index=0
    for catalog in strings/*.yaml; do
        plutil -insert "CFBundleLocalizations.$index" -string "${catalog:t:r}" "$plist"
        (( ++index ))
    done
    for field in CFBundleExecutable CFBundleName CFBundleDisplayName; do
        plutil -replace "$field" -string "$name" "$plist"
    done
    if [[ $mode == debug ]]; then plutil -replace CFBundleIdentifier -string org.catswok.DesktopPet.debug "$plist"; fi
    "$cxx[@]" -fobjc-arc "-DCATSWOK_DEBUG_TOOLS=$debugTools" src/platform/macos/main.mm "$objects[@]" \
        "$frameworks[@]" \
        -o "$app/Contents/MacOS/$name"
    codesign --force --sign - "$app"
    codesign --verify --strict "$app"
done
if (( check )); then
    for source in test/*.cpp; do
        testModes=(0)
        if [[ ${source:t:r} == player_tools ]]; then testModes=(0 1); fi
        for flag in "$testModes[@]"; do
            fixture="$work/${source:t:r}-$flag"
            mkdir "$fixture"
            cp "$work"/packs/*.catplugins "$fixture/"
            "$cxx[@]" "-DCATSWOK_DEBUG_TOOLS=$flag" "$source" "$objects[@]" -o "$fixture/check"
            "$fixture/check" "$fixture"
        done
    done
    fixture="$work/plugin-render"
    mkdir "$fixture"
    cp "$work"/packs/*.catplugins "$fixture/"
    "$cxx[@]" -fobjc-arc -DCATSWOK_DEBUG_TOOLS=0 test/macos/plugin_render.mm "$objects[@]" \
        "$frameworks[@]" -o "$fixture/check"
    "$fixture/check" "$fixture"
fi
for name in "$products[@]"; do
    ditto "$work/$name.app" "$out/$name.app"
    codesign --verify --strict "$out/$name.app"
    print -r -- "$out/$name.app"
done
