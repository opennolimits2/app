#include "nolimits/no_limits2_file_scripts_chunk.hpp"

#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;
}

std::uint32_t NoLimits2FileScriptsChunk::identifier() const {
    return chunk_identifier("FSCR");
}

void NoLimits2FileScriptsChunk::write(File* file) const {
    auto const count = checked_count(scripts.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, count);
    for (std::uint32_t index = 0; index < count; ++index) {
        ChunkedFile::write_path(file, &scripts[index]);
        ChunkedFile::write_padding(file, 8);
    }
    ChunkedFile::write_padding(file, 8);
}

void NoLimits2FileScriptsChunk::read(File* file) {
    FilePath path;
    auto const count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    for (std::int32_t index = 0; index < count; ++index) {
        ChunkedFile::read_path(file, &path);
        scripts.push_back(path);
        ChunkedFile::skip(file, 8);
    }
    ChunkedFile::skip(file, 8);
}
}
