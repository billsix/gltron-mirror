/* The levels, as C tables: the arena outline the cycles collide with,
   the spawn points, and the floor and wall meshes. Coordinates are in
   [0, 1] and are scaled to the arena size (settings grid_size) when the
   level is scalable. The menu offers them in this order. */
#include "game/level_data.h"

#include <string.h>

#define LEVEL_COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))

/* ring */
static const level_segment ring_boundaries[] = {
    {{0.0f, 0.0f}, {1.0f, 0.0f}},
    {{1.0f, 0.0f}, {1.0f, 1.0f}},
    {{1.0f, 1.0f}, {0.0f, 1.0f}},
    {{0.0f, 1.0f}, {0.0f, 0.0f}},
    {{0.4f, 0.4f}, {0.6f, 0.4f}},
    {{0.6f, 0.4f}, {0.6f, 0.6f}},
    {{0.6f, 0.6f}, {0.4f, 0.6f}},
    {{0.4f, 0.6f}, {0.4f, 0.4f}},
};
static const level_spawn ring_spawn[] = {
    {0.25f, 0.5f, LEVEL_DIRECTION_RANDOM},
    {0.5f, 0.25f, LEVEL_DIRECTION_RANDOM},
    {0.5f, 0.75f, LEVEL_DIRECTION_RANDOM},
    {0.75f, 0.5f, LEVEL_DIRECTION_RANDOM},
};
static const level_vertex ring_floor_vertices[] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {40.0f, 0.0f}},
    {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {40.0f, 40.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 40.0f}},
    {{0.4f, 0.4f, 0.0f}, {0.0f, 0.0f, 0.0f}, {16.0f, 16.0f}},
    {{0.6f, 0.4f, 0.0f}, {0.0f, 0.0f, 0.0f}, {24.0f, 16.0f}},
    {{0.6f, 0.6f, 0.0f}, {0.0f, 0.0f, 0.0f}, {24.0f, 24.0f}},
    {{0.4f, 0.6f, 0.0f}, {0.0f, 0.0f, 0.0f}, {16.0f, 24.0f}},
};
static const int ring_floor_triangles[][3] = {
    {0, 1, 4},
    {1, 5, 4},
    {1, 2, 5},
    {2, 6, 5},
    {2, 3, 6},
    {3, 7, 6},
    {3, 0, 7},
    {0, 4, 7},
};

static const level_vertex ring_arena_vertices[] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.25f, 0.0f}},
    {{0.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.25f, 1.0f}},
    {{0.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.25f, 0.0f}},
    {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.5f, 0.0f}},
    {{1.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.5f, 1.0f}},
    {{0.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.25f, 1.0f}},
    {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.5f, 0.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.75f, 0.0f}},
    {{1.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.75f, 1.0f}},
    {{1.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.5f, 1.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.75f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
    {{0.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
    {{1.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.75f, 1.0f}},
};
static const int ring_arena_triangles[][3] = {
    {0, 1, 2},
    {0, 2, 3},
    {4, 5, 6},
    {4, 6, 7},
    {8, 9, 10},
    {8, 10, 11},
    {12, 13, 14},
    {12, 14, 15},
};

/* square */
static const level_segment square_boundaries[] = {
    {{0.0f, 0.0f}, {1.0f, 0.0f}},
    {{1.0f, 0.0f}, {1.0f, 1.0f}},
    {{1.0f, 1.0f}, {0.0f, 1.0f}},
    {{0.0f, 1.0f}, {0.0f, 0.0f}},
};
static const level_spawn square_spawn[] = {
    {0.25f, 0.5f, LEVEL_DIRECTION_RANDOM},
    {0.5f, 0.25f, LEVEL_DIRECTION_RANDOM},
    {0.5f, 0.75f, LEVEL_DIRECTION_RANDOM},
    {0.75f, 0.5f, LEVEL_DIRECTION_RANDOM},
};
static const level_vertex square_floor_vertices[] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {40.0f, 0.0f}},
    {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {40.0f, 40.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 40.0f}},
};
static const int square_floor_triangles[][3] = {
    {0, 1, 2},
    {0, 2, 3},
};

static const level_vertex square_arena_vertices[] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.25f, 0.0f}},
    {{0.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.25f, 1.0f}},
    {{0.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
    {{0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.25f, 0.0f}},
    {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.5f, 0.0f}},
    {{1.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.5f, 1.0f}},
    {{0.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.25f, 1.0f}},
    {{1.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.5f, 0.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.75f, 0.0f}},
    {{1.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.75f, 1.0f}},
    {{1.0f, 1.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.5f, 1.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.75f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},
    {{0.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {1.0f, 1.0f}},
    {{1.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.75f, 1.0f}},
};
static const int square_arena_triangles[][3] = {
    {0, 1, 2},
    {0, 2, 3},
    {4, 5, 6},
    {4, 6, 7},
    {8, 9, 10},
    {8, 10, 11},
    {12, 13, 14},
    {12, 14, 15},
};

/* tri */
static const level_segment tri_boundaries[] = {
    {{0.0f, 0.0f}, {1.0f, 0.0f}},
    {{1.0f, 0.0f}, {0.5f, 0.866025f}},
    {{0.5f, 0.866025f}, {0.0f, 0.0f}},
};
static const level_spawn tri_spawn[] = {
    {0.25f, 0.288675f, LEVEL_DIRECTION_UP},
    {0.5f, 0.57735f, LEVEL_DIRECTION_DOWN},
    {0.5f, 0.288675f, LEVEL_DIRECTION_UP},
    {0.75f, 0.288675f, LEVEL_DIRECTION_UP},
};
static const level_vertex tri_floor_vertices[] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {40.0f, 0.0f}},
    {{0.5f, 0.866025f, 0.0f}, {0.0f, 0.0f, 0.0f}, {20.0f, 40.0f}},
};
static const int tri_floor_triangles[][3] = {
    {0, 1, 2},
};

static const level_vertex tri_arena_vertices[] = {
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},
    {{0.5f, 0.866025f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.25f, 0.0f}},
    {{0.5f, 0.866025f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.25f, 1.0f}},
    {{0.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.0f, 1.0f}},
    {{0.5f, 0.866025f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.25f, 0.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.5f, 0.0f}},
    {{1.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.5f, 1.0f}},
    {{0.5f, 0.866025f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.25f, 1.0f}},
    {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.5f, 0.0f}},
    {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}, {0.75f, 0.0f}},
    {{0.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.75f, 1.0f}},
    {{1.0f, 0.0f, 0.125f}, {0.0f, 0.0f, 0.0f}, {0.5f, 1.0f}},
};
static const int tri_arena_triangles[][3] = {
    {0, 1, 2},
    {0, 2, 3},
    {4, 5, 6},
    {4, 6, 7},
    {8, 9, 10},
    {8, 10, 11},
};

const level_data gLevels[] = {
    {"ring",
     1,
     LEVEL_COUNT_OF(ring_boundaries),
     ring_boundaries,
     LEVEL_COUNT_OF(ring_spawn),
     ring_spawn,
     {5,
      0,
      {"gltron_floor.png", 3, 1, 2, 2},
      LEVEL_COUNT_OF(ring_floor_vertices),
      ring_floor_vertices,
      LEVEL_COUNT_OF(ring_floor_triangles),
      ring_floor_triangles},
     {5,
      0,
      {"walls.png", 3, 1, 1, 1},
      LEVEL_COUNT_OF(ring_arena_vertices),
      ring_arena_vertices,
      LEVEL_COUNT_OF(ring_arena_triangles),
      ring_arena_triangles}},
    {"square",
     1,
     LEVEL_COUNT_OF(square_boundaries),
     square_boundaries,
     LEVEL_COUNT_OF(square_spawn),
     square_spawn,
     {5,
      0,
      {"gltron_floor.png", 3, 1, 2, 2},
      LEVEL_COUNT_OF(square_floor_vertices),
      square_floor_vertices,
      LEVEL_COUNT_OF(square_floor_triangles),
      square_floor_triangles},
     {5,
      0,
      {"walls.png", 3, 1, 1, 1},
      LEVEL_COUNT_OF(square_arena_vertices),
      square_arena_vertices,
      LEVEL_COUNT_OF(square_arena_triangles),
      square_arena_triangles}},
    {"tri",
     1,
     LEVEL_COUNT_OF(tri_boundaries),
     tri_boundaries,
     LEVEL_COUNT_OF(tri_spawn),
     tri_spawn,
     {5,
      0,
      {"gltron_floor.png", 3, 1, 2, 2},
      LEVEL_COUNT_OF(tri_floor_vertices),
      tri_floor_vertices,
      LEVEL_COUNT_OF(tri_floor_triangles),
      tri_floor_triangles},
     {5,
      0,
      {"walls.png", 3, 1, 1, 1},
      LEVEL_COUNT_OF(tri_arena_vertices),
      tri_arena_vertices,
      LEVEL_COUNT_OF(tri_arena_triangles),
      tri_arena_triangles}},
};

const int gLevelCount = LEVEL_COUNT_OF(gLevels);

const level_data* level_Find(const char* name) {
  for (int i = 0; i < gLevelCount; i++) {
    if (strcmp(gLevels[i].name, name) == 0) return &gLevels[i];
  }
  return nullptr;
}
