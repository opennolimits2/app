#include "nolimits/paths.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/collision_box.hpp"
#include "engine/file_path.hpp"
#include "engine/frustum.hpp"
#include "engine/frustum_intersection_object.hpp"
#include "engine/frustum_query.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/direct_image_proxy.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/list_item.hpp"
#include "engine/gui/list_view.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/item_list.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/model.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/ref_object.hpp"
#include "engine/render_view.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_query.hpp"
#include "engine/vector.hpp"
#include "engine/vertex.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_event.hpp"
#include "nolimits/editor_select_path_game_objects_in_tree_visitor.hpp"
#include "nolimits/editor_selection_rectangle.hpp"
#include "nolimits/editor_snap.hpp"
#include "nolimits/editor_tool_input.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_static_lod_object1.hpp"
#include "nolimits/final_render_static_lod_object1_create_interface.hpp"
#include "nolimits/get_terrain_tile_entity_message.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/motion_profile.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_bounds.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/path_data.hpp"
#include "nolimits/path_game_object.hpp"
#include "nolimits/path_geometry.hpp"
#include "nolimits/path_outlines.hpp"
#include "nolimits/path_texture_coordinates.hpp"
#include "nolimits/path_texture_selection.hpp"
#include "nolimits/poisson_disc_sampler.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/terrain.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t MAXIMUM_INDEX_COUNT = 0xfe;

template <typename Element>
void assign_indices(std::vector<Element>& vector) {
    if (vector.empty()) {
        return;
    }
    auto index = std::uint32_t{0};
    for (auto& element : vector) {
        element.index = static_cast<std::uint8_t>(index);
        ++index;
    }
    ASSERT(index - 1 < MAXIMUM_INDEX_COUNT);
}

bool marks_vertex(PathEntry const& entry, TerrainVertexPair const& pair) {
    auto const found = entry.release_cells.find({pair.tile, pair.local});
    return found != entry.release_cells.end() && found->second.marked;
}
}

bool Paths::has_hidden_terrain() const {
    return !entries.empty();
}

bool Paths::tile_hidden(std::int32_t index) const {
    auto const position = static_cast<std::uint64_t>(static_cast<std::int64_t>(index));
    if (position >= release_counts.size()) {
        return false;
    }
    return release_counts[position] != 0;
}

bool Paths::vertex_hidden(TerrainVertexPair const& pair) const {
    if (!tile_hidden(pair.tile)) {
        return false;
    }
    for (auto const& entry : entries) {
        if (marks_vertex(entry, pair)) {
            return true;
        }
    }
    return false;
}

Paths::Paths() {
    table = std::make_unique<PathTable>();
    engine::JobState job;
    auto& off_curb = curb_materials.emplace_back();
    off_curb.surface.display_name.assign("Off");
    off_curb.surface.id.clear();
    off_curb.width = 0;
    off_curb.height = 0;
    off_curb.height_above_path = 0;
    off_curb.color = 0xff000000u;
    off_curb.beam_type = BeamType::rounded_hollow_beam;
    engine::FilePath off_preview_path("base:data/paths/curbs/preview_curb_off.jpg");
    off_curb.surface.preview_path.assign_moved(off_preview_path);
    engine::FilePath const curbs_path("base:data/paths/curbs.xml");
    load_curb_materials(job, curbs_path);
    assign_indices(curb_materials);
    engine::FilePath const sets_path("base:data/paths/sets.xml");
    load_path_materials(job, sets_path, true);
    assign_indices(path_materials);
    clear_selection();
}

void Paths::set_owner_park(Park* park) {
    owner_park = park;
}

PathData const* Paths::path_data_at(std::int32_t index) const {
    auto const position = static_cast<std::uint64_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, entries.size());
    return &entries[position].data;
}

std::string const* Paths::curb_material_id(std::uint32_t index) const {
    if (curb_materials.size() <= index) {
        return nullptr;
    }
    return &curb_materials[index].surface.id;
}

std::string const* Paths::path_material_id(std::uint32_t index) const {
    if (path_materials.size() <= index) {
        return nullptr;
    }
    return &path_materials[index].surface.id;
}

void Paths::clear_selection() {
    first_selection_point = {};
    second_selection_point = {};
    selection_arc_angle = 0;
    selection_step = PathSelectionStep::none;
}

void Paths::release_entries() {
    for (auto& entry : entries) {
        entry.decrement_release_counts(release_counts);
        if (entry.in_octree) {
            entry.in_octree = false;
            if (entry.game_object != nullptr) {
                entry.game_object->remove_from_octree();
            }
        }
    }
    entries.clear();
}

void Paths::delete_path_entry(std::int32_t index) {
    ASSERT(index >= 0 && static_cast<std::int32_t>(entries.size()) > index);
    auto* const deleted = entries.data() + index;
    for (auto& entry : entries) {
        if (&entry == deleted) {
            continue;
        }
        if (entry.bounds.overlaps(deleted->bounds)) {
            entry.rebuild_pending = true;
        }
    }
    deleted->decrement_release_counts(release_counts);
    for (auto const key : deleted->terrain_cell_indices) {
        auto const found = covered_cell_counts.find(key);
        if (found == covered_cell_counts.end()) {
            continue;
        }
        --found->second;
        if (found->second != 0) {
            continue;
        }
        covered_cell_counts.erase(found);
    }
    entries.erase(entries.begin() + index);
    flag_entries_with_later_twin();
    rebuild_pending_entries();
}

Paths::~Paths() {
    release_entries();
    release_counts = {};
    path_materials.clear();
    curb_materials.clear();
    table.reset();
    entries.clear();
}

void Paths::prepare_for_terrain(engine::JobState&, Terrain* terrain) {
    auto const required = static_cast<std::uint64_t>(static_cast<std::int64_t>(terrain->tile_count_x) * terrain->tile_count_z);
    auto const current = release_counts.size();
    if (current == required) {
        return;
    }
    if (current > required) {
        release_counts.resize(required);
        return;
    }
    release_counts.resize(required, 0);
}

void Paths::apply_path_to_terrain(std::int32_t index, Terrain*) {
    ASSERT(index >= 0 && entries.size() > static_cast<std::size_t>(index));
    auto& release_cells = entries[static_cast<std::size_t>(index)].release_cells;
    if (release_cells.empty()) {
        return;
    }
    auto const count = release_counts.size();
    for (auto& [cell, state] : release_cells) {
        if (!state.counted) {
            continue;
        }
        state.counted = false;
        auto const slot = static_cast<std::uint64_t>(static_cast<std::int64_t>(cell.first));
        if (slot >= count || release_counts[slot] == 0) {
            continue;
        }
        --release_counts[slot];
    }
    for (auto& [cell, state] : release_cells) {
        if (state.counted) {
            continue;
        }
        state.counted = true;
        auto const slot = static_cast<std::uint64_t>(static_cast<std::int64_t>(cell.first));
        if (slot >= count) {
            continue;
        }
        ++release_counts[slot];
    }
}

void Paths::render(engine::RendererContext* context, engine::ViewState* view_state) {
    if (entries.empty()) {
        return;
    }
    auto group = entries.back().data.path_material_index;
    for (auto entry = entries.rbegin(); entry != entries.rend(); ++entry) {
        if (entry->data.path_material_index != group) {
            engine::flush_render_queue(context);
            group = entry->data.path_material_index;
        }
        entry->secondary_object->render_tree(view_state, true);
    }
}

bool Paths::add_path(std::string const* path_material, std::string const* curb_material, std::uint8_t* path_material_index, std::uint8_t* curb_material_index) {
    if (path_materials.empty()) {
        return false;
    }
    if (curb_materials.empty()) {
        return false;
    }
    *path_material_index = path_materials.front().index;
    for (auto const& path : path_materials) {
        if (path.surface.id == *path_material) {
            *path_material_index = path.index;
            break;
        }
    }
    for (auto const& curb : curb_materials) {
        if (curb.surface.id == *curb_material) {
            *curb_material_index = curb.index;
            break;
        }
    }
    return true;
}

std::optional<PathSurfaceHit> Paths::surface_at(EditView* edit_view, engine::gui::Point const* point) const {
    constexpr auto half_pixel = 0.5f;
    constexpr auto centre_line_margin = 1.0f;
    EditorSelectionRectangle rectangle = {.view = edit_view};
    auto const x = static_cast<float>(point->x);
    auto const y = static_cast<float>(point->y);
    if (!edit_view->pick_ray(x - half_pixel, y - half_pixel, rectangle.first_origin, rectangle.first_direction) ||
        !edit_view->pick_ray(x + half_pixel, y + half_pixel, rectangle.second_origin, rectangle.second_direction)) {
        return std::nullopt;
    }
    engine::Frustum frustum;
    if (!rectangle.build_frustum(&frustum)) {
        return std::nullopt;
    }
    engine::FrustumIntersectionObject const bounds(frustum);
    EditorSelectPathGameObjectsInTreeVisitor visitor;
    engine::visit_scene(&bounds, &visitor);
    auto& objects = visitor.objects;
    engine::Ray ray;
    if (objects.empty() || !edit_view->pick_ray(x, y, ray.origin, ray.direction)) {
        return std::nullopt;
    }
    auto const mode = engine::SceneQueryMode::skip_non_solid | engine::SceneQueryMode::alpha_test_non_solid | engine::SceneQueryMode::skip_no_shadow_receive;
    std::erase_if(objects, [&](engine::GameObject* object) { return !object->intersects_ray(0xffffffffU, &mode, &ray); });
    for (auto remaining = entries.size(); remaining != 0; --remaining) {
        auto const& entry = entries[remaining - 1];
        auto const owned = std::find_if(objects.begin(), objects.end(), [&](engine::GameObject* object) { return entry.owns(object); });
        if (owned == objects.end()) {
            continue;
        }
        engine::RayIntersection intersection(std::numeric_limits<float>::max());
        intersection.layer_mask = 0xffffffffU;
        if (!(*owned)->intersect_ray(&intersection, &ray)) {
            continue;
        }
        if (auto const hit = entry.centre_line_hit(intersection.hit_position, centre_line_margin); hit) {
            return PathSurfaceHit{.index = static_cast<std::int32_t>(remaining - 1),
                                  .position = {.x = intersection.hit_position.x, .y = hit->height, .z = intersection.hit_position.z}};
        }
    }
    return std::nullopt;
}

std::optional<PathSurfaceHit> Paths::surface_below(engine::Vector3<float> const& start, float reach) const {
    constexpr auto centre_line_margin = 1.0f;
    engine::RayIntersection ray(reach);
    ray.layer_mask = 0xffffffffU;
    engine::Ray const downward_ray = {.origin = start, .direction = {.x = 0.0f, .y = -1.0f, .z = 0.0f}};
    if (!engine::intersect_scene(&ray, &downward_ray)) {
        return std::nullopt;
    }
    auto const* const object = ray.topmost_object();
    for (auto remaining = entries.size(); remaining != 0; --remaining) {
        auto const& entry = entries[remaining - 1];
        if (!entry.owns(object)) {
            continue;
        }
        if (auto const hit = entry.centre_line_hit(ray.hit_position, centre_line_margin); hit) {
            return PathSurfaceHit{.index = static_cast<std::int32_t>(remaining - 1),
                                  .position = {.x = ray.hit_position.x, .y = hit->height, .z = ray.hit_position.z}};
        }
    }
    return std::nullopt;
}

void Paths::snap_arc_cursor(engine::Vector3<double>& cursor) {
    EditorSnap snap;
    snap.initialize(true);
    if (!(snap.angle > 0.0)) {
        return;
    }
    auto const difference_x = cursor.x - first_selection_point.x;
    auto const difference_z = cursor.z - first_selection_point.z;
    double squared = 0.0;
    squared = difference_x * difference_x + squared;
    squared = difference_z * difference_z + squared;
    auto const measured = std::sqrt(squared);
    double direction_x = 0.0;
    double direction_z = 0.0;
    double length = 0.0;
    if (!(measured < engine::negligible_magnitude<double>)) {
        auto const inverse = 1.0 / measured;
        direction_x = difference_x * inverse;
        direction_z = difference_z * inverse;
        length = measured;
    }
    snap.snap_distance(&length);
    auto angle = static_cast<float>(std::atan2(direction_x, -direction_z));
    snap.snap_angle_single(&angle);
    auto const sine = static_cast<double>(std::sin(angle));
    auto const cosine = static_cast<double>(std::cos(angle));
    auto const lateral = length * cosine;
    auto const planar_x = sine * length;
    auto const planar_y = 0.0 * length;
    auto const next_z = first_selection_point.z - lateral;
    cursor.x = first_selection_point.x + planar_x;
    cursor.y = first_selection_point.y + planar_y;
    cursor.z = next_z;
}

std::uint8_t Paths::resolve_path_material_index(std::uint8_t requested) const {
    if (path_materials.size() > requested) {
        return path_materials[requested].index;
    }
    return UINT8_MAX;
}

namespace {
constexpr float BOUNDS_GROWTH = 0.02f;

bool same_positions(PathData const& first, PathData const& second) {
    return first.positions[0] == second.positions[0] && first.positions[1] == second.positions[1] && first.positions[2] == second.positions[2] &&
           first.positions[3] == second.positions[3] && first.positions[4] == second.positions[4] && first.positions[5] == second.positions[5];
}

bool reversed_positions(PathData const& first, PathData const& second) {
    return first.positions[0] == second.positions[3] && first.positions[1] == second.positions[4] && first.positions[2] == second.positions[5] &&
           first.positions[3] == second.positions[0] && first.positions[4] == second.positions[1] && first.positions[5] == second.positions[2];
}
}

void Paths::flag_entries_with_later_twin() {
    auto* const first = entries.data();
    auto const count = entries.size();
    for (std::size_t index = 0; index < count; ++index) {
        auto& entry = first[index];
        entry.has_later_twin = false;
        if (index + 1 >= count) {
            continue;
        }
        auto const curved = entry.data.curved;
        for (auto other_index = index + 1; other_index < count; ++other_index) {
            auto const& other = first[other_index].data;
            if (curved) {
                if (other.curved != curved) {
                    continue;
                }
                if (!(entry.data.width <= other.width)) {
                    continue;
                }
                if (!same_positions(entry.data, other)) {
                    continue;
                }
                if (entry.data.sweep != other.sweep || entry.data.radius != other.radius || entry.data.arc_center.x != other.arc_center.x ||
                    entry.data.arc_center.y != other.arc_center.y || entry.data.arc_center.z != other.arc_center.z) {
                    continue;
                }
                entry.has_later_twin = true;
                break;
            }
            if (other.curved) {
                continue;
            }
            if (!(entry.data.width <= other.width)) {
                continue;
            }
            if (same_positions(entry.data, other) || reversed_positions(entry.data, other)) {
                entry.has_later_twin = true;
                break;
            }
        }
    }
}

void Paths::rebuild_pending_entries() {
    engine::JobState job;
    auto* const first = entries.data();
    auto* const last = first + entries.size();
    std::int32_t index = 0;
    for (auto* entry = first; entry != last; ++entry, ++index) {
        if (entry->rebuild_pending) {
            entry->rebuild_cells(nullptr, index, this);
        }
    }
    index = 0;
    for (auto* entry = first; entry != last; ++entry, ++index) {
        if (!entry->rebuild_pending) {
            continue;
        }
        entry->rebuild_geometry(&job, index, table.get(), this, this);
        entry->rebuild_pending = false;
    }
}

engine::IntrusivePointer<FinalRenderStaticLODObject1> Paths::create_path_object(engine::JobState* job, CreationMeshBuilder* built) {
    engine::IntrusivePointer<FinalRenderStaticLODObject1> object{new PathGameObject()};
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(built->mesh.get());
        model->update_material_list();
        auto const index = object->level_of_detail_count;
        ASSERT(index < 1);
        object->level_of_detail_distances[static_cast<std::size_t>(index)] = std::numeric_limits<float>::max();
        object->level_of_detail_count = static_cast<std::int8_t>(index + 1);
        engine::ShaderFlag flags{};
        object->elements[static_cast<std::size_t>(index)].attach_model(job, table.get(), model, &flags, 0, true);
    }
    {
        auto const secondary_mesh = built->mesh->create_secondary_mesh(false);
        object->elements[0].set_mesh_reference(secondary_mesh.get());
    }
    {
        FinalRenderStaticLODObject1CreateInterface create_interface(object.get());
        object->apply_instanced_model(job,&create_interface);
    }
    object->set_render_layers(0x40000u);
    return object;
}

void Paths::mark_terrain_cells_of_park(PathEntry* entry) {
    auto* const park = owner_park;
    if (park == nullptr) {
        return;
    }
    auto* const terrain = park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    entry->mark_covered_terrain_cells(terrain);
}

void Paths::add_path_entry(engine::JobState* job, std::int32_t index, PathData const* data) {
    auto const count = entries.size();
    ASSERT(count < std::uint64_t(INT32_MAX - 1));
    ASSERT(index >= 0 && static_cast<std::uint32_t>(count) >= static_cast<std::uint32_t>(index));
    PathEntry local;
    auto* const entry = &local;
    entry->data = *data;
    {
        auto built = build_mesh(job, data, false, false, &entry->outlines);
        if (built && built->mesh != nullptr) {
            auto object = create_path_object(job, built.get());
            auto const box = object->bounding_box;
            entry->bounds.set_from_oriented_box(box);
            entry->bounds.half_extents.x = entry->bounds.half_extents.x + BOUNDS_GROWTH;
            entry->bounds.half_extents.z = entry->bounds.half_extents.z + BOUNDS_GROWTH;
            auto const previous = std::exchange(entry->game_object, engine::IntrusivePointer<engine::GameObject>(object.release_ownership()));
            mark_terrain_cells_of_park(entry);
        }
    }
    {
        auto built = build_mesh(job, data, false, true, &entry->outlines);
        if (built && built->mesh != nullptr) {
            auto object = create_path_object(job, built.get());
            auto const previous = std::exchange(entry->secondary_object, engine::IntrusivePointer<engine::GameObject>(object.release_ownership()));
            mark_terrain_cells_of_park(entry);
        }
    }
    if (entry->secondary_object != nullptr && entry->game_object != nullptr) {
        if (!entry->in_octree) {
            entry->in_octree = true;
            entry->game_object->add_to_octree();
        }
        entries.insert(entries.begin() + static_cast<std::uint32_t>(index), std::move(local));
        auto* const inserted = entries.data() + static_cast<std::uint32_t>(index);
        inserted->rebuild_pending = true;
        for (auto& other : entries) {
            if (&other == inserted) {
                continue;
            }
            if (other.bounds.overlaps(inserted->bounds)) {
                other.rebuild_pending = true;
            }
        }
    }
    flag_entries_with_later_twin();
    rebuild_pending_entries();
    clear_selection();
}

void Paths::snap_to_ground(engine::Vector3<double>* position, std::int32_t ignore_current_height, float margin) {
    if (owner_park == nullptr) {
        return;
    }
    auto* const terrain = owner_park->terrain.get();
    if (terrain == nullptr) {
        return;
    }
    auto const original_height = position->y;
    double height = ignore_current_height != 0 ? -FLT_MAX : original_height;
    auto x = static_cast<float>(position->x);
    auto z = static_cast<float>(position->z);
    bool found = false;
    if (terrain->vertex_count_z >= 1 && terrain->vertex_count_x >= 1) {
        float const reach = static_cast<float>(terrain->vertex_spacing * 0x1.6a09e6p0) + margin;
        float const reach_squared = reach * reach;
        float const zero = 0.0f;
        for (std::int32_t row = 0; row != terrain->vertex_count_z; ++row) {
            for (std::int32_t column = 0; column != terrain->vertex_count_x; ++column) {
                engine::Vertex vertex;
                terrain->terrain_vertex(column, row, vertex, true);
                double const ground = static_cast<double>(vertex.position.y);
                if (!(height < ground)) {
                    continue;
                }
                vertex.position.y = 0;
                float const delta_x = vertex.position.x - x;
                float const delta_z = vertex.position.z - z;
                float distance_squared = delta_x * delta_x + zero;
                distance_squared = delta_z * delta_z + distance_squared;
                if (distance_squared <= reach_squared) {
                    height = ground;
                }
                found = true;
            }
        }
        x = static_cast<float>(position->x);
        z = static_cast<float>(position->z);
    }
    double const snapped = (found || (ignore_current_height & 1) == 0) ? height : original_height;
    position->y = snapped;
    bool hit_any = false;
    float const half_extent = margin / 1.4142135f;
    float const centre_y = static_cast<float>(snapped) + 0.5f;
    float nearest = std::numeric_limits<float>::max();
    for (std::int32_t step = 0; step != 10; ++step) {
        float angle = static_cast<float>(step) / 10.0f;
        angle = angle * engine::radians(90.0f);
        engine::CollisionBox box;
        box.box = {
            .center = {.x = x, .y = centre_y, .z = z},
            .half_extents = {.x = half_extent, .y = 0.5f, .z = half_extent},
            .axes = {{{.x = 1.0f, .y = 0.0f, .z = 0.0f}, {.x = 0.0f, .y = 1.0f, .z = 0.0f}, {.x = 0.0f, .y = 0.0f, .z = 1.0f}}},
        };
        engine::Matrix4x3rm<float> rotation;
        rotation.set_rotation_around_y(angle);
        for (auto& axis : box.box.axes) {
            engine::Vector3<float> rotated;
            engine::transform_point_matrix4x3rm_dispatched(rotation, axis, rotated);
            axis = rotated;
        }
        box.update_triangles();
        engine::SceneQuery query(std::numeric_limits<float>::max());
        query.layer_mask = 1;
        engine::Vector3<float> const direction = {.x = 0.0f, .y = -1.0f, .z = 0.0f};
        bool const hit = engine::query_scene(&box, &direction, &query);
        float const distance = query.distance;
        if (hit && distance < nearest) {
            nearest = distance;
        }
        hit_any = hit_any || hit;
    }
    if (hit_any) {
        position->y = position->y - static_cast<double>(nearest);
    }
}

void Paths::apply_path(engine::JobState* job, PathData* data) {
    auto const count = entries.size();
    ASSERT(count < std::uint64_t(INT32_MAX - 1));
    add_path_entry(job, static_cast<std::int32_t>(count), data);
}

namespace {
struct DisplayNameLess {
    template <typename Material>
    bool operator()(Material const& left, Material const& right) const {
        return left.surface.display_name < right.surface.display_name;
    }
};

template <typename Element>
bool has_duplicate_id(std::vector<Element> const& materials, Element const* added) {
    for (auto const& other : materials) {
        if (&other != added && other.surface.id == added->surface.id) {
            return true;
        }
    }
    return false;
}
}

void Paths::add_curb_material(engine::JobState& job, engine::FilePath const& path) {
    auto* const added = &curb_materials.emplace_back();
    if (!added->read(job, path) || has_duplicate_id(curb_materials, added)) {
        curb_materials.pop_back();
        return;
    }
    added->index = static_cast<std::uint8_t>(curb_materials.size() - 1);
    std::sort(curb_materials.begin() + 1, curb_materials.end(), DisplayNameLess{});
}

void Paths::add_path_material(engine::JobState& job, engine::FilePath const& path) {
    auto* const added = &path_materials.emplace_back();
    if (!added->read(job, path) || has_duplicate_id(path_materials, added)) {
        path_materials.pop_back();
        return;
    }
    added->index = static_cast<std::uint8_t>(path_materials.size() - 1);
    std::sort(path_materials.begin(), path_materials.end(), DisplayNameLess{});
}

namespace {
constexpr auto RAISED_LIFT = 0.002f;

constexpr auto SURFACE_LIFT = 0.05f;

constexpr auto OUTLINE_MARGIN = 0.01f;

constexpr auto HEIGHT_EPSILON = 0x1p-22;

constexpr auto DEGREES_PER_SEGMENT = 0.2;

template <typename Element>
Element const& checked_element(std::vector<Element> const& elements, std::size_t index) {
    auto const size = elements.size();
    ASSERT_VECTOR_INDEX(index, size);
    return elements[index];
}

template <typename Element>
Element const& checked_back(std::vector<Element> const& elements) {
    ASSERT(!elements.empty());
    return elements.back();
}

struct CurbStones {
    std::vector<PathOutlineVertex> left;
    std::vector<PathOutlineVertex> right;
};

struct EndIndices {
    std::int32_t base;
    std::int32_t last;
};

using CapIndices = std::array<std::int32_t, 6>;

struct FlatOutlineAngles;

struct BodyInput;

struct PathMeshContext {
    CreationMeshBuilder* builder;
    PathOutlines* outlines;
    engine::RefObject* face_material;
    engine::RefObject* quad_material;
    std::array<float, 2> texture_scale;
    bool second_pass;
    float half_width;
    float outline_offset;
    engine::Vector3<float> start_point;
    engine::Vector3<float> end_point;

    engine::Vertex flat_end_vertex(engine::Vector3<float> const& point, float sine, float cosine) const;
    engine::Vertex end_wall_vertex(engine::Vertex vertex, float sine, float cosine, bool retextured) const;
    EndIndices add_flat_end(engine::Vector3<float> const& point, double first_angle, double second_angle, double wall_angle) const;
    void add_flat_outline(engine::Vector3<float> const& point, FlatOutlineAngles const& angles) const;
    void add_ring_vertices(engine::Vertex& vertex, engine::Vector3<float> const& direction) const;
    EndIndices add_round_start(double heading, std::int32_t steps) const;
    EndIndices add_round_end(double end_heading, std::int32_t steps, std::size_t start_outline_count) const;
    void add_ring_faces(std::int32_t steps, std::int32_t start_base, std::int32_t end_base) const;
    void add_cap_at(CurbStones& stones, engine::Vector3<double> const& centre, engine::Vector3<double> const& direction, CapIndices& previous_indices,
                    CapIndices& cap_indices) const;
    void add_straight_body(CurbStones& stones, BodyInput const& input, CapIndices& start_indices, CapIndices& end_indices) const;
    void add_curved_body(CurbStones& stones, BodyInput const& input, CapIndices& start_indices, CapIndices& end_indices) const;
    void finish_outlines(CurbStones& stones, PathData const* data, bool flat_ends, bool has_curb, std::size_t start_count) const;
};

CapIndices start_cap_indices(EndIndices const& indices) {
    return {indices.last + 2, indices.last + 1, indices.last, indices.base, indices.base + 1, indices.base + 2};
}

CapIndices end_cap_indices(EndIndices const& indices) {
    return {indices.base + 2, indices.base + 1, indices.base, indices.last, indices.last + 1, indices.last + 2};
}

engine::Vertex PathMeshContext::flat_end_vertex(engine::Vector3<float> const& point, float sine, float cosine) const {
    engine::Vertex vertex;
    vertex.clear();
    auto const sideways = half_width * sine;
    auto const level = half_width * 0.0f;
    auto const forward = half_width * cosine;
    vertex.position = {.x = sideways + point.x, .y = level + point.y, .z = point.z - forward};
    vertex.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    set_flat_texture_coordinates(vertex, texture_scale);
    return vertex;
}

engine::Vertex PathMeshContext::end_wall_vertex(engine::Vertex vertex, float sine, float cosine, bool retextured) const {
    vertex.normal = {.x = sine, .y = 0.0f, .z = -cosine};
    if (!retextured) {
        return vertex;
    }
    auto const shifted_x_offset = sine * 0.15f;
    auto const shifted_z_offset = cosine * -0.15f;
    auto const shifted_x = vertex.position.x + shifted_x_offset;
    auto const shifted_z = vertex.position.z + shifted_z_offset;
    auto const scaled_x = shifted_x * texture_scale[0];
    auto const negated_z = -shifted_z;
    auto const scaled_z = texture_scale[1] * negated_z;
    vertex.texture_coordinates[0] = {.x = scaled_x, .y = scaled_z};
    return vertex;
}

EndIndices PathMeshContext::add_flat_end(engine::Vector3<float> const& point, double first_angle, double second_angle, double wall_angle) const {
    auto const first_sine = static_cast<float>(std::sin(first_angle));
    auto const first_cosine = static_cast<float>(std::cos(first_angle));
    auto vertex = flat_end_vertex(point, first_sine, first_cosine);
    auto const first_index = builder->vertex_count();
    builder->add_vertex_from(vertex);
    vertex.normal = {.x = first_sine, .y = 0.0f, .z = -first_cosine};
    builder->add_vertex_from(vertex);
    auto const first_wall = vertex;
    lower_texture_coordinates(vertex, texture_scale);
    builder->add_vertex_from(vertex);
    auto const first_lowered = vertex;
    auto const second_sine = static_cast<float>(std::sin(second_angle));
    auto const second_cosine = static_cast<float>(std::cos(second_angle));
    vertex = flat_end_vertex(point, second_sine, second_cosine);
    auto const second_index = builder->vertex_count();
    builder->add_vertex_from(vertex);
    vertex.normal = {.x = second_sine, .y = 0.0f, .z = -second_cosine};
    builder->add_vertex_from(vertex);
    auto const second_wall = vertex;
    lower_texture_coordinates(vertex, texture_scale);
    builder->add_vertex_from(vertex);
    auto const second_lowered = vertex;
    if (!second_pass) {
        auto const wall_sine = static_cast<float>(std::sin(wall_angle));
        auto const wall_cosine = static_cast<float>(std::cos(wall_angle));
        auto const first_lowered_index = builder->add_vertex_from(end_wall_vertex(first_lowered, wall_sine, wall_cosine, true));
        auto const first_wall_index = builder->add_vertex_from(end_wall_vertex(first_wall, wall_sine, wall_cosine, false));
        auto const second_lowered_index = builder->add_vertex_from(end_wall_vertex(second_lowered, wall_sine, wall_cosine, true));
        auto const second_wall_index = builder->add_vertex_from(end_wall_vertex(second_wall, wall_sine, wall_cosine, false));
        builder->add_quad(first_lowered_index, first_wall_index, second_wall_index, second_lowered_index, quad_material);
    }
    return {.base = first_index, .last = second_index};
}

float flat_outline_height(PathMeshContext const& context, engine::Vector3<float> const& point) {
    auto const level = context.outline_offset * 0.0f;
    auto const lifted = level + point.y;
    return lifted + 0.0f;
}

struct FlatOutlineAngles {
    double first;
    double closing;
    double corner;
    double margin;
    double chamfer;
};

void PathMeshContext::add_flat_outline(engine::Vector3<float> const& point, FlatOutlineAngles const& angles) const {
    auto& outline = outlines->outline;
    auto const offset = outline_offset;
    auto const first_sine = static_cast<float>(std::sin(angles.first));
    auto const first_cosine = static_cast<float>(std::cos(angles.first));
    engine::Vector3<float> position = {.x = point.x, .y = point.y, .z = point.z};
    engine::Vector3<float> normal = {.x = first_sine, .y = 0.0f, .z = -first_cosine};
    add_outline_vertex(&outline, &position, &normal, offset);
    auto const height = flat_outline_height(*this, point);
    auto const diagonal_angle = angles.first + engine::radians(45.0);
    auto const diagonal_sine_double = std::sin(diagonal_angle);
    auto const diagonal_cosine_double = std::cos(diagonal_angle);
    auto const negated_diagonal_cosine = -static_cast<float>(diagonal_cosine_double);
    auto const diagonal_sine = static_cast<float>(diagonal_sine_double);
    auto const back_angle = diagonal_angle - engine::radians(45.0);
    auto const back_sine = std::sin(back_angle);
    auto const back_cosine = std::cos(back_angle);
    auto const back_scaled = offset * static_cast<float>(back_cosine);
    auto const back_z = point.z - back_scaled;
    auto const forward_angle = diagonal_angle + engine::radians(45.0);
    auto const forward_sine = std::sin(forward_angle);
    auto const forward_cosine = std::cos(forward_angle);
    auto const forward_z = static_cast<float>(forward_cosine) * OUTLINE_MARGIN;
    auto const forward_x = static_cast<float>(forward_sine) * OUTLINE_MARGIN;
    auto const back_x = offset * static_cast<float>(back_sine);
    auto const shifted_back_x = back_x + point.x;
    position = {.x = forward_x + shifted_back_x, .y = height, .z = back_z - forward_z};
    normal = {.x = diagonal_sine, .y = 0.0f, .z = negated_diagonal_cosine};
    add_outline_vertex_at(&outline, &position, &normal);
    auto const corner_sine = std::sin(angles.corner);
    auto const corner_cosine = std::cos(angles.corner);
    auto const margin_sine = std::sin(angles.margin);
    auto const margin_cosine = std::cos(angles.margin);
    auto const chamfer_sine = std::sin(angles.chamfer);
    auto const chamfer_cosine = std::cos(angles.chamfer);
    auto const corner_x = offset * static_cast<float>(corner_sine);
    auto const shifted_corner_x = corner_x + point.x;
    auto const corner_z = offset * static_cast<float>(corner_cosine);
    auto const shifted_corner_z = point.z - corner_z;
    auto const margin_x = static_cast<float>(margin_sine) * OUTLINE_MARGIN;
    auto const margin_z = static_cast<float>(margin_cosine) * OUTLINE_MARGIN;
    position = {.x = margin_x + shifted_corner_x, .y = height, .z = shifted_corner_z - margin_z};
    normal = {.x = static_cast<float>(chamfer_sine), .y = 0.0f, .z = -static_cast<float>(chamfer_cosine)};
    add_outline_vertex_at(&outline, &position, &normal);
    auto const closing_sine = std::sin(angles.closing);
    auto const closing_cosine = std::cos(angles.closing);
    position = {.x = point.x, .y = point.y, .z = point.z};
    normal = {.x = static_cast<float>(closing_sine), .y = 0.0f, .z = -static_cast<float>(closing_cosine)};
    add_outline_vertex(&outline, &position, &normal, offset);
    auto const count = outline.size();
    auto const& newest = checked_element(outline, count - 1);
    auto const& second_newest = checked_element(outline, count - 2);
    auto const& third_newest = checked_element(outline, count - 3);
    auto const& fourth_newest = checked_element(outline, count - 4);
    outlines->collision_quads.emplace_back(newest, second_newest, third_newest, fourth_newest);
}

FlatOutlineAngles flat_start_outline_angles(double first_angle) {
    auto const second_angle = first_angle + engine::radians(90.0);
    auto const third_angle = second_angle + engine::radians(45.0);
    return {.first = first_angle,
            .closing = second_angle + engine::radians(90.0),
            .corner = third_angle + engine::radians(45.0),
            .margin = third_angle - engine::radians(45.0),
            .chamfer = third_angle};
}

FlatOutlineAngles flat_end_outline_angles(double first_angle) {
    auto const diagonal_angle = first_angle + engine::radians(45.0);
    auto const boundary_angle = diagonal_angle + engine::radians(90.0);
    auto const corner_angle = boundary_angle + engine::radians(45.0);
    return {.first = first_angle,
            .closing = corner_angle,
            .corner = corner_angle,
            .margin = boundary_angle - engine::radians(45.0),
            .chamfer = boundary_angle};
}

void PathMeshContext::add_ring_vertices(engine::Vertex& vertex, engine::Vector3<float> const& direction) const {
    builder->add_vertex_from(vertex);
    vertex.normal = direction;
    builder->add_vertex_from(vertex);
    lower_texture_coordinates(vertex, texture_scale);
    builder->add_vertex_from(vertex);
}

EndIndices PathMeshContext::add_round_start(double heading, std::int32_t steps) const {
    auto& outline = outlines->outline;
    auto const& point = start_point;
    auto const base_angle = heading + engine::radians(90.0);
    auto const base_sine = std::sin(base_angle);
    auto const base_cosine = std::cos(base_angle);
    auto const first_sine = static_cast<float>(base_sine);
    auto const first_cosine = static_cast<float>(base_cosine);
    engine::Vector3<float> direction = {.x = first_sine, .y = 0.0f, .z = -first_cosine};
    engine::Vertex vertex;
    vertex.clear();
    vertex.position = {.x = point.x, .y = point.y, .z = point.z};
    add_outline_vertex(&outline, &vertex.position, &direction, outline_offset);
    auto const sideways = first_sine * half_width;
    auto const level = 0.0f * half_width;
    auto const forward = half_width * first_cosine;
    vertex.position = {.x = sideways + vertex.position.x, .y = level + vertex.position.y, .z = vertex.position.z - forward};
    vertex.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    set_flat_texture_coordinates(vertex, texture_scale);
    auto const first_index = builder->vertex_count();
    std::int32_t last_index = -1;
    if (steps == 0) {
        last_index = builder->vertex_count();
    }
    add_ring_vertices(vertex, direction);
    if (steps == 0) {
        return {.base = first_index, .last = last_index};
    }
    auto const doubled_steps = static_cast<double>(2 * steps);
    for (std::int32_t step = 1; step != steps + 1; ++step) {
        auto const ratio = static_cast<double>(step) / doubled_steps;
        auto const angle = ratio * engine::radians(360.0) + base_angle;
        auto const step_sine = static_cast<float>(std::sin(angle));
        auto const step_cosine = static_cast<float>(std::cos(angle));
        direction = {.x = step_sine, .y = 0.0f, .z = -step_cosine};
        vertex.clear();
        vertex.position = {.x = point.x, .y = point.y, .z = point.z};
        add_outline_vertex(&outline, &vertex.position, &direction, outline_offset);
        auto const step_sideways = half_width * step_sine;
        auto const step_forward = half_width * step_cosine;
        vertex.position = {.x = step_sideways + vertex.position.x, .y = level + vertex.position.y, .z = vertex.position.z - step_forward};
        vertex.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
        set_flat_texture_coordinates(vertex, texture_scale);
        if (step - steps == 0) {
            last_index = builder->vertex_count();
        }
        add_ring_vertices(vertex, direction);
    }
    return {.base = first_index, .last = last_index};
}

EndIndices PathMeshContext::add_round_end(double end_heading, std::int32_t steps, std::size_t start_outline_count) const {
    auto& outline = outlines->outline;
    auto const& point = end_point;
    ASSERT(start_outline_count == static_cast<std::size_t>(static_cast<std::uint32_t>(steps + 1)));
    auto const base_angle = end_heading + engine::radians(90.0);
    auto const doubled_steps = 2 * steps;
    auto const doubled_steps_double = static_cast<double>(doubled_steps);
    auto first_angle = base_angle;
    if (steps != 0 && steps != doubled_steps) {
        auto const ratio = static_cast<double>(steps) / doubled_steps_double;
        first_angle = ratio * engine::radians(360.0) + base_angle;
    }
    auto const first_sine = static_cast<float>(std::sin(first_angle));
    auto const first_cosine = static_cast<float>(std::cos(first_angle));
    engine::Vector3<float> direction = {.x = first_sine, .y = 0.0f, .z = -first_cosine};
    engine::Vertex vertex;
    vertex.clear();
    vertex.position = {.x = point.x, .y = point.y, .z = point.z};
    add_outline_vertex(&outline, &vertex.position, &direction, outline_offset);
    auto const level = half_width * 0.0f;
    auto const sideways = half_width * first_sine;
    auto const forward = half_width * first_cosine;
    vertex.position = {.x = sideways + vertex.position.x, .y = level + vertex.position.y, .z = vertex.position.z - forward};
    vertex.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    set_flat_texture_coordinates(vertex, texture_scale);
    auto const first_index = builder->vertex_count();
    std::int32_t last_index = -1;
    if (steps == 0) {
        last_index = builder->vertex_count();
    }
    add_ring_vertices(vertex, direction);
    ASSERT(steps != 0);
    for (std::int32_t step = 0; step != steps; ++step) {
        auto angle = base_angle;
        if (steps + 1 - doubled_steps + step != 0) {
            auto const ratio = static_cast<double>(steps + 1 + step) / doubled_steps_double;
            angle = ratio * engine::radians(360.0) + base_angle;
        }
        auto const step_sine = static_cast<float>(std::sin(angle));
        auto const step_cosine = static_cast<float>(std::cos(angle));
        direction = {.x = step_sine, .y = 0.0f, .z = -step_cosine};
        vertex.clear();
        vertex.position = {.x = point.x, .y = point.y, .z = point.z};
        add_outline_vertex(&outline, &vertex.position, &direction, outline_offset);
        auto const step_sideways = half_width * step_sine;
        auto const step_forward = half_width * step_cosine;
        vertex.position = {.x = step_sideways + vertex.position.x, .y = level + vertex.position.y, .z = vertex.position.z - step_forward};
        vertex.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
        set_flat_texture_coordinates(vertex, texture_scale);
        if (steps - 1 == step) {
            last_index = builder->vertex_count();
        }
        add_ring_vertices(vertex, direction);
    }
    return {.base = first_index, .last = last_index};
}

void PathMeshContext::add_ring_faces(std::int32_t steps, std::int32_t start_base, std::int32_t end_base) const {
    auto* const mesh = builder->mesh.get();
    engine::StandardFace face;
    face.material = engine::IntrusivePointer<engine::RefObject>::retained(face_material);
    if (steps >= 2) {
        for (auto const base : {start_base, end_base}) {
            auto ring_vertex = base + 3 * steps;
            for (auto remaining = steps - 1; remaining != 0; --remaining) {
                face.vertices = {base, ring_vertex, ring_vertex - 3};
                ring_vertex = ring_vertex - 3;
                mesh->add_face(face);
            }
        }
    }
    face.material.reset();
    if (second_pass) {
        return;
    }
    engine::StandardFace strip_face;
    strip_face.material = engine::IntrusivePointer<engine::RefObject>::retained(quad_material);
    for (auto const base : {start_base, end_base}) {
        auto ring_vertex = base + 2;
        for (auto remaining = steps + 1; --remaining != 0;) {
            auto const next_vertex = ring_vertex + 3;
            auto const previous_vertex = ring_vertex - 1;
            strip_face.vertices = {previous_vertex, next_vertex, ring_vertex};
            mesh->add_face(strip_face);
            strip_face.vertices = {previous_vertex, ring_vertex + 2, next_vertex};
            mesh->add_face(strip_face);
            ring_vertex = next_vertex;
        }
    }
}

struct BodyInput {
    PathData const* data;
    double heading;
    double length;
    double half_width_double;
    double start_height;
    double end_height;
    double middle_height;
};

void PathMeshContext::add_cap_at(CurbStones& stones, engine::Vector3<double> const& centre, engine::Vector3<double> const& direction,
                                 CapIndices& previous_indices, CapIndices& cap_indices) const {
    add_path_cap(builder, &centre, &direction, &texture_scale, &cap_indices, &stones.left, &stones.right,
                 static_cast<double>(half_width), static_cast<double>(outline_offset));
    add_cap_faces(builder, face_material, quad_material, &previous_indices, &cap_indices, second_pass);
    previous_indices = cap_indices;
}

double eased_height(double start_height, double end_height, double duration, double time) {
    auto const ramp_time = duration / 5.0;
    auto const fraction = acceleration_limited_position(duration, 1.0, ramp_time, time);
    auto const remaining = 1.0 - fraction;
    auto const end_part = end_height * fraction;
    return start_height * remaining + end_part;
}

void PathMeshContext::add_straight_body(CurbStones& stones, BodyInput const& input, CapIndices& start_indices, CapIndices& end_indices) const {
    auto const* const data = input.data;
    auto const height_difference = input.start_height - input.end_height;
    auto const width = input.half_width_double + input.half_width_double;
    auto const straight_length = input.length - width;
    auto const flat = std::fabs(height_difference) < HEIGHT_EPSILON || straight_length <= 0.0;
    if (flat) {
        add_cap_faces(builder, face_material, quad_material, &start_indices, &end_indices, second_pass);
        return;
    }
    auto const heading_sine = std::sin(input.heading);
    auto const heading_cosine = std::cos(input.heading);
    engine::Vector3<double> const direction = {.x = heading_cosine, .y = 0.0, .z = heading_sine};
    auto const segments = std::max(static_cast<std::int32_t>(std::ceil(straight_length + straight_length)), 1);
    auto const step = straight_length / static_cast<double>(segments);
    auto const level_ends = input.start_height == input.end_height;
    auto const skips_easing = level_ends || straight_length < HEIGHT_EPSILON;
    auto const caps = segments + 1;
    auto const end_distance = input.length - input.half_width_double;
    auto const default_height = level_ends ? input.start_height : input.middle_height;
    CapIndices cap_indices;
    for (std::int32_t index = 1; index != caps + 1; ++index) {
        auto path_distance = input.half_width_double;
        auto ease_time = 0.0;
        if (index - 1 != 0) {
            path_distance = end_distance;
            ease_time = straight_length;
            if (index != caps) {
                auto const passed = static_cast<double>(index - 1);
                ease_time = step * passed;
                path_distance = input.half_width_double + ease_time;
            }
        }
        auto const fraction = path_distance / input.length;
        auto const remaining = 1.0 - fraction;
        auto const start_x_part = data->positions[0] * remaining;
        auto const start_z_part = data->positions[2] * remaining;
        auto const end_x_part = data->positions[3] * fraction;
        auto const end_z_part = data->positions[5] * fraction;
        auto const x = end_x_part + start_x_part;
        auto const z = end_z_part + start_z_part;
        auto height = default_height;
        if (!skips_easing) {
            height = eased_height(input.start_height, input.end_height, straight_length, ease_time);
        }
        engine::Vector3<double> const centre = {.x = x, .y = height, .z = z};
        outlines->push_centre_point(x, height, z);
        add_cap_at(stones, centre, direction, start_indices, cap_indices);
    }
    add_cap_faces(builder, face_material, quad_material, &start_indices, &end_indices, second_pass);
}

void PathMeshContext::add_curved_body(CurbStones& stones, BodyInput const& input, CapIndices& start_indices, CapIndices& end_indices) const {
    auto const* const data = input.data;
    auto const sweep = data->sweep;
    auto const radius = data->radius;
    auto const sweep_magnitude = std::fabs(sweep);
    auto const height_difference = input.start_height - input.end_height;
    auto const width = input.half_width_double + input.half_width_double;
    auto const straight_length = input.length - width;
    auto const ramp_ratio = input.half_width_double / input.length;
    auto const ramp_angle = sweep_magnitude * ramp_ratio;
    auto const middle_angle = (sweep_magnitude - ramp_angle) - ramp_angle;
    auto const slopes = height_difference < 0.0 || height_difference > 0.0;
    auto const ramps = slopes && straight_length > 0.0 && middle_angle > 0.0;
    std::uint32_t ramp_steps = 0;
    double height_extent_straight = 0.0;
    double extent = input.length;
    double angle_for_segments = sweep_magnitude;
    double middle = 0.0;
    if (ramps) {
        auto const width_steps = std::max(static_cast<std::int32_t>(std::ceil(width)), 1);
        auto const angle_steps = std::max(static_cast<std::int32_t>(std::ceil(ramp_angle * 57.29577951308232 * DEGREES_PER_SEGMENT)), 1);
        ramp_steps = static_cast<std::uint32_t>(width_steps) > static_cast<std::uint32_t>(angle_steps) ? static_cast<std::uint32_t>(width_steps)
                                                                                                          : static_cast<std::uint32_t>(angle_steps);
        height_extent_straight = straight_length;
        extent = straight_length;
        angle_for_segments = middle_angle;
        middle = middle_angle;
    }
    auto const base_steps = std::max(static_cast<std::int32_t>(std::ceil(extent + extent)), 1);
    auto const angle_base_steps = std::max(static_cast<std::int32_t>(std::ceil(angle_for_segments * 57.29577951308232 * DEGREES_PER_SEGMENT)), 1);
    auto const base_segments = static_cast<std::uint32_t>(base_steps) > static_cast<std::uint32_t>(angle_base_steps)
                                   ? static_cast<std::uint32_t>(base_steps)
                                   : static_cast<std::uint32_t>(angle_base_steps);
    auto const ramp_end = base_segments + ramp_steps;
    auto const total_segments = ramp_end + ramp_steps;
    if (total_segments > 1) {
        auto const total = static_cast<double>(static_cast<std::int32_t>(total_segments));
        auto const ramp_count = static_cast<double>(static_cast<std::int32_t>(ramp_steps));
        auto const base_count = static_cast<double>(static_cast<std::int32_t>(base_segments));
        auto const ramp_total = ramp_angle + middle;
        CapIndices cap_indices;
        for (std::uint32_t index = 1; index != total_segments; ++index) {
            double angle_offset;
            double distance_ratio;
            double height_extent;
            if (!ramps) {
                distance_ratio = static_cast<double>(static_cast<std::int32_t>(index)) / total;
                angle_offset = sweep_magnitude * distance_ratio;
                height_extent = input.length;
            } else {
                if (index <= ramp_steps) {
                    auto const ratio = static_cast<double>(static_cast<std::int32_t>(index)) / ramp_count;
                    angle_offset = ramp_angle * ratio;
                    distance_ratio = 0.0;
                } else {
                    auto const after_base = static_cast<double>(static_cast<std::int32_t>(index - ramp_end)) / ramp_count;
                    auto const exit_angle = after_base * ramp_angle + ramp_total;
                    auto const into_middle = static_cast<double>(static_cast<std::int32_t>(index - ramp_steps)) / base_count;
                    auto const middle_angle_offset = into_middle * middle + ramp_angle;
                    angle_offset = index > ramp_end ? exit_angle : middle_angle_offset;
                    distance_ratio = index > ramp_end ? 1.0 : into_middle;
                }
                height_extent = height_extent_straight;
            }
            auto const negated_offset = -angle_offset;
            auto const signed_offset = sweep < 0.0 ? negated_offset : angle_offset;
            auto const angle = input.heading + signed_offset;
            auto const angle_sine = static_cast<float>(std::sin(angle));
            auto const angle_cosine = static_cast<float>(std::cos(angle));
            engine::Vector3<double> const direction = {.x = static_cast<double>(angle_cosine), .y = 0.0, .z = static_cast<double>(angle_sine)};
            engine::Vector3<double> centre = data->arc_center;
            auto const radius_cosine = radius * direction.x;
            auto const radius_sine = radius * direction.z;
            auto const centre_x = centre.x;
            double x;
            double z;
            if (!(sweep < 0.0)) {
                x = centre_x - radius_cosine;
                z = centre.z - radius_sine;
            } else {
                x = radius_cosine + centre_x;
                z = radius_sine + centre.z;
            }
            double height;
            if (input.start_height == input.end_height) {
                height = input.start_height;
            } else if (height_extent < HEIGHT_EPSILON) {
                height = input.middle_height;
            } else {
                auto const time = distance_ratio * height_extent;
                height = eased_height(input.start_height, input.end_height, height_extent, time);
            }
            centre.x = x;
            centre.y = height;
            centre.z = z;
            outlines->push_centre_point(x, height, z);
            add_cap_at(stones, centre, direction, start_indices, cap_indices);
        }
    }
    add_cap_faces(builder, face_material, quad_material, &start_indices, &end_indices, second_pass);
}

void PathMeshContext::finish_outlines(CurbStones& stones, PathData const* data, bool flat_ends, bool has_curb, std::size_t start_count) const {
    auto& outline = outlines->outline;
    outlines->centre_line.push_back({.x = static_cast<float>(data->positions[3]),
                                     .y = static_cast<float>(data->positions[4]),
                                     .z = static_cast<float>(data->positions[5])});
    auto const count = outline.size();
    ASSERT(count == start_count * 2);
    if (flat_ends) {
        outlines->end_plane = {.normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f}, .offset = 0.0f};
        outlines->start_plane = {.normal = {.x = 0.0f, .y = 0.0f, .z = 0.0f}, .offset = 0.0f};
        outlines->cap_radius = 0.0f;
    } else {
        auto const& last_start = checked_element(outline, start_count - 1);
        auto const& first = outline[0];
        engine::Vector3<float> const above_first = {.x = first.position.x + 0.0f, .y = first.position.y + 1.0f, .z = first.position.z + 0.0f};
        outlines->start_plane.set_from_points(last_start.position, first.position, above_first, true);
        auto const& last = checked_element(outline, count - 1);
        auto const& first_end = checked_element(outline, count - start_count);
        engine::Vector3<float> const above_last = {.x = last.position.x + 0.0f, .y = last.position.y + 1.0f, .z = last.position.z + 0.0f};
        outlines->end_plane.set_from_points(last.position, first_end.position, above_last, true);
        auto const& radius_first = checked_element(outline, 0);
        auto const& radius_second = checked_element(outline, 1);
        auto const sum_x = radius_first.position.x + radius_second.position.x;
        auto const sum_y = radius_first.position.y + radius_second.position.y;
        auto const sum_z = radius_first.position.z + radius_second.position.z;
        auto const middle_x = sum_x * 0.5f;
        auto const middle_y = sum_y * 0.5f;
        auto const middle_z = sum_z * 0.5f;
        auto const delta_x = middle_x - start_point.x;
        auto const delta_y = middle_y - start_point.y;
        auto const delta_z = middle_z - start_point.z;
        outlines->cap_radius = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    }
    auto& quads = outlines->collision_quads;
    if (count >= 4) {
        auto const& start_last = checked_element(outline, start_count - 1);
        auto const& start_first = outline[0];
        auto const& left = stones.left;
        auto const& right = stones.right;
        if (!left.empty() && !right.empty()) {
            quads.emplace_back(start_last, start_first, right[0], left[0]);
            auto const& end_last = checked_element(outline, count - 1);
            auto const& end_first = checked_element(outline, count - start_count);
            auto const& left_back = checked_back(left);
            auto const& right_back = checked_back(right);
            quads.emplace_back(end_last, end_first, left_back, right_back);
            auto const stone_count = left.size();
            ASSERT(right.size() == stone_count);
            for (std::size_t index = 1; index < stone_count; ++index) {
                auto const& previous_left = checked_element(left, index - 1);
                auto const& previous_right = checked_element(right, index - 1);
                auto const& next_right = checked_element(right, index);
                auto const& next_left = checked_element(left, index);
                quads.emplace_back(previous_left, previous_right, next_right, next_left);
            }
        } else {
            auto const& end_last = checked_element(outline, count - 1);
            auto const& end_first = checked_element(outline, count - start_count);
            quads.emplace_back(start_last, start_first, end_last, end_first);
        }
    }
    if (!has_curb) {
        outline.clear();
        return;
    }
    if (!stones.left.empty()) {
        outline.insert(outline.begin() + static_cast<std::ptrdiff_t>(start_count), stones.left.begin(), stones.left.end());
    }
    auto& right = stones.right;
    while (!right.empty()) {
        outline.push_back(right.back());
        right.pop_back();
    }
}
}

std::unique_ptr<CreationMeshBuilder> Paths::build_mesh(engine::JobState* job, PathData const* data, bool raised, bool second_pass,
                                                         PathOutlines* outlines) {
    std::unique_ptr<CreationMeshBuilder> result;
    auto const material_index = data->path_material_index;
    auto* const path_materials = this->path_materials.data();
    if (this->path_materials.size() <= material_index || path_materials == nullptr) {
        return result;
    }
    auto* const builder = new CreationMeshBuilder();
    result.reset(builder);
    auto& material = path_materials[material_index];
    if (!material.resources_loaded) {
        material.load_resources(job);
    }
    outlines->centre_line.clear();
    outlines->outline.clear();
    outlines->collision_quads.clear();
    PathCurbMaterial* curb = nullptr;
    auto has_curb = false;
    if (data->curb_material_index != 0) {
        auto const curb_index = data->curb_material_index;
        has_curb = curb_materials.size() > curb_index;
        curb = has_curb ? curb_materials.data() + curb_index : nullptr;
    }
    auto const start_x = data->positions[0];
    auto start_y = data->positions[1];
    auto const start_z = data->positions[2];
    auto const end_x = data->positions[3];
    auto end_y = data->positions[4];
    auto const end_z = data->positions[5];
    auto half_width = data->width * 0.5f;
    auto const curved = data->curved;
    auto const heading = data->heading;
    auto const length = data->length;
    auto flat_ends = data->end_mode;
    if (raised) {
        start_y = start_y + RAISED_LIFT;
        end_y = end_y + RAISED_LIFT;
        if (has_curb) {
            auto const curb_lift = static_cast<double>(curb->height_above_path);
            start_y = start_y + curb_lift;
            end_y = end_y + curb_lift;
            auto const widened = half_width + OUTLINE_MARGIN;
            auto const curb_half_width = curb->width * 0.5f;
            half_width = widened + curb_half_width;
        }
        auto const moves = start_x != end_x || start_y != end_y || start_z != end_z;
        flat_ends = data->end_mode && moves;
    }
    auto const face_material = second_pass ? material.loaded_resources[0] : material.loaded_resources[1];
    engine::IntrusivePointer<engine::RefObject> quad_material;
    if (!second_pass) {
        quad_material = material.loaded_resources[2];
    }
    auto const texture_scale = material.uv_scale;
    auto const start_base = builder->vertex_count();
    std::int32_t steps = 0;
    if (!flat_ends) {
        auto const scaled_width = half_width * 20.0f;
        auto const rounding_bias = !(scaled_width >= 0.0f) ? -0.49999988f : 0.5f;
        auto const rounded = scaled_width + rounding_bias;
        auto const truncated = static_cast<std::int32_t>(rounded);
        steps = truncated > 2 ? truncated : 2;
    }
    outlines->centre_line.push_back(
        {.x = static_cast<float>(data->positions[0]), .y = static_cast<float>(data->positions[1]), .z = static_cast<float>(data->positions[2])});
    auto const outline_offset = half_width + OUTLINE_MARGIN;
    auto const start_height = start_y + SURFACE_LIFT;
    auto const end_height = end_y + SURFACE_LIFT;
    PathMeshContext const context = {.builder = builder,
                                     .outlines = outlines,
                                     .face_material = face_material.get(),
                                     .quad_material = quad_material.get(),
                                     .texture_scale = texture_scale,
                                     .second_pass = second_pass,
                                     .half_width = half_width,
                                     .outline_offset = outline_offset,
                                     .start_point = {.x = static_cast<float>(start_x),
                                                     .y = static_cast<float>(start_height),
                                                     .z = static_cast<float>(start_z)},
                                     .end_point = {.x = static_cast<float>(end_x),
                                                   .y = static_cast<float>(end_height),
                                                   .z = static_cast<float>(end_z)}};
    EndIndices start_indices;
    if (flat_ends) {
        auto const first_angle = heading + engine::radians(90.0);
        auto const second_angle = heading + engine::radians(180.0) + engine::radians(90.0);
        auto const wall_angle = heading + 0x1.921fb6p1;
        start_indices = context.add_flat_end(context.start_point, first_angle, second_angle, wall_angle);
        context.add_flat_outline(context.start_point, flat_start_outline_angles(first_angle));
    } else {
        start_indices = context.add_round_start(heading, steps);
    }
    auto const end_base = builder->vertex_count();
    auto const end_heading = heading + data->sweep;
    auto const start_count = outlines->outline.size();
    EndIndices end_indices;
    if (flat_ends) {
        auto const first_angle = end_heading + engine::radians(180.0) + engine::radians(90.0);
        auto const second_angle = first_angle + engine::radians(180.0);
        end_indices = context.add_flat_end(context.end_point, first_angle, second_angle, end_heading);
        context.add_flat_outline(context.end_point, flat_end_outline_angles(first_angle));
    } else {
        end_indices = context.add_round_end(end_heading, steps, start_count);
    }
    if (!flat_ends) {
        context.add_ring_faces(steps, start_base, end_base);
    }
    CurbStones stones;
    auto first_cap_indices = start_cap_indices(start_indices);
    auto second_cap_indices = end_cap_indices(end_indices);
    if (length > 0.0) {
        auto const half_width_double = static_cast<double>(data->width) * 0.5;
        auto const middle_height = (end_height + start_height) * 0.5;
        BodyInput const input = {.data = data,
                                 .heading = heading,
                                 .length = length,
                                 .half_width_double = half_width_double,
                                 .start_height = start_height,
                                 .end_height = end_height,
                                 .middle_height = middle_height};
        if (curved) {
            context.add_curved_body(stones, input, first_cap_indices, second_cap_indices);
        } else {
            context.add_straight_body(stones, input, first_cap_indices, second_cap_indices);
        }
    }
    context.finish_outlines(stones, data, flat_ends, has_curb, start_count);
    return result;
}

std::unique_ptr<CreationMeshBuilder> Paths::build_preview(engine::JobState* job_state, PathTextureSelection* selection, PathOutlines* outlines) {
    PathData data;
    if (!build_path_data(selection, &data)) {
        return nullptr;
    }
    return build_mesh(job_state, &data, true, false, outlines);
}

namespace {
constexpr auto ARC_MINIMUM_EXTENT = 0x1p-22;

constexpr auto ARC_MINIMUM_SINE = 0.01;

constexpr auto ARC_RADIUS_MARGIN = 0.1;

constexpr auto HALF_TURN_ANGLE = 0x1.921fb6p1;

constexpr float PICK_RAY_REACH = 1000.0f;

constexpr float PATH_SNAP_SQUARED_DISTANCE = 1.0f;

constexpr std::uint32_t TERRAIN_LAYER_MASK = 1;
}

std::uint8_t Paths::default_path_material_index() const {
    if (path_materials.empty()) {
        return UINT8_MAX;
    }
    return path_materials.front().index;
}

std::uint8_t Paths::default_curb_material_index() const {
    if (curb_materials.empty()) {
        return UINT8_MAX;
    }
    return curb_materials.front().index;
}

void Paths::start_path_selection(engine::Vector3<double> const* start) {
    if (selection_step > PathSelectionStep::started) {
        return;
    }
    selection_step = PathSelectionStep::started;
    first_selection_point = *start;
    second_selection_point = {.x = 0.0, .y = 0.0, .z = 0.0};
    selection_arc_angle = 0.0;
}

void Paths::begin_path_end() {
    if (selection_step != PathSelectionStep::started) {
        return;
    }
    selection_step = PathSelectionStep::ended;
    second_selection_point = first_selection_point;
    selection_arc_angle = 0.0;
}

void Paths::update_arc_selection(PathTextureSelection const* selection, engine::Vector3<double> const* cursor) {
    if (!selection->curved_mode) {
        return;
    }
    if (selection_step != PathSelectionStep::ended && selection_step != PathSelectionStep::arc) {
        return;
    }
    auto const difference_x = cursor->x - first_selection_point.x;
    auto const difference_z = cursor->z - first_selection_point.z;
    double squared = 0.0;
    squared = difference_x * difference_x + squared;
    squared = difference_z * difference_z + squared;
    auto const length = std::sqrt(squared);
    double angle = 0.0;
    auto step = PathSelectionStep::ended;
    if (length >= 0x1p-22) {
        angle = std::atan2(difference_x, -difference_z);
        step = PathSelectionStep::arc;
    }
    selection_arc_angle = angle;
    selection_step = step;
}

void Paths::set_arc_angle(PathTextureSelection const* selection, double angle) {
    if (!selection->curved_mode) {
        return;
    }
    if (selection_step != PathSelectionStep::ended && selection_step != PathSelectionStep::arc) {
        return;
    }
    selection_arc_angle = angle;
    selection_step = PathSelectionStep::arc;
}

void Paths::confirm_arc(PathTextureSelection const* selection) {
    if (!selection->curved_mode) {
        return;
    }
    if (selection_step != PathSelectionStep::arc) {
        return;
    }
    selection_step = PathSelectionStep::arc_confirmed;
}

void Paths::set_path_end(PathTextureSelection const* selection, engine::Vector3<double> const* position) {
    auto const step = selection_step;
    if (selection->curved_mode) {
        if (step != PathSelectionStep::arc_confirmed && step != PathSelectionStep::finished) {
            return;
        }
    } else if (step != PathSelectionStep::finished && step != PathSelectionStep::ended) {
        return;
    }
    selection_step = PathSelectionStep::finished;
    second_selection_point = *position;
}

bool Paths::build_path_data(PathTextureSelection const* selection, PathData* data) {
    auto const width = selection->width_in_meters();
    auto const step = selection_step;
    auto const curved = selection->curved_mode;
    auto const start = first_selection_point;
    auto end = second_selection_point;
    double heading = 0.0;
    double length = 0.0;
    double radius = 0.0;
    double sweep = 0.0;
    engine::Vector3<double> center = {.x = 0.0, .y = 0.0, .z = 0.0};
    auto arc = false;
    if (step == PathSelectionStep::started || step == PathSelectionStep::ended) {
        end = start;
    } else if (curved && (step == PathSelectionStep::arc || step == PathSelectionStep::arc_confirmed)) {
        end = start;
        heading = selection_arc_angle;
    } else if (step != PathSelectionStep::finished) {
        return false;
    } else if (!curved) {
        auto const difference_x = static_cast<float>(end.x) - static_cast<float>(start.x);
        auto const difference_z = static_cast<float>(end.z) - static_cast<float>(start.z);
        auto squared = difference_z * difference_z;
        squared = difference_x * difference_x + squared;
        auto const straight_length = std::sqrt(squared);
        if (straight_length >= 0x1p-22f) {
            length = straight_length;
            heading = std::atan2(difference_x, -difference_z);
        }
    } else {
        auto const angle = selection_arc_angle;
        heading = angle;
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        auto const difference_x = end.x - start.x;
        auto const difference_z = end.z - start.z;
        double squared = 0.0;
        squared = difference_x * difference_x + squared;
        squared = difference_z * difference_z + squared;
        auto const chord = std::sqrt(squared);
        if (chord < engine::negligible_magnitude<double>) {
            return false;
        }
        if (!(chord >= ARC_MINIMUM_EXTENT)) {
            return false;
        }
        auto const half_width = width * 0.5f;
        auto const negative_cosine = -cosine;
        auto const inverse_chord = 1.0 / chord;
        auto const unit_x = difference_x * inverse_chord;
        auto const unit_z = difference_z * inverse_chord;
        auto const zero = 0.0;
        auto vertical = inverse_chord * zero;
        vertical = vertical * zero;
        auto alignment = sine * unit_x + vertical;
        alignment = negative_cosine * unit_z + alignment;
        auto const forward = std::fmax(alignment, zero);
        if (forward <= 0.0) {
            auto const up = engine::Vector3<double>{.x = start.x + 0.0, .y = start.y + 1.0, .z = start.z + 0.0};
            auto const side = engine::Vector3<double>{.x = sine + start.x, .y = 0.0 + start.y, .z = start.z - cosine};
            engine::Plane<double> plane;
            plane.set_from_points(up, start, side, true);
            auto dot = end.y * plane.normal.y;
            dot = plane.normal.x * end.x + dot;
            dot = plane.normal.z * end.z + dot;
            auto const signed_distance = plane.offset + dot;
            auto const half_distance = signed_distance * 0.5;
            auto const absolute_half_distance = std::fabs(half_distance);
            auto const full_distance = absolute_half_distance + absolute_half_distance;
            auto const full_x = plane.normal.x * full_distance;
            auto const full_y = plane.normal.y * full_distance;
            auto const full_z = plane.normal.z * full_distance;
            auto const half_x = plane.normal.x * absolute_half_distance;
            auto const half_y = plane.normal.y * absolute_half_distance;
            auto const half_z = plane.normal.z * absolute_half_distance;
            if (signed_distance < 0.0) {
                end = {.x = start.x - full_x, .y = start.y - full_y, .z = start.z - full_z};
                center = {.x = start.x - half_x, .y = start.y - half_y, .z = start.z - half_z};
                sweep = -HALF_TURN_ANGLE;
            } else {
                end = {.x = full_x + start.x, .y = full_y + start.y, .z = full_z + start.z};
                center = {.x = half_x + start.x, .y = half_y + start.y, .z = half_z + start.z};
                sweep = HALF_TURN_ANGLE;
            }
            snap_to_ground(&end, 1, half_width);
            length = std::fabs(half_distance * sweep);
            radius = absolute_half_distance;
            if (radius < static_cast<double>(half_width) + ARC_RADIUS_MARGIN) {
                return false;
            }
            arc = true;
        } else {
            auto const tangent_length = chord * forward;
            auto const sine_travel = sine * tangent_length;
            auto const cosine_travel = cosine * tangent_length;
            auto const tangent_x = start.x + sine_travel;
            auto const tangent_z = start.z - cosine_travel;
            auto const chord_heading = std::atan2(unit_x, -unit_z);
            auto const rest_x = end.x - tangent_x;
            auto const rest_z = end.z - tangent_z;
            squared = 0.0;
            squared = rest_x * rest_x + squared;
            squared = rest_z * rest_z + squared;
            auto const rest = std::sqrt(squared);
            auto const turned = engine::wrap_radians(angle - chord_heading, true);
            auto const half_arc = std::atan2(rest, tangent_length);
            auto const half_arc_sine = std::sin(half_arc);
            auto const twice_sine = half_arc_sine + half_arc_sine;
            auto diagonal = rest * rest;
            diagonal = tangent_length * tangent_length + diagonal;
            diagonal = std::sqrt(diagonal);
            if (!(twice_sine >= ARC_MINIMUM_SINE) || !(diagonal >= ARC_MINIMUM_SINE)) {
                if (tangent_length >= ARC_MINIMUM_EXTENT) {
                    auto const vertical_travel = tangent_length * zero;
                    end = {.x = tangent_x, .y = start.y + vertical_travel, .z = tangent_z};
                    snap_to_ground(&end, 1, half_width);
                    length = tangent_length;
                } else {
                    end = start;
                }
            } else {
                radius = diagonal / twice_sine;
                auto const twice_half_arc = half_arc + half_arc;
                sweep = turned > 0.0 ? -twice_half_arc : twice_half_arc;
                auto const inverse_rest = 1.0 / rest;
                auto normal_x = rest_x * inverse_rest;
                auto normal_y = inverse_rest * zero;
                auto normal_z = rest_z * inverse_rest;
                if (rest < engine::negligible_magnitude<double>) {
                    normal_x = zero;
                    normal_y = zero;
                    normal_z = zero;
                }
                auto const offset_x = radius * normal_x;
                auto const offset_y = radius * normal_y;
                auto const offset_z = radius * normal_z;
                center = {.x = offset_x + start.x, .y = offset_y + start.y, .z = offset_z + start.z};
                length = std::fabs(twice_half_arc) * radius;
                if (radius < static_cast<double>(half_width) + ARC_RADIUS_MARGIN) {
                    return false;
                }
                arc = true;
            }
        }
    }
    data->positions = {start.x, start.y, start.z, end.x, end.y, end.z};
    data->width = width;
    data->path_material_index = selection->texture_index == UINT8_MAX ? default_path_material_index() : selection->texture_index;
    data->heading = heading;
    data->length = length;
    data->radius = radius;
    data->sweep = sweep;
    data->arc_center = center;
    data->curved = arc;
    data->end_mode = selection->end_mode;
    data->adjust_terrain = selection->adjust_terrain;
    data->curb_material_index = selection->curb_style == UINT8_MAX ? default_curb_material_index() : selection->curb_style;
    return true;
}

bool Paths::pick_path_cursor(PathTextureSelection const* selection, EditView* edit_view, engine::gui::Point const* point, bool snap_to_path,
                              bool snap_enabled, engine::Vector3<double>* cursor, bool* on_path, double* angle) {
    *on_path = false;
    if (owner_park == nullptr) {
        return false;
    }
    engine::Vector3<float> origin;
    engine::Vector3<float> direction;
    if (!edit_view->pick_ray(static_cast<float>(point->x), static_cast<float>(point->y), origin, direction)) {
        return false;
    }
    if (snap_to_path && !entries.empty()) {
        auto const reach = engine::Vector3<float>{.x = direction.x * PICK_RAY_REACH, .y = direction.y * PICK_RAY_REACH, .z = direction.z * PICK_RAY_REACH};
        bool found = false;
        std::int32_t best_index = -1;
        std::int32_t index = 0;
        engine::Vector3<double> best_point;
        double best_angle = 0.0;
        for (auto* entry = entries.data(); entry != entries.data() + entries.size(); ++entry, ++index) {
            float parameter;
            auto const start = engine::Vector3<float>{.x = static_cast<float>(entry->data.positions[0]),
                                                    .y = static_cast<float>(entry->data.positions[1]),
                                                    .z = static_cast<float>(entry->data.positions[2])};
            auto distance = engine::squared_distance_to_segment(start, origin, reach, parameter);
            if (distance < PATH_SNAP_SQUARED_DISTANCE && (!found || distance < std::numeric_limits<float>::max())) {
                best_point = {.x = entry->data.positions[0], .y = entry->data.positions[1], .z = entry->data.positions[2]};
                best_angle = engine::wrap_radians(entry->data.heading + 0x1.921fb6p1, true);
                found = true;
                *on_path = true;
                best_index = index;
            }
            auto const end = engine::Vector3<float>{.x = static_cast<float>(entry->data.positions[3]),
                                                  .y = static_cast<float>(entry->data.positions[4]),
                                                  .z = static_cast<float>(entry->data.positions[5])};
            distance = engine::squared_distance_to_segment(end, origin, reach, parameter);
            if (distance < PATH_SNAP_SQUARED_DISTANCE && (!found || distance < std::numeric_limits<float>::max())) {
                best_point = {.x = entry->data.positions[3], .y = entry->data.positions[4], .z = entry->data.positions[5]};
                best_angle = entry->data.heading + entry->data.sweep;
                found = true;
                *on_path = true;
                best_index = index;
            }
        }
        if (found) {
            if (*on_path) {
                for (auto* other = entries.data(); other != entries.data() + entries.size(); ++other, --best_index) {
                    if (best_index == 0) {
                        continue;
                    }
                    auto const& other_data = other->data;
                    auto const starts_here = other_data.positions[0] == best_point.x && other_data.positions[1] == best_point.y &&
                                             other_data.positions[2] == best_point.z;
                    auto const ends_here = other_data.positions[3] == best_point.x && other_data.positions[4] == best_point.y &&
                                           other_data.positions[5] == best_point.z;
                    if (starts_here || ends_here) {
                        *on_path = false;
                        break;
                    }
                }
            }
            *cursor = best_point;
            *angle = best_angle;
            return true;
        }
    }
    auto const path_surface = surface_at(edit_view, point);
    auto const place_on_path_surface = [&] {
        if (!path_surface) {
            return false;
        }
        *cursor = {.x = path_surface->position.x, .y = path_surface->position.y, .z = path_surface->position.z};
        return true;
    };
    engine::RayIntersection ray(std::numeric_limits<float>::max());
    ray.layer_mask = TERRAIN_LAYER_MASK;
    ray.variant_mask = edit_view->variant_mask;
    engine::Ray const cursor_ray = {.origin = origin, .direction = direction};
    if (!engine::intersect_scene(&ray, &cursor_ray)) {
        return place_on_path_surface();
    }
    auto const* object = ray.topmost_object();
    if (object == nullptr) {
        return place_on_path_surface();
    }
    GetTerrainTileEntityMessage message;
    auto const handled = const_cast<engine::GameObject*>(object)->handle_message(&message);
    if (!(handled && message.tile != nullptr)) {
        return place_on_path_surface();
    }
    cursor->x = static_cast<double>(ray.hit_position.x);
    cursor->y = static_cast<double>(ray.hit_position.y);
    cursor->z = static_cast<double>(ray.hit_position.z);
    if (snap_enabled) {
        EditorSnap snap;
        snap.initialize(true);
        snap.snap_position(cursor);
        auto* const terrain = owner_park->terrain.get();
        if (terrain != nullptr) {
            auto ground_point = engine::Vector3<float>{.x = static_cast<float>(cursor->x), .y = 0.0f, .z = static_cast<float>(cursor->z)};
            engine::Vector3<float> ground_normal;
            terrain->height_and_normal_at(ground_point, ground_normal, false);
            cursor->y = static_cast<double>(ground_point.y);
        }
    }
    clamp_to_park_bounds(*cursor);
    snap_to_ground(cursor, 0, selection->width_in_meters() * 0.5f);
    if (auto const height = nearby_path_height(selection, *cursor); height) {
        cursor->y = static_cast<double>(*height);
        return true;
    }
    if (path_surface) {
        auto const to_cursor = engine::Vector3<float>{.x = static_cast<float>(cursor->x), .y = static_cast<float>(cursor->y), .z = static_cast<float>(cursor->z)} - origin;
        auto const to_path_surface = path_surface->position - origin;
        if (engine::dot(to_path_surface, to_path_surface) < engine::dot(to_cursor, to_cursor)) {
            place_on_path_surface();
        }
    }
    return true;
}

std::optional<float> Paths::nearby_path_height(PathTextureSelection const* selection, engine::Vector3<double> const& cursor) const {
    constexpr auto probe_lift = 0.6f;
    constexpr auto probe_reach = 1.2f;
    static auto const probe_offsets = [] {
        std::vector<engine::Vector2<float>> samples;
        generate_poisson_disc_samples(50, samples, 1.0f);
        return samples;
    }();
    auto const radius = static_cast<float>(unit_system()->length_from_unit(static_cast<double>(selection->path_width)) * 0.5);
    auto const centre = engine::Vector3<float>{.x = static_cast<float>(cursor.x), .y = static_cast<float>(cursor.y), .z = static_cast<float>(cursor.z)};
    std::optional<float> height;
    auto nearest_squared_distance = 0.0f;
    for (auto const& offset : probe_offsets) {
        auto const start = engine::Vector3<float>{.x = centre.x + radius * offset.x, .y = centre.y + probe_lift, .z = centre.z + radius * offset.y};
        auto const surface = surface_below(start, probe_reach);
        if (!surface) {
            continue;
        }
        auto const difference = surface->position - centre;
        auto const squared_distance = engine::dot(difference, difference);
        if (!height || squared_distance < nearest_squared_distance) {
            nearest_squared_distance = squared_distance;
            height = surface->position.y;
        }
    }
    return height;
}

namespace {
constexpr std::int32_t NO_MATCH = -1;

template <typename Material>
std::int32_t fill_material_list(Paths* paths, PathTextureSelection* selection, std::uint8_t PathTextureSelection::* selected_field,
                                std::vector<Material>& materials, engine::gui::ListView* list) {
    engine::JobState job;
    list->clear_items(false);
    auto const scale = engine::gui::scale();
    auto insets = list->item_insets;
    auto const doubled = scale + scale;
    auto const rounding = !(doubled >= 0.0f) ? -0.49999988f : 0.5f;
    auto const inset = static_cast<std::int32_t>(doubled + rounding);
    insets.top = inset;
    insets.left = inset;
    insets.bottom = inset;
    list->set_item_insets(&insets);
    auto const selected = selection->*selected_field;
    auto* material = materials.data();
    auto* const last = material + materials.size();
    auto matched = static_cast<std::uint32_t>(selected);
    auto found = NO_MATCH;
    if (selected == UINT8_MAX && material != last) {
        matched = material->index;
    }
    if (material != last) {
        auto const image_width = static_cast<std::int32_t>(scale * 42.0f);
        auto const image_width_scale = static_cast<float>(image_width);
        for (std::int32_t position = 0; material != last; ++material, ++position) {
            if (material->index == matched) {
                found = position;
            }
            auto list_item = engine::gui::ListItem::create_with_text(&material->surface.display_name);
            if (!material->surface.preview_path.text.empty()) {
                auto bitmap = engine::load_bitmap(job, material->surface.preview_path);
                if (bitmap.get() != nullptr) {
                    auto const aspect = static_cast<float>(bitmap->size.height) / static_cast<float>(bitmap->size.width);
                    engine::BitmapSize const requested = {.width = image_width, .height = static_cast<std::int32_t>(aspect * image_width_scale)};
                    bitmap->resize(requested, true, true);
                    engine::IntrusivePointer<engine::gui::DirectImageProxy> const proxy{new engine::gui::DirectImageProxy(bitmap.get())};
                    list_item->set_selected_image(proxy.get(), false);
                    list_item->set_image(proxy.get(), false);
                }
            }
            list->add_item(std::move(list_item), false);
        }
    }
    list->layout();
    if (selected == UINT8_MAX && found != NO_MATCH) {
        selection->select_texture(paths, found);
    }
    return found;
}
}

std::int32_t Paths::fill_path_texture_list(PathTextureSelection* selection, engine::gui::ListView* list) {
    return fill_material_list(this, selection, &PathTextureSelection::texture_index, path_materials, list);
}

std::int32_t Paths::fill_curb_style_list(PathTextureSelection* selection, engine::gui::ListView* list) {
    return fill_material_list(this, selection, &PathTextureSelection::curb_style, curb_materials, list);
}

namespace {
constexpr std::uint8_t UNRESOLVED_CURB_INDEX = 0;
}

std::uint8_t Paths::resolve_curb_material_index(std::uint8_t requested) const {
    if (curb_materials.size() > requested) {
        return curb_materials[requested].index;
    }
    return UNRESOLVED_CURB_INDEX;
}
}
