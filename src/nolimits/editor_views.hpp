#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/edit_view.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
struct EditorViews : engine::gui::Window {
    explicit EditorViews(engine::gui::WindowStyle const* style);
    ~EditorViews() override;

    bool key_down(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) override;

    engine::IntrusivePointer<engine::gui::SplitterView> splitter;
    std::array<engine::IntrusivePointer<EditView>, 4> views;

    void refresh_views();
};
}
