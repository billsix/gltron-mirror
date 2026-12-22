#include "base/nebu_png_texture.h"

#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include "base/nebu_debug_memory.h"

#define ERR_PREFIX "[load_png_texture] "

// Loads an image file with SDL3_image as 8-bit RGB (3 channels) or, when the
// file has alpha, RGBA (4 channels), rows stored bottom to top as glTexImage2D
// wants them. Caller frees with unload_png_texture; nullptr on failure.
[[nodiscard]] png_texture* load_png_texture(const char* filename) {
  SDL_Surface* const loaded = IMG_Load(filename);
  if (loaded == nullptr) {
    fprintf(stderr, ERR_PREFIX "can't load %s: %s\n", filename, SDL_GetError());
    return nullptr;
  }
  const bool has_alpha = SDL_ISPIXELFORMAT_ALPHA(loaded->format);
  // byte order R, G, B (, A) in memory, as glTexImage2D reads GL_RGB / GL_RGBA
  SDL_Surface* const converted = SDL_ConvertSurface(
      loaded,
      has_alpha ? SDL_PIXELFORMAT_RGBA32 : SDL_PIXELFORMAT_RGB24);
  SDL_DestroySurface(loaded);
  if (converted == nullptr) {
    fprintf(stderr,
            ERR_PREFIX "can't convert %s: %s\n",
            filename,
            SDL_GetError());
    return nullptr;
  }

  png_texture* const tex = (png_texture*)malloc(sizeof(png_texture));
  tex->width = converted->w;
  tex->height = converted->h;
  tex->channels = has_alpha ? 4 : 3;
  const size_t row_size = (size_t)tex->width * (size_t)tex->channels;
  tex->data = malloc(row_size * (size_t)tex->height);
  for (int row = 0; row < tex->height; row++) {
    memcpy(tex->data + row_size * (size_t)(tex->height - row - 1),
           (const unsigned char*)converted->pixels +
               (size_t)converted->pitch * (size_t)row,
           row_size);
  }
  SDL_DestroySurface(converted);
  return tex;
}

void unload_png_texture(png_texture* tex) {
  free(tex->data);
  free(tex);
}

#define TARGET(X, Y, I) (mip->data + I + mip->channels * (X + Y * mip->width))
#define SOURCE(X, Y, I) \
  (source->data + I + source->channels * (X + Y * source->width))

png_texture* mipmap_png_texture(const png_texture* source,
                                int level,
                                int clamp_u,
                                int clamp_v) {
  int i;
  int x, y;
  int fx, fy;

  if (level != 1) return nullptr;
  png_texture* const mip = (png_texture*)malloc(sizeof(png_texture));
  mip->channels = source->channels;
  fx = (source->width > 1) ? 2 : 1;
  fy = (source->height > 1) ? 2 : 1;

  mip->width = source->width / fx;
  mip->height = source->height / fy;
  mip->data = (unsigned char*)malloc(
      (size_t)(mip->width * mip->height * mip->channels));

  /* simple linear filtering */
  for (i = 0; i < mip->channels; i++) {
    for (y = 0; y < mip->height; y++) {
      for (x = 0; x < mip->width; x++) {
        /*
         *( TARGET(x, y, i) ) = ( *( SOURCE(x * fx, y * fy, i) )  +
         *( SOURCE((x + 1) * fx, (y + 1) * fy, i) ) +
         *( SOURCE((x + 1) * fx, y * fy, i) ) +
         *( SOURCE(x * fx, (y + 1) * fy, i) ) ) / 4;
         */
        int sx, sy, xoff, yoff;
        sx = fx * x;
        sy = fy * y;
        xoff = fx - 1;
        yoff = fy - 1;

        *(mip->data + i + mip->channels * (x + y * mip->width)) =
            (*(source->data + i +
               source->channels * (sx + sy * source->width)) +
             *(source->data + i +
               source->channels * (sx + xoff + sy * source->width)) +
             *(source->data + i +
               source->channels * (sx + xoff + (sy + yoff) * source->width)) +
             *(source->data + i +
               source->channels * (sx + (sy + yoff) * source->width))) /
            4;
      }
    }
  }
  return mip;
}
