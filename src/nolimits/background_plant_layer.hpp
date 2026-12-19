#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "nolimits/background.hpp"
#include "nolimits/background_plant_slot.hpp"

namespace nolimits {
struct BackgroundPlantLayer {
    engine::IntrusivePointer<engine::Material> material;
    BackgroundPlantSlot slot;
    float weight;
    float range_begin;
    float range_end;

    void create_material();
};
}
