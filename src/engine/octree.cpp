#include "engine/octree.hpp"

#include "engine/allege.hpp"
#include "engine/collision_box.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/ray.hpp"
#include "engine/engine.hpp"
#include "engine/frustum.hpp"
#include "engine/frustum_query.hpp"
#include "engine/game_object.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/octree_iterator.hpp"
#include "engine/octree_node_pool.hpp"
#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/scene_query.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/view_state.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace engine {
namespace {
constexpr std::array<std::uint32_t, 7> LEADING_OCTANT_ORDER = {0, 1, 2, 4, 3, 5, 6};
constexpr std::uint32_t FARTHEST_OCTANT = 7;
constexpr Vector4<float> OCCLUDER_COLOR = {.x = 0.0f, .y = 1.0f, .z = 1.0f,
                                           .w = 1.0f};
}

bool OctreeNode::has_objects() const {
    if (first_object != nullptr) {
        return true;
    }
    for (auto const* child : children) {
        if (child != nullptr && child->has_objects()) {
            return true;
        }
    }
    return false;
}

OctreeNode* OctreeNode::single_child() const {
    return children[31 - std::countl_zero(static_cast<std::uint32_t>(child_mask))];
}

std::uint32_t OctreeNode::nearest_octant(ViewState const* view) const {
    std::uint32_t octant = view->camera_position.x > bounds.center.x ? 1 : 0;
    if (view->camera_position.y > bounds.center.y) {
        octant |= 2;
    }
    if (view->camera_position.z > bounds.center.z) {
        octant |= 4;
    }
    return octant;
}

bool OctreeNode::passes_occlusion(SoftwareOcclusionState* state) {
    auto const* object = first_object.get();
    auto const crowded = object != nullptr && object->next_in_octree_node != nullptr;
    auto const tested = crowded || child_count > 1 || (child_count != 0 && object != nullptr);
    if (!tested) {
        return true;
    }
    auto const visible = state->test_box(&bounds);
    auto const slot = state->visibility_slot;
    if (slot < 0) {
        return visible;
    }
    auto& frame = visible_frames[static_cast<std::uint32_t>(slot)];
    if (visible) {
        frame = state->frame_number;
        return true;
    }
    return state->frame_number - frame < 4u;
}

void OctreeNode::collect_render_objects(ViewState const* view, std::uint32_t plane_mask, VisibleObjectList* list) const {
    auto mask = plane_mask;
    if (!view->intersects_axis_aligned_box(bounds, mask)) {
        return;
    }
    if (mask == 0) {
        collect_render_objects_inside(view, list);
        return;
    }
    for (auto const* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        object->collect_visible(*view, mask, *list);
    }
    if (child_count == 0) {
        return;
    }
    if (child_count == 1) {
        single_child()->collect_render_objects(view, mask, list);
        return;
    }
    auto const nearest = nearest_octant(view);
    for (auto const order : LEADING_OCTANT_ORDER) {
        if (auto const* child = children[nearest ^ order]) {
            child->collect_render_objects(view, mask, list);
        }
    }
    if (auto const* child = children[nearest ^ FARTHEST_OCTANT]) {
        child->collect_render_objects(view, mask, list);
    }
}

void OctreeNode::collect_render_objects_inside(ViewState const* view, VisibleObjectList* list) const {
    auto const* node = this;
    while (true) {
        for (auto const* object = node->first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
            object->collect_visible(*view, 0, *list);
        }
        if (node->child_count == 1) {
            node = node->single_child();
            continue;
        }
        if (node->child_count == 0) {
            return;
        }
        auto const nearest = node->nearest_octant(view);
        for (auto const order : LEADING_OCTANT_ORDER) {
            if (auto const* child = node->children[nearest ^ order]) {
                child->collect_render_objects_inside(view, list);
            }
        }
        node = node->children[nearest ^ FARTHEST_OCTANT];
        if (node == nullptr) {
            return;
        }
    }
}

void OctreeNode::render_objects(ViewState const* view, std::uint32_t plane_mask) const {
    auto mask = plane_mask;
    if (!view->intersects_axis_aligned_box(bounds, mask)) {
        return;
    }
    if (mask == 0) {
        render_objects_inside(view);
        return;
    }
    for (auto* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        object->render_visible(*view, mask);
    }
    if (child_count == 0) {
        return;
    }
    if (child_count == 1) {
        single_child()->render_objects(view, mask);
        return;
    }
    auto const nearest = nearest_octant(view);
    for (auto const order : LEADING_OCTANT_ORDER) {
        if (auto const* child = children[nearest ^ order]) {
            child->render_objects(view, mask);
        }
    }
    if (auto const* child = children[nearest ^ FARTHEST_OCTANT]) {
        child->render_objects(view, mask);
    }
}

void OctreeNode::draw_bounds(ViewState const* view, std::uint32_t plane_mask, DebugDrawFlag const* mode, DynamicDraw* draw) {
    if (!view->intersects_axis_aligned_box(bounds, plane_mask)) {
        return;
    }
    if (has_flag(*mode, DebugDrawFlag::octree_node_bounds)) {
        auto const red = static_cast<float>(random_fraction());
        auto const green = static_cast<float>(random_fraction());
        auto const blue = static_cast<float>(random_fraction());
        draw->float_color = {.x = red, .y = green, .z = blue, .w = 1.0f};
        draw->current_color_type = VertexColorFormat::floating_point;
        bounds.draw_edges(draw);
    }
    for (auto* const child : children) {
        if (child != nullptr) {
            child->draw_bounds(view, plane_mask, mode, draw);
        }
    }
    for (auto* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        object->draw_debug_bounds(view, static_cast<std::int32_t>(plane_mask), mode, draw);
    }
}

void draw_occluder_bounds(DynamicDraw* draw) {
    auto* const manager = PerspectiveShadowMapManager::instance();
    if (manager == nullptr || manager->split_count == 0) {
        return;
    }
    auto const doubled = static_cast<std::uint32_t>(manager->split_count) << 1;
    auto const pass_count = static_cast<std::int64_t>(static_cast<std::int32_t>(doubled > 1 ? doubled : 1));
    std::int64_t pass = 0;
    do {
        Matrix4x4<float> matrix;
        manager->pass_matrix(static_cast<std::size_t>(pass), matrix);
        invert_matrix4x4_dispatched(matrix, matrix);
        Frustum frustum;
        frustum.reset();
        frustum.compute_corners(matrix);
        frustum.compute_planes();
        draw->float_color = OCCLUDER_COLOR;
        draw->current_color_type = VertexColorFormat::floating_point;
        frustum.draw_edges(draw);
        ++pass;
    } while (pass != pass_count);
}

void OctreeNode::render_objects_inside(ViewState const* view) const {
    auto const* node = this;
    while (true) {
        for (auto* object = node->first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
            object->render_visible(*view, 0);
        }
        if (node->child_count == 1) {
            node = node->single_child();
            continue;
        }
        if (node->child_count == 0) {
            return;
        }
        auto const nearest = node->nearest_octant(view);
        for (auto const order : LEADING_OCTANT_ORDER) {
            if (auto const* child = node->children[nearest ^ order]) {
                child->render_objects_inside(view);
            }
        }
        node = node->children[nearest ^ FARTHEST_OCTANT];
        if (node == nullptr) {
            return;
        }
    }
}

void OctreeNode::collect_occlusion_objects(ViewState const* view, std::uint32_t plane_mask, SoftwareOcclusionState* state) {
    auto mask = plane_mask;
    if (!view->intersects_axis_aligned_box(bounds, mask)) {
        return;
    }
    if (mask == 0) {
        collect_occlusion_objects_inside(view, state);
        return;
    }
    if (!passes_occlusion(state)) {
        return;
    }
    for (auto const* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        object->collect_occlusion_objects(*view, mask, state);
    }
    if (child_count == 0) {
        return;
    }
    if (child_count == 1) {
        single_child()->collect_occlusion_objects(view, mask, state);
        return;
    }
    auto const nearest = nearest_octant(view);
    for (auto const order : LEADING_OCTANT_ORDER) {
        if (auto* child = children[nearest ^ order]) {
            child->collect_occlusion_objects(view, mask, state);
        }
    }
    if (auto* child = children[nearest ^ FARTHEST_OCTANT]) {
        child->collect_occlusion_objects(view, mask, state);
    }
}

void OctreeNode::collect_occlusion_objects_inside(ViewState const* view, SoftwareOcclusionState* state) {
    auto* node = this;
    while (true) {
        if (!node->passes_occlusion(state)) {
            return;
        }
        for (auto const* object = node->first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
            object->collect_occlusion_objects(*view, 0, state);
        }
        if (node->child_count == 1) {
            node = node->single_child();
            continue;
        }
        if (node->child_count == 0) {
            return;
        }
        auto const nearest = node->nearest_octant(view);
        for (auto const order : LEADING_OCTANT_ORDER) {
            if (auto* child = node->children[nearest ^ order]) {
                child->collect_occlusion_objects_inside(view, state);
            }
        }
        node = node->children[nearest ^ FARTHEST_OCTANT];
        if (node == nullptr) {
            return;
        }
    }
}

GameObjectFlag OctreeNode::octant_flags(std::int32_t octant) {
    return static_cast<GameObjectFlag>(static_cast<std::uint32_t>(octant * 2 + 2));
}

namespace {
constexpr std::size_t OCTREE_CHUNK_SIZE = 0x1a;
constexpr std::uint8_t main_octree_flags = 0x30;
constexpr std::int32_t UNVISITED_FRAME = -2;

std::vector<OctreeNode> create_node_chunk(std::size_t count) {
    std::vector<OctreeNode> nodes(count);
    for (auto& node : nodes) {
        node.visible_frames.fill(static_cast<std::uint32_t>(UNVISITED_FRAME));
    }
    return nodes;
}

}

OctreeNode::~OctreeNode() {
    while (first_object != nullptr) {
        auto const object = std::move(first_object);
        first_object = std::move(object->next_in_octree_node);
        object->previous_in_octree_node = nullptr;
        object->octree_node = nullptr;
    }
}

OctreeNode* OctreeNodePool::allocate() {
    if (!free_nodes.empty()) {
        auto* const node = free_nodes.back();
        free_nodes.pop_back();
        return node;
    }
    if (remaining != 0) {
        ASSERT(!chunks.empty());
        auto* const node = chunks.back().data() + (chunk_size - remaining);
        --remaining;
        return node;
    }
    remaining = chunk_size - 1;
    return chunks.emplace_back(create_node_chunk(chunk_size)).data();
}

Octree::Octree(float cell_extent, float cell_looseness, std::uint16_t cell_depth, std::uint8_t cell_flags)
    : extent(cell_extent), looseness(cell_looseness), depth(cell_depth), flags(cell_flags) {
    node_pool.chunk_size = OCTREE_CHUNK_SIZE;
    ASSERT(cell_looseness >= 1.0f);
    ASSERT(cell_extent > 0.0f);
    ASSERT((cell_flags & main_octree_flags) == 0 || !in_render);
    OctreeNode* const node = node_pool.allocate();
    auto const half_extent = cell_extent * 0.5f;
    ++node_count;
    node->bounds = {.center = {}, .half_extents = {.x = half_extent, .y = half_extent, .z = half_extent}};
    node->parent = nullptr;
    node->octree = this;
    node->depth = 0;
    node->can_subdivide = true;
    node->recycled = false;
    node->visible_frames.fill(static_cast<std::uint32_t>(UNVISITED_FRAME));
    root = node;
}

namespace {
constexpr std::array<float, 9> CHILD_OFFSET_SCALES = {0.25f, 0.125f, 0.0625f, 0.03125f, 0.015625f, 0.0078125f, 0.00390625f, 0x1p-9f, 0x1p-10f};
constexpr std::uint8_t MAXIMUM_CHILD_COUNT = 8;

AxisAlignedBoundingBox octant_bounds(OctreeNode const* node, std::int32_t octant, float offset, float half_extent) {
    return {
        .center = {.x = node->bounds.center.x + ((octant & 1) == 0 ? -offset : offset),
                   .y = node->bounds.center.y + ((octant & 2) == 0 ? -offset : offset),
                   .z = ((octant & 4) == 0 ? -offset : offset) + node->bounds.center.z},
        .half_extents = {.x = half_extent, .y = half_extent, .z = half_extent},
    };
}

}

float OctreeNode::placement_offset() const {
    auto const* const owner = octree;
    ASSERT(owner != nullptr);
    auto const extent = owner->extent;
    ASSERT(extent > 0.0f);
    if (depth >= 9) {
        auto offset = extent * 0x1p-10f;
        for (auto count = depth - 8; count != 0; --count) {
            offset = offset * 0.5f;
        }
        return offset;
    }
    return extent * CHILD_OFFSET_SCALES[depth];
}

std::int32_t OctreeNode::containing_octant(AxisAlignedBoundingBox const* object_bounds, float offset, float half_extent) const {
    auto const delta_x = object_bounds->center.x - bounds.center.x;
    auto const delta_y = object_bounds->center.y - bounds.center.y;
    auto const delta_z = object_bounds->center.z - bounds.center.z;
    std::int32_t octant = delta_x >= 0 ? 1 : 0;
    if (delta_y >= 0) {
        octant |= 2;
    }
    if (delta_z >= 0) {
        octant |= 4;
    }
    if (auto const* child = children[static_cast<std::uint32_t>(octant)]) {
        return object_bounds->is_inside(child->bounds) ? octant : -1;
    }
    return object_bounds->is_inside(octant_bounds(this, octant, offset, half_extent)) ? octant : -1;
}

void OctreeNode::attach_object(GameObject* object, std::int32_t octant) {
    auto const flags_of_octant = octant >= 0 ? octant_flags(octant) : GameObjectFlag{};
    auto const flags = flags_of_octant | (object->flags & ~GameObjectFlag::octree_octant);
    object->set_flags(flags);
    auto retained = IntrusivePointer<GameObject>::retained(object);
    object->octree_node = this;
    if (first_object != nullptr) {
        first_object->previous_in_octree_node = object;
        object->next_in_octree_node = std::move(first_object);
    }
    first_object = std::move(retained);
}

void OctreeNode::place_object(GameObject* object, AxisAlignedBoundingBox const* object_bounds) {
    ASSERT(object->next_in_octree_node == nullptr);
    ASSERT(object->previous_in_octree_node == nullptr);
    ASSERT(object->octree_node == nullptr);
    auto const offset = placement_offset();
    auto const half_extent = offset * octree->looseness;
    auto const octant = containing_octant(object_bounds, offset, half_extent);
    if (!can_subdivide || octant < 0) {
        attach_object(object, octant);
        return;
    }
    if (auto* const child = children[static_cast<std::uint32_t>(octant)]) {
        child->place_object(object, object_bounds);
        return;
    }
    auto const flags_of_octant = octant_flags(octant);
    GameObject* previous = nullptr;
    OctreeNode* created = nullptr;
    auto attach_here = true;
    for (auto* current = first_object.get(); current != nullptr;) {
        auto* const next = current->next_in_octree_node.get();
        if ((current->flags & GameObjectFlag::octree_octant) != flags_of_octant) {
            previous = current;
            current = next;
            continue;
        }
        if (created == nullptr) {
            auto const creation_offset = placement_offset();
            auto const creation_half_extent = creation_offset * octree->looseness;
            auto const child_bounds = octant_bounds(this, octant, creation_offset, creation_half_extent);
            created = octree->create_node(&child_bounds, this);
            created->child_index = static_cast<std::uint8_t>(octant);
            children[static_cast<std::uint32_t>(octant)] = created;
            ASSERT(child_count < MAXIMUM_CHILD_COUNT);
            ++child_count;
            auto const child_bit = static_cast<std::uint8_t>(1u << octant);
            ASSERT((child_mask & child_bit) == 0);
            child_mask = static_cast<std::uint8_t>(child_mask | child_bit);
            created->place_object(object, object_bounds);
            attach_here = false;
        }
        IntrusivePointer<GameObject> held_object;
        if (previous != nullptr) {
            held_object = std::move(previous->next_in_octree_node);
            previous->next_in_octree_node = std::move(current->next_in_octree_node);
            if (next != nullptr) {
                next->previous_in_octree_node = previous;
            }
        } else {
            ASSERT(first_object.get() == current);
            held_object = std::move(first_object);
            first_object = std::move(current->next_in_octree_node);
            if (next != nullptr) {
                next->previous_in_octree_node = nullptr;
            }
        }
        current->previous_in_octree_node = nullptr;
        current->octree_node = nullptr;
        auto const current_bounds = current->enclosing_axis_aligned_box();
        created->place_object(current, &current_bounds);
        current = next;
    }
    if (attach_here) {
        attach_object(object, octant);
    }
}

void OctreeNode::remove_object(GameObject* object) {
    ASSERT(object->octree_node == this);
    ASSERT(first_object != nullptr);
    auto* const next = object->next_in_octree_node.get();
    auto* const previous = object->previous_in_octree_node;
    IntrusivePointer<GameObject> held_object;
    if (first_object.get() == object) {
        ASSERT(previous == nullptr);
        if (next != nullptr) {
            ASSERT(next->previous_in_octree_node == object);
            next->previous_in_octree_node = nullptr;
        }
        held_object = std::move(first_object);
        first_object = std::move(object->next_in_octree_node);
    } else {
        ASSERT(previous != nullptr);
        held_object = std::move(previous->next_in_octree_node);
        previous->next_in_octree_node = std::move(object->next_in_octree_node);
        if (next != nullptr) {
            next->previous_in_octree_node = previous;
        }
    }
    object->octree_node = nullptr;
    auto const cleared_flags = object->flags & ~GameObjectFlag::octree_octant;
    object->set_flags(cleared_flags);
    object->previous_in_octree_node = nullptr;
    held_object.reset();
    if (child_count != 0) {
        return;
    }
    if (first_object != nullptr && first_object->next_in_octree_node != nullptr) {
        return;
    }
    if (depth == 0) {
        return;
    }
    ASSERT(parent != nullptr);
    parent->collapse_child(this);
}

void OctreeNode::collapse_child(OctreeNode* child) {
    ASSERT(child->parent == this);
    auto const count = child_count;
    ASSERT(count != 0);
    auto const index = child->child_index;
    ASSERT(index < 8);
    ASSERT(children[index] == child);
    auto const previous_can_subdivide = can_subdivide;
    children[index] = nullptr;
    ASSERT(count < 9);
    child_count = static_cast<std::uint8_t>(count - 1);
    auto const child_bit = static_cast<std::uint8_t>(1u << index);
    ASSERT((child_mask & child_bit) != 0);
    child_mask = static_cast<std::uint8_t>(child_mask & ~child_bit);
    can_subdivide = false;
    auto objects = std::move(child->first_object);
    child->parent = nullptr;
    octree->recycle_node(child);
    while (objects != nullptr) {
        auto const object = std::move(objects);
        ASSERT(object->octree_node == child);
        objects = std::move(object->next_in_octree_node);
        object->previous_in_octree_node = nullptr;
        object->octree_node = nullptr;
        auto const object_bounds = object->enclosing_axis_aligned_box();
        place_object(object.get(), &object_bounds);
    }
    can_subdivide = previous_can_subdivide;
    if (first_object != nullptr && first_object->next_in_octree_node != nullptr) {
        return;
    }
    if (child_count != 0 || depth == 0) {
        return;
    }
    parent->collapse_child(this);
}

void OctreeNode::accept(OctreeIterator* visitor) {
    for (auto* node = this; node != nullptr; node = node->children[7]) {
        for (auto* object = node->first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
            object->accept(visitor);
        }
        for (std::size_t index = 0; index < 7; ++index) {
            if (auto* const child = node->children[index]) {
                child->accept(visitor);
            }
        }
    }
}

OctreeNode* Octree::create_node(AxisAlignedBoundingBox const* node_bounds, OctreeNode* parent) {
    ASSERT((this->flags & main_octree_flags) == 0 || !in_render);

    std::uint32_t node_depth = 0;
    auto may_subdivide = true;
    if (parent != nullptr) {
        auto const parent_depth = parent->depth;
        ASSERT(parent_depth != 0xffff);
        node_depth = parent_depth + 1u;
        may_subdivide = parent_depth < depth;
    }
    auto* node = recycled_nodes;
    if (node != nullptr) {
        recycled_nodes = node->parent;
    } else {
        node = node_pool.allocate();
        node->octree = this;
        ++node_count;
    }
    node->can_subdivide = may_subdivide;
    node->recycled = false;
    node->bounds = *node_bounds;
    node->parent = parent;
    node->depth = static_cast<std::uint16_t>(node_depth);
    node->visible_frames.fill(static_cast<std::uint32_t>(UNVISITED_FRAME));
    return node;
}

void Octree::recycle_node(OctreeNode* node) {
    ASSERT((this->flags & main_octree_flags) == 0 || !in_render);

    ASSERT(node->octree == this);
    ASSERT(node->first_object == nullptr);
    ASSERT(node->child_count == 0);
    ASSERT(node->depth != 0);
    node->recycled = true;
    node->depth = 0;
    node->parent = recycled_nodes;
    recycled_nodes = node;
}

void Octree::insert(GameObject* object) {
    ASSERT((this->flags & main_octree_flags) == 0 || !in_render);

    ASSERT(object->octree_node == nullptr);
    ASSERT(object->next_in_octree_node == nullptr);
    ASSERT(object->previous_in_octree_node == nullptr);
    auto const object_bounds = object->enclosing_axis_aligned_box();
    root->place_object(object, &object_bounds);
    object->on_inserted_into_octree(this);
}

void Octree::remove(GameObject* object) {
    ASSERT((this->flags & main_octree_flags) == 0 || !in_render);

    auto* const node = object->octree_node;
    ASSERT(node != nullptr);
    ASSERT(node->octree == this);
    auto const held_object = IntrusivePointer<GameObject>::retained(object);
    node->remove_object(object);
    object->on_removed_from_octree(this);
}

void Octree::reintegrate(GameObject* object) {
    ASSERT((this->flags & main_octree_flags) == 0 || !in_render);

    auto* const node = object->octree_node;
    if (node == nullptr || node->octree != this) {
        Tools::intern_error("reintegrate with invalid object");
    }
    auto const object_bounds = object->enclosing_axis_aligned_box();
    auto const held_object = IntrusivePointer<GameObject>::retained(object);
    node->remove_object(object);
    if (!node->recycled && node->octree == this && object_bounds.is_inside(node->bounds)) {
        node->place_object(object, &object_bounds);
    } else {
        root->place_object(object, &object_bounds);
    }
}

void OctreeNode::visit(IntersectionObject const* bounding_object, bool inside, void* iterator) const {
    bool node_inside = inside;
    if (!inside) {
        if (!bounding_object->intersects_aligned_box(&bounds, &node_inside)) {
            return;
        }
    }
    for (auto* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        object->visit(bounding_object, node_inside, iterator);
    }
    for (auto* const child : children) {
        if (child != nullptr) {
            child->visit(bounding_object, node_inside, iterator);
        }
    }
}

bool OctreeNode::query_frustum(FrustumQuery* query) const {
    bool inside = false;
    if (!bounds.inside_frustum(&query->frustum, &inside)) {
        return false;
    }
    bool any_hit = false;
    for (auto* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        if (object->query_frustum(query) != 0) {
            any_hit = true;
        }
    }
    for (auto* const child : children) {
        if (child != nullptr && child->query_frustum(query)) {
            any_hit = true;
        }
    }
    return any_hit;
}

bool OctreeNode::query_sweep(AlignedSweep const* sweep, SceneQuery* query) {
    if (!sweep->box.sweep_hits_axis_aligned(&sweep->direction, &bounds, query->distance)) {
        return false;
    }
    auto hit = false;
    for (auto const* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        if (object->query_sweep(sweep, query)) {
            hit = true;
        }
    }
    for (auto* child : children) {
        if (child != nullptr && child->query_sweep(sweep, query)) {
            hit = true;
        }
    }
    return hit;
}

bool OctreeNode::query_ray(std::uint32_t layer_mask, SceneQueryMode const* mode, Ray const* ray) {
    if (!bounds.ray_hits(&ray->origin, &ray->direction)) {
        return false;
    }
    for (auto* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        auto object_mode = *mode;
        if (object->intersects_ray(layer_mask, &object_mode, ray)) {
            return true;
        }
    }
    for (auto* child : children) {
        if (child == nullptr) {
            continue;
        }
        auto child_mode = *mode;
        if (child->query_ray(layer_mask, &child_mode, ray)) {
            return true;
        }
    }
    return false;
}

bool OctreeNode::query_box(CollisionBox const* box, Vector3<float> const* direction, SceneQuery* query) {
    if (!box->box.sweep_hits_axis_aligned(direction, &bounds, query->distance)) {
        return false;
    }
    auto hit = false;
    for (auto const* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        if (object->query_box(box, direction, query)) {
            hit = true;
        }
    }
    for (auto* child : children) {
        if (child != nullptr && child->query_box(box, direction, query)) {
            hit = true;
        }
    }
    return hit;
}

bool OctreeNode::intersect_ray(RayIntersection* intersection, Ray const* ray) {
    if (!bounds.ray_hits_within(intersection->distance, &ray->origin, &ray->direction)) {
        return false;
    }
    auto hit = false;
    for (auto* object = first_object.get(); object != nullptr; object = object->next_in_octree_node.get()) {
        auto const object_hit = object->intersect_ray(intersection, ray);
        hit = object_hit ? true : hit;
    }
    for (auto* child : children) {
        if (child != nullptr) {
            auto const child_hit = child->intersect_ray(intersection, ray);
            hit = child_hit ? true : hit;
        }
    }
    return hit;
}
}
