# Display: follow the window's size, and toggle fullscreen like a modern game

**Status:** proposed — needs go-ahead (six open questions)

**Priority:** 5

**Difficulty:** 6

**Created:** 2026-06-13; rewritten 2026-12-11 (William Emerison Six <billsix@gmail.com>:
the game "shouldn't need to set resolution, it should just use the window size and
adjust the aspect ratio", and should "respond to normal full screen events, like from
the keyboard").

## BLUF

gltron still chooses a resolution the way a 1999 game did: a fixed width and height from
`~/.gltronrc`, a menu of fourteen 4:3/16:10 modes, `-1`…`-7` command-line flags, and a
window that can't be resized. Changing any of them destroys and recreates the window and
GL context. Done means the window is resizable, the viewport, projection, split-screen
layout and HUD follow its pixel size every frame, and fullscreen toggles at runtime from
the keyboard and from the window manager, without a restart. The resolution setting, its
menu entry and its command-line flags are gone.

## Context

Read first: the project `CLAUDE.md` ("Conventions": a fixed-function teaching artifact,
surgical changes, no new abstractions) and `tasks/sdl3-port.md`, which put SDL3 in
place. What the code does today (2026-12-11):

- **The size comes from settings.** `scripts/config.lua` sets `settings.width = 800`,
  `settings.height = 600`, `settings.resolution = 5` and `settings.windowMode = 1`.
  `initWindow` in `src/video/video.c` passes width and height to
  `nebu_Video_SetWindowMode`, and `createWindow` in `nebu/video/video_system.c` calls
  `SDL_CreateWindow` with them and `SDL_WINDOW_OPENGL`, plus `SDL_WINDOW_FULLSCREEN`
  when `windowMode` is 0. The window is not `SDL_WINDOW_RESIZABLE`.
- **Changing it restarts video.** The Screen menu (`scripts/menu.lua`: `Resolution`,
  `WindowMode`, `Apply`) calls `c_video_restart` (`src/game/scripting_interface.c`),
  which tears down the window and GL context and runs `initGameScreen` and
  `setupDisplay` again. `src/input/input.c` maps the command-line flags `-1`…`-7` to
  320×240 … 1600×1200, and `-i` to windowed.
- **Resize events are dropped.** `nebu_System_MainLoop` (`nebu/base/system.c`) handles
  only key, joystick, mouse and quit events. `setupDisplay` registers a `reshape`
  callback, but `SystemReshapeFunc` in `nebu/video/video_system.c` prints "reshape
  feature not supported" and keeps nothing. `reshape` itself (`src/video/video.c`)
  compares the new width against the setting's height and centres a fixed-size viewport,
  so it is not usable as written.
- **The 3D projection already handles any aspect ratio.** `doPerspective`
  (`src/video/graphics_utility.c`) holds the vertical field of view fixed and widens the
  horizontal one by `vp_w / vp_h` (the "Hor+" convention), and `drawCam` in
  `src/video/gamegraphics.c` passes each viewport's own ratio. It only needs correct
  viewport sizes.
- **Split screen scales but is drawn on a 4:3 grid.** `vp_x`, `vp_y`, `vp_w`, `vp_h` in
  `src/game/globals.c` place the one, two and four views in 32×24 virtual units, which
  `changeDisplay` scales to the window. The proportions hold at any size; on a wide
  window each view is simply wider.
- **The HUD scales by width and picks a layout by aspect ratio.** `drawHUD`
  (`src/video/graphics_hud.c`) scales by `vp_w / 1024`, so on a wide or ultrawide window
  the HUD grows with the width and runs off the bottom. `scripts/hud-config.lua` holds
  pixel layouts for four aspect ratios (1.333, 1.6, 2.6 and 3.13) and `getConfig` in
  `scripts/hud.lua` takes the nearest one.
- **Menus and the console mostly scale already.** `src/game/gui.c` sizes the menu from
  fractions of `vp_w` / `vp_h`; `src/game/credits.c` from `vp_h`.
- **F11 is taken.** In `src/game/gui.c` and `src/game/pause.c`, F11 takes a BMP
  screenshot and F12 a PNG one.
- **Leftovers of the old model:** the unused `bitdepth` and the ignored initial `(x, y)`
  in `nebu/video/video_system.c`.

## Suggestions for modernizing

Ordered by how much each one removes from the 1990s model. Each is a few functions; none
needs a new abstraction.

1. **A resizable, HiDPI-aware window.** Create it with `SDL_WINDOW_RESIZABLE` and
   `SDL_WINDOW_HIGH_PIXEL_DENSITY`, and size the GL viewport from
   `SDL_GetWindowSizeInPixels`, not the window size in screen units (on a HiDPI or
   scaled desktop they differ, and the scene would render into a corner).
2. **One resize path.** Handle `SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED` in
   `nebu_System_MainLoop` and call the callback `SystemReshapeFunc` stores. A new
   `reshape` sets `gScreen->w`/`h` and the full-window viewport from the pixel size,
   calls `changeDisplay(-1)` to recompute the split-screen views, and requests a redraw.
   The projection follows, since each frame builds it from the viewport.
3. **Fullscreen without a restart.** Use borderless fullscreen on the current display
   (`SDL_SetWindowFullscreen(window, true)` with no exclusive mode set). It changes no
   video mode and keeps the GL context, so the switch arrives as an ordinary resize.
   `windowMode` becomes a fullscreen flag applied at startup and on toggle.
4. **The usual keys and window-manager events.** Toggle on F11 and Alt+Enter (Linux and
   Windows), and Cmd+Ctrl+F on macOS. Handle `SDL_EVENT_WINDOW_ENTER_FULLSCREEN` and
   `SDL_EVENT_WINDOW_LEAVE_FULLSCREEN` so the setting follows fullscreen changes the
   desktop makes itself (the macOS green button, a GNOME or KDE shortcut). Re-apply the
   mouse grab on every change, as `initWindow` does at startup.
5. **Delete resolution as a setting.** Remove `settings.width`, `height` and
   `resolution` from `scripts/config.lua`, the `Resolution` entry and its widths/heights
   tables from `scripts/menu.lua`, and the `-1`…`-7` flags from `src/input/input.c`.
   Rename the `WindowMode` entry "Fullscreen" and have it act at once, with no Apply
   step. Old `~/.gltronrc` files that still set `width` and `height` must load without
   error.
6. **A HUD that scales by height and anchors to corners.** Scale by `vp_h / 768`, so the
   HUD keeps its size relative to the screen height on any width, and place each element
   relative to the corner or edge it belongs to (speed dial bottom-right, map top-left,
   console bottom-left). That replaces the four per-aspect tables in
   `scripts/hud-config.lua` with one layout.
7. **Tall windows.** Hor+ narrows the horizontal view when the window is taller than it
   is wide. Below some aspect ratio, hold the horizontal field of view instead, so a
   narrow window doesn't hide the arena's sides.
8. **Two smaller ones while the window code is open (optional):** vsync through
   `SDL_GL_SetSwapInterval` (adaptive, `-1`, falling back to `1`), and multisample
   anti-aliasing through `SDL_GL_MULTISAMPLEBUFFERS` / `SDL_GL_MULTISAMPLESAMPLES`. Both
   are window attributes, not renderer changes.

## Plan

1. Window flags, the pixel-size viewport, and `SystemReshapeFunc` storing its callback
   (suggestions 1 and 2). Prove it under Xvfb by resizing the window with `xdotool` and
   comparing screenshots against the expected viewport.
2. Fullscreen toggle, keys and window-manager events (suggestions 3 and 4), with the
   screenshot key moved per open question 1.
3. Remove resolution from settings, menu and flags (suggestion 5); load an old
   `~/.gltronrc` that still sets them.
4. HUD scaling and anchoring (suggestion 6), checked at 4:3, 16:9, 21:9, 32:9 and a
   portrait window, single and split screen.
5. Tall-window field of view (suggestion 7), if open question 4 says yes.
6. The gates: `make image` (warnings as errors, the sanitizer gate's headless timedemo),
   `make format`. Then a maintainer check on a real display: drag-resize, F11,
   Alt+Enter, and the desktop's own fullscreen control.

## Open questions

1. **F11 takes a BMP screenshot today.** To free it for fullscreen: (a) move the BMP
   screenshot to Shift+F12, or (b) drop the BMP screenshot and keep only the PNG one on
   F12? Recommended: (a).
2. **Fullscreen kind:** borderless fullscreen on the desktop's own mode only, with no
   exclusive mode switch? Recommended: yes. A mode switch is the part of the old model
   that forces the restart, and compositors scale borderless fullscreen with no visible
   cost.
3. **Starting size:** (a) remember the last window size and fullscreen state in
   `~/.gltronrc`, or (b) always open at a fixed fraction of the desktop, such as 75%?
   Recommended: (a), with (b) for the first run.
4. **Tall windows:** hold the horizontal field of view below some aspect ratio
   (suggestion 7)? Recommended: yes, below 4:3.
5. **HUD:** (a) one height-scaled, corner-anchored layout replacing the four per-aspect
   tables, or (b) keep the tables and only change the scale from width to height?
   Recommended: (a). The tables are another fixed-resolution leftover, and (b) still
   misplaces elements between the four listed ratios.
6. **Vsync and anti-aliasing (suggestion 8):** include them in this task? Recommended:
   no; a separate task, so this one stays about the window size.
