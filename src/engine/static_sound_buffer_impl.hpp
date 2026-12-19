#pragma once

#include "engine/av_stream.hpp"
#include "engine/file_path.hpp"
#include "engine/mutex.hpp"
#include "engine/openal/openal.hpp"
#include "engine/ref_object.hpp"
#include "engine/sound_file.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct SoundLayerImpl;

struct StaticSoundBufferImpl : RefObject {
    StaticSoundBufferImpl(SoundLayerImpl* owner, std::unique_ptr<std::uint8_t[]> adopted_data, openal::ALenum buffer_format, std::int32_t byte_size,
                          std::uint32_t stereo_buffer, std::uint32_t samples, std::uint32_t buffer_frequency);
    ~StaticSoundBufferImpl() override;

    SoundLayerImpl* layer = nullptr;
    FilePath path;
    SoundLoadOption load_options{};
    openal::ALuint name = 0;
    std::uint32_t sample_count = 0;
    std::uint32_t frequency = 0;
    openal::ALenum format = 0;
    std::unique_ptr<std::uint8_t[]> data;
    std::int32_t size = 0;
    bool static_data = false;
    bool stereo = false;
};
}
