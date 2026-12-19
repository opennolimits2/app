#pragma once

#include "engine/chunked_file.hpp"
#include "engine/color.hpp"
#include "engine/file.hpp"

#include <cstdint>

namespace nolimits {
struct NoLimits2ExtendedIndividualCarSetupChunk : engine::ChunkedFileChunk {
    engine::PackedColor second_accent_color{0xffffffff};
    engine::PackedColor second_wheel_color{0xff85b0b7};
    std::uint32_t enabled_color_bits = 0;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
