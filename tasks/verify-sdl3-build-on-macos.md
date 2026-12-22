# Verify the SDL3 build on macOS

**Status:** blocked

**Priority:** 7

**Difficulty:** 3

**Blocked on:** the maintainer's Mac; the sandbox has no macOS toolchain.

**Recheck:** ask the maintainer (William Emerison Six <billsix@gmail.com>) whether he
has built and run gltron on his Mac since the SDL3 port; done when he reports the result
of the steps below.

**Source:** decision 2 of `tasks/archive/2026/12/22/sdl3-port.md` (William Emerison Six
<billsix@gmail.com>, 2026-12-22).

## BLUF

gltron last built and ran on macOS under SDL2 and autotools (commit `21113968`, "opengl
on macos, working, but a hack with sdl2 sound"). Since then the build moved to CMake and
the game to SDL3, SDL3_mixer and SDL3_image, and nobody has built it on a Mac. Done
means the maintainer has built and run the current tree on his Mac, and any fix it
needed is committed (or written up here).

## Context

- The SDL2-era hack lives in `configure.ac` in commit `21113968`: `configure` linked
  `-lSDL2_sound` explicitly and used the `OpenGL` framework on `darwin*`. The autotools
  build is gone; `CMakeLists.txt` now finds SDL3, SDL3_mixer and SDL3_image through
  `pkg_check_modules(... IMPORTED_TARGET ...)` and OpenGL through CMake's `FindOpenGL`,
  which picks the framework on macOS. Whether the SDL3_mixer link still needs an
  explicit library on macOS is what the run shows.
- `INSTALL` lists the dependencies; on Homebrew they are `sdl3`, `sdl3_image`,
  `sdl3_mixer` (it must be built with libxmp, which decodes the `.it` music), `glew`,
  `pkg-config`, `cmake`, `ninja`.
- The C is `-std=gnu23` (`CMAKE_C_STANDARD 23`): Apple clang must accept `nullptr` and
  the standard attributes (Apple clang 15 / Xcode 15 or later); see
  `tasks/archive/2026/12/22/c23-port-investigation.md` for the compiler baseline.

## Steps for the maintainer

1. `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build`
2. Run `build/src/gltron` (or install and run): the menu shows, music plays, a game
   starts, the engine sound follows the cycles.
3. Report any configure, compile, link or run failure; the agent turns it into a fix.
