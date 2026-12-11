# Display: follow the window's size, and toggle fullscreen like a modern game

**Status:** done 2026-12-11 (one maintainer check on a real display is owed, below)

**Created:** 2026-06-13; rewritten 2026-12-11 (William Emerison Six <billsix@gmail.com>:
the game "shouldn't need to set resolution, it should just use the window size and
adjust the aspect ratio", and should "respond to normal full screen events, like from
the keyboard").

How the display works now: `tasks/reference/window-size-and-display.md`.

## What was wrong

gltron chose a resolution the way a 1999 game did. A fixed width and height came from
`~/.gltronrc`, picked from a menu of fourteen 4:3 and 16:10 modes or from the `-1`…`-7`
command-line flags, and the window could not be resized. Changing either one destroyed
and recreated the window and GL context (`c_video_restart`). `SystemReshapeFunc` threw
its callback away, and the `reshape` it was handed could not work anyway. The HUD scaled
by width alone, so it ran off the bottom of wide windows. It also picked the nearest of
four per-aspect-ratio layouts. F11 was taken by the BMP screenshot.

## What was done

Branch `display-window-size-and-fullscreen`, on the maintainer's go-ahead ("go with your
recommendations", 2026-12-11). Commits:

- `57424cf` **Window and fullscreen.**
  - The window is resizable and HiDPI-aware. A pixel-size change, or entering or leaving
    fullscreen, reaches a rewritten `reshape` through `nebu_Video_Reshape`, and
    `reshape` lays the screen and split-screen views out over the window.
  - Fullscreen is borderless and toggles from F11, Alt+Enter, Cmd+Ctrl+F, the menu and
    the desktop's own control. The BMP screenshot moved to Shift+F12.
  - Removed: the Resolution menu, the `-1`…`-7` flags, `c_video_restart` and
    `initGameScreen`.
  - The windowed size and fullscreen state are remembered. The first start opens at
    three quarters of the desktop.
- `5b1431b` **HUD.**
  - One 1024×768 layout, scaled by the smaller of `vp_w/1024` and `vp_h/768`.
  - Each element is anchored to its edge, replacing the four per-aspect tables.
  - The anchored positions are the old 4:3 table's, so a 4:3 window draws exactly as
    before.
- `ecd4940` **Tall views** keep the 4:3 horizontal field of view.
- `ed3acb9` **Menu backdrop** keeps its aspect ratio, letterboxed.

Each commit built on its own under the `-Werror` gate (Debug build of the exported
index).

## Judgment calls (made without asking, per the go-ahead)

- **Height-and-width scale, not height alone.** Decision 5 said "height-scaled". A pure
  `vp_h/768` scale overflows a window narrower than 4:3: in portrait, the speed dial and
  the map would overlap. Scaling by the smaller ratio is height scaling on every window
  of 4:3 or wider, and keeps a tall window's HUD inside it.
- **Anchors kept the old 4:3 positions** rather than re-laying out the HUD. The `Pause`
  element got `ax = "center"`, so its 1000-wide box stays centered.
- **Letterbox, not crop, for the menu backdrop.** Cropping a 4:3 picture to 16:9 cuts
  the gltron logo at its top edge. This was not in the plan; the stretched backdrop
  showed up in the first portrait screenshot.
- **`nebu_Video_Create`'s `width != 0 && height != 0` assert was removed.** 0 × 0 is now
  the documented "choose a size" value.
- **Settings still save only on the menu's Quit.** Closing the window never saved any
  setting, and changing that was out of scope.
- **`playerVisible`'s culling cone was left alone.** It still uses `fov / 2`, and it
  already did so for the wider Hor+ views before this work.

## Verification

- **Headless resize test** (Xvfb, `xdotool`, F12 screenshots).
  - Sizes: 1440×810 (the first start at 75% of 1920×1080), 1024×768, 1600×900, 1890×540,
    600×900 and 1000×500.
  - The scene, split layout and HUD followed every size. The portrait view gained
    vertical field of view, and the HUD stayed in its corners.
  - The test script was ad hoc in the gitignored `bld/`, not kept: it installs `xdotool`
    with `dnf` at run time.
- **An old-format `~/.gltronrc`** loaded and opened at its saved 800×600. It was made
  from HEAD's `config.lua`, which carries `resolution = 5`, plus `artpack.lua`.
- **Sanitizer gate** (`tools/sanitizer-gate.sh`, run with `make shell-exec` on the final
  tree): UBSan PASS, ASan PASS.
  - `make image` exited 0, but podman reused every layer, `COPY . /gltron/` included,
    although the sources had changed and `.dockerignore` does not exclude them. So the
    image's own gate step did not run on this code, and the direct run above stands in
    for it.
  - Why the cache hit is unexplained.
- **`make format`:** no changes.
- **Not verified headless** (Xvfb has no window manager):
  - fullscreen through F11, Alt+Enter or a desktop shortcut;
  - a HiDPI display;
  - saving the size through Quit.

## Owed: maintainer check on a real display

Drag-resize the window. Then try F11, Alt+Enter, the desktop's own fullscreen control,
and the menu's Video → Fullscreen. Each change should resize at once, with no restart,
and the mouse grab should follow fullscreen. Quit from the menu and start again: it
should reopen at the last size and mode. If a HiDPI screen is available, check that the
scene fills the window.

## Found along the way (not fixed)

- **Black scene after a round.** Once every player has crashed, the 3D scene draws black
  in headless runs. The commit before this work does the same.
- **Release builds fail `-Werror`.** `nebu/scripting/scripting.c:73` has a `top` that is
  used only inside an `assert`, so it is unused under `NDEBUG`. The project's Debug
  builds are unaffected.
- **Menu text on very wide windows.** The text is still placed by screen fractions, so
  at 32:9 it sits left of the letterboxed picture.
