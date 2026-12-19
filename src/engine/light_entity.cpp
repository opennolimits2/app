#include "engine/light.hpp"

#include "engine/color.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/entity.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shadow_reset.hpp"
#include "engine/spot_shadow_requests.hpp"
#include "engine/time_service.hpp"

#include <array>
#include <cmath>
#include <cstdint>

namespace engine {
void LightEntity::play_begin() {
    base_directional = directional;
    base_secondary_color = secondary_color;
    base_color = color;
    base_srgb_color = srgb_color;
}

void LightEntity::play_end() {
    directional = base_directional;
    secondary_color = base_secondary_color;
    color = base_color;
    srgb_color = base_srgb_color;
}

void LightEntity::tick_in_parallel(TickEntityData const*) {
    auto const target = halo_visibility;
    auto const current = halo_intensity;
    if (target != current) {
        auto const step = engine_time().real_step_duration;
        float rate = 0;
        if (target > current) {
            if (current != 0.0f) {
                rate = propagating_maximum(std::fabs(target - current) * halo_fade_factor, 0.1f);
            } else {
                rate = halo_toggle_rate;
            }
            auto const advanced = step * rate + current;
            auto const limited = advanced < target ? advanced : target;
            halo_intensity = advanced > 0.0f ? limited : 0.0f;
        } else {
            if (target != 0.0f) {
                rate = propagating_maximum(std::fabs(target - current) * halo_fade_factor, 0.1f);
            } else {
                rate = halo_toggle_rate;
            }
            auto const reduced = current - step * rate;
            auto const capped = std::isnan(reduced) ? 1.0f : (reduced < 1.0f ? reduced : 1.0f);
            halo_intensity = reduced > target ? capped : target;
        }
    }
    if (shadow_slot != -1 && shadow_fade > 0.0f) {
        auto const step = engine_time().real_step_duration;
        shadow_fade = propagating_maximum(step * -0.333f + shadow_fade, 0.0f);
    }
}

void LightEntity::allocate_state_bit() {
    if (index != 0xffffffff) {
        return;
    }
    index = static_cast<std::uint32_t>(register_render_state_switch());
}

void LightEntity::release_state_bit() {
    if (index == 0xffffffff) {
        return;
    }
    unregister_render_state_switch(static_cast<std::int32_t>(index));
    index = 0xffffffff;
}

namespace {
Matrix4x4<float> identity_matrix() {
    return {.columns = {{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}}};
}
}

void LightEntity::set_colors(std::uint32_t diffuse, std::uint32_t specular, float scale) {
    (PackedColor{.channels = diffuse}).linear_rgb_fractions(color);
    (PackedColor{.channels = specular}).linear_rgb_fractions(secondary_color);
    if (!(scale == 1.0f)) {
        auto const factor = std::fmax(scale, 0.0f);
        color = {.x = color.x * factor, .y = color.y * factor, .z = color.z * factor};
        secondary_color = {.x = secondary_color.x * factor, .y = secondary_color.y * factor, .z = secondary_color.z * factor};
    }
    srgb_color.x = linear_to_srgb(color.x);
    srgb_color.y = linear_to_srgb(color.y);
    srgb_color.z = linear_to_srgb(color.z);
}

LightEntity::LightEntity(Light const* light) : EntityWithStateBit(RenderStateSwitchFlag::light_groups) {
    casts_shadows = false;
    projector_dirty = false;
    shadow_receivers_collected = false;
    owner_light_game_object = nullptr;
    type = light->type;
    directional = light->directional;
    set_colors(light->diffuse_color, light->specular_color, light->color_scale);
    radius = light->range;
    cone_angle_degrees = light->cone_angle > 0 ? std::fmin(light->cone_angle, 87.0f) : 0.0f;
    cone_cosine = light->cone_cosine;
    cone = light->spot_exponent;
    cookie_clip_up_minimum = 0;
    fade = 0;
    scaled_color = {};
    attenuation = {};
    cookie_clip_up_maximum = 1.0f;
    cookie_clip_side_minimum = 0.0f;
    cookie_clip_side_maximum = 1.0f;
    base_directional = directional;
    base_color = color;
    base_secondary_color = secondary_color;
    base_srgb_color = srgb_color;
    first_bounds.center = {};
    first_bounds.radius = 0;
    first_bounds.frustum.reset();
    first_bounds.has_frustum = false;
    first_bounds.is_unbounded = false;
    bounding_object.copy_bounds(first_bounds);
    direction = {.x = light->position.x, .y = light->position.y, .z = light->position.z};
    direction_w = light->position.w;
    if (light->type == LightType::spot) {
        size = light->direction;
        up = light->up;
    } else {
        size = {};
        up = {};
    }
    halo_intensity = 0.0f;
    halo_visibility = 0.0f;
    halo_fade_factor = 2.0f;
    halo_toggle_rate = 2.0f;
    sample_radius = 0.0f;
    camera_pull_distance = 0.0f;
    halo_size = 0.0f;
    halo_alpha_factor = 1.0f;
    volume_range = 1.0f;
    volume_intensity = 1.0f;
    volume_size = 0;
    volume_enabled = false;
    halo_enabled = false;
    casts_shadows = false;
    shadow_frustum.reset();
    shadow_center = {};
    without_state_bit = false;
    projection = identity_matrix();
    view = identity_matrix();
    shadow_texture_matrix = identity_matrix();
    shadow_slot = -1;
    shadow_fade = 0;
    if (type == LightType::directional) {
        first_bounds.is_unbounded = true;
        first_bounds.has_frustum = false;
        bounding_object.copy_bounds(first_bounds);
    } else {
        first_bounds.is_unbounded = false;
        if (type != LightType::point) {
            update_spot_projection();
        } else {
            first_bounds.has_frustum = false;
            first_bounds.center = direction;
            first_bounds.radius = radius;
            bounding_object.copy_bounds(first_bounds);
        }
    }
    projector_dirty = true;
    register_tick_entity(this, true);
}

void LightEntity::refresh_bounds() {
    if (type == LightType::directional) {
        first_bounds.is_unbounded = true;
        first_bounds.has_frustum = false;
        bounding_object.copy_bounds(first_bounds);
        projector_dirty = true;
        return;
    }
    first_bounds.is_unbounded = false;
    if (type != LightType::point) {
        update_spot_projection();
        projector_dirty = true;
        return;
    }
    first_bounds.has_frustum = false;
    first_bounds.center = direction;
    first_bounds.radius = radius;
    bounding_object.copy_bounds(first_bounds);
    projector_dirty = true;
}

LightEntity::~LightEntity() {
    if (casts_shadows) {
        release_spot_shadow_request();
        casts_shadows = false;
    }
    unregister_tick_entity(this);
}

void LightEntity::set_casts_shadows(bool value) {
    if (casts_shadows == value) {
        return;
    }
    if (value) {
        acquire_spot_shadow_request();
    } else {
        release_spot_shadow_request();
    }
    casts_shadows = value;
}

void const* LightEntity::query_interface(void const* identifier) const {
    if (identifier == light_entity_identifier()) {
        return this;
    }
    return BaseObject::query_interface(identifier);
}

void LightEntity::set_color_from_srgb(Vector3<float> const& value) {
    srgb_color.x = std::fmax(value.x, 0.0f);
    color.x = srgb_to_linear(srgb_color.x);
    srgb_color.y = std::fmax(value.y, 0.0f);
    color.y = srgb_to_linear(srgb_color.y);
    srgb_color.z = std::fmax(value.z, 0.0f);
    color.z = srgb_to_linear(srgb_color.z);
}
}
