#include "nolimits/section_name_validation.hpp"

#include "engine/gui/gui_view.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace nolimits {

bool validate_unique_section_name(void* other_section_names, engine::gui::View* view, std::string* message) {
    auto const& text = view->string_value();
    if (text.empty()) {
        return true;
    }
    auto const& names = *static_cast<std::vector<std::string>*>(other_section_names);
    for (auto const& name : names) {
        if (name.size() != text.size()) {
            continue;
        }
        if (std::memcmp(name.data(), text.data(), text.size()) != 0) {
            continue;
        }
        message->assign("This section name is already in use by this coaster");
        return false;
    }
    return true;
}

}
