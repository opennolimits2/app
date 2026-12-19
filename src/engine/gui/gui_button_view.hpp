#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/button_view.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine::gui {

IntrusivePointer<ButtonView> create_button_view_with_text(char const* text);

}
