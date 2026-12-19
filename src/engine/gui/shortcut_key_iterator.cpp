#include "engine/gui/shortcut_key_iterator.hpp"

#include "engine/gui/gui.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/renderer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace engine::gui {
namespace {
constexpr std::size_t SHORTCUT_KEY_COUNT = 3;
}

ShortcutKeyIterator::ShortcutKeyIterator() {
    continues = false;
    auto count = std::size_t{0};
    auto key = std::int32_t{0};
    auto const& held_codes = held_keys();
    while (true) {
        auto const code = static_cast<std::uint8_t>(key);
        if (engine::is_key_pressed(static_cast<KeyCode>(code)) && std::find(held_codes.begin(), held_codes.end(), code) == held_codes.end()) {
            keys[count] = static_cast<std::uint8_t>(key);
            ++count;
            continues = true;
        }
        if (key > 0xad) {
            break;
        }
        ++key;
        if (count >= SHORTCUT_KEY_COUNT) {
            break;
        }
    }
    std::fill(keys.begin() + static_cast<std::ptrdiff_t>(count), keys.end(), std::uint8_t{0});
    std::sort(keys.begin(), keys.end());
}

void ShortcutKeyIterator::visit(GUIObject* object) {
    auto shortcut = object->shortcut_keys;
    if (shortcut[0] == 0 && shortcut[1] == 0 && shortcut[2] == 0) {
        return;
    }
    std::sort(shortcut.begin(), shortcut.end());
    if (shortcut != keys) {
        return;
    }
    if (object->press_if_enabled()) {
        handled = true;
    }
    continues = false;
}

bool ShortcutKeyIterator::descends_into(View*) {
    return true;
}
}
