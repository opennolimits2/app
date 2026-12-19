#include "engine/sound_play_handle.hpp"

#include "engine/csv_helper.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/sound_file.hpp"
#include "engine/system.hpp"

namespace engine {
SoundPlayHandle::SoundPlayHandle(AVStream* audio_stream) : stream(IntrusivePointer<AVStream>::retained(audio_stream)) {}

SoundPlayHandle::~SoundPlayHandle() = default;
}
