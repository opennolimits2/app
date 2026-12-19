#include "engine/gui/gui_button_view.hpp"

namespace engine::gui {

IntrusivePointer<ButtonView> create_button_view_with_text(char const* text) {
    return IntrusivePointer<ButtonView>{new ButtonView(text)};
}

}
