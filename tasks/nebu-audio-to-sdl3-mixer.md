# Replace nebu's audio mixer with SDL3_mixer

**Status:** in progress (go-ahead for the parts that need no listen-test: William
Emerison Six <billsix@gmail.com>, 2026-12-22, overnight batch); the merge waits on the
listen-test

**Priority:** 8

**Difficulty:** 6

**Blocked on:** the maintainer's listen-test of today's sound (the pitch and panning of
the engine and recognizer sounds), on a real machine with audio.

**Recheck:** ask the maintainer (William Emerison Six <billsix@gmail.com>) whether he
has run the listen-test and what the engine pitch effect should sound like;
`tasks/verify-handmademath-audio-pitch.md` waits on the same kind of check.

**Source:** step 3 of `tasks/archive/2026/12/22/nebu-replace-with-sdl3.md` (steps 1 and
2, PNG and filesystem, were done there; this step was held back by its decision 1,
William Emerison Six <billsix@gmail.com>, 2026-12-22); the research in
`tasks/reference/nebu-replacements.md` ("audio").

## BLUF

Replace `nebu/audio/*.cpp` (a small C++ mixer over an `SDL_AudioStream`, with SDL3_sound
decoding the `.it` music and `.wav` effects) with SDL3_mixer 3.x, behind the existing
`src/audio/sound_glue.cpp` interface. Done means the game sounds the same on a real
machine (music, effects, volume sliders, song next/previous, the engine and recognizer
sounds' panning and pitch), the image builds and the sanitizer gate passes.

## Context

- `CLAUDE.md`: fixed-function GL is the point; minimal, surgical changes; the `-Werror`
  gate; the image-time sanitizer gate, which now also runs a game started from the menu
  (it reaches the sound sources' removal).
- What SDL3_mixer offers and lacks: `tasks/reference/nebu-replacements.md` ("audio"). It
  has `MIX_SetTrack3DPosition` for distance and panning, but nothing like the
  Doppler-style pitch shift in `Source3D`/`SourceEngine`, which would become a per-track
  frequency ratio set every frame. Whether it plays the `.it` tracker files depends on
  the installed decoders; check in the image first (`dnf info SDL3_mixer`, then load
  `music/*.it`).
- Regression harnesses: `tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh` (menu
  screens, sliders, starting a game) and the sanitizer gate (`tools/sanitizer-gate.sh`).
  Neither hears anything: the listen-test is the real check.

## Plan

1. Once the listen-test is in, record what "correct" sounds like in this task.
2. Check the Fedora 45 package (`SDL3_mixer`, `SDL3_mixer-devel`) and its `.it` support.
3. Replace the mixer behind `sound_glue.cpp`, one commit; SDL3_sound leaves the build if
   nothing else uses it.
4. Maintainer listen-test against the recorded description.

## Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22)

1. Check the Fedora 45 `SDL3_mixer` package now: version, and whether it plays the `.it`
   tracker music.
2. Record today's sound as a reference with SDL's `disk` audio driver: the timedemo and
   a game started from the menu (music, effects, engine pitch and panning), as WAV files
   plus a note on how to play them. They serve the listen-test, and
   `tasks/verify-handmademath-audio-pitch.md`.
3. Do the port on its own branch, `nebu-audio-sdl3-mixer`, compared numerically against
   the step-2 recordings; the maintainer's listen-test is the sign-off before merging,
   not a prerequisite. If SDL3_mixer cannot play the `.it` music, stop at the findings
   and record them.
4. The "buffer underrun!" prints (folded in from
   `tasks/archive/2026/12/22/sdl3-port.md`): the port makes sure they are gone; no
   separate fix to the old mixer.
