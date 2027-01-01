#!/usr/bin/env bash
# Make out/duxova-liftoff-*.rpm for Fedora. Needs the engine in out/engine (see README.md).
set -euo pipefail
cd "$(dirname "$0")/.."
podman run --rm --security-opt label=disable -v "$PWD:/src" liftoff-builder bash -euc '
  rm -rf /src/out/root
  cmake -DCMAKE_INSTALL_PREFIX=/usr -S /src -B /tmp/b -G Ninja > /dev/null; ninja -C /tmp/b > /dev/null
  DESTDIR=/src/out/root cmake --install /tmp/b > /dev/null
  command -v rpmbuild > /dev/null || dnf -qy install rpm-build > /dev/null 2>&1
  rpmbuild -bb --quiet --define "_rpmdir /tmp/rpms" /src/linux/duxova-liftoff.spec
  rm -f /src/out/duxova-liftoff-*.rpm; cp /tmp/rpms/*/*.rpm /src/out/'
ls out/duxova-liftoff-*.rpm
