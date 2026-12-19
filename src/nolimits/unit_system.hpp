#pragma once

#include "engine/gui/gui_converter.hpp"
#include "nolimits/main_run.hpp"

#include <cstdint>

namespace nolimits {
char const* current_length_unit_name();
double current_length_to_unit(double value);
}
