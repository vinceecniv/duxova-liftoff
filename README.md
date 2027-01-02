<p align="center">
  <picture><source media="(prefers-color-scheme: dark)" srcset="assets/logo-dark.svg"><img alt="" src="assets/logo-light.svg" width="112"></picture>
</p>
<h1 align="center">Duxova Liftoff</h1>
<p align="center">A smooth liftoff to <a href="https://github.com/duxova/duxova">Duxova</a>: a USB drive that already knows you.</p>

<a href="docs/choose-light.webp"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/choose-dark.webp"><img alt="Duxova Liftoff shows what comes along: language, keyboard, account, Wi-Fi, wallpaper, screens, printers and more, with one button to make the drive" src="docs/choose-light.webp"></picture></a>

[Duxova](https://github.com/duxova/duxova) is a complete operating system, in the place of Windows or another Linux. Liftoff runs on the
computer you have now. It looks at how that is set up and makes a USB drive with Duxova that brings it along, so the new system
feels like yours from the first start.

> **Status: development.** It works on Linux and on Windows 11, there tested in a virtual machine; macOS comes later. There is no download yet, because Duxova itself has no public release.

## What comes along

- Language, region and keyboard, your account and profile picture
- Wi-Fi, printers, the arrangement and scale of your screens, and energy settings
- Wallpaper, and light or dark
- What you use the computer for, such as Steam or typing Japanese: Duxova installs that by itself
- From a computer with Dux Shell also what you made of it: bar, dock, widgets, shortcuts and plugins

You choose what stays behind. **Your own files and apps do not come along**, and installing Duxova erases the whole disk it goes on. Put your files somewhere else first.

## How it works

| | |
|:-:|:-:|
| <a href="docs/advanced-light.webp"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/advanced-dark.webp"><img alt="The advanced mode, with the arrangement and scale of two screens" src="docs/advanced-light.webp"></picture></a> | <a href="docs/writing-light.webp"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/writing-dark.webp"><img alt="Writing the drive, at 42 percent" src="docs/writing-light.webp"></picture></a> |
| **Choose.** Everything is fine as it is. The advanced mode shows every detail | **Make the drive.** Liftoff downloads Duxova, writes it and checks it |

<a href="docs/done-light.webp"><picture><source media="(prefers-color-scheme: dark)" srcset="docs/done-dark.webp"><img alt="Ready for liftoff: restart, press F12, choose the drive, and a code to write down" src="docs/done-light.webp"></picture></a>

**Lift off.** Liftoff tells which key starts your computer from the drive. Duxova runs from the drive first, so you can look around; nothing on the computer changes until you choose to install.

It also makes a **plain drive** with nothing of you on it, and an **ISO with your choices** for a virtual machine. The app speaks 16 languages.

## Privacy

- Your settings and passwords go only to the drive or the ISO that you make, never to us.
- On a drive they are encrypted, with a code that only you get to see (scrypt and AES-256-GCM).
- An ISO for a virtual machine is not encrypted, because it installs without questions. Keep it to yourself.
- Nothing is counted now. The code to count without names how often Liftoff is used is here, but it has no address to send to (`countUrl` in `src/liftoff.h`). Once it has, the window always shows that it counts, what it sends and a switch to turn it off.

## How it is made

| | |
|---|---|
| `qml/` | The screens, in Qt Quick, with our own parts |
| `src/` | `computer*` looks at this computer, `answers` writes the [answer file](https://github.com/duxova/duxova/blob/main/docs/answers.md), `download` fetches the ISO, `liftoff` ties it together |
| `engine/` | [Raspberry Pi Imager](https://github.com/raspberrypi/rpi-imager) without its interface: it writes and verifies the drive. `get.sh` fetches the exact version, `patch.py` adds our command line and turns its statistics off |
| `windows/` | One `.exe` for Windows, built on Linux. The engine is a part of it; only what writes the drive runs as administrator (`src/on_windows.h`) |
| `linux/` | The installation on Linux. `start-from-drive` lets the firmware start from the new drive once, without a key |
| `i18n/texts.json` | Every text, in 16 languages |
| `i18n/shell.json` | How much of Dux Shell itself is translated, for the remark under 80%. `i18n/shell.py` counts it again; do that for every new version of Dux Shell |

```sh
podman build -t liftoff-builder -f build.Containerfile .
podman run --rm --security-opt label=disable -v "$PWD:/src" liftoff-builder /src/engine/get.sh /src/out/engine   # once, 4 minutes
./build.sh test
tests/pictures.sh nl dark        # pictures of every screen, in out/pictures
tests/readme.sh                  # the pictures above, in docs/
linux/appimage.sh                # one file that runs on every Linux without an installation, in out/
tests/distros.sh                 # start that file on six distributions
linux/rpm.sh                     # a package for Fedora, for our own tests
windows/build.sh                 # one file for Windows, in out/. The first time it also builds Qt, half an hour
tests/windows/vm.sh              # Windows 11 in a virtual machine with a TPM, Secure Boot and a USB stick
tests/windows/core.sh            # the tests in there
```

`releasesUrl` in `src/liftoff.h` is empty until there is a public ISO; `LIFTOFF_RELEASES` overrules it. The format is that
of `tests/demo/releases.json`. Its key `liftoff` is the version of the app itself: at the start the AppImage or the `.exe` looks there,
downloads a newer one next to itself, checks the SHA-256, takes its own place and opens again. Who is busy already keeps the old one until it
closes, and a connection with a limit only gets the offer. So the download on the website can stay the same file for a long time, which
SmartScreen of Windows likes.

## Licences

The app is MIT. The engine is Raspberry Pi Imager, © Raspberry Pi Ltd, Apache-2.0, with our changes in `engine/`. This
project is not connected to Raspberry Pi Ltd. Google Sans Flex and Fira Code are OFL 1.1, Material Symbols Apache-2.0. The AppImage
and the `.exe` bring Qt along, LGPL-3.0. See `LICENSES/`; the app shows them behind its logo.
