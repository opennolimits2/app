#include "nolimits/no_limits2_used_packs_chunk.hpp"

#include "engine/runtime_exception.hpp"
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

char const too_many_packs_message[] = "Too many packs";
}

std::uint32_t NoLimits2UsedPacksChunk::identifier() const {
    return chunk_identifier("USPK");
}

void NoLimits2UsedPacksChunk::write(File* file) const {
    ChunkedFile::write_padding(file, 0x40);
    ChunkedFile::write_empty_wide_texts(file, 2);
    auto const count = packs.size();
    if (count > UINT32_MAX) {
        engine::throw_runtime_exception(too_many_packs_message);
    }
    ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(count));
    for (std::size_t index = 0; index < count; ++index) {
        auto const& pack = packs[index];
        ChunkedFile::write_unicode_string(file, pack.identifier);
        ChunkedFile::write_unicode_string(file, pack.name);
        ChunkedFile::write_unicode_string(file, pack.install_hint);
        ChunkedFile::write_empty_wide_texts(file, 3);
        ChunkedFile::write_padding(file, 0x20);
    }
    ChunkedFile::write_empty_wide_texts(file, 2);
    ChunkedFile::write_padding(file, 0x40);
}

void NoLimits2UsedPacksChunk::read(File* file) {
    packs.clear();
    ChunkedFile::skip(file, 0x40);
    ChunkedFile::skip_wide_texts(file, 2);
    auto const count = ChunkedFile::read_uint32(file);
    packs.resize(count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto& pack = packs[index];
        ChunkedFile::read_unicode_string(file, pack.identifier);
        ChunkedFile::read_unicode_string(file, pack.name);
        ChunkedFile::read_unicode_string(file, pack.install_hint);
        ChunkedFile::skip_wide_texts(file, 3);
        ChunkedFile::skip(file, 0x20);
    }
    ChunkedFile::skip_wide_texts(file, 2);
    ChunkedFile::skip(file, 0x40);
}
}
