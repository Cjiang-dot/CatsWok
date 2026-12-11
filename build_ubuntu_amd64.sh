#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
cd "$root"
modes=(share debug)
check=0
for option in "$@"; do
    case $option in
        --share) modes=(share) ;;
        --debug) modes=(debug) ;;
        --test) check=1 ;;
        *) echo "Usage: $0 [--share | --debug] [--test]" >&2; exit 2 ;;
    esac
done
if [[ $(uname -s) != Linux || $(uname -m) != x86_64 ]]; then
    echo "Run this build in an amd64 Ubuntu environment." >&2
    exit 1
fi
if ! pkg-config --exists gtk+-3.0 pangocairo pangoft2 fontconfig x11 xi; then
    echo "Install build-essential, pkg-config, libgtk-3-dev and libxi-dev." >&2
    exit 1
fi
mkdir -p build/ubuntu-amd64 .artifacts/build
work=$(mktemp -d "$root/.artifacts/build/ubuntu-amd64.XXXXXX")
trap 'rm -rf "$work"' EXIT
compiler=${CXX:-g++}
flags=(-std=c++17 -O2 -pthread -Isrc)
"$compiler" "${flags[@]}" src/core/compile_strings.cpp -o "$work/compile_strings"
"$work/compile_strings" strings "$work/generated" arts/fonts/SourceHanSansCN-Regular.otf licenses/SourceHanSans-OFL.txt
flags+=("-I$work/generated")
"$compiler" "${flags[@]}" -c "$work/generated/catswok_fonts.cpp" -o "$work/embedded_fonts.o"
objects=("$work/embedded_fonts.o")
for unit in core/content_registry core/plugin_loader core/game core/i18n core/save core/save_location core/session core/obs_stream platform/posix/save_file; do
    obj="$work/${unit##*/}.o"
    "$compiler" "${flags[@]}" -c "src/$unit.cpp" -o "$obj"
    objects+=("$obj")
done
read -r -a gtk_flags <<< "$(pkg-config --cflags gtk+-3.0 pangocairo pangoft2 fontconfig x11 xi)"
read -r -a gtk_libs <<< "$(pkg-config --libs gtk+-3.0 pangocairo pangoft2 fontconfig x11 xi)"
mkdir -p build/ubuntu-amd64/tools "$work/packs"
"$compiler" "${flags[@]}" src/core/plugin_tool.cpp "$work/content_registry.o" "$work/plugin_loader.o" "$work/i18n.o" "$work/save_file.o" -o build/ubuntu-amd64/tools/plugin_tool
for pack in arts/plugins/*.catplugins; do
    build/ubuntu-amd64/tools/plugin_tool pack "$pack" "$work/packs/$(basename "$pack")"
done
products=()
for mode in "${modes[@]}"; do
    name=CatsWok
    debug_tools=0
    if [[ $mode == debug ]]; then name=CatsWok-DEBUG; debug_tools=1; fi
    products+=("$name")
    "$compiler" "${flags[@]}" "${gtk_flags[@]}" "-DCATSWOK_DEBUG_TOOLS=$debug_tools" \
        src/platform/ubuntu/main.cpp "${objects[@]}" "${gtk_libs[@]}" -o "$work/$name"
done
if (( check )); then
    for source in test/*.cpp; do
        case_name=$(basename "$source" .cpp)
        test_modes=(0)
        if [[ $case_name == player_tools ]]; then test_modes=(0 1); fi
        for flag in "${test_modes[@]}"; do
            fixture="$work/$case_name-$flag"
            mkdir "$fixture"
            cp "$work"/packs/*.catplugins "$fixture/"
            "$compiler" "${flags[@]}" "-DCATSWOK_DEBUG_TOOLS=$flag" "$source" "${objects[@]}" -o "$fixture/check"
            "$fixture/check" "$fixture"
        done
    done
fi
cp "$work"/packs/*.catplugins arts/catswok-icon.ico build/ubuntu-amd64/
mkdir -p build/ubuntu-amd64/licenses
cp licenses/SourceHanSans-OFL.txt build/ubuntu-amd64/licenses/
for name in "${products[@]}"; do
    mv -f "$work/$name" "build/ubuntu-amd64/$name"
    echo "$root/build/ubuntu-amd64/$name"
done
