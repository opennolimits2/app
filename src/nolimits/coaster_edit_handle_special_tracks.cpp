#include "nolimits/coaster_edit_handles.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/edit_object_group.hpp"
#include "nolimits/edit_view_draw_options.hpp"
#include "nolimits/editor_handle_meshes.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_connection.hpp"
#include "nolimits/special_track_pick_object.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t GROUP_INITIAL_LAYERS = 0x10;
constexpr std::uint32_t HANDLE_LAYERS = 0x80;
constexpr std::uint32_t ARROW_LAYERS = 0x40;
constexpr bool scale_origin_view_mode = true;
constexpr std::int32_t GROUP_OBJECT_COUNT = 2;
constexpr std::int32_t GLOBAL_FIRST_INDEX = 0;
constexpr std::int32_t GLOBAL_END_INDEX = 1;
constexpr std::int32_t LOCAL_FIRST_INDEX = 1;
constexpr std::int32_t LOCAL_END_INDEX = 2;
enum class SpecialTrackHandle {
    move_all_global = 1,
    move_global_x = 2,
    move_global_y = 3,
    move_global_z = 4,
    move_all_local = 5,
    move_local_x = 6,
    move_local_y = 7,
    move_local_z = 8,
    rotate_global_x = 9,
    rotate_global_y = 10,
    rotate_global_z = 11,
    rotate_local_x = 12,
    rotate_local_y = 13,
    rotate_local_z = 14,
    arrow_forward = 15,
    arrow_backward = 16,
};

constexpr std::uint64_t handle_bit(SpecialTrackHandle handle) {
    return std::uint64_t{1} << static_cast<std::uint64_t>(handle);
}

constexpr std::uint64_t GLOBAL_X_MARKER_LIMIT = 5;
constexpr std::uint64_t global_x_marker_mask =
    handle_bit(SpecialTrackHandle::move_all_global) | handle_bit(SpecialTrackHandle::move_global_x) | handle_bit(SpecialTrackHandle::move_all_local);
constexpr std::uint64_t global_y_marker_mask =
    handle_bit(SpecialTrackHandle::move_all_global) | handle_bit(SpecialTrackHandle::move_global_y) | handle_bit(SpecialTrackHandle::move_all_local);
constexpr std::uint64_t global_z_marker_mask =
    handle_bit(SpecialTrackHandle::move_all_global) | handle_bit(SpecialTrackHandle::move_global_z) | handle_bit(SpecialTrackHandle::move_all_local);
constexpr std::uint64_t LOCAL_X_MARKER_LIMIT = 6;
constexpr std::uint64_t local_x_marker_mask =
    handle_bit(SpecialTrackHandle::move_all_global) | handle_bit(SpecialTrackHandle::move_all_local) | handle_bit(SpecialTrackHandle::move_local_x);
constexpr std::uint64_t LOCAL_Y_MARKER_LIMIT = 7;
constexpr std::uint64_t local_y_marker_mask =
    handle_bit(SpecialTrackHandle::move_all_global) | handle_bit(SpecialTrackHandle::move_all_local) | handle_bit(SpecialTrackHandle::move_local_y);
constexpr std::uint64_t LOCAL_Z_MARKER_LIMIT = 8;
constexpr std::uint64_t local_z_marker_mask =
    handle_bit(SpecialTrackHandle::move_all_global) | handle_bit(SpecialTrackHandle::move_all_local) | handle_bit(SpecialTrackHandle::move_local_z);
constexpr auto ARROW_SCALE = 0.14f;
constexpr auto ARROW_SHIFT = 0.5f;

using Point = engine::Vector3<float>;
using Frame = engine::Matrix4x3rm<float>;
using DoubleFrame = engine::Matrix4x3rm<double>;

bool marker_equals(EditHandleContext const& context, SpecialTrackPickObject* pick, SpecialTrackHandle marker) {
    return context.marker == static_cast<std::int64_t>(marker) && context.is_hovered_handle(pick);
}

void add_move_all_handle(EditHandleContext const& context, EditObjectGroup& group, SpecialTrackPickObject* pick, Frame const& frame,
                         SpecialTrackHandle handle, bool highlighted) {
    group.bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(handle), true, false, false);
    auto const selected = handle_pick_selected(pick, static_cast<std::uint64_t>(handle));
    auto* const mesh = (selected || highlighted) ? context.gizmo_meshes->move_all_selected.mesh.get() : context.gizmo_meshes->move_all.mesh.get();
    group.add_mesh(1.0f, mesh, &frame);
    group.clear_blend_state();
}

void add_gizmo_handle(EditObjectGroup& group, SpecialTrackPickObject* pick, SpecialTrackHandle handle, EditorGizmoMesh const& normal,
                      EditorGizmoMesh const& highlighted, bool is_highlighted, Frame const& frame) {
    group.bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(handle), true, false, false);
    group.add_mesh(1.0f, is_highlighted ? highlighted.mesh.get() : normal.mesh.get(), &frame);
}
}

template <typename ConnectionFrameAt, typename PickIndexAt, typename MarkerMesh>
void EditHandleContext::add_connection_markers(NLSpecialTrack* track, SpecialTrackPickObject* pick, std::vector<SpecialTrackConnection> const& connections,
                                               ConnectionFrameAt connection_frame_at, PickIndexAt pick_index_at, MarkerMesh marker_mesh) const {
    auto const count = static_cast<std::int32_t>(connections.size());
    if (count < 1) {
        return;
    }
    for (std::size_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        ASSERT_VECTOR_INDEX(index, connections.size());
        if (!connections[index].special_lane) {
            continue;
        }
        DoubleFrame connection_frame;
        connection_frame_at(track, static_cast<std::int32_t>(index), connection_frame);
        Frame frame;
        engine::convert<float, double>(connection_frame, frame);
        auto const pick_index = pick_index_at(pick, static_cast<std::int32_t>(index));
        edit_object->bind_pick(handle_pick_entity(pick), pick_index, true, false, false);
        auto const origin = engine::to_translation(frame);
        edit_object->set_scale_origin(&origin, static_cast<std::uint32_t>(pixel_22), scale_origin_view_mode);
        ASSERT_VECTOR_INDEX(index, connections.size());
        auto const selected = connections[index].connection_selected;
        auto const hovered = is_hovered_handle(pick) && static_cast<std::uint64_t>(pick_index) == static_cast<std::uint64_t>(marker);
        edit_object->add_mesh(1.0f, marker_mesh(selected, hovered), &frame);
    }
}

void EditHandleContext::add_body_arrows(SpecialTrackPickObject* pick, Frame const& placed_frame) const {
    auto scaled_arrow = [&](Frame& frame) {
        for (auto& row : frame.rows) {
            row[0] = row[0] * ARROW_SCALE;
            row[1] = row[1] * ARROW_SCALE;
            row[2] = row[2] * ARROW_SCALE;
        }
    };
    edit_object->render_layers = ARROW_LAYERS;
    Frame forward = placed_frame;
    forward.translate_locally(ARROW_SHIFT, 0.0f, 0.0f);
    scaled_arrow(forward);
    edit_object->bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(SpecialTrackHandle::arrow_forward), true, false, false);
    edit_object->add_mesh(1.0f, marker_equals(*this, pick, SpecialTrackHandle::arrow_forward) ? editor_arrow_mesh_lime(job) : editor_arrow_mesh_green(job),
                          &forward);
    Frame backward = placed_frame;
    backward.rotate_locally_around_y(engine::radians(180.0f));
    backward.translate_locally(ARROW_SHIFT, 0.0f, 0.0f);
    scaled_arrow(backward);
    edit_object->bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(SpecialTrackHandle::arrow_backward), true, false, false);
    edit_object->add_mesh(1.0f, marker_equals(*this, pick, SpecialTrackHandle::arrow_backward) ? editor_arrow_mesh_lime(job) : editor_arrow_mesh_green(job),
                          &backward);
    edit_object->clear_handle_pick();
}

void EditHandleContext::add_special_track(NLSpecialTrack* track) const {
    auto const& meshes = *gizmo_meshes;
    auto* const pick = track->pick_object.get();
    EditObjectGroup group;
    group.objects[0] = global_object;
    group.objects[1] = local_object;
    global_object->variant_mask = static_cast<std::uint32_t>(EditHandleFrame::global);
    local_object->variant_mask = static_cast<std::uint32_t>(EditHandleFrame::local);
    global_object->render_layers = GROUP_INITIAL_LAYERS;
    local_object->render_layers = GROUP_INITIAL_LAYERS;
    group.count = GROUP_OBJECT_COUNT;
    group.first_index = 0;
    group.end_index = GROUP_OBJECT_COUNT;
    edit_object->clear_handle_pick();
    edit_object->render_layers = HANDLE_LAYERS;
    add_connection_markers(track, pick, track->previous_connections, [](NLSpecialTrack* owner, std::int32_t index, DoubleFrame& out) { owner->previous_connection_frame(index, out); }, [](SpecialTrackPickObject* owner, std::int32_t index) { return owner->previous_connection_pick_index(index); }, [&](bool selected, bool hovered) {
            if (selected) {
                return editor_socket_mesh_white(job);
            }
            return hovered ? editor_socket_mesh_pale_blue(job) : editor_socket_mesh_blue(job);
        });
    add_connection_markers(track, pick, track->next_connections, [](NLSpecialTrack* owner, std::int32_t index, DoubleFrame& out) { owner->next_connection_frame(index, out); }, [](SpecialTrackPickObject* owner, std::int32_t index) { return owner->next_connection_pick_index(index); }, [&](bool selected, bool hovered) {
            if (selected) {
                return editor_plug_mesh_white(job);
            }
            return hovered ? editor_plug_mesh_pale_blue(job) : editor_plug_mesh_blue(job);
        });
    Frame placed_frame;
    engine::convert<float, double>(track->placement_frame, placed_frame);
    auto const placed_origin = engine::to_translation(placed_frame);
    edit_object->set_scale_origin(&placed_origin, static_cast<std::uint32_t>(pixel_50), scale_origin_view_mode);
    edit_object->render_layers = HANDLE_LAYERS;
    global_object->render_layers = HANDLE_LAYERS;
    local_object->render_layers = HANDLE_LAYERS;
    Frame world_frame = {.rows = {{{1.0f, 0.0f, 0.0f, placed_origin.x}, {0.0f, 1.0f, 0.0f, placed_origin.y}, {0.0f, 0.0f, 1.0f, placed_origin.z}}}};
    group.first_index = GLOBAL_FIRST_INDEX;
    group.end_index = GLOBAL_END_INDEX;
    group.set_scale_origin(&placed_origin, static_cast<std::uint32_t>(pixel_50), scale_origin_view_mode);
    auto const move_all_global_highlighted = (marker == static_cast<std::int64_t>(SpecialTrackHandle::move_all_global) ||
                                              marker == static_cast<std::int64_t>(SpecialTrackHandle::move_all_local)) &&
                                             is_hovered_handle(pick);
    add_move_all_handle(*this, group, pick, world_frame, SpecialTrackHandle::move_all_global, move_all_global_highlighted);
    group.first_index = LOCAL_FIRST_INDEX;
    group.end_index = LOCAL_END_INDEX;
    group.set_scale_origin(&placed_origin, static_cast<std::uint32_t>(pixel_50), scale_origin_view_mode);
    add_move_all_handle(*this, group, pick, world_frame, SpecialTrackHandle::move_all_local, move_all_global_highlighted);
    group.first_index = 0;
    group.end_index = group.count;
    if (!track->locked && selected_value == 1 && handle_pick_selected(pick, 0)) {
        group.set_scale_origin(&placed_origin, static_cast<std::uint32_t>(pixel_50), 0);
        for (std::int32_t index = group.first_index; index < group.end_index; ++index) {
            group.objects[static_cast<std::size_t>(index)]->clear_blend_marker(true);
        }
        group.first_index = GLOBAL_FIRST_INDEX;
        group.end_index = GLOBAL_END_INDEX;
        add_gizmo_handle(group, pick, SpecialTrackHandle::move_global_x, meshes.move_x, meshes.move_x_selected,
                         marker_highlights(pick, GLOBAL_X_MARKER_LIMIT, global_x_marker_mask), world_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::move_global_y, meshes.move_y, meshes.move_y_selected,
                         marker_highlights(pick, GLOBAL_X_MARKER_LIMIT, global_y_marker_mask), world_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::move_global_z, meshes.move_z, meshes.move_z_selected,
                         marker_highlights(pick, GLOBAL_X_MARKER_LIMIT, global_z_marker_mask), world_frame);
        group.first_index = LOCAL_FIRST_INDEX;
        group.end_index = LOCAL_END_INDEX;
        add_gizmo_handle(group, pick, SpecialTrackHandle::move_local_x, meshes.move_x, meshes.move_x_selected,
                         marker_highlights(pick, LOCAL_X_MARKER_LIMIT, local_x_marker_mask), placed_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::move_local_y, meshes.move_y, meshes.move_y_selected,
                         marker_highlights(pick, LOCAL_Y_MARKER_LIMIT, local_y_marker_mask), placed_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::move_local_z, meshes.move_z, meshes.move_z_selected,
                         marker_highlights(pick, LOCAL_Z_MARKER_LIMIT, local_z_marker_mask), placed_frame);
        group.first_index = GLOBAL_FIRST_INDEX;
        group.end_index = GLOBAL_END_INDEX;
        world_frame.set_rotation_around_y(static_cast<float>(track->placement_rotation.y));
        world_frame.rotate_locally_around_x(static_cast<float>(track->placement_rotation.x));
        world_frame.rows[0][3] = placed_frame.rows[0][3] + world_frame.rows[0][3];
        world_frame.rows[1][3] = placed_frame.rows[1][3] + world_frame.rows[1][3];
        world_frame.rows[2][3] = placed_frame.rows[2][3] + world_frame.rows[2][3];
        add_gizmo_handle(group, pick, SpecialTrackHandle::rotate_global_x, meshes.rotate_x, meshes.rotate_x_selected, marker_equals(*this, pick, SpecialTrackHandle::rotate_global_x),
                         world_frame);
        world_frame.set_rotation_around_y(static_cast<float>(track->placement_rotation.y));
        world_frame.rows[0][3] = placed_frame.rows[0][3] + world_frame.rows[0][3];
        world_frame.rows[1][3] = placed_frame.rows[1][3] + world_frame.rows[1][3];
        world_frame.rows[2][3] = placed_frame.rows[2][3] + world_frame.rows[2][3];
        add_gizmo_handle(group, pick, SpecialTrackHandle::rotate_global_y, meshes.rotate_y, meshes.rotate_y_selected, marker_equals(*this, pick, SpecialTrackHandle::rotate_global_y),
                         world_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::rotate_global_z, meshes.rotate_z, meshes.rotate_z_selected, marker_equals(*this, pick, SpecialTrackHandle::rotate_global_z),
                         placed_frame);
        group.first_index = LOCAL_FIRST_INDEX;
        group.end_index = LOCAL_END_INDEX;
        engine::convert<float, double>(track->placement_frame, world_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::rotate_local_x, meshes.rotate_x, meshes.rotate_x_selected, marker_equals(*this, pick, SpecialTrackHandle::rotate_local_x),
                         world_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::rotate_local_y, meshes.rotate_y, meshes.rotate_y_selected, marker_equals(*this, pick, SpecialTrackHandle::rotate_local_y),
                         world_frame);
        add_gizmo_handle(group, pick, SpecialTrackHandle::rotate_local_z, meshes.rotate_z, meshes.rotate_z_selected, marker_equals(*this, pick, SpecialTrackHandle::rotate_local_z),
                         placed_frame);
        group.first_index = 0;
        group.end_index = group.count;
        if (group.count >= 1) {
            for (std::int32_t index = 0; index < group.count; ++index) {
                group.objects[static_cast<std::size_t>(index)]->clear_blend_marker(false);
            }
            group.clear_blend_state();
        }
    }
    add_body_arrows(pick, placed_frame);
    edit_object->clear_handle_pick();
}

}
