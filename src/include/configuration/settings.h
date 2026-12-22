#ifndef SETTINGS_H
#define SETTINGS_H

/*
 * SettingsCache - A Structure for storing settings during play to avoid
 * looking them up by name repeatedly. Values should be considered const as
 * they are never written back to the settings.
 */
typedef struct SettingsCache {
  int use_stencil;
  int show_scores;
  int show_ai_status;
  int ai_level;
  int show_fps;
  int show_console;
  int softwareRendering;
  int show_floor_texture;
  int line_spacing;
  int antialias_lines;
  int show_decals;
  int alpha_trails;
  int turn_cycle;
  int light_cycles;
  int lod;
  float fov;
  int stretch_textures;
  int show_skybox;
  int show_recognizer;
  int show_impact;
  int show_glow;
  int show_wall;
  int fast_finish;
  int playMusic;
  int playEffects;
  int camType;
  float znear;
  float clear_color[4];
} SettingsCache;

extern SettingsCache gSettingsCache;

/* replaces the settings with the defaults */
void loadDefaultSettings(void);
/* reads the settings a file (RC_NAME) holds over the current ones */
void loadSettingsFile(const char* path);
/* the file read ended with save_completed and had the key table */
bool settingsFileIsComplete(void);

bool isSetting(const char* name);
float getSettingf(const char* name);
int getSettingi(const char* name);
float getVideoSettingf(const char* name);
int getVideoSettingi(const char* name);
void setVideoSettingf(const char* name, float f);

/* a string setting (current_level, current_artpack, current_track); the
   pointer is valid until the setting next changes */
const char* getSettings(const char* name);
void setSettings(const char* name, const char* value);

/* a number setting at full precision */
double getSettingd(const char* name);
void setSettingd(const char* name, double d);

/* the key bound to a player's action; player counts from 1, action is
   left, right, glance_left, glance_right, boost or bust */
int getKeySetting(int player, const char* action);
void setKeySetting(int player, const char* action, int key);

void setSettingf(const char* name, float f);
void setSettingi(const char* name, int i);

#endif
