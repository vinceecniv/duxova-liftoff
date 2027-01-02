#!/usr/bin/env bash
# Make out/Duxova-Liftoff-x86_64.AppImage: one file that runs without an installation. Usage: linux/appimage.sh
set -euo pipefail
cd "$(dirname "$0")/.."; mkdir -p out/appimage
runtime=out/appimage/runtime sum=$(cut -d' ' -f1 linux/runtime.sha256)
[ -f $runtime ] || curl -fsSLo $runtime https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64
echo "$sum  $runtime" | sha256sum -c --quiet
podman image exists liftoff-appimage || podman build -t liftoff-appimage -f appimage.Containerfile .
podman run --rm --security-opt label=disable -e JOBS -v "$PWD:/src" liftoff-appimage bash -euc '
  source /opt/rh/gcc-toolset-14/enable; cd /src/out/appimage
  [ -x engine/liftoff-engine ] && [ engine/liftoff-engine -nt /src/engine/cli.cpp ] && [ engine/liftoff-engine -nt /src/engine/patch.py ] || JOBS=${JOBS:-5} nice /src/engine/get.sh /src/out/appimage/engine
  cmake -S /src -B app -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -Dengine=/src/out/appimage/engine > app.log; ninja -C app > ninja.log || { grep -v "^\[" ninja.log; exit 1; }
  rm -rf AppDir; DESTDIR=$PWD/AppDir cmake --install app > /dev/null; rm -r AppDir/usr/share/polkit-1  # only for a package
  python3 /src/linux/appdir.py AppDir "$CMAKE_PREFIX_PATH" "$(sed -n "s/^CMAKE_PROJECT_VERSION:STATIC=//p" app/CMakeCache.txt)"
  rm -f fs; mksquashfs AppDir fs -root-owned -noappend -comp zstd -Xcompression-level 19 -quiet -no-progress
  cat runtime fs > new; chmod 755 new; mv -f new /src/out/Duxova-Liftoff-x86_64.AppImage; rm fs  # moved: the old one may be open'
ls -l out/Duxova-Liftoff-x86_64.AppImage
