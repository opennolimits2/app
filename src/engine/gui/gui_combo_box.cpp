#include "engine/gui/gui_classes.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/list_item.hpp"

#include <memory>

namespace engine::gui {

std::unique_ptr<ListItem> create_list_item(char const* text) {
    return std::make_unique<ListItem>(text);
}

}
