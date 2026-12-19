#include "nolimits/wood_magic_implementation.hpp"

#include "engine/allege.hpp"
#include "engine/game_object.hpp"
#include "engine/get_vertex_pos_at.hpp"
#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/octree.hpp"
#include "engine/ray.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shadow_manager.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/section.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tools.hpp"
#include "nolimits/wood_magic.hpp"
#include "nolimits/wood_magic_bent.hpp"
#include "nolimits/wood_magic_collision_object.hpp"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <memory>
#include <variant>
#include <vector>

namespace nolimits {

std::int32_t& wood_magic_track_index() {
    static std::int32_t track_index = -1;
    return track_index;
}

double& wood_magic_track_length() {
    static double track_length = 0;
    return track_length;
}

WoodMagicImplementation::WoodMagicImplementation() {
    closed_circuit = false;
    track = nullptr;
    terrain = nullptr;
    simple_mode = WoodMagicDetail::unset;
    catwalk_mode = false;
    collision_checks = true;
    build_style = WoodenSupportBuildStyle::simple;
    handrails_color = 0xffffffff;
    catwalk_color = 0xffffffff;
    ground_path_disabled = false;
    pending_profile_set = false;
    pending_profile = {};
}

WoodMagicImplementation::~WoodMagicImplementation() {
    recycle_collision_objects();
}

void WoodMagicImplementation::recycle_collision_objects() {
    collision_octree.reset();
    while (used_collision_objects != nullptr) {
        auto const previous = used_collision_objects->next;
        used_collision_objects->next = free_collision_objects;
        free_collision_objects = used_collision_objects;
        used_collision_objects = previous;
    }
}

engine::IntrusivePointer<WoodMagicCollisionObject> WoodMagicImplementation::acquire_collision_object() {
    engine::IntrusivePointer<WoodMagicCollisionObject> result;
    if (free_collision_objects != nullptr) {
        result = free_collision_objects;
        free_collision_objects = result->next;
        result->next.reset();
    } else {
        result.reset(new WoodMagicCollisionObject());
    }
    result->next = used_collision_objects;
    used_collision_objects = result;
    return result;
}

bool WoodMagicImplementation::options_differ(WoodSegmentOptions const* first, WoodSegmentOptions const* second) const {
    auto const first_left_handrails = first->left_handrails;
    auto const second_left_handrails = second->left_handrails;
    std::uint32_t handrails_color_differs = 0;
    if ((first_left_handrails && second_left_handrails) || (first->right_handrails && second->right_handrails)) {
        auto const first_overridden = first->handrails_color_overridden;
        auto const second_overridden = second->handrails_color_overridden;
        if (first_overridden && second_overridden) {
            handrails_color_differs = first->handrails_color != second->handrails_color;
        } else if (first_overridden) {
            handrails_color_differs = first->handrails_color != handrails_color;
        } else if (second_overridden) {
            handrails_color_differs = second->handrails_color != handrails_color;
        }
    }
    auto const first_left_catwalks = first->left_catwalks;
    auto const second_left_catwalks = second->left_catwalks;
    std::uint32_t catwalk_color_differs = 0;
    if ((first_left_catwalks && second_left_catwalks) || (first->right_catwalks && second->right_catwalks)) {
        auto const first_overridden = first->catwalk_color_overridden;
        auto const second_overridden = second->catwalk_color_overridden;
        if (first_overridden && second_overridden) {
            catwalk_color_differs = first->catwalk_color != second->catwalk_color;
        } else if (first_overridden) {
            catwalk_color_differs = first->catwalk_color != catwalk_color;
        } else if (second_overridden) {
            catwalk_color_differs = second->catwalk_color != catwalk_color;
        }
    }
    if (first->station_flag != second->station_flag) {
        return true;
    }
    if (first->overridden != second->overridden) {
        return true;
    }
    if (first->enable_supports != second->enable_supports) {
        return true;
    }
    if (first_left_handrails != second_left_handrails) {
        return true;
    }
    if (first->right_handrails != second->right_handrails) {
        return true;
    }
    if (first_left_catwalks != second_left_catwalks) {
        return true;
    }
    if (first->right_catwalks != second->right_catwalks) {
        return true;
    }
    if (first->left_wide_supports != second->left_wide_supports) {
        return true;
    }
    if (first->right_wide_supports != second->right_wide_supports) {
        return true;
    }
    if (first->collision_detection != second->collision_detection) {
        return true;
    }
    return (first->bent_spacing != second->bent_spacing) | handrails_color_differs | catwalk_color_differs;
}

void WoodMagicImplementation::refresh(WoodenSupportBuildMode mode, WoodenSupportBuildStyle style, NLCoaster* coaster, Terrain* new_terrain) {
    track = nullptr;
    terrain = new_terrain;
    handrails_color = coaster->style_settings.handrails_color;
    catwalk_color = coaster->style_settings.catwalk_color;
    float mode_distance_scale;
    if (mode == WoodenSupportBuildMode::preview_simple_quality) {
        simple_mode = WoodMagicDetail::simple_preview;
        catwalk_mode = false;
        mode_distance_scale = 0.33333334f;
    } else if (mode == WoodenSupportBuildMode::generate_final) {
        simple_mode = WoodMagicDetail::full;
        catwalk_mode = true;
        mode_distance_scale = 0.2f;
    } else if (mode == WoodenSupportBuildMode::preview_high_quality) {
        simple_mode = WoodMagicDetail::full;
        catwalk_mode = false;
        mode_distance_scale = 0.2f;
    } else {
        simple_mode = WoodMagicDetail::unset;
        catwalk_mode = false;
        build_style = style;
        ASSERT(false);
    }
    build_style = style;
    bent_distance_scale = mode_distance_scale;
    first_gap = 0.3f;
    second_gap = 0.1f;
    third_gap = first_gap + 1.0f;
    ignore_water_level = false;
    left_chord_layout[0] = 1;
    auto const track_style_id = coaster->style->track_style->style_id;
    if (track_style_id == TrackStyleId::wooden_rmc || track_style_id == TrackStyleId::wooden_rmc_launch) {
        thick_posts = true;
        unpainted = coaster->style_settings.no_paint;
        post_width = 0.254f;
        post_depth = 0.2667f;
        lean = 0.0f;
        step = 1.8288f;
        spacing = 2.4384f;
        left_chord_layout[1] = 4;
        left_chord_layout[2] = 4;
        left_chord_layout[3] = 4;
        left_chord_layout[4] = 4;
        left_chord_layout[5] = 4;
        right_chord_layout = {5, 2, 2, 5, 7, 10};
        leg_profile_end = 0.40004998f;
    } else {
        thick_posts = false;
        unpainted = true;
        post_width = 0.28575f;
        post_depth = 0.0889f;
        lean = 0.0889f;
        step = 3.0f;
        spacing = 3.0f;
        left_chord_layout[1] = 3;
        left_chord_layout[2] = 3;
        left_chord_layout[3] = 3;
        left_chord_layout[4] = 3;
        left_chord_layout[5] = 3;
        right_chord_layout = {3, 1, 1, 3, 5, 6};
        leg_profile_end = 0.21336f;
    }
    ground_clearance = 0.85f;
    maximum_leg_length = 2.0f;
    minimum_leg_length = 0.2f;
    collision_segment_length = 1.2f;
    track_box_height = 3.5f;
    box_bottom_margin = 0.5f;
    station_half_width = 4.0f;
    station_box_height = 6.0f;
    build_collision_octree(coaster);
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    for (std::uint64_t track_position = 0; track_count >= 1 && track_position != static_cast<std::uint32_t>(track_count); ++track_position) {
        ASSERT_VECTOR_INDEX(track_position, coaster->custom_tracks.size());
        auto* const current_track = coaster->custom_tracks[track_position].get();
        if (static_cast<std::int32_t>(current_track->segmentation.segments.size()) < 1) {
            continue;
        }
        track = current_track;
        elements.nodes.clear();
        elements.funds.clear();
        elements.tubes.clear();
        elements.catwalks.clear();
        elements.connectors.clear();
        elements.beam_node_references.clear();
        bents.clear();
        closed_circuit = current_track->closed_circuit;
        wood_magic_track_index() = static_cast<std::int32_t>(track_position);
        wood_magic_track_length() = current_track->trace_length(TrackTrace::center);
        wood_magic_track_closed = closed_circuit;
        build_sections();
        build_trace_maps();
        place_tubes();
        smooth_tubes();
        build_tubes();
        connect_bents();
        compact_fund_nodes();
        compact_nodes();
        create_beams();
        wood_magic_track_index() = -1;
    }
    recycle_collision_objects();
}

namespace {
constexpr std::array<std::uint8_t, 8> TUBE_LEVEL_PROPERTIES = {1, 0, 2, 3, 4, 5, 1, 1};
}

SupportNode* WoodMagicImplementation::node_of_beam_reference(std::vector<WoodMagicBeamNodeReference> const& references,
                                                                 std::vector<SupportBeam*> const& created_beams, std::int32_t reference_index) {
    auto const position = static_cast<std::uint64_t>(static_cast<std::int64_t>(reference_index));
    auto const tube_index = static_cast<std::uint64_t>(static_cast<std::int64_t>(references.at(position).tube_index));
    auto* const beam = created_beams.at(tube_index);
    if (beam == nullptr) {
        return nullptr;
    }
    auto const beam_node_index = references[position].beam_node_index;
    if (beam_node_index < 0) {
        return nullptr;
    }
    if (beam_node_index >= static_cast<std::int32_t>(beam->beam_nodes.size())) {
        return nullptr;
    }
    auto const index = static_cast<std::uint64_t>(static_cast<std::int64_t>(beam_node_index));
    ASSERT_VECTOR_INDEX(index, beam->beam_nodes.size());
    return beam->beam_nodes[index].get();
}

SupportFlag WoodMagicImplementation::generated_flags(std::uint16_t tube_flags, std::int32_t level_of_detail, SupportFlag shifted_mask) {
    auto const properties = support_flags_from_properties(TUBE_LEVEL_PROPERTIES[(tube_flags >> 5) & 7u]);
    auto const detail = support_flags_from_lod(level_of_detail);
    auto const shifted = static_cast<SupportFlag>(static_cast<std::uint32_t>(tube_flags) << 10);
    return properties | detail | (shifted & shifted_mask) | SupportFlag::open_caps_for_lods;
}

float WoodMagicImplementation::clamped_relative_position(float relative_position) {
    auto const clamped = engine::propagating_minimum(relative_position, 1.0f);
    return !(relative_position <= 0.0f) ? clamped : 0.0f;
}

namespace {
constexpr float OCTREE_ROOT_EXTENT = 1501.5001f;

constexpr float OCTREE_LOOSENESS = 1.5f;

constexpr double QUARTER_TURN_COSINE = 0x1.1a62633145c07p-54;

constexpr float RAIL_HALF_WIDTH_BASE = 1.4f;

constexpr float RAIL_HALF_WIDTH_MINIMUM = 0.5f;
}

void WoodMagicImplementation::build_collision_octree(NLCoaster* coaster) {
    recycle_collision_objects();
    if (simple_mode != WoodMagicDetail::full) {
        return;
    }
    auto const depth = engine::octree_depth_for_extent(10.0f, OCTREE_ROOT_EXTENT, OCTREE_LOOSENESS);
    collision_octree = std::make_unique<engine::Octree>(OCTREE_ROOT_EXTENT, OCTREE_LOOSENESS, depth, 0);
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    float previous_left_x = 0.0F;
    float previous_left_y = 0.0F;
    float previous_left_z = 0.0F;
    float previous_right_x = 0.0F;
    float previous_right_y = 0.0F;
    float previous_right_z = 0.0F;
    for (std::uint64_t track_position = 0; track_count >= 1 && track_position != static_cast<std::uint32_t>(track_count); ++track_position) {
        ASSERT_VECTOR_INDEX(track_position, coaster->custom_tracks.size());
        auto* const current_track = coaster->custom_tracks[track_position].get();
        auto const track_length = current_track->trace_length(TrackTrace::center);
        auto const segment_total = static_cast<std::int32_t>(current_track->segmentation.segments.size());
        for (std::uint64_t segment_position = 0; segment_total >= 1 && segment_position != static_cast<std::uint32_t>(segment_total); ++segment_position) {
            auto* const segment = current_track->segmentation.segments.data()[segment_position];
            auto const section_type = segment->section->settings.type;
            auto const start_distance = segment->start_distance(TrackTrace::center);
            auto const end_distance = segment->end_distance(TrackTrace::center);
            auto const segment_length = segment->length(TrackTrace::center);
            auto const boundary_count = segment_count(SegmentRounding::nearest, segment_length, collision_segment_length);
            if (boundary_count < 0) {
                continue;
            }
            auto const box_height = section_type == SectionType::station ? station_box_height : track_box_height;
            auto boundary_index = 0;
            do {
                auto const boundary_position = segment_boundary_position(boundary_index, boundary_count, track_length, segment_length, start_distance, end_distance);
                auto const coord = current_track->step_coord_from_distance(TrackTrace::center, boundary_position, nullptr, nullptr);
                engine::Matrix4x3rm<double> frame;
                current_track->matrix_at(TrackTrace::center, coord, true, frame);
                frame.rows[1][3] = frame.rows[1][3] - static_cast<double>(third_gap);
                engine::Matrix4x3rm<float> frame_single;
                engine::convert<float>(frame, frame_single);
                auto const roll = horizontal_roll_angle(frame);
                auto const axis_x = frame.rows[0][2];
                auto const axis_z = frame.rows[2][2];
                auto const horizontal = std::sqrt(axis_x * axis_x + axis_z * axis_z);
                double direction_x = 0;
                double direction_z = 0;
                if (!(horizontal < 0.00001)) {
                    direction_x = -axis_x / horizontal;
                    direction_z = -axis_z / horizontal;
                }
                auto const side_x = static_cast<float>(direction_x * QUARTER_TURN_COSINE - direction_z);
                auto const scaled_direction_z = direction_z * QUARTER_TURN_COSINE;
                auto const side_z = static_cast<float>(direction_x + scaled_direction_z);
                float const side_y = 0.0f;
                auto const translation_x = frame_single.rows[0][3];
                auto const translation_y = frame_single.rows[1][3];
                auto const translation_z = frame_single.rows[2][3];
                float left_x;
                float left_y;
                float left_z;
                float right_x;
                float right_y;
                float right_z;
                if (section_type == SectionType::station) {
                    auto const offset = station_half_width;
                    auto const offset_x = offset * side_x;
                    auto const offset_y = offset * side_y;
                    auto const offset_z = offset * side_z;
                    left_x = translation_x - offset_x;
                    left_y = translation_y - offset_y;
                    left_z = translation_z - offset_z;
                    right_x = translation_x + offset_x;
                    right_y = translation_y + offset_y;
                    right_z = translation_z + offset_z;
                } else {
                    auto const roll_single = static_cast<float>(roll);
                    auto const bank_factor = !thick_posts ? 1.4 : 1.5;
                    auto const bank_power = std::pow(static_cast<double>(std::sin(std::fabs(roll_single))), 1.2);
                    auto const positive_bank = bank_power * bank_factor;
                    auto const negative_bank = -(bank_power * bank_factor);
                    auto const bank = static_cast<float>(roll_single < 0.0f ? negative_bank : positive_bank);
                    auto const left_extent = engine::propagating_maximum(bank + RAIL_HALF_WIDTH_BASE, RAIL_HALF_WIDTH_MINIMUM);
                    auto const right_extent = engine::propagating_maximum(RAIL_HALF_WIDTH_BASE - bank, RAIL_HALF_WIDTH_MINIMUM);
                    auto const left_offset_x = left_extent * side_x;
                    auto const left_offset_y = left_extent * side_y;
                    auto const left_offset_z = left_extent * side_z;
                    left_x = translation_x - left_offset_x;
                    left_y = translation_y - left_offset_y;
                    left_z = translation_z - left_offset_z;
                    auto const right_offset_x = right_extent * side_x;
                    auto const right_offset_y = right_extent * side_y;
                    auto const right_offset_z = right_extent * side_z;
                    right_x = translation_x + right_offset_x;
                    right_y = translation_y + right_offset_y;
                    right_z = translation_z + right_offset_z;
                }
                if (boundary_index != 0) {
                    auto const current_top = (left_y < right_y ? right_y : left_y) + box_height;
                    auto const previous_bottom = (previous_right_y < previous_left_y ? previous_right_y : previous_left_y) - box_bottom_margin;
                    auto const previous_top = (previous_left_y < previous_right_y ? previous_right_y : previous_left_y) + box_height;
                    auto const current_bottom = (right_y < left_y ? right_y : left_y) - box_bottom_margin;
                    std::array<engine::Vector3<float>, 8> corners = {{
                        {.x = previous_left_x, .y = previous_bottom, .z = previous_left_z},
                        {.x = left_x, .y = current_bottom, .z = left_z},
                        {.x = right_x, .y = current_bottom, .z = right_z},
                        {.x = previous_right_x, .y = previous_bottom, .z = previous_right_z},
                        {.x = previous_left_x, .y = previous_top, .z = previous_left_z},
                        {.x = left_x, .y = current_top, .z = left_z},
                        {.x = right_x, .y = current_top, .z = right_z},
                        {.x = previous_right_x, .y = previous_top, .z = previous_right_z},
                    }};
                    std::array<engine::Plane<float>, 6> planes;
                    planes[0].set_from_points(corners[0], corners[1], corners[5], true);
                    planes[1].set_from_points(corners[2], corners[6], corners[5], true);
                    planes[2].set_from_points(corners[3], corners[7], corners[6], true);
                    planes[3].set_from_points(corners[0], corners[4], corners[7], true);
                    planes[4].set_from_points(corners[4], corners[5], corners[6], true);
                    planes[5].set_from_points(corners[1], corners[0], corners[3], true);
                    if (section_type != SectionType::station ||(static_cast<std::uint32_t>(boundary_index) >= 2 && boundary_index < boundary_count)) {
                        auto object = acquire_collision_object();
                        object->planes = planes;
                        engine::OrientedBoundingBox box;
                        engine::Vector3<float> const* corner_data = corners.data();
                        engine::GraphTools::VectorGetVertexPosAt<engine::Vector3<float> const*> const source(&corner_data);
                        engine::GraphTools::fit_oriented_box(box, corners.size(), source, nullptr);
                        object->flags = (object->flags & ~engine::bounds_state_flags) | engine::GameObjectFlag::renderable | engine::GameObjectFlag::world_changed;
                        object->local_bounding_box = box;
                        object->update_hierarchy(true, false, 0);
                        object->track_index = static_cast<std::uint32_t>(track_position);
                        object->distance = boundary_position;
                        collision_octree->insert(object.get());
                    }
                }
                previous_left_x = left_x;
                previous_left_y = left_y;
                previous_left_z = left_z;
                previous_right_x = right_x;
                previous_right_y = right_y;
                previous_right_z = right_z;
                ++boundary_index;
            } while (boundary_index != boundary_count + 1);
        }
    }
}

namespace {
constexpr auto MAXIMUM_ELEMENT_COUNT = std::size_t{0x7ffffffe};
}

std::int32_t WoodMagicImplementation::add_fund_node(engine::Vector3<float> const* position, float heading, float size) {
    auto const count = elements.funds.size();
    if (count >= MAXIMUM_ELEMENT_COUNT) {
        engine::throw_runtime_exception("too many fund nodes");
    }
    auto& slot = elements.funds.emplace_back();
    slot.position = *position;
    slot.size = size;
    slot.heading = heading;
    return static_cast<std::int32_t>(count);
}

std::int32_t WoodMagicImplementation::add_node(engine::Vector3<float> const* position) {
    auto const count = elements.nodes.size();
    if (count >= MAXIMUM_ELEMENT_COUNT) {
        engine::throw_runtime_exception("too many free nodes");
    }
    elements.nodes.push_back(*position);
    return static_cast<std::int32_t>(count);
}

void WoodMagicImplementation::add_connector(StepCoord connector) {
    if (elements.connectors.size() >= MAXIMUM_ELEMENT_COUNT) {
        engine::throw_runtime_exception("too many connector nodes");
    }
    elements.connectors.push_back(connector);
}

std::int32_t WoodMagicImplementation::add_beam_node(std::int32_t tube_index, float position_on_tube, WoodMagicBeamNodePosition position_type,
                                                      BeamNodeType node_type) {
    if (tube_index < 0) {
        return -1;
    }
    auto* const tube = &elements.tubes.at(static_cast<std::uint32_t>(tube_index));
    if (tube->used_beam_nodes >= tube->beam_nodes.size()) {
        engine::throw_runtime_exception("too many beam nodes on beam");
    }
    auto const count = elements.beam_node_references.size();
    ASSERT(count < MAXIMUM_ELEMENT_COUNT);
    elements.beam_node_references.push_back({.tube_index = tube_index, .beam_node_index = tube->used_beam_nodes});
    auto const used = tube->used_beam_nodes;
    tube->used_beam_nodes = static_cast<std::uint8_t>(used + 1);
    tube->beam_nodes[used].position_on_tube = position_on_tube;
    tube->beam_nodes[used].position_type = position_type;
    tube->beam_nodes[used].node_type = node_type;
    return static_cast<std::int32_t>(count);
}

std::int32_t WoodMagicImplementation::add_catwalk(float start, float length, std::int32_t first_frame, std::int32_t second_frame, std::int32_t ramp_flag,
                                          std::int32_t flag_bits, std::int32_t material) {
    if (first_frame < 0) {
        return -1;
    }
    if (start <= 0) {
        return -1;
    }
    if (second_frame < 0) {
        return -1;
    }
    if (length <= 0) {
        return -1;
    }
    auto const count = elements.catwalks.size();
    if (count >= MAXIMUM_ELEMENT_COUNT) {
        engine::throw_runtime_exception("Too many catwalks");
    }
    auto& slot = elements.catwalks.emplace_back();
    slot.first_frame = first_frame;
    slot.second_frame = second_frame;
    slot.start = start;
    slot.length = length;
    slot.flags = static_cast<std::uint16_t>((ramp_flag != 0 ? 4 : 0) | flag_bits);
    slot.material = material;
    return static_cast<std::int32_t>(count);
}

engine::Vector3<float>* WoodMagicImplementation::node_at(std::int32_t index) {
    if (index < 0) {
        engine::throw_runtime_exception("invalid node index");
    }
    if (elements.nodes.size() <= static_cast<std::uint32_t>(index)) {
        engine::throw_runtime_exception("invalid node index");
    }
    return &elements.nodes[static_cast<std::uint32_t>(index)];
}

WoodMagicFundNode* WoodMagicImplementation::fund_node_at(std::int32_t index) {
    if (index < 0) {
        engine::throw_runtime_exception("invalid node index");
    }
    if (elements.funds.size() <= static_cast<std::uint32_t>(index)) {
        engine::throw_runtime_exception("invalid node index");
    }
    return &elements.funds[static_cast<std::uint32_t>(index)];
}

engine::Vector3<float> WoodMagicImplementation::node_position(WoodMagicNodeType type, std::int32_t index) {
    if (type == WoodMagicNodeType::fund_node) {
        return fund_node_at(index)->position;
    }
    if (type == WoodMagicNodeType::free_node) {
        return *node_at(index);
    }
    if (type == WoodMagicNodeType::beam_node) {
        return beam_node_position(index);
    }
    engine::throw_runtime_exception("invalid node type");
}

engine::Vector3<float> WoodMagicImplementation::beam_node_position(std::int32_t index) {
    if (index < 0) {
        engine::throw_runtime_exception("invalid node index");
    }
    if (static_cast<std::uint32_t>(index) >= elements.beam_node_references.size()) {
        engine::throw_runtime_exception("invalid node index");
    }
    auto const reference = elements.beam_node_references[static_cast<std::uint32_t>(index)];
    if (reference.tube_index < 0) {
        engine::throw_runtime_exception("invalid tube index");
    }
    if (elements.tubes.size() <= static_cast<std::size_t>(reference.tube_index)) {
        engine::throw_runtime_exception("invalid tube index");
    }
    if (reference.beam_node_index < 0) {
        engine::throw_runtime_exception("invalid beam node index");
    }
    auto* const tube = &elements.tubes[static_cast<std::size_t>(reference.tube_index)];
    if (reference.beam_node_index >= tube->used_beam_nodes) {
        engine::throw_runtime_exception("invalid beam node index");
    }
    auto const& beam_node = tube->beam_nodes[static_cast<std::size_t>(reference.beam_node_index)];
    auto const start = node_position(tube->node1_type, tube->node1_index);
    auto const end = node_position(tube->node2_type, tube->node2_index);
    auto const position_on_tube = beam_node.position_on_tube;
    engine::log_leveled(engine::LogLevel::warning, "%s\n", "not implemented yet!");
    auto const span = end - start;
    auto const offset = span * position_on_tube;
    return start + offset;
}

engine::Vector3<float> WoodMagicImplementation::bent_post_position(WoodMagicBent const* bent) const {
    auto const thick = thick_posts;
    auto const forward_offset = thick ? -0x1.810624p-2 : -0x1.8d2f1cp-2;
    auto const side_offset = thick ? -0x1.810628p-3 : 0.0;
    auto const transformed = bent->frame.transform_point({.x = 0.0, .y = forward_offset, .z = 0.0});
    auto x = transformed.x;
    auto y = transformed.y;
    auto z = transformed.z;
    if (side_offset != 0) {
        engine::Matrix4x4<double> matrix = {.columns = {{{.x = static_cast<double>(bent->right.x), .y = static_cast<double>(bent->right.y),
                                                        .z = static_cast<double>(bent->right.z), .w = 0.0},
                                                       {.x = 0.0, .y = 1.0, .z = 0.0, .w = 0.0},
                                                       {.x = static_cast<double>(bent->forward.x), .y = static_cast<double>(bent->forward.y),
                                                        .z = static_cast<double>(bent->forward.z), .w = 0.0},
                                                       {.x = 0.0, .y = 0.0, .z = 0.0, .w = 1.0}}}};
        matrix.rotate_locally_around_z(static_cast<double>(bent->rotation));
        auto const offset = matrix.transform_point({.x = 0.0, .y = side_offset, .z = 0.0});
        x = x + offset.x;
        y = y + offset.y;
        z = z + offset.z;
    }
    return {.x = static_cast<float>(x), .y = static_cast<float>(y), .z = static_cast<float>(z)};
}

void WoodMagicImplementation::compute_brace_end(float* length, engine::Vector3<float>* position, engine::Vector3<float> const* base,
                                        engine::Vector3<float> const* direction, float angle, float tilt, float height, float floor) const {
    auto const absolute_angle = std::fabs(angle);
    auto const cosine = std::cos(angle);
    auto const scaled_cosine = cosine * 0.7f;
    auto const sine = std::sin(absolute_angle);
    float lean_factor = 0;
    if (angle > 0) {
        lean_factor = !thick_posts ? 0.38787502f : 0.564f;
    } else {
        lean_factor = -(post_width * 0.5f + 0.22f);
    }
    auto offset = lean_factor * sine + scaled_cosine;
    position->y = base->y;
    offset = offset + 0.03f;
    auto const lowered = height + (-0.066675f);
    auto const corrected = static_cast<float>(static_cast<double>(lowered) + (-0.01));
    auto const available = corrected - offset;
    if (available < minimum_leg_length) {
        *length = 0;
        return;
    }
    auto const maximum = maximum_leg_length;
    auto const shifted = corrected - maximum;
    auto const clamped = available > maximum ? maximum : available;
    auto const start_offset = available > maximum ? shifted : offset;
    *length = clamped;
    auto midpoint = clamped * 0.5f;
    midpoint = start_offset + midpoint;
    auto const scaled = *direction * midpoint;
    auto const point = *base + scaled;
    auto const absolute_tilt = std::fabs(tilt);
    position->x = point.x;
    position->z = point.z;
    auto const tangent = std::tan(absolute_angle);
    auto const lower = angle > 0 ? -start_offset : corrected;
    auto rise = lower * tangent + point.y;
    auto const compensation = post_width * 0.5f / cosine;
    rise = rise + compensation;
    rise = rise < floor ? floor : rise;
    auto const raised = rise + 0.01905f;
    auto const half_depth = post_depth * 0.5f;
    auto const limited_tilt = std::fmin(absolute_tilt, 2.8274333f);
    position->y = half_depth * std::tan(limited_tilt) + raised;
}

void WoodMagicImplementation::place_brace_ends(WoodMagicBent* bent, engine::Vector3<float> const* first, engine::Vector3<float> const* second,
                                       std::int32_t suppress, float angle, float front_height, float back_height, float floor) const {
    engine::Vector3<float> shift = {.x = 0, .y = 0, .z = 0};
    if (lean != 0) {
        auto const factor = -lean;
        shift = {.x = bent->forward.x * factor, .y = bent->forward.y * factor, .z = bent->forward.z * factor};
    }
    auto const tilt = bent->tilt;
    auto const not_positive = !(angle > 0);
    engine::Vector3<float> const origin = {.x = shift.x + first->x, .y = shift.y + first->y, .z = shift.z + first->z};
    if (not_positive && suppress != 0) {
        bent->front.length = 0;
    } else {
        engine::Vector3<float> const negated = {.x = -second->x, .y = -second->y, .z = -second->z};
        compute_brace_end(&bent->front.length, &bent->front.position, &origin, &negated, angle, tilt, front_height, floor);
    }
    if (angle > 0 && (suppress & 1) != 0) {
        bent->back.length = 0;
        return;
    }
    compute_brace_end(&bent->back.length, &bent->back.position, &origin, second, -angle, tilt, back_height, floor);
}

void WoodMagicImplementation::place_leg_ends(WoodMagicBent* bent, std::int32_t front_enabled, std::int32_t back_enabled, engine::Vector3<float> const* first,
                                     engine::Vector3<float> const* second, std::int32_t use_arguments, float depth, float width, float lean_argument) const {
    if ((use_arguments & 1) == 0) {
        width = post_width;
        depth = post_depth;
        lean_argument = lean;
    }
    engine::Vector3<float> shift = {.x = 0, .y = 0, .z = 0};
    if (lean_argument != 0) {
        auto const factor = -lean_argument;
        shift = {.x = bent->forward.x * factor, .y = bent->forward.y * factor, .z = bent->forward.z * factor};
    }
    auto const tilt = bent->tilt;
    auto const place = [&](WoodMagicBraceEnd& end, engine::Vector3<float> const* from, engine::Vector3<float> const* to) {
        auto const start_x = shift.x + from->x;
        auto const start_y = shift.y + from->y;
        auto const start_z = shift.z + from->z;
        auto const target_x = shift.x + to->x;
        auto const target_y = shift.y + to->y;
        auto const target_z = shift.z + to->z;
        end.length = 0;
        auto delta_x = target_x - start_x;
        auto delta_y = target_y - start_y;
        auto delta_z = target_z - start_z;
        auto squared = delta_y * delta_y;
        squared = delta_x * delta_x + squared;
        squared = delta_z * delta_z + squared;
        auto const distance = std::sqrt(squared);
        float reach = 0;
        if (!(distance < 0x1p-22f)) {
            auto const inverse = 1.0f / distance;
            delta_x = delta_x * inverse;
            delta_y = delta_y * inverse;
            delta_z = delta_z * inverse;
            reach = distance + (-0.066675f);
            reach = static_cast<float>(static_cast<double>(reach) + (-0.01));
            reach = reach + (-0.076675f);
            if (reach < minimum_leg_length) {
                return;
            }
        } else {
            delta_x = 0;
            delta_y = 0;
            delta_z = 0;
            reach = -0.15335f;
            if (!(reach >= minimum_leg_length)) {
                return;
            }
        }
        reach = reach > maximum_leg_length ? maximum_leg_length : reach;
        auto half = reach * 0.5f;
        half = half + 0.076675f;
        delta_x = delta_x * half;
        delta_y = delta_y * half;
        delta_z = delta_z * half;
        auto const x = start_x + delta_x;
        auto const y = start_y + delta_y;
        auto const z = start_z + delta_z;
        end.length = reach;
        end.position.x = x;
        end.position.z = z;
        auto const half_width = width * 0.5f;
        auto const raised = (half_width + y) + 0.01905f;
        auto const half_depth = depth * 0.5f;
        auto const limited_tilt = std::fmin(std::fabs(tilt), 2.8274333f);
        end.position.y = half_depth * std::tan(limited_tilt) + raised;
    };
    if (front_enabled == 0) {
        bent->front.length = 0;
    } else {
        place(bent->front, first, second);
    }
    if (back_enabled == 0) {
        bent->back.length = 0;
        return;
    }
    place(bent->back, second, first);
}

void WoodMagicImplementation::compute_leg_geometry(WoodMagicLegGeometry* geometry, std::int32_t include_complement, std::int32_t include_height,
                                           float angle, double limit) const {
    constexpr double HALF_PI = engine::radians(90.0);
    constexpr double PI = engine::radians(180.0);
    constexpr double SCALE = 1.4585f;
    auto const half_width = post_width * 0.5f;
    auto const half_margin = (half_width + 0.066675f) * 0.5f;
    if (static_cast<double>(std::fabs(angle)) >= HALF_PI) {
        auto const wide = static_cast<double>(angle);
        auto const reflected_up = static_cast<float>(PI - wide);
        auto const reflected_down = static_cast<float>(-PI - wide);
        angle = !(angle < 0) ? reflected_up : reflected_down;
    }
    auto const absolute_angle = std::fabs(angle);
    auto const absolute_wide = static_cast<double>(absolute_angle);
    auto const complement = static_cast<float>(HALF_PI - absolute_wide);
    auto const cosine = std::cos(angle);
    auto const ratio = half_width / cosine;
    auto const base = static_cast<double>(half_width) + static_cast<double>(ratio);
    auto const tangent = static_cast<double>(std::tan(absolute_angle));
    auto const thick = thick_posts;
    auto const constant = thick ? 0x1.f6c8bp-3 : 0x1.1c28fp-4;
    auto const quotient = base / tangent;
    auto const half_tangent = std::tan(absolute_wide * 0.5);
    auto const scaled = half_tangent * SCALE;
    auto const full_tangent = std::tan(absolute_wide);
    auto const divided = constant / full_tangent;
    auto reach = scaled - divided;
    reach = std::fmax(reach, 0.0);
    reach = reach - quotient;
    auto const first_reach = std::max(reach, 0.0);
    auto const complement_cosine = std::cos(complement);
    auto const margin_ratio = half_margin / complement_cosine;
    auto margin_base = static_cast<double>(half_margin) + static_cast<double>(margin_ratio);
    auto const complement_tangent = static_cast<double>(std::tan(complement));
    margin_base = margin_base / complement_tangent;
    auto second_reach = 0.0;
    if (include_complement != 0) {
        auto const absolute_complement = static_cast<double>(std::fabs(complement));
        auto const complement_half_tangent = std::tan(absolute_complement * 0.5);
        auto const complement_scaled = complement_half_tangent * SCALE;
        auto const complement_full_tangent = std::tan(absolute_complement);
        auto const complement_divided = constant / complement_full_tangent;
        auto complement_reach = complement_scaled - complement_divided;
        complement_reach = std::fmax(complement_reach, 0.0);
        complement_reach = complement_reach - margin_base;
        second_reach = std::max(complement_reach, 0.0);
    }
    auto const sum = quotient + first_reach;
    auto total = sum + 1.26;
    total = total + second_reach;
    total = margin_base + total;
    auto const adjusted_sum = sum + 0.63;
    auto const wide_cosine = static_cast<double>(cosine);
    auto first = total * wide_cosine;
    auto second = first * tangent;
    geometry->second = first;
    geometry->third = second;
    if (second < limit) {
        second = limit;
        first = limit / tangent;
        geometry->second = first;
        geometry->third = limit;
        total = first / wide_cosine;
    }
    auto const ratio_out = adjusted_sum / total;
    geometry->first = ratio_out;
    auto fourth = 0.0;
    if (include_height != 0) {
        auto const factor = thick ? 1.704f : 1.527875f;
        auto const sine = std::fabs(std::sin(absolute_angle));
        auto const value = static_cast<double>(factor * sine + 1.4585f);
        fourth = std::fmax(value - ratio_out * first, 0.0);
    }
    geometry->fourth = fourth;
}

void WoodMagicImplementation::compact_fund_nodes() {
    auto const count = elements.funds.size();
    used_flags.assign(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(count))), 0);
    auto const mark = [&](std::int64_t index) {
        auto const size = used_flags.size();
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(index), size);
        used_flags[static_cast<std::size_t>(index)] = 1;
    };
    for (auto const& tube : elements.tubes) {
        if (tube.node1_type == WoodMagicNodeType::fund_node) {
            mark(tube.node1_index);
        }
        if (tube.node2_type == WoodMagicNodeType::fund_node) {
            mark(tube.node2_index);
        }
    }
    auto const flag_count = used_flags.size();
    auto const wide_count = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(flag_count)));
    remap.resize(wide_count);
    if (static_cast<std::int32_t>(flag_count) < 1) {
        return;
    }
    std::int32_t running = 0;
    auto any_unused = false;
    for (std::uint64_t index = 0; index < static_cast<std::uint32_t>(flag_count); ++index) {
        auto const size = used_flags.size();
        ASSERT(size != index);
        auto const used = used_flags[index] != 0;
        remap[index] = used ? running : -1;
        any_unused = any_unused || !used;
        if (used) {
            ++running;
        }
    }
    if (!any_unused) {
        return;
    }
    std::int32_t new_count = 0;
    if (static_cast<std::int32_t>(count) >= 1) {
        for (std::uint64_t index = 0; index < static_cast<std::uint32_t>(count); ++index) {
            auto const size = used_flags.size();
            ASSERT_VECTOR_INDEX(index, size);
            if (used_flags[index] == 0) {
                continue;
            }
            if (index == static_cast<std::uint32_t>(new_count)) {
                ++new_count;
                continue;
            }
            auto const destination = static_cast<std::int64_t>(new_count);
            ASSERT(static_cast<std::int64_t>(index) > destination);
            elements.funds[static_cast<std::size_t>(destination)] = elements.funds[index];
            ++new_count;
        }
    }
    elements.funds.resize(static_cast<std::size_t>(static_cast<std::int64_t>(new_count)));
    for (auto& tube : elements.tubes) {
        if (tube.node1_type == WoodMagicNodeType::fund_node) {
            tube.node1_index = remap.at(static_cast<std::size_t>(static_cast<std::int64_t>(tube.node1_index)));
        }
        if (tube.node2_type == WoodMagicNodeType::fund_node) {
            tube.node2_index = remap.at(static_cast<std::size_t>(static_cast<std::int64_t>(tube.node2_index)));
        }
    }
}

void WoodMagicImplementation::compact_nodes() {
    auto const count = elements.nodes.size();
    used_flags.assign(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(count))), 0);
    auto const wide_count = static_cast<std::int32_t>(count);
    auto const mark = [&](std::size_t index) {
        auto const size = used_flags.size();
        ASSERT_VECTOR_INDEX(index, size);
        used_flags[index] = 1;
    };
    for (auto const& tube : elements.tubes) {
        if (tube.node1_type == WoodMagicNodeType::free_node) {
            auto const index = tube.node1_index;
            ASSERT(index >= 0 && index < wide_count);
            mark(static_cast<std::uint32_t>(index));
        }
        if (tube.node2_type == WoodMagicNodeType::free_node) {
            auto const index = tube.node2_index;
            ASSERT(index >= 0 && index < wide_count);
            mark(static_cast<std::uint32_t>(index));
        }
    }
    for (auto const& catwalk : elements.catwalks) {
        auto const first_frame = catwalk.first_frame;
        ASSERT(first_frame >= 0 && first_frame < wide_count);
        auto const second_frame = catwalk.second_frame;
        ASSERT(second_frame >= 0 && second_frame < wide_count);
        mark(static_cast<std::uint32_t>(first_frame));
        mark(static_cast<std::size_t>(static_cast<std::int64_t>(catwalk.second_frame)));
    }
    auto const flag_count = used_flags.size();
    auto const wide_flag_count = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(flag_count)));
    remap.resize(wide_flag_count);
    if (static_cast<std::int32_t>(flag_count) < 1) {
        return;
    }
    std::int32_t running = 0;
    auto any_unused = false;
    for (std::uint64_t index = 0; index < static_cast<std::uint32_t>(flag_count); ++index) {
        auto const size = used_flags.size();
        ASSERT(size != index);
        auto const used = used_flags[index] != 0;
        remap[index] = used ? running : -1;
        any_unused = any_unused || !used;
        if (used) {
            ++running;
        }
    }
    if (!any_unused) {
        return;
    }
    std::int32_t new_count = 0;
    if (wide_count >= 1) {
        for (std::uint64_t index = 0; index < static_cast<std::uint32_t>(count); ++index) {
            auto const size = used_flags.size();
            ASSERT_VECTOR_INDEX(index, size);
            if (used_flags[index] == 0) {
                continue;
            }
            if (index == static_cast<std::uint32_t>(new_count)) {
                ++new_count;
                continue;
            }
            auto const destination = static_cast<std::int64_t>(new_count);
            ASSERT(static_cast<std::int64_t>(index) > destination);
            elements.nodes[static_cast<std::size_t>(destination)] = elements.nodes[index];
            ++new_count;
        }
    }
    elements.nodes.resize(static_cast<std::size_t>(static_cast<std::int64_t>(new_count)));
    for (auto& tube : elements.tubes) {
        if (tube.node1_type == WoodMagicNodeType::free_node) {
            tube.node1_index = remap.at(static_cast<std::size_t>(static_cast<std::int64_t>(tube.node1_index)));
        }
        if (tube.node2_type == WoodMagicNodeType::free_node) {
            tube.node2_index = remap.at(static_cast<std::size_t>(static_cast<std::int64_t>(tube.node2_index)));
        }
    }
    for (auto& catwalk : elements.catwalks) {
        catwalk.first_frame = remap.at(static_cast<std::size_t>(static_cast<std::int64_t>(catwalk.first_frame)));
        catwalk.second_frame = remap.at(static_cast<std::size_t>(static_cast<std::int64_t>(catwalk.second_frame)));
    }
}

void WoodMagicImplementation::add_node_tube(std::int32_t slim_first, std::int32_t first_node, std::int32_t second_node, std::int32_t slim_second,
                                    WoodSection const* section) {
    if (first_node < 0) {
        return;
    }
    if (second_node < 0) {
        return;
    }
    if (first_node == second_node) {
        return;
    }
    auto const style_flag = section->options.handrails_color_overridden;
    auto const first_weight = slim_first != 0 ? 0.0f : 0.05334f;
    auto const second_weight = slim_second != 0 ? 0.0f : 0.05334f;
    pending_profile_set = true;
    pending_profile.values[0] = 0.0f;
    pending_profile.values[1] = 0.01905f;
    pending_profile.values[2] = 0.01905f;
    pending_profile.values[3] = first_weight;
    pending_profile.values[4] = second_weight;
    std::int32_t kind_bits = slim_first != 0 ? 5 : 1;
    auto flags = static_cast<std::int32_t>((!style_flag ? 0x40 : 0x20) | kind_bits);
    flags = slim_second != 0 ? flags | 8 : flags;
    append_tube(WoodMagicNodeType::free_node, first_node, WoodMagicNodeType::free_node, second_node, 7, static_cast<std::uint16_t>(flags), 0.0f,
                static_cast<std::int32_t>(section->options.handrails_color));
}

std::int32_t WoodMagicImplementation::add_tube(float width, std::int32_t bent_index, std::int32_t base_flags, WoodMagicNodeType first_type,
                                                 std::int32_t first_node, WoodMagicNodeType second_type, std::int32_t second_node, std::int32_t marker,
                                                 std::uint32_t option_flags,
                                       bool extra_a, bool extra_b, bool extra_c) {
    if ((second_node | first_node) < 0) {
        pending_profile_set = false;
        return -1;
    }
    if (simple_mode == WoodMagicDetail::full && collision_checks && collision_octree != nullptr) {
        auto const first_position = node_position(first_type, first_node);
        auto const second_position = node_position(second_type, second_node);
        if (simple_mode == WoodMagicDetail::full && collision_checks) {
            wood_magic_collision_distance = bents[static_cast<std::size_t>(bent_index)].distance;
            if (collision_octree != nullptr) {
                engine::SceneQueryMode const mode{};
                engine::Ray const ray = {.origin = first_position,
                                         .direction = {.x = second_position.x - first_position.x,
                                                       .y = second_position.y - first_position.y,
                                                       .z = second_position.z - first_position.z}};
                if (collision_octree->root->query_ray(1, &mode, &ray)) {
                    pending_profile_set = false;
                    return -1;
                }
            }
        }
    }
    auto flags = static_cast<std::int32_t>((option_flags & 3) | static_cast<std::uint32_t>(base_flags));
    flags = extra_a ? flags | 4 : flags;
    flags = extra_b ? flags | 8 : flags;
    flags = extra_c ? flags | 0x10 : flags;
    return append_tube(first_type, first_node, second_type, second_node, static_cast<std::uint8_t>(marker), static_cast<std::uint16_t>(flags), width);
}

namespace {
std::int32_t convert_rounding_up(float value) {
    if (value != value) {
        return 0;
    }
    auto const rounded = std::ceil(value);
    if (rounded >= 2147483648.0f) {
        return 0x7fffffff;
    }
    if (rounded <= -2147483648.0f) {
        return static_cast<std::int32_t>(0x80000000u);
    }
    return static_cast<std::int32_t>(rounded);
}

std::int32_t convert_rounding_down(float value) {
    if (value != value) {
        return 0;
    }
    auto const rounded = std::floor(value);
    if (rounded >= 2147483648.0f) {
        return 0x7fffffff;
    }
    if (rounded <= -2147483648.0f) {
        return static_cast<std::int32_t>(0x80000000u);
    }
    return static_cast<std::int32_t>(rounded);
}
}

void WoodMagicImplementation::attach_chord(std::array<std::int32_t, 6> const& layout, std::int32_t bent_index, float x, float z, float heading,
                                             std::int32_t mode, WoodMagicChordSet const* chords, WoodMagicChordSet* result) {
    auto const offset = layout[0];
    auto const count = layout[1];
    auto const first_limit = layout[2];
    auto const second_limit = layout[3];
    auto const third_limit = layout[4];
    auto const fourth_limit = layout[5];
    auto const rotation = -heading;
    auto const ground = terrain->footer_ground_position(false, ignore_water_level, x, z, 1.0f, rotation, 0.0f);
    auto const raised = terrain->footer_ground_position(true, ignore_water_level, x, z, 0.5f, rotation, 0.0f);
    auto height = raised.y - ground.y;
    height = first_gap + height;
    height = ground.y + height;
    height = height - third_gap;
    auto const ratio = height / step;
    auto const wide = convert_rounding_up(ratio);
    if (static_cast<std::uint32_t>(wide) > 0xa6) {
        return;
    }
    std::int32_t found = -1;
    {
        std::int64_t index = 0xa6;
        auto const* entry = &chords->chords[0xa6];
        for (; index != -1; --index, --entry) {
            if (entry->node == -1) {
                continue;
            }
            if (mode != 0) {
                auto const accept = index == 0 || (!entry->is_path_end && !entry->connection_blocked);
                if (!accept) {
                    continue;
                }
            } else if (index != 0 && entry->connection_blocked) {
                continue;
            }
            found = static_cast<std::int32_t>(index);
            break;
        }
    }
    if (found < 1) {
        return;
    }
    ASSERT(static_cast<std::uint32_t>(found) < 0xa7);
    auto const* const anchor = node_at(chords->chords[static_cast<std::uint32_t>(found)].node);
    auto const anchor_ratio = anchor->y / step;
    auto const anchor_height = convert_rounding_down(anchor_ratio);
    if (!(static_cast<std::uint32_t>(anchor_height - 1) <= 0xa5) || wide + offset >= anchor_height) {
        return;
    }
    auto const difference = anchor_height - (wide + offset);
    std::int32_t chosen = 0;
    if (mode < 1 && difference >= first_limit) {
        chosen = anchor_height - first_limit;
    } else if (mode < 2 && difference >= second_limit) {
        chosen = anchor_height - second_limit;
    } else if (mode < 3 && difference >= third_limit) {
        chosen = anchor_height - third_limit;
    } else if (mode > 3 || difference < fourth_limit) {
        return;
    } else {
        chosen = anchor_height - fourth_limit;
    }
    auto lifted = step * static_cast<float>(chosen);
    lifted = lifted + 0.3f;
    engine::Vector3<float> position = {.x = x, .y = lifted, .z = z};
    auto const node = add_node(&position);
    auto const target = chosen + count;
    ASSERT(static_cast<std::uint32_t>(target - 1) < 0xa6);
    add_chord_path(bent_index, result, 0, nullptr, node, 1, chords->chords[static_cast<std::uint32_t>(target)].node, heading, 0.0f, false, -1,
                           true);
}

void WoodMagicImplementation::set_pending_profile(float first, float second, float third, float fourth, float fifth) {
    pending_profile_set = true;
    pending_profile.values = {first, second, third, fourth, fifth};
}

void WoodMagicImplementation::append_beam_tube(std::int32_t first_node, std::int32_t second_node) {
    append_tube(WoodMagicNodeType::free_node, first_node, WoodMagicNodeType::free_node, second_node, 8, 0x2f, 0.0f,
                static_cast<std::int32_t>(0xffa0a0a0));
}

void WoodMagicImplementation::attach_left_chord(std::int32_t bent_index, float x, float z, float heading, std::int32_t mode, WoodMagicChordSet const* chords,
                                        WoodMagicChordSet* result) {
    attach_chord(left_chord_layout, bent_index, x, z, heading, mode, chords, result);
}

void WoodMagicImplementation::attach_right_chord(std::int32_t bent_index, float x, float z, float heading, std::int32_t mode, WoodMagicChordSet const* chords,
                                         WoodMagicChordSet* result) {
    attach_chord(right_chord_layout, bent_index, x, z, heading, mode, chords, result);
}

void WoodMagicImplementation::drop_chord_to_ground(std::int32_t bent_index, float x, float z, std::int32_t lanes, float heading, bool left_side,
                                           engine::Vector3<float> const* direction, WoodMagicChordSet const* chords, WoodMagicChordSet* result) {
    std::int32_t first = -1;
    for (std::int64_t index = 0; index != 0xa7; ++index) {
        if (chords->chords[index].node != -1 && index != 0) {
            first = static_cast<std::int32_t>(index);
            break;
        }
    }
    std::int32_t last = -1;
    {
        std::int64_t index = 0xa6;
        auto const* entry = &chords->chords[0xa6];
        for (; index != -1; --index, --entry) {
            if (entry->node == -1) {
                continue;
            }
            if (index == 0 || (!entry->is_path_end && !entry->connection_blocked)) {
                last = static_cast<std::int32_t>(index);
                break;
            }
        }
    }
    last = last >= 0 ? last : -1;
    auto const target = lanes * 3 + first + 3;
    if (target > last) {
        return;
    }
    auto const& chord = chords->chord_at(target);
    auto const node = chord.node;
    if (node < 0) {
        return;
    }
    if (chord.connection_blocked) {
        return;
    }
    auto const half_spacing = spacing * 0.5f;
    auto const eight_spacing = spacing * 8.0f;
    auto const* const anchor = node_at(node);
    if (!(half_spacing < eight_spacing)) {
        return;
    }
    auto const anchor_y = anchor->y;
    auto const rotation = -heading;
    auto const size = 1.0f;
    auto rate = step * -3.0f;
    rate = rate / spacing;
    auto candidate = half_spacing;
    auto current_x = x;
    auto current_z = z;
    auto const reached = [&]() {
        auto const ground = terrain->footer_ground_position(false, ignore_water_level, current_x, current_z, size, rotation, 0.0f);
        auto const raised = terrain->footer_ground_position(true, ignore_water_level, current_x, current_z, 0.5f, rotation, 0.0f);
        auto height = raised.y - ground.y;
        height = first_gap + height;
        height = ground.y + height;
        height = height - third_gap;
        auto const bound = rate * candidate + anchor_y;
        return height >= bound;
    };
    for (;;) {
        auto const delta_x = candidate * direction->x;
        auto const delta_z = candidate * direction->z;
        if (left_side) {
            current_x = current_x - delta_x;
            current_z = current_z - delta_z;
        } else {
            current_x = delta_x + current_x;
            current_z = delta_z + current_z;
        }
        if (reached()) {
            break;
        }
        candidate = candidate + 0.1f;
        current_z = z;
        current_x = x;
        if (!(candidate < eight_spacing)) {
            return;
        }
    }
    auto const offset = left_side ? -candidate : candidate;
    add_chord_path(bent_index, result, 0, &offset, node, 0, -1, heading, 0.0f, true, -1, true);
}

void WoodMagicImplementation::add_cross_brace(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first, WoodMagicChordSet const* second,
                                      std::int32_t mode) {
    auto const& chord_a = first->chord_at(index);
    auto const node_a = chord_a.node;
    if (node_a < 0) {
        return;
    }
    auto const& chord_b = second->chords[static_cast<std::uint32_t>(index)];
    auto const node_b = chord_b.node;
    if (node_b < 0) {
        return;
    }
    if (chord_a.is_path_end) {
        return;
    }
    if (chord_b.is_path_end) {
        return;
    }
    std::int32_t tube = 0;
    if (thick_posts) {
        auto const weight = (mode & 1) == 0 ? 0.071675f : -0.071675f;
        auto const base_value = simple_mode == WoodMagicDetail::full ? 0.1143f : 0.0f;
        set_pending_profile(base_value, weight, weight, 0.080010004f, 0.080010004f);
        auto const first_tube = add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_a, WoodMagicNodeType::free_node, node_b, 4, 0, false, false, false);
        set_pending_profile(base_value, weight, weight, 0.080010004f, 0.080010004f);
        auto const second_tube = add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_b, WoodMagicNodeType::free_node, node_a, 4, 2, false, false, false);
        if (!catwalk_mode) {
            return;
        }
        add_beam_node(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
        if (!catwalk_mode) {
            return;
        }
        add_beam_node(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
        if (!catwalk_mode) {
            return;
        }
        tube = second_tube;
    } else {
        auto const base_value = simple_mode == WoodMagicDetail::full ? 0.0762f : 0.0f;
        pending_profile_set = true;
        pending_profile.values = {base_value, 0.0f, 0.0f, 0.060007498f, 0.060007498f};
        auto const first_node = (mode & 1) == 0 ? node_a : node_b;
        auto const second_node = (mode & 1) == 0 ? node_b : node_a;
        tube = add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, first_node, WoodMagicNodeType::free_node, second_node, 2, 0, false, false, false);
        if (!catwalk_mode) {
            return;
        }
    }
    add_beam_node(tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
    if (!catwalk_mode) {
        return;
    }
    add_beam_node(tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
}

void WoodMagicImplementation::add_sloped_brace(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first, WoodMagicChordSet const* second,
                                       std::int32_t direction, std::int32_t mode) {
    ASSERT(index > 0);
    auto const& chord_a = first->chord_at(index);
    auto const node_a = chord_a.node;
    if (node_a < 0) {
        return;
    }
    auto const& chord_b = second->chords[static_cast<std::uint32_t>(index)];
    auto const node_b = chord_b.node;
    if (node_b < 0) {
        return;
    }
    if (chord_a.is_path_end) {
        return;
    }
    if (chord_b.is_path_end) {
        return;
    }
    auto const angle_sum = first->angle + second->angle;
    auto const half_angle = angle_sum * 0.5f;
    auto const fund_height = [&](WoodMagicChordSet const* set) {
        auto const fund_node = set->chords[0].node;
        if (fund_node < 0) {
            return 0.0f;
        }
        return fund_node_at(fund_node)->position.y;
    };
    if (thick_posts) {
        auto const weight = (mode & 1) == 0 ? -0.226695f : -0.370045f;
        auto const first_height = weight + node_at(node_a)->y;
        if (first_height < fund_height(first) + second_gap) {
            return;
        }
        auto const second_height = weight + node_at(node_b)->y;
        if (second_height < fund_height(second) + second_gap) {
            return;
        }
        float lower = 0;
        if (half_angle == 0) {
            lower = 0.085725f;
        } else {
            auto const sine = std::sin(half_angle);
            auto const plus = weight * sine + 0.085725f;
            auto const minus = 0.085725f - weight * sine;
            lower = direction < 1 ? plus : minus;
        }
        pending_profile_set = true;
        pending_profile.values = {simple_mode == WoodMagicDetail::full ? lower : 0.0f, weight, weight, 0.1f, 0.1f};
        auto const first_node = direction > 0 ? node_b : node_a;
        auto const second_node = direction > 0 ? node_a : node_b;
        auto const width = direction > 0 ? half_angle : -half_angle;
        auto const tube = add_tube(width, bent_index, 0, WoodMagicNodeType::free_node, first_node, WoodMagicNodeType::free_node, second_node, 3, 0, false, false, false);
        if (!catwalk_mode) {
            return;
        }
        add_beam_node(tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::small_nuts);
        if (!catwalk_mode) {
            return;
        }
        add_beam_node(tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::small_nuts);
        return;
    }
    auto const first_height = node_at(node_a)->y + (-0.14335f);
    if (first_height < fund_height(first) + second_gap) {
        return;
    }
    auto const second_height = node_at(node_b)->y + (-0.14335f);
    if (second_height < fund_height(second) + second_gap) {
        return;
    }
    float base_value = 0;
    if (half_angle == 0) {
        base_value = 0.098425f;
    } else {
        auto const sine = std::sin(half_angle);
        auto const forward_profile_start = sine * -0.14335f + 0.098425f;
        auto const backward_profile_start = sine * 0.14335f + 0.098425f;
        base_value = (direction & 1) == 0 ? forward_profile_start : backward_profile_start;
    }
    pending_profile_set = true;
    pending_profile.values = {simple_mode == WoodMagicDetail::full ? base_value : 0.0f, -0.14335f, -0.14335f, 0.0f, 0.0f};
    auto const first_node = (direction & 1) == 0 ? node_a : node_b;
    auto const second_node = (direction & 1) == 0 ? node_b : node_a;
    auto const width = (direction & 1) == 0 ? -half_angle : half_angle;
    auto const tube = add_tube(width, bent_index, 0, WoodMagicNodeType::free_node, first_node, WoodMagicNodeType::free_node, second_node, 2, 0, false, false, false);
    if (!catwalk_mode) {
        return;
    }
    add_beam_node(tube, 0.02f, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::small_nuts);
}

void WoodMagicImplementation::connect_chords(std::int32_t bent_index, std::int32_t first_index, std::int32_t second_index, WoodMagicChordSet const* first,
                                     WoodMagicChordSet const* second, std::int32_t direction, std::int32_t unused_register, std::uint8_t unused_stack,
                                     std::uint32_t option_flags) {
    static_cast<void>(unused_register);
    static_cast<void>(unused_stack);
    ASSERT(first_index >= 0);
    ASSERT(second_index >= 0);
    auto at_start = first_index == 0;
    auto first_type = WoodMagicNodeType::fund_node;
    auto second_type = WoodMagicNodeType::fund_node;
    std::int32_t first_node = 0;
    std::int32_t second_node = 0;
    auto const take_second = [&]() {
        auto const& chord = second->chord_at(second_index);
        second_node = chord.node;
        if (second_node < 0) {
            return false;
        }
        if (chord.connection_blocked) {
            return false;
        }
        second_type = WoodMagicNodeType::free_node;
        return (second_index | first_index) != 0;
    };
    auto const take_fund = [&]() {
        second_node = second->chords[0].node;
        if (second_node < 0) {
            return false;
        }
        second_type = WoodMagicNodeType::fund_node;
        at_start = true;
        return (second_index | first_index) != 0;
    };
    if (first_index != 0) {
        auto const& chord = first->chord_at(first_index);
        first_node = chord.node;
        if (first_node < 0) {
            return;
        }
        if (chord.connection_blocked) {
            return;
        }
        first_type = WoodMagicNodeType::free_node;
        if (second_index == 0) {
            if (!take_fund()) {
                return;
            }
        } else if (!take_second()) {
            return;
        }
    } else {
        first_node = first->chords[0].node;
        if (first_node < 0) {
            return;
        }
        first_type = WoodMagicNodeType::fund_node;
        if (second_index == 0) {
            if (!take_fund()) {
                return;
            }
        } else if (!take_second()) {
            return;
        }
    }
    auto const second_y = node_position(second_type, second_node).y;
    auto const first_y = node_position(first_type, first_node).y;
    auto const second_fund = second->chords[0].node;
    if (second_fund >= 0) {
        auto const limit = fund_node_at(second_fund)->position.y + 0.5f;
        if (second_y < limit) {
            return;
        }
    }
    auto const first_fund = first->chords[0].node;
    if (first_fund >= 0) {
        auto const limit = fund_node_at(first_fund)->position.y + 0.5f;
        if (first_y < limit) {
            return;
        }
    }
    auto const difference = static_cast<double>(std::fabs(first_y - second_y));
    if (difference < 0x1.0000003333333p-1) {
        return;
    }
    if (second_y < first_y) {
        if (second_index != 0 && second->chords[static_cast<std::uint32_t>(second_index)].is_path_end) {
            return;
        }
    } else if (first_index != 0 && first->chords[static_cast<std::uint32_t>(first_index)].is_path_end) {
        return;
    }
    auto const sum = first->angle + second->angle;
    auto const average = sum * 0.5f;
    std::int32_t tube = 0;
    if (average != 0) {
        if (at_start) {
            return;
        }
        pending_profile_set = true;
        pending_profile.values = {simple_mode == WoodMagicDetail::full ? 0.085725f : 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        auto const forward = direction < 1;
        auto const width = forward ? average : -average;
        tube = add_tube(width, bent_index, 0, forward ? second_type : first_type, forward ? second_node : first_node, forward ? first_type : second_type,
                        forward ? first_node : second_node, 0, option_flags, false, false, false);
        if (!catwalk_mode) {
            return;
        }
    } else {
        auto const thin_post_extent = at_start ? 0.3f : 0.2f;
        auto const thick_post_extent = at_start ? 0.3f : 0.31f;
        auto const half_width = post_width * 0.5f;
        auto const wide_width = static_cast<float>(static_cast<double>(post_width) * 0.9);
        auto const value = !thick_posts ? thin_post_extent : thick_post_extent;
        auto const reach = !thick_posts ? half_width : wide_width;
        auto const lower = static_cast<std::uint32_t>(first_index) < static_cast<std::uint32_t>(second_index);
        auto first_extent = lower ? value : -0.2f;
        auto second_extent = lower ? -0.2f : value;
        if (first_index != 0) {
            auto const flagged = first->chords[static_cast<std::uint32_t>(first_index)].is_path_end;
            first_extent = first_extent - (flagged ? reach : 0.0f);
        }
        if (second_index != 0) {
            auto const flagged = second->chords[static_cast<std::uint32_t>(second_index)].is_path_end;
            second_extent = second_extent - (flagged ? reach : 0.0f);
        }
        auto const first_height = node_position(first_type, first_node).y;
        auto const second_height = node_position(second_type, second_node).y;
        auto const lower_height = lower ? second_height : first_height;
        auto const upper_height = lower ? first_height : second_height;
        auto const top = first_extent + lower_height;
        auto bottom = second_extent + upper_height;
        bottom = step * 0.3f + bottom;
        if (top <= bottom) {
            return;
        }
        float profile_second = 0;
        float profile_third = 0;
        auto tube_first_type = WoodMagicNodeType::fund_node;
        std::int32_t tube_first_node = 0;
        auto tube_second_type = WoodMagicNodeType::fund_node;
        std::int32_t tube_second_node = 0;
        if (direction > 0) {
            profile_second = first_extent;
            profile_third = second_extent;
            tube_first_type = first_type;
            tube_first_node = first_node;
            tube_second_type = second_type;
            tube_second_node = second_node;
        } else {
            profile_second = second_extent;
            profile_third = first_extent;
            tube_first_type = second_type;
            tube_first_node = second_node;
            tube_second_type = first_type;
            tube_second_node = first_node;
        }
        pending_profile_set = true;
        pending_profile.values = {simple_mode == WoodMagicDetail::full ? 0.085725f : 0.0f, profile_second, profile_third, 0.12f,
                                  0.12f};
        tube = add_tube(0.0f, bent_index, 0, tube_first_type, tube_first_node, tube_second_type, tube_second_node, 0, option_flags, false, false, false);
        if (!catwalk_mode) {
            return;
        }
    }
    add_beam_node(tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::small_nuts);
    if (!catwalk_mode) {
        return;
    }
    add_beam_node(tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::small_nuts);
}

void WoodMagicImplementation::add_leg_brace(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first, WoodMagicChordSet const* second,
                                    std::uint32_t option_flags) {
    ASSERT(index > 0);
    auto const& chord = first->chord_at(index);
    auto const node_a = chord.node;
    if (node_a < 0) {
        return;
    }
    auto const prior = index - 1;
    std::int32_t node_b = 0;
    std::int32_t node_fund = 0;
    if (prior != 0) {
        auto const& prior_chord = second->chords[static_cast<std::uint32_t>(prior)];
        node_b = prior_chord.node;
        if (node_b < 0) {
            return;
        }
        if (prior_chord.is_path_end) {
            return;
        }
        node_fund = -1;
        if (chord.connection_blocked) {
            return;
        }
    } else {
        node_fund = second->chords[0].node;
        if (node_fund < 0) {
            return;
        }
        node_b = -1;
        if (chord.connection_blocked) {
            return;
        }
    }
    auto const base = prior == 0 ? 0.5f : 0.4f;
    float lowered = 0;
    if (chord.is_path_end) {
        lowered = static_cast<float>(static_cast<double>(post_width) * -0.5 + (-0x1.99999ap-2));
    } else {
        lowered = -0.4f;
    }
    auto const top = lowered + elements.nodes[static_cast<std::size_t>(node_a)].y;
    auto const reference_y = prior != 0 ? node_at(node_b)->y : fund_node_at(node_fund)->position.y;
    auto bottom = base + reference_y;
    bottom = step * 0.3f + bottom;
    if (top <= bottom) {
        return;
    }
    pending_profile_set = true;
    pending_profile.values = {simple_mode == WoodMagicDetail::full ? 0.0635f : 0.0f, lowered, base, 0.12f, 0.12f};
    auto const tube = prior != 0 ? add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_a, WoodMagicNodeType::free_node, node_b, 0, option_flags, false, false, false)
                                 : add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_a, WoodMagicNodeType::fund_node, node_fund, 0, option_flags, false, false, false);
    if (!catwalk_mode) {
        return;
    }
    add_beam_node(tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::small_nuts);
    if (!catwalk_mode) {
        return;
    }
    add_beam_node(tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::small_nuts);
}

void WoodMagicImplementation::add_leg_brace_pair(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first,
                                         WoodMagicChordSet const* second, std::uint32_t option_flags, std::int32_t mode) {
    ASSERT(index > 0);
    auto const& chord = first->chord_at(index);
    auto const node_a = chord.node;
    if (node_a < 0) {
        return;
    }
    auto const prior = index - 1;
    std::int32_t node_b = 0;
    std::int32_t node_fund = 0;
    if (prior != 0) {
        auto const& prior_chord = second->chords[static_cast<std::uint32_t>(prior)];
        node_b = prior_chord.node;
        if (node_b < 0) {
            return;
        }
        if (prior_chord.is_path_end) {
            return;
        }
        node_fund = -1;
        if (chord.connection_blocked) {
            return;
        }
    } else {
        node_fund = second->chords[0].node;
        if (node_fund < 0) {
            return;
        }
        node_b = -1;
        if (chord.connection_blocked) {
            return;
        }
    }
    auto const base = prior == 0 ? 0.5f : 0.0f;
    float widened = 0;
    if (chord.is_path_end) {
        widened = static_cast<float>(static_cast<double>(post_width) * -1.3 + 0.0);
    }
    auto const weight = (mode & 1) == 0 ? 0.071675f : -0.071675f;
    auto const lowered = weight + widened;
    auto const raised = base + weight;
    auto const top = lowered + elements.nodes[static_cast<std::size_t>(node_a)].y;
    auto const reference_y = prior != 0 ? node_at(node_b)->y : fund_node_at(node_fund)->position.y;
    auto bottom = raised + reference_y;
    bottom = step * 0.3f + bottom;
    if (top <= bottom) {
        return;
    }
    pending_profile_set = true;
    pending_profile.values = {simple_mode == WoodMagicDetail::full ? 0.0635f : 0.0f, lowered, raised, 0.12f, 0.12f};
    if (prior != 0) {
        add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_a, WoodMagicNodeType::free_node, node_b, 0, option_flags, false, false, false);
    } else {
        add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_a, WoodMagicNodeType::fund_node, node_fund, 0, option_flags, false, false, false);
    }
    pending_profile_set = true;
    pending_profile.values = {simple_mode == WoodMagicDetail::full ? -0.0635f : 0.0f, lowered, raised, 0.12f, 0.12f};
    if (prior != 0) {
        add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_a, WoodMagicNodeType::free_node, node_b, 0, option_flags, false, false, false);
    } else {
        add_tube(0.0f, bent_index, 0, WoodMagicNodeType::free_node, node_a, WoodMagicNodeType::fund_node, node_fund, 0, option_flags, false, false, false);
    }
}

void WoodMagicImplementation::connect_bents() {
    auto const element_count = static_cast<std::int32_t>(bents.size());
    if (element_count == 0) {
        return;
    }
    if (element_count < 2) {
        return;
    }
    auto const last = element_count - 1;
    for (std::int64_t position = 0; static_cast<std::int32_t>(last) > static_cast<std::int32_t>(position); position += 2) {
        std::int32_t previous = 0;
        std::int32_t next = 0;
        std::int32_t after = 0;
        if (bents.empty()) {
            previous = -1;
            next = -1;
            after = -1;
            if (static_cast<std::uint64_t>(position) == 0xffffffffu) {
                continue;
            }
        } else {
            auto const maximum = static_cast<std::int32_t>(bents.size()) - 1;
            if (maximum == 0) {
                previous = 0;
                next = 0;
                after = 0;
                if (position == 0) {
                    continue;
                }
            } else if (closed_circuit) {
                ASSERT(maximum > 0);
                auto const modulus = static_cast<std::int64_t>(maximum);
                previous = static_cast<std::int32_t>(((position - 2) % modulus + modulus) % modulus);
                next = static_cast<std::int32_t>((position + 2) % modulus);
                after = static_cast<std::int32_t>((position + 4) % modulus);
                if (static_cast<std::uint64_t>(position) == static_cast<std::uint32_t>(next)) {
                    continue;
                }
            } else {
                previous = position > 2 ? static_cast<std::int32_t>(std::min<std::int64_t>(position - 2, maximum)) : 0;
                next = static_cast<std::int32_t>(std::min<std::int64_t>(position + 2, maximum));
                after = static_cast<std::int32_t>(std::min<std::int64_t>(position + 4, maximum));
                if (static_cast<std::uint64_t>(position) == static_cast<std::uint32_t>(next)) {
                    continue;
                }
            }
        }
        auto const& previous_bent = bents.at(static_cast<std::size_t>(static_cast<std::int64_t>(previous)));
        auto const& current_bent = bents.at(static_cast<std::size_t>(position));
        auto const& next_bent = bents.at(static_cast<std::size_t>(static_cast<std::int64_t>(next)));
        auto const& after_bent = bents.at(static_cast<std::size_t>(static_cast<std::int64_t>(after)));
        auto const* const section = &sections.at(static_cast<std::size_t>(static_cast<std::int64_t>(current_bent.style_index)));
        auto const at_previous = static_cast<std::uint64_t>(position) == static_cast<std::uint32_t>(previous);
        auto const next_is_after = next == after;
        add_node_tube(at_previous ? 0 : (previous_bent.first_node >= 0 ? 1 : 0), current_bent.first_node, next_bent.first_node,
                      next_is_after ? 0 : (after_bent.first_node >= 0 ? 1 : 0), section);
        add_node_tube(at_previous ? 0 : (previous_bent.second_node >= 0 ? 1 : 0), current_bent.second_node, next_bent.second_node,
                      next_is_after ? 0 : (after_bent.second_node >= 0 ? 1 : 0), section);
        auto const third = current_bent.third_node;
        if (third >= 0) {
            auto const next_third = next_bent.third_node;
            if (next_third >= 0 && third != next_third) {
                append_beam_tube(third, next_third);
            }
        }
        auto const fourth = current_bent.fourth_node;
        auto const next_fourth = next_bent.fourth_node;
        if (fourth >= 0 && next_fourth >= 0 && fourth != next_fourth) {
            append_beam_tube(fourth, next_fourth);
        }
    }
}

std::int32_t WoodMagicImplementation::add_foot_node(std::int32_t bent_index, WoodMagicBent const* bent, std::int32_t const* node_index, std::int32_t on_right_side,
                                            float heading, float size, double angle_degrees) {
    auto const node = *node_index;
    if (node < 0) {
        return -1;
    }
    auto const* const anchor = node_at(node);
    engine::Vector3<float> position = *anchor;
    auto const spacing_value = spacing;
    auto const wide_spacing = static_cast<double>(spacing_value);
    auto tilt = std::tan(engine::radians(angle_degrees));
    tilt = tilt * wide_spacing;
    auto const offset = static_cast<float>(tilt);
    auto const offset_x = offset * 0.0f;
    auto const lowered_x = position.x - offset_x;
    auto const lowered_y = position.y - offset;
    auto const lowered_z = position.z - offset_x;
    auto const shift_x = spacing_value * bent->right.x;
    auto const shift_y = spacing_value * bent->right.y;
    auto const shift_z = spacing_value * bent->right.z;
    float x = 0;
    float y = 0;
    float z = 0;
    if (on_right_side != 0) {
        x = lowered_x + shift_x;
        y = lowered_y + shift_y;
        z = lowered_z + shift_z;
    } else {
        x = lowered_x - shift_x;
        y = lowered_y - shift_y;
        z = lowered_z - shift_z;
    }
    position = {.x = x, .y = y, .z = z};
    auto const rotation = -heading;
    auto const ground = terrain->footer_ground_position(false, ignore_water_level, x, z, 1.0f, rotation, 0.0f);
    auto const raised = terrain->footer_ground_position(true, ignore_water_level, x, z, 0.5f, rotation, 0.0f);
    auto height = raised.y - ground.y;
    height = first_gap + height;
    height = ground.y + height;
    height = height - third_gap;
    auto const margin = y - second_gap;
    if (margin < height) {
        engine::Vector3<float> const lifted = {.x = position.x, .y = second_gap + height, .z = position.z};
        auto const lifted_node = add_node(&lifted);
        WoodMagicChordSet chords;
        chords.used = true;
        chords.reset_wood_chord_set();
        add_chord_path(bent_index, &chords, 1, nullptr, lifted_node, 1, *node_index, heading, size, false, -1, true);
        return -1;
    }
    auto best_distance = FLT_MAX;
    auto best_height = y;
    for (std::int32_t candidate = 1; candidate != 0xa7; ++candidate) {
        auto level = step * static_cast<float>(candidate);
        level = level + 0.26f;
        if (level < y) {
            continue;
        }
        auto const distance = std::fabs(level - y);
        if (distance < best_distance) {
            best_distance = distance;
            best_height = level;
        }
    }
    auto const final_distance = std::fabs(best_height - y);
    if (final_distance < step * 0.5f) {
        position.y = best_height;
    }
    return add_node(&position);
}

void WoodMagicImplementation::add_chord_path(std::int32_t bent_index, WoodMagicChordSet* chords, std::int32_t start_flag, float const* offset, std::int32_t node,
                                     std::int32_t node_connectable, std::int32_t end_node, float heading, float size, bool end_node_connectable,
                                     std::int64_t last_node, bool last_node_connectable) {
    chords->reset_wood_chord_set();
    if (node < 0) {
        return;
    }
    auto const stack_node = static_cast<std::int32_t>(last_node);
    auto position = elements.nodes[static_cast<std::size_t>(node)];
    float offset_x = 0;
    float offset_z = 0;
    if (offset != nullptr) {
        auto const& bent = bents[static_cast<std::size_t>(bent_index)];
        auto const factor = *offset;
        offset_x = factor * bent.right.x;
        offset_z = factor * bent.right.z;
        position.x = offset_x + position.x;
        position.z = offset_z + position.z;
    }
    auto const original_y = position.y;
    auto const rotation = -heading;
    auto const ground = terrain->footer_ground_position(false, ignore_water_level, position.x, position.z, 1.0f, rotation, 0.0f);
    auto const raised = terrain->footer_ground_position(true, ignore_water_level, position.x, position.z, 0.5f, rotation, 0.0f);
    auto const pop_tubes = [&](std::int32_t count) {
        for (; count >= 1; --count) {
            ASSERT(!elements.tubes.empty());
            ASSERT(elements.tubes.back().used_beam_nodes == 0);
            elements.tubes.pop_back();
        }
    };
    auto const pop_fund = [&]() {
        ASSERT(!elements.funds.empty());
        elements.funds.pop_back();
    };
    auto const reset_chords = [&](std::int32_t count) {
        for (std::int32_t index = 0; index < count; ++index) {
            auto& chord = chords->chords[static_cast<std::uint32_t>(index)];
            chord.node = -1;
            chord.is_path_end = false;
            chord.connection_blocked = false;
        }
    };
    std::int32_t pushed = 0;
    std::int32_t fund_index = -1;
    std::int32_t previous = -1;
    std::int64_t filled = 0;
    float tail_profile = 0;
    if (!ground_path_disabled) {
        auto height = raised.y - ground.y;
        height = first_gap + height;
        height = ground.y + height;
        auto const floor_height = height - third_gap;
        auto const ceiling_height = second_gap + floor_height;
        if (ceiling_height <= original_y) {
            position.y = ceiling_height;
            fund_index = add_fund_node(&position, heading, 0.0f);
            if (fund_index >= 0) {
                chords->chords[0].node = fund_index;
                chords->used = true;
            }
            auto const remaining = original_y - floor_height;
            if (offset != nullptr) {
                auto const angle = std::atan2(*offset, remaining);
                if (angle != 0) {
                    chords->used = true;
                }
                chords->angle = angle;
            }
            auto const upper = original_y + -0.25f;
            auto const slope_enabled = remaining > 0x1p-22f && offset != nullptr;
            auto tail_flag = true;
            std::int32_t previous_node = -1;
            for (std::int64_t index = 1; index != 0xa7; ++index) {
                auto const level = step * static_cast<float>(index);
                if (!(level > ceiling_height)) {
                    continue;
                }
                if (level > upper) {
                    break;
                }
                engine::Vector3<float> point = position;
                if (slope_enabled) {
                    auto const fraction = (level - floor_height) / remaining;
                    auto const limited = std::fmin(fraction, 1.0f);
                    auto const factor = fraction > 0 ? limited : 0.0f;
                    point.x = point.x - offset_x * factor;
                    point.z = point.z - offset_z * factor;
                }
                point.y = level;
                auto const created = add_node(&point);
                chords->chords[static_cast<std::uint32_t>(index)].node = created;
                chords->used = true;
                auto const tail = tail_flag ? 0.0f : leg_profile_end;
                pending_profile_set = true;
                pending_profile.values = {0.0f, 0.0f, 0.0f, 0.0f, tail};
                auto const tube = previous_node >= 0 ? add_tube(heading, bent_index, 0, WoodMagicNodeType::free_node, created, WoodMagicNodeType::free_node, previous_node, 1, 0, true, false, true)
                                                     : add_tube(heading, bent_index, 0, WoodMagicNodeType::free_node, created, WoodMagicNodeType::fund_node, fund_index, 1, 0, true, false, true);
                if (tube >= 0) {
                    ++pushed;
                    tail_flag = true;
                } else {
                    pop_tubes(pushed);
                    if (fund_index >= 0) {
                        pop_fund();
                    }
                    reset_chords(static_cast<std::int32_t>(index));
                    tail_flag = false;
                    pushed = 0;
                    fund_index = -1;
                }
                filled = index;
                previous_node = created;
            }
            previous = previous_node;
            tail_profile = tail_flag ? 0.0f : leg_profile_end;
        }
    }
    auto const both_negative = (end_node & stack_node) < 0;
    auto const end_valid = end_node >= 0;
    auto const inverse = start_flag == 0;
    pending_profile_set = true;
    pending_profile.values = {0.0f, 0.0f, 0.0f, both_negative ? size : 0.0f, tail_profile};
    auto const flags_byte = inverse || !both_negative;
    auto ok = false;
    if (previous >= 0) {
        ok = add_tube(heading, bent_index, 0, WoodMagicNodeType::free_node, node, WoodMagicNodeType::free_node, previous, 1, 0, flags_byte, false, true) >= 0;
    } else if (fund_index >= 0) {
        ok = add_tube(heading, bent_index, 0, WoodMagicNodeType::free_node, node, WoodMagicNodeType::fund_node, fund_index, 1, 0, flags_byte, false, true) >= 0;
    }
    if (ok) {
        ++pushed;
    }
    auto next_index = static_cast<std::int32_t>(filled) + 1;
    if (filled <= 0xa5) {
        auto& slot = chords->chords[static_cast<std::uint32_t>(next_index)];
        slot.node = node;
        slot.is_path_end = true;
        slot.connection_blocked = node_connectable == 0;
        chords->used = true;
    }
    auto chain_node = node;
    auto last_ok = true;
    auto proceed_to_end = false;
    auto const reset_after_failure = [&](std::int32_t tubes_to_pop, std::int32_t limit) {
        pop_tubes(tubes_to_pop);
        if (fund_index >= 0) {
            pop_fund();
        }
        auto const count = limit < 0xa7 ? limit : 0xa7;
        if (count >= 1) {
            reset_chords(count);
        }
    };
    auto tail_end = 0.0f;
    if (ok) {
        if (end_valid) {
            proceed_to_end = true;
        } else {
            last_ok = true;
            if (stack_node < 0) {
                return;
            }
        }
    } else {
        reset_after_failure(pushed, next_index);
        if (end_valid) {
            pushed = 0;
            tail_end = leg_profile_end;
            fund_index = -1;
            proceed_to_end = true;
        } else {
            last_ok = false;
            pushed = 0;
            fund_index = -1;
            if (stack_node < 0) {
                return;
            }
        }
    }
    if (proceed_to_end) {
        auto const nonnegative = stack_node >= 0;
        auto const extra_a = nonnegative || inverse;
        pending_profile_set = true;
        pending_profile.values = {0.0f, 0.0f, 0.0f, nonnegative ? 0.0f : size, tail_end};
        auto const result = add_tube(heading, bent_index, 0, WoodMagicNodeType::free_node, end_node, WoodMagicNodeType::free_node, node, 1, 0, extra_a, ok, true);
        auto const pushed_now = pushed + (result >= 0 ? 1 : 0);
        auto const end_index = static_cast<std::int32_t>(filled) + 2;
        if (next_index <= 0xa5) {
            auto& slot = chords->chords[static_cast<std::uint32_t>(end_index)];
            slot.node = end_node;
            slot.is_path_end = true;
            slot.connection_blocked = !end_node_connectable;
            chords->used = true;
        }
        if (result >= 0) {
            ++pushed;
            last_ok = true;
        } else {
            reset_after_failure(pushed_now, end_index);
            pushed = 0;
            fund_index = -1;
            last_ok = false;
        }
        chain_node = end_node;
        next_index = end_index;
        if (!nonnegative) {
            return;
        }
    }
    auto const tail_last = last_ok ? 0.0f : leg_profile_end;
    pending_profile_set = true;
    pending_profile.values = {0.0f, 0.0f, 0.0f, size, tail_last};
    auto const result = add_tube(heading, bent_index, 0, WoodMagicNodeType::free_node, stack_node, WoodMagicNodeType::free_node, chain_node, 1, 0, inverse, last_ok, true);
    auto const final_index = next_index + 1;
    if (next_index <= 0xa5) {
        auto& slot = chords->chords[static_cast<std::uint32_t>(final_index)];
        slot.node = stack_node;
        slot.is_path_end = true;
        slot.connection_blocked = !last_node_connectable;
        chords->used = true;
    }
    if (result >= 0) {
        return;
    }
    if (pushed >= 1) {
        pop_tubes(pushed);
    }
    if (fund_index >= 0) {
        pop_fund();
    }
    auto const count = final_index < 0xa7 ? final_index : 0xa7;
    if (count >= 1) {
        reset_chords(count);
    }
}

float WoodMagicImplementation::bent_heading(std::int32_t index) const {
    auto const size = bents.size();
    auto const wide_index = static_cast<std::int64_t>(index);
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(wide_index), size);
    auto const count = static_cast<std::int32_t>(size);
    std::int32_t next = 0;
    std::int32_t previous = 0;
    if (closed_circuit) {
        next = index == count - 1 ? (count - 1 > 0 ? 1 : 0) : index + 1;
        if (index == 0) {
            previous = (count > 2 ? count : 2) - 2;
        } else {
            previous = index - 1;
            if (previous < 0) {
                return 0;
            }
        }
    } else {
        next = index + 1 != count ? index + 1 : index;
        previous = (index > 1 ? index : 1) - 1;
    }
    if (previous >= count) {
        return 0;
    }
    if (next < 0) {
        return 0;
    }
    if (next >= count || previous == next) {
        return 0;
    }
    auto const& next_bent = bents[static_cast<std::uint32_t>(next)];
    auto const& previous_bent = bents[static_cast<std::uint32_t>(previous)];
    auto const delta_x = next_bent.position.x - previous_bent.position.x;
    auto const delta_z = next_bent.position.z - previous_bent.position.z;
    return static_cast<float>(std::atan2(delta_x, delta_z));
}

void WoodMagicImplementation::build_sections() {
    auto* const coaster = const_cast<NLCoaster*>(track->coaster());
    auto* const supports = coaster->supports.get();
    coaster->refresh_support_option_flags();
    auto& segments = track->segmentation.segments;
    WoodSection current;
    current.options = {.handrails_color = 0xffffffff, .catwalk_color = 0xffffffff};
    WoodSection candidate;
    candidate.options = {.handrails_color = 0xffffffff, .catwalk_color = 0xffffffff};
    auto const segment_total = static_cast<std::int32_t>(segments.size());
    sections.clear();
    if (segment_total >= 1) {
        auto is_first = true;
        for (std::uint64_t position = 0; position != static_cast<std::uint32_t>(segment_total); ++position) {
            auto* const segment = track->segmentation.segments.data()[position];
            auto& options = candidate.options;
            options.station_flag = false;
            auto const* const section = segment->section;
            auto const section_type = section->settings.type;
            auto station_mode = false;
            if (section_type == SectionType::station) {
                if (section->settings.station_display >= StationBuildingOption::with_gates) {
                    station_mode = true;
                } else {
                    options.station_flag = true;
                }
            } else if (section_type == SectionType::storage &&section->settings.storage_building == 1) {
                options.station_flag = true;
            }
            auto const& segment_settings = segment->settings;
            options.catwalk_color_overridden = segment_settings.overrides_catwalk_color;
            options.handrails_color_overridden = segment_settings.overrides_handrails_color;
            options.handrails_color = segment_settings.overrides_handrails_color ? segment_settings.handrails_color : handrails_color;
            options.catwalk_color = segment_settings.overrides_catwalk_color ? segment_settings.catwalk_color : catwalk_color;
            auto const flags = segment_settings.wooden_support_flags;
            WoodenBentSpacing bent_spacing;
            if (has_flag(flags, WoodenSupportFlag::individual)) {
                options.left_handrails = has_flag(flags, WoodenSupportFlag::left_handrails);
                options.right_handrails = has_flag(flags, WoodenSupportFlag::right_handrails);
                options.left_catwalks = has_flag(flags, WoodenSupportFlag::left_catwalks);
                options.right_catwalks = has_flag(flags, WoodenSupportFlag::right_catwalks);
                options.left_wide_supports = has_flag(flags, WoodenSupportFlag::left_wide_supports);
                options.right_wide_supports = has_flag(flags, WoodenSupportFlag::right_wide_supports);
                options.enable_supports = has_flag(flags, WoodenSupportFlag::enable_supports);
                options.collision_detection = has_flag(flags, WoodenSupportFlag::collision_detection);
                bent_spacing = wooden_bent_spacing(flags);
            } else {
                auto const& support_options = supports->options;
                options.left_handrails = support_options.left_handrails;
                options.right_handrails = support_options.right_handrails;
                options.left_catwalks = support_options.left_catwalks;
                options.right_catwalks = support_options.right_catwalks;
                options.left_wide_supports = support_options.left_wide_supports;
                options.right_wide_supports = support_options.right_wide_supports;
                options.enable_supports = support_options.enable_supports;
                options.collision_detection = support_options.collision_detection;
                bent_spacing = support_options.bent_spacing;
            }
            options.bent_spacing = bent_spacing;
            auto overridden = segment_settings.has_tunnel();
            options.overridden = overridden;
            if (options.station_flag) {
                overridden = false;
                options.left_handrails = false;
                options.right_handrails = false;
                options.left_catwalks = false;
                options.right_catwalks = false;
                options.enable_supports = false;
                options.left_wide_supports = false;
                options.right_wide_supports = false;
                options.overridden = false;
            }
            if (station_mode || overridden) {
                options.left_handrails = false;
                options.right_handrails = false;
                options.left_catwalks = false;
                options.right_catwalks = false;
            }
            if (is_first) {
                sections.push_back(candidate);
            } else if (options_differ(&candidate.options, &current.options)) {
                sections.push_back(candidate);
            }
            add_track_range(sections.back().ranges, segment->range);
            current = candidate;
            is_first = false;
        }
    }
    for (auto remaining = sections.size(); remaining != 0; --remaining) {
        if (sections[remaining - 1].ranges.size() == 1) {
            continue;
        }
        sections.erase(sections.begin() + static_cast<std::ptrdiff_t>(remaining - 1));
    }
}

namespace {
constexpr std::uint64_t TRACE_POINT_LIMIT = 0x7ffffffd;

constexpr double STATION_SHIFT = 0x1.47b890ccccccdp-4;

constexpr double HORIZONTAL_LIMIT = 0.00001;

constexpr double ZERO_ANGLE_SINE = 0.0;

double wrapped_distance(double distance, double track_length, bool closed) {
    return distance - (distance >= track_length && closed ? track_length : 0.0);
}

struct TrackFrames {
    engine::Matrix4x3rm<double> track_frame;
    engine::Matrix4x3rm<double> first;
    engine::Matrix4x3rm<double> second;
    engine::Matrix4x3rm<double> third;
    engine::Matrix4x3rm<double> fourth;
    engine::Matrix4x3rm<double> fifth;
};
}

void WoodMagicImplementation::build_trace_maps() {
    auto const section_total = sections.size();
    if (section_total >= INT32_MAX) {
        engine::throw_runtime_exception("too many segments");
    }
    bents.clear();
    auto* const base_track = track;
    auto const track_length = base_track->trace_length(TrackTrace::center);
    std::vector<double> horizontal_distances;
    std::vector<double> section_distances;
    auto const last_section = static_cast<std::uint64_t>(static_cast<std::uint32_t>(section_total) - 1u);
    std::uint64_t appended = 0;
    TrackFrames frames;
    if (static_cast<std::uint32_t>(section_total) != 0) {
        for (std::uint64_t index = 0; index != section_total; ++index) {
            std::uint64_t previous_index;
            if (index != 0) {
                previous_index = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(index) - 1u)));
            } else {
                auto const wrapped_previous = !closed_circuit ? 0u : static_cast<std::uint32_t>(last_section);
                previous_index = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(wrapped_previous)));
            }
            auto* const section = &sections.at(index);
            ASSERT(section->ranges.size() == 1);
            auto const section_start = section->ranges.front().start_distance(TrackTrace::center);
            ASSERT_VECTOR_INDEX(0, section->ranges.size());
            auto const section_length = section->ranges.front().length(TrackTrace::center);
            auto const bent_spacing = section->options.bent_spacing;
            auto bent_distance = bent_spacing == WoodenBentSpacing::six_and_a_quarter_feet ? 0x1.e7ae147ae147ap-1 : 1.3716;
            bent_distance = bent_spacing == WoodenBentSpacing::four_and_a_half_feet ? 0.6858 : bent_distance;
            auto const scaled_distance = bent_distance * static_cast<double>(bent_distance_scale);
            auto const quotient = section_length / scaled_distance;
            auto const floored = std::floor(quotient);
            if (floored >= 2147483645.0) {
                engine::throw_runtime_exception("too long section");
            }
            auto const section_bents = engine::saturating_truncation(floored);
            std::int32_t point_count = section_bents + 1;
            if (section_bents < 1 && section_length > 0.0) {
                point_count = 2;
            }
            horizontal_distances.clear();
            horizontal_distances.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(point_count)));
            section_distances.clear();
            section_distances.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(point_count)));
            if (point_count >= 1) {
                auto const sample_step = section_length / static_cast<double>(point_count - 1);
                double accumulated = 0.0;
                double x = 0.0;
                double z = 0.0;
                bool first_sample = true;
                for (std::int32_t sample = 0; sample != point_count; ++sample) {
                    auto const previous_x = x;
                    auto const previous_z = z;
                    auto const offset = sample + 1 == point_count ? section_length : sample_step * static_cast<double>(sample);
                    auto const distance = wrapped_distance(section_start + offset, track_length, closed_circuit);
                    auto const coord = base_track->step_coord_from_distance(TrackTrace::center, distance, nullptr, nullptr);
                    base_track->matrix_at(TrackTrace::center, coord, true, frames.track_frame);
                    frames.track_frame.rows[1][3] = frames.track_frame.rows[1][3] - static_cast<double>(third_gap);
                    x = frames.track_frame.rows[0][3];
                    z = frames.track_frame.rows[2][3];
                    if (!first_sample) {
                        auto const delta_x = x - previous_x;
                        auto const square_x = delta_x * delta_x;
                        auto const delta_z = z - previous_z;
                        auto const square_z = delta_z * delta_z;
                        accumulated = accumulated + std::sqrt(square_x + square_z);
                    }
                    horizontal_distances.push_back(accumulated);
                    section_distances.push_back(offset);
                    first_sample = false;
                }
            }
            ASSERT(horizontal_distances.size() == section_distances.size());
            if (horizontal_distances.size() < 2) {
                continue;
            }
            auto const total_horizontal = horizontal_distances.back();
            auto const bent_quotient = total_horizontal / bent_distance;
            auto rounded = engine::saturating_truncation(bent_quotient + (bent_quotient >= 0.0 ? 0.5 : -0x1.ffffffffffffcp-2));
            if ((rounded & 1) != 0) {
                rounded = bent_quotient < static_cast<double>(rounded) ? rounded - 1 : rounded + 1;
            }
            auto const even_count = rounded == 0 ? 2 : rounded;
            auto const bent_count = even_count + (!closed_circuit && index == last_section ? 1 : 0);
            if (bent_count - 1 < 0) {
                continue;
            }
            auto const bent_step = total_horizontal / static_cast<double>(even_count);
            auto const previous_masked = static_cast<std::uint64_t>(static_cast<std::uint32_t>(previous_index));
            auto const* const previous_section = &sections.at(previous_index);
            auto const limit = appended > TRACE_POINT_LIMIT ? appended : TRACE_POINT_LIMIT;
            for (std::int32_t bent_index = 0; bent_index != bent_count; ++bent_index) {
                auto const target = bent_index == even_count ? total_horizontal : bent_step * static_cast<double>(bent_index);
                double interpolated = 0.0;
                auto const found = std::lower_bound(horizontal_distances.begin(), horizontal_distances.end(), target);
                if (found != horizontal_distances.begin()) {
                    interpolated = section_length;
                    if (found != horizontal_distances.end()) {
                        auto const position = static_cast<std::size_t>(found - horizontal_distances.begin());
                        auto const lower = horizontal_distances[position - 1];
                        auto const upper = horizontal_distances[position];
                        auto const interval = upper - lower;
                        double fraction = 0.0;
                        if (!(interval < 0x1p-22)) {
                            auto const ratio = (target - lower) / interval;
                            auto const clamped = std::fmin(ratio, 1.0);
                            fraction = ratio > 0.0 ? clamped : 0.0;
                        }
                        auto const remaining = 1.0 - fraction;
                        auto const upper_part = fraction * section_distances[position];
                        interpolated = section_distances[position - 1] * remaining + upper_part;
                    }
                }
                auto const section_position = section_start + interpolated;
                auto distance = wrapped_distance(section_position, track_length, closed_circuit);
                bool after_station;
                bool before_station;
                if (!closed_circuit) {
                    if (index == 0 && bent_index == 0) {
                        after_station = true;
                        before_station = false;
                    } else {
                        after_station = false;
                        before_station = index == last_section && static_cast<std::uint32_t>(bent_index) == static_cast<std::uint32_t>(bent_count - 1);
                    }
                } else {
                    after_station = false;
                    before_station = false;
                }
                auto const interior = bent_index != 0 || index == previous_masked;
                if (!interior) {
                    auto const previous_station = previous_section->options.station_flag;
                    auto const current_station = section->options.station_flag;
                    if (previous_station != 0 && current_station == 0) {
                        after_station = true;
                    } else {
                        before_station = (previous_station == 0 && current_station != 0) || before_station;
                    }
                }
                if (before_station) {
                    distance = after_station ? distance : distance + -STATION_SHIFT;
                } else if (after_station) {
                    distance = distance + STATION_SHIFT;
                }
                auto const coord = base_track->step_coord_from_distance(TrackTrace::center, distance, nullptr, nullptr);
                base_track->rail_segment_frames(&coord.value, &frames.track_frame, &frames.first, &frames.second, &frames.third, &frames.fourth,
                                                &frames.fifth);
                frames.track_frame.rows[1][3] = frames.track_frame.rows[1][3] - static_cast<double>(third_gap);
                frames.first.rows[1][3] = frames.first.rows[1][3] - static_cast<double>(third_gap);
                if (appended == limit) {
                    engine::throw_runtime_exception("too many trace points");
                }
                auto& bent = bents.emplace_back();
                bent.style_index = -1;
                bent.front.length = 0.0f;
                bent.first_node = -1;
                bent.second_node = -1;
                bent.third_node = -1;
                bent.fourth_node = -1;
                bent.back.length = 0.0f;
                bent.has_front_post_end = false;
                bent.has_back_post_end = false;
                bent.step_coord = coord;
                bent.distance = distance;
                bent.frame = frames.first;
                bent.position = {.x = frames.track_frame.rows[0][3], .y = frames.track_frame.rows[1][3], .z = frames.track_frame.rows[2][3]};
                auto const axis_x = frames.first.rows[0][2];
                auto const axis_z = frames.first.rows[2][2];
                auto const horizontal_axis = std::sqrt(axis_x * axis_x + axis_z * axis_z);
                double direction_x = 0;
                double direction_z = 0;
                if (!(horizontal_axis < HORIZONTAL_LIMIT)) {
                    direction_x = -axis_x / horizontal_axis;
                    direction_z = -axis_z / horizontal_axis;
                }
                auto const side_x = static_cast<float>(direction_x * QUARTER_TURN_COSINE - direction_z);
                auto const scaled_side_z = direction_z * QUARTER_TURN_COSINE;
                auto const side_z = static_cast<float>(direction_x + scaled_side_z);
                bent.right.x = side_x;
                bent.right.y = 0.0f;
                bent.right.z = side_z;
                double forward_direction_x = 0;
                double forward_direction_z = 0;
                if (!(horizontal_axis < HORIZONTAL_LIMIT)) {
                    forward_direction_x = -axis_x / horizontal_axis;
                    forward_direction_z = -axis_z / horizontal_axis;
                }
                auto const scaled_forward_z = forward_direction_z * ZERO_ANGLE_SINE;
                bent.forward.x = static_cast<float>(forward_direction_x - scaled_forward_z);
                bent.forward.y = 0.0f;
                bent.forward.z = static_cast<float>(forward_direction_x * ZERO_ANGLE_SINE + forward_direction_z);
                bent.style_index = static_cast<std::int32_t>(index);
                bent.rotation = static_cast<float>(horizontal_roll_angle(frames.first));
                auto const track_axis_x = frames.track_frame.rows[0][2];
                auto const track_axis_z = frames.track_frame.rows[2][2];
                auto const track_horizontal = std::sqrt(track_axis_x * track_axis_x + track_axis_z * track_axis_z);
                bent.tilt = static_cast<float>(std::atan2(-frames.track_frame.rows[1][2], track_horizontal));
                auto previous_left_catwalks = false;
                auto previous_right_catwalks = false;
                auto previous_left_handrails = false;
                auto previous_right_handrails = false;
                if (!interior) {
                    previous_left_catwalks = previous_section->options.left_catwalks;
                    previous_right_catwalks = previous_section->options.right_catwalks;
                    previous_left_handrails = previous_section->options.left_handrails;
                    previous_right_handrails = previous_section->options.right_handrails;
                }
                ++appended;
                bent.left_catwalks = section->options.left_catwalks || previous_left_catwalks;
                bent.right_catwalks = section->options.right_catwalks || previous_right_catwalks;
                bent.left_handrails = section->options.left_handrails || previous_left_handrails;
                bent.right_handrails = section->options.right_handrails || previous_right_handrails;
            }
        }
    }
    if (!closed_circuit) {
        return;
    }
    if (bents.empty()) {
        return;
    }
    bents.push_back(bents.front());
}

namespace {
using Vector3f = engine::Vector3<float>;

constexpr double WIDE_RAIL_WIDTH = 1.55;

constexpr double THIN_RAIL_WIDTH = 0x1.381d7dbf487fcp0;

constexpr double SINE_EXPONENT = 1.2;

constexpr float GROUND_MARGIN = 0.01905f;

constexpr float THIRD_THRESHOLD = 107.0f;

constexpr float RIGHT_ANGLE = 90.0f;

constexpr double FIRST_ARC_LIMIT = 0x1.913af1bc25167p0;

constexpr double SECOND_ARC_LIMIT = 0x1.930478cc608c9p0;

constexpr double ARC_EXTENT = 0x1.f30be16666666p-3;

constexpr float ARC_DROP_POSITIVE = 0.24367501f;

constexpr float ARC_BASE_Y = 0.6f;

constexpr float BRACE_SPACING = 0.2f;

constexpr float FIFTH_SCALE = 2.4638f;

constexpr float WIDE_END_HEIGHT = 2.4384f;

constexpr float SIXTH_DROP = -3.9893875f;

constexpr float SIDE_SCALE = 0.3f;

struct PostPair {
    float front_extent;
    float back_extent;
    float lowered_y;
    float raised_y;
};

struct Placement {
    WoodMagicImplementation const& wood;
    WoodMagicBent& bent;
    Vector3f post;
    float rotation;
    float rotation_magnitude;
    double magnitude;
    float angle;
    bool thick;
    bool thin;
    bool has_rails;
    float wide_height;
    double wide_extent;

    void place_brace_ends(std::int32_t suppress, float front_height, float back_height, float floor) {
        wood.place_brace_ends(&bent, &post, &bent.right, suppress, rotation, front_height, back_height, floor);
    }

    double leg_factor() const {
        return thick ? 1.5 : 1.4;
    }

    double rail_width(bool rails_on_left_side) const {
        auto const rails = rails_on_left_side ? (bent.left_handrails || bent.left_catwalks) : (bent.right_handrails || bent.right_catwalks);
        return !rails ? 1.3208 : WIDE_RAIL_WIDTH;
    }

    void finish_front_end(Vector3f const& source, float constant, float rise, bool constant_first);
    void finish_back_end(Vector3f const& source, float constant, float rise, bool constant_first);
    float rise_above(float ground);
    PostPair lay_out_post_pair(Vector3f& front_post, Vector3f& back_post, double front_width, double back_width, double tangent);
    double blend_factor();
    void place_type_zero();
    void place_type_one();
    void place_type_two();
    void place_type_three();
    void place_type_four();
    void place_type_five();
    void place_type_six();
    void place_type_seven();
};

void raise_end(float& height, float length, float reference, float constant, float rise, bool constant_first) {
    if (length > 0.0f) {
        auto const larger = height < reference ? reference : height;
        height = constant_first ? constant + larger : larger + constant;
        return;
    }
    height = height + rise;
}

void Placement::finish_front_end(Vector3f const& source, float constant, float rise, bool constant_first) {
    bent.front_post_end = source;
    bent.has_front_post_end = true;
    raise_end(bent.front_post_end.y, bent.front.length, bent.front.position.y, constant, rise, constant_first);
}

void Placement::finish_back_end(Vector3f const& source, float constant, float rise, bool constant_first) {
    bent.back_post_end = source;
    bent.has_back_post_end = true;
    raise_end(bent.back_post_end.y, bent.back.length, bent.back.position.y, constant, rise, constant_first);
}

float horizontal_length(float x, float z) {
    auto const zero = 0.0f;
    auto const sum = x * x + zero;
    return std::sqrt(z * z + sum);
}

float Placement::rise_above(float ground) {
    auto const tangent = std::tan(std::fabs(bent.rotation));
    auto const scale = static_cast<double>(tangent + 1.0f);
    auto const half_width = static_cast<double>(wood.post_width) * 0.5;
    return static_cast<float>(half_width * scale + static_cast<double>(ground));
}

PostPair Placement::lay_out_post_pair(Vector3f& front_post, Vector3f& back_post, double front_width, double back_width, double tangent) {
    auto const& right = bent.right;
    auto const front_rise = static_cast<float>(front_width * tangent);
    auto const back_rise = static_cast<float>(back_width * tangent);
    auto const front_extent = static_cast<float>(front_width);
    auto const front_x = right.x * front_extent;
    auto const front_y = right.y * front_extent;
    auto const front_z = right.z * front_extent;
    auto const back_extent = static_cast<float>(back_width);
    auto const back_x = right.x * back_extent;
    auto const back_y = right.y * back_extent;
    auto const back_z = right.z * back_extent;
    auto const first_x = post.x - front_x;
    auto const first_y = post.y - front_y;
    auto const first_z = post.z - front_z;
    auto const lowered_y = first_y - front_rise;
    auto const second_x = post.x + back_x;
    auto const second_y = post.y + back_y;
    auto const second_z = post.z + back_z;
    auto const raised_y = second_y + back_rise;
    front_post = {.x = first_x, .y = lowered_y, .z = first_z};
    back_post = {.x = second_x, .y = raised_y, .z = second_z};
    return {.front_extent = front_extent, .back_extent = back_extent, .lowered_y = lowered_y, .raised_y = raised_y};
}

double signed_leg_product(Placement& p) {
    auto const power = std::pow(static_cast<double>(std::sin(p.rotation_magnitude)), SINE_EXPONENT);
    auto const product = power * p.leg_factor();
    return p.rotation < 0.0f ? -product : product;
}

void Placement::place_type_zero() {
    auto& shape = bent.shape.emplace<WoodMagicTwoPostShape>();
    double left_width = 1.5;
    double right_width = 1.5;
    if (thick) {
        left_width = (bent.left_handrails || bent.left_catwalks) ? WIDE_RAIL_WIDTH : THIN_RAIL_WIDTH;
        right_width = (bent.right_handrails || bent.right_catwalks) ? WIDE_RAIL_WIDTH : THIN_RAIL_WIDTH;
    }
    auto const signed_product = signed_leg_product(*this);
    auto const front_width = left_width + signed_product;
    auto const back_width = right_width - signed_product;
    auto const tangent = static_cast<double>(std::tan(rotation));
    auto const posts = lay_out_post_pair(shape.points[0], shape.points[1], front_width, back_width, tangent);
    auto const floor = posts.raised_y < posts.lowered_y ? posts.raised_y : posts.lowered_y;
    place_brace_ends(0, posts.front_extent, posts.back_extent, floor);
    auto const ground = static_cast<double>(wood.ground_clearance) + 0x1.381d7ep-6;
    auto const limited_tilt = engine::propagating_minimum(std::fabs(bent.tilt), 3151.2678f);
    auto const tilt_tangent = static_cast<double>(std::tan(limited_tilt));
    auto const tilt_factor = tilt_tangent * 0.3 + 1.0;
    auto const base = static_cast<float>(ground * tilt_factor);
    auto const lifted = rise_above(base);
    finish_front_end(shape.points[0], base, lifted, false);
    finish_back_end(shape.points[1], base, lifted, false);
}

void Placement::place_type_one() {
    auto const& right = bent.right;
    auto& shape = bent.shape.emplace<WoodMagicBraceShape>();
    auto& points = shape.points;
    auto const sine = std::sin(magnitude);
    auto const cosine = std::cos(magnitude);
    auto const sine_part = sine;
    auto const cosine_part = cosine;
    auto const sharp = std::pow(sine_part, 0.3);
    auto const positive = rotation > 0.0f;
    double rail_extent = 1.5;
    if (thick) {
        rail_extent = rail_width(positive);
    }
    auto const complement = 1.0 - sharp;
    auto const first_blend = complement * 1.5 + sharp;
    auto const second_blend_base = sharp * 1.6;
    auto const second_blend = complement * 1.5 + second_blend_base;
    auto const blend_sum = first_blend + second_blend;
    auto const sine_scaled = sine_part * blend_sum;
    auto const cosine_scaled = cosine_part * blend_sum;
    auto const ratio = second_blend / blend_sum;
    auto const power = std::pow(static_cast<double>(std::sin(rotation_magnitude)), SINE_EXPONENT);
    auto const powered = std::fabs(power * leg_factor());
    auto const cosine_ratio = cosine_scaled * ratio;
    auto reach = rail_extent + powered;
    reach = reach - cosine_ratio;
    auto const maximum = engine::propagating_maximum(reach, 0.0);
    auto const second_reach = positive ? cosine_scaled : maximum;
    auto const first_reach = positive ? maximum : cosine_scaled;
    auto const inverse_ratio = 1.0 - ratio;
    auto const sine_lowered = sine_scaled * inverse_ratio;
    auto const lowered = static_cast<float>(sine_lowered);
    auto const zero_lowered = lowered * 0.0f;
    auto const cosine_lowered = cosine_scaled * inverse_ratio;
    auto const cosine_float = static_cast<float>(cosine_lowered);
    auto const lowered_x = right.x * cosine_float;
    auto const lowered_y = right.y * cosine_float;
    auto const lowered_z = right.z * cosine_float;
    auto const sine_float = static_cast<float>(sine_scaled);
    auto const negative_sine = sine_float * -0.0f;
    auto const total = first_reach + second_reach;
    auto const total_float = static_cast<float>(total);
    auto const total_x = right.x * total_float;
    auto const total_y = right.y * total_float;
    auto const total_z = right.z * total_float;
    auto const post_x = post.x;
    auto const post_y = post.y;
    auto const post_z = post.z;
    std::size_t front_source;
    std::size_t back_source;
    if (positive) {
        auto const third_x = zero_lowered + (post_x + lowered_x);
        auto const third_y = (post_y + lowered_y) + lowered;
        auto const third_z = zero_lowered + (post_z + lowered_z);
        points[2] = {.x = third_x, .y = third_y, .z = third_z};
        auto const second_x = negative_sine + third_x;
        auto const second_y = third_y - sine_float;
        auto const second_z = negative_sine + third_z;
        points[1] = {.x = second_x, .y = second_y, .z = second_z};
        points[0] = {.x = second_x - total_x, .y = second_y - total_y, .z = second_z - total_z};
        front_source = 0;
        back_source = 2;
    } else {
        auto const third_x = zero_lowered + (post_x - lowered_x);
        auto const third_y = (post_y - lowered_y) + lowered;
        auto const third_z = zero_lowered + (post_z - lowered_z);
        points[2] = {.x = third_x, .y = third_y, .z = third_z};
        auto const first_x = negative_sine + third_x;
        auto const first_y = third_y - sine_float;
        auto const first_z = negative_sine + third_z;
        points[0] = {.x = first_x, .y = first_y, .z = first_z};
        points[1] = {.x = first_x + total_x, .y = total_y + first_y, .z = total_z + first_z};
        front_source = 2;
        back_source = 1;
    }
    shape.brace_position = static_cast<float>(first_reach / total);
    auto const length_first = horizontal_length(points[0].x - post_x, points[0].z - post_z);
    auto const length_second = horizontal_length(points[1].x - post_x, points[1].z - post_z);
    auto const brace_flag = thin && !(angle <= 40.0f);
    auto const first_height = points[0].y;
    auto const second_height = points[1].y;
    auto const larger_height = first_height < second_height ? second_height : first_height;
    auto const half_post = wood.post_width * 0.5f;
    auto const floor = larger_height + half_post;
    place_brace_ends(brace_flag ? 1 : 0, length_first, length_second, floor);
    auto const ground = wood.ground_clearance + GROUND_MARGIN;
    auto const rise = static_cast<float>(static_cast<double>(wood.post_width) * 0.5 + static_cast<double>(ground));
    finish_front_end(points[front_source], ground, rise, true);
    finish_back_end(points[back_source], ground, rise, true);
}

void Placement::place_type_two() {
    auto const& right = bent.right;
    auto& shape = bent.shape.emplace<WoodMagicRaisedBraceShape>();
    auto& points = shape.points;
    WoodMagicLegGeometry geometry;
    wood.compute_leg_geometry(&geometry, 0, 0, rotation, 0.0);
    auto const positive = rotation > 0.0f;
    double rail_extent = 1.5;
    if (thick) {
        rail_extent = rail_width(positive);
    }
    auto const power = std::pow(static_cast<double>(std::sin(rotation_magnitude)), SINE_EXPONENT);
    auto const powered = std::fabs(power * leg_factor());
    auto const geometry_product = geometry.second * geometry.first;
    auto reach = rail_extent + powered;
    reach = reach - geometry_product;
    auto const maximum = engine::propagating_maximum(reach, 0.0);
    auto const first_reach = positive ? geometry.second : maximum;
    auto const second_reach = positive ? maximum : geometry.second;
    auto const inverse_first = 1.0 - geometry.first;
    auto const third_product = geometry.third * inverse_first;
    auto const third_float = static_cast<float>(third_product);
    auto const zero_third = third_float * 0.0f;
    auto const second_product = static_cast<float>(geometry.second * inverse_first);
    auto const side_x = right.x * second_product;
    auto const side_y = right.y * second_product;
    auto const side_z = right.z * second_product;
    auto const drop = static_cast<float>(geometry.third);
    auto const negative_drop = drop * -0.0f;
    auto const reach_sum = second_reach + first_reach;
    auto const reach_float = static_cast<float>(reach_sum);
    auto const reach_x = right.x * reach_float;
    auto const reach_y = right.y * reach_float;
    auto const reach_z = right.z * reach_float;
    auto const post_x = post.x;
    auto const post_y = post.y;
    auto const post_z = post.z;
    float third_x;
    float third_y;
    float third_z;
    if (positive) {
        auto const x = post_x + side_x;
        auto const y = post_y + side_y;
        auto const z = post_z + side_z;
        third_x = zero_third + x;
        third_y = y + third_float;
        third_z = zero_third + z;
        points[2] = {.x = third_x, .y = third_y, .z = third_z};
        auto const second_x = negative_drop + third_x;
        auto const second_y = third_y - drop;
        auto const second_z = negative_drop + third_z;
        points[1] = {.x = second_x, .y = second_y, .z = second_z};
        points[0] = {.x = second_x - reach_x, .y = second_y - reach_y, .z = second_z - reach_z};
    } else {
        auto const x = post_x - side_x;
        auto const y = post_y - side_y;
        auto const z = post_z - side_z;
        third_x = zero_third + x;
        third_y = y + third_float;
        third_z = zero_third + z;
        points[2] = {.x = third_x, .y = third_y, .z = third_z};
        auto const first_x = negative_drop + third_x;
        auto const first_y = third_y - drop;
        auto const first_z = negative_drop + third_z;
        points[0] = {.x = first_x, .y = first_y, .z = first_z};
        points[1] = {.x = first_x + reach_x, .y = reach_y + first_y, .z = reach_z + first_z};
    }
    auto const fraction = static_cast<float>(second_reach / reach_sum);
    shape.brace_position = fraction;
    auto const first_point_x = points[0].x;
    auto const first_point_y = points[0].y;
    auto const first_point_z = points[0].z;
    auto const second_point_x = points[1].x;
    auto const second_point_y = points[1].y;
    auto const second_point_z = points[1].z;
    auto const delta_x = second_point_x - first_point_x;
    auto const delta_y = second_point_y - first_point_y;
    auto const delta_z = second_point_z - first_point_z;
    auto const scaled_x = delta_x * fraction;
    auto const scaled_y = delta_y * fraction;
    auto const scaled_z = delta_z * fraction;
    auto const blended_x = first_point_x + scaled_x;
    auto const blended_y = first_point_y + scaled_y;
    auto const blended_z = first_point_z + scaled_z;
    auto const difference_x = third_x - blended_x;
    auto const difference_y = third_y - blended_y;
    auto const difference_z = third_z - blended_z;
    auto const square_y = difference_y * difference_y;
    auto const square_sum = difference_x * difference_x + square_y;
    auto const length = std::sqrt(difference_z * difference_z + square_sum);
    float unit_x = 0.0f;
    float unit_y = 0.0f;
    float unit_z = 0.0f;
    if (!(length < 0x1p-22f)) {
        auto const inverse = 1.0f / length;
        unit_x = difference_x * inverse;
        unit_y = difference_y * inverse;
        unit_z = difference_z * inverse;
    }
    auto const shift = has_rails ? 0.05f : 0.4f;
    auto const shift_x = shift * unit_x;
    auto const shift_y = shift * unit_y;
    auto const shift_z = shift * unit_z;
    shape.brace_top = {.x = third_x + shift_x, .y = third_y + shift_y, .z = third_z + shift_z};
    auto const length_first = horizontal_length(first_point_x - post_x, first_point_z - post_z);
    auto const length_second = horizontal_length(second_point_x - post_x, second_point_z - post_z);
    auto const half_width = wood.post_width * 0.5f;
    auto const floor = first_point_y + half_width;
    place_brace_ends(1, length_first, length_second, floor);
    auto const ground = wood.ground_clearance + GROUND_MARGIN;
    auto const rise = rise_above(ground);
    if (positive) {
        finish_front_end(points[0], ground, rise, true);
        return;
    }
    finish_back_end(points[1], ground, rise, true);
}

double Placement::blend_factor() {
    auto const quotient = (angle + (-75.0f)) / 40.0f;
    auto const clamped = std::fmin(quotient, 1.0f);
    auto const blend = quotient > 0.0f ? clamped : 0.0f;
    return static_cast<double>(blend) * 0.9 + 1.5;
}

void Placement::place_type_three() {
    auto const& right = bent.right;
    auto& shape = bent.shape.emplace<WoodMagicBeamShape>();
    auto& points = shape.points;
    auto const blend = blend_factor();
    double arc_first = 0.0;
    double arc_second = 0.0;
    auto const skip_arc = !(magnitude < FIRST_ARC_LIMIT) && !(magnitude > SECOND_ARC_LIMIT);
    if (!skip_arc) {
        auto const tangent = static_cast<double>(std::fabs(std::tan(rotation_magnitude)));
        arc_first = 0.6 / tangent;
        arc_second = blend / tangent;
    }
    auto const power = std::pow(static_cast<double>(std::sin(rotation_magnitude)), SINE_EXPONENT);
    auto const powered = std::fabs(power * leg_factor());
    auto const powered_arc = powered + ARC_EXTENT;
    auto const selected_arc = angle > RIGHT_ANGLE ? arc_second : arc_first;
    auto const arc_reach = selected_arc + powered_arc;
    auto const reach = std::fmax(arc_reach + 1.5, 3.0);
    auto const positive = rotation > 0.0f;
    auto const at_most_right_angle = !(angle > RIGHT_ANGLE);
    auto const post_x = post.x;
    auto const post_y = post.y;
    auto const post_z = post.z;
    auto const zero = 0.0f;
    auto const blend_float = static_cast<float>(blend);
    if (positive) {
        auto const negative_extent = -ARC_EXTENT;
        auto reduced = (reach + negative_extent) - arc_second;
        reduced = reduced - arc_first;
        auto const wide_drop = static_cast<float>((negative_extent - arc_first) - arc_second);
        auto const reduced_reach = reach + negative_extent;
        auto const selected_reach = at_most_right_angle ? reduced : reduced_reach;
        auto const drop = at_most_right_angle ? -0.24367501f : wide_drop;
        auto const selected_arc_extent = at_most_right_angle ? arc_first : arc_second;
        shape.beam_offset = static_cast<float>(selected_reach);
        auto const extent = static_cast<float>(selected_arc_extent + ARC_EXTENT);
        auto const base_x = post_x + 0.0f;
        auto const base_y = post_y + ARC_BASE_Y;
        auto z_sum = post_z + zero;
        auto const z_extent = right.z * extent;
        z_sum = z_sum + z_extent;
        auto const z_drop = drop * right.z;
        z_sum = z_drop + z_sum;
        auto const extent_x = right.x * extent;
        auto const extent_y = right.y * extent;
        auto const sum_x = base_x + extent_x;
        auto const sum_y = base_y + extent_y;
        auto const drop_x = right.x * drop;
        auto const drop_y = right.y * drop;
        points[2] = {.x = drop_x + sum_x, .y = drop_y + sum_y, .z = z_sum};
        auto const shift = blend_float * zero;
        auto const second_x = (post_x + extent_x) - shift;
        auto const second_y = (post_y + extent_y) - blend_float;
        auto const second_z = (post_z + z_extent) - shift;
        points[1] = {.x = second_x, .y = second_y, .z = second_z};
        auto const reach_float = static_cast<float>(reach);
        auto const reach_x = reach_float * right.x;
        auto const reach_y = reach_float * right.y;
        auto const reach_z = right.z * reach_float;
        points[0] = {.x = second_x - reach_x, .y = second_y - reach_y, .z = second_z - reach_z};
    } else {
        auto const wide_reach = static_cast<float>((arc_second + ARC_EXTENT) + arc_first);
        auto const near_reach = at_most_right_angle ? wide_reach : ARC_DROP_POSITIVE;
        auto const drop = at_most_right_angle ? ARC_DROP_POSITIVE : static_cast<float>(arc_second + (arc_first + ARC_EXTENT));
        auto const selected_arc_extent = at_most_right_angle ? arc_first : arc_second;
        shape.beam_offset = near_reach;
        auto const extent = static_cast<float>(selected_arc_extent + ARC_EXTENT);
        auto const extent_x = right.x * extent;
        auto const extent_y = right.y * extent;
        auto const extent_z = right.z * extent;
        auto const shift = zero * blend_float;
        auto const first_x = (post_x - extent_x) - shift;
        auto const first_y = (post_y - extent_y) - blend_float;
        auto const first_z = (post_z - extent_z) - shift;
        points[0] = {.x = first_x, .y = first_y, .z = first_z};
        auto const reach_float = static_cast<float>(reach);
        auto const reach_x = right.x * reach_float;
        auto const reach_y = right.y * reach_float;
        auto const reach_z = right.z * reach_float;
        points[1] = {.x = reach_x + first_x, .y = reach_y + first_y, .z = reach_z + first_z};
        auto const drop_x = right.x * drop;
        auto const drop_y = right.y * drop;
        auto const drop_z = right.z * drop;
        points[2] = {.x = drop_x + ((post_x + 0.0f) - extent_x), .y = drop_y + ((post_y + ARC_BASE_Y) - extent_y), .z = drop_z + ((post_z + zero) - extent_z)};
    }
    points[3] = points[2];
    wood.place_leg_ends(&bent, positive ? 1 : 0, rotation < 0.0f ? 1 : 0, &points[0], &points[1], 1, 0.2667f, 0.254f, 0.0f);
    auto const ground = wood.ground_clearance + GROUND_MARGIN;
    auto const tangent_scale = static_cast<double>(std::tan(std::fabs(bent.rotation)) + 1.0f);
    auto const rise = static_cast<float>(tangent_scale * 0x1.041894p-3 + static_cast<double>(ground));
    if (positive) {
        finish_front_end(points[0], ground, rise, true);
        return;
    }
    finish_back_end(points[1], ground, rise, true);
}

void Placement::place_type_four() {
    auto const& right = bent.right;
    auto& shape = bent.shape.emplace<WoodMagicDoubleBraceShape>();
    auto& points = shape.points;
    auto const post_width = wood.post_width;
    auto const rail_gap = has_rails ? 0.1 : static_cast<double>(wood.spacing);
    auto const blend = blend_factor();
    shape.profile_size = BRACE_SPACING;
    shape.profile_ends = {BRACE_SPACING, BRACE_SPACING};
    double arc_first = 0.0;
    double arc_second = 0.0;
    if (magnitude < FIRST_ARC_LIMIT || magnitude > SECOND_ARC_LIMIT) {
        auto const tangent = static_cast<double>(std::fabs(std::tan(rotation_magnitude)));
        arc_first = SINE_EXPONENT / tangent;
        arc_second = blend / tangent;
    }
    auto const wide_run = static_cast<double>(post_width) * 0.7;
    auto const half_width = static_cast<double>(post_width * 0.5f);
    auto const margin = half_width + 0.05;
    auto const arc_base = margin + 0x1.1119cep-4;
    auto const power = std::pow(static_cast<double>(std::sin(rotation_magnitude)), SINE_EXPONENT);
    auto const powered = std::fabs(power * leg_factor());
    auto sum = arc_base + powered;
    auto const selected_arc = angle > RIGHT_ANGLE ? arc_second : arc_first;
    sum = selected_arc + sum;
    sum = sum + 1.3208;
    auto const reach = std::fmax(sum, 2.6416);
    auto const positive = rotation > 0.0f;
    auto const at_most_right_angle = !(angle > RIGHT_ANGLE);
    auto const zero = 0.0f;
    auto const base_x = post.x + 0.0f;
    auto const base_y = post.y + 1.2f;
    auto const upper_blend = static_cast<float>(blend + SINE_EXPONENT);
    auto const upper_shift = upper_blend * zero;
    auto const rail_gap_float = static_cast<float>(rail_gap);
    auto const reach_float = static_cast<float>(reach);
    if (positive) {
        auto const negative_base = -static_cast<float>(arc_base);
        auto const reduced = reach - arc_base;
        auto const double_reduced = (reduced - arc_second) - arc_first;
        auto const wide_drop = static_cast<float>((-arc_base - arc_first) - arc_second);
        auto const wide_sum = arc_second + (arc_base + arc_first);
        auto const second_tube_beam_position = at_most_right_angle ? negative_base : wide_drop;
        auto const first_tube_beam_position = at_most_right_angle ? double_reduced : reduced;
        auto const profile_end_arc_extent = at_most_right_angle ? arc_base : wide_sum;
        shape.beam_positions[1] = second_tube_beam_position;
        shape.beam_positions[0] = static_cast<float>(first_tube_beam_position);
        shape.profile_ends[0] = static_cast<float>(wide_run + profile_end_arc_extent);
        auto const extent = static_cast<float>(arc_base + selected_arc);
        auto z = post.z + zero;
        auto const z_extent = right.z * extent;
        z = z + z_extent;
        auto const lowered_z = z - upper_shift;
        auto const rail_z = right.z * rail_gap_float;
        auto const raised_z = rail_z + z;
        auto const extent_x = right.x * extent;
        auto const extent_y = right.y * extent;
        auto const third_x = base_x + extent_x;
        auto const third_y = base_y + extent_y;
        points[2] = {.x = third_x, .y = third_y, .z = z};
        auto const second_x = third_x - upper_shift;
        auto const second_y = third_y - upper_blend;
        points[1] = {.x = second_x, .y = second_y, .z = lowered_z};
        auto const rail_x = right.x * rail_gap_float;
        auto const rail_y = right.y * rail_gap_float;
        points[3] = {.x = rail_x + third_x, .y = rail_y + third_y, .z = raised_z};
        auto const reach_x = reach_float * right.x;
        auto const reach_y = reach_float * right.y;
        auto const reach_z = right.z * reach_float;
        points[0] = {.x = second_x - reach_x, .y = second_y - reach_y, .z = lowered_z - reach_z};
    } else {
        auto const rail_plus_base = rail_gap + arc_base;
        auto const first_sum = (arc_base + arc_second) + arc_first;
        auto const rail_sum = arc_second + (rail_plus_base + arc_first);
        auto const wide_sum = arc_second + (arc_base + arc_first);
        auto const second_tube_beam_position = at_most_right_angle ? rail_plus_base : rail_sum;
        auto const first_tube_beam_position = at_most_right_angle ? first_sum : arc_base;
        auto const profile_end_arc_extent = at_most_right_angle ? arc_base : wide_sum;
        shape.beam_positions[1] = static_cast<float>(second_tube_beam_position);
        shape.beam_positions[0] = static_cast<float>(first_tube_beam_position);
        shape.profile_ends[1] = static_cast<float>(wide_run + profile_end_arc_extent);
        auto const extent = static_cast<float>(arc_base + selected_arc);
        auto z = post.z + zero;
        auto const z_extent = right.z * extent;
        z = z - z_extent;
        auto const lowered_z = z - upper_shift;
        auto const rail_z = right.z * rail_gap_float;
        auto const raised_z = z - rail_z;
        auto const extent_x = right.x * extent;
        auto const extent_y = right.y * extent;
        auto const third_x = base_x - extent_x;
        auto const third_y = base_y - extent_y;
        points[3] = {.x = third_x, .y = third_y, .z = z};
        auto const first_x = third_x - upper_shift;
        auto const first_y = third_y - upper_blend;
        points[0] = {.x = first_x, .y = first_y, .z = lowered_z};
        auto const rail_x = right.x * rail_gap_float;
        auto const rail_y = right.y * rail_gap_float;
        points[2] = {.x = third_x - rail_x, .y = third_y - rail_y, .z = raised_z};
        auto const reach_x = reach_float * right.x;
        auto const reach_y = reach_float * right.y;
        auto const reach_z = right.z * reach_float;
        points[1] = {.x = reach_x + first_x, .y = reach_y + first_y, .z = reach_z + lowered_z};
    }
    wood.place_leg_ends(&bent, positive ? 1 : 0, rotation < 0.0f ? 1 : 0, &points[0], &points[1], 0, 0.0f, 0.0f, 0.0f);
    auto const ground = wood.ground_clearance + GROUND_MARGIN;
    auto const rise = rise_above(ground);
    if (positive) {
        finish_front_end(points[0], ground, rise, true);
        return;
    }
    finish_back_end(points[1], ground, rise, true);
}

void Placement::place_type_five() {
    auto const& right = bent.right;
    auto& shape = bent.shape.emplace<WoodMagicTowerShape>();
    auto& points = shape.points;
    shape.side_offset = WIDE_END_HEIGHT;
    WoodMagicLegGeometry geometry;
    wood.compute_leg_geometry(&geometry, 1, 1, rotation, 0x1.d83c9eecbfb15p1);
    auto const positive = rotation > 0.0f;
    auto const second_part = positive ? geometry.second : geometry.fourth;
    auto const first_part = positive ? geometry.fourth : geometry.second;
    auto const inverse_first = 1.0 - geometry.first;
    auto const negative_third = -geometry.third;
    auto const drop_product = inverse_first * negative_third;
    auto const drop = static_cast<float>(drop_product);
    auto const zero_drop = drop * 0.0f;
    auto const second_product = geometry.second * inverse_first;
    auto const second_float = static_cast<float>(second_product);
    auto const second_x = right.x * second_float;
    auto const second_y = right.y * second_float;
    auto const second_z = right.z * second_float;
    auto const third_float = static_cast<float>(geometry.third);
    auto const zero_third = third_float * 0.0f;
    auto const sum = first_part + second_part;
    auto const sum_float = static_cast<float>(sum);
    auto const sum_x = right.x * sum_float;
    auto const sum_y = right.y * sum_float;
    auto const sum_z = right.z * sum_float;
    auto const side_x = right.x * SIDE_SCALE;
    auto const side_y = right.y * SIDE_SCALE;
    auto const side_z = right.z * SIDE_SCALE;
    auto const wide_x = right.x * FIFTH_SCALE;
    auto const wide_y = right.y * FIFTH_SCALE;
    auto const wide_z = right.z * FIFTH_SCALE;
    float side_end_x;
    float side_end_y;
    float side_end_z;
    if (positive) {
        auto const base_x = post.x + second_x;
        auto const base_y = post.y + second_y;
        auto const base_z = zero_drop + (post.z + second_z);
        auto const third_z = base_z - sum_z;
        auto const fourth_x = zero_drop + base_x;
        auto const fourth_y = drop + base_y;
        points[3] = {.x = fourth_x, .y = fourth_y, .z = base_z};
        auto const third_x = fourth_x - sum_x;
        auto const third_y = fourth_y - sum_y;
        auto const second_point_x = zero_third + fourth_x;
        auto const second_point_y = third_float + fourth_y;
        side_end_x = second_point_x - side_x;
        side_end_y = second_point_y - side_y;
        points[2] = {.x = third_x, .y = third_y, .z = third_z};
        auto const second_point_z = zero_third + base_z;
        points[1] = {.x = second_point_x, .y = second_point_y, .z = second_point_z};
        points[0] = {.x = second_point_x - sum_x, .y = second_point_y - sum_y, .z = second_point_z - sum_z};
        side_end_z = second_point_z - side_z;
    } else {
        auto const base_x = post.x - second_x;
        auto const base_y = post.y - second_y;
        auto const base_z = zero_drop + (post.z - second_z);
        auto const third_x = zero_drop + base_x;
        auto const third_y = drop + base_y;
        points[2] = {.x = third_x, .y = third_y, .z = base_z};
        auto const fourth_x = sum_x + third_x;
        auto const fourth_y = sum_y + third_y;
        points[3] = {.x = fourth_x, .y = fourth_y, .z = sum_z + base_z};
        auto const first_point_x = zero_third + third_x;
        auto const first_point_y = third_float + third_y;
        side_end_y = side_y + first_point_y;
        side_end_x = side_x + first_point_x;
        auto const first_point_z = zero_third + base_z;
        points[0] = {.x = first_point_x, .y = first_point_y, .z = first_point_z};
        auto const second_point_z = sum_z + first_point_z;
        points[1] = {.x = sum_x + first_point_x, .y = sum_y + first_point_y, .z = second_point_z};
        side_end_z = side_z + first_point_z;
    }
    points[4] = {.x = side_end_x, .y = side_end_y, .z = side_end_z};
    points[5] = {.x = side_end_x - zero_third, .y = side_end_y - third_float, .z = side_end_z - zero_third};
    auto const middle_x = (points[2].x + points[3].x) * 0.5f;
    auto const middle_y = 0.5f * (points[2].y + points[3].y);
    auto const middle_z = (points[2].z + points[3].z) * 0.5f;
    auto const half_x = wide_x * 0.5f;
    auto const half_y = wide_y * 0.5f;
    auto const half_z = wide_z * 0.5f;
    points[6] = {.x = middle_x - half_x, .y = middle_y - half_y, .z = middle_z - half_z};
    points[7] = {.x = half_x + middle_x, .y = half_y + middle_y, .z = half_z + middle_z};
    auto const zero = 0.0f;
    auto const near_x = points[0].x - points[6].x;
    auto const near_z = points[0].z - points[6].z;
    auto const near_sum = near_x * near_x + zero;
    auto const near_squares = near_z * near_z + near_sum;
    auto const far_x = points[1].x - points[7].x;
    auto const far_z = points[1].z - points[7].z;
    auto const far_sum = far_x * far_x + zero;
    auto const far_squares = far_z * far_z + far_sum;
    auto const selected = !positive ? near_squares : far_squares;
    shape.side_offset = WIDE_END_HEIGHT - std::sqrt(selected);
    shape.lift = static_cast<float>(-0.2 - geometry.third);
    shape.brace_position = static_cast<float>(first_part / sum);
}

void Placement::place_type_six() {
    auto const& right = bent.right;
    auto& shape = bent.shape.emplace<WoodMagicHalfTowerShape>();
    auto& points = shape.points;
    shape.side_offset = WIDE_END_HEIGHT;
    WoodMagicLegGeometry geometry;
    wood.compute_leg_geometry(&geometry, 1, 1, rotation, 0.0);
    auto const positive = rotation > 0.0f;
    auto const second_part = positive ? geometry.second : geometry.fourth;
    auto const first_part = positive ? geometry.fourth : geometry.second;
    auto const inverse_first = 1.0 - geometry.first;
    auto const negative_third = -geometry.third;
    auto const drop_product = inverse_first * negative_third;
    auto const drop = static_cast<float>(drop_product);
    auto const zero_drop = drop * 0.0f;
    auto const second_product = geometry.second * inverse_first;
    auto const second_float = static_cast<float>(second_product);
    auto const second_x = right.x * second_float;
    auto const second_y = right.y * second_float;
    auto const second_z = right.z * second_float;
    auto const third_float = static_cast<float>(geometry.third);
    auto const zero_third = third_float * 0.0f;
    auto const sum = first_part + second_part;
    auto const sum_float = static_cast<float>(sum);
    auto const sum_x = right.x * sum_float;
    auto const sum_y = right.y * sum_float;
    auto const sum_z = right.z * sum_float;
    auto const side_x = right.x * SIDE_SCALE;
    auto const side_y = right.y * SIDE_SCALE;
    auto const side_z = right.z * SIDE_SCALE;
    float joint_x;
    float joint_y;
    float joint_z;
    if (positive) {
        auto const base_x = post.x + second_x;
        auto const base_y = post.y + second_y;
        auto const base_z = post.z + second_z;
        auto const fourth_x = zero_drop + base_x;
        auto const fourth_y = base_y + drop;
        auto const fourth_z = zero_drop + base_z;
        points[3] = {.x = fourth_x, .y = fourth_y, .z = fourth_z};
        auto const second_point_x = zero_third + fourth_x;
        auto const second_point_y = fourth_y + third_float;
        auto const second_point_z = zero_third + fourth_z;
        points[1] = {.x = second_point_x, .y = second_point_y, .z = second_point_z};
        points[0] = {.x = second_point_x - sum_x, .y = second_point_y - sum_y, .z = second_point_z - sum_z};
        joint_x = side_x + second_point_x;
        joint_y = side_y + second_point_y;
        joint_z = side_z + second_point_z;
    } else {
        auto const base_x = post.x - second_x;
        auto const base_y = post.y - second_y;
        auto const base_z = post.z - second_z;
        auto const fourth_x = zero_drop + base_x;
        auto const fourth_y = base_y + drop;
        auto const fourth_z = zero_drop + base_z;
        points[3] = {.x = fourth_x, .y = fourth_y, .z = fourth_z};
        auto const first_point_x = zero_third + fourth_x;
        auto const first_point_y = fourth_y + third_float;
        auto const first_point_z = zero_third + fourth_z;
        points[0] = {.x = first_point_x, .y = first_point_y, .z = first_point_z};
        points[1] = {.x = sum_x + first_point_x, .y = sum_y + first_point_y, .z = sum_z + first_point_z};
        joint_x = first_point_x - side_x;
        joint_y = first_point_y - side_y;
        joint_z = first_point_z - side_z;
    }
    auto const wide_x = wide_height * right.x;
    auto const wide_y = wide_height * right.y;
    auto const wide_z = wide_height * right.z;
    points[2] = {.x = joint_x, .y = joint_y, .z = joint_z};
    auto const side_square = side_y * side_y;
    auto const side_sum = side_x * side_x + side_square;
    auto const side_length = std::sqrt(side_z * side_z + side_sum);
    shape.side_offset = WIDE_END_HEIGHT - side_length;
    points[4] = points[0];
    auto const lowered_y = points[4].y + SIXTH_DROP;
    points[4].y = lowered_y;
    points[5] = points[1];
    auto const raised_y = points[5].y + SIXTH_DROP;
    points[5].y = raised_y;
    shape.lift = -4.1893873f;
    shape.brace_length = 0.3f;
    float end_x;
    float end_y;
    float end_z;
    if (positive) {
        end_x = points[5].x - wide_x;
        end_y = raised_y - wide_y;
        end_z = points[5].z - wide_z;
    } else {
        end_x = wide_x + points[4].x;
        end_y = wide_y + lowered_y;
        end_z = wide_z + points[4].z;
    }
    points[6] = {.x = end_x, .y = end_y, .z = end_z};
    shape.brace_position = static_cast<float>(first_part / sum);
}

void Placement::place_type_seven() {
    auto& shape = bent.shape.emplace<WoodMagicFourPostShape>();
    auto& points = shape.points;
    auto const power = std::pow(static_cast<double>(std::sin(rotation_magnitude)), SINE_EXPONENT);
    auto const product = power * leg_factor();
    auto const negative_product = -(power * leg_factor());
    auto const signed_product = rotation < 0.0f ? negative_product : product;
    auto const front_width = wide_extent + signed_product;
    auto const back_width = wide_extent - signed_product;
    auto const tangent = static_cast<double>(std::tan(rotation));
    auto const posts = lay_out_post_pair(points[0], points[1], front_width, back_width, tangent);
    auto const half_sum = (posts.lowered_y + posts.raised_y) * 0.5f;
    auto const middle = half_sum + (-3.43535f);
    points[2] = {.x = points[0].x, .y = middle, .z = points[0].z};
    points[3] = {.x = points[1].x, .y = middle, .z = points[1].z};
}
}

void WoodMagicImplementation::place_tubes() {
    auto const count = static_cast<std::int32_t>(bents.size());
    if (count < 1) {
        return;
    }
    auto const thick = thick_posts;
    auto const wide_extent = thick ? 1.70894375 : 1.5;
    auto const wide_height = thick ? 2.4384f : 3.0f;
    for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(count); ++index) {
        auto& bent = bents.at(index);
        bent.front.length = 0.0f;
        bent.back.length = 0.0f;
        auto const section_index = static_cast<std::uint64_t>(static_cast<std::int64_t>(bent.style_index));
        bool has_rails = false;
        if (!sections.at(section_index).options.enable_supports) {
            has_rails = bent.left_catwalks || bent.right_catwalks || bent.left_handrails || bent.right_handrails;
        }
        auto const rotation = bent.rotation;
        auto const rotation_magnitude = std::fabs(rotation);
        auto const magnitude = static_cast<double>(rotation_magnitude);
        auto const angle = static_cast<float>(magnitude * 0x1.ca5dc1a63c1f8p5);
        Placement placement = {.wood = *this,
                               .bent = bent,
                               .post = bent_post_position(&bent),
                               .rotation = rotation,
                               .rotation_magnitude = rotation_magnitude,
                               .magnitude = magnitude,
                               .angle = angle,
                               .thick = thick,
                               .thin = !thick,
                               .has_rails = has_rails,
                               .wide_height = wide_height,
                               .wide_extent = wide_extent};
        if (angle < 25.0f) {
            placement.place_type_zero();
        } else if (angle < 60.0f || (placement.thin && angle <= 80.0f)) {
            placement.place_type_one();
        } else if (placement.thin && angle < THIRD_THRESHOLD) {
            placement.place_type_three();
        } else if (angle < 75.0f) {
            placement.place_type_two();
        } else if (thick && angle < THIRD_THRESHOLD) {
            placement.place_type_four();
        } else if (angle < 125.0f) {
            placement.place_type_five();
        } else if (angle < 160.0f) {
            placement.place_type_six();
        } else {
            placement.place_type_seven();
        }
    }
}

namespace {
constexpr float HALF = 0.5f;

constexpr std::int32_t CHORD_COUNT = 0xa7;

struct CatwalkBeamChain {
    WoodMagicImplementation* intern;
    bool open = true;

    CatwalkBeamChain& add(std::int32_t tube, float position, WoodMagicBeamNodePosition position_type, BeamNodeType node_type) {
        open = open && intern->catwalk_mode;
        if (open) {
            intern->add_beam_node(tube, position, position_type, node_type);
        }
        return *this;
    }
};
}

void WoodMagicImplementation::set_profile(float first, float second, float third, float fourth, float fifth) {
    pending_profile_set = true;
    pending_profile.values[0] = first;
    pending_profile.values[1] = second;
    pending_profile.values[2] = third;
    pending_profile.values[3] = fourth;
    pending_profile.values[4] = fifth;
}

void WoodMagicImplementation::set_post_profile(float size) {
    pending_profile_set = true;
    pending_profile.values[0] = simple_mode == WoodMagicDetail::full ? size : 0.0f;
    pending_profile.values[1] = 0.0f;
    pending_profile.values[2] = 0.0f;
    pending_profile.values[3] = 0.2f;
    pending_profile.values[4] = 0.2f;
}

std::int32_t WoodMagicImplementation::append_tube(WoodMagicNodeType first_type, std::int32_t first_node, WoodMagicNodeType second_type,
                                                    std::int32_t second_node,
                                                    std::uint8_t marker, std::uint16_t flags, float width, std::int32_t material) {
    if ((first_node | second_node) < 0) {
        pending_profile_set = false;
        return -1;
    }
    auto const count = elements.tubes.size();
    if (count >= MAXIMUM_ELEMENT_COUNT) {
        engine::Tools::intern_allege_message("Runtime Error", "too many tubes", __FILE__, __LINE__);
    }
    auto* const tube = &append_wood_default_tube(elements.tubes);
    tube->node1_index = first_node;
    tube->node2_index = second_node;
    tube->node2_type = second_type;
    tube->marker = marker;
    tube->node1_type = first_type;
    tube->flags = flags;
    tube->material = (flags & 0xe0) == 0x20 ? material : -1;
    tube->width = width;
    if (pending_profile_set) {
        tube->profile = pending_profile;
        pending_profile_set = false;
    } else {
        tube->profile = {};
    }
    return static_cast<std::int32_t>(count);
}

void WoodMagicImplementation::add_post_chord_path(std::int32_t bent_index, WoodMagicChordSet* chords, std::int32_t node, std::int32_t target,
                                                    std::int32_t rail, float heading) {
    auto const size = rail >= 0 ? 0.0f : 0.26f;
    if (target >= 0) {
        add_chord_path(bent_index, chords, 1, nullptr, node, 1, target, heading, size, true, rail, false);
        return;
    }
    add_chord_path(bent_index, chords, 1, nullptr, node, 1, rail, heading, size, false, -1, true);
}

namespace {
void add_step_connector(WoodMagicImplementation* intern, WoodMagicBent const* bent) {
    intern->add_connector(bent->step_coord);
}
}

struct BentContext {
    WoodMagicBent* bent;
    std::int32_t index;
    float heading;
    float rotation;
    float post_size;
    engine::Vector3<float> offset;
    std::int32_t left_rail;
    std::int32_t right_rail;
    std::int32_t supports_enabled;
    bool left_braced;
    bool right_braced;
    std::uint16_t brace_flags;
    std::uint8_t thick;
    ChordLevels* left_chords;
    ChordLevels* right_chords;
};

namespace {
constexpr float CHORD_SIZE = 0.26f;

constexpr float PROFILE_WIDTH = 0.2f;
}

void WoodMagicImplementation::build_two_post_bent(BentContext const& context, WoodMagicTwoPostShape const& shape) {
    auto* const bent = context.bent;
    auto const first_post = add_node(&shape.points[0]);
    auto const second_post = add_node(&shape.points[1]);
    add_post_chord_path(context.index, &(*context.left_chords)[0], first_post, -1, context.left_rail, context.heading);
    add_post_chord_path(context.index, &(*context.right_chords)[0], second_post, -1, context.right_rail, context.heading);
    set_post_profile(context.post_size);
    if (context.thick == 0) {
        auto const tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 5, 2, 0.0f);
        CatwalkBeamChain{.intern = this}
            .add(tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal)
            .add(tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal);
        add_step_connector(this, bent);
        return;
    }
    auto const first_tube = append_tube(WoodMagicNodeType::free_node, second_post, WoodMagicNodeType::free_node, first_post, 6, context.brace_flags | 2, 0.0f);
    set_post_profile(context.post_size);
    auto const second_tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 6, context.brace_flags | 1, 0.0f);
    CatwalkBeamChain{.intern = this}
        .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
    add_step_connector(this, bent);
}

void WoodMagicImplementation::build_brace_bent(BentContext const& context, WoodMagicBraceShape const& shape) {
    auto* const bent = context.bent;
    auto const brace_position = shape.brace_position;
    auto const first_post = add_node(&shape.points[0]);
    auto const second_post = add_node(&shape.points[1]);
    auto const brace_node = add_node(&shape.points[2]);
    if (context.thick == 0) {
        auto const raised = context.offset + shape.points[2];
        auto const raised_node = add_node(&raised);
        set_post_profile(context.post_size);
        auto const tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 5, 2, 0.0f);
        auto const beam_node = add_beam_node(tube, brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
        CatwalkBeamChain{.intern = this}
            .add(tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal)
            .add(tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal);
        auto const half_width = post_width * HALF;
        auto const margin = half_width + 0.001f;
        auto const slope = bent->brace_slope(-margin);
        if (context.rotation > 0.0f) {
            set_profile(0.0f, 0.0f, 0.0f, slope, PROFILE_WIDTH);
            auto const brace_tube = append_tube(WoodMagicNodeType::beam_node, beam_node, WoodMagicNodeType::free_node, raised_node, 5, 1, 0.0f);
            CatwalkBeamChain{.intern = this}.add(brace_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
        } else {
            set_profile(0.0f, 0.0f, 0.0f, PROFILE_WIDTH, slope);
            auto const brace_tube = append_tube(WoodMagicNodeType::free_node, raised_node, WoodMagicNodeType::beam_node, beam_node, 5, 1, 0.0f);
            CatwalkBeamChain{.intern = this}.add(brace_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
        }
    } else {
        auto const lowered = shape.points[2] - context.offset;
        auto const lowered_node = add_node(&lowered);
        auto const raised = context.offset + shape.points[2];
        auto const raised_node = add_node(&raised);
        set_post_profile(context.post_size);
        auto const first_tube = append_tube(WoodMagicNodeType::free_node, second_post, WoodMagicNodeType::free_node, first_post, 6, context.brace_flags | 2, 0.0f);
        set_post_profile(context.post_size);
        auto const second_tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 6, context.brace_flags | 1, 0.0f);
        auto const first_beam = add_beam_node(first_tube, 1.0f - brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
        auto const second_beam = add_beam_node(second_tube, brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
        CatwalkBeamChain{.intern = this}
            .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
            .add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
        auto const slope = bent->brace_slope(-0.12900001f);
        set_profile(0.0f, 0.0f, 0.0f, slope, PROFILE_WIDTH);
        auto const rising = context.rotation > 0.0f;
        auto const first_brace = append_tube(WoodMagicNodeType::beam_node, first_beam, WoodMagicNodeType::free_node, lowered_node, 6, context.brace_flags | 2, rising ? engine::radians(180.0f) : 0.0f);
        set_profile(0.0f, 0.0f, 0.0f, slope, PROFILE_WIDTH);
        auto const second_brace = append_tube(WoodMagicNodeType::beam_node, second_beam, WoodMagicNodeType::free_node, raised_node, 6, context.brace_flags | 1, rising ? 0.0f : engine::radians(180.0f));
        CatwalkBeamChain{.intern = this}
            .add(first_brace, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts)
            .add(second_brace, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
    }
    add_step_connector(this, bent);
    auto const rising = context.rotation > 0.0f;
    add_post_chord_path(context.index, &(*context.left_chords)[0], first_post, rising ? -1 : brace_node, context.left_rail, context.heading);
    add_post_chord_path(context.index, &(*context.right_chords)[0], second_post, rising ? brace_node : -1, context.right_rail, context.heading);
}

void WoodMagicImplementation::build_raised_brace_bent(BentContext const& context, WoodMagicRaisedBraceShape const& shape) {
    auto* const bent = context.bent;
    auto const brace_position = shape.brace_position;
    auto const first_post = add_node(&shape.points[0]);
    auto const second_post = add_node(&shape.points[1]);
    std::int32_t brace_top_node = -1;
    if (context.supports_enabled != 0) {
        brace_top_node = add_node(&shape.brace_top);
    }
    auto const brace_length = engine::length(shape.brace_top - shape.points[2]) + PROFILE_WIDTH;
    auto const brace_node = add_node(&shape.points[2]);
    if (context.thick == 0) {
        auto const raised = context.offset + shape.points[2];
        auto const raised_node = add_node(&raised);
        set_post_profile(context.post_size);
        auto const tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 5, 2, 0.0f);
        auto const beam_node = add_beam_node(tube, brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
        CatwalkBeamChain{.intern = this}
            .add(tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal)
            .add(tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal);
        auto const half_width = post_width * HALF;
        auto const margin = half_width + 0.001f;
        auto const slope = bent->brace_slope(-margin);
        if (context.rotation > 0.0f) {
            set_profile(0.0f, 0.0f, 0.0f, slope, brace_length);
            auto const brace_tube = append_tube(WoodMagicNodeType::beam_node, beam_node, WoodMagicNodeType::free_node, raised_node, 5, 1, 0.0f);
            CatwalkBeamChain{.intern = this}.add(brace_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
            if (context.supports_enabled != 0) {
                CatwalkBeamChain{.intern = this}.add(brace_tube, -PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::medium_nuts);
            }
        } else {
            set_profile(0.0f, 0.0f, 0.0f, brace_length, slope);
            auto const brace_tube = append_tube(WoodMagicNodeType::free_node, raised_node, WoodMagicNodeType::beam_node, beam_node, 5, 1, 0.0f);
            CatwalkBeamChain{.intern = this}.add(brace_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
            if (context.supports_enabled != 0) {
                CatwalkBeamChain{.intern = this}.add(brace_tube, PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::medium_nuts);
            }
        }
    } else {
        auto const lowered = shape.points[2] - context.offset;
        auto const lowered_node = add_node(&lowered);
        auto const raised = context.offset + shape.points[2];
        auto const raised_node = add_node(&raised);
        set_post_profile(context.post_size);
        auto const first_tube = append_tube(WoodMagicNodeType::free_node, second_post, WoodMagicNodeType::free_node, first_post, 6, context.brace_flags | 2, 0.0f);
        set_post_profile(context.post_size);
        auto const second_tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 6, context.brace_flags | 1, 0.0f);
        CatwalkBeamChain{.intern = this}
            .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
            .add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
        auto const first_beam = add_beam_node(first_tube, 1.0f - brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
        auto const second_beam = add_beam_node(second_tube, brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
        auto const slope = bent->brace_slope(-0.12900001f);
        set_profile(0.0f, 0.0f, 0.0f, slope, brace_length);
        auto const rising = context.rotation > 0.0f;
        auto const first_brace = append_tube(WoodMagicNodeType::beam_node, first_beam, WoodMagicNodeType::free_node, lowered_node, 6, context.brace_flags | 2, rising ? engine::radians(180.0f) : 0.0f);
        set_profile(0.0f, 0.0f, 0.0f, slope, brace_length);
        auto const second_brace = append_tube(WoodMagicNodeType::beam_node, second_beam, WoodMagicNodeType::free_node, raised_node, 6, context.brace_flags | 1, rising ? 0.0f : engine::radians(180.0f));
        CatwalkBeamChain{.intern = this}
            .add(first_brace, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts)
            .add(second_brace, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::medium_nuts);
        if (context.supports_enabled != 0) {
            CatwalkBeamChain{.intern = this}
                .add(first_brace, -PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::medium_nuts)
                .add(second_brace, -PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::medium_nuts);
        }
    }
    add_step_connector(this, bent);
    auto const rising = context.rotation > 0.0f;
    add_post_chord_path(context.index, &(*context.left_chords)[0], first_post, rising ? -1 : brace_node, context.left_rail, context.heading);
    add_post_chord_path(context.index, &(*context.right_chords)[0], second_post, rising ? brace_node : -1, context.right_rail, context.heading);
    auto const foot = add_foot_node(context.index, bent, &brace_top_node, context.rotation > 0.0f ? 1 : 0, context.heading, CHORD_SIZE, 63.0);
    if (foot < 0) {
        return;
    }
    auto* const chords = context.rotation > 0.0f ? &(*context.right_chords)[1] : &(*context.left_chords)[1];
    add_chord_path(context.index, chords, 1, nullptr, foot, 1, brace_top_node, context.heading, CHORD_SIZE, false, -1, true);
}

namespace {
constexpr float THICK_POST_SIZE = 0.0889f;
}

void WoodMagicImplementation::build_beam_bent(BentContext const& context, WoodMagicBeamShape const& shape) {
    auto* const bent = context.bent;
    auto const first_post = add_node(&shape.points[0]);
    auto const second_post = add_node(&shape.points[1]);
    std::int32_t beam_top_node = -1;
    set_post_profile(THICK_POST_SIZE);
    auto const first_tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 6, context.brace_flags | 2, 0.0f);
    set_post_profile(THICK_POST_SIZE);
    auto const second_tube = append_tube(WoodMagicNodeType::free_node, second_post, WoodMagicNodeType::free_node, first_post, 6, context.brace_flags | 1, 0.0f);
    CatwalkBeamChain{.intern = this}
        .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
    auto const first_beam = add_beam_node(first_tube, shape.beam_offset, WoodMagicBeamNodePosition::meters_from_first_node, BeamNodeType::standard_node);
    auto const second_beam = add_beam_node(second_tube, -shape.beam_offset, WoodMagicBeamNodePosition::meters_from_second_node, BeamNodeType::standard_node);
    auto const upper = shape.points[2] + bent->forward * -0.0889f;
    auto const upper_node = add_node(&upper);
    auto const lower = bent->forward * THICK_POST_SIZE + shape.points[2];
    auto const lower_node = add_node(&lower);
    auto const slope = bent->brace_slope(-0.128f);
    set_profile(0.0f, 0.0f, 0.0f, 0.5f, slope);
    auto const angle = context.heading + engine::radians(90.0f);
    auto const first_brace = append_tube(WoodMagicNodeType::free_node, upper_node, WoodMagicNodeType::beam_node, first_beam, 6, context.brace_flags | 0x12, angle);
    set_profile(0.0f, 0.0f, 0.0f, slope, 0.5f);
    auto const second_brace = append_tube(WoodMagicNodeType::beam_node, second_beam, WoodMagicNodeType::free_node, lower_node, 6, context.brace_flags | 0x10, angle);
    CatwalkBeamChain{.intern = this}
        .add(first_brace, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(second_brace, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
    add_step_connector(this, bent);
    if (context.supports_enabled != 0) {
        beam_top_node = add_node(&shape.points[3]);
    }
    WoodMagicChordSet* middle_chords = nullptr;
    std::int32_t middle_node = 0;
    if (context.rotation > 0.0f) {
        add_post_chord_path(context.index, &(*context.left_chords)[0], first_post, -1, context.left_rail, context.heading);
        middle_chords = &(*context.right_chords)[0];
        middle_node = second_post;
    } else {
        add_post_chord_path(context.index, &(*context.right_chords)[0], second_post, -1, context.right_rail, context.heading);
        middle_chords = &(*context.left_chords)[0];
        middle_node = first_post;
    }
    add_chord_path(context.index, middle_chords, 1, nullptr, middle_node, 1, -1, context.heading, CHORD_SIZE, true, -1, true);
    auto const foot = add_foot_node(context.index, bent, &beam_top_node, context.rotation > 0.0f ? 1 : 0, context.heading, CHORD_SIZE, 63.0);
    if (foot < 0) {
        return;
    }
    auto* const chords = context.rotation > 0.0f ? &(*context.right_chords)[1] : &(*context.left_chords)[1];
    add_chord_path(context.index, chords, 1, nullptr, foot, 1, beam_top_node, context.heading, 0.1f, false, -1, true);
}

void WoodMagicImplementation::set_double_brace_profile(float post_size, float fourth, float fifth) {
    pending_profile_set = true;
    pending_profile.values[0] = simple_mode == WoodMagicDetail::full ? post_size : 0.0f;
    pending_profile.values[1] = 0.0f;
    pending_profile.values[2] = 0.0f;
    pending_profile.values[3] = fourth;
    pending_profile.values[4] = fifth;
}

void WoodMagicImplementation::build_double_brace_bent(BentContext const& context, WoodMagicDoubleBraceShape const& shape) {
    auto* const bent = context.bent;
    auto const first_post = add_node(&shape.points[0]);
    auto const second_post = add_node(&shape.points[1]);
    auto const third_post = add_node(&shape.points[2]);
    auto const fourth_post = add_node(&shape.points[3]);
    set_double_brace_profile(context.post_size, shape.profile_size, shape.profile_size);
    auto const rising = (context.supports_enabled | (context.rotation > 0.0f ? 1 : 0)) == 1;
    auto const falling = (context.supports_enabled | (context.rotation < 0.0f ? 1 : 0)) == 1;
    if (context.thick == 0) {
        auto const first_tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 5, 1, 0.0f);
        set_double_brace_profile(context.post_size, shape.profile_ends[0], shape.profile_ends[1]);
        auto const second_tube = append_tube(WoodMagicNodeType::free_node, third_post, WoodMagicNodeType::free_node, fourth_post, 5, 0, 0.0f);
        CatwalkBeamChain{.intern = this}
            .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal)
            .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal);
        if (rising) {
            CatwalkBeamChain{.intern = this}.add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal);
        }
        if (falling) {
            CatwalkBeamChain{.intern = this}.add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_normal);
        }
        auto const first_beam = add_beam_node(first_tube, shape.beam_positions[0], WoodMagicBeamNodePosition::meters_from_first_node, BeamNodeType::standard_node);
        auto const second_beam = add_beam_node(second_tube, shape.beam_positions[1], WoodMagicBeamNodePosition::meters_from_first_node, BeamNodeType::standard_node);
        auto const half_width = post_width * HALF;
        auto const margin = half_width + 0.001f;
        auto const slope = bent->brace_slope(-margin);
        set_profile(0.0f, 0.0f, 0.0f, slope, slope);
        append_tube(WoodMagicNodeType::beam_node, first_beam, WoodMagicNodeType::beam_node, second_beam, 5, 0x10, context.heading + engine::radians(90.0f));
    } else {
        auto const first_tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 6, context.brace_flags | 2, 0.0f);
        set_double_brace_profile(context.post_size, shape.profile_size, shape.profile_size);
        auto const first_back_tube = append_tube(WoodMagicNodeType::free_node, second_post, WoodMagicNodeType::free_node, first_post, 6, context.brace_flags | 1, 0.0f);
        set_double_brace_profile(context.post_size, shape.profile_ends[0], shape.profile_ends[1]);
        auto const second_tube = append_tube(WoodMagicNodeType::free_node, third_post, WoodMagicNodeType::free_node, fourth_post, 6, context.brace_flags | 2, 0.0f);
        set_double_brace_profile(context.post_size, shape.profile_ends[1], shape.profile_ends[0]);
        auto const second_back_tube = append_tube(WoodMagicNodeType::free_node, fourth_post, WoodMagicNodeType::free_node, third_post, 6, context.brace_flags, 0.0f);
        CatwalkBeamChain{.intern = this}
            .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
            .add(first_back_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(first_back_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
        if (rising) {
            CatwalkBeamChain{.intern = this}
                .add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
                .add(second_back_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
        }
        if (falling) {
            CatwalkBeamChain{.intern = this}
                .add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
                .add(second_back_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special);
        }
        auto const first_beam = add_beam_node(first_tube, shape.beam_positions[0], WoodMagicBeamNodePosition::meters_from_first_node, BeamNodeType::standard_node);
        auto const second_beam = add_beam_node(second_tube, shape.beam_positions[1], WoodMagicBeamNodePosition::meters_from_first_node, BeamNodeType::standard_node);
        auto const first_back_beam = add_beam_node(first_back_tube, -shape.beam_positions[0], WoodMagicBeamNodePosition::meters_from_second_node, BeamNodeType::standard_node);
        auto const second_back_beam = add_beam_node(second_back_tube, -shape.beam_positions[1], WoodMagicBeamNodePosition::meters_from_second_node, BeamNodeType::standard_node);
        auto const slope = bent->brace_slope(-0.128f);
        set_profile(0.0f, 0.0f, 0.0f, slope, slope);
        auto const angle = context.heading + engine::radians(90.0f);
        append_tube(WoodMagicNodeType::beam_node, second_beam, WoodMagicNodeType::beam_node, first_beam, 6, context.brace_flags | 0x12, angle);
        set_profile(0.0f, 0.0f, 0.0f, slope, slope);
        auto const opposite_angle = static_cast<float>(static_cast<double>(angle) + engine::radians(180.0));
        append_tube(WoodMagicNodeType::beam_node, second_back_beam, WoodMagicNodeType::beam_node, first_back_beam, 6, context.brace_flags | 0x10, opposite_angle);
    }
    add_step_connector(this, bent);
    if (context.rotation > 0.0f) {
        add_post_chord_path(context.index, &(*context.left_chords)[0], first_post, -1, context.left_rail, context.heading);
        add_chord_path(context.index, &(*context.right_chords)[0], 1, nullptr, second_post, 1, third_post, context.heading, CHORD_SIZE, true, -1, true);
        if ((context.supports_enabled & 1) != 0) {
            add_chord_path(context.index, &(*context.right_chords)[1], 1, nullptr, fourth_post, 1, -1, context.heading, CHORD_SIZE, true, -1, true);
        }
        return;
    }
    add_post_chord_path(context.index, &(*context.right_chords)[0], second_post, -1, context.right_rail, context.heading);
    add_chord_path(context.index, &(*context.left_chords)[0], 1, nullptr, first_post, 1, fourth_post, context.heading, CHORD_SIZE, true, -1, true);
    if (context.supports_enabled != 0) {
        add_chord_path(context.index, &(*context.left_chords)[1], 1, nullptr, third_post, 1, -1, context.heading, CHORD_SIZE, true, -1, true);
    }
}

void WoodMagicImplementation::add_side_post(BentContext const& context, engine::Vector3<float> const& side, float lift, WoodMagicChordSet* chords,
                                              std::int32_t post) {
    auto const lift_across = lift * 0.0f;
    engine::Vector3<float> const position = {.x = side.x + lift_across, .y = side.y + lift, .z = side.z + lift_across};
    auto const node = add_node(&position);
    add_chord_path(context.index, chords, 0, nullptr, node, 1, -1, context.heading, 0.0f, true, -1, true);
    set_profile(0.0f, 0.0f, 0.0f, 0.0f, CHORD_SIZE);
    add_tube(context.heading, context.index, 0, WoodMagicNodeType::free_node, node, WoodMagicNodeType::free_node, post, 1, 0, false, false, true);
}

void WoodMagicImplementation::build_tower_bent(BentContext const& context, WoodMagicTowerShape const& shape) {
    auto* const bent = context.bent;
    auto const brace_position = shape.brace_position;
    std::array<std::int32_t, 8> posts;
    for (std::size_t point = 0; point < posts.size(); ++point) {
        posts[point] = add_node(&shape.points[point]);
    }
    auto const first_top = *node_at(posts[0]);
    auto const first_bottom = *node_at(posts[4]);
    auto const second_bottom = *node_at(posts[4]);
    auto const second_top = *node_at(posts[1]);
    auto const third_top = *node_at(posts[2]);
    float first_length = 0;
    float second_length = 0;
    float third_length = 0;
    engine::Vector3<float> last_point;
    std::int32_t far_post = 0;
    if (context.rotation > 0.0f) {
        auto const lower = *node_at(posts[6]);
        first_length = PROFILE_WIDTH;
        second_length = engine::length(third_top - lower) + PROFILE_WIDTH;
        auto const upper = *node_at(posts[6]);
        auto const end = *node_at(posts[7]);
        third_length = second_length + engine::length(upper - end);
        last_point = *node_at(posts[7]);
        far_post = posts[5];
    } else {
        auto const lower = *node_at(posts[5]);
        first_length = engine::length(third_top - lower) + PROFILE_WIDTH;
        auto const middle = *node_at(posts[5]);
        auto const next = *node_at(posts[6]);
        second_length = first_length + engine::length(middle - next);
        auto const upper = *node_at(posts[6]);
        auto const end = *node_at(posts[7]);
        third_length = second_length + engine::length(upper - end);
        last_point = *node_at(posts[7]);
        far_post = posts[3];
    }
    auto const fourth_squared = squared_distance(last_point, *node_at(far_post));
    set_post_profile(THICK_POST_SIZE);
    auto const first_tube = append_tube(WoodMagicNodeType::free_node, posts[1], WoodMagicNodeType::free_node, posts[0], 6, context.brace_flags | 2, 0.0f);
    set_post_profile(THICK_POST_SIZE);
    auto const second_tube = append_tube(WoodMagicNodeType::free_node, posts[0], WoodMagicNodeType::free_node, posts[1], 6, context.brace_flags, 0.0f);
    set_post_profile(THICK_POST_SIZE);
    auto const third_tube = append_tube(WoodMagicNodeType::free_node, posts[3], WoodMagicNodeType::free_node, posts[2], 6, context.brace_flags | 2, 0.0f);
    set_post_profile(THICK_POST_SIZE);
    auto const fourth_tube = append_tube(WoodMagicNodeType::free_node, posts[2], WoodMagicNodeType::free_node, posts[3], 6, context.brace_flags, 0.0f);
    auto const top_length = engine::length(first_top - first_bottom) + PROFILE_WIDTH;
    auto const top_sum = top_length + engine::length(second_bottom - second_top);
    auto const fourth_length = third_length + std::sqrt(fourth_squared);
    CatwalkBeamChain{.intern = this}
        .add(first_tube, -PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_nuts_special)
        .add(first_tube, -top_length, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_nuts_special)
        .add(first_tube, -top_sum, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_bolts_special)
        .add(second_tube, PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_bolts_special)
        .add(second_tube, top_length, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_bolts_special)
        .add(second_tube, top_sum, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_nuts_special)
        .add(third_tube, -first_length, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_nuts_special)
        .add(third_tube, -second_length, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_nuts_special)
        .add(third_tube, -third_length, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_bolts_special)
        .add(third_tube, -fourth_length, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_bolts_special)
        .add(fourth_tube, first_length, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_bolts_special)
        .add(fourth_tube, second_length, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_bolts_special)
        .add(fourth_tube, third_length, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_nuts_special)
        .add(fourth_tube, fourth_length, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_nuts_special);
    auto const first_beam = add_beam_node(first_tube, 1.0f - brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
    auto const second_beam = add_beam_node(second_tube, brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
    auto const slope = bent->brace_slope(-0.12900001f);
    auto const rising = context.rotation > 0.0f;
    auto const third_beam = add_beam_node(third_tube, rising ? 0.0f : 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
    auto const fourth_beam = add_beam_node(fourth_tube, rising ? 1.0f : 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
    set_profile(0.0f, 0.0f, 0.0f, slope, slope);
    append_tube(WoodMagicNodeType::beam_node, first_beam, WoodMagicNodeType::beam_node, third_beam, 6, context.brace_flags | 2, rising ? engine::radians(180.0f) : 0.0f);
    set_profile(0.0f, 0.0f, 0.0f, slope, slope);
    append_tube(WoodMagicNodeType::beam_node, second_beam, WoodMagicNodeType::beam_node, fourth_beam, 6, context.brace_flags, rising ? 0.0f : engine::radians(180.0f));
    set_profile(0.0f, 0.0f, 0.0f, CHORD_SIZE, CHORD_SIZE);
    if (rising) {
        add_tube(context.heading, context.index, 0, WoodMagicNodeType::free_node, posts[0], WoodMagicNodeType::free_node, posts[2], 1, 2, false, false, true);
    } else {
        add_tube(context.heading, context.index, 0, WoodMagicNodeType::free_node, posts[1], WoodMagicNodeType::free_node, posts[3], 1, 2, false, false, true);
    }
    set_profile(0.0f, 0.0f, 0.0f, CHORD_SIZE, CHORD_SIZE);
    add_tube(context.heading, context.index, 0, WoodMagicNodeType::free_node, posts[4], WoodMagicNodeType::free_node, posts[5], 1, 0, false, false, true);
    add_step_connector(this, bent);
    add_chord_path(context.index, &(*context.left_chords)[0], 1, nullptr, posts[6], 1, -1, context.heading, CHORD_SIZE, true, -1, true);
    add_chord_path(context.index, &(*context.right_chords)[0], 1, nullptr, posts[7], 1, -1, context.heading, CHORD_SIZE, true, -1, true);
    if (context.rotation > 0.0f) {
        auto const anchor = *node_at(posts[1]);
        auto const side = bent->right * shape.side_offset + anchor;
        add_side_post(context, side, shape.lift, &(*context.right_chords)[1], posts[1]);
        return;
    }
    auto const anchor = *node_at(posts[0]);
    auto const side = anchor - bent->right * shape.side_offset;
    add_side_post(context, side, shape.lift, &(*context.left_chords)[1], posts[0]);
}

void WoodMagicImplementation::build_half_tower_bent(BentContext const& context, WoodMagicHalfTowerShape const& shape) {
    auto* const bent = context.bent;
    auto const brace_position = shape.brace_position;
    std::array<std::int32_t, 7> posts;
    for (std::size_t point = 0; point < posts.size(); ++point) {
        posts[point] = add_node(&shape.points[point]);
    }
    auto const brace_length = shape.brace_length;
    auto const bottom = *node_at(posts[4]);
    auto const foot = *node_at(posts[6]);
    auto const lowered = shape.points[3] - context.offset;
    auto const lowered_node = add_node(&lowered);
    auto const raised = context.offset + shape.points[3];
    auto const raised_node = add_node(&raised);
    auto const extended_length = brace_length + PROFILE_WIDTH;
    auto const rising = context.rotation > 0.0f;
    auto const front_profile = rising ? extended_length : PROFILE_WIDTH;
    auto const back_profile = rising ? PROFILE_WIDTH : extended_length;
    set_double_brace_profile(THICK_POST_SIZE, front_profile, back_profile);
    auto const first_tube = append_tube(WoodMagicNodeType::free_node, posts[1], WoodMagicNodeType::free_node, posts[0], 6, context.brace_flags | 2, 0.0f);
    set_double_brace_profile(THICK_POST_SIZE, back_profile, front_profile);
    auto const second_tube = append_tube(WoodMagicNodeType::free_node, posts[0], WoodMagicNodeType::free_node, posts[1], 6, context.brace_flags, 0.0f);
    CatwalkBeamChain{.intern = this}
        .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
    auto const first_beam = add_beam_node(first_tube, 1.0f - brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
    auto const second_beam = add_beam_node(second_tube, brace_position, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::standard_node);
    auto const slope = -bent->brace_slope(0.12900001f);
    if (rising) {
        CatwalkBeamChain{.intern = this}
            .add(first_tube, PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::medium_nuts)
            .add(second_tube, -PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::medium_nuts);
        set_profile(0.0f, 0.0f, 0.0f, PROFILE_WIDTH, slope);
        auto const first_brace = append_tube(WoodMagicNodeType::free_node, lowered_node, WoodMagicNodeType::beam_node, first_beam, 6, context.brace_flags | 2, 0.0f);
        set_profile(0.0f, 0.0f, 0.0f, slope, PROFILE_WIDTH);
        auto const second_brace = append_tube(WoodMagicNodeType::beam_node, second_beam, WoodMagicNodeType::free_node, raised_node, 6, context.brace_flags, 0.0f);
        CatwalkBeamChain{.intern = this}
            .add(first_brace, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(second_brace, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
    } else {
        CatwalkBeamChain{.intern = this}
            .add(first_tube, -PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::medium_nuts)
            .add(second_tube, PROFILE_WIDTH, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::medium_nuts);
        set_profile(0.0f, 0.0f, 0.0f, slope, PROFILE_WIDTH);
        auto const first_brace = append_tube(WoodMagicNodeType::beam_node, first_beam, WoodMagicNodeType::free_node, lowered_node, 6, context.brace_flags | 2, 0.0f);
        set_profile(0.0f, 0.0f, 0.0f, PROFILE_WIDTH, slope);
        auto const second_brace = append_tube(WoodMagicNodeType::free_node, raised_node, WoodMagicNodeType::beam_node, second_beam, 6, context.brace_flags, 0.0f);
        CatwalkBeamChain{.intern = this}
            .add(first_brace, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
            .add(second_brace, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
    }
    set_post_profile(context.post_size);
    auto const third_tube = append_tube(WoodMagicNodeType::free_node, posts[4], WoodMagicNodeType::free_node, posts[5], 6, context.brace_flags | 2, 0.0f);
    set_post_profile(context.post_size);
    auto const fourth_tube = append_tube(WoodMagicNodeType::free_node, posts[5], WoodMagicNodeType::free_node, posts[4], 6, context.brace_flags, 0.0f);
    auto const foot_length = engine::length(bottom - foot) + PROFILE_WIDTH;
    CatwalkBeamChain{.intern = this}
        .add(third_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(third_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(fourth_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(fourth_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(third_tube, foot_length, WoodMagicBeamNodePosition::meters_from_beam_start, BeamNodeType::ledger_bolts_special)
        .add(fourth_tube, -foot_length, WoodMagicBeamNodePosition::meters_from_beam_end, BeamNodeType::ledger_nuts_special);
    add_step_connector(this, bent);
    set_profile(0.0f, 0.0f, 0.0f, CHORD_SIZE, CHORD_SIZE);
    if (context.rotation > 0.0f) {
        add_tube(context.heading, context.index, 0, WoodMagicNodeType::free_node, posts[0], WoodMagicNodeType::free_node, posts[4], 1, 0, false, false, true);
        add_chord_path(context.index, &(*context.right_chords)[0], 1, nullptr, posts[5], 1, posts[3], context.heading, CHORD_SIZE, true, posts[1], true);
        add_chord_path(context.index, &(*context.left_chords)[0], 1, nullptr, posts[6], 1, -1, context.heading, CHORD_SIZE, true, -1, true);
        auto const anchor = *node_at(posts[2]);
        auto const side = bent->right * shape.side_offset + anchor;
        add_side_post(context, side, shape.lift, &(*context.right_chords)[1], posts[2]);
        return;
    }
    add_tube(context.heading, context.index, 0, WoodMagicNodeType::free_node, posts[1], WoodMagicNodeType::free_node, posts[5], 1, 0, false, false, true);
    add_chord_path(context.index, &(*context.left_chords)[0], 1, nullptr, posts[4], 1, posts[3], context.heading, CHORD_SIZE, true, posts[0], true);
    add_chord_path(context.index, &(*context.right_chords)[0], 1, nullptr, posts[6], 1, -1, context.heading, CHORD_SIZE, true, -1, true);
    auto const anchor = *node_at(posts[2]);
    auto const side = anchor - bent->right * shape.side_offset;
    add_side_post(context, side, shape.lift, &(*context.left_chords)[1], posts[2]);
}

void WoodMagicImplementation::build_four_post_bent(BentContext const& context, WoodMagicFourPostShape const& shape) {
    auto* const bent = context.bent;
    auto const first_post = add_node(&shape.points[0]);
    auto const second_post = add_node(&shape.points[1]);
    auto const third_post = add_node(&shape.points[2]);
    auto const fourth_post = add_node(&shape.points[3]);
    set_post_profile(THICK_POST_SIZE);
    auto const first_tube = append_tube(WoodMagicNodeType::free_node, first_post, WoodMagicNodeType::free_node, second_post, 6, context.brace_flags | 2, 0.0f);
    set_post_profile(THICK_POST_SIZE);
    auto const second_tube = append_tube(WoodMagicNodeType::free_node, second_post, WoodMagicNodeType::free_node, first_post, 6, context.brace_flags, 0.0f);
    set_post_profile(THICK_POST_SIZE);
    auto const third_tube = append_tube(WoodMagicNodeType::free_node, third_post, WoodMagicNodeType::free_node, fourth_post, 6, context.brace_flags | 2, 0.0f);
    set_post_profile(THICK_POST_SIZE);
    auto const fourth_tube = append_tube(WoodMagicNodeType::free_node, fourth_post, WoodMagicNodeType::free_node, third_post, 6, context.brace_flags, 0.0f);
    CatwalkBeamChain{.intern = this}
        .add(first_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(first_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(second_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(second_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(third_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(third_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special)
        .add(fourth_tube, 0.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_bolts_special)
        .add(fourth_tube, 1.0f, WoodMagicBeamNodePosition::tube_fraction, BeamNodeType::ledger_nuts_special);
    add_step_connector(this, bent);
    add_chord_path(context.index, &(*context.left_chords)[0], 1, nullptr, third_post, 1, first_post, context.heading, CHORD_SIZE, true, -1, true);
    add_chord_path(context.index, &(*context.right_chords)[0], 1, nullptr, fourth_post, 1, second_post, context.heading, CHORD_SIZE, true, -1, true);
}

namespace {
bool bent_braced(BentContext const& context) {
    return context.supports_enabled != 0 || (context.left_braced && context.rotation > 0.0f) || (context.right_braced && context.rotation < 0.0f);
}
}

void WoodMagicImplementation::drop_side_to_ground(BentContext const& context, ChordLevels& levels, bool left_side) {
    WoodMagicChordSet const* last = nullptr;
    std::int64_t level = -1;
    for (std::size_t candidate = 0; candidate < CHORD_LEVELS - 1; ++candidate) {
        if (levels[candidate].used) {
            last = &levels[candidate];
            level = static_cast<std::int64_t>(candidate);
        }
    }
    if (last == nullptr) {
        return;
    }
    auto const node = last->chords[0].node;
    if (node < 0) {
        return;
    }
    auto const* const fund = fund_node_at(node);
    auto const x = fund->position.x;
    auto const z = fund->position.z;
    for (auto lanes = level; lanes != 4; ++lanes) {
        drop_chord_to_ground(context.index, x, z, static_cast<std::int32_t>(lanes), context.heading, left_side, &context.bent->right, last,
                                     &levels[static_cast<std::size_t>(lanes + 1)]);
    }
}

void WoodMagicImplementation::attach_side_chords(BentContext const& context, ChordLevels& levels, bool outward, AttachChord attach) {
    for (std::size_t level = 0; level < CHORD_LEVELS - 1; ++level) {
        if (!levels[level].used) {
            return;
        }
        auto const node = levels[level].chords[0].node;
        if (node < 0) {
            return;
        }
        if (levels[level + 1].used) {
            continue;
        }
        auto const* const fund = fund_node_at(node);
        auto const shift_x = spacing * context.bent->right.x;
        auto const shift_z = spacing * context.bent->right.z;
        auto const x = outward ? fund->position.x + shift_x : fund->position.x - shift_x;
        auto const z = outward ? fund->position.z + shift_z : fund->position.z - shift_z;
        (this->*attach)(context.index, x, z, context.heading, static_cast<std::int32_t>(level), &levels[level], &levels[level + 1]);
    }
}

void WoodMagicImplementation::build_bent(BentContext const& context) {
    struct BentBuilder {
        WoodMagicImplementation* intern;
        BentContext const& context;

        void operator()(std::monostate) const {}

        void operator()(WoodMagicTwoPostShape const& shape) const {
            intern->build_two_post_bent(context, shape);
        }

        void operator()(WoodMagicBraceShape const& shape) const {
            intern->build_brace_bent(context, shape);
        }

        void operator()(WoodMagicRaisedBraceShape const& shape) const {
            intern->build_raised_brace_bent(context, shape);
        }

        void operator()(WoodMagicBeamShape const& shape) const {
            if (bent_braced(context)) {
                intern->build_beam_bent(context, shape);
            }
        }

        void operator()(WoodMagicDoubleBraceShape const& shape) const {
            if (bent_braced(context)) {
                intern->build_double_brace_bent(context, shape);
            }
        }

        void operator()(WoodMagicTowerShape const& shape) const {
            if (context.supports_enabled != 0) {
                intern->build_tower_bent(context, shape);
            }
        }

        void operator()(WoodMagicHalfTowerShape const& shape) const {
            if (context.supports_enabled != 0) {
                intern->build_half_tower_bent(context, shape);
            }
        }

        void operator()(WoodMagicFourPostShape const& shape) const {
            if (context.supports_enabled != 0) {
                intern->build_four_post_bent(context, shape);
            }
        }
    };
    std::visit(BentBuilder{.intern = this, .context = context}, context.bent->shape);
}

std::int32_t WoodMagicImplementation::add_lowered_rail_node(std::int32_t rail) {
    auto lowered = elements.nodes.at(static_cast<std::uint32_t>(rail));
    lowered.y = lowered.y + -0.48f;
    return add_node(&lowered);
}

void WoodMagicImplementation::attach_wide_supports(BentContext const& context, WoodSegmentOptions const& options, std::int32_t& left_legs,
                                                     std::int32_t& right_legs) {
    collision_checks = options.collision_detection;
    auto const left_wide = options.left_wide_supports;
    auto const right_wide = options.right_wide_supports;
    left_legs = 1;
    right_legs = 1;
    auto const style = build_style;
    if (style == WoodenSupportBuildStyle::steeple) {
        if (left_wide) {
            drop_side_to_ground(context, *context.left_chords, true);
            left_legs = 0;
        }
        if (right_wide) {
            drop_side_to_ground(context, *context.right_chords, false);
            right_legs = 0;
        }
        return;
    }
    if (style != WoodenSupportBuildStyle::cathedral && style != WoodenSupportBuildStyle::chapel) {
        return;
    }
    auto const attach =
        style == WoodenSupportBuildStyle::cathedral ? &WoodMagicImplementation::attach_right_chord : &WoodMagicImplementation::attach_left_chord;
    if (left_wide) {
        attach_side_chords(context, *context.left_chords, false, attach);
    }
    if (right_wide) {
        attach_side_chords(context, *context.right_chords, true, attach);
    }
}

void WoodMagicImplementation::add_catwalk_end(WoodMagicBraceEnd const& end, bool enabled, WoodSegmentOptions const& options, std::int32_t& node,
                                                float& length, std::int32_t& continued) {
    if (!(end.length > 0.0f) || !enabled) {
        continued = 0;
        node = -1;
        return;
    }
    auto const position = end.position;
    if (node >= 0) {
        auto const& previous = elements.nodes[static_cast<std::uint32_t>(node)];
        if (previous.x == position.x && previous.y == position.y && previous.z == position.z) {
            return;
        }
    }
    auto const added = add_node(&position);
    if (node >= 0 && added >= 0) {
        add_catwalk(engine::propagating_minimum(length, 2.0f), engine::propagating_minimum(end.length, 2.0f), node, added, continued != 0 ? 1 : 0,
                            !options.catwalk_color_overridden ? 0x60 : 0x20, static_cast<std::int32_t>(options.catwalk_color));
        continued = 1;
    }
    length = end.length;
    node = added;
}

void WoodMagicImplementation::smooth_tubes() {
    auto const tube_total = static_cast<std::int32_t>(bents.size());
    if (tube_total < 2) {
        return;
    }
    auto const limit = static_cast<std::uint32_t>(tube_total) - 1;
    for (std::uint64_t index = 0; index != limit; ++index) {
        if ((index & 1) == 0) {
            continue;
        }
        auto& tube = bents.at(index);
        auto const start_width = tube.front.length;
        auto const end_width = tube.back.length;
        if (!(start_width > 0.0f) && !(end_width > 0.0f)) {
            continue;
        }
        auto const shape_type = tube.shape.index();
        auto const last_index = static_cast<std::int32_t>(limit);
        std::int32_t previous_index;
        std::int32_t next_index;
        if (closed_circuit) {
            previous_index = static_cast<std::int32_t>((static_cast<std::uint32_t>(index) - 1) % limit);
            next_index = static_cast<std::int32_t>((static_cast<std::uint32_t>(index) + 1) % limit);
        } else {
            auto before = static_cast<std::int32_t>(index) - 1;
            before = before < last_index ? before : last_index;
            previous_index = index > 1 ? before : 0;
            auto const following = static_cast<std::int32_t>(index) + 1;
            next_index = following >= last_index ? last_index : following;
        }
        if (((previous_index | next_index) & 1) != 0) {
            continue;
        }
        auto& previous_tube = bents.at(static_cast<std::uint64_t>(static_cast<std::int64_t>(previous_index)));
        auto& next_tube = bents.at(static_cast<std::uint64_t>(static_cast<std::int64_t>(next_index)));
        auto const types_differ = !(shape_type == previous_tube.shape.index() && shape_type == next_tube.shape.index());
        if (start_width > 0.0f) {
            float blended_width = 0.0f;
            auto const previous_start_width = previous_tube.front.length;
            if (previous_start_width != 0.0f && next_tube.front.length != 0.0f) {
                float blended_y;
                if (types_differ) {
                    auto const previous_x = previous_tube.front.position.x * HALF;
                    auto const previous_y = previous_tube.front.position.y * HALF;
                    auto const previous_z = previous_tube.front.position.z * HALF;
                    auto const next_x = next_tube.front.position.x * HALF;
                    auto const next_y = next_tube.front.position.y * HALF;
                    auto const next_z = next_tube.front.position.z * HALF;
                    tube.front.position.x = previous_x + next_x;
                    tube.front.position.z = previous_z + next_z;
                    blended_y = previous_y + next_y;
                } else {
                    auto const next_y = next_tube.front.position.y * HALF;
                    blended_y = previous_tube.front.position.y * HALF + next_y;
                }
                tube.front.position.y = blended_y;
                auto const next_width = next_tube.front.length * HALF;
                blended_width = previous_start_width * HALF + next_width;
            }
            tube.front.length = blended_width;
        }
        if (end_width > 0.0f) {
            float blended_width = 0.0f;
            auto const previous_end_width = previous_tube.back.length;
            if (previous_end_width != 0.0f && next_tube.back.length != 0.0f) {
                float blended_y;
                if (types_differ) {
                    auto const previous_x = previous_tube.back.position.x * HALF;
                    auto const previous_y = previous_tube.back.position.y * HALF;
                    auto const previous_z = previous_tube.back.position.z * HALF;
                    auto const next_x = next_tube.back.position.x * HALF;
                    auto const next_y = next_tube.back.position.y * HALF;
                    auto const next_z = next_tube.back.position.z * HALF;
                    tube.back.position.x = previous_x + next_x;
                    tube.back.position.z = previous_z + next_z;
                    blended_y = previous_y + next_y;
                } else {
                    auto const next_y = next_tube.back.position.y * HALF;
                    blended_y = previous_tube.back.position.y * HALF + next_y;
                }
                tube.back.position.y = blended_y;
                auto const next_width = next_tube.back.length * HALF;
                blended_width = previous_end_width * HALF + next_width;
            }
            tube.back.length = blended_width;
        }
    }
}

void WoodMagicImplementation::build_tubes() {
    ChordLevels left_chords;
    ChordLevels right_chords;
    ChordLevels previous_left_chords;
    ChordLevels previous_right_chords;
    for (auto* const levels : {&left_chords, &right_chords, &previous_left_chords, &previous_right_chords}) {
        for (auto& chords : *levels) {
            chords.used = true;
            chords.reset_wood_chord_set();
        }
    }
    auto const bent_count = static_cast<std::int32_t>(bents.size());
    if (bent_count == 0) {
        return;
    }
    auto const brace_flags = static_cast<std::uint16_t>(unpainted ? 0xa0 : 0x80);
    if (bent_count < -1) {
        return;
    }
    std::int32_t last_pass = 0;
    std::int32_t intermediate = 0;
    std::int32_t support_count = 0;
    std::int32_t position = 0;
    std::int32_t left_catwalk_continued = 0;
    std::int32_t right_catwalk_continued = 0;
    auto const thick = thick_posts;
    auto previous_index = closed_circuit ? std::max(bent_count, 2) - 2 : 0;
    auto const last_index = bent_count - 1;
    float left_catwalk_length = 0.0f;
    float right_catwalk_length = 0.0f;
    std::int32_t left_catwalk_node = -1;
    std::int32_t right_catwalk_node = -1;
    std::int32_t front_mode = 2;
    std::int32_t back_mode = 3;
    while (true) {
        auto index = position;
        if (position >= last_index) {
            if (closed_circuit) {
                intermediate = 0;
            }
            last_pass = 1;
            index = last_index;
        }
        auto const& previous_section = sections.at(static_cast<std::size_t>(static_cast<std::int64_t>(bents.at(static_cast<std::size_t>(static_cast<std::int64_t>(previous_index))).style_index)));
        auto* const bent = &bents.at(static_cast<std::size_t>(static_cast<std::int64_t>(index)));
        auto const& current_section = sections.at(static_cast<std::size_t>(static_cast<std::int64_t>(bent->style_index)));
        std::int32_t carried_mode = 0;
        if (intermediate != 0) {
            carried_mode = back_mode;
            back_mode = front_mode;
        } else {
            for (std::size_t level = 0; level < CHORD_LEVELS; ++level) {
                left_chords[level].reset_wood_chord_set();
                right_chords[level].reset_wood_chord_set();
            }
            std::int32_t left_rail = -1;
            if (bent->left_handrails && bent->has_front_post_end) {
                left_rail = add_node(&bent->front_post_end);
            }
            std::int32_t right_rail = -1;
            if (bent->right_handrails && bent->has_back_post_end) {
                right_rail = add_node(&bent->back_post_end);
            }
            bent->first_node = left_rail;
            bent->second_node = right_rail;
            if (left_rail >= 0) {
                bent->third_node = add_lowered_rail_node(left_rail);
            }
            if (right_rail >= 0) {
                bent->fourth_node = add_lowered_rail_node(right_rail);
            }
            auto const heading = bent_heading(index);
            auto const& current = current_section.options;
            auto const& previous = previous_section.options;
            std::int32_t supports_enabled = 0;
            if (current.enable_supports && !current.overridden) {
                supports_enabled = 1;
            } else if (previous.enable_supports) {
                supports_enabled = !previous.overridden ? 1 : 0;
            }
            auto const previous_supports_enabled = previous.enable_supports && !previous.overridden;
            std::int32_t left_legs = 1;
            std::int32_t right_legs = 1;
            if (supports_enabled != 0 || current.left_catwalks || current.right_catwalks || current.left_handrails ||
                current.right_handrails) {
                auto const left_braced = current.left_catwalks || current.left_handrails;
                auto const right_braced = current.right_catwalks || current.right_handrails;
                ground_path_disabled = supports_enabled == 0;
                collision_checks = current.collision_detection;
                auto const post_size = thick ? THICK_POST_SIZE : lean;
                auto const negative_size = -post_size;
                BentContext const context = {
                    .bent = bent,
                    .index = index,
                    .heading = heading,
                    .rotation = bent->rotation,
                    .post_size = post_size,
                    .offset = bent->forward * negative_size,
                    .left_rail = left_rail,
                    .right_rail = right_rail,
                    .supports_enabled = supports_enabled,
                    .left_braced = left_braced,
                    .right_braced = right_braced,
                    .brace_flags = brace_flags,
                    .thick = thick,
                    .left_chords = &left_chords,
                    .right_chords = &right_chords,
                };
                build_bent(context);
                ground_path_disabled = false;
                if (supports_enabled != 0) {
                    attach_wide_supports(context, current, left_legs, right_legs);
                }
            }
            if (left_chords[0].used || right_chords[0].used) {
                if (supports_enabled != 0) {
                    collision_checks = current.collision_detection;
                    for (std::int32_t chord = 1; chord != CHORD_COUNT; ++chord) {
                        add_cross_brace(index, chord, &left_chords[0], &right_chords[0], 0);
                        if (thick_posts) {
                            add_leg_brace_pair(index, chord, &left_chords[0], &right_chords[0], static_cast<std::uint32_t>(front_mode), 0);
                            continue;
                        }
                        add_leg_brace(index, chord, &left_chords[0], &right_chords[0], static_cast<std::uint32_t>(front_mode));
                        add_leg_brace(index, chord, &right_chords[0], &left_chords[0], static_cast<std::uint32_t>(front_mode));
                    }
                }
                if (previous_supports_enabled) {
                    collision_checks = current.collision_detection || previous.collision_detection;
                    auto const half_index = index / 2;
                    for (std::int32_t chord = 1; chord != CHORD_COUNT; ++chord) {
                        add_sloped_brace(index, chord, &left_chords[0], &previous_left_chords[0], 0, support_count);
                        add_sloped_brace(index, chord, &right_chords[0], &previous_right_chords[0], 1, support_count);
                        auto const behind = ((chord - half_index) & 3) == 0;
                        auto const ahead = ((chord + half_index) & 3) == 0;
                        if (behind) {
                            connect_chords(index, chord, chord - 1, &left_chords[0], &previous_left_chords[0], 0, 0, 0, static_cast<std::uint32_t>(front_mode));
                        }
                        if (ahead) {
                            connect_chords(index, chord - 1, chord, &left_chords[0], &previous_left_chords[0], 0, 0, 0, static_cast<std::uint32_t>(back_mode));
                        }
                        if (behind) {
                            connect_chords(index, chord, chord - 1, &right_chords[0], &previous_right_chords[0], 1, 0, 0, static_cast<std::uint32_t>(back_mode));
                        }
                        if (ahead) {
                            connect_chords(index, chord - 1, chord, &right_chords[0], &previous_right_chords[0], 1, 0, 0, static_cast<std::uint32_t>(front_mode));
                        }
                    }
                }
            }
            auto const half_index = index / 2;
            for (std::size_t level = 1; level != CHORD_LEVELS; ++level) {
                auto const left_direction = -static_cast<std::int32_t>(level);
                auto const right_direction = static_cast<std::int32_t>(level);
                if (left_chords[level].used) {
                    if (supports_enabled != 0) {
                        collision_checks = current.collision_detection;
                        for (std::int32_t chord = 1; chord != CHORD_COUNT; ++chord) {
                            add_cross_brace(index, chord, &left_chords[level], &left_chords[level - 1], left_direction);
                            if ((left_legs & 1) == 0) {
                                continue;
                            }
                            if (thick_posts) {
                                add_leg_brace_pair(index, chord, &left_chords[level], &left_chords[level - 1], static_cast<std::uint32_t>(front_mode),
                                                   left_direction);
                                continue;
                            }
                            add_leg_brace(index, chord, &left_chords[level], &left_chords[level - 1], static_cast<std::uint32_t>(front_mode));
                            add_leg_brace(index, chord, &left_chords[level - 1], &left_chords[level], static_cast<std::uint32_t>(front_mode));
                        }
                    }
                    if (previous_supports_enabled) {
                        collision_checks = current.collision_detection || previous.collision_detection;
                        for (std::int32_t chord = 1; chord != CHORD_COUNT; ++chord) {
                            add_sloped_brace(index, chord, &left_chords[level], &previous_left_chords[level], left_direction, support_count);
                            if (((chord - half_index) & 7) == 0) {
                                connect_chords(index, chord, chord - 1, &left_chords[level], &previous_left_chords[level], left_direction, 0, 0,
                                               static_cast<std::uint32_t>(front_mode));
                            }
                            if (((chord + half_index) & 7) == 0) {
                                connect_chords(index, chord - 1, chord, &left_chords[level], &previous_left_chords[level], left_direction, 0, 0,
                                               static_cast<std::uint32_t>(back_mode));
                            }
                        }
                    }
                }
                if (!right_chords[level].used) {
                    continue;
                }
                if (supports_enabled != 0) {
                    collision_checks = current.collision_detection;
                    for (std::int32_t chord = 1; chord != CHORD_COUNT; ++chord) {
                        add_cross_brace(index, chord, &right_chords[level - 1], &right_chords[level], right_direction);
                        if (right_legs == 0) {
                            continue;
                        }
                        if (thick_posts) {
                            add_leg_brace_pair(index, chord, &right_chords[level - 1], &right_chords[level], static_cast<std::uint32_t>(front_mode),
                                               right_direction);
                            continue;
                        }
                        add_leg_brace(index, chord, &right_chords[level - 1], &right_chords[level], static_cast<std::uint32_t>(front_mode));
                        add_leg_brace(index, chord, &right_chords[level], &right_chords[level - 1], static_cast<std::uint32_t>(front_mode));
                    }
                }
                if (previous_supports_enabled) {
                    collision_checks = current.collision_detection || previous.collision_detection;
                    auto const direction = right_direction + 1;
                    for (std::int32_t chord = 1; chord != CHORD_COUNT; ++chord) {
                        add_sloped_brace(index, chord, &right_chords[level], &previous_right_chords[level], direction, support_count);
                        if (((chord - half_index) & 7) == 0) {
                            connect_chords(index, chord, chord - 1, &right_chords[level], &previous_right_chords[level], direction, 0, 0,
                                           static_cast<std::uint32_t>(back_mode));
                        }
                        if (((chord + half_index) & 7) == 0) {
                            connect_chords(index, chord - 1, chord, &right_chords[level], &previous_right_chords[level], direction, 0, 0,
                                           static_cast<std::uint32_t>(front_mode));
                        }
                    }
                }
            }
            for (std::size_t level = 0; level < CHORD_LEVELS; ++level) {
                if (left_chords[level].used) {
                    previous_left_chords[level] = left_chords[level];
                } else {
                    previous_left_chords[level].reset_wood_chord_set();
                }
                if (right_chords[level].used) {
                    previous_right_chords[level] = right_chords[level];
                } else {
                    previous_right_chords[level].reset_wood_chord_set();
                }
            }
            ++support_count;
            carried_mode = front_mode;
        }
        auto const& catwalk_options = previous_section.options;
        add_catwalk_end(bent->front, bent->left_catwalks, catwalk_options, left_catwalk_node, left_catwalk_length, left_catwalk_continued);
        add_catwalk_end(bent->back, bent->right_catwalks, catwalk_options, right_catwalk_node, right_catwalk_length, right_catwalk_continued);
        intermediate = intermediate + 1 == 2 ? 0 : intermediate + 1;
        if ((last_pass & 1) != 0) {
            return;
        }
        previous_index = index;
        front_mode = back_mode;
        back_mode = carried_mode;
        if (index > bent_count) {
            return;
        }
        position = index + 1;
    }
}
}
