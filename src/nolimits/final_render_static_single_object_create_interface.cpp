#include "nolimits/final_render_static_single_object_create_interface.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_static_single_object.hpp"
#include "nolimits/various_types.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderStaticSingleObjectCreateInterface::FinalRenderStaticSingleObjectCreateInterface(FinalRenderStaticSingleObject* owner)
    : owner(engine::IntrusivePointer<FinalRenderStaticSingleObject>::retained(owner)) {
}

FinalRenderStaticSingleObjectCreateInterface::~FinalRenderStaticSingleObjectCreateInterface() = default;

std::int64_t FinalRenderStaticSingleObjectCreateInterface::element_count() const {
    return 1;
}

FinalRenderElement* FinalRenderStaticSingleObjectCreateInterface::element(std::size_t) const {
    return &owner->element;
}
}
