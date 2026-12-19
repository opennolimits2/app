#include "nolimits/rendered_park.hpp"

#include "engine/color.hpp"
#include "engine/engine.hpp"
#include "engine/light.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/weather.hpp"

#include <cmath>

namespace nolimits {

float& sun_visibility() {
    static float visibility = 1;
    return visibility;
}

void light_entity_set_ambient(engine::LightEntity* light, engine::Vector3<float> const* ambient) {
    auto const clamped = [](float value) { return value > 0 ? std::fmin(value, 1.0f) : 0.0f; };
    light->secondary_color.x = clamped(ambient->x);
    light->secondary_color.y = clamped(ambient->y);
    light->secondary_color.z = clamped(ambient->z);
}

void light_entity_set_diffuse(engine::LightEntity* light, engine::Vector3<float> const* diffuse) {
    light->color.x = std::fmax(diffuse->x, 0.0f);
    light->srgb_color.x = engine::linear_to_srgb(light->color.x);
    light->color.y = std::fmax(diffuse->y, 0.0f);
    light->srgb_color.y = engine::linear_to_srgb(light->color.y);
    light->color.z = std::fmax(diffuse->z, 0.0f);
    light->srgb_color.z = engine::linear_to_srgb(light->color.z);
}
}
