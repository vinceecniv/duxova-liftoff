#!/usr/bin/env bash
# Build the app in the container and run its tests. Usage: ./build.sh [test]. The engine: engine/get.sh out/engine
set -euo pipefail
cd "$(dirname "$0")"
podman run --rm --security-opt label=disable -v "$PWD:/src" -e QT_QPA_PLATFORM=offscreen liftoff-builder bash -euc '
cmake -S /src -B /src/out/app -G Ninja -DCMAKE_BUILD_TYPE=Release > /src/out/app.log; ninja -C /src/out/app | grep -vE "^\[|^ninja: (Entering|no work)" || :
test -x /src/out/app/duxova-liftoff; [ "${1:-}" != test ] && exit
export HASH_1=$(openssl passwd -6 -salt abcdefghijklmnop duxova12) HASH_2=$(openssl passwd -6 -salt 0123456789./ABCD "pässwörd — long enough to need more than one round of sixty-four bytes of sum")
cd /src/out/app; ./test-core -silent' - "${1:-}"
