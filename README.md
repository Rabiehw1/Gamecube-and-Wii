# Gekko and Broadway

GameCube and Wii emulators for Windows, part of the Arcadia family (with Scarab, Coppermine,
Holly, Reality and Titan).

One codebase, two apps:

- **Gekko** (`gekko.exe`) plays GameCube games. It is named after the GameCube's CPU.
- **Broadway** (`broadway.exe`) plays Wii games. It is named after the Wii's CPU.

A Wii is built on the GameCube's hardware, so the two apps share almost all their code.
A single build produces both: the same program runs as Gekko or Broadway depending on its
file name (`Source/Core/Common/Product.h`). Each app lists only its own console's games,
refuses the other console's games with a pointer to the right app, and keeps its own
settings, saves and caches.

Gekko and Broadway started from a clean copy of [Dolphin](https://dolphin-emu.org) at commit
`f581ec5f32` (18 December 2026), the first commit in this repository. From there on they are
developed here as their own emulators. Dolphin is by the Dolphin Team and is licensed
GPL-2.0-or-later; so are Gekko and Broadway (see `COPYING` and `LICENSES/`).

## Requirements

64-bit Windows 10 or 11 and a GPU with Direct3D 11.1, Vulkan 1.1 or OpenGL 4.4.

## Running

Gekko and Broadway are normally started from [Arcadia](https://github.com/Rabiehw1/Arcadia),
which installs and updates them, lists your games and starts them. They also run on their own:

    gekko.exe    [-u USER_FOLDER] [-b] [-e game.iso]
    broadway.exe [-u USER_FOLDER] [-b] [-e game.wbfs]

- `-u` is where settings, saves, memory cards, the Wii system storage and caches go. Without
  it, each app uses a `User` folder next to its own executable. Neither app reads or writes
  Dolphin's folders or registry keys, so they don't mix with a Dolphin install.
- `-e` starts a game; `-b` closes the app when the game stops.
- `--version` prints the app and its version.

Game files: `.iso`, `.gcm`, `.ciso`, `.gcz`, `.wia`, `.rvz`, `.dol` and `.elf` for both;
`.wbfs` and `.wad` for Broadway.

### Wii keys

Nintendo's secret keys are not part of this code. GameCube games need no keys at all.

Wii discs and WADs are encrypted with Nintendo's common key, which Broadway reads from your
own Wii. Put either file in the `Wii` folder inside the user folder:

- `keys.bin`: the key dump BootMii makes of your Wii (its NAND backup writes it). It holds the
  common key and your console's own identity.
- `keys.txt`: one `name = hex` per line (`#` starts a comment). Recognised names:
  `common_key`, `korean_common_key` (Korean games), `sd_key` (copying Wii saves to and from SD
  card files) and `wc24_mail_check_key` (WiiConnect24 mail).

Without the common key Broadway still starts and logs that the key is missing, but encrypted
Wii discs and WADs can't be read.

## Building

Gekko and Broadway build for 64-bit Windows with Visual Studio 2022 (MSVC 19.32 or newer),
CMake 3.25+ and Ninja. Qt and FFmpeg come prebuilt in `Externals/` (git submodules):

    git submodule update --init --recursive
    cmake --preset ninja-release-x64 -DENABLE_TESTS=OFF
    cmake --build build/release/x64

The apps land in `build/release/x64/Binaries` (`gekko.exe`, plus its copy `broadway.exe`).
See `.github/workflows/release.yml`: every push to `main` publishes a release tagged
`v0.1.N`, with a Gekko and a Broadway package and a `manifest.json` for Arcadia.

Dolphin's online services are off in this build: its update server, analytics server, Discord
presence and RetroAchievements client registration all belong to Dolphin.

## Third-party code

`Externals/` holds the third-party libraries Dolphin uses, each under its own licence
(`LICENSES/`). The GameCube DSP ROM and fonts in `Data/Sys/GC` are free replacements written by
the Dolphin Team, not Nintendo's.

"GameCube" and "Wii" are trademarks of Nintendo. Gekko and Broadway are not affiliated with
Nintendo or with the Dolphin Team.
