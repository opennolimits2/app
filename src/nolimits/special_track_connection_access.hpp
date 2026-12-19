#pragma once

#include "engine/allege.hpp"
#include "nolimits/special_track_connection.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

inline SpecialTrackConnection& checked_connection(std::vector<SpecialTrackConnection>& connections, std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, connections.size());
    return connections[position];
}

inline SpecialTrackConnection const& checked_connection(std::vector<SpecialTrackConnection> const& connections, std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, connections.size());
    return connections[position];
}

}
