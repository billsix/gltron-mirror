# Window size, fullscreen and the display layout

How gltron sizes what it draws. Read it before touching the window, the viewport, the
split-screen layout, the HUD or the menu backdrop.

## The window

- `createWindow` (`nebu/video/video_system.c`) creates a resizable, HiDPI-aware window
  (`SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY`). Its size in screen units
  comes from `settings.width` / `settings.height`; 0 × 0 (the default in
  `scripts/config.lua`) opens it at three quarters of the primary display's usable area.
- Fullscreen is borderless at the desktop's own resolution (`SDL_WINDOW_FULLSCREEN` with
  no fullscreen mode set). No video mode changes and the GL context survives, so
  entering or leaving fullscreen is just a size change.
- `settings.windowMode` is 1 for a window and 0 for fullscreen.

## One resize path

- `nebu_System_MainLoop` (`nebu/base/system.c`) turns
  `SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED`, `SDL_EVENT_WINDOW_ENTER_FULLSCREEN` and
  `SDL_EVENT_WINDOW_LEAVE_FULLSCREEN` into `nebu_Video_Reshape`, which calls the
  callback registered with `SystemReshapeFunc` with the window's size in **pixels**
  (`SDL_GetWindowSizeInPixels`; on a HiDPI display it is larger than the size in screen
  units). `setupDisplay` also calls it once, since no event reports the first size.
- `reshape` (`src/video/video.c`) makes the whole window the screen's viewport
  (`gScreen`), runs `changeDisplay(-1)` to lay the split-screen views out again, makes
  `windowMode` follow the window (whoever changed it), remembers a windowed size in
  `settings.width` / `height`, and re-applies the mouse grab.
- Settings reach `~/.gltronrc` only through the menu's Quit (`c_quitGame`), as every
  setting always has; closing the window does not save them.

## Fullscreen keys

F11, Alt+Enter and Cmd+Ctrl+F (`isFullscreenKey`, `nebu/base/system.c`) toggle
fullscreen in the main loop, before the game sees the key; their key-up is swallowed
too. The menu's Video → Fullscreen item calls `c_setFullscreen` at once. The desktop's
own control (a window-manager shortcut, the macOS green button) arrives as the enter /
leave events above. Screenshots: F12 is PNG, Shift+F12 is BMP.

## What follows the viewport

- **3D views.** `drawCam` (`src/video/gamegraphics.c`) builds each frame's projection
  from the view's own aspect ratio. `gSettingsCache.fov` is the vertical field of view
  of a 4:3 view; a wider view sees more to the sides (Hor+), a narrower one keeps the
  4:3 horizontal field of view and sees more above and below.
- **Split screen.** `vp_x` … `vp_h` in `src/game/globals.c` place the views on a 32 × 24
  grid that `changeDisplay` scales to the screen, so the proportions hold at any size.
- **HUD.** `drawHUD` (`src/video/graphics_hud.c`) scales the 1024 × 768 layout in
  `scripts/hud-config.lua` by the smaller of `vp_w / 1024` and `vp_h / 768`, and hands
  the script the view's size in those units. Each top-level element carries an anchor
  (`ax` = left / center / right, `ay` = bottom / middle / top); `anchorX` / `anchorY` in
  `scripts/hud.lua` move it with its edge.
- **Menu backdrop.** `drawGuiBackground` (`src/game/gui.c`) shows the whole picture at
  its own aspect ratio, centered, with empty bars where the screen is wider or taller.
  The menu text is still placed by fractions of the screen (`MENU_TEXT_START_X`), so on
  a very wide window it sits left of the picture.

## Checking it headless

Xvfb has no window manager, so a fullscreen request does nothing there; resizing works.
Start gltron under Xvfb, find the window with `xdotool search --onlyvisible --name .`,
resize it with `xdotool windowsize`, and press F12 for a PNG in `$HOME`. Timedemo ends
by itself within seconds, so for screenshots run the game normally and press Return
twice (Game → Start Game); the round waits at "Press a key to start". Once every player
has crashed, the 3D scene is black in these runs, at every window size and on the
fixed-size window before it became resizable too (not investigated; it may be related to
`tasks/post-round-camera-bug.md`).
