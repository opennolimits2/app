#pragma once

#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/visible_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

enum class DebugDrawFlag : std::uint8_t;
struct CollisionBox;
struct DynamicDraw;
struct GameObject;
struct IntersectionObject;
struct FrustumQuery;
struct OctreeIterator;
struct Octree;
struct OctreeNode;
struct Ray;
struct RayIntersection;
struct AlignedSweep;
struct SceneQuery;
struct SoftwareOcclusionState;
struct ViewState;
enum class SceneQueryMode : std::int32_t;
enum class GameObjectFlag : std::uint32_t;

struct OctreeNode {
    std::uint16_t depth = 0;
    bool can_subdivide = false;
    bool recycled = false;
    std::uint8_t child_count = 0;
    std::uint8_t child_mask = 0;
    std::uint8_t child_index = 0;
    AxisAlignedBoundingBox bounds;
    std::array<OctreeNode*, 8> children = {};
    IntrusivePointer<GameObject> first_object;
    std::array<std::uint32_t, 8> visible_frames = {};
    OctreeNode* parent = nullptr;
    Octree* octree = nullptr;

    ~OctreeNode();
    OctreeNode* single_child() const;
    bool query_box(CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query);
    bool query_sweep(AlignedSweep const* sweep, SceneQuery* query);
    bool query_ray(std::uint32_t layer_mask, SceneQueryMode const* mode, Ray const* ray);
    bool has_objects() const;
    bool intersect_ray(RayIntersection* intersection, Ray const* ray);
    bool query_frustum(FrustumQuery* query) const;
    void place_object(GameObject* object, AxisAlignedBoundingBox const* object_bounds);
    void remove_object(GameObject* object);
    void collapse_child(OctreeNode* child);
    void accept(OctreeIterator* visitor);
    std::uint32_t nearest_octant(ViewState const* view) const;
    bool passes_occlusion(SoftwareOcclusionState* state);
    void collect_render_objects(ViewState const* view, std::uint32_t plane_mask, VisibleObjectList* list) const;
    void collect_render_objects_inside(ViewState const* view, VisibleObjectList* list) const;
    void render_objects(ViewState const* view, std::uint32_t plane_mask) const;
    void render_objects_inside(ViewState const* view) const;
    void collect_occlusion_objects(ViewState const* view, std::uint32_t plane_mask, SoftwareOcclusionState* state);
    void collect_occlusion_objects_inside(ViewState const* view, SoftwareOcclusionState* state);
    void draw_bounds(ViewState const* view, std::uint32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw);
    void visit(IntersectionObject const* bounding_object, bool inside, void* iterator) const;
    float placement_offset() const;
    std::int32_t containing_octant(AxisAlignedBoundingBox const* object_bounds, float offset, float half_extent) const;
    void attach_object(GameObject* object, std::int32_t octant);

private:
    static GameObjectFlag octant_flags(std::int32_t octant);
};

void draw_occluder_bounds(DynamicDraw* draw);

}
