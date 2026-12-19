#include "nolimits/bts_spike_vertical_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_mesh_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector3<double> BTSSpikeVerticalTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return {.x = 0, .y = 0, .z = 0};
}

void BTSSpikeVerticalTrackStyle::build_tie_step(TrackMeshContext const* context) const {
    place_tie_model(context);
}

void BTSSpikeVerticalTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->reset_unit();
}

void BTSSpikeVerticalTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->reset_unit();
}

void BTSSpikeVerticalTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->reset_unit();
}

void BTSSpikeVerticalTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->reset_unit();
}

BTSSpikeVerticalTrackStyle::BTSSpikeVerticalTrackStyle() : TrackStyle(TrackStyleId::bts_spike_vertical, 1.0) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("base:data/coasterstyles/bts_spike_vertical/trackstyle.xml"));
    rail_points[0] = {.x = -0.5f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = 0.0f};
    rail_points[2] = {.x = 0.5f, .y = 0.0f};
    core.reset_spine_types();
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->kind = RailConnectorPlacementType::bts_spike_vertical_double_tube_connector;
    spine_type->weight = 0.6f;
}
}
