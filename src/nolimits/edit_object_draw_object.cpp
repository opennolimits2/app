#include "nolimits/edit_object_draw_object.hpp"

#include "engine/allege.hpp"
#include "engine/clip_planes.hpp"
#include "engine/collision_mesh.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/face_list.hpp"
#include "engine/frustum_query.hpp"
#include "engine/game_object_message.hpp"
#include "engine/graph_tools.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/obb_intersection_object.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/triangle_sweep.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_bounds_message.hpp"
#include "nolimits/edit_object_draw.hpp"
#include "nolimits/edit_object_draw_points.hpp"
#include "nolimits/edit_object_draw_state.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"
#include "nolimits/edit_object_mesh_entry.hpp"
#include "nolimits/edit_object_pick_block.hpp"
#include "nolimits/edit_object_pick_object_message.hpp"
#include "nolimits/edit_object_visible_indices_message.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/park_frame.hpp"
#include "nolimits/registered_object.hpp"
#include "nolimits/ride.hpp"

#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

namespace {

constexpr auto BOUNDS_MARGIN = 0x1p-22f;
constexpr std::uint32_t LAST_LEVEL_INDEX = 2;
}

EditObjectDrawObject::EditObjectDrawObject(EditObject* new_owner, EditObjectRegistryType new_registry_type, engine::Entity* new_pick_object)
    : engine::GameObject(engine::GameObjectFlag{}) {
    draw_view.normal_matrix_computed = false;
    draw_view.render_layer_filter = 0;
    draw_view.variant_filter = 0;
    draw_view.viewport_width = 0;
    draw_view.viewport_height = 0;
    draw_view.orthographic = false;
    draw_view.view_projection_computed = false;
    draw_view.inverse_view_projection_attempted = false;
    owner = new_owner;
    blend_marker = false;
    registered = false;
    registry_type = new_registry_type;
    pick_object = new_pick_object;
    next_pending_draw = nullptr;
    if (requested_render_layers != 0) {
        requested_render_layers = 0;
        apply_render_layers();
    }
    frame = engine::Matrix4x3rm<float>::identity();
    frame_is_identity = true;
    bounds_computed = false;
}

void EditObjectDrawObject::reset() {
    segments.clear();
    triangles.clear();
    mesh_entries.clear();
    blend_marker = false;
    if (requested_render_layers != 0) {
        requested_render_layers = 0;
        apply_render_layers();
    }
    if (registered) {
        if (registry_type == EditObjectRegistryType::ordered) {
            release_ordered_registered_object(this);
        } else if (registry_type == EditObjectRegistryType::unordered) {
            release_unordered_registered_object(this);
        } else if (registry_type == EditObjectRegistryType::octree) {
            remove_from_octree();
        }
        registered = false;
    }
    bounds_computed = false;
    local_bounds = {};
    reset_local_bounds();
}

EditObjectDrawObject::~EditObjectDrawObject() {
    reset();
}

bool EditObjectDrawObject::draw_debug_bounds(engine::ViewState const*, std::int32_t, engine::DebugDrawFlag const*, engine::DynamicDraw*) {
    return false;
}

std::int32_t EditObjectDrawObject::select_level_of_detail(engine::ViewState const&) const {
    return 0;
}

void EditObjectDrawObject::apply_frame() {
    if (!blend_marker && bounds_computed) {
        auto const bounds = frame_is_identity ? local_bounds : local_bounds.transformed(frame);
        auto const current_flags = flags;
        if (has_flag(current_flags, engine::GameObjectFlag::renderable)) {
            auto const& current = local_bounding_box;
            auto const unchanged = !(current.center.x != bounds.center.x) && !(current.center.y != bounds.center.y) &&
                                   !(current.center.z != bounds.center.z) && !(current.half_extents.x != bounds.half_extents.x) &&
                                   !(current.half_extents.y != bounds.half_extents.y) && !(current.half_extents.z != bounds.half_extents.z) &&
                                   !(current.axes[0].x != bounds.axes[0].x) && !(current.axes[0].y != bounds.axes[0].y) &&
                                   !(current.axes[0].z != bounds.axes[0].z) && !(current.axes[1].x != bounds.axes[1].x) &&
                                   !(current.axes[1].y != bounds.axes[1].y) && !(current.axes[1].z != bounds.axes[1].z) &&
                                   !(current.axes[2].x != bounds.axes[2].x) && !(current.axes[2].y != bounds.axes[2].y) &&
                                   !(current.axes[2].z != bounds.axes[2].z);
            if (unchanged) {
                return;
            }
        }
        flags = (current_flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
        local_bounding_box = bounds;
        update_hierarchy(false, false, 0);
        return;
    }
    if (!has_flag(flags, engine::GameObjectFlag::renderable)) {
        return;
    }
    reset_local_bounds();
}

bool EditObjectDrawObject::recompute_local_bounds() {
    if (blend_marker) {
        return true;
    }
    engine::AxisAlignedBoundingBox box;
    engine::Vector3<float> minimum;
    engine::Vector3<float> maximum;
    auto const has_segments = !segments.empty();
    if (has_segments) {
        engine::GraphTools::include_in_bounds(segments.front().from, true, minimum, maximum, BOUNDS_MARGIN);
        engine::GraphTools::include_in_bounds(segments.front().to, false, minimum, maximum, BOUNDS_MARGIN);
        for (auto segment = segments.begin() + 1; segment != segments.end(); ++segment) {
            engine::GraphTools::include_in_bounds(segment->from, false, minimum, maximum, BOUNDS_MARGIN);
            engine::GraphTools::include_in_bounds(segment->to, false, minimum, maximum, BOUNDS_MARGIN);
        }
    }
    auto const has_triangles = !triangles.empty();
    if (has_triangles) {
        engine::GraphTools::include_in_bounds(triangles.front().first_corner, !has_segments, minimum, maximum, BOUNDS_MARGIN);
        engine::GraphTools::include_in_bounds(triangles.front().second_corner, false, minimum, maximum, BOUNDS_MARGIN);
        engine::GraphTools::include_in_bounds(triangles.front().third_corner, false, minimum, maximum, BOUNDS_MARGIN);
        for (auto triangle = triangles.begin() + 1; triangle != triangles.end(); ++triangle) {
            engine::GraphTools::include_in_bounds(triangle->first_corner, false, minimum, maximum, BOUNDS_MARGIN);
            engine::GraphTools::include_in_bounds(triangle->second_corner, false, minimum, maximum, BOUNDS_MARGIN);
            engine::GraphTools::include_in_bounds(triangle->third_corner, false, minimum, maximum, BOUNDS_MARGIN);
        }
    }
    auto box_empty = true;
    if (has_segments || has_triangles) {
        box.set_from_minimum_and_maximum(minimum, maximum);
        box_empty = false;
    }
    for (auto const& entry : mesh_entries) {
        if (box_empty) {
            box = entry.bounds;
            box_empty = false;
        } else {
            box.merge(entry.bounds);
        }
    }
    bounds_computed = true;
    local_bounds.center = box.center;
    local_bounds.half_extents = box.half_extents;
    local_bounds.axes[0] = {.x = 1.0f};
    local_bounds.axes[1] = {.y = 1.0f};
    local_bounds.axes[2] = {.z = 1.0f};
    apply_frame();
    return true;
}

void EditObjectLevelOfDetailMesh::add_level(std::uint32_t index, float distance, engine::StandardMesh* mesh, bool forced) {
    if (index > LAST_LEVEL_INDEX) {
        return;
    }
    if (levels[index].get() != mesh) {
        levels[index] = engine::IntrusivePointer<engine::StandardMesh>::retained(mesh);
    }
    level_distances[index] = distance * distance;
    if (forced) {
        forced_level = static_cast<std::int32_t>(index);
    }
    if (index != 0 || mesh == nullptr) {
        return;
    }
    auto const vertex_count = mesh->get_vertex_count();
    if (vertex_count < 1) {
        return;
    }
    engine::Vector3<float> minimum;
    engine::Vector3<float> maximum;
    engine::GraphTools::include_in_bounds(mesh->vertices[0].position, true, minimum, maximum, BOUNDS_MARGIN);
    for (std::int32_t vertex_index = 1; vertex_index < vertex_count; ++vertex_index) {
        engine::GraphTools::include_in_bounds(mesh->vertices[vertex_index].position, false, minimum, maximum, BOUNDS_MARGIN);
    }
    bounds.set_from_minimum_and_maximum(minimum, maximum);
}

void EditObjectDrawObject::add_triangle(EditObjectPickBlock const* pick, engine::Vector3<float> const* first, std::uint32_t first_color,
                                        engine::Vector3<float> const* second, std::uint32_t second_color, engine::Vector3<float> const* third,
                                        std::uint32_t third_color, std::uint32_t render_layers, std::uint32_t variant_mask, std::int32_t draw_state_index,
                                        bool marks_blend) {
    auto& triangle = triangles.emplace_back();
    triangle.pick = *pick;
    triangle.first_corner = *first;
    triangle.second_corner = *second;
    triangle.third_corner = *third;
    triangle.vertex_colors = {first_color, second_color, third_color};
    triangle.render_layers = render_layers;
    triangle.variant_mask = variant_mask;
    triangle.draw_state_index = draw_state_index;
    auto const requested = requested_render_layers;
    auto const combined = requested | render_layers;
    if (requested != combined) {
        requested_render_layers = combined;
        apply_render_layers();
    }
    if (marks_blend) {
        blend_marker = true;
    }
}

void EditObjectDrawObject::add_quad_triangles(EditObjectPickBlock const* pick, engine::Vector3<float> const* first, engine::Vector3<float> const* second,
                                              engine::Vector3<float> const* third, engine::Vector3<float> const* fourth, std::uint32_t color,
                                              std::uint32_t render_layers, std::uint32_t variant_mask, std::int32_t draw_state_index, bool marks_blend) {
    auto& first_triangle = triangles.emplace_back();
    first_triangle.pick = *pick;
    first_triangle.first_corner = *first;
    first_triangle.second_corner = *second;
    first_triangle.third_corner = *third;
    first_triangle.vertex_colors = {color, color, color};
    first_triangle.render_layers = render_layers;
    first_triangle.variant_mask = variant_mask;
    first_triangle.draw_state_index = draw_state_index;
    auto& second_triangle = triangles.emplace_back();
    second_triangle.pick = *pick;
    second_triangle.first_corner = *third;
    second_triangle.second_corner = *fourth;
    second_triangle.third_corner = *first;
    second_triangle.vertex_colors = {color, color, color};
    second_triangle.render_layers = render_layers;
    second_triangle.variant_mask = variant_mask;
    second_triangle.draw_state_index = draw_state_index;
    auto const requested = requested_render_layers;
    auto const combined = requested | render_layers;
    if (requested != combined) {
        requested_render_layers = combined;
        apply_render_layers();
    }
    if (marks_blend) {
        blend_marker = true;
    }
}

void EditObjectDrawObject::add_segment(EditObjectPickBlock const* pick, engine::Vector3<float> const* from, engine::Vector3<float> const* to,
                                       std::uint32_t render_layers, std::uint32_t variant_mask, std::int32_t draw_state_index, bool marks_blend) {
    auto& segment = segments.emplace_back();
    segment.pick = *pick;
    segment.from = *from;
    segment.to = *to;
    segment.render_layers = render_layers;
    segment.variant_mask = variant_mask;
    segment.draw_state_index = draw_state_index;
    auto const requested = requested_render_layers;
    auto const combined = requested | render_layers;
    if (requested != combined) {
        requested_render_layers = combined;
        apply_render_layers();
    }
    if (marks_blend) {
        blend_marker = true;
    }
}

void EditObjectDrawObject::add_polyline_segments(EditObjectPickBlock const* pick, std::int32_t count, engine::Vector3<float> const* points,
                                                 std::uint32_t render_layers, std::uint32_t variant_mask, std::int32_t draw_state_index, bool marks_blend) {
    if (count >= 2) {
        for (std::uint64_t index = 1; index != static_cast<std::uint32_t>(count); ++index) {
            auto& segment = segments.emplace_back();
            segment.pick = *pick;
            segment.from = points[index - 1];
            segment.to = points[index];
            segment.render_layers = render_layers;
            segment.variant_mask = variant_mask;
            segment.draw_state_index = draw_state_index;
        }
    }
    auto const requested = requested_render_layers;
    auto const combined = requested | render_layers;
    if (requested != combined) {
        requested_render_layers = combined;
        apply_render_layers();
    }
    if (marks_blend) {
        blend_marker = true;
    }
}

namespace {
constexpr std::uint32_t CLIP_PLANE_INDEX = 6;

constexpr std::uint8_t CLIP_PLANE_MASK_BIT = 0x40;
}

bool EditObjectDrawObject::entry_is_visible(EditObjectDrawView const* view, EditObjectMeshEntry const* entry) const {
    auto plane_mask = view->view_state.active_plane_mask;
    if (blend_marker) {
        return view->view_state.intersects_axis_aligned_box(entry->blend_bounds, plane_mask);
    }
    if (frame_is_identity) {
        return view->view_state.intersects_axis_aligned_box(entry->bounds, plane_mask);
    }
    auto const transformed = entry->bounds.transformed(frame);
    return view->view_state.intersects_axis_aligned_box(transformed, plane_mask);
}

void EditObjectDrawObject::draw_segments(engine::DynamicDraw* draw, EditObjectDrawView* view) {
    auto* segment = segments.data();
    auto* const end = segment + segments.size();
    if (segment == end) {
        return;
    }
    EditObjectDrawState const* state = nullptr;
    auto began = false;
    std::int32_t previous_index = -1;
    std::uint32_t color = 0;
    auto scale = 1.0f;
    auto const layer_filter = view->render_layer_filter;
    auto const variant_filter = view->variant_filter;
    for (; segment != end; ++segment) {
        if ((segment->render_layers & layer_filter) == 0) {
            continue;
        }
        if ((segment->variant_mask & variant_filter) == 0) {
            continue;
        }
        if (!began) {
            draw->begin_primitives(engine::DynamicPrimitiveType::lines);
        }
        auto const index = segment->draw_state_index;
        if (index == previous_index) {
            if (state == nullptr) {
                began = true;
                continue;
            }
        } else {
            state = draw_state_at(this, index);
            scale = state->scale_for(view);
            color = state->color;
            previous_index = index;
        }
        auto* const vertices = reinterpret_cast<engine::ColoredVertex*>(draw->advance_primitive());
        vertices[0] = {.position = vertex_point(this, state, segment->from, scale), .color = color};
        vertices[1] = {.position = vertex_point(this, state, segment->to, scale), .color = color};
        began = true;
    }
    if (began) {
        draw->end_primitives();
    }
}

void EditObjectDrawObject::draw_triangles(engine::DynamicDraw* draw, EditObjectDrawView* view) {
    auto* triangle = triangles.data();
    auto* const end = triangle + triangles.size();
    if (triangle == end) {
        return;
    }
    EditObjectDrawState const* state = nullptr;
    auto began = false;
    std::int32_t previous_index = -1;
    auto scale = 1.0f;
    auto const layer_filter = view->render_layer_filter;
    auto const variant_filter = view->variant_filter;
    for (; triangle != end; ++triangle) {
        if ((triangle->render_layers & layer_filter) == 0) {
            continue;
        }
        if ((triangle->variant_mask & variant_filter) == 0) {
            continue;
        }
        auto const index = triangle->draw_state_index;
        if (index == previous_index) {
            if (state == nullptr) {
                continue;
            }
        } else {
            state = draw_state_at(this, index);
            scale = state->scale_for(view);
            previous_index = index;
        }
        if (!began) {
            draw->begin_primitives(engine::DynamicPrimitiveType::triangles);
        }
        auto* const vertices = reinterpret_cast<engine::ColoredVertex*>(draw->advance_primitive());
        vertices[0] = {.position = vertex_point(this, state, triangle->first_corner, scale), .color = triangle->vertex_colors[0]};
        vertices[1] = {.position = vertex_point(this, state, triangle->second_corner, scale), .color = triangle->vertex_colors[1]};
        vertices[2] = {.position = vertex_point(this, state, triangle->third_corner, scale), .color = triangle->vertex_colors[2]};
        began = true;
    }
    if (began) {
        draw->end_primitives();
    }
}

void EditObjectDrawObject::draw(EditObjectDrawView* view, engine::DynamicDraw* draw) {
    auto const clip_plane_needed = !has_flag(engine::render_target_attachment_bits, engine::RenderTargetAttachmentBit::clip_plane) &&
                                   view->view_state.has_plane(CLIP_PLANE_INDEX) && (view->view_state.active_plane_mask & CLIP_PLANE_MASK_BIT) != 0;
    if (clip_plane_needed) {
        auto const plane = view->view_state.clip_planes.planes[CLIP_PLANE_INDEX];
        engine::set_clip_plane(&plane);
    }
    if (!segments.empty()) {
        draw_segments(draw, view);
    }
    if (!triangles.empty()) {
        draw_triangles(draw, view);
    }
    if (!mesh_entries.empty()) {
        draw_meshes(draw, view);
    }
    if (clip_plane_needed) {
        engine::clear_clip_plane();
    }
}

namespace {
constexpr auto edit_object_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;

constexpr std::uint32_t FRUSTUM_PLANE_COUNT = 6;

constexpr std::size_t CLIPPED_POINT_CAPACITY = 16;

EditObjectDrawView copy_draw_view(engine::ViewState const* source) {
    EditObjectDrawView view;
    view.view_state.assign(*source);
    view.render_layer_filter = source->render_layer_mask;
    view.variant_filter = source->variant_mask;
    view.viewport_width = source->viewport.width;
    view.viewport_height = source->viewport.height;
    view.orthographic = has_flag(source->flags, engine::ViewStateFlag::orthographic);
    view.view_projection_computed = false;
    view.inverse_view_projection_attempted = false;
    view.normal_matrix_computed = false;
    return view;
}

bool contains_index(std::vector<std::int64_t> const* indices, std::int64_t index) {
    for (auto const position : *indices) {
        if (position == index) {
            return true;
        }
    }
    return false;
}

bool mesh_entry_in_frustum(EditObjectDrawObject const* object, EditObjectMeshEntry const* entry, engine::Frustum const* frustum) {
    bool inside;
    if (object->blend_marker) {
        return entry->blend_bounds.inside_frustum(frustum, &inside);
    }
    if (object->frame_is_identity) {
        return entry->bounds.inside_frustum(frustum, &inside);
    }
    auto const transformed = entry->bounds.transformed(object->frame);
    return transformed.inside_frustum(frustum, &inside);
}
}

struct PickDrawStateCache {
    EditObjectDrawState const* state = nullptr;
    float scale = 1.0f;
    std::int32_t previous_index = -1;

    bool select(EditObjectDrawObject const* object, std::int32_t index, EditObjectDrawView* view);
    engine::Vector3<float> vertex_position(EditObjectDrawObject const* object, EditObjectMeshEntry const* entry, engine::StandardMesh* level,
                                         std::int32_t vertex) const;
};

bool PickDrawStateCache::select(EditObjectDrawObject const* object, std::int32_t index, EditObjectDrawView* view) {
    if (index == previous_index) {
        return state != nullptr;
    }
    state = draw_state_at(object, index);
    scale = state->scale_for(view);
    previous_index = index;
    return true;
}

namespace {
bool record_pick_hit(EditObjectDrawObject const* object, engine::FrustumQuery* query, float& nearest, EditObjectPickBlock const& pick,
                     engine::Vector3<float> const& position) {
    auto const delta_x = position.x - query->origin.x;
    auto const delta_y = position.y - query->origin.y;
    auto const delta_z = position.z - query->origin.z;
    auto const depth = pick.depth_offset + std::sqrt(delta_z * delta_z + (delta_x * delta_x + delta_y * delta_y));
    if (!(depth < nearest)) {
        return false;
    }
    query->record_hit(static_cast<engine::RefObject*>(object->pick_object), pick.index, &position, pick.distance,
                      depth, pick.picks_object);
    nearest = depth;
    return true;
}
}

engine::Vector3<float> PickDrawStateCache::vertex_position(EditObjectDrawObject const* object, EditObjectMeshEntry const* entry, engine::StandardMesh* level,
                                                         std::int32_t vertex) const {
    engine::Vector3<float> local;
    level->get_vertex_position(static_cast<std::uint32_t>(vertex), &local);
    engine::Vector3<float> world;
    engine::transform_point_matrix4x3rm_dispatched(entry->frame, local, world);
    return vertex_point(object, state, world, scale);
}

bool EditObjectDrawObject::pick_mesh_entry(engine::FrustumQuery* query, EditObjectDrawView* view, PickDrawStateCache& cache, float& nearest,
                                           EditObjectMeshEntry const* entry) const {
    if ((entry->render_layers & query->layer_mask) == 0) {
        return false;
    }
    if ((entry->variant_mask & query->variant_mask) == 0) {
        return false;
    }
    if (entry->pick.pick_disabled) {
        return false;
    }
    if (!mesh_entry_in_frustum(this, entry, &query->frustum)) {
        return false;
    }
    auto* const level = entry->pick_level_of_detail(query->view_state);
    if (level == nullptr) {
        return false;
    }
    if (!cache.select(this, entry->draw_state_index, view)) {
        return false;
    }
    auto* const counted = level->node_container();
    auto const triangle_total = static_cast<std::int32_t>(counted->triangle_count());
    auto hit = false;
    for (std::int32_t triangle_index = 0; triangle_index < triangle_total; ++triangle_index) {
        std::array<std::int32_t, 3> vertices;
        level->node_container()->triangle(triangle_index, vertices, nullptr);
        engine::Triangle triangle;
        triangle.vertices[0] = cache.vertex_position(this, entry, level, vertices[0]);
        triangle.vertices[1] = cache.vertex_position(this, entry, level, vertices[1]);
        triangle.vertices[2] = cache.vertex_position(this, entry, level, vertices[2]);
        std::array<engine::Vector3<float>, CLIPPED_POINT_CAPACITY> clipped;
        std::int32_t clipped_count;
        if (!triangle.clip_to_planes(query->frustum.planes.data(), clipped.data(), &clipped_count)) {
            continue;
        }
        engine::Vector3<float> sum = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
        for (std::int32_t index = 0; index < clipped_count; ++index) {
            sum.x = clipped[index].x + sum.x;
            sum.y = clipped[index].y + sum.y;
            sum.z = clipped[index].z + sum.z;
        }
        auto const inverse = 1.0f / static_cast<float>(clipped_count);
        engine::Vector3<float> const centroid = {.x = sum.x * inverse, .y = sum.y * inverse, .z = inverse * sum.z};
        if (record_pick_hit(this, query, nearest, entry->pick, centroid)) {
            hit = true;
        }
    }
    return hit;
}

bool EditObjectDrawObject::pick_segment(engine::FrustumQuery* query, EditObjectDrawView* view, PickDrawStateCache& cache, float& nearest,
                                        EditObjectSegment const* segment) const {
    if ((segment->render_layers & query->layer_mask) == 0) {
        return false;
    }
    if ((segment->variant_mask & query->variant_mask) == 0) {
        return false;
    }
    if (segment->pick.pick_disabled) {
        return false;
    }
    if (!cache.select(this, segment->draw_state_index, view)) {
        return false;
    }
    auto const from = vertex_point(this, cache.state, segment->from, cache.scale);
    auto const to = vertex_point(this, cache.state, segment->to, cache.scale);
    engine::Vector3<float> clipped_from;
    engine::Vector3<float> clipped_to;
    if (!engine::clip_segment_to_planes(&from, &to, query->frustum.planes.data(), FRUSTUM_PLANE_COUNT, &clipped_from, &clipped_to)) {
        return false;
    }
    auto const delta_x = clipped_to.x - clipped_from.x;
    auto const delta_y = clipped_to.y - clipped_from.y;
    auto const delta_z = clipped_to.z - clipped_from.z;
    auto const length = std::sqrt(delta_z * delta_z + (delta_x * delta_x + delta_y * delta_y));
    engine::Vector3<float> direction = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    if (!(length < engine::small_magnitude_bound)) {
        auto const inverse_length = 1.0f / length;
        direction.x = delta_x * inverse_length;
        direction.y = delta_y * inverse_length;
        direction.z = delta_z * inverse_length;
    }
    float first_parameter;
    float second_parameter;
    engine::squared_distance_between_line_and_clamped_line(&query->origin, &query->direction, &clipped_from, &direction, 1.0f, &first_parameter,
                                                         &second_parameter);
    engine::Vector3<float> offset = {.x = direction.x * second_parameter, .y = direction.y * second_parameter, .z = second_parameter * direction.z};
    engine::Vector3<float> closest = {.x = offset.x + clipped_from.x, .y = offset.y + clipped_from.y, .z = offset.z + clipped_from.z};
    return record_pick_hit(this, query, nearest, segment->pick, closest);
}

bool EditObjectDrawObject::pick_triangle(engine::FrustumQuery* query, EditObjectDrawView* view, PickDrawStateCache& cache, float& nearest,
                                         EditObjectTriangle const* entry) const {
    if ((entry->render_layers & query->layer_mask) == 0) {
        return false;
    }
    if ((entry->variant_mask & query->variant_mask) == 0) {
        return false;
    }
    if (entry->pick.pick_disabled) {
        return false;
    }
    if (!cache.select(this, entry->draw_state_index, view)) {
        return false;
    }
    engine::Triangle triangle;
    triangle.vertices[0] = vertex_point(this, cache.state, entry->first_corner, cache.scale);
    triangle.vertices[1] = vertex_point(this, cache.state, entry->second_corner, cache.scale);
    triangle.vertices[2] = vertex_point(this, cache.state, entry->third_corner, cache.scale);
    std::array<engine::Vector3<float>, CLIPPED_POINT_CAPACITY> clipped;
    std::int32_t clipped_count;
    if (!triangle.clip_to_planes(query->frustum.planes.data(), clipped.data(), &clipped_count)) {
        return false;
    }
    engine::Vector3<float> sum = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    for (std::int32_t index = 0; index < clipped_count; ++index) {
        sum.x = clipped[index].x + sum.x;
        sum.y = clipped[index].y + sum.y;
        sum.z = clipped[index].z + sum.z;
    }
    auto const divisor = static_cast<float>(clipped_count);
    engine::Vector3<float> const centroid = {.x = sum.x / divisor, .y = sum.y / divisor, .z = sum.z / divisor};
    return record_pick_hit(this, query, nearest, entry->pick, centroid);
}

bool EditObjectDrawObject::query_frustum(engine::FrustumQuery* query) {
    if ((render_layers & query->layer_mask) == 0) {
        return false;
    }
    bool inside = false;
    auto const* const view_state = query->view_state;
    ASSERT(view_state != nullptr);
    auto view = copy_draw_view(view_state);
    engine::OrientedBoundingBox bounds;
    compute_view_bounds(&view, &bounds);
    if (!bounds.contains(&query->frustum, &inside)) {
        return false;
    }
    auto nearest = query->has_hit ? query->depth : FLT_MAX;
    PickDrawStateCache cache;
    auto hit = false;
    for (auto* entry = mesh_entries.data(); entry != mesh_entries.data() + mesh_entries.size(); ++entry) {
        if (pick_mesh_entry(query, &view, cache, nearest, entry)) {
            hit = true;
        }
    }
    cache.previous_index = -1;
    for (auto* segment = segments.data(); segment != segments.data() + segments.size(); ++segment) {
        if (pick_segment(query, &view, cache, nearest, segment)) {
            hit = true;
        }
    }
    for (auto* triangle = triangles.data(); triangle != triangles.data() + triangles.size(); ++triangle) {
        if (pick_triangle(query, &view, cache, nearest, triangle)) {
            hit = true;
        }
    }
    return hit;
}

void EditObjectDrawObject::compute_view_bounds(EditObjectDrawView* view, engine::OrientedBoundingBox* bounds) {
    if (!blend_marker) {
        *bounds = local_bounding_box;
        return;
    }
    engine::AxisAlignedBoundingBox box;
    engine::Vector3<float> minimum;
    engine::Vector3<float> maximum;
    EditObjectDrawState const* state = nullptr;
    std::int32_t previous_index = -1;
    auto scale = 1.0f;
    auto first_point = true;
    for (auto* segment = segments.data(); segment != segments.data() + segments.size(); ++segment) {
        if (segment->draw_state_index != previous_index) {
            state = draw_state_at(this, segment->draw_state_index);
            scale = state->scale_for(view);
        } else if (state == nullptr) {
            continue;
        }
        previous_index = segment->draw_state_index;
        engine::GraphTools::include_in_bounds(vertex_point(this, state, segment->from, scale), first_point, minimum, maximum, BOUNDS_MARGIN);
        engine::GraphTools::include_in_bounds(vertex_point(this, state, segment->to, scale), false, minimum, maximum, BOUNDS_MARGIN);
        first_point = false;
    }
    for (auto* triangle = triangles.data(); triangle != triangles.data() + triangles.size(); ++triangle) {
        if (triangle->draw_state_index != previous_index) {
            state = draw_state_at(this, triangle->draw_state_index);
            scale = state->scale_for(view);
        } else if (state == nullptr) {
            continue;
        }
        previous_index = triangle->draw_state_index;
        engine::GraphTools::include_in_bounds(vertex_point(this, state, triangle->first_corner, scale), first_point, minimum, maximum, BOUNDS_MARGIN);
        engine::GraphTools::include_in_bounds(vertex_point(this, state, triangle->second_corner, scale), false, minimum, maximum, BOUNDS_MARGIN);
        engine::GraphTools::include_in_bounds(vertex_point(this, state, triangle->third_corner, scale), false, minimum, maximum, BOUNDS_MARGIN);
        first_point = false;
    }
    for (auto* entry = mesh_entries.data(); entry != mesh_entries.data() + mesh_entries.size(); ++entry) {
        if (entry->draw_state_index != previous_index) {
            state = draw_state_at(this, entry->draw_state_index);
            scale = state->scale_for(view);
        } else if (state == nullptr) {
            continue;
        }
        previous_index = entry->draw_state_index;
        auto const low = entry->bounds.center - entry->bounds.half_extents;
        auto const scaled_low = vertex_point(this, state, low, scale);
        engine::GraphTools::include_in_bounds(scaled_low, first_point, minimum, maximum, BOUNDS_MARGIN);
        auto const high = entry->bounds.center + entry->bounds.half_extents;
        auto const scaled_high = vertex_point(this, state, high, scale);
        engine::GraphTools::include_in_bounds(scaled_high, false, minimum, maximum, BOUNDS_MARGIN);
        entry->blend_bounds.set_from_minimum_and_maximum(scaled_low, scaled_high);
        if (!frame_is_identity) {
            entry->blend_bounds = entry->blend_bounds.transformed(frame);
        }
        first_point = false;
    }
    if (!first_point) {
        box.set_from_minimum_and_maximum(minimum, maximum);
    }
    bounds->center = box.center;
    bounds->half_extents = box.half_extents;
    bounds->axes[0] = {.x = 1.0f};
    bounds->axes[1] = {.y = 1.0f};
    bounds->axes[2] = {.z = 1.0f};
    if (!frame_is_identity) {
        *bounds = bounds->transformed(frame);
    }
}

void EditObjectDrawObject::collect_pick_indices(engine::Frustum const* frustum, std::uint32_t render_layers, std::vector<std::int64_t>* indices) {
    indices->clear();
    auto const identity_frame = frame.is_identity();
    for (auto* segment = segments.data(); segment != segments.data() + segments.size(); ++segment) {
        if (!segment->pick.entry_selected(render_layers, segment->render_layers)) {
            continue;
        }
        auto const index = segment->pick.index;
        if (contains_index(indices, index)) {
            continue;
        }
        engine::Vector3<float> clipped_from;
        engine::Vector3<float> clipped_to;
        if (identity_frame) {
            if (!engine::clip_segment_to_planes(&segment->from, &segment->to, frustum->planes.data(), FRUSTUM_PLANE_COUNT, &clipped_from, &clipped_to)) {
                continue;
            }
        } else {
            engine::Vector3<float> transformed_from;
            engine::Vector3<float> transformed_to;
            engine::transform_point_matrix4x3rm_dispatched(frame, segment->from, transformed_from);
            engine::transform_point_matrix4x3rm_dispatched(frame, segment->to, transformed_to);
            if (!engine::clip_segment_to_planes(&transformed_from, &transformed_to, frustum->planes.data(), FRUSTUM_PLANE_COUNT, &clipped_from,
                                              &clipped_to)) {
                continue;
            }
        }
        indices->emplace_back(index);
    }
    for (auto* entry = mesh_entries.data(); entry != mesh_entries.data() + mesh_entries.size(); ++entry) {
        if (!entry->pick.entry_selected(render_layers, entry->render_layers)) {
            continue;
        }
        auto const index = entry->pick.index;
        if (contains_index(indices, index)) {
            continue;
        }
        if (!mesh_entry_in_frustum(this, entry, frustum)) {
            continue;
        }
        indices->emplace_back(index);
    }
}

bool EditObjectDrawObject::handle_message(void* raw_message) {
    auto* const message = static_cast<engine::EntityMessage*>(raw_message);
    auto const type = message->type;
    if (type == engine::GameObjectMessageType::user_defined) {
        if (message->identifier == edit_object_pick_object_identifier()) {
            static_cast<EditObjectPickObjectMessage*>(message)->pick_object = pick_object;
            return true;
        }
        if (message->identifier == edit_object_visible_indices_identifier()) {
            auto* const query = static_cast<EditObjectVisibleIndicesMessage*>(message);
            collect_pick_indices(query->frustum, query->render_layers, query->indices);
            return true;
        }
        return false;
    }
    if (type != engine::GameObjectMessageType::edit_object_bounds) {
        return engine::GameObject::handle_message(message);
    }
    auto* const query = static_cast<EditObjectBoundsMessage*>(message);
    auto view = copy_draw_view(query->view_state);
    compute_view_bounds(&view, &query->bounds);
    return true;
}

void EditObjectDrawObject::render(engine::ViewState const* view, std::int32_t) {
    if (!edit_objects_rendered()) {
        return;
    }
    if ((render_layers & view->render_layer_mask) == 0) {
        return;
    }
    if (segments.empty() && mesh_entries.empty() && triangles.empty()) {
        return;
    }
    auto draw_view_copy = copy_draw_view(view);
    engine::OrientedBoundingBox bounds;
    compute_view_bounds(&draw_view_copy, &bounds);
    auto plane_mask = view->active_plane_mask;
    if (!view->intersects_oriented_box(bounds, plane_mask)) {
        return;
    }
    if (registry_type != EditObjectRegistryType::octree) {
        engine::RendererContextAcquisition const acquisition(engine::Renderer::instance());
        auto* const draw = engine::begin_dynamic_draw(acquisition.lock.context, edit_object_draw_shader(), &edit_object_draw_flags);
        this->draw(&draw_view_copy, draw);
        engine::end_dynamic_draw(draw);
        return;
    }
    draw_view.view_state.assign(draw_view_copy.view_state);
    draw_view.view_projection = draw_view_copy.view_projection;
    draw_view.inverse_view_projection = draw_view_copy.inverse_view_projection;
    draw_view.normal_matrix = draw_view_copy.normal_matrix;
    draw_view.render_layer_filter = draw_view_copy.render_layer_filter;
    draw_view.variant_filter = draw_view_copy.variant_filter;
    draw_view.viewport_width = draw_view_copy.viewport_width;
    draw_view.viewport_height = draw_view_copy.viewport_height;
    draw_view.orthographic = draw_view_copy.orthographic;
    draw_view.view_projection_computed = draw_view_copy.view_projection_computed;
    draw_view.inverse_view_projection_attempted = draw_view_copy.inverse_view_projection_attempted;
    draw_view.inverse_view_projection_valid = draw_view_copy.inverse_view_projection_valid;
    draw_view.normal_matrix_computed = draw_view_copy.normal_matrix_computed;
    auto& pending_head = pending_edit_object_draw_head;
    next_pending_draw = pending_head;
    pending_head = this;
}
}
