FROM registry.fedoraproject.org/fedora:45
RUN dnf -qy install --setopt=install_weak_deps=False cmake ninja-build gcc-c++ git python3 python3-fonttools perl-core \
      qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtdeclarative-devel qt6-qtsvg-devel qt6-qttools-devel qt6-qtwayland qt6-qtimageformats \
      openssl-devel python3-cryptography python3-pyyaml gpgme-devel libgcrypt-devel gnutls-devel nettle-devel libidn2-devel liburing-devel systemd-devel libdrm-devel \
      xorriso dosfstools mesa-dri-drivers ShellCheck jq openssl google-noto-sans-cjk-vf-fonts google-noto-color-emoji-fonts && dnf clean all
