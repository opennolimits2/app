#include "nolimits/interaction_object.hpp"

#include "engine/nlvm/nlvm_expressions.hpp"
#include "engine/nlvm/nlvm_syntax.hpp"
#include "nolimits/play.hpp"
#include "nolimits/pointed_object.hpp"
#include "nolimits/registerable_entity_object.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <atomic>

namespace nolimits {
NLInteractionObject::NLInteractionObject(InteractionObjectType new_type) : type(new_type) {
    hover_margin = 0.05f;
    radius = 0.1f;
    radius_squared = 0.010000001f;
    extents = {0.05f, 0.05f, 0.05f};
}

NLInteractionObject::~NLInteractionObject() {
    if (triggered) {
        triggered = false;
        std::atomic_ref{pointed_trigger_count}.fetch_add(-1, std::memory_order_acq_rel);
    }
}

void const* NLInteractionObject::query_interface(void const* identifier) const {
    if (identifier == interaction_object_interface_identifier()) {
        return this;
    }
    return RegisterableEntityObject::query_interface(identifier);
}

bool NLInteractionObject::consume_action_event() {
    auto const was_triggered = triggered;
    if (was_triggered) {
        triggered = false;
        std::atomic_ref{pointed_trigger_count}.fetch_add(-1, std::memory_order_acq_rel);
    }
    return was_triggered;
}

bool NLInteractionObject::is_cursor_hovering() const {
    if (PointedObject::instance().object.get() != this) {
        return false;
    }
    return pointing_state == PointingState::pointed_enabled || pointing_state == PointingState::pointed_disabled;
}

void NLInteractionObject::set_transformation(engine::Matrix4x3rm<float> const* value) {
    transformation = *value;
}
}
