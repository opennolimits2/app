#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>

namespace nolimits {
struct SupportBeamCustomMaterial : engine::RefObject {
    ~SupportBeamCustomMaterial() override;

    engine::IntrusivePointer<engine::RefObject> material;
    float first_scale = 1;
    float second_scale = 1;
    float edge_width = 0;
    bool swaps_texture_axes = false;
};
}
