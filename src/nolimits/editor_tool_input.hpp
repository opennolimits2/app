#pragma once

#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_pop_up_menu.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/vector.hpp"
#include "engine/frustum.hpp"
#include "engine/view_state.hpp"
#include "nolimits/editor_tool_mode.hpp"
#include "nolimits/pick_object.hpp"

#include <cstdint>
#include <typeinfo>

namespace nolimits {

struct NLCommand;
struct Park;

double rotation_angle_from_pixels(std::int32_t pixels, bool snapping);

}
