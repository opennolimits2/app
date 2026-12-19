#include "nolimits/no_limits2_footer_nodes_chunk.hpp"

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

std::uint32_t NoLimits2FooterNodesChunk::identifier() const {
    return chunk_identifier("FOOT");
}

void NoLimits2FooterNodesChunk::write(File* file) const {
    ChunkedFile::write_padding(file, 8);
    auto const count = checked_count(nodes.size(), INT32_MAX);
    ChunkedFile::write_uint32(file, count);
    for (std::uint32_t index = 0; index < count; ++index) {
        auto const& node = nodes[index];
        ChunkedFile::write_double(file, node.position.x);
        ChunkedFile::write_double(file, node.position.y);
        ChunkedFile::write_double(file, node.position.z);
        ChunkedFile::write_float(file, node.rotation);
        ChunkedFile::write_float(file, node.height_offset);
        ChunkedFile::write_uint32(file, node.connection_type);
        ChunkedFile::write_uint32(file, node.flags);
        ChunkedFile::write_color(file, node.color);
        ChunkedFile::write_uint32(file, node.base_type);
        ChunkedFile::write_padding(file, 9);
    }
    ChunkedFile::write_padding(file, 8);
}
}
