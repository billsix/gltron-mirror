#include "video/video.h"
#include "filesystem/path.h"
#include "filesystem/nebu_filesystem.h"

#include "Nebu_scripting.h"
#include "video/nebu_renderer_gl.h"

#include <base/nebu_debug_memory.h>

void freeTextureData(texture* tex) {
  free(tex->data);
  free(tex);
}

texture* loadTextureData(const char* filename) {
  texture* tex = nullptr;
  char* path;
  printf("%s \n", filename);
  printf("BILL \n");
  path = nebu_FS_GetPath(PATH_ART, filename);
  printf("%s \n", path);
  if (path != nullptr) {
    tex = LOAD_TEX(path);
    free(path);
  }

  if (tex == nullptr) {
    fprintf(stderr, "fatal: failed loading texture %s, exiting...\n", filename);
    exit(1); /* OK: critical, installation corrupt */
  }
  return tex;
}

void loadTexture(const char* filename, int format) {
  texture* tex;
  GLint internal;
  int maxSize;

  glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxSize);

  tex = loadTextureData(filename);
  if (tex->channels == 3)
    internal = GL_RGB;
  else
    internal = GL_RGBA;
  if (format == GL_DONT_CARE) {
    if (tex->channels == 3) format = GL_RGB;
    if (tex->channels == 4) format = GL_RGBA;
  }
  /* TODO: build mipmaps the proper way, box filters suck */
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

  {
    texture* newtex;
    int level = 0;
    while (tex->width > 1 || tex->height > 1) {
      if (tex->width <= maxSize && tex->height <= maxSize) {
        glTexImage2D(GL_TEXTURE_2D,
                     level,
                     format,
                     tex->width,
                     tex->height,
                     0,
                     (GLenum)internal,
                     GL_UNSIGNED_BYTE,
                     tex->data);
#ifdef PRINTF_VERBOSE
        printf("uploading level %d, %dx%d texture\n",
               level,
               tex->width,
               tex->height);
#endif
        level++;
      }
      newtex = mipmap_png_texture(tex, 1, 0, 0);
      freeTextureData(tex);
      tex = newtex;
    }
    /* upload 1x1 mip level */
    glTexImage2D(GL_TEXTURE_2D,
                 level,
                 format,
                 tex->width,
                 tex->height,
                 0,
                 (GLenum)internal,
                 GL_UNSIGNED_BYTE,
                 tex->data);
#ifdef PRINTF_VERBOSE
    printf("uploading level %d, %dx%d texture\n",
           level,
           tex->width,
           tex->height);
#endif
    freeTextureData(tex);
  }
}
