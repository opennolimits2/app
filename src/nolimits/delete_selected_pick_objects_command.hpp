#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/commands/park_command.hpp"
#include "nolimits/section.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct Park;
struct NLCoaster;
struct SceneObjectInstance;
struct NLSpecialTrack;
enum class VertexOutcome;

enum class DeletionTarget {
    scene_object_instance,
    track_point,
    vertex,
    special_track,
    free_node,
    footer_node,
    beam,
    beam_node,
};

struct DeletionEntry {
    std::int32_t outer_index;
    std::int32_t middle_index;
    std::int32_t inner_index;
    DeletionTarget target;

    DeletionEntry(DeletionTarget new_target, std::int32_t new_outer_index, std::int32_t new_middle_index, std::int32_t new_inner_index)
        : outer_index(new_outer_index), middle_index(new_middle_index), inner_index(new_inner_index), target(new_target) {
    }
};
}
