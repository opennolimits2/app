#include "nolimits/vekoma_mk1300_track_style.hpp"

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style_slot_helpers.hpp"
#include "nolimits/track_style_tube_meshes.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
engine::Vector2<float> const*VekomaMK1300TrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

engine::Vector3<double> VekomaMK1300TrackStyle::center_offset(Segment const*, std::int32_t) const {
    return signed_center_offset(-0.55, 0.55);
}

void VekomaMK1300TrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_brake"));
    entry.place_module(*this, -0.042f, 0.48f, 0.0f);
    apply_brake_consts(info, "vek_mk1300", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMK1300TrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "vek_mk1300", SECOND_BRAKE_TYPE_NAME);
}

void VekomaMK1300TrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_wheel"));
    entry.place_module(*this, -0.042f, 0.48f, 0.0f);
    apply_transport_consts(info, "vek_mk1300", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaMK1300TrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module(engine::FilePath("base:data/coasterstyles/vek_mk1311/lim"));
    apply_transport_consts(info, "vek_mk1300", SECOND_TRANSPORT_TYPE_NAME);
}

VekomaMK1300TrackStyle::VekomaMK1300TrackStyle() : TrackStyle(TrackStyleId::vekoma_mk1300, 1.3) {
    TrackStyleSpineType* spine_type = nullptr;
    load_style_file(engine::FilePath("trackstyles/vek_mk1300_trackstyle.xml"));
    chain.antiroll_skip_left_when_tire = true;
    chain.antiroll_skip_right_when_tire = true;
    rail_points[0] = {.x = 0.65f, .y = 0.0f};
    rail_points[1] = {.x = 0.0f, .y = -0.36f};
    rail_points[2] = {.x = -0.65f, .y = 0.0f};
    spine_type = core.set_spine_type(0, "Standard");
    spine_type->weight = 1.3f;
}
}
