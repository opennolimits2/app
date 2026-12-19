#pragma once

#include "engine/av_stream.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/sound_file.hpp"

#include <cstdint>

namespace engine {
struct SoundPlayHandle : RefObject {
    explicit SoundPlayHandle(AVStream* audio_stream);
    ~SoundPlayHandle() override;

    bool stereo = false;
    IntrusivePointer<AVStream> stream;
};
}
