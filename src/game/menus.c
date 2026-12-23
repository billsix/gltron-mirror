/* The GUI menus: a tree of submenus whose items show and change the
   settings. Each item is one of:
   - a submenu, entered with Return;
   - a list: a setting and the values (and labels) Left and Right cycle it
     through; Return does what Right does;
   - a slider: Left and Right call a function each (a volume step, the next
     level), Return calls an action if it has one;
   - a key: the key bound to a player's action, rebound with Return;
   - an action, run with Return. */
#include "game/menus.h"

#include "audio/audio.h"
#include "base/switchCallbacks.h"
#include "configuration/configuration.h"
#include "configuration/settings.h"
#include "filesystem/nebu_filesystem.h"
#include "filesystem/path.h"
#include "game/camera.h"
#include "game/engine.h"
#include "game/game.h"
#include "game/game_data.h"
#include "game/gltron.h"
#include "game/level_data.h"
#include "game/resource.h"
#include "input/nebu_input_system.h"
#include "scripting/scripting.h"
#include "video/nebu_video_system.h"
#include "video/video.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "base/nebu_debug_memory.h"

#ifndef PATH_MAX
#define PATH_MAX 255
#endif

#define COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))

/* ---- what the items do ---- */

static void quitGame(void) {
  saveSettings();
  nebu_System_ExitLoop(eSRC_Credits);
}

static void resetGame(void) {
  game_ResetData();
  video_ResetData();
}

static void resetCamera(void) {
  for (int i = 0; i < game->players; i++) {
    Camera* const cam = &gPlayerVisuals[i].camera;
    const Data* const data = game->player[i].data;
    const int camType = (game->player[i].ai->active == AI_COMPUTER)
                            ? 0
                            : getSettingi("camType");
    initCamera(cam, data, camType);
  }
}

static void updateAudioVolume(void) {
  Sound_setMusicVolume(getSettingf("musicVolume"));
  Sound_setFxVolume(getSettingf("fxVolume"));
}

static void startGame(void) {
  game2->mode = GAME_SINGLE;
  game_ResetData();
  video_ResetData();
  changeDisplay(-1);
  nebu_System_ExitLoop(eSRC_Game_Launch);
}

static void reloadArtpack(void) {
  // resource_FreeAll(); // overkill & harmful
  artpack_UnloadSurfaces();
  resource_ReleaseAll();  // still overkill, but harmless
  reloadArt();
  video_ReleaseResources();
  video_LoadResources();
  gui_ReleaseResources();  // TODO: ugly, do this differently
  gui_LoadResources();
}

static void reloadLevel(void) {
  // resource_FreeAll(); // overkill & harmful
  artpack_UnloadSurfaces();
  resource_ReleaseAll();  // still overkill, but harmless
  loadLevel();
  reloadArt();
  initGameLevel();
  game_ResetData();
  video_ResetData();  // already called by reloadArt()
}

static void setFullscreenFromSetting(void) {
  /* windowMode is 0 for fullscreen, 1 for a window; the window changes at
     once, and the reshape callback then updates the setting */
  nebu_Video_SetFullscreen(getSettingi("windowMode") == 0);
}

/* the name without its extension: "revenge_of_cats.it" shows as
   "revenge_of_cats" */
static void withoutExtension(char* buffer, size_t size, const char* name) {
  const char* const dot = strrchr(name, '.');
  if (dot != nullptr && dot[1] != 0) {
    snprintf(buffer, size, "%.*s", (int)(dot - name), name);
  } else {
    snprintf(buffer, size, "%s", name);
  }
}

/* ---- the art packs and levels the Video menu cycles through; the choice
   takes effect with Apply ---- */

static char** artpacks = nullptr;
static int artpack_count = 0;
static int current_artpack_index = 0;
static char tmp_artpack[PATH_MAX];

static int current_level_index = 0;
static char tmp_level[PATH_MAX];

static char art_dir_default[PATH_MAX];
static char art_dir_artpack[PATH_MAX];
static const char* art_dirs[2];

/* the art search path: the current art pack, then the default art */
static void setArtPath(void) {
  const char* const artpack = getSettings("current_artpack");
  fprintf(stderr, "[status] loading artpack '%s'\n", artpack);

  snprintf(art_dir_default,
           sizeof art_dir_default,
           "%s%c%s",
           DATA_DIR,
           SEPARATOR,
           "art/default");
  snprintf(art_dir_artpack,
           sizeof art_dir_artpack,
           "%s%c%s",
           "art",
           SEPARATOR,
           artpack);

  art_dirs[0] = art_dir_artpack;
  art_dirs[1] = art_dir_default;

  nebu_FS_SetupPath(PATH_ART, 2, art_dirs);
}

void setupArtpacks(void) {
  nebu_List* p;

  for (int i = 0; i < artpack_count; i++) free(artpacks[i]);
  free(artpacks);
  artpacks = nullptr;
  artpack_count = 0;

  /* the art packs are the entries of the art directory */
  nebu_List* const files =
      readDirectoryContents(getDirectory(PATH_ART), nullptr);
  for (p = files; p->next; p = p->next) artpack_count++;
  artpacks = malloc((size_t)artpack_count * sizeof(char*));
  artpack_count = 0;
  for (p = files; p->next; p = p->next) artpacks[artpack_count++] = p->data;
  nebu_List_Free(files);

  for (int i = 0; i < artpack_count; i++) {
    printf("found artpack: %s\n", artpacks[i]);
  }
  for (int i = 0; i < artpack_count; i++) {
    if (strcmp(artpacks[i], getSettings("current_artpack")) == 0) {
      current_artpack_index = i;
      setArtPath();
      return;
    }
  }
  assert(artpack_count > 0);
  setSettings("current_artpack", artpacks[0]);
  current_artpack_index = 0;
  setArtPath();
}

static void nextArtpack(void) {
  current_artpack_index = (current_artpack_index + 1) % artpack_count;
  snprintf(tmp_artpack,
           sizeof tmp_artpack,
           "%s",
           artpacks[current_artpack_index]);
}

static void previousArtpack(void) {
  current_artpack_index =
      (current_artpack_index + artpack_count - 1) % artpack_count;
  snprintf(tmp_artpack,
           sizeof tmp_artpack,
           "%s",
           artpacks[current_artpack_index]);
}

void setupLevels(void) {
  char name[PATH_MAX];

  for (int i = 0; i < gLevelCount; i++) {
    printf("found level: %s\n", gLevels[i].name);
  }
  /* an older settings file names the level "square.lua" */
  snprintf(name, sizeof name, "%s", getSettings("current_level"));
  const size_t length = strlen(name);
  if (length > 4 && strcmp(name + length - 4, ".lua") == 0) {
    name[length - 4] = 0;
    setSettings("current_level", name);
  }
  for (int i = 0; i < gLevelCount; i++) {
    if (strcmp(gLevels[i].name, name) == 0) {
      current_level_index = i;
      return;
    }
  }
  setSettings("current_level", gLevels[0].name);
  current_level_index = 0;
}

static void nextLevel(void) {
  current_level_index = (current_level_index + 1) % gLevelCount;
  snprintf(tmp_level,
           sizeof tmp_level,
           "%s",
           gLevels[current_level_index].name);
}

static void previousLevel(void) {
  current_level_index = (current_level_index + gLevelCount - 1) % gLevelCount;
  snprintf(tmp_level,
           sizeof tmp_level,
           "%s",
           gLevels[current_level_index].name);
}

static void initLevelItem(void) {
  snprintf(tmp_level, sizeof tmp_level, "%s", getSettings("current_level"));
}

static void initArtpackItem(void) {
  snprintf(tmp_artpack,
           sizeof tmp_artpack,
           "%s",
           getSettings("current_artpack"));
}

static void readLevel(char* buffer, size_t size) {
  withoutExtension(buffer, size, tmp_level);
}

static void readArtpack(char* buffer, size_t size) {
  snprintf(buffer, size, "%s", tmp_artpack);
}

/* Apply: take the level and art pack chosen in the Video menu */
static void applyVideoChanges(void) {
  const bool reload_level =
      strcmp(getSettings("current_level"), tmp_level) != 0;
  setSettings("current_level", tmp_level);

  const bool reload_art =
      strcmp(getSettings("current_artpack"), tmp_artpack) != 0;
  setSettings("current_artpack", tmp_artpack);

  if (reload_art) {
    setArtPath();
    reloadArtpack();
  }
  if (reload_level) {
    reloadLevel();
  }
}

/* ---- the sliders' steps ---- */

/* adds step to a setting, kept within [min, max] */
static void stepSetting(const char* name, double step, double min, double max) {
  double value = getSettingd(name) + step;
  if (value > max) value = max;
  if (value < min) value = min;
  setSettingd(name, value);
}

static void joyThresholdUp(void) {
  stepSetting("joy_threshold", 0.05, 0.0, 0.95);
}
static void joyThresholdDown(void) {
  stepSetting("joy_threshold", -0.05, 0.0, 0.95);
}
static void musicVolumeUp(void) {
  stepSetting("musicVolume", 0.05, 0.0, 1.0);
  updateAudioVolume();
}
static void musicVolumeDown(void) {
  stepSetting("musicVolume", -0.05, 0.0, 1.0);
  updateAudioVolume();
}
static void fxVolumeUp(void) {
  stepSetting("fxVolume", 0.05, 0.0, 1.0);
  updateAudioVolume();
}
static void fxVolumeDown(void) {
  stepSetting("fxVolume", -0.05, 0.0, 1.0);
  updateAudioVolume();
}

static void readPercent(const char* name, char* buffer, size_t size) {
  snprintf(buffer, size, "%.0f%%", getSettingd(name) * 100);
}
static void readJoyThreshold(char* buffer, size_t size) {
  readPercent("joy_threshold", buffer, size);
}
static void readMusicVolume(char* buffer, size_t size) {
  readPercent("musicVolume", buffer, size);
}
static void readFxVolume(char* buffer, size_t size) {
  readPercent("fxVolume", buffer, size);
}
static void readSong(char* buffer, size_t size) {
  withoutExtension(buffer, size, getSettings("current_track"));
}

/* ---- the menu tree ---- */

typedef enum menu_type {
  MENU_SUBMENU,
  MENU_LIST,
  MENU_SLIDER,
  MENU_KEY,
  MENU_ACTION
} menu_type;

typedef struct menu_item menu_item;

struct menu_item {
  menu_type type;
  const char* caption;
  /* MENU_SUBMENU */
  int item_count;
  const menu_item* const* items;
  /* MENU_LIST: the setting, its values and their labels, and what to do
     after storing a new value */
  const char* setting;
  int value_count;
  const double* values;
  const char* const* labels;
  void (*stored)(void);
  /* MENU_SLIDER: left and right steps, the value shown, and what entering
     the submenu that holds the item does to it */
  void (*left)(void);
  void (*right)(void);
  void (*read)(char* buffer, size_t size);
  void (*init)(void);
  /* MENU_SLIDER and MENU_ACTION */
  void (*action)(void);
  /* MENU_KEY */
  int player;
  const char* key_action;
};

static const char* const off_on[] = {"off", "on"};
static const double zero_one[] = {0, 1};

#define SUBMENU(name, caption_text, ...)                               \
  static const menu_item* const name##_items[] = {__VA_ARGS__};        \
  static const menu_item name = {.type = MENU_SUBMENU,                 \
                                 .caption = caption_text,              \
                                 .item_count = COUNT_OF(name##_items), \
                                 .items = name##_items}

#define LIST(name, caption_text, setting_name, value_list, label_list, hook) \
  static const menu_item name = {.type = MENU_LIST,                          \
                                 .caption = caption_text,                    \
                                 .setting = setting_name,                    \
                                 .value_count = COUNT_OF(value_list),        \
                                 .values = value_list,                       \
                                 .labels = label_list,                       \
                                 .stored = hook}

#define OFF_ON(name, caption_text, setting_name, hook) \
  LIST(name, caption_text, setting_name, zero_one, off_on, hook)

#define KEY(name, number, action_name, caption_text)      \
  static const menu_item name = {.type = MENU_KEY,        \
                                 .caption = caption_text, \
                                 .player = number,        \
                                 .key_action = action_name}

#define ACTION(name, caption_text, function)              \
  static const menu_item name = {.type = MENU_ACTION,     \
                                 .caption = caption_text, \
                                 .action = function}

/* Game */
static void startGameItem(void);
ACTION(start_game, "Start Game", startGameItem);
ACTION(reset_scores, "Reset Scores", resetScores);

/* Game Rules */
OFF_ON(booster, "Booster", "booster_on", resetGame);
OFF_ON(wall_accel, "Wall Acceleration", "wall_accel_on", resetGame);
OFF_ON(wall_buster, "Wall Buster", "wall_buster_on", resetGame);
static const double game_speed_values[] = {5.0, 6.5, 8.5, 12.0};
static const char* const game_speed_labels[] = {"boring",
                                                "normal",
                                                "fast",
                                                "crazy"};
LIST(game_speed,
     "Game speed",
     "speed",
     game_speed_values,
     game_speed_labels,
     resetGame);
static const double bot_skill_values[] = {0, 1, 2, 3};
static const char* const bot_skill_labels[] = {"dumb",
                                               "normal",
                                               "strong",
                                               "the MCP himself"};
LIST(bot_skill,
     "Bot Skill",
     "ai_level",
     bot_skill_values,
     bot_skill_labels,
     nullptr);
static const double arena_size_values[] = {160, 240, 480, 720, 1200};
static const char* const arena_size_labels[] = {"tiny",
                                                "medium",
                                                "big",
                                                "vast",
                                                "extreme"};
LIST(arena_size,
     "Arena Size",
     "grid_size",
     arena_size_values,
     arena_size_labels,
     reloadLevel);
OFF_ON(erase_dead_players, "Erase dead players", "erase_crashed", resetGame);
SUBMENU(game_rules_menu,
        "Game Rules",
        &booster,
        &wall_accel,
        &wall_buster,
        &game_speed,
        &bot_skill,
        &arena_size,
        &erase_dead_players);

/* Play Settings */
OFF_ON(fast_finish, "Fast finish", "fast_finish", nullptr);
static const double camera_mode_values[] = {0, 1, 2, 3, 4};
static const char* const camera_mode_labels[] = {"circling",
                                                 "behind",
                                                 "cockpit",
                                                 "mouse",
                                                 "offset"};
LIST(camera_mode,
     "Camera mode",
     "camType",
     camera_mode_values,
     camera_mode_labels,
     resetCamera);
static const double viewports_values[] = {0, 1, 2, 3};
static const char* const viewports_labels[] = {"single",
                                               "split",
                                               "4 player",
                                               "auto"};
LIST(viewports,
     "Viewports",
     "display_type",
     viewports_values,
     viewports_labels,
     nullptr);
static const double map_values[] = {1, 1.5, 2.6};
static const char* const map_labels[] = {"small", "medium", "huge"};
LIST(map, "2D Map", "map_scale", map_values, map_labels, nullptr);
SUBMENU(game_settings_menu,
        "Play Settings",
        &fast_finish,
        &camera_mode,
        &viewports,
        &map);

/* Configure Players */
static const double player_values[] = {0, 1, 2};
static const char* const player_labels[] = {"Human", "Computer", "None"};
LIST(player1,
     "Player 1",
     "ai_player1",
     player_values,
     player_labels,
     resetGame);
LIST(player2,
     "Player 2",
     "ai_player2",
     player_values,
     player_labels,
     resetGame);
LIST(player3,
     "Player 3",
     "ai_player3",
     player_values,
     player_labels,
     resetGame);
LIST(player4,
     "Player 4",
     "ai_player4",
     player_values,
     player_labels,
     resetGame);
SUBMENU(player_config_menu,
        "Configure Players",
        &player1,
        &player2,
        &player3,
        &player4);

SUBMENU(game_menu,
        "Game",
        &start_game,
        &reset_scores,
        &game_rules_menu,
        &game_settings_menu,
        &player_config_menu);

/* Configure Keys */
#define PLAYER_KEYS(n)                                              \
  KEY(player##n##_left, n, "left", "Turn Left");                    \
  KEY(player##n##_right, n, "right", "Turn Right");                 \
  KEY(player##n##_glance_left, n, "glance_left", "Glance Left");    \
  KEY(player##n##_glance_right, n, "glance_right", "Glance Right"); \
  KEY(player##n##_booster, n, "boost", "Booster");                  \
  KEY(player##n##_wall_buster, n, "bust", "Wall Buster");           \
  SUBMENU(player##n##_key_menu,                                     \
          "Player " #n,                                             \
          &player##n##_left,                                        \
          &player##n##_right,                                       \
          &player##n##_glance_left,                                 \
          &player##n##_glance_right,                                \
          &player##n##_booster,                                     \
          &player##n##_wall_buster)
PLAYER_KEYS(1);
PLAYER_KEYS(2);
PLAYER_KEYS(3);
PLAYER_KEYS(4);
SUBMENU(key_config_menu,
        "Configure Keys",
        &player1_key_menu,
        &player2_key_menu,
        &player3_key_menu,
        &player4_key_menu);

/* Configure Joystick */
static const menu_item joy_threshold = {.type = MENU_SLIDER,
                                        .caption = "Threshold",
                                        .left = joyThresholdDown,
                                        .right = joyThresholdUp,
                                        .read = readJoyThreshold};
SUBMENU(joy_config_menu, "Configure Joystick", &joy_threshold);

/* Controls */
OFF_ON(mouse_lock_ingame, "Lock Mouse in Game", "mouse_lock_ingame", nullptr);
OFF_ON(mouse_invert_x, "Invert Mouse (X)", "mouse_invert_x", nullptr);
OFF_ON(mouse_invert_y, "Invert Mouse (Y)", "mouse_invert_y", nullptr);
SUBMENU(controls_menu,
        "Controls",
        &key_config_menu,
        &joy_config_menu,
        &mouse_lock_ingame,
        &mouse_invert_x,
        &mouse_invert_y);

/* HUD Options */
OFF_ON(hud_speed, "Speed/Turbo", "show_speed", nullptr);
OFF_ON(hud_console, "Console", "show_console", nullptr);
OFF_ON(hud_2d, "2D Map", "show_2d", nullptr);
OFF_ON(fps_counter, "FPS counter", "show_fps", nullptr);
OFF_ON(ai_status, "AI status", "show_ai_status", nullptr);
OFF_ON(scores, "Scores", "show_scores", nullptr);
SUBMENU(hud_menu,
        "HUD Options",
        &hud_speed,
        &hud_console,
        &hud_2d,
        &fps_counter,
        &ai_status,
        &scores);

/* Detail Options */
static const double filtering_values[] = {0, 1, 2, 3};
static const char* const filtering_labels[] = {"nearest",
                                               "linear",
                                               "mipmap",
                                               "trilinear"};
LIST(filtering,
     "Mipmap filter",
     "mipmap_filter",
     filtering_values,
     filtering_labels,
     reloadArtpack);
OFF_ON(alpha_trails, "Transparent trails", "alpha_trails", nullptr);
OFF_ON(halos, "Halos", "show_glow", nullptr);
static const double reflections_values[] = {0.0, 0.1, 0.3, 0.6, 0.8, 1.0, -1};
static const char* const reflections_labels[] = {"off",
                                                 "low",
                                                 "medium",
                                                 "high",
                                                 "very high",
                                                 "perfect mirror",
                                                 "ask artpack"};
LIST(reflections,
     "Reflections",
     "reflection",
     reflections_values,
     reflections_labels,
     nullptr);
OFF_ON(recognizer, "Recognizers", "show_recognizer", nullptr);
static const double lod_values[] = {3, 2, 1, 0};
static const char* const lod_labels[] = {"ugly", "low", "high", "ultra-high"};
LIST(lod, "Cycle Detail", "lod", lod_values, lod_labels, nullptr);
static const double fov_values[] = {60, 75, 90, 105, 120, 165};
static const char* const fov_labels[] =
    {"very narrow", "narrow", "normal", "wide", "ultra-wide", "fish-eye"};
LIST(fov, "Field of View", "fov", fov_values, fov_labels, nullptr);
SUBMENU(details_menu,
        "Detail Options",
        &filtering,
        &alpha_trails,
        &halos,
        &reflections,
        &recognizer,
        &lod,
        &fov);

/* Video */
static const menu_item level = {.type = MENU_SLIDER,
                                .caption = "Level",
                                .left = previousLevel,
                                .right = nextLevel,
                                .read = readLevel,
                                .init = initLevelItem,
                                .action = nextLevel};
static const menu_item artpack = {.type = MENU_SLIDER,
                                  .caption = "Artpack",
                                  .left = previousArtpack,
                                  .right = nextArtpack,
                                  .read = readArtpack,
                                  .init = initArtpackItem,
                                  .action = nextArtpack};
/* windowMode is 0 for fullscreen, 1 for a window; F11, Alt+Enter and the
   desktop's own control change it too */
static const double window_mode_values[] = {1, 0};
LIST(window_mode,
     "Fullscreen",
     "windowMode",
     window_mode_values,
     off_on,
     setFullscreenFromSetting);
ACTION(apply, "Apply Changes", applyVideoChanges);
SUBMENU(video_menu,
        "Video",
        &hud_menu,
        &details_menu,
        &level,
        &artpack,
        &window_mode,
        &apply);

/* Audio */
OFF_ON(music, "Music", "playMusic", updateSettingsCache);
OFF_ON(fx, "Sound FX", "playEffects", nullptr);
static const menu_item music_volume = {.type = MENU_SLIDER,
                                       .caption = "Music Volume",
                                       .left = musicVolumeDown,
                                       .right = musicVolumeUp,
                                       .read = readMusicVolume};
static const menu_item fx_volume = {.type = MENU_SLIDER,
                                    .caption = "FX Volume",
                                    .left = fxVolumeDown,
                                    .right = fxVolumeUp,
                                    .read = readFxVolume};
static const menu_item song = {.type = MENU_SLIDER,
                               .caption = "Song",
                               .left = Sound_previousTrack,
                               .right = Sound_nextTrack,
                               .read = readSong,
                               .action = Sound_nextTrack};
OFF_ON(loop_music, "Loop Music", "loopMusic", nullptr);
SUBMENU(audio_menu,
        "Audio",
        &music,
        &fx,
        &music_volume,
        &fx_volume,
        &song,
        &loop_music);

ACTION(quit, "Quit", quitGame);
SUBMENU(root_menu,
        "",
        &game_menu,
        &video_menu,
        &audio_menu,
        &controls_menu,
        &quit);

/* the warning shown instead when the display has no destination alpha */
static void continueToMainMenu(void);
ACTION(warning_continue, "Continue", continueToMainMenu);
SUBMENU(warning_root_menu, "", &warning_continue, &quit);

/* ---- the state: which tree is shown, and its current submenu ---- */

typedef struct menu_tree {
  const menu_item* root;
  const menu_item* current;
  int active; /* the highlighted item of current, from 0 */
} menu_tree;

static menu_tree main_tree = {.root = &root_menu,
                              .current = &root_menu,
                              .active = 0};
static menu_tree warning_tree = {.root = &warning_root_menu,
                                 .current = &warning_root_menu,
                                 .active = 0};
static menu_tree* tree = &main_tree;
static bool hide_background = false;

/* the item a key prompt is rebinding */
static const menu_item* configured_key = nullptr;

static void startGameItem(void) {
  tree->current = tree->root;
  startGame();
}

static void continueToMainMenu(void) {
  tree = &main_tree;
  hide_background = false;
}

void menu_UseWarningMenu(void) {
  hide_background = true;
  tree = &warning_tree;
}

bool menu_HidesBackground(void) { return hide_background; }

bool menu_AtRoot(void) { return tree->current == tree->root; }

int menu_ItemCount(void) { return tree->current->item_count; }

int menu_ActiveItem(void) { return tree->active; }

const char* menu_ItemCaption(int item) {
  return tree->current->items[item]->caption;
}

void menu_ItemValue(int item, char* buffer, size_t size) {
  const menu_item* const m = tree->current->items[item];
  switch (m->type) {
    case MENU_LIST: {
      const double value = getSettingd(m->setting);
      for (int i = 0; i < m->value_count; i++) {
        if ((float)m->values[i] == (float)value) {
          snprintf(buffer, size, "%s", m->labels[i]);
          return;
        }
      }
      snprintf(buffer, size, "unknown (%.14g)", value);
      return;
    }
    case MENU_KEY:
      snprintf(buffer,
               size,
               "%s",
               nebu_Input_GetKeyname(getKeySetting(m->player, m->key_action)));
      return;
    case MENU_SLIDER:
      m->read(buffer, size);
      return;
    case MENU_SUBMENU:
    case MENU_ACTION:
      snprintf(buffer, size, "%s", "");
      return;
    default:
      assert(0);
      snprintf(buffer, size, "%s", "");
  }
}

/* moves a list item's setting offset values along, wrapping around; a
   setting holding none of the values stays as it is */
static void cycleList(const menu_item* m, int offset) {
  const double value = getSettingd(m->setting);
  for (int i = 0; i < m->value_count; i++) {
    if ((float)m->values[i] != (float)value) continue;
    int index = i + offset;
    if (index >= m->value_count || index < 0) {
      index = offset < 1 ? m->value_count - 1 : 0;
    }
    setSettingd(m->setting, m->values[index]);
    if (m->stored != nullptr) m->stored();
    return;
  }
}

static void enterSubmenu(const menu_item* submenu) {
  tree->current = submenu;
  tree->active = 0;
  for (int i = 0; i < submenu->item_count; i++) {
    if (submenu->items[i]->init != nullptr) submenu->items[i]->init();
  }
}

void menu_Action(void) {
  const menu_item* const m = tree->current->items[tree->active];
  switch (m->type) {
    case MENU_SUBMENU:
      enterSubmenu(m);
      return;
    case MENU_LIST:
      cycleList(m, 1);
      return;
    case MENU_SLIDER:
    case MENU_ACTION:
      if (m->action != nullptr) m->action();
      return;
    case MENU_KEY:
      configured_key = m;
      nebu_System_ExitLoop(eSRC_GUI_Prompt);
      return;
    default:
      assert(0);
  }
}

void menu_Left(void) {
  const menu_item* const m = tree->current->items[tree->active];
  switch (m->type) {
    case MENU_LIST:
      cycleList(m, -1);
      return;
    case MENU_SLIDER:
      if (m->left != nullptr) m->left();
      return;
    case MENU_SUBMENU:
    case MENU_KEY:
    case MENU_ACTION:
      return;
    default:
      assert(0);
  }
}

void menu_Right(void) {
  const menu_item* const m = tree->current->items[tree->active];
  switch (m->type) {
    case MENU_LIST:
      cycleList(m, 1);
      return;
    case MENU_SLIDER:
      if (m->right != nullptr) m->right();
      return;
    case MENU_SUBMENU:
    case MENU_KEY:
    case MENU_ACTION:
      return;
    default:
      assert(0);
  }
}

void menu_Next(void) {
  tree->active = (tree->active + 1) % tree->current->item_count;
}

void menu_Previous(void) {
  tree->active = (tree->active + tree->current->item_count - 1) %
                 tree->current->item_count;
}

/* the submenu that holds child, searching from menu; nullptr if none */
static const menu_item* findParent(const menu_item* menu,
                                   const menu_item* child) {
  for (int i = 0; i < menu->item_count; i++) {
    const menu_item* const item = menu->items[i];
    if (item == child) return menu;
    if (item->type == MENU_SUBMENU) {
      const menu_item* const parent = findParent(item, child);
      if (parent != nullptr) return parent;
    }
  }
  return nullptr;
}

void menu_GotoParent(void) {
  const menu_item* const parent = findParent(tree->root, tree->current);
  assert(parent != nullptr);
  tree->current = parent;
  tree->active = 0;
}

void menu_SetConfiguredKey(int key) {
  assert(configured_key != nullptr);
  setKeySetting(configured_key->player, configured_key->key_action, key);
}
