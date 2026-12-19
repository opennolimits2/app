#pragma once

#include "engine/background_job.hpp"
#include "engine/flags.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_buffer.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "engine/visible_object.hpp"
#include "engine/octree_node_pool.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
enum class LogLevel : std::uint8_t;

enum class SpotShadowChange : std::uint32_t {
    uses_blend = 0x1,
    object_changed = 0x2,
    world_frame_changed = 0x4,
    level_of_detail_changed = 0x8,
    cache_dirty = 0x10,
    light_changed = 0x20,
    layers_changed = 0x40,
    records_changed = 0x80,
};
}

template <>
inline constexpr bool is_flag_enum<engine::SpotShadowChange> = true;

namespace engine {

struct GameObject;
struct Renderer;
struct LightEntity;
struct VisibleObject;
struct OctreeNode;
struct RenderBuffer;
struct RendererContext;
struct Texture;
struct FrameBuffer;

struct Octree {
    OctreeNode* root = nullptr;
    OctreeNode* recycled_nodes = nullptr;
    float extent = 0;
    float looseness = 0;
    std::int32_t node_count = 0;
    std::uint16_t depth = 0;
    std::uint8_t flags = 0;
    OctreeNodePool node_pool;

    Octree(float cell_extent, float cell_looseness, std::uint16_t cell_depth, std::uint8_t cell_flags);
    Octree(Octree const&) = delete;
    Octree& operator=(Octree const&) = delete;
    OctreeNode* create_node(AxisAlignedBoundingBox const* node_bounds, OctreeNode* parent);
    void recycle_node(OctreeNode* node);
    void insert(GameObject* object);
    void remove(GameObject* object);
    void reintegrate(GameObject* object);
    bool has_objects() const;
    void register_in_engine();
    void unregister_from_engine();
};

std::uint16_t octree_depth_for_extent(float world_extent, float root_extent, float looseness);

struct ShadowSplitBias {
    float texture_bias;
    float ride_texture_bias;
    float polygon_offset_factor;
    float ride_polygon_offset_factor;
    float shader_offset;
};

struct ShadowSplit {
    IntrusivePointer<FrameBuffer> render_target;
    std::shared_ptr<RenderBuffer> color_buffer;
    std::shared_ptr<Texture> global_texture;
    float near = 0;
    float overlap = 0;
    float far = 0;
    ShadowSplitBias bias;
    Matrix4x4<float> view_projection;
    Matrix4x4<float> focused_view_projection;
    bool valid = false;
    bool perspective_allowed = true;
};

struct ShadowCacheRecord {
    GameObject const* object = nullptr;
    std::int32_t level_of_detail = 0;
    std::int32_t world_frame = 0;
};

struct ShadowCacheEntry {
    IntrusivePointer<FrameBuffer> render_target;
    std::shared_ptr<Texture> depth_texture;
    std::vector<ShadowCacheRecord> records;
    std::int32_t slot_index = 0;
    std::int32_t light_entity_id = 0;
    std::int32_t render_layer_mask = 0;
    std::int32_t update_frequency = 0;
    std::int32_t age = 0;
    std::int32_t visibility_boost = 0;
    bool dirty = false;
};

struct ShadowPass {
    ViewState view;
    VisibleObjectList objects;
};

struct ShadowSplitRange {
    float near = 0;
    float far = 0;
    Vector2<float> focus;
    bool perspective_allowed = false;
    std::uint8_t index = 0;
};

std::unique_ptr<Octree>& scene_octree();
std::unique_ptr<Octree>& secondary_octree();
float& clipped_view_distance();
void set_sun_shadows(bool available, Vector3<float> const* direction);
SpotShadowChange update_shadow_cache_record(ShadowCacheRecord* record, VisibleObject const* item);

}
