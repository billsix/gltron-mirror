#!/usr/bin/env bash
#
# rc-test.sh -- check that a settings file the Lua build wrote loads in the C
# build, that a change made in the menu is saved, and that the saved file
# loads again.
#
# Usage (in the gltron image, from the repo root):
#   bash tasks/adhoc/replace-nebu-and-lua-with-c/rc-test.sh PREFIX OUTDIR
# PREFIX is a `cmake --install` prefix of the C build. OUTDIR gets
# first.ppm/.log (Game Rules, read from the Lua-written file), saved.rc (the
# file the C build wrote after Booster was toggled on), second.ppm/.log
# (Game Rules, read from saved.rc) and a check line per expected setting.

set -uo pipefail

[ $# -eq 2 ] || { echo "usage: rc-test.sh PREFIX OUTDIR" >&2; exit 2; }
prefix="$(realpath "$1")"
out="$(mkdir -p "$2" && realpath "$2")"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
xkey="${out}/xkey"
cc -o "${xkey}" "${here}/../../../tools/xkey.c" -lX11 /usr/lib64/libXtst.so.6 || exit 1

display="${WALK_DISPLAY:-:73}"
Xvfb "${display}" -screen 0 1024x768x24 >/dev/null 2>&1 &
xvfb_pid=$!
export DISPLAY="${display}" LIBGL_ALWAYS_SOFTWARE=1 SDL_VIDEODRIVER=x11
export SDL_AUDIODRIVER=dummy
sleep 2

home="$(mktemp -d)"
cp "${here}/old-lua.gltronrc" "${home}/.gltronrc"

# session 1: open Game Rules, toggle Booster (off in the old file), back
# out to the main menu, quit through the menu so the file is written
HOME="${home}" "${prefix}/bin/gltron" >"${out}/first.log" 2>&1 &
pid=$!
sleep 6
"${xkey}" 512 384 Return Down Down Return
sleep 1
"${xkey}" shot "${out}/first.ppm"
"${xkey}" 512 384 Right Escape Escape Up Return
sleep 2
"${xkey}" 512 384 space
sleep 2
if kill -0 "${pid}" 2>/dev/null; then
  echo "session 1 did not quit"
  kill "${pid}"
fi
cp "${home}/.gltronrc" "${out}/saved.rc"

# session 2: Game Rules again, from the file session 1 wrote
HOME="${home}" "${prefix}/bin/gltron" >"${out}/second.log" 2>&1 &
pid=$!
sleep 6
"${xkey}" 512 384 Return Down Down Return
sleep 1
"${xkey}" shot "${out}/second.ppm"
kill "${pid}"
kill "${xvfb_pid}"

status=0
for line in 'booster_on = 1' 'speed = 12' 'show_fps = 1' \
  'current_level = "tri"' 'version = 0.71399998664856' \
  'keys[1].left = 97' 'save_completed = 1'; do
  if grep -qxF "${line}" "${out}/saved.rc"; then
    echo "ok: ${line}"
  else
    echo "MISSING: ${line}"
    status=1
  fi
done
exit "${status}"
