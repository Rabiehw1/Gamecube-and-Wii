# Gekko and Broadway: notes for agents

Gekko and Broadway are independently maintained. The initial source came from
[Dolphin](https://github.com/dolphin-emu/dolphin) at the local import commit
`f581ec5f32`. Preserve original copyright notices and license headers, and
date modifications. See [Contributing.md](Contributing.md) for local guidance.

- **Windows only**. Keep shared changes compatible with both Windows executables.
  Preserve Win32 input, audio, networking, Direct3D, Vulkan and OpenGL.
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

<!-- Modified 2026-12-18 for Gekko and Broadway. -->
