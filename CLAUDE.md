# Duxova Liftoff

Start with README.md. The owner decided: calm and one button in the simple mode, everything in the advanced mode; the interface is fully our own.

- Talk Dutch with the owner. Code, comments, commits and docs are in English.
- Commit as vinceecniv with the GitHub noreply address. No private data in this repository: pictures use `tests/demo`.
- Every text a user sees is in `i18n/texts.json` in 16 languages; a test checks that none is missing.
- A new symbol in the screens needs `assets/fonts.sh` (in the container), or it shows as text.
- QML: no property names that start with "on" and a capital; no masks or effects, so it works without a graphics card.
- Never write to a drive without the one question before it. The engine refuses drives of the system once more.
- Windows: `windows/build.sh`, and `tests/windows/vm.sh` to try it. The VM and a build with more than 4 jobs do not fit in 15 GB of memory together.
- Secrets (Wi-Fi passwords) are asked from the system only when the button is pressed, and never logged.
