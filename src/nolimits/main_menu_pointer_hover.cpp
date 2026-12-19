#include "engine/oriented_bounding_box.hpp"
#include "nolimits/interaction_object.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/menu_overlay.hpp"
#include "nolimits/play.hpp"

#include <algorithm>
#include <atomic>

namespace nolimits {

MenuPointerRays menu_pointer_rays(MainMenuHolder const* menu) {
    auto const* const content = menu->content.get();
    MenuPointerRays rays;
    rays.first_type = PointerRayType::none;
    auto const& first = content->first_layer;
    if (first.input_active) {
        if (first.thumb_down) {
            rays.first_position = first.finger_tips[1];
            rays.first_type = first.resting ? PointerRayType::resting : PointerRayType::pinch;
        } else if (first.resting) {
            rays.first_position = first.finger_tips[1];
            rays.first_type = PointerRayType::resting;
        }
    }
    rays.second_type = PointerRayType::none;
    auto const& second = content->second_layer;
    if (second.input_active) {
        if (second.thumb_down) {
            rays.second_position = second.finger_tips[1];
            rays.second_type = second.resting ? PointerRayType::resting : PointerRayType::pinch;
        } else if (second.resting) {
            rays.second_position = second.finger_tips[1];
            rays.second_type = PointerRayType::resting;
        }
    }
    return rays;
}

void trigger_pointable_object(NLInteractionObject* object) {
    if (object->triggered) {
        return;
    }
    object->triggered = true;
    std::atomic_ref{pointed_trigger_count}.fetch_add(1, std::memory_order_acq_rel);
}

}
