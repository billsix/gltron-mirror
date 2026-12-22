# Replace nebu with standard libraries, and turn the Lua into C

**Completed:** 2026-12-21; the maintainer's play-test (below) is pending. Asked for by
William Emerison Six <billsix@gmail.com>, 2026-12-21: "Make a task to investigate online
what sort of things could be used instead of this custom library. As part of the task,
I'd like to get rid of Lua, the dependency, and the code by transforming it to C." Done
by the agent the same day, during an away batch; the agent answered its own questions
(decisions below).

## What was done

1. **Research, no replacement.** `tasks/reference/nebu-replacements.md` records, per
   nebu module (base, video, audio, input, filesystem, scripting), what it does, who
   calls it, the library that could replace it (SDL3_image, SDL3_mixer, SDL3's
   filesystem calls, stb, PhysicsFS) and what the swap would change, with sources.
   Nothing there replaces fixed-function OpenGL.
2. **Lua removed.** The 24 Lua files, `nebu/scripting/`,
   `src/game/scripting_interface.c`, `src/base/util.c` (`runScript`),
   `PATH_SCRIPTS`/`PATH_LEVEL`, `find_package(Lua)`, the `lua` link targets and
   `lua-devel` in `entrypoint/01-install-base.sh` are gone. What each script family
   became:
   - **Levels** (`levels/*.lua`): C tables in `src/game/level_data.c`
     (`src/include/game/level_data.h`), converted once by a one-shot Lua script (removed
     at archive; it is in the git history).
   - **Art packs** (`scripts/artpack.lua`, `art/*/artpack.lua`): default colours and
     video settings, plus the per-pack overrides, as tables in `src/video/artpack.c`.
   - **HUD and console** (`hud.lua`, `gauge.lua`, `hud-config.lua`, `console.lua`):
     `hud_Draw` in `src/video/graphics_hud.c`, the console ring buffer in
     `nebu/video/console.c`.
   - **Menus** (`menu.lua`, `menu_functions.lua`, `video.lua`, `audio.lua`,
     `joystick.lua`): the menu tree as C tables in `src/game/menus.c`
     (`src/include/game/menus.h`); the track list and next/previous track in
     `src/audio/sound.c`.
   - **Main loop** (`main.lua`): the callback state machine in `main` in `src/gltron.c`.
     Timedemo mode is chosen by `GLTRON_TIMEDEMO` in the environment;
     `tools/sanitizer-gate.sh` sets it instead of editing an installed `main.lua`.
   - **Settings** (`config.lua`, `save.lua`, `basics.lua`, `path.lua`): a C store in
     `src/configuration/settings.c` with the defaults table, the `~/.gltronrc` writer
     (`name = value`, `%.14g` numbers, quoted strings, `keys[1].left = 97`, ending in
     `save_completed = 1`) and a reader that also takes the `settings.name = value`
     lines a Lua-written file holds.
3. Two pre-existing bugs that the conversion exposed were fixed, each in a small change:
   the offset camera (camType 4) read past the end of `cam_defaults` (own commit), and
   timedemo mode drew the trails with uninitialised colours because it never called
   `video_ResetData` (own commit; under Lua the heap happened to hand it zeroed memory).

## Decisions

1. Replacing nebu modules is research with a recommendation per module; each replacement
   is a later task, since each touches the renderer or audio and needs a real display to
   check.
2. Level and art-pack data became C tables, not a new data format, since "transforming
   it to C" was the ask.
3. `~/.gltronrc` stays a readable text file, written and read by C; the reader loads an
   old Lua-written file (it strips `settings.`, skips the `{ }` table lines, reads `%q`
   strings, strips `.lua` from `current_level`), so a user's settings survive.
4. Behaviour bugs in the Lua were kept where the game relied on them, and fixed only
   where the Lua failed outright:
   - **Fixed:** Escape in a submenu now goes to the parent menu. Under Lua 5.4/5.5,
     `MenuFunctions.SetParent` stopped at a syntax Lua 5.4 rejects (`for _,e in t do`),
     so no submenu had a parent; Escape blanked the menu and then crashed the game
     ("free(): invalid pointer", seen in the baseline walk).
   - **Kept:** the art-pack list is the file names in `art/default/` (only that
     directory is installed), so the packs `classic`, `biohazard`, `metalTron` and
     `arcade_spots` never apply and the Artpack item cycles through PNG names. The list
     is now one shorter, since `artpack.lua` is gone from it.
   - **Kept:** a first-run `~/.gltronrc` is written without `version`, so the second
     start replaces it with the defaults (the first session's changes are lost once);
     from then on the file has `version` and settings persist.
   - **Kept:** the HUD's speed dial shows whenever `show_speed` is 1 with the turbo bar
     always drawn, and the pause line is drawn even when empty (Lua truthiness of 0 and
     "").
5. The menus, main loop and settings store went in one commit, not three. They share
   `settings.c`, `init.c` and `gui.c`, and the store had to replace the Lua state before
   Lua could leave the build; each part was built and walked in turn before the commit.

## Verification

- gcc and clang Debug builds clean under `-Werror` after every commit
  (`make shell-exec`, out of tree in `bld/`).
- `tools/sanitizer-gate.sh` (UBSan-trap and ASan, headless timedemo): ALL PASS.
- Menu walk (`tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh`, xkey + Xvfb, 36
  cases: every submenu, list cycling both ways, sliders, key rebinding, wrap-around,
  starting a game, quitting, an old Lua rc) on a build of `master` and on this branch,
  compared by `shots.py`. Every menu screen matched (differences of a few hundred to a
  few thousand pixels, all from the animated background and the running game's timing),
  except Escape in a submenu (decision 4). The same exit codes too, except that one
  `reload` run exited by itself once after "[gltron] clean exit" with status 1; seven
  reruns (two of the exact sequence) stayed up, so it was not reproduced.
- `tasks/adhoc/replace-nebu-and-lua-with-c/rc-test.sh`: a Lua-written rc loads (Game
  Rules shows its values), toggling Booster and quitting writes a C rc with the expected
  lines, and that file loads again with Booster on.

## Found and not fixed

- A gcc Release build fails on `src/filesystem/findpath.c:51` (`strncpy`,
  `-Werror=stringop-truncation`); Debug, which the image and Makefile use, builds.
- ASan reports alloc-dealloc-mismatch (malloc vs `operator delete`) in
  `Sound::System::Idle()` (`nebu/audio/SoundSystem.cpp`) when a game runs from the menu;
  the sanitizer gate's timedemo path does not reach it.

## Play-test for the maintainer (real display)

01. Main menu and every submenu: captions, values, highlight colours; Up/Down wrap;
    Escape from a submenu returns to its parent, Escape at the root goes to the game or
    stays.
02. Game Rules, Play Settings, Configure Players, HUD, Detail, Audio, Controls: Left and
    Right cycle each list; values match what the game does.
03. Each level (Video, Level: square, ring, tri, then Apply Changes) loads and plays.
04. Artpack item and Apply Changes (it cycles file names; see decision 4).
05. HUD in a game: speed dial, turbo bar, 2D map, scores, AI status, console lines, FPS
    counter when on, pause text.
06. Key rebinding for each player, then the new key steers.
07. Music and FX volume sliders and Song next/previous are audible.
08. Fullscreen item and F11.
09. Change settings, quit through the menu, restart: settings kept (on a fresh home the
    second start resets once; see decision 4). `~/.gltronrc` reads as `name = value`.
10. Copy an old Lua-written `~/.gltronrc` in place and start: its settings load.
