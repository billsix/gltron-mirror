# Replace nebu's PNG and filesystem modules with SDL3 and SDL3_image

**Completed:** 2026-12-22, steps 1 and 2 of 3 (go-ahead: William Emerison Six
<billsix@gmail.com>, 2026-12-22, away batch; done by the agent the same day on the
branch `nebu-sdl3-and-two-bugs`). Step 3, audio, moved to
`tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md` (done the same day, on the
`nebu-audio-sdl3-mixer` branch).

**Source:** `tasks/reference/nebu-replacements.md` (the research, 2026-12-21);
`tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md` (decision 1: each replacement
is its own later step).

## What was done

One commit per module, behind the modules' existing interfaces; fixed-function OpenGL
untouched. The reference doc now records both replacements as done.

1. **PNG load and save → SDL3_image** (commit "nebu: load and save PNG with SDL3_image;
   libpng leaves the build"). `load_png_texture` (`nebu/base/png_texture.c`) reads the
   file with `IMG_Load`, converts it to `SDL_PIXELFORMAT_RGB24` or `RGBA32` (by whether
   the image has alpha) and copies the rows bottom to top into the same `png_texture`;
   `nebu_Surface_SavePNG` (`nebu/base/surface.c`) builds an `SDL_Surface` the same way
   and writes it with `IMG_SavePNG` (an alpha-only surface as a grey palette). The
   texture upload, mipmapping and BMP screenshots did not change. `find_package(PNG)`,
   the `PNG::PNG` links and `libpng`/`libpng-devel` in `entrypoint/01-install-base.sh`
   are gone; `SDL3_image` and `SDL3_image-devel` (3.4.8 in Fedora 45, checked with
   `dnf info` in the image) replace them. `INSTALL` and `README` list the new
   dependency.
2. **Filesystem platform code → SDL3** (commit "nebu: filesystem platform code over
   SDL3"). `nebu/filesystem/directory.c` lists directories with
   `SDL_EnumerateDirectory`, creates them with `SDL_CreateDirectory`, and
   `goto_installpath` changes to `SDL_GetBasePath()`. `findpath.c` (the Loki `$PATH`
   search, with the `strncpy` that broke a gcc Release build) and the Win32 and classic
   Mac OS files `directory-win32.c`, `directory-macos.c`, `file-macos.c`, which no CMake
   build compiled, were deleted. The search-path code (`filesystem.c`) and `file_io.c`
   stayed.

## Decisions

1. Yes: steps 1 (PNG) and 2 (filesystem) now; step 3 (audio) waits for the maintainer's
   listen-test and stays in a follow-up task (William Emerison Six <billsix@gmail.com>,
   2026-12-22).
2. `SDL_GetPrefPath` is not used. The settings file stays `~/.gltronrc`; the pref path
   would move it to a per-user application directory, a visible change that would need a
   migration of existing files (the reference doc's warning). The task's "game behaviour
   unchanged" rule decided it.
3. zlib stays in the build. The reference doc had said libpng and zlib would both leave,
   but `src/video/model.c` and `material.c` read gzipped models with `gzopen`; the doc
   was corrected.
4. `png_texture` and `nebu_Surface` stayed as the in-memory formats (rather than
   `SDL_Surface` throughout), so no caller changed.

## Verification

- `tasks/adhoc/nebu-replace-with-sdl3/png-oracle.sh` (removed at archive; in the git
  history) built a small decoder program against the libpng and the SDL3_image versions
  of `png_texture.c` and `surface.c`. Both decoded all 96 PNGs under `art/` to the same
  width, height, channels and byte hash, and an RGB and an RGBA surface saved by each
  read back identically (also when the libpng build read the SDL3_image build's files).
- A small program linked against the new `nebu_filesystem`, started from `/` and found
  on `$PATH`, landed in its own directory after `goto_installpath`; its listing of
  `art/default` with the prefix `gltron` matched `ls -U`.
- gcc and clang, Debug and Release, build under `-Werror` (`make shell-exec`).
- `make image` from the branch (`RUN_SANITIZERS=1`): ctest passed, the sanitizer gate
  passed (timedemo and the menu-started game, UBSan-trap and ASan). The image has no
  `libpng-devel`, and `gltron` links `libSDL3_image.so.0`.
- Menu walk (`tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh`, 34 cases) on the
  image built from `master` and on the branch image: the same exit summary, and every
  screen matched by `shots.py` (0 to about 5,000 differing pixels from the animated
  backdrop; about 173,000 in the running-game case, the same scene with the camera a few
  frames apart). The art-pack and song lists, which come from directory listings,
  matched. `rc-test.sh`: the same saved file from both builds, all seven lines found.
  Both builds' `quit-changed` case ended `killed`, not by quitting, so the `reload` case
  started on defaults in both; this predates the branch.
- F12 in the main menu wrote `gltron-0.71.6-1.png` (768 × 576, 8-bit RGB), which matched
  an X dump of the window taken half a second later (1,304 of 442,368 pixels differ, the
  animated backdrop).

## Behaviour changes

- A PNG that is grey, palette or 16-bit now loads (converted to 8-bit RGB or RGBA); the
  libpng loader refused it and the game exited. Every shipped PNG is 8-bit RGB or RGBA,
  so nothing shipped changes.
- The libpng warning "Interlace handling should be turned on when using png_read_image",
  printed whenever an interlaced PNG loaded (eight in `art/default/` are interlaced), is
  gone.
- `makeDirectory` also creates missing parent directories.

## Found and not fixed

- The menu walk's `quit-changed` case did not exit through the menu on either build (see
  Verification); it may be the harness's timing under load. Not investigated.
- `docs/README.engine` and `docs/TODO.files` (the original author's notes) still name
  `findpath.c` and the Mac files; they also name long-gone files such as `scripting.c`,
  so they were left as historical notes.

## Play-test for the maintainer (real display)

1. Textures in the menu backdrop, the HUD, the floor, walls, trails, the bikes and the
   explosion look as before, in each level.
2. F12 in the menu or a game writes `~/gltron-0.71.6-N.png` that opens and shows the
   screen the right way up; Shift+F12 writes the BMP.
3. Audio menu: Song next/previous cycles the tracks in `music/` (a directory listing);
   the Artpack item cycles as before.
