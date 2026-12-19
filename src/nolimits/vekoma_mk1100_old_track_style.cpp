#include "nolimits/vekoma_mk1100_old_track_style.hpp"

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
namespace {
constexpr double MK1100_BRAKE_WIDTH = 2.03;
}

engine::Vector2<float> const*VekomaMK1100OldTrackStyle::rail_position(std::uint32_t index, std::int32_t) const {
    return rail_position_up_to(this, index, 2);
}

void VekomaMK1100OldTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_brake"));
    entry.place_module(*this, 0.0f, 0.43f, 0.0f);
    info->gap = MK1100_BRAKE_WIDTH;
    info->gap_when_transport_a = MK1100_BRAKE_WIDTH;
    info->gap_when_transport_b = 1.9;
    apply_brake_consts(info, "vek_mk1100", FIRST_BRAKE_TYPE_NAME);
}

void VekomaMK1100OldTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "vek_mk1100", SECOND_BRAKE_TYPE_NAME);
}

void VekomaMK1100OldTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    auto& entry = info->lists.add_module(engine::FilePath("base:data/coasterstyles/misc/corkscrew_wheel"));
    entry.place_module(*this, 0.0f, 0.44f, 0.0f);
    apply_transport_consts(info, "vek_mk1100", FIRST_TRANSPORT_TYPE_NAME);
}

void VekomaMK1100OldTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    if (style_id == TrackStyleId::vekoma_mk1102) {
        info->lists.add_module(engine::FilePath("base:data/coasterstyles/vek_mk1102/lim"));
    } else {
        info->lists.add_module(engine::FilePath("base:data/coasterstyles/vek_mk1101/lim"));
    }
    apply_transport_consts(info, "vek_mk1100", SECOND_TRANSPORT_TYPE_NAME);
}
}
