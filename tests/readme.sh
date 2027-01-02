#!/usr/bin/env bash
# The pictures of README.md, in docs/, with an invented computer. Needs ./build.sh before it, and ImageMagick.
set -euo pipefail
cd "$(dirname "$0")/.."; rm -rf out/readme; mkdir -p out/readme docs; cp -r tests/demo out/readme/demo
# The invented computer speaks English here.
sed -i 's/nl_NL/en_US/; s#Europe/Amsterdam#America/New_York#; s/"Thuis"/"Home"/; s/"variant": "intl"/"variant": ""/; s#/src/tests/demo#/src/out/readme/demo#g' out/readme/demo/computer.json
sed -i 's/VAKANTIE/HOLIDAY/' out/readme/demo/engine
podman run --rm --security-opt label=disable -v "$PWD:/src" liftoff-builder bash -euc '
cd /src/out/readme; export LC_ALL=C.UTF-8 QT_SCALE_FACTOR=2 QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software XDG_CURRENT_DESKTOP=KDE LIFTOFF_LANGUAGE=en LIFTOFF_COMPUTER=$PWD/demo/computer.json LIFTOFF_ENGINE=$PWD/demo/engine LIFTOFF_IMAGES=/tmp LIFTOFF_RELEASES=file:///src/tests/demo/releases.json LIFTOFF_METERED=1
for theme in light dark; do for one in "choose|simple|fetched:0.42" "advanced|fine-screens|fetched:0.42" "writing||writing:0.42" "done||done:1"; do
  IFS="|" read -r name show state <<< "$one"; LIFTOFF_THEME=$theme timeout 40 /src/out/app/duxova-liftoff --picture "$name-$theme.png" "$show" "$state" &
done; wait; done'
for one in out/readme/*.png; do magick "$one" -resize 1600x -quality 88 "docs/$(basename "$one" .png).webp"; done
