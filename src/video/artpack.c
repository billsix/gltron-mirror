#include "video/video.h"
#include "game/game.h"
#include "game/resource.h"
#include "filesystem/path.h"
#include "base/util.h"
#include "video/video_level.h"
#include "configuration/settings.h"

#include "Nebu_scripting.h"
#include "Nebu_filesystem.h"

#include <string.h>
#include <assert.h>

#include <base/nebu_debug_memory.h>

ArtpackColors gArtpackColors;

/* what every art pack starts from */
static const ArtpackColors default_colors = {
    .menu_item = {1, 1, 1, 1},
    .menu_item_active1 = {.5f, 1, 0, 1},
    .menu_item_active2 = {1, 0, 0, 1},
    .model_diffuse = {{1.000f, 0.550f, 0.140f, 1.000f},
                      {0.750f, 0.020f, 0.020f, 1.000f},
                      {0.120f, 0.520f, 0.600f, 1.000f},
                      {0.800f, 0.800f, 0.800f, 1.000f}},
    .model_specular = {{0.500f, 0.500f, 0.000f, 1.000f},
                       {0.750f, 0.020f, 0.020f, 1.000f},
                       {0.120f, 0.520f, 0.600f, 1.000f},
                       {1.000f, 1.000f, 1.000f, 1.000f}},
    .trail_diffuse = {{1.000f, 0.850f, 0.140f, 0.600f},
                      {0.750f, 0.020f, 0.020f, 0.600f},
                      {0.120f, 0.520f, 0.600f, 0.600f},
                      {0.700f, 0.700f, 0.700f, 0.600f}},
    .clear_color = {0, 0, 0, 0}};

typedef struct artpack_setting {
  const char* name;
  float value;
} artpack_setting;

static const artpack_setting default_video_settings[] = {
    {"show_floor_texture", 1},
    {"show_wall", 1},
    {"show_crash_texture", 1},
    {"show_skybox", 1},
    {"show_decals", 1},
    {"stretch_textures", 1},
    {"reflection", 0.0f}};

/* An art pack's changes to the defaults: to a saved setting or to a video
   setting. The art packs not listed (default, arcade_spots) change
   nothing. */
typedef enum artpack_target {
  ARTPACK_SETTING,
  ARTPACK_VIDEO_SETTING
} artpack_target;

typedef struct artpack_override {
  artpack_target target;
  const char* name;
  float value;
} artpack_override;

static const artpack_override biohazard_overrides[] = {
    {ARTPACK_SETTING, "show_gl_logo", 0}};
static const artpack_override classic_overrides[] = {
    {ARTPACK_SETTING, "show_gl_logo", 1},
    {ARTPACK_VIDEO_SETTING, "reflection", .1f}};
static const artpack_override metalTron_overrides[] = {
    {ARTPACK_SETTING, "show_skybox", 1}};

#define COUNT_OF(array) ((int)(sizeof(array) / sizeof((array)[0])))

static const struct {
  const char* name;
  int count;
  const artpack_override* overrides;
} artpack_overrides[] = {
    {"biohazard", COUNT_OF(biohazard_overrides), biohazard_overrides},
    {"classic", COUNT_OF(classic_overrides), classic_overrides},
    {"metalTron", COUNT_OF(metalTron_overrides), metalTron_overrides}};

void artpack_LoadDefaults(void) {
  gArtpackColors = default_colors;
  for (int i = 0; i < COUNT_OF(default_video_settings); i++) {
    setVideoSettingf(default_video_settings[i].name,
                     default_video_settings[i].value);
  }
}

void artpack_LoadSettings(const char* name) {
  artpack_LoadDefaults();
  for (int i = 0; i < COUNT_OF(artpack_overrides); i++) {
    if (strcmp(artpack_overrides[i].name, name) != 0) continue;
    for (int j = 0; j < artpack_overrides[i].count; j++) {
      const artpack_override* const o = &artpack_overrides[i].overrides[j];
      switch (o->target) {
        case ARTPACK_SETTING:
          setSettingf(o->name, o->value);
          break;
        case ARTPACK_VIDEO_SETTING:
          setVideoSettingf(o->name, o->value);
          break;
        default:
          assert(0);
      }
    }
  }
}

void initArtpacks(void) {
  nebu_List* artList;
  nebu_List* p;
  int i;

  const char* const art_path = getDirectory(PATH_ART);
  artList = readDirectoryContents(art_path, nullptr);
  if (artList->next == nullptr) {
    fprintf(stderr, "[fatal] no art files found...exiting\n");
    exit(1); /* OK: critical, installation corrupt */
  }

  i = 1;
  for (p = artList; p->next != nullptr; p = p->next) {
    scripting_RunFormat("artpacks[%d] = \"%s\"", i, (char*)p->data);
    free(p->data);
    i++;
  }
  nebu_List_Free(artList);
  scripting_Run("setupArtpacks()");
}

void artpack_LoadSurfaces(void) {
  // char *pHUDNames[eHUDElementCount] = {
  const char* pHUDNames[] = {"hud-speed.png",
                             "hud-mask-speed.png",
                             "hud-mask-turbo.png",
                             "hud-ai.png",
                             "hud-map.png",
                             "hud-scores.png",
                             "hud-fps.png",
                             "hud-buster.png",
                             "hud-mask-buster.png"};
  int i;
  for (i = 0; i < eHUDElementCount; i++) {
    char* path = nebu_FS_GetPath(PATH_ART, pHUDNames[i]);
    assert(!gpTokenHUD[i]);

    gpTokenHUD[i] = resource_GetToken(path, eRT_2d);
    if (!gpTokenHUD[i]) {
      fprintf(stderr,
              "fatal: failed loading art %s, exiting...\n",
              pHUDNames[i]);
      exit(1); /* OK: critical, installation corrupt */
    }
    free(path);
  }
}

void artpack_UnloadSurfaces() {
  int i;

  for (i = 0; i < eHUDElementCount; i++) {
    if (gpTokenHUD[i]) resource_Free(gpTokenHUD[i]);
    gpTokenHUD[i] = 0;
  }
}

void loadArt(void) {
  // the default art settings, then the current art pack's
  artpack_LoadSettings(getSettings("current_artpack"));

  initTexture(gScreen);
  fprintf(stderr, "[status] done loading textures...\n");
  initFonts();
  fprintf(stderr, "[status] done loading fonts...\n");

  artpack_LoadSurfaces();

  video_LoadLevel();
  fprintf(stderr, "[status] done loading level...\n");
}

void reloadArt(void) {
  printf("[status] reloading art\n");
  deleteTextures(gScreen);
  loadArt();
}
