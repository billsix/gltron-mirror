# What could replace each part of nebu

**Stamp:** written 2026-12-21 by the agent for William Emerison Six <billsix@gmail.com>,
from a read of `nebu/` at the commit that added this doc and the library documentation
cited per section. Re-check the cited pages before acting on a version-specific claim.

## Summary

`nebu/` is the original author's (Andreas Umbach) in-tree engine library: about 3,700
lines of C and C++ in six static libraries (`nebu_base`, `nebu_video`, `nebu_audio`,
`nebu_input`, `nebu_filesystem`, and `nebu_scripting` until the Lua removal in
`tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md`). Its math half was already
replaced by HandmadeMath (`third_party/HandmadeMath`,
`tasks/archive/2026/05/10/handmademath-port.md`). Most of what remains is a thin layer
over SDL3, so the standard replacement for most modules is SDL3 itself or one of its
satellite libraries. PNG loading and saving and the filesystem platform code were
replaced on 2026-12-22 (`tasks/archive/2026/12/22/nebu-replace-with-sdl3.md`), and the
audio mixer by SDL3_mixer the same day
(`tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md`). None of the replacements below
touches the fixed-function OpenGL drawing, which stays as it is.

| Module | What it is | Replacement | Recommendation |
| -- | -- | -- | -- |
| base: PNG (`png_texture.c`, `surface.c`) | PNG load/save, BMP save | SDL3_image (`IMG_Load`, `IMG_SavePNG`) | Done 2026-12-22 |
| base: random (`random.c`) | Park-Miller LCG, seed 42 | `SDL_rand`/`SDL_srand`/`SDL_randf` | Keep (sequence changes AI and spawns) |
| base: list, permutation (`util.c`) | singly linked list | a plain array; stb_ds | Keep |
| base: geometry (`nebu_geom.c`) | 2D segment/box helpers | HandmadeMath has no segment or box types | Keep |
| base: system (`system.c`) | callback main loop, timing | SDL3 event loop + `SDL_GetTicks` (already used inside) | Keep |
| video: window/context (`video_system.c`) | SDL3 window + GL context | already SDL3 | Keep |
| video: font (`font.c`) | `.ftx` texture fonts | stb_truetype (baked atlas), stb_easy_font | Keep for now |
| video: 2d, mesh, pixels, utility | textured quads, vertex arrays | none needed (fixed-function GL) | Keep |
| video: console (`console.c`) | HUD message ring buffer | none needed | Keep |
| audio (`*.cpp`, `audio_system.c`) | C++ mixer over SDL3 audio + SDL3_sound | SDL3_mixer 3.x (`MIX_Track`, per-track gain, stereo gains, frequency ratio) | Done 2026-12-22; `audio_system.c` kept |
| input (`input_system.c`, `system_keynames.c`) | SDL3 key/mouse/joystick + key names | `SDL_GetKeyName`, SDL gamepad API | Keep the layer; key names could move |
| filesystem (`filesystem.c`, `directory.c`, `file_io.c`) | search paths, directory listing, chdir to install dir | `SDL_GetBasePath`, `SDL_EnumerateDirectory`, `SDL_CreateDirectory`; PhysicsFS for archives | Platform files done 2026-12-22; search paths kept |
| scripting (`scripting.c`) | Lua C API wrapper | removed with Lua (C code) | Gone |

## Module by module

### base

- **PNG loading and saving** (`nebu/base/png_texture.c`, `nebu/base/surface.c`), done
  2026-12-22: SDL3_image code (it was libpng code) that loads the textures
  (`src/video/load_texture.c`) and the 2D surfaces, and saves screenshots as PNG or BMP
  (`src/video/screenshot.c`). SDL3_image's `IMG_Load` returns an `SDL_Surface` from PNG
  (libpng or a built-in decoder) and `IMG_SavePNG` writes one
  (https://wiki.libsdl.org/SDL3_image/IMG_SavePNG,
  https://wiki.libsdl.org/SDL3_image/QuickReference); SDL3 itself has `SDL_SaveBMP`.
  stb_image and stb_image_write (public domain or MIT, one header each,
  https://github.com/nothings/stb) do the same with no library to install. As done:
  `png_texture` and `nebu_Surface` stayed (the loader converts the `SDL_Surface` to
  RGB24 or RGBA32 and copies the rows bottom to top), so the texture upload code is the
  same `glTexImage2D` calls; libpng left the build. zlib stays: `src/video/model.c` and
  `material.c` read gzipped models with `gzopen`. The libpng and SDL3_image loaders
  decode all 96 PNGs under `art/` to identical bytes. Unlike the libpng loader, the
  SDL3_image one also accepts grey, palette and 16-bit PNGs (converted to 8-bit RGB or
  RGBA); every shipped PNG is 8-bit RGB or RGBA.
- **Random numbers** (`nebu/base/random.c`): the "minimal standard" LCG (A = 48271),
  seed 42, used by `src/game/engine.c` and `src/game/timedemo.c` (spawn order, AI). SDL3
  has `SDL_srand`, `SDL_rand` and `SDL_randf`
  (https://manpages.debian.org/trixie/libsdl3-doc/SDL_randf.3.en.html). What changes:
  the sequence, so timedemo runs and seeded spawns differ from today's. Recommendation:
  keep; it is 28 lines and its determinism is a feature.
- **Lists and permutation** (`nebu/base/util.c`): a linked list used for directory
  listings and resources. stb_ds (https://github.com/nothings/stb) or plain arrays could
  replace it; the gain is small. Keep.
- **Geometry** (`nebu/base/nebu_geom.c`): segment intersection and bounding boxes for
  collision and the AI (`src/game/computer*.c`, `src/game/event.c`). HandmadeMath
  supplies the vectors already; it has no segment or box helpers. Keep.
- **System loop and timing** (`nebu/base/system.c`): the callback-set main loop
  (`nebu_System_MainLoop`, `nebu_System_ExitLoop`) every game state uses, built on SDL3
  events and `SDL_GetTicks`. SDL3's own main-callback model (`SDL_AppIterate`) could
  host it, but would restructure every state. Keep.

### video

- **Window and context** (`nebu/video/video_system.c`): already SDL3
  (`SDL_CreateWindow`, `SDL_GL_CreateContext`, fullscreen). Nothing to replace.
- **Fonts** (`nebu/video/font.c`): loads the `.ftx` bitmap fonts in `data/` (a texture
  per 128 glyphs) and draws text as textured quads with fixed-function GL; used by the
  menu, HUD and credits. stb_truetype bakes a TrueType font into a texture atlas that is
  drawn the same way with `glBegin(GL_QUADS)`; stb_easy_font draws text as untextured
  quads (https://github.com/nothings/stb, https://wikis.khronos.org/opengl/Fonts). What
  changes: the font files (a `.ttf` instead of `.ftx` + PNGs) and the glyph metrics, so
  every menu and HUD layout would need a real-display check. Recommendation: keep until
  there is a reason to change the look.
- **2D images, meshes, pixel scaling, raster helpers** (`2d.c`, `mesh.c`, `pixels.c`,
  `video_utility.c`): the fixed-function drawing itself. Out of scope by the project
  rule; keep.
- **Console** (`nebu/video/console.c`): the ring buffer of HUD messages ("Player 1
  crashed"), in C since the Lua removal. Keep.

### audio

The nebu mixer (`nebu/audio/*.cpp`: a `System` of `Source`s feeding an
`SDL_AudioStream`, SDL3_sound decoding the `.it` music and `.wav` effects) was replaced
by SDL3_mixer 3.x on 2026-12-22
(`tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md`). What remains of nebu's audio
is `nebu_Audio_Init` (`nebu/audio/audio_system.c`). `src/audio/sound_glue.cpp` owns one
`MIX_Mixer` and its tracks and keeps gltron's own 3D model (`source_Modifiers`: panning,
distance fall-off, Doppler pitch), applied per frame with `MIX_SetTrackGain`,
`MIX_SetTrackStereo` and `MIX_SetTrackFrequencyRatio`. `MIX_SetTrack3DPosition` was not
used: it has no pitch shift, and its fall-off differs from the one the game has always
had. Fedora 45's SDL3_mixer 3.2.6 decodes the `.it` songs through libxmp; another
platform's build needs libxmp too.

**Reference recordings.** `tasks/reference/audio/` holds 4-second clips (16-bit stereo,
22050 Hz) of the timedemo and of a game started from the menu, made with the nebu mixer
(`nebu-mixer-*.wav`) and with SDL3_mixer (`sdl3-mixer-*.wav`). Play one with any audio
player, e.g. `aplay tasks/reference/audio/nebu-mixer-game.wav` (ALSA),
`pw-play tasks/reference/audio/nebu-mixer-game.wav` (PipeWire) or
`afplay tasks/reference/audio/nebu-mixer-game.wav` (macOS). They were recorded headless
with SDL's disk driver: run gltron with `SDL_AUDIO_DRIVER=disk`,
`SDL_AUDIO_DISK_OUTPUT_FILE=<file>.raw`, `SDL_AUDIO_CHANNELS=2`, `SDL_AUDIO_FORMAT=S16`
and `SDL_AUDIO_FREQUENCY=44100` (the driver writes raw S16LE stereo at 44100 Hz), then
`sox -t raw -r 44100 -e signed -b 16 -c 2 <file>.raw -r 22050 <clip>.wav trim <start> 4`.

### input

`nebu/input/input_system.c` turns SDL3 key, mouse and joystick events into the game's
key codes (SDL 1.2-era numbers kept for the saved key bindings) and `system_keynames.c`
names them for the key menu. SDL3 has `SDL_GetKeyName`
(https://wiki.libsdl.org/SDL3/SDL_GetKeyName) and the gamepad API. What changes: moving
to SDL keycodes would change the numbers stored in `~/.gltronrc` (`keys[1].left = 97`),
so old settings files would need a translation. Recommendation: keep the layer; the key
names could come from `SDL_GetKeyName` behind the same function.

### filesystem

`nebu/filesystem/` keeps tagged search paths (`nebu_FS_SetupPath`, `nebu_FS_GetPath`:
the art pack directory, then `art/default`), lists directories, changes to the install
directory at start (`goto_installpath`), and wraps `FILE*` (`file_io.c`, used by the
font loader). SDL3 covers the platform parts: `SDL_GetBasePath` (the application's
data), `SDL_GetPrefPath` (a writable per-user directory), `SDL_EnumerateDirectory` and
`SDL_GlobDirectory`, `SDL_GetPathInfo`, `SDL_CreateDirectory`
(https://wiki.libsdl.org/SDL3/CategoryFilesystem). PhysicsFS (zlib licence,
https://github.com/icculus/physfs) adds a search path over directories and zip archives
with one write directory, which fits art packs if they were ever shipped zipped. Done
2026-12-22: `nebu/filesystem/directory.c` lists directories with
`SDL_EnumerateDirectory` (the same order as `readdir`), creates them with
`SDL_CreateDirectory`, and `goto_installpath` (only a `LOCAL_DATA` build calls it)
changes to `SDL_GetBasePath()`; `findpath.c` (Loki's `$PATH` search) and the unbuilt
Win32 and classic Mac OS files are gone. The search-path code stays. The settings file
stays `~/.gltronrc`: `SDL_GetPrefPath` would move it to a per-user application
directory, a visible change for users that would need a migration. PhysicsFS only if
archives become a goal.

### scripting

`nebu/scripting/scripting.c` wrapped the Lua C API. It and every script were removed in
favour of C (`tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md`); nothing
replaces it.

## Order, if the replacements are done

Each is its own task, one module at a time, game playable after each, with a
real-display play-test (the lesson of github.com/billsix/smc
`tasks/archive/2026/11/07/smc-manager-classes-to-std-containers.md`):

1. filesystem directory listing → SDL3 (done 2026-12-22);
2. PNG load/save → SDL3_image (done 2026-12-22);
3. audio → SDL3_mixer (done 2026-12-22);
4. fonts → stb_truetype only if the look should change.
