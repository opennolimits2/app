#include "nolimits/editor_views.hpp"

#include "engine/allege.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/splitter_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "nolimits/edit_view.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/wait_cursor_scope.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
EditorViews::EditorViews(engine::gui::WindowStyle const* style) : Window(style) {
    apply_current_skin();
}

bool EditorViews::key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) {
    auto const handled = engine::gui::Window::key_down(key, scan_code, action);
    if (handled) {
        return handled;
    }
    auto* const editor = editor_instance.get();
    if (editor == nullptr) {
        return handled;
    }
    return editor->window_key_down(static_cast<std::int32_t>(key), scan_code, static_cast<std::int32_t>(action));
}

namespace {
constexpr std::int32_t MAXIMUM_EDITOR_VIEWS = 4;
}

EditorViews::~EditorViews() = default;

void EditorViews::refresh_views() {
    if (splitter == nullptr) {
        return;
    }
    auto const count = splitter->pane_count();
    ASSERT(count <= MAXIMUM_EDITOR_VIEWS);
    for (std::int32_t index = 0; index < count; ++index) {
        if (views[static_cast<std::size_t>(index)] != nullptr) {
            views[static_cast<std::size_t>(index)]->invalidate_content();
        }
    }
}
}
