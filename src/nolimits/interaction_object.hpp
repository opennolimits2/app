#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/spin_lock.hpp"
#include "nolimits/registerable_entity_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
enum class InteractionObjectType {
    sphere = 1,
    box = 2,
};

enum class PointingState {
    out_of_range,
    in_range,
    pointed_enabled,
    pointed_disabled,
};

struct NLInteractionObject : RegisterableEntityObject {
    explicit NLInteractionObject(InteractionObjectType new_type);
    ~NLInteractionObject() override;
    void const* query_interface(void const* identifier) const override;

    engine::Matrix4x3rm<float> transformation = engine::Matrix4x3rm<float>::identity();
    float hover_margin = 0;
    float radius = 0;
    float radius_squared = 0;
    engine::Vector3<float> extents;
    InteractionObjectType type;
    PointingState pointing_state = PointingState::out_of_range;
    bool triggered = false;
    bool enabled = true;
    bool active = true;
    bool process_action_events_when_disabled = false;

    bool consume_action_event();
    bool is_cursor_hovering() const;
    void set_transformation(engine::Matrix4x3rm<float> const* value);
};

engine::IntrusivePointer<NLInteractionObject> create_interaction_object(InteractionObjectType type);
void register_interaction_object(NLInteractionObject* object);
engine::SpinLock& registered_interaction_objects_lock();
std::vector<void*>& registered_interaction_objects();
}
