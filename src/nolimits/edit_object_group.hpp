#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

namespace engine {
struct Entity;
struct JobState;
}

namespace nolimits {
struct EditObjectLevelOfDetailMesh;
struct EditorGizmoMesh;
struct EditObject;
struct Editor;
struct SceneObjectInstance;

inline constexpr std::int32_t EDIT_OBJECT_GROUP_CAPACITY = 16;

inline constexpr engine::Vector3<float> GROUP_LIGHT_DIRECTION = {.x = 0.0f,
                                                               .y = 0.76604444f,
                                                               .z = 0.64278764f};

struct EditObjectGroup {
    std::array<EditObject*, EDIT_OBJECT_GROUP_CAPACITY> objects;
    std::int32_t count = 0;
    std::int32_t first_index = 0;
    std::int32_t end_index = 0;

    void set_scale_origin(engine::Vector3<float> const* origin, std::uint32_t pixel_size, bool view_mode) const;
    void bind_pick(engine::Entity* pick_object, std::int64_t index, bool picks_object, bool pick_disabled, bool marks_dirty) const;
    void add_mesh(float scale, EditObjectLevelOfDetailMesh* mesh, engine::Matrix4x3rm<float> const* matrix) const;
    void clear_blend_state() const;
    void clear_pick() const;
    void add(EditObject* object) {
        if (count < EDIT_OBJECT_GROUP_CAPACITY) {
            objects[static_cast<std::size_t>(count)] = object;
            ++count;
        }
    }
    void reset_draw_state() const;
    void prepare_draw_state() const;
    void add_rotation_ring(Editor const* editor, engine::Entity* entity, bool has_custom_frame, std::int64_t handle, std::int64_t frame_handle,
                           EditorGizmoMesh const& plain, EditorGizmoMesh const& selected, engine::Matrix4x3rm<float> const& ring_frame,
                           engine::Matrix4x3rm<float> const& custom_frame);
    void add_move_handle(Editor const* editor, engine::Entity* entity, bool has_custom_frame, std::int64_t handle, std::initializer_list<std::int64_t> hovered_handles,
                         std::int64_t frame_handle, std::initializer_list<std::int64_t> hovered_frame_handles, EditorGizmoMesh const& plain,
                         EditorGizmoMesh const& selected, engine::Matrix4x3rm<float> const& world_frame, engine::Matrix4x3rm<float> const& custom_frame);
    void draw_rotation_rings(Editor* editor, engine::JobState* job, SceneObjectInstance* instance, bool has_custom_frame,
                             engine::Matrix4x3rm<float> const& custom_frame, std::uint32_t pixel_size);
    void draw_move_handles(Editor* editor, engine::JobState* job, engine::Entity* entity, SceneObjectInstance* first_selected, std::int32_t selected_count,
                           bool has_custom_frame, engine::Matrix4x3rm<float> const& custom_frame, engine::Vector3<float> const& origin, std::uint32_t pixel_size);
};
}
