#!/usr/bin/env bash
# Build the app in the container and run its tests. Usage: ./build.sh [test]. The engine: engine/get.sh out/engine
set -euo pipefail
cd "$(dirname "$0")"
podman run --rm --security-opt label=disable -v "$PWD:/src" -e QT_QPA_PLATFORM=offscreen liftoff-builder bash -euc '
cmake -S /src -B /src/out/app -G Ninja -DCMAKE_BUILD_TYPE=Release > /src/out/app.log; ninja -C /src/out/app > /src/out/ninja.log || { grep -vE "^\[" /src/out/ninja.log; exit 1; }
test -x /src/out/app/duxova-liftoff; [ "${1:-}" != test ] && exit
export HASH_1=$(openssl passwd -6 -salt abcdefghijklmnop duxova12) HASH_2=$(openssl passwd -6 -salt 0123456789./ABCD "pässwörd — long enough to need more than one round of sixty-four bytes of sum")
cd /src/out/app; ./test-core -silent
# The screens load without a complaint
said=$(LC_ALL=C.UTF-8 QT_FORCE_STDERR_LOGGING=1 QT_QUICK_BACKEND=software LIFTOFF_COMPUTER=/src/tests/demo/computer.json LIFTOFF_ENGINE=/src/tests/demo/engine LIFTOFF_IMAGES=/tmp LIFTOFF_RELEASES=file:///src/tests/demo/releases.json LIFTOFF_METERED=1 timeout 20 ./duxova-liftoff --picture /tmp/x.png keys done:1 2>&1 | grep -F "qrc:" || :)
[ -z "$said" ] && echo "Screens: good" || { echo "$said"; exit 1; }' - "${1:-}"
