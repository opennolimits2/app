#include "nolimits/schwarzkopf_modern_track_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_styles.hpp"
#include "nolimits/transport_slot_build_info.hpp"

namespace nolimits {
void SchwarzkopfModernTrackStyle::build_first_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "schwarzkopf_ol", FIRST_BRAKE_TYPE_NAME);
}

void SchwarzkopfModernTrackStyle::build_second_brake_slot(engine::JobState*, BrakeSlotBuildInfo* info, SlotRequest const*) const {
    apply_brake_consts(info, "schwarzkopf_ol", SECOND_BRAKE_TYPE_NAME);
}

void SchwarzkopfModernTrackStyle::build_first_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "schwarzkopf_ol", FIRST_TRANSPORT_TYPE_NAME);
}

void SchwarzkopfModernTrackStyle::build_second_transport_slot(engine::JobState*, TransportSlotBuildInfo* info, SlotRequest const*) const {
    apply_transport_consts(info, "schwarzkopf_ol", SECOND_TRANSPORT_TYPE_NAME);
}

SchwarzkopfModernTrackStyle::SchwarzkopfModernTrackStyle() {
    style_id = TrackStyleId::schwarzkopf_modern;
    load_style_file(engine::FilePath("schwarzkopf/trackstyle_modern.xml"));
    core.tire_lift_motor_sound_type = LiftMotorSoundType::thriller_and_olympia;
}
}
