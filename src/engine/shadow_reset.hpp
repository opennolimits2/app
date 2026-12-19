#pragma once

#include "engine/dynamic_bit_set.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine {
struct PerspectiveShadowMapManager;
struct EntityWithStateBit;

DynamicBitSet& render_state_switch_bits();
void unregister_render_state_switch(std::int32_t index);
std::vector<EntityWithStateBit*>& render_state_switch_registry();
DynamicBitSet& applied_render_state_switch_bits();
void const* light_entity_identifier();

struct LightEntity;

struct SwitchedLightEntry {
    LightEntity* light;
    float fade;
};

std::array<std::vector<SwitchedLightEntry>, 3>& switched_light_groups();
void render_switched_light_groups(SwitchedLightEntry const* first_begin, SwitchedLightEntry const* first_end, SwitchedLightEntry const* second_begin,
                                  SwitchedLightEntry const* second_end, SwitchedLightEntry const* third_begin, SwitchedLightEntry const* third_end);
void start_transparent_processing_worker();
void destroy_shadows();
void recreate_water_render_helper();
}
