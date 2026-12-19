#include "nolimits/no_limits2_support_prefab_parameter_chunk.hpp"

#include "nolimits/no_limits2_support_rail_node_point_chunk.hpp"
#include "nolimits/park_file.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
using engine::ChunkedFile;

using engine::File;

constexpr std::uint32_t LARGEST_PREFAB_PARAMETER_INDEX = 2;
}

std::uint32_t NoLimits2SupportPrefabParameterChunk::identifier() const {
    return chunk_identifier("SPPM");
}

void NoLimits2SupportPrefabParameterChunk::read(File* file) {
    param_index = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    auto const value = ChunkedFile::read_double(file);
    if (static_cast<std::uint32_t>(param_index) <= LARGEST_PREFAB_PARAMETER_INDEX) {
        rail_node_point->prefab_parameters[static_cast<std::uint32_t>(param_index)] = value;
    }
}
}
