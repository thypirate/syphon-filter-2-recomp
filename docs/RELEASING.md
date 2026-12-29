# Releasing

The steps are the same in every port and are in the shared guide, `port-common/docs/RELEASING.md`
([on GitHub](https://github.com/thypirate/psx-port-common/blob/main/docs/RELEASING.md)).
Read it first. This file has only what is different here.

The guide's sections: "Versions", "Test build after every push", "1. Prepare", "2. Playtest" (the zip, the kit, the
setup launcher), "3. Publish", "Releasing fixes without what came after them (release branch)".

## This port's values

The names the guide writes as `<PRODUCT>`, `<ENV_PREFIX>` and so on are in `packaging/port.env`.

| | |
|---|---|
| Disc | two: Syphon Filter 2 (USA), SCUS-94451 and SCUS-94492 |
| Setup launcher | `SyphonFilter2.exe`, built with `-DSF2_SETUP_HOST=ON` |
| Game | `SyphonFilter2_Recompiled.exe` |
| Developer build folder | `build-win` (`CLAUDE.md`, "Windows build") |
| Disc image the exe audit reads | `disc/Syphon Filter 2 (USA) (Disc 1).bin`, or `SF2_DISC_BIN` |
| Debug port of the test build | 4599 |
| Skip one test build | `SF2_NO_TEST_BUILD=1 git push` |

## Two discs

Syphon Filter 2 ships on two discs (SCUS-94451 and SCUS-94492) that carry the same boot EXE. The kits handle them
like this (`packaging/kit/`):

1. `psxrecomp_cli.py generate` checks Disc 1 against `game.toml` `[prepare_disc]` and recompiles the game from it.
   Disc 2 is never recompiled; its level code is compiled at run time by the overlay toolchain, as in a checkout.
2. `scripts/kit_discs.py` finds Disc 2 (given, or next to Disc 1 with "Disc 2" in its name, or asked for), checks it
   against `packaging/kit/disc2.toml` with the framework's `verify-disc`, and runs the framework's
   `update_disc_set.py`, which writes `[game] discs` and `disc_serials` into the kit's `game.toml` (comments kept).
   That roster is the runtime's disc-change list. A Disc 2 dump that fails its check stops the build; no Disc 2
   gives a Disc-1-only build with a warning (it plays up to the disc change).
3. `psxrecomp_cli.py rebuild` builds `build-release/` and stages that `game.toml` next to the exe.

The scripts check Disc 1 first, so a wrong Disc 1 stops before anything is written. The setup launcher
(`SyphonFilter2.exe`, below) runs step 2 before step 1, the framework wizard's order (it records the disc set before
`generate`); a wrong Disc 1 then stops in `generate` with both discs already recorded, which the next build rewrites.

The playtest zip gets both discs too: `scripts/release_zip.sh` writes them into the build's `game.toml` (every build
re-stages it without them) before the smoke test. `generate` and the exe audit read Disc 1.

`check_release_assets.sh` also wants the two-disc pieces in every kit (`KIT_REQUIRED_FILES` in `packaging/port.env`).

## Setup launcher with two discs

The framework wizard shows one row per disc only when `game.toml` already lists the set, which a fresh kit's does
not, and on its own it does not check Disc 2. The `disc_setup_*` fields in `codegen_setup.c` ask the framework host for
what Syphon Filter 2 needs:

- a Disc 1 and a Disc 2 row on a fresh kit (an earlier build's two-disc `game.toml` keeps its own rows). The rows'
  placeholder names end in " (with its .bin)" so the launcher does not mistake the player's file for the placeholder;
- the paths the player located, kept for Generate (Disc 1 and the BIOS go to the host as before);
- before Generate, `scripts/kit_discs.py` (the scripts' step 2): with the Disc 2 row empty it looks next to Disc 1
  (`--find-disc2`); without a Disc 2 it asks (Yes: build Disc 1 only, with the warning; No: back to the wizard); a
  Disc 2 that fails its check stops the build with the reason, and `game.toml` is unchanged. Its output goes to
  `setup_discs.log` in the kit folder;
- the same step for `SyphonFilter2.exe --prepare --disc=<Disc 1>` (the build without a window). It never
  asks: without a Disc 2 next to Disc 1 it warns and builds Disc 1 only. A wrong Disc 2
  exits with status 3.

The wizard's own text still says "all discs are required" (framework wording); Generate runs with Disc 2 missing
all the same, after the question above.

## Kit test

- Double-click `SyphonFilter2.exe`, pick Disc 1, let "Find other discs" (or Generate) find Disc 2, and press Generate &
  rebuild.
- In another fresh folder, run `Build_From_Disc.cmd` with Disc 1, the BIOS and Disc 2 named.
- Try a wrong Disc 2 (Disc 1's image under a Disc 2 name): the build must stop with `game.toml` unchanged.
- Each build must boot to the title on Disc 1 and on Disc 2, and change discs after WRECK.
