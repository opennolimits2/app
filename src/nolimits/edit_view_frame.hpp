#pragma once

#include "engine/gui/gui_view.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/editor_perspective_common_view.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
struct EditView;

struct EditViewFrame : engine::gui::View {
    explicit EditViewFrame(std::int32_t view_index);

    void paint(engine::gui::Graphics* graphics) override;
    bool mouse_moved(engine::gui::Point const* point) override;
    bool mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const* modifiers) override;

    EditView* owner = nullptr;
    std::uint8_t first = 0;
    std::int32_t index = 0;
};
}
