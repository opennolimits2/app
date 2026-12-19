#pragma once

#include "engine/index_slice.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/occlusion_query.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/park_loaded_listener.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct AxisAlignedBoundingBox;
struct LightEntity;
struct IndexBuffer;
struct JobState;
struct RendererContext;
struct ViewState;
struct RefObject;
struct Shader;
struct Texture;
struct VertexBuffer;
struct VertexInputLayout;
struct ViewState;

}

namespace nolimits {

inline constexpr std::int32_t MAXIMUM_SHADOW_QUALITY = 4;

struct RendererObjects {
    std::shared_ptr<engine::Shader> light_halo_shader;
    std::shared_ptr<engine::Shader> bounding_box_shader;
    std::shared_ptr<engine::Shader> bounding_box_on_top_shader;
    std::shared_ptr<engine::Shader> vr_dot_shader;
    std::shared_ptr<engine::Texture> halo_texture;
    std::shared_ptr<engine::Shader> clear_depth_shader;
    std::array<std::shared_ptr<engine::Shader>, 3> sun_ignore_shadows_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> sun_without_shadows_shaders;
    std::array<std::array<std::shared_ptr<engine::Shader>, 2>, 3> sun_with_shadows_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> point_light_inside_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> point_light_outside_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> fog_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> cube_fog_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> ground_fog_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> resolve_depth_shaders;
    std::array<std::shared_ptr<engine::Shader>, 3> msaa_edge_detection_shaders;
    std::array<std::shared_ptr<engine::Shader>, 5> tone_mapping_shaders;
    std::shared_ptr<engine::Shader> motion_vector_modulus_shader;
    std::shared_ptr<engine::Shader> static_motion_vectors_shader;

    RendererObjects() = default;
    RendererObjects(RendererObjects const&) = delete;
    RendererObjects& operator=(RendererObjects const&) = delete;
};

struct HaloLightCandidate {
    engine::IntrusivePointer<engine::RefObject> light;
    float squared_distance = 0;
    float sample_area = 0;
    std::int32_t halo_index = -1;
};

struct EngineOwnedLightSample {
    engine::LightEntity* light;
    float distance_squared;
};

struct EngineOwnedLightEntry {
    engine::Vector3<float> position;
    float inverse_squared_range;
    engine::Vector3<float> scaled_color;
    engine::Vector3<float> spot_direction;
    engine::Vector2<float> spot_parameters;
    bool spot;
};
void create_spot_volume_shader(engine::JobState& job, std::uint64_t flags, std::int32_t forward_pass, PointLightVolume* volume);

}
