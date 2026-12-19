#pragma once

#include "nolimits/command.hpp"
#include "nolimits/commands/extended_modify_park_command.hpp"
#include "nolimits/commands/park_command.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/section.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/transfer_table_special_track.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_tunnel.hpp"
#include "nolimits/transfer_table_settings.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
struct SpecialTrackProperties;

struct NLCoaster;
struct Park;
struct NLTrackTrigger;
enum class TriggerType;

struct SwitchTrackStyle {
    std::int32_t default_track = 0;
    SwitchTrackSides mirrored = SwitchTrackSides::left_and_right;
    SwitchMotion motion = SwitchMotion::shift;
    std::int8_t display_structure = 0;
};

struct SegmentSettingsRecord {
    std::int32_t track_index = 0;
    std::int32_t segment_index = 0;
    SegmentSettings settings;
    std::int32_t style_slot = 0;
    TunnelSurroundings tunnel_surroundings = TunnelSurroundings::open_track;
};

enum class TrackEditCommandType {
    clear_generated_supports,
    segment_settings,
    atomize_prefabs,
    support_beam_nodes_to_free_nodes,
};

engine::IntrusivePointer<NLCommand> create_weight_slider_command(Park* park, std::int32_t coaster_index);
engine::IntrusivePointer<NLCommand> create_change_roll_point_command(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                               std::int32_t roll_point_index, double angle, bool vertical, bool strict);
engine::IntrusivePointer<NLCommand> create_change_four_dimensional_parameter_command(Park* park, std::int32_t coaster_index,
                                                                               std::int32_t custom_track_index, std::int32_t point_index,
                                                                               double parameter);
engine::IntrusivePointer<NLCommand> create_switch_track_change_style_command(Park* park, std::int32_t coaster_index, std::int32_t special_track_index,
                                                                       SwitchMotion previous_motion, SwitchMotion motion);
engine::IntrusivePointer<NLCommand> create_special_track_change_style_offset_command(Park* park, std::int32_t coaster_index,
                                                                               std::int32_t special_track_index,
                                                                               engine::Vector2<double> const& offset);
engine::IntrusivePointer<NLCommand> create_add_section_type_separator_command(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                                        double vertex_span_position);
engine::IntrusivePointer<NLCommand> create_add_segment_style_separator_command(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                                         double vertex_span_position);
engine::IntrusivePointer<NLCommand> create_add_four_dimensional_parameter_point_command(Park* park, std::int32_t coaster_index,
                                                                                  std::int32_t custom_track_index, double vertex_span_position,
                                                                                  double parameter, bool select);
engine::IntrusivePointer<NLCommand> create_change_track_trigger_properties_command(Park* park, std::int32_t coaster_index, std::int32_t track_index,
                                                                             std::int32_t trigger_point_index, std::string const& trigger_name,
                                                                             TriggerType trigger_type);
engine::IntrusivePointer<NLCommand> create_delete_coaster_command(Park* park, std::int32_t coaster_index);
engine::IntrusivePointer<NLCommand> create_add_special_track_command(Park* park, std::int32_t coaster_index, SpecialTrackType special_track_type,
                                                               engine::Vector3<double> const& position, engine::Vector3<double> const& rotation);

}
