# Container template conformance

**Completed:** 2026-12-21, on branch `template-conformance-2026-12-21` (fleet check,
William Emerison Six <billsix@gmail.com>: "go ahead with the fleet conformance check").

**Source:** github.com/billsix/runClaudeInContainer
`tasks/review/2026/12/21/fleet-template-conformance.md`, findings 3 and 8.

## What was done

- `entrypoint/01-install-base.sh` no longer passes `--skip-unavailable`; its header
  comment now says a missing package fails the install.
- The Makefile names the mount path once, `REPO_MOUNT = /gltron`, used by the mount and
  by `shell-exec`.

## Verification

`make image` built on Fedora 45 with the flag gone, and its sanitizer gate passed
(`[ubsan] PASS`, `[asan] PASS`). `make -n shell-exec CMD=true` still mounts the
repository at `/gltron/` and `cd`s there.
