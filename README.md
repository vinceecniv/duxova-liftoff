# Duxova Liftoff

Prepares a computer for its liftoff to [Duxova](https://github.com/vinceecniv/Duxova). It looks at the system you have
now, and makes a USB drive with Duxova that already knows your language, keyboard, Wi-Fi, wallpaper, photo, screens,
energy settings and printers. It also sees what you use it for, such as Steam or typing Japanese, and Duxova then installs that by itself. On a computer that has Dux Shell already, everything you
made of it comes along too: bar, dock, widgets, shortcuts and plugins, but not what belongs to that one computer. You choose what comes along. It also makes an ISO with your choices for a virtual machine.

Nothing of this leaves your computer: the choices go only to your drive. They are encrypted there, with a code that only you
get to see (scrypt and AES-256-GCM), just as the passwords that you may choose in advance. An ISO for a virtual machine is not encrypted, because it installs without questions.

State on 1 January 2027: works on Linux, not released. Windows comes next, macOS later.

## How it is made

| | |
|---|---|
| `qml/` | The screens, in Qt Quick, with our own parts |
| `src/` | `computer*` looks at this computer, `answers` writes the [answer file](https://github.com/vinceecniv/Duxova/blob/main/docs/answers.md), `download` fetches the ISO, `liftoff` ties it together |
| `engine/` | [Raspberry Pi Imager](https://github.com/raspberrypi/rpi-imager) without its interface: it writes and verifies the drive. `get.sh` fetches the exact version, `patch.py` adds our command line and turns its statistics off |
| `linux/` | The installation on Linux. `start-from-drive` lets the firmware start from the new drive once, without a key |
| `i18n/texts.json` | Every text, in 16 languages |
| `i18n/shell.json` | How much of Dux Shell itself is translated, for the remark under 80%. `i18n/shell.py` counts it again; do that for every new version of Dux Shell |

```sh
podman build -t liftoff-builder -f build.Containerfile .
podman run --rm --security-opt label=disable -v "$PWD:/src" liftoff-builder /src/engine/get.sh /src/out/engine   # once, 4 minutes
./build.sh test
tests/pictures.sh nl dark        # pictures of every screen, in out/pictures
linux/appimage.sh                # one file that runs on every Linux without an installation, in out/
tests/distros.sh                 # start that file on six distributions
linux/rpm.sh                     # a package for Fedora, for our own tests
```

`releasesUrl` in `src/liftoff.h` is empty until there is a public ISO; `LIFTOFF_RELEASES` overrules it. The format is that
of `tests/demo/releases.json`. Its key `liftoff` is the version of the app itself: at the start the AppImage looks there, offers
a newer one, downloads it next to itself, checks the SHA-256 and takes its own place when it closes.

## Licences

The app is MIT. The engine is Raspberry Pi Imager, © Raspberry Pi Ltd, Apache-2.0, with our changes in `engine/`. This
project is not connected to Raspberry Pi Ltd. Google Sans Flex and Fira Code are OFL 1.1, Material Symbols Apache-2.0. The AppImage
brings Qt along, LGPL-3.0. See `LICENSES/`; the app shows them behind its logo.
