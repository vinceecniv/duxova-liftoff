#!/usr/bin/env bash
# Build the parts of Qt that the app uses, for Windows and static. Usage, in windows.Containerfile: qt.sh fetch | base | rest
set -euo pipefail
version=$(rpm -q --qf '%{version}' qt6-qtbase-devel) to=/opt/qt toolchain=/usr/share/mingw/toolchain-ucrt64.cmake
fetch() { curl -fsSL --retry 5 "https://download.qt.io/official_releases/qt/${version%.*}/$version/submodules/$1-everywhere-src-$version.tar.xz" -o "$1.tar.xz"; mkdir "$1"; tar -xJf "$1.tar.xz" -C "$1" --strip-components=1; rm "$1.tar.xz"; }
# One log per part, and only its errors on the screen.
build() {
  local name=$1; shift
  { cmake -S "$name" -B "$name/out" -G Ninja -DCMAKE_TOOLCHAIN_FILE=$toolchain -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$to -DCMAKE_PREFIX_PATH=$to -DQT_HOST_PATH=/usr -DQT_HOST_PATH_CMAKE_DIR=/usr/lib64/cmake \
      -DBUILD_SHARED_LIBS=OFF -DQT_BUILD_EXAMPLES=OFF -DQT_BUILD_TESTS=OFF -DQT_GENERATE_SBOM=OFF "$@" \
    && nice ninja -C "$name/out" && cmake --install "$name/out"; } > "$name.log" 2>&1 || { grep -nE -A6 'error|Error|ERROR|FAILED' "$name.log" | tail -60; tail -5 "$name.log"; return 1; }
  rm -rf "$name"; echo "$name: good"
}
all() { local ids=(); for one in "$@"; do $one & ids+=($!); done; for id in "${ids[@]}"; do wait "$id"; done; }
case $1 in
  fetch) all "fetch qtbase" "fetch qtdeclarative" "fetch qtsvg" "fetch qtimageformats" "fetch qtshadertools" ;;
  base) build qtbase -DFEATURE_static_runtime=ON -DINPUT_opengl=no -DFEATURE_schannel=ON -DINPUT_openssl=no -DFEATURE_sql=OFF -DFEATURE_testlib=ON -DFEATURE_dbus=OFF -DFEATURE_icu=OFF \
          -DFEATURE_system_zlib=OFF -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF -DFEATURE_system_freetype=OFF -DFEATURE_system_harfbuzz=OFF -DFEATURE_system_pcre2=OFF -DFEATURE_printsupport=OFF -DFEATURE_widgets=OFF ;;
  rest) all "build qtsvg" "build qtimageformats" "build qtshadertools"
        build qtdeclarative -DFEATURE_qml_debug=OFF -DFEATURE_quickcontrols2_fusion=OFF -DFEATURE_quickcontrols2_imagine=OFF -DFEATURE_quickcontrols2_material=OFF -DFEATURE_quickcontrols2_universal=OFF -DFEATURE_quickcontrols2_fluentwinui3=OFF -DFEATURE_quickcontrols2_windows=OFF ;;
esac
