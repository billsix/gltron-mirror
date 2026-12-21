#include "game/game_level.h"
#include "filesystem/path.h"
#include "game/level_data.h"

#include "base/nebu_debug_memory.h"

void game_FreeLevel(game_level* l) {
  free(l->boundaries);
  free(l->spawnPoints);
  free(l);
}

void game_ScaleLevel(game_level* l, float fSize) {
  int i;
  for (i = 0; i < l->nBoundaries; i++) {
    l->boundaries[i].vStart = HMM_MulV2F(l->boundaries[i].vStart, fSize);
    l->boundaries[i].vDirection =
        HMM_MulV2F(l->boundaries[i].vDirection, fSize);
  }
  for (i = 0; i < l->nSpawnPoints; i++) {
    l->spawnPoints[i].v = HMM_MulV2F(l->spawnPoints[i].v, fSize);
  }

  l->boundingBox.vMin = HMM_MulV2F(l->boundingBox.vMin, fSize);
  l->boundingBox.vMax = HMM_MulV2F(l->boundingBox.vMax, fSize);
}

void computeBoundingBox(game_level* l) {
  int i;

  box2_Init(&l->boundingBox);
  for (i = 0; i < l->nBoundaries; i++) {
    vec2 vEnd = HMM_AddV2(l->boundaries[i].vStart, l->boundaries[i].vDirection);
    box2_Extend(&l->boundingBox, l->boundaries[i].vStart);
    box2_Extend(&l->boundingBox, vEnd);
  }
}

game_level* game_CreateLevel(void) {
  int i;
  game_level* l;
  const level_data* const data = gCurrentLevel;

  l = malloc(sizeof(game_level));
  l->scalable = data->scalable;
  // copy spawnpoints into vec2's
  l->nSpawnPoints = data->nSpawnPoints;
  l->spawnPoints = malloc((size_t)l->nSpawnPoints * sizeof(game_spawnpoint));

  // fixme, use scalability
  for (i = 0; i < l->nSpawnPoints; i++) {
    l->spawnPoints[i].v.X = data->spawnPoints[i].x;
    l->spawnPoints[i].v.Y = data->spawnPoints[i].y;
    l->spawnPoints[i].dir = data->spawnPoints[i].dir;
  }

  // copy boundaries into segments
  l->nBoundaries = data->nBoundaries;
  l->boundaries = malloc((size_t)l->nBoundaries * sizeof(segment2));
  for (i = 0; i < l->nBoundaries; i++) {
    const level_segment* const s = &data->boundaries[i];
    l->boundaries[i].vStart = HMM_V2(s->start.x, s->start.y);
    l->boundaries[i].vDirection =
        HMM_SubV2(HMM_V2(s->end.x, s->end.y), l->boundaries[i].vStart);
  }

  computeBoundingBox(l);

  return l;
}
