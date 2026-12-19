#pragma once

#include "nolimits/script_collection.hpp"

#include <vector>

namespace nolimits {
void assign_script_parameters(std::vector<ScriptParameter>& destination, ScriptParameter const* first, ScriptParameter const* last);
}
