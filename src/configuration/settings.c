#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "configuration/settings.h"
#include "configuration/configuration.h"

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
  char* string; /* a string setting's value; nullptr for a number */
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

/* the game's settings, saved to RC_NAME; the keys are the settings
   keys[1].left ... keys[4].bust */
static setting_table settings;

/* RC_NAME ended with save_completed, so it was written in full */
static bool save_completed = false;
/* RC_NAME did not replace the key table with something else */
static bool keys_valid = true;

static void entry_SetNumber(setting_entry* entry, double number) {
  free(entry->string);
  entry->string = nullptr;
  entry->number = number;
}

static void entry_SetString(setting_entry* entry, const char* string) {
  char* const copy = strdup(string);
  assert(copy != nullptr);
  free(entry->string);
  entry->string = copy;
  entry->number = 0;
}

typedef struct default_setting {
  const char* name;
  double number;
  const char* string; /* nullptr for a number */
} default_setting;

/* the defaults, in the order RC_NAME lists them */
static const default_setting default_settings[] = {
    /* debugging */
    {"debug_output", 1, nullptr},
    /* game rules */
    {"speed", 8.5, nullptr},           /* lightcycle speed */
    {"energy", 4.8, nullptr},          /* lightcycle energy */
    {"energy_increase", 0.4, nullptr}, /* energy increase per second */
    {"booster_on", 1, nullptr},
    /* min. booster value so it can be activated */
    {"booster_min", 1.0, nullptr},
    /* how much speed to add per second */
    {"booster_use", 1.5, nullptr},
    /* multiply player speed upon usage (per second) */
    {"booster_speed_factor", 1.1, nullptr},
    /* increase speed by constant value per second */
    {"booster_speed_increase", 1.2, nullptr},
    /* speed decrease per second after booster ran out */
    {"booster_speed_decrease", 0.8, nullptr},
    {"wall_accel_on", 0, nullptr},
    {"wall_accel_max", 20.0, nullptr},
    {"wall_accel_use", 1.0, nullptr},
    {"wall_accel_decrease", 0.8, nullptr},
    {"wall_buster_on", 1, nullptr},
    /* amount of energy consumed per second of wall_buster use */
    {"wall_buster_use", 4.8, nullptr},
    /* amount of energy needed to trigger wall_buster usage */
    {"wall_buster_min", 2.4, nullptr},
    {"ai_level", 2, nullptr},
    {"current_level", 0, "square"},
    {"grid_size", 720, nullptr},
    {"erase_crashed", 1, nullptr},
    {"map_scale", 1, nullptr},
    {"ai_player1", 0, nullptr},
    {"ai_player2", 1, nullptr},
    {"ai_player3", 1, nullptr},
    {"ai_player4", 1, nullptr},
    /* game settings */
    {"fast_finish", 1, nullptr},
    {"camType", 4, nullptr},
    {"display_type", 3, nullptr},
    /* video */
    {"current_artpack", 0, "classic"},
    /* detail settings */
    {"mipmap_filter", 3, nullptr},
    {"alpha_trails", 0, nullptr},
    {"show_glow", 1, nullptr},
    {"reflection", -1, nullptr},
    {"show_recognizer", 1, nullptr},
    {"show_impact", 1, nullptr},
    {"lod", 1, nullptr},
    /* hud settings */
    {"show_fps", 0, nullptr},
    {"show_speed", 1, nullptr},
    {"show_wall_buster", 0, nullptr},
    {"show_console", 1, nullptr},
    {"show_ai_status", 1, nullptr},
    {"show_scores", 1, nullptr},
    {"show_2d", 1, nullptr},
    /* screen options: the last size of the window, in screen units (0 x 0
       opens it at three quarters of the desktop), and whether it is a
       window (1) or fullscreen (0); both follow the window as it changes */
    {"width", 0, nullptr},
    {"height", 0, nullptr},
    {"windowMode", 1, nullptr},
    /* other settings (not available via menu) */
    {"show_gl_logo", 1, nullptr},
    {"fov", 90, nullptr},
    {"znear", 0.5, nullptr},
    {"light_cycles", 1, nullptr},
    {"turn_cycle", 1, nullptr},
    {"line_spacing", 20, nullptr},
    {"softwareRendering", 0, nullptr},
    {"antialias_lines", 1, nullptr},
    {"bitdepth_32", 1, nullptr},
    {"use_stencil", 1, nullptr},
    {"mouse_warp", 0, nullptr},
    {"model_backwards", 0, nullptr},
    {"screenSaver", 0, nullptr},
    {"joy_threshold", 0.10, nullptr},
    /* audio */
    {"current_track", 0, "revenge_of_cats.it"},
    /* music & fx settings */
    {"loopMusic", 0, nullptr},
    {"playEffects", 1, nullptr},
    {"playMusic", 1, nullptr},
    {"fxVolume", 0.2, nullptr},
    {"musicVolume", 0.5, nullptr},
    /* input */
    {"mouse_lock_ingame", 0, nullptr},
    {"mouse_invert_x", 0, nullptr},
    {"mouse_invert_y", 0, nullptr},
    /* player 1: a, s, q, w, e, d */
    {"keys[1].left", 97, nullptr},
    {"keys[1].right", 115, nullptr},
    {"keys[1].glance_left", 113, nullptr},
    {"keys[1].glance_right", 119, nullptr},
    {"keys[1].boost", 101, nullptr},
    {"keys[1].bust", 100, nullptr},
    /* player 2: j, k, u, i, l, o */
    {"keys[2].left", 106, nullptr},
    {"keys[2].right", 107, nullptr},
    {"keys[2].glance_left", 117, nullptr},
    {"keys[2].glance_right", 105, nullptr},
    {"keys[2].boost", 108, nullptr},
    {"keys[2].bust", 111, nullptr},
    /* player 3: cursor left, cursor right, del, end, cursor down,
       cursor up */
    {"keys[3].left", 276, nullptr},
    {"keys[3].right", 275, nullptr},
    {"keys[3].glance_left", 127, nullptr},
    {"keys[3].glance_right", 279, nullptr},
    {"keys[3].boost", 274, nullptr},
    {"keys[3].bust", 273, nullptr},
    /* player 4: keypad 4, 6, 7, 9, 5, 3 */
    {"keys[4].left", 260, nullptr},
    {"keys[4].right", 262, nullptr},
    {"keys[4].glance_left", 263, nullptr},
    {"keys[4].glance_right", 265, nullptr},
    {"keys[4].boost", 261, nullptr},
    {"keys[4].bust", 259, nullptr},
};

void loadDefaultSettings(void) {
  for (int i = 0; i < settings.count; i++) free(settings.entries[i].string);
  settings.count = 0;
  keys_valid = true;

  for (size_t i = 0; i < sizeof default_settings / sizeof default_settings[0];
       i++) {
    const default_setting* const d = &default_settings[i];
    setting_entry* const entry = table_Insert(&settings, d->name);
    if (d->string != nullptr) {
      entry_SetString(entry, d->string);
    } else {
      entry_SetNumber(entry, d->number);
    }
  }
}

/* ---- RC_NAME: one setting a line, "name = value", the value a number or
   a quoted string; # starts a comment. A file the Lua versions of gltron
   wrote reads too: its lines are "settings.name = value", with
   "settings.keys = { }" lines in between. ---- */

static char* skipSpace(char* s) {
  while (*s == ' ' || *s == '\t') s++;
  return s;
}

/* reads the quoted string at s (its quote included) into value, taking the
   escapes C and Lua's %q write; false if the quotes do not close */
static bool readQuoted(const char* s, char* value, size_t size) {
  const char quote = *s++;
  size_t n = 0;
  while (*s != quote) {
    char c = *s++;
    if (c == 0) return false;
    if (c == '\\') {
      c = *s++;
      switch (c) {
        case 'n':
          c = '\n';
          break;
        case 't':
          c = '\t';
          break;
        case 'r':
          c = '\r';
          break;
        case 0:
          return false;
        default:
          if (c >= '0' && c <= '9') {
            int code = c - '0';
            for (int digits = 1; digits < 3 && *s >= '0' && *s <= '9';
                 digits++) {
              code = 10 * code + (*s++ - '0');
            }
            c = (char)code;
          }
          /* \\, \", \' and an escaped newline are the character itself */
          break;
      }
    }
    if (n + 1 < size) value[n++] = c;
  }
  value[n] = 0;
  return true;
}

static void readLine(char* line, const char* path, int number) {
  char* const s = skipSpace(line);
  if (*s == 0 || *s == '#' || strncmp(s, "--", 2) == 0) return;

  char* const equals = strchr(s, '=');
  if (equals == nullptr) {
    fprintf(stderr, "[warning] %s:%d: no '=' in line\n", path, number);
    return;
  }
  char* end = equals;
  while (end > s && (end[-1] == ' ' || end[-1] == '\t')) end--;
  *end = 0;
  char* const value = skipSpace(equals + 1);
  char* value_end = value + strlen(value);
  while (value_end > value && (value_end[-1] == ' ' || value_end[-1] == '\t' ||
                               value_end[-1] == '\r')) {
    value_end--;
  }
  *value_end = 0;

  const char* name = s;
  if (strncmp(name, "settings.", 9) == 0) name += 9;

  if (strcmp(name, "save_completed") == 0) {
    save_completed = true;
    return;
  }
  /* the tables a Lua-written file creates before filling them in */
  if (strcmp(value, "{ }") == 0 || strcmp(value, "{}") == 0) return;

  if (value[0] == '"' || value[0] == '\'') {
    char string[256];
    if (!readQuoted(value, string, sizeof string)) {
      fprintf(stderr, "[warning] %s:%d: unclosed string\n", path, number);
      return;
    }
    entry_SetString(table_Insert(&settings, name), string);
    return;
  }

  char* number_end;
  const double d = strtod(value, &number_end);
  if (number_end == value || *skipSpace(number_end) != 0) {
    /* a Lua file can name a table here, as "settings.keys = keys"; the
       settings then hold no keys */
    if (strcmp(name, "keys") == 0) keys_valid = false;
    fprintf(stderr,
            "[warning] %s:%d: '%s' is not a number or a string\n",
            path,
            number,
            value);
    return;
  }
  entry_SetNumber(table_Insert(&settings, name), d);
}

void loadSettingsFile(const char* path) {
  FILE* const file = fopen(path, "r");
  if (file == nullptr) {
    fprintf(stderr, "[error] cannot open %s\n", path);
    return;
  }
  char line[1024];
  int number = 0;
  while (fgets(line, sizeof line, file) != nullptr) {
    number++;
    line[strcspn(line, "\n")] = 0;
    readLine(line, path, number);
  }
  fclose(file);
}

bool settingsFileIsComplete(void) { return save_completed && keys_valid; }

static void writeString(FILE* file, const char* string) {
  fputc('"', file);
  for (const char* c = string; *c != 0; c++) {
    switch (*c) {
      case '"':
      case '\\':
        fprintf(file, "\\%c", *c);
        break;
      case '\n':
        fputs("\\n", file);
        break;
      default:
        fputc(*c, file);
        break;
    }
  }
  fputc('"', file);
}

void saveSettings(void) {
#ifdef WIN32
  FILE* const file = fopen("gltron.ini", "w");
#else
  char* const path = getPossiblePath(PATH_PREFERENCES, RC_NAME);
  if (path == nullptr) return;
  FILE* const file = fopen(path, "w");
  free(path);
#endif
  if (file == nullptr) {
    fprintf(stderr, "[error] cannot write %s\n", RC_NAME);
    return;
  }

  fprintf(file, "# gltron settings: name = value\n");
  for (int i = 0; i < settings.count; i++) {
    const setting_entry* const entry = &settings.entries[i];
    fprintf(file, "%s = ", entry->name);
    if (entry->string != nullptr) {
      writeString(file, entry->string);
    } else {
      fprintf(file, "%.14g", entry->number);
    }
    fputc('\n', file);
  }
  fprintf(file, "save_completed = 1\n");
  fclose(file);
}

/* the setting named name; it must exist */
static setting_entry* settingNamed(const char* name) {
  setting_entry* const entry = table_Find(&settings, name);
  if (entry == nullptr) {
    fprintf(stderr, "error accessing setting '%s'!\n", name);
    assert(0);
  }
  return entry;
}

int getSettingi(const char* name) { return (int)getSettingf(name); }

float getSettingf(const char* name) { return (float)getSettingd(name); }

double getSettingd(const char* name) {
  const setting_entry* const entry = settingNamed(name);
  if (entry->string != nullptr) {
    fprintf(stderr, "error reading setting '%s'!\n", name);
    assert(0);
    return 0;
  }
  return entry->number;
}

bool isSetting(const char* name) {
  return table_Find(&settings, name) != nullptr;
}

void setSettingf(const char* name, float f) { setSettingd(name, f); }

void setSettingi(const char* name, int i) { setSettingf(name, (float)i); }

void setSettingd(const char* name, double d) {
  entry_SetNumber(table_Insert(&settings, name), d);
}

static void keyName(char* buffer, size_t size, int player, const char* action) {
  snprintf(buffer, size, "keys[%d].%s", player, action);
}

int getKeySetting(int player, const char* action) {
  char name[MAX_VAR_NAME_LEN];
  keyName(name, sizeof name, player, action);
  return getSettingi(name);
}

void setKeySetting(int player, const char* action, int key) {
  char name[MAX_VAR_NAME_LEN];
  keyName(name, sizeof name, player, action);
  setSettingd(name, key);
}

const char* getSettings(const char* name) {
  const setting_entry* const entry = settingNamed(name);
  if (entry->string == nullptr) {
    fprintf(stderr, "error reading setting '%s'!\n", name);
    assert(0);
    return "";
  }
  return entry->string;
}

void setSettings(const char* name, const char* value) {
  entry_SetString(table_Insert(&settings, name), value);
}

int getVideoSettingi(const char* name) { return (int)getVideoSettingf(name); }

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

void updateSettingsCache(void) {
  /* cache settings that don't change during play */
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
