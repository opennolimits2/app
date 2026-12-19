#pragma once

#include "engine/background_job.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/png.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct EncodeJob : engine::BackgroundJob {
    std::unique_ptr<engine::PNG::SaveState> png_state;
    std::unique_ptr<std::uint32_t[]> pixels;
    std::int32_t width = 0;
    std::int32_t height = 0;
    float jpeg_quality = 0.5f;
    FrameFormat frame_format = FrameFormat::rgb24;
    VideoInterlaceMode interlace_mode = VideoInterlaceMode::progressive;
    bool swapped_channels = false;
    std::vector<std::uint8_t> encoded;

    ~EncodeJob() override;
    void run() override;
};
}
