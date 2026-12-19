#include "nolimits/final_render_dynamic_single_object_create_interface.hpp"

#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_dynamic_single_object.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/various_types.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderDynamicSingleObjectCreateInterface::FinalRenderDynamicSingleObjectCreateInterface(FinalRenderDynamicSingleObject* owner)
    : owner(engine::IntrusivePointer<FinalRenderDynamicSingleObject>::retained(owner)) {
}

FinalRenderDynamicSingleObjectCreateInterface::~FinalRenderDynamicSingleObjectCreateInterface() = default;

std::int64_t FinalRenderDynamicSingleObjectCreateInterface::element_count() const {
    return 1;
}

FinalRenderElement* FinalRenderDynamicSingleObjectCreateInterface::element(std::size_t) const {
    return &owner->element;
}
}
