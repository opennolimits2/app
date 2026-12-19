#include "nolimits/final_render_static_lod_object2_create_interface.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_level_of_detail.hpp"
#include "nolimits/final_render_static_lod_object2.hpp"
#include "nolimits/various_types.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderStaticLODObject2CreateInterface::FinalRenderStaticLODObject2CreateInterface(FinalRenderStaticLODObject2* owner) : owner(engine::IntrusivePointer<FinalRenderStaticLODObject2>::retained(owner)) {
}

FinalRenderStaticLODObject2CreateInterface::~FinalRenderStaticLODObject2CreateInterface() = default;

std::int64_t FinalRenderStaticLODObject2CreateInterface::element_count() const {
    return owner->level_of_detail_count;
}

FinalRenderElement* FinalRenderStaticLODObject2CreateInterface::element(std::size_t index) const {
    return &owner->elements.data()[index];
}
}
