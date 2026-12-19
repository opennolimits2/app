#include "nolimits/track_style.hpp"

#include "engine/allege.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/mutex.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/arrow_4d_track_style.hpp"
#include "nolimits/arrow_suspended_track_style.hpp"
#include "nolimits/band_m_dive_track_style.hpp"
#include "nolimits/band_m_flyer_track_style.hpp"
#include "nolimits/band_m_inverted_track_style.hpp"
#include "nolimits/band_m_sitdown_track_style.hpp"
#include "nolimits/band_m_wing_track_style.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/bts_spike_dragster_track_style.hpp"
#include "nolimits/bts_spike_vertical_track_style.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/corkscrew_track_style.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/device.hpp"
#include "nolimits/edit_object_matrix_stack.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_segment.hpp"
#include "nolimits/game_object_registration_target.hpp"
#include "nolimits/gerstlauer1200_ef3_track_style.hpp"
#include "nolimits/gerstlauer1200_infinity_track_style.hpp"
#include "nolimits/gerstlauer1200_track_style.hpp"
#include "nolimits/gerstlauer800_family_track_style.hpp"
#include "nolimits/gerstlauer800_standard_track_style.hpp"
#include "nolimits/gerstlauer_airtime_track_style.hpp"
#include "nolimits/gerstlauer_iic_track_style.hpp"
#include "nolimits/intamin_hyper_track_style.hpp"
#include "nolimits/intamin_impulse_track_style.hpp"
#include "nolimits/intamin_rocket_track_style.hpp"
#include "nolimits/mack1200_track_style.hpp"
#include "nolimits/mack_launch_track_style.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/maurer_spinning_track_style.hpp"
#include "nolimits/maurer_x_car_evolution1000_track_style.hpp"
#include "nolimits/maurer_x_car_track_style.hpp"
#include "nolimits/maurer_x_train_track_style.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/monorail_mack_small_track_style.hpp"
#include "nolimits/monorail_von_roll_mr2_track_style.hpp"
#include "nolimits/mountain_innovations_rollbob_track_style.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/premier_track_style.hpp"
#include "nolimits/railroad_track_style.hpp"
#include "nolimits/schwarzkopf_classic_track_style.hpp"
#include "nolimits/schwarzkopf_modern_track_style.hpp"
#include "nolimits/section.hpp"
#include "nolimits/section_dialog_names.hpp"
#include "nolimits/segment_mesh.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/slot_module_lists.hpp"
#include "nolimits/slot_decal.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/station_parameters.hpp"
#include "nolimits/style_xml_flags.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/template_collision.hpp"
#include "nolimits/tie_frame_beam.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_mesh.hpp"
#include "nolimits/track_lod_set.hpp"
#include "nolimits/track_lod_set_scope.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_mesh_output.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_slot_modules.hpp"
#include "nolimits/track_style_factories.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/train.hpp"
#include "nolimits/transport_device.hpp"
#include "nolimits/transport_slot_build_info.hpp"
#include "nolimits/used_in_scope.hpp"
#include "nolimits/vekoma_flyer_track_style.hpp"
#include "nolimits/vekoma_minetrain_track_style.hpp"
#include "nolimits/vekoma_mk1100_old_track_style.hpp"
#include "nolimits/vekoma_mk1100_v2_track_style.hpp"
#include "nolimits/vekoma_mk1300_track_style.hpp"
#include "nolimits/vekoma_mk700_track_style.hpp"
#include "nolimits/vekoma_mk711_launch_track_style.hpp"
#include "nolimits/vekoma_mk900_track_style.hpp"
#include "nolimits/vekoma_mk906_track_style.hpp"
#include "nolimits/zamperla_junior800_track_style.hpp"
#include "nolimits/zamperla_moto_gp_track_style.hpp"
#include "nolimits/zamperla_spinning800_track_style.hpp"
#include "nolimits/zamperla_thunderbolt1300_track_style.hpp"
#include "nolimits/zierer_esc900_track_style.hpp"
#include "nolimits/zierer_force700_track_style.hpp"
#include "nolimits/zierer_tower1200_track_style.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nolimits {
void TrackStyle::place_best_or_good(TrackMeshContext const* context, char const* best, char const* good, ModelPlacementParameters const& parameters) const {
    if (context->level != TrackMeshLevel::highest) {
        place_path(context, good, parameters);
        return;
    }
    place_path(context, best, parameters);
}

void TrackStyle::place_by_level(TrackMeshContext const* context, char const* best, char const* good, char const* normal) const {
    ModelPlacementParameters const parameters;
    if (context->level == TrackMeshLevel::high) {
        place_path(context, good, parameters);
        return;
    }
    if (context->level != TrackMeshLevel::highest) {
        place_path(context, normal, parameters);
        return;
    }
    place_path(context, best, parameters);
}

void TrackStyle::place_tie_model(TrackMeshContext const* context) const {
    if (context->at_piece_start || context->at_piece_end) {
        return;
    }
    engine::FilePath const path("tie_best.lwo");
    ModelPlacementParameters const parameters;
    place_model(context, &path, &parameters);
}

void TrackStyle::place_model_with_bolts(TrackMeshContext const* context, char const* path_text, bool places_bolts) const {
    engine::FilePath const path(path_text);
    ModelPlacementParameters parameters;
    parameters.places_bolts = places_bolts;
    place_model(context, &path, &parameters);
}

void TrackStyle::place_with_bolts(TrackMeshContext const* context, char const* text, bool bolts) const {
    ModelPlacementParameters parameters;
    parameters.places_bolts = bolts;
    place_path(context, text, parameters);
}

void TrackStyle::place_start_tie(TrackMeshContext const* context, ModelPlacementParameters const& parameters) const {
    if (context->level == TrackMeshLevel::highest) {
        engine::FilePath const path("base:data/coasterstyles/gerst_track_1200_modern/start_tie_best_with_bevel.lwo");
        place_model(context, &path, &parameters);
        return;
    }
    engine::FilePath const path("base:data/coasterstyles/gerst_track_1200_modern/start_tie_best.lwo");
    place_model(context, &path, &parameters);
}

void TrackStyle::place_start_model(TrackMeshContext const* context, ModelPlacementParameters const& parameters) const {
    if (context->level == TrackMeshLevel::highest) {
        place_path(context, "macklaunch_tie_start_best.lwo", parameters);
        return;
    }
    place_path(context, "macklaunch_tie_start_good.lwo", parameters);
}

void TrackStyle::place_diagonal_c_model(TrackMeshContext const* context, ModelPlacementParameters const& parameters) const {
    auto const level = context->level;
    if (level == TrackMeshLevel::highest) {
        place_path(context, "macklaunch_tie_diagC_best.lwo", parameters);
        return;
    }
    if (level == TrackMeshLevel::high) {
        place_path(context, "macklaunch_tie_diagC_good.lwo", parameters);
        return;
    }
    place_path(context, "macklaunch_tie_diagC_normal.lwo", parameters);
}

void TrackStyle::place_diagonal_b_model(TrackMeshContext const* context) const {
    auto const level = context->level;
    if (level == TrackMeshLevel::highest) {
        engine::FilePath const path("macklaunch_tie_diagB_best.lwo");
        ModelPlacementParameters const parameters;
        place_model(context, &path, &parameters);
        return;
    }
    if (level == TrackMeshLevel::high) {
        engine::FilePath const path("macklaunch_tie_diagB_good.lwo");
        ModelPlacementParameters const parameters;
        place_model(context, &path, &parameters);
        return;
    }
    engine::FilePath const path("macklaunch_tie_diagB_normal.lwo");
    ModelPlacementParameters const parameters;
    place_model(context, &path, &parameters);
}

namespace {
constexpr double MACK_EXTENT_GROWTH = 0.005;

constexpr CrossTieFlag mack_cross_tie_flags = CrossTieFlag::level_one | CrossTieFlag::level_two | CrossTieFlag::odd_step_count | CrossTieFlag::ignores_end_attachments | CrossTieFlag::level_zero_color_map;
}

void TrackStyle::build_mack_segment_meshes(float tube_offset, float tube_radius, float spine_offset, engine::JobState* job_state,
                                             PathTable* table, Segment const* segment, TrackSegmentBuildContext* context, double piece_length,
                                             double piece_start, double piece_end) const {
    auto const* const track = segment->track();
    TrackLodSetScope lod_set(track->is_movable_branch());
    auto const add_tube = [&](TubeFlag flags_value, TrackSegmentBuildContext const* tube_context, float width, float third_scale) {
        auto flags = flags_value;
        lod_set.set().add_tube_lods(job_state, table, track, tube_context, &flags, piece_length, piece_start, piece_end, tube_radius, width,
                                    third_scale, 0.0, 0.0);
    };
    add_tube(TubeFlag::rail, context, -tube_offset, 0.0f);
    add_tube(TubeFlag::mirrored_rail, context, tube_offset, 0.0f);
    {
        TrackSegmentBuildContext copy(*context);
        copy.end_extents.first_lateral = copy.end_extents.first_lateral + MACK_EXTENT_GROWTH;
        copy.end_extents.second_lateral = copy.end_extents.second_lateral + MACK_EXTENT_GROWTH;
        add_tube(TubeFlag::spine, &copy, 0.0f, spine_offset);
    }
    auto const weight = spine_weight(segment);
    auto* const segment_object = static_cast<FinalRenderSegment*>(lod_set.set().shared_object());
    auto cross_tie_flags = mack_cross_tie_flags;
    segment_object->add_cross_ties(job_state, table, track,
                                   const_cast<Segment*>(segment), context, &cross_tie_flags, nullptr, piece_length, piece_start, piece_end,
                                   static_cast<double>(weight * 0.5f), 0.0);
    track->attach_lod_set(job_state, table, &lod_set.set());
}

void TrackStyle::place_x_car_start_tie(TrackMeshContext const* context, char const* best, char const* good,
                                         ModelPlacementParameters const& parameters) const {
    if (context->level == TrackMeshLevel::highest) {
        place_path(context, best, parameters);
        return;
    }
    place_path(context, good, parameters);
}

void TrackStyle::place_level_model(TrackMeshContext const* context, char const* best,
                                     char const* good, char const* normal,
                                     ModelPlacementParameters const& parameters) const {
    auto const level = context->level;
    if (level == TrackMeshLevel::high) {
        place_path(context, good, parameters);
        return;
    }
    if (level != TrackMeshLevel::highest) {
        place_path(context, normal, parameters);
        return;
    }
    place_path(context, best, parameters);
}

void TrackStyle::convert_segment_style(std::int32_t* type, VersionNumber version) const {
    auto const& spine_types = core.spine_types;
    auto const is_current = [&](std::uint64_t index) {
        auto const& spine_type = spine_types[index];
        return spine_type.enabled && !spine_type.minimum_version.is_newer_than(version);
    };
    auto const requested = static_cast<std::uint32_t>(*type);
    if (requested < TRACK_STYLE_SPINE_TYPE_COUNT && is_current(requested)) {
        return;
    }
    if (static_cast<std::int32_t>(requested) < 1) {
        *type = 0;
        return;
    }
    for (auto candidate = static_cast<std::uint64_t>(requested) + 1; candidate > 1; --candidate) {
        auto const index = candidate - 2;
        if ((index & 0xfffffff8) == 0 && is_current(index)) {
            *type = static_cast<std::int32_t>(index);
            return;
        }
    }
    *type = 0;
}

void TrackStyle::place_tie(TrackMeshContext const* context, char const* path_text) const {
    engine::FilePath const path(path_text);
    ModelPlacementParameters const parameters;
    place_model(context, &path, &parameters);
}

namespace {
constexpr std::array<char const*, 10> TRANSPORT_OBJECT_NAMES = {
    "No object available",
    "Friction Tire",
    "Linear Motor (LSM)",
    "Linear Motor (LSM)",
    "Linear Motor (LSM Small)",
    "Linear Motor (LSM Large)",
    "Linear Motor (LIM)",
    "Linear Motor (LIM)",
    "Linear Motor (LIM Small)",
    "Linear Motor (LIM Large)",
};

constexpr std::array<char const*, 9> BRAKE_OBJECT_NAMES = {
    "No object available",
    "Friction Brake",
    "Friction Brake",
    "Friction Brake",
    "Friction Brake",
    "Friction Brake",
    "Magnetic Brake (Static)",
    "Magnetic Brake (Static)",
    "Magnetic Brake (Moving)",
};

void append_type_suffixes(std::string* first, std::string* second) {
    if (first->size() != second->size()) {
        return;
    }
    if (std::memcmp(first->data(), second->data(), first->size()) != 0) {
        return;
    }
    if (first == second) {
        return;
    }
    first->append(" Type A");
    second->append(" Type B");
}
}

void TrackStyle::transport_name(TransportType variant, NLSection const* section, std::string* name) {
    engine::JobState job_state;
    name->assign(variant == TransportType::friction_tire ? "Friction Tire" : "Linear Motor");
    auto const* const coaster = section->coaster;
    if (coaster == nullptr) {
        return;
    }
    OptionNames options;
    coaster->collect_options(&options);
    SlotRequest const request = {.section_settings = &section->settings, .options = &options};
    TransportSlotBuildInfo info;
    info.reset();
    info.shape = variant == TransportType::friction_tire ? TransportShape::friction_tire : TransportShape::lsm;
    if (variant == TransportType::friction_tire) {
        build_first_transport_slot(&job_state, &info, &request);
    } else {
        build_second_transport_slot(&job_state, &info, &request);
    }
    auto const name_index = static_cast<std::uint32_t>(info.shape) - 1;
    if (name_index <= 9) {
        name->assign(TRANSPORT_OBJECT_NAMES[name_index]);
    }
}

void TrackStyle::transport_names(NLSection const* section, std::string* first, std::string* second) {
    auto const type = section->settings.type;
    transport_name(TransportType::friction_tire, section, first);
    if (type == SectionType::lift) {
        second->clear();
        transport_name(TransportType::linear_motor, section, second);
        return;
    }
    transport_name(TransportType::linear_motor, section, second);
    append_type_suffixes(first, second);
}

void TrackStyle::brake_name(BrakeType variant, NLSection const* section, std::string* name) {
    engine::JobState job_state;
    name->assign(variant == BrakeType::friction ? "Friction Brake" : "Magnetic Brake");
    auto const* const coaster = section->coaster;
    if (coaster == nullptr) {
        return;
    }
    OptionNames options;
    coaster->collect_options(&options);
    SlotRequest const request = {.section_settings = &section->settings, .options = &options};
    BrakeSlotBuildInfo info;
    info.reset();
    info.shape = variant == BrakeType::friction ? BrakeShape::friction_brake : BrakeShape::static_eddy_brake;
    if (variant == BrakeType::friction) {
        build_first_brake_slot(&job_state, &info, &request);
    } else {
        build_second_brake_slot(&job_state, &info, &request);
    }
    auto const name_index = static_cast<std::uint32_t>(info.shape) - 1;
    if (name_index <= 8) {
        name->assign(BRAKE_OBJECT_NAMES[name_index]);
    }
}

void TrackStyle::brake_names(NLSection const* section, std::string* first, std::string* second) {
    brake_name(BrakeType::friction, section, first);
    brake_name(BrakeType::magnetic, section, second);
    append_type_suffixes(first, second);
}

bool TrackStyle::is_supported_device_slot(DeviceSlot slot) {
    return slot == DeviceSlot::first || slot == DeviceSlot::second;
}

void TrackStyle::build_segment_placement_layout(engine::JobState* job_state, Segment const* segment, bool closed_circuit,
                                                  std::vector<TrackAttachmentRecord> const* attachment_records, SegmentPlacementLayout* layout,
                                                  double range_start, double range_length, double track_length) {
    layout->first_brake_positions.clear();
    layout->second_brake_positions.clear();
    layout->first_transport_positions.clear();
    layout->second_transport_positions.clear();
    auto const* const section = segment->section;
    auto const* const brake = section->brake.get();
    auto const* const transport = section->transport.get();
    SegmentDeviceExtents extents;
    auto placed_per_car = false;
    OptionNames options;
    section->coaster->collect_options(&options);
    SlotRequest const request = {.section_settings = &section->settings, .options = &options, .segment = segment};
    auto transport_present = DeviceSlot::none;
    auto transport_long_segmentation = LongSegmentation::none;
    if (transport != nullptr && is_supported_device_slot(transport->slot)) {
        TransportSlotBuildInfo info;
        info.reset();
        if (transport->slot == DeviceSlot::first) {
            info.shape = TransportShape::friction_tire;
            build_first_transport_slot(job_state, &info, &request);
            transport_present = DeviceSlot::first;
        } else {
            info.shape = TransportShape::lsm;
            build_second_transport_slot(job_state, &info, &request);
            transport_present = DeviceSlot::second;
        }
        extents.transport_start_end_gap = info.start_end_gap;
        extents.gap = info.gap;
        extents.transport_rasc_intersect_gap = info.rasc_intersect_gap;
        extents.transport_rasc_intersect_offset = info.rasc_intersect_offset;
        if (info.sub_segmentation) {
            extents.sub_segmentation = true;
        }
        transport_long_segmentation = info.long_segmentation;
    }
    auto brake_present = DeviceSlot::none;
    auto brake_long_segmentation = LongSegmentation::none;
    if (brake != nullptr && is_supported_device_slot(brake->slot)) {
        BrakeSlotBuildInfo info;
        info.reset();
        if (brake->slot == DeviceSlot::first) {
            info.shape = BrakeShape::friction_brake;
            build_first_brake_slot(job_state, &info, &request);
            brake_present = DeviceSlot::first;
        } else {
            info.shape = BrakeShape::static_eddy_brake;
            build_second_brake_slot(job_state, &info, &request);
            brake_present = DeviceSlot::second;
        }
        auto gap = info.gap;
        if (transport_present == DeviceSlot::second) {
            gap = info.gap_when_transport_b * 0.5;
        } else if (transport_present == DeviceSlot::first) {
            gap = info.gap_when_transport_a * 0.5;
        }
        extents.gap = gap;
        extents.brake_start_end_gap = info.start_end_gap;
        extents.brake_rasc_intersect_gap = info.rasc_intersect_gap;
        extents.brake_rasc_intersect_offset = info.rasc_intersect_offset;
        if (info.sub_segmentation) {
            extents.sub_segmentation = true;
        }
        brake_long_segmentation = info.long_segmentation;
    }
    if (brake_present == DeviceSlot::none && transport_present == DeviceSlot::none) {
        return;
    }
    auto long_segmentation = false;
    if (transport_present != DeviceSlot::none && brake_present != DeviceSlot::none) {
        long_segmentation = transport_long_segmentation == LongSegmentation::always || brake_long_segmentation == LongSegmentation::always;
    } else if (transport_present == DeviceSlot::none) {
        long_segmentation = brake_long_segmentation != LongSegmentation::none;
    } else {
        long_segmentation = transport_long_segmentation != LongSegmentation::none;
    }
    if (long_segmentation) {
        layout->long_segmentation = true;
    }
    extents.has_brake = brake_present != DeviceSlot::none;
    extents.has_transport = transport_present != DeviceSlot::none;
    auto* const brake_positions = brake_present == DeviceSlot::first ? &layout->first_brake_positions : &layout->second_brake_positions;
    auto* const transport_positions =
        transport_present == DeviceSlot::first ? &layout->first_transport_positions : &layout->second_transport_positions;
    compute_segment_placements(segment, closed_circuit, brake_positions, transport_positions, &extents, attachment_records, &placed_per_car,
                               range_start, range_length, track_length);
    layout->placed_per_car = placed_per_car;
}

namespace {
constexpr auto MINIMUM_CAR_SPACING = 0x1p-22f;

constexpr std::size_t LIMITED_POSITION_COUNT = 0x7ffffffe;

std::int32_t floor_to_int32(double value) {
    auto const floored = std::floor(value);
    if (std::isnan(floored)) {
        return 0;
    }
    if (floored >= 2147483648.0) {
        return std::numeric_limits<std::int32_t>::max();
    }
    if (floored < -2147483648.0) {
        return std::numeric_limits<std::int32_t>::min();
    }
    return static_cast<std::int32_t>(floored);
}

struct Placement {
    std::vector<double>* brake_positions;
    std::vector<double>* transport_positions;
    SegmentDeviceExtents const* extents;
    PlacementSearch search;
    double window_start;
    double window_length;
    double window_end;
    double brake_offset;
    double transport_offset;
    double range_offset;
    double range_length;
    double track_length;
    bool closed_circuit;

    void limit_position_counts();
    void trim_outside_window();
    void erase_blocked_positions(std::vector<double>& positions, double first_offset, double second_offset) const;
    void place_with_remaining(double remaining);
    void place_alternating();
    void place_brake_only();
    void place_transport_only();
    void place_without_gaps();
    void place_in_gaps_both();
    void place_in_gap_single();
};

void Placement::limit_position_counts() {
    for (auto* positions : {brake_positions, transport_positions}) {
        if (positions->size() >= std::size_t(INT32_MAX)) {
            positions->resize(LIMITED_POSITION_COUNT);
        }
    }
}

void Placement::trim_outside_window() {
    auto const wrapped = range_offset < 0 && closed_circuit;
    auto const lower = range_offset + (wrapped ? track_length : -0.0);
    auto const upper = lower + range_length;
    for (auto* positions : {brake_positions, transport_positions}) {
        for (auto index = positions->size(); index != 0; --index) {
            auto const value = (*positions)[index - 1];
            if (value < lower || value >= upper) {
                positions->erase(positions->begin() + static_cast<std::ptrdiff_t>(index - 1));
            }
        }
    }
    limit_position_counts();
}

void Placement::erase_blocked_positions(std::vector<double>& positions, double first_offset, double second_offset) const {
    auto const& blocked = search.blocked;
    for (auto remaining = positions.size(); remaining != 0; --remaining) {
        if (positions.size() <= 1) {
            continue;
        }
        auto const index = remaining - 1;
        auto const block_start = first_offset * -0.5 + (positions[index] + second_offset);
        auto next_block = window_end;
        auto erase = false;
        if (!blocked.empty()) {
            auto blocked_end = block_start;
            for (auto const& block : blocked) {
                if (blocked_end < block.second && block.second > block_start && block.first <= block_start) {
                    blocked_end = block.second;
                }
            }
            if (blocked_end > block_start) {
                erase = true;
            } else {
                next_block = window_end;
                for (auto const& block : blocked) {
                    auto const candidate = block.first < next_block ? block.first : next_block;
                    next_block = block.first >= block_start ? candidate : next_block;
                }
            }
        }
        if (!erase) {
            auto const block_end = first_offset + block_start;
            erase = next_block < block_end;
        }
        if (erase) {
            positions.erase(positions.begin() + static_cast<std::ptrdiff_t>(index));
        }
    }
}

void Placement::place_with_remaining(double remaining) {
    if (!(remaining > 0)) {
        trim_outside_window();
        return;
    }
    auto const half_remaining = remaining * 0.5;
    auto const& extents = *this->extents;
    if (!brake_positions->empty()) {
        for (auto& position : *brake_positions) {
            position = half_remaining + position;
        }
        if (brake_offset > 0) {
            erase_blocked_positions(*brake_positions,
                                              extents.brake_rasc_intersect_gap, extents.brake_rasc_intersect_offset);
        }
    }
    if (transport_positions->empty()) {
        trim_outside_window();
        return;
    }
    for (auto& position : *transport_positions) {
        position = half_remaining + position;
    }
    if (!(transport_offset > 0)) {
        trim_outside_window();
        return;
    }
    erase_blocked_positions(*transport_positions, extents.transport_rasc_intersect_gap,
                                      extents.transport_rasc_intersect_offset);
    trim_outside_window();
}

void Placement::place_alternating() {
    auto const& extents = *this->extents;
    auto const brake_height = extents.brake_start_end_gap;
    auto const transport_height = extents.transport_start_end_gap;
    auto position = window_start + transport_height;
    auto const transport_limit = window_end - transport_height;
    auto const brake_limit = window_end - brake_height;
    auto remaining = 0.0;
    auto transport_turn = true;
    for (;;) {
        if (transport_turn) {
            if (!(position < transport_limit)) {
                break;
            }
            transport_positions->push_back(position);
            remaining = transport_limit;
        } else {
            if (!(position < brake_limit)) {
                break;
            }
            brake_positions->push_back(position);
            remaining = brake_limit;
        }
        remaining = remaining - position;
        position = position + extents.gap;
        transport_turn = !transport_turn;
    }
    if (!brake_positions->empty() && !transport_positions->empty()) {
        place_with_remaining(remaining);
        return;
    }
    brake_positions->clear();
    transport_positions->clear();
    auto const half_difference = (transport_height - brake_height) * 0.5;
    auto const center = window_length * 0.5 + window_start;
    auto const middle = center + half_difference;
    auto const spacing = extents.gap;
    transport_positions->push_back(spacing * -0.5 + middle);
    brake_positions->push_back(spacing * 0.5 + middle);
    limit_position_counts();
}

void Placement::place_brake_only() {
    auto const& extents = *this->extents;
    auto const brake_height = extents.brake_start_end_gap;
    auto position = window_start + brake_height;
    auto const limit = window_end - brake_height;
    auto remaining = 0.0;
    if (position < limit) {
        double placed;
        do {
            placed = position;
            brake_positions->push_back(placed);
            position = placed + extents.gap;
        } while (position < limit);
        remaining = limit - placed;
    }
    if (!brake_positions->empty()) {
        place_with_remaining(remaining);
        return;
    }
    brake_positions->push_back(window_length * 0.5 + window_start);
    trim_outside_window();
}

void Placement::place_transport_only() {
    auto const& extents = *this->extents;
    auto const transport_height = extents.transport_start_end_gap;
    auto position = window_start + transport_height;
    auto const limit = window_end - transport_height;
    auto remaining = 0.0;
    if (position < limit) {
        double placed;
        do {
            placed = position;
            transport_positions->push_back(placed);
            position = placed + extents.gap;
        } while (position < limit);
        remaining = limit - placed;
    }
    if (!transport_positions->empty()) {
        place_with_remaining(remaining);
        return;
    }
    transport_positions->push_back(window_length * 0.5 + window_start);
    trim_outside_window();
}

void Placement::place_without_gaps() {
    auto const has_brake = extents->has_brake;
    auto const has_transport = extents->has_transport;
    if (!has_brake) {
        if (!has_transport) {
            trim_outside_window();
            return;
        }
        place_transport_only();
        return;
    }
    if (!has_transport) {
        place_brake_only();
        return;
    }
    place_alternating();
}

void Placement::place_in_gaps_both() {
    auto const& extents = *this->extents;
    auto const gaps = search.collect_free_intervals();
    if (!gaps.empty()) {
        std::uint32_t brake_turn = 1;
        for (auto const& gap : gaps) {
            auto const initial_turn = brake_turn;
            auto const gap_length = gap.second - gap.first;
            auto const first_height = (brake_turn & 1) != 0 ? extents.brake_start_end_gap : extents.transport_start_end_gap;
            auto center = first_height;
            auto last_edge = first_height;
            std::int32_t count = 0;
            for (;;) {
                double edge;
                if ((brake_turn & 1) != 0) {
                    edge = center + extents.brake_start_end_gap;
                } else {
                    edge = center + extents.transport_start_end_gap;
                }
                if (edge > gap_length) {
                    break;
                }
                center = center + extents.gap;
                ++count;
                brake_turn ^= 1;
                last_edge = edge;
            }
            if (count == 0) {
                continue;
            }
            auto const slack = (gap_length - last_edge) * 0.5;
            auto const gap_origin = gap.first + slack;
            auto position = first_height + gap_origin;
            for (std::int32_t index = 0; index != count; ++index) {
                auto const transport_turn = (initial_turn ^ ((static_cast<std::uint32_t>(index) & 1) == 0 ? 1U : 0U)) & 1;
                if (transport_turn != 0) {
                    transport_positions->push_back(position);
                } else {
                    brake_positions->push_back(position);
                }
                position = position + extents.gap;
            }
        }
    }
    if (!brake_positions->empty() && !transport_positions->empty()) {
        trim_outside_window();
        return;
    }
    brake_positions->clear();
    transport_positions->clear();
    place_without_gaps();
}

void Placement::place_in_gap_single() {
    auto const& extents = *this->extents;
    auto const brake_present = extents.has_brake;
    auto* const target = brake_present ? brake_positions : transport_positions;
    auto const height = brake_present ? extents.brake_start_end_gap : extents.transport_start_end_gap;
    auto const gaps = search.collect_free_intervals();
    for (auto const& gap : gaps) {
        auto length = gap.second - gap.first;
        length = height * -2.0 + length;
        if (!(length > 0)) {
            continue;
        }
        auto const count = floor_to_int32(length / extents.gap);
        if (count < 0) {
            continue;
        }
        auto const used = extents.gap * static_cast<double>(count);
        auto const slack = (length - used) * 0.5;
        auto const offset = height + slack;
        for (std::int32_t index = 0;; ++index) {
            auto const start = offset + gap.first;
            target->push_back(static_cast<double>(index) * extents.gap + start);
            if (index == count) {
                break;
            }
        }
    }
    if (!target->empty()) {
        trim_outside_window();
        return;
    }
    place_without_gaps();
}
}

void TrackStyle::compute_segment_placements(Segment const* segment, bool closed_circuit, std::vector<double>* brake_positions,
                                              std::vector<double>* transport_positions, SegmentDeviceExtents const* extents,
                                              std::vector<TrackAttachmentRecord> const* attachment_records, bool* placed_per_car, double range_start,
                                              double range_length, double track_length) {
    brake_positions->clear();
    transport_positions->clear();
    auto const* const section = segment->section;
    *placed_per_car = false;
    if (extents->has_transport && section->settings.type == SectionType::station) {
        auto const* const coaster = section->coaster;
        if (coaster != nullptr) {
            auto const& station = coaster->style->station;
            if (station.platforms_per_car) {
                auto const car_spacing = station.platform_car_spacing;
                std::int32_t car_count;
                auto const train_count = static_cast<std::int32_t>(coaster->trains.size());
                auto station_spacing_set = false;
                if (train_count < 1) {
                    car_count = coaster->train_setup().cars_per_train;
                    station_spacing_set = car_spacing >= MINIMUM_CAR_SPACING;
                } else {
                    ASSERT(coaster->trains.begin() != coaster->trains.end());
                    car_count = static_cast<std::int32_t>(coaster->trains[0]->cars.size());
                    station_spacing_set = car_spacing >= MINIMUM_CAR_SPACING;
                }
                if (station_spacing_set) {
                    auto const center_offset = static_cast<double>(coaster->style->train_shape.station_center_distance) +
                                               static_cast<double>(station.platform_center_offset);
                    *placed_per_car = true;
                    auto const section_length = section->SectionOrSegment::length(TrackTrace::center);
                    auto const section_start = section->start_distance(TrackTrace::center);
                    auto const segment_start = segment->start_distance(TrackTrace::center);
                    auto first_position = section_length * 0.5 + (center_offset + section_start);
                    if (car_count >= 2) {
                        auto const span = car_spacing * static_cast<double>(car_count - 1);
                        first_position = span * -0.5 + first_position;
                    } else if (car_count != 1) {
                        return;
                    }
                    auto const section_end = section_length + section_start;
                    auto const range_end = range_start + range_length;
                    for (std::int32_t index = 0; index != car_count; ++index) {
                        auto const position = static_cast<double>(index) * car_spacing + first_position;
                        auto const margin = extents->transport_start_end_gap;
                        if (position >= section_start + margin && position < range_end && position >= range_start &&
                            position < section_end - margin) {
                            transport_positions->push_back(position - segment_start);
                        }
                    }
                    return;
                }
            }
        }
    }
    auto const segment_length = segment->length(TrackTrace::center);
    auto const segment_start = segment->start_distance(TrackTrace::center);
    auto const range_offset = range_start - segment_start;
    auto const uses_range = extents->sub_segmentation;
    auto const window_length = uses_range ? range_length : segment_length;
    auto const window_start = uses_range ? range_offset : 0.0;
    auto const brake_offset = extents->brake_rasc_intersect_gap;
    auto const transport_offset = extents->transport_rasc_intersect_gap;
    auto const window_end = window_start + window_length;
    Placement placement = {
        .brake_positions = brake_positions,
        .transport_positions = transport_positions,
        .extents = extents,
        .search = {.start = window_start, .end = window_end, .blocked = {}},
        .window_start = window_start,
        .window_length = window_length,
        .window_end = window_end,
        .brake_offset = brake_offset,
        .transport_offset = transport_offset,
        .range_offset = range_offset,
        .range_length = range_length,
        .track_length = track_length,
        .closed_circuit = closed_circuit,
    };
    if (brake_offset > 0 || transport_offset > 0) {
        for (auto const& record : *attachment_records) {
            if (record.segment != segment) {
                continue;
            }
            auto const extent = record.brake_and_transport_intersection_length;
            if (!(extent > 0)) {
                continue;
            }
            auto const trace_position = segment->distance_from_start(TrackTrace::center, record.trace_distance);
            auto const block_start = extent * -0.5 + trace_position;
            placement.search.blocked.emplace_back(block_start, extent + block_start);
        }
    }
    if (brake_offset > 0 && extents->has_brake) {
        if (extents->has_brake == extents->has_transport) {
            if (!(transport_offset > 0)) {
                placement.place_without_gaps();
            } else {
                placement.place_in_gaps_both();
            }
        } else {
            placement.place_in_gap_single();
        }
        return;
    }
    if (!(transport_offset > 0) || !extents->has_transport) {
        placement.place_without_gaps();
    } else if (extents->has_brake != extents->has_transport) {
        placement.place_in_gap_single();
    } else {
        placement.place_without_gaps();
    }
}

TrackStyle::TrackStyle(TrackStyleId track_style_id, double track_width) : style_id(track_style_id) {
    scene_object_cache = std::make_unique<SceneObjectCache>();
    core.track_width = track_width;
    coaster_and_track_style_consts = find_coaster_and_track_style_consts();
    special_tracks.apply_tilter(track_style_id);
}

TrackStyle::~TrackStyle() = default;

void TrackStyle::load_style_file(engine::FilePath const& path) {
    engine::FilePath full_path;
    engine::JobState job_state;
    if (path.text.c_str()[0] == '/' || path.protocol_separator() != -1) {
        full_path.assign(path);
    } else {
        full_path.assign(engine::FilePath("base:data/coasterstyles"));
        full_path.append_path(path);
    }
    auto const file = job_state.open_file(full_path, false);
    if (file == nullptr) {
        return;
    }
    UsedInScope used_in_scope;
    used_in_scope.begin(job_state, full_path);
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const error = document.load(file.get());
    if (error != nullptr) {
        job_state.add_load_error(error);
        return;
    }
    if (document.root == nullptr || document.root->name != "root") {
        job_state.add_path_error_formatted(full_path, "no <root> tag found");
        return;
    }
    auto* const track_style_tag = document.root->find_tag_element("trackstyle");
    if (track_style_tag == nullptr) {
        job_state.add_path_error_formatted(full_path, "no <trackstyle> tag found");
        return;
    }
    core.parse(&job_state, *track_style_tag);
    auto chains = track_style_tag->tag_elements("chain");
    if (auto* const chain_tag = chains.next()) {
        chain.parse(&job_state, *chain_tag);
    }
    auto special_tracks_tags = track_style_tag->tag_elements("specialtracks");
    if (auto* const special_tracks_tag = special_tracks_tags.next()) {
        special_tracks.parse(&job_state, *special_tracks_tag);
    }
}

std::shared_ptr<TrackStyle> TrackStyle::create(TrackStyleId style_id) {
    switch (style_id) {
    case TrackStyleId::schwarzkopf_classic:
        return std::make_shared<SchwarzkopfClassicTrackStyle>();
    case TrackStyleId::schwarzkopf_modern:
        return std::make_shared<SchwarzkopfModernTrackStyle>();
    case TrackStyleId::corkscrew:
        return std::shared_ptr<TrackStyle>(new CorkscrewTrackStyle(TrackStyleId::corkscrew, false));
    case TrackStyleId::vekoma_slc:
        return std::shared_ptr<TrackStyle>(new CorkscrewTrackStyle(TrackStyleId::vekoma_slc, true));
    case TrackStyleId::vekoma_mk900:
        return std::make_shared<VekomaMK900TrackStyle>(TrackStyleId::vekoma_mk900);
    case TrackStyleId::vekoma_mk906:
        return std::make_shared<VekomaMK906TrackStyle>();
    case TrackStyleId::vekoma_flyer:
        return std::make_shared<VekomaFlyerTrackStyle>();
    case TrackStyleId::vekoma_minetrain:
        return std::make_shared<VekomaMinetrainTrackStyle>();
    case TrackStyleId::vekoma_mk700:
        return std::make_shared<VekomaMK700TrackStyle>(TrackStyleId::vekoma_mk700);
    case TrackStyleId::vekoma_mk711:
        return std::make_shared<VekomaMK700TrackStyle>(TrackStyleId::vekoma_mk711);
    case TrackStyleId::vekoma_mk711_launch:
        return std::make_shared<VekomaMK711LaunchTrackStyle>();
    case TrackStyleId::vekoma_sfc2:
        return std::make_shared<VekomaMK900TrackStyle>(TrackStyleId::vekoma_sfc2);
    case TrackStyleId::vekoma_mk911:
        return std::make_shared<VekomaMK900TrackStyle>(TrackStyleId::vekoma_mk911);
    case TrackStyleId::vekoma_mk913:
        return std::make_shared<VekomaMK900TrackStyle>(TrackStyleId::vekoma_mk913);
    case TrackStyleId::band_m_sitdown:
        return std::make_shared<BandMSitdownTrackStyle>();
    case TrackStyleId::band_m_inverted:
        return std::make_shared<BandMInvertedTrackStyle>();
    case TrackStyleId::band_m_dive:
        return std::make_shared<BandMDiveTrackStyle>();
    case TrackStyleId::band_m_flyer:
        return std::make_shared<BandMFlyerTrackStyle>();
    case TrackStyleId::band_m_wing:
        return std::make_shared<BandMWingTrackStyle>();
    case TrackStyleId::intamin_hyper:
        return std::make_shared<IntaminHyperTrackStyle>();
    case TrackStyleId::intamin_rocket:
        return std::make_shared<IntaminRocketTrackStyle>();
    case TrackStyleId::intamin_impulse:
        return std::make_shared<IntaminImpulseTrackStyle>();
    case TrackStyleId::arrow_4d:
        return std::make_shared<Arrow4DTrackStyle>();
    case TrackStyleId::arrow_suspended:
        return std::make_shared<ArrowSuspendedTrackStyle>();
    case TrackStyleId::gerstlauer_1200:
        return std::make_shared<Gerstlauer1200TrackStyle>(TrackStyleId::gerstlauer_1200);
    case TrackStyleId::gerstlauer_1200_infinity:
        return std::make_shared<Gerstlauer1200InfinityTrackStyle>();
    case TrackStyleId::gerstlauer_1200_ef3:
        return std::make_shared<Gerstlauer1200EF3TrackStyle>();
    case TrackStyleId::gerstlauer_800_standard:
        return std::make_shared<Gerstlauer800StandardTrackStyle>();
    case TrackStyleId::gerstlauer_800_family:
        return std::make_shared<Gerstlauer800FamilyTrackStyle>();
    case TrackStyleId::gerstlauer_iic:
        return std::make_shared<GerstlauerIICTrackStyle>();
    case TrackStyleId::gerstlauer_airtime:
        return std::make_shared<GerstlauerAirtimeTrackStyle>();
    case TrackStyleId::premier:
        return std::make_shared<PremierTrackStyle>();
    case TrackStyleId::wooden_ptc:
    case TrackStyleId::wooden_gci:
    case TrackStyleId::wooden_timberliner:
    case TrackStyleId::wooden_rmc:
    case TrackStyleId::wooden_rmc_launch:
        return create_wooden_track_style(style_id);
    case TrackStyleId::mack_launch:
        return std::make_shared<MackLaunchTrackStyle>();
    case TrackStyleId::mack_stryker:
    case TrackStyleId::mack_xtreme_spinner:
        return std::make_shared<Mack1200TrackStyle>(style_id);
    case TrackStyleId::maurer_spinning:
        return std::make_shared<MaurerSpinningTrackStyle>();
    case TrackStyleId::maurer_x_car:
        return std::make_shared<MaurerXCarTrackStyle>();
    case TrackStyleId::zamperla_spinning_800:
        return std::make_shared<ZamperlaSpinning800TrackStyle>();
    case TrackStyleId::zamperla_junior_800:
        return std::make_shared<ZamperlaJunior800TrackStyle>();
    case TrackStyleId::zamperla_moto_gp:
        return std::make_shared<ZamperlaMotoGPTrackStyle>();
    case TrackStyleId::zamperla_thunderbolt_1300:
        return std::make_shared<ZamperlaThunderbolt1300TrackStyle>();
    case TrackStyleId::maurer_x_train:
        return std::make_shared<MaurerXTrainTrackStyle>();
    case TrackStyleId::maurer_x_car_evolution_1000:
        return std::make_shared<MaurerXCarEvolution1000TrackStyle>();
    case TrackStyleId::vekoma_mk1101:
    case TrackStyleId::vekoma_mk1102:
        return std::make_shared<VekomaMK1100OldTrackStyle>(style_id);
    case TrackStyleId::vekoma_mk1101_v2:
    case TrackStyleId::vekoma_mk1103:
        return std::make_shared<VekomaMK1100V2TrackStyle>(style_id);
    case TrackStyleId::vekoma_mk1300:
        return std::make_shared<VekomaMK1300TrackStyle>();
    case TrackStyleId::bts_spike_dragster:
        return std::make_shared<BTSSpikeDragsterTrackStyle>();
    case TrackStyleId::bts_spike_vertical:
        return std::make_shared<BTSSpikeVerticalTrackStyle>();
    case TrackStyleId::railroad:
        return std::make_shared<RailroadTrackStyle>();
    case TrackStyleId::monorail_mack_small:
        return std::make_shared<MonorailMackSmallTrackStyle>();
    case TrackStyleId::monorail_von_roll_mr2:
        return std::make_shared<MonorailVonRollMR2TrackStyle>();
    case TrackStyleId::zierer_tower_1200:
        return std::make_shared<ZiererTower1200TrackStyle>();
    case TrackStyleId::zierer_esc_900:
        return std::make_shared<ZiererESC900TrackStyle>();
    case TrackStyleId::zierer_force_700:
        return std::make_shared<ZiererForce700TrackStyle>();
    case TrackStyleId::mountain_innovations_rollbob:
        return std::make_shared<MountainInnovationsRollbobTrackStyle>();
    default:
        return nullptr;
    }
}

std::shared_ptr<TrackStyle> TrackStyle::find(TrackStyleId style_id, bool fall_back_to_default) {
    std::shared_ptr<TrackStyle> result;
    std::vector<std::shared_ptr<TrackStyle>> others;
    static engine::Mutex lock;
    static std::vector<std::weak_ptr<TrackStyle>> cache;
    lock.acquire();
    for (auto remaining = cache.size(); remaining != 0; --remaining) {
        auto const index = remaining - 1;
        auto locked = cache[index].lock();
        if (locked == nullptr) {
            cache.erase(cache.begin() + static_cast<std::ptrdiff_t>(index));
            continue;
        }
        if (locked->style_id == style_id) {
            result = std::move(locked);
            break;
        }
        others.push_back(std::move(locked));
    }
    if (result == nullptr) {
        result = create(style_id);
        if (result != nullptr) {
            cache.emplace_back(result);
        }
    }
    lock.release();
    others.clear();
    if (result != nullptr || !fall_back_to_default) {
        return result;
    }
    result = find(TrackStyleId::schwarzkopf_classic, false);
    ASSERT(result != nullptr);
    return result;
}

void TrackStyle::apply_brake_consts(BrakeSlotBuildInfo* info, char const* style_name, char const* type_name) const {
    auto* const consts = coaster_and_track_style_consts.get();
    if (consts == nullptr) {
        return;
    }
    auto const* const type = consts->find_consts_type(style_name, type_name, ConstsTypeCategory::brake);
    if (type == nullptr) {
        return;
    }
    if (type->gap_seen) {
        info->gap = type->gap;
    }
    if (type->start_end_gap_seen) {
        info->start_end_gap = type->start_end_gap;
    }
    if (type->tie_intersect_gap_seen) {
        info->tie_intersect_gap = type->tie_intersect_gap;
    }
    if (type->tie_intersect_offset_seen) {
        info->tie_intersect_offset = type->tie_intersect_offset;
    }
    if (type->catwalks_up_intersect_gap_seen) {
        info->catwalks_up_intersect_gap = type->catwalks_up_intersect_gap;
    }
    if (type->rasc_intersect_gap_seen) {
        info->rasc_intersect_gap = type->rasc_intersect_gap;
    }
    if (type->rasc_intersect_offset_seen) {
        info->rasc_intersect_offset = type->rasc_intersect_offset;
    }
    if (type->gap_when_transport_a_seen) {
        info->gap_when_transport_a = type->gap_when_transport_a;
    }
    if (type->gap_when_transport_b_seen) {
        info->gap_when_transport_b = type->gap_when_transport_b;
    }
    if (type->shape_seen) {
        info->shape = type->brake_shape;
    }
    if (type->modules_seen) {
        info->lists.modules_path.assign_string(type->modules);
    }
    if (type->sub_segmentation_seen) {
        info->sub_segmentation = type->sub_segmentation;
    }
    if (type->long_segmentation_seen) {
        info->long_segmentation = type->long_segmentation;
    }
}

void TrackStyle::apply_transport_consts(TransportSlotBuildInfo* info, char const* style_name, char const* type_name) const {
    auto* const consts = coaster_and_track_style_consts.get();
    if (consts == nullptr) {
        return;
    }
    auto const* const type = consts->find_consts_type(style_name, type_name, ConstsTypeCategory::transport);
    if (type == nullptr) {
        return;
    }
    if (type->gap_seen) {
        info->gap = type->gap;
    }
    if (type->start_end_gap_seen) {
        info->start_end_gap = type->start_end_gap;
    }
    if (type->tie_intersect_gap_seen) {
        info->tie_intersect_gap = type->tie_intersect_gap;
    }
    if (type->tie_intersect_offset_seen) {
        info->tie_intersect_offset = type->tie_intersect_offset;
    }
    if (type->catwalks_up_intersect_gap_seen) {
        info->catwalks_up_intersect_gap = type->catwalks_up_intersect_gap;
    }
    if (type->rasc_intersect_gap_seen) {
        info->rasc_intersect_gap = type->rasc_intersect_gap;
    }
    if (type->rasc_intersect_offset_seen) {
        info->rasc_intersect_offset = type->rasc_intersect_offset;
    }
    if (type->shape_seen) {
        info->shape = type->transport_shape;
    }
    if (type->modules_seen) {
        info->lists.modules_path.assign_string(type->modules);
    }
    if (type->sub_segmentation_seen) {
        info->sub_segmentation = type->sub_segmentation;
    }
    if (type->long_segmentation_seen) {
        info->long_segmentation = type->long_segmentation;
    }
}

std::int32_t TrackStyle::mapped_slot(Segment const* segment) const {
    return plain_track_slot(segment, segment->style_slot());
}

double TrackStyle::piece_spacing(std::int32_t slot) const {
    return core.piece_spacings[static_cast<std::size_t>(std::clamp(slot, 0, static_cast<std::int32_t>(TRACK_STYLE_SPINE_TYPE_COUNT) - 1))];
}

std::int32_t TrackStyle::piece_count(std::int32_t slot, double length) const {
    return segment_count(SegmentRounding::nearest, length, piece_spacing(slot));
}

std::int32_t TrackStyle::recount_pieces(engine::JobState* job_state, std::int32_t piece_count, Segment const* segment, NLCoaster const* coaster,
                                         std::vector<TrackAttachmentRecord> const* attachment_records, double range_start, double range_length,
                                         double track_length) {
    auto const spacing = piece_spacing(mapped_slot(segment));
    SegmentPlacementLayout layout;
    build_segment_placement_layout(job_state, segment, segment->track()->is_closed_circuit(), attachment_records, &layout, range_start, range_length,
                                   track_length);
    if (!layout.long_segmentation && !layout.placed_per_car) {
        return piece_count;
    }
    auto rounding = SegmentRounding::nearest;
    auto long_spacing = spacing + spacing;
    if (layout.placed_per_car && !coaster->trains.empty()) {
        auto const train_spacing = coaster->trains.front()->length * 1.5;
        long_spacing = spacing < train_spacing ? train_spacing : spacing;
        rounding = SegmentRounding::down;
    }
    auto const recounted = segment_count(rounding, range_length, long_spacing);
    if (recounted < 2) {
        return recounted;
    }
    auto const keeps_odd_count = (recounted & 1) == 0 && layout.placed_per_car;
    return recounted - (keeps_odd_count ? 1 : 0);
}

RailConnectorPlacementType TrackStyle::spine_kind_and_scale(Segment const* segment, double* scale) const {
    auto const slot = static_cast<std::uint32_t>(mapped_slot(segment));
    if (slot <= 7) {
        auto const& spine_type = core.spine_types[slot];
        if (spine_type.enabled) {
            *scale = spine_type.scale;
            return spine_type.kind;
        }
    }
    *scale = 0.4064;
    return RailConnectorPlacementType::single_node;
}

bool TrackStyle::allows_support_cross_ties(Segment const* segment) const {
    auto const slot = static_cast<std::uint32_t>(mapped_slot(segment));
    if (slot > 7) {
        return true;
    }
    auto const& spine_type = core.spine_types[slot];
    if (!spine_type.enabled) {
        return true;
    }
    return spine_type.allows_support_cross_ties;
}

std::int32_t TrackStyle::plain_track_slot(Segment const* segment, std::int32_t requested) const {
    auto const index = static_cast<std::uint32_t>(requested);
    auto const* const special_track = segment->track()->special_track();
    if (index > 7) {
        return 0;
    }
    if (special_track != nullptr) {
        return 0;
    }
    return !core.spine_types[index].enabled ? 0 : static_cast<std::int32_t>(index);
}

std::int32_t TrackStyle::step_count_override(std::int32_t, std::uint32_t, std::uint32_t, TrackAttachmentMatch const*,
                                              TrackAttachmentMatch const*, double, double) const {
    return -1;
}

std::shared_ptr<engine::Texture> TrackStyle::pattern_texture(CoasterStyleSettings const*, std::int32_t) const {
    return default_pattern_texture();
}

void TrackStyle::build_tie_step(TrackMeshContext const*) const {
}

void TrackStyle::copy_mode_value(CoasterStyleSettings*, Segment const*, bool) const {
}

std::int32_t TrackStyle::has_feature(std::int32_t, Segment const*) const {
    return 0;
}

void TrackStyle::build_transformed(TrackMeshContext const* context) const {
    auto* const builder = context->builder;
    builder->push_matrix();
    builder->multiply(context->frame);
    build_tie_step(context);
    builder->pop_matrix();
}

void TrackStyle::add_rail_lines(EditObjectMatrixStack* stack, std::int32_t slot, bool closed) const {
    auto const* const first = rail_position(0, slot);
    if (first == nullptr) {
        return;
    }
    auto const* current = rail_position(1, slot);
    if (current == nullptr) {
        return;
    }
    auto const* previous = first;
    std::uint32_t index = 2;
    while (true) {
        stack->add_line(previous, current);
        auto const* const next = rail_position(index, slot);
        ++index;
        previous = current;
        if (next == nullptr) {
            break;
        }
        current = next;
    }
    if (!closed || current == first) {
        return;
    }
    stack->add_line(current, first);
}

void TrackStyle::add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const {
    auto const* previous = rail_position(0, slot);
    if (previous == nullptr) {
        return;
    }
    auto const* current = rail_position(1, slot);
    if (current == nullptr) {
        return;
    }
    std::uint32_t index = 2;
    while (true) {
        stack->add_line(previous, current);
        auto const* const next = rail_position(index, slot);
        ++index;
        previous = current;
        if (next == nullptr) {
            return;
        }
        current = next;
    }
}

namespace {
constexpr auto MODEL_SCALE = 0.7692308f;

constexpr std::uint32_t BOLT_RENDER_LAYERS = 0x10000;
}

float TrackStyle::spine_weight(Segment const* segment) const {
    auto const slot = static_cast<std::uint32_t>(plain_track_slot(segment, segment->style_slot()));
    auto weight = 1.0f;
    if (slot > 7) {
        return weight;
    }
    auto const& spine_type = core.spine_types[slot];
    if (!spine_type.enabled) {
        return weight;
    }
    weight = spine_type.weight;
    if (!spine_type.weight_scales_with_segment) {
        return weight;
    }
    return static_cast<float>(segment->tie_spacing_factor() * static_cast<double>(weight));
}

void TrackStyle::place_model(TrackMeshContext const* context, engine::FilePath const* path, ModelPlacementParameters const* parameters) const {
    auto* const builder = context->builder;
    engine::FilePath resolved;
    auto const places_bolts = parameters->places_bolts && context->level == TrackMeshLevel::highest;
    auto const first_bolt_flag = parameters->first_bolt_option;
    auto const second_bolt_flag = parameters->second_bolt_option;
    auto const rotated_half_turn = parameters->rotated_half_turn;
    if (rotated_half_turn) {
        builder->push_matrix();
        builder->rotate_around_y(engine::radians(180.0f));
    }
    if (path->text.data()[0] == '/' || path->protocol_separator() != -1) {
        resolved.assign(*path);
    } else {
        resolved.assign(core.data_folder);
        resolved.append_path(*path);
    }
    std::int32_t model_options = !parameters->first_model_option ? 0x41 : 0x43;
    if (parameters->second_model_option) {
        model_options = model_options | 4;
    }
    engine::Vector3<float> const scale = {.x = MODEL_SCALE, .y = MODEL_SCALE, .z = MODEL_SCALE};
    auto const model = scene_object_cache->load_cached_model(context->job_state,&resolved, &model_options, &scale);
    if (model != nullptr) {
        auto const vertical_offset = parameters->vertical_offset;
        if (vertical_offset != 0.0f) {
            engine::Matrix4x3rm<float> shift;
            shift.rows[0][0] = 1.0f;
            shift.rows[1][1] = 1.0f;
            shift.rows[2][2] = 1.0f;
            shift.rows[2][3] = vertical_offset;
            builder->push_matrix();
            builder->multiply(shift);
        }
        auto const texture_scale = parameters->scale;
        model.get()->append_model_to_builder(builder,
                                             {.scale = {.x = texture_scale, .y = texture_scale, .z = texture_scale},
                                              .offset_position = context->texture_offset_position,
                                              .randomizes_offset = true},
                                             &parameters->replacement_materials);
        auto* const collision = model->collision.get();
        if (places_bolts && collision != nullptr) {
            GameObjectRegistrationTarget target = {.track_host = context->track, .render_entities = nullptr, .children = nullptr, .parent = nullptr};
            BoltPlacementOptions options;
            options.inverts_nut = places_bolts && first_bolt_flag;
            options.second_variant = places_bolts && second_bolt_flag;
            auto const bolt_size = parameters->bolt_size;
            if (bolt_size > 0.0f) {
                options.uses_size_override = true;
                options.size_override = bolt_size;
            }
            auto const frame = builder->current_matrix();
            auto const unit_scale = engine::Vector3<float>{.x = 1.0f, .y = 1.0f, .z = 1.0f};
            target.place_bolt_instances(&collision->nodes, context->job_state, context->render_style, &BOLT_RENDER_LAYERS, &frame, &options,
                                        &unit_scale, context->sky_light_factor, 1.0f);
        }
        if (vertical_offset != 0.0f) {
            builder->pop_matrix();
        }
    }
    if (rotated_half_turn) {
        builder->pop_matrix();
    }
}

void TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->reset();
    info->shape = BrakeShape::friction_brake;
}

void TrackStyle::build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const {
    TransportSlotBuildInfo second_transport;
    second_transport.reset();
    second_transport.shape = TransportShape::lsm;
    build_second_transport_slot(job_state, &second_transport, request);
    TransportSlotBuildInfo first_transport;
    first_transport.reset();
    first_transport.shape = TransportShape::friction_tire;
    build_first_transport_slot(job_state, &first_transport, request);
    info->lists.module_lists.modules.assign(second_transport.lists.module_lists.modules.begin(),
                                            second_transport.lists.module_lists.modules.end());
    info->lists.module_lists.bolts.assign(second_transport.lists.module_lists.bolts.begin(),
                                          second_transport.lists.module_lists.bolts.end());
    info->lists.module_lists.beams.assign(second_transport.lists.module_lists.beams.begin(), second_transport.lists.module_lists.beams.end());
    info->lists.module_lists.decals.assign(second_transport.lists.module_lists.decals.begin(), second_transport.lists.module_lists.decals.end());
    auto const second_gap = second_transport.gap;
    info->start_end_gap = second_transport.start_end_gap;
    info->gap = second_gap;
    info->gap_when_transport_a = second_gap + first_transport.gap;
    info->gap_when_transport_b = second_gap + second_gap;
    info->tie_intersect_gap = second_transport.tie_intersect_gap;
    info->tie_intersect_offset = second_transport.tie_intersect_offset;
    info->shape = second_transport.shape == TransportShape::none ? BrakeShape::none : BrakeShape::static_eddy_brake;
}

void TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->reset();
    info->shape = TransportShape::friction_tire;
}

void TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->reset();
    info->gap = 2.0;
    info->shape = TransportShape::lsm;
}

engine::Vector3<double> TrackStyle::center_offset_at(CenterOffsetRequest const& request) const {
    ASSERT(request.segment != nullptr);
    return center_offset(request.segment, request.connector_kind);
}

engine::Vector3<double> TrackStyle::signed_center_offset(double offset, double inverted_offset) const {
    return constant_center_offset(!core.inverted ? offset : inverted_offset);
}

namespace {
constexpr float WOODEN_MOUNT_BEAM_HEIGHT_OFFSET = -0.305f;
}

void TrackStyle::place_wooden_model(TrackMeshContext const* context, char const* path_text,
                                      ModelPlacementParameters const& parameters) const {
    engine::FilePath const path(path_text);
    place_model(context, &path, &parameters);
}

void TrackStyle::place_chain_lift_mount(TrackMeshContext const* context) const {
    auto const style_id = this->style_id;
    engine::Vector3<float> const first_probe = {.x = 1.0f, .y = 0.0f, .z = -1.0f};
    engine::Vector3<float> first_point;
    engine::transform_point_matrix4x3rm_dispatched(context->frame, first_probe, first_point);
    engine::Vector3<float> const second_probe = {.x = 1.0f, .y = 0.0f, .z = 1.0f};
    engine::Vector3<float> second_point;
    engine::transform_point_matrix4x3rm_dispatched(context->frame, second_probe, second_point);
    auto const delta_x = first_point.x - second_point.x;
    auto const delta_y = first_point.y - second_point.y;
    auto const delta_z = first_point.z - second_point.z;
    auto const length = std::sqrt((delta_x * delta_x + delta_y * delta_y) + delta_z * delta_z);
    auto local = context->frame;
    if (!(static_cast<double>(length) > 2.01)) {
        auto const down = context->frame.rotate_vector({.x = 0.0f, .y = 0.0f, .z = -1.0f});
        auto const pitch = std::atan2(down.y, std::sqrt(down.x * down.x + down.z * down.z));
        if (static_cast<double>(std::fabs(pitch)) < engine::radians(60.0) &&
            static_cast<double>(std::fabs(std::atan2(context->frame.rows[1][0], context->frame.rows[1][1]))) < 0x1.6d91306c99d5bp0) {
            local.set_rotation_around_y(std::atan2(-down.x, -down.z));
            local.rotate_locally_around_z(std::atan2(context->frame.rows[1][0], context->frame.rows[1][1]));
            local.rotate_locally_around_x(pitch);
            local.rows[0][3] = context->frame.rows[0][3];
            local.rows[1][3] = context->frame.rows[1][3];
            local.rows[2][3] = context->frame.rows[2][3];
        }
    }
    auto* const builder = context->builder;
    builder->push_matrix();
    builder->multiply(local);
    auto const gci_family = style_id == TrackStyleId::wooden_gci || style_id == TrackStyleId::wooden_timberliner;
    auto const half_width = gci_family ? 1.0668f : 1.2f;
    auto* const output = context->output;
    if (output->references[1] == nullptr) {
        std::uint16_t const flags = 0;
        output->references[1] = output->render_style->cached_named_material("AUTOTIEWOODEN", &flags);
    }
    auto* const material = output->references[1].get();
    auto const options = BoxBeamOption::noisy_texture | BoxBeamOption::start_cap | BoxBeamOption::end_cap | BoxBeamOption::alternative_texture_axis;
    engine::Vector3<float> const from = {.x = -half_width, .y = WOODEN_MOUNT_BEAM_HEIGHT_OFFSET, .z = 0.0f};
    engine::Vector3<float> const to = {.x = half_width, .y = WOODEN_MOUNT_BEAM_HEIGHT_OFFSET, .z = 0.0f};
    context->add_context_box_beam(material, &options, &from, &to, 0.1f, 0.12f, 0.0f);
    auto const requested = context->chain_lift || context->anti_rollback;
    if (requested && (context->level == TrackMeshLevel::highest || context->level == TrackMeshLevel::high)) {
        auto const step_index = context->step_index;
        if ((step_index & 1) == 0 || step_index + 1 == context->step_count) {
            ModelPlacementParameters parameters;
            parameters.places_bolts = context->level == TrackMeshLevel::highest;
            if (gci_family) {
                place_wooden_model(context, "base:data/coasterstyles/misc/tie_timb_chainlift_mount.lwo", parameters);
            } else {
                place_wooden_model(context, "base:data/coasterstyles/misc/tie_ptc_chainlift_mount.lwo", parameters);
            }
        }
    }
    builder->pop_matrix();
}

void TrackStyle::place_rmc_ties(TrackMeshContext const* context) const {
    auto* const builder = context->builder;
    builder->push_matrix();
    builder->multiply(context->frame);
    if (context->at_piece_start) {
        if (context->level == TrackMeshLevel::highest && !context->open_start) {
            ModelPlacementParameters parameters;
            parameters.places_bolts = true;
            place_wooden_model(context, "rmc_ties/RMCTIEbox_best_start.lwo", parameters);
        }
    } else if (context->at_piece_end) {
        if (context->level == TrackMeshLevel::highest && !context->open_end) {
            ModelPlacementParameters parameters;
            parameters.places_bolts = true;
            place_wooden_model(context, "rmc_ties/RMCTIEbox_best_end.lwo", parameters);
        }
    } else if (!(context->distance_into_range < 0x1.99999ap-4) &&
               !(context->distance_into_range > context->range_length + (-0x1.99999ap-4))) {
        ModelPlacementParameters parameters;
        parameters.second_model_option = context->no_paint_metal;
        if (context->level == TrackMeshLevel::high) {
            place_wooden_model(context, "rmc_ties/ironhorse_good.lwo", parameters);
        } else {
            ModelPlacementParameters copy(parameters);
            copy.places_bolts = true;
            place_wooden_model(context, "rmc_ties/ironhorse_best.lwo", copy);
        }
    }
    builder->pop_matrix();
}
}
