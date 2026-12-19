#pragma once

#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::gui {
IntrusivePointer<ComboBoxView> create_combo_box_view();
void send_release_mouse_capture_event();
}
