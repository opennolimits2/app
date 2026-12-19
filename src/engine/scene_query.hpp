#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace engine {

struct CollisionBox;
struct MeshBase;
struct Ray;

enum class SceneQueryMode : std::int32_t {
    skip_non_solid = 0x1,
    alpha_test_non_solid = 0x2,
    skip_no_shadow_receive = 0x4,
};
}

template <>
inline constexpr bool is_flag_enum<engine::SceneQueryMode> = true;

namespace engine {
struct AlignedSweep {
    AxisAlignedBoundingBox box;
    Vector3<float> direction;
    bool reports_initial_overlap = false;
};

struct SceneQuery {
    std::uint32_t layer_mask = 0;
    SceneQueryMode mode{};
    std::int32_t hit_index = 0;
    IntrusivePointer<MeshBase> hit_object;
    Matrix4x3rm<float> hit_transform = Matrix4x3rm<float>::identity();
    Plane<float> hit_plane;
    Matrix4x3rm<float> transform = Matrix4x3rm<float>::identity();
    MeshBase* collision_geometry = nullptr;
    float distance = 0;
    std::int32_t current_entity_id = 0;
    std::int32_t hit_entity_id = 0;

    explicit SceneQuery(float maximum_distance);
    SceneQuery(SceneQuery const&) = delete;
    SceneQuery& operator=(SceneQuery const&) = delete;
    ~SceneQuery();
    void reset(float maximum_distance);
    void record_hit(std::uint32_t index, float time);
};

bool query_scene(CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query);
bool query_scene_ray(std::uint32_t layer_mask, SceneQueryMode const* mode, Ray const* ray);
bool query_scene_aligned(AlignedSweep const* sweep, SceneQuery* query);

}
