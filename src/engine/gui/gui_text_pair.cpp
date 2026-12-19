#include "engine/gui/gui_text_pair.hpp"

#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/wide_text.hpp"

namespace engine::gui {
bool TextPair::assign(char const* new_text) {
    if (narrow == new_text) {
        return false;
    }
    narrow.assign(new_text);
    assign_wide_from_utf8(wide, narrow.c_str());
    return true;
}
}
