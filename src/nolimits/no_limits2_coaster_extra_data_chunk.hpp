#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
using engine::ChunkedFileChunk;

using engine::PackedColor;

struct NoLimits2CoasterExtraDataChunk : ChunkedFileChunk {
    PackedColor nylon_color;
    PackedColor second_wheel_color;
    PackedColor second_accent_color;
    PackedColor floor_color;
    float four_dimensional_center = 0;
    float default_four_dimensional_parameter = 0;
    bool has_second_wheel_color = false;
    bool has_second_accent_color = false;
    bool mute_trains_roll = false;
    HarnessSound harness_sound = HarnessSound::style;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
