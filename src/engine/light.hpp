#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/engine_option.hpp"
#include "engine/frustum.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/intersection_object.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"
#include "engine/visible_object.hpp"
#include "engine/light_bounding_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
struct RendererLight;
struct Texture;
struct VisibleObject;

enum class LightType : std::uint8_t {
    directional = 1,
    point = 2,
    spot = 3,
};

struct Light {
    Vector4<float> position;
    std::uint32_t diffuse_color = 0;
    std::uint32_t specular_color = 0;
    float spot_exponent = 0;
    LightType type = LightType::directional;
    bool directional = false;
    float range = 0;
    float cone_angle = 0;
    float cone_cosine = 0;
    Vector3<float> direction;
    Vector3<float> up;
    float color_scale = 0;

    void set_directional(Vector3<float> const& light_direction);
    void set_point(Vector3<float> const& light_position, float light_range);
    void set_spot(Vector3<float> const& light_position, float light_cone_angle, float exponent, float light_range,
                  Vector3<float> const& light_direction, Vector3<float> const& light_up);
    void set_specular_color(std::uint32_t color);
    void set_diffuse_color(std::uint32_t color);
};

std::unique_ptr<Light> make_default_light();

struct GameObject;
struct LightGameObject;

struct LightEntity : EntityWithStateBit {
    explicit LightEntity(Light const* light);
    ~LightEntity() override;
    void const* query_interface(void const* identifier) const override;
    void play_begin() override;
    void tick_in_parallel(TickEntityData const* data) override;
    void play_end() override;

    std::shared_ptr<Texture> cookie_texture;
    float halo_intensity = 0;
    float halo_visibility = 0;
    float halo_fade_factor = 0;
    float halo_toggle_rate = 0;
    float sample_radius = 0;
    float camera_pull_distance = 0;
    float halo_size = 0;
    float halo_alpha_factor = 0;
    float fade = 0;
    Vector3<float> scaled_color;
    Vector4<float> attenuation;
    float cookie_clip_up_minimum = 0;
    float cookie_clip_up_maximum = 0;
    float cookie_clip_side_minimum = 0;
    float cookie_clip_side_maximum = 0;
    Frustum shadow_frustum;
    Vector3<float> shadow_center;
    VisibleObjectList shadow_receivers;
    LightGameObject* owner_light_game_object = nullptr;
    bool directional = false;
    bool casts_shadows = false;
    bool without_state_bit = false;
    bool volume_enabled = false;
    bool halo_enabled = false;
    bool shadow_receivers_collected = false;
    bool base_directional = false;
    bool projector_dirty = false;
    Vector3<float> direction;
    float direction_w = 0;
    Vector3<float> size;
    Vector3<float> up;
    Vector3<float> color;
    Vector3<float> secondary_color;
    Vector3<float> srgb_color;
    Vector3<float> base_color;
    Vector3<float> base_secondary_color;
    Vector3<float> base_srgb_color;
    LightBoundingObject first_bounds;
    LightBoundingObject bounding_object;
    LightType type = LightType::directional;
    Matrix4x4<float> projection;
    Matrix4x4<float> view;
    float radius = 0;
    float cone_angle_degrees = 0;
    float cone_cosine = 0;
    float cone = 0;
    Matrix4x4<float> shadow_texture_matrix;
    std::int32_t shadow_slot = 0;
    float shadow_fade = 0;
    float volume_range = 0;
    float volume_intensity = 0;
    float volume_size = 0;

    void set_colors(std::uint32_t diffuse, std::uint32_t specular, float scale);
    void set_color_from_srgb(Vector3<float> const& value);
    void update_spot_projection();
    void refresh_bounds();
    void set_casts_shadows(bool value);
    void allocate_state_bit();
    void release_state_bit();
};

float light_intensity_scale();

void update_point_light_state(RendererLight& state, LightEntity const& light, float intensity);

std::vector<IntrusivePointer<LightEntity>>& registered_lights();

}
