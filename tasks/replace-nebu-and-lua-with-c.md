# Replace nebu with standard libraries, and turn the Lua into C

**Status:** in progress (William Emerison Six <billsix@gmail.com>, 2026-12-21: "Make a
task to investigate online what sort of things could be used instead of this custom
library. As part of the task, I'd like to get rid of Lua, the dependency, and the code
by transforming it to C." Away batch: questions answered by the agent, logged below.)

**Priority:** 4

**Difficulty:** 7

## BLUF

`nebu/` is the original author's in-tree engine library (about 4,800 lines: base, video,
audio, input, filesystem, scripting). Find, by researching online, the standard
libraries that do each part, and record which would replace what. Separately, remove the
Lua dependency: the 24 Lua files (about 2,200 lines: menus, configuration, HUD, three
levels) become C, and `find_package(Lua)` leaves the build. Done means a reference doc
mapping each nebu part to its replacement, and a gltron that builds and runs with no
Lua.

## Context (read first)

- `CLAUDE.md` (fixed-function OpenGL is the point; SDL3, SDL3_sound, system Lua 5.4,
  CMake, the sanitizer gate in `make image`).
- The C and C++ advice: the c-modernization-sweep.md, c-coding-standard.md and
  cpp-coding-standard.md reference docs from github.com/billsix/runClaudeInContainer.
- What the Secret Maryo Chronicles refactor taught (github.com/billsix/smc
  `tasks/archive/2026/11/07/smc-manager-classes-to-std-containers.md`, the CEGUI 0.8
  port in `tasks/archive/2026/12/12/`): replace one subsystem at a time behind its
  existing interface, keep the game playable after every step, verify with a play-test
  list the maintainer runs on a real display.
- Lua's reach: `nebu/scripting/scripting.c` (237 lines, the Lua C API wrapper),
  `src/game/scripting_interface.c` (the functions Lua calls back into),
  `src/video/graphics_hud.c`; scripts in `scripts/`, `levels/`, `art/*/artpack.lua`.

## Plan

1. Survey nebu: each module, what it does, who calls it.
2. Research replacements online (SDL3's own subsystems, SDL3_image, stb, cglm or
   HandmadeMath already in `third_party/`, PhysicsFS), and write
   `tasks/reference/nebu-replacements.md`: module → candidate → what changes. Pick
   nothing that would replace fixed-function OpenGL.
3. Lua → C, one script family at a time, each a commit that builds and passes the
   sanitizer gate: configuration and save, levels (as C data), art packs, HUD, menus;
   then drop `nebu/scripting`, `scripting_interface.c` and `find_package(Lua)`.
4. Play-test list for the maintainer.

## Decisions (agent, 2026-12-21, away)

1. Replacing nebu modules is recorded as research with a recommendation per module; each
   replacement is its own later task, not done here (each touches the renderer or audio,
   which needs a real display to check).
2. The Lua removal is done in this task. Level and art-pack data become C tables, not a
   new data format, since "transforming it to C" was the ask.
3. Saved configuration keeps a readable text format, written and read by C, so an
   existing user's settings need no Lua to load.

## Open questions

None.
