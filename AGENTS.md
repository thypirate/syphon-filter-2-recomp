# AGENTS.md

Guidance for coding agents (Codex, GitHub Copilot, OpenCode and others) working in this repository. `CLAUDE.md` has the
full detail: build commands, runtime facts, layout and rules. Where the two differ, `CLAUDE.md` wins. The owner's
instructions and the current task come before both.

Roles: Claude, Codex, GitHub Copilot and OpenCode can all implement. Only Claude and Codex plan and review. Only Codex
does refinement.

## What this repo is

A static-recompilation port of **Syphon Filter 2 (USA)** (two discs: SCUS-94451, SCUS-94492) on
[PSXRecomp](https://github.com/mstan/psxrecomp) (PolyForm Noncommercial 1.0.0). The framework is the `psxrecomp/`
submodule on the owner's fork `thypirate/psxrecomp`, branch `main`. The sister project
`thypirate/syphon-filter-3-recomp` (same Eidetic engine) is the reference for engine knowledge.

`psxrecomp/AGENTS.md` belongs to the upstream framework author; its Beads database, `F:/` paths and build rules do
not apply here. The engineering rules in `psxrecomp/CLAUDE.md` do apply.

## Hard rules

- Never commit disc-derived or proprietary data: disc images, the BIOS, extracted files, runtime dumps,
  `generated/`, `evidence/`, `analysis/`, build trees, zips. Never commit `scratchpad.md`, `plan.md`, `why.md` or
  `SKILL-FEEDBACK.md`. All are gitignored; keep it that way.
- Never hand-edit `generated/`. Fix the recompiler or the config instead.
- Framework fixes go only to the fork `thypirate/psxrecomp` (`main`), never upstream.
- One new branch per task, from `main`. Commit only after the owner has tested and OK'd the change. Push only when
  the owner asks. Subjects `feat: …`, `fix: …`, `chore: …`.
- Don't post issues or PRs anywhere without explicit approval.
- Evidence over inference: a finding cites an address plus a debug-server observation or disassembly reference.
  Static analysis never counts as observed execution.

## Privacy

These rules apply to every agent. Where they differ from `CLAUDE.md` or a brief, the stricter rule wins.

- **Secrets.** Do not read, print, copy or send `.env` files, key files, tokens, credentials or an agent's own login
  file. If you find a secret in the project, stop and report the file and line, never the value. If one leaks, the owner
  rotates it first: removing a commit does not unsend it.
- **Personal data.** No personal email, home folder path or absolute local path in commits, issues, PRs, kits or web
  requests. Commits use the GitHub noreply address.
- **Owner's files.** Recordings, screenshots, saves and local notes are private. Do not publish one, or quote it in a
  public place, unless the owner names it.
- **Outside services.** Do not upload project files, disc data, BIOS files, savestates or decompiled code to a website,
  converter, paste site or AI tool. The agent the owner started is the only one that reads the project.
- **Scope.** Stay in your worktree and the paths your brief names. Do not change global settings or install packages
  without asking.
- **Before a push or a release**, check the diff and the kit for the points above, and report what you checked.

## Working alongside Claude

Claude Code also works in this repo, often at the same time. To avoid stepping on each other:

- Work in your own git worktree and branch (`git worktree add ../sf2-<task>-tree -b <type>/<task> main`), with
  your own build folder inside it.
- Use your own debug port. Codex: **4550-4569**. Copilot: **4570-4579**. OpenCode: **4580-4589**. Claude uses the
  rest of 4500-4599. SF3 sessions use 43xx/44xx.
- Load the `ps1-recomp` and `eidetic-engine` skills from `.agents/skills/` before you start. They are
  gitignored copies, so a new worktree needs them copied in (the brief says when they are there).
- Learn from the SF3 port before porting or fixing a feature it already has: the brief gives the local clone path
  and the files to read (its `src/sf3_*.c` module, briefs and reports, `CHANGELOG.md`, `why.md`). Copy SF3 code as
  `sf2_*.c` and find each hook site in SF2 by byte pattern, never by SF3 address.
- Each task comes with a brief from Claude, Codex or the owner: goal, files you own, savestates, done criteria. Don't edit
  files outside your brief; if you must, say so in your report.
- Deliverable: the diff, a short report (findings with evidence, before/after numbers, open questions) and, for
  runtime changes, a zip build for the owner to playtest. Claude or Codex reviews the diff; the owner OKs it.
- Write findings into a report file in your worktree's `analysis/<task>/`, not into the shared `scratchpad.md`.
- Only kill processes you started. Run the game muted and with the controller blocked (see `CLAUDE.md`).
