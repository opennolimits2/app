#pragma once

#include "nolimits/section.hpp"

namespace nolimits {

inline void release_section_devices(NLSection* section) {
    section->fixed_speed_active = false;
    section->lift_command = LiftCommand::none;
    section->coupled_lift = nullptr;
}

inline void close_brakes(NLSection* section) {
    release_section_devices(section);
    section->brake_command = BrakeCommand::closed;
    section->transport_command = TransportCommand::off;
}

inline void open_brakes(NLSection* section) {
    section->brake_command = BrakeCommand::open;
    section->transport_command = TransportCommand::off;
    release_section_devices(section);
}

}
