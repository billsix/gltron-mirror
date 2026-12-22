# Replace three nebu modules with SDL3 and its satellites

**Status:** in progress (go-ahead: William Emerison Six <billsix@gmail.com>, 2026-12-22,
away batch)

**Priority:** 6

**Difficulty:** 5

**Source:** `tasks/reference/nebu-replacements.md` (the research, 2026-12-21), whose
recommendations this task carries out;
`tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md` (decision 1: each replacement
is its own later step).

## BLUF

The research recommends replacing three nebu modules with what the project's SDL3
dependency already offers, and keeping the rest. Done means each of the three is
replaced, one commit per module, the game unchanged on a real display, and the sanitizer
gate passing; fixed-function OpenGL is untouched.

## The steps (from the reference doc's table)

1. **PNG load and save** (`nebu/base/png_texture.c`, `surface.c`) → SDL3_image
   (`IMG_Load`, `IMG_SavePNG`); libpng leaves the build.
2. **Filesystem platform files** (`directory*.c`, `findpath.c`, `file-macos.c`) →
   `SDL_GetBasePath`, `SDL_GetPrefPath`, `SDL_EnumerateDirectory`. This also removes the
   `findpath.c:51` `strncpy` that breaks a gcc Release build
   (`tasks/fix-two-bugs-found-in-lua-removal.md`).
3. **Audio** (`nebu/audio/*.cpp`) → SDL3_mixer 3.x, only after the maintainer's
   listen-test of today's sound (`tasks/verify-handmademath-audio-pitch.md` is blocked
   on the same kind of check).

## Context

- `CLAUDE.md`: fixed-function GL is the point; minimal, surgical changes; the `-Werror`
  gate; the image-time sanitizer gate.
- Regression harnesses from the Lua removal, reusable here:
  `tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh` (36 menu screens under Xvfb,
  screenshots) and `rc-test.sh` (settings load and save).
- What the Secret Maryo Chronicles refactor taught (github.com/billsix/smc): one
  subsystem at a time behind its existing interface, playable after every step.

## Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22)

1. Yes: steps 1 (PNG) and 2 (filesystem) now; step 3 (audio) waits for the maintainer's
   listen-test and stays in a follow-up task.
