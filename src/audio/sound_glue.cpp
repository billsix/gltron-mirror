#include "audio/sound_glue.h"

/* HandmadeMath.h has C++-only overloaded functions; if it's first pulled in
 * from inside an `extern "C"` block (via the C headers below transitively
 * including nebu_geom.h), those overloads collide because C has no
 * overloading. Include it here under C++ linkage so its overloads register
 * first; the include guard then no-ops the later transitive inclusion. */
#include <HandmadeMath.h>

extern "C" {
#include "game/game.h"
#include "video/recognizer.h"
#include "scripting/nebu_scripting.h"
#include "video/video.h"
#include "game/camera.h"
#include "game/game_data.h"
#include "configuration/settings.h"
}

#include "Nebu_audio.h"

#include <SDL3/SDL.h>
#include <SDL3_sound/SDL_sound.h>

#include "base/nebu_debug_memory.h"

// Length of the heap buffers that hold a sound source's name; shared by the
// allocation and the snprintf bound so the size lives in exactly one place.
static const size_t kSoundSourceNameLen = 32;

static Sound::System* sound = nullptr;
static Sound::SourceMusic* music = nullptr;
static Sound::SourceSample* sample_crash = nullptr;
static Sound::SourceSample* sample_engine = nullptr;
static Sound::SourceSample* sample_recognizer = nullptr;
static SDL_AudioStream* audio_stream = nullptr;

static Sound::Source3D* players[PLAYERS];
static Sound::Source3D* recognizerEngine;

#define TURNLENGTH 250.0f

[[maybe_unused]] static void output_decoders(void) {
  const Sound_DecoderInfo** const rc = Sound_AvailableDecoders();
  const Sound_DecoderInfo** i;
  const char** ext;

  printf("Supported sound formats:\n");
  if (rc == nullptr)
    printf(" * Apparently, NONE!\n");
  else {
    for (i = rc; *i != nullptr; i++) {
      printf(" * %s\n", (*i)->description);
      for (ext = (*i)->extensions; *ext != nullptr; ext++)
        printf("   File extension \"%s\"\n", *ext);
      printf("   Written by %s.\n   %s\n\n", (*i)->author, (*i)->url);
    } /* for */
  } /* else */

  printf("\n");
} /* output_decoders */

extern "C" {

void Audio_EnableEngine(void) {
  int i;
  for (i = 0; i < game->players; i++)
    if (game->player[i].data->speed > 0) Audio_StartEngine(i);
  sample_engine->Start();
  if (gSettingsCache.show_recognizer) sample_recognizer->Start();
  // printf("[audio] turning on engine sound\n");
}

void Audio_DisableEngine(void) {
  sample_engine->Stop();
  sample_recognizer->Stop();
  // printf("[audio] turning off engine sound\n");
}

void Audio_Idle(void) {
  // iterate over all the players and update the engines
  if (sample_engine->IsPlaying()) {
    for (int i = 0; i < PLAYERS; i++) {
      const Player* p;
      Sound::Source3D* p3d;
      float x, y;
      p3d = players[i];
      p = game->player + i;
      getPositionFromIndex(&x, &y, i);
      p3d->_location = HMM_V3(x, y, 0);
      float V = p->data->speed;

      int dt = (int)(game2->time.current - p->data->turn_time);
      if (dt < TURN_LENGTH) {
        float t = (float)dt / TURNLENGTH;

        float vx = (1 - t) * dirsX[p->data->last_dir] + t * dirsX[p->data->dir];
        float vy = (1 - t) * dirsY[p->data->last_dir] + t * dirsY[p->data->dir];
        p3d->_velocity = HMM_V3(V * vx, V * vy, 0);
      } else {
        p3d->_velocity =
            HMM_V3(V * dirsX[p->data->dir], V * dirsY[p->data->dir], 0);
      }
      if (i == 0) {
        if (p->data->boost_enabled) {
          ((Sound::SourceEngine*)p3d)->_speedShift = 1.2f;
        } else {
          ((Sound::SourceEngine*)p3d)->_speedShift = 1.0f;
        }
        ((Sound::SourceEngine*)p3d)->_pitchShift =
            p->data->speed / getSettingf("speed");
      }

#if 0
				if(i == 0) {
					if( dt < TURNLENGTH ) {
						float t = (float)dt / TURNLENGTH;
						float speedShift = ( 1 - t ) * 0.4 + t * 0.3;
						float pitchShift = ( 1 - t ) * 0.9 + t * 1.0;
						( (Sound::SourceEngine*) p3d )->_speedShift = speedShift;
						( (Sound::SourceEngine*) p3d )->_pitchShift = pitchShift;
					} else {
						( (Sound::SourceEngine*) p3d )->_speedShift = 0.3;
						( (Sound::SourceEngine*) p3d )->_pitchShift = 1.0;
					}
				}
#endif
    }
  }

  if (sample_recognizer->IsPlaying()) {
    if (gSettingsCache.show_recognizer) {
      vec2 p, v;
      getRecognizerPositionVelocity(&p, &v);
      // recognizerEngine->_location = Vector3(p.x, p.y, RECOGNIZER_HEIGHT);
      recognizerEngine->_location = HMM_V3(p.X, p.Y, 10.0f);
      recognizerEngine->_velocity = HMM_V3(v.X, v.Y, 0);
    }
  }

  if (music && !music->IsPlaying()) {
    // check if music is enabled. if it is, advance to
    // next song
    if (gSettingsCache.playMusic) {
      scripting_Run("nextTrack()");
    }
  }

  Sound::Listener& listener = sound->GetListener();

  /* camera.cam and camera.target are float[3]; HMM has no array-ctor so spell
     out the components. */
  const float* const cam = gPlayerVisuals[0].camera.cam;
  const float* const tgt = gPlayerVisuals[0].camera.target;
  listener._location = HMM_V3(cam[0], cam[1], cam[2]);
  HMM_Vec3 v1 = HMM_V3(tgt[0], tgt[1], tgt[2]);
  HMM_Vec3 v2 = HMM_V3(cam[0], cam[1], cam[2]);
  listener._direction = v1 - v2;

  // listener._location = players[0]->_location;
  // listener._direction = players[0]->_velocity;
  listener._velocity = players[0]->_velocity;

  listener._up = HMM_V3(0, 0, 1);

  sound->SetMixMusic(gSettingsCache.playMusic);
  sound->SetMixFX(gSettingsCache.playEffects);
  sound->Idle();
}

void Audio_CrashPlayer(int player) {
  Sound::SourceCopy* const copy = new Sound::SourceCopy(sample_crash);
  copy->Start();
  copy->SetRemovable();
  copy->SetType(Sound::eSoundFX);
  sound->AddSource(copy);
}

void Audio_Init(void) {
  Sound_Init();  // Init SDL_Sound

  /* SDL3 SDL_AudioSpec is just {format, channels, freq} — no callback or
     buffer-size fields. The callback is attached by SDL_OpenAudioDeviceStream
     on the resulting SDL_AudioStream. */
  SDL_AudioSpec* const spec = new SDL_AudioSpec;
  spec->freq = 22050;
  spec->format = SDL_AUDIO_S16;
  spec->channels = 2;

  sound = new Sound::System(spec);

  audio_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                           spec,
                                           sound->GetCallback(),
                                           sound);
  if (audio_stream == nullptr) {
    fprintf(stderr, "[error] %s\n", SDL_GetError());
    sound->SetStatus(Sound::eUninitialized);
  } else {
    sound->SetStatus(Sound::eInitialized);
  }
  sound->SetMixMusic(gSettingsCache.playMusic);
  sound->SetMixFX(gSettingsCache.playEffects);
}

void Audio_Start(void) {
  if (audio_stream) SDL_ResumeAudioStreamDevice(audio_stream);
}

void Audio_Quit(void) {
  if (audio_stream) {
    SDL_PauseAudioStreamDevice(audio_stream);
    SDL_DestroyAudioStream(audio_stream);
    audio_stream = nullptr;
  }
  Sound_Quit();
  if (sound) {
    delete sound;
    sound = nullptr;
  }
  if (sample_crash) {
    delete sample_crash;
    sample_crash = nullptr;
  }
  if (sample_engine) {
    delete sample_engine;
    sample_engine = nullptr;
  }
  if (sample_recognizer) {
    delete sample_recognizer;
    sample_recognizer = nullptr;
  }
}

void Audio_LoadMusic(const char* name) {
  if (music != nullptr) {
    music->Stop();
    music->SetRemovable();
  }
  music = new Sound::SourceMusic(sound);
  music->Load(name);
  if (getSettingi("loopMusic")) music->SetLoop(255);
  music->SetType(Sound::eSoundMusic);

  char* const sname = new char[kSoundSourceNameLen];
  snprintf(sname, kSoundSourceNameLen, "music");
  music->SetName(sname);
  sound->AddSource(music);
}

void Audio_PlayMusic(void) { music->Start(); }

void Audio_StopMusic(void) { music->Stop(); }

void Audio_SetMusicVolume(float volume) { music->SetVolume(volume); }

void Audio_SetFxVolume(float volume) {
  sample_engine->SetVolume(volume);
  sample_crash->SetVolume(volume);
  if (volume > 0.8f)
    sample_recognizer->SetVolume(volume);
  else
    sample_recognizer->SetVolume(volume * 1.25f);
}

void Audio_StartEngine(int iPlayer) { players[iPlayer]->Start(); }

void Audio_StopEngine(int iPlayer) { players[iPlayer]->Stop(); }

void Audio_LoadPlayers(void) {
  for (int i = 0; i < PLAYERS; i++) {
    if (i != 0) {
      players[i] = new Sound::Source3D(sound, sample_engine);
      players[i]->SetType(Sound::eSoundFX);
      sound->AddSource(players[i]);

      char* const name = new char[kSoundSourceNameLen];
      snprintf(name, kSoundSourceNameLen, "player %d", i);
      players[i]->SetName(name);

    } else {
      players[i] = new Sound::SourceEngine(sound, sample_engine);
      players[i]->SetType(Sound::eSoundFX);
      sound->AddSource(players[i]);

      char* const name = new char[kSoundSourceNameLen];
      snprintf(name, kSoundSourceNameLen, "player %d", i);
      players[i]->SetName(name);
    }
  }
  recognizerEngine = new Sound::Source3D(sound, sample_recognizer);
  recognizerEngine->SetType(Sound::eSoundFX);
  recognizerEngine->Start();
  sound->AddSource(recognizerEngine);

  char* const name = new char[kSoundSourceNameLen];
  snprintf(name, kSoundSourceNameLen, "recognizer");
  recognizerEngine->SetName(name);
}

void Audio_LoadSample(const char* name, int number) {
  switch (number) {
    case 0:
      sample_engine = new Sound::SourceSample(sound);
      sample_engine->Load(name);
      break;
    case 1:
      sample_crash = new Sound::SourceSample(sound);
      sample_crash->Load(name);
      break;
    case 2:
      sample_recognizer = new Sound::SourceSample(sound);
      sample_recognizer->Load(name);
      break;
    default:
      /* programmer error, but non-critical */
      fprintf(stderr, "[error] unkown sample %d: '%s'\n", number, name);
  }
}
}
