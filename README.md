# Syphon Filter 2 Recompiled
Static recompilation of **Syphon Filter 2** (USA, SCUS-94451 / SCUS-94492) built on
[psxrecomp](https://github.com/mstan/psxrecomp), using the fork
[thypirate/psxrecomp](https://github.com/thypirate/psxrecomp) for this game's fixes.

> [!WARNING]
> **Work in progress.** This is an unofficial port; v0.1.0 is its first release. Every mission loads and plays,
> and the disc change works, but nobody has played the whole game through on it yet. You need your own copy of
> the game (both discs), which is not included. A BIOS dump of your own console is recommended; without one the
> free OpenBIOS is used.


<p align="center">
  <img src="assets/sf2-bridge-gameplay.jpg" alt="Gabe Logan on the bridge road, running in the recompiled port" width="640"><br>
  <sub>Screenshot of the recompiled port (the bridge level, 4:3, 4x internal resolution). Syphon Filter 2 © Sony Interactive Entertainment LLC.</sub>
</p>

# Status

- **Every mission loads and plays**: all 21 campaign levels, on both discs, start from the briefing and run in
  gameplay. A full play-through by a player is still to come.
- **Disc change**: after the last Disc 1 mission the game saves, asks for Disc 2, and goes on to the first Disc 2
  mission once you switch discs in the game menu (F10, Ctrl+L or Select+L3: choose Disc 2, then "Insert disc and
  resume").
- **Two-player arenas**: all 20 arenas start and play in split screen.
- **Ending**: the last mission's ending movie, with the credits, plays in full.
- **Boots** both ways the framework offers (its fast high-level BIOS path and a full boot through a real SCPH-1001
  BIOS), and plays the legal screens, the intro movie, the briefings and the cutscene movies.
- **Native code**: the boot executable is recompiled in full, and the overlays and each level's object code are
  compiled to native code too. The first time you enter a level its object code is compiled in the background;
  after that almost nothing is left to the interpreter.
- **Controller**: DualShock analog stick (on by default), for one or two players. Memory card saves and save states
  work.

# Features

You set everything in the game's launcher. The defaults are the recommended setup.

- **High resolution**, windowed or fullscreen.
- **Widescreen up to 21:9** in 3D gameplay: 16:9 (default), or fit the window up to 21:9 for ultrawide screens
  (Mods > Widescreen). Menus, briefings and movies stay 4:3 and the HUD stays centred, with black
  side bars or, optionally, a dimmed copy of the picture's edges (Mods > Widescreen > Side bars on 4:3 screens).
- **60 fps Smooth Motion**: gameplay looks like 60 fps, while the game runs at its original 20 fps with no extra
  input lag (Mods > Smooth Motion).
- **Smooth graphics**: no PS1 wobble or warped textures, with gentle texture filtering.
- **Colour presets**: Polish (default), Vivid, Cinematic, Crisp or Off.
- **Cleaner movies**: less blocky cutscenes, without adding detail that wasn't there.
- **Distant characters keep their full model** instead of switching to a simpler one (Mods > Distant
  Characters).
- **Smarter camera**: it stays in front of walls (Mods > Camera Wall Collision).
- **Right-stick camera**, optional: look around Gabe with the right stick (Mods > Right Stick Camera).
- **Mouse aim**, optional: aim with the mouse, with adjustable sensitivity, inverted Y and an optional walking turn
  (Mods > Mouse Aim). Click to capture the mouse and press Escape to release it. Mouse buttons can be assigned in
  Player 1 > Configure.
- **Fewer visual glitches**: no holes in faces, and walls next to the camera stop vanishing.
- **Faster mission loads**.
- **Remap keys and buttons** (Player 1 > Configure).
- **Performance display**: press F in game for frame rate, frame times, sound buffer and renderer details
  (rebind it on the launcher's Hotkeys page).

|           |             |
| --------- | ----------- |
| Players   | 1-2         |
| Region    | USA         |
| Discs     | 2           |
| Publisher | 989 Studios |
| Year      | 2000        |

# How to play

You need:

- **Your own copy of Syphon Filter 2** (USA, both discs: SCUS-94451 and SCUS-94492), dumped as BIN + CUE. The build
  checks each dump's checksum and refuses other versions.
- **Recommended: an SCPH-1001 BIOS** dumped from your own console. Without one, the bundled
  [OpenBIOS](https://github.com/grumpycoders/pcsx-redux) (a free PS1 BIOS) is used.
- Windows 10 or later (64-bit) and about 3 GB of free disk space. Linux and macOS kits exist but are untested for
  this game.

Get the newest build kit from the [Releases](../../releases) page (on Windows,
`SyphonFilter2-vX.Y.Z-windows-x64-build-kit.zip`). A release is a **build kit**, not the game: the source plus a
launcher that builds the game on your computer from your own discs. A kit holds no game code, disc data or Sony BIOS.

1. Extract the kit to a short folder, such as `C:\SF2`.
2. Put both discs' `.cue` and `.bin` files in one folder, named as in a Redump set
   (`Syphon Filter 2 (USA) (Disc 1).cue`, `Syphon Filter 2 (USA) (Disc 2).cue`).
3. Double-click **`SyphonFilter2.exe`**. The first time, it downloads the build tools once (about 200 MB, with
   their own Python).
4. Press **Browse** in the Disc 1 row and pick your Disc 1 `.cue`. **Find other discs** fills in Disc 2 from the
   same folder. A BIOS is optional.
5. Press **Generate & rebuild**. It checks both discs and builds the game in a few minutes, then starts it.
6. To play again, double-click `SyphonFilter2.exe`.

Without Disc 2 the setup asks whether to build with Disc 1 only; the game then plays up to the disc change. A Disc 2
that is not the expected dump stops the build and changes nothing. `Build_From_Disc.cmd` in the kit does the same
build from a console window (it needs Python, or uses the one the setup installed). `BUILD_FROM_DISC.txt` in the
kit has the details, and the Linux and macOS steps.

To change discs in the game, open the game menu (F10, Ctrl+L or Select+L3), choose Disc 2, then **Insert disc and
resume**.

The launcher comes with no cover art. To show your own, put a PNG, JPG or TGA image in
`build-release\artwork\SCUS-94451\` (Disc 1) and `build-release\artwork\SCUS-94492\` (Disc 2). A file with `front`
in its name is shown first.

# Build from source

For development. On Windows, in Git Bash, with the retcomm `cmake-clang-v1` toolchain pack:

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

Cover art for a source build goes in `build-win\artwork\SCUS-94451\` and `build-win\artwork\SCUS-94492\`.
Releasing: [docs/RELEASING.md](docs/RELEASING.md); what changed: [CHANGELOG.md](CHANGELOG.md).

# Folder structure

```text
syphon-filter-2-recomp/
├── game.toml, game_options.toml   title config: disc identity, overlay region, video defaults, options
├── symbols.toml, psx_symbols.h    names of identified game routines and addresses
├── seeds/, codegen_setup.*        recompiler inputs (function entry points)
├── catalog_identity.json, disc_probe.json, .recomp.json   disc identity from the scaffold's probe
├── mods/preloaded/                option packages, one per feature (Mods page in the launcher)
├── src/                           the features' code (sf2_*.c)
├── shaders/                       the colour presets
├── assets/                        the app icon and the README screenshot
├── packaging/                     release recipe and player instructions; kit/ = the build-from-disc scripts
├── docs/                          RELEASING.md (how a release is made)
├── scripts/                       our tools: packaging, FOG level-pack listing (fog_list.py), savestates of every
│                                  level for testing (make_level_saves.py)
├── tools/                         symbol sync, app icon build (tools/icon, see assets/ICON_SOURCE.md)
├── psxrecomp/                     the framework (submodule: thypirate/psxrecomp fork)
├── recomp-ui/                     the launcher (submodule: thypirate/recomp-ui fork)
├── CLAUDE.md, AGENTS.md           working notes for the AI agents on this project
├── CHANGELOG.md                   what changed in each release
└── VERSION                        base version
```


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
