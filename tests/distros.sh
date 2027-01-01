#!/usr/bin/env bash
# Does the AppImage start on other distributions? Makes a picture of its window on each. Usage: tests/distros.sh [pattern]
set -euo pipefail
cd "$(dirname "$0")/.."; mkdir -p out/distros
apt='apt-get -qq update && apt-get -qq install -y --no-install-recommends libgl1 libegl1 libopengl0 libfontconfig1 libfreetype6 libdbus-1-3 libglib2.0-0 libx11-6 libx11-xcb1 libxcb1 libwayland-client0 libudev1 libgbm1 libdrm2 ca-certificates'
all=("debian:12|$apt" "ubuntu:22.04|$apt" "ubuntu:26.04|$apt"
  "registry.fedoraproject.org/fedora:45|dnf -qy install mesa-libGL mesa-libEGL libglvnd-opengl libglvnd-glx dbus-libs fontconfig freetype libX11 libX11-xcb libxcb libwayland-client glib2 mesa-libgbm libdrm"
  "opensuse/tumbleweed|zypper -qn install libgthread-2_0-0 Mesa-libGL1 Mesa-libEGL1 libglvnd libdbus-1-3 fontconfig libfreetype6 libX11-6 libX11-xcb1 libxcb1 libwayland-client0 libgbm1 libdrm2"
  "archlinux|pacman -Syq --noconfirm --noprogressbar libglvnd mesa fontconfig freetype2 libx11 libxcb wayland glib2")
[ $# = 0 ] || mapfile -t all < <(printf "%s\n" "${all[@]}" | grep -E "$1")
for one in "${all[@]}"; do IFS="|" read -r image install <<< "$one"; name=${image##*/}; name=${name/:/-}
  { timeout 300 podman run --rm --security-opt label=disable -v "$PWD:/src" "$([[ $image = */*.*/* || $image = registry* ]] && echo "$image" || echo "docker.io/$([[ $image = */* ]] || echo library/)$image")" sh -c "($install) > /dev/null 2>&1
    export LC_ALL=C.UTF-8 QT_FORCE_STDERR_LOGGING=1 QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software APPIMAGE_EXTRACT_AND_RUN=1 LIFTOFF_LANGUAGE=nl LIFTOFF_COMPUTER=/src/tests/demo/computer.json
    /src/out/Duxova-Liftoff-x86_64.AppImage --picture /src/out/distros/$name.png > /tmp/log 2>&1 && echo '$name: good' || echo '$name: FAILED'; grep -v '^libEGL\|^MESA' /tmp/log | head -5" || echo "$name: FAILED"; } &
done; wait
