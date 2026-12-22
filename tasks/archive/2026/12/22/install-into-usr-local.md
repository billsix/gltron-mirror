# Install the image-built gltron into /usr/local (bin on PATH), not /bldInstall

**Completed:** 2026-12-22 (William Emerison Six <billsix@gmail.com>), by the agent in an
overnight batch. Asked for by William Emerison Six <billsix@gmail.com>, 2026-09-23,
while giving smc the same layout: "I want the same thing for smc, but in /usr/local/bin,
actually, make a task in gltron to do the same if it installs somewhere else".

## What was done

- `Dockerfile`: the image-time build configures `/bld` with
  `-DCMAKE_INSTALL_PREFIX=/usr/local` (it was `/bldInstall`), so the binary is
  `/usr/local/bin/gltron`, on `PATH` in any shell in the image, and the data is
  `/usr/local/share/gltron` (`CMakeLists.txt` derives `GLTRON_DATA_DIR` from
  `CMAKE_INSTALL_FULL_DATADIR`, so nothing else changed). A comment above the `RUN` says
  why the two prefixes differ.
- `README` (the `make image` line) and `CLAUDE.md` (the container paragraph) say where
  each build installs.
- Nothing else named `/bldInstall`; the sanitizer gate installs into its own prefix, and
  the regression harnesses under `tasks/adhoc/replace-nebu-and-lua-with-c/` take the
  prefix as an argument.

## Decision (William Emerison Six <billsix@gmail.com>, 2026-12-22)

The image installs into `/usr/local`. The dev build from the mounted tree (`make shell`,
`make build`) keeps its in-tree prefix `/gltron/bld/install`, so the image's tested
`gltron` stays on `PATH` and a working-copy build never shadows it.

## Verification

The Dockerfile's build steps (configure with `/usr/local`, build, install, ctest, then
`tools/sanitizer-gate.sh`) ran through `make shell-exec` on the final tree of the batch,
in an image built earlier the same night from this branch (tagged `gltron-overnight`,
the maintainer's `gltron` image untouched). A full nested `make image` of the final tree
was queued but did not get the shared build lock that night (other projects' builds held
it), so the Dockerfile change itself was not exercised by `podman build`. ctest passed
(1 of 1) and the sanitizer gate printed ALL PASS (UBSan-trap and ASan, the timedemo and
a menu-started game); after the install `command -v gltron` printed
`/usr/local/bin/gltron` and `/usr/local/share/gltron` held `art data music sounds`.
