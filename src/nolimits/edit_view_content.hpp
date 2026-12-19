#pragma once

#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "nolimits/common_view.hpp"
#include "nolimits/editor_perspective_common_view.hpp"
#include "nolimits/settings.hpp"

#include <cstdint>

namespace nolimits {
struct EditView;

struct EditViewContent : engine::gui::View {
    EditViewContent();

    bool mouse_cursor(engine::gui::Point const* point, engine::IntrusivePointer<engine::gui::SystemCursor>* cursor) override;
    bool accepts_focus() override;
    void paint(engine::gui::Graphics* graphics) override;
    void invalidate(engine::gui::Point const* scroll_position, engine::gui::Size const* page_size) override;
    void prepaint() override;
    bool mouse_moved(engine::gui::Point const* point) override;
    bool mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const* modifiers) override;
    bool mouse_double_click(engine::MouseButton button, engine::gui::Point const* point) override;
    bool mouse_wheel(engine::gui::WheelMotion const* motion) override;
    bool key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;
    bool gesture(std::uint32_t gesture, engine::gui::Point const* point, float amount) override;

    EditView* owner = nullptr;
};
}
