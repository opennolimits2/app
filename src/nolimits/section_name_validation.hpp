#pragma once

#include <string>

namespace engine::gui {

struct View;

}

namespace nolimits {

bool validate_unique_section_name(void* other_section_names, engine::gui::View* view, std::string* message);

}
