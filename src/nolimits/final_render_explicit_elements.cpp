#include "nolimits/final_render_explicit_elements.hpp"

#include "engine/file_path.hpp"
#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_level_of_detail.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
void FinalRenderExplicitElements::append(FinalRenderElement* element) {
    elements.push_back(element);
}

FinalRenderExplicitElements::~FinalRenderExplicitElements() = default;

std::int64_t FinalRenderExplicitElements::element_count() const {
    return static_cast<std::int64_t>(elements.size());
}

FinalRenderElement* FinalRenderExplicitElements::element(std::size_t index) const {
    return elements[index];
}
}
