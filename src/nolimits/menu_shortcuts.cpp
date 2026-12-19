#include "nolimits/menu_shortcuts.hpp"

#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/system.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

std::uint8_t MenuShortcut::resolved_key() const {
    if (scan_code == 0) {
        return key;
    }
    auto const& codes = engine::System::key_translation_scan_codes();
    for (std::size_t index = 0; index < codes.size(); ++index) {
        if (codes[index] == scan_code) {
            return engine::System::key_translation_keys()[index];
        }
    }
    return 0;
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
