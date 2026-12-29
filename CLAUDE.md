# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## What this repo is

An investigation and static-recompilation project for **Syphon Filter 2 (USA), SCUS-94451 (Disc 1) / SCUS-94492
(Disc 2)**, built on the [PSXRecomp](https://github.com/mstan/psxrecomp) framework (PolyForm Noncommercial 1.0.0).
Two goals, in order:

1. **Understand** how the shipped game works (boot EXE, overlays, `\FOG\*.FOG` level packs, main loop, disc swap)
   from the original bytes. Findings go to `scratchpad.md` with addresses and evidence.
2. **Reproduce and test**: recompile it with PSXRecomp and check the native build against the Beetle PSX
   reference (`psx-beetle`) running the same disc.

SF2 uses the same Eidetic engine as Syphon Filter 3 (sister project `thypirate/syphon-filter-3-recomp`). Find SF3's
engine sites in SF2 by byte pattern, not by address. The project layout is PSXRecomp's New Project Layout
(scaffolded 2026-12-07): game code and config at the root, `psxrecomp/` as a root-level submodule on the user's fork
`thypirate/psxrecomp`, branch `main`, and `recomp-ui/` (the launcher) on the fork
`thypirate/recomp-ui`, branch `master`.

Status: every planned feature is in `main` (the Syphon Filter 3 port's picture, Smooth Motion, widescreen up to 21:9
with side fills, camera, right-stick camera, mouse aim, performance display, two-player split screen, two-disc build
kits with the `SyphonFilter2.exe` setup launcher). v0.1.0, the first release, was published on
2026-12-14 from `b99b28e`; v0.1.1 (four Smooth Motion fixes) followed the same day from `2426ea9`; v0.1.2 (ten fixes:
Windows setup, freeze reports, camera collision, distant models, split screen, WRECK timing) was published on
2026-12-15 from `1213f4b`; v0.1.3 (the port's own app icon) followed the same day from `d690044`; v0.1.4 (near walls
drawn whole, the black wedge and radar fixes) is the 2026-12-19 release; v0.5.0 followed on 2026-12-23; v0.6.0 (the
in-game menu, Smooth Motion and split-screen fixes) comes next (`docs/RELEASING.md`, `CHANGELOG.md`). The `VERSION`
file holds the version. The game is playable from start to finish (owner, 2026-12-19). Next steps:
`plan.md` (local) and the newest "Handoff" in `scratchpad.md` (local).

## Windows build (primary)

Native build with the retcomm `cmake-clang-v1` pack (llvm-mingw clang 22, UCRT; ships cmake, ninja, zlib, SDL3 and
Python 3.12). Work in Git Bash and source the pack's `env.sh` first in every shell: Git Bash puts its own
`/mingw64/bin` ahead of the toolchain, and a foreign `libstdc++`/`libc++` DLL makes tools exit non-zero with no
output (`psxrecomp/docs/WINDOWS_TOOLCHAIN_TRAPS.md`). Use the pack's `python` (or `py -3`); a bare `python` outside
it is the Microsoft Store stub.

```bash
source ~/.local/share/retcomm/toolchains/cmake-clang-v1/latest/env.sh
./psxrecomp/tools/ci/build_emitters.sh --build-dir build-win-recompiler
export PSXRECOMP_GAME="$PWD/build-win-recompiler/psxrecomp-game.exe" PSXRECOMP_BIOS="$PWD/build-win-recompiler/psxrecomp-bios.exe"
python psxrecomp/psxrecomp_cli.py generate --config game.toml --project-root . \
  --disc "disc/Syphon Filter 2 (USA) (Disc 1).cue" --bios bios/SCPH1001.BIN
python psxrecomp/psxrecomp_cli.py rebuild --config game.toml --project-root . --build-dir build-win --no-pgo
build-win/SyphonFilter2_Recompiled.exe
```

- `--bios` on `generate` builds the retail BIOS backend, needed for the full LLE boot.
- Use `rebuild`, not a bare `cmake --build`: only `rebuild` stages `overlay_toolchain/`, without which every
  overlay gap stays interpreted.
- Export `PSXRECOMP_GAME`/`PSXRECOMP_BIOS` so the CLI never picks stale emitters from another build folder.
- CMake caches hold absolute paths: after moving the project, delete the build folders and rebuild.
- Symlinks need admin on Windows, so `disc/` and `bios/` hold copies of the user's dump and BIOS.

## Runtime facts

- Release builds open the debug TCP server only with `PSX_DEBUG_SERVER=1`. It takes one JSON command per
  connection. Runtime flags: `--headless`, `--no-launcher`, `--bios`, `--disc`, `--debug-port`; there is no
  `--help`, and an unknown flag launches the game.
- **Ports: SF2 uses 4500-4599** (SF3 sessions use 43xx/44xx on this PC). Give each agent or worktree its own port.
- **Muted, controller-blocked test runs.** Set `SDL_AUDIODRIVER=dummy`, and block a connected pad from feeding
  hidden runs: `SDL_JOYSTICK_ALLOW_BACKGROUND_EVENTS=0 SDL_XINPUT_ENABLED=0 SDL_JOYSTICK_RAWINPUT=0
  SDL_JOYSTICK_HIDAPI=0 SDL_JOYSTICK_WGI=0 SDL_DIRECTINPUT_ENABLED=0 SDL_JOYSTICK_DIRECTINPUT=0
  SDL_JOYSTICK_GAMEINPUT=0 SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x0001/0x0001` (the last one hides a Steam
  Controller, which gets past the others).
- `screenshot` captures native VRAM. Only kill processes you started.
- `game.toml [runtime] overlay_region_floor = 0x142000`: the overlay arena is a zero hole inside the boot EXE text
  (overlays at 0x80142150 / 0x8014B950 / 0x80158878). Without it overlay code is classed as EXE text and interpreted.

## Savestates of every level

Test every fix and feature on every level. `scripts/make_level_saves.py` makes one savestate per campaign level
(first gameplay frame after the briefing; both discs) plus Title and One/Two Player, and checks each in a fresh
process. Run it on a copy of a build that has the two-disc roster in its `game.toml`; redo it after code, hook or
flavor changes (savestates only load on the build that made them). Layout = the playtest kits' `saves/` and
`saves-garage/` folders (`analysis/levelsaves/library/` by default; slot map in the script's docstring).

```bash
python -I scripts/make_level_saves.py --exe <build copy>/SyphonFilter2_Recompiled.exe --title
```

## Testing against the original

`psx-beetle` (Beetle PSX standalone with the framework's hook patches) runs the same disc with the same JSON debug
protocol. Beetle picks its BIOS by filename: SCPH-1001 must be copied as `analysis/oracle/bios/scph5501.bin`, or it
silently boots OpenBIOS. Beetle ignores `quit`. Don't share input between the two processes in lockstep, and don't
fall back to another emulator.

psx-beetle on Windows (since 2026-12-28): this port has its own patched Beetle copy in
`analysis/oracle/beetle-psx-src` (gitignored): `libretro/beetle-psx-libretro` at 5759277b plus the framework's 7
`psxrecomp/docs/beetle_*.patch` hooks (order: `psxrecomp/docs/beetle-linux.md`). `psxrecomp/beetle-psx` is a junction to
it (`beetle-psx` is ignored by the framework's `.gitignore`). Don't build into another port's copy. In a new checkout or
worktree make the junction with
`New-Item -ItemType Junction -Path psxrecomp/beetle-psx -Target <repo>/analysis/oracle/beetle-psx-src`.

```bash
source ~/.local/share/retcomm/toolchains/cmake-clang-v1/latest/env.sh
# The library, after a change in the Beetle copy. The .dll it makes is an ar archive.
(cd analysis/oracle/beetle-psx-src && mingw32-make platform=mingw_x86_64 STATIC_LINKING=1 HAVE_LIGHTREC=0 &&
  cp mednafen_psx_libretro.dll libmednafen_psx.a)
cmake -S psxrecomp/runtime -B psxrecomp/runtime/build-win-beetle -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DPSX_DEBUG_TOOLS=ON -DPSX_EXECUTION_PROFILE=ENHANCED -DBUILD_TESTING=OFF -DPSX_RECOMP_UI=OFF
cmake --build psxrecomp/runtime/build-win-beetle --target psx-beetle
psxrecomp/runtime/build-win-beetle/psx-beetle.exe analysis/oracle/bios/scph5501.bin \
  --disc "disc/Syphon Filter 2 (USA) (Disc 1).cue" --port 4601
```

Run it without a window with `SDL_VIDEODRIVER=dummy` and `SDL_RENDER_DRIVER=software`, and muted with
`SDL_AUDIO_DRIVER=dummy` and `SDL_AUDIODRIVER=dummy`. Beetle reports its frame in `ping` (no `frame` command).

## Layout

- `disc/` (gitignored): copies of both discs and the boot EXE the probe extracted. `bios/SCPH1001.BIN` (gitignored).
- `analysis/` (gitignored): files ripped off the disc, run reports, screenshots, Ghidra projects. Never commit.
- `game.toml`, `catalog_identity.json`, `disc_probe.json`, `.recomp.json`, `seeds/`, `symbols.toml`,
  `codegen_setup.*`, `CMakeLists.txt`: title config, scaffold-generated; edit by hand as evidence comes in.
- `generated/` (gitignored): recompiled game C, produced locally from the player's own disc. Never committed,
  never hand-edited.
- `src/sf2_*.c`: the features' code; `mods/preloaded/packages/`: one option package per feature (launcher Mods page).
- `packaging/` (player texts; `kit/` = the build-from-disc scripts and `disc2.toml`) and `docs/RELEASING.md`: how a
  release (build kits only) is made and tested.
- The kit's build flavor (the cmake options of every player build, both discs) is in one file,
  `packaging/kit/cmake_options.txt`. `Build_From_Disc.cmd`, `build_from_disc.sh`, `scripts/build_kit_cache.sh`, the CI
  compile check in `release.yml` and the setup launcher's wizard (`codegen_setup.c`'s `rebuild_cmake_options_file`)
  all pass it to `psxrecomp_cli.py rebuild --cmake-options-file`, and so does `scripts/test_build.sh`; `rebuild` applies
  its `windows:` lines on Windows only. It keeps the mod developer channel off (`-DPSX_MOD_DEVELOPER_CHANNEL=OFF`): mod
  features labelled `channel = "developer"` never reach players. Link-time optimisation (`windows:
  -DPSX_RUNTIME_IPO=ON`, with `windows: -DPSX_THINLTO_CACHE=OFF`) is in the Windows flavor only: Linux builds with the
  player's own compiler, and no test builds the game code there. `scripts/check_kit_options.py` fails when a path's
  effective options drift; run it after touching any of them.
- `scripts/`: this project's tools. `psxrecomp/tools/` has the framework's tools; use those, don't reimplement.

## Smooth Motion identity gate

Run it before and after a change to the Smooth Motion code that must not alter anything (about 4-5 minutes). It compares
every picture, in-betweens included, and the guest state. Exit 0 = identical, 1 = different, 2 = incomplete, never a pass.
`--saves` is the `scripts/make_level_saves.py` library; both builds must load those states.

```sh
python -I port-common/tools/smooth_gate.py check --values scripts/smooth_gate.toml --saves <library> \
  --base <old build>.exe --new build-win/SyphonFilter2_Recompiled.exe --out analysis/smooth-gate/<label>
```

Run it a second time with `--env SF2_SUBDIV_WHOLE=0 --env SF2_SUBDIV_WHOLE_CLAMPED=0` to reach the polygon-splitting code.
It does not cover compiled overlay code, the governor, Vulkan or scene functions its scenes never run.

## Rules

- **Never commit** disc images, the BIOS, files extracted from the disc, runtime dumps, `generated/`,
  `evidence/`, `analysis/`, build trees, zips, `scratchpad.md`, `plan.md`, `why.md` or `SKILL-FEEDBACK.md`.
  Committed paths are repo-relative, never absolute.
- **Framework rules apply** (`psxrecomp/CLAUDE.md`): faithful core over per-game hacks, no printf debugging or log
  files (use the debug server), unknown is acceptable, guessing is not. `psxrecomp/AGENTS.md` (Beads, `F:/` paths)
  is the upstream author's machine setup and does not apply here. Framework fixes go only to the fork
  `thypirate/psxrecomp` (branch `main`), never upstream, never as patch files here.
- **Evidence over inference.** A finding cites an address plus a debug-server observation or a disassembly
  reference; mark each line O (observed) or I (inferred). Anything else is an open question.
- **Branches and commits.** Every fix, feature or chore gets its own new branch from `main`. Commit only after
  the user has tested and OK'd the change; push only when asked (push the fork first when the submodule pointer
  moved). Subjects `feat: …`, `fix: …`, `chore: …`; the body says why and gives the evidence. Commit as
  `git -c user.name="Ricardo Barros" commit …`.
- **Remote.** GitHub `thypirate/syphon-filter-2-recomp` (public). Non-commercial use only: players bring their own
  discs and BIOS.

## Conventions

- `scratchpad.md` (local) is the running log: baseline facts, findings, decisions, open questions, and a
  "Handoff" at the end. Read it first; update it at the end of each session.
- **Agent skills.** Load `ps1-recomp` and `eidetic-engine` before PSXRecomp or engine work. They are copies
  from `thypirate/psx-recomp-skills` in `.claude/skills/` and `.agents/skills/` (gitignored). Re-copy them after
  each skills release. A new worktree doesn't get them from git, so copy them in too, and name them in every
  Codex brief.
- **Learn from SF3.** The skills hold the general lessons; the SF3 port (`thypirate/syphon-filter-3-recomp`,
  local clone path in `scratchpad.md`) holds the working code. Before porting or fixing a feature SF3 already has,
  read its `src/sf3_*.c` module, `CHANGELOG.md`, the matching `briefs/*-report.md`, `docs/EQ_GATE.md` and
  `docs/RELEASING.md`, and the local `why.md` and `scratchpad.md` there. Copy SF3 code as `sf2_*.c` and find
  each hook site in SF2 by byte pattern, never by SF3 address. Codex briefs give the clone path and the SF3 files
  to read.
- Tag lessons for the recomp skills at the start of the line: `[skill:ps1]` (any PS1 game) or `[skill:sf]`
  (Syphon Filter engine).
- Bump the `psxrecomp` submodule deliberately, and record why in `scratchpad.md`. The submodule pointers are the only
  record of the framework commits; `scripts/package_source_kit.sh` refuses a submodule checked out elsewhere.
- `port-common/` is a submodule on `thypirate/psx-port-common` (MIT, branch `main`): the post-effect presets
  (`shaders/*.pfx`, `*.glsl`) shared by the SF1-3 and Porsche ports. The game reads `shaders/` in its game root (this
  folder: the runtime walks up from build-*/ to the first folder with CMakeLists.txt), so every build copies the
  shared files into `shaders/` here (untracked, in .gitignore) and next to the exe
  (`port-common/cmake/stage_shaders.cmake`); `scripts/package_source_kit.sh` puts them in the kit's `shaders/`.
  Change a preset in psx-port-common and bump the pointer in every port. A file of the same name committed in
  `shaders/` (`git add -f`; none today) overrides the shared one for this game only.
  `smooth-motion/` holds the part of `src/sf2_scene.c` that is the same in every game (static functions, included by
  that file; its records, hooks, `SCENE_*` settings and the functions `scene_frame.h` and `scene_pair.h` declare stay
  there): change it there and run the Smooth Motion identity gate in every port. `sf-engine/sf_smooth_scene.h` holds
  ten more functions of that file that only SF1 has the same way (`polygon`, `sub_link`, `spin_fit` ...), included the
  same way: a change there needs the gate in SF1 and SF2.
- Python that reads disc data runs with `-I`; extractor output goes in `analysis/`, never next to scripts.
