#pragma once

#include "engine/key_code.hpp"

#include <cstdint>

namespace engine::gui {

struct GUIObject;
struct View;
struct Window;

}

namespace nolimits {

struct MenuShortcut {
    std::uint8_t key = 0;
    engine::KeyCode modifier{};
    engine::KeyCode second_modifier{};
    std::uint8_t scan_code = 0;

    void assign(engine::gui::GUIObject& object) const;
    void assign_with_hint(engine::gui::View& view) const;
    void assign_with_hint(engine::gui::Window& window, char const* identifier) const;

private:
    std::uint8_t resolved_key() const;
};

}
