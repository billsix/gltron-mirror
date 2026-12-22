# Apply the naming and scope rules, per language (C++, C, bash)

**Completed:** 2026-12-22 (William Emerison Six <billsix@gmail.com>), by the agent in an
overnight batch. Created 2026-11-25 (William Emerison Six <billsix@gmail.com>: "make a
task in all of my repos for my projects in /mnt/sda1 to apply them, per language", and
the same day "make a task for all of them, but only start work on hanoi and
spimulator").

**Source:** github.com/billsix/towersofhanoi
`tasks/apply-naming-and-scope-rules-per-language-across-repositories.md` (the fleet task
that wrote this one).

## The rules

Five naming and scope rules, written per language in the coding standards of
github.com/billsix/runClaudeInContainer `tasks/reference/` (`c-coding-standard.md` and
`cpp-coding-standard.md`, "Locals and helpers"; `shell-and-gate-scripts.md`, "Names and
scope in bash"): inline a binding used once; a binding used twice does not automatically
earn a name; declare at the point of use; nest a one-caller helper in its caller (in C
and C++: a `static` or named function directly above the caller; not in bash); shadow
deliberately where the language allows it (not in C or C++: `-Wshadow` is in the gate).

## Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22)

1. Scope: `src/`, `nebu/` and `tools/`, though `src/` and `nebu/` began as Andreas
   Umbach's code (the maintainer's conventions list gltron as his for formatting). Out:
   `nebu/audio/` (replaced by the SDL3_mixer port,
   `tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md`) and `third_party/`. Applied
   conservatively, per this repository's "minimal, surgical" rule: a change only where
   the result clearly reads better; the rest is recorded as left alone.
2. Run after `tasks/archive/2026/12/22/toplevel-const-pointers.md` and
   `tasks/archive/2026/12/22/c23-port-investigation.md`, which touch the same files.

## What was done

The survey (`survey_names_and_scope.py` from runClaudeInContainer's `tasks/reference/`,
run with `third_party/`, `nebu/audio/`, `tasks/` and `entrypoint/` excluded; the
`entrypoint/` scripts were done in the 2026-11-26 fleet pass) listed 192 leads: C 134
one-caller functions and 56 single-use locals, C++ 2 and 9, bash 0 and 1. The command
and its output were kept in `tasks/adhoc/apply-naming-and-scope-rules-per-language/`
until this task was archived (they are in the git history).

**Changed (one commit, C):** three locals that were named once and read once on the next
line, where the call reads as clearly in place:

- `src/audio/sound.c` `Sound_initTracks`: `music_path` →
  `readDirectoryContents(getDirectory(PATH_MUSIC), nullptr)`.
- `src/video/artpack.c` `initArtpacks`: `art_path`, the same shape.
- `src/game/camera.c` `nextCameraType`: `current_cam_type` →
  `(getSettingi("camType") + 1) % CAM_COUNT`.

**Left alone, by group:**

- **C, one-caller functions (134).** Most have their address stored in a table, which
  the standard says keeps them: the `Callbacks` structs' display, idle, key, mouse, init
  and exit handlers (`credits.c`, `gui.c`, `pause.c`, `timedemo.c`, `32bit_warning.c`),
  the menu items' actions and readers (`menus.c`: `quitGame`, `fxVolumeUp`, `readLevel`,
  ...), and `directory.c`'s `appendEntry` (an SDL callback). The rest are named phases
  of the game and the renderer (`drawCycle`, `drawPlanarShadows`, `crashTestWalls`,
  `applyBooster`, `doComputerActive`, the HUD's `hud_Draw*`, nebu's `nebu_Mesh_*` and
  `segment2_Intersect*`): each names a step a reader of the teaching code looks for,
  several are public nebu API, and moving each definition above its caller would reorder
  Umbach-era files for no reading gain.
- **C, single-use locals (56), kept by the standard's own exceptions:** values that
  carry the lesson in graphics or physics code (`hud_w`/`hud_h`, `grid_width`,
  `shockwave_radius`, `decrease`, `boost`, `dirAngle`, the `vCam`/`vTarget`/`vUp`
  vectors, the `delta_angle`/`start_angle` of the shockwave); a value saved before its
  source changes (`event.c` `l`, freed after `p` moves on); out-parameter writes and
  assignments the textual count mistook for declarations (`*pX = v.X`, `errno = 0`,
  `current_level_index = i`, ...); results that are checked (`surface.c` `saved`,
  `xkey.c` `result`); a designated-initializer struct (`graphics_hud.c` `rect`,
  `directory.c` `listing`, whose address is passed). In `computer_utilities.c`
  `ai_left`/`ai_right`, inlining `level` made the turn-distance formula wrap over three
  lines, so it stayed.
- **C++ (`src/audio/sound_glue.cpp`, 11 leads):** left; the SDL3_mixer port rewrites
  this file on its own branch (`nebu-audio-sdl3-mixer`).
- **bash (`tools/sanitizer-gate.sh`, 1 lead):** a false lead (`DISPLAY=...` is a
  per-command environment assignment, not a local).

## Verification

gcc and clang, Debug and Release, `-Werror` clean; clang-format on the three files by
name. For the image gate, the Dockerfile's build steps (configure with `/usr/local`,
build, install, ctest, then `tools/sanitizer-gate.sh`) ran through `make shell-exec` on
the final tree of the batch, in an image built earlier the same night from this branch
(tagged `gltron-overnight`, the maintainer's `gltron` image untouched). A full nested
`make image` of the final tree was queued but did not get the shared build lock that
night (other projects' builds held it), so the Dockerfile change itself was not
exercised by `podman build`. ctest passed and the sanitizer gate printed ALL PASS. The
menu walk and rc test (`tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh`,
`rc-test.sh`) on a build of the final tree, against the maintainer's `gltron` image:
both exited 0, all 34 screens matched by `shots.py` (0 to 5,154 differing pixels, the
pulsing menu highlight and the animated backdrop; 122,928 in the running-game case, the
same scene a few frames apart), and the rc test found the same seven saved settings.
