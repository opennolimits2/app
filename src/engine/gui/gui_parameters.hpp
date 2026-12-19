#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_layout.hpp"
#include "engine/gui/gui_types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {
struct GuiParameters {
    FilePath skin_path;
    FilePath settings_path;
    std::string skin_variant;
    Rect viewport;
    GuiLayout layout;
    float scale_factor = 1.0f;
    bool font_smoothing = false;
    bool head_mounted = false;

    void apply_layout(GuiLayout const* new_layout, Rect const* new_viewport);
};

GuiParameters& gui_parameters();
GuiParameters* current_parameters();
}
