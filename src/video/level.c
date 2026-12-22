#include <stdio.h>

#include "filesystem/path.h"
#include "video/nebu_mesh.h"
#include "video/video_level.h"
#include "video/video.h"

#include "game/level_data.h"
#include "video/nebu_renderer_gl.h"

#include <string.h>

#include "base/nebu_debug_memory.h"

nebu_Mesh* loadMesh(const level_mesh* mesh);

void video_FreeLevel(video_level* l) {
  nebu_Mesh_Free(l->floor);
  nebu_Mesh_Free(l->arena);
  glDeleteTextures(1, (const GLuint*)&l->floor_shader.diffuse_texture_id);
  glDeleteTextures(1, (const GLuint*)&l->arena_shader.diffuse_texture_id);
  free(l);
}

void video_ScaleLevel(video_level* l, float fSize) {
  nebu_Mesh_Scale(l->floor, fSize);
  nebu_Mesh_Scale(l->arena, fSize);
}

void video_Shader_Setup(const video_level_shader* shader) {
  glEnable(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, (GLuint)shader->diffuse_texture_id);
  glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

void video_Shader_Cleanup(const video_level_shader* shader) {
  glDisable(GL_TEXTURE_2D);
}

int level_LoadTexture(const level_texture* diffuse) {
  int id;
  int filter[] = {GL_NEAREST,
                  GL_LINEAR,
                  GL_LINEAR_MIPMAP_NEAREST,
                  GL_LINEAR_MIPMAP_LINEAR};
  int wrap[] = {GL_CLAMP, GL_CLAMP_TO_EDGE, GL_REPEAT};

  // FIXME: error checking

  glGenTextures(1, (GLuint*)&id);
  glBindTexture(GL_TEXTURE_2D, (GLuint)id);
  // printf("binding texture %d\n", id);

  loadTexture(diffuse->file, GL_RGBA);

  glTexParameteri(GL_TEXTURE_2D,
                  GL_TEXTURE_MIN_FILTER,
                  filter[diffuse->min_filter]);
  glTexParameteri(GL_TEXTURE_2D,
                  GL_TEXTURE_MAG_FILTER,
                  filter[diffuse->mag_filter]);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap[diffuse->wrap_s]);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap[diffuse->wrap_t]);

  return id;
}

void level_LoadShader(video_level_shader* shader, const level_mesh* mesh) {
  shader->lit = mesh->lit;
  shader->diffuse_texture_id = level_LoadTexture(&mesh->diffuse);
}

video_level* video_CreateLevel(void) {
  video_level* l;
  const level_data* const data = gCurrentLevel;

  l = malloc(sizeof(video_level));

  l->scalable = data->scalable;

  // get floor & arena meshes
  l->floor = loadMesh(&data->floor);
  level_LoadShader(&l->floor_shader, &data->floor);

  l->arena = loadMesh(&data->arena);
  level_LoadShader(&l->arena_shader, &data->arena);

  return l;
}

nebu_Mesh* loadMesh(const level_mesh* mesh) {
  nebu_Mesh* pMesh;
  int i, j;

  pMesh = (nebu_Mesh*)malloc(sizeof(nebu_Mesh));
  memset(pMesh, 0, sizeof(nebu_Mesh));

  pMesh->vertexformat = mesh->vertexformat;
  pMesh->nVertices = mesh->nVertices;

  if (pMesh->vertexformat & NEBU_MESH_POSITION)
    pMesh->pVertices = malloc((size_t)(pMesh->nVertices * 3) * sizeof(float));
  if (pMesh->vertexformat & NEBU_MESH_NORMAL)
    pMesh->pNormals = malloc((size_t)(pMesh->nVertices * 3) * sizeof(float));
  if (pMesh->vertexformat & NEBU_MESH_TEXCOORD0)
    pMesh->pTexCoords[0] =
        malloc((size_t)(pMesh->nVertices * 2) * sizeof(float));

  for (i = 0; i < pMesh->nVertices; i++) {
    const level_vertex* const v = &mesh->vertices[i];
    if (pMesh->vertexformat & NEBU_MESH_POSITION) {
      for (j = 0; j < 3; j++) pMesh->pVertices[3 * i + j] = v->pos[j];
    }
    if (pMesh->vertexformat & NEBU_MESH_NORMAL) {
      for (j = 0; j < 3; j++) pMesh->pNormals[3 * i + j] = v->normal[j];
    }
    if (pMesh->vertexformat & NEBU_MESH_TEXCOORD0) {
      for (j = 0; j < 2; j++) pMesh->pTexCoords[0][2 * i + j] = v->uv[j];
    }
  }

  pMesh->nTriangles = mesh->nTriangles;
  pMesh->pTriangles = malloc((size_t)(pMesh->nTriangles * 3) * sizeof(int));
  for (i = 0; i < pMesh->nTriangles; i++) {
    for (j = 0; j < 3; j++) {
      pMesh->pTriangles[3 * i + j] = mesh->triangles[i][j];
    }
  }

  return pMesh;
}
