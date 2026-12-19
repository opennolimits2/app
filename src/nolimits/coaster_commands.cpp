#include "nolimits/commands/add_4d_parameter_point_command.hpp"

#include "engine/job_state.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/command_creation.hpp"
#include "nolimits/commands/add_sec_type_separator_command.hpp"
#include "nolimits/commands/add_seg_style_separator_command.hpp"
#include "nolimits/commands/add_special_track_command.hpp"
#include "nolimits/commands/change_4d_parameter_command.hpp"
#include "nolimits/commands/change_roll_point_command.hpp"
#include "nolimits/commands/change_track_trigger_properties_command.hpp"
#include "nolimits/commands/delete_coaster_command.hpp"
#include "nolimits/commands/special_track_change_style_offset_command.hpp"
#include "nolimits/commands/switch_track_special_track_change_style_command.hpp"
#include "nolimits/commands/vertex_properties_command.hpp"
#include "nolimits/commands/weight_slider_command.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/roll_point.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/track_trigger_point.hpp"
#include "nolimits/track_vertex.hpp"

#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::uint32_t POINT_CHANGES = 8;
constexpr std::uint32_t VERTEX_CHANGES = 1;
}

bool WeightSliderCommand::execute(engine::JobState*) {
    if (custom_track_index == -1 || vertex_index == -1) {
        return false;
    }
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->custom_track_at(custom_track_index)->vertex(vertex_index)->weight = static_cast<double>(weight);
    coaster->add_changes(VERTEX_CHANGES);
    return true;
}

void WeightSliderCommand::undo(engine::JobState*) {
    if (custom_track_index == -1 || vertex_index == -1) {
        return;
    }
    auto const coaster = park->retain_coaster(coaster_index);
    coaster->custom_track_at(custom_track_index)->vertex(vertex_index)->weight = static_cast<double>(previous_weight);
    coaster->add_changes(VERTEX_CHANGES);
}

bool ChangeTrackTriggerPropertiesCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const trigger_point = coaster->track_at(track_index).base_track->track_trigger_point(trigger_point_index);
    auto& name = trigger_point->trigger->name();
    previous_trigger_name = name;
    previous_trigger_type = trigger_point->trigger_type;
    name = trigger_name;
    trigger_point->set_trigger_type(trigger_type);
    coaster->add_changes(POINT_CHANGES);
    return true;
}

void ChangeTrackTriggerPropertiesCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const trigger_point = coaster->track_at(track_index).base_track->track_trigger_point(trigger_point_index);
    trigger_point->trigger->name() = previous_trigger_name;
    trigger_point->set_trigger_type(previous_trigger_type);
    coaster->add_changes(POINT_CHANGES);
}

engine::IntrusivePointer<NLCommand> create_weight_slider_command(Park* park, std::int32_t coaster_index) {
    auto* created = new WeightSliderCommand(park);
    created->coaster_index = coaster_index;
    return named_command(created, "Weight change");
}

engine::IntrusivePointer<NLCommand> create_change_roll_point_command(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                               std::int32_t roll_point_index, double angle, bool vertical, bool strict) {
    auto* created = new ChangeRollPointCommand(park);
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->roll_point_index = roll_point_index;
    created->angle = angle;
    created->vertical = vertical;
    created->strict = strict;
    return named_command(created, "Change Roll Point");
}

engine::IntrusivePointer<NLCommand> create_change_four_dimensional_parameter_command(Park* park, std::int32_t coaster_index,
                                                                               std::int32_t custom_track_index, std::int32_t point_index,
                                                                               double parameter) {
    auto* created = new Change4DParameterCommand(park);
    created->parameter = parameter;
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->point_index = point_index;
    return named_command(created, "Change 4D-Parameter-Point");
}

engine::IntrusivePointer<NLCommand> create_switch_track_change_style_command(Park* park, std::int32_t coaster_index, std::int32_t special_track_index,
                                                                       SwitchMotion previous_motion, SwitchMotion motion) {
    auto* created = new SwitchTrackSpecialTrackChangeStyleCommand(park);
    created->coaster_index = coaster_index;
    created->special_track_index = special_track_index;
    created->previous_motion = previous_motion;
    created->motion = motion;
    return named_command(created, "Change Switch Track Style");
}

engine::IntrusivePointer<NLCommand> create_special_track_change_style_offset_command(Park* park, std::int32_t coaster_index,
                                                                               std::int32_t special_track_index,
                                                                               engine::Vector2<double> const& offset) {
    auto* created = new SpecialTrackChangeStyleOffsetCommand(park);
    created->offset = offset;
    created->coaster_index = coaster_index;
    created->special_track_index = special_track_index;
    return named_command(created, "Offset Special-Track Style");
}

engine::IntrusivePointer<NLCommand> create_add_section_type_separator_command(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                                        double vertex_span_position) {
    auto* created = new AddSecTypeSeparatorCommand(park);
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->vertex_span_position = vertex_span_position;
    created->inserted_index = -1;
    return named_command(created, "Add Section Type Separator");
}

engine::IntrusivePointer<NLCommand> create_add_segment_style_separator_command(Park* park, std::int32_t coaster_index, std::int32_t custom_track_index,
                                                                         double vertex_span_position) {
    auto* created = new AddSegStyleSeparatorCommand(park);
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->vertex_span_position = vertex_span_position;
    created->inserted_index = -1;
    return named_command(created, "Add Segment Style Separator");
}

engine::IntrusivePointer<NLCommand> create_add_four_dimensional_parameter_point_command(Park* park, std::int32_t coaster_index,
                                                                                  std::int32_t custom_track_index, double vertex_span_position,
                                                                                  double parameter, bool select) {
    auto* created = new Add4DParameterPointCommand(park);
    created->coaster_index = coaster_index;
    created->custom_track_index = custom_track_index;
    created->vertex_span_position = vertex_span_position;
    created->parameter = parameter;
    created->inserted_index = -1;
    created->select = select;
    created->first_execution = true;
    return named_command(created, "Add 4D-Parameter");
}

engine::IntrusivePointer<NLCommand> create_change_track_trigger_properties_command(Park* park, std::int32_t coaster_index, std::int32_t track_index,
                                                                             std::int32_t trigger_point_index, std::string const& trigger_name,
                                                                             TriggerType trigger_type) {
    auto* created = new ChangeTrackTriggerPropertiesCommand(park);
    created->coaster_index = coaster_index;
    created->track_index = track_index;
    created->trigger_point_index = trigger_point_index;
    created->trigger_name = trigger_name;
    created->trigger_type = trigger_type;
    return named_command(created, "Modify Track Trigger");
}

engine::IntrusivePointer<NLCommand> create_delete_coaster_command(Park* park, std::int32_t coaster_index) {
    auto* created = new DeleteCoasterCommand(park);
    created->coaster_index = coaster_index;
    return named_command(created, "Delete Coaster");
}

engine::IntrusivePointer<NLCommand> create_add_special_track_command(Park* park, std::int32_t coaster_index, SpecialTrackType special_track_type,
                                                               engine::Vector3<double> const& position, engine::Vector3<double> const& rotation) {
    auto* created = new AddSpecialTrackCommand(park);
    created->position = position;
    created->rotation = rotation;
    created->coaster_index = coaster_index;
    created->special_track_type = special_track_type;
    return named_command(created, "Add Special Track");
}

bool ChangeRollPointCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& roll_point = *coaster->custom_track_at(custom_track_index)->roll_point(roll_point_index, true, true);
    previous_angle = roll_point.angle_in_degrees;
    previous_vertical = roll_point.vertical;
    previous_strict = roll_point.strict;
    roll_point.angle_in_degrees = angle;
    roll_point.vertical = vertical;
    roll_point.strict = strict;
    coaster->add_changes(POINT_CHANGES);
    return true;
}

void ChangeRollPointCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& roll_point = *coaster->custom_track_at(custom_track_index)->roll_point(roll_point_index, true, true);
    roll_point.angle_in_degrees = previous_angle;
    roll_point.vertical = previous_vertical;
    roll_point.strict = previous_strict;
    coaster->add_changes(POINT_CHANGES);
}

bool Change4DParameterCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& point = *coaster->custom_track_at(custom_track_index)->four_dimensional_parameter_point(point_index);
    previous_parameter = point.parameter;
    point.parameter = parameter;
    coaster->add_changes(POINT_CHANGES);
    return true;
}

void Change4DParameterCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& point = *coaster->custom_track_at(custom_track_index)->four_dimensional_parameter_point(point_index);
    point.parameter = previous_parameter;
    coaster->add_changes(POINT_CHANGES);
}

bool VertexPropertiesCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& vertex = *coaster->custom_track_at(custom_track_index)->vertex(vertex_index);
    previous_position = vertex.position;
    previous_weight = vertex.weight;
    previous_locked = vertex.locked;
    previous_strict = vertex.strict;
    vertex.position = position;
    vertex.weight = weight;
    vertex.locked = locked;
    vertex.strict = strict;
    coaster->add_changes(VERTEX_CHANGES);
    return true;
}

void VertexPropertiesCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto& vertex = *coaster->custom_track_at(custom_track_index)->vertex(vertex_index);
    vertex.position = previous_position;
    vertex.weight = previous_weight;
    vertex.locked = previous_locked;
    vertex.strict = previous_strict;
    coaster->add_changes(VERTEX_CHANGES);
}
}
