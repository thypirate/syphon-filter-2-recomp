"""Record the player's two Syphon Filter 2 discs in game.toml, after checking Disc 2's dump.

Usage (from the kit or repo root, after `generate` has checked Disc 1):
  python -I scripts/kit_discs.py --disc1 "<Disc 1>.cue" [--disc2 "<Disc 2>.cue"] [--ask] [--game-toml game.toml]
  python -I scripts/kit_discs.py --disc1 "<Disc 1>.cue" --find-disc2    (only say where Disc 2 is; changes nothing)

Syphon Filter 2 ships on two discs with the same boot EXE. `generate` recompiles Disc 1 only (game.toml
[prepare_disc] holds its digests); Disc 2 is never recompiled, but the runtime must know it to swap discs after the
last Disc 1 mission (and to load Disc 2 save states). Its disc-swap list is game.toml's [game] discs roster, which
the framework's psxrecomp/tools/new_project_layout/update_disc_set.py writes. The setup launcher (SyphonFilter2.exe,
see codegen_setup.c) runs this script before it generates, so both build paths check Disc 2 the same way.

Steps:
  1. find Disc 2: --disc2, else next to Disc 1 (the same file name with "Disc 1" changed to "Disc 2", else the one
     image in Disc 1's folder whose name says disc 2), else, with --ask, a path typed or dragged in (Enter skips);
  2. check its digests against packaging/kit/disc2.toml with the framework's verify-disc (a wrong dump stops here);
  3. update_disc_set.py --game-toml <game.toml> <Disc 1> <Disc 2>: [game] discs + disc_serials, comments kept.
With no Disc 2 found, game.toml names Disc 1 alone and a warning says how to add Disc 2; the game plays up to the
disc change. Exit status: 0 done (with or without Disc 2), 1 a Disc 2 dump that fails its check, 2 usage.
Reads the disc images; writes only game.toml. Nothing leaves the machine.
"""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = ROOT / "psxrecomp" / "psxrecomp_cli.py"
DISC_SET = ROOT / "psxrecomp" / "tools" / "new_project_layout" / "update_disc_set.py"
DISC2_CFG = ROOT / "packaging" / "kit" / "disc2.toml"
IMAGE_SUFFIXES = {".cue", ".chd"}
DISC2_NAME = re.compile(r"(disc|cd)[ _-]*2(?!\d)", re.IGNORECASE)


def find_disc2(disc1: Path) -> Path | None:
    """Disc 2 beside Disc 1: the matching name first, else the one image whose name says disc 2."""
    swapped = re.sub(r"((?:disc|cd)[ _-]*)1(?!\d)", r"\g<1>2", disc1.name, flags=re.IGNORECASE)
    if swapped != disc1.name and (disc1.parent / swapped).is_file():
        return disc1.parent / swapped
    found = [p for p in sorted(disc1.parent.iterdir())
             if p.is_file() and p.suffix.lower() in IMAGE_SUFFIXES and p != disc1 and DISC2_NAME.search(p.name)]
    if len(found) == 1:
        return found[0]
    if len(found) > 1:
        print("kit_discs: more than one Disc 2 candidate next to Disc 1 ("
              + ", ".join(p.name for p in found) + "); name the right one as Disc 2", file=sys.stderr)
    return None


def ask_disc2() -> Path | None:
    """A Disc 2 path typed or dragged into the console; None on Enter or end of input."""
    while True:
        try:
            raw = input("Disc 2 was not found next to Disc 1. Drag your Disc 2 .cue here and press Enter\n"
                        "(Enter alone builds with Disc 1 only): ")
        except EOFError:
            return None
        raw = raw.strip().strip('"').strip("'").strip()
        if not raw:
            return None
        p = Path(raw).expanduser()
        if p.is_file():
            return p.resolve()
        print(f"Not found: {p}", flush=True)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--disc1", required=True, type=Path, help="Disc 1 image (.cue or .chd), already checked by generate")
    ap.add_argument("--disc2", type=Path, default=None, help="Disc 2 image; default: look next to Disc 1")
    ap.add_argument("--ask", action="store_true", help="ask for Disc 2 when it is not found (Enter skips)")
    ap.add_argument("--game-toml", type=Path, default=ROOT / "game.toml", help="game.toml to update (default %(default)s)")
    ap.add_argument("--find-disc2", action="store_true",
                    help="only print the Disc 2 found next to Disc 1 (a DISC2=<path> line, nothing when none); "
                         "checks and writes nothing (the setup launcher asks before a Disc-1-only build)")
    a = ap.parse_args()

    disc1 = a.disc1.expanduser().resolve()
    if not disc1.is_file():
        print(f"kit_discs: Disc 1 not found: {disc1}", file=sys.stderr)
        return 2
    if a.find_disc2:
        found = find_disc2(disc1)
        if found is not None:
            print(f"DISC2={found}", flush=True)
        return 0
    if a.disc2 is not None:
        disc2 = a.disc2.expanduser().resolve()
        if not disc2.is_file():
            print(f"kit_discs: Disc 2 not found: {disc2}", file=sys.stderr)
            return 2
    else:
        disc2 = find_disc2(disc1)
        if disc2 is None and a.ask:
            disc2 = ask_disc2()

    discs = [disc1]
    if disc2 is None:
        print("WARNING: Disc 2 was not found next to Disc 1, so this build knows Disc 1 only. The game plays up to\n"
              "         the disc change. To add Disc 2, run the build again with Disc 2 as well (see\n"
              "         BUILD_FROM_DISC.txt), or keep both discs' files in one folder named \"... (Disc 1)\" and\n"
              "         \"... (Disc 2)\".", flush=True)
    else:
        print(f"== checking Disc 2: {disc2}", flush=True)
        rc = subprocess.run([sys.executable, str(CLI), "verify-disc", "--config", str(DISC2_CFG),
                             "--project-root", str(ROOT), "--disc", str(disc2)]).returncode
        if rc != 0:
            print(f"kit_discs: {disc2.name} is not the Syphon Filter 2 (USA) Disc 2 dump this build expects\n"
                  "           (SCUS-94492; see BUILD_FROM_DISC.txt). Nothing was changed.", file=sys.stderr)
            return 1
        discs.append(disc2)

    rc = subprocess.run([sys.executable, str(DISC_SET), "--game-toml", str(a.game_toml.resolve()),
                         *[str(d) for d in discs]]).returncode
    if rc != 0:
        print("kit_discs: could not record the discs in game.toml (messages above)", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
