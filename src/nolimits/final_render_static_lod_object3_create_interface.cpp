#include "nolimits/final_render_static_lod_object3_create_interface.hpp"

#include "engine/program_environment.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_catwalk_support.hpp"
#include "nolimits/final_render_static_lod_object3.hpp"
#include "nolimits/various_types.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace nolimits {
FinalRenderStaticLODObject3CreateInterface::FinalRenderStaticLODObject3CreateInterface(FinalRenderStaticLODObject3* owner) : owner(engine::IntrusivePointer<FinalRenderStaticLODObject3>::retained(owner)) {
}

FinalRenderStaticLODObject3CreateInterface::~FinalRenderStaticLODObject3CreateInterface() = default;

std::int64_t FinalRenderStaticLODObject3CreateInterface::element_count() const {
    return owner->level_of_detail_count;
}

FinalRenderElement* FinalRenderStaticLODObject3CreateInterface::element(std::size_t index) const {
    return &owner->elements.data()[index];
}
}
