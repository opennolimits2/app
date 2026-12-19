#include "engine/static_sound_buffer_impl.hpp"

#include "engine/allege.hpp"
#include "engine/csv_helper.hpp"
#include "engine/openal_functions.hpp"
#include "engine/openal/openal.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_layer_impl.hpp"

#include <algorithm>
#include <atomic>
#include <cinttypes>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace engine {
StaticSoundBufferImpl::StaticSoundBufferImpl(SoundLayerImpl* owner, std::unique_ptr<std::uint8_t[]> adopted_data, openal::ALenum buffer_format,
                                             std::int32_t byte_size, std::uint32_t stereo_buffer, std::uint32_t samples,
                                             std::uint32_t buffer_frequency) {
    auto const layer_opened = owner->is_opened();
    static_data = layer_opened && owner->static_buffer_data;
    layer = owner;
    sample_count = samples;
    frequency = buffer_frequency;
    stereo = stereo_buffer != 0;
    format = buffer_format;
    data = std::move(adopted_data);
    ASSERT(byte_size >= 0);
    size = byte_size;
    std::atomic_ref{static_sound_memory_bytes}.fetch_add(static_cast<std::uint32_t>(byte_size));
    name = 0;
    if (data != nullptr && layer_opened) {
        OpenAlFunctions::instance().al_gen_buffers(1, &name);
        OpenAlFunctions::instance().check_al_error("alGenBuffers");
        if (static_data) {
            OpenAlFunctions::instance().al_buffer_data_static(name, format, data.get(), size, static_cast<openal::ALsizei>(frequency));
            OpenAlFunctions::instance().check_al_error("alBufferDataStatic");
        } else {
            OpenAlFunctions::instance().al_buffer_data(name, format, data.get(), size, static_cast<openal::ALsizei>(frequency));
            OpenAlFunctions::instance().check_al_error("alBufferData");
        }
    }
}
}
