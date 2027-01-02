# The compiler for Windows, and the static Qt of windows.Containerfile.
include(/usr/share/mingw/toolchain-ucrt64.cmake)
list(PREPEND CMAKE_FIND_ROOT_PATH /opt/qt)
set(CMAKE_PREFIX_PATH /opt/qt)
set(QT_HOST_PATH /usr CACHE PATH "")
set(QT_HOST_PATH_CMAKE_DIR /usr/lib64/cmake CACHE PATH "")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")
