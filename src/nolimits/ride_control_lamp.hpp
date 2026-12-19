#pragma once

#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/control_panel_view.hpp"

#include <cstdint>

namespace nolimits {
struct RideControlLamp {
    engine::IntrusivePointer<engine::gui::View> lamp_view;
    bool blink_lit = false;
    bool blinking = false;
    bool lit = false;

    void set_lit(bool new_lit);
    void set_blinking(bool new_blinking);
    void update(std::uint32_t time);
    void reset();
    void create(engine::JobState* job, engine::gui::BitmapLoader* bitmap_loader, engine::gui::View* container, engine::gui::Rect const& area);
};
}
