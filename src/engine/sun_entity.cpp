#include "engine/sun_entity.hpp"
#include "engine/engine_initialization.hpp"

#include "engine/engine.hpp"
#include "engine/entity.hpp"
#include "engine/graph_tools.hpp"
#include "engine/time_service.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>

namespace engine {
namespace {

constexpr std::array<SunFlareElement, 11> SUN_FLARE_TABLE = {{
    {.texture_index = 0, .parameters = {1.0f, 0.060000002f, 0.0f, 0.0f}, .scale = 1.0f},
    {.texture_index = 0, .parameters = {1.0f, 0.040000003f, 0.0f, 1.0f}, .scale = 0.0f},
    {.texture_index = 0, .parameters = {1.0f, 0.05f, 1.0f, 0.4f}, .scale = 0.2f},
    {.texture_index = 0, .parameters = {0.0f, 0.04f, 0.3f, 0.120000005f}, .scale = 0.060000002f},
    {.texture_index = 1, .parameters = {0.5f, 0.2f, 0.3f, 0.120000005f}, .scale = 0.060000002f},
    {.texture_index = 2, .parameters = {1.3f, 0.04f, 0.6f, 0.24000001f}, .scale = 0.120000005f},
    {.texture_index = 3, .parameters = {0.2f, 0.05f, 0.3f, 0.120000005f}, .scale = 0.060000002f},
    {.texture_index = 5, .parameters = {-0.25f, 0.07f, 0.5f, 0.2f}, .scale = 0.1f},
    {.texture_index = 5, .parameters = {-0.4f, 0.02f, 0.6f, 0.24000001f}, .scale = 0.120000005f},
    {.texture_index = 5, .parameters = {-0.6f, 0.04f, 0.4f, 0.16000001f}, .scale = 0.080000006f},
    {.texture_index = 5, .parameters = {-1.0f, 0.03f, 0.2f, 0.080000006f}, .scale = 0.040000003f},
}};

struct SunGradientStop {
    Vector3<float> color;
    float position;
};

constexpr std::array<SunGradientStop, 4> SUN_GRADIENT_STOPS = {{
    {.color = {0.65f, 0.19500001f, 0.19500001f}, .position = 0.05f},
    {.color = {0.7f, 0.595f, 0.35f}, .position = 0.14f},
    {.color = {0.9f, 0.80999994f, 0.71999997f}, .position = 0.2f},
    {.color = {1.0f, 1.0f, 1.0f}, .position = 0.3f},
}};

}

SunEntity::SunEntity() : flare_elements(SUN_FLARE_TABLE) {
    gradient.keys.reserve(4);
    for (auto const& stop : SUN_GRADIENT_STOPS) {
        gradient.add_key(stop.color, stop.position);
    }
    auto const angle = std::atan2(billboard_size, billboard_distance);
    first_horizon_color = gradient.evaluate(target_elevation + angle);
    second_horizon_color = gradient.evaluate(target_elevation - angle);
    register_tick_entity(this, true);
}

SunEntity::~SunEntity() {
    unregister_tick_entity(this);
}

bool SunEntity::name(std::string* path) {
    path->assign("sun");
    return true;
}

void SunEntity::apply_angles(float new_elevation, float new_azimuth) {
    elevation = new_elevation;
    azimuth = new_azimuth;
    GraphTools::direction_from_angles(direction, new_elevation, new_azimuth);
    if (!(std::fabs(new_elevation - horizon_elevation) > 0.001f)) {
        return;
    }
    horizon_elevation = new_elevation;
    auto const angle = std::atan2(billboard_size, billboard_distance);
    first_horizon_color = gradient.evaluate(angle + new_elevation);
    second_horizon_color = gradient.evaluate(new_elevation - angle);
}

void SunEntity::tick_in_parallel(TickEntityData const*) {
    auto const target = visibility;
    auto const current = displayed_visibility;
    if (target > current) {
        auto const advanced = engine_time().real_step_duration * 2.0f + current;
        auto const limited = advanced < 1.0f ? advanced : 1.0f;
        displayed_visibility = advanced > 0.0f ? limited : 0.0f;
        return;
    }
    if (target < current) {
        auto const reduced = engine_time().real_step_duration * -2.0f + current;
        auto const capped = std::isnan(reduced) ? 1.0f : (reduced < 1.0f ? reduced : 1.0f);
        displayed_visibility = reduced > target ? capped : target;
    }
}
}
