# Container template conformance: --skip-unavailable and REPO_MOUNT

**Status:** in progress (fleet check, William Emerison Six <billsix@gmail.com>,
2026-12-21: "go ahead with the fleet conformance check")

**Priority:** 4

**Difficulty:** 1

**Source:** github.com/billsix/runClaudeInContainer
`tasks/review/2026/12/21/fleet-template-conformance.md`, findings 3 and 8.

## BLUF

`entrypoint/01-install-base.sh` passes `--skip-unavailable` (and a comment explains it),
which hides a renamed package; the Makefile spells the mount `/gltron` instead of a
`REPO_MOUNT` variable. Done means both fixed and the image builds (with its sanitizer
gate).

## Open questions

None.
