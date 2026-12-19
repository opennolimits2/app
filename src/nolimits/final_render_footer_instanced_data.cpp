#include "nolimits/final_render_footer_instanced_data.hpp"

#include "engine/allege.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/support_footer_build.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
NLFinalRenderElement* FinalRenderFooterInstancedData::element(std::int32_t index) {
    ASSERT(index >= 0 && index < element_count);
    return &elements[static_cast<std::size_t>(index)];
}
}
