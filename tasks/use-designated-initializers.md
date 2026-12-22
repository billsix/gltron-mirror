# Name the fields in every struct initializer

**Status:** proposed — needs go-ahead (and an answer to the Open question)

**Priority:** 3

**Difficulty:** 4

**Created:** 2026-12-22 (William Emerison Six <billsix@gmail.com>)

## BLUF

Rewrite gltron's positional struct and union initializers
(`{SYSTEM_JOY_LEFT, "joy0 left"}`) as designated ones (`{.key = ..., .name = ...}`), as
the C standard requires, and add the checker that keeps them so. Done means the checker
reports nothing in `src/` and `nebu/`, and the game's data is unchanged.

## Context (read first)

- **The rule:** github.com/billsix/runClaudeInContainer
  `tasks/reference/c-coding-standard.md`, "Structs, constants, and the preprocessor". It
  covers static tables row by row.
- **The checker already exists**, so this task is not blocked on writing one:
  `tasks/reference/c_designated_init_check.py` in that repo, a shared tool to copy into
  `tools/` byte-identical. It does not see initializers that come from a macro; closing
  that gap is step 1 of that repo's `tasks/coding-standard-checkers-in-python.md` and
  need not hold this up.
- **How they got here:** much of it is data ported from Lua to C
  (`tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md`).

**What the checker reported on 2026-12-22, at `55e5366`:** 447 rows on 374 lines in 17
files. A nested initializer gives a row for each struct, and HandmadeMath's vector types
give two each (the union and its anonymous struct).

| File | Rows |
| -- | -: |
| `src/game/level_data.c` | 131 |
| `nebu/input/system_keynames.c` | 97 |
| `src/configuration/settings.c` | 94 |
| `src/video/graphics_hud.c` | 45 |
| `src/video/explosion.c` | 44 |
| `src/video/artpack.c` | 14 |
| `src/game/globals.c` | 9 |
| 10 other files | 13 |

To reproduce it, configure with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON` in the project's
container and run `python3 tools/c_designated_init_check.py BUILDDIR src nebu`.

## Plan

- [ ] Copy the checker into `tools/`, and add this repo to the list of vendored copies
  in runClaudeInContainer's `CLAUDE.md`.
- [ ] Before editing, keep each changed file's object code, or a dump of its tables, to
  compare with afterwards.
- [ ] Convert the big tables with a script under
  `tasks/adhoc/use-designated-initializers/` that takes the field names from the struct
  definitions; convert the rest by hand.
- [ ] `src/audio/sound_glue.cpp` (one row) is C++, where this syntax needs C++20. Check
  the project's C++ standard; accept the site with a reason if it is older.
- [ ] Run `make format` and read the diff: clang-format may lay the longer rows out
  badly.
- [ ] Run the checker in the project's gate so that a new positional initializer fails.

## Verification

The checker exits 0; the tables compare equal before and after; the image builds and its
gate passes.

## Open question

1. For the small structs whose field order is obvious (`vec3` and `level_point`, x y z;
   `hud_color`, r g b), which form: (a) name every field, `{.x = 0.4f, .y = 0.4f}`, or
   (b) leave these few types positional, by teaching the checker an allowed-types list?
   Recommendation: (a); it is what the standard says, and it needs no exception. The
   largest table, `level_vertex`, hardly changes either way: its coordinates are arrays,
   which stay positional (`{.pos = {0.4f, 0.4f, 0.0f}, .normal = ..., .uv = ...}`).
