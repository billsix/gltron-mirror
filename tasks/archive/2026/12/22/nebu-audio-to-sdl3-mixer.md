# Replace nebu's audio mixer with SDL3_mixer

**Completed:** 2026-12-22 (go-ahead and decisions: William Emerison Six
<billsix@gmail.com>, 2026-12-22, overnight batch), on branch `nebu-audio-sdl3-mixer`.

**Source:** step 3 of `tasks/archive/2026/12/22/nebu-replace-with-sdl3.md`; the research
in `tasks/reference/nebu-replacements.md` ("audio").

## Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22)

1. Check the Fedora 45 `SDL3_mixer` package now: version, and whether it plays the `.it`
   tracker music.
2. Record today's sound as a reference with SDL's `disk` audio driver: the timedemo and
   a game started from the menu (music, effects, engine pitch and panning), as WAV files
   plus a note on how to play them. They serve the listen-test, and
   `tasks/verify-handmademath-audio-pitch.md`.
3. Do the port on its own branch, `nebu-audio-sdl3-mixer`, compared numerically against
   the step-2 recordings. If SDL3_mixer cannot play the `.it` music, stop at the
   findings and record them.
4. The "buffer underrun!" prints (folded in from
   `tasks/archive/2026/12/22/sdl3-port.md`): the port makes sure they are gone; no
   separate fix to the old mixer.
5. Archive without the listen-test; the maintainer will raise an audio problem if he
   hears one. (This replaced the earlier plan to hold the task for a listen-test before
   the merge.)

## What was done

- **The package.** Fedora 45 ships `SDL3_mixer` 3.2.6 (updates repository) built against
  `libxmp` 4.7.4. `MIX_GetAudioDecoder` listed WAV, VORBIS, OPUS, FLAC, FLUIDSYNTH,
  WAVPACK, GME, XMP, VOC, AIFF, AU, MPG123, SINEWAVE and RAW; the XMP decoder plays the
  `.it` songs in `music/`, so the port went ahead.

- **The recordings.** `tasks/reference/audio/` holds four clips, 4 seconds each, 16-bit
  stereo at 22050 Hz, 353 KB each (1.4 MB in all):

  - `nebu-mixer-timedemo.wav` and `nebu-mixer-game.wav`: the nebu mixer, before the
    port;
  - `sdl3-mixer-timedemo.wav` and `sdl3-mixer-game.wav`: SDL3_mixer, after it.

  The timedemo clip runs from 0.25 s into the timedemo; the game clip from 8 s after
  launch, about 2 s into a game started from the menu (Return, Return, space), engines
  and music together. How they were made and how to play them is in
  `tasks/reference/nebu-replacements.md` ("audio").

- **The port** (`src/audio/sound_glue.cpp`, behind the unchanged `audio.h` interface):
  one `MIX_Mixer` on the default playback device (S16 stereo at 22050 Hz, the nebu
  mixer's format); a music track; a looping engine track per player; a recognizer track;
  four crash tracks. The nebu `Source3D` model moved over as `source_Modifiers`: the
  same panning from the listener's direction, the same `pow(distance, 1.8)` fall-off
  against 1000, the same Doppler ratio with the speed of sound 50 clamped to 0.5–1.5,
  and the first player's boost (volume × 1.2) and speed (pitch × speed / `speed`
  setting). `Audio_Idle` applies it each frame with `MIX_SetTrackGain`,
  `MIX_SetTrackStereo` (left = (1 − pan)/2, right = (1 + pan)/2, as nebu's `fxPan`) and
  `MIX_SetTrackFrequencyRatio`. A track below 0.1 volume gets gain 0, as nebu skipped
  mixing it.

- **Removed:** the seven `nebu/audio/*.cpp` files, `nebu/include/Nebu_audio.h` and the
  eight `nebu/include/audio/nebu_Sound*.h`/`nebu_Source*.h` headers. `nebu_audio` is now
  `audio_system.c` alone (`nebu_Audio_Init`). SDL3_sound left the build
  (`CMakeLists.txt`, `src/CMakeLists.txt`, `src/audio/CMakeLists.txt`), the image
  (`entrypoint/01-install-base.sh` installs `SDL3_mixer` and `SDL3_mixer-devel`), the
  AppImage (`CMake/Packaging.cmake` expects SDL3, SDL3_image and SDL3_mixer;
  `packaging/AppRun`) and the docs (`INSTALL`, `README`, `CLAUDE.md`).

## Behaviour changes

- **Music level.** libxmp renders the `.it` songs 1.63 times (4.2 dB) louder and
  brighter than SDL3_sound did (spectral centroid of the menu music 1255 Hz before, 1793
  Hz after: libxmp interpolates differently). The music track's gain is scaled by 0.614
  (`MUSIC_GAIN_MATCH`) so the music sits against the effects where it did; the
  brightness is the decoder's and was left.
- **Crash sounds** are limited to four at once (one per player; there are four players).
- **Playing with music off** pauses the song and resumes it where it was, instead of
  muting a song that kept running.
- **Kept on purpose:** the effects-volume slider changes only the crash sound. The nebu
  `Source3D` never read its sample's volume, so the engines and the recognizer ignored
  the slider; the port keeps that so the game sounds the same, and says so at
  `Audio_SetFxVolume`. Making the slider govern all effects is a one-line change if
  wanted.
- The "buffer underrun!" prints are gone: SDL3_mixer feeds the device itself.

## Verification

Recordings with the disk driver (`SDL_AUDIO_DRIVER=disk`, `SDL_AUDIO_DISK_OUTPUT_FILE`),
compared by `tasks/adhoc/nebu-audio-to-sdl3-mixer/compare_recordings.py` (removed at
archive, in the git history; RMS per channel, left/right balance, half-second RMS
spread, spectral centroid, correlation of the 100-band log spectra between 50 Hz and 10
kHz). The same scene never lines up sample for sample (the frame timing differs per
run), so it compares measures, not waveforms.

| Scene | RMS L / R, nebu | RMS L / R, SDL3_mixer | Centroid (Hz) | Spectrum correlation |
| -- | -- | -- | -- | -- |
| timedemo, 4 s, music and engines | 1400 / 1549 | 1376 / 1500 | 2389 / 2411 | 0.995 |
| game, menu music only, 5 s | 947 / 1050 | 971 / 1027 | 1255 / 1793 | 0.982 |
| game, music and engines, 12 s | 1940 / 1836 | 2065 / 1937 | 2068 / 2477 | 0.996 |
| game, effects only (music off), 13 s | 1437 / 1461 | 1551 / 1556 | 2120 / 2010 | 0.997 |

Two nebu recordings of the same timedemo correlate at 0.999, the run-to-run floor. No
clipped samples in any recording. "buffer underrun!": 14 in the nebu timedemo log, 4 in
the nebu game log, 0 in every SDL3_mixer log. "clamping fShift" (the Doppler clamp)
printed in none of them.

Gates. The project's image at the time had SDL3_sound, not SDL3_mixer, so each run below
installed `SDL3_mixer-devel` into the throwaway `make shell-exec` container first.

- gcc and clang, Debug and Release, at the `-Werror` gate: all four clean, 0 warnings.
- The Dockerfile's build steps (configure with `/usr/local`, build, install, ctest,
  `tools/sanitizer-gate.sh`): ctest 1 of 1, sanitizer gate ALL PASS (UBSan-trap and
  ASan, the timedemo and a menu-started game). A nested `make image` of this branch
  (tagged `gltron-audio`) was queued but did not get the shared build lock that night,
  so the `entrypoint/01-install-base.sh` package swap was not exercised by
  `podman build`; `SDL3_mixer` and `SDL3_mixer-devel` installed by name from the Fedora
  45 repositories.
- The menu walk and rc test (`tasks/adhoc/replace-nebu-and-lua-with-c/`): both exited 0,
  all 34 screens matched the maintainer's image (up to 5,878 differing pixels, the
  pulsing highlight and backdrop; 116,872 in the running game), the rc test's seven
  settings all ok. The nebu build printed "buffer underrun!" 191 times over the walk;
  this one printed it 0 times.
- The AppImage (the Makefile's `appimage` recipe): it bundles `libSDL3.so.0.4.22`,
  `libSDL3_image.so.0.4.8` and `libSDL3_mixer.so.0.2.6` with their soname links, and a
  headless timedemo of the extracted `AppRun` exited 0 with all three loaded from
  `usr/lib`. libxmp, like the image decoders, comes from the host, as before.

## What a listen would check

Not done (decision 5); for the maintainer if he hears a problem. Play the `nebu-mixer-*`
and `sdl3-mixer-*` clips side by side, then a real game:

- the music: the same level against the engines; libxmp's brighter rendering;
- the engines: the pitch rising with speed, the jump when boosting, the Doppler sweep as
  a cycle passes, left/right panning as cycles move across the view;
- the recognizer's sound when it flies over;
- crash sounds, several at once;
- the music and effects switches and the music-volume slider; next/previous song in the
  sound menu; a song ending and the next one starting.

## Follow-ups

- `tasks/verify-handmademath-audio-pitch.md` points at the recordings; the pitch math it
  asks about now lives in `source_Modifiers`.
- Sandbox: `SDL3_mixer-devel` (and `SDL3_image-devel`) are not in the sandbox base
  lists; the port was built in the project's container instead.
