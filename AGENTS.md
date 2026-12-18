# Gekko and Broadway: notes for agents

This repository is its own emulator project. It started from a clean copy of Dolphin
(commit `f581ec5f32`, the first commit here) and is developed here from then on; Dolphin's
contribution policies apply to Dolphin, not to this repository.

- **Two apps, one codebase:** `gekko.exe` (GameCube) and `broadway.exe` (Wii) are the same
  build; the file name picks the app (`Source/Core/Common/Product.h`). Changes must keep both
  working.
- **Clean-room rules:** no vendor BIOS, firmware or system software in the repository; no
  disassembly of game code and no printing of bytes from a game's executable sections; no
  copy-protection bypass; no leaked or confidential material. Nintendo's secret keys stay out
  of the code as zero placeholders; players supply their own (`keys.bin` / `keys.txt`, see
  `README.md`). Behaviour is written from public documentation and from observing the
  emulator.
- **Universal fixes only:** fixes must be correct console behaviour for every title, never
  per-game workarounds.
- **Releases:** every push to `main` publishes a release (`.github/workflows/release.yml`);
  fetch and rebase before pushing, never force-push.
