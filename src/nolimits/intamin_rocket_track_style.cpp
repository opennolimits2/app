#include "nolimits/intamin_rocket_track_style.hpp"

#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/intamin900_track_style.hpp"
#include "nolimits/module_entry.hpp"
#include "nolimits/section.hpp"
#include "nolimits/slot_build_base.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t ROCKET_TWO_PIPE_SLOT = 5;
}

void IntaminRocketTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const* request) const {
    if (request->segment != nullptr) {
        if (mapped_slot(request->segment) == ROCKET_TWO_PIPE_SLOT) {
            info->lists.add_module("base:data/coasterstyles/int_doublespine/brake/introcketmovingbrake_2pipe");
        } else {
            info->lists.add_module("base:data/coasterstyles/int_rocket/introcketmovingbrake_new");
        }
    }
    apply_brake_consts(info, "int_rocket", FIRST_BRAKE_TYPE_NAME);
}

void IntaminRocketTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    info->lists.add_module("base:data/coasterstyles/int_rocket/introcketstaticbrake");
    apply_brake_consts(info, "int_rocket", SECOND_BRAKE_TYPE_NAME);
}

void IntaminRocketTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "int_rocket", FIRST_TRANSPORT_TYPE_NAME);
}

void IntaminRocketTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "int_rocket", SECOND_TRANSPORT_TYPE_NAME);
}

IntaminRocketTrackStyle::IntaminRocketTrackStyle() : Intamin900TrackStyle(TrackStyleId::intamin_rocket) {
}
}
