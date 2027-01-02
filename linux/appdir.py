#!/usr/bin/env python3
"""Complete an AppDir: Qt, the other libraries and the start script. Usage: appdir.py <AppDir> <Qt> <version>

The libraries find each other through their own path ($ORIGIN) and not through LD_LIBRARY_PATH: that would also reach the
programs of the system that Liftoff starts.
"""
import os, re, shutil, subprocess, sys
from pathlib import Path

app, qt = Path(sys.argv[1]), Path(sys.argv[2]); usr, lib = app / "usr", app / "usr/lib"; here = Path(__file__).parent
# Of the system: the C library, what belongs to the graphics driver, and what every desktop has in one version.
SYSTEM = re.compile(r"^(ld-linux.*|lib(c|m|dl|rt|pthread|resolv|util|mvec|anl|GL|EGL|GLX|OpenGL|GLdispatch|GLESv2|drm|gbm|X11|X11-xcb|xcb|Xau|Xdmcp"
                    r"|wayland-client|fontconfig|freetype|expat|z|udev|systemd|dbus-1|stdc\+\+|gcc_s|uuid|glib-2\.0|gthread-2\.0)\.so.*)$")
PLUGINS = ["platforms/libqwayland*", "platforms/libqxcb.so", "platforms/libqoffscreen.so", "xcbglintegrations", "wayland-*", "imageformats", "iconengines", "tls",
           "networkinformation", "platformthemes/libqxdgdesktopportal.so", "platforminputcontexts"]
run = lambda *a: subprocess.run(a, check=True, capture_output=True, text=True).stdout

for pattern in PLUGINS:
    for found in (qt / "plugins").glob(pattern):
        for file in [found] if found.is_file() else found.glob("*.so"):
            to = usr / "plugins" / file.relative_to(qt / "plugins"); to.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(file, to)
# The screens tell which parts of Qt Quick they use.
import json
for module in json.loads(run(str(qt / "libexec/qmlimportscanner"), "-rootPath", str(here.parent / "qml"), "-importPath", str(qt / "qml"))):
    if module.get("type") == "module" and module.get("path"):
        source = Path(module["path"]); to = usr / "qml" / source.relative_to(qt / "qml"); to.mkdir(parents=True, exist_ok=True)
        for file in source.iterdir():
            if file.is_file() and not file.name.endswith((".debug", ".qmltypes")): shutil.copy2(file, to)

lib.mkdir(exist_ok=True)
binary = lambda p: p.is_file() and not p.is_symlink() and p.open("rb").read(4) == b"\x7fELF"
todo, done = [p for p in app.rglob("*") if binary(p)], set()
while todo:
    file = todo.pop()
    env = os.environ | {"LD_LIBRARY_PATH": str(qt / "lib")}
    for line in subprocess.run(["ldd", file], capture_output=True, text=True, env=env).stdout.splitlines():
        name, _, path = (part.strip() for part in line.partition("=>"))
        if not path or SYSTEM.match(name) or name in done: continue
        if "not found" in path:
            if "/plugins/" in str(file): continue  # a plugin for something that is not here; it stays unused
            sys.exit(f"{file}: no {name}")
        done.add(name); shutil.copy2(Path(path.split(" (")[0]).resolve(), lib / name); todo.append(lib / name)
# Opened by name while running, so ldd does not see them.
for name in ("libssl.so.3", "libcrypto.so.3"):
    if not (lib / name).exists(): shutil.copy2(Path("/usr/lib64", name).resolve(), lib / name)
for file in [p for p in app.rglob("*") if binary(p)]:
    subprocess.run(["strip", "--strip-unneeded", file], check=True)
    subprocess.run(["patchelf", "--set-rpath", "$ORIGIN/" + os.path.relpath(lib, file.parent) if file.parent != lib else "$ORIGIN", file], check=True)

(usr / "bin/qt.conf").write_text("[Paths]\nPrefix=..\nPlugins=plugins\nQmlImports=qml\n")
shutil.copy2(usr / "bin/qt.conf", usr / "libexec/duxova-liftoff/qt.conf"); (usr / "libexec/duxova-liftoff/qt.conf").write_text("[Paths]\nPrefix=../..\nPlugins=plugins\n")
name = "com.duxova.Liftoff"
shutil.copy2(usr / f"share/applications/{name}.desktop", app); shutil.copy2(usr / f"share/icons/hicolor/scalable/apps/{name}.svg", app)
with (app / f"{name}.desktop").open("a") as launcher: launcher.write(f"X-AppImage-Name=Duxova Liftoff\nX-AppImage-Version={sys.argv[3]}\nX-AppImage-Arch=x86_64\n")
# A PNG: file managers show this one, and do not all read an SVG here.
subprocess.run(["rsvg-convert", "-w", "256", "-h", "256", app / f"{name}.svg", "-o", app / ".DirIcon"], check=True)
shutil.copytree(here.parent / "LICENSES", usr / "share/licenses/duxova-liftoff"); shutil.copy2(here.parent / "LICENSE", usr / "share/licenses/duxova-liftoff")
start = app / "AppRun"; start.write_text('''#!/bin/sh
# As administrator this file starts itself again, for one of its helpers.
here=$(dirname "$(readlink -f "$0")")
case "${1:-}" in
  --privileged-helper) shift; exec "$here/usr/libexec/duxova-liftoff/rpi-imager-writer" "$@" ;;
  --start-from-drive) shift; exec "$here/usr/libexec/duxova-liftoff/start-from-drive" "$@" ;;
  *) export XKB_LOG_LEVEL=critical  # our libxkbcommon is older than the key names of a new system, and skips those
     export QT_QPA_PLATFORMTHEME=xdgdesktopportal  # light or dark of every desktop, and its own file dialog
     exec "$here/usr/bin/duxova-liftoff" "$@" ;;
esac
'''); start.chmod(0o755)
