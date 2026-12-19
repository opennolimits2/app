#include "engine/gui/gui_skin.hpp"

namespace engine::gui {
bool SkinProperty::operator==(SkinProperty const& other) const {
    return name == other.name && value == other.value && type == other.type;
}
}
