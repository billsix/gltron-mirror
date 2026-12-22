# Port from SDL2 to SDL3

**Completed:** 2026-12-22 (William Emerison Six <billsix@gmail.com>). The port shipped
on Linux 2026-05-08; its follow-ups were done 2026-12-22 in an overnight batch, by the
agent, on the maintainer's decisions (below). One maintainer play-test is pending
(below).

## What landed (2026-05-08)

- `CMakeLists.txt` and per-subdir CMakeLists swapped from
  `pkg_check_modules(... sdl2/SDL2_sound)` to `sdl3/sdl3-sound` and every
  `PkgConfig::SDL2*` target was renamed to `PkgConfig::SDL3*`.
- `Dockerfile` package list now installs `SDL3 SDL3-devel SDL3_sound SDL3_sound-devel`
  (Fedora 44 ships SDL3 3.4.8 and SDL3_sound).
- All `#include "SDL.h"` etc. were rewritten to the SDL3 paths (`<SDL3/SDL.h>`,
  `<SDL3/SDL_opengl.h>`, `<SDL3_sound/SDL_sound.h>`).
- `nebu/include/base/nebu_system.h` now explicitly pulls in `<stdio.h>` and `<stdlib.h>`
  because SDL3's `<SDL.h>` no longer transitively exposes them; many consumers in
  `src/game/` had relied on the SDL2 behaviour.

### Subsystem-level changes

- **Video** (`nebu/video/video_system.c`):
  - `SDL_CreateWindow` lost its `(x, y)` arguments.
  - `SDL_GL_DeleteContext` → `SDL_GL_DestroyContext`.
  - `SDL_WarpMouseInWindow` takes floats now.
  - Bool-returning `SDL_Init` / `SDL_InitSubSystem` checked with `!` instead of `< 0`.
  - `SystemSetGamma` is now a no-op: SDL3 dropped `SDL_CalculateGammaRamp` and
    `SDL_SetWindowGammaRamp`, and modern compositors don't honour per-window hardware
    gamma anyway.
- **Input** (`nebu/input/input_system.c`):
  - `SDL_NumJoysticks` / `SDL_JoystickOpen(index)` → `SDL_GetJoysticks(&count)`
    returning instance IDs + `SDL_OpenJoystick(instance_id)`.
  - Joystick events now carry `SDL_JoystickID` instance IDs in `event.jaxis.which` /
    `event.jbutton.which`; we keep a small `joystick_ids[MAX_JOY]` table to map instance
    IDs back to a dense 0..N-1 slot the `SYSTEM_JOY_OFFSET` arithmetic still expects.
  - `event.key.keysym.sym` → `event.key.key`. Matching event-type rename `SDL_KEYDOWN` →
    `SDL_EVENT_KEY_DOWN`, etc.
  - `SDL_SetWindowGrab` → `SDL_SetWindowMouseGrab` (bool param).
  - `SDL_ShowCursor(state)` split into `SDL_ShowCursor()` / `SDL_HideCursor()`.
  - Mouse coords (`event.button.x/y`, `event.motion.x/y`) are floats now; we cast back
    to int at the call site.
  - `SDL_PRESSED` / `SDL_RELEASED` are gone; mouse buttons expose `down: bool`. The
    `SYSTEM_MOUSEPRESSED` / `SYSTEM_MOUSERELEASED` macros in `nebu_input_system.h` are
    now plain `1`/`0` literals so callers in `src/game/game.c` keep compiling unchanged.
  - `SDLK_ENTER` is not in SDL3; `SYSTEM_KEY_ENTER` aliases `SDLK_RETURN`.
- **Base** (`nebu/base/system.c`, `nebu/base/surface.c`):
  - `SDL_GetTicks()` returns `Uint64` in SDL3; cast to `unsigned int` at
    `nebu_Time_GetElapsed` to keep the legacy interface.
  - Event-type renames in the main loop's switch.
  - `SDL_CreateRGBSurface(SDL_SWSURFACE, w, h, 24, R/G/B/Amask)` →
    `SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGB24)`.
  - `SDL_FreeSurface` → `SDL_DestroySurface`.
  - **New:** `nebu_System_Shutdown()` calls `SDL_Quit()`. The previous behaviour —
    `nebu_System_Exit()` calling `SDL_Quit()` from inside the main loop's `SDL_QUIT`
    handler — caused a use-after-free on SDL3 because the audio stream and video objects
    were still being destroyed in `exitSubsystems()` afterwards. `SDL_Quit` is now
    deferred to the very end of `exitSubsystems()` in `src/game/init.c`.
- **Audio** (`nebu/audio/*.{cpp,c}`, `src/audio/sound_glue.cpp`):
  - SDL3's `SDL_AudioSpec` is `{format, channels, freq}` — no
    `samples`/`silence`/`size`/`callback`/`userdata` fields. The callback is wired
    through `SDL_OpenAudioDeviceStream` instead.
  - `c_callback` was rewritten as an `SDL_AudioStreamCallback`
    `(userdata, stream, additional_amount, total_amount)`. It chunks the request through
    a stack buffer, runs the existing `Sound::System::Callback` mixer, and feeds the
    result to the stream via `SDL_PutAudioStreamData`.
  - `Audio_Init` opens the device with
    `SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, ...)`. `Audio_Start` /
    `Audio_Quit` use `SDL_ResumeAudioStreamDevice` / `SDL_PauseAudioStreamDevice` /
    `SDL_DestroyAudioStream`. `SDL_OpenAudio` / `SDL_PauseAudio` / `SDL_CloseAudio` were
    removed in SDL3.
  - `AUDIO_S16SYS` → `SDL_AUDIO_S16`.
  - `SDL_MixAudio(dst, src, len, int_volume)` →
    `SDL_MixAudio(dst, src, format, len, float_volume)`. We pass `_volume` (already
    0..1) directly and stop multiplying by the deleted `SDL_MIX_MAXVOLUME`.
  - `SDL_mutex` → `SDL_Mutex`, `SDL_sem` → `SDL_Semaphore`. Function renames:
    `SDL_SemWait/Post/TryWait` → `SDL_WaitSemaphore/SignalSemaphore/TryWaitSemaphore`.
    `SDL_TryWaitSemaphore` returns `true` when it acquires the semaphore (inverted from
    `SDL_SemTryWait`'s 0-success).
- **SDL_sound → SDL3_sound** (`nebu/audio/SourceMusic.cpp`, `SourceSample.cpp`,
  headers):
  - `Sound_AudioInfo` was replaced with `SDL_AudioSpec`. The `_info` member of
    `Sound::System` switched type accordingly; `_info.rate` became `_info.freq`.
  - `Sound_NewSample(SDL_RWops*, ext, info, size)` calls were rewritten to
    `Sound_NewSampleFromFile(filename, spec, size)`, which lets SDL3_sound handle the
    `SDL_IOStream` and extension detection internally. The `_rwops` member was dropped
    from `SourceMusic`.
  - The `#ifndef macintosh` `SDL_LockAudio` / `SDL_UnlockAudio` fallbacks were removed
    (those APIs are gone in SDL3); the semaphore branch is now unconditional.

## Smoke test result

The Fedora 44 container build configures, compiles, links against `libSDL3.so.0` +
`libSDL3_sound.so.0`, and runs:

- The window opens, the GL 4.5 compatibility-profile context comes up via Mesa llvmpipe.
- Texture, font, level, art-pack, and lua loading all complete.
- Music decoder loads `song_revenge_of_cats.it`; some "buffer underrun!" lines print
  during startup while the music decoder fills its buffer, which matches the existing
  pre-port behaviour.
- The menu reaches `StartGame` and the game asks for video reset.
- On exit, the new `nebu_System_Shutdown()` ordering eliminates the previous
  `corrupted size vs. prev_size` heap abort.

The container had no interactive display, so the 30-second AI match was not run; it is
item 1 of the play-test below.

## Follow-ups (2026-12-22)

Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22), and what was done:

1. **`nebu/audio/music_rwop.c` deleted.** It was dead SDL2 code (`SDL_RWops`) that no
   CMakeLists compiled.
2. **macOS split out** as the blocked task `tasks/verify-sdl3-build-on-macos.md`
   (blocked on the maintainer's Mac). It covers whether the SDL2-era sound hack of
   commit `21113968` (an explicit `-lSDL2_sound` in the autotools `configure.ac`) needs
   an equivalent under CMake.
3. **"buffer underrun!" prints** were folded into
   `tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md`, which replaces
   `SourceMusic::Mix`.
4. **AppImage rebuilt and fixed.** `make appimage` built
   `out/gltron-0.71.6-Linux.appimage`; extracted, it held `AppRun`, the desktop file,
   the icon, `usr/bin/gltron` and `usr/share/gltron/{art,data,music,sounds}`, and no
   library at all: no SDL2, but no SDL3, SDL3_image or SDL3_sound either, so it ran only
   on a host with the same SDL3 libraries. The generated cpack script
   (`CMake/Packaging.cmake`) now copies the three SDL3 libraries the binary links (found
   with `file(GET_RUNTIME_DEPENDENCIES)`, copied with their symlink chain, unmodified:
   no patchelf, which is what broke the linuxdeploy attempt recorded in
   `tasks/archive/2026/04/27/appimage-target.md`) into `usr/lib`, and fails the package
   if it does not find exactly those three. `packaging/AppRun` puts `usr/lib` first on
   `LD_LIBRARY_PATH`. Verified in the image: the rebuilt AppImage holds
   `libSDL3.so.0.4.22`, `libSDL3_image.so.0.4.8` and `libSDL3_sound.so.0.2.0` (with
   their soname links), and a headless timedemo run of the extracted `AppRun` exited 0
   with `LD_DEBUG=libs` showing all three loaded from `usr/lib`. The other libraries
   (glibc, OpenGL, GLEW, the decoders SDL3_image and SDL3_sound load) still come from
   the host; the AppImage was not tried on another distribution.
5. **The 30-second AI match** is on the play-test list below.

## Play-test for the maintainer (real display)

1. Start a game with all four players set to Computer (Configure Players), and watch it
   for 30 seconds: the cycles steer, trails and crashes draw, the music and engine
   sounds play, and nothing stalls.
2. Run `out/gltron-0.71.6-Linux.appimage` (after `make appimage`) on the host: the menu
   shows and a game starts.
