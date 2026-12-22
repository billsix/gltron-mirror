# A comment above every regular expression

**Completed:** 2026-12-22, on branch `regex-comments-2026-12-22` (William Emerison Six
<billsix@gmail.com>, 2026-12-22: approved the fan-out,
`tasks/archive/2026/12/22/comment-above-every-regex-fan-out.md` in
github.com/billsix/runClaudeInContainer).

## What was done

Every regular expression in this repository's own code got a plain-words comment above
it, per "A regular expression gets a comment above it" in
github.com/billsix/runClaudeInContainer `tasks/reference/code-style-conventions.md`.
`tasks/adhoc/comment-above-every-regex/discover.sh` (the fan-out's discovery script,
plus `--extended-regexp` and the C, JavaScript and Emacs Lisp idioms) listed 5 sites in
`data/regex-sites.txt`; 4 comments were added. The script and its list were removed when
this task was archived; they are in the work commit.

- `Makefile`: the `help` target's `grep --extended-regexp` (which lists each target with
  a `## description` comment) got its comment above `.PHONY: help`, outside the recipe.
- `tasks/adhoc/c-modernization-sweep/discover.sh`: the four pipelines (seven patterns)
  that sort compiler warnings into the first-party list, the count by class and the
  count by file got one comment each; the old one-line "first-party only" comment was
  rewritten into the first of them.
- Excluded beyond the fan-out's standing exclusions: `third_party/` (never edited).

## Verification

`make help` still prints the target list. `bash -n` passes on the changed script;
shellcheck reports one warning, SC2164 on its unguarded `cd "$ROOT"`, which the
unchanged file on `master` reports too (left alone: not a regular expression).
