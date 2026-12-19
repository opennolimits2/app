#include "nolimits/coaster_edit_handles.hpp"

#include "engine/allege.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/edit_object.hpp"
#include "nolimits/editor_handle_meshes.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/prefab_support_component.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/section_separator_point.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/special_track_pick_object.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_beam_nodes_pick_object.hpp"
#include "nolimits/support_beams_build.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t UNLIMITED_LAYERS = 0xffffffff;

constexpr std::uint32_t FOUR_DIMENSIONAL_MARKER_LAYERS = 0x400;

constexpr std::uint32_t SEPARATOR_MARKER_LAYERS = 0x200;

constexpr auto SUPPORT_NODE_SCALE = 0.3f;

constexpr bool scale_origin_view_mode = true;

using Point = engine::Vector3<float>;

using Frame = engine::Matrix4x3rm<float>;

Frame frame_at(CustomTrack* track, TrackTrace trace_index, StepCoord coord) {
    Frame frame;
    track->single_precision_frame_at(trace_index, true, &frame, coord);
    return frame;
}
}

EditObjectLevelOfDetailMesh* EditHandleContext::support_marker_mesh(SupportTrackPoint* support, std::int32_t kind) const {
    if (handle_pick_selected(support, 0)) {
        return editor_diamond_mesh_white(job);
    }
    if (is_hovered_handle(support)) {
        return kind == 1 ? editor_diamond_mesh_ochre(job) : editor_diamond_mesh_red(job);
    }
    return kind == 1 ? editor_diamond_mesh_brown(job) : editor_diamond_mesh_dark_red(job);
}

EditObjectLevelOfDetailMesh* EditHandleContext::support_node_mesh(SupportTrackPoint* support) const {
    if (handle_pick_selected(support, 0)) {
        return editor_ball_mesh_white(job);
    }
    if (is_hovered_handle(support)) {
        return editor_ball_mesh_ochre(job);
    }
    return editor_ball_mesh_brown(job);
}

void EditHandleContext::add_support_node_balls(SupportTrackPoint* support, SupportRailConnector* connector) const {
    Frame small_frame = {.rows = {{{SUPPORT_NODE_SCALE, 0.0f, 0.0f, 0.0f}, {0.0f, SUPPORT_NODE_SCALE, 0.0f, 0.0f}, {0.0f, 0.0f, SUPPORT_NODE_SCALE, 0.0f}}}};
    for (auto remaining = static_cast<std::int32_t>(connector->used_support_node_count); remaining >= 1; --remaining) {
        edit_object->bind_pick(handle_pick_entity(support), remaining, true, false, false);
        auto const position = connector->support_node(remaining - 1, true)->position(nullptr);
        small_frame.rows[0][3] = position.x;
        small_frame.rows[1][3] = position.y;
        small_frame.rows[2][3] = position.z;
        edit_object->set_scale_origin(&position, static_cast<std::uint32_t>(pixel_49), scale_origin_view_mode);
        edit_object->add_mesh(1.0f, support_node_mesh(support), &small_frame);
    }
}

void EditHandleContext::add_support_node_lines(EditObject* target, SupportTrackPoint* support, SupportRailConnector* connector) {
    for (auto remaining = static_cast<std::int32_t>(connector->used_support_node_count) + 1; remaining > 1; --remaining) {
        auto* const node = connector->support_node(remaining - 2, true);
        if (node->has_support_line) {
            auto const from = engine::narrowed(support->position);
            auto const to = node->position(nullptr);
            target->add_line(&from, &to);
        }
    }
}

void EditHandleContext::add_track_point_markers(CustomTrack* track) const {
    auto const count = static_cast<std::int32_t>(track->track_points.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* const point = track->track_point(index);
        auto const coord = track->step_coord_from_vertex_span_position(point->vertex_span_position);
        add_roll_marker(track, coord, point->as_roll_point());
        add_four_dimensional_marker(track, coord, point->as_four_dimensional_parameter_point());
        add_trigger_marker(track, coord, point->as_track_trigger_point());
        add_support_marker(track, coord, point->as_support_track_point());
        add_separator_marker(track, coord, point->as_separator_point());
    }
}

void EditHandleContext::add_custom_track_handles() const {
    for (auto iterator = coaster->custom_tracks.begin(); iterator != coaster->custom_tracks.end(); ++iterator) {
        auto* const track = iterator->get();
        if (has_flag(*view_mask, SplineViewBit::spline)) {
            add_track_line(track);
        }
        add_vertex_lines(track);
        add_vertex_markers(track);
        add_track_point_markers(track);
        add_start_roll_marker(track);
        edit_object->render_layers =UNLIMITED_LAYERS;
        edit_object->clear_handle_pick();
    }
}

void EditHandleContext::add_track_line(CustomTrack* track) const {
    edit_object->pick.depth_offset = 3.0f;
    auto const length = track->trace_length(TrackTrace::heartline);
    if (length > 0) {
        edit_object->render_layers =0x400000u;
        edit_object->bind_pick(handle_pick_entity(track->pick_object.get()), 0, false, false, false);
        edit_object->set_color(0xff00ffffu);
        auto const segments = segment_count(SegmentRounding::nearest, length, 0.5);
        auto frame = frame_at(track, TrackTrace::heartline, StepCoord{.value = 0.0});
        Point first = engine::to_translation(frame);
        Point second;
        for (std::int32_t index = 0; index < segments; ++index) {
            auto const distance = segment_boundary_position(index + 1, segments, length, length, 0.0, length);
            edit_object->pick.distance = distance;
            auto const coord = track->step_coord_from_distance(TrackTrace::heartline, distance, nullptr, nullptr);
            frame = frame_at(track, TrackTrace::heartline, coord);
            ((index % 2) == 0 ? second : first) = engine::to_translation(frame);
            edit_object->add_line(&first, &second);
        }
    }
    edit_object->clear_handle_pick();
}

void EditHandleContext::add_vertex_lines(CustomTrack* track) const {
    auto const count = static_cast<std::int32_t>(track->vertices.size());
    if (count <= 1) {
        return;
    }
    edit_object->clear_handle_pick();
    edit_object->render_layers =0x20u;
    edit_object->set_color(0xffffff00u);
    Point first = engine::narrowed(checked_vertex(track->vertices, 0)->position);
    Point second;
    for (std::size_t index = 1; index != static_cast<std::uint32_t>(count); ++index) {
        ((index % 2) == 1 ? second : first) = engine::narrowed(checked_vertex(track->vertices, index)->position);
        edit_object->add_line(&first, &second);
    }
    if (track->closed_circuit) {
        Point last = engine::narrowed(checked_vertex(track->vertices, static_cast<std::size_t>(count - 1))->position);
        Point start = engine::narrowed(checked_vertex(track->vertices, 0)->position);
        edit_object->add_line(&last, &start);
    }
}

EditObjectLevelOfDetailMesh* EditHandleContext::vertex_mesh(CustomTrack* track, NLVertex* vertex, std::size_t index, bool selected, bool is_first,
                                                          bool is_last) const {
    if (selected) {
        if (is_first) {
            return editor_socket_mesh_white(job);
        }
        if (is_last) {
            return editor_plug_mesh_white(job);
        }
        return editor_ball_mesh_white(job);
    }
    if (is_hovered_handle(vertex)) {
        if (is_first) {
            return editor_socket_mesh_pale_blue(job);
        }
        if (is_last) {
            return editor_plug_mesh_pale_blue(job);
        }
        return editor_ball_mesh_pale_blue(job);
    }
    if (is_first) {
        return editor_socket_mesh_blue(job);
    }
    if (is_last) {
        return editor_plug_mesh_blue(job);
    }
    if (vertex->locked) {
        return editor_ball_mesh_dark_blue(job);
    }
    if (vertex->strict && track->is_free_vertex(static_cast<std::int32_t>(index))) {
        return editor_ball_mesh_light_blue(job);
    }
    return editor_ball_mesh_blue(job);
}

void EditHandleContext::add_vertex_markers(CustomTrack* track) const {
    edit_object->render_layers =0x80u;
    auto const count = static_cast<std::int32_t>(track->vertices.size());
    if (count < 1) {
        return;
    }
    for (std::size_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto* const vertex = checked_vertex(track->vertices, index);
        auto const is_last = count >= 2 && index == static_cast<std::uint32_t>(count - 1) && !track->closed_circuit;
        auto const is_first = index == 0 && count >= 2 && !track->closed_circuit;
        Frame frame;
        if (is_last || is_first) {
            auto const distance = is_last ? track->trace_length(TrackTrace::heartline) : 0.0;
            frame = frame_at(track, TrackTrace::heartline, track->step_coord_from_distance(TrackTrace::heartline, distance, nullptr, nullptr));
        } else {
            auto const position = engine::narrowed(vertex->position);
            frame = {.rows = {{{1.0f, 0.0f, 0.0f, position.x}, {0.0f, 1.0f, 0.0f, position.y}, {0.0f, 0.0f, 1.0f, position.z}}}};
        }
        auto const origin = engine::to_translation(frame);
        edit_object->set_scale_origin(&origin, static_cast<std::uint32_t>(pixel_22), scale_origin_view_mode);
        edit_object->bind_marker(vertex);
        auto const selected = handle_pick_selected(vertex, 0);
        edit_object->add_mesh(1.0f, vertex_mesh(track, vertex, index, selected, is_first, is_last), &frame);
        edit_object->clear_handle_pick();
    }
    edit_object->clear_blend_state();
}

void EditHandleContext::place_marker(CustomTrack* track, StepCoord coord, TrackTrace trace_index, std::uint32_t layers, void* marked_object,
                                     Frame& frame) const {
    frame = frame_at(track, trace_index, coord);
    edit_object->render_layers =layers;
    auto const origin = engine::to_translation(frame);
    edit_object->set_scale_origin(&origin, static_cast<std::uint32_t>(pixel_22), scale_origin_view_mode);
    edit_object->bind_marker(marked_object);
}

void EditHandleContext::add_roll_marker(CustomTrack* track, StepCoord coord, RollPoint* roll) const {
    if (roll == nullptr || roll->ignored) {
        return;
    }
    Frame frame;
    place_marker(track, coord, TrackTrace::heartline, 0x100u, roll, frame);
    EditObjectLevelOfDetailMesh* mesh;
    if (handle_pick_selected(roll, 0)) {
        mesh = disc_mesh_white;
    } else if (is_hovered_handle(roll)) {
        mesh = editor_disc_mesh_lime(job);
    } else {
        mesh = editor_disc_mesh_green(job);
    }
    edit_object->add_mesh(1.0f, mesh, &frame);
    edit_object->clear_blend_state();
}

void EditHandleContext::add_four_dimensional_marker(CustomTrack* track, StepCoord coord, NL4DParameterPoint* point) const {
    if (point == nullptr || point->ignored) {
        return;
    }
    Frame frame;
    place_marker(track, coord, TrackTrace::heartline, FOUR_DIMENSIONAL_MARKER_LAYERS, point, frame);
    double parameter;
    track->four_dimensional_parameter_and_sky_light_factor_at(&parameter, nullptr, coord);
    coaster->style->apply_four_dimensional_rotation(parameter, coaster->four_dimensional_center, frame);
    EditObjectLevelOfDetailMesh* mesh;
    if (handle_pick_selected(point, 0)) {
        mesh = editor_barrel_mesh_white(job);
    } else if (is_hovered_handle(point)) {
        mesh = editor_barrel_mesh_amber(job);
    } else {
        mesh = editor_barrel_mesh_orange(job);
    }
    edit_object->add_mesh(1.0f, mesh, &frame);
    edit_object->clear_blend_state();
}

void EditHandleContext::add_trigger_marker(CustomTrack* track, StepCoord coord, TrackTriggerPoint* trigger) const {
    if (trigger == nullptr || static_cast<TrackPoint*>(trigger)->ignored) {
        return;
    }
    Frame frame;
    place_marker(track, coord, TrackTrace::heartline, FOUR_DIMENSIONAL_MARKER_LAYERS, trigger, frame);
    EditObjectLevelOfDetailMesh* mesh;
    if (handle_pick_selected(trigger, 0)) {
        mesh = editor_diamond_mesh_white(job);
    } else if (is_hovered_handle(trigger)) {
        mesh = editor_diamond_mesh_amber(job);
    } else {
        mesh = editor_diamond_mesh_orange(job);
    }
    edit_object->add_mesh(1.0f, mesh, &frame);
    edit_object->clear_blend_state();
}

void EditHandleContext::add_support_marker(CustomTrack* track, StepCoord coord, SupportTrackPoint* support) const {
    if (support == nullptr) {
        return;
    }
    auto* const connector = support->rail_connector.get();
    auto const kind = connector->kind;
    Frame frame;
    place_marker(track, coord, TrackTrace::center, 0x8u, support, frame);
    edit_object->add_mesh(1.0f, support_marker_mesh(support, kind), &frame);
    edit_object->clear_blend_state();
    if (kind == 1) {
        return;
    }
    add_support_node_balls(support, connector);
    edit_object->clear_blend_state();
    edit_object->render_layers =0x1000u;
    auto const selected = handle_pick_selected(support, 0);
    auto const line_color = selected                             ? UNLIMITED_LAYERS
                            : is_hovered_handle(support) ? 0xff0000ff
                                                               : 0xff000080;
    edit_object->set_color(line_color);
    add_support_node_lines(edit_object, support, connector);
}

void EditHandleContext::add_separator_marker(CustomTrack* track, StepCoord coord, SegmentSeparatorPoint* separator) const {
    if (separator == nullptr) {
        return;
    }
    auto* const section = separator->as_section_separator_point();
    Frame frame;
    EditObjectLevelOfDetailMesh* mesh;
    if (section != nullptr && !static_cast<TrackPoint*>(section)->ignored) {
        frame = frame_at(track, TrackTrace::center, coord);
        edit_object->render_layers =SEPARATOR_MARKER_LAYERS;
        edit_object->bind_marker(section);
        if (handle_pick_selected(section, 0)) {
            mesh = editor_separator_disc_mesh_white(job);
        } else if (is_hovered_handle(section)) {
            mesh = editor_separator_disc_mesh_light_cyan(job);
        } else {
            mesh = editor_separator_disc_mesh_teal(job);
        }
    } else if (!separator->ignored) {
        frame = frame_at(track, TrackTrace::center, coord);
        edit_object->render_layers =SEPARATOR_MARKER_LAYERS;
        edit_object->bind_marker(separator);
        if (handle_pick_selected(separator, 0)) {
            mesh = editor_separator_disc_small_mesh_white(job);
        } else if (is_hovered_handle(separator)) {
            mesh = editor_separator_disc_small_mesh_light_cyan(job);
        } else {
            mesh = editor_separator_disc_small_mesh_turquoise(job);
        }
    } else {
        return;
    }
    edit_object->add_mesh(1.0f, mesh, &frame);
}

void EditHandleContext::add_start_roll_marker(CustomTrack* track) const {
    if (!track->closed_circuit) {
        return;
    }
    auto* const roll = track->start_roll_point.get();
    auto const frame = frame_at(track, TrackTrace::heartline, StepCoord{.value = 0.0});
    edit_object->render_layers =0x500u;
    auto const origin = engine::to_translation(frame);
    edit_object->set_scale_origin(&origin, static_cast<std::uint32_t>(pixel_28), scale_origin_view_mode);
    edit_object->bind_marker(roll);
    EditObjectLevelOfDetailMesh* mesh;
    if (handle_pick_selected(roll, 0)) {
        mesh = editor_cone_mesh_white(job);
    } else if (is_hovered_handle(roll)) {
        mesh = editor_cone_mesh_lime(job);
    } else {
        mesh = editor_cone_mesh_green(job);
    }
    edit_object->add_mesh(1.0f, mesh, &frame);
    edit_object->clear_blend_state();
}

bool EditHandleContext::marker_highlights(SpecialTrackPickObject* pick, std::uint64_t limit, std::uint64_t mask) const {
    if (!is_hovered_handle(pick)) {
        return false;
    }
    auto const hovered_marker = static_cast<std::uint64_t>(marker);
    return hovered_marker <= limit && ((std::uint64_t{1} << hovered_marker) & mask) != 0;
}

namespace {
constexpr std::uint32_t NODE_LAYERS = 8;

constexpr std::uint32_t LINE_LAYERS = 0x1000;

constexpr auto NODE_BALL_SCALE = 25.0f;

constexpr auto SMALL_SCALE = 0.3f;

constexpr auto BEAM_NODE_SCALE = 0.11f;

using Mesh = EditObjectLevelOfDetailMesh;

struct FooterMeshes {
    std::array<Mesh*, 3> plain;
    std::array<Mesh*, 3> wood;
};

struct BeamNodeMeshes {
    Mesh* ball_white;
    Mesh* ball_magenta;
    Mesh* ball_purple;
    Mesh* disc_magenta;
    Mesh* disc_purple;
    Mesh* disc_hex_white;
    Mesh* disc_hex_silver;
    Mesh* disc_hex_gray;
};

struct BeamNodeFrame {
    Point start;
    Point end;
    Point local_end;
    Frame frame;
    engine::Vector2<float> delta_xy;
    float delta_z = 0;
};

Frame small_frame() {
    return {.rows = {{{SMALL_SCALE, 0.0f, 0.0f, 0.0f}, {0.0f, SMALL_SCALE, 0.0f, 0.0f}, {0.0f, 0.0f, SMALL_SCALE, 0.0f}}}};
}

template <typename Element>
Element* checked_element(std::vector<std::unique_ptr<Element>> const& elements, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index].get();
}

void compute_beam_node_frame(SupportBeam* beam, BeamNodeFrame& state) {
    SupportBeamFrames frames;
    beam->end_positions(state.start, state.end, &frames, nullptr, nullptr);
    auto flags = beam->flags;
    auto const absolute = roll_mode_is_absolute(&flags);
    beam_frame(state.start, state.end, absolute, state.frame, state.local_end, beam->roll);
    state.delta_xy = {.x = state.end.x - state.start.x, .y = state.end.y - state.start.y};
    state.delta_z = state.end.z - state.start.z;
}

Point beam_node_position(BeamNodeFrame const& state, float relative_position) {
    auto const scaled_x = state.delta_xy.x * relative_position;
    auto const scaled_y = state.delta_xy.y * relative_position;
    auto const scaled_z = state.delta_z * relative_position;
    return {.x = state.start.x + scaled_x, .y = state.start.y + scaled_y, .z = scaled_z + state.start.z};
}

void add_beam_node(EditHandleContext const& context, BeamNodeMeshes const& meshes, BeamNodeFrame& state, SupportBeam* beam,
                   SupportBeamNode* node, void* pick, std::size_t index, bool is_first, BeamNodeType type) {
    auto* const edit_object = context.edit_object;
    auto const is_hexagon = is_bolted_beam_node(type);
    if (is_first) {
        compute_beam_node_frame(beam, state);
    }
    auto const position = beam_node_position(state, node->relative_position);
    auto const selected = node->selected;
    auto const highlighted = context.hovered(pick, static_cast<std::int64_t>(index));
    Frame frame = state.frame;
    Mesh* mesh;
    if (is_hexagon) {
        edit_object->set_scale_origin(&position, static_cast<std::uint32_t>(context.pixel_136), scale_origin_view_mode);
        frame.translate_locally(0.05f, 0.0f, 0.0f);
        frame.rotate_locally_around_y(engine::radians(-90.0f));
        frame.scale_globally(BEAM_NODE_SCALE, BEAM_NODE_SCALE, BEAM_NODE_SCALE);
        mesh = selected ? meshes.disc_hex_white : (highlighted ? meshes.disc_hex_silver : meshes.disc_hex_gray);
    } else {
        edit_object->set_scale_origin(&position, static_cast<std::uint32_t>(context.pixel_49), scale_origin_view_mode);
        frame.scale_globally(SMALL_SCALE, SMALL_SCALE, SMALL_SCALE);
        if (type == BeamNodeType::flange) {
            mesh = selected ? context.disc_mesh_white : (highlighted ? meshes.disc_magenta : meshes.disc_purple);
        } else {
            mesh = selected ? meshes.ball_white : (highlighted ? meshes.ball_magenta : meshes.ball_purple);
        }
    }
    frame = frame.with_translation(position);
    edit_object->add_mesh(NODE_BALL_SCALE, mesh, &frame);
}

void add_beam_node_handles(EditHandleContext const& context, BeamNodeMeshes const& meshes) {
    auto* const edit_object = context.edit_object;
    auto const picks = static_cast<std::int32_t>(context.coaster->supports->pick_objects.size());
    if (picks == 0) {
        return;
    }
    edit_object->render_layers =NODE_LAYERS;
    if (picks >= 1) {
        BeamNodeFrame state;
        for (auto position = static_cast<std::uint32_t>(picks); position >= 1; --position) {
            auto const pick_index = static_cast<std::size_t>(position - 1);
            auto const& pick_objects = context.coaster->supports->pick_objects;
            ASSERT_VECTOR_INDEX(pick_index, pick_objects.size());
            auto* const pick = pick_objects[pick_index].get();
            auto* const beam = static_cast<SupportBeamNodesPickObject*>(pick)->beam;
            auto const node_count = static_cast<std::int32_t>(beam->beam_nodes.size());
            if (node_count < 1) {
                continue;
            }
            bool is_first = true;
            for (std::size_t index = 0; index != static_cast<std::uint32_t>(node_count); ++index) {
                edit_object->bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(index), true, false, true);
                ASSERT_VECTOR_INDEX(index, beam->beam_nodes.size());
                auto* const node = beam->beam_nodes[index].get();
                auto const type = node->node_type;
                auto const is_hexagon = is_bolted_beam_node(type);
                if (is_hexagon && !has_flag(beam->flags, SupportFlag::display_bolts)) {
                    continue;
                }
                add_beam_node(context, meshes, state, beam, node, pick, index, is_first, type);
                is_first = false;
            }
        }
    }
    edit_object->clear_blend_state();
    edit_object->render_layers =LINE_LAYERS;
}

Frame doubled_axes(Frame const& frame) {
    Frame result = frame;
    for (auto& row : result.rows) {
        row[0] = row[0] + row[0];
        row[1] = row[1] + row[1];
        row[2] = row[2] + row[2];
    }
    return result;
}

void add_footer_mesh(EditObject* edit_object, FooterMeshes const& meshes, SupportFooterNode* node, bool selected, bool highlighted) {
    auto const shade = selected ? 0u : (highlighted ? 1u : 2u);
    if (node->footer_type == FooterType::steel_round) {
        auto const frame = doubled_axes(node->frame);
        edit_object->add_mesh(1.0f, meshes.wood[shade], &frame);
    } else if (node->footer_type == FooterType::wood_round) {
        edit_object->add_mesh(1.0f, meshes.wood[shade], &node->frame);
    } else {
        edit_object->add_mesh(1.0f, meshes.plain[shade], &node->frame);
    }
}

FooterMeshes load_footer_meshes(EditHandleContext const& context) {
    auto* const job = context.job;
    auto* const plain_gray = editor_footer_mesh_gray(job);
    auto* const plain_silver = editor_footer_mesh_silver(job);
    auto* const plain_white = editor_footer_mesh_white(job);
    auto* const wood_gray = editor_footer_wood_round_mesh_gray(job);
    auto* const wood_silver = editor_footer_wood_round_mesh_silver(job);
    auto* const wood_white = editor_footer_wood_round_mesh_white(job);
    return {.plain = {plain_white, plain_silver, plain_gray}, .wood = {wood_white, wood_silver, wood_gray}};
}
}

bool EditHandleContext::hovered(void* object, std::int64_t index) const {
    return marker == index && is_hovered_handle(object);
}

void EditHandleContext::add_free_node_balls(Mesh* ball_red, Mesh* ball_white, Mesh* ball_dark_red, Frame& frame) const {
    auto const count = static_cast<std::int32_t>(coaster->supports->free_nodes.size());
    if (count >= 1) {
        auto* const pick = coaster->supports->free_nodes_pick_object.get();
        for (std::size_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
            auto* const node = checked_element(coaster->supports->free_nodes, index);
            auto const position = node->position(nullptr);
            frame = frame.with_translation(position);
            edit_object->set_scale_origin(&position, static_cast<std::uint32_t>(pixel_49), scale_origin_view_mode);
            edit_object->bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(index), true, false, false);
            auto const highlighted = hovered(pick, static_cast<std::int64_t>(index));
            auto* const mesh = node->selected ? ball_white : (highlighted ? ball_red : ball_dark_red);
            edit_object->add_mesh(NODE_BALL_SCALE, mesh, &frame);
        }
    }
    edit_object->clear_handle_pick();
    edit_object->clear_blend_state();
}

void EditHandleContext::add_beam_lines() const {
    auto const count = static_cast<std::int32_t>(coaster->supports->beams.size());
    if (count == 0) {
        return;
    }
    auto* const pick = coaster->supports->beams_pick_object.get();
    edit_object->render_layers =LINE_LAYERS;
    if (count < 1) {
        return;
    }
    for (std::size_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto* const beam = checked_element(coaster->supports->beams, index);
        edit_object->bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(index), true, false, false);
        std::uint32_t color;
        if (beam->selected) {
            color = 0xffffffff;
        } else if (hovered(pick, static_cast<std::int64_t>(index))) {
            color = 0xff0000ff;
        } else {
            color = 0xff000080;
        }
        edit_object->set_color(color);
        SupportBeamFrames frames;
        std::array<Point, 4> points;
        edit_object->dispatch_beam_polyline(beam->end_positions(points[1], points[2], &frames, &points[0], &points[3]), points);
    }
}

void EditHandleContext::add_footer_handles(Mesh* ball_white) const {
    auto const count = static_cast<std::int32_t>(coaster->supports->footer_nodes.size());
    if (count == 0) {
        edit_object->clear_handle_pick();
        return;
    }
    auto* const pick = coaster->supports->footer_nodes_pick_object.get();
    auto const meshes = load_footer_meshes(*this);
    if (count >= 1) {
        for (std::size_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
            auto* const node = checked_element(coaster->supports->footer_nodes, index);
            edit_object->render_layers =LINE_LAYERS;
            edit_object->bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(index), true, false, false);
            add_footer_mesh(edit_object, meshes, node, node->selected, hovered(pick, static_cast<std::int64_t>(index)));
        }
    }
    auto frame = small_frame();
    auto* const ball_brown = editor_ball_mesh_brown(job);
    auto* const ball_ochre = editor_ball_mesh_ochre(job);
    edit_object->render_layers =NODE_LAYERS;
    if (count >= 1) {
        for (auto position = static_cast<std::uint32_t>(count) + 1; position > 1; --position) {
            auto const index = static_cast<std::size_t>(position - 2);
            auto* const node = checked_element(coaster->supports->footer_nodes, index);
            auto const origin = node->position(nullptr);
            frame = frame.with_translation(origin);
            edit_object->bind_pick(handle_pick_entity(pick), static_cast<std::int64_t>(index), true, false, false);
            edit_object->set_scale_origin(&origin, static_cast<std::uint32_t>(pixel_49), scale_origin_view_mode);
            auto const highlighted = hovered(pick, static_cast<std::int64_t>(index));
            auto* const mesh = node->selected ? ball_white : (highlighted ? ball_ochre : ball_brown);
            edit_object->add_mesh(NODE_BALL_SCALE, mesh, &frame);
        }
    }
    edit_object->clear_blend_state();
    edit_object->clear_handle_pick();
}

void EditHandleContext::add_generated_footer_handles() const {
    auto const bytes = coaster->supports->generated_footer_nodes.size();
    if (bytes == 0) {
        return;
    }
    auto frame = small_frame();
    auto const meshes = load_footer_meshes(*this);
    auto const count = bytes > 1 ? bytes : 1;
    for (std::size_t index = 0; index != count; ++index) {
        auto* const node = checked_element(coaster->supports->generated_footer_nodes, index);
        frame = frame.with_translation(node->position(nullptr));
        edit_object->render_layers =LINE_LAYERS;
        auto* const object = coaster->supports->generated_rail_connector_object(node->prefab_index);
        auto selected = false;
        if (object != nullptr) {
            selected = handle_pick_selected(object, 0);
            edit_object->bind_pick(handle_pick_entity(object), 0, true, false, false);
        } else {
            edit_object->clear_handle_pick();
        }
        add_footer_mesh(edit_object, meshes, node, selected, object != nullptr && is_hovered_handle(object));
    }
}

void EditHandleContext::add_generated_beam_lines() const {
    auto const end = coaster->supports->generated_beams.end();
    auto iterator = coaster->supports->generated_beams.begin();
    if (iterator == end) {
        return;
    }
    edit_object->render_layers =LINE_LAYERS;
    for (; iterator != end; ++iterator) {
        auto* const beam = iterator->get();
        auto* const object = coaster->supports->generated_rail_connector_object(beam->prefab_index);
        std::uint32_t color;
        if (object != nullptr) {
            auto const selected = handle_pick_selected(object, 0);
            edit_object->bind_pick(handle_pick_entity(object), 0, true, false, false);
            if (selected) {
                color = 0xffffffff;
            } else if (is_hovered_handle(object)) {
                color = 0xff0080c0;
            } else {
                color = 0xff004080;
            }
        } else {
            edit_object->clear_handle_pick();
            color = 0xff004080;
        }
        edit_object->set_color(color);
        SupportBeamFrames frames;
        std::array<Point, 4> points;
        edit_object->dispatch_beam_polyline(beam->end_positions(points[1], points[2], &frames, &points[0], &points[3]), points);
    }
}

void EditHandleContext::add_attachment_lines() const {
    auto const bytes = coaster->supports->attachments.size();
    if (bytes != 0) {
        auto const count = bytes > 1 ? bytes : 1;
        edit_object->render_layers =LINE_LAYERS;
        for (std::size_t index = 0; index != count; ++index) {
            auto* const attachment = checked_element(coaster->supports->attachments, index);
            auto* const object = coaster->supports->generated_rail_connector_object(attachment->prefab_index);
            if (object == nullptr) {
                edit_object->clear_handle_pick();
                continue;
            }
            auto const selected = handle_pick_selected(object, 0);
            edit_object->bind_pick(handle_pick_entity(object), 0, true, false, false);
            auto* const point = static_cast<PickObject*>(object)->as_track_point();
            if (point == nullptr) {
                continue;
            }
            std::uint32_t color;
            if (selected) {
                color = 0xffffffff;
            } else if (is_hovered_handle(object)) {
                color = 0xff0080c0;
            } else {
                color = 0xff004080;
            }
            edit_object->set_color(color);
            auto const nodes = attachment->used_support_node_count;
            if (nodes < 1) {
                continue;
            }
            for (auto remaining = nodes + 1; remaining > 1; --remaining) {
                auto const from = Point{.x = static_cast<float>(point->position.x),
                                        .y = static_cast<float>(point->position.y),
                                        .z = static_cast<float>(point->position.z)};
                auto const to = attachment->support_node(remaining - 2, true)->position(nullptr);
                edit_object->add_line(&from, &to);
            }
        }
    }
    edit_object->clear_handle_pick();
    edit_object->clear_blend_state();
}

void EditHandleContext::add_support_handles() const {
    auto* const ball_red = editor_ball_mesh_red(job);
    auto* const ball_white = editor_ball_mesh_white(job);
    auto* const ball_dark_red = editor_ball_mesh_dark_red(job);
    auto* const ball_magenta = editor_ball_mesh_magenta(job);
    auto* const ball_purple = editor_ball_mesh_purple(job);
    auto* const disc_magenta = editor_disc_mesh_magenta(job);
    auto* const disc_purple = editor_disc_mesh_purple(job);
    auto* const disc_hex_white = editor_disc_hex_mesh_white(job);
    auto* const disc_hex_silver = editor_disc_hex_mesh_silver(job);
    auto* const disc_hex_gray = editor_disc_hex_mesh_gray(job);
    edit_object->render_layers =NODE_LAYERS;
    auto frame = small_frame();
    add_free_node_balls(ball_red, ball_white, ball_dark_red, frame);
    add_beam_lines();
    add_beam_node_handles(*this, {.ball_white = ball_white,
                                  .ball_magenta = ball_magenta,
                                  .ball_purple = ball_purple,
                                  .disc_magenta = disc_magenta,
                                  .disc_purple = disc_purple,
                                  .disc_hex_white = disc_hex_white,
                                  .disc_hex_silver = disc_hex_silver,
                                  .disc_hex_gray = disc_hex_gray});
    add_footer_handles(ball_white);
    add_generated_footer_handles();
    add_generated_beam_lines();
    add_attachment_lines();
}
}
