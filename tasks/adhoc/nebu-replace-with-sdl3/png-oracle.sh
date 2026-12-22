#!/usr/bin/env bash
#
# png-oracle.sh -- compare what the libpng and the SDL3_image versions of nebu's
# PNG code decode and save, for every PNG in art/.
#
# Usage (in the gltron image, from the repo root, with SDL3_image-devel and
# libpng-devel installed):
#   bash tasks/adhoc/nebu-replace-with-sdl3/png-oracle.sh OLD_DIR OUT_DIR
# OLD_DIR holds the libpng png_texture.c and surface.c (on the host:
#   git show <rev>:nebu/base/png_texture.c > OLD_DIR/png_texture.c, same for
#   surface.c); the SDL3_image versions are the ones in nebu/base/. OUT_DIR gets
# old.txt and new.txt; the script exits nonzero when they differ.

set -uo pipefail

old_dir="$(realpath "$1")"
out="$(mkdir -p "$2" && realpath "$2")"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "${here}/../../.." && pwd)"
cflags=(-std=gnu23 -I "${root}/nebu/include")

cc "${cflags[@]}" -o "${out}/old" "${here}/png-oracle.c" \
  "${old_dir}/png_texture.c" "${old_dir}/surface.c" \
  $(pkg-config --cflags --libs libpng sdl3) || exit 1
cc "${cflags[@]}" -o "${out}/new" "${here}/png-oracle.c" \
  "${root}/nebu/base/png_texture.c" "${root}/nebu/base/surface.c" \
  $(pkg-config --cflags --libs sdl3-image sdl3) || exit 1

mkdir -p "${out}/old-saved" "${out}/new-saved"
cd "${root}" || exit 1
{ "${out}/old" art/*/*.png; "${out}/old" save "${out}/old-saved"; } \
  | sed "s|${out}/old-saved|SAVED|" >"${out}/old.txt" 2>/dev/null
{ "${out}/new" art/*/*.png; "${out}/new" save "${out}/new-saved"; } \
  | sed "s|${out}/new-saved|SAVED|" >"${out}/new.txt" 2>/dev/null
# the files the SDL3_image build saved, read back by the libpng build
"${out}/old" "${out}/new-saved"/*.png | sed "s|${out}/new-saved|SAVED|" \
  >"${out}/cross.txt" 2>/dev/null
"${out}/old" "${out}/old-saved"/*.png | sed "s|${out}/old-saved|SAVED|" \
  >"${out}/old-reread.txt" 2>/dev/null
wc -l "${out}/old.txt" "${out}/new.txt"
status=0
diff "${out}/old.txt" "${out}/new.txt" || status=1
diff "${out}/old-reread.txt" "${out}/cross.txt" || status=1
[ "${status}" -eq 0 ] && echo "png-oracle: identical"
exit "${status}"
