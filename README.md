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

## Supported platform

Gekko and Broadway target Windows only. Both use the same emulator core and Qt frontend.
Build both executables when testing changes to shared code. Keep the existing Windows x64
and ARM64 target definitions. Platform-specific files inside third-party libraries belong to
those libraries and do not imply host support.

## Requirements

64-bit Windows 10 or 11 and a GPU with Direct3D 11.1, Vulkan 1.1 or OpenGL 4.4.

## Running

Gekko and Broadway are normally started from [Arcadia](https://github.com/Rabiehw1/Arcadia),
which installs and updates them, lists your games and starts them. They also run on their own:

    gekko.exe    [-u USER_FOLDER] [-b] [-e game.iso]
    broadway.exe [-u USER_FOLDER] [-b] [-e game.wbfs]

- `-u` is where settings, saves, memory cards, the Wii system storage and caches go. Without
  it, Windows uses a `User` folder next to the executable. Both applications read
  `Config/Gekko.ini` and write `Logs/gekko.log` under the selected user folder.
  Arcadia supplies a separate folder for each console.
- `-e` starts a game; `-b` closes the app when the game stops.
- `--version` prints the app and its version.
- `--list-settings` prints the settings the game menu shows that live in `Config/Gekko.ini`,
  as Arcadia's settings catalogue (JSON). Each release carries the result as
  `gamecube-settings.json` and `wii-settings.json`.

Game files: `.iso`, `.gcm`, `.ciso`, `.gcz`, `.wia`, `.rvz`, `.dol` and `.elf` for both;
`.wbfs` and `.wad` for Broadway.

### Gekko controllers

With standard Port 1 and the original keyboard defaults, Gekko uses the first available
compatible SDL, Windows Gaming Input or XInput gamepad. Disconnecting the last gamepad
restores keyboard controls. This temporary mapping uses the bundled SDL Gamepad preset.
The mapping editor shows your saved bindings. Custom mappings and per-game profiles take
precedence, even when their selected device is unplugged. Other ports and Broadway keep
their existing behavior.

<!-- Modified 2026-12-19 to document automatic Gekko controller selection. -->

### Game menu

Press **Guide** or **Escape** during a game to pause it. The five actions are **Resume game**,
**Save state**, **Load state**, **Settings**, and **Return to library** (Quit Gekko or Quit
Broadway when launched standalone). Gekko uses the violet cube and Broadway the cyan crystal.
Each app loads its own still from Sys/Resources/GameMenu even when openings are disabled.

Use the D-pad, left stick, arrow keys or mouse. A or Enter selects. B, Guide or Escape goes
back one level. LB/RB or Page Up/Down switches settings tabs. Left/right changes a value.
The overlay restores the previous pause state when dismissed.

- **General** includes Screenshot, Change disc, Restart game, Manage saves, the save slot,
  memory cards, hotkeys, emulation preferences, interface, on-screen display and paths.
- **Video**, **Audio** and **Controllers** provide quick adjustments and access to the full
  native configuration panels. Close a panel to return to the paused menu.
- **GameCube** or **Wii** includes console hardware, Triforce and advanced settings.

Save state waits for the selected slot to be written. Load state shows the ten slots and their
timestamps. Manage saves deletes an individual state after confirmation. Restart and deletion
default to Cancel. Keep each application's data directory separate.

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

<!-- Modified 2026-12-19 to document the Windows compiler cache. -->
The Windows release workflow shares a 2 GB ccache between both apps. The first
build populates it. Later builds restore the latest snapshot for the same MSVC
toolset and Windows SDK. The Actions job summary shows cache hits and misses.
Packaging, linking and startup checks still run on each release. If ccache
setup fails, the build uses the normal MSVC precompiled header.

For local Ninja builds with ccache installed, add `-DENABLE_CCACHE=ON` to the
configure command above. Cached builds include the shared header directly so
compilation results can be reused across machines.

Arcadia manages production updates. Usage reporting is disabled. Discord integration
is off by default and requires a separate registered application ID at build time.

## Device and network setup

- For Wii online features, use Broadway with your own console's NAND backup. Use
  **Tools → Manage NAND** to import it into the active user folder. If SSL reports
  a missing file, verify that you selected the correct profile and imported the
  matching console data. Keep your credentials private.
- For Bluetooth passthrough, choose the adapter under controller settings and
  check that its required firmware file is readable at the path in the error.
  For a DSU controller, enter the server address and port in the alternate input
  sources dialog. Enable Free Look under Options → Free Look Settings and assign its controls.
- Give each broadband adapter a unique MAC address. For XLink Kai, enter the
  address of the computer running the client. NetPlay defaults to direct connection.
  Players must run matching builds and use the same game revision.

## Translations

Run `bash Languages/update-source-strings.sh` with GNU gettext after editing
messages. Keep each `@APP@` marker intact in translations. It expands to the
running application's name, including when an English string is used as fallback.

## Third-party code

The Dolphin project provides the optional NetPlay traversal server, public IP
lookup, lobby and Wii system update relay. These services are external to this
project. Configurable endpoints are under NetPlay and Wii settings.

`Externals/` holds the third-party libraries Dolphin uses, each under its own licence
(`LICENSES/`). The GameCube DSP ROM and fonts in `Data/Sys/GC` are free replacements written by
the Dolphin Team, not Nintendo's.

"GameCube" and "Wii" are trademarks of Nintendo. Gekko and Broadway are not affiliated with
Nintendo or with the Dolphin Team.
