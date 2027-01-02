# An older system with the official Qt, so that the AppImage runs on distributions from 2022 on (glibc 2.34).
FROM quay.io/almalinuxorg/almalinux:9
RUN dnf -qy install dnf-plugins-core epel-release && dnf config-manager --set-enabled crb \
 && dnf -qy install --setopt=install_weak_deps=False gcc-toolset-14-gcc-c++ gcc-toolset-14-libatomic-devel cmake ninja-build git python3-pip perl-core file findutils xz zstd squashfs-tools patchelf \
      mesa-libGL-devel mesa-libEGL-devel vulkan-headers libxkbcommon-devel libxkbcommon-x11-devel fontconfig-devel freetype-devel \
      libX11-devel libxcb-devel xcb-util-cursor xcb-util-wm xcb-util-image xcb-util-keysyms xcb-util-renderutil libwayland-client libwayland-cursor libwayland-egl \
      openssl-devel gpgme-devel libgcrypt-devel gnutls-devel nettle-devel libidn2-devel liburing-devel systemd-devel libdrm-devel dbus-devel glib2-devel krb5-devel zlib-devel \
 && dnf clean all
RUN python3 -m pip install -q aqtinstall==3.3.0 && python3 -m aqt install-qt linux desktop 6.10.1 linux_gcc_64 -O /opt/qt -m qtimageformats && rm -f aqtinstall.log
RUN dnf -qy install --setopt=install_weak_deps=False librsvg2-tools && dnf clean all
ENV CMAKE_PREFIX_PATH=/opt/qt/6.10.1/gcc_64
