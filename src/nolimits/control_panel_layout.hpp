#pragma once

#include "engine/gui/gui_dialog.hpp"

#include <cstdint>

namespace nolimits {
struct ControlPanelLayout {
    std::int32_t left_margin = 0;
    std::int32_t first_button_x = 0;
    std::int32_t title_x = 0;
    std::int32_t second_button_x = 0;
    std::int32_t dispatch_second_x = 0;
    std::int32_t dispatch_first_x = 0;
    std::int32_t dispatch_baseline_offset = 0;
    std::int32_t row_height = 0;
    std::int32_t button_size = 0;
    std::int32_t switch_size = 0;
    std::int32_t lamp_size = 0;
    std::int32_t indent_step = 0;
    std::int32_t row_advance = 0;

    ControlPanelLayout();
};
}
