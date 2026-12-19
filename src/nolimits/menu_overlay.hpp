#pragma once

#include "engine/vector.hpp"

#include <cstdint>

namespace nolimits {
struct MainMenuHolder;
struct NLInteractionObject;

enum class PointerRayType {
    none,
    pinch,
    resting,
};

struct MenuPointerRays {
    engine::Vector3<float> first_position;
    engine::Vector3<float> second_position;
    PointerRayType first_type = PointerRayType::none;
    PointerRayType second_type = PointerRayType::none;
};

void trigger_pointable_object(NLInteractionObject* object);
MenuPointerRays menu_pointer_rays(MainMenuHolder const* menu);
}
