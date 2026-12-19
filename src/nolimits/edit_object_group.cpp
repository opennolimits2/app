#include "nolimits/edit_object_group.hpp"

#include "engine/gui/gui.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_gizmo_library.hpp"
#include "nolimits/park.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace nolimits {

void EditObjectGroup::set_scale_origin(engine::Vector3<float> const* origin, std::uint32_t pixel_size, bool view_mode) const {
    for (std::int64_t index = first_index; index < end_index; ++index) {
        objects[static_cast<std::size_t>(index)]->set_scale_origin(origin, pixel_size, view_mode);
    }
}

void EditObjectGroup::bind_pick(engine::Entity* pick_object, std::int64_t pick_index, bool picks_object, bool pick_disabled,
                                bool marks_dirty) const {
    for (std::int64_t index = first_index; index < end_index; ++index) {
        objects[static_cast<std::size_t>(index)]->bind_pick(pick_object, pick_index, picks_object, pick_disabled, marks_dirty);
    }
}

void EditObjectGroup::add_mesh(float scale, EditObjectLevelOfDetailMesh* mesh, engine::Matrix4x3rm<float> const* matrix) const {
    for (std::int64_t index = first_index; index < end_index; ++index) {
        objects[static_cast<std::size_t>(index)]->add_mesh(scale, mesh, matrix);
    }
}

void EditObjectGroup::clear_blend_state() const {
    for (std::int64_t index = first_index; index < end_index; ++index) {
        objects[static_cast<std::size_t>(index)]->clear_blend_state();
    }
}

void EditObjectGroup::clear_pick() const {
    for (std::int64_t index = first_index; index < end_index; ++index) {
        auto* const object = objects[static_cast<std::size_t>(index)];
        object->bind_pick(nullptr, 0, false, true, false);
        object->pick.distance = 0.0;
        object->pick.depth_offset = 0.0f;
        object->new_draw_object_pending = false;
    }
}

namespace {
constexpr std::int64_t MOVE_ALL_HANDLE = -8;

constexpr std::int64_t MOVE_X_HANDLE = -7;

constexpr std::int64_t MOVE_Y_HANDLE = -6;

constexpr std::int64_t MOVE_Z_HANDLE = -5;

constexpr std::int64_t MOVE_ALL_FRAME_HANDLE = -12;

constexpr std::int64_t MOVE_X_FRAME_HANDLE = -11;

constexpr std::int64_t MOVE_Y_FRAME_HANDLE = -10;

constexpr std::int64_t MOVE_Z_FRAME_HANDLE = -9;

struct RotationMeshes {
    EditorGizmoMesh x;
    EditorGizmoMesh x_selected;
    EditorGizmoMesh y;
    EditorGizmoMesh y_selected;
    EditorGizmoMesh z;
    EditorGizmoMesh z_selected;
};

struct MoveMeshes {
    EditorGizmoMesh all;
    EditorGizmoMesh all_selected;
    EditorGizmoMesh x;
    EditorGizmoMesh x_selected;
    EditorGizmoMesh y;
    EditorGizmoMesh y_selected;
    EditorGizmoMesh z;
    EditorGizmoMesh z_selected;
};

EditObjectLevelOfDetailMesh* choose_mesh(bool hovered, EditorGizmoMesh const& plain, EditorGizmoMesh const& selected) {
    return hovered ? selected.mesh.get() : plain.mesh.get();
}
}

void EditObjectGroup::reset_draw_state() const {
    for (auto index = first_index; index < end_index; ++index) {
        auto* const object = objects[static_cast<std::size_t>(index)];
        object->ordered_registry_pending = false;
        object->current_draw_object = nullptr;
    }
}

void EditObjectGroup::prepare_draw_state() const {
    for (auto index = first_index; index < end_index; ++index) {
        auto* const object = objects[static_cast<std::size_t>(index)];
        object->ordered_registry_pending = true;
        object->current_draw_object = nullptr;
    }
}

void EditObjectGroup::add_rotation_ring(Editor const* editor, engine::Entity* entity, bool has_custom_frame, std::int64_t handle, std::int64_t frame_handle,
                                        EditorGizmoMesh const& plain, EditorGizmoMesh const& selected, engine::Matrix4x3rm<float> const& ring_frame,
                                        engine::Matrix4x3rm<float> const& custom_frame) {
    if (has_custom_frame) {
        first_index = 0;
        end_index = 1;
    }
    bind_pick(entity, handle, true, false, false);
    add_mesh(1.0f, choose_mesh(editor->handle_hovered(entity, {handle}), plain, selected), &ring_frame);
    if (!has_custom_frame) {
        return;
    }
    first_index = 1;
    end_index = 2;
    bind_pick(entity, frame_handle, true, false, false);
    add_mesh(1.0f, choose_mesh(editor->handle_hovered(entity, {frame_handle}), plain, selected), &custom_frame);
    first_index = 0;
    end_index = count;
}

void EditObjectGroup::add_move_handle(Editor const* editor, engine::Entity* entity, bool has_custom_frame, std::int64_t handle,
                                      std::initializer_list<std::int64_t> hovered_handles, std::int64_t frame_handle,
                                      std::initializer_list<std::int64_t> hovered_frame_handles, EditorGizmoMesh const& plain, EditorGizmoMesh const& selected,
                                      engine::Matrix4x3rm<float> const& world_frame, engine::Matrix4x3rm<float> const& custom_frame) {
    if (has_custom_frame) {
        first_index = 0;
        end_index = 1;
    }
    bind_pick(entity, handle, true, false, false);
    add_mesh(1.0f, choose_mesh(editor->handle_hovered(entity, hovered_handles), plain, selected), &world_frame);
    if (!has_custom_frame) {
        return;
    }
    first_index = 1;
    end_index = 2;
    bind_pick(entity, frame_handle, true, false, false);
    add_mesh(1.0f, choose_mesh(editor->handle_hovered(entity, hovered_frame_handles), plain, selected), &custom_frame);
    first_index = 0;
    end_index = count;
}

void EditObjectGroup::draw_rotation_rings(Editor* editor, engine::JobState* job, SceneObjectInstance* instance, bool has_custom_frame,
                                          engine::Matrix4x3rm<float> const& custom_frame, std::uint32_t pixel_size) {
    RotationMeshes const meshes = {
        .x = EditorGizmoLibrary::find_shared_mesh(job, "rotatex"),
        .x_selected = EditorGizmoLibrary::find_shared_mesh(job, "rotatex_sel"),
        .y = EditorGizmoLibrary::find_shared_mesh(job, "rotatey"),
        .y_selected = EditorGizmoLibrary::find_shared_mesh(job, "rotatey_sel"),
        .z = EditorGizmoLibrary::find_shared_mesh(job, "rotatez"),
        .z_selected = EditorGizmoLibrary::find_shared_mesh(job, "rotatez_sel"),
    };
    auto normalized_frame = instance->local_transform;
    auto const position = instance->gizmo_origin();
    normalized_frame.normalize_axes();
    if (meshes.x.mesh == nullptr || meshes.x_selected.mesh == nullptr || meshes.y.mesh == nullptr || meshes.y_selected.mesh == nullptr ||
        meshes.z.mesh == nullptr || meshes.z_selected.mesh == nullptr) {
        clear_pick();
        return;
    }
    prepare_draw_state();
    set_scale_origin(&position, pixel_size, false);
    auto const positioned_custom_frame = custom_frame.with_translation(position);
    auto* const entity = instance;
    auto const slope_adjusted = (instance->scene_object->data.flags & scene_object_flags::ADJUST_TERRAIN_SLOPE) != 0;
    engine::Matrix4x3rm<float> ring_frame;
    if (!slope_adjusted) {
        ring_frame.set_rotation_around_y(instance->rotation.y);
        ring_frame.rotate_locally_around_x(instance->rotation.x);
        ring_frame.rows[0][3] = position.x + ring_frame.rows[0][3];
        ring_frame.rows[1][3] = position.y + ring_frame.rows[1][3];
        ring_frame.rows[2][3] = position.z + ring_frame.rows[2][3];
        add_rotation_ring(editor, entity, has_custom_frame, -4, -15, meshes.x, meshes.x_selected, ring_frame, positioned_custom_frame);
    }
    ring_frame.set_rotation_around_y(engine::radians(instance->rotation.y));
    ring_frame.rows[0][3] = position.x + ring_frame.rows[0][3];
    ring_frame.rows[1][3] = position.y + ring_frame.rows[1][3];
    ring_frame.rows[2][3] = position.z + ring_frame.rows[2][3];
    add_rotation_ring(editor, entity, has_custom_frame, -3, -14, meshes.y, meshes.y_selected, ring_frame, positioned_custom_frame);
    if (!slope_adjusted) {
        ring_frame.set_rotation_around_y(instance->rotation.y);
        ring_frame.rotate_locally_around_x(instance->rotation.x);
        ring_frame.rotate_locally_around_z(instance->rotation.z);
        ring_frame.rows[0][3] = position.x + ring_frame.rows[0][3];
        ring_frame.rows[1][3] = position.y + ring_frame.rows[1][3];
        ring_frame.rows[2][3] = position.z + ring_frame.rows[2][3];
        add_rotation_ring(editor, entity, has_custom_frame, -2, -13, meshes.z, meshes.z_selected, ring_frame, positioned_custom_frame);
    }
    clear_blend_state();
    reset_draw_state();
    clear_pick();
}

void EditObjectGroup::draw_move_handles(Editor* editor, engine::JobState* job, engine::Entity* entity, SceneObjectInstance* first_selected,
                                        std::int32_t selected_count, bool has_custom_frame, engine::Matrix4x3rm<float> const& custom_frame,
                                        engine::Vector3<float> const& origin, std::uint32_t pixel_size) {
    engine::Matrix4x3rm<float> const world_frame = {.rows = {{{1.0f, 0.0f, 0.0f, origin.x}, {0.0f, 1.0f, 0.0f, origin.y}, {0.0f, 0.0f, 1.0f, origin.z}}}};
    auto const positioned_custom_frame = custom_frame.with_translation(origin);
    MoveMeshes const meshes = {
        .all = EditorGizmoLibrary::find_shared_mesh(job, "moveall"),
        .all_selected = EditorGizmoLibrary::find_shared_mesh(job, "moveall_sel"),
        .x = EditorGizmoLibrary::find_shared_mesh(job, "movex"),
        .x_selected = EditorGizmoLibrary::find_shared_mesh(job, "movex_sel"),
        .y = EditorGizmoLibrary::find_shared_mesh(job, "movey"),
        .y_selected = EditorGizmoLibrary::find_shared_mesh(job, "movey_sel"),
        .z = EditorGizmoLibrary::find_shared_mesh(job, "movez"),
        .z_selected = EditorGizmoLibrary::find_shared_mesh(job, "movez_sel"),
    };
    if (meshes.all.mesh == nullptr || meshes.all_selected.mesh == nullptr || meshes.x.mesh == nullptr || meshes.x_selected.mesh == nullptr ||
        meshes.y.mesh == nullptr || meshes.y_selected.mesh == nullptr || meshes.z.mesh == nullptr || meshes.z_selected.mesh == nullptr) {
        return;
    }
    prepare_draw_state();
    engine::Vector3<float> const scale_origin = {.x = world_frame.rows[0][3], .y = world_frame.rows[1][3], .z = world_frame.rows[2][3]};
    set_scale_origin(&scale_origin, pixel_size, false);
    add_move_handle(editor, entity, has_custom_frame, MOVE_ALL_HANDLE, {MOVE_ALL_HANDLE}, MOVE_ALL_FRAME_HANDLE, {MOVE_ALL_FRAME_HANDLE, MOVE_ALL_HANDLE}, meshes.all, meshes.all_selected, world_frame, world_frame);
    add_move_handle(editor, entity, has_custom_frame, MOVE_X_HANDLE, {MOVE_ALL_HANDLE, MOVE_X_HANDLE}, MOVE_X_FRAME_HANDLE,
                    {MOVE_ALL_FRAME_HANDLE, MOVE_X_FRAME_HANDLE, MOVE_ALL_HANDLE}, meshes.x, meshes.x_selected, world_frame, positioned_custom_frame);
    auto const placed_single = selected_count <= 1 && first_selected->is_placed();
    if (placed_single) {
        if (has_custom_frame) {
            first_index = 0;
            end_index = 1;
        }
    } else {
        add_move_handle(editor, entity, has_custom_frame, MOVE_Y_HANDLE, {MOVE_ALL_HANDLE, MOVE_Y_HANDLE}, MOVE_Y_FRAME_HANDLE,
                        {MOVE_ALL_FRAME_HANDLE, MOVE_Y_FRAME_HANDLE, MOVE_ALL_HANDLE}, meshes.y, meshes.y_selected, world_frame,
                        positioned_custom_frame);
    }
    add_move_handle(editor, entity, has_custom_frame, MOVE_Z_HANDLE, {MOVE_ALL_HANDLE, MOVE_Z_HANDLE}, MOVE_Z_FRAME_HANDLE,
                    {MOVE_ALL_FRAME_HANDLE, MOVE_Z_FRAME_HANDLE, MOVE_ALL_HANDLE}, meshes.z, meshes.z_selected, world_frame, positioned_custom_frame);
    clear_pick();
    clear_blend_state();
    reset_draw_state();
}
}
