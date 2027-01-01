#!/usr/bin/env bash
# Fetch Raspberry Pi Imager and build the engine from it. Usage: engine/get.sh <build folder>
set -euo pipefail
version=v2.1.0 commit=59702384339f6096b9b84c98935384564a705fd1
here=$(cd "$(dirname "$0")" && pwd); out=$(mkdir -p "$1" && cd "$1" && pwd)
if [ "$(git -C "$out/source" rev-parse HEAD 2> /dev/null)" != $commit ]; then
  rm -rf "$out/source"; git -c advice.detachedHead=false clone -q --depth 1 -b $version https://github.com/raspberrypi/rpi-imager "$out/source"
  [ "$(git -C "$out/source" rev-parse HEAD)" = $commit ] || { echo "$version is not the commit that we know" >&2; exit 1; }
fi
git -C "$out/source" checkout -q -- .; python3 "$here/patch.py" "$out/source"
cmake -S "$out/source/src" -B "$out/build" -DBUILD_CLI_ONLY=ON -DCMAKE_BUILD_TYPE=Release -DGENERATE_TIMEZONES_FROM_IANA=OFF -DGENERATE_COUNTRIES_FROM_REGDB=OFF > "$out/configure.log"
cmake --build "$out/build" -j "${JOBS:-4}" > "$out/build.log"
cp "$out/build/liftoff-engine" "$out/"; find "$out/build" -name rpi-imager-writer -type f -exec cp {} "$out/" \;
ls -l "$out/liftoff-engine" "$out/rpi-imager-writer"
