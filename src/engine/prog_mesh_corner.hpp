#pragma once

#include "engine/prog_mesh_creation.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

template <typename Element>
std::int32_t signed_count(std::vector<Element> const& vector) {
    return static_cast<std::int32_t>(static_cast<std::uint64_t>(vector.size()));
}

}
