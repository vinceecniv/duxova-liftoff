#!/usr/bin/env bash
# Pictures of the screens with an invented computer, in out/pictures. Usage: [SIZE=1248x1385] [COMPUTER=duxova] [DESKTOP=KDE] tests/pictures.sh [language] [theme] [name...]
set -euo pipefail
cd "$(dirname "$0")/.."; language=${1:-nl} theme=${2:-light}; shift 2 || :
mkdir -p out/pictures
podman run --rm --security-opt label=disable -v "$PWD:/src" -e LIFTOFF_LANGUAGE="$language" -e LIFTOFF_THEME="$theme" -e COMPUTER -e LIFTOFF_SLOW -e LIFTOFF_WAIT -e COUNT -e LANG_=${LANG_:-C.UTF-8} -e XDG_CURRENT_DESKTOP="${DESKTOP:-niri}" -e LIFTOFF_SIZE="${SIZE:-}" liftoff-builder bash -euc '
export LC_ALL=$LANG_ QT_FORCE_STDERR_LOGGING=1 QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software LIFTOFF_COMPUTER=/src/tests/demo/${COMPUTER:-computer}.json LIFTOFF_ENGINE=/src/tests/demo/engine LIFTOFF_IMAGES=/tmp/iso LIFTOFF_RELEASES=file:///src/tests/demo/releases.json LIFTOFF_METERED=1 LIFTOFF_COUNT=${COUNT-http://127.0.0.1:9/} APPIMAGE=/tmp/Liftoff.AppImage
mkdir -p /tmp/iso; cd /src/out/pictures; o=$1; shift
all=("simple|" "image|image" "how|how" "off|off" "about|about" "counting|counting" "about-text|about-text" "about-printers|about-printers" "printers|fine-printers" "plain|plain" "account|fine-account" "wifi|fine-wifi" "looks|fine-looks" "screens|fine-screens" "power|fine-power" "extras|fine-extras" "install|fine-install" "system|fine-system" "confirm|confirm" "passwords|confirm-passwords" "passwords-two|confirm-two" "passwords-weak|confirm-weak" "fetching||fetched:0.42" "downloading||downloading:0.14" "preparing||preparing:-1" "writing||writing:0.42" "stop-preparing|stop|preparing:-1" "stop-downloading|stop|downloading:0.14" "stop-writing|stop|writing:0.42" "stop-verifying|stop|verifying:0.6" "ahead-0|ahead-0|writing:0.1" "ahead-1|ahead-1|writing:0.1" "ahead-2|ahead-2|writing:0.2" "ahead-3|ahead-3|writing:0.2" "ahead-4|ahead-4|writing:0.3" "ahead-5|ahead-5|writing:0.3" "ahead-6|ahead-6|writing:0.4" "ahead-7|ahead-7|writing:0.4" "ahead-8|ahead-8|writing:0.5" "ahead-9|ahead-9|writing:0.5" "ahead-10|ahead-10|writing:0.6" "ahead-11|ahead-11|writing:0.6" "ahead-12|ahead-12|writing:0.7" "start||writing:0.07" "full||full" "full-done||done-full" "end||verifying:1" "done||done:1" "keys|keys|done:1" "restart|restart|done:1" "failed||failed:removed")
for one in "${all[@]}"; do IFS="|" read -r name show state <<< "$one"
  [ $# = 0 ] || [[ " $* " = *" $name "* ]] || continue
  timeout 20 /src/out/app/duxova-liftoff --picture "$o-$name.png" "$show" "$state" 2>&1 | sed "s/^/$name: /" &
done; wait' - "$language-$theme" "$@"
