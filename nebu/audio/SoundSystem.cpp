#include "audio/nebu_SoundSystem.h"

#include <stdlib.h>
#include <string.h>

#include "base/nebu_debug_memory.h"

namespace Sound {
System::System(const SDL_AudioSpec* spec) {
  _spec = spec;
  _sources.next = nullptr;

  _info.format = _spec->format;
  _info.freq = spec->freq;
  _info.channels = spec->channels;

  _mix_music = 1;  // TODO: add 'master' volume for music and fx
  _mix_fx = 1;

  _status = 0;  // sound system is not initialized
}
System::~System() {
  for (const nebu_List* p = &_sources; p->next; p = p->next) {
    delete (Source*)p->data;
  }
  if (_sources.next) nebu_List_Free(_sources.next);
  delete _spec;
}

void System::Callback(Uint8* data, int len) {
  // printf("callback got called for %d bytes of data\n", len);

  // ensure silence
  memset(data, 0, (size_t)len);

  if (_status == eUninitialized) return;

  const nebu_List* p;
  [[maybe_unused]] int sources_mixed = 0;
  for (p = &_sources; p->next != nullptr; p = p->next) {
    Source* const s = (Source*)p->data;
    if (s->IsPlaying()) {
      // fprintf(stderr, "mixing source\n");
      if (!((s->GetType() & eSoundFX && !_mix_fx) ||
            (s->GetType() & eSoundMusic && !_mix_music))) {
        if (s->Mix(data, len)) sources_mixed++;
      }
      // fprintf(stderr, "done mixing %d sources\n", sources_mixed);
    }
  }
}

void System::AddSource(Source* source) { nebu_List_AddTail(&_sources, source); }

void System::Idle(void) {
  /* idle processing */
  nebu_List* p;
  for (p = &_sources; p->next != nullptr; p = p->next) {
    Source* const source = (Source*)p->data;
    // check if source is removable & has stopped playing
    if (source->IsRemovable() && !source->IsPlaying()) {
      // get rid of data
      p->data = p->next->data;
      nebu_List* const tmp = p->next;
      p->next = p->next->next;
      free(tmp);
      delete source;
      if (p->next == nullptr) break;
    } else {
      source->Idle();
    }
  }
}

extern "C" {
/* SDL3 hands us an audio stream and asks for `additional_amount` more bytes
 * of audio. Render via the legacy callback into a stack buffer and feed it
 * to the stream. */
void c_callback(void* userdata,
                SDL_AudioStream* stream,
                int additional_amount,
                int /*total_amount*/) {
  if (additional_amount <= 0) return;
  Uint8 buf[8192];
  while (additional_amount > 0) {
    int chunk = additional_amount < (int)sizeof(buf) ? additional_amount
                                                     : (int)sizeof(buf);
    ((System*)userdata)->Callback(buf, chunk);
    SDL_PutAudioStreamData(stream, buf, chunk);
    additional_amount -= chunk;
  }
}
}
}  // namespace Sound
