#include "base/nebu_surface.h"
#include "base/nebu_png_texture.h"

#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include "base/nebu_debug_memory.h"

int nebu_Surface_FormatSize[] = {0, 3, 4, 1};

nebu_Surface* nebu_Surface_Create(int width, int height, int format) {
  nebu_Surface* const pSurface = (nebu_Surface*)malloc(sizeof(nebu_Surface));
  pSurface->w = width;
  pSurface->h = height;
  pSurface->format = format;
  pSurface->data =
      malloc((size_t)(width * height * nebu_Surface_FormatSize[format]));
  return pSurface;
}

void nebu_Surface_Free(nebu_Surface* pSurface) {
  free(pSurface->data);
  free(pSurface);
}

nebu_Surface* nebu_Surface_LoadPNG(const char* filename) {
  /* use old code to load texture, do format conversion */
  /* TODO: clean this up, throw away old format */

  png_texture* const pTex = load_png_texture(filename);
  if (!pTex) return nullptr;

  nebu_Surface* const pSurface = (nebu_Surface*)malloc(sizeof(nebu_Surface));
  pSurface->w = pTex->width;
  pSurface->h = pTex->height;
  switch (pTex->channels) {
    case 1:
      pSurface->format = NEBU_SURFACE_FMT_ALPHA;
      break;
    case 3:
      pSurface->format = NEBU_SURFACE_FMT_RGB;
      break;
    case 4:
      pSurface->format = NEBU_SURFACE_FMT_RGBA;
      break;
    default:
      pSurface->format = NEBU_SURFACE_FMT_UNKNOWN;
      break;
  }
  pSurface->data = pTex->data;
  free(pTex);
  return pSurface;
}

int nebu_Surface_SaveBMP(const nebu_Surface* pSurface, const char* filename) {
  int x, y;

  x = pSurface->w;
  y = pSurface->h;
  const unsigned char* const pixels = (unsigned char*)pSurface->data;

  {
    int i;

    SDL_Surface* const temp = SDL_CreateSurface(x, y, SDL_PIXELFORMAT_RGB24);

    if (temp == nullptr) return -1;

    for (i = 0; i < y; i++)
      memcpy(((char*)temp->pixels) + temp->pitch * i,
             pixels + 3 * x * (y - i - 1),
             (size_t)(x * 3));

    SDL_SaveBMP(temp, filename);
    SDL_DestroySurface(temp);
  }
  return 0;
}

// Writes the surface (rows stored bottom to top) to filename as an 8-bit PNG
// with SDL3_image: RGB, RGBA, or for an alpha-only surface a grey palette.
// Returns 0, or -1 on failure.
int nebu_Surface_SavePNG(const nebu_Surface* pSurface, const char* filename) {
  SDL_PixelFormat format = SDL_PIXELFORMAT_UNKNOWN;
  switch (pSurface->format) {
    case NEBU_SURFACE_FMT_RGB:
      format = SDL_PIXELFORMAT_RGB24;
      break;
    case NEBU_SURFACE_FMT_RGBA:
      format = SDL_PIXELFORMAT_RGBA32;
      break;
    case NEBU_SURFACE_FMT_ALPHA:
      format = SDL_PIXELFORMAT_INDEX8;
      break;
    default:
      fprintf(stderr, "[savepng] unsupported format\n");
      return -1;
  }

  SDL_Surface* const temp = SDL_CreateSurface(pSurface->w, pSurface->h, format);
  if (temp == nullptr) return -1;
  if (format == SDL_PIXELFORMAT_INDEX8) {
    SDL_Palette* const palette = SDL_CreateSurfacePalette(temp);
    if (palette == nullptr) {
      SDL_DestroySurface(temp);
      return -1;
    }
    for (int i = 0; i < palette->ncolors; i++) {
      palette->colors[i] =
          (SDL_Color){.r = (Uint8)i, .g = (Uint8)i, .b = (Uint8)i, .a = 255};
    }
  }

  const size_t row_size =
      (size_t)pSurface->w * (size_t)nebu_Surface_FormatSize[pSurface->format];
  for (int row = 0; row < pSurface->h; row++) {
    memcpy((unsigned char*)temp->pixels + (size_t)temp->pitch * (size_t)row,
           pSurface->data + row_size * (size_t)(pSurface->h - row - 1),
           row_size);
  }

  const bool saved = IMG_SavePNG(temp, filename);
  SDL_DestroySurface(temp);
  if (!saved) {
    fprintf(stderr, "[savepng] can't write %s: %s\n", filename, SDL_GetError());
    return -1;
  }
  return 0;
}

void nebu_Surface_Blit(const nebu_Surface* pSrcSurface,
                       const nebu_Rect* pSrcRect,
                       nebu_Surface* pDstSurface,
                       const nebu_Rect* pDstRect) {
  nebu_Rect src, dst;
  int v, srcBpp, srcPitch, dstBpp, dstPitch;

  if (pSrcRect != nullptr) {
    src = *pSrcRect;
  } else {
    src.x = src.y = 0;
    src.width = pSrcSurface->w;
    src.height = pSrcSurface->h;
  }
  if (pDstRect != nullptr)
    dst = *pDstRect;
  else {
    dst.x = dst.y = 0;
  }
  // TODO: clip rects to surfaces

  srcBpp = nebu_Surface_FormatSize[pSrcSurface->format];
  srcPitch = pSrcSurface->w * srcBpp;
  dstBpp = nebu_Surface_FormatSize[pDstSurface->format];
  dstPitch = pDstSurface->w * dstBpp;

  // TODO: check if formats match, and do conversion if necessary
  for (v = 0; v < src.height; v++) {
    memcpy(pDstSurface->data + (v + dst.y) * dstPitch + dst.x * dstBpp,
           pSrcSurface->data + (v + src.y) * srcPitch + src.x * srcBpp,
           (size_t)(src.width * srcBpp));
  }
}
