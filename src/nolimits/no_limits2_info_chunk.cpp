#include "nolimits/no_limits2_info_chunk.hpp"

#include <cstdint>

namespace nolimits {
std::uint32_t NoLimits2InfoChunk::identifier() const {
    return chunk_identifier("INFO");
}

NoLimits2InfoChunk::NoLimits2InfoChunk() {
    version = {};
    selected_coaster_index = -1;
    reserved = 0;
}
}
