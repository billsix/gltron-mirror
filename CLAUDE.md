# gltron

A 3D lightcycle game from 1999 (Andreas Umbach), written in C against **fixed-function
OpenGL**. The owner of this fork (Bill Six, billsix@gmail.com) maintains it as an
**educational vehicle for explaining graphics concepts** — the fixed-function pipeline
is the point. **Do not replace it with shaders or introduce a modern renderer
abstraction unless explicitly asked.**

## Status

- Migrated from SDL 1.2 → SDL2 → **SDL3** on this fork.
- Runs on **Linux** and **Windows**. macOS builds and runs as of `21113968`, with a
  known hack around SDL2 sound (see commit message). The macOS path has not been
  re-tested on SDL3 yet (`tasks/verify-sdl3-build-on-macos.md`).
- Audio uses **SDL3_mixer** (`src/audio/sound_glue.cpp`); PNG textures and screenshots
  use **SDL3_image**.
- No scripting language: the menus, HUD, main loop, levels, art-pack settings and the
  `~/.gltronrc` reader/writer are C (Lua was removed; see
  `tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md`).
- Build system: **CMake ≥ 3.21** (Ninja recommended). See `INSTALL` for the full dep
  list and option flags. Out-of-tree only.
- A Fedora-based **podman** dev container is provided (`Makefile`, `Dockerfile`);
  `make image` builds the image and compiles gltron at image-build time, installing it
  into `/usr/local` (`gltron` is on `PATH` in the image), `make shell` drops into a
  shell, `make build` re-runs the CMake build against the mounted source tree (writes to
  `./bld/`, installs into `./bld/install`), and `make format` clang-formats the C/C++
  (in the image if built, else on the host). `make help` lists all targets. Under
  `USE_EMACS=1` the image holds only the Emacs binary
  (`entrypoint/03-install-emacs.sh`); `make shell` mounts the vendored
  `entrypoint/dotfiles/.emacs.d/`, and `init.el` byte-compiles its `elpa/` on Emacs's
  first start. (Renamed from `Makefile.docker` onto the fleet Makefile/Dockerfile
  contract 2026-10-17.) clangd reads `bld/compile_commands.json` (named by the committed
  `.clangd`); `make shell` configures `bld` for `/gltron` when it is missing, was
  configured elsewhere, or has no database. `clang-tidy` and `clang-format` are
  configured (`.clang-tidy`, `.clang-format`: Google style plus one argument per line
  when a call does not fit). `third_party/` is never formatted
  (`third_party/HandmadeMath/.clang-format` holds `DisableFormat: true`).
- **Sanitizer gate** at image-build time: `make image` (`RUN_SANITIZERS=1`, the default;
  `RUN_SANITIZERS=0` skips) also compiles gltron under **UBSan-trap** and **ASan** and
  runs it headless (Xvfb + Mesa llvmpipe), failing the image on any UB or memory error:
  once in timedemo mode (which `GLTRON_TIMEDEMO=1` in the environment selects), and once
  as a game started from the menu (keys pressed by `tools/xkey.c` through XTEST), which
  reaches the sound-source removal timedemo never does. Needs `USE_GRAPHICS=1`. Script:
  `tools/sanitizer-gate.sh`; headless-GL recipe + rationale in
  `tasks/archive/2026/10/17/add-sanitizer-gate.md`.

## Layout

- `src/game/` — game logic: engine, AI (`computer.c`, `computer_utilities.c`), events,
  camera, GUI and its menu tree (`menus.c`), levels (`level_data.c`, generated).
- `src/video/`, `src/audio/`, `src/input/`, `src/configuration/` (settings store,
  defaults and the rc file), `src/filesystem/` — subsystem code.
- `src/include/` — public headers; game data structs live in
  `src/include/game/game_data.h`.
- `nebu/` — small in-tree engine library (Nebu); what could replace each module:
  `tasks/reference/nebu-replacements.md`.
- (vendored deps fully removed; lib3ds was dropped as dead code, Lua replaced by C)
- `data/`, `art/`, `music/`, `sounds/` — assets. The levels are C tables in
  `src/game/level_data.c`, converted once from the old `levels/*.lua`; the C is the
  source now.
- `tools/` — dev/build helper scripts (asset/texture/font conversion: `crash-tex.pl`,
  `font-tex.pl`, `artpack-conversion/`), the sanitizer gate and its key presser
  `xkey.c`.
- **Struct initializers name every field** (`{.x = 0.4f, .y = 0.4f}`), small structs
  included; arrays stay positional. `make image` fails on a positional one:
  `tools/c_designated_init_check.py`, a byte-identical copy of
  github.com/billsix/runClaudeInContainer `tasks/reference/c_designated_init_check.py`.
  `src/audio/sound_glue.cpp` is C++17, which lacks the syntax, so its one site is
  accepted in a comment.

## Runtime config

User config is stored at `~/.gltronrc` (the `RC_NAME` macro), one `name = value` line a
setting (`src/configuration/settings.c`); the reader also takes the
`settings.name = value` lines older, Lua-written files hold. Some setups also leave a
`~/.gltron` directory. Deleting these is the standard "reset to defaults" trick.

## Tasks / plans (in-flight)

Active work lives under `tasks/` and completed work is moved to
`tasks/archive/<YYYY>/<MM>/<DD>/` so it survives across Claude sessions.

**Reference docs:** `tasks/reference/camera-and-observer-pipeline.md` (added 2026-08-27)
— the per-frame camera dispatch + the post-round observer/recognizer switch; read it
before the camera code (it grounds `post-round-camera-bug.md`).
`tasks/reference/window-size-and-display.md` (added 2026-12-11) — the resizable window,
fullscreen keys, the one resize path, and how the 3D views, split screen, HUD and menu
backdrop follow the viewport. Note: the `modernization-survey` was reconciled + archived
2026-08-27 (its deletions were already executed).

Active:

- [Promote static analysis to a fatal gate](tasks/lint-fatal-gate.md) — **proposed,
  needs go-ahead**; drive the advisory clang-tidy/Cppcheck findings to an enforced gate,
  the static-analysis counterpart to the compiler `-Werror` gate the modernization sweep
  landed. First decision: which checks to enforce vs disable (teaching-artifact churn
  risk).
- [Verify the Windows build under C23](tasks/verify-c23-build-on-windows.md) —
  **proposed, needs go-ahead**; document a MinGW-w64 GCC 13+ / clang 16+ build or
  correct the README's Windows claim (one open question: which Windows build).
- [OpenGL fixed-function → 3.3 core profile port](tasks/opengl-core-profile-port.md) —
  **not started**, surface at session start and ask Bill before beginning.
- [Verify the SDL3 build on macOS](tasks/verify-sdl3-build-on-macos.md) — **blocked** on
  the maintainer's Mac: build and run the SDL3/CMake tree there, including whether the
  SDL2-era sound hack of `21113968` needs an equivalent.
- [Post-round camera bug](tasks/post-round-camera-bug.md) — **fix applied (staged),
  runtime-unconfirmed**; root cause was glance-state (`bIsGlancing`) leaking into the
  observer camera on a crash-while-glancing. Runtime confirmation is tracked in
  [Verify post-round camera fix](tasks/verify-post-round-camera-fix.md) (reported
  2026-05-08, diagnosed/fixed 2026-08-03).
- [Verify HandmadeMath audio pitch](tasks/verify-handmademath-audio-pitch.md) —
  **blocked** on Bill's host listen-test of the SourceEngine pitch effect (the Phase-2
  `Vector3 *` → `HMM_DotV3` rewrite).

Completed — one-line pointers; the full post-mortems (rationale, phases, rejected
alternatives, deletions) live in the archived task docs:

- Container build cleanup — `tasks/archive/2026/08/25/container-build-cleanup.md`
- AI freezes on second round — `tasks/archive/2026/04/27/ai-freezes-on-second-round.md`
- Autotools → CMake port — `tasks/archive/2026/04/27/cmake-port.md`
- AppImage build target (host-dependent) — `tasks/archive/2026/04/27/appimage-target.md`
- SDL window architecture cleanup —
  `tasks/archive/2026/05/10/sdl-window-architecture.md`
- Replace nebu math with HandmadeMath (all 5 phases) —
  `tasks/archive/2026/05/10/handmademath-port.md` (its one live follow-up is split into
  `tasks/verify-handmademath-audio-pitch.md`)
- Modernization survey — `tasks/archive/2026/08/27/modernization-survey.md`
- ASan + UBSan(trap) sanitizer gate — `tasks/archive/2026/10/17/add-sanitizer-gate.md`
- Behavior-preserving C modernization sweep (C23 pin, `-Werror` warning gate clean under
  clang+gcc, 493→0 first-party warnings; nullptr/attributes; no third_party edits) —
  `tasks/archive/2026/10/17/c-modernization-sweep.md` (follow-up:
  `tasks/lint-fatal-gate.md`)
- Standardize the container build + Emacs C support (`Makefile.docker`→`Makefile` on the
  fleet contract, portable `make format`, Emacs clangd/eglot +
  `make update-emacs-packages` + vendored `elpa/`) —
  `tasks/archive/2026/10/17/standardize-build-and-emacs.md` (one maintainer GUI check
  pending: clangd-in-emacs)
- Emacs packages not installed or compiled in the Dockerfile (binary-only
  `03-install-emacs.sh`, run-time compile of the vendored `elpa/`) —
  `tasks/archive/2026/11/08/emacs-packages-not-built-in-dockerfile.md`
- Latent bugs from the C sweep (Bug 1: `scripting_CopyStringResult` buffer overflow; Bug
  2: `crashTestPlayers` always-0 → gameplay fix, Option A) —
  `tasks/archive/2026/10/17/latent-bugs-from-c-sweep.md` (one maintainer visual check
  pending: a round looks right)
- Display follows the window size; runtime fullscreen (resolution setting removed,
  anchored HUD) — `tasks/archive/2026/12/11/display-modes-aspect-ratio.md` (one
  maintainer real-display check pending: resize, F11, the desktop's fullscreen)
- Lua removed: menus, main loop, HUD, levels, art packs and the `~/.gltronrc`
  reader/writer in C — `tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md` (a
  maintainer play-test list on a real display is pending)
- SDL2 → SDL3 port (2026-05-08), its follow-ups 2026-12-22 (dead `music_rwop.c` deleted,
  the AppImage bundles the SDL3 libraries) — `tasks/archive/2026/12/22/sdl3-port.md` (a
  maintainer play-test pending: a 30-second AI match, the AppImage on the host)
- Two bugs found in the Lua removal: the sound system's alloc-dealloc mismatch fixed,
  the sanitizer gate also runs a menu-started game, gcc and clang Release build —
  `tasks/archive/2026/12/22/fix-two-bugs-found-in-lua-removal.md` (one maintainer
  play-test pending)
- nebu's PNG load/save on SDL3_image (libpng gone) and filesystem platform code on SDL3
  — `tasks/archive/2026/12/22/nebu-replace-with-sdl3.md` (its audio step is
  `tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md`; a maintainer play-test
  pending)
- The image installs gltron into `/usr/local` (on `PATH`) —
  `tasks/archive/2026/12/22/install-into-usr-local.md`
- Top-level `const` on the 4 file-scope pointer tables and 41 never-repointed locals;
  the finder is `tools/check_toplevel_const.py` (advisory, not a gate) —
  `tasks/archive/2026/12/22/toplevel-const-pointers.md`
- C23 adoption, clarity then safety then modernization (`bool` returns, `static_assert`
  table sizes, `[[nodiscard]]` on owning returns, the `displayMessage` `va_list` fix,
  `{}` initializers; GCC 13+ / Clang 16+) — the decision record is
  `tasks/archive/2026/12/22/c23-port-investigation.md` (follow-up:
  `tasks/verify-c23-build-on-windows.md`)
- Naming and scope rules applied to C, C++ and bash (192 survey leads, three locals
  inlined, the rest left with reasons) —
  `tasks/archive/2026/12/22/apply-naming-and-scope-rules-per-language.md`
- nebu's audio mixer replaced by SDL3_mixer (gltron's own panning, fall-off and Doppler
  kept; SDL3_sound gone; reference recordings in `tasks/reference/audio/`) —
  `tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md` (archived without a
  listen-test; what one would check is listed there)

When starting a new task, add a one-line entry under "Active" here pointing at a
`tasks/<slug>.md` file, and keep the task file updated with status, approach, and open
questions so the next session can pick it up cold. When a task is complete, move its
file to `tasks/archive/<YYYY>/<MM>/<DD>/` and move its entry to the "Completed" list.

## Conventions

- **C23** (`CMAKE_C_STANDARD 23`, extensions on → `gnu23`; bumped from C11 by the
  behaviour-preserving modernization sweep 2026-10-17). 2-space indent, formatted with
  the project `.clang-format`. Builds clean under both clang and gcc.
- **Warning gate (enforced).** `gltron_warnings` applies the raised first-party warning
  set
  (`-Wall -Wextra -Wpedantic -Wshadow -Wvla -Wwrite-strings -Wformat=2 -Wsign-conversion`,
  plus C-only and clang-only extras) with `-Werror`, **on by default**
  (`-DGLTRON_WARN=OFF` for a quiet build; `-DGLTRON_WERROR=OFF` to downgrade to
  warnings). Scoped to first-party code only — vendored/system headers come in as
  `SYSTEM` includes. Deliberately **not** `-Wconversion` (dropped int→float) and
  `-Wno-unused-parameter` (callback signatures). A new warning in code you touch is
  yours to fix at the source.
- **Static analysis is advisory, not a gate.** `tools/lint.sh` runs clang-tidy
  (bug-finding checks) + Cppcheck over first-party sources and always exits 0 — the
  project `.clang-tidy` produces thousands of `readability-*` style findings on this
  deliberately-old code, so it is NOT fatal. The compiler `-Werror` gate above is the
  enforced tier-(a).
- **Error strategy: `assert(0)` / `assert(cond)` for unreachable/invariant failures**
  (e.g. `src/filesystem/path.c`), and a returned `NULL`/`nullptr` with the owner
  contract stated for allocators (e.g. `getPossiblePath` = caller frees, nullptr on
  failure). This is gltron's chosen convention — don't replace the `assert`s with
  another scheme.
- Don't add new abstractions or "modernize" code as drive-by cleanup — the codebase is
  intentionally a teaching artifact. Match the surrounding style.
- Prefer minimal, surgical fixes over refactors. If you spot something worth cleaning
  up, mention it rather than doing it.
