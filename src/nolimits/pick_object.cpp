#include "nolimits/pick_object.hpp"

#include "engine/ref_object.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
void const* edit_object_pick_object_identifier() {
    static std::byte identifier{};
    return &identifier;
}

void const* edit_object_visible_indices_identifier() {
    static std::byte identifier{};
    return &identifier;
}

bool PickObject::selected_support_at(std::int64_t index, Support** support) {
    auto* const picked = pick_at(index);
    if (picked == nullptr) {
        return false;
    }
    auto const* const component = picked->query_selectable_component();
    if (!component->selected) {
        return false;
    }
    if (support != nullptr) {
        *support = picked;
    }
    return true;
}

engine::Matrix4x3rm<double> PickObject::pick_frame(std::uint64_t) const {
    return engine::Matrix4x3rm<double>::identity();
}

void PickObject::activate_pick(std::uint64_t) {
}

bool PickObject::describe_pick(std::int64_t, std::string*, double) {
    return false;
}

Support* PickObject::pick_at(std::uint64_t) {
    return nullptr;
}

bool PickObject::pick_locked() const {
    return false;
}

TrackPoint* PickObject::as_track_point() {
    return nullptr;
}

SceneObjectInstance* PickObject::as_scene_object_instance() {
    return nullptr;
}

void const* PickObject::query_interface(void const* identifier) const {
    if (identifier == track_point_interface_identifier()) {
        return this;
    }
    return engine::BaseObject::query_interface(identifier);
}
}
