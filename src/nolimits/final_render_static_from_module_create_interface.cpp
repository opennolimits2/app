#include "nolimits/final_render_static_from_module_create_interface.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_static_from_module.hpp"
#include "nolimits/various_types.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderStaticFromModuleCreateInterface::FinalRenderStaticFromModuleCreateInterface(FinalRenderStaticFromModule* owner) : owner(engine::IntrusivePointer<FinalRenderStaticFromModule>::retained(owner)) {
}

FinalRenderStaticFromModuleCreateInterface::~FinalRenderStaticFromModuleCreateInterface() = default;

std::int64_t FinalRenderStaticFromModuleCreateInterface::element_count() const {
    return owner->level_of_detail_count;
}

FinalRenderElement* FinalRenderStaticFromModuleCreateInterface::element(std::size_t index) const {
    return &owner->elements.data()[index];
}
}
