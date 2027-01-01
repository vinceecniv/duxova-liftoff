#!/usr/bin/env bash
# Pictures of the screens with an invented computer, in out/pictures. Usage: tests/pictures.sh [language] [theme] [name...]
set -euo pipefail
cd "$(dirname "$0")/.."; language=${1:-nl} theme=${2:-light}; shift 2 || :
mkdir -p out/pictures
podman run --rm --security-opt label=disable -v "$PWD:/src" -e LIFTOFF_LANGUAGE="$language" -e LIFTOFF_THEME="$theme" liftoff-builder bash -euc '
export LC_ALL=C.UTF-8 QT_FORCE_STDERR_LOGGING=1 QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software LIFTOFF_COMPUTER=/src/tests/demo/computer.json LIFTOFF_ENGINE=/src/tests/demo/engine LIFTOFF_IMAGES=/tmp/iso LIFTOFF_RELEASES=file:///src/tests/demo/releases.json LIFTOFF_METERED=1
mkdir -p /tmp/iso; cd /src/out/pictures; o=$1; shift
all=("simple|" "plain|plain" "account|fine-account" "wifi|fine-wifi" "looks|fine-looks" "screens|fine-screens" "power|fine-power" "install|fine-install" "system|fine-system" "confirm|confirm" "fetching||fetched:0.42" "preparing||preparing:-1" "writing||writing:0.42" "done||done:1" "keys|keys|done:1" "restart|restart|done:1" "failed||failed:removed")
for one in "${all[@]}"; do IFS="|" read -r name show state <<< "$one"
  [ $# = 0 ] || [[ " $* " = *" $name "* ]] || continue
  timeout 20 /src/out/app/duxova-liftoff --picture "$o-$name.png" "$show" "$state" 2>&1 | sed "s/^/$name: /" &
done; wait' - "$language-$theme" "$@"
