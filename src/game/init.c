#include "filesystem/path.h"
#include "filesystem/dirsetup.h"
#include "game/engine.h"
#include "game/init.h"
#include "game/gltron.h"
#include "game/game.h"
#include "game/resource.h"
#include "input/input.h"
#include "base/nebu_system.h"
#include "audio/audio.h"
#include "audio/nebu_audio_system.h"
#include "configuration/settings.h"
#include "configuration/configuration.h"
#include "video/nebu_video_system.h"
#include "filesystem/nebu_filesystem.h"
#include "input/nebu_input_system.h"
#include "video/video.h"
#include "game/menus.h"

#include <assert.h>

void initFilesystem(int argc, const char* argv[]);

void exitSubsystems(void) {
  Sound_shutdown();
  freeVideoData();
  if (gWorld) video_FreeLevel(gWorld);
  game_FreePlayers(game, game2);
  nebu_FS_ClearAllPaths();
  resource_FreeAll();
  nebu_System_Shutdown();
}

void initSubsystems(int argc, const char* argv[]) {
  nebu_Init();

  initFilesystem(argc, argv);

  initConfiguration(argc, argv);

  loadLevel();

  initGame();
  initVideo();
  initAudio();
  initInput();
}

void initFilesystem(int argc, const char* argv[]) {
  dirSetup(argv[0]);
  assert(argc == 1);
}

/* the version of the settings; an older RC_NAME is replaced by the
   defaults */
static const float app_version = 0.714f;

void initConfiguration(int argc, const char* argv[]) {
  loadDefaultSettings();
  artpack_LoadDefaults();

  /* go for .gltronrc (or whatever is defined in RC_NAME) */
  {
    char* path;
    path = getPossiblePath(PATH_PREFERENCES, RC_NAME);
    if (path != nullptr) {
      if (nebu_FS_Test(path)) {
        printf("[status] loading settings from %s\n", path);
        loadSettingsFile(path);
      } else {
        printf("[error] cannot load %s from %s\n", RC_NAME, path);
      }
      free(path);
    } else {
      printf("[fatal] can't get valid pref path for %s\n", RC_NAME);
      exit(1);  // something is seriously wrong
    }
  }

  {
    float ini_version = 0;
    if (isSetting("version")) ini_version = getSettingf("version");
    if (ini_version < app_version) {
      loadDefaultSettings();
      artpack_LoadDefaults();
      printf(
          "[warning] old config file version %f found, app version is %f, "
          "overriding using defaults\n",
          ini_version,
          app_version);
      setSettingf("version", app_version);
    }
  }
  // check if config is valid
  if (!settingsFileIsComplete()) {
    printf("[warning] defunct config file found, overriding using defaults\n");
    loadDefaultSettings();
    artpack_LoadDefaults();
  }

  /* parse any comandline switches overrinding the loaded settings */
  parse_args(argc, argv);

  /* sanity check some settings */
  checkSettings();

  setupArtpacks();
  setupLevels();

  /* intialize the settings cache, remember to do that everytime you
     change something */
  updateSettingsCache();
}

void initVideo(void) {
  nebu_Video_Init();

  initVideoData();
  initArtpacks();

  setupDisplay();
}

void initAudio(void) {
  nebu_Audio_Init();
  /* probe for artpacks & songs */
  Sound_initTracks();
  Sound_setup();
}

void initGame(void) {
  /* initialize the rest of the game's datastructures */
  game_CreatePlayers(PLAYERS, &game, &game2);
  initGameLevel();
  resetScores();
}

void initInput(void) {
  nebu_Input_Init();

  gInput.mouse1 = 0;
  gInput.mouse2 = 0;
}
