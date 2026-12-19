#pragma once

#include "engine/ref_object.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_footer_instanced_data.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_moveable_object.hpp"
#include "nolimits/final_render_static_game_object.hpp"
#include "nolimits/support_footer_description.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace nolimits {

std::vector<std::shared_ptr<FinalRenderFooterInstancedData>>& final_render_footer_instanced_data();

}
