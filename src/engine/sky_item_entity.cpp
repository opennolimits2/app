#include "engine/sky_item_entity.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/entity.hpp"
#include "engine/entity_message_skybox_object_test_sun.hpp"
#include "engine/graph_tools.hpp"
#include "engine/ref_object.hpp"
#include "engine/scalar_math.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <new>

namespace engine {
namespace {

enum class ProbeResult {
    below_horizon,
    unblocked,
    blocked,
};

float visibility_from_coverage(float coverage) {
    auto const remaining = 1.0f - coverage;
    auto const clamped = remaining > 0 ? std::fmin(remaining, 1.0f) : 0.0f;
    return clamped * clamped;
}
}

SkyItemEntity::~SkyItemEntity() = default;

void SkyItemEntity::set_angles(float new_elevation, float new_azimuth) {
    target_elevation = new_elevation;
    target_azimuth = new_azimuth;
    apply_angles(new_elevation, new_azimuth);
}

void SkyItemEntity::play_begin() {
    apply_angles(target_elevation, target_azimuth);
}

void SkyItemEntity::play_end() {
    apply_angles(target_elevation, target_azimuth);
}

void SkyItemEntity::apply_angles(float new_elevation, float new_azimuth) {
    elevation = new_elevation;
    azimuth = new_azimuth;
    GraphTools::direction_from_angles(direction, new_elevation, new_azimuth);
}

SkyItemEntity::SkyItemEntity() {
    direction = {};
    target_elevation = engine::radians(126.0f);
    target_azimuth = engine::radians(144.0f);
    elevation = engine::radians(126.0f);
    azimuth = engine::radians(144.0f);
    billboard_size = 0.1f;
    billboard_distance = 1.0f;
    GraphTools::direction_from_angles(direction, engine::radians(126.0f), engine::radians(144.0f));
}

float SkyItemEntity::visibility(Vector3<float> const* probe) const {
    auto const center = direction;
    auto const ratio = billboard_size / billboard_distance;
    auto const radius = !(billboard_distance >= 0x1p-22f) ? billboard_distance : ratio;
    auto const span = radius + radius;
    auto const probe_at = [&](float height) {
        auto position = center;
        position.y = height + position.y;
        if (!(position.y > 0)) {
            return ProbeResult::below_horizon;
        }
        EntityMessageSkyboxObjectTestSun query{probe, &position};
        auto* const scene = get_render_scene();
        if (scene == nullptr) {
            return ProbeResult::blocked;
        }
        if (!static_cast<Entity*>(scene)->handle_message(&query)) {
            return ProbeResult::blocked;
        }
        return ProbeResult::unblocked;
    };
    if (probe_at(span * 0.0f - radius) == ProbeResult::blocked) {
        return visibility_from_coverage(0.0f);
    }
    if (probe_at(span - radius) != ProbeResult::blocked) {
        return visibility_from_coverage(1.0f);
    }
    auto const negative_radius = -radius;
    auto coverage = 0.75f;
    if (probe_at(span * 0.5f + negative_radius) == ProbeResult::blocked) {
        coverage = 0.25f;
    }
    auto offset = 0.125f;
    if (probe_at(span * coverage + negative_radius) == ProbeResult::blocked) {
        offset = -0.125f;
    }
    auto position_value = coverage + offset;
    auto step = 0.0f;
    constexpr std::array STEPS = {0.0625f, 0.03125f, 0.015625f};
    for (auto const magnitude : STEPS) {
        if (probe_at(span * position_value + negative_radius) == ProbeResult::blocked) {
            step = -magnitude;
        } else {
            if (position_value >= 1.0f) {
                return visibility_from_coverage(1.0f);
            }
            step = magnitude;
        }
        position_value = position_value + step;
    }
    if (probe_at(span * position_value + negative_radius) == ProbeResult::blocked) {
        return visibility_from_coverage(position_value);
    }
    if (position_value >= 1.0f) {
        return visibility_from_coverage(1.0f);
    }
    return visibility_from_coverage(position_value + 0.0078125f);
}
}
