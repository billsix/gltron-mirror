/* png-oracle: print what nebu's PNG code decodes, so the libpng build and the
   SDL3_image build can be compared file by file.

   Usage: png-oracle FILE...      one line per file:
                                  "<file> <width> <height> <channels> <fnv1a>"
          png-oracle save DIR     saves an RGB and an RGBA test surface with
                                  nebu_Surface_SavePNG into DIR, loads each back
                                  with load_png_texture and prints the same line

   The hash covers the decoded bytes in nebu's row order (bottom row first).
   Built by png-oracle.sh against either version of nebu/base/png_texture.c and
   nebu/base/surface.c. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base/nebu_png_texture.h"
#include "base/nebu_surface.h"

static uint64_t fnv1a(const unsigned char* data, size_t length) {
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < length; i++) {
    hash ^= data[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

static void describe(const char* path) {
  png_texture* const texture = load_png_texture(path);
  if (texture == nullptr) {
    printf("%s FAILED\n", path);
    return;
  }
  printf("%s %d %d %d %016llx\n",
         path,
         texture->width,
         texture->height,
         texture->channels,
         (unsigned long long)fnv1a(
             texture->data,
             (size_t)(texture->width * texture->height * texture->channels)));
  unload_png_texture(texture);
}

static void save_and_describe(const char* directory, int format) {
  enum { WIDTH = 37, HEIGHT = 23 };
  nebu_Surface* const surface = nebu_Surface_Create(WIDTH, HEIGHT, format);
  const size_t size =
      (size_t)(WIDTH * HEIGHT * nebu_Surface_FormatSize[format]);
  for (size_t i = 0; i < size; i++) surface->data[i] = (unsigned char)(i * 7);
  char path[4096];
  snprintf(path, sizeof path, "%s/save-format-%d.png", directory, format);
  printf("save returned %d\n", nebu_Surface_SavePNG(surface, path));
  nebu_Surface_Free(surface);
  describe(path);
}

int main(int argc, char* argv[]) {
  if (argc == 3 && strcmp(argv[1], "save") == 0) {
    save_and_describe(argv[2], NEBU_SURFACE_FMT_RGB);
    save_and_describe(argv[2], NEBU_SURFACE_FMT_RGBA);
    return 0;
  }
  for (int i = 1; i < argc; i++) describe(argv[i]);
  return 0;
}
