#!/usr/bin/env bash
# Fetch Raspberry Pi Imager and build the engine from it. Usage: engine/get.sh <build folder> [windows]
set -euo pipefail
version=v2.1.0 commit=59702384339f6096b9b84c98935384564a705fd1
here=$(cd "$(dirname "$0")" && pwd); out=$(mkdir -p "$1" && cd "$1" && pwd)
if [ "$(git -C "$out/source" rev-parse HEAD 2> /dev/null)" != $commit ]; then
  rm -rf "$out/source"; git -c advice.detachedHead=false clone -q --depth 1 -b $version https://github.com/raspberrypi/rpi-imager "$out/source"
  [ "$(git -C "$out/source" rev-parse HEAD)" = $commit ] || { echo "$version is not the commit that we know" >&2; exit 1; }
fi
git -C "$out/source" checkout -q -- .; python3 "$here/patch.py" "$out/source" ${2:-}
extra=(); [ "${2:-}" != windows ] || extra=(-G Ninja -DCMAKE_TOOLCHAIN_FILE="$here/../windows/toolchain.cmake" -DRPI_IMAGER_DISABLE_WINDOWS_HELPER=ON -DLIFTOFF_PROTOC="$out/protoc/protoc")
cmake -S "$out/source/src" -B "$out/build" -DBUILD_CLI_ONLY=ON -DCMAKE_BUILD_TYPE=Release -DGENERATE_TIMEZONES_FROM_IANA=OFF -DGENERATE_COUNTRIES_FROM_REGDB=OFF "${extra[@]}" > "$out/configure.log" 2>&1
if [ "${2:-}" = windows ] && ! [ -x "$out/protoc/protoc" ]; then
  cmake -S "$out/build/_deps/protobuf-src" -B "$out/protoc" -G Ninja -DCMAKE_BUILD_TYPE=Release -Dprotobuf_BUILD_TESTS=OFF -Dprotobuf_INSTALL=OFF -DABSL_ENABLE_INSTALL=OFF -Dprotobuf_WITH_ZLIB=OFF -DFETCHCONTENT_SOURCE_DIR_ABSL="$out/build/_deps/abseil-cpp-src" > "$out/protoc.log" 2>&1
  cmake --build "$out/protoc" -j "${JOBS:-4}" --target protoc >> "$out/protoc.log" 2>&1
fi
target=(); [ "${2:-}" != windows ] || target=(--target rpi-imager)  # the library and what it needs, no programs
cmake --build "$out/build" -j "${JOBS:-4}" "${target[@]}" > "$out/build.log"
if [ "${2:-}" = windows ]; then  # one library of all its parts, for CMakeLists.txt
  rm -rf "$out/parts"; mkdir "$out/parts"; n=0
  find "$out/build" -name '*.a' ! -name '*.dll.a' | while read -r part; do n=$((n + 1)); cp "$part" "$out/parts/$n-$(basename "$part")"; done
  ls -l "$out/parts"; exit
fi
cp "$out/build/liftoff-engine" "$out/"; find "$out/build" -name rpi-imager-writer -type f -exec cp {} "$out/" \;
ls -l "$out/liftoff-engine" "$out/rpi-imager-writer"
