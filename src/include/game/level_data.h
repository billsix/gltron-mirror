#ifndef LEVEL_DATA_H
#define LEVEL_DATA_H

/* The built-in levels (src/game/level_data.c). game_CreateLevel and
   video_CreateLevel build the game's and the renderer's level from the one
   named by the current_level setting. */

/* the direction a cycle starts in; RANDOM picks one at spawn time */
enum {
  LEVEL_DIRECTION_RANDOM = -1,
  LEVEL_DIRECTION_DOWN = 0,
  LEVEL_DIRECTION_RIGHT = 1,
  LEVEL_DIRECTION_UP = 2,
  LEVEL_DIRECTION_LEFT = 3
};

typedef struct level_point {
  float x, y;
} level_point;

/* a wall segment, for collision detection */
typedef struct level_segment {
  level_point start, end;
} level_segment;

typedef struct level_spawn {
  float x, y;
  int dir;
} level_spawn;

/* filters: 0 nearest, 1 linear, 2 linear_mipmap_nearest,
   3 linear_mipmap_linear; wraps: 0 clamp, 1 clamp to edge, 2 repeat */
typedef struct level_texture {
  const char* file;
  int min_filter;
  int mag_filter;
  int wrap_s;
  int wrap_t;
} level_texture;

typedef struct level_vertex {
  float pos[3];
  float normal[3];
  float uv[2];
} level_vertex;

/* vertexformat is a NEBU_MESH_* mask: position 1, normal 2, uv 4 */
typedef struct level_mesh {
  int vertexformat;
  int lit;
  level_texture diffuse;
  int nVertices;
  const level_vertex* vertices;
  int nTriangles;
  const int (*triangles)[3];
} level_mesh;

typedef struct level_data {
  const char* name;
  int scalable;
  int nBoundaries;
  const level_segment* boundaries;
  int nSpawnPoints;
  const level_spawn* spawnPoints;
  level_mesh floor;
  level_mesh arena;
} level_data;

extern const level_data gLevels[];
extern const int gLevelCount;

/* the level loadLevel (src/game/game.c) picked from the settings */
extern const level_data* gCurrentLevel;

/* the level with this name, or nullptr */
const level_data* level_Find(const char* name);

#endif
