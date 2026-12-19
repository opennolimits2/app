#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "nolimits/script_collection.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
struct ScriptParameterOption {
    std::string text;
    std::uint8_t value = 0;
    bool is_default = false;
};

struct ScriptParameterOptionAlias {
    std::uint8_t from;
    std::uint8_t to;
};

}
