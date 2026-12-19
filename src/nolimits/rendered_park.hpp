#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

struct LightEntity;

}

namespace nolimits {

struct DaySimLight;
struct DynamicDaySimManager;
struct Environment;
struct Park;
struct Terrain;

void light_entity_set_ambient(engine::LightEntity* light, engine::Vector3<float> const* ambient);
void light_entity_set_diffuse(engine::LightEntity* light, engine::Vector3<float> const* diffuse);
float& sun_visibility();

}
