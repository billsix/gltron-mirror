#include "game/gltron.h"
#include "filesystem/path.h"
#include "Nebu_filesystem.h"
#include "audio/audio.h"
#include "audio/sound_glue.h"
#include "configuration/settings.h"
#include <stdlib.h>
#include <string.h>

#define NUM_GAME_FX 3

static const char* const game_fx_names[] = {

#if 1
    "game_engine.wav",
    "game_crash.wav",
    "game_recognizer.wav"
#else
    "game_engine.ogg",
    "game_crash.ogg",
    "game_recognizer.ogg"
#endif
};
static_assert(sizeof game_fx_names / sizeof game_fx_names[0] == NUM_GAME_FX,
              "one file name per sound effect");

void Sound_loadFX(void) {
  int i;
  char* path;

  for (i = 0; i < NUM_GAME_FX; i++) {
    path = getPath(PATH_DATA, game_fx_names[i]);
    if (path) {
      Audio_LoadSample(path, i);
      free(path);
    } else {
      fprintf(stderr,
              "[error] can't load sound fx file %s\n",
              game_fx_names[i]);
      exit(1);  // FIXME: handle missing fx somewhere else
    }
  }
}

void Sound_reloadTrack(void) {
  const char* const song = getSettings("current_track");
  fprintf(stderr, "[sound] loading song %s\n", song);
  char* const path = getPath(PATH_MUSIC, song);
  if (path == nullptr) {
    fprintf(stderr, "[sound] can't find song...exiting\n");
    exit(1);  // FIXME: handle missing song somewhere else
  }
  Sound_load(path);
  Sound_play();

  free(path);
}

void Sound_shutdown(void) { Audio_Quit(); }

void Sound_load(const char* name) { Audio_LoadMusic(name); }

void Sound_play(void) {
  Audio_SetMusicVolume(getSettingf("musicVolume"));
  Audio_PlayMusic();
  return;
}

void Sound_stop(void) { Audio_StopMusic(); }

void Sound_idle(void) { Audio_Idle(); }

void Sound_setMusicVolume(float volume) {
  if (volume > 1) volume = 1;
  if (volume < 0) volume = 0;
  Audio_SetMusicVolume(volume);
}

void Sound_setFxVolume(float volume) {
  if (volume > 1) volume = 1;
  if (volume < 0) volume = 0;
  Audio_SetFxVolume(volume);
}

/* the music files, and the one current_track names */
static char** tracks = nullptr;
static int track_count = 0;
static int current_track_index = 0;

static void setupSoundTrack(void) {
  for (int i = 0; i < track_count; i++) {
    printf("[sound] found track '%s'\n", tracks[i]);
    if (strcmp(tracks[i], getSettings("current_track")) == 0) {
      current_track_index = i;
      return;
    }
  }
  setSettings("current_track", tracks[0]);
  current_track_index = 0;
}

void Sound_nextTrack(void) {
  current_track_index = (current_track_index + 1) % track_count;
  setSettings("current_track", tracks[current_track_index]);
  Sound_reloadTrack();
}

void Sound_previousTrack(void) {
  current_track_index = (current_track_index + track_count - 1) % track_count;
  setSettings("current_track", tracks[current_track_index]);
  Sound_reloadTrack();
}

void Sound_initTracks(void) {
  const nebu_List* p;
  int i;

  const char* const music_path = getDirectory(PATH_MUSIC);
  nebu_List* const soundList = readDirectoryContents(music_path, nullptr);
  if (soundList->next == nullptr) {
    fprintf(stderr, "[sound] no music files found...exiting\n");
    exit(1);  // FIXME: handle missing songs somewhere else
  }

  i = 0;
  for (p = soundList; p->next != nullptr; p = p->next) i++;
  tracks = malloc((size_t)i * sizeof(char*));
  track_count = 0;
  for (p = soundList; p->next != nullptr; p = p->next) {
    // bugfix: filter track list to readable files (and without directories)
    char* const path = getPossiblePath(PATH_MUSIC, (char*)p->data);
    if (path != nullptr && nebu_FS_Test(path)) {
      tracks[track_count++] = p->data;
    } else {
      free(p->data);
    }
    free(path);
  }
  nebu_List_Free(soundList);
  setupSoundTrack();
}

void Sound_setup(void) {
  printf("[sound] initializing sound\n");

  Audio_Init();
  Sound_loadFX();
  Audio_LoadPlayers();
  Sound_setFxVolume(getSettingf("fxVolume"));
  Sound_reloadTrack();
  Sound_setMusicVolume(getSettingf("musicVolume"));
  Audio_Start();
}
