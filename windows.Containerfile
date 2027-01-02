# Builds the app for Windows, on Linux: the compiler of Fedora for Windows, and Qt as static libraries so that the app is one file.
# The tools of Qt (moc, rcc, qsb) come from Fedora and have to be of the same version as the libraries.
FROM registry.fedoraproject.org/fedora:45
RUN dnf -qy install --setopt=install_weak_deps=False cmake ninja-build gcc-c++ git python3 perl-core xz curl jq librsvg2-tools ImageMagick \
      ucrt64-gcc-c++ ucrt64-winpthreads-static ucrt64-openssl-static ucrt64-zlib-static ucrt64-directx-headers \
      qt6-qtbase-devel qt6-qtbase-private-devel qt6-qtdeclarative-devel qt6-qtsvg-devel qt6-qtshadertools-devel qt6-qttools-devel qt6-linguist && dnf clean all
WORKDIR /opt/build
COPY windows/qt.sh /opt/build/
RUN ./qt.sh fetch
RUN ./qt.sh base
RUN ./qt.sh rest && rm -rf /opt/build
WORKDIR /src
