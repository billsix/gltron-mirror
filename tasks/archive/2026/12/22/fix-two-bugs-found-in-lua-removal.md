# Two existing bugs found during the Lua removal

**Completed:** 2026-12-22 (go-ahead: William Emerison Six <billsix@gmail.com>,
2026-12-22, away batch; done by the agent the same day on the branch
`nebu-sdl3-and-two-bugs`, together with
`tasks/archive/2026/12/22/nebu-replace-with-sdl3.md`)

**Source:** `tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md`, "Found and not
fixed". Both bugs predated that work.

## What was done

1. **ASan alloc-dealloc-mismatch in the sound system** (commit "audio: free each
   sound-list node and array with its own allocator"). `Sound::System::Idle()`
   (`nebu/audio/SoundSystem.cpp`) removed a finished, removable source's list node with
   `delete`, but `nebu_List_AddTail` allocates nodes with `malloc`; the node is now
   released with `free()`. The source destructors had the same kind of mismatch: the
   source name (`Source.cpp`), the music file name and buffer (`SourceMusic.cpp`) and
   the sample buffer (`SourceSample.cpp`) come from `new[]` and were released with
   scalar `delete`; they now use `delete[]`.
2. **The sanitizer gate starts a game from the menu** (commit "sanitizer gate: also run
   a game started from the menu"). `tools/sanitizer-gate.sh` runs, after each config's
   timedemo run, `run_menu_game`: gltron with an empty `HOME` under its own Xvfb
   (`-displayfd`), the keys Return Return space pressed through XTEST, 20 s of play
   (`GLTRON_GATE_MENU_SECONDS`), then stopped. It fails when the game exits by itself (a
   sanitizer abort or trap). The key presser moved from the Lua removal's ad-hoc
   harnesses to `tools/xkey.c`, since the image build does not see `tasks/`;
   `tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh` and `rc-test.sh` compile it
   from there.
3. **gcc Release build.** The `strncpy` in `nebu/filesystem/findpath.c` left with the
   whole file in the filesystem step of
   `tasks/archive/2026/12/22/nebu-replace-with-sdl3.md`. Behind it was one more
   Release-only error: `findIdenticalToken` in `src/game/resource.c` is called only
   inside an `assert`, so under `NDEBUG` gcc reported it unused; it is marked
   `[[maybe_unused]]` (commit "resource: keep the assert-only token lookup in a Release
   build").

## Decisions

1. Yes: the image-time sanitizer gate also runs a menu-started game (William Emerison
   Six <billsix@gmail.com>, 2026-12-22).
2. The menu-started game runs under both configs (UBSan-trap and ASan), not ASan only;
   it adds about 30 s per config.
3. The `new[]`/`delete` mismatches in the source destructors were fixed with the list
   node, since the gate would reach them next (each removed music source runs them).

## Verification

- The new gate step failed on the code before the fix: run by `make shell-exec` against
  the tree with only the gate change, the ASan menu game aborted with
  `alloc-dealloc-mismatch` (exit 134); the UBSan one passed. After the fix both passed.
- `make image` from the branch (with `RUN_SANITIZERS=1`): ctest passed and the gate
  reported ALL PASS (timedemo and menu game, both configs).
- gcc and clang, Debug and Release, all build under `-Werror` (`make shell-exec`).
- Menu walk and settings test: see `tasks/archive/2026/12/22/nebu-replace-with-sdl3.md`
  ("Verification"); they ran on the same branch build.

## Play-test for the maintainer (real display)

1. Start a game from the menu, play a few rounds with music on, change songs with Song
   next/previous: no crash, and music and effects sound as before.
