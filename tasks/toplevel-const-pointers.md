# Finish top-level `const` on pointers: the 4 file-scope tables and the missed locals

**Completed:** 2026-12-22 (William Emerison Six <billsix@gmail.com>), by the agent in an
overnight batch. Created 2026-11-05, when the maintainer asked whether gltron's C uses
`const` on both levels of a pointer (`const char *const name`).

## Background

Commit `63ceb1ee` ("pointer const-correctness sweep (pointee + top-level)") put the
second `const` on never-repointed locals, but missed some and, on purpose, skipped
parameters; it never touched the file-scope pointer tables, the one case where the
second `const` changes the object file (the table moves from `.data` to read-only
`.data.rel.ro`). The rule is the "`const` by default" bullet of the c-coding-standard.md
reference doc in github.com/billsix/runClaudeInContainer.

## Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22)

The counts of 2026-11-05 predated the Lua removal and the SDL3 PNG and filesystem
changes, so the finder was re-run first.

1. Locals declared, then assigned once: not changed, except where moving the declaration
   merges two adjacent lines.
2. Parameters: skipped.
3. The finder is promoted to `tools/check_toplevel_const.py`, advisory, wired in only
   when `tasks/lint-fatal-gate.md` runs.

## What was done

- **The finder**, `tools/check_toplevel_const.py`: a libclang walk (`python3-clang`)
  over a compile database. `clang-tidy misc-const-correctness` reports nothing on C, so
  it counts, per pointer binding, the writes to the pointer itself (`=`, compound
  assignment, `++`/`--`, `&p`), not writes through it, and lists four categories:
  `table` (a file-scope array of non-`const` pointers whose own translation unit never
  assigns an element), `local`, `assigned-once` and `parameter` (counted only). It
  always exits 0. The image has no `python3-clang`, so it ran in the agent's sandbox
  (reading an AST is not running the project's code) on a clang compile database of the
  worktree; `tasks/lint-fatal-gate.md` records what wiring it in needs.
- **Counts on 2026-12-22** (before; after): tables 4; 0. Locals initialized once and
  never written 38; 0. Declared, then assigned once 50; 47. Parameters 373; 373.
- **The 4 tables** became `T *const`: `src/audio/sound.c` `game_fx_names`,
  `src/game/credits.c` `credits` and `src/game/switchCallbacks.c` `callbackList` (both
  also made `static`, since nothing else names them), and `src/game/globals.c`
  `lc_lod_names` with its `extern` in `src/include/video/video.h`.
- **The 38 locals** got `const`, by a codemod that ran the finder and edited each
  declaration in place (idempotent: a second run found nothing; removed at archive, in
  the git history as `tasks/adhoc/toplevel-const-pointers/apply_locals.py`). Two of them
  are in `nebu/audio/SoundSystem.cpp`; the rest are in `src/` (the `Data *data` and
  `AI *ai` locals in `computer*.c`, `engine.c` and `event.c`, the four `ai_getDistances`
  distance pointers, `model.c`'s buffers, the screenshot and art paths,
  `trail_geometry.c`'s vertex pointers, and others).
- **3 adjacent declared-then-assigned locals** were merged into one `const` declaration:
  `engine.c` `resetPlayerData` `startIndex`, `init.c` `initConfiguration` `path`,
  `model.c` `gltron_Mesh_LoadFromFile` `faceCount`. The other 47 were left (decision 1).
- clang-format ran on the 19 changed source files by name (it realigned the `credits`
  and `callbackList` initializers under their longer declarations); ruff format and
  check ran on the Python by name.

## Verification

- gcc and clang, Debug and Release, at the `-Werror` gate (`make shell-exec`): all four
  clean, 0 warnings.
- The image gate: the Dockerfile's build steps (configure with `/usr/local`, build,
  install, ctest, then `tools/sanitizer-gate.sh`) ran through `make shell-exec` on the
  final tree of the batch, in an image built earlier the same night from this branch
  (tagged `gltron-overnight`, the maintainer's `gltron` image untouched). A full nested
  `make image` of the final tree was queued but did not get the shared build lock that
  night (other projects' builds held it), so the Dockerfile change itself was not
  exercised by `podman build`. ctest and the sanitizer gate (UBSan-trap and ASan, the
  timedemo and a menu-started game) passed.
- The menu walk and rc test (`tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh`,
  `rc-test.sh`; `settings.c` and `credits.c` changed) on the maintainer's `gltron` image
  (built from `master`) and on a build of this task's tree: both exited 0, all 34
  screens matched by `shots.py` (0 to 4,085 differing pixels, the pulsing menu highlight
  and the animated backdrop; 147,030 in the running-game case, the same scene a few
  frames apart, as in earlier runs), and `rc-test.sh` found the same seven saved
  settings.

## Play-test for the maintainer (real display)

The credits screen (Quit from the main menu) scrolls the same names, and the engine,
crash and recognizer sound effects play in a game.
