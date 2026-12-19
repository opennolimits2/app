#include "nolimits/main.hpp"

#include "engine/frame_buffer.hpp"
#include "engine/renderer.hpp"
#include "engine/sound_layer.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/video_export_interface.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
VideoExport::~VideoExport() {
    preview_frame_buffer.reset();
    conversion_shader.reset();
    pixel_reader.reset();
    accumulate_shader.reset();
    render_frame_buffer.reset();
    cube_render_texture.reset();
    render_texture.reset();
    encoder.reset();
}

void VideoExport::discard_frame_audio() {
    pending_audio_samples += static_cast<float>(encoder->audio_frequency()) / encoder->frames_per_second();
    auto const sample_count = static_cast<std::uint32_t>(std::floor(pending_audio_samples));
    if (sample_count == 0) {
        return;
    }
    std::vector<std::int16_t> samples(static_cast<std::size_t>(sample_count) * 2);
    engine::SoundLayer::instance()->render_loopback(2, static_cast<std::int32_t>(sample_count), samples.data());
    pending_audio_samples -= static_cast<float>(sample_count);
}
}
