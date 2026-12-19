#include "nolimits/edit_object.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/graph_tools.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shader_program.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_edit_handles.hpp"
#include "nolimits/park.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/registered_object.hpp"
#include "nolimits/support_template.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace nolimits {

namespace {

constexpr auto edit_object_program_options = engine::ShaderProgramOption::non_solid | engine::ShaderProgramOption::no_shadow_receive |
                                             engine::ShaderProgramOption::linear_shading;

void unregister_draw_object(EditObjectDrawObject* object) {
    if (!object->registered) {
        return;
    }
    if (object->registry_type == EditObjectRegistryType::ordered) {
        release_ordered_registered_object(object);
    } else if (object->registry_type == EditObjectRegistryType::unordered) {
        release_unordered_registered_object(object);
    } else if (object->registry_type == EditObjectRegistryType::octree) {
        object->remove_from_octree();
    }
    object->registered = false;
}

}

void EditObject::release_draw_objects(bool recycle) {
    if (!recycle) {
        for (auto& object : draw_objects) {
            unregister_draw_object(object.get());
            object.reset();
        }
        draw_objects.clear();
        return;
    }
    for (auto& object : draw_objects) {
        unregister_draw_object(object.get());
        recycled_draw_objects.push_back(std::move(object));
    }
    draw_objects.clear();
}

void EditObject::reset() {
    release_draw_objects(true);
    draw_state.color = 0xff000000;
    draw_state.scale_origin[2] = 0.0f;
    draw_state.pixel_size = 0;
    draw_state.scale_origin[0] = 0.0f;
    draw_state.scale_origin[1] = 0.0f;
    draw_state.view_mode = false;
    draw_state.light_direction[0] = 0.0f;
    draw_state.light_direction[1] = 1.0f;
    draw_state.light_direction[2] = 0.0f;
    ordered_registry_pending = false;
    new_draw_object_pending = false;
    draw_state.light_colors = {0xffffffff, 0xffffffff, 0xff7f7f7f};
    render_layers = 0x10;
    pick.depth_offset = 0.0f;
    current_draw_object = nullptr;
    pick_object = nullptr;
    pick.distance = 0.0;
    pick.index = -1;
    pick.picks_object = false;
    pick.pick_disabled = true;
    draw_states.clear();
    draw_state_count = 0;
    draw_state_index = -1;
    variant_mask = 0xffffffff;
}

void EditObject::set_color(std::uint32_t new_color) {
    if (draw_state.color == new_color) {
        return;
    }
    draw_state.color = new_color;
    draw_state_index = -1;
}

void EditObject::set_light(engine::Vector3<float> const* direction, std::uint32_t diffuse_color, std::uint32_t specular_color,
                             std::uint32_t ambient_color) {
    draw_state.light_direction = {direction->x, direction->y, direction->z};
    draw_state.light_colors = {diffuse_color, specular_color, ambient_color};
    draw_state_index = -1;
}

void EditObject::finish() {
    current_draw_object = nullptr;
    draw_state_index = -1;
    for (auto remaining = draw_objects.size(); remaining != 0; --remaining) {
        auto* const object = draw_objects[remaining - 1].get();
        object->recompute_local_bounds();
        if (!object->registered) {
            if (object->registry_type == EditObjectRegistryType::ordered) {
                ordered_object_registry().push_back(engine::IntrusivePointer<EditObjectDrawObject>::retained(object));
            } else if (object->registry_type == EditObjectRegistryType::unordered) {
                unordered_object_registry().push_back(engine::IntrusivePointer<EditObjectDrawObject>::retained(object));
            } else if (object->registry_type == EditObjectRegistryType::octree) {
                object->add_to_octree();
            }
            object->registered = true;
        }
    }
    recycled_draw_objects.clear();
}

EditObject::~EditObject() {
    release_draw_objects(false);
    recycled_draw_objects.clear();
}

void EditObject::clear_blend_state() {
    if (draw_state.pixel_size == 0) {
        return;
    }
    draw_state.pixel_size = 0;
    draw_state.view_mode = false;
    draw_state_index = -1;
    current_draw_object = nullptr;
}

void EditObject::clear_handle_pick() {
    bind_pick(nullptr, 0, false, true, false);
    pick.distance = 0.0;
    pick.depth_offset = 0.0f;
    new_draw_object_pending = false;
}

void EditObject::clear_blend_marker(bool value) {
    ordered_registry_pending = value;
    current_draw_object = nullptr;
}

void EditObject::store_distance(double distance) {
    pick.distance = distance;
}

EditObject::EditObject() {
    pick.depth_offset = 0.0f;
    draw_state_count = 0;
    pick.distance = 0.0;
    pick.index = -1;
    pick.picks_object = false;
    pick.pick_disabled = true;
    ordered_registry_pending = false;
    new_draw_object_pending = false;
    draw_state.scale_origin = {};
    draw_state.pixel_size = 0;
    draw_state.view_mode = false;
    render_layers = 0x10;
    variant_mask = 0xffffffff;
    current_draw_object = nullptr;
    pick_object = nullptr;
    auto& rows = frame.rows;
    rows[0][0] = 1.0f;
    rows[0][1] = 0;
    rows[0][2] = 0;
    rows[0][3] = 0;
    rows[1][0] = 0;
    rows[1][1] = 1.0f;
    rows[1][2] = 0;
    rows[1][3] = 0;
    rows[2][0] = 0;
    rows[2][1] = 0;
    rows[2][2] = 1.0f;
    rows[2][3] = 0;
    shared_shader = edit_object_shared_shader.lock();
    if (shared_shader != nullptr) {
        return;
    }
    shared_shader = std::make_shared<EditObjectSharedShader>();
    edit_object_shared_shader = shared_shader;
    engine::JobState job;
    auto const material = engine::Material::create();
    auto program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->options |= edit_object_program_options;
    program->set_color_from_vertex();
    program->set_alpha_from_vertex();
    material->set_shader_program(program);
    engine::FilePath const directory;
    auto shader_flags = engine::ShaderFlag::screen_space;
    shared_shader->shader = engine::create_material_shader(job, material.get(), directory, nullptr, &shader_flags, 0);
}

void EditObject::bind_marker(void* object) {
    bind_pick(handle_pick_entity(object), 0, true, false, false);
}

void EditObject::dispatch_beam_polyline(BeamEndPositions shape, std::array<engine::Vector3<float>, 4>& points) {
    if (shape == BeamEndPositions::none) {
        add_line(&points[1], &points[2]);
    } else if (shape == BeamEndPositions::leading_point) {
        add_polyline(3, &points[0]);
    } else if (shape == BeamEndPositions::trailing_point) {
        add_polyline(3, &points[1]);
    } else if (shape == (BeamEndPositions::leading_point | BeamEndPositions::trailing_point)) {
        add_polyline(4, &points[0]);
    }
}

void EditObject::draw_support_beam(SupportBeam const* beam, SupportBeamFrames* frames) {
    std::array<engine::Vector3<float>, 4> points = {};
    dispatch_beam_polyline(beam->end_positions(points[1], points[2], frames, &points[0], &points[3]), points);
}

namespace {
constexpr std::int32_t MAXIMUM_DRAW_STATE_COUNT = 0x7ffffffe;

constexpr std::int32_t FORCED_NEW_DRAW_STATE_INDEX = -2;

constexpr float BRACKET_FRACTION = 0.2f;

constexpr float HALF_EXTENT_FACTOR = 0.5f;
}

void EditObject::bind_pick(engine::Entity* new_pick_object, std::int64_t index, bool picks_object, bool pick_disabled, bool marks_dirty) {
    pick.index = index;
    pick.picks_object = picks_object;
    pick.pick_disabled = pick_disabled;
    if (pick_object == new_pick_object) {
        return;
    }
    current_draw_object = nullptr;
    pick_object = new_pick_object;
    if (marks_dirty) {
        new_draw_object_pending = true;
    }
}

std::int32_t EditObject::draw_state_slot(bool forces_new) {
    if (!forces_new) {
        for (auto state = draw_states.begin(); state != draw_states.end(); ++state) {
            if (state->matches(draw_state)) {
                return static_cast<std::int32_t>(state - draw_states.begin());
            }
        }
    }
    auto const slot = draw_state_count;
    draw_state_count = slot + 1;
    ASSERT(slot < MAXIMUM_DRAW_STATE_COUNT);
    draw_states.push_back(draw_state);
    return slot;
}

void EditObject::set_frame(engine::Matrix4x3rm<float> const& new_frame) {
    frame = new_frame;
    for (auto const& draw_object : draw_objects) {
        draw_object->frame = new_frame;
        draw_object->frame_is_identity = new_frame.is_identity();
        draw_object->apply_frame();
    }
}

EditObjectDrawObject* EditObject::new_draw_object() {
    auto registry_type = EditObjectRegistryType::ordered;
    if (!ordered_registry_pending) {
        registry_type = draw_state.pixel_size != 0 ? EditObjectRegistryType::unordered : EditObjectRegistryType::octree;
    }
    if (!new_draw_object_pending) {
        for (auto const& candidate : draw_objects) {
            if (candidate->registry_type == registry_type && candidate->pick_object == pick_object) {
                return candidate.get();
            }
        }
    } else {
        new_draw_object_pending = false;
    }
    if (!recycled_draw_objects.empty()) {
        auto* const reused = recycled_draw_objects.back().get();
        auto* const picked = pick_object;
        reused->reset();
        reused->registry_type = registry_type;
        reused->pick_object = picked;
        reused->frame = frame;
        reused->frame_is_identity = frame.is_identity();
        reused->apply_frame();
        draw_objects.push_back(std::move(recycled_draw_objects.back()));
        recycled_draw_objects.pop_back();
        return reused;
    }
    auto* const created = new EditObjectDrawObject(this, registry_type, pick_object);
    draw_objects.push_back(engine::IntrusivePointer<EditObjectDrawObject>(created));
    created->frame = frame;
    created->frame_is_identity = frame.is_identity();
    created->apply_frame();
    return created;
}

void EditObject::add_line(engine::Vector3<float> const* from, engine::Vector3<float> const* to) {
    auto* draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    auto slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    draw_object->add_segment(&pick, from, to, render_layers, variant_mask, slot, draw_state.pixel_size != 0);
}

void EditObject::add_polyline(std::int32_t count, engine::Vector3<float> const* points) {
    auto* draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    auto slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    draw_object->add_polyline_segments(&pick, count, points, render_layers, variant_mask, slot, draw_state.pixel_size != 0);
}

void EditObject::add_triangle(engine::Vector3<float> const* first, engine::Vector3<float> const* second, engine::Vector3<float> const* third) {
    auto const color = draw_state.color;
    auto* draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    auto slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    draw_object->add_triangle(&pick, first, color, second, color, third, color, render_layers, variant_mask, slot, draw_state.pixel_size != 0);
}

void EditObject::add_colored_triangle(engine::Vector3<float> const* first, std::uint32_t first_color, engine::Vector3<float> const* second,
                                        std::uint32_t second_color, engine::Vector3<float> const* third, std::uint32_t third_color) {
    auto* draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    auto slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    draw_object->add_triangle(&pick, first, first_color, second, second_color, third, third_color, render_layers, variant_mask, slot,
                              draw_state.pixel_size != 0);
}

void EditObject::add_quad(engine::Vector3<float> const* first, engine::Vector3<float> const* second, engine::Vector3<float> const* third,
                            engine::Vector3<float> const* fourth) {
    auto* draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    auto slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    draw_object->add_quad_triangles(&pick, first, second, third, fourth, draw_state.color, render_layers, variant_mask, slot,
                                    draw_state.pixel_size != 0);
}

void EditObject::set_scale_origin(engine::Vector3<float> const* origin, std::uint32_t pixel_size, bool new_view_mode) {
    if (draw_state.pixel_size != pixel_size) {
        auto const becomes_scaled = pixel_size != 0;
        auto const was_unscaled = draw_state.pixel_size == 0;
        if (becomes_scaled == was_unscaled) {
            current_draw_object = nullptr;
        }
        draw_state.pixel_size = pixel_size;
        draw_state_index = -1;
    }
    if (draw_state.view_mode != new_view_mode) {
        draw_state.view_mode = new_view_mode;
        draw_state_index = -1;
    }
    if (origin->x != draw_state.scale_origin[0] || origin->y != draw_state.scale_origin[1] || origin->z != draw_state.scale_origin[2]) {
        draw_state.scale_origin = {origin->x, origin->y, origin->z};
        draw_state_index = FORCED_NEW_DRAW_STATE_INDEX;
    }
}

void EditObject::add_box_faces(engine::Matrix4x3rm<float> const* matrix, std::uint32_t color, bool positive_y_face, bool positive_x_face,
                                 bool negative_y_face, bool negative_x_face, float size_x, float size_y, float size_z, float center_x,
                                 float center_y, float center_z) {
    auto const half_x = size_x * HALF_EXTENT_FACTOR;
    auto const half_y = size_y * HALF_EXTENT_FACTOR;
    auto const half_z = size_z * HALF_EXTENT_FACTOR;
    auto const minimum_x = center_x - half_x;
    auto const maximum_x = half_x + center_x;
    auto const minimum_y = center_y - half_y;
    auto const maximum_y = half_y + center_y;
    auto const minimum_z = center_z - half_z;
    auto const maximum_z = half_z + center_z;
    std::array<engine::Vector3<float>, 8> corners;
    auto const transform = [&](std::size_t index, engine::Vector3<float> const& point) {
        engine::transform_point_matrix4x3rm_dispatched(*matrix, point, corners[index]);
    };
    transform(0, {.x = minimum_x, .y = maximum_y, .z = maximum_z});
    transform(1, {.x = minimum_x, .y = maximum_y, .z = minimum_z});
    transform(2, {.x = maximum_x, .y = maximum_y, .z = minimum_z});
    transform(3, {.x = maximum_x, .y = maximum_y, .z = maximum_z});
    transform(4, {.x = minimum_x, .y = minimum_y, .z = maximum_z});
    transform(5, {.x = minimum_x, .y = minimum_y, .z = minimum_z});
    transform(6, {.x = maximum_x, .y = minimum_y, .z = minimum_z});
    transform(7, {.x = maximum_x, .y = minimum_y, .z = maximum_z});
    engine::Vector3<float> normal;
    auto const add_face = [&](std::size_t first, std::size_t second, std::size_t third, std::size_t fourth) {
        engine::triangle_normal(corners[first], corners[second], corners[third], normal);
        set_color(lit_edit_color(color, &normal));
        add_quad(&corners[first], &corners[second], &corners[third], &corners[fourth]);
    };
    if (positive_y_face) {
        add_face(0, 3, 2, 1);
    }
    if (negative_y_face) {
        add_face(4, 5, 6, 7);
    }
    add_face(0, 4, 7, 3);
    if (negative_x_face) {
        add_face(1, 5, 4, 0);
    }
    add_face(2, 6, 5, 1);
    if (positive_x_face) {
        add_face(3, 7, 6, 2);
    }
}

void EditObject::add_bracket_lines(float fraction, engine::Vector3<float> const* from, engine::Vector3<float> const* to) {
    auto const step_z = (to->z - from->z) * fraction;
    auto const step_x = (to->x - from->x) * fraction;
    auto const step_y = (to->y - from->y) * fraction;
    engine::Vector3<float> const near_from = {.x = from->x + step_x, .y = from->y + step_y, .z = from->z + step_z};
    auto* draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    auto slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    draw_object->add_segment(&pick, from, &near_from, render_layers, variant_mask, slot, draw_state.pixel_size != 0);
    engine::Vector3<float> const near_to = {.x = to->x - step_x, .y = to->y - step_y, .z = to->z - step_z};
    draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    draw_object->add_segment(&pick, to, &near_to, render_layers, variant_mask, slot, draw_state.pixel_size != 0);
}

void EditObject::add_mesh(float scale, EditObjectLevelOfDetailMesh* mesh, engine::Matrix4x3rm<float> const* matrix) {
    if (mesh == nullptr) {
        return;
    }
    auto* draw_object = current_draw_object;
    if (draw_object == nullptr) {
        draw_object = new_draw_object();
        current_draw_object = draw_object;
    }
    auto slot = draw_state_index;
    if (slot < 0) {
        slot = draw_state_slot(slot == FORCED_NEW_DRAW_STATE_INDEX);
        draw_state_index = slot;
    }
    auto const marks_blend = draw_state.pixel_size != 0;
    auto& entry = draw_object->mesh_entries.emplace_back();
    entry.mesh = engine::IntrusivePointer<EditObjectLevelOfDetailMesh>::retained(mesh);
    entry.pick = pick;
    entry.frame = *matrix;
    entry.render_layers = render_layers;
    entry.variant_mask = variant_mask;
    entry.draw_state_index = slot;
    entry.level_of_detail_scale = scale;
    auto const requested = draw_object->requested_render_layers;
    auto const combined = requested | render_layers;
    if (requested != combined) {
        draw_object->requested_render_layers = combined;
        draw_object->apply_render_layers();
    }
    if (marks_blend) {
        draw_object->blend_marker = true;
    }
    entry.bounds = mesh->bounds.transformed(entry.frame);
}

void EditObject::add_bounds_brackets(engine::OrientedBoundingBox const* bounds) {
    engine::GraphTools::CornerArray corners;
    bounds->compute_corners(corners);
    add_bracket_lines(BRACKET_FRACTION, &corners[0], &corners[1]);
    add_bracket_lines(BRACKET_FRACTION, &corners[0], &corners[2]);
    add_bracket_lines(BRACKET_FRACTION, &corners[0], &corners[4]);
    add_bracket_lines(BRACKET_FRACTION, &corners[2], &corners[3]);
    add_bracket_lines(BRACKET_FRACTION, &corners[2], &corners[6]);
    add_bracket_lines(BRACKET_FRACTION, &corners[4], &corners[6]);
    add_bracket_lines(BRACKET_FRACTION, &corners[4], &corners[5]);
    add_bracket_lines(BRACKET_FRACTION, &corners[1], &corners[3]);
    add_bracket_lines(BRACKET_FRACTION, &corners[1], &corners[5]);
    add_bracket_lines(BRACKET_FRACTION, &corners[3], &corners[7]);
    add_bracket_lines(BRACKET_FRACTION, &corners[6], &corners[7]);
    add_bracket_lines(BRACKET_FRACTION, &corners[5], &corners[7]);
}

bool EditObject::has_draw_content() const {
    for (auto const& object : draw_objects) {
        if (!object->segments.empty() || !object->triangles.empty() || !object->mesh_entries.empty()) {
            return true;
        }
    }
    return false;
}

void EditObject::add_path_arrow(Paths const* paths) {
    auto const extent = static_cast<float>(paths->first_selection_point.z);
    auto const anchor_x = extent + 0.0f;
    auto const angle = static_cast<float>(paths->selection_arc_angle);
    auto const direction_sine = std::sin(angle);
    auto const direction_cosine = std::cos(angle);
    auto const side_sine = std::sin(angle + engine::radians(90.0f));
    auto const side_cosine = std::cos(angle + engine::radians(90.0f));
    auto const side_x = side_sine * 0.2f;
    auto const side_z = side_cosine * -0.2f;
    auto const anchor_z = anchor_x + side_z;
    auto const position_x = static_cast<float>(paths->first_selection_point.x);
    auto const position_z = static_cast<float>(paths->first_selection_point.y);
    auto const base_x = position_x + 0.0f;
    auto const base_z = position_z + 0.1f;
    auto const tip_x = base_x + side_x;
    auto const tip_y = base_z + 0.0f;
    engine::Vector3<float> const first = {.x = tip_x, .y = tip_y, .z = anchor_z};
    auto const along_x = direction_sine * 100.0f;
    auto const along_z = direction_cosine * -100.0f;
    engine::Vector3<float> const second = {.x = along_x + tip_x, .y = tip_y, .z = along_z + anchor_z};
    auto const rear_x = base_x - side_x;
    auto const rear_z = anchor_x - side_z;
    engine::Vector3<float> const rear = {.x = rear_x, .y = base_z, .z = rear_z};
    engine::Vector3<float> const rear_end = {.x = along_x + rear_x, .y = tip_y, .z = along_z + rear_z};
    add_quad(&first, &second, &rear_end, &rear);
}
}
