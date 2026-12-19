#include "engine/standard_mesh.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
std::int32_t VertexSkinning::influence_count() const {
    for (std::size_t index = 0; index != influences.size(); ++index) {
        if (!(influences[index].weight > 0.0f)) {
            return static_cast<std::int32_t>(index);
        }
    }
    return static_cast<std::int32_t>(influences.size());
}

void VertexSkinning::sort_by_weight() {
    for (std::size_t index = 1; index != influences.size(); ++index) {
        auto const entry = influences[index];
        auto position = index;
        while (position != 0 && influences[position - 1].weight < entry.weight) {
            influences[position] = influences[position - 1];
            --position;
        }
        influences[position] = entry;
    }
}

bool VertexSkinning::influences_part(std::uint64_t part_index) const {
    for (auto const& influence : influences) {
        if (influence.bone == -1) {
            return false;
        }
        if (influence.weight <= 0.0f) {
            return false;
        }
        if (part_index == static_cast<std::uint32_t>(influence.bone)) {
            return true;
        }
    }
    return false;
}
}
