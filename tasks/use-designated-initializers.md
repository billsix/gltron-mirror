# Name the fields in every struct initializer

**Done:** 2026-12-23. Requested by William Emerison Six <billsix@gmail.com>, 2026-12-22.

Every positional struct and union initializer in `src/` and `nebu/`
(`{SYSTEM_JOY_LEFT, "joy0 left"}`) became a designated one
(`{.key = ..., .name = ...}`), as github.com/billsix/runClaudeInContainer
`tasks/reference/c-coding-standard.md`, "Structs, constants, and the preprocessor",
requires. Many had come from the port of the Lua data to C
(`tasks/archive/2026/12/21/replace-nebu-and-lua-with-c.md`). The checker had reported
447 rows on 374 lines in 17 files; it now reports none.

## How

- `tools/c_designated_init_check.py` is a byte-identical copy of the shared checker in
  runClaudeInContainer `tasks/reference/`. `make image` runs it after the build and
  fails on a positional initializer.
- `tasks/adhoc/use-designated-initializers/name_the_fields.py` (removed when this task
  was archived) rewrote the 16 C files. It took the field names and the element
  positions from clang's AST, so nothing was guessed from the text. A second run changed
  nothing.
- clang-format then laid the rows out. Longer rows, such as the texture tables in
  `src/game/globals.c`, now take one line for each field.

## Decisions

- **Every field is named, small structs included** (`vec3`, `level_point`, `hud_color`),
  and no exception went into the checker (William Emerison Six <billsix@gmail.com>,
  2026-12-22). Arrays stay positional.
- HandmadeMath's vector types are a union around an anonymous struct, so `{{0, 0, 1}}`
  became `{.X = 0, .Y = 0, .Z = 1}`.
- `src/audio/sound_glue.cpp` has one site. The project's C++ is C++17, which lacks the
  syntax, so the site is accepted with a comment that says so.

## Verification

- All 66 object files were byte-identical to a build of the commit before the change
  (clang, Release, same flags).
- `make image` passed with its defaults: the build, the test, the new check, and the
  UBSan and ASan runs.
