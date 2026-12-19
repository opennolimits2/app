#include "nolimits/edit_view_frame.hpp"

#include "engine/frame_buffer.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "nolimits/edit_view_input.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/play_frame.hpp"

#include <cstdint>

namespace nolimits {
EditViewFrame::EditViewFrame(std::int32_t view_index) : index(view_index) {
    apply_current_skin();
}

bool EditViewFrame::mouse_moved(engine::gui::Point const*) {
    return false;
}

bool EditViewFrame::mouse_button(engine::MouseButton, bool, engine::gui::Point const*, engine::KeyModifier const*) {
    return false;
}

void EditViewFrame::paint(engine::gui::Graphics*) {
}
}
