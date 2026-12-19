#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_footer_instanced_data.hpp"
#include "nolimits/various_types.hpp"

#include <algorithm>
#include <memory>
#include <vector>

namespace nolimits {

std::vector<std::shared_ptr<FinalRenderFooterInstancedData>>& final_render_footer_instanced_data() {
    static std::vector<std::shared_ptr<FinalRenderFooterInstancedData>> data;
    return data;
}

}
