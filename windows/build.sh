#!/usr/bin/env bash
# Make out/Duxova-Liftoff.exe: one file for Windows 10 and 11 that runs without an installation. Usage: windows/build.sh
# JOBS is how much it compiles at once (4): about half a gigabyte of memory each, and the VM of the tests needs 5 beside it.
set -euo pipefail
cd "$(dirname "$0")/.."; mkdir -p out/windows
podman image exists liftoff-windows || podman build -t liftoff-windows -f windows.Containerfile .  # once, most of an hour
podman run --rm --security-opt label=disable -e JOBS -v "$PWD:/src" liftoff-windows bash -euc '
  cd /src/out/windows
  if ! [ -d engine/parts ] || [ -n "$(find /src/engine /src/windows/toolchain.cmake -newer engine/parts)" ]; then JOBS=${JOBS:-4} nice /src/engine/get.sh /src/out/windows/engine windows || { tail -n 5 engine/configure.log; grep -A8 -E "FAILED|error:" engine/build.log | cut -c1-600 | head -40; exit 1; }; fi
  if ! [ icon.ico -nt /src/assets/icon.svg ]; then for s in 16 20 24 32 48 64 256; do rsvg-convert -w $s -h $s /src/assets/icon.svg -o icon-$s.png; done; magick icon-{16,20,24,32,48,64,256}.png icon.ico; rm icon-*.png; fi
  cmake -S /src -B app -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=/src/windows/toolchain.cmake > app.log 2>&1 || { tail -30 app.log; exit 1; }
  nice ninja -C app -j ${JOBS:-4} > ninja.log || { grep -v "^\[" ninja.log | head -80; exit 1; }
  x86_64-w64-mingw32ucrt-strip -o /src/out/Duxova-Liftoff.exe.new app/Duxova-Liftoff.exe; mv -f /src/out/Duxova-Liftoff.exe.new /src/out/Duxova-Liftoff.exe
  # Nothing but what every Windows has
  x86_64-w64-mingw32ucrt-objdump -p /src/out/Duxova-Liftoff.exe | sed -n "s/.*DLL Name: //p" | sort -f | tr "\n" " "; echo'
ls -l out/Duxova-Liftoff.exe
