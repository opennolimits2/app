#include "nolimits/final_render_moveable_lod_object2_create_interface.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_moveable_lod_object2.hpp"
#include "nolimits/various_types.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderMoveableLODObject2CreateInterface::FinalRenderMoveableLODObject2CreateInterface(FinalRenderMoveableLODObject2* owner)
    : owner(engine::IntrusivePointer<FinalRenderMoveableLODObject2>::retained(owner)) {
}

FinalRenderMoveableLODObject2CreateInterface::~FinalRenderMoveableLODObject2CreateInterface() = default;

std::int64_t FinalRenderMoveableLODObject2CreateInterface::element_count() const {
    return owner->level_of_detail_count;
}

FinalRenderElement* FinalRenderMoveableLODObject2CreateInterface::element(std::size_t index) const {
    return &owner->elements.data()[index];
}
}
