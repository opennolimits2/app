#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <memory>

namespace nolimits {
struct WheelMaterialCache {
    engine::IntrusivePointer<engine::RefObject> static_wheel;
    engine::IntrusivePointer<engine::RefObject> static_wheel_light_dependent;
    engine::IntrusivePointer<engine::RefObject> wheel;
    engine::IntrusivePointer<engine::RefObject> wheel_light_dependent;
};

inline std::unique_ptr<WheelMaterialCache> wheel_material_cache;
}
