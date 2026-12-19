#include "nolimits/final_render_moveable_from_module_create_interface.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_moveable_from_module.hpp"
#include "nolimits/various_types.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderMoveableFromModuleCreateInterface::FinalRenderMoveableFromModuleCreateInterface(FinalRenderMoveableFromModule* owner)
    : owner(engine::IntrusivePointer<FinalRenderMoveableFromModule>::retained(owner)) {
}

FinalRenderMoveableFromModuleCreateInterface::~FinalRenderMoveableFromModuleCreateInterface() = default;

std::int64_t FinalRenderMoveableFromModuleCreateInterface::element_count() const {
    return owner->level_of_detail_count;
}

FinalRenderElement* FinalRenderMoveableFromModuleCreateInterface::element(std::size_t index) const {
    return &owner->elements.data()[index];
}
}
