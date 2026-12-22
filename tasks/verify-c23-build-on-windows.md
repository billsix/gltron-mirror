# Verify (or write down) the Windows build under C23

**Status:** proposed — needs go-ahead

**Priority:** 8

**Difficulty:** 4

**Created:** 2026-12-22, by the agent, as the follow-on of
`tasks/archive/2026/12/22/c23-port-investigation.md` ("Toolchain and compatibility").

## BLUF

The README says gltron runs on Windows, but the tree documents no Windows build, and
since 2026-10-17 the C is C23 (`nullptr`, standard attributes, `bool` and
`static_assert` keywords, `{}` initializers). MSVC's C compiler does not implement all
of that, so the Windows build needs MinGW-w64 GCC 13+ or LLVM clang 16+. Done means a
documented Windows build (in `INSTALL`) that the maintainer has run, or the README's
Windows claim corrected.

## Context

- Compiler baseline: GCC 13+ / Clang 16+ (decision 2 of the C23 investigation).
- Dependencies: SDL3, SDL3_image, SDL3_mixer (with libxmp), GLEW, zlib (`INSTALL`);
  MSYS2 packages them for MinGW-w64 (`mingw-w64-ucrt-x86_64-sdl3` and friends; check the
  names).
- `CMakeLists.txt` uses `pkg_check_modules` for the SDL3 libraries, which MSYS2's
  pkg-config supports; a Visual Studio build would need `find_package` configs instead.
- The repository holds a Windows icon resource (commit `f1e79db`, "added icon/rc for
  windows exe"); check whether `CMakeLists.txt` still builds it.

## Open questions

1. Which Windows build does the maintainer use, if any: MSYS2 (MinGW-w64 GCC or clang),
   Visual Studio with clang-cl, or none (then correct the README)?

## Plan

1. With the answer to question 1, write the build steps into `INSTALL`.
2. The maintainer runs them on a Windows machine; fix what breaks.
