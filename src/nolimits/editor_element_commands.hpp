#pragma once

#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/command.hpp"
#include "nolimits/editor.hpp"

#include <cstdint>

namespace nolimits {

engine::IntrusivePointer<NLCommand> create_depump_command(Park* park, std::int32_t coaster_index, std::int32_t const* depump_parameter);

}
