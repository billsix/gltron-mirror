#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "configuration/settings.h"
#include "configuration/configuration.h"

#include "scripting/nebu_scripting.h"
#include "base/util.h"
#include "game/game.h"
#include "filesystem/path.h"
#include "video/video.h"

#include "base/nebu_debug_memory.h"

#define BUFSIZE 100
#define MAX_VAR_NAME_LEN 64

/* A table of named numbers, in the order they were first set. */
typedef struct setting_entry {
  char name[MAX_VAR_NAME_LEN];
  double number;
} setting_entry;

typedef struct setting_table {
  setting_entry* entries;
  int count;
  int capacity;
} setting_table;

static setting_entry* table_Find(const setting_table* table, const char* name) {
  for (int i = 0; i < table->count; i++) {
    if (strcmp(table->entries[i].name, name) == 0) return &table->entries[i];
  }
  return nullptr;
}

/* the entry named name, added (as 0) if it is not in the table yet */
static setting_entry* table_Insert(setting_table* table, const char* name) {
  setting_entry* entry = table_Find(table, name);
  if (entry != nullptr) return entry;
  assert(strlen(name) < MAX_VAR_NAME_LEN);
  if (table->count == table->capacity) {
    table->capacity = table->capacity ? 2 * table->capacity : 64;
    table->entries = realloc(table->entries,
                             (size_t)table->capacity * sizeof(setting_entry));
    assert(table->entries != nullptr);
  }
  entry = &table->entries[table->count++];
  memset(entry, 0, sizeof *entry);
  snprintf(entry->name, sizeof entry->name, "%s", name);
  return entry;
}

/* video settings: set by the art pack (src/video/artpack.c), not saved */
static setting_table video_settings;

void checkSettings(void) {
  /* sanity check: speed */
  if (getSettingf("speed") <= 0) {
    fprintf(stderr,
            "[gltron] sanity check failed: speed = %.2ff\n",
            getSettingf("speed"));
    setSettingf("speed", 6.0);
    fprintf(stderr,
            "[gltron] reset speed: speed = %.2f\n",
            getSettingf("speed"));
  }
#ifndef NEW_LEVEL
  if (getSettingi("grid_size") % 8) {
    fprintf(stderr,
            "[gltron] sanity check failed: grid_size %% 8 != 0: "
            "grid_size = %d\n",
            getSettingi("grid_size"));
    setSettingi("grid_size", 240);
    fprintf(stderr,
            "[gltron] reset grid_size: grid_size = %d\n",
            getSettingi("grid_size"));
  }
#endif
}

void saveSettings(void) {
  char* const script = getPath(PATH_SCRIPTS, "save.lua");
  scripting_RunFile(script);
  free(script);

#ifdef WIN32
  scripting_Run("file = io.open(\"gltron.ini\", \"w\")");
  scripting_Run("io.output(file)");
#else
  {
    char* const path = getPossiblePath(PATH_PREFERENCES, RC_NAME);
    if (path == nullptr) return;
    scripting_RunFormat("file = io.open(\"%s\", \"w\")", path);
    scripting_Run("io.output(file)");
    free(path);
  }
#endif

  scripting_Run("save()");
  scripting_Run("io.write \"save_completed = 1\\n\"");
  scripting_Run("io.output(io.stdout)");  // select stdout again
}

int getSettingi(const char* name) { return (int)getSettingf(name); }

int getVideoSettingi(const char* name) { return (int)getVideoSettingf(name); }

float getSettingf(const char* name) {
  float value;
  if (scripting_GetGlobal("settings", name, nullptr)) {
    /* does not exit, return default */
    fprintf(stderr, "error accessing setting '%s'!\n", name);
    assert(0);
    return 0;
  }
  if (scripting_GetFloatResult(&value)) {
    fprintf(stderr, "error reading setting '%s'!\n", name);
    assert(0);
    return 0;
  }
  return value;
}

float getVideoSettingf(const char* name) {
  const setting_entry* const entry = table_Find(&video_settings, name);
  if (entry == nullptr) {
    fprintf(stderr, "error accessing setting '%s'!\n", name);
    assert(0);
    return 0;
  }
  return (float)entry->number;
}

void setVideoSettingf(const char* name, float f) {
  table_Insert(&video_settings, name)->number = f;
}

int isSetting(const char* name) {
  int isValid;
  scripting_GetGlobal("settings", name, nullptr);
  isValid = !scripting_IsNil();
  scripting_Pop();
  return isValid;
}

void setSettingf(const char* name, float f) {
  scripting_SetFloat(f, name, "settings", nullptr);
}

void setSettingi(const char* name, int i) { setSettingf(name, (float)i); }

const char* getSettings(const char* name) {
  static char value[256];
  scripting_GetGlobal("settings", name, nullptr);
  if (scripting_CopyStringResult(value, (int)sizeof value)) {
    fprintf(stderr, "error reading setting '%s'!\n", name);
    assert(0);
    value[0] = 0;
  }
  value[sizeof value - 1] = 0;
  return value;
}

void setSettings(const char* name, const char* value) {
  scripting_RunFormat("settings.%s = \"%s\"", name, value);
}

void updateSettingsCache(void) {
  /* cache lua settings that don't change during play */
  gSettingsCache.use_stencil = getSettingi("use_stencil");
  gSettingsCache.show_scores = getSettingi("show_scores");
  gSettingsCache.show_ai_status = getSettingi("show_ai_status");
  gSettingsCache.ai_level = getSettingi("ai_level");
  gSettingsCache.show_fps = getSettingi("show_fps");
  gSettingsCache.show_console = getSettingi("show_console");
  gSettingsCache.softwareRendering = getSettingi("softwareRendering");
  gSettingsCache.line_spacing = getSettingi("line_spacing");
  gSettingsCache.alpha_trails = getSettingi("alpha_trails");
  gSettingsCache.antialias_lines = getSettingi("antialias_lines");
  gSettingsCache.turn_cycle = getSettingi("turn_cycle");
  gSettingsCache.light_cycles = getSettingi("light_cycles");
  gSettingsCache.lod = getSettingi("lod");
  gSettingsCache.fov = getSettingf("fov");

  gSettingsCache.show_floor_texture = getVideoSettingi("show_floor_texture");
  gSettingsCache.show_skybox = getVideoSettingi("show_skybox");
  gSettingsCache.show_wall = getVideoSettingi("show_wall");
  gSettingsCache.stretch_textures = getVideoSettingi("stretch_textures");
  gSettingsCache.show_decals = getVideoSettingi("show_decals");

  gSettingsCache.show_impact = getSettingi("show_impact");
  gSettingsCache.show_glow = getSettingi("show_glow");
  gSettingsCache.show_recognizer = getSettingi("show_recognizer");

  gSettingsCache.fast_finish = getSettingi("fast_finish");
  gSettingsCache.fov = getSettingf("fov");
  gSettingsCache.znear = getSettingf("znear");
  gSettingsCache.camType = getSettingi("camType");
  gSettingsCache.playEffects = getSettingi("playEffects");
  gSettingsCache.playMusic = getSettingi("playMusic");

  memcpy(gSettingsCache.clear_color,
         gArtpackColors.clear_color,
         sizeof gSettingsCache.clear_color);
}
