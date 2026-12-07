# Syphon Filter 2 Recompiled
Static recompilation of **Syphon Filter 2** (USA, SCUS-94451 / SCUS-94492) built on
[psxrecomp](https://github.com/mstan/psxrecomp), using the fork
[thypirate/psxrecomp](https://github.com/thypirate/psxrecomp) for this game's fixes.

> [!WARNING]
> **Early work in progress.** This is an unofficial port and there is no release yet. The game boots, plays its
> intro and reaches the first mission; nothing beyond that has been tested. You need your own copy of the game
> (both discs) and an SCPH-1001 BIOS dump; neither is included.


<p align="center">
  <img src="assets/syphon-filter2_front.png" alt="Syphon Filter 2 cover art" width="397"><br>
  <sub>COVER ART © SONY INTERACTIVE ENTERTAINMENT LLC.</sub>
</p>

# Status

- **Boots** both ways the framework offers (its fast high-level BIOS path and a full boot through a real SCPH-1001
  BIOS), plays the legal screens and the intro movie, and reaches the title screen.
- **New Game** reaches the first mission (Colorado): the level-intro movie, the briefing, the cutscene and
  gameplay with the HUD and the pause menu.
- **Not tested yet**: the rest of Disc 1, the disc change, Disc 2 and the two-player arenas.
- The game is the same engine as Syphon Filter 3. The research for this port (game states, level packs, overlays,
  renderer and camera) is done; the code-loading work and the features below come next.

# Planned features

The [Syphon Filter 3 port](https://github.com/thypirate/syphon-filter-3-recomp) already has these. They are planned
here, not done:

- **Native PC build** from your own disc and BIOS dump, with the recomp-ui launcher.
- **High resolution**, in a window or fullscreen.
- **Smooth rendering**: sub-pixel geometry (PGXP), perspective-correct textures, gentle texture filtering.
- **Widescreen 16:9** in 3D gameplay, with menus, briefings and movies kept 4:3.
- **Smooth Motion, 60 fps**: in-between frames for the game's 20 fps, at the original game speed.
- **Draw distance**, **camera wall collision**, **near wall drawing** and **fast loading**.
- **Controller**: DualShock analog mode with a deadzone, for one or two players.
- Memory card saves and save states.

|           |             |
| --------- | ----------- |
| Players   | 1-2         |
| Region    | USA         |
| Discs     | 2           |
| Publisher | 989 Studios |
| Year      | 2000        |

# How to build

There are no downloads yet. To build it yourself you need:

- **Your own copy of Syphon Filter 2** (USA, both discs), dumped as BIN + CUE.
- **An SCPH-1001 BIOS** dumped from your own console.
- Windows 10 or later (64-bit). Linux and macOS may work through the framework but are untested for this game.

On Windows, in Git Bash, with the retcomm `cmake-clang-v1` toolchain pack:

```bash
git submodule update --init --recursive
source ~/.local/share/retcomm/toolchains/cmake-clang-v1/latest/env.sh
./psxrecomp/tools/ci/build_emitters.sh --build-dir build-win-recompiler
export PSXRECOMP_GAME="$PWD/build-win-recompiler/psxrecomp-game.exe" PSXRECOMP_BIOS="$PWD/build-win-recompiler/psxrecomp-bios.exe"
python psxrecomp/psxrecomp_cli.py generate --config game.toml --project-root . \
  --disc "disc/Syphon Filter 2 (USA) (Disc 1).cue" --bios bios/SCPH1001.BIN
# Configures, builds, and stages overlay_toolchain/ beside the runtime so
# streamed overlays can be compiled to native code (a bare cmake build
# skips that stage and leaves every overlay gap interpreted).
python psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . --build-dir build-win --no-pgo
build-win/SyphonFilter2_Recompiled.exe
```

Put your dumps in `disc/` and `bios/` first (both are gitignored). `generated/`, the game code recompiled from
your disc, stays on your machine and is never committed.

# Folder structure

```text
syphon-filter-2-recomp/
├── game.toml, game_options.toml   title config: disc identity, overlay region, video defaults, options
├── symbols.toml, psx_symbols.h    names of identified game routines and addresses
├── seeds/, codegen_setup.*        recompiler inputs (function entry points)
├── catalog_identity.json, disc_probe.json, .recomp.json   disc identity from the scaffold's probe
├── mods/preloaded/                option packages (one per feature, as features arrive)
├── assets/                        the app icon and the cover art
├── launcher_assets/               the launcher's box art
├── packaging/                     release recipe and player instructions
├── scripts/                       our tools: packaging, FOG level-pack listing (fog_list.py)
├── tools/                         symbol sync
├── psxrecomp/                     the framework (submodule: thypirate/psxrecomp fork)
├── recomp-ui/                     the launcher (submodule: thypirate/recomp-ui fork)
├── CLAUDE.md, AGENTS.md           working notes for the AI agents on this project
└── VERSION                        base version
```

Created locally and never committed (gitignored): `disc/` and `bios/` (your dumps), `generated/` (game code
recompiled from your disc), `build*/` (build trees), `analysis/` (files extracted from the disc, test output) and
`evidence/` (reverse-engineering exports).

<!-- retcomm-readme-launcher -->

## Retro Launcher

You can run this title **standalone** (download the release zip, point it at
your disc, play), or manage installs, updates, and disc/BIOS wiring with
**[Retro Launcher](https://github.com/RetroPortingToolKit/Retro-Launcher)** —
the Retro Compilation Manager hub for self-compiling recomps.

[Downloads](https://github.com/RetroPortingToolKit/Retro-Launcher/releases) ·
[Full README & features](https://github.com/RetroPortingToolKit/Retro-Launcher#readme)

<p align="center">
  <img src="https://raw.githubusercontent.com/RetroPortingToolKit/Retro-Launcher/main/docs/screenshots/hub-and-game-launcher.png" alt="Retro hub with a background build, next to a title’s recomp-ui launcher" width="720">
</p>

<p align="center">
  <img src="https://raw.githubusercontent.com/RetroPortingToolKit/Retro-Launcher/main/docs/screenshots/queue-and-background-build.png" alt="Background cmake build with titles queued" width="720">
</p>

Retro checks for updates, installs the prebuilt release zips, and automates
BIOS/ROM/save plumbing so you are not stuck repeating each game’s first run by hand.

<!-- /retcomm-readme-launcher -->

# Legal

This port's own code (everything outside `psxrecomp/` and `recomp-ui/`) is licensed under the
[PolyForm Noncommercial License 1.0.0](LICENSE), the same license as the
[PSXRecomp](psxrecomp/LICENSE) framework it is built on; PSXRecomp's
[additional permissions](psxrecomp/PERMISSIONS.md) (free access, voluntary
donations) apply to it. Releases must be free to download and play. Syphon Filter 2
and its artwork are © Sony Interactive Entertainment; no game data is included.

You must own the original game. Disc images under `disc/` are gitignored and
must never be committed. Retail BIOS dumps are not redistributed and no C
derived from one may be committed; releases run on the bundled MIT OpenBIOS.


# Credits

- **Syphon Filter 2**: developed by Bend Studio (then Eidetic) and published by 989 Studios.
  © Sony Interactive Entertainment. No game data is included in this project
  (see the disclaimer below).
- **[PSXRecomp](https://github.com/mstan/psxrecomp)** by mstan: the static recompilation framework this port is
  built on. This game's framework fixes live in the [thypirate/psxrecomp](https://github.com/thypirate/psxrecomp)
  fork.
- **[recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui)**: the launcher, used through the
  [thypirate/recomp-ui](https://github.com/thypirate/recomp-ui) fork.
- **[OpenBIOS](https://github.com/grumpycoders/pcsx-redux)** from the PCSX-Redux project: the free PS1 BIOS
  bundled with releases.
- **[Beetle PSX](https://github.com/libretro/beetle-psx-libretro)** (Mednafen): the reference emulator the
  recompiled game is tested against.
- **[Ghidra](https://github.com/NationalSecurityAgency/ghidra)** and **[REA](https://github.com/morluto/rea)**:
  reverse engineering of the game's code.
- **[SDL3](https://github.com/libsdl-org/SDL)**, libchdr, zlib, libwebp, toml11, stb_image, xxHash, json11,
  TinyCC and the other libraries listed in
  [psxrecomp/THIRD_PARTY_ATTRIBUTION.md](psxrecomp/THIRD_PARTY_ATTRIBUTION.md).


# Disclaimer

This is a ai-assisted human-led project, meaning the code, framework fixes and reverse engineering analysis are largely ai-written but i always test the builds and features to make sure the game runs 100% with no issues.
