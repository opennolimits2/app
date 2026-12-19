#include "nolimits/no_limits2_supports_prefab_table_chunk.hpp"

#include "engine/string_w.hpp"
#include "engine/v_string_w.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;

constexpr std::size_t MAXIMUM_PREFAB_TABLE_INDEX = 0xfffffffd;
}

std::uint32_t NoLimits2SupportsPrefabTableChunk::identifier() const {
    return chunk_identifier("PRFT");
}

void NoLimits2SupportsPrefabTableChunk::write(File* file) const {
    auto const count = checked_count(prefabs.size(), MAXIMUM_TABLE_ENTRY_COUNT);
    ChunkedFile::write_uint32(file, count);
    for (auto const& prefab : prefabs) {
        ChunkedFile::write_path(file, &prefab);
    }
}

std::uint32_t NoLimits2SupportsPrefabTableChunk::add_prefab(FilePath const& path) {
    auto const count = checked_count(prefabs.size(), MAXIMUM_PREFAB_TABLE_INDEX);
    for (std::uint32_t index = 0; index < count; ++index) {
        if (prefabs[index].text == path.text) {
            return index;
        }
    }
    prefabs.push_back(path);
    return count;
}

void NoLimits2SupportsPrefabTableChunk::read(File* file) {
    engine::StringW text;
    auto const count = ChunkedFile::read_uint32(file);
    prefabs.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        ChunkedFile::read_wide_text(file, &text);
        auto const utf8 = text.utf8_text();
        prefabs[index].set_text(utf8.c_str());
    }
}
}
