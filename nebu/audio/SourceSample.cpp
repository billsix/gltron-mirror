#include "audio/nebu_SourceSample.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "base/nebu_debug_memory.h"

namespace Sound {
SourceSample::SourceSample(System* system) {
  _system = system;

  _buffer = nullptr;
  _buffersize = 8192;

  _position = 0;
  _decoded = 0;
}

SourceSample::~SourceSample() {
  // fprintf(stderr, "nebu_SourceSample destructor called\n");
  if (_buffer) delete[] _buffer;
  // Source::~Source();
}

void SourceSample::Load(const char* filename) {
  Sound_Sample* const sample = Sound_NewSampleFromFile(filename,
                                                       _system->GetAudioInfo(),
                                                       (Uint32)_buffersize);
  if (sample == nullptr) {
    fprintf(stderr,
            "[error] failed loading sample from '%s': %s\n",
            filename,
            Sound_GetError());
    return;
  }

  Sound_DecodeAll(sample);

  _buffersize = (int)sample->buffer_size;
  _buffer = new Uint8[(size_t)_buffersize];
  memcpy(_buffer, sample->buffer, (size_t)_buffersize);

  Sound_FreeSample(sample);

  _position = 0;
}

int SourceSample::Mix(Uint8* data, int len) {
  if (_buffer == nullptr) return 0;

  assert(len < _buffersize);

  if (len < _buffersize - _position) {
    SDL_MixAudio(data,
                 _buffer + _position,
                 SDL_AUDIO_S16,
                 (Uint32)len,
                 _volume);
    _position += len;
  } else {
    SDL_MixAudio(data,
                 _buffer + _position,
                 SDL_AUDIO_S16,
                 (Uint32)(_buffersize - _position),
                 _volume);
    len -= _buffersize - _position;

    if (_loop) {
      if (_loop != 255) _loop--;

      _position = 0;
      SDL_MixAudio(data,
                   _buffer + _position,
                   SDL_AUDIO_S16,
                   (Uint32)len,
                   _volume);
      _position += len;
    } else {
      _isPlaying = 0;
    }
  }
  return 1;
}
}  // namespace Sound
