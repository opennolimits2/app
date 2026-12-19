#pragma once

#include "nolimits/input_activity.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine::gui {
struct Window;
}

namespace nolimits {
struct ControllerMappingBinding {
    std::string path;
    std::string text;
};

struct ControllerMappingEntry {
    std::string name;
    ControllerMappingBinding binding;
    ControllerAction action = ControllerAction::none;
};

void add_controller_mapping_entry(bool const* dark, std::vector<ControllerMappingEntry>* entries, char const* label, ControllerAction action);
}
