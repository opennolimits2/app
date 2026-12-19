#pragma once

#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"
#include "nolimits/editor_gizmo_mesh.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/single_pick_index_pick_object.hpp"
#include "nolimits/spline_view_bit.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trace.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct Entity;
struct JobState;

}

namespace nolimits {

struct EditObjectGroup;
struct NLCoaster;
struct CustomTrack;
struct EditObject;
struct NLSpecialTrack;
struct SpecialTrackConnection;
struct SpecialTrackPickObject;
struct NLVertex;

struct EditHandleGizmoMeshes {
    EditorGizmoMesh move_all;
    EditorGizmoMesh move_all_selected;
    EditorGizmoMesh move_x;
    EditorGizmoMesh move_x_selected;
    EditorGizmoMesh move_y;
    EditorGizmoMesh move_y_selected;
    EditorGizmoMesh move_z;
    EditorGizmoMesh move_z_selected;
    EditorGizmoMesh rotate_x;
    EditorGizmoMesh rotate_x_selected;
    EditorGizmoMesh rotate_y;
    EditorGizmoMesh rotate_y_selected;
    EditorGizmoMesh rotate_z;
    EditorGizmoMesh rotate_z_selected;
};

struct EditHandleContext {
    NLCoaster* coaster;
    EditObjectGroup* objects;
    void const* hovered_pick_object;
    std::int64_t marker;
    SplineViewBit const* view_mask;
    std::uint64_t selected_value;
    engine::JobState* job;
    EditObject* edit_object;
    EditObject* global_object;
    EditObject* local_object;
    EditObjectLevelOfDetailMesh* disc_mesh_white;
    EditHandleGizmoMeshes const* gizmo_meshes;
    std::int32_t pixel_22;
    std::int32_t pixel_28;
    std::int32_t pixel_49;
    std::int32_t pixel_50;
    std::int32_t pixel_136;

    bool is_hovered_handle(void const* object) const {
        return object == hovered_pick_object;
    }
    bool hovered(void* object, std::int64_t index) const;
    void add_track_line(CustomTrack* track) const;
    void add_vertex_lines(CustomTrack* track) const;
    EditObjectLevelOfDetailMesh* vertex_mesh(CustomTrack* track, NLVertex* vertex, std::size_t index, bool selected, bool is_first, bool is_last) const;
    void add_vertex_markers(CustomTrack* track) const;
    void place_marker(CustomTrack* track, StepCoord coord, TrackTrace trace_index, std::uint32_t layers, void* marked_object,
                      engine::Matrix4x3rm<float>& frame) const;
    void add_roll_marker(CustomTrack* track, StepCoord coord, RollPoint* roll) const;
    void add_four_dimensional_marker(CustomTrack* track, StepCoord coord, NL4DParameterPoint* point) const;
    void add_trigger_marker(CustomTrack* track, StepCoord coord, TrackTriggerPoint* trigger) const;
    void add_support_marker(CustomTrack* track, StepCoord coord, SupportTrackPoint* support) const;
    void add_separator_marker(CustomTrack* track, StepCoord coord, SegmentSeparatorPoint* separator) const;
    void add_start_roll_marker(CustomTrack* track) const;
    template <typename ConnectionFrameAt, typename PickIndexAt, typename MarkerMesh>
    void add_connection_markers(NLSpecialTrack* track, SpecialTrackPickObject* pick, std::vector<SpecialTrackConnection> const& connections,
                                ConnectionFrameAt connection_frame_at, PickIndexAt pick_index_at, MarkerMesh marker_mesh) const;
    bool marker_highlights(SpecialTrackPickObject* pick, std::uint64_t limit, std::uint64_t mask) const;
    void add_body_arrows(SpecialTrackPickObject* pick, engine::Matrix4x3rm<float> const& placed_frame) const;
    void add_special_track(NLSpecialTrack* track) const;
    void add_free_node_balls(EditObjectLevelOfDetailMesh* ball_red, EditObjectLevelOfDetailMesh* ball_white, EditObjectLevelOfDetailMesh* ball_dark_red,
                             engine::Matrix4x3rm<float>& frame) const;
    void add_beam_lines() const;
    void add_footer_handles(EditObjectLevelOfDetailMesh* ball_white) const;
    void add_generated_footer_handles() const;
    void add_generated_beam_lines() const;
    void add_attachment_lines() const;
    void add_support_handles() const;
    void add_track_point_markers(CustomTrack* track) const;
    void add_custom_track_handles() const;

private:
    EditObjectLevelOfDetailMesh* support_marker_mesh(SupportTrackPoint* support, std::int32_t kind) const;
    EditObjectLevelOfDetailMesh* support_node_mesh(SupportTrackPoint* support) const;
    void add_support_node_balls(SupportTrackPoint* support, SupportRailConnector* connector) const;
    static void add_support_node_lines(EditObject* target, SupportTrackPoint* support, SupportRailConnector* connector);
};

inline engine::Entity* handle_pick_entity(void* object) {
    return static_cast<engine::Entity*>(object);
}

inline bool handle_pick_selected(void* object, std::uint64_t index) {
    return static_cast<TrackPoint*>(object)->pick_selected(index);
}

}
