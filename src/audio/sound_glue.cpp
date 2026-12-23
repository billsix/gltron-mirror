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
#include "audio/audio.h"
#include "video/video.h"
#include "game/camera.h"
#include "game/game_data.h"
#include "configuration/settings.h"
}

#include <SDL3/SDL.h>
#include <SDL3_mixer/SDL_mixer.h>

#include <math.h>
#include <stdio.h>

/* The game's sound, on SDL3_mixer: one mixer on the default playback device,
   one track for the music, one looping engine track per player, one for the
   recognizer, and a few tracks for crash sounds. SDL3_mixer decodes the .it
   music (through libxmp) and the .wav effects, resamples and mixes. What it
   does not do is gltron's own 3D model, so Audio_Idle computes it for every
   engine track each frame, as the nebu mixer did per mixed chunk: panning
   between the listener's left and right, a volume that falls off with
   distance, and a Doppler pitch shift from the source's and the listener's
   velocities (source_Modifiers below), applied with the track's stereo
   gains, gain and frequency ratio. */

static MIX_Mixer* mixer = nullptr;

static MIX_Audio* audio_engine = nullptr;
static MIX_Audio* audio_crash = nullptr;
static MIX_Audio* audio_recognizer = nullptr;
static MIX_Audio* audio_music = nullptr;

static MIX_Track* music = nullptr;
static MIX_Track* players[PLAYERS];
static MIX_Track* recognizer = nullptr;
// a crash sound plays to its end on its own track; four players crash at
// most four at a time
static MIX_Track* crashes[PLAYERS];

/* What the game asked for, applied to the tracks by Audio_Idle. */
// in a running game
static bool engines_enabled = false;
// a player's cycle is moving
static bool player_engine[PLAYERS];
// a song plays, or is paused only because music is switched off
static bool music_playing = false;
static float music_volume = 0.5f;
static float crash_volume = 0.5f;

/* A sound source in the arena: where it is and how fast it moves. */
typedef struct {
  HMM_Vec3 location;
  HMM_Vec3 velocity;
} Source3D;

static Source3D player_sources[PLAYERS];
static Source3D recognizer_source;

/* The listener: the first player's camera. */
static struct {
  HMM_Vec3 location;
  HMM_Vec3 velocity;
  HMM_Vec3 direction;
  HMM_Vec3 up;
} listener;

/* The first player's engine is louder when boosting and higher with speed. */
static float engine_speed_shift = 1.0f;
static float engine_pitch_shift = 1.0f;

/* libxmp, which decodes the .it music for SDL3_mixer, renders it about 4 dB
   louder than SDL3_sound did under the nebu mixer (RMS 1.63 times higher,
   measured on the menu music, recorded in
   tasks/archive/2026/12/22/nebu-audio-to-sdl3-mixer.md). The music track's
   gain is scaled by this so the music sits where it did against the effects. */
#define MUSIC_GAIN_MATCH 0.614f

#define TURNLENGTH 250.0f
// speed of sound, in arena units per second, for the Doppler shift
#define USOUND 50
// a source closer to the listener than this is heard centred, unshifted
#define EPSILON 0.1f
// below this volume an engine is silent
#define SOUND_VOL_THRESHOLD 0.1
// the distance (raised to the power 1.8) up to which a source is at full volume
#define VOLSCALE_BASE 1000

typedef struct {
  float pan;     // -1 left, 0 centre, 1 right
  float volume;  // distance attenuation, 0 to 1
  float shift;   // frequency ratio, 0.5 to 1.5
} Modifiers;

/* How a source sounds from the listener: its panning, its volume and its
   Doppler shift. */
static Modifiers source_Modifiers(const Source3D* source) {
  if (HMM_LenV3(source->location - listener.location) < EPSILON) {
    // centred, full volume, unshifted
    // designated-init-check: ok -- C++17 has no designated initializers
    return Modifiers{0.0f, 1.0f, 1.0f};
  }

  const HMM_Vec3 direction = HMM_NormV3(listener.direction);
  const HMM_Vec3 up = HMM_NormV3(listener.up);
  const HMM_Vec3 left = HMM_NormV3(HMM_Cross(direction, up));

  Modifiers modifiers;

  /* panning: the source's direction projected into the listener's horizontal
     plane; straight ahead or behind is centred, to the side is fully left or
     right */
  const HMM_Vec3 target = source->location - listener.location;
  const HMM_Vec3 target_planar =
      HMM_NormV3(left * HMM_DotV3(target, left) +
                 direction * HMM_DotV3(target, direction));
  modifiers.pan = 1 - fabsf(HMM_DotV3(target_planar, direction));
  if (HMM_DotV3(target_planar, left) < 0) modifiers.pan = -modifiers.pan;

  /* attenuation */
  const float target_length = HMM_LenV3(target);
  const float fall_off = powf(target_length, 1.8f);
  modifiers.volume =
      (fall_off > VOLSCALE_BASE) ? (VOLSCALE_BASE / fall_off) : 1.0f;

  /* Doppler */
  modifiers.shift =
      (USOUND + HMM_DotV3(listener.velocity, target) / target_length) /
      (USOUND + HMM_DotV3(source->velocity, target) / target_length);
  if (modifiers.shift < 0.5f) {
    printf("clamping fShift from %.2f to 0.5\n", modifiers.shift);
    modifiers.shift = 0.5f;
  }
  if (modifiers.shift > 1.5f) {
    printf("clamping fShift from %.2f to 1.5\n", modifiers.shift);
    modifiers.shift = 1.5f;
  }
  return modifiers;
}

/* Plays a track, or keeps it playing, while `audible`; pauses it otherwise.
   A track started here loops forever. */
static void track_PlayWhile(MIX_Track* track, bool audible) {
  if (!audible) {
    if (MIX_TrackPlaying(track)) MIX_PauseTrack(track);
  } else if (MIX_TrackPaused(track)) {
    MIX_ResumeTrack(track);
  } else if (!MIX_TrackPlaying(track)) {
    const SDL_PropertiesID options = SDL_CreateProperties();
    SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, -1);
    MIX_PlayTrack(track, options);
    SDL_DestroyProperties(options);
  }
}

/* Sets an engine track's panning, volume and pitch from its source.
   `volume_scale` and `pitch_scale` are the first player's boost and speed
   factors (1 for the other sources). */
static void track_Place(MIX_Track* track,
                        const Source3D* source,
                        float volume_scale,
                        float pitch_scale) {
  const Modifiers modifiers = source_Modifiers(source);
  const float volume = modifiers.volume * volume_scale;
  // a quiet engine is not mixed at all
  MIX_SetTrackGain(track, volume > SOUND_VOL_THRESHOLD ? volume : 0.0f);
  // panning splits the volume between the channels: centred is half each
  MIX_StereoGains gains;
  gains.left = (1.0f - modifiers.pan) / 2.0f;
  gains.right = (1.0f + modifiers.pan) / 2.0f;
  MIX_SetTrackStereo(track, &gains);
  MIX_SetTrackFrequencyRatio(track, modifiers.shift * pitch_scale);
}

extern "C" {

void Audio_EnableEngine(void) {
  int i;
  for (i = 0; i < game->players; i++)
    if (game->player[i].data->speed > 0) Audio_StartEngine(i);
  engines_enabled = true;
  // printf("[audio] turning on engine sound\n");
}

void Audio_DisableEngine(void) {
  engines_enabled = false;
  // printf("[audio] turning off engine sound\n");
}

void Audio_Idle(void) {
  if (mixer == nullptr) return;

  // iterate over all the players and update the engines
  if (engines_enabled) {
    for (int i = 0; i < PLAYERS; i++) {
      const Player* const p = game->player + i;
      float x, y;
      getPositionFromIndex(&x, &y, i);
      player_sources[i].location = HMM_V3(x, y, 0);
      float V = p->data->speed;

      int dt = (int)(game2->time.current - p->data->turn_time);
      if (dt < TURN_LENGTH) {
        float t = (float)dt / TURNLENGTH;

        float vx = (1 - t) * dirsX[p->data->last_dir] + t * dirsX[p->data->dir];
        float vy = (1 - t) * dirsY[p->data->last_dir] + t * dirsY[p->data->dir];
        player_sources[i].velocity = HMM_V3(V * vx, V * vy, 0);
      } else {
        player_sources[i].velocity =
            HMM_V3(V * dirsX[p->data->dir], V * dirsY[p->data->dir], 0);
      }
      if (i == 0) {
        engine_speed_shift = p->data->boost_enabled ? 1.2f : 1.0f;
        engine_pitch_shift = p->data->speed / getSettingf("speed");
      }
    }

    if (gSettingsCache.show_recognizer) {
      vec2 p, v;
      getRecognizerPositionVelocity(&p, &v);
      recognizer_source.location = HMM_V3(p.X, p.Y, 10.0f);
      recognizer_source.velocity = HMM_V3(v.X, v.Y, 0);
    }
  }

  /* camera.cam and camera.target are float[3]; HMM has no array-ctor so spell
     out the components. */
  const float* const cam = gPlayerVisuals[0].camera.cam;
  const float* const tgt = gPlayerVisuals[0].camera.target;
  listener.location = HMM_V3(cam[0], cam[1], cam[2]);
  listener.direction =
      HMM_V3(tgt[0], tgt[1], tgt[2]) - HMM_V3(cam[0], cam[1], cam[2]);
  listener.velocity = player_sources[0].velocity;
  listener.up = HMM_V3(0, 0, 1);

  const bool effects = gSettingsCache.playEffects;
  for (int i = 0; i < PLAYERS; i++) {
    track_Place(players[i],
                &player_sources[i],
                i == 0 ? engine_speed_shift : 1.0f,
                i == 0 ? engine_pitch_shift : 1.0f);
    track_PlayWhile(players[i], effects && engines_enabled && player_engine[i]);
  }
  track_Place(recognizer, &recognizer_source, 1.0f, 1.0f);
  track_PlayWhile(recognizer,
                  effects && engines_enabled && gSettingsCache.show_recognizer);
  for (int i = 0; i < PLAYERS; i++) {
    if (!effects && MIX_TrackPlaying(crashes[i])) MIX_StopTrack(crashes[i], 0);
  }

  /* the song ended by itself: move on to the next one when music is on (a
     song that failed to load is not retried every frame) */
  if (audio_music == nullptr) return;
  if (music_playing && !MIX_TrackPlaying(music) && !MIX_TrackPaused(music))
    music_playing = false;
  if (music_playing) {
    if (gSettingsCache.playMusic && MIX_TrackPaused(music))
      MIX_ResumeTrack(music);
    else if (!gSettingsCache.playMusic && MIX_TrackPlaying(music))
      MIX_PauseTrack(music);
  } else if (gSettingsCache.playMusic) {
    Sound_nextTrack();
  }
}

void Audio_CrashPlayer(int player) {
  if (mixer == nullptr || !gSettingsCache.playEffects) return;
  for (int i = 0; i < PLAYERS; i++) {
    if (!MIX_TrackPlaying(crashes[i])) {
      MIX_SetTrackGain(crashes[i], crash_volume);
      MIX_PlayTrack(crashes[i], 0);
      return;
    }
  }
}

void Audio_Init(void) {
  if (!MIX_Init()) {
    fprintf(stderr, "[error] %s\n", SDL_GetError());
    return;
  }
  SDL_AudioSpec spec;
  spec.format = SDL_AUDIO_S16;
  spec.channels = 2;
  spec.freq = 22050;
  mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
  if (mixer == nullptr) {
    fprintf(stderr, "[error] %s\n", SDL_GetError());
    return;
  }
  music = MIX_CreateTrack(mixer);
  for (int i = 0; i < PLAYERS; i++) crashes[i] = MIX_CreateTrack(mixer);
}

void Audio_Start(void) {
  // the mixer's device plays from its creation; tracks start as the game
  // asks for them
}

void Audio_Quit(void) {
  if (mixer != nullptr) {
    // destroying the mixer destroys its tracks
    MIX_DestroyMixer(mixer);
    mixer = nullptr;
  }
  MIX_Audio** const audios[] = {&audio_engine,
                                &audio_crash,
                                &audio_recognizer,
                                &audio_music};
  for (MIX_Audio** const audio : audios) {
    if (*audio != nullptr) {
      MIX_DestroyAudio(*audio);
      *audio = nullptr;
    }
  }
  MIX_Quit();
}

void Audio_LoadMusic(const char* name) {
  if (mixer == nullptr) return;
  MIX_StopTrack(music, 0);
  music_playing = false;
  if (audio_music != nullptr) MIX_DestroyAudio(audio_music);
  // the song is decoded as it plays, not all at once
  audio_music = MIX_LoadAudio(mixer, name, false);
  if (audio_music == nullptr) {
    fprintf(stderr,
            "[error] failed loading music from %s: %s\n",
            name,
            SDL_GetError());
  }
  MIX_SetTrackAudio(music, audio_music);
}

void Audio_PlayMusic(void) {
  if (mixer == nullptr || audio_music == nullptr) return;
  const SDL_PropertiesID options = SDL_CreateProperties();
  SDL_SetNumberProperty(options,
                        MIX_PROP_PLAY_LOOPS_NUMBER,
                        getSettingi("loopMusic") ? -1 : 0);
  MIX_PlayTrack(music, options);
  SDL_DestroyProperties(options);
  music_playing = true;
}

void Audio_StopMusic(void) {
  if (mixer == nullptr) return;
  MIX_StopTrack(music, 0);
  music_playing = false;
}

void Audio_SetMusicVolume(float volume) {
  music_volume = volume;
  if (mixer != nullptr)
    MIX_SetTrackGain(music, music_volume * MUSIC_GAIN_MATCH);
}

/* The effects volume sets the crash sound's gain. The engine and recognizer
   tracks follow distance and speed only (as they did under the nebu mixer,
   whose 3D sources did not read their sample's volume). */
void Audio_SetFxVolume(float volume) { crash_volume = volume; }

void Audio_StartEngine(int iPlayer) { player_engine[iPlayer] = true; }

void Audio_StopEngine(int iPlayer) { player_engine[iPlayer] = false; }

void Audio_LoadPlayers(void) {
  if (mixer == nullptr) return;
  for (int i = 0; i < PLAYERS; i++) {
    players[i] = MIX_CreateTrack(mixer);
    MIX_SetTrackAudio(players[i], audio_engine);
  }
  recognizer = MIX_CreateTrack(mixer);
  MIX_SetTrackAudio(recognizer, audio_recognizer);
}

void Audio_LoadSample(const char* name, int number) {
  if (mixer == nullptr) return;
  // the effects are short: decode each once, at load
  MIX_Audio* const audio = MIX_LoadAudio(mixer, name, true);
  if (audio == nullptr) {
    fprintf(stderr,
            "[error] failed loading sample from '%s': %s\n",
            name,
            SDL_GetError());
  }
  switch (number) {
    case 0:
      audio_engine = audio;
      break;
    case 1:
      audio_crash = audio;
      for (int i = 0; i < PLAYERS; i++)
        MIX_SetTrackAudio(crashes[i], audio_crash);
      break;
    case 2:
      audio_recognizer = audio;
      break;
    default:
      /* programmer error, but non-critical */
      fprintf(stderr, "[error] unkown sample %d: '%s'\n", number, name);
      if (audio != nullptr) MIX_DestroyAudio(audio);
  }
}
}
