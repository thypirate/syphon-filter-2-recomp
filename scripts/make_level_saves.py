"""Make (or verify) first-gameplay savestates for every Syphon Filter 2 campaign level, plus Title and One/Two Player.

Usage (from the repo root, pack Python):
  python -I scripts/make_level_saves.py --exe <build copy>/SyphonFilter2_Recompiled.exe --title
         [--levels 0 8 20] [--verify-only] [--library analysis/levelsaves/library] [--port 4581]

Use a copy of a build that links the retail BIOS and has the two-disc roster in its game.toml ([game] discs and
disc_serials, Disc 1 then Disc 2; psxrecomp/tools/new_project_layout/update_disc_set.py writes it). The runs write
to the build's cache/. Savestates only load on a build with the same recompiled code and savestate ABI (the PGXP
flavor has its own), so make the set again after code or hook changes (about 40 min for all levels, unattended).

Route (cold boot on Disc 1, SCPH-1001, muted, pads blocked, one process at a time on --port), all in state 4 with
TITLE's sub-state word 0x80156BDC: 3 legal + intro movie (Cross skips it) -> 0 title "New Game" -> Cross -> 0xA
One/Two Player -> Cross -> 0xB, where the script writes the level into the pending-level word 0x801582D4. Disc 1
levels (0-7) then load. Disc 2 levels (8-20): pending = 8 opens the disc prompt (flags 0x8011F994 & 7 == 3), the
real level is written while the prompt waits, and the prompt is answered with disc_select n=2. TITLE clears the
pending word as it enters 0xB and a write even a frame or two later leaves the prompt unarmed, so the script pauses
the guest (PSX_X_DEBUG_PAUSE=1) and steps it frame by frame into 0xB. Then the briefing (state
0x8011EE90 = 8, level 0x8012B02C checked) -> Cross -> save on the first frame of state 0. Each save is then loaded in
a fresh process booted on its disc: gameplay of the right level and disc (0x8011F608) for 600 frames.

Library, laid out like the playtest kits (12 slots per disc per save folder, files carry the disc):
  saves/scph1001/state_800F8598_disc1_slotNN = 00 Title, 01 One/Two Player, 02-09 levels 0-7
  saves/scph1001/state_800F8598_disc2_slotNN = 00-11 levels 8-19
  saves-garage/scph1001/state_800F8598_disc2_slot00 = level 20 (GARAGE)
Use a folder with --memcard-dir <library>/saves (or saves-garage) and boot the right disc. UI slot = file + 1.
"""

import argparse
import hashlib
import json
import os
import shutil
import socket
import subprocess
import sys
import time
import traceback
from pathlib import Path

STATE, TITLE, PENDING, LEVEL = 0x8011EE90, 0x80156BDC, 0x801582D4, 0x8012B02C
DISC_BYTE, FLAGS = 0x8011F608, 0x8011F994
CROSS = 0xBFFF
LEVELS = ("COLO AIRBASE HWAY BRIDGE AIRBASEX TRAIN TRAIN2 WRECK DARKMUSE CHINBOSS DISCO MOSCOW MOSCOW2 MOSCOW3 "
          "GULAG GULAG2 LABS1 LABS2 SLUMS SLUMS2 GARAGE").split()
TITLE_SAVE, PLAYERS_SAVE = "title", "players"
ROOT = Path(__file__).resolve().parent.parent
STEM = "state_800F8598_disc{disc}_slot{slot:02}"


class Client:
    def __init__(self, port):
        self.port, self.next_id = port, 1

    def call(self, cmd, timeout=15, **args):
        req = {"cmd": cmd, "id": self.next_id, **args}
        self.next_id += 1
        with socket.create_connection(("127.0.0.1", self.port), timeout=timeout) as sock:
            sock.sendall((json.dumps(req) + "\n").encode())
            buf = b""
            while True:
                chunk = sock.recv(65536)
                buf += chunk
                whole = buf.strip()
                if whole.startswith(b"{"):
                    try:
                        return json.loads(whole)
                    except json.JSONDecodeError:
                        pass
                first = whole.split(b"\n", 1)[0].strip()
                if first.startswith(b"{") and first.endswith(b"}") and b"\n" in whole:
                    try:
                        return json.loads(first)
                    except json.JSONDecodeError:
                        pass
                if not chunk:
                    raise ConnectionError(f"no reply to {cmd}")

    def ok(self, cmd, **args):
        reply = self.call(cmd, **args)
        if not reply.get("ok", True) or reply.get("error"):
            raise RuntimeError(f"{cmd}: {reply}")
        return reply

    def word(self, addr, size=4, signed=False):
        r = self.call("read_ram", addr=f"0x{addr:08X}", len=size)
        data = r.get("hex") or r.get("data") or ""
        return int.from_bytes(bytes.fromhex(data[: size * 2]), "little", signed=signed)

    def frame(self):
        return self.call("frame", timeout=5).get("frame", 0)

    def sample(self):
        state = self.word(STATE)
        return {"frame": self.frame(), "state": state, "title": self.word(TITLE) if state == 4 else None,
                "level": self.word(LEVEL, 2), "disc": self.word(DISC_BYTE, 1, signed=True)}


def wait_for(pred, seconds, interval=0.02):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        v = pred()
        if v:
            return v
        if interval:
            time.sleep(interval)
    raise TimeoutError(f"timed out after {seconds}s")


class Game:
    """One muted, pad-blocked, headless runtime with its own save folder; quits (or kills) only its own PID."""

    def __init__(self, exe, out, port, bios, disc, seed_saves=None):
        self.exe, self.out, self.port = Path(exe), Path(out), port
        out.mkdir(parents=True, exist_ok=True)
        self.saves = out / "saves"
        (self.saves / "scph1001").mkdir(parents=True, exist_ok=True)
        for src in seed_saves or ():
            shutil.copyfile(src, self.saves / "scph1001" / Path(src).name)
        env = {**os.environ, "PSX_DEBUG_SERVER": "1", "PSX_X_DEBUG_PAUSE": "1",
               "SDL_AUDIODRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"}
        for key in ("JOYSTICK_ALLOW_BACKGROUND_EVENTS", "XINPUT_ENABLED", "JOYSTICK_RAWINPUT", "JOYSTICK_HIDAPI",
                    "JOYSTICK_WGI", "DIRECTINPUT_ENABLED", "JOYSTICK_DIRECTINPUT", "JOYSTICK_GAMEINPUT"):
            env["SDL_" + key] = "0"
        # Some pads (a Steam Controller) get past those switches: ignore every device but one that does not exist.
        env["SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT"] = "0x0001/0x0001"
        with socket.socket() as test:  # fail early if another process owns the port
            test.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
            test.bind(("127.0.0.1", port))
        self.args = [str(self.exe), "--headless", "--no-launcher", "--bios", str(bios), "--disc", str(disc),
                     "--debug-port", str(port), "--memcard-dir", str(self.saves)]
        self.log = (out / "runtime.log").open("w")
        self.proc = subprocess.Popen(self.args, cwd=self.exe.parent, env=env, stdout=self.log,
                                     stderr=subprocess.STDOUT, creationflags=subprocess.CREATE_NO_WINDOW)
        self.client = Client(port)

        def up():
            if self.proc.poll() is not None:
                raise RuntimeError(f"runtime exited {self.proc.returncode}")
            try:
                return self.client.frame() > 0
            except OSError:
                return False
        wait_for(up, 120, 0.25)

    def close(self):
        if self.proc.poll() is None:
            try:
                self.client.call("quit", timeout=8)
            except (OSError, ValueError):
                pass
            try:
                self.proc.wait(timeout=60)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait(timeout=20)
        self.log.close()
        return self.proc.returncode


def state_request(c, op, slot):
    gen = c.ok("savestate_status")["generation"]
    ack = c.ok("savestate", op=op, slot=slot)

    def done():
        s = c.ok("savestate_status")
        return s if s["generation"] != gen and not s["pending"] else None
    status = wait_for(done, 60, 0.002)
    if not status.get("last_ok") or status.get("last_slot") != slot or status.get("last_op") != op:
        raise RuntimeError(f"savestate {op} {slot}: {status}")
    return {"ack": ack, "status": status}


def wait_frames(c, n):
    target = c.frame() + n
    wait_for(lambda: c.frame() >= target, 300, 0.02)


def shot(c, out, stem):
    path = (out / f"{stem}.png").resolve()
    path.unlink(missing_ok=True)
    reply = c.call("screenshot_file", path=path.as_posix(), timeout=30)
    if not reply.get("ok", False):
        raise RuntimeError(f"screenshot_file: {reply}")
    # The file is written after the reply, on the next presented frame.
    wait_for(lambda: path.is_file() and path.stat().st_size > 33, 10, 0.05)
    time.sleep(0.05)
    return path


def roster(c):
    r = c.ok("disc_select")
    if r.get("count") != 2:
        raise RuntimeError(f"the build's game.toml needs the two-disc roster ([game] discs, disc_serials): {r}")
    return r


def title_sub(c):
    return c.word(TITLE) if c.word(STATE) == 4 else None


def press_until(c, done, seconds, every=1.0):
    """Tap Cross (8 frames: two 15 Hz title loop periods) until done() holds."""
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if done():
            return
        c.call("press", buttons=CROSS, frames=8)
        t = time.monotonic() + every
        while time.monotonic() < t:
            if done():
                return
            time.sleep(0.02)
    raise TimeoutError("menu step timed out")


def to_players(c, log, out=None):
    """Cold boot -> title "New Game" (sub-state 0) -> One/Two Player (0xA). Saves the title on the way if asked."""
    wait_for(lambda: c.word(STATE) == 4, 180, 0.1)
    roster(c)
    # TITLE's sub-state word is also 0 until the overlay starts the legal screen and intro movie (3), so a 0 only
    # means the title once 3 has been seen.
    wait_for(lambda: title_sub(c) == 3, 120, 0.01)
    press_until(c, lambda: title_sub(c) == 0, 120, every=1.5)  # skip the intro movie
    log["title_frame"] = c.frame()
    if out is not None:
        wait_frames(c, 180)  # past the memory card "Searching..." line; the title idles ~2,600 frames before attract
        log["title_save"] = state_request(c, "save", 0)
        log["title_shot"] = str(shot(c, out, "title"))
    press_until(c, lambda: title_sub(c) == 0xA, 30)
    log["players_frame"] = c.frame()


def pick_level(c, level, log):
    """One/Two Player (0xA) -> 0xB, with `level` written into the pending-level word on the frame 0xB is entered."""
    c.ok("pause")
    try:
        for i in range(600):
            if title_sub(c) == 0xB:
                break
            if i % 60 == 0:
                c.call("press", buttons=CROSS, frames=8)
            before = c.frame()
            c.ok("step", frames=1)
            wait_for(lambda: c.frame() > before, 10, 0.001)
        else:
            raise TimeoutError("TITLE did not leave One/Two Player")
        c.ok("write_ram", addr=f"0x{PENDING:08X}", val=hex(level))  # one byte; the word's upper bytes are 0 here
        log["pending_write_frame"] = c.frame()
    finally:
        c.ok("continue")


def to_briefing(c, level, log):
    """One/Two Player -> pending level -> (disc 2 prompt) -> briefing of `level`."""
    c.ok("wtrace_arm", lo=hex(STATE), hi=hex(STATE + 4))
    pick_level(c, min(level, 8), log)  # a disc 2 level first opens the prompt with level 8
    if level >= 8:
        wait_for(lambda: c.word(FLAGS, 1) & 7 == 3, 60, 0.02)
        if title_sub(c) != 0xB:
            raise RuntimeError("expected TITLE sub-state 0xB while the disc prompt waits")
        c.ok("write_ram", addr=f"0x{PENDING:08X}", val=hex(level))
        if c.word(PENDING, 1) != level:
            raise RuntimeError("pending level did not take")
        wait_frames(c, 30)
        log["disc_select"] = c.ok("disc_select", n=2)
        wait_for(lambda: c.word(DISC_BYTE, 1) == 1, 60, 0.02)
    wait_for(lambda: c.word(STATE) == 8, 600, 0.05)  # LABS1 reaches its briefing only near frame 21,000
    s = log["briefing"] = c.sample()
    want_disc = 0 if level < 8 else 1
    if (s["level"], s["disc"]) != (level, want_disc):
        raise RuntimeError(f"briefing shows level {s['level']} disc {s['disc']}, wanted {level} disc {want_disc}")


def where(key):
    """(library folder, disc, file slot) for a level number or the title/players saves."""
    if key == TITLE_SAVE:
        return "saves", 1, 0
    if key == PLAYERS_SAVE:
        return "saves", 1, 1
    if key == 20:
        return "saves-garage", 2, 0
    return ("saves", 1, key + 2) if key < 8 else ("saves", 2, key - 8)


def pair(folder, disc, slot):
    return [folder / "scph1001" / (STEM.format(disc=disc, slot=slot) + ext) for ext in (".pst", ".thumb")]


def capture(c, key, slot, log, out):
    if key in (TITLE_SAVE, PLAYERS_SAVE):
        to_players(c, log, out if key == TITLE_SAVE else None)
        if key == PLAYERS_SAVE:
            wait_frames(c, 30)
            log["save"] = state_request(c, "save", slot)
            log["players_shot"] = str(shot(c, out, "players"))
        return
    to_players(c, log)
    to_briefing(c, key, log)
    wait_frames(c, 60)
    log["briefing_shot"] = str(shot(c, out, "briefing"))
    pressed_at = c.frame()
    press_until(c, lambda: c.word(STATE) == 0, 120, every=1.5)
    request_frame = c.frame()
    log["save"] = state_request(c, "save", slot)
    c.call("clear_input")
    trace = c.call("wtrace_dump", addr_lo=hex(STATE), addr_hi=hex(STATE + 4)).get("entries", [])
    first0 = next((e["frame"] for e in trace if e["frame"] >= pressed_at and int(e["new"], 16) == 0), None)
    log.update(save_request_frame=request_frame, first_gameplay_frame=first0,
               frames_after_first_gameplay=None if first0 is None else request_frame - first0,
               state_trace=[(e["frame"], e["old"], e["new"]) for e in trace])
    s = log["after_save"] = c.sample()
    if (s["state"], s["level"]) != (0, key):
        raise RuntimeError(f"saved outside gameplay of level {key}: {s}")


def verify(exe, files, disc, slot, key, out, port, bios, discs, log):
    """Fresh process booted on the save's disc: load, check the scene, run 600 frames, screenshot."""
    g = Game(exe, out, port, bios, discs[disc - 1], seed_saves=files)
    try:
        c = g.client
        wait_for(lambda: c.word(STATE) == 4, 180, 0.1)
        log["boot_roster"] = roster(c)
        log["load"] = state_request(c, "load", slot)
        wait_frames(c, 10)
        start = log["start"] = c.sample()
        if key in (TITLE_SAVE, PLAYERS_SAVE):
            ok = (start["state"], start["title"]) == (4, 0 if key == TITLE_SAVE else 0xA)
        else:
            wait_frames(c, 600)
            end = log["end"] = c.sample()
            ok = all((s["state"], s["level"], s["disc"]) == (0, key, disc - 1) for s in (start, end))
            log["frames_run"] = end["frame"] - start["frame"]
        log["shot"] = str(shot(c, out, "verify"))
        log["alive"] = g.proc.poll() is None
        log["sha256"] = {f.name: hashlib.sha256(f.read_bytes()).hexdigest() for f in files}
        log["verified"] = bool(ok and log["alive"])
        return log["verified"]
    finally:
        log["verify_exit"] = g.close()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--exe", required=True)
    ap.add_argument("--levels", type=int, nargs="*", default=list(range(len(LEVELS))))
    ap.add_argument("--title", action="store_true", help="also make/verify Title and One/Two Player (Disc 1 00, 01)")
    ap.add_argument("--library", default=str(ROOT / "analysis" / "levelsaves" / "library"))
    ap.add_argument("--out", default=str(ROOT / "analysis" / "levelsaves" / "runs"))
    ap.add_argument("--port", type=int, default=4581)
    ap.add_argument("--bios", default=str(ROOT / "bios" / "SCPH1001.BIN"))
    ap.add_argument("--disc1", default=str(ROOT / "disc" / "Syphon Filter 2 (USA) (Disc 1).cue"))
    ap.add_argument("--disc2", default=str(ROOT / "disc" / "Syphon Filter 2 (USA) (Disc 2).cue"))
    ap.add_argument("--verify-only", action="store_true")
    a = ap.parse_args()
    if any(level not in range(len(LEVELS)) for level in a.levels):
        ap.error(f"campaign levels are 0-{len(LEVELS) - 1}")
    # The runtime starts in the exe's folder, so hand it absolute paths.
    exe, bios = str(Path(a.exe).resolve()), str(Path(a.bios).resolve())
    discs = [str(Path(a.disc1).resolve()), str(Path(a.disc2).resolve())]
    library = Path(a.library).resolve()
    failed = False
    todo = ([TITLE_SAVE, PLAYERS_SAVE] if a.title else []) + a.levels
    for key in todo:
        name = key if isinstance(key, str) else f"{key:02}-{LEVELS[key].lower()}"
        out = Path(a.out).resolve() / f"{name}-{time.strftime('%H%M%S')}"
        folder, disc, slot = where(key)
        log = {"key": key, "name": name, "folder": folder, "disc": disc, "file_slot": slot, "ui_slot": slot + 1}
        g = None
        try:
            if not a.verify_only:
                g = Game(exe, out / "capture", a.port, bios, discs[0])  # every route starts on Disc 1
                log["pid"] = g.proc.pid
                capture(g.client, key, slot, log, out / "capture")
                log["capture_exit"] = g.close()
                g = None
                made = pair(out / "capture" / "saves", disc, slot)
                if not all(f.is_file() and f.stat().st_size for f in made):
                    raise RuntimeError(f"save files missing: {made}")
                dest = pair(library / folder, disc, slot)
                dest[0].parent.mkdir(parents=True, exist_ok=True)
                for src, dst in zip(made, dest):
                    shutil.copyfile(src, dst)
                for png in ("briefing.png", "title.png", "players.png"):
                    if (out / "capture" / png).is_file():
                        (library / "shots").mkdir(parents=True, exist_ok=True)
                        shutil.copyfile(out / "capture" / png, library / "shots" / f"{name}-{png}")
                print(name, "captured", {k: log.get(k) for k in ("first_gameplay_frame",
                      "frames_after_first_gameplay")}, flush=True)
            vlog = log["verify"] = {}
            okv = verify(exe, pair(library / folder, disc, slot), disc, slot, key, out / "verify", a.port, bios,
                         discs, vlog)
            if (out / "verify" / "verify.png").is_file():
                (library / "shots").mkdir(parents=True, exist_ok=True)
                shutil.copyfile(out / "verify" / "verify.png", library / "shots" / f"{name}-after-load.png")
            print(name, "verified" if okv else "VERIFY FAILED", vlog.get("start"), vlog.get("end"), flush=True)
            failed |= not okv
        except Exception:
            log["error"] = traceback.format_exc()
            print(name, "FAILED", log["error"], flush=True)
            failed = True
        finally:
            if g:
                log["exit"] = g.close()
            out.mkdir(parents=True, exist_ok=True)
            (out / "log.json").write_text(json.dumps(log, indent=1, default=str))
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
