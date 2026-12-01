#!/usr/bin/env bash
set -euo pipefail
root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
cd "$root"
if (( $# > 1 )) || [[ ${1:-} != "" && ${1:-} != --test ]]; then
    echo "Usage: $0 [--test]" >&2
    exit 2
fi
if [[ $(uname -s) != Linux || $(uname -m) != x86_64 ]]; then
    echo "Run this build in an amd64 Ubuntu environment." >&2
    exit 1
fi
if ! pkg-config --exists gtk+-3.0 pangocairo x11 xi; then
    echo "Install build-essential, pkg-config, libgtk-3-dev and libxi-dev." >&2
    exit 1
fi
mkdir -p build/ubuntu-amd64 .artifacts/build
work=$(mktemp -d "$root/.artifacts/build/ubuntu-amd64.XXXXXX")
trap 'rm -rf "$work"' EXIT
compiler=${CXX:-g++}
flags=(-std=c++17 -O2 -Isrc)
objects=()
for unit in save save_location session; do
    "$compiler" "${flags[@]}" -c "src/core/$unit.cpp" -o "$work/$unit.o"
    objects+=("$work/$unit.o")
done
read -r -a gtk_flags <<< "$(pkg-config --cflags gtk+-3.0 pangocairo x11 xi)"
read -r -a gtk_libs <<< "$(pkg-config --libs gtk+-3.0 pangocairo x11 xi)"
"$compiler" "${flags[@]}" "${gtk_flags[@]}" src/platform/ubuntu/main.cpp "${objects[@]}" \
    "${gtk_libs[@]}" -o "$work/catswok"
if [[ ${1:-} == --test ]]; then
    for source in test/*.cpp; do
        binary="$work/$(basename "$source" .cpp)"
        "$compiler" "${flags[@]}" "$source" "${objects[@]}" -o "$binary"
        "$binary" "$work"
    done
fi
mv -f "$work/catswok" build/ubuntu-amd64/catswok
echo "$root/build/ubuntu-amd64/catswok"
