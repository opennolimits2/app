#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_navigation_event.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {
struct JobState;
}

namespace nolimits {
struct MainButton : engine::gui::ImageMapView {
    MainButton();

    bool mouse_cursor(engine::gui::Point const* point, engine::IntrusivePointer<engine::gui::SystemCursor>* cursor) override;
    void focus_lost(engine::gui::FocusReason reason) override;
    void focus_gained(engine::gui::FocusReason reason) override;
    bool accepts_focus() override;
    engine::gui::Point visible_screen_end() const override;
    void mouse_entered() override;
    void mouse_exited() override;
    bool mouse_moved(engine::gui::Point const* point) override;
    bool mouse_button(engine::MouseButton button, bool down, engine::gui::Point const* point, engine::KeyModifier const* modifiers) override;
    bool key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;
    bool navigate(engine::gui::NavigationEvent const* event) override;

    bool pressed = false;

    void load_images(engine::JobState& job, engine::FilePath const& normal, engine::FilePath const& hover, engine::FilePath const& pressed_image_path);
    bool opaque_at(engine::gui::Point const* point) const;
};
}
