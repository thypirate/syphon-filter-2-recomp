# Syphon Filter 2 Recompiled

Static recompilation of **Syphon Filter 2** (USA, SCUS-94451 / SCUS-94492) built on
[psxrecomp](https://github.com/mstan/psxrecomp), using the fork
[thypirate/psxrecomp](https://github.com/thypirate/psxrecomp) for this game's fixes.

> [!NOTE]
> Unofficial port (latest release:
> [v0.8.0](https://github.com/thypirate/syphon-filter-2-recomp/releases/tag/v0.8.0)). **The whole game is
> playable from start to finish**, on both discs, including the disc change. You need your own copy of the game (both
> discs), which is not included. A BIOS dump of your own console is recommended; without one the free OpenBIOS is used.


<p align="center">
  <img src="assets/sf2-bridge-gameplay.jpg" alt="Gabe Logan on the bridge road, running in the recompiled port" width="640"><br>
  <sub>Screenshot of the recompiled port (the bridge level, 4:3, 4x internal resolution). Syphon Filter 2 © Sony Interactive Entertainment LLC.</sub>
</p>

# Status

- **Playable from start to finish**: all 21 campaign levels on both discs, from the first mission to the ending.
- **Automatic disc change**: when the game asks for the other disc, the port inserts it and the game continues after
  a few seconds. It works after the last Disc 1 mission and for loaded saves that continue on the other disc, in both
  directions. It needs both discs. The "Automatic Disc Change" switch is on by default on the launcher's Mods page.
- **Two-player arenas**: all 20 arenas start and play in split screen.
- **Ending**: the last mission's ending movie, with the credits, plays in full.
- **Boots** through the fast high-level BIOS path or a real SCPH-1001 BIOS. It plays the legal screens, intro,
  briefings and cutscene movies.
- **Native code**: the boot executable is recompiled in full, and the overlays and each level's object code are
  compiled to native code too. A level's object code is compiled in the background on your first visit; after that,
  almost nothing is left to the interpreter.
- **Controller**: DualShock analog stick (on by default), for one or two players. Memory card saves and save states
  work.

# Features

You set everything in the game's launcher, and most of it in the in-game menu too. The defaults are the recommended
setup.

- **High resolution**, windowed or fullscreen.
- **Widescreen up to 21:9** in gameplay. Story movies fill the width; menus, logos and the title stay 4:3.
- **60 fps Smooth Motion**: gameplay looks like 60 fps, while the game runs at its original speed with no extra
  input lag.
- **Smooth graphics**: no more PS1 wobble or warped textures.
- **In-game menu** in the game's style (F10, Ctrl+L or Select+L3): picture, graphics, audio, game and system pages.
- **Right-stick camera**, optional.
- **Mouse aim and remappable controls**, both optional.
- **Notice of a new version** in the launcher. The launcher tells you when a new version is out. It asks GitHub at most
  once a day and downloads nothing. GitHub sees your internet address, as with every visit. You can turn it
  off under Settings, General.

More options, such as colour presets, are in the launcher's Settings and Mods pages.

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
- Windows 10 or later (64-bit) and about 3 GB of free disk space. Linux and macOS kits are available. The macOS kit
  works on an Apple M1 (first mission played); the Linux kit is untested for this game.

Get the newest build kit from the [Releases](../../releases) page (Windows:
`SyphonFilter2-vX.Y.Z-windows-x64-build-kit.zip`). A **build kit** is not the game: it is the source plus a launcher
that builds the game on your computer from your own discs. It holds no game code, disc data or Sony BIOS.

1. Extract the kit to a short folder, such as `C:\SF2`.
2. Put both discs' `.cue` and `.bin` files in one folder, named like a Redump set
   (`Syphon Filter 2 (USA) (Disc 1).cue`, `Syphon Filter 2 (USA) (Disc 2).cue`).
3. Double-click **`SyphonFilter2.exe`**. The first start downloads the build tools once (about 200 MB, with their own
   Python).
4. In the Disc 1 row, press **Browse** and choose your Disc 1 `.cue`. **Find other discs** fills in Disc 2 from the
   same folder. A BIOS is optional.
5. Press **Generate & rebuild**. It checks both discs, builds in a few minutes, then starts the game.
6. To play again, double-click `SyphonFilter2.exe`.

Without Disc 2, the setup asks whether to build with Disc 1 only. The game then plays up to the disc change. A Disc 2
that is not the expected dump stops the build and changes nothing. `Build_From_Disc.cmd` runs the same build in a
console window. It needs Python, or uses the one the setup installed. `BUILD_FROM_DISC.txt` has the details and the
Linux and macOS steps.

The disc change is automatic. To change discs by hand, open the game menu (F10, Ctrl+L or Select+L3), choose the disc,
then **Insert disc and resume**.

The launcher has no cover art. To show your own, put a PNG, JPG or TGA image in `build-release\artwork\SCUS-94451\`
(Disc 1) and `build-release\artwork\SCUS-94492\` (Disc 2). A file with `front` in its name is shown first.

# Report a bug

Found a bug? [Open a bug report](https://github.com/thypirate/syphon-filter-2-recomp/issues/new?template=bug_report.yml).
The form asks for your kit version, system, settings and where in the game it happened. A screenshot, short video or
save state helps most. For a crash or freeze, also attach `psx_last_run_report.json` from the kit folder or its
`build-release` folder. It holds folder paths, so replace your user name in it first.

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
├── symbols.toml                   names of identified game routines and addresses
├── seeds/, codegen_setup.*        recompiler inputs (function entry points)
├── catalog_identity.json, disc_probe.json, .recomp.json   disc identity from the scaffold's probe
├── mods/preloaded/                option packages, one per feature (Mods page in the launcher)
├── src/                           the features' code (sf2_*.c)
├── assets/                        the app icon and the README screenshot
├── packaging/                     player instructions; kit/ = the build-from-disc scripts
├── docs/                          RELEASING.md (how a release is made), TESTING.md (test variables)
├── scripts/                       our tools: packaging, FOG level-pack listing (fog_list.py), savestates of every
│                                  level for testing (make_level_saves.py)
├── psxrecomp/                     the framework (submodule: thypirate/psxrecomp fork)
├── recomp-ui/                     the launcher (submodule: thypirate/recomp-ui fork)
├── port-common/                   shared post-effect presets (submodule: thypirate/psx-port-common)
├── CLAUDE.md, AGENTS.md           working notes for the AI agents on this project
├── CHANGELOG.md                   what changed in each release
└── VERSION                        base version
```


# Legal

This port's original code is licensed under the [MIT License](LICENSE). The exceptions are the files that come
from the [PSXRecomp](https://github.com/mstan/psxrecomp) project template, listed in
[LICENSE-PolyForm.md](LICENSE-PolyForm.md): they stay under the PolyForm Noncommercial License 1.0.0, like
[PSXRecomp](psxrecomp/LICENSE) itself. `recomp-ui/` has its own [MIT license](recomp-ui/LICENSE).
`port-common/` (the post-effect presets, shared with the other ports) has its own [MIT license](port-common/LICENSE).

Builds and build kits include PSXRecomp, so they are for noncommercial use only. PSXRecomp's
[additional permissions](psxrecomp/PERMISSIONS.md) (free access, voluntary donations) apply to them. Releases must be
free to download and play.

Syphon Filter 2 and its artwork are © Sony Interactive Entertainment; no game data is included.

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
- **[Michroma](https://github.com/googlefonts/Michroma-font)** by the Michroma Project Authors (SIL Open Font License
  1.1): the font of the in-game menu, the save states screen and the launcher.
- **[OpenBIOS](https://github.com/grumpycoders/pcsx-redux)** from the PCSX-Redux project: the free PS1 BIOS
  bundled with releases.
- **[Beetle PSX](https://github.com/libretro/beetle-psx-libretro)** (Mednafen): the reference emulator the
  recompiled game is tested against.
- **[Ghidra](https://github.com/NationalSecurityAgency/ghidra)** and **[REA](https://github.com/morluto/rea)**:
  reverse engineering of the game's code.
- **[SDL3](https://github.com/libsdl-org/SDL)**, libchdr, zlib, libwebp, toml11, stb_image, xxHash, json11,
  TinyCC, the Python embeddable package (overlay toolchain) and the other libraries listed in
  [psxrecomp/THIRD_PARTY_ATTRIBUTION.md](psxrecomp/THIRD_PARTY_ATTRIBUTION.md).


# Disclaimer

This is a ai-assisted human-led project, meaning the code, framework fixes and reverse engineering analysis are largely ai-written but i always test the builds and features to make sure the game runs 100% with no issues.
