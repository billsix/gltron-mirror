# Investigate porting gltron from C11 to C23

**Completed:** 2026-12-22 (William Emerison Six <billsix@gmail.com>), by the agent in an
overnight batch. Created 2026-06-13. This doc is gltron's C23 decision record: which C23
features the code uses, where, and which it does not, with the reason.

**Related:** `tasks/archive/2026/10/17/c-modernization-sweep.md` pinned
`CMAKE_C_STANDARD 23` (`gnu23` with extensions) and adopted `nullptr` and the standard
attributes (its Phase 4); this task did the rest of the survey.

## Decisions (William Emerison Six <billsix@gmail.com>, 2026-12-22)

1. **Clarity first, then safety, then modernization**, each its own commit, so each
   focus can be reviewed on its own. A feature is adopted only where it makes the code
   easier to read or catches a real bug; a new spelling of the same thing (`typeof`,
   digit separators, `_BitInt`) is not adopted for its own sake.
2. **Compiler baseline: GCC 13+ and Clang 16+** (the versions that accept `nullptr`), in
   the Fedora image on Linux. What the pin means for Windows and macOS is written up
   (below), not worked around.
3. **`#embed`: no.** Shaders and assets stay loaded at run time (art packs switch at run
   time, `#embed` needs GCC 15 / Clang 19, and inlined binary data reads badly in a
   teaching codebase).

## What was done (three commits)

1. **Clarity** (`C23 clarity: the three yes/no functions return bool`):
   `isFullscreenKey` (`nebu/base/system.c`), `nebu_FS_Test` (`nebu/filesystem/`) and
   `isSetting` (`src/configuration/settings.c`) return `bool` (a keyword in C23) instead
   of `int` 1/0. Callers test them in an `if`, unchanged.
2. **Safety** (`C23 safety: static_assert table sizes, [[nodiscard]] owners, ...`):
   - `static_assert` (a keyword in C23) ties three tables to their counts:
     `game_fx_names` to `NUM_GAME_FX` (`src/audio/sound.c`), `lc_lod_names` to `LC_LOD`
     (`src/game/globals.c`), and `callbackList` to `N_CALLBACKS`
     (`src/game/switchCallbacks.c`; the array lost its explicit size so a short list no
     longer pads with a null pointer that `setCallback` would dereference).
   - `[[nodiscard]]` on every function that returns memory the caller frees: `getPath`,
     `nebu_FS_GetPath`, `readDirectoryContents`, `load_png_texture` (both headers that
     declare it) and `getNextFilename`; `getPossiblePath` already had it. No caller
     ignored a result.
   - **A real bug, fixed:** `displayMessage` (`nebu/video/console.c`) passed one
     `va_list` to every destination it was asked for, which is undefined behaviour after
     the first; the timedemo's `TO_STDERR | TO_CONSOLE` FPS message hit it on every run.
     It also formatted the console line with `vsprintf` into a 60-byte buffer, and never
     called `va_end`. Each destination now formats from a `va_copy`, the console line
     uses `vsnprintf` (a longer message is cut to 59 characters instead of overflowing),
     and `va_end` is called. This is C99, not C23; the survey's look at the safety items
     found it.
3. **Modernization** (`C23 modernization: {} zero-initialization, ...`):
   - Whole-object zeroing uses the empty initializer instead of `memset` with a `sizeof`
     the reader has to match to the type: the new settings entry (`settings.c`), the
     level mesh (`src/video/level.c`), nebu's default callbacks (`nebu/base/system.c`),
     and `game_CreatePlayers`' `Game2`, which became `(Game2){.mode = GAME_SINGLE}` in
     place of a `memset`, a "TODO: proper member initialization" and an assignment.
     `<string.h>` left the three files that no longer use it.
   - `gpTokenHUD`'s nine hand-counted zeros became `{}`.
   - `<stdbool.h>` left `nebu/video/console.c` (the only file that included it).
   - `INSTALL` and `README` say C23, GCC 13+ / Clang 16+ (they said C11).

clang-format ran on the changed C files by name after each step.

## The survey: every C23 feature, and the decision here

| Feature | Decision | Where, or why not |
| -- | -- | -- |
| `nullptr` | adopted 2026-10-17 | the modernization sweep |
| `[[fallthrough]]`, `[[maybe_unused]]`, `[[noreturn]]` | adopted 2026-10-17 | the modernization sweep |
| `[[nodiscard]]` | adopted | owner-returning functions (above) |
| `[[deprecated]]` | no | nothing is deprecated |
| `bool`/`true`/`false` keywords | adopted | the three predicates; `<stdbool.h>` dropped |
| `static_assert` keyword | adopted | the three table/count pairs |
| `{}` empty initializer | adopted | where it replaces a `memset` or a hand-counted zero list; an existing `{0}` was not respelled |
| `constexpr` objects | no | the `#define` counts and sizes work as constant expressions already; respelling them is churn |
| `auto`, `typeof` | no | a new spelling; the declared types are short and carry meaning |
| enums with a fixed underlying type | no | no enum is stored in a wire or file format |
| `unreachable()` | no | `assert(0)` is gltron's stated convention (`CLAUDE.md`, "Error strategy"), and it fails loudly where `unreachable()` would be undefined behaviour |
| binary literals, digit separators | no | no constant reads better in binary; no long literals |
| `#elifdef` / `#elifndef` | no | no `#elif defined` in the tree |
| `#embed` | no | decision 3 |
| `_BitInt(N)` | no | no odd-width integers |
| `memset_explicit` | no | no secrets to scrub |

## Toolchain and compatibility

- **Linux (the Fedora 45 image):** GCC 16.2.1 and Clang 23.1.8. gcc and clang, Debug and
  Release, build clean at the `-Werror` gate after each of the three commits, with
  HandmadeMath, SDL3, SDL3_image, SDL3_sound and GLEW headers included under `gnu23`.
- **Baseline GCC 13+ / Clang 16+** is from the feature tables, not from a build with
  those versions: GCC 13 and Clang 16 are the first releases with C `nullptr`, which the
  code has used since 2026-10-17; the other features used here are as old or older.
- **macOS:** Apple clang from Xcode 15 (LLVM 16 based) or later should accept the code;
  not built. The Mac build is `tasks/verify-sdl3-build-on-macos.md` (blocked on the
  maintainer's Mac).
- **Windows:** the README says gltron runs on Windows, but the tree documents no Windows
  build. MSVC's C compiler does not implement all of C23 (as of this writing it lacks C
  `nullptr`; unverified here), so a Windows build needs MinGW-w64 GCC 13+ or LLVM clang
  16+ (for example through MSYS2). Follow-on: `tasks/verify-c23-build-on-windows.md`
  (proposed).

## Pedagogy

None of the changes touches the rendering code, the fixed-function GL calls, or the
order a reader follows the game loop in. The `bool` returns and `static_assert`s read as
plain statements of intent; no C23 idiom here needs explaining to a reader of the
graphics code.

## Verification

After each commit: gcc and clang, Debug and Release, `-Werror` clean (0 warnings). After
the three, the Dockerfile's build steps (configure with `/usr/local`, build, install,
ctest, then `tools/sanitizer-gate.sh`) ran through `make shell-exec` on the final tree
of the batch, in an image built earlier the same night from this branch (tagged
`gltron-overnight`, the maintainer's `gltron` image untouched). A full nested
`make image` of the final tree was queued but did not get the shared build lock that
night (other projects' builds held it), so the Dockerfile change itself was not
exercised by `podman build`. ctest passed and the sanitizer gate printed ALL PASS
(UBSan-trap and ASan, the timedemo and a menu-started game). The menu walk and rc test
(`tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh`, `rc-test.sh`) on a build of the
final tree, against the maintainer's `gltron` image: both exited 0, all 34 screens
matched by `shots.py` (0 to 5,154 differing pixels, the pulsing menu highlight and the
animated backdrop; 122,928 in the running-game case, the same scene a few frames apart),
and the rc test found the same seven saved settings.
