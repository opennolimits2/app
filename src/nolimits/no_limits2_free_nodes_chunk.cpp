#include "nolimits/no_limits2_free_nodes_chunk.hpp"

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

std::uint32_t NoLimits2FreeNodesChunk::identifier() const {
    return chunk_identifier("FREE");
}

void NoLimits2FreeNodesChunk::write(File* file) const {
    ChunkedFile::write_padding(file, 8);
    auto const count = checked_count(nodes.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto const& node = nodes[index];
        ChunkedFile::write_double(file, node.position.x);
        ChunkedFile::write_double(file, node.position.y);
        ChunkedFile::write_double(file, node.position.z);
        ChunkedFile::write_uint32(file, node.flags);
    }
    ChunkedFile::write_padding(file, 8);
}
}
