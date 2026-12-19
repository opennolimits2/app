#include "nolimits/menu_shortcuts.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/system.hpp"

#include <cstdint>
#include <string>

namespace nolimits {

std::uint8_t MenuShortcut::resolved_key() const {
    if (scan_code == 0) {
        return key;
    }
    return static_cast<std::uint8_t>(engine::System::translated_key(scan_code).key);
}

void MenuShortcut::assign(engine::gui::GUIObject& object) const {
    object.set_shortcut_keys(resolved_key(), static_cast<std::int32_t>(modifier), static_cast<std::int32_t>(second_modifier));
}

void MenuShortcut::assign_with_hint(engine::gui::View& view) const {
    assign(view);
    auto const description = view.tooltip;
    view.format_shortcut_keys_into_tooltip();
    if (description.empty()) {
        return;
    }
    view.set_tooltip(description + " (Shortcut: " + view.tooltip + ")");
}

void MenuShortcut::assign_with_hint(engine::gui::Window& window, char const* identifier) const {
    auto const view = window.find_view(identifier);
    if (view.get() != nullptr) {
        assign_with_hint(*view);
    }
}

}
