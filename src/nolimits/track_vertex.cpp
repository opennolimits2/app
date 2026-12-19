#include "nolimits/track_vertex.hpp"

#include "engine/ref_object.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/commands/depump_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/pick_mementos.hpp"
#include "nolimits/scene_object_memento.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>

namespace nolimits {
void NLVertex::store(double x, double y, double z, double new_weight) {
    position.x = x;
    position.y = y;
    position.z = z;
    weight = new_weight;
}

namespace {
constexpr std::uint32_t VERTEX_CHANGES = 1;
}

PickChangeFlags NLVertex::modification_flags() const {
    return {.flags = 0x80};
}

engine::IntrusivePointer<engine::RefObject> NLVertex::create_pick_memento(std::uint64_t index, std::uint64_t argument) {
    engine::IntrusivePointer<engine::RefObject> result;
    if (index != 0) {
        return result;
    }
    auto const selected = pick_selected(0);
    auto* const memento = new VertexPickMemento(0, argument, selected);
    memento->payload.position = position;
    memento->payload.weight = weight;
    memento->payload.locked = locked;
    memento->payload.strict = strict;
    result.reset(memento);
    return result;
}

bool NLVertex::restore_pick_memento(engine::RefObject* memento) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const restored = dynamic_cast<VertexPickMemento*>(memento);
    if (restored == nullptr) {
        report_wrong_memento_class();
    }
    if (restored->pick_index != 0) {
        return false;
    }
    position = restored->payload.position;
    weight = restored->payload.weight;
    locked = restored->payload.locked;
    strict = restored->payload.strict;
    auto* const coaster = const_cast<NLCoaster*>(owner_track->coaster());
    coaster->add_changes(VERTEX_CHANGES);
    return true;
}

bool NLVertex::modify_pick(engine::RefObject* memento, PickMoveType type, engine::Vector3<double> const* delta) {
    if (memento == nullptr) {
        report_wrong_memento_class();
    }
    auto const* const modified = dynamic_cast<VertexPickMemento*>(memento);
    if (modified == nullptr) {
        report_wrong_memento_class();
    }
    if (!is_translation_move_type(type) || locked) {
        return false;
    }
    auto const x = modified->payload.position.x + delta->x;
    auto const y = modified->payload.position.y + delta->y;
    auto const z = modified->payload.position.z + delta->z;
    engine::Vector3<double> moved = {.x = x, .y = y, .z = z};
    clamp_to_park_bounds(moved);
    position = moved;
    auto* const coaster = const_cast<NLCoaster*>(owner_track->coaster());
    coaster->add_changes(VERTEX_CHANGES);
    return true;
}

bool NLVertex::supports_move_type(PickMoveType type, std::uint64_t index) const {
    if (index != 0) {
        return false;
    }
    return is_translation_move_type(type);
}

engine::Vector3<float> NLVertex::pick_position(std::uint64_t) const {
    return {.x = static_cast<float>(position.x), .y = static_cast<float>(position.y), .z = static_cast<float>(position.z)};
}

void NLVertex::select_range_to_nearest_selected() {
    set_pick_selected(true, 0);
    auto* const track = owner_track;
    if (track == nullptr) {
        return;
    }
    auto const index = track->vertex_index(this);
    auto const count = static_cast<std::int32_t>(track->vertices.size());
    auto const last = count - 1;
    if (last < 0) {
        return;
    }
    std::int32_t nearest = -1;
    auto nearest_distance = std::numeric_limits<std::int32_t>::max();
    auto wraps = false;
    for (std::int32_t other = 0; other < count; ++other) {
        if (other == index || !track->vertices[static_cast<std::size_t>(other)]->pick_selected(0)) {
            continue;
        }
        auto distance = (other > index ? other - index : index - other) - 1;
        auto other_wraps = false;
        if (track->closed_circuit) {
            auto const wrapped_distance = other < index ? last - index + other : last + index - other;
            if (wrapped_distance < distance) {
                distance = wrapped_distance;
                other_wraps = true;
            }
        }
        if (nearest == -1 || distance < nearest_distance) {
            nearest = other;
            nearest_distance = distance;
            wraps = other_wraps;
        }
    }
    if (nearest == -1) {
        return;
    }
    auto const select = [track](std::int32_t first, std::int32_t end) {
        for (auto position = first; position < end; ++position) {
            track->vertices[static_cast<std::size_t>(position)]->set_pick_selected(true, 0);
        }
    };
    if (!wraps) {
        if (nearest < index) {
            select(nearest + 1, index);
        } else {
            select(index + 1, nearest);
        }
        return;
    }
    if (nearest < index) {
        select(index + 1, count);
        select(0, nearest);
    } else {
        select(nearest + 1, count);
        select(0, index);
    }
}
}
