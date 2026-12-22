#!/usr/bin/env bash
#
# menu-walk.sh -- drive an installed gltron through its menus headless and
# take a screen dump at the end of each key sequence, so two builds (the Lua
# one and the C one) can be compared picture by picture.
#
# Usage (in the gltron image, from the repo root):
#   bash tasks/adhoc/replace-nebu-and-lua-with-c/menu-walk.sh PREFIX OUTDIR
# PREFIX is a `cmake --install` prefix (bin/gltron, share/gltron); OUTDIR gets
# one <case>.ppm and <case>.log per case, and <case>.rc when the case quits.
#
# Each case starts gltron afresh under Xvfb with an empty HOME (default
# settings), presses the case's keys with xkey, dumps the screen, and kills
# the game; the "quit" cases leave through the menu so the settings file is
# written, and "reload" starts again on the file "quit-changed" wrote.
# With OLD_RC set, the "old-rc" cases start on a copy of that file.

set -uo pipefail

prefix="$(realpath "$1")"
out="$(mkdir -p "$2" && realpath "$2")"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
xkey="${out}/xkey"
cc -o "${xkey}" "${here}/../../../tools/xkey.c" -lX11 /usr/lib64/libXtst.so.6 || exit 1

display="${WALK_DISPLAY:-:77}"
Xvfb "${display}" -screen 0 1024x768x24 >/dev/null 2>&1 &
xvfb_pid=$!
sleep 2
export DISPLAY="${display}" LIBGL_ALWAYS_SOFTWARE=1 SDL_VIDEODRIVER=x11 \
  SDL_AUDIODRIVER=dummy

status=0

# run_case NAME KEEP_HOME KEY... : KEEP_HOME is a directory to reuse as HOME,
# or "-" for a fresh one. The keys are xkey keysym names; "quit" as the last
# key waits for gltron to exit by itself instead of killing it.
run_case() {
  local name="$1" keep="$2"
  shift 2
  local home
  if [ "${keep}" = "-" ]; then
    home="$(mktemp -d)"
  else
    home="${keep}"
  fi
  HOME="${home}" "${prefix}/bin/gltron" >"${out}/${name}.log" 2>&1 &
  local pid=$!
  sleep 6
  local keys=("$@") wait_exit=0
  if [ "${#keys[@]}" -gt 0 ] && [ "${keys[-1]}" = "quit" ]; then
    wait_exit=1
    unset 'keys[-1]'
  fi
  if [ "${#keys[@]}" -gt 0 ]; then
    "${xkey}" 512 384 "${keys[@]}" || status=1
  fi
  sleep 1
  "${xkey}" shot "${out}/${name}.ppm"
  if [ "${wait_exit}" -eq 1 ]; then
    # the credits screen waits for a key
    sleep 1
    "${xkey}" 512 384 space
    sleep 2
  fi
  if kill -0 "${pid}" 2>/dev/null; then
    kill "${pid}"
    wait "${pid}" 2>/dev/null
    echo "${name}: killed" >>"${out}/summary.txt"
  else
    wait "${pid}"
    echo "${name}: exited $?" >>"${out}/summary.txt"
  fi
  [ -f "${home}/.gltronrc" ] && cp "${home}/.gltronrc" "${out}/${name}.rc"
  echo "${home}" >"${out}/${name}.home"
}

: >"${out}/summary.txt"
run_case root -
run_case game - Return
run_case rules - Return Down Down Return
run_case rules-cycled - Return Down Down Return \
  Right Down Right Down Right Down Right Down Right Down Right Down Right
run_case rules-left - Return Down Down Return \
  Left Down Left Down Left Down Left Down Left Down Left Down Left
run_case play - Return Down Down Down Return
run_case play-cycled - Return Down Down Down Return \
  Right Down Right Down Right Down Right
run_case players - Return Down Down Down Down Return
run_case players-cycled - Return Down Down Down Down Return \
  Right Down Right Right Down Left Down Return
run_case video - Down Return
run_case video-slid - Down Return Down Down Right Down Right Down Up
run_case video-left - Down Return Down Down Left Down Left
run_case hud - Down Return Return
run_case hud-cycled - Down Return Return \
  Right Down Right Down Right Down Right Down Right Down Right
run_case details - Down Return Down Return
run_case details-cycled - Down Return Down Return \
  Right Down Right Down Right Down Right Down Right Down Right Down Right
run_case audio - Down Down Return
run_case audio-slid - Down Down Return \
  Right Down Right Down Right Down Right Down Right Down Right
run_case controls - Down Down Down Return
run_case controls-cycled - Down Down Down Return \
  Down Down Right Down Right Down Right
run_case keys - Down Down Down Return Return
run_case keys-p1 - Down Down Down Return Return Return
run_case keys-p4 - Down Down Down Return Return Up Return
run_case keys-rebind - Down Down Down Return Return Return Return z
run_case joystick - Down Down Down Return Down Return
run_case joystick-slid - Down Down Down Return Down Return Right Right Left \
  Left Left
run_case up-wrap - Up
run_case escape-sub - Return Escape
run_case start - Return Return
run_case start-running - Return Return space
run_case start-escape - Return Return space Escape
run_case quit-default - Up Return quit
run_case quit-changed - Return Down Down Return Right Down Down Down Right \
  Escape Up Return quit
quit_home="$(cat "${out}/quit-changed.home")"
run_case reload "${quit_home}" Return Down Down Return
# OLD_RC: a settings file the Lua build wrote, loaded by the build under test
if [ -n "${OLD_RC:-}" ]; then
  old_home="$(mktemp -d)"
  cp "${OLD_RC}" "${old_home}/.gltronrc"
  run_case old-rc "${old_home}" Return Down Down Return
  old_home="$(mktemp -d)"
  cp "${OLD_RC}" "${old_home}/.gltronrc"
  run_case old-rc-video "${old_home}" Down Return
fi

kill "${xvfb_pid}"
cat "${out}/summary.txt"
exit "${status}"
