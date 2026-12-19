#include "nolimits/no_limits2_path_string_table_chunk.hpp"

#include "engine/file_path.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_style.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::int32_t NoLimits2PathStringTableChunk::add_string(std::string const& text) {
    for (std::size_t index = 0; index != strings.size(); ++index) {
        if (strings[index] == text) {
            return static_cast<std::int32_t>(index);
        }
    }
    strings.push_back(text);
    return static_cast<std::int32_t>(strings.size()) - 1;
}

std::uint32_t NoLimits2PathStringTableChunk::identifier() const {
    return chunk_identifier("PTHT");
}

void NoLimits2PathStringTableChunk::write(File* file) const {
    auto const count = strings.size();
    if (count > MAXIMUM_TABLE_ENTRY_COUNT) {
        return;
    }
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(count));
    for (std::size_t index = 0; index < count; ++index) {
        ChunkedFile::write_string(file, strings[index]);
    }
}

void NoLimits2PathStringTableChunk::read(File* file) {
    strings.clear();
    auto const count = ChunkedFile::read_uint32(file);
    if (count == UINT32_MAX) {
        return;
    }
    strings.reserve(count);
    for (auto remaining = count; remaining != 0; --remaining) {
        strings.emplace_back();
        ChunkedFile::read_string(file, &strings.back());
    }
}

std::string const* NoLimits2PathStringTableChunk::path_string_at(std::uint32_t index) {
    if (strings.size() > index) {
        return &strings.data()[index];
    }
    return nullptr;
}
}
