#include "nolimits/section.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/application.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/commands/section_type_change_command.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/main_run.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array<char const*, 5> SECTION_TYPE_NAMES = {"Station", "Lift", "Transport", "Brake", "Storage"};
}

char const* SectionSettings::type_name() const {
    auto const index = static_cast<std::uint32_t>(static_cast<std::uint8_t>(type)) - 1u;
    if (index > 4) {
        return "Track";
    }
    return SECTION_TYPE_NAMES[index];
}

SectionSettings::SectionSettings() {
    ASSERT((static_initialization_completed & 1) != 0);
}

void SectionSettings::apply_type_defaults(SectionType new_type) {
    switch (new_type) {
    case SectionType::track:
        name().clear();
        break;
    case SectionType::station:
        transport_enabled = true;
        brake_type = BrakeType::friction;
        transport_type = TransportType::friction_tire;
        break;
    case SectionType::brake:
        transport_enabled = false;
        brake_type = BrakeType::friction;
        transport_type = TransportType::friction_tire;
        break;
    case SectionType::storage:
        transport_enabled = true;
        break;
    default:
        break;
    }
}
}
