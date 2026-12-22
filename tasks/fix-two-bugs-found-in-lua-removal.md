# Two existing bugs found during the Lua removal

**Status:** in progress (go-ahead: William Emerison Six <billsix@gmail.com>, 2026-12-22,
away batch)

**Priority:** 4

**Difficulty:** 2

**Source:** `tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md`, "Found and not
fixed". Both predate that work.

## BLUF

Done means a gcc Release build compiles and ASan reports nothing when a game is started
from the menu.

1. **gcc Release build fails** on `src/filesystem/findpath.c:51` (`strncpy`,
   `-Werror=stringop-truncation`); Debug, which the image and Makefile use, builds. The
   C standard's buffer rule (`snprintf`, not `strncpy`) is the fix, unless
   `tasks/nebu-replace-with-sdl3.md` step 2 removes the file first.
2. **ASan alloc-dealloc-mismatch** (`malloc` freed with `operator delete`) in
   `Sound::System::Idle()` (`nebu/audio/SoundSystem.cpp`) when a game runs from the
   menu. The sanitizer gate's timedemo path does not reach it, so the gate should also
   gain a short menu-started game (the Lua removal's
   `tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh` drives one).

## Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22)

1. Yes: the image-time sanitizer gate also runs a menu-started game.
