#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace nolimits {
struct NoLimits2OverlayChunk : engine::ChunkedFileChunk {
    engine::FilePath image;
    engine::Vector3<float> center{};
    float size = 1.0f;
    float rotation = 0;
    std::uint8_t transparency = 0x80;
    std::uint8_t view_index = 0;

    std::uint32_t identifier() const override;
    void write(engine::File* file) const override;
    void read(engine::File* file) override;
};
}
