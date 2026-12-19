#pragma once

#include "engine/background_job.hpp"
#include "engine/bitmap.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/png.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
void write_jpeg_frame(std::vector<std::uint8_t>& output, engine::Bitmap* bitmap, std::uint8_t quality, std::int32_t field);

struct AviIndexEntry {
    std::uint32_t offset;
    std::uint32_t size;
};

struct AviChunkIndexEntry {
    std::uint32_t chunk_id;
    std::uint32_t flags;
    std::uint32_t offset;
    std::uint32_t size;
};

struct AviStreamIndex {
    std::uint64_t position;
    std::int32_t entry_count;
    std::vector<AviIndexEntry> entries;
};

struct MovChunk {
    std::uint64_t position;
    std::uint64_t size;
    std::uint32_t sequence;
    std::uint32_t sample_count;
};

}
