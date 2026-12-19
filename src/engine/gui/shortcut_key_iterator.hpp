#pragma once

#include "engine/gui/gui_object_iterator_callback.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace engine::gui {
struct GUIObject;
struct View;

struct ShortcutKeyIterator : GUIObjectIteratorCallback {
    ShortcutKeyIterator();

    std::array<std::uint8_t, 3> keys{};
    bool handled = false;

    void visit(GUIObject* object) override;
    bool descends_into(View* view) override;
};
}
